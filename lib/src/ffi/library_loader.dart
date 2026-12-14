// ignore_for_file: public_member_api_docs
// libwebrtc-c のプラットフォーム別 DynamicLibrary ロード

import 'dart:ffi';
import 'dart:io';

// プラットフォームに応じて libwebrtc-c を含む共有ライブラリをロードする。
//
// Android / Linux / Windows は共有ライブラリを明示的に開き、
// iOS / macOS はアプリプロセスに静的リンクされたシンボルを
// `DynamicLibrary.process()` から解決する。
// Windows は C API の webrtc.dll と sora_* ブリッジの sora_sdk_plugin.dll を
// 分けて開く。
DynamicLibrary loadLibWebrtcC() {
  if (Platform.isAndroid) {
    // Android: libsora_sdk.so に libwebrtc-c.a + libwebrtc.a が静的リンク済み
    return DynamicLibrary.open('libsora_sdk.so');
  }
  if (Platform.isIOS || Platform.isMacOS) {
    // iOS/macOS: フレームワークに静的リンク済み
    return DynamicLibrary.process();
  }
  if (Platform.isLinux) {
    return DynamicLibrary.open('libsora_sdk.so');
  }
  if (Platform.isWindows) {
    // Windows は libwebrtc-c を webrtc.dll に分離している。
    return DynamicLibrary.open('webrtc.dll');
  }
  throw UnsupportedError('Unsupported platform: ${Platform.operatingSystem}');
}

// Windows のプラグイン DLL (sora_* ブリッジ) をロードする。
//
// Windows 以外では C API と同じライブラリにブリッジが含まれるため、
// loadLibWebrtcC と同じものを返す。
DynamicLibrary loadSoraSdkBridge() {
  if (Platform.isWindows) {
    return DynamicLibrary.open('sora_sdk_plugin.dll');
  }
  return loadLibWebrtcC();
}
