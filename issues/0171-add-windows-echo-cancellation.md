# Windows でエコーキャンセルを有効化する

- Created: 2026-09-11
- Completed: {YYYY-MM-DD}
- Branch: feature/add-windows-echo-cancellation
- Polished: {YYYY-MM-DD}

## 目的

Windows の実音声デバイス利用時にエコーキャンセルを有効化する。

録音を成立させるため Windows 内蔵 AEC (CWMAudioAEC DMO) を無効化しており、APM のソフトウェアエコーキャンセラも復帰しないため、Windows ではエコーキャンセルが一切効かない状態になっている。

## 現状

- `WebRtcVoiceEngine::Init()` は既定 AudioOptions で `echo_cancellation = true` を適用する。`ApplyOptions()` は `adm()->BuiltInAECIsAvailable()` が true のとき `EnableBuiltInAEC(true)` を呼び、成功すると `options.echo_cancellation` を false に書き換え、APM の `apm_config.echo_canceller.enabled` も false に設定する (libwebrtc m150 の `media/engine/webrtc_voice_engine.cc`)
- 旧 CoreAudio ADM (`webrtc::AudioDeviceWindowsCore`) の `BuiltInAECIsAvailable()` は DMO の有無だけを返すため、`EnableBuiltInAEC(false)` を呼んでも false にはならない。`AudioDeviceWindowsCore::StartRecording()` は `_builtInAecEnabled` が true のとき `_playing` を要求し、再生開始前は -1 を返す (`modules/audio_device/win/audio_device_core_win.cc`)
- このため `WebrtcClient._configureWindowsAudioDeviceAfterPeerConnection` は `LibWebrtcC.audioDeviceModuleEnableBuiltInAEC(adm, 0)` で内蔵 AEC を無効化している (`lib/src/ffi/webrtc_client.dart`)。しかし `ApplyOptions()` は Init 時に既定 AudioOptions で APM の設定を行い、後から ADM 側の内蔵 AEC を無効化しても APM の設定は変更されない
- libwebrtc-c 0.150.3 は定数 `webrtc_AudioDeviceModule_kWindowsCoreAudio2` を公開している (`third_party/libwebrtc-c/include/webrtc_c/api/audio/audio_device.h`) が、新しい CoreAudio ADM 用の専用ファクトリ `CreateWindowsCoreAudioAudioDeviceModule` は公開していない。Dart 側の `WebrtcConstants` にも `kWindowsCoreAudio2` は未バインドである
- libwebrtc の `CreateAudioDeviceModule(env, kWindowsCoreAudio2)` は `AudioDeviceModuleImpl::Create` が nullptr を返す (`modules/audio_device/audio_device_impl.cc`)。新しい CoreAudio ADM を使うには libwebrtc-c 側への専用ファクトリ API 追加が必要
- 新しい CoreAudio ADM (`modules/audio_device/win/audio_device_module_win.cc` の `WindowsAudioDeviceModule`) は `BuiltInAECIsAvailable()` が false を返し、`EnableBuiltInAEC()` は 0 を返すだけである。このため `ApplyOptions()` は `options.echo_cancellation` を false に書き換えず、APM の AEC3 は有効のままになる。`CoreAudioInput::StartRecording()` も再生開始を前提にしない

## 設計方針

Windows の実音声デバイス利用時は、libwebrtc の新しい CoreAudio ADM (CoreAudio2) を使う。Sora C++ SDK の Windows 実装 (`src/audio_device_module.cpp` の `CreateAudioDeviceModule`) も `CreateWindowsCoreAudioAudioDeviceModule` を使っており、同じ ADM に揃える。

- libwebrtc-c (shiguredo/webrtc-rs) に `WEBRTC_EXPORT` 付きの `webrtc_CreateWindowsCoreAudioAudioDeviceModule` を追加する。`modules/audio_device/include/audio_device_factory.h` の `CreateWindowsCoreAudioAudioDeviceModule` を呼び、`webrtc_CreateAudioDeviceModule` と同じ refcounted 型で返す。0.150.3 にはこの API が無いため、追加後のリリースへ `scripts/native_deps.json` の `libwebrtc_c.version` と checksum を更新する
- `windows/windows_bridge.c` の `sora_create_audio_device_module` は、新しいファクトリを setjmp/longjmp で包んで呼ぶ。既存の `webrtc_CreateAudioDeviceModule` は `kWindowsCoreAudio2` で nullptr を返すため使わない
- `lib/src/ffi/webrtc_client.dart` の `WebrtcClient._configureWindowsAudioDeviceAfterPeerConnection` から `LibWebrtcC.audioDeviceModuleEnableBuiltInAEC` の呼び出しを削除し、内蔵 AEC 無効化に関するコメントを更新する。再生デバイス (eConsole) と録音デバイスの再適用は CoreAudio2 でも必要なので残す
- `lib/src/ffi/bindings.dart` に `webrtc_AudioDeviceModule_BuiltInAECIsAvailable` を追加し、`_configureWindowsAudioDeviceAfterPeerConnection` の debug ログに `builtin_aec` を出す。不要になった `audioDeviceModuleEnableBuiltInAEC` は削除する
- `test/webrtc_client_test.dart` の音声デバイス補正 API のシンボル解決テストを、新しい `BuiltInAECIsAvailable` を含む形に更新する
- `windows/CMakeLists.txt` の `WHOLEARCHIVE` と libwebrtc-c のエクスポートにより新しいシンボルが DLL に含まれることを、0174 の Windows DLL シンボル解決 CI の対象に追加する

検討したが採用しない候補:

- 内蔵 AEC を維持し、録音開始前に再生を開始する: `AudioState::RemoveReceivingStream()` が最後の受信ストリーム削除で `StopPlayout()` を呼び、`AudioState::AddSendingStream()` は録音開始時に再生開始を保証しないため、録音を再開する経路で再び失敗しうる。sendonly でもスピーカーへ無音を出し続ける必要がある
- APM の AEC3 を明示的に有効化する: libwebrtc-c 0.150.3 は `webrtc_BuiltinAudioProcessingBuilder_Create` しか公開しておらず、`WebRtcVoiceEngine::ApplyOptions()` の後に APM の設定を変更する API が無い。APM の設定 API 追加は CoreAudio2 ADM のファクトリ追加より変更範囲が広い

## 完了条件

- [ ] Windows の実音声デバイス利用時 (`useAudioDevice: true`) に CoreAudio2 ADM が使われる
- [ ] Windows 実機で sendonly / recvonly / sendrecv の音声送信・再生が成立する
- [ ] Windows 実機で内蔵 AEC が使われず APM の AEC3 が有効であることを確認する。`native: windows_audio_fix` の debug ログに `builtin_aec=0` が出て、`WebRtcVoiceEngine::ApplyOptions` の "Disabling EC since built-in EC will be used instead" が出力されず、スピーカー再生中のマイク入力でエコーが抑圧されることを確認する
- [ ] `useAudioDevice: false` (push audio device) の経路に影響がない
- [ ] `scripts/native_deps.json` の libwebrtc-c が新しいファクトリ API を含むリリースへ更新され、Windows の DLL から新しいシンボルが解決できる
- [ ] Windows 実機で手動確認する (CI では音声入力デバイスが使えないため、E2E テストは追加しない)
- [ ] `flutter analyze --fatal-infos` がルート / devtools / e2e_test_app で成功し、関連テストが成功する
- [ ] モックやスタブを使用していない

## 関連 issue

- 0170: Windows で実音声デバイス利用時に音声が送受信できない問題を修正する (closed)。本 issue の前提となる内蔵 AEC 無効化の補正を追加した
- 0172: Windows アプリの COM 初期化要件 (MTA) を扱う (open)。CoreAudio2 ADM も MTA を要求する
- 0174: Windows の DLL で補正 API のシンボル解決を検証する CI を追加する (open)。新しいファクトリと `BuiltInAECIsAvailable` のシンボルを対象に追加する
- 0182: Windows の音声入力デバイス切り替え E2E テストを強化する (open)。録音デバイス再適用の回帰確認に関係する

## pending にする理由

Windows のエコーキャンセルを有効にするには CoreAudio2 ADM へ切り替えるのが、APM の AEC3 を有効に保ったまま録音と再生の依存を解消でき、Sora C++ SDK とも揃う。しかし libwebrtc-c 0.150.3 は `webrtc_AudioDeviceModule_kWindowsCoreAudio2` 定数だけを公開し、`CreateWindowsCoreAudioAudioDeviceModule` を呼ぶ専用ファクトリ API を公開していない。`webrtc_CreateAudioDeviceModule(env, kWindowsCoreAudio2)` は `AudioDeviceModuleImpl::Create` が nullptr を返すため、この定数だけでは切り替えられない。libwebrtc-c 側にファクトリ API が追加され、その API を含むリリースへ `scripts/native_deps.json` を更新できるまで、本リポジトリ側だけでは実装できない。

代替の「内蔵 AEC を維持して録音前に再生を開始する」方式は libwebrtc-c の変更なしで実装できるが、`AudioState` が最後の受信ストリーム削除で再生を停止するため、sendrecv で録音中に再生が止まると内蔵 AEC の DMO に render data が供給されず、送信が止まるおそれがある。APM の AEC3 を明示的に有効化する方式も、libwebrtc-c に APM の設定 API 追加が必要で、CoreAudio2 ADM のファクトリ追加より変更範囲が広い。
