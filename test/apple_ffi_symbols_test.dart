import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

/// Apple 向け XCFramework には存在しないシンボル。
///
/// `lib/src/ffi/bindings.dart` は全プラットフォーム共通のため、
/// Android / Linux 専用の C API も含まれている。Apple 向けの
/// `ffi_symbols.txt` からはこれらを除いたものを期待値とする。
const _nonAppleSymbols = <String>{
  // Android の JNI 連携用。
  'jni_JNIEnv_DeleteLocalRef',
  'jni_JNIEnv_ExceptionCheck',
  'jni_JNIEnv_ExceptionClear',
  'jni_JNIEnv_GetMethodID',
  'jni_JNIEnv_NewObjectA',
  'webrtc_GetClass',
  'webrtc_JavaToNativeVideoDecoderFactory',
  'webrtc_JavaToNativeVideoEncoderFactory',
  'webrtc_jni_AttachCurrentThreadIfNeeded',
  'sora_android_create_audio_device_module',
  'sora_android_set_system_tls_cert_verifier',
  // Linux / Windows の ADM 生成用。
  'sora_create_audio_device_module',
};

/// `lib/src/ffi/bindings.dart` から FFI のシンボル名を抽出する。
///
/// `lookupFunction<...>('name')` と `_lookup('name')` のリテラルだけを対象とし、
/// 変数経由の lookup は対象外とする。フォーマッタによる空白や改行の違いは
/// 吸収する。
Set<String> _extractBindingSymbols(String source) {
  final symbols = <String>{};

  final functionPattern = RegExp(
    r"lookupFunction<.*?>\s*\(\s*'([A-Za-z0-9_]+)'\s*,?\s*\)",
    dotAll: true,
  );
  for (final match in functionPattern.allMatches(source)) {
    symbols.add(match.group(1)!);
  }

  final constantPattern = RegExp(r"_lookup\(\s*'([A-Za-z0-9_]+)'");
  for (final match in constantPattern.allMatches(source)) {
    symbols.add(match.group(1)!);
  }

  return symbols;
}

/// `ffi_symbols.txt` を読み、コメントと空行を除いたシンボル一覧を返す。
List<String> _readSymbolList(String path) {
  return File(path)
      .readAsLinesSync()
      .map((line) => line.trim())
      .where((line) => line.isNotEmpty && !line.startsWith('#'))
      .toList();
}

void main() {
  group('Apple 向け FFI シンボル一覧', () {
    // 一覧の生成元と生成結果がずれると、実行時に dlsym が失敗する。
    // CI で Apple をビルドする前にここで差分を検出する。
    final bindingsSource = File('lib/src/ffi/bindings.dart').readAsStringSync();
    final bindingSymbols = _extractBindingSymbols(bindingsSource);
    final expectedSymbols =
        (bindingSymbols.difference(_nonAppleSymbols).toList()..sort());

    test('macOS の一覧が bindings.dart の内容と一致する', () {
      final actualSymbols = _readSymbolList('macos/sora_sdk/ffi_symbols.txt')
        ..sort();

      expect(actualSymbols, expectedSymbols);
      expect(actualSymbols.toSet().length, actualSymbols.length);
    });

    test('iOS の一覧が bindings.dart の内容と一致する', () {
      final actualSymbols = _readSymbolList('ios/sora_sdk/ffi_symbols.txt')
        ..sort();

      expect(actualSymbols, expectedSymbols);
      expect(actualSymbols.toSet().length, actualSymbols.length);
    });
  });
}
