# 単一呼び出しの private ヘルパーを inline 化する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-inline-single-call-helpers
- Polished: 2026-12-04

## 目的

呼び出し箇所が 1 か所しかない thin wrapper 相当の private ヘルパーを inline 化し、意味の薄い間接層を除く。

## 現状

以下の private ヘルパーはそれぞれ 1 か所からのみ呼ばれており、本体は 1〜2 行の thin wrapper:

- `lib/src/sora_connection_signaling.dart` の `_handleWebSocketTimeout()` → `_emitTimeoutEvent()` を呼ぶだけ
- `lib/src/sora_connection.dart` の `_cameraErrorCodeToName(errorCode)` → `_cameraErrorCodeNames[errorCode] ?? 'ERROR_UNKNOWN'` を返すだけ
- `lib/src/sora_connection_signaling.dart` の `_optionalAudioConnectValue()` → `buildOptionalAudioConnectValue(config)` を呼ぶだけ
- `lib/src/sora_connection_signaling.dart` の `_optionalVideoConnectValue()` → `buildOptionalVideoConnectValue(config)` を呼ぶだけ

これらは呼び出し側で inline に書いても可読性を損なわない。むしろ間接層が減って読みやすくなる。

## 設計方針

- 上記 4 ヘルパーを削除し、呼び出し側で inline に書き換える。
- inline 化と同時に呼び出し側へ短いコメントを必ず添える (意味ラベルの保持のため)。`_handleWebSocketTimeout` 呼び出し側には WebSocket タイムアウト時の処理である旨、`_optionalAudioConnectValue` / `_optionalVideoConnectValue` の doc (`connect メッセージ用の audio / video 値` 相当) は呼び出し側へ移設する。
- `_emitTimeoutEvent` などの `_emit*` 系のイベント emit メソッドは、イベント種別ごとの emit 層として残す方針とし、本 issue の対象外とする。
- `0162-refactor-connect-message-pure-function` は `_buildConnectMessage` を純関数化し、`_optionalAudioConnectValue` / `_optionalVideoConnectValue` を未参照になるため削除する。`0162` が先にマージされた場合は、本 issue は残る `_handleWebSocketTimeout` / `_cameraErrorCodeToName` の 2 ヘルパーだけを対象とし、audio / video 側は `0162` の結果に合わせる。
- 挙動変更なし。API サーフェスは private なので影響なし。内部限定かつ利用者から見える変更が無いため、`CHANGELOG.md` への記載は不要。

## 完了条件

- [ ] 上記 4 ヘルパーが削除されている。
- [ ] 呼び出し側が inline に書き換わり、意味ラベルのコメントが残っている。
- [ ] `flutter analyze --fatal-infos lib test` が成功する。
- [ ] `flutter test test/sora_connect_message_test.dart test/sora_connection_test.dart` が成功する (`0135` 完了後は `test/internal/` 配下のパスに読み替える)。
- [ ] `test/sora_connection_test.dart` の `_buildConnectMessage` 関連 group は FFI 依存で、`SORA_FFI_TEST_LIBRARY_PATH` 未指定だと skip される。CI の `Run FFI-dependent package tests` と同じ条件で実行するか、同ジョブの成功を確認する。

## 関連

- `issues/0162-refactor-connect-message-pure-function.md`（`_buildConnectMessage` を純関数化し、`_optionalAudioConnectValue` / `_optionalVideoConnectValue` を削除する。先にマージされた場合は本 issue の対象を残る 2 ヘルパーに限定する）
- `issues/0135-refactor-test-directory-split.md`（`test/sora_connect_message_test.dart` / `test/sora_connection_test.dart` を `test/internal/` へ移動する）
