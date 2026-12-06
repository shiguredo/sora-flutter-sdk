# Windows の音声入力デバイス切り替え E2E テストを強化する

- Created: 2026-09-14
- Completed: {YYYY-MM-DD}
- Branch: feature/test-harden-windows-audio-device-switching
- Polished: 2026-12-06
- Deps-Closed: 0170, 0173

## 目的

`e2e_test_app/integration_test/windows_audio_device_test.dart` の入力デバイス切り替えテストが「`MediaDevices.createAudioTrack` が例外を投げないこと」しか確認しておらず、選択したデバイスが ADM に適用されたかを検証していない。デバイス切り替えの失敗を検出できる形にして Windows の CI で回す。本テストは Sora 接続を作らないため、録音開始後に実際にそのデバイスが使われたことまでは検証せず、ADM への適用結果までを検証範囲とする。

## 現状

- 同テストは `MediaDevices.enumerateAudioInputDevices()` の結果の先頭デバイスを `audioDeviceId` に指定して `MediaDevices.createAudioTrack` を呼び、例外が出ないことだけを確認している
- `createAudioTrack` は録音デバイスの切り替え失敗をデバイス不存在として握り潰す (`lib/src/sora_media_devices.dart` の `createAudioTrack`、`lib/src/media/sora_media_device_platform.dart` の `isAudioInputDeviceNotFoundError`)。加えて 0173 で変更した `WebrtcClient.setRecordingDeviceByGuid` は、ADM が録音デバイスを列挙できないとき (`RecordingDevices()` が負の値) に例外を投げず要求を保持する。このため「デバイスが見つからない」と「ADM が列挙できない」のどちらの切り替え失敗でも `createAudioTrack` は例外を出さず、テストは成功する。ADM を生成できない場合と `SetRecordingDevice` が rc != 0 の場合は例外が伝播する
- 先頭デバイスを選ぶため、先頭が既定デバイスである場合は既定デバイスが使われた場合と区別できない。加えて適用結果を観測する API が無いため、先頭以外を選んでも要求したデバイスが ADM に適用されたかは分からない。0173 の修正前は Windows 実機で「入力デバイスを変更しても前回のデバイスが使われ続ける」症状が出ていたが、このテストはその状態でも成功し得る
- ADM に適用されたデバイスを読む公開 API は無い。`WebrtcClient` は `lib/sora_sdk.dart` で export していない
- 同テストは Sora 接続を作らないため PeerConnection が生成されず、`native: windows_audio_restore` は出力されない。再適用は `WebrtcClient._configureWindowsAudioDeviceAfterPeerConnection` (PeerConnection 作成直後) と `WebrtcClient._addExistingLocalAudioTrack` (`pcAddTrack` 直前) の 2 箇所からのみ呼ばれる
- 同テストは `.github/workflows/e2e-test.yml` の Windows マトリクスに含まれておらず CI では実行されない。ランナーは `windows-2025` を使う
- 同ファイルの列挙テストは、音声入力デバイスまたは音声出力デバイスが 0 件の場合に `expect(..., isNotEmpty)` で失敗する。CI のランナーにデバイスが無い場合は、切り替えテストだけでなく列挙テストも理由付きで skip する必要がある
- Windows のランナーで音声入力デバイスが列挙できるかは未確認である。`e2e_test_app/integration_test/audio_media_e2e_test.dart` は `PushAudioTrack` (push audio device) を使うため、実デバイスの有無を裏付ける証拠にならない。0171 は CI では音声入力デバイスが使えないと記載しているが、本 issue では Windows ランナーで列挙できるかを CI の実行結果で確認する

## 設計方針

本 issue では、ADM に適用された入力デバイスをテストから観測できる公開 API を追加し、2 つの異なる入力デバイスを順に指定して適用結果を検証する。例外の有無だけでは、デバイス不存在として握り潰される経路と 0173 で追加した列挙不能時の保留経路を検出できないため、適用結果の観測を必須にする。

- `MediaDevices` に、最後に ADM へ適用された音声入力デバイス ID を返す公開 getter を追加する。`WebrtcClient` は `_trySetRecordingDeviceByGuid` が `SetRecordingDevice` に成功した時点で適用結果を保持し、共有 factory を破棄するときにリセットする
  - `WebrtcClient._requestedRecordingDevice` は要求された選択であり、ADM に適用された結果ではない。適用結果は別のフィールドに保持する
  - 適用結果は `target_index` の解決と `SetRecordingDevice` の rc=0 が成功したことを表す。`SetRecordingDevice` が rc=0 を返しても録音に反映されない事象 (`lib/src/ffi/webrtc_client.dart` の `_restoreSelectedRecordingDevice` のコメント、0170 の `## 解決方法`) は本 getter では検出できないため、検証範囲を ADM への適用までとする
  - 公開バレル (`lib/sora_sdk.dart`) 経由で参照できる形にする。`e2e_test_app` から `package:sora_sdk/src/...` を import しない
- `e2e_test_app/integration_test/windows_audio_device_test.dart` の切り替えテストを、次の手順に変更する
  - Windows 以外では理由付きで skip する
  - 音声入力デバイスを 2 つ以上列挙できなければ、理由付きで skip する
  - 1 回目に先頭のデバイスを指定して `createAudioTrack` を呼び、適用結果が先頭のデバイスになることを確認する
  - 2 回目に先頭以外のデバイスを指定して `createAudioTrack` を呼び、適用結果が 2 回目のデバイスになることを確認する。先頭が既定デバイスである場合に、既定デバイスが使われた状態と区別するためである
  - `createAudioTrack` は Sora 接続を作らないため録音を開始しない。この経路は録音初期化後の切り替えではなく、`SetRecordingDevice` による ADM への適用を検証するものである。0173 の切断後に `RecordingDevices()` が -1 を返す経路は再現しないが、要求が ADM に適用されない状態は検出できる
  - 生成した `LocalAudioTrack` は各確認後に dispose する
- 同ファイルの列挙テストは、Windows 以外、音声入力デバイスが 0 件、音声出力デバイスが 0 件の場合に理由付きで skip する形に変更する
- `.github/workflows/e2e-test.yml` の Windows マトリクスへ追加する。既存の Windows ジョブはシークレットを要求するが、本テスト自体はシークレットを使わない。ジョブを分けると Flutter SDK のセットアップが重複するため、既存マトリクスへ追加する
- Windows のランナーで音声入力デバイスが列挙できるかは未確認である。CI で実行して skip 理由が出るかで確認する。列挙できない場合でも CI は成功する

## 検証範囲

本テストは Sora 接続を作らないため PeerConnection が生成されず、録音を開始しない。検証するのは、`createAudioTrack` が要求したデバイスを ADM の `SetRecordingDevice` へ適用し、その結果を観測できるところまでである。録音開始後に実際にそのデバイスが使われたかは、0173 の手動確認手順で担保する。`SetRecordingDevice` が rc=0 を返しても録音に反映されない事象 (0170 の `## 解決方法`) は本テストでは検出しない。

## 変更対象ファイル

- `e2e_test_app/integration_test/windows_audio_device_test.dart`
- `.github/workflows/e2e-test.yml`
- `lib/src/sora_media_devices.dart` (適用結果を返す公開 getter の追加)
- `lib/src/ffi/webrtc_client.dart` (ADM への適用結果の保持とリセット)
- `CHANGELOG.md` (公開 API の追加を `[ADD]` として追記する)

## 完了条件

- [ ] `MediaDevices` の公開 API として、最後に ADM へ適用された音声入力デバイス ID を返す getter が追加されている
- [ ] 2 つの異なる音声入力デバイスを順に指定し、各 `createAudioTrack` の後に getter で適用結果を確認している。2 回目に指定したデバイスが適用されていることを検証している
- [ ] 2 回目に先頭以外のデバイスを選び、先頭が既定デバイスである場合に既定デバイスが使われた状態と区別できる
- [ ] Windows の CI (`.github/workflows/e2e-test.yml`) で実行される
- [ ] 切り替えテストは Windows 以外または音声入力デバイスが 2 つ未満の場合に理由付きで skip し、列挙テストは Windows 以外または音声入力デバイス、音声出力デバイスが 0 件の場合に理由付きで skip する
- [ ] モックやスタブを使用していない
- [ ] `CHANGELOG.md` の `## develop` に `[ADD]` エントリを追記している (`shiguredo-changelog` に従う。`## develop` が無い場合は作成する)

## 関連 issue

- 0170: Windows で実音声デバイス利用時に音声が送受信できない問題を修正する (closed)。`SetRecordingDevice` の再適用と、rc=0 でも録音に反映されない実機事象の記録がある
- 0171: Windows でエコーキャンセルを有効化する (pending)。CoreAudio2 ADM へ切り替える予定であり、ADM の列挙・適用の挙動が変わる可能性がある
- 0172: Windows アプリの COM 初期化要件 (MTA) を扱う (open)。e2e_test_app は MTA 初期化済みで、本テストはその前提で実行する
- 0173: devtools で再接続時に音声入力デバイスの選択が反映されない問題を修正する (closed)。`RecordingDevices()` が負の値のときの保留と再適用の実装がある
