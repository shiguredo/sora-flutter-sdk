# 未カバー残差 (SoraConnection 経路 / MediaDevices / PushAudio) のユニットテストを追加する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/test-core-modules-unit-tests
- Polished: 2026-12-03

## 目的

既存テストでカバーされていない残差 (SoraConnection の未カバー経路、`MediaDevices`、`PushAudio`) のユニットテストを追加する。race パス・世代管理・シグナリング切替の分岐など、コメントで丁寧に説明されている「race で壊れやすい経路」のうち未担保の部分を担保する。

## 現状

`test/` には `sora_connection_test.dart`、`sora_remote_track_manager_test.dart`、`sora_signaling_session_state_test.dart`、`webrtc_client_test.dart` が存在し、以下はカバー済みである:

- `_handleWebrtcEvent` の `state_changed` の error / disconnected 分岐と audio の `remote_track_added` / `remote_track_removed` 分岐
- `_handleRedirectMessage` のフェイルオーバー (6 件)
- `RemoteTrackManager._removedBeforeAttach` の race 制御
- `disconnect()` 時の `_disconnecting` / `_abnormalTerminationStarted` リセット
- `SignalingSessionState.resetSession` の全フィールドリセットは `0132-test-signaling-session-state-reset` に委譲する

残差の全数列挙はしない。`state_changed` の `connecting` / `connected` の emit と `remote_video_track_added` / `remote_video_track_removed` の分岐は本 issue の対象外である。

一方、本 issue で対象とする、対応テストが無い残差は以下である:

- `_handleWebSocketDone` の signaling switched / `ignore_disconnect_websocket` 分岐 (`lib/src/sora_connection_signaling.dart`)。既存の `SoraConnection._handleSwitchedMessage の cleanup 完了待ち` group は switched 後に channel を null 化した onDone を通すだけであり、`currentChannel == channel` のまま `signalingSwitched` / `ignoreDisconnectWebSocket` を評価する分岐は未担保である。
- `_connectGeneration` / `_sessionGeneration` フィルタ単体の効き (`lib/src/sora_connection.dart`)。`_sessionGeneration` は `_handleWebrtcEvent` の `session_generation` 付きイベントで直接検証できる。`_connectGeneration` のフィルタは `_ensureConnectNotCancelled` にあり、`connect()` 中断時にしか観測できないため実 WebSocket サーバーが必要である。
- `disconnect()` の冪等性と `disconnect()` → `connect()` の直列化 (`lib/src/sora_connection.dart`)。`connect()` は `_ongoingDisconnect` の完了を待ち、`_runExclusive` で connect 同士を直列化する。検証には実 WebSocket サーバーが必要である。
- `replaceVideoTrack()` の rollback (`lib/src/sora_connection.dart`)。sender (`_videoRtpSender`) は offer 処理の `_addExistingLocalVideoTrack` で生成されるため、`state_changed connected` の注入だけでは sender が無く `StateError('Video sender is not available.')` になる。offer を処理して sender を作ってから失敗を注入する。
- `MediaDevices.getUserMedia` のオプション組み合わせ (`lib/src/sora_media_devices.dart`。`test/` に対応ファイルなし)
- `PushAudio` の push / pull と `_buffer` のライフサイクル (`lib/src/sora_push_audio.dart`。`test/` に対応ファイルなし。`pushPcm` / `pullPcm` は `WebrtcClient.sharedLib` 経由の FFI 必須経路)

テスト挿入用の hook は既存であり、新設は行わない (`SoraConnection.createForTest` / `handleWebrtcEventForTest` / `handleRedirectMessageForTest` / `injectSignalingWebSocketForTest`、`WebrtcClient.create(config:onEvent:)`、`RemoteTrackManager` の ForTest フック)。

## 設計方針

- 変更対象は次のとおり:
  - `test/sora_connection_test.dart`: `_handleWebSocketDone` の switched / `ignore_disconnect_websocket` 分岐、世代フィルタ、`disconnect()` の冪等性と `disconnect()` → `connect()` の直列化、`replaceVideoTrack()` の rollback を追加する (既存 group と同じ `skip: ffiTestEnvironment.skipReason` 形式)。
  - `test/sora_media_devices_test.dart`: 新設。`MediaDevices.getUserMedia` のオプション組み合わせを追加する。
  - `test/sora_push_audio_test.dart`: 新設。`PushAudio` の push / pull とバッファの振る舞いを追加する (`0089` の引数検証テストと同居してよい)。
  - `.github/workflows/ci.yml`: 新設した FFI 依存テストファイルを `Reject silent FFI test returns` (`ffi_test_files`) と `Run FFI-dependent package tests` (`flutter test` の対象) に追加する。`0105` はこの 2 箇所で CI 実行と silent return の再混入検出を担保しており、追加しないと新規ファイルは CI で理由付き skip のままになる (`0135` の移動時にパスを更新する前提)。
- 上記残差に対するテストケースを段階的に追加する:
  - `_handleWebSocketDone` の signaling switched / `ignore_disconnect_websocket` 分岐。`ignore_disconnect_websocket: false` の switched では channel が残るため close で当該分岐に到達できる。`ignore_disconnect_websocket: true` では `_handleSwitchedMessage` が旧 channel の購読を cancel するため、switched 後に `injectSignalingWebSocketForTest` で新しい channel を注入して close した場合に異常終了処理を行わない分岐へ到達する。
  - 世代フィルタ (`_connectGeneration` / `_sessionGeneration`) の効き
  - `disconnect()` の冪等性と `disconnect()` → `connect()` の直列化
  - `replaceVideoTrack` の失敗と rollback
  - `MediaDevices.getUserMedia` の各種オプション組み合わせ
  - `PushAudio` の push / pull と `_buffer` のライフサイクル
- FFI 必須経路のテストは `test/support/ffi_test_environment.dart` の `prepareFfiTestEnvironment()` + `skip:` 形式に従う (`0105` 決着)。`if (!ffiAvailable) return;` 相当の silent skip は使わない。
- 本 issue は `0150` / `0151` の完了後に着手する。`0151` は helper を抽出せず、既存 group から `late WebrtcClient wc;` boilerplate を削除する方針であるため、新規 group でも同型の boilerplate を追加しない。`0135` 確定までは現行の `test/` 配置に従う。
- `0089-add-push-audio-argument-validation` が `PushAudio.pushPcm` の引数検証とそのテストを追加する。本 issue は引数検証を重複して追加せず、push / pull とバッファの振る舞いに限定する (同じテストファイルに同居してよい)。
- `MediaDevices` / `PushAudio` のテストは次の前提に従う:
  - `MediaDevices` のテストでは `MediaDevices.setUseAudioDevice(false)` を共有 factory 生成前に呼ぶ。共有 factory 生成後は値変更が `StateError` になる。実音声デバイスの無い CI で real ADM の初期化を避けるため、既存 `test/sora_media_stream_test.dart` と同じ扱いにする。
  - `TestWidgetsFlutterBinding.ensureInitialized()` を呼ぶ。
  - `getUserMedia` の audio 有効時は `setAudioInputDevice` → `getDefaultAudioInputDevice` / `enumerateAudioInputDevices` の MethodChannel 応答が必要である。既存テストと同じく `TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger.setMockMethodCallHandler(soraMethodChannel, ...)` で platform 応答を返す。これは platform 実装の差し替えであり、被験体を差し替えるモック / スタブではない。
  - `getUserMedia(audio: false, video: false)` の `StateError` と `pullPcm` の引数検証 (`ArgumentError`) は FFI 不要で検証できる。
  - `getUserMedia` の映像オプション値は `LocalVideoTrack` に公開 getter が無いため、返る track の本数・種別の検証を基本とし、値の反映は `textureId` 経由の `ensureLocalVideoTrackTexture` 引数で確認する。
  - `PushAudio` の push / pull は `WebrtcClient.sharedLib` を要求する。push ADM (`useAudioDevice: false`) が無い場合、C 実装は `sora_push_audio_on_data` を no-op、`sora_pull_audio_data` を 0 件として扱う (`linux/push_audio_device.cc`)。そのため `pushPcm` が例外なく完了することと `pullPcm` が空を返すことは ADM 無しでも検証できる。実際の注入や playout を伴う検証には push ADM と接続が必要である。
  - `_buffer` / `_bufferLength` は private で getter が無いため、ライフサイクルは「dispose 後の再 push が例外なく完了する」「push 長の増加後も継続できる」「二重 dispose が安全」といった間接的な振る舞いで担保する (hook 新設はしない)。
  - `replaceVideoTrack()` の rollback は sender が必要である。実 WebSocket サーバーとの接続後に offer を処理して `_videoRtpSender` を生成し、`_applyVideoCaptureBackend` の失敗を注入する。camera track を使う場合は texture 取得と `stopCameraCapturer` の MethodChannel 応答が必要である。rollback では元の例外が再送出され、`camera_open_error` が emit される。sender の復元は既存 hook では直接観測できないため、旧 backend の再適用 (旧 track が camera の場合は texture 再取得) までを確認する。
- テスト命名は日本語、モックとスタブは使わない。

## 完了条件

- [ ] 上記残差 6 項目に対するユニットテストが追加されている。
- [ ] モックとスタブを使わず、`skip:` 形式 (理由付き) 以外の silent skip が無い。
- [ ] 新規 FFI 依存テストファイルを追加した場合、`.github/workflows/ci.yml` の `Reject silent FFI test returns` と `Run FFI-dependent package tests` に対象パスが追加されている。
- [ ] `SORA_FFI_TEST_LIBRARY_PATH` を指定した FFI 有効環境で、追加した FFI 依存テストが skip されずに実行されて成功する。
- [ ] `flutter analyze` と `flutter test` が成功する。

## 関連

- `issues/0089-add-push-audio-argument-validation.md` (`PushAudio.pushPcm` の引数検証とそのテストを所有)
- `issues/closed/0105-test-ffi-skip-elimination.md` (`prepareFfiTestEnvironment()` と CI の FFI テスト実行)
- `issues/0132-test-signaling-session-state-reset.md` (`resetSession` の全フィールド検証)
- `issues/0135-refactor-test-directory-split.md` (`test/` 配置と `ci.yml` のパス更新)
- `issues/0150-refactor-webrtc-client-test-teardown-shared-factory-leak.md` (`dispose()` の dartdoc 明文化)
- `issues/0151-refactor-test-shared-webrtc-client-boilerplate.md` (冗長な `late WebrtcClient wc;` の削除)
- `issues/closed/0180-bug-fix-redirect-close-race.md` (WebSocket close の tail 直列化)
