# Flutter 3.50.3 へ移行する

- Created: 2026-12-16
- Completed: {YYYY-MM-DD}
- Branch: feature/update-flutter-to-3-50
- Polished: 2026-12-16
- Deps-Closed: 0189, 0192

## 目的

CI と E2E が利用する Flutter を 3.47.2 (Dart 3.13.2) から 3.50.3 (Dart 3.14.3) に更新し、Dart 3.14 系でのビルドとテストを検証できるようにする。あわせて Flutter 3.50 の破壊的変更へ対応し、CI / E2E の Flutter バージョンを 1 本化する。

## 現状

- `.github/workflows/ci.yml` と `.github/workflows/e2e-test.yml` は `FLUTTER_VERSION` を `3.47.2` に固定している。2026-12-16 時点の stable は Flutter 3.50.3 (Dart 3.14.3) である。
- Flutter 3.50 では Android のビルドツール最低バージョンが Android Gradle Plugin (AGP) 9.1.1、Gradle 9.3.1、Kotlin Gradle Plugin (KGP) 2.4.10 (KGP を適用する場合) へ引き上げられた。テンプレートの既定値は AGP 9.3.1、Gradle 9.5.0、KGP 2.4.20 である。Java 17 は引き続き要件を満たす ([Flutter 3.50 の Android ビルドツール要件](https://docs.flutter.dev/release/breaking-changes/android-build-tool-minimum-versions))。
- `devtools/android/gradle/wrapper/gradle-wrapper.properties` の Gradle は 8.14、`devtools/android/settings.gradle.kts` の AGP は 8.11.1、Kotlin は 2.2.20 であり、Flutter 3.50 の最低要件を下回る。SDK 本体の `android/` は `com.android.library` を使うだけで AGP / Gradle のバージョンを固定しておらず、e2e_test_app に android ディレクトリはない。
- Flutter 3.50 の Android 既定値は compileSdk / targetSdk 36 である (`packages/flutter_tools/gradle/src/main/kotlin/FlutterExtension.kt`)。devtools は `flutter.compileSdkVersion` / `flutter.targetSdkVersion` を使っているが、SDK 本体の `android/build.gradle` は `compileSdkVersion 34` を固定している。CI の `ANDROID_API_LEVEL` は 34、`ANDROID_BUILD_TOOLS_VERSION` は 34.0.0 であり、SDK API レベルと build-tools の更新が必要になる。CI の `sdkmanager` は `ANDROID_API_LEVEL` の platform だけを導入しているため、SDK 本体の `compileSdkVersion` を 36 に上げない場合は android-34 platform の導入方法も決める必要がある。
- Flutter 3.50 で `package:flutter/material.dart` と `package:flutter/cupertino.dart` が非推奨になった ([Material / Cupertino の移行ガイド](https://docs.flutter.dev/release/breaking-changes/material-ui-and-cupertino-ui))。devtools と e2e_test_app は Material を import している。devtools は CI で `flutter analyze --fatal-infos lib test` を実行するため、非推奨のままでは CI が失敗する。
- `devtools/pubspec.yaml` は SDK `^3.11.1`、Flutter `>=3.44.0`、`e2e_test_app/pubspec.yaml` は SDK `>=3.3.0 <4.0.0`、Flutter `>=3.44.0` を指定している。2026-12-16 時点の `material_ui` 1.14.0 は SDK `^3.13.0`、Flutter `>=3.47.0` を要求するため、`material_ui` を追加すると両アプリの制約を更新する必要がある。
- `issues/0187-bug-fix-xcode-direct-build.md` は Flutter 3.47.2 で生成される iOS SPM の既定値 (iOS 15.0) を記述している。Flutter 3.50.3 で同じ手順を確認する必要がある。
- CI と E2E は Flutter 3.47.2 で動作しているため、Dart 3.14 系での実行時問題 (`SimulcastVideoEncoderFactory` の `NativeCallable.isolateGroupBound` による abort) を検出できない。

## 設計方針

- `.github/workflows/ci.yml` と `.github/workflows/e2e-test.yml` の `FLUTTER_VERSION` を `3.50.3` に揃える。`FLUTTER_CHANNEL` は `stable` のままとする。
- `devtools/android` の Gradle / AGP / Kotlin を Flutter 3.50 のテンプレート既定値 (Gradle 9.5.0、AGP 9.3.1、KGP 2.4.20) に揃える。少なくとも Gradle 9.3.1、AGP 9.1.1、KGP 2.4.10 が必要である。
  - `android.builtInKotlin=false` と `android.newDsl=false` は維持する。`android.builtInKotlin=false` のため KGP の最低バージョン 2.4.10 を満たす必要がある。
- SDK 本体の `android/build.gradle` の `compileSdkVersion` を Flutter 3.50 の既定値に合わせて 36 に更新する。
- CI の `ANDROID_API_LEVEL` を `36`、`ANDROID_BUILD_TOOLS_VERSION` を `36.0.0` に更新する。
- devtools と e2e_test_app の Material の import を `package:material_ui/material_ui.dart` に移行し、両アプリの `pubspec.yaml` に `material_ui` を追加する。必要に応じて `dart fix --apply --code=migrate_design_widgets` を使う。Material 以外の第三者パッケージが旧 Material に依存する場合は、`MaterialUiCompatibilityBridge` の要否を確認する。
- `material_ui` の要求に合わせて devtools と e2e_test_app の SDK / Flutter 制約を更新する。devtools は SDK `^3.13.0`、Flutter `>=3.47.0`、e2e_test_app は SDK `>=3.13.0 <4.0.0`、Flutter `>=3.47.0` とする。SDK 本体 (`lib/` と `test/`) の対応下限は変更しない。
- iOS の SPM 既定値と Xcode ビルドを Flutter 3.50.3 で確認し、`issues/0187-bug-fix-xcode-direct-build.md` の記述と 0187 で追加する `devtools/README.md` のバージョン依存の記述に変更があれば更新する。0187 が未実装の場合は、0187 の設計方針と完了条件のバージョン記述を Flutter 3.50.3 での確認結果に合わせて更新する。
- Dart 3.14 / Flutter 3.50 で新たに生じる非推奨警告や lint 警告を修正し、`flutter analyze --fatal-infos` と `dart format` を通す。
- この移行で CI が Dart 3.14 を実行するようになる。0190 の静的検査が実装済みの場合は削除または縮小する。未実装の場合は、0190 の設計方針と完了条件を Dart 3.14 の CI 実行に合わせて更新するか、0190 を closed にするかを判断する。
- `CHANGELOG.md` の `## develop` の `### misc` に `[UPDATE]` エントリを追加する。

## 完了条件

- [ ] `.github/workflows/ci.yml` と `.github/workflows/e2e-test.yml` の `FLUTTER_VERSION` が `3.50.3` に揃っている
- [ ] devtools Android が Flutter 3.50 の要件を満たす Gradle / AGP / KGP でビルドできる
- [ ] SDK 本体の `android/build.gradle` の `compileSdkVersion` が 36 になっている
- [ ] CI の `ANDROID_API_LEVEL` が 36、`ANDROID_BUILD_TOOLS_VERSION` が 36.0.0 になっている
- [ ] devtools と e2e_test_app が `package:material_ui/material_ui.dart` を使い、パッケージ本体と devtools では CI の `flutter analyze --fatal-infos lib test` が成功し、e2e_test_app でも `flutter analyze --fatal-infos lib test` が成功する
- [ ] `dart format --output=none --set-exit-if-changed` が成功する
- [ ] Linux / macOS / Windows の CI と E2E、Android APK、iOS / macOS ビルドが成功する
- [ ] Flutter 3.50.3 環境でパッケージの全テストが成功する
- [ ] iOS SPM の既定値など、バージョンに依存するドキュメントの記述（0187 と devtools/README.md）を確認し、必要なら更新している
- [ ] 0190 の静的検査について、実装済みなら削除または縮小し、未実装なら 0190 の設計方針と完了条件を Dart 3.14 の CI 実行に合わせて更新するか closed にするかを判断し、更新または closed にする場合は実施している
- [ ] `CHANGELOG.md` の `## develop` の `### misc` に `[UPDATE]` エントリが追加されている

## 関連 issue

- 0187: Xcode から直接ビルドできない問題を修正する (open)。本 issue の Flutter 3.50.3 移行で iOS SPM の既定値を確認し、0187 と devtools/README.md のバージョン依存の記述を更新する。
- 0189: Dart 3.14 で接続時にアプリが終了する問題を修正する (closed)。Flutter 3.50 系の実機確認は完了している。本 issue では CI / E2E の Flutter バージョン更新後に再発しないことを確認する。
- 0190: Dart 3.14 で非公開になった API の再導入を CI で検出する (open)。本 issue の完了後、静的検査の必要性を見直す。
