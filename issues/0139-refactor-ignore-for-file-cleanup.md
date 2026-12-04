# `sora_method_channels` / `sora_validator` の不要な `ignore_for_file: public_member_api_docs` を削除する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-ignore-for-file-cleanup
- Polished: 2026-12-04

## 目的

`analysis_options.yaml` で `public_member_api_docs: true` を有効化しているが、一部ファイルで不要になった `// ignore_for_file: public_member_api_docs` が残っている。不要な ignore を削除して lint が本来の目的で機能するようにする。本 issue は 2 ファイルに限定し、他ファイルは対象外とする (理由は後述)。

## 現状

`lib/` 内に `ignore_for_file: public_member_api_docs` は 17 件ある。うち `lib/src/sora_sdk_version.g.dart` は生成ファイル (`scripts/generate_sdk_version.dart` が生成し、手編集不可) のため対象外とする。

残り 16 件のうち、以下 2 ファイルは既に公開メンバーに dartdoc が付いており、ignore を外して analyzer が clean のままの可能性がある:

- `lib/src/sora_method_channels.dart` — 唯一の公開シンボル `soraMethodChannel` は `///` dartdoc あり、`@internal`
- `lib/src/sora_validator.dart` — 公開関数は以下の 6 件で、いずれも `///` dartdoc が付いている:
  - `parseSignalingUrl`
  - `validateAudioBitRate`
  - `validateVideoBitRate`
  - `validateAudioOpusParams`
  - `validateSignalingUrls`
  - `validateChannelId`

他ファイルの扱い:

- `sora_media_stream.dart` は `0099-fix-missing-internal-annotations` が closed 済みで、委譲範囲として扱った結果、`public_member_api_docs` が 11 件発生するため ignore を残した。よって本 issue では扱わない。
- `ffi/callback_handlers.dart` は `0120-doc-add-sdp-negotiation-cancel-doc` が closed 済みで、ファイル全体のため ignore を維持すると宣言しているため対象外とする。
- `sora_remote_media_stream.dart` は `ignore_for_file` を持たないため 17 件に含まれない (0129 が `public_member_api_docs` の増加を実測する)。
- 上記以外の残件に所有者 issue は無く、本 issue でも扱わない。各ファイルの個別対応時に扱う。

## 設計方針

- 上記 2 ファイルの `ignore_for_file: public_member_api_docs` を削除し、`flutter analyze --fatal-infos lib test` が clean のままか確認する。
- lint 違反が出る場合は、違反しているメンバーに dartdoc を追加してから削除する (追加も本 issue のスコープに含める)。
- 挙動変更なし。lint 抑制指定の整理のみ。公開 API・挙動に変更がないため、`CHANGELOG.md` への記載は不要 (`shiguredo-changelog` の `### misc` にも追記しない)。

## 完了条件

- [ ] `sora_method_channels.dart` / `sora_validator.dart` の `ignore_for_file` が削除されている。
- [ ] `flutter analyze --fatal-infos lib test` が成功する (新規の error / warning / info なし)。
