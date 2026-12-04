# linux_ubuntu_22_04_x86_64 のネイティブ依存定義を削除する

- Created: 2026-12-04
- Completed: {YYYY-MM-DD}
- Branch: feature/remove-linux-ubuntu-22-04-native-deps
- Polished: {YYYY-MM-DD}

## 目的

現行のサポート対象と CI で使われていない Ubuntu 22.04 向けネイティブ依存定義を削除し、`scripts/native_deps.json` の更新対象を減らす。

## 現状

- `scripts/native_deps.json` の `libwebrtc_c.archives` と `webrtc.archives` に `linux_ubuntu_22_04_x86_64` がある。
- `scripts/fetch_native_deps.dart` の `platformConfig` に `linux_ubuntu_22_04_x86_64` があり、ファイル先頭コメントの例にも含まれる。
- `.github/workflows/ci.yml` の `build-linux` は `dart run scripts/fetch_native_deps.dart linux_ubuntu_24_04_x86_64` を実行する。
- `README.md` の「条件」は Linux Ubuntu 24.04 (x86_64) のみを記載する。
- 22.04 定義を参照する箇所は上記以外にない。

## 設計方針

- `scripts/native_deps.json` の `libwebrtc_c.archives` と `webrtc.archives` から `linux_ubuntu_22_04_x86_64` を削除する。
- `scripts/fetch_native_deps.dart` の `platformConfig` から `linux_ubuntu_22_04_x86_64` を削除し、ファイル先頭コメントの例を `linux_ubuntu_24_04_x86_64` に変更する。
- 24.04 の定義と取得ロジックは変更しない。

## 完了条件

- [ ] `scripts/native_deps.json` と `scripts/fetch_native_deps.dart` に `linux_ubuntu_22_04_x86_64` が残っていない。
- [ ] `dart run scripts/fetch_native_deps.dart linux_ubuntu_24_04_x86_64` が成功し、`required_paths` が揃う。
- [ ] `dart format --output=none --set-exit-if-changed scripts` と `flutter analyze --fatal-infos scripts` が成功する。

## 関連 issue

- 0159: `native_deps.json` と `Package.swift` のドリフト検出を CI に追加する（対象外として分離）
