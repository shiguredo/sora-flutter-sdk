# Xcode から直接ビルドできない問題を修正する

- Created: 2026-12-08
- Completed: {YYYY-MM-DD}
- Branch: feature/fix-xcode-direct-build
- Polished: 2026-12-08

## 目的

Xcode から devtools を直接ビルドすると `Command PhaseScriptExecution failed with a nonzero exit code` で失敗する問題を解消する。あわせて、Xcode から直接ビルドするための手順を devtools の README に明記する。

## 現状

- Xcode の Run Script フェーズは `xcode_backend.sh build` を実行し、その中で `flutter assemble` が実行され、さらにその中で `hook/build.dart` が実行される。
- `hook/build.dart` は `Process.run('dart', ...)` の 2 箇所で PATH 上の `dart` を起動している。
- Xcode を Finder から起動した場合の Run Script フェーズの PATH には Flutter SDK の `bin` が含まれず（例えば `/Applications/Xcode.app/Contents/Developer/usr/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin`）、Flutter SDK の `dart` を解決できない。
- そのため `Process.run` が `ProcessException: No such file or directory` で失敗し、`hooks_runner` が生成を期待する `output.json` が生成されない。結果として `Failed to package` と `Command PhaseScriptExecution failed with a nonzero exit code` になる。
- `flutter` を PATH に追加しているターミナルからの `flutter run` では PATH に Flutter SDK の `bin` が含まれるため再現しない。
- 再現手順 (hook の PATH 依存): `devtools` で `flutter pub get` と `flutter build ios --config-only` を実行した後、`devtools/ios/Runner.xcworkspace` を Xcode で開き、Runner スキームを Debug-iphoneos でビルドする。hook のキャッシュが残っている場合は `flutter clean` してから `flutter pub get` と `flutter build ios --config-only` をやり直す。
- 別途、`devtools/ios/Flutter/ephemeral/Packages/FlutterGeneratedPluginSwiftPackage/Package.swift` が Flutter の既定値で生成される。CI で使う Flutter 3.47.2 では iOS 15.0、Flutter 3.44 系では iOS 13.0 になる。sora_sdk は iOS 16.0 を要求するため、この状態で Xcode からビルドすると `The package product 'sora-sdk' requires minimum platform version 16.0 for the iOS platform, but this target supports 15.0` で失敗する（Flutter 3.44 系では `... supports 13.0`）。`flutter build ios --config-only` を実行すると生成物が 16.0 に更新されるが、`flutter pub get` を再実行すると既定値に戻るため、そのたびに `flutter build ios --config-only` を実行する必要がある。
- 再現手順 (SPM の既定値): `devtools` で `flutter build ios --config-only` を実行して `devtools/ios/Flutter/Generated.xcconfig` を生成した後、`flutter pub get` を実行して生成物を Flutter の既定値に戻し、`devtools/ios/Runner.xcworkspace` を Xcode で開いて Runner スキームを Debug-iphoneos でビルドする。
- `devtools/README.md` の「全プラットフォーム共通」の依存解決手順は `cd devtools/lib` になっており、`devtools` の pubspec を参照できない。

## 設計方針

- `hook/build.dart` の `Process.run('dart', ...)` を 2 箇所とも `Platform.resolvedExecutable` に置き換え、PATH に依存せず、hook を実行している Dart でスクリプトを起動する。Xcode を Finder から起動した場合の Run Script の PATH には Flutter SDK の `bin` が含まれないためこの方法を使う理由をコードコメントに残す。
- `devtools/README.md` の依存解決手順を、リポジトリルートから実行する例であることを明記したうえで `cd devtools` に修正する。
- `devtools/README.md` の「起動方法」に「iOS を Xcode から直接ビルドする場合」を追加し、`cd devtools` で `flutter pub get` を実行するたびに `flutter build ios --config-only` を実行して生成物の最小 iOS バージョンを 16.0 に更新し、`Runner.xcworkspace` を Xcode で開く手順を記載する。
- SPM の既定値（CI の Flutter 3.47.2 では 15.0、3.44 系では 13.0）は Flutter の生成物によるものであり、`ios/sora_sdk/Package.swift` の iOS 16.0 と、`devtools/ios/Runner.xcodeproj/project.pbxproj` の `IPHONEOS_DEPLOYMENT_TARGET` (16.0) は正しいことを明記する。
- README には SPM の既定値が Flutter のバージョンに依存することを明記し、Flutter のバージョンアップで既定値が変わった場合は記述を見直す。

## 完了条件

- [ ] hook のキャッシュを削除した状態で、README の手順（`flutter pub get` → `flutter build ios --config-only`）を実行した後、Xcode の Run Script フェーズで devtools の Debug-iphoneos ビルドが成功する。
- [ ] `hooks_runner` の `output.json` が Xcode ビルド後に `status: success` で生成される。
- [ ] `dart analyze hook/build.dart` が成功する。
- [ ] `hook/build.dart` の `Process.run` の第 1 引数が 2 箇所とも `Platform.resolvedExecutable` になっており、`Process.run('dart', ...)` が残っていない。
- [ ] `Platform.resolvedExecutable` を使う理由が `hook/build.dart` のコメントに記載されている。
- [ ] `devtools/README.md` に、`cd devtools` で `flutter pub get` を実行するたびに `flutter build ios --config-only` を実行し、`Runner.xcworkspace` を Xcode で開く順序が記載されている。
- [ ] `devtools/README.md` に、生成される `Package.swift` の既定値が Flutter のバージョンに依存すること（CI の 3.47.2 では 15.0、3.44 系では 13.0）と、`ios/sora_sdk/Package.swift` の iOS 16.0 と、`devtools/ios/Runner.xcodeproj/project.pbxproj` の `IPHONEOS_DEPLOYMENT_TARGET` が 16.0 で正しいことが記載されている。
- [ ] `devtools/README.md` の依存解決手順が `cd devtools` になっており、リポジトリルートから実行する例であることが分かる。
