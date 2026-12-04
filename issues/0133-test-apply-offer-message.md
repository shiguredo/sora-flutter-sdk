# `sora_data_channel_controller_test.dart` の `applyOfferMessage 回帰シナリオ` group を整理し実 API 検証を拡充する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/test-apply-offer-message
- Polished: 2026-12-04

## 目的

`test/sora_data_channel_controller_test.dart` の `applyOfferMessage 回帰シナリオ` group が実際には `applyOfferMessage` を呼んでおらず、`updateCompressFlagIfPresent` 相当の静的関数だけを exercise している状態を解消する。同 group の静的検証を既存の `updateCompressFlagIfPresent` group に集約し、instance method `applyOfferMessage` の実 API 検証を拡充する。

## 現状

`test/sora_data_channel_controller_test.dart` の group `applyOfferMessage 回帰シナリオ` は次の 4 テストだけを持ち、いずれも静的関数 `updateCompressFlagIfPresent` をローカルの bool 変数（`signalingCompress` または `notifyCompress`）に対して駆動している。`applyOfferMessage` は 1 度も呼ばれていない。

- `初回 offer で signalingCompress=true → re-offer 欠落後も維持`
- `初回 offer で compress=false → re-offer 欠落後も維持`
- `re-offer で compress 値が変更された場合は反映される`
- `re-offer の data_channels に label があっても compress キー欠落時は維持`

同ファイルには `updateCompressFlagIfPresent` の独立 group が既にあり、次の 4 テストを持つ。

- `ラベルが存在する場合、compress フラグを更新する`
- `ラベルが存在しない場合、フラグを更新しない`
- `data_channels が無い場合、フラグを更新しない`
- `data_channels が List でない場合、フラグを更新しない`

両 group は「ラベルが存在し compress キーがある場合に更新する」点で重なるが、回帰シナリオ group の次のシナリオは独立 group で未担保である。

- 一度 `true` にした後に re-offer でラベルが欠落しても維持されること
- re-offer で compress 値が変更された場合に反映されること
- re-offer でラベルは存在するが compress キーが欠落している場合に維持されること

実 instance method `applyOfferMessage` の副作用（5 つの compress フラグ更新 + `updateCustomChannelCompress` + `deflateraw` 更新）と、`emitDataChannelAvailable` がその状態を反映する連携を検証していない。

`applyOfferMessage` の instance 挙動のカバレッジは同ファイル別 group の FFI-gated テスト 1 件 (`applyOfferMessage → emitDataChannelAvailable (FFI)`) に依存しており、FFI が利用不可な環境では `skip: ffiTestEnvironment.skipReason` で skip される。

`applyOfferMessage` 本体は `webrtcClient` を触らないが、コンストラクタが具象 `WebrtcClient` を要求し、`WebrtcClient.create` が `sharedLib` 経由で FFI ライブラリをロードする。Linux / Windows ではライブラリが無いとこのロードが失敗するため、非 FFI 環境での instance 生成はできない。macOS / iOS では `DynamicLibrary.process()` を使うため生成自体は成功し得るが、テストは既存 helper の skip 条件に従う。抽象化 (interface 抽出等) は本 issue の範囲外とする。

## 設計方針

- `applyOfferMessage 回帰シナリオ` group を削除し、その 4 テストを既存の `updateCompressFlagIfPresent` group に移す (切り出しではなく削除+集約)。移動先では、既存テストと同じく静的関数を直接呼び、re-offer 欠落後の維持・compress 値変更の反映・compress キー欠落時の維持を検証する。
- FFI-gated の instance テストを拡充し、次を検証する。
  - 初回 offer で notify / push / stats / rpc / signaling の 5 フラグを設定できること。
  - re-offer で `data_channels` が欠落しても 5 フラグと `customChannelCompress` の値が維持されること。
  - `customChannelCompress` に `#` プレフィックスのラベルの compress 値が反映されること。
  - `deflateraw` キーが bool で存在する場合は `deflateRaw` がその値になり、キー欠落または `null` の場合は既存値が維持されること。
  - `emitDataChannelAvailable` の open event が、維持後の 5 フラグと custom の compress 値を返すこと。`notify` / `push` / `stats` / `rpc` は公開 getter が無いため、open event の `compress` で検証する。`signaling` は `signalingCompress` getter でも検証できる。`deflateraw` は `deflateRaw` getter で検証する。
- skip 理由は既存 helper (`prepareFfiTestEnvironment()` + `skip:`) を再利用し、`if (!ffiAvailable) return;` 相当の silent skip は使わない。拡充した instance テストは `SORA_FFI_TEST_LIBRARY_PATH` を指定した FFI 有効環境で skip されずに実行して検証する (CI の `Run FFI-dependent package tests` と同じ条件)。
- 変更対象は `test/sora_data_channel_controller_test.dart` のみとし、`lib/` の API 追加や挙動変更は行わない。
- モックとスタブは使わない。
- `0118-refactor-custom-channel-compress-private` と assert 対象が重なるため、`0118` の完了後に実施する。`0118` 完了後も `customChannelCompress` の名前は維持されるため、assert 方法は変わらない。`0135` 確定までは現行の `test/` 配置に従う。
- `0062-add-datachannel-sender-connection-id` も同じテストファイルにヘッダー解析のテストを追加し、編集範囲が重なる。着手時には `0062` の最新の変更を取り込む。
- 追加・変更するテスト名は日本語で書く。既存の group 名 `applyOfferMessage → emitDataChannelAvailable (FFI)` は `0106` の対象外として維持する。

## 完了条件

- [ ] `applyOfferMessage 回帰シナリオ` group が削除され、その 4 テストが `updateCompressFlagIfPresent` group に移されている。移動先で re-offer 欠落後の維持・compress 値変更の反映・compress キー欠落時の維持が検証されている。
- [ ] instance テストが 5 フラグ + custom + `deflateraw` + emit 連携を検証している。具体的には、初回 offer で 5 フラグを設定し、re-offer で `data_channels` が欠落しても 5 フラグと custom が維持され、`emitDataChannelAvailable` の open event が維持後の compress を返すこと、`deflateraw` がキー存在時に更新され欠落時に維持されることを検証している。
- [ ] 追加・変更したテスト名が日本語で書かれている。既存の group 名 `applyOfferMessage → emitDataChannelAvailable (FFI)` は変更していない。
- [ ] `dart format --output=none --set-exit-if-changed lib test` が成功する (CI の `Run package Dart format check` と同じコマンド)。
- [ ] `flutter analyze --fatal-infos lib test` が成功する (CI の `Run package Flutter analyze` と同じコマンド)。
- [ ] `flutter test test/sora_data_channel_controller_test.dart` が成功する。
- [ ] `SORA_FFI_TEST_LIBRARY_PATH` を指定した FFI 有効環境で、拡充した instance テストが skip されずに実行されて成功する (CI の `Run FFI-dependent package tests` と同じ条件)。
