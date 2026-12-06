# ネイティブ依存の取得失敗時と checksum 不一致時の切り分け手順を README に追記する

- Created: 2026-12-04
- Completed: {YYYY-MM-DD}
- Branch: feature/doc-add-native-deps-troubleshooting
- Polished: 2026-12-06

## 目的

開発者がネイティブ依存の取得失敗や checksum 不一致に遭遇したとき、原因を切り分けられるようにする。

## 現状

- `scripts/fetch_native_deps.dart` は Android / Linux / Windows のビルド時に `android/build.gradle` の `fetchNativeDeps` タスク、`linux/CMakeLists.txt` の `execute_process`、`windows/CMakeLists.txt` の `fetch_native_deps_windows` ターゲットから自動実行される。エラーは `flutter build` / `flutter run` などのビルド出力に現れる。
- `scripts/fetch_native_deps.dart` の `downloadArchiveAsync` は HTTP エラー時に `Failed to download <URL>: HTTP <status>` で終了する。DNS 解決失敗時は `Failed to resolve host for <URL>: <error>`、`HttpException` などでは `Failed to download <URL>: <error>` で終了する。
- `scripts/fetch_native_deps.dart` の `verifySha256Async` は SHA-256 不一致時に `SHA256 mismatch for <archive path>: expected=<expected> actual=<actual>` で終了する。`<archive path>` は一時ディレクトリにダウンロードしたアーカイブのパスである。
- `scripts/fetch_native_deps.dart` の `installLibwebrtcC` は展開物に静的ライブラリがない場合に `libwebrtc_c static library is missing for <platform>`、`installWebrtc` は `webrtc` の展開物（`include` を持つディレクトリ）が見つからない場合に `webrtc directory is missing for <platform>` で終了する。
- `scripts/fetch_native_deps.dart` の `validateRequiredPaths` は展開後の必須パス不足時に `Missing required paths for <platform>: <paths>` で終了する。
- `scripts/native_deps.json` は `libwebrtc_c` と `webrtc` の `base_url` / `version` / `archives.<platform>.file` / `archives.<platform>.sha256` を持ち、`scripts/fetch_native_deps.dart` の `archiveUrl` が `base_url/version/file` の URL を組み立てる。`url` というフィールドはない。`libwebrtc_c.apple_xcframework.checksum` は iOS / macOS 用で、`scripts/fetch_native_deps.dart` の検証対象ではない。
- `scripts/fetch_native_deps.dart` の `skipFetch` は `versions[platform]` と `savedArchives[platform]`（ファイル名）と `requiredPathsExist(platform)` でスキップを判定し、`sha256` は比較しない。`sha256` だけを修正した場合、`third_party/libwebrtc-c` に必須パスが残っていると取得がスキップされる。
- `README.md` にはネイティブ依存の取得に関する節がなく、これらのエラーが起きたときの切り分け手順もない。

## 設計方針

- `README.md` の `## インストール` の直後、`## E2E (End to End) テスト` の前に `##` 節を追加する。節の冒頭で、Android / Linux / Windows のビルド時に `scripts/fetch_native_deps.dart` が CMake / Gradle から自動実行され、ネイティブ依存を取得することと、対象が Android / Linux / Windows のアーカイブであることを説明する。README には issue 番号を書かない。
- 節のタイトルは「ネイティブ依存の取得失敗時と checksum 不一致時の切り分け」とする。
- 切り分けの観点として、次を記載する。
  - `scripts/native_deps.json` の `base_url` / `version` / `archives.<platform>.file` / `archives.<platform>.sha256` の誤り（URL は `base_url/version/file` から組み立てられる）。
  - 配布物の差し替え（上流のアーカイブが更新され、`sha256` が古くなっている場合）。
  - ネットワークや認証の問題（DNS 解決失敗、HTTP 404 / 403 / 5xx、プロキシなど）。
  - 展開後の必須パス不足（`libwebrtc_c static library is missing` / `webrtc directory is missing` / `Missing required paths`）。
- 上記の実際のエラーメッセージを、`scripts/fetch_native_deps.dart` の出力に合わせて示す。エラーメッセージ中の `<...>` は実際の値に置き換わることを明記する。
- SHA-256 の確認方法として、Linux は `sha256sum <archive path>`、macOS は `shasum -a 256 <archive path>`、Windows は `certutil -hashfile <archive path> SHA256` または PowerShell の `Get-FileHash -Algorithm SHA256 <archive path>` を示す。`<archive path>` は `SHA256 mismatch` のエラーメッセージに表示されたパスを使い、`scripts/native_deps.json` の `archives.<platform>.sha256` と比較する。
- `sha256` だけを修正した場合は `skipFetch` が取得をスキップし得るため、`third_party/libwebrtc-c` または `third_party/libwebrtc-c/.state.json` を削除して再ビルドし、取得をやり直す手順を記載する。
- `libwebrtc_c.apple_xcframework.checksum` は iOS / macOS 用であり、`scripts/fetch_native_deps.dart` の検証対象ではないことを記載する。
- 取得方式と `scripts/native_deps.json` の内容は変えない。

## 完了条件

- [ ] `README.md` の `## インストール` の直後に `##` 節が追加され、Android / Linux / Windows のビルド時に `scripts/fetch_native_deps.dart` が自動実行されることと、対象が Android / Linux / Windows のアーカイブであることが説明されている。
- [ ] 記載したエラーメッセージ（HTTP、DNS、SHA-256、展開後の不足パス）が `scripts/fetch_native_deps.dart` の実装と一致する。
- [ ] Linux / macOS / Windows の SHA-256 確認コマンドと、`scripts/native_deps.json` の `archives.<platform>.sha256` との比較手順が示されている。
- [ ] `sha256` だけを修正した場合に `third_party/libwebrtc-c` または `.state.json` を削除して再取得する手順が示されている。
- [ ] `libwebrtc_c.apple_xcframework.checksum` は `scripts/fetch_native_deps.dart` の対象外であることが示されている。
- [ ] 既存の README の節（特に `## 条件`）と内容が重複しない。

## 関連 issue

- 0159: `native_deps.json` と `Package.swift` のドリフト検出を CI に追加する（本 issue の対象外）。
- 0184: `linux_ubuntu_22_04_x86_64` のネイティブ依存定義を削除する（README の例では `linux_ubuntu_24_04_x86_64` を使う）。
