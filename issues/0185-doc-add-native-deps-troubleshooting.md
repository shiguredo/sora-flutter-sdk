# ネイティブ依存の取得失敗時と checksum 不一致時の切り分け手順を README に追記する

- Created: 2026-12-04
- Completed: {YYYY-MM-DD}
- Branch: feature/doc-add-native-deps-troubleshooting
- Polished: {YYYY-MM-DD}

## 目的

開発者がネイティブ依存の取得失敗や checksum 不一致に遭遇したとき、原因を切り分けられるようにする。

## 現状

- `scripts/fetch_native_deps.dart` の `downloadArchiveAsync` は HTTP エラー時に `Failed to download ...: HTTP ...` で終了する。
- `scripts/fetch_native_deps.dart` の `verifySha256Async` は SHA-256 不一致時に `SHA256 mismatch for ...: expected=... actual=...` で終了する。
- `scripts/fetch_native_deps.dart` の `validateRequiredPaths` は展開後の必須パス不足時に `Missing required paths for ...` で終了する。
- `README.md` には、これらのエラーが起きたときの切り分け手順がない。

## 設計方針

- `README.md` に「ネイティブ依存の取得失敗時と checksum 不一致時の切り分け」節を追加する。
- 切り分けの観点として、`scripts/native_deps.json` の URL・ファイル名・SHA-256 の誤り、配布物の差し替え、ネットワークや認証の問題、展開後の必須パス不足を記載する。
- 実際のエラーメッセージと、`sha256sum` / `shasum -a 256` による確認方法を示す。
- 取得方式と `scripts/native_deps.json` の内容は変えない。

## 完了条件

- [ ] `README.md` に切り分け手順が追記されている。
- [ ] 記載したエラーメッセージと確認方法が `scripts/fetch_native_deps.dart` の実装と矛盾しない。
- [ ] 既存の README の節と内容が重複しない。

## 関連 issue

- 0159: `native_deps.json` と `Package.swift` のドリフト検出を CI に追加する（対象外として分離）
