# Windows アプリの COM 初期化要件 (MTA) と回避策を README に明記する

- Created: 2026-09-11
- Completed: {YYYY-MM-DD}
- Branch: feature/doc-add-windows-com-mta-requirement
- Polished: 2026-12-06

## 目的

Flutter Windows テンプレート既定の runner は COM を STA (`COINIT_APARTMENTTHREADED`) で初期化する。
Windows の実 ADM (`webrtc::AudioDeviceWindowsCore`) は MTA を要求するため、テンプレート既定のまま
`useAudioDevice: true` を使うと ADM 生成が abort し、音声デバイスを利用できない。
本 issue では、実アプリで音声を利用するための要件と回避策を README に明記し、テンプレート既定の
runner を使うアプリでも原因を特定して対処できるようにする。

## 現状

- Flutter Windows の既定では UI isolate が platform thread 上で実行されるため、runner の
  `CoInitializeEx` が Dart の FFI 呼び出しスレッドの COM アパートメントを決める。
  `e2e_test_app/windows/runner/main.cpp` のコメントにも同じ前提がある
- `WebrtcClient._ensureSharedFactory` は Windows で `LibWebrtcC.soraCreateAudioDeviceModule` を呼ぶ。
  `windows_bridge.c` の `sora_create_audio_device_module` は setjmp/longjmp で abort を捕捉して
  NULL を返す
- ADM が NULL の場合、`WebrtcClient.sharedAudioDeviceModule` は `nullptr` (アドレス 0) を返し、
  `WebrtcClient.setRecordingDeviceByGuid` が `StateError('AudioDeviceModule is not initialized.')` を投げる
- `MediaDevices.createAudioTrack` は `setRecordingDeviceByGuid` の `StateError` をデバイス不存在として
  握り潰さないため、この例外は呼び出し側へ伝播する (`lib/src/media/sora_media_device_platform.dart`
  の `isAudioInputDeviceNotFoundError`)
- devtools は `devtools/windows/runner/main.cpp` で MTA 初期化済み。e2e_test_app も ADM を使う
  `windows_audio_device_test.dart` のために MTA 化した
- `README.md` には実アプリ向けの COM MTA 初期化要件と回避策が記載されていない。
  `devtools/README.md` には devtools の MTA 初期化が書かれているが、SDK 利用者向けの記載ではない
- `useAudioDevice` の既定値は true のため、既定設定のまま接続するアプリがこの問題に当たる
- 0171 で CoreAudio2 ADM へ切り替える予定である。runner 側の COM 初期化要件は ADM 実装に依存するため、
  0171 の完了時に README の記載を見直す

## 設計方針

本 issue では README に要件と回避策を明記する。COM アパートメントはスレッド単位であり、既に STA で
初期化されたスレッドに MTA を要求すると `RPC_E_CHANGED_MODE` になるため、SDK 側で呼び出しスレッドの
アパートメントを後から変更することはできない。そのため、まずアプリ開発者向けの要件と回避策を
README に明記する。

README には次を記載する。

- Windows の実音声デバイスを使うには、runner の `wWinMain` で
  `::CoInitializeEx(nullptr, COINIT_MULTITHREADED);` を呼び、Flutter テンプレート既定の
  `COINIT_APARTMENTTHREADED` を置き換える
- `CoInitializeEx` の戻り値が `RPC_E_CHANGED_MODE` の場合は、既に STA で初期化済みのスレッドで
  MTA を要求しているため、runner の初期化箇所を見直す
- `useAudioDevice: true` (既定) で ADM を生成できない場合、
  `StateError('AudioDeviceModule is not initialized.')` が `MediaDevices.createAudioTrack` から
  伝播する。このエラーは COM アパートメントが STA であることが原因になり得る
- 回避策として `useAudioDevice: false` (push audio device) を指定すると実 ADM
  (`AudioDeviceWindowsCore`) を生成しないため、runner を変更しなくても音声を送受信できる。
  ただし実マイク・実スピーカーは使わず、PCM の送受信 API を使う経路になる
- devtools と e2e_test_app は runner で MTA を初期化している

検討したが採用しない候補:

- SDK 側で ADM の生成と破棄を MTA の専用スレッドで行う。ADM の生成・破棄だけでなく、ADM の
  メソッド呼び出しも同じスレッドへ寄せる設計が必要になる (CoreAudio2 の `WindowsAudioDeviceModule` は
  `RTC_DCHECK_RUN_ON` で生成・破棄・利用を同じスレッドに限定している)。変更範囲が大きいため、
  まず README で要件を明示し、自動化が必要になったら別途起票する
- ADM 生成に失敗した場合に、原因 (MTA 要件) が分かるエラーを接続側へ通知する。現状は
  `StateError('AudioDeviceModule is not initialized.')` で、原因は README の記載で切り分けられる。
  COM アパートメント種別を判定するには `CoGetApartmentType` などの追加バインディングが必要になるため、
  本 issue では必須としない

## 完了条件

- [ ] `README.md` に Windows アプリの COM 初期化要件 (MTA) が記載されている
- [ ] `README.md` にテンプレート既定の runner で `useAudioDevice: true` を使ったときの症状と、
  `StateError('AudioDeviceModule is not initialized.')` が伝播することが記載されている
- [ ] `README.md` に回避策 (`CoInitializeEx(COINIT_MULTITHREADED)` への変更と
  `useAudioDevice: false` による push audio device の利用) が記載されている
- [ ] 記載したクラス名・エラーメッセージ・既定値が `lib/src/ffi/webrtc_client.dart`、
  `lib/src/sora_connection_config.dart`、`windows/windows_bridge.c` の実装と、
  `scripts/native_deps.json` で固定している libwebrtc m150 の
  `modules/audio_device/win/audio_device_core_win.cc` に一致している
- [ ] 既存の README と `devtools/README.md` の記載と重複・矛盾しない

## 対象外

- SDK 側の ADM 専用 MTA スレッド化
- ADM 生成失敗時のエラー通知の改善
- CoreAudio2 ADM への切り替え (0171 で扱う)

## 関連 issue

- 0170: Windows で実音声デバイス利用時に音声が送受信できない問題を修正する (closed)。本 issue の前提となる
  MTA 要件の確認と e2e_test_app の MTA 化を行った
- 0171: Windows でエコーキャンセルを有効化する (pending)。CoreAudio2 ADM へ切り替える
- 0173: Windows で再接続時に選択した音声入力デバイスが使われない問題を修正する (closed)。
  `StateError('AudioDeviceModule is not initialized.')` との混同に注意する
- 0182: Windows の音声入力デバイス切り替え E2E テストを強化する (open)。MTA 初期化済みの
  e2e_test_app で実行する
