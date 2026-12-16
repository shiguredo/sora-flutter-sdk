# Dart 3.14 で接続時にアプリが終了する問題を修正する

- Created: 2026-12-16
- Completed: {YYYY-MM-DD}
- Branch: feature/fix-dart314-native-callback-abort
- Polished: {YYYY-MM-DD}

## 目的

Dart 3.14 環境で Sora に接続すると、`SimulcastVideoEncoderFactory` が利用する `NativeCallable.isolateGroupBound` が実行できず、VM が abort してアプリが終了する。Dart 3.14 でも接続できるようにし、この問題を再発させない。

## 現状

- `lib/src/ffi/simulcast_video_encoder_factory.dart` の `SimulcastVideoEncoderFactory` は、内包する factory の GetSupportedFormats / Create / 破棄を Dart の `NativeCallable.isolateGroupBound` で C へ渡している。
- Dart 3.14 では `NativeCallable.isolateGroupBound` が `--experimental-shared-data` を指定しないと利用できず、呼び出すと VM が abort する。Ubuntu の Dart 3.14.3 / Flutter 3.50.3 環境で devtools から接続したところ、アプリが終了した。
- Flutter 3.13.2 (Dart 3.13.2) では abort しない。CI / E2E は Flutter 3.47.2 固定のため、この不具合を検出できない (Flutter 3.50.3 への移行は 0191 で扱う)。
- 同じ Dart 3.14 の変更で `Isolate.runSync` などの 8 個の Isolate API も unshipped されているが、この SDK では使用していない。`NativeCallable.listener` と `Isolate.run` は引き続き利用できる。
- 内包する factory の生成と破棄の所有権は、現在 Dart 側の `NativeCallable` の寿命に依存している。

## 設計方針

- Dart 側の `NativeCallable.isolateGroupBound` を削除する。`lib/src/ffi/simulcast_video_encoder_factory.dart` は、内包する factory を C ブリッジへ渡すだけの薄いラッパーにする。
- C ブリッジに `sora_simulcast_video_encoder_factory_create(inner)` を追加し、Android / iOS / macOS / Linux / Windows の 5 プラットフォームで同じ動作を実装する。コールバックは C 側で保持し、`GetSupportedFormats` は inner factory へ委譲、`Create` は `webrtc_SimulcastEncoderAdapter_new` で encoder を生成し、`OnDestroy` で inner factory を破棄する。
- `lib/src/ffi/bindings.dart` から不要になった callback 用の typedef とシンボル参照を削除する。Apple の `ffi_symbols.txt` と Linux / Android の `libwebrtc_c_api.ldflags` を新しい依存関係に合わせて更新する。
- `test/simulcast_video_encoder_factory_test.dart` で、GetSupportedFormats が inner factory と同じ形式を返すこと、Create が encoder を返すこと、null 入力、dispose、所有権移譲を検証する。テストはモックやスタブを使わず、実際の C ブリッジと libwebrtc-c の API を呼ぶ。
- `CHANGELOG.md` の `## develop` に `[FIX]` エントリを追加する。

## 完了条件

- [ ] Dart 側で `NativeCallable.isolateGroupBound` を使用していない
- [ ] Android / iOS / macOS / Linux / Windows の C ブリッジに `sora_simulcast_video_encoder_factory_create` があり、inner factory の GetSupportedFormats と Create を委譲している
- [ ] `test/simulcast_video_encoder_factory_test.dart` に GetSupportedFormats / Create の委譲と factory の状態遷移のテストが追加されている
- [ ] `flutter test` が Dart 3.13.2 (Flutter 3.47.2) と Dart 3.14.3 (Flutter 3.50.3) で成功する
- [ ] `dart analyze lib test` が成功する
- [ ] Flutter 3.50.3 / Dart 3.14.3 の Ubuntu 環境で devtools から接続し、映像送信を開始・停止してもアプリが終了しない
- [ ] Windows の FFI テストが `webrtc.dll` と `sora_sdk_plugin.dll` を解決して成功する
- [ ] `CHANGELOG.md` の `## develop` に `[FIX]` エントリが追加されている
- [ ] モックやスタブを使用していない

## 関連 issue

- 0186: libwebrtc を m160 に上げる (closed)。Dart 3.14.3 での検証中に本問題を確認した。
- 0190: Dart 3.14 で非公開になった API の再導入を CI で検出する (open)。
- 0191: Flutter 3.50.3 へ移行する (open)。本 issue の修正後に Dart 3.14.3 環境での検証を行う。
