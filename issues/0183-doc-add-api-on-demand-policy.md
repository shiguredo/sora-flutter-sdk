# `CODEBASE.md` に公開 API を必要になった時点で追加する方針を明記する

- Created: 2026-12-04
- Completed: {YYYY-MM-DD}
- Branch: feature/doc-add-api-on-demand-policy
- Polished: {YYYY-MM-DD}

## 目的

公開 API を先行して増やさず、利用箇所が生じた時点で追加する方針を `CODEBASE.md` に明記し、公開 API サーフェスの肥大化を防ぐ判断基準を残す。

## 現状

`CODEBASE.md` は「変更履歴」「pub.dev 公開」の 2 節のみで、公開 API の追加方針に関する記載が無い。

`lib/src/sora_codec_type.dart` の `AudioCodecType.fromValue` と `lib/src/sora_signaling_option.dart` の `SimulcastRequestRid.fromValue` / `SpotlightRid.fromValue` は `lib/` 内部から呼び出されておらず、公開 API として残っている。`lib/src/sora_role.dart` の `SoraRole` には `fromValue` が無い。公開 API を先行して追加した結果、型ごとに不要なサーフェスが残る状態になっている。

## 設計方針

- `CODEBASE.md` に「公開 API は利用箇所が生じた時点で追加する。先行して追加しない」旨を明記する。
- `CODEBASE.md` の節構成は `0136-doc-add-codebase-md` が所有するため、本 issue は方針の内容のみを所有し、節の位置は既存の構成と `0136` の方針に従う。
- `CODEBASE.md` のみの変更のため、`shiguredo-git` の `AGENTS.md` / `CODEBASE.md` 特別ルールに従い、`develop` に「整備」コミットで直接反映する (`Branch:` のブランチは作らない)。
- コード変更は行わない。

## 完了条件

- [ ] `CODEBASE.md` に公開 API を必要になった時点で追加する方針が明記されている。
