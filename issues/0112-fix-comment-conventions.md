# `//` 英語見出しの日本語化と全角半角スペース抜け修正

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/fix-comment-conventions
- Polished: 2026-12-03

## 目的

AGENTS.md「コメントは全て日本語にすること」「全角と半角の間には半角スペースを入れること」に反している `lib/` 配下のコメント断片を修正する。対象は `//` の英語見出し 19 箇所と、`sora_timeline_event.dart` の英語 `///` 2 行、`sora_remote_track_manager.dart` の `Track IDから` 2 箇所とする。

## 現状

本磨き上げ時点の現行コードでは、`// --- ... ---` 形式の区切り見出し 43 箇所 (41 箇所が英語の識別子のみ、2 箇所が日本語) を除く、英語の `//` 見出しは次の 19 箇所にある。

- `lib/src/ffi/webrtc_client.dart`
  - `// PeerConnectionFactory / PeerConnection` (`_factoryRef` / `_pcRef` の宣言直前)
  - `// Audio / Video RtpSender` (`_audioRtpSender` / `_videoRtpSender` の宣言直前)
  - `// DataChannel (notify)` (`_notifyDc` の宣言直前)
  - `// DataChannel (push)` (`_pushDc` の宣言直前)
  - `// DataChannel (rpc)` (`_rpcDc` の宣言直前)
  - `// DataChannel (stats)` (`_statsDc` の宣言直前)
  - `// DataChannel (signaling)` (`_signalingDc` の宣言直前)
  - `// Stats` (`cleanupPendingStatsRequest` などの統計関連メソッドの区切り)
  - `// PeerConnectionFactory` (`_createPeerConnectionFactory` の区切り)
  - `// PeerConnection` (`_ensurePeerConnection` の区切り)
  - `// ICE Transport Policy` (`iceTransportPolicy` を読む箇所)
  - `// DataChannel` (`_onDataChannelFromBridge` の区切り)
- `lib/src/ffi/bindings.dart` の `WebrtcConstants`
  - `// SDP Semantics`
  - `// ICE Transport Types`
  - `// SDP Type`
  - `// VideoRotation`
  - `// PeerConnectionState`
  - `// DataChannel DataState`
- `lib/src/sora_remote_track_manager.dart`
  - `// Video track attach / detach` (`attachRemoteVideoTrack` の区切り)

対象外とする:

- 識別子・キー名のみの注記 (`webrtc_client.dart` の `URL` / `rid` / `active` / `scaleResolutionDownBy` / `maxFramerate` / `scalabilityMode`)。フィールド名の注記のため残す。
- 日本語混じりの行 (例: `DataChannel (カスタムラベル)`, `PeerConnection Observer コールバック`)。
- `// --- ... ---` 形式の区切り見出し 43 箇所 (`bindings.dart` の C API グループ名など)。41 箇所は識別子のみで対象を指すため日本語化せず、2 箇所 (`PushAudioDevice (Sora SDK 独自)` / `C コールバックブリッジ`) は既に日本語を含むため対象外とする。
- `// ignore_for_file: ...` の directive、`lib/src/sora_sdk_version.g.dart` の生成コメント、`bindings.dart` の C コールバック署名の列挙 (`// 1. OnStandardized...` とその継続行)、`sora_connection.dart` の `// MissingPluginException(...)` は見出しではないため対象外。
- `0093` が扱った `sora_push_audio.dart` の `PushAudio._buffer` の dartdoc、`0095` が扱った `///` と `//` の統一箇所。
- `0113` が扱う `sora_media_devices.dart` の定数宣言直前の W3C API 命名理由コメントとデフォルト値説明コメント。

`lib/src/sora_remote_track_manager.dart` の `_connectionIdFromTrackId` / `_requireRemoteConnectionId` の dartdoc に「Track IDから Connection ID を取得する。」と書かれており、`ID` と `から` の間に半角スペースが無い。`*.dart` 全体を `[A-Za-z0-9](から|まで|へ|を|に|が|は|の|と|で)` で走査すると 2 件のみが該当する (実測)。

`lib/src/sora_timeline_event.dart` の `SoraTimelineEvent.dataChannelId` の dartdoc `/// DataChannel ID` と `SoraTimelineEvent.dataChannelLabel` の dartdoc `/// DataChannel label` は英語のまま。前者は `0123` が `dataChannelId` を削除する際に一緒に消えるため、`0123` が先行した場合は `/// DataChannel label` のみを対象とする。

## 設計方針

- 19 箇所の英語見出しを日本語見出しに置き換える。WebRTC 仕様固有の英字名やコード識別子は残しつつ、日本語で意味付けを添える (`0093` / `0106` と同等の基準)。例:
  - `// Stats` → `// 統計収集 (Stats)`
  - `// DataChannel` → `// DataChannel 操作`
  - `// DataChannel (notify)` → `// 通知用 DataChannel (notify)` (他 4 亜種も同ルール: `// プッシュ通知用 DataChannel (push)`、`// RPC 用 DataChannel (rpc)`、`// 統計用 DataChannel (stats)`、`// シグナリング用 DataChannel (signaling)`)
  - `// VideoRotation` → `// 映像の回転 (VideoRotation)`
  - `// SDP Semantics` → `// SDP セマンティクス (SDP Semantics)`
- `// --- ... ---` 形式の区切り見出しは変更しない。
- 「Track IDから」を「Track ID から」に修正する。
- `/// DataChannel ID` は `/// DataChannel の ID`、`/// DataChannel label` は `/// DataChannel のラベル` に日本語化する (`0123` が先行して `dataChannelId` が削除済みなら前者は対象外)。
- `0123` / `0125` が先行して対象行が削除済みの場合は、残りの箇所のみを修正する。
- 日本語化後にスペース抜けが残っていないか再確認する。
- 挙動変更なし。コメント / dartdoc のみの修正。

## 関連

- `issues/closed/0093-fix-push-audio-dartdoc-japanese.md` (`PushAudio._buffer` の英語 dartdoc 1 箇所。closed)
- `issues/closed/0095-fix-dartdoc-broken-by-line-comment.md` (`///` と `//` の混在 7 箇所。closed)
- `issues/0113-remove-duplicated-comment.md` (`sora_media_devices.dart` の定数宣言直前のコメント削除。本 issue は同ファイルを触らない)
- `issues/0123-remove-timeline-event-data-channel-id.md` (`SoraTimelineEvent.dataChannelId` の削除。先行すると `/// DataChannel ID` は消える)
- `issues/0125-remove-ffi-bindings-dead-symbols.md` (`WebrtcConstants.videoRotation0` の削除。先行すると `// VideoRotation` 見出しも消え得る)

## 完了条件

- [ ] 上記 19 箇所の英語見出しが日本語化されている (`0123` / `0125` が先行して削除済みの箇所は除く)。
- [ ] `Track IDから` 2 件の半角スペース抜けが解消されている。
- [ ] `DataChannel ID` / `DataChannel label` が日本語化されている (`0123` が先行して `dataChannelId` が削除済みの場合は `DataChannel label` のみ)。
- [ ] `dart format --output=none --set-exit-if-changed lib test` が成功する (CI の `Run package Dart format check` と同じコマンド)。
- [ ] `flutter analyze --fatal-infos lib test` が成功する (CI の `Run package Flutter analyze` と同じコマンド)。コメントのみの変更のため専用の関連テストはなし。
