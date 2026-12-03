# `SoraTimelineEventLogType.sora` は利用箇所ゼロの dead enum 値なので削除する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/remove-timeline-event-log-type-sora
- Polished: 2026-12-04

## 目的

`SoraTimelineEventLogType.sora` は enum 値のうち SDK 内で代入箇所がゼロの dead 値。`lib/sora_sdk.dart` の `export 'src/sora_timeline_event.dart';` で公開 API に露出しており、不要な API サーフェスを減らすため削除する。`SoraTimelineEventLogType` は `CHANGELOG.md` の `2026.1.0` (2026-09-16) と `2026.2.0` (2026-11-10) で公開済みの API であり、enum 値の削除は後方互換のない変更のため `CHANGELOG.md` の `## develop` に `[CHANGE]` を追記する (`shiguredo-changelog` に従う)。

## 現状

- `lib/src/sora_timeline_event.dart` の `SoraTimelineEventLogType.sora` は `sora('sora')` として定義されている。`grep -rn "SoraTimelineEventLogType" lib` の結果、`lib/src/sora_connection.dart` の `_handleWebrtcEvent` と `_emitSignalingEvent` が代入するのは `SoraTimelineEventLogType.peerconnection` / `SoraTimelineEventLogType.datachannel` / `SoraTimelineEventLogType.websocket` のみで、`SoraTimelineEventLogType.sora` を代入する箇所は無い。
- 利用者側で分岐する意味も無く、単なる dead 値。
- `SoraTimelineEventLogType` は `lib/sora_sdk.dart` から export されており公開 API である。`CHANGELOG.md` は `2026.1.0` (2026-09-16) と `2026.2.0` (2026-11-10) が公開済みで、`pubspec.yaml` の `version` も `2026.2.0`。`## develop` セクションは現在存在しない。`CODEBASE.md` の「正式リリース前」節は削除済みで、現在の `CODEBASE.md` は「変更履歴」「pub.dev 公開」の 2 節のみ。
- 同一リポジトリ内の `devtools/lib/src/devtools_logging_support.dart` の `formatTimelineLog` は `event.logType.value` を文字列化するだけで、特定の enum 値に依存していない。そのため `devtools` 側の変更は不要。

## 設計方針

- `lib/src/sora_timeline_event.dart` から `SoraTimelineEventLogType.sora` と付随する dartdoc (`/// Sora 固有イベント`) を削除する。`sora('sora');` が enum の最後の値のため、直前の `peerconnection('peerconnection'),` を `peerconnection('peerconnection');` に変更する。
- リポジトリ内に `@Deprecated` の使用例が無く、削除は `CHANGELOG.md` の `[CHANGE]` で告知するため、`@Deprecated` による段階的削除は挟まない。
- `CHANGELOG.md` に `## develop` セクションを作成し (`## develop` が既にある場合は追記し)、`[CHANGE]` エントリを `shiguredo-changelog` の記法で追記する (担当者行はエントリ末尾)。エントリの例: `- [CHANGE] SoraTimelineEventLogType の未使用値 sora を削除する`。
- `devtools` は `event.logType.value` を文字列化するだけで enum 値に依存しないため変更しない。
- 将来、Sora 固有イベントを Timeline に流す必要が出てきた場合は別途 add issue として扱う。

## 完了条件

- [ ] `SoraTimelineEventLogType.sora` と付随する dartdoc が削除されている。
- [ ] `lib/src/sora_timeline_event.dart` に `sora('sora')` が残っていない (`grep -n "sora('sora')" lib/src/sora_timeline_event.dart` の結果が 0 件)。
- [ ] `grep -rn "SoraTimelineEventLogType.sora" lib devtools/lib test` の結果が 0 件である。
- [ ] `CHANGELOG.md` の `## develop` に `[CHANGE]` エントリが追記されている (`## develop` が無い場合は作成する)。
- [ ] `dart format --output=none --set-exit-if-changed lib test` が成功する。
- [ ] `flutter analyze --fatal-infos lib test` が成功する。
- [ ] `flutter test` が成功する。
