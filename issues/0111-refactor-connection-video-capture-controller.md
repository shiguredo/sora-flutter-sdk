# `SoraConnection` から映像キャプチャ切替ロジックを `LocalVideoCaptureController` に分割する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-connection-video-capture-controller
- Polished: 2026-12-03

## 目的

`SoraConnection` 本体（`sora_connection.dart` と `sora_connection_signaling.dart` を合わせて 3400 行超）が「ライフサイクル管理 / 映像キャプチャ切替 / シグナリング橋渡し / native イベント dispatch」を単一クラスに詰め込んでおり、`_videoCaptureOperationGeneration` / `_skipVideoCaptureStopInTeardown` / `_pendingVideoCaptureOperation` など映像キャプチャ切替専用のフラグが独立に散在している。他の副責務がすでに `DataChannelController` / `RemoteTrackManager` / `SignalingSessionState` に切り出せているのに対し、映像キャプチャ切替だけがコントローラ化されずに残っている。分離することで単一責務化とテスト容易性を改善する。

## 現状

`lib/src/sora_connection.dart` の `SoraConnection` は以下の映像キャプチャ関連の状態と処理を単一クラスで保持している:

- 状態: `_videoCaptureOperationGeneration`, `_pendingVideoCaptureOperation`, `_skipVideoCaptureStopInTeardown`
- メソッド: `_beginVideoCaptureOperation`, `_stopPendingVideoCaptureOperation`, `_invalidateVideoCaptureOperation`, `_isCurrentVideoCaptureOperation`, `_finishVideoCaptureOperation`, `_stopVideoCaptureBackendIfOwned`, `_applyVideoCaptureBackend`, `_stopVideoCaptureBackend`, `_emitVideoCaptureBackendError`
- 呼び出し元: `connect` / `_connect` / `disconnect` / `_teardownNativeSession` (teardown 経由) / `replaceVideoTrack` (`_replaceVideoTrackInternal` への委譲のみ) / `_replaceVideoTrackInternal` / `removeVideoTrack` / `_removeVideoTrackInternal`

`_replaceVideoTrackInternal` は 224 行を単一メソッドで扱っており、状態遷移が読み取りにくい (`replaceVideoTrack` 自体は `_runVideoMutation` への委譲のみの 6 行)。

## 設計方針

- `lib/src/sora_local_video_capture_controller.dart` に `LocalVideoCaptureController` を新設し、上記の状態 3 件とメソッド 9 件を移す。既存の `DataChannelController` / `RemoteTrackManager` と同じく `@internal` を付け、`lib/sora_sdk.dart` からは export しない。`_runVideoMutation` / `_videoMutationLockTail` (変異直列化) は `SoraConnection` に残す。
- コントローラは `SoraConnection` 本体への参照を持たず、次の伝達手段だけを受け取る:
  - `id` (`startCaptureForConnection` / `stopCaptureForConnection` / `hasOtherConnectionOwner` に渡す接続 ID)
  - `_emitConnectionErrorEvent`
  - disposed 判定、`_peerConnectionConnected`、`_ongoingDisconnect`、`_disconnecting` の参照
  - `_localStream` / `_currentVideoTrack` の参照 getter
- `_emitLocalVideo`、sender 操作 (`_webrtcClient.replaceVideoTrack` / `removeVideoTrack`)、stream の add / remove、track の attach / detach、`_currentVideoTrack` の代入、`disconnectWaitTimeout` の適用は `SoraConnection` 側に残す。`_applyVideoCaptureBackend` の `track.startCaptureForConnection` と `_stopVideoCaptureBackend` の `track.stopCaptureForConnection` / `media_device_platform.stopCameraCapturer` はコントローラ内で直接呼ぶ。
- `_replaceVideoTrackInternal` / `_removeVideoTrackInternal` は `SoraConnection` に残し、移した状態へはコントローラの API 経由でだけアクセスする。そのためコントローラは次の API も提供する:
  - rollback 用の pending 再登録 (`_replaceVideoTrackInternal` の `_pendingVideoCaptureOperation = (generation: operationGeneration, track: previousTrack)` を置き換える)
  - pending track の参照 (`_removeVideoTrackInternal` の `_pendingVideoCaptureOperation?.track` を置き換える)
  - teardown skip フラグの設定と消費 (`disconnect()` の `_skipVideoCaptureStopInTeardown = true` と `_teardownNativeSession()` の取得・クリアを置き換える)
- `_replaceVideoTrackInternal` は 224 行規模のまま残し、本 issue ではメソッド自体の分割は行わない。移した状態への直接アクセスをコントローラ API に置き換えるところまでを対象とする。
- `connect` / `_connect` / `disconnect` / `_teardownNativeSession` / `replaceVideoTrack` / `removeVideoTrack` はコントローラの API を呼ぶ形にする。`_runVideoMutation` による直列化と、`removeVideoTrack` が待ち行列へ入る前に世代を無効化する順序は現行どおり維持する。
- 内部クラスの追加であり公開 API は変わらないため、`CHANGELOG.md` には記載しない (`CODEBASE.md` の運用に従う)。
- `0074` は closed 済みであり `_applyVideoCaptureBackend` の rethrow 化は適用済みのため、順序制約は設けない。
- `0147` との結合点 (`_emitLocalVideo` の null skip) は変更しない。
- 挙動変更はしない。単純な責務移動。

## 完了条件

- [ ] `LocalVideoCaptureController` が `lib/src/sora_local_video_capture_controller.dart` に新設され、上記の状態 3 件とメソッド 9 件が移されている。
- [ ] `LocalVideoCaptureController` は `@internal` かつ `lib/sora_sdk.dart` から未 export である。
- [ ] `SoraConnection` から該当フラグ / メソッドが消え、`_replaceVideoTrackInternal` / `_removeVideoTrackInternal` / `disconnect` / `_teardownNativeSession` が移した状態を直接触らずコントローラ API 経由になっている。
- [ ] 既存テスト (`test/sora_connection_test.dart` 等) と `flutter analyze` が成功し、キャプチャ切替経路の挙動が変わらない。
