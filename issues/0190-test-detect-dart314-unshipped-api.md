# Dart 3.14 で非公開になった API の再導入を CI で検出する

- Created: 2026-12-16
- Completed: {YYYY-MM-DD}
- Branch: feature/test-detect-dart314-unshipped-api
- Polished: 2026-12-16
- Deps-Open: 0189

## 目的

Dart 3.14 で利用できなくなった API をコードに再導入した場合に、CI が検出できるようにする。

## 現状

- `.github/workflows/ci.yml` と `.github/workflows/e2e-test.yml` は `FLUTTER_VERSION` を `3.47.2` (Dart 3.13.2) に固定している。
- Dart 3.13 では、共有ネイティブメモリ関連の実験的 API が誤って公開されていた。Dart 3.14 では次の API が unshipped され、`NativeCallable.isolateGroupBound` は `--experimental-shared-data` を指定しなければ利用できなくなった ([Dart changelog](https://dart.dev/changelog)、SDK issue [#64285](https://github.com/dart-lang/sdk/issues/64285))。
  - `Isolate.runSync`
  - `Isolate.create`
  - `Isolate.shutdownSync`
  - `Isolate.pinToCurrentThread`
  - `Isolate.isPinnedToCurrentThread`
  - `Isolate.runEventLoopSync`
  - `Isolate.onEvent`
  - `Isolate.handleEvent`
- `lib/src/ffi/simulcast_video_encoder_factory.dart` の `SimulcastVideoEncoderFactory` は現在 `NativeCallable.isolateGroupBound` をコールバックに使っており、Dart 3.14 環境で接続時に VM が abort した。0189 で C ブリッジへ移行して `NativeCallable.isolateGroupBound` を削除する予定であり、本 issue の検査が通るのは 0189 の完了後になる。移行後の実装ではこれらの API の利用はない。
- `SimulcastVideoEncoderFactory` 以外の既存の `NativeCallable` はすべて `NativeCallable.listener` であり、`Isolate.run` も通常の API として利用している。これらは削除対象ではない。
- CI は Dart 3.13.2 で動作するため、上記 API を再導入してもテストは通過する。Dart 3.14 環境で `NativeCallable.isolateGroupBound` を利用すると実行時に abort し、unshipped された Isolate API はコンパイルできない。

## 設計方針

- Dart のソースコードを静的検査し、`NativeCallable.isolateGroupBound` (型引数を伴う `NativeCallable<T>.isolateGroupBound` や型引数が複数行にまたがる場合を含む) または上記 8 個の Isolate API の利用を検出したら CI を失敗させる。
- 検査対象は Git 管理下の `.dart` ファイル全体とする。
- コメント (行コメント・ブロックコメント・ドキュメントコメント) や文字列リテラル中の API 名の言及では失敗させず、実際の呼び出しを対象にする。
- `NativeCallable.listener` と `Isolate.run` は許可する。
- 既存の CI の `Reject silent FFI test returns` と同様に、`.github/workflows/ci.yml` の `build-android` ジョブに検査ステップを追加する。全 Dart ファイルの変更で検査が実行されるよう、`on.push.paths` に `e2e_test_app/**` と `hook/**` を追加する。
- CI のログメッセージは英語にする。
- Flutter 3.50.3 (Dart 3.14.3) への CI / E2E 移行は本 issue の対象外とする。移行には Android の Gradle / AGP / Kotlin 更新と devtools と e2e_test_app の Material / Cupertino 移行が必要であり、0191 で扱う。Flutter 3.50 へ移行した後は、この静的検査を削除または縮小できる。
- 本 issue は CI のみの変更であり、本番コードの変更は不要とする。`CHANGELOG.md` の `## develop` の `### misc` に `[UPDATE]` で CI 検査の追加を追記する。

## 完了条件

- [ ] `NativeCallable.isolateGroupBound` と上記 8 個の Isolate API が Dart のコード中に現れた場合に、CI が失敗する
- [ ] 0189 完了後のリポジトリのコードとコメントは検査を通過し、既存のテストも成功する
- [ ] `NativeCallable.listener` と `Isolate.run` は誤検出されない
- [ ] 検査ステップのログメッセージが英語になっている

## 関連 issue

- 0189: Dart 3.14 で接続時にアプリが終了する問題を修正する (open)。本 issue はこの不具合の再発防止の検査を追加する。
- 0191: Flutter 3.50.3 へ移行する (open)。本 issue の完了後、静的検査の必要性を見直す。
