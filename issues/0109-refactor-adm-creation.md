# `_ensureSharedFactory` の ADM 生成 6 ブロックの重複を解消する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-adm-creation
- Polished: 2026-12-03

## 目的

`WebrtcClient._ensureSharedFactory` 内の macOS / Windows / Linux × `useAudioDevice` = 6 ブロックの同型コードを、単一のヘルパーに集約する。将来 ADM API に変更が入ったときに 6 箇所すべてを揃えて直す前提を解消する。

## 現状

`lib/src/ffi/webrtc_client.dart` の `WebrtcClient._ensureSharedFactory` は、macOS / Windows / Linux × `useAudioDevice` (true/false) の 6 ブロックが「create → `pcFactoryDependenciesSetAdm(deps, adm)` → 既存 ADM release → `_sharedAdmRef` 代入 → `_initAudioDeviceModule` (失敗時は `throw StateError`)」の同一シーケンスを繰り返している。全体は try / catch 構造であり、catch で `_releaseSharedFactoryResources` による解放と static field リセットを行う (`0082` 決着後の形)。差分は:

- macOS + useAudioDevice=true: `sharedLib.createAudioDeviceModule(env, kPlatformDefaultAudio)`
- Windows + useAudioDevice=true: `sharedLib.soraCreateAudioDeviceModule(env, kPlatformDefaultAudio)`（setjmp/longjmp で abort 捕捉）
- Linux + useAudioDevice=true: `sharedLib.createAudioDeviceModule(env, kPlatformDefaultAudio)`
- useAudioDevice=false: 全プラットフォーム `sharedLib.soraCreatePushAudioDevice()`
- ローカル変数名: `initRcMac` / `initRcWin` / `initRcLinux`（エラーメッセージの rc 表示に使う）

## 設計方針

- 6 ブロックを `WebrtcClient` の private static ヘルパー `_installAdm` に集約する。ヘルパーの契約は次のとおりとする。

  ```dart
  static void _installAdm({
    required Pointer<WebrtcPeerConnectionFactoryDependencies> deps,
    required Pointer<WebrtcAudioDeviceModuleRefcounted> Function(
      Pointer<WebrtcEnvironment>? env,
    ) builder,
    required bool managesEnv,
  })
  ```

- `managesEnv == true` の場合はヘルパーが `createEnvironment()` で env を作り、`builder(env)` の直後に `environmentDelete(env)` を呼んでから ADM の設定へ進む。`managesEnv == false` の場合は env を作らず、`builder` へ Dart の `null` を渡す。これにより macOS / Linux の `createAudioDeviceModule(env, kPlatformDefaultAudio)`、Windows の `soraCreateAudioDeviceModule(env, kPlatformDefaultAudio)`、push audio の `soraCreatePushAudioDevice()` の差分を builder lambda に閉じ込められる。
- `builder` は FFI の戻り値をそのまま返す非 nullable な `Pointer<WebrtcAudioDeviceModuleRefcounted>` とする。ADM 生成の失敗は Dart の null ではなくアドレス 0 の `nullptr` で返るため、ヘルパーは `adm == nullptr` を検査する。`adm == nullptr` のときも `managesEnv == true` なら env の破棄は行い、`pcFactoryDependenciesSetAdm`、既存 `_sharedAdmRef` の release、`_sharedAdmRef` への代入、`_initAudioDeviceModule` は行わない（現行の「ADM を生成できなかった場合は deps へ設定しない」挙動を維持する）。
- ヘルパーは `pcFactoryDependenciesSetAdm(deps, adm)`、既存 `_sharedAdmRef` の release、`_sharedAdmRef = adm`、`_initAudioDeviceModule(adm)`、`initRc != 0` 時の `StateError` throw をこの順で行う。ローカル変数名は `initRcMac` / `initRcWin` / `initRcLinux` を `initRc` に統一する。エラーメッセージの文言 (`AudioDeviceModule init failed: rc=...`) は変えない。
- 呼び出し側は既存の `Platform.isMacOS` / `Platform.isWindows` / `Platform.isLinux` 分岐を残し、各分岐内の `if (requestedUseAudioDevice) { ... } else { ... }` を 1 つの `_installAdm` 呼び出しに置き換える（計 3 箇所）。builder は `requestedUseAudioDevice` が true ならプラットフォーム固有の実 ADM 生成関数、false なら `soraCreatePushAudioDevice()` を呼ぶ。`managesEnv` には `requestedUseAudioDevice` を渡す。分岐には `_ensureSharedFactory` 冒頭で捕捉した `requestedUseAudioDevice` を使い、ヘルパー内で `_useAudioDevice` を読み直さない。
- Windows の setjmp/longjmp 経路は builder 側で `soraCreateAudioDeviceModule` を呼ぶことで統合できる。
- `0082` は closed 済みであり前提は満たされている。ヘルパー化後も `0082` の保証 (`_sharedAdmRef` への代入は `_initAudioDeviceModule` より前、catch 節の `_releaseSharedFactoryResources` による解放経路との連携) を維持し、順序を変えない。`_installAdm` の呼び出しは既存の try 内に置き、ヘルパーの throw を catch へ伝播させる。
- ヘルパーのコメントは日本語で書き、`0082` などの issue 番号ではなく理由そのもの（例: catch 節が `_sharedAdmRef` を解放対象にするため、代入は init より後にできない）を書く。
- Android 分岐 (`createAndroidAudioDeviceModule` 系の異型シーケンス) は対象外とし、変更しない。
- 挙動変更はしない。

## 完了条件

- [ ] 6 ブロックが `_installAdm` の呼び出し（macOS / Windows / Linux の各分岐に 1 つずつ、計 3 箇所）に置き換わり、`pcFactoryDependenciesSetAdm` / 既存 `_sharedAdmRef` の release / `_sharedAdmRef` への代入 / `_initAudioDeviceModule` / 失敗時 throw の同型シーケンスが `_installAdm` の外に残っていない。
- [ ] `0082` の保証 (代入順序・catch 節の解放経路) が維持されている。ADM init 失敗時に `_sharedAdmRef` が解放され、リトライで再生成できることを `test/webrtc_client_test.dart` の「shared factory の途中失敗時のクリーンアップ」で確認する。
- [ ] `flutter analyze --fatal-infos lib test` と `flutter test test/webrtc_client_test.dart` が成功する。FFI 依存テストは `SORA_FFI_TEST_LIBRARY_PATH` 未指定だと skip されるため、CI の FFI テストジョブと同じ条件で実行する。
- [ ] `test/` の FFI 依存テストは `useAudioDevice=false` を設定するため、実 ADM 経路 (`useAudioDevice=true`) は実行されない。macOS / Windows / Linux の各分岐が現行と同じ生成関数・順序であることを、変更前後のコードを照合して確認する。
