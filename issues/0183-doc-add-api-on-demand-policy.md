# `CODEBASE.md` に公開 API を利用箇所が生じた時点で追加する方針を明記する

- Created: 2026-12-04
- Completed: {YYYY-MM-DD}
- Branch: feature/doc-add-api-on-demand-policy
- Polished: 2026-12-06

## 目的

公開 API を先行して増やさず、利用箇所が生じた時点で追加する方針を `CODEBASE.md` に明記し、公開 API サーフェスの肥大化を防ぐ判断基準を残す。

## 現状

`CODEBASE.md` は「変更履歴」「pub.dev 公開」の 2 節のみで、公開 API の追加方針に関する記載が無い (2026-12-06 時点)。

`lib/src/sora_codec_type.dart` の `AudioCodecType.fromValue` と `lib/src/sora_signaling_option.dart` の `SimulcastRequestRid.fromValue` / `SpotlightRid.fromValue` は `lib/` 内部から呼び出されておらず、公開 API として残っている。`VideoCodecType.fromValue` は `lib/src/ffi/webrtc_client.dart` の `WebrtcClient.supportedVideoCodecTypes` で使われているため対象外である。`lib/src/sora_role.dart` の `SoraRole` には `fromValue` が無い。

上記 3 つは `devtools/lib/src/devtools_connection_controller.dart` の `buildSoraConnectionConfig` から呼び出されているが、SDK 本体 (`lib/`) では使われていない。これらの削除は `0122-remove-unused-from-value` が所有し、本 issue はコード変更を行わない。公開 API を先行して追加した結果、SDK 本体で使われない公開メソッドが残り、型ごとに公開サーフェスが揃っていない状態になっている。

## 設計方針

- `CODEBASE.md` に「公開 API は利用箇所が生じた時点で追加する。先行して追加しない」旨を明記する。ここでいう利用箇所は、SDK 本体 (`lib/`) の実装、または利用者から具体的な要望が生じた箇所を指す。`devtools/` やテストだけでの利用は含めない。
- `CODEBASE.md` の節構成は `0136-doc-add-codebase-md` が所有するため、本 issue は方針の内容のみを所有する。「API 規約」節に追記し、同節が無い場合は本 issue で新設する。節構成の再編は `0136` を優先する。
- `CODEBASE.md` のみの変更のため、`shiguredo-git` の `AGENTS.md` / `CODEBASE.md` 特別ルールに従い、`develop` に「整備」コミットで直接反映する (`Branch:` のブランチは作らない)。
- コード変更は行わない。上記 3 つの `fromValue` の削除は `0122-remove-unused-from-value` が所有する。

## 完了条件

- [ ] `CODEBASE.md` の「API 規約」節に、利用箇所の定義と公開 API を利用箇所が生じた時点で追加する方針が明記されている。
