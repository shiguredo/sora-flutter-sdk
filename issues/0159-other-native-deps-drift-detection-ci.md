# `native_deps.json` と `Package.swift` のドリフト検出を CI に追加する

- Created: 2026-09-07
- Completed: {YYYY-MM-DD}
- Branch: feature/add-native-deps-drift-detection-ci
- Polished: 2026-12-04

## 目的

ネイティブ依存の更新忘れによるビルド破壊やプラットフォーム間のバージョン不整合を防ぐこと。

## 現状

- `scripts/native_deps.json` の `libwebrtc_c.version` と `libwebrtc_c.apple_xcframework` の `base_url` / `artifact` / `checksum` を正本とし、`scripts/update_apple_native_binary.dart` が `ios/sora_sdk/Package.swift` と `macos/sora_sdk/Package.swift` の `libwebrtcCXCFrameworkURL` と `libwebrtcCXCFrameworkChecksum` を書き換える
- このスクリプトは `hook/build.dart` からビルド時に自動実行されるが、書き換え結果はコミットされないため、正本を更新して生成物をコミットし忘れると乖離が残る
- CI にドリフト検出が無い。`.github/workflows/ci.yml` の `build-apple` ジョブは `flutter build` の過程で build hook が `Package.swift` を書き換えるため、ビルドの成否だけではコミット済みの `Package.swift` が正本と一致しているかを確認できない

## 設計方針

- ドリフト検出は build hook の影響を受けない独立した CI ジョブで行う。
- `scripts/update_apple_native_binary.dart` を実行したうえで `git diff --exit-code -- ios/sora_sdk/Package.swift macos/sora_sdk/Package.swift` により差分の有無を判定し、差分があれば失敗させる。
- 比較対象は `Package.swift` のみとする。`lib/src/sora_sdk_version.g.dart` は `pubspec.yaml` と `native_deps.json` の両方から生成され、リリースごとに `pubspec.yaml` 側も変わるため対象外とする。
- 新しいジョブは `ubuntu-24.04` で実行し、既存ジョブと同じ手順で Flutter SDK をセットアップして `flutter pub get` を実行してからスクリプトを実行する。スクリプトは `package:path` を import するため依存解決が必要である。
- 新しいジョブを `slack_notify` の `needs` に追加し、失敗時に Slack 通知されるようにする。
- 取得方式・`native_deps.json` の内容自体は変えない。

## 完了条件

- [ ] build hook の影響を受けない独立した CI ジョブが追加されている。
- [ ] `native_deps.json` と `Package.swift` の不一致があると CI ジョブが失敗する。
- [ ] 一致している状態では CI ジョブが成功する。
- [ ] 既存の `build-android` / `build-linux` ジョブの `flutter analyze` と関連テストが成功する。

## 対象外

- `third_party/libwebrtc-c` の CI cache の個別除外（cache キーは `scripts/native_deps.json` のハッシュのため、定義変更で自動的に更新され個別操作は不要）。
