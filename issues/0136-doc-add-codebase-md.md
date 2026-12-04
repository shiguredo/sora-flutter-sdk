# `CODEBASE.md` に未文書化ポリシーを追記して節構成を再構成する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/doc-add-codebase-md
- Polished: 2026-12-04

## 目的

既存 `CODEBASE.md` (変更履歴 / pub.dev 公開の 2 節) に記載の無い確定ポリシーを追記し、節構成を再構成する。各ポリシーの内容決定は owner issue が行い、本 issue は転記と構成のみを所有する。

## 現状

`CODEBASE.md` は「変更履歴」「pub.dev 公開」の 2 節 20 行で、次のポリシーの記載が無い (2026-12-04 時点の実測)。

- annotation 方針 (`@immutable` / `final class` / `@nodoc` / `@internal`)。内容確定は `0131-fix-annotation-policy` が所有する。
- dartdoc の方針。`0095-fix-dartdoc-broken-by-line-comment` (closed) が `lib/` の 7 箇所を `///` に統一し、`///` の直後に `//` が続く箇所が `lib/` に残っていないことを確認済みである。`0112-fix-comment-conventions` が `//` の英語見出し 19 箇所と `Track IDから` 2 箇所の修正を所有する。
- `sora_sdk.dart` の export 方針。`0100-fix-video-capture-settings-hide` (closed) が `sora_media_stream.dart` の export を `show` 許可リスト方式へ変更し、`VideoCaptureSettings` の公開混入を解消済みである。`hide` は 0 件。現行の `sora_sdk.dart` は素 export 25 件と `show` 2 件が混在しており、全 export の `show` 化は行われていない。
- テスト名の日本語化。`0106-fix-test-names-japanese` が 21 件を特定済みである。
- `test/` の `public/` / `internal/` 分離方針。`0135-refactor-test-directory-split` が振り分け表を所有する。
- 公開 API を必要になった時点で追加する方針。`0183-doc-add-api-on-demand-policy` が内容を所有し、節の位置は本 issue に委ねている。

記載済みのため対象外とする:

- `CHANGELOG.md` のファイル名扱い (`CODEBASE.md` の「変更履歴」節で決着済み)。
- `pub.dev 公開` 節の内容更新 (`0181-other-publish-after-ci-and-e2e` が所有する。本 issue は節を維持し、内容を変えない)。
- 「正式リリース前」節 (`release/2026.1.0` の整備で削除済み。`0148-doc-update-codebase-md-release-flow` は closed であり、本 issue で復活させない)。

## 設計方針

- 既存 2 節 (変更履歴 / pub.dev 公開) は内容を変えず維持し、新規節 (API 規約 / テスト規約) を追加する。`CODEBASE.md` の新規作成や全面上書きは行わない。
- 各節の内容は owner issue (`0131` / `0095` / `0112` / `0106` / `0135` / `0183`、`0100` の結論) から転記する。本 issue で内容を決定しない。
- owner issue が closed になった結論のみを転記する。owner が open または pending の項目は転記せず、空節を作らない。
- 本 issue は owner issue (`0131` / `0112` / `0106` / `0135` / `0183`) がすべて closed または pending になるまで着手しない。先に `0131` / `0112` / `0106` / `0135` / `0183` を対応する必要がある。
- `0131` / `0183` が先行して「API 規約」節を作成済みの場合は、その内容を維持し、重複する節を作らない。
- `CODEBASE.md` のみの変更のため、`shiguredo-git` の `AGENTS.md` / `CODEBASE.md` 特別ルールに従い、`develop` に「整備」コミットで直接反映する。`Branch:` のブランチは作らず、PR も作らない。
- 日本語で書く。

## 完了条件

- [ ] API 規約 / テスト規約のうち、転記する内容がある節が追加され、既存 2 節と統合されている。
- [ ] closed になった owner issue の結論がすべて転記されており、owner issue の結論と矛盾しない。
- [ ] open / pending の owner issue の方針を転記していない (空節を作っていない)。
- [ ] 既存 2 節 (変更履歴 / pub.dev 公開) の内容を変更していない (`0181` が先行して更新した場合はその内容を維持する)。
- [ ] `AGENTS.md` の「リポジトリ固有の規約・設定がある場合は `CODEBASE.md` を参照すること」の参照先として `CODEBASE.md` が存在する。
- [ ] `develop` に「整備」コミットで直接反映されている (PR を作っていない)。
