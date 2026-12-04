# `LocalVideoTrack` の `videoSourceAddress` / `_videoSourceAddress` の 2 段 getter を整理する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-video-source-address-getter
- Polished: 2026-12-04

## 目的

`LocalVideoTrack` の private `_videoSourceAddress` と `@internal` public `videoSourceAddress` が同じ値を返す 2 段 getter になっており冗長。統合する。

## 現状

`lib/src/sora_media_stream.dart` の `LocalVideoTrack` は同じ値を返す 2 つの getter を持つ:

- private `_videoSourceAddress`: 委譲を除き内部 8 参照 (`_ensureTextureId` 内 2、`startCaptureForConnection` 内 1、`stopCaptureForConnection` 内 1、`_disposeInternal` 内 4)
- `@internal` public `videoSourceAddress`: `lib/src/sora_connection.dart` の `_stopVideoCaptureBackend` 内から 1 参照 (`media_device_platform.stopCameraCapturer` の `videoSourcePtr` 引数へ渡す箇所)

両者は同じ値 (`_videoSourceRef` が null なら `0`、そうでなければ `address`) を返す。private を削除して `@internal` public に統一しても機能に影響しない。

`test/`、`devtools/lib/`、`e2e_test_app/` から `videoSourceAddress` への参照は無く、利用側の修正は不要である。

## 設計方針

- private `_videoSourceAddress` を削除し、内部使用箇所も `@internal` public `videoSourceAddress` に統一する。統合後の `videoSourceAddress` は `_videoSourceRef` が null なら `0`、そうでなければ `_videoSourceRef.address` を返す実装を保持し、削除する private getter の dartdoc (`platform 側へ渡す video source のポインタ値を返す。`) を引き継ぐ。
- `@internal` public `videoSourceAddress` は削除しない。`_videoSourceRef` は `sora_media_stream.dart` 内の private field であり、`sora_connection.dart` の `_stopVideoCaptureBackend` からは直接参照できない。ファイルを跨ぐ唯一の取得経路がこの getter である。
- `test/`、`devtools/lib/`、`e2e_test_app/` に `videoSourceAddress` への参照は無いため、これらに修正は不要である。
- `@internal` 範囲の整理で公開 API と利用者から見える挙動は変わらないため、`CHANGELOG.md` には記載しない (`shiguredo-changelog` の `### misc` にも追記しない)。
- `0131` (data class の annotation / class modifier 統一と公開コンストラクタの `/// @nodoc` 置換) とは対象が重ならない。`LocalVideoTrack` は data class ではなく、`videoSourceAddress` はコンストラクタでも `@nodoc` 付きでもない。
- `0111` は `_stopVideoCaptureBackend` を含む映像キャプチャ関連メソッドを `lib/src/sora_local_video_capture_controller.dart` の `LocalVideoCaptureController` へ移す計画であり、唯一の外部利用箇所と編集範囲が重なる。実装時は rebase で競合を整理する (`0111` が先行する場合は移動後の配置に従う)。
- 挙動変更なし。`@internal` 範囲内の整理のみ。

## 完了条件

- [ ] `LocalVideoTrack` の getter が `videoSourceAddress` 1 本に統合されている (`grep -rn "_videoSourceAddress" lib` が 0 件)。
- [ ] 内部 8 参照と `_stopVideoCaptureBackend` からの 1 参照が `videoSourceAddress` を経由している (`0111` 完了後は `LocalVideoCaptureController` 内の参照として読み替える)。
- [ ] `flutter analyze --fatal-infos lib test` が成功する。
- [ ] `flutter test test/sora_media_stream_test.dart test/sora_connection_test.dart` が成功する。両ファイルの FFI 依存テストは `SORA_FFI_TEST_LIBRARY_PATH` 未指定だと skip されるため、CI の `Run FFI-dependent package tests` ジョブと同じ条件で実行するか、同ジョブの成功を確認する (`0135` 完了後は `test/internal/` 配下のパスに読み替える)。
