# `AudioCodecType.fromValue` / `SimulcastRequestRid.fromValue` / `SpotlightRid.fromValue` を削除する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/remove-unused-from-value
- Polished: 2026-12-04

## 目的

`lib/` 内部から呼び出しがなく、公開 API サーフェスとして残っている `AudioCodecType.fromValue` / `SimulcastRequestRid.fromValue` / `SpotlightRid.fromValue` を削除する。対応する `SoraRole` には `fromValue` が無く方針が揃っていないため統一する。3 型は `lib/sora_sdk.dart` から export されており公開リリース済みの API のため、削除は後方互換のない変更として `CHANGELOG.md` の `## develop` に `[CHANGE]` を追記する (`shiguredo-changelog` に従う)。

## 現状

- `lib/src/sora_codec_type.dart` の `AudioCodecType.fromValue`
- `lib/src/sora_signaling_option.dart` の `SimulcastRequestRid.fromValue`, `SpotlightRid.fromValue`

は `lib/` 内部から呼び出しが無い。`lib/` 内で `fromValue` を呼ぶのは `lib/src/ffi/webrtc_client.dart` の `WebrtcClient.supportedVideoCodecTypes` における `VideoCodecType.fromValue` のみである。`lib/src/sora_role.dart` の `SoraRole` には `fromValue` が無く、方針が揃っておらず無用な API サーフェスを増やしている。

`AudioCodecType` / `SimulcastRequestRid` / `SpotlightRid` は `lib/sora_sdk.dart` から export されており公開 API である。`CHANGELOG.md` は `2026.1.0` (2026-09-16) と `2026.2.0` (2026-11-10) が公開済みで、本 issue 作成時点では `## develop` セクションが存在しない。

同一リポジトリ内の `devtools/lib/src/devtools_connection_controller.dart` の `buildSoraConnectionConfig` が削除対象の 3 つの `fromValue` を計 4 箇所で呼び出している (`AudioCodecType.fromValue` 1 箇所、`SimulcastRequestRid.fromValue` 1 箇所、`SpotlightRid.fromValue` 2 箇所)。`devtools` は `devtools/pubspec.yaml` で `sora_sdk` に path 依存するインレポ消費者のため、削除と合わせて修正する。同じ関数内の `VideoCodecType.fromValue` は削除対象外であり残す。

## 設計方針

- `AudioCodecType.fromValue` / `SimulcastRequestRid.fromValue` / `SpotlightRid.fromValue` を直接削除する。リポジトリ内に `@Deprecated` の使用例は無く、削除は `CHANGELOG.md` の `[CHANGE]` で告知するため、`@Deprecated` による段階的削除は挟まない。
- `devtools/lib/src/devtools_connection_controller.dart` の `buildSoraConnectionConfig` における 4 箇所を、`values` を走査して `value` が一致する要素を返し、入力が null または一致する要素が無い場合は null を返す変換へ置き換える (削除前の `fromValue` と同じ結果になるようにする)。
- `devtools` の `VideoCodecType.fromValue` 呼び出しは変更しない。
- `VideoCodecType.fromValue` は `WebrtcClient.supportedVideoCodecTypes` で使用中のため残す。
- `CHANGELOG.md` に `## develop` セクションを作成し (`## develop` が既にある場合は追記し)、`[CHANGE]` エントリを `shiguredo-changelog` の記法で追記する (担当者行はエントリ末尾)。エントリの例: `- [CHANGE] 未使用の公開 API である AudioCodecType.fromValue / SimulcastRequestRid.fromValue / SpotlightRid.fromValue を削除する`。

## 完了条件

- [ ] 3 型の `fromValue` が削除されている。
- [ ] `devtools` の 4 箇所が `fromValue` に依存しない形に修正され、`'OPUS'` などの既存入力に対する変換結果が変わらない (`devtools/test/devtools_connection_controller_test.dart` の `config.audioCodecType == AudioCodecType.opus` を維持する)。
- [ ] `CHANGELOG.md` の `## develop` に `[CHANGE]` エントリが追記されている。
- [ ] `lib/` 内部からの呼び出しが無いことを再確認済み。
- [ ] `lib/` と `devtools/` の `flutter analyze` と関連テストが成功する。
