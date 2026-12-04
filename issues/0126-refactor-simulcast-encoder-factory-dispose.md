# `SimulcastVideoEncoderFactory.dispose()` の呼び出し条件と共有 factory の寿命契約をコメントに明記する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-simulcast-encoder-factory-dispose
- Polished: 2026-12-04

## 目的

`SimulcastVideoEncoderFactory.dispose()` の呼び出し条件と `_sharedSimulcastVideoEncoderFactory` の寿命契約がコードコメントに明記されていない。成功時はプロセス寿命まで保持され、失敗時は解放される二面性を読み手が推測しなければならない状態を解消する。

## 現状

`lib/src/ffi/simulcast_video_encoder_factory.dart` の `SimulcastVideoEncoderFactory.dispose()` の呼び出し元は以下である:

- `lib/src/ffi/webrtc_client.dart` の `_releaseSharedFactoryResources` (失敗経路のクリーンアップ。`0082` で導入)
- `test/simulcast_video_encoder_factory_test.dart` (dispose 系 3 テストで計 4 呼び出し)

寿命契約は二面性を持つ:

- 成功時: `_sharedSimulcastVideoEncoderFactory` は `WebrtcClient._ensureSharedFactory` で生成され、`native()` により native 側へ所有権が移譲される。Dart 側のラッパーは `_sharedFactoryRef` とともにプロセス寿命まで保持され、`WebrtcClient.dispose()` (per-client) では解放しない。
- 失敗時: `_ensureSharedFactory` の catch → `_releaseSharedFactoryResources` が deps を破棄した後に `dispose()` し、`_sharedSimulcastVideoEncoderFactory` を null に戻す。

`SimulcastVideoEncoderFactory._cleanup()` は `_native` が移譲済み (`nullptr`) でも `_inner` / `_cbs` / `NativeCallable` を解放する。native 側の factory は `_onCreate` / `_onGetSupportedFormats` で `_inner` を参照し、`_cbs` の callback を呼ぶため、native 側の factory が生きている間に `dispose()` を呼ぶと参照中のリソースを壊す。`dispose()` の呼び出し条件はコードコメントに書かれていない。

共有リソースの正常系 dispose 方針は `0150-refactor-webrtc-client-test-teardown-shared-factory-leak` が所有する。`0150` は `Polished: 2026-09-07` で「(a) 現状の『shared リソースはプロセス寿命』の設計を意図として明文化する案を採用する」「(b) 共有 dispose API 追加案は取らない」と確定しており、`0150` 自身は共有 dispose API を新設しない (leak が実測された場合は別 issue で再検討する)。`0150` が明文化するのは `WebrtcClient.dispose()` の dartdoc であり、本 issue は `_sharedSimulcastVideoEncoderFactory` の宣言部と `SimulcastVideoEncoderFactory.dispose()` のコメントを担当する。将来共有 dispose API を新設する issue が起票された場合は simulcast も一体で扱い、本 issue のコメントと整合させること。

## 設計方針

- `lib/src/ffi/webrtc_client.dart` の `_sharedSimulcastVideoEncoderFactory` の宣言部に寿命契約をコメントで明記する。
  - 成功時は `native()` で native 側へ所有権を移譲し、`_sharedFactoryRef` とともにプロセス寿命まで保持する。`WebrtcClient.dispose()` (per-client) では解放しない。
  - 失敗時は `_releaseSharedFactoryResources` が deps を破棄した後に `dispose()` し、`null` に戻す。
- `lib/src/ffi/simulcast_video_encoder_factory.dart` の `dispose()` に呼び出し条件をコメントで明記する。
  - 本番コードの呼び出し元は失敗経路の `_releaseSharedFactoryResources` のみとする。
  - `dispose()` は `_cleanup()` 経由で `_inner` / `_cbs` / `NativeCallable` を解放する。native 側の factory は `_onCreate` / `_onGetSupportedFormats` で `_inner` を参照し、`_cbs` の callback を呼ぶため、native 側の factory が生きている間は呼べない。
  - 呼べるのは `native()` 呼び出し前、または `native()` の移譲先 (deps / PCF) を破棄した後だけとする。成功経路では native 側の factory がプロセス寿命まで残るため `dispose()` を呼ばない。
- コメントには issue 番号を書かず、理由そのものを日本語で書く (`AGENTS.md` と `shiguredo-issues` に従う)。
- 削除・`@visibleForTesting` 化は行わない (本番失敗経路で使用中のため)。
- 挙動変更はなく、コメントのみ。
- 内部限定かつ利用者から見える変更が無いため、`CHANGELOG.md` への記載は不要。

## 完了条件

- [ ] `_sharedSimulcastVideoEncoderFactory` の宣言部に、成功時はプロセス寿命で `WebrtcClient.dispose()` では解放しないこと、失敗時は `_releaseSharedFactoryResources` で解放することがコメントで明記されている。
- [ ] `SimulcastVideoEncoderFactory.dispose()` に、本番コードでは失敗経路でのみ呼ぶこと、`native()` の移譲先を破棄した後だけ呼べること、成功経路では呼ばないことがコメントで明記されている。
- [ ] `0150` の `WebrtcClient.dispose()` dartdoc 方針 (per-client のみ解放し、共有 factory / ADM / simulcast factory / thread は解放しない) と本 issue のコメントが矛盾しない。
- [ ] `flutter analyze --fatal-infos lib test` と `flutter test test/simulcast_video_encoder_factory_test.dart test/webrtc_client_test.dart` が成功する (`0135` 完了後は `test/internal/` 配下のパスに読み替える)。
