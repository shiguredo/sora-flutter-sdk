# Flutter 3.50.3 で devtools と e2e_test_app のローカルプラグインの再帰コピーを修正する

- Created: 2026-12-18
- Completed: {YYYY-MM-DD}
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
- 再現手順 (Flutter 3.50.3): チェックアウト先ディレクトリ名が `sora-flutter-sdk` の状態で `cd devtools && flutter clean` を実行し、`flutter pub get` と `flutter build macos --release --no-pub` を 2 回繰り返す。2 回目の `flutter pub get` とビルド後、`devtools/build/macos/SourcePackages/sora-flutter-sdk` 配下に 1 回目のビルドで生成された `devtools/build` が含まれ、入れ子の `SourcePackages` が確認できる。`e2e_test_app` でも同様に、`cd e2e_test_app && flutter clean` の後、`flutter pub get` と `flutter build macos --release --no-pub` を 2 回繰り返すと、`e2e_test_app/build/macos/SourcePackages/sora-flutter-sdk` 配下に `e2e_test_app/build` が入れ子になる。

## 設計方針

- 根本原因は Flutter 3.50.3 の SwiftPM プラグインコピー処理にあるため、まず Flutter 側へ報告し、ローカルプラグインの basename 不一致時に build ディレクトリを再帰コピーしない修正を依頼する。あわせて、リポジトリ側でも devtools と e2e_test_app の両方で Flutter 3.50.3 以降に同じ肥大化が起きない構成にする。
- リポジトリ側の対策は、次の候補を Flutter 3.50.3 で実際にビルドして検証し、実現可能なら採用する。
  - `devtools` と `e2e_test_app` から参照するローカルプラグインのパス basename を `sora_sdk` または `sora_sdk-` で始まる名前にして、Flutter がコピーではなく直接の symlink を使うようにする。現在の `path: ..` では basename がチェックアウトディレクトリ名になる。`devtools` と `e2e_test_app` に basename が `sora_sdk` の symlink ディレクトリを置き、そのパスを `sora_sdk` の path 依存にすれば、新規に解決した pub は symlink パスを package_config に記録し、Flutter もそのパスを `plugin.path` に使うため basename の条件を満たす。この symlink は `devtools/sora_sdk` と `e2e_test_app/sora_sdk` がリポジトリルートを指すため、`devtools/sora_sdk/devtools` のようにアプリ自身を内包する循環参照になる。また、Windows の Git は symlink を作成できない環境では `core.symlinks=false` で symlink を通常ファイルとしてチェックアウトするため、GitHub Actions の Windows ランナーとローカル Windows の両方で symlink が実際のリンクとして復元されるかを確認し、必要なら `core.symlinks=true` を設定するかチェックアウト後に symlink を復元する手順を追加する。symlink の循環参照や SwiftPM のパッケージ解決に問題がないかを、Flutter 3.50.3 の macOS / iOS ビルドと Linux / Windows の `flutter pub get` およびビルドで検証する。symlink 構成が成立しない場合は、CI では `actions/checkout` の `path` でチェックアウト先を `sora_sdk` に固定し、ローカルではチェックアウトディレクトリ名を `sora_sdk` にする運用を README に記載する。ただしローカルで任意のディレクトリ名を使うと再発するため、恒久対策としては Flutter 側の修正を待つ。
- Flutter の rsync は `/example/` しか除外せず、`build-dir` もユーザーグローバル設定でプロジェクト単位に変更できないため、build ディレクトリをプラグインルート外へ移す方法は採用しない。
- 現時点で確認できている既存のローカル環境向けの一時回避は、`devtools/build` と `e2e_test_app/build` を削除すること (または `flutter clean`) だが、再ビルドで再発するため恒久対策にはしない。
- 0191 の Flutter 3.50.3 移行は、本 issue の対策を入れた後に行う。CI / E2E の Flutter 3.50.3 ビルドでの確認は 0191 側で行う。

## 完了条件

- [ ] Flutter 3.50.3 で devtools の macOS / iOS ビルドを `flutter pub get` を含めて同じ作業ツリーで 2 回以上連続実行しても、`devtools/build/*/SourcePackages` 配下にリポジトリの入れ子コピーが増えない
- [ ] Flutter 3.50.3 で e2e_test_app の macOS ビルドを `flutter pub get` を含めて同じ作業ツリーで 2 回以上連続実行しても、`e2e_test_app/build/*/SourcePackages` 配下にリポジトリの入れ子コピーが増えない
- [ ] devtools と e2e_test_app のビルドを繰り返してもビルドディレクトリのサイズが再帰的に増えない
- [ ] Flutter 3.50.3 環境で devtools の macOS / iOS ビルドと e2e_test_app の macOS ビルドが成功する
- [ ] 採用した対策によって Linux / Windows / Android の既存の `flutter pub get` とビルドが失敗しない
- [ ] 0191 の `Deps-Open:` に `0192` を追加し、本 issue を closed にするときは `Deps-Closed:` へ移す
- [ ] 採用したリポジトリ側の対策と、Flutter 側の既存 issue #186881 への追記または新規 issue の起票を行い、その URL と修正待ちの状況を issue に記録する

## 関連 issue

- 0191: Flutter 3.50.3 へ移行する (open)。本 issue の対策を入れた後に CI / E2E の Flutter バージョンを 3.50.3 に上げ、CI と E2E で再発しないことを確認する。0191 の `Deps-Open:` には現在 `0189` のみが書かれており `0192` が抜けているため、0191 の実装前に `Deps-Open: 0189, 0192` へ更新する。
- 0187: Xcode から直接ビルドできない問題を修正する (open)。devtools の Apple 向けビルドを扱う点で関連するが、原因は異なる。
