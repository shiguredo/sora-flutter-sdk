// dart:ffi から参照される C API シンボルを提供する Windows 版 C ブリッジ。

#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include <webrtc_c/api/peer_connection_interface.h>
#include <webrtc_c/api/video/i420_buffer.h>
#include <webrtc_c/api/video/video_frame.h>
#include <webrtc_c/media/engine/simulcast_encoder_adapter.h>

// VEH: STATUS_BREAKPOINT をスキップ
static LONG CALLBACK VectoredHandler(struct _EXCEPTION_POINTERS* ei) {
  if (ei->ExceptionRecord->ExceptionCode == STATUS_BREAKPOINT) {
#ifdef _WIN64
    ei->ContextRecord->Rip++;
#else
    ei->ContextRecord->Eip++;
#endif
    return EXCEPTION_CONTINUE_EXECUTION;
  }
  return EXCEPTION_CONTINUE_SEARCH;
}

// setjmp/longjmp で abort を捕捉
static __declspec(thread) jmp_buf g_abort_jmp;

static void abort_handler(int sig) {
  (void)sig;
  longjmp(g_abort_jmp, 1);
}

BOOL WINAPI DllMain(HINSTANCE dll, DWORD reason, LPVOID rsv) {
  (void)dll;
  (void)rsv;
  if (reason == DLL_PROCESS_ATTACH) {
    AddVectoredExceptionHandler(1, VectoredHandler);
    signal(SIGABRT, abort_handler);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    DisableThreadLibraryCalls(dll);
  }
  return TRUE;
}

// --- AudioDeviceModule ---
// webrtc_c/api/audio/audio_device.h は Windows ではインクルードしないので
// 必要な型と関数のみ前方宣言する。
struct webrtc_AudioDeviceModule_refcounted;
struct webrtc_Environment;

extern struct webrtc_AudioDeviceModule_refcounted*
webrtc_CreateAudioDeviceModule(struct webrtc_Environment* env, int type);

__declspec(dllexport) struct webrtc_AudioDeviceModule_refcounted*
sora_create_audio_device_module(struct webrtc_Environment* env, int type) {
  (void)type;
  // abort を setjmp/longjmp で捕捉して NULL を返す
  if (setjmp(g_abort_jmp) == 0) {
    return webrtc_CreateAudioDeviceModule(env, type);
  }
  return NULL;
}

// --- observer bridge ---

typedef void (*dart_on_state_fn)(int32_t state, void* user_data);
typedef void (*dart_on_ice_candidate_fn)(char* sdp,
                                         char* mid,
                                         int32_t mline_index,
                                         void* user_data);
typedef void (*dart_on_track_fn)(void* track_ref,
                                 char* kind,
                                 char* track_id,
                                 void* user_data);
typedef void (*dart_on_remove_track_fn)(void* track_ref,
                                        char* kind,
                                        char* track_id,
                                        void* user_data);
typedef void (*dart_on_datachannel_fn)(void* dc_ref,
                                       char* label,
                                       void* user_data);
typedef void (*dart_on_debug_fn)(char* message, void* user_data);

/* M160 の remote track remove では receiver の stream id が空になり、
 * Sora 形式の track ID を組み立てられないことがある。add 時の元の
 * track ID (UUID) と Sora 形式の track ID の対応を保持して remove 時に使う。 */
typedef struct TrackIdCacheEntry {
  char* source_id;
  char* sora_id;
  struct TrackIdCacheEntry* next;
} TrackIdCacheEntry;

typedef struct SoraObserverBridge {
  dart_on_state_fn on_connection_change;
  dart_on_state_fn on_ice_connection_change;
  dart_on_state_fn on_ice_gathering_change;
  dart_on_ice_candidate_fn on_ice_candidate;
  dart_on_track_fn on_track;
  dart_on_remove_track_fn on_remove_track;
  dart_on_datachannel_fn on_datachannel;
  dart_on_debug_fn on_debug;
  void* dart_user_data;

  struct webrtc_PeerConnectionObserver* observer;

  CRITICAL_SECTION lock;
  CONDITION_VARIABLE inflight_cond;
  int disposed;
  int inflight_count;

  TrackIdCacheEntry* track_id_cache;
} SoraObserverBridge;

/* bridge のコールバックインフライトを開始する。
   破棄済みの場合は false を返し、呼び出し元は即座に return する。 */
static int observer_bridge_begin_use(SoraObserverBridge* bridge) {
  EnterCriticalSection(&bridge->lock);
  if (bridge->disposed) {
    LeaveCriticalSection(&bridge->lock);
    return 0;
  }
  bridge->inflight_count++;
  LeaveCriticalSection(&bridge->lock);
  return 1;
}

/* bridge のコールバックインフライトを終了し、
   破棄待ちがあれば WakeConditionVariable を発火する。 */
static void observer_bridge_end_use(SoraObserverBridge* bridge) {
  EnterCriticalSection(&bridge->lock);
  bridge->inflight_count--;
  if (bridge->disposed && bridge->inflight_count == 0) {
    WakeConditionVariable(&bridge->inflight_cond);
  }
  LeaveCriticalSection(&bridge->lock);
}

/* malloc で文字列をコピーする。Dart 側で free すること。 */
static char* strdup_safe(const char* src) {
  if (src == NULL) {
    char* empty = (char*)malloc(1);
    if (empty)
      empty[0] = '\0';
    return empty;
  }
  return _strdup(src);
}

/* M160 の MediaStreamTrackInterface_id() は UUID を返すため、Sora の
 * `{connection_id}-{audio|video}` 形式の track ID には使えない。
 * receiver の stream id (Sora の msid) から track ID を組み立てる。 */
static char* bridge_track_id_from_receiver(
    struct webrtc_RtpReceiverInterface* receiver,
    const char* kind,
    const char* fallback) {
  char* result = NULL;
  if (receiver != NULL && kind != NULL) {
    struct std_string_vector* stream_ids =
        webrtc_RtpReceiverInterface_stream_ids(receiver);
    if (stream_ids != NULL) {
      if (std_string_vector_size(stream_ids) > 0) {
        struct std_string* stream_id = std_string_vector_get(stream_ids, 0);
        const char* stream_id_cstr =
            stream_id != NULL ? std_string_c_str(stream_id) : NULL;
        if (stream_id_cstr != NULL && stream_id_cstr[0] != '\0') {
          const char* suffix = strcmp(kind, "video") == 0 ? "-video" : "-audio";
          const size_t length = strlen(stream_id_cstr) + strlen(suffix) + 1;
          result = (char*)malloc(length);
          if (result != NULL) {
            snprintf(result, length, "%s%s", stream_id_cstr, suffix);
          }
        }
      }
      std_string_vector_delete(stream_ids);
    }
  }
  if (result == NULL) {
    result = strdup_safe(fallback);
  }
  return result;
}

/* add 時の元の track ID と Sora 形式の track ID の対応を保存する。 */
static void bridge_cache_track_id(SoraObserverBridge* bridge,
                                  const char* source_id,
                                  const char* sora_id) {
  if (bridge == NULL || source_id == NULL || sora_id == NULL) {
    return;
  }
  if (source_id[0] == '\0' || sora_id[0] == '\0') {
    return;
  }

  EnterCriticalSection(&bridge->lock);
  TrackIdCacheEntry* entry = bridge->track_id_cache;
  while (entry != NULL) {
    if (strcmp(entry->source_id, source_id) == 0) {
      free(entry->sora_id);
      entry->sora_id = strdup_safe(sora_id);
      LeaveCriticalSection(&bridge->lock);
      return;
    }
    entry = entry->next;
  }

  entry = (TrackIdCacheEntry*)malloc(sizeof(TrackIdCacheEntry));
  if (entry != NULL) {
    entry->source_id = strdup_safe(source_id);
    entry->sora_id = strdup_safe(sora_id);
    entry->next = bridge->track_id_cache;
    bridge->track_id_cache = entry;
  }
  LeaveCriticalSection(&bridge->lock);
}

/* remove 時の元の track ID に対応する Sora 形式の track ID を取り出す。
 * 見つかった場合は所有権を呼び出し側へ移す。 */
static char* bridge_take_cached_track_id(SoraObserverBridge* bridge,
                                         const char* source_id) {
  if (bridge == NULL || source_id == NULL) {
    return NULL;
  }

  char* result = NULL;
  EnterCriticalSection(&bridge->lock);
  TrackIdCacheEntry** link = &bridge->track_id_cache;
  while (*link != NULL) {
    TrackIdCacheEntry* entry = *link;
    if (strcmp(entry->source_id, source_id) == 0) {
      *link = entry->next;
      result = entry->sora_id;
      free(entry->source_id);
      free(entry);
      break;
    }
    link = &entry->next;
  }
  LeaveCriticalSection(&bridge->lock);
  return result;
}

/* bridge 破棄時に track ID の対応を解放する。 */
static void bridge_free_track_id_cache(SoraObserverBridge* bridge) {
  if (bridge == NULL) {
    return;
  }

  EnterCriticalSection(&bridge->lock);
  TrackIdCacheEntry* entry = bridge->track_id_cache;
  bridge->track_id_cache = NULL;
  LeaveCriticalSection(&bridge->lock);

  while (entry != NULL) {
    TrackIdCacheEntry* next = entry->next;
    free(entry->source_id);
    free(entry->sora_id);
    free(entry);
    entry = next;
  }
}

/* デバッグメッセージを Dart に送信する */
static void bridge_emit_debug(SoraObserverBridge* bridge, const char* msg) {
  if (bridge->on_debug) {
    bridge->on_debug(strdup_safe(msg), bridge->dart_user_data);
  }
}

/* --- PeerConnectionObserver コールバック実装 --- */

static void bridge_on_connection_change(
    webrtc_PeerConnectionInterface_PeerConnectionState new_state,
    void* user_data) {
  SoraObserverBridge* bridge = (SoraObserverBridge*)user_data;
  if (!observer_bridge_begin_use(bridge))
    return;
  if (bridge->on_connection_change) {
    bridge->on_connection_change((int32_t)new_state, bridge->dart_user_data);
  }
  observer_bridge_end_use(bridge);
}

static void bridge_on_ice_connection_change(
    webrtc_PeerConnectionInterface_IceConnectionState new_state,
    void* user_data) {
  SoraObserverBridge* bridge = (SoraObserverBridge*)user_data;
  if (!observer_bridge_begin_use(bridge))
    return;
  if (bridge->on_ice_connection_change) {
    bridge->on_ice_connection_change((int32_t)new_state,
                                     bridge->dart_user_data);
  }
  observer_bridge_end_use(bridge);
}

static void bridge_on_ice_candidate(const struct webrtc_IceCandidate* candidate,
                                    void* user_data) {
  SoraObserverBridge* bridge = (SoraObserverBridge*)user_data;
  if (!observer_bridge_begin_use(bridge))
    return;
  if (bridge->on_ice_candidate == NULL) {
    observer_bridge_end_use(bridge);
    return;
  }

  struct std_string_unique* sdp = NULL;
  if (!webrtc_IceCandidate_ToString(candidate, &sdp)) {
    observer_bridge_end_use(bridge);
    return;
  }
  struct std_string_unique* sdp_mid = NULL;
  webrtc_IceCandidate_sdp_mid(candidate, &sdp_mid);
  int sdp_mline_index = webrtc_IceCandidate_sdp_mline_index(candidate);

  const char* sdp_cstr = std_string_c_str(std_string_unique_get(sdp));
  char* sdp_copy = strdup_safe(sdp_cstr);
  std_string_unique_delete(sdp);

  char* mid_copy;
  if (sdp_mid == NULL) {
    mid_copy = strdup_safe("");
  } else {
    const char* mid_cstr = std_string_c_str(std_string_unique_get(sdp_mid));
    mid_copy = strdup_safe(mid_cstr);
    std_string_unique_delete(sdp_mid);
  }

  bridge->on_ice_candidate(sdp_copy, mid_copy, sdp_mline_index,
                           bridge->dart_user_data);
  observer_bridge_end_use(bridge);
}

static void bridge_on_ice_candidate_error(const char* address,
                                          size_t address_len,
                                          int port,
                                          const char* url,
                                          size_t url_len,
                                          int error_code,
                                          const char* error_text,
                                          size_t error_text_len,
                                          void* user_data) {
  SoraObserverBridge* bridge = (SoraObserverBridge*)user_data;
  if (!observer_bridge_begin_use(bridge))
    return;
  char buf[512];
  snprintf(buf, sizeof(buf),
           "native: ice_candidate_error address=%.*s port=%d "
           "url=%.*s code=%d text=%.*s",
           (int)address_len, address ? address : "", port, (int)url_len,
           url ? url : "", error_code, (int)error_text_len,
           error_text ? error_text : "");
  bridge_emit_debug(bridge, buf);
  observer_bridge_end_use(bridge);
}
static void bridge_on_track(
    struct webrtc_RtpTransceiverInterface_refcounted* transceiver_ref,
    void* user_data) {
  SoraObserverBridge* bridge = (SoraObserverBridge*)user_data;
  if (!observer_bridge_begin_use(bridge))
    return;

  struct webrtc_RtpReceiverInterface_refcounted* receiver_ref =
      webrtc_RtpTransceiverInterface_receiver(
          webrtc_RtpTransceiverInterface_refcounted_get(transceiver_ref));
  if (receiver_ref == NULL) {
    bridge_emit_debug(bridge, "native: ontrack skipped, receiver is null");
    webrtc_RtpTransceiverInterface_Release(
        webrtc_RtpTransceiverInterface_refcounted_get(transceiver_ref));
    observer_bridge_end_use(bridge);
    return;
  }
  struct webrtc_MediaStreamTrackInterface_refcounted* track_ref =
      webrtc_RtpReceiverInterface_track(
          webrtc_RtpReceiverInterface_refcounted_get(receiver_ref));
  if (track_ref == NULL) {
    bridge_emit_debug(bridge, "native: ontrack skipped, track is null");
    webrtc_RtpReceiverInterface_Release(
        webrtc_RtpReceiverInterface_refcounted_get(receiver_ref));
    webrtc_RtpTransceiverInterface_Release(
        webrtc_RtpTransceiverInterface_refcounted_get(transceiver_ref));
    observer_bridge_end_use(bridge);
    return;
  }
  struct std_string_unique* kind = webrtc_MediaStreamTrackInterface_kind(
      webrtc_MediaStreamTrackInterface_refcounted_get(track_ref));
  struct std_string_unique* track_id = webrtc_MediaStreamTrackInterface_id(
      webrtc_MediaStreamTrackInterface_refcounted_get(track_ref));
  const char* kind_cstr = std_string_c_str(std_string_unique_get(kind));
  const char* track_id_cstr = std_string_c_str(std_string_unique_get(track_id));
  char* kind_copy = strdup_safe(kind_cstr);
  char* track_id_copy = bridge_track_id_from_receiver(
      webrtc_RtpReceiverInterface_refcounted_get(receiver_ref), kind_cstr,
      track_id_cstr);
  bridge_cache_track_id(bridge, track_id_cstr, track_id_copy);

  if (kind_cstr != NULL && strcmp(kind_cstr, "video") == 0) {
    bridge_emit_debug(bridge, "native: ontrack kind=video");

    struct webrtc_VideoTrackInterface_refcounted* video_ref =
        webrtc_MediaStreamTrackInterface_refcounted_cast_to_webrtc_VideoTrackInterface(
            track_ref);

    struct webrtc_VideoTrackInterface* video_track =
        webrtc_VideoTrackInterface_refcounted_get(video_ref);
    webrtc_VideoTrackInterface_AddRef(video_track);

    if (bridge->on_track) {
      bridge->on_track((void*)video_track, kind_copy, track_id_copy,
                       bridge->dart_user_data);
      kind_copy = NULL;
      track_id_copy = NULL;
    } else {
      webrtc_VideoTrackInterface_Release(video_track);
    }
  } else if (kind_cstr != NULL && strcmp(kind_cstr, "audio") == 0) {
    bridge_emit_debug(bridge, "native: ontrack kind=audio");
    if (bridge->on_track) {
      bridge->on_track(NULL, kind_copy, track_id_copy, bridge->dart_user_data);
      kind_copy = NULL;
      track_id_copy = NULL;
    }
  } else {
    char buf[128];
    snprintf(buf, sizeof(buf), "native: ontrack invalid kind=%s",
             kind_cstr != NULL ? kind_cstr : "(null)");
    bridge_emit_debug(bridge, buf);
  }

  if (kind_copy != NULL) {
    free(kind_copy);
  }
  if (track_id_copy != NULL) {
    free(track_id_copy);
  }

  std_string_unique_delete(kind);
  std_string_unique_delete(track_id);
  webrtc_MediaStreamTrackInterface_Release(
      webrtc_MediaStreamTrackInterface_refcounted_get(track_ref));
  webrtc_RtpReceiverInterface_Release(
      webrtc_RtpReceiverInterface_refcounted_get(receiver_ref));
  webrtc_RtpTransceiverInterface_Release(
      webrtc_RtpTransceiverInterface_refcounted_get(transceiver_ref));
  observer_bridge_end_use(bridge);
}
static void bridge_on_remove_track(
    struct webrtc_RtpReceiverInterface_refcounted* receiver_ref,
    void* user_data) {
  SoraObserverBridge* bridge = (SoraObserverBridge*)user_data;
  if (!observer_bridge_begin_use(bridge))
    return;

  if (receiver_ref == NULL) {
    bridge_emit_debug(bridge,
                      "native: onremovetrack skipped, receiver is null");
    observer_bridge_end_use(bridge);
    return;
  }

  struct webrtc_MediaStreamTrackInterface_refcounted* track_ref =
      webrtc_RtpReceiverInterface_track(
          webrtc_RtpReceiverInterface_refcounted_get(receiver_ref));
  if (track_ref == NULL) {
    bridge_emit_debug(bridge, "native: onremovetrack skipped, track is null");
    webrtc_RtpReceiverInterface_Release(
        webrtc_RtpReceiverInterface_refcounted_get(receiver_ref));
    observer_bridge_end_use(bridge);
    return;
  }
  struct std_string_unique* kind = webrtc_MediaStreamTrackInterface_kind(
      webrtc_MediaStreamTrackInterface_refcounted_get(track_ref));
  struct std_string_unique* track_id = webrtc_MediaStreamTrackInterface_id(
      webrtc_MediaStreamTrackInterface_refcounted_get(track_ref));
  const char* kind_cstr = std_string_c_str(std_string_unique_get(kind));
  const char* track_id_cstr = std_string_c_str(std_string_unique_get(track_id));
  char* kind_copy = strdup_safe(kind_cstr);
  char* track_id_copy = bridge_track_id_from_receiver(
      webrtc_RtpReceiverInterface_refcounted_get(receiver_ref), kind_cstr,
      track_id_cstr);
  char* cached_track_id = bridge_take_cached_track_id(bridge, track_id_cstr);
  if (cached_track_id != NULL) {
    free(track_id_copy);
    track_id_copy = cached_track_id;
  }

  void* track_ptr = NULL;
  if (kind_cstr != NULL && strcmp(kind_cstr, "video") == 0) {
    bridge_emit_debug(bridge, "native: onremovetrack kind=video");
    struct webrtc_VideoTrackInterface_refcounted* video_ref =
        webrtc_MediaStreamTrackInterface_refcounted_cast_to_webrtc_VideoTrackInterface(
            track_ref);
    struct webrtc_VideoTrackInterface* video_track =
        webrtc_VideoTrackInterface_refcounted_get(video_ref);
    webrtc_VideoTrackInterface_AddRef(video_track);
    track_ptr = (void*)video_track;
  } else if (kind_cstr != NULL && strcmp(kind_cstr, "audio") == 0) {
    bridge_emit_debug(bridge, "native: onremovetrack kind=audio");
  } else {
    char buf[128];
    snprintf(buf, sizeof(buf), "native: onremovetrack invalid kind=%s",
             kind_cstr != NULL ? kind_cstr : "(null)");
    bridge_emit_debug(bridge, buf);
    std_string_unique_delete(kind);
    std_string_unique_delete(track_id);
    webrtc_MediaStreamTrackInterface_Release(
        webrtc_MediaStreamTrackInterface_refcounted_get(track_ref));
    webrtc_RtpReceiverInterface_Release(
        webrtc_RtpReceiverInterface_refcounted_get(receiver_ref));
    if (kind_copy != NULL) {
      free(kind_copy);
    }
    if (track_id_copy != NULL) {
      free(track_id_copy);
    }
    observer_bridge_end_use(bridge);
    return;
  }

  std_string_unique_delete(kind);
  webrtc_MediaStreamTrackInterface_Release(
      webrtc_MediaStreamTrackInterface_refcounted_get(track_ref));

  if (bridge->on_remove_track) {
    bridge->on_remove_track(track_ptr, kind_copy, track_id_copy,
                            bridge->dart_user_data);
    kind_copy = NULL;
    track_id_copy = NULL;
  } else if (track_ptr != NULL) {
    webrtc_VideoTrackInterface_Release(
        (struct webrtc_VideoTrackInterface*)track_ptr);
  }
  if (kind_copy != NULL) {
    free(kind_copy);
  }
  if (track_id_copy != NULL) {
    free(track_id_copy);
  }
  std_string_unique_delete(track_id);
  webrtc_RtpReceiverInterface_Release(
      webrtc_RtpReceiverInterface_refcounted_get(receiver_ref));
  observer_bridge_end_use(bridge);
}

static void bridge_on_datachannel(
    struct webrtc_DataChannelInterface_refcounted* dc_ref,
    void* user_data) {
  SoraObserverBridge* bridge = (SoraObserverBridge*)user_data;
  if (!observer_bridge_begin_use(bridge))
    return;
  if (dc_ref == NULL) {
    observer_bridge_end_use(bridge);
    return;
  }

  struct webrtc_DataChannelInterface* dc =
      webrtc_DataChannelInterface_refcounted_get(dc_ref);
  struct std_string_unique* label = webrtc_DataChannelInterface_label(dc);
  const char* label_cstr = std_string_c_str(std_string_unique_get(label));

  char buf[256];
  snprintf(buf, sizeof(buf), "native: ondatachannel label=%s",
           label_cstr != NULL ? label_cstr : "");
  bridge_emit_debug(bridge, buf);

  char* label_copy = strdup_safe(label_cstr);
  std_string_unique_delete(label);

  webrtc_DataChannelInterface_AddRef(dc);
  if (bridge->on_datachannel) {
    bridge->on_datachannel((void*)dc, label_copy, bridge->dart_user_data);
    observer_bridge_end_use(bridge);
    return;
  }

  free(label_copy);
  webrtc_DataChannelInterface_Release(dc);
  observer_bridge_end_use(bridge);
}

static void noop_destroy(void* user_data) {
  (void)user_data;
}

// OnSignalingChange は Dart 側で利用しないが、M160 の C API は
// コールバックが非 null であることを前提に呼び出すため no-op を登録する。
static void noop_signaling_change(int new_state, void* user_data) {
  (void)new_state;
  (void)user_data;
}

static void bridge_on_ice_gathering_change(
    webrtc_PeerConnectionInterface_IceGatheringState new_state,
    void* user_data) {
  SoraObserverBridge* bridge = (SoraObserverBridge*)user_data;
  if (!observer_bridge_begin_use(bridge))
    return;
  if (bridge->on_ice_gathering_change) {
    bridge->on_ice_gathering_change((int32_t)new_state, bridge->dart_user_data);
  }
  observer_bridge_end_use(bridge);
}

/* --- DataChannel Observer 用の型・構造体・コールバック実装 --- */

static const char* datachannel_state_to_string(
    webrtc_DataChannelInterface_DataState state) {
  if (state == webrtc_DataChannelInterface_DataState_kConnecting)
    return "connecting";
  if (state == webrtc_DataChannelInterface_DataState_kOpen)
    return "open";
  if (state == webrtc_DataChannelInterface_DataState_kClosing)
    return "closing";
  if (state == webrtc_DataChannelInterface_DataState_kClosed)
    return "closed";
  return "unknown";
}

typedef void (*dart_on_dc_state_fn)(void* user_data);
typedef void (*dart_on_dc_message_fn)(const uint8_t* data_copy,
                                      int32_t len,
                                      int32_t is_binary,
                                      void* user_data);

typedef struct DcBridgeContext {
  SoraObserverBridge* bridge;
  struct webrtc_DataChannelInterface* dc;
  char* label;
  struct webrtc_DataChannelObserver* observer;
  dart_on_dc_state_fn on_state_change;
  dart_on_dc_message_fn on_message;
  void* dart_user_data;

  /* インフライトコールバックの同期機構 */
  CRITICAL_SECTION lock;
  CONDITION_VARIABLE inflight_cond;
  int disposed;
  int inflight_count;
} DcBridgeContext;

/* DcBridgeContext のコールバックインフライトを開始する。
   破棄済みの場合は 0 を返す。 */
static int dc_bridge_begin_use(DcBridgeContext* ctx) {
  EnterCriticalSection(&ctx->lock);
  if (ctx->disposed) {
    LeaveCriticalSection(&ctx->lock);
    return 0;
  }
  ctx->inflight_count++;
  LeaveCriticalSection(&ctx->lock);
  return 1;
}

/* DcBridgeContext のコールバックインフライトを終了する。 */
static void dc_bridge_end_use(DcBridgeContext* ctx) {
  EnterCriticalSection(&ctx->lock);
  ctx->inflight_count--;
  if (ctx->disposed && ctx->inflight_count == 0) {
    WakeConditionVariable(&ctx->inflight_cond);
  }
  LeaveCriticalSection(&ctx->lock);
}

static void bridge_dc_on_state_change(void* user_data) {
  DcBridgeContext* ctx = (DcBridgeContext*)user_data;
  if (!dc_bridge_begin_use(ctx))
    return;
  webrtc_DataChannelInterface_DataState state =
      webrtc_DataChannelInterface_state(ctx->dc);
  char buf[128];
  snprintf(buf, sizeof(buf), "native: datachannel(%s) state=%s",
           ctx->label != NULL ? ctx->label : "(unknown)",
           datachannel_state_to_string(state));
  if (ctx->bridge) {
    bridge_emit_debug(ctx->bridge, buf);
  }
  if (ctx->on_state_change) {
    ctx->on_state_change(ctx->dart_user_data);
  }
  dc_bridge_end_use(ctx);
}

static void bridge_dc_on_message(const uint8_t* data,
                                 size_t len,
                                 int is_binary,
                                 void* user_data) {
  DcBridgeContext* ctx = (DcBridgeContext*)user_data;
  if (!dc_bridge_begin_use(ctx))
    return;
  if (ctx->on_message == NULL) {
    dc_bridge_end_use(ctx);
    return;
  }

  if (data == NULL || len == 0) {
    ctx->on_message(NULL, 0, is_binary ? 1 : 0, ctx->dart_user_data);
    dc_bridge_end_use(ctx);
    return;
  }

  uint8_t* data_copy = (uint8_t*)malloc(len);
  if (data_copy == NULL) {
    char buf[192];
    snprintf(buf, sizeof(buf),
             "dc_on_message: malloc failed; dropped message len=%zu", len);
    if (ctx->bridge) {
      bridge_emit_debug(ctx->bridge, buf);
    }
    dc_bridge_end_use(ctx);
    return;
  }
  memcpy(data_copy, data, len);
  ctx->on_message(data_copy, (int32_t)len, is_binary ? 1 : 0,
                  ctx->dart_user_data);
  dc_bridge_end_use(ctx);
}

__declspec(dllexport) SoraObserverBridge* sora_observer_bridge_create(
    dart_on_state_fn on_connection_change,
    dart_on_state_fn on_ice_connection_change,
    dart_on_state_fn on_ice_gathering_change,
    dart_on_ice_candidate_fn on_ice_candidate,
    dart_on_track_fn on_track,
    dart_on_remove_track_fn on_remove_track,
    dart_on_datachannel_fn on_datachannel,
    dart_on_debug_fn on_debug,
    void* dart_user_data) {
  SoraObserverBridge* bridge =
      (SoraObserverBridge*)calloc(1, sizeof(SoraObserverBridge));
  if (bridge == NULL)
    return NULL;

  InitializeCriticalSection(&bridge->lock);
  InitializeConditionVariable(&bridge->inflight_cond);

  bridge->on_connection_change = on_connection_change;
  bridge->on_ice_connection_change = on_ice_connection_change;
  bridge->on_ice_gathering_change = on_ice_gathering_change;
  bridge->on_ice_candidate = on_ice_candidate;
  bridge->on_track = on_track;
  bridge->on_remove_track = on_remove_track;
  bridge->on_datachannel = on_datachannel;
  bridge->on_debug = on_debug;
  bridge->dart_user_data = dart_user_data;

  struct webrtc_PeerConnectionObserver_cbs obs_cbs;
  memset(&obs_cbs, 0, sizeof(obs_cbs));
  obs_cbs.OnSignalingChange = noop_signaling_change;
  obs_cbs.OnStandardizedIceConnectionChange = bridge_on_ice_connection_change;
  obs_cbs.OnConnectionChange = bridge_on_connection_change;
  obs_cbs.OnIceGatheringChange = bridge_on_ice_gathering_change;
  obs_cbs.OnIceCandidate = bridge_on_ice_candidate;
  obs_cbs.OnIceCandidateError = bridge_on_ice_candidate_error;
  obs_cbs.OnTrack = bridge_on_track;
  obs_cbs.OnRemoveTrack = bridge_on_remove_track;
  obs_cbs.OnDataChannel = bridge_on_datachannel;
  obs_cbs.OnDestroy = noop_destroy;
  bridge->observer = webrtc_PeerConnectionObserver_new(&obs_cbs, bridge);

  return bridge;
}

__declspec(dllexport) struct webrtc_PeerConnectionObserver*
sora_observer_bridge_get_observer(SoraObserverBridge* b) {
  return b ? b->observer : NULL;
}

__declspec(dllexport) void sora_observer_bridge_destroy(
    SoraObserverBridge* bridge) {
  if (bridge == NULL)
    return;

  /* disposed を立てて新規コールバックを抑止してから、
       lock 外で PeerConnectionObserver_delete を呼ぶ。
       delete が同期的に callback を流す実装でも
       begin_use が disposed を検出して return するため安全。 */
  EnterCriticalSection(&bridge->lock);
  bridge->disposed = 1;
  LeaveCriticalSection(&bridge->lock);

  if (bridge->observer != NULL) {
    webrtc_PeerConnectionObserver_delete(bridge->observer);
    bridge->observer = NULL;
  }

  /* インフライトのコールバック完了を待つ */
  EnterCriticalSection(&bridge->lock);
  while (bridge->inflight_count > 0) {
    SleepConditionVariableCS(&bridge->inflight_cond, &bridge->lock, INFINITE);
  }
  LeaveCriticalSection(&bridge->lock);

  bridge_free_track_id_cache(bridge);
  DeleteCriticalSection(&bridge->lock);
  free(bridge);
}

__declspec(dllexport) DcBridgeContext* sora_observer_bridge_setup_dc(
    SoraObserverBridge* bridge,
    struct webrtc_DataChannelInterface* dc,
    dart_on_dc_state_fn on_state_change,
    dart_on_dc_message_fn on_message,
    void* dart_user_data) {
  DcBridgeContext* ctx = (DcBridgeContext*)calloc(1, sizeof(DcBridgeContext));
  if (ctx == NULL)
    return NULL;
  InitializeCriticalSection(&ctx->lock);
  InitializeConditionVariable(&ctx->inflight_cond);
  ctx->bridge = bridge;
  ctx->dc = dc;
  ctx->on_state_change = on_state_change;
  ctx->on_message = on_message;
  ctx->dart_user_data = dart_user_data;
  struct std_string_unique* label = webrtc_DataChannelInterface_label(dc);
  const char* label_cstr = std_string_c_str(std_string_unique_get(label));
  ctx->label = strdup_safe(label_cstr);
  std_string_unique_delete(label);

  struct webrtc_DataChannelObserver_cbs cbs;
  memset(&cbs, 0, sizeof(cbs));
  cbs.OnStateChange = bridge_dc_on_state_change;
  cbs.OnMessage = bridge_dc_on_message;
  cbs.OnDestroy = noop_destroy;
  struct webrtc_DataChannelObserver* observer =
      webrtc_DataChannelObserver_new(&cbs, ctx);
  if (observer == NULL) {
    free(ctx->label);
    DeleteCriticalSection(&ctx->lock);
    free(ctx);
    return NULL;
  }
  webrtc_DataChannelInterface_RegisterObserver(dc, observer);
  ctx->observer = observer;

  return ctx;
}

__declspec(dllexport) void sora_observer_bridge_destroy_dc(
    DcBridgeContext* ctx,
    struct webrtc_DataChannelInterface* dc) {
  if (ctx == NULL)
    return;

  /* disposed を立てて新規コールバックを抑止してから、
       lock 外で UnregisterObserver を呼ぶ。
       UnregisterObserver が同期的に callback を流す実装でも
       begin_use が disposed を検出して return するため安全。 */
  EnterCriticalSection(&ctx->lock);
  ctx->disposed = 1;
  LeaveCriticalSection(&ctx->lock);

  if (dc != NULL && ctx->observer != NULL) {
    webrtc_DataChannelInterface_UnregisterObserver(dc);
  }

  /* インフライトのコールバック完了を待つ */
  EnterCriticalSection(&ctx->lock);
  while (ctx->inflight_count > 0) {
    SleepConditionVariableCS(&ctx->inflight_cond, &ctx->lock, INFINITE);
  }
  LeaveCriticalSection(&ctx->lock);

  if (ctx->observer != NULL) {
    webrtc_DataChannelObserver_delete(ctx->observer);
  }

  DeleteCriticalSection(&ctx->lock);
  free(ctx->label);
  free(ctx);
}

// --- video frame ---

__declspec(dllexport) struct webrtc_VideoFrame_unique* sora_video_frame_create(
    struct webrtc_I420Buffer_refcounted* buffer,
    int rotation,
    int64_t timestamp_us,
    uint32_t timestamp_rtp) {
  struct webrtc_VideoFrameBuffer_refcounted* f =
      webrtc_I420Buffer_refcounted_cast_to_webrtc_VideoFrameBuffer(buffer);
  struct webrtc_VideoFrameBuilder_unique* b = webrtc_VideoFrameBuilder_new(f);
  if (!b)
    return NULL;
  struct webrtc_VideoFrameBuilder* builder =
      webrtc_VideoFrameBuilder_unique_get(b);
  webrtc_VideoFrameBuilder_set_rotation(builder, rotation);
  webrtc_VideoFrameBuilder_set_timestamp_us(builder, timestamp_us);
  webrtc_VideoFrameBuilder_set_timestamp_rtp(builder, timestamp_rtp);
  struct webrtc_VideoFrame_unique* frame =
      webrtc_VideoFrameBuilder_build(builder);
  webrtc_VideoFrameBuilder_unique_delete(b);
  return frame;
}

__declspec(dllexport) struct webrtc_VideoFrame* sora_video_frame_unique_get(
    struct webrtc_VideoFrame_unique* frame) {
  return webrtc_VideoFrame_unique_get(frame);
}

__declspec(dllexport) void sora_video_frame_unique_delete(
    struct webrtc_VideoFrame_unique* frame) {
  webrtc_VideoFrame_unique_delete(frame);
}

/* simulcast 対応の VideoEncoderFactory を作る。
 *
 * Dart の NativeCallable.isolateGroupBound は Dart 3.14 では、
 * --experimental-shared-data を渡さないと実行時に abort する。
 * WebRTC スレッドから同期的に戻り値を返す必要がある callback を
 * Dart 側に置かず、C ブリッジ内で SimulcastEncoderAdapter を挟む。
 * callback 構造体は静的記憶域に置き、factory ごとに値をコピーして保持する。
 * user_data には inner factory の unique ハンドルをそのまま渡す。 */
static struct webrtc_SdpVideoFormat_vector*
sora_simulcast_video_encoder_factory_get_supported_formats(void* user_data) {
  if (user_data == NULL) {
    return NULL;
  }
  struct webrtc_VideoEncoderFactory_unique* inner_unique =
      (struct webrtc_VideoEncoderFactory_unique*)user_data;
  struct webrtc_VideoEncoderFactory* inner =
      webrtc_VideoEncoderFactory_unique_get(inner_unique);
  if (inner == NULL) {
    return NULL;
  }
  return webrtc_VideoEncoderFactory_GetSupportedFormats(inner);
}

static struct webrtc_VideoEncoder_unique*
sora_simulcast_video_encoder_factory_create_encoder(
    const struct webrtc_Environment* env,
    const struct webrtc_SdpVideoFormat* format,
    void* user_data) {
  if (user_data == NULL || env == NULL || format == NULL) {
    return NULL;
  }
  struct webrtc_VideoEncoderFactory_unique* inner_unique =
      (struct webrtc_VideoEncoderFactory_unique*)user_data;
  struct webrtc_VideoEncoderFactory* inner =
      webrtc_VideoEncoderFactory_unique_get(inner_unique);
  if (inner == NULL) {
    return NULL;
  }

  struct webrtc_SimulcastEncoderAdapter_unique* adapter =
      webrtc_SimulcastEncoderAdapter_new(env, inner, NULL, format);
  if (adapter == NULL) {
    return NULL;
  }
  struct webrtc_SimulcastEncoderAdapter* adapter_raw =
      webrtc_SimulcastEncoderAdapter_unique_get(adapter);
  if (adapter_raw == NULL) {
    webrtc_SimulcastEncoderAdapter_unique_delete(adapter);
    return NULL;
  }
  struct webrtc_VideoEncoder* encoder =
      webrtc_SimulcastEncoderAdapter_cast_to_webrtc_VideoEncoder(adapter_raw);
  if (encoder == NULL) {
    webrtc_SimulcastEncoderAdapter_unique_delete(adapter);
    return NULL;
  }

  /* libwebrtc-c 0.160.0 では webrtc_SimulcastEncoderAdapter_unique は
   * adapter の生ポインタの別名であり、adapter を webrtc_VideoEncoder に
   * 変換したポインタをそのまま webrtc_VideoEncoder_unique として返せる。
   * 受け取った側が webrtc_VideoEncoder_unique_delete で破棄する。成功後に
   * webrtc_SimulcastEncoderAdapter_unique_delete を呼んではならない。 */
  return (struct webrtc_VideoEncoder_unique*)encoder;
}

static void sora_simulcast_video_encoder_factory_on_destroy(void* user_data) {
  if (user_data == NULL) {
    return;
  }
  /* 外側 factory の破棄時に inner factory も破棄する。 */
  webrtc_VideoEncoderFactory_unique_delete(
      (struct webrtc_VideoEncoderFactory_unique*)user_data);
}

static const struct webrtc_VideoEncoderFactory_cbs
    sora_simulcast_video_encoder_factory_cbs = {
        .GetSupportedFormats =
            sora_simulcast_video_encoder_factory_get_supported_formats,
        .Create = sora_simulcast_video_encoder_factory_create_encoder,
        .OnDestroy = sora_simulcast_video_encoder_factory_on_destroy,
};

/* inner の VideoEncoderFactory を所有する、simulcast 対応の
 * VideoEncoderFactory を生成する。失敗時は inner を解放せず、
 * 呼び出し側が破棄する。生成した encoder は初期化時に inner factory を
 * 参照するため、encoder がすべて破棄されるまでこの factory を破棄しては
 * ならない。 */
__declspec(dllexport) struct webrtc_VideoEncoderFactory_unique*
sora_simulcast_video_encoder_factory_create(
    struct webrtc_VideoEncoderFactory_unique* inner) {
  if (inner == NULL) {
    return NULL;
  }
  return webrtc_VideoEncoderFactory_new(
      &sora_simulcast_video_encoder_factory_cbs, inner);
}
