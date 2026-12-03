# 純粋英文のテスト名・グループ名を日本語に統一する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/fix-test-names-japanese
- Polished: 2026-12-03

## 目的

AGENTS.md の「テストのログメッセージは全て日本語にすること」に反し、`test('...')` / `group('...')` の名称が純粋英文で書かれている箇所を日本語に統一する。本 issue では `test` / `group` 名をこの規約の対象と解釈する (`0104` の「テスト命名は日本語」、`0132` / `0133` の「テスト名は日本語」と同じ解釈)。`flutter test` のレポーター出力で名称が表示されるため対象に含まれる。

## 現状

対象はパッケージ本体の `test/` 配下の `test(...)` / `group(...)` 名のうち、次の 21 件である。いずれも日本語文字を含まず、英文の説明句またはクラス名 + メンバー名で構成されている。位置は行番号ではなく逐語引用で示す (`0135` のディレクトリ移動後も名称で追跡できる)。

- `test/sora_connection_config_test.dart`: `test` 2 件
  - `test('SoraConnectionConfig serializes flat media options to a standard codec friendly map')`
  - `test('SoraConnectionConfig uses sensible defaults')`
- `test/simulcast_video_encoder_factory_test.dart`: `test` 6 件、`group` 2 件
  - `group('SimulcastVideoEncoderFactory onNativeDestroy')`
  - `test('does not crash with nullptr')`
  - `test('does not free valid userData (ownership in _cleanup)')`
  - `test('can be called twice safely')`
  - `group('SimulcastVideoEncoderFactory dispose (FFI)')`
  - `test('dispose() once does not throw')`
  - `test('dispose() twice does not throw')`
  - `test('_cleanup() runs safely on normal construction')`
- `test/sdp_negotiation_test.dart`: `test` 6 件
  - `test('offer -> offer: old emits nothing, new emits answer')`
  - `test('re-offer -> re-offer: old re-answer suppressed, new emits re-answer')`
  - `test('offer -> re-offer: late answer from offer suppressed')`
  - `test('re-offer -> offer: late re-answer from re-offer suppressed')`
  - `test('CreateAnswer failure from old instance does not emit error')`
  - `test('encodings closure: old never called, new called with correct data')`
- `test/webrtc_client_test.dart`: `test` 3 件、`group` 2 件
  - `group('getStats cleanup on disconnect')`
  - `test('closePeerConnection completes pending getStats Future with StateError')`
  - `test('closePeerConnection clears pending getStats tracking')`
  - `group('getStats reentrancy')`
  - `test('returns pending future when completer is already set')`

本 issue 起票時点で、`test/` 配下で日本語文字を含まない `test` / `group` 名は 43 件ある。内訳は上記の対象 21 件、単一の識別子のみの `group` 名 21 件、識別子の遷移のみを示す `group` 名 1 件である。

対象外とする:

- 単一の関数名・クラス名のみの `group` 名 (21 件。例: `parseSignalingUrl`、`SoraErrorCode`、`copyPlane`、`SoraRemoteVideoWidget`、`resolveRecordingDeviceIndex`)。被験体との対応付け (トレーサビリティ) のため維持する。
- 識別子の遷移のみを示す `group` 名: `applyOfferMessage → emitDataChannelAvailable (FFI)` (`test/sora_data_channel_controller_test.dart`)。`0133` がこの名称で参照しており、被験体との対応付けのため維持する。
- 日本語を含む混在名 (例: `SdpNegotiationCallbacks race 再現`)。既に日本語を含むため対象外とする。
- `test/` 配下の `testWidgets(...)` 名。現行は全て日本語であり対象はない。
- 別パッケージの `devtools/test/` と `e2e_test_app/integration_test/`。`e2e_test_app/integration_test/recvonly_e2e_test.dart` の `recvonly: connect and verify stats suggest DTLS/ICE` は純粋英文だが `testWidgets` 名であり、別 CI 経路 (`e2e-test.yml`) で検証されるため本 issue では対象外とする。
- `closed/0142` と `closed/0144` は改名前の名称を逐語引用しているが、closed の履歴として更新しない。

同じファイル内で日本語 test 名と英語 test 名が混在しているケースもある (例: `webrtc_client_test.dart` は英語名の `group` 内に日本語テストが並ぶ)。

## 設計方針

- 上記 21 件を日本語に書き換える。日本語化するのは名称の説明部分であり、コード識別子・固有名詞 (関数名・クラス名・`StateError` 等) は残してよい (`0112` と同等の基準)。
- 単純な直訳ではなく、テストが何を検証しているかが読み取れる自然な日本語に整える。例:
  - `does not crash with nullptr` → `nullptr を渡してもクラッシュしない`
  - `getStats reentrancy` → `getStats の再入`
- 同ファイル内の他日本語テストと語彙・書き方を揃える。
- `0135` (test/ 分割) の確定を待たず、現行配置で実施する。分割時は改名後の名称を引き継ぐ。位置を行番号で示さないため、`0135` の移動後も対象は名称で追跡できる。
- 挙動変更はなく、命名のみの修正。テストの追加・削除・skip 条件の変更は行わない。
- 名称には日本語文字を含める。識別子・固有名詞だけの名称にはしない (対象外の `group` 名を除く)。

## 完了条件

- [ ] 上記 21 件の名称が日本語 (コード識別子・固有名詞を除く) になっている。
- [ ] 内容から検証対象が読み取れる自然な日本語になっている。
- [ ] 上記 21 件以外の `test` / `group` 名を変更していない。
- [ ] `dart format --output=none --set-exit-if-changed lib test` が成功する (CI の `Run package Dart format check` と同じコマンド)。
- [ ] `flutter analyze --fatal-infos lib test` が成功する (CI の `Run package Flutter analyze` と同じコマンド)。
- [ ] `flutter test test/` が成功する。
