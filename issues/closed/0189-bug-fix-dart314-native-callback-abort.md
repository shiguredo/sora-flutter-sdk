# Dart 3.14 で接続時にアプリが終了する問題を修正する

- Created: 2026-12-16
- Completed: 2026-12-22
- Branch: feature/fix-dart314-native-callback-abort
- Polished: 2026-12-16

## 目的

Dart 3.14 環境で Sora に接続すると、`SimulcastVideoEncoderFactory` が利用する `NativeCallable.isolateGroupBound` が実行できず、VM が abort してアプリが終了する。Dart 3.14 でも接続できるようにし、この問題を再発させない。

## 現状

- `lib/src/ffi/simulcast_video_encoder_factory.dart` の `SimulcastVideoEncoderFactory` は、内包する factory の GetSupportedFormats / Create / 破棄を Dart の `NativeCallable.isolateGroupBound` で C へ渡している。
- Dart 3.14 では `NativeCallable.isolateGroupBound` が `--experimental-shared-data` を指定しないと利用できず、呼び出すと VM が abort する。Ubuntu の Dart 3.14.3 / Flutter 3.50.3 環境で devtools から接続したところ、アプリが終了した。
- Flutter 3.47.2 (Dart 3.13.2) では abort しない。CI / E2E は Flutter 3.47.2 固定のため、この不具合を検出できない (Flutter 3.50.3 への移行は 0191 で扱う)。
- 同じ Dart 3.14 の変更で `Isolate.runSync` などの 8 個の Isolate API も unshipped されているが、この SDK では使用していない。`NativeCallable.listener` と `Isolate.run` は引き続き利用できる。
- 内包する factory の生成と破棄の所有権は、現在 Dart 側の `NativeCallable` の寿命に依存している。

## 設計方針

- Dart 側の `NativeCallable.isolateGroupBound` を削除する。`lib/src/ffi/simulcast_video_encoder_factory.dart` の `SimulcastVideoEncoderFactory` は、既存の呼び出し API (`SimulcastVideoEncoderFactory(lib, inner)`、`native()`、`dispose()`) を維持したまま、C ブリッジを呼ぶ薄いラッパーにする。
- C ブリッジに次の関数を Android / iOS / macOS / Linux / Windows の 5 プラットフォームへ追加する。
  - `struct webrtc_VideoEncoderFactory_unique* sora_simulcast_video_encoder_factory_create(struct webrtc_VideoEncoderFactory_unique* inner)`
  - `inner == NULL` の場合は NULL を返す。内部の生成に失敗した場合も inner を破棄せず NULL を返す。
  - 成功した場合は `webrtc_VideoEncoderFactory_new` でラッパー factory を生成して返す。C 側で callback 構造体と userData を保持し、`GetSupportedFormats` は inner factory の `webrtc_VideoEncoderFactory_GetSupportedFormats` へ委譲、`Create` は `webrtc_SimulcastEncoderAdapter_new` で encoder を生成し、`OnDestroy` で inner factory を `webrtc_VideoEncoderFactory_unique_delete` により破棄して C 側の確保物を解放する。
- `lib/src/ffi/bindings.dart` に `sora_simulcast_video_encoder_factory_create` の lookup を追加する。Windows では `sora_sdk_plugin.dll` に置かれるため、既存の `sora_*` ブリッジと同様に `_bridgeLib` から解決する。テストからラッパー factory の Create を呼ぶための `webrtc_VideoEncoderFactory_Create` の lookup も追加する。不要になった callback 用 typedef、`VideoEncoderFactoryCbs`、`VideoEncoderFactoryNew*`、各 `*Ptr` のシンボル参照を削除する。
- `SimulcastVideoEncoderFactory` の状態遷移と所有権は次のとおりとする。
  - コンストラクタは `sora_simulcast_video_encoder_factory_create` を呼び、NULL が返った場合は inner を `webrtc_VideoEncoderFactory_unique_delete` で破棄 (inner が nullptr の場合は何もしない) してから `StateError` を投げる。
  - `native()` は C ブリッジが返した `WebrtcVideoEncoderFactoryUnique` を返し、所有権を呼び出し側へ移譲して内部のポインタを nullptr にする。移譲後の `dispose()` は何もしない。
  - `dispose()` は `native()` 呼び出し前なら C ブリッジが返した factory を `webrtc_VideoEncoderFactory_unique_delete` で破棄する。C の `OnDestroy` が inner を破棄するため、Dart 側では inner を直接破棄しない。
- Apple の `ffi_symbols.txt` に `sora_simulcast_video_encoder_factory_create` と `webrtc_VideoEncoderFactory_Create` を追加し、Dart FFI が使うシンボル一覧を新しい依存関係に合わせて更新する。Linux / Android の `libwebrtc_c_api.ldflags` も C ブリッジと Dart が使うシンボルに合わせて更新し、不要になったシンボルを削除する。
- `test/simulcast_video_encoder_factory_test.dart` を更新し、GetSupportedFormats が inner factory と同じ形式を返すこと、Create が encoder を返すこと、null 入力、dispose、所有権移譲、生成失敗時の状態を検証する。テストはモックやスタブを使わず、実際の C ブリッジと libwebrtc-c の API を呼ぶ。既存の `onNativeDestroy` のテストは新しい実装に合わせて置き換える。
- Windows の FFI テストが `webrtc.dll` と `sora_sdk_plugin.dll` を解決できるよう、`test/support/ffi_test_environment.dart` に `LibWebrtcC` を `loadLibWebrtcC()` と Windows では `bridgeLib: loadSoraSdkBridge()` で生成する共通処理を追加し、`test/simulcast_video_encoder_factory_test.dart` の `LibWebrtcC` 生成をそこへ寄せる。あわせて `.github/workflows/ci.yml` の Windows ジョブで devtools のビルド成果物の DLL を読み込んで `test/simulcast_video_encoder_factory_test.dart` を実行するステップを追加する。
- `CHANGELOG.md` の `## develop` に `[FIX]` エントリを追加する。
- `webrtc_SdpVideoFormat_get_name` の戻り値を `std::string` として扱うよう修正し、`Sora.supportedVideoCodecTypes` の FFI テストを追加する。テストで adapter の生成と形式の完全一致を検証するため、`lib/src/ffi/bindings.dart` に `SdpVideoFormat` の生成・比較 API の lookup を追加し、各プラットフォームのシンボル一覧を更新する。これは本 issue の検証中に判明した既存の不具合を併せて修正するものとする。
- Flutter 3.50 系での実機接続・切断確認は 2026-12-22 に iOS / Android / macOS / Windows / Ubuntu で実施し、成功した。CI / E2E と Windows の FFI テストも通過済みである。

## 完了条件

- [x] Dart 側で `NativeCallable.isolateGroupBound` を使用していない
- [x] Android / iOS / macOS / Linux / Windows の C ブリッジに `sora_simulcast_video_encoder_factory_create` があり、null 入力で NULL を返し、inner factory の GetSupportedFormats と Create を委譲し、OnDestroy で inner factory を破棄している
- [x] `test/simulcast_video_encoder_factory_test.dart` に GetSupportedFormats / Create の委譲と factory の状態遷移のテストが追加されている
- [x] `flutter test` が Dart 3.13.2 (Flutter 3.47.2) で成功する
- [x] `dart analyze lib test` が成功する
- [x] `test/simulcast_video_encoder_factory_test.dart` の FFI テストが Windows で `webrtc.dll` と `sora_sdk_plugin.dll` を解決して成功する
- [x] `CHANGELOG.md` の `## develop` に `[FIX]` エントリが追加されている
- [x] `Sora.supportedVideoCodecTypes` の FFI テストが追加され、成功する
- [x] モックやスタブを使用していない

## 対応状況

- Dart 側の `NativeCallable.isolateGroupBound` を削除し、Android / iOS / macOS / Linux / Windows の C ブリッジに `sora_simulcast_video_encoder_factory_create` を追加した。
- 各プラットフォームのシンボル一覧、リンカフラグ、FFI バインディング、テスト、CI の Windows FFI テストステップ、`CHANGELOG.md` を更新した。
- ローカル環境で `flutter test` 262 件、対象 FFI テスト 35 件、`dart analyze lib test`、`flutter analyze --fatal-infos lib test` が成功した。
- 2026-12-22 に Flutter 3.50 系で iOS / Android / macOS / Windows / Ubuntu の実機接続・切断を確認し、CI / E2E と Windows の FFI テストも通過した。

## 解決方法

- `lib/src/ffi/simulcast_video_encoder_factory.dart` の `SimulcastVideoEncoderFactory` から `NativeCallable.isolateGroupBound` を削除し、C ブリッジを呼ぶ薄いラッパーに変更した。
- C ブリッジに `sora_simulcast_video_encoder_factory_create` を追加し、inner factory の GetSupportedFormats / Create の委譲と OnDestroy での破棄を実装した。Dart 側は factory の生成、破棄、所有権移譲だけを扱う。
- `lib/src/ffi/bindings.dart` に必要なシンボルの lookup を追加し、各プラットフォームのシンボル一覧とリンカフラグを更新した。
- Windows の FFI テストで `webrtc.dll` と `sora_sdk_plugin.dll` を解決できるよう `test/support/ffi_test_environment.dart` を更新し、CI の Windows ジョブで `test/simulcast_video_encoder_factory_test.dart` を実行するようにした。
- `webrtc_SdpVideoFormat_get_name` の戻り値の扱いを修正し、`Sora.supportedVideoCodecTypes` の FFI テストを追加した。
- `CHANGELOG.md` に修正内容を追記した。

## 関連 issue

- 0186: libwebrtc を m160 に上げる (closed)。Dart 3.14.3 での検証中に本問題を確認した。
- 0190: Dart 3.14 で非公開になった API の再導入を CI で検出する (open)。
- 0191: Flutter 3.50.3 へ移行する (open)。本 issue の修正は Flutter 3.50 系の実機で確認済みであり、0191 では CI / E2E の Flutter バージョン更新後に再発しないことを確認する。
