# Xcode から直接ビルドできない問題を修正する

- Created: 2026-12-08
- Completed: {YYYY-MM-DD}
- Branch: feature/fix-xcode-direct-build
- Polished: {YYYY-MM-DD}

## 目的

Xcode から devtools を直接ビルドすると `Command PhaseScriptExecution failed with a nonzero exit code` で失敗する問題を解消する。あわせて、Xcode から直接ビルドするための手順を devtools の README に明記する。

## 現状

- Xcode の Run Script フェーズは `flutter assemble` を実行し、その中で `hook/build.dart` が実行される。
- `hook/build.dart` は `Process.run('dart', ...)` で PATH 上の `dart` を起動している。
- Xcode の Run Script フェーズの PATH は `/Applications/Xcode.app/Contents/Developer/usr/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin` で、Dart SDK を含まない。
- そのため `Process.run` が `ProcessException: No such file or directory` で失敗し、`hooks_runner` の `output.json` が生成されない。結果として `Failed to package` と `Command PhaseScriptExecution failed with a nonzero exit code` になる。
- ターミナルからの `flutter run` では PATH に Dart SDK が含まれるため再現しない。
- 再現手順: devtools の iOS プロジェクトを Xcode で開き、Runner を Debug-iphoneos でビルドする。
- 別途、`devtools/ios/Flutter/ephemeral/Packages/FlutterGeneratedPluginSwiftPackage/Package.swift` が Flutter 既定の iOS 15.0 で生成されることがある。sora_sdk は iOS 16.0 を要求するため、この状態で Xcode からビルドすると `The package product 'sora-sdk-product' requires minimum platform version 16.0 for the iOS platform, but this target supports 15.0` で失敗する。`flutter build ios --config-only` を実行すると生成物が 16.0 に更新される。
- `devtools/README.md` の「全プラットフォーム共通」の依存解決手順は `cd devtools/lib` になっており、`devtools` の pubspec を参照できない。

## 設計方針

- `hook/build.dart` の `Process.run('dart', ...)` を `Platform.resolvedExecutable` に置き換え、PATH に依存せず、hook を実行している Dart でスクリプトを起動する。
- `devtools/README.md` の依存解決手順を `cd devtools` に修正する。
- `devtools/README.md` に「iOS を Xcode から直接ビルドする場合」を追加し、`flutter pub get` 後に `flutter build ios --config-only` を実行して生成物の最小 iOS バージョンを 16.0 に更新する手順を記載する。
- SPM の 15.0 は Flutter の生成物によるものであり、`ios/sora_sdk/Package.swift` と Xcode プロジェクトの設定 (16.0) は正しいことを明記する。
- Flutter のバージョンアップで SPM の既定バージョンが変わった場合は README の記述を見直す。

## 完了条件

- [ ] Xcode の Run Script フェーズと同じ PATH で devtools の Debug-iphoneos ビルドが成功する。
- [ ] `hooks_runner` の `output.json` が `status: success` で生成される。
- [ ] `dart analyze hook/build.dart` が成功する。
- [ ] `devtools/README.md` に iOS 16.0 と `flutter build ios --config-only` の手順が記載されている。
- [ ] `devtools/README.md` の依存解決手順が `cd devtools` になっている。
