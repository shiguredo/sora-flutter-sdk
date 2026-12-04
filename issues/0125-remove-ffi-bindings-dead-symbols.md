# `ffi/bindings.dart` の内部限定 dead 定数 / API を削除する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/remove-ffi-bindings-dead-symbols
- Polished: 2026-12-04

## 目的

`lib/src/ffi/bindings.dart` に `lib/` 内部からも呼び出しが無い定数 / API を削除する。`lib/sora_sdk.dart` から export されていない内部限定のため、公開 API としての後方互換影響は無い。ただし `src/` 配下は直接 import が技術的に可能であり、`test/` が直接参照している場合は合わせて修正する。

`bindings.dart` は公開 API ではないため、非推奨期間を設けず直接削除する。`CHANGELOG.md` には記載しない。`2026.1.0` (2026-09-16) と `2026.2.0` (2026-11-10) は公開済みで `pubspec.yaml` の `version` も `2026.2.0`、`CHANGELOG.md` に `## develop` は存在しない。内部限定の削除は利用者から見える変更ではないため `### misc` にも追記しない。`CODEBASE.md` の「正式リリース前」節は `release/2026.1.0` の整備で削除済みであり、現在の `CODEBASE.md` は「変更履歴」「pub.dev 公開」の 2 節のみである。

## 現状

以下の定数 / API が `lib/src/ffi/bindings.dart` に存在するが、`lib/` 全体でコード上の参照がゼロ:

- 定数: `kLinuxPulseAudio`, `kLinuxAlsaAudio`, `kDummyAudio`
- 定数: `videoRotation0`
- 定数: `dcStateConnecting` (`dcStateOpen` / `dcStateClosing` / `dcStateClosed` のみ判定に使う)
- 関数: `videoFrameUniqueGet`, `videoFrameUniqueDelete`, `videoFrameVideoFrameBuffer` (汎用 `WebrtcVideoFrame` のアクセサ。Sora 独自の `SoraVideoFrame` 経路は `soraVideoFrameCreate` / `soraVideoFrameUniqueGet` / `soraVideoFrameUniqueDelete` を使っており、この 3 つは参照ゼロ)
- 関数: `i420BufferWidth`, `i420BufferHeight`

上記以外にも `lib/` から参照されていないバインディング (例: `pcClose`, `rtpEncodingParametersNew`, `dataChannelObserverNew`) は残るが、本 issue の削除対象は上記の列挙分に限定する。

`sdpTypeAnswer` は `lib/` 内では `sdpTypeOffer` のみ使用だが、`test/sdp_negotiation_test.dart` の `_createAnswerDescription` が `WebrtcConstants(dylib).sdpTypeAnswer` を使って Answer 用 SDP を生成している。Offer / Answer は対になる正当な定数のため、本 issue の削除対象には含めない。

`test/` は `test/sdp_negotiation_test.dart`, `test/webrtc_client_test.dart`, `test/simulcast_video_encoder_factory_test.dart`, `test/support/ffi_test_environment.dart` の 4 ファイルが `package:sora_sdk/src/ffi/bindings.dart` を直接 import しているが、削除対象シンボルを参照しているファイルは無い (`sdpTypeAnswer` の参照は残す) ため `test/` の修正は不要である。

`kDummyAudio` は Dart の `lib/` 内ではコード参照がゼロだが、`lib/src/sora_connection_config.dart` の `useAudioDevice` の dartdoc に言及が残っている。dartdoc の修正は `0092-fix-use-audio-device-dartdoc` が所有するため、本 issue では binding 定数の削除のみを行い、dartdoc には触れない。

`bindings.dart` は手書き dart:ffi バインディングである (`bindings.dart` 冒頭に明記)。`LibWebrtcC` は `late final` による遅延 lookup のため、未参照 symbol の lookup コストは発生しない。削除の動機は lookup 失敗回避ではなく、未使用 API 表面の削減と誤用防止である。

native 側の symbol 実体は外部の `libwebrtc-c` プロジェクトの prebuilt バイナリであり、本リポジトリからは削除できない。本 issue は Dart 側 binding の削除に限定し、native 側の削除は行わない。

## 設計方針

- 上記シンボルを Dart 側 binding から削除する。`sdpTypeAnswer` は対象外として残す。
- 削除対象のシンボルには将来予約のためのコメントを残さない。`videoRotation0` を削除した結果 `// VideoRotation` の見出しだけが残る場合は、その見出しも削除する。
- `videoFrameUniqueGet` / `videoFrameUniqueDelete` が唯一の参照元だった opaque 型 `WebrtcVideoFrameUnique` は、本 issue では削除せず残す。
- `useAudioDevice` の dartdoc の修正は `0092` が所有するため、本 issue では dartdoc に触れない。dartdoc 中の `kDummyAudio` への言及は `0092` が削除するまで残ってよい。
- native 側の symbol 削除は行わない。Dart 側削除後に `flutter test` が lookup エラーなく成功することで整合を確認する。
- `android/src/main/cpp/libwebrtc_c_api.ldflags` と `linux/libwebrtc_c_api.ldflags` は変更しない。`-Wl,--undefined=webrtc_...` 行は native ライブラリに実在する symbol をリンカから消さないための指定であり、Dart 側 binding を削除してもリンクは成立する。本 issue では差分を Dart 側に限定する。
- `CHANGELOG.md` への記載は行わない。
- `bindings.dart` は手書きのため、差分は削除対象に最小限に留める。

## 完了条件

- [ ] 上記 dead シンボル (`sdpTypeAnswer` を除く) が `bindings.dart` から削除されている。
- [ ] `sdpTypeAnswer` が残っている。
- [ ] `lib/` と `test/` のコードに削除シンボルへの参照が残っていない。`grep -rn` でヒットするのは `lib/src/sora_connection_config.dart` の `useAudioDevice` の dartdoc 中の `kDummyAudio` への言及のみで、これは `0092` が削除する。
- [ ] `dart format --output=none --set-exit-if-changed lib test` が成功する。
- [ ] `flutter analyze --fatal-infos lib test` が成功する。
- [ ] `flutter test test/sdp_negotiation_test.dart test/webrtc_client_test.dart` が成功する。
