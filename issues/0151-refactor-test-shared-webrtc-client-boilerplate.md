# FFI 依存テスト group の `late WebrtcClient wc;` 冗長パターンを削除する

- Created: 2026-08-31
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-test-shared-webrtc-client-boilerplate
- Polished: 2026-12-04

## 目的

FFI 依存テスト group が繰り返している `late WebrtcClient wc; setUpAll(() {
wc = WebrtcClient.create(...); }); tearDownAll(() { wc.dispose(); });`
パターンが、共有 factory の事前用意という意図に対して効果が無い状態を整理する。
`WebrtcClient.create` は Dart ラッパーの生成のみで共有 factory を初期化せず
(共有 dylib ロードの副作用はある)、`wc` はテスト本体で参照されず、`wc.dispose()`
は per-client のみ解放する。意図がコードで正しく伝わるようにする。

## 現状

2026-12-04 時点で、以下の 10 group に同型の boilerplate が残っている。前回の磨き上げ (2026-09-07) 以降に追加された group を含むため、当時の 7 group から増えている。

- `test/sora_media_stream_test.dart`
  - `LocalMediaStream track cache の参照管理 (FFI)`: 誤ったコメントあり
  - `LocalVideoTrack.dispose の非同期契約 (FFI)`: lazy 生成の説明あり
- `test/sora_connection_test.dart`
  - `SoraConnection._handleWebrtcEvent の想定外イベント処理`: 誤ったコメントあり
  - `SoraConnection._buildConnectMessage の音声ストリーミング言語コード`: 誤ったコメントあり
  - `SoraConnection.disconnect の _disconnecting / _abnormalTerminationStarted の finally リセット`: コメント無し
  - `SoraConnection._handleRedirectMessage の異常終了処理`: 誤ったコメントあり
  - `SoraConnection WebSocket シグナリングメッセージ順序`: コメント無し
  - `SoraConnection._emitLocalVideo の null スキップ`: 誤ったコメントあり
  - `SoraConnection._handleSwitchedMessage の cleanup 完了待ち`: 誤ったコメントあり
  - `WebSocket 送信の skip ログ`: 誤ったコメントあり

`wc` はどの group でも宣言・`setUpAll` での生成・`tearDownAll` での破棄の 3 箇所にしか現れず、テスト本体から参照されない。

誤ったコメントは「SoraConnection 生成には FFI の共有 factory が必要なため、事前に WebrtcClient を生成して初期化する。」または「createMediaStream / track 生成には共有 factory が必要なため、事前に WebrtcClient を生成して FFI を初期化する。」で、いずれも `WebrtcClient.create` が共有 factory を生成しない事実と矛盾する。`LocalVideoTrack.dispose の非同期契約 (FFI)` group のコメントは lazy 生成を正しく説明しているが、`wc` 生成を説明する「共有 dylib のロードなど FFI 経路の事前初期化を走らせる」文が残っている。

共有 factory は `MediaDevices.createExternalVideoTrack()` / `MediaDevices.createMediaStream()` / `SoraConnection` の connect などの初回 FFI 呼び出しで lazy 生成される (`lib/src/sora_media_devices.dart` の `createExternalVideoTrack` と `createMediaStream` が `WebrtcClient.sharedFactory` を参照し、`lib/src/ffi/webrtc_client.dart` の `_ensureSharedFactory` が生成する)。`0150` は polished 済み ((a) 明文化案採用) のため前提は満たされている。

## 設計方針

- (a) `late WebrtcClient wc;` パターンを上記 10 group から削除する。各 group から削除するのは次の 3 箇所:
  - `late WebrtcClient wc;`
  - `setUpAll` 内の `wc = WebrtcClient.create(config: {}, onEvent: (_, _) {});`
  - `tearDownAll` 内の `wc.dispose();`
- `setUpAll` が wc 生成以外の処理を持たない group (`SoraConnection._handleWebrtcEvent の想定外イベント処理`、`SoraConnection._buildConnectMessage の音声ストリーミング言語コード`、`SoraConnection.disconnect の _disconnecting / _abnormalTerminationStarted の finally リセット`、`SoraConnection WebSocket シグナリングメッセージ順序`、`SoraConnection._emitLocalVideo の null スキップ`、`WebSocket 送信の skip ログ`) は、`setUpAll` と `tearDownAll` を丸ごと削除する。`setUpAll` に wc 以外の処理が残る group (`LocalMediaStream track cache の参照管理 (FFI)`、`LocalVideoTrack.dispose の非同期契約 (FFI)`、`SoraConnection._handleRedirectMessage の異常終了処理`、`SoraConnection._handleSwitchedMessage の cleanup 完了待ち`) は、wc 以外の処理だけを残す (`MediaDevices.setUseAudioDevice(false)`、HttpServer の bind など)。`tearDownAll` は HttpServer の close など wc 以外の後始末だけを残す。wc 以外の後始末が無い `tearDownAll` (`LocalMediaStream track cache の参照管理 (FFI)` と `LocalVideoTrack.dispose の非同期契約 (FFI)`) は削除する。
- 誤ったコメントは、`wc` 生成を説明する記述を削除し、共有 factory が最初の FFI 呼び出しで lazy 生成される事実を述べる 1 行に置き換える。`LocalMediaStream track cache の参照管理 (FFI)` は直前のコメントが既に lazy 生成を説明しているため、誤ったコメント 2 行を削除するだけでよい。`setUpAll` を削除する group では group 宣言直後にその 1 行を置く。コメントが無い 2 group (`SoraConnection.disconnect の _disconnecting / _abnormalTerminationStarted の finally リセット`、`SoraConnection WebSocket シグナリングメッセージ順序`) にはコメントを追加しない。
- `LocalVideoTrack.dispose の非同期契約 (FFI)` group のコメントは lazy 生成の記述を残し、`wc` 生成を説明する「共有 dylib のロードなど FFI 経路の事前初期化を走らせる」文を削除する。
- 両ファイルで `WebrtcClient` をコードから参照しなくなるため、`import 'package:sora_sdk/src/ffi/webrtc_client.dart';` を削除する (残すと `flutter analyze --fatal-infos` が unused_import で失敗する)。
- (b) `sharedFactory` 事前初期化案は取らない (eager 化による初期化タイミングの変化は挙動変更になるため)。
- (c) helper 抽出案は取らない (削除後に残る共通処理が無いため)。`test/support/` への影響は無い。
- `0135` の実装完了までは現行の `test/` 配置に従う。`0135` が先に完了した場合は `test/internal/` 配下の同ファイルを対象にする。
- モックとスタブは使わない。

## 完了条件

- [ ] 上記 10 group から実効の無い boilerplate が削除され、コメントが実装と一致している。
- [ ] 両ファイルから `import 'package:sora_sdk/src/ffi/webrtc_client.dart';` が削除されている。
- [ ] FFI 無効 (`SORA_FFI_TEST_LIBRARY_PATH` 未指定) と FFI 有効 (CI の `Run FFI-dependent package tests` と同じ `SORA_FFI_TEST_LIBRARY_PATH` / `LD_LIBRARY_PATH` 設定) の両方で `flutter test test/sora_media_stream_test.dart test/sora_connection_test.dart` を実行し、skip 判定と実行結果が変更前と同じである。
- [ ] `flutter analyze --fatal-infos lib test` が成功する。

## 関連

- `issues/0150-refactor-webrtc-client-test-teardown-shared-factory-leak.md`
  (前提充足済み。テスト側の冗長パターン整理は本 issue が所有する)
- `issues/closed/0080-bug-fix-local-video-track-dispose-sync-throw.md`
  (本 issue の起点)
- `issues/0135-refactor-test-directory-split.md`
  (完了後は対象パスを `test/internal/` 配下に読み替える)
- `issues/0104-test-core-modules-unit-tests.md`
  (0151 完了後に着手し、新規 group では同型の boilerplate を追加しない)
