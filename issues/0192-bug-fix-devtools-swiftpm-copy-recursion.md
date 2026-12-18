# Flutter 3.50.3 で devtools のビルドがローカルプラグインを再帰コピーする問題を修正する

- Created: 2026-12-18
- Completed: {YYYY-MM-DD}
- Branch: feature/fix-devtools-swiftpm-copy-recursion
- Polished: {YYYY-MM-DD}

## 目的

Flutter 3.50.3 で devtools をビルドしたときに、ローカル参照しているプラグイン `sora_sdk` のリポジトリ全体が devtools のビルドディレクトリへコピーされ、さらにそのコピーが再帰的に入れ子になる問題を修正する。0191 の Flutter 3.50.3 移行後に CI とローカル開発でビルドディレクトリが肥大化しないようにする。

## 現状

- `devtools/pubspec.yaml` は `sora_sdk` を `path: ..` で参照している。ルートパッケージ名は `pubspec.yaml` の `name: sora_sdk` だが、チェックアウト先ディレクトリの basename は `sora-flutter-sdk` である。
- Flutter 3.50.3 の SwiftPM 統合は、`packages/flutter_tools/lib/src/macos/swift_package_manager.dart` の `SwiftPackageManager._pluginsRequiringPluginNameSymlink` で、プラグインのディレクトリ名 (basename) が `plugin.name` と一致せず、`${plugin.name}-` で始まらない場合にプラグインをコピーする。実際にコピーを行うのは `_copyPluginAndUpdateManifest` で、`rsync -8 -av --delete --exclude=/example/` を実行してプラグインのソースディレクトリ全体を `devtools/build/<platform>/SourcePackages/<basename>` へコピーする。
- このリポジトリでは `devtools` と `e2e_test_app` がプラグインのソースディレクトリ内にあり、`devtools/build` もコピー対象になる。コピー先が `devtools/build` の下にあるため、2 回目以降のビルドでは前回の `SourcePackages` のコピーごと再コピーされ、`devtools/build/macos/SourcePackages/sora-flutter-sdk/devtools/build/.../SourcePackages/sora-flutter-sdk` のように入れ子になる。
- 確認環境では `devtools/build/macos/SourcePackages/sora-flutter-sdk` が約 13 GB になり、入れ子のコピーが複数階層存在した。`devtools/macos/Flutter/ephemeral/Packages/.packages/sora_sdk` の symlink もソースではなくこのコピー先を指していた。コピーには `third_party/libwebrtc-c` や `.git` も含まれる。
- Flutter 3.47.2 ではこの basename 不一致時のコピー処理がなく、現在の CI の `FLUTTER_VERSION` は 3.47.2 なので CI ではまだ再現しない。0191 で Flutter 3.50.3 へ移行すると、CI とローカルの devtools ビルドで発生する。
- 再現手順 (Flutter 3.50.3): チェックアウト先ディレクトリ名が `sora-flutter-sdk` の状態で `cd devtools && flutter clean` を実行し、`flutter build macos --release --no-pub` を 2 回繰り返す。2 回目のビルド後、`devtools/build/macos/SourcePackages/sora-flutter-sdk` 配下に 1 回目のビルドで生成された `devtools/build` が含まれ、入れ子の `SourcePackages` が確認できる。

## 設計方針

- 根本原因は Flutter 3.50.3 の SwiftPM プラグインコピー処理にあるため、まず Flutter 側へ報告し、ローカルプラグインの basename 不一致時に build ディレクトリを再帰コピーしない修正を依頼する。あわせて、リポジトリ側でも Flutter 3.50.3 以降で同じ肥大化が起きない構成にする。
- リポジトリ側の対策は、次の候補を Flutter 3.50.3 で実際にビルドして検証し、もっとも影響の小さいものを採用する。
  - devtools から参照するローカルプラグインのパス basename を `sora_sdk` または `sora_sdk-` で始まる名前にして、Flutter がコピーではなく直接の symlink を使うようにする。
  - `devtools/build` および `e2e_test_app/build` をプラグインのコピー対象外にする。Flutter の rsync は `/example/` しか除外しないため、リポジトリ側で build ディレクトリをプラグインルート外に置く構成を検討する。
- 現時点で確認できている既存のローカル環境向けの一時回避は、`devtools/build` を削除すること (または `flutter clean`) だが、再ビルドで再発するため恒久対策にはしない。
- 0191 の Flutter 3.50.3 移行と順序を調整する。0191 の CI を 3.50.3 に上げる前に、本 issue の対策を入れられるようにする。

## 完了条件

- [ ] Flutter 3.50.3 で devtools の macOS / iOS ビルドを同じ作業ツリーで 2 回以上連続実行しても、`devtools/build/*/SourcePackages` 配下にリポジトリの入れ子コピーが増えない
- [ ] devtools のビルドを繰り返してもビルドディレクトリのサイズが再帰的に増えない
- [ ] Flutter 3.50.3 環境で devtools の macOS / iOS ビルドが成功する
- [ ] 0191 の Flutter 3.50.3 移行後に CI の devtools ビルドが成功する
- [ ] 採用したリポジトリ側の対策と、Flutter 側への報告または修正待ちの状況を issue に記録する

## 関連 issue

- 0191: Flutter 3.50.3 へ移行する (open)。本 issue の発現条件となる Flutter バージョンへの移行を扱う。
- 0187: Xcode から直接ビルドできない問題を修正する (open)。devtools の Apple 向けビルドを扱う点で関連するが、原因は異なる。
