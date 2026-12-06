# Windows の DLL で補正 API のシンボル解決を検証する CI を追加する

- Created: 2026-09-14
- Completed: {YYYY-MM-DD}
- Branch: feature/add-windows-dll-symbol-resolution-ci
- Polished: 2026-12-06

## 目的

libwebrtc-c の更新やリンク設定の変更で Windows の `sora_sdk_plugin.dll` からシンボルが欠けた場合に、Windows 実機で実行するまで気付けない状態を防ぐこと。

## 現状

- `lib/src/ffi/bindings.dart` の `LibWebrtcC` と `WebrtcConstants` は各シンボルを `late final` で遅延 lookup するため、シンボルが見つからない場合は初回アクセス時に `ArgumentError` になる
- Windows の DLL は `windows/CMakeLists.txt` の `WHOLEARCHIVE` と libwebrtc-c の `dllexport` で C API シンボルをエクスポートしている
- シンボル解決テスト (`test/webrtc_client_test.dart` の「音声デバイス補正 API のバインディング」) は Linux の FFI ジョブでのみ実行される
- `.github/workflows/ci.yml` の `build-windows` は devtools と e2e_test_app をビルドするだけでテストを実行しない
- E2E Test の Windows ジョブは `useAudioDevice: false` (push audio device) で動くため補正処理が早期 return し、補正 API の lookup は実行されない

## 設計方針

候補:

- `build-windows` の devtools ビルド後に、Linux ジョブの `LD_LIBRARY_PATH` と `SORA_FFI_TEST_LIBRARY_PATH` の設定に対応させて、`PATH` へ `devtools/build/windows/x64/runner/Release` の絶対パスを追加し、`SORA_FFI_TEST_LIBRARY_PATH` へ同ディレクトリの `sora_sdk_plugin.dll` の絶対パスを指定して `flutter test test/webrtc_client_test.dart` を実行する。`SORA_FFI_TEST_LIBRARY_PATH` はファイルの絶対パスでなければならず (`test/support/ffi_test_environment.dart` の `prepareFfiTestEnvironment`)、`lib/src/ffi/library_loader.dart` の `loadLibWebrtcC` は Windows で `sora_sdk_plugin.dll` をベース名で開くため `PATH` が必要である。シンボル解決と `kWindowsDefaultDevice == -2` の両方を検証できる
- `dumpbin /exports` で `sora_sdk_plugin.dll` のエクスポートテーブルに `webrtc_AudioDeviceModule_EnableBuiltInAEC` / `webrtc_AudioDeviceModule_SetPlayoutDeviceWithWindowsDeviceType` / `webrtc_AudioDeviceModule_kDefaultDevice` が含まれることを確認する。定数値は Linux テストで確認済みのため export の有無だけを守る最小構成

どちらも `Upload devtools Windows artifact` より前に置き、Windows runner での安定性を確認して採用する。

あわせて、候補 1 を採用する場合は、`test/webrtc_client_test.dart` の「音声デバイス補正 API のバインディング」 group のコメントにある「libsora_sdk (CI では Linux)」を、Linux では `libsora_sdk.so`、Windows では `sora_sdk_plugin.dll` を対象にし、CI で両方を実行する旨へ更新する。候補 2 を採用する場合はテストの実行環境が変わらないため、コメントはそのままでよい。

## 完了条件

- [ ] `build-windows` で補正 API のシンボル解決 (または export の有無) が検証され、欠落時に CI が失敗する
- [ ] 採用した方式に合わせて `test/webrtc_client_test.dart` の group コメントが実際の CI 実行環境と一致している
- [ ] 追加したステップが Windows runner で安定して成功する
- [ ] 既存の CI 実行時間への影響が許容範囲である
- [ ] モックやスタブを使用していない

## 関連 issue

- 0170: Windows で実音声デバイス利用時に音声が送受信できない問題を修正する
