# `SoraTimeoutOptions` に不足するタイムアウトフィールドを追加する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/add-sora-timeout-options-fields
- Polished: 2026-12-03

## 目的

コード中に散在する hardcoded なタイムアウト値（`getStats` 5 秒、`setAudioInputDevice` 10 秒、`_replaceVideoTrackInternal` 10 秒）を利用者が調整できるよう、接続設定に関連するものを `SoraTimeoutOptions` にフィールドとして追加し、接続コンテキストに紐づかないものは API 引数で指定できるようにする。

## 現状

`lib/src/sora_timeout_options.dart` の `SoraTimeoutOptions` は現在 3 フィールドのみ:

- `signalingCandidateTimeout`
- `connectionTimeout`
- `disconnectWaitTimeout`

一方、実装内には以下の hardcoded タイムアウトがある:

- `lib/src/ffi/webrtc_client.dart` の `WebrtcClient.getStats`: 5 秒（`Timer(const Duration(seconds: 5), ...)` と `TimeoutException('getStats() timed out.', const Duration(seconds: 5))`）
- `lib/src/media/sora_media_device_platform.dart` の `setAudioInputDevice`: 10 秒（iOS / Android の MethodChannel 経路のみ。macOS / Windows / Linux は FFI 経路でタイムアウトなし）
- `lib/src/sora_connection.dart` の `SoraConnection._replaceVideoTrackInternal`: 10 秒（`captureType == screen` の場合は適用なし）

同じ固定値が dartdoc と例外メッセージにも書かれている:

- `lib/src/sora_connection.dart` の `SoraConnection.getStats` の dartdoc: 「応答が 5 秒以内に返らない場合は [TimeoutException]。」
- `lib/src/ffi/webrtc_client.dart` の `WebrtcClient.getStats` のコメント: 「タイムアウトは 5 秒とする」
- `lib/src/media/sora_media_device_platform.dart` の `setAudioInputDevice` の例外メッセージ: `setAudioInputDevice timed out after 10 seconds`
- `lib/src/sora_connection.dart` の `SoraConnection._replaceVideoTrackInternal` の例外メッセージ: `_applyVideoCaptureBackend timed out after 10 seconds`

`SoraTimeoutOptions` と `SoraConnectionConfig.timeoutOptions` の dartdoc は「WebRTC 接続のライフサイクル各段階のタイムアウト設定」であり、統計取得を加えると説明が実態と合わなくなる。

`skills/sora-flutter-sdk/SKILL.md` は `timeoutOptions` を「接続 30s / 切断 10s / 候補 5s」、`createAudioTrack({audioDeviceId})`、`GetUserMediaOptions` のフィールド一覧として記載している。

利用者が自環境の遅延や device 応答性に合わせて調整できず、無理に固定値でリトライすることになる。

## 設計方針

- `SoraTimeoutOptions` に以下のフィールドを追加する（名称は現行慣習に合わせる）:
  - `getStatsTimeout` (default 5 seconds)
  - `replaceVideoTrackTimeout` (default 10 seconds)
- `SoraTimeoutOptions` は `SoraConnectionConfig.toMap()` に含まれないクライアント側の設定であり、connect メッセージの payload は変更しない。
- 実装側の hardcoded 値を `SoraTimeoutOptions` の値から参照するように書き換える。配線方法は以下のとおり:
  - `replaceVideoTrackTimeout`: `SoraConnection._replaceVideoTrackInternal` が `config.timeoutOptions.replaceVideoTrackTimeout` を直接参照する。既存の `SoraConnection.connect` が `config.timeoutOptions.connectionTimeout` を参照する箇所と、`SoraConnection.disconnect` が `config.timeoutOptions.disconnectWaitTimeout` を参照する箇所と同じ配線にする。
  - `getStatsTimeout`: `SoraConnection.getStats()` が `config.timeoutOptions.getStatsTimeout` を `WebrtcClient.getStats` の省略可能引数へ渡す。引数は省略時 5 秒となる形（例: `getStats({Duration timeout = const Duration(seconds: 5)})`）にする。`WebrtcClient` の `_config` は `SoraConnectionConfig.toMap()` の結果で `timeoutOptions` を含まないため、config map 経由ではなく引数渡しにする。
  - `WebrtcClient.getStats` は進行中の request がある場合に既存の future を返す。この Future 共有の挙動は変えず、timeout は request を新規発行する呼び出しの値だけを使う。
  - `getStatsTimeout` を適用するのは公開 API の `SoraConnection.getStats()` だけとする。次の 2 つの内部呼び出しは `WebrtcClient.getStats` の timeout 引数を省略し、5 秒のままとする:
    - `lib/src/sora_connection_signaling.dart` の ping ハンドラ（pong に stats を付ける経路）。pong は統計取得の完了を待ってから送るため、`getStatsTimeout` を大きくすると心拍応答の遅延が増える。
    - `lib/src/sora_data_channel_controller.dart` の `DataChannelController._handleStatsDataChannelMessage`（req-stats 経路）。`DataChannelController` は `SoraConnectionConfig` を保持していないため、値を渡すにはコンストラクタ引数の追加が要る。
- `setAudioInputDevice` のタイムアウトは接続コンテキスト（`SoraConnectionConfig`）に紐づかず、接続前にも呼ばれるため、`SoraTimeoutOptions` には追加しない。代わりに次の 3 点を変更する:
  - `lib/src/media/sora_media_device_platform.dart` の `setAudioInputDevice` に `Duration? timeout` 引数を追加する。指定時はその値で `.timeout()` し、省略時は 10 秒とする。
  - `MediaDevices.createAudioTrack` に `Duration? setAudioInputDeviceTimeout` 引数を追加し、`setAudioInputDevice` へ渡す。
  - `GetUserMediaOptions` に `Duration? setAudioInputDeviceTimeout` を追加し、`getUserMedia` はそれを `createAudioTrack` へ透過する。
- 適用範囲の条件を維持する:
  - `setAudioInputDeviceTimeout` は iOS / Android の MethodChannel 経路のみに適用される。macOS / Windows / Linux は FFI 経路でタイムアウトを設定しておらず、この挙動を変更しない。
  - `replaceVideoTrackTimeout` は `captureType == screen` の場合は適用されない（現行の条件分岐を維持する）。`_replaceVideoTrackInternal` のロールバック時の `_applyVideoCaptureBackend` と、`connect` など他の `_applyVideoCaptureBackend` 呼び出しは、現行どおりタイムアウトなしのままとする。
- 固定値の記述を設定値に追従させる:
  - `SoraConnection.getStats` の dartdoc の「5 秒以内」を、`timeoutOptions.getStatsTimeout` を参照する記述に変更する。進行中の request がある場合は既存 request の timeout が適用されることも書く。
  - `WebrtcClient.getStats` の「タイムアウトは 5 秒とする」コメントを、引数の既定値であることが分かる記述に変更する。`TimeoutException` の第 2 引数も、実際に使う Duration にする。
  - `setAudioInputDevice` と `_replaceVideoTrackInternal` の `TimeoutException` は、メッセージに実際に使った Duration を埋め込み、第 2 引数にも同じ Duration を渡す形に変更する。既存の `SoraConnection.connect` と `SoraConnection.disconnect` が `config.timeoutOptions.*` を第 2 引数に渡している形に合わせる。
  - `SoraTimeoutOptions` と `SoraConnectionConfig.timeoutOptions` の「WebRTC 接続のライフサイクル各段階」という dartdoc を、統計取得や映像トラック差し替えも含む記述に変更する。
- 追加する各フィールドの dartdoc に「default 値・意味・調整の目安」を書く。`getStatsTimeout` には適用範囲が `SoraConnection.getStats()` のみであること、`replaceVideoTrackTimeout` には screen キャプチャ時に適用されないことと、待ち時間の対象が映像トラック差し替え時のキャプチャ backend 適用だけであることを書く。`createAudioTrack` と `GetUserMediaOptions.setAudioInputDeviceTimeout` には既定値と適用プラットフォームを書く（`public_member_api_docs` の lint 対象）。
- `skills/sora-flutter-sdk/SKILL.md` の `timeoutOptions` の行、`MediaDevices.createAudioTrack` の行、`GetUserMediaOptions` のフィールド一覧を更新する。`README.md` の特徴にある「接続・切断・シグナリングの各種タイムアウトに対応」も、追加するタイムアウトを含む記述に更新する。
- 既存のフィールドと後方互換性を保つ（新規追加のみ）。

## 完了条件

- [ ] `SoraTimeoutOptions` に 2 フィールド（`getStatsTimeout` / `replaceVideoTrackTimeout`）が追加されている。
- [ ] `MediaDevices.createAudioTrack` に `setAudioInputDeviceTimeout` 引数が追加されている。
- [ ] `GetUserMediaOptions` に `setAudioInputDeviceTimeout` が追加され、`getUserMedia` が `createAudioTrack` へ透過する。
- [ ] `setAudioInputDevice` が `Duration? timeout` を受け取り、指定時はその値でタイムアウトする。
- [ ] 現状に挙げた 3 箇所が設定値（`SoraTimeoutOptions` または API 引数）で上書きでき、未指定時は現行と同じ既定値（getStats 5 秒、setAudioInputDevice 10 秒、replaceVideoTrack 10 秒）になる。
- [ ] 内部呼び出し（pong 応答・stats DataChannel）の getStats タイムアウトは 5 秒のまま変わらない。
- [ ] default 値は現行の hardcoded 値と一致し、既存挙動が変わらない（`setAudioInputDeviceTimeout` が macOS / Windows / Linux に効かないこと、`replaceVideoTrackTimeout` が screen キャプチャ時に適用されないことを含む）。
- [ ] タイムアウトの例外メッセージ・例外の Duration・dartdoc が、実際に使う Duration と一致している（固定値だけを説明する記述が残っていない）。
- [ ] `skills/sora-flutter-sdk/SKILL.md` と `README.md` の該当箇所が更新されている。
- [ ] `CHANGELOG.md` の `## develop` に `[ADD]` エントリが追記されている（`## develop` が無い場合は作成する）。
- [ ] `SoraTimeoutOptions` の新フィールドの既定値が現行の hardcoded 値と一致することを確認するテストが追加されている。
- [ ] `flutter analyze` と関連テストが成功する。
