# `sora_media_devices.dart` の重複コメントを削除する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/remove-duplicated-comment
- Polished: 2026-12-03

## 目的

`lib/src/sora_media_devices.dart` で `getUserMedia` に関するコメントが定数宣言の直前と `getUserMedia` メソッド本体直前の 2 箇所に重複しているため、定数宣言側の重複を削除する。

## 現状

`lib/src/sora_media_devices.dart` の `_defaultVideoWidth` 等の定数宣言の直前に「`getUserMedia()` は W3C ... の API 名に合わせるため、`get` をあえて残している。」というコメントが置かれている。

同じ趣旨のコメントは `MediaDevices.getUserMedia` メソッド本体の直前にもある。定数宣言側のコメントは対象が「W3C API 命名理由」ではなく「デフォルト値の説明」のはずで、内容と対象が食い違っている。

## 設計方針

- `_defaultVideoWidth` / `_defaultVideoHeight` / `_defaultVideoFrameRate` の宣言直前にある W3C API 命名理由コメント (`getUserMedia()` は W3C Media Capture and Streams の API 名に合わせるため、`get` をあえて残している。) の 2 行を削除する。
- 同じ位置にあるデフォルト値説明の 2 行 (「映像サイズ / フレームレートが省略されたときに使うデフォルト値。ブラウザの getUserMedia({ video: true }) と合わせている。」) は維持する。新規コメントの追加は行わない。
- `MediaDevices.getUserMedia` の dartdoc にある W3C API 命名理由コメント (「W3C Media Capture and Streams の `MediaDevices.getUserMedia()` と名前をそろえるため、`get` をあえて残している。」) はそのまま維持する。`0095-fix-dartdoc-broken-by-line-comment` は closed で、同箇所の `///` 統一は適用済みのため、本 issue は定数側 2 行の削除のみを行う。
- 挙動変更なし。コメントのみの修正。

## 完了条件

- [ ] `_defaultVideoWidth` / `_defaultVideoHeight` / `_defaultVideoFrameRate` の宣言直前の W3C API 命名理由コメント 2 行が削除されている。
- [ ] `MediaDevices.getUserMedia` の dartdoc にある W3C API 命名理由コメントが維持されている。
- [ ] 定数群の直前にデフォルト値説明のコメント (「映像サイズ / フレームレートが省略されたときに使うデフォルト値。ブラウザの getUserMedia({ video: true }) と合わせている。」) が残っている。
- [ ] `flutter analyze --fatal-infos lib test` が成功する (CI の `Run package Flutter analyze` と同じコマンド)。コメントのみの変更のため専用の関連テストはなし。
