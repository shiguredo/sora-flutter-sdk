# Flutter 3.50.3 で devtools と e2e_test_app のローカルプラグインの再帰コピーを修正する

- Created: 2026-12-18
- Completed: 2026-12-21
- Branch: feature/fix-devtools-swiftpm-copy-recursion
- Polished: 2026-12-18

## 目的

Flutter 3.50.3 で devtools または e2e_test_app をビルドしたときに、ローカル参照しているプラグイン `sora_sdk` のリポジトリ全体が各アプリのビルドディレクトリへコピーされ、さらにそのコピーが再帰的に入れ子になる問題を修正する。0191 の Flutter 3.50.3 移行後に CI / E2E とローカル開発でビルドディレクトリが肥大化しないようにする。

## 現状

- `devtools/pubspec.yaml` と `e2e_test_app/pubspec.yaml` は `sora_sdk` を `path: ..` で参照し、SwiftPM を有効にしている。ルートパッケージ名は `pubspec.yaml` の `name: sora_sdk` だが、チェックアウト先ディレクトリの basename は `sora-flutter-sdk` である。
- Flutter 3.50.3 の SwiftPM 統合は、`packages/flutter_tools/lib/src/macos/swift_package_manager.dart` の `SwiftPackageManager._pluginsRequiringPluginNameSymlink` で、プラグインのディレクトリ名 (basename) が `plugin.name` と一致せず、`${plugin.name}-` で始まらない場合にプラグインをコピーする。あわせて、他プラグインから依存されているプラグインもコピー対象になるが、`sora_sdk` は他プラグインから依存されていないため、basename 不一致の条件だけが該当する。実際にコピーを行うのは `_copyPluginAndUpdateManifest` で、`rsync -8 -av --delete --exclude=/example/` を実行してプラグインのソースディレクトリ全体を各アプリの `build/<platform>/SourcePackages/<basename>` へコピーする。
- このリポジトリでは `devtools` と `e2e_test_app` がプラグインのソースディレクトリ内にあり、`devtools/build` と `e2e_test_app/build` もコピー対象になる。コピー先が各アプリの `build` の下にあるため、`flutter pub get` による SwiftPM のプラグイン再生成を繰り返すと前回の `SourcePackages` のコピーごと再コピーされ、`devtools/build/macos/SourcePackages/sora-flutter-sdk/devtools/build/.../SourcePackages/sora-flutter-sdk` のように入れ子になる。
- 確認環境では `devtools/build/macos/SourcePackages/sora-flutter-sdk` が約 13 GB になり、入れ子のコピーが複数階層存在した。`devtools/macos/Flutter/ephemeral/Packages/.packages/sora_sdk` の symlink もソースではなくこのコピー先を指していた。コピーには `third_party/libwebrtc-c` や `.git` も含まれる。
- Flutter 3.47.2 ではこの basename 不一致時のコピー処理がなく、現在の CI の `FLUTTER_VERSION` は 3.47.2 なので CI ではまだ再現しない。0191 で Flutter 3.50.3 へ移行すると、CI / E2E とローカルの devtools / e2e_test_app ビルドで発生する。
- 再現手順 (Flutter 3.50.3): チェックアウト先ディレクトリ名が `sora-flutter-sdk` の状態で `cd devtools && flutter clean` を実行し、`flutter pub get` と `flutter build macos --release --no-pub` を 2 回繰り返す。2 回目の `flutter pub get` とビルド後、`devtools/build/macos/SourcePackages/sora-flutter-sdk` 配下に 1 回目のビルドで生成された `devtools/build` が含まれ、入れ子の `SourcePackages` が確認できる。`e2e_test_app` でも同様に、`cd e2e_test_app && flutter clean` の後、`flutter pub get` と `flutter build macos --debug --no-pub` を 2 回繰り返すと、`e2e_test_app/build/macos/SourcePackages/sora-flutter-sdk` 配下に `e2e_test_app/build` が入れ子になる。

## 設計方針

- 根本原因は Flutter 3.50.3 の SwiftPM プラグインコピー処理にあるため、まず Flutter 側へ報告し、ローカルプラグインの basename 不一致時に build ディレクトリを再帰コピーしない修正を依頼する。あわせて、リポジトリ側でも devtools と e2e_test_app の両方で Flutter 3.50.3 以降に同じ肥大化が起きない構成にする。
- リポジトリ側の対策は、Flutter 3.50.3 で実際にビルドして検証したうえで、次を採用する。
- リポジトリルートに `sora_sdk` の実ディレクトリを置き、パッケージに必要な `pubspec.yaml`、`lib`、`ios`、`macos`、`android`、`linux`、`windows`、`hook`、`scripts` を symlink で参照する構成とする。`devtools/pubspec.yaml` と `e2e_test_app/pubspec.yaml` の `sora_sdk` の path 依存を `../sora_sdk` に変更し、`sora_sdk/` は `.pubignore` に追加して pub パッケージに含めないようにする。この構成ではプラグインパスがリポジトリルートを指す再帰的な symlink を作らず、チェックアウト先ディレクトリ名にも依存しない。Windows の Git は symlink を作成できない環境では `core.symlinks=false` で symlink を通常ファイルとしてチェックアウトするため、GitHub Actions の Windows ランナーとローカル Windows の両方で symlink が実際のリンクとして復元されるかを確認し、必要なら `core.symlinks=true` を設定するかチェックアウト後に symlink を復元する手順を追加する。Linux / Windows / Android の `flutter pub get` とビルドで問題がないことを CI で検証する。symlink 構成が成立しない場合は、CI では `actions/checkout` の `path` でチェックアウト先を `sora_sdk` に固定し、ローカルではチェックアウトディレクトリ名を `sora_sdk` にする運用を README に記載する。ただしローカルで任意のディレクトリ名を使うと再発するため、恒久対策としては Flutter 側の修正を待つ。
- Flutter の rsync は `/example/` しか除外せず、`build-dir` もユーザーグローバル設定でプロジェクト単位に変更できないため、build ディレクトリをプラグインルート外へ移す方法は採用しない。
- 現時点で確認できている既存のローカル環境向けの一時回避は、`devtools/build` と `e2e_test_app/build` を削除すること (または `flutter clean`) だが、再ビルドで再発するため恒久対策にはしない。
- 0191 の Flutter 3.50.3 移行は、本 issue の対策を入れた後に行う。CI / E2E の Flutter 3.50.3 ビルドでの確認は 0191 側で行う。

## 完了条件

- [x] Flutter 3.50.3 で devtools の macOS / iOS ビルドを `flutter pub get` を含めて同じ作業ツリーで 2 回以上連続実行しても、`devtools/build/*/SourcePackages` 配下にリポジトリの入れ子コピーが増えない
- [x] Flutter 3.50.3 で e2e_test_app の macOS Debug ビルドを `flutter pub get` を含めて同じ作業ツリーで 2 回以上連続実行しても、`e2e_test_app/build/*/SourcePackages` 配下にリポジトリの入れ子コピーが増えない
- [x] devtools と e2e_test_app のビルドを繰り返してもビルドディレクトリのサイズが再帰的に増えない
- [x] Flutter 3.50.3 環境で devtools の macOS / iOS ビルドと e2e_test_app の macOS Debug ビルドが成功する
- [x] 採用した対策によって Linux / Windows / Android の既存の `flutter pub get` とビルドが失敗しない
- [x] 0191 の `Deps-Open:` に `0192` を追加し、本 issue を closed にするときは `Deps-Closed:` へ移す
- [x] Flutter 側の既存 issue #186881 は closed / locked であり、今回の再帰コピーはこのリポジトリの構成に依存するため、Flutter 側への新規 issue の起票は行わないと判断した

## 対応状況

- 採用したリポジトリ側の対策は、リポジトリルートの `sora_sdk/` に `pubspec.yaml`、`lib`、`ios`、`macos`、`android`、`linux`、`windows`、`hook`、`scripts` の symlink を置き、`devtools/pubspec.yaml` と `e2e_test_app/pubspec.yaml` の `sora_sdk` の path 依存を `../sora_sdk` に変更する構成である。`sora_sdk/` は `.pubignore` に追加して pub パッケージに含めず、リポジトリルートの `analysis_options.yaml` でも解析対象外にした。
- Flutter 3.50.3 で devtools の macOS Release / iOS Release (`--no-codesign`) ビルドと e2e_test_app の macOS Debug ビルドを、それぞれ `flutter pub get` を含めて 2 回以上実行し、すべて成功した。`devtools/build/*/SourcePackages` と `e2e_test_app/build/*/SourcePackages` に `sora-flutter-sdk` のコピーは生成されず、ビルドディレクトリのサイズも再帰的に増えなかった。e2e_test_app の Release ビルドは既存のアーキテクチャ設定 (arm64 専用の libwebrtc と x86_64 の不一致) で失敗するため、E2E と同じ Debug ビルドで確認した。
- Flutter 3.47.2 でも devtools の macOS / iOS ビルドと e2e_test_app の macOS Debug ビルド、`flutter pub get` が成功し、`sora_sdk` の symlink が使われることを確認した。Flutter 3.44.0 でも `flutter pub get` と symlink 解決は成功したが、この環境の Xcode 27 では Flutter 3.44.0 の `lipo` チェックが失敗するため、3.44.0 のビルドまでは確認できなかった (0192 の変更とは無関係)。
- iPhone 実機向けの devtools Debug ビルドと起動に成功し、`devtools/build/ios/SourcePackages` に `sora-flutter-sdk` のコピーが生成されないことを確認した。接続時のクラッシュは 0189 の `NativeCallable.isolateGroupBound` によるもので、0192 のビルド検証とは別問題である。
- Android の `fetchNativeDeps` は `projectDir.canonicalFile.parentFile` で実体のパッケージルートを参照し、`third_party/libwebrtc-c` をルートへ取得するよう修正した。`sora_sdk/pubspec.lock` と `sora_sdk/third_party/` を `.gitignore` に追加し、CI の Android ビルド後に wrapper 側の生成物とルートの `third_party/libwebrtc-c` を確認する。Android の devtools Debug APK ビルドは Flutter 3.47.2 / 3.47.9 / 3.50.3 で成功し、CI も通過した。3.50.3 は 0191 の Android ツールチェーン更新を一時適用した環境で確認した。
- Flutter 3.47.9 / 3.50.3 の Windows / Ubuntu でビルドと起動に成功し、CI ビルドも通過した。Windows の symlink 復元手順と junction / hard link の回避策は README に記載した。
- `CHANGELOG.md` の `## develop` の `misc` に、ローカルプラグインの再帰コピー修正と Android のネイティブ依存取得先の修正を追記した。
- 0191 の `Deps-Open:` から `0192` を `Deps-Closed:` へ移した。Flutter 側の既存 issue #186881 は closed / locked の別件であり、今回の再帰コピーはこのリポジトリの構成に依存するため、新規 issue は起票しない。

## 解決方法

1. リポジトリルートに `sora_sdk/` wrapper の symlink を追加し、devtools と e2e_test_app の `sora_sdk` の path 依存を `../sora_sdk` に変更した。
2. Android の `fetchNativeDeps` が wrapper ではなく実体のパッケージルートの `third_party/libwebrtc-c` を参照するようにし、wrapper 側の生成物を無視する設定と CI 検査を追加した。
3. Windows で symlink を復元できない場合の手順と junction / hard link の回避策を README に記載した。
4. Flutter 3.50.3 / 3.47.2 の Apple ビルド、Flutter 3.47.9 / 3.50.3 の Windows / Ubuntu ビルドと起動、Android ビルド、CI を確認した。
5. Flutter 側の #186881 は closed / locked の別件であり、この再帰コピーはこのリポジトリの構成に依存するため、Flutter 側への新規 issue の起票は行わないと判断した。

## 関連 issue

- 0191: Flutter 3.50.3 へ移行する (open)。本 issue の対策を入れた後に CI / E2E の Flutter バージョンを 3.50.3 に上げ、CI と E2E で再発しないことを確認する。0191 の `Deps-Open:` は `0189`、`Deps-Closed:` は `0192` に更新した。
- 0187: Xcode から直接ビルドできない問題を修正する (open)。devtools の Apple 向けビルドを扱う点で関連するが、原因は異なる。
