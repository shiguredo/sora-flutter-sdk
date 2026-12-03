# `SoraTimelineEvent.dataChannelId` は書き込みが 1 度も無い dead field なので削除する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/remove-timeline-event-data-channel-id
- Polished: 2026-12-04

## 目的

`SoraTimelineEvent.dataChannelId` は SDK 内で書き込みが一度も無く、常に null で運用されている。公開 API に露出しているが値を得る経路が存在しないため削除する。`SoraTimelineEvent` は `lib/sora_sdk.dart` の `export 'src/sora_timeline_event.dart';` で export されており、`CHANGELOG.md` の `2026.1.0` (2026-09-16) と `2026.2.0` (2026-11-10) で公開済みの API である。フィールド削除は後方互換のない変更のため、`CHANGELOG.md` の `## develop` に `[CHANGE]` を追記する (`shiguredo-changelog` に従う)。

## 現状

- `lib/src/sora_timeline_event.dart` の `SoraTimelineEvent.dataChannelId` は `int?` として定義され、コンストラクタ引数にもあるが、`lib/` 内で値を渡す箇所が無い。`SoraTimelineEvent` を生成するのは `lib/src/sora_connection.dart` の `_handleWebrtcEvent` と `_emitSignalingEvent` の 2 箇所のみで、いずれも `dataChannelId` を渡していない。そのため SDK が生成する Timeline event の `dataChannelId` は常に null。
- 利用者が `SoraTimelineEvent` を自分で生成すれば値を渡せるが、通常の SDK 利用シナリオでは Timeline event は SDK 内で生成される。読み手として `dataChannelId` を参照しても常に null が返る dead 値。
- 同一リポジトリ内の `devtools/lib/src/devtools_logging_support.dart` の `formatTimelineLog` が `event.dataChannelId` を読み取っている (`if (event.dataChannelId case final id?) {` と `buffer.write(' dataChannelId=$id');`)。`devtools` は `devtools/pubspec.yaml` で `sora_sdk` に path 依存するインレポ消費者のため、削除と合わせて修正する。値は常に null のため、この分岐を削除しても `formatTimelineLog` の出力は変わらない。
- `CHANGELOG.md` は `2026.1.0` (2026-09-16) と `2026.2.0` (2026-11-10) が公開済みで、`pubspec.yaml` の `version` も `2026.2.0`。`## develop` セクションは現在存在しない。`CODEBASE.md` の「正式リリース前」節は削除済みで、現在の `CODEBASE.md` は「変更履歴」「pub.dev 公開」の 2 節のみ。

## 設計方針

- `SoraTimelineEvent.dataChannelId` フィールドとコンストラクタ引数を直接削除する。
- `devtools/lib/src/devtools_logging_support.dart` の `formatTimelineLog` における `dataChannelId` 読み取り分岐を削除する。
- リポジトリ内 (`lib/` と `devtools/lib/`) に `@Deprecated` の使用例が無く、削除は `CHANGELOG.md` の `[CHANGE]` で告知するため、`@Deprecated` による段階的削除は挟まない。
- `CHANGELOG.md` に `## develop` セクションを作成し (`## develop` が既にある場合は追記し)、`[CHANGE]` エントリを `shiguredo-changelog` の記法で追記する (担当者行はエントリ末尾)。エントリの例: `- [CHANGE] SoraTimelineEvent の未使用フィールド dataChannelId を削除する`。
- 将来、DataChannel ID を Timeline に含める必要が出てきた場合は別途 add issue として扱う。

## 完了条件

- [ ] `SoraTimelineEvent.dataChannelId` フィールドとコンストラクタ引数が削除されている。
- [ ] `devtools` の `formatTimelineLog` から `dataChannelId` の読み取り分岐が削除されている。
- [ ] `grep -rn "dataChannelId" lib devtools/lib` の結果が 0 件である。
- [ ] `CHANGELOG.md` の `## develop` に `[CHANGE]` エントリが追記されている (`## develop` が無い場合は作成する)。
- [ ] `dart format --output=none --set-exit-if-changed lib test` と `dart format --output=none --set-exit-if-changed devtools/lib devtools/test` が成功する。
- [ ] `flutter analyze --fatal-infos lib test` がパッケージと `devtools/` で成功する (`devtools/` は prek の `flutter-analyze-devtools` フック経由でも確認する)。
- [ ] `flutter test` がパッケージで成功する。
