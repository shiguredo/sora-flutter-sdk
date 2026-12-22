import 'dart:convert';
import 'dart:ffi';

import 'package:ffi/ffi.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:sora_sdk/src/ffi/bindings.dart';
import 'package:sora_sdk/src/ffi/simulcast_video_encoder_factory.dart'
    show SimulcastVideoEncoderFactory;

import 'support/ffi_test_environment.dart';

/// テスト用に builtin factory を生成する。
Pointer<WebrtcVideoEncoderFactoryUnique> _createBuiltinFactory(LibWebrtcC lib) {
  final factory = lib.createBuiltinVideoEncoderFactory();
  if (factory == nullptr) {
    throw TestFailure('テスト用の video encoder factory を生成できません。');
  }
  return factory;
}

/// null のポインタを検出した場合はテストを即座に失敗させる。
Pointer<T> _requirePointer<T extends NativeType>(
  Pointer<T> pointer,
  String message,
) {
  if (pointer == nullptr) {
    throw TestFailure(message);
  }
  return pointer;
}

/// 2 つの SdpVideoFormat vector が同じ要素を同じ順序で保持するかを返す。
bool _formatVectorsEqual(
  LibWebrtcC lib,
  Pointer<WebrtcSdpVideoFormatVector> lhs,
  Pointer<WebrtcSdpVideoFormatVector> rhs,
) {
  final lhsSize = lib.sdpVideoFormatVectorSize(lhs);
  final rhsSize = lib.sdpVideoFormatVectorSize(rhs);
  if (lhsSize != rhsSize) {
    return false;
  }
  for (var i = 0; i < lhsSize; i++) {
    final lhsFormat = _requirePointer(
      lib.sdpVideoFormatVectorGet(lhs, i),
      'SdpVideoFormat が取得できません。',
    );
    final rhsFormat = _requirePointer(
      lib.sdpVideoFormatVectorGet(rhs, i),
      'SdpVideoFormat が取得できません。',
    );
    if (lib.sdpVideoFormatIsEqual(lhsFormat, rhsFormat) == 0) {
      return false;
    }
  }
  return true;
}

/// 名前からテスト用の SdpVideoFormat を生成する。
Pointer<WebrtcSdpVideoFormatUnique> _createFormat(LibWebrtcC lib, String name) {
  final namePtr = name.toNativeUtf8();
  try {
    return _requirePointer(
      lib.sdpVideoFormatNew(namePtr.cast<Char>(), utf8.encode(name).length),
      'SdpVideoFormat を生成できません。',
    );
  } finally {
    malloc.free(namePtr);
  }
}

void main() {
  final ffiTestEnvironment = prepareFfiTestEnvironment();

  group('SimulcastVideoEncoderFactory', () {
    late LibWebrtcC lib;

    setUpAll(() {
      // プラットフォームごとの読み込みと Windows のブリッジ DLL の扱いは
      // 共通ヘルパーへ集約している。
      lib = createFfiTestLibrary();
    });

    test('C ブリッジは null の factory を受け取ると nullptr を返す', () {
      // C ブリッジ単体の null 入力の扱いを確認する。Dart 側の事前条件は
      // 別のテストで確認する。
      expect(lib.soraSimulcastVideoEncoderFactoryCreate(nullptr), nullptr);
    });

    test('Dart 側のコンストラクタは null の factory で StateError を投げる', () {
      expect(
        () => SimulcastVideoEncoderFactory(lib, nullptr),
        throwsStateError,
      );
    });

    test('Dart 側の生成失敗経路で inner factory を破棄する', () {
      final inner = _createBuiltinFactory(lib);
      final before = SimulcastVideoEncoderFactory.innerDeleteCountForTest;
      // C ブリッジの失敗ではなく、テスト専用フックで Dart 側に例外を発生させ、
      // catch 節が実 C API の delete を呼ぶことを確認する。
      SimulcastVideoEncoderFactory.forceCreateFailureForTest = true;
      try {
        expect(
          () => SimulcastVideoEncoderFactory(lib, inner),
          throwsStateError,
        );
        expect(
          SimulcastVideoEncoderFactory.innerDeleteCountForTest,
          before + 1,
          reason: '生成失敗時に inner factory が破棄されること',
        );
      } finally {
        SimulcastVideoEncoderFactory.forceCreateFailureForTest = false;
      }
    });

    test('GetSupportedFormats() のコールバックが inner と同じ形式を返す', () {
      final inner = _createBuiltinFactory(lib);
      final wrapper = SimulcastVideoEncoderFactory(lib, inner);
      final wrapped = _requirePointer(
        wrapper.native(),
        'wrapper factory を取得できません。',
      );

      Pointer<WebrtcSdpVideoFormatVector>? innerFormats;
      Pointer<WebrtcSdpVideoFormatVector>? wrappedFormats;
      try {
        final innerRaw = _requirePointer(
          lib.videoEncoderFactoryUniqueGet(inner),
          'inner factory の raw ポインタを取得できません。',
        );
        final wrappedRaw = _requirePointer(
          lib.videoEncoderFactoryUniqueGet(wrapped),
          'wrapper factory の raw ポインタを取得できません。',
        );
        final innerFormatsLocal = _requirePointer(
          lib.videoEncoderFactoryGetSupportedFormats(innerRaw),
          'inner factory の対応形式を取得できません。',
        );
        innerFormats = innerFormatsLocal;
        final wrappedFormatsLocal = _requirePointer(
          lib.videoEncoderFactoryGetSupportedFormats(wrappedRaw),
          'wrapper factory の対応形式を取得できません。',
        );
        wrappedFormats = wrappedFormatsLocal;

        expect(
          lib.sdpVideoFormatVectorSize(wrappedFormatsLocal),
          greaterThan(0),
          reason: '対応形式が 1 件以上あること',
        );
        expect(
          _formatVectorsEqual(lib, wrappedFormatsLocal, innerFormatsLocal),
          isTrue,
          reason: 'wrapper が inner と同じ形式を返すこと',
        );
      } finally {
        if (wrappedFormats != null) {
          lib.sdpVideoFormatVectorDelete(wrappedFormats);
        }
        if (innerFormats != null) {
          lib.sdpVideoFormatVectorDelete(innerFormats);
        }
        lib.videoEncoderFactoryUniqueDelete(wrapped);
      }
    });

    test('Create() のコールバックが encoder を生成して返す', () {
      final wrapper = SimulcastVideoEncoderFactory(
        lib,
        _createBuiltinFactory(lib),
      );
      final wrapped = _requirePointer(
        wrapper.native(),
        'wrapper factory を取得できません。',
      );

      // inner の builtin factory が対応する形式で encoder を生成できることを
      // 確認する。adapter を挟むこと自体は別のテストで確認する。
      Pointer<WebrtcSdpVideoFormatVector>? formats;
      Pointer<WebrtcEnvironment>? env;
      Pointer<WebrtcVideoEncoderUnique>? encoder;
      try {
        final wrappedRaw = _requirePointer(
          lib.videoEncoderFactoryUniqueGet(wrapped),
          'wrapper factory の raw ポインタを取得できません。',
        );
        final formatsLocal = _requirePointer(
          lib.videoEncoderFactoryGetSupportedFormats(wrappedRaw),
          'wrapper factory の対応形式を取得できません。',
        );
        formats = formatsLocal;
        expect(lib.sdpVideoFormatVectorSize(formatsLocal), greaterThan(0));

        final envLocal = _requirePointer(
          lib.createEnvironment(),
          'WebRTC 実行環境を生成できません。',
        );
        env = envLocal;
        final format = _requirePointer(
          lib.sdpVideoFormatVectorGet(formatsLocal, 0),
          'SdpVideoFormat を取得できません。',
        );
        final encoderLocal = _requirePointer(
          lib.videoEncoderFactoryCreate(wrappedRaw, envLocal, format),
          'encoder を生成できません。',
        );
        encoder = encoderLocal;
      } finally {
        if (encoder != null) {
          lib.videoEncoderUniqueDelete(encoder);
        }
        if (env != null) {
          lib.environmentDelete(env);
        }
        if (formats != null) {
          lib.sdpVideoFormatVectorDelete(formats);
        }
        lib.videoEncoderFactoryUniqueDelete(wrapped);
      }
    });

    test('Create() のコールバックが inner の生成できない形式でも encoder を返す', () {
      final inner = _createBuiltinFactory(lib);
      final innerRaw = _requirePointer(
        lib.videoEncoderFactoryUniqueGet(inner),
        'inner factory の raw ポインタを取得できません。',
      );
      final wrapper = SimulcastVideoEncoderFactory(lib, inner);
      final wrapped = _requirePointer(
        wrapper.native(),
        'wrapper factory を取得できません。',
      );

      Pointer<WebrtcSdpVideoFormatUnique>? format;
      Pointer<WebrtcEnvironment>? env;
      Pointer<WebrtcVideoEncoderUnique>? innerEncoder;
      Pointer<WebrtcVideoEncoderUnique>? wrappedEncoder;
      try {
        // inner が encoder を生成できない未対応形式を渡す。wrapper の Create が
        // inner へ単純委譲していれば nullptr になる。ここでは wrapper が
        // 非 nullptr の encoder を返すことまでを確認する。
        final wrappedRaw = _requirePointer(
          lib.videoEncoderFactoryUniqueGet(wrapped),
          'wrapper factory の raw ポインタを取得できません。',
        );
        final envLocal = _requirePointer(
          lib.createEnvironment(),
          'WebRTC 実行環境を生成できません。',
        );
        env = envLocal;
        final formatLocal = _createFormat(lib, 'UNSUPPORTED_CODEC_FOR_TEST');
        format = formatLocal;
        final formatRaw = _requirePointer(
          lib.sdpVideoFormatUniqueGet(formatLocal),
          'SdpVideoFormat の raw ポインタを取得できません。',
        );
        innerEncoder = lib.videoEncoderFactoryCreate(
          innerRaw,
          envLocal,
          formatRaw,
        );
        if (innerEncoder != nullptr) {
          throw TestFailure('未対応の形式で inner factory が encoder を生成しました。');
        }
        final wrappedEncoderLocal = _requirePointer(
          lib.videoEncoderFactoryCreate(wrappedRaw, envLocal, formatRaw),
          'wrapper factory が adapter を返しません。',
        );
        wrappedEncoder = wrappedEncoderLocal;
      } finally {
        if (wrappedEncoder != null) {
          lib.videoEncoderUniqueDelete(wrappedEncoder);
        }
        if (innerEncoder != null && innerEncoder != nullptr) {
          lib.videoEncoderUniqueDelete(innerEncoder);
        }
        if (format != null) {
          lib.sdpVideoFormatUniqueDelete(format);
        }
        if (env != null) {
          lib.environmentDelete(env);
        }
        lib.videoEncoderFactoryUniqueDelete(wrapped);
      }
    });

    test('SdpVideoFormat の完全一致比較が異なる形式を区別する', () {
      Pointer<WebrtcSdpVideoFormatUnique>? vp8;
      Pointer<WebrtcSdpVideoFormatUnique>? vp9;
      try {
        vp8 = _createFormat(lib, 'VP8');
        vp9 = _createFormat(lib, 'VP9');
        final vp8Raw = _requirePointer(
          lib.sdpVideoFormatUniqueGet(vp8),
          'VP8 の raw SdpVideoFormat を取得できません。',
        );
        final vp9Raw = _requirePointer(
          lib.sdpVideoFormatUniqueGet(vp9),
          'VP9 の raw SdpVideoFormat を取得できません。',
        );
        expect(
          lib.sdpVideoFormatIsEqual(vp8Raw, vp9Raw),
          0,
          reason: '異なる形式は等しくないこと',
        );
      } finally {
        if (vp8 != null) {
          lib.sdpVideoFormatUniqueDelete(vp8);
        }
        if (vp9 != null) {
          lib.sdpVideoFormatUniqueDelete(vp9);
        }
      }
    });

    test('dispose() を二回呼んでも安全である', () {
      final inner = _createBuiltinFactory(lib);
      final factory = SimulcastVideoEncoderFactory(lib, inner);
      // 1 回目の dispose() で C 側の OnDestroy を通る。生成した inner factory の
      // 解放自体は直接観測しないが、二重解放せず完了することを確認する。
      factory.dispose();
      // 二回目は native pointer が nullptr のため何もしない。
      expect(() => factory.dispose(), returnsNormally);
    });

    test('native() で所有権を移譲した後は dispose() が何もしない', () {
      final inner = _createBuiltinFactory(lib);
      final factory = SimulcastVideoEncoderFactory(lib, inner);
      final nativeFactory = factory.native();
      expect(nativeFactory, isNot(nullptr));
      // native() は所有権を呼び出し側へ移す。ここで解放すると内包する
      // factory も破棄される。
      expect(
        () => lib.videoEncoderFactoryUniqueDelete(nativeFactory),
        returnsNormally,
      );
      // 移譲済みなので dispose() は二重解放しない。
      expect(() => factory.dispose(), returnsNormally);
    });

    test('native() を二回呼ぶと二回目は nullptr を返す', () {
      final inner = _createBuiltinFactory(lib);
      final factory = SimulcastVideoEncoderFactory(lib, inner);
      final nativeFactory = factory.native();
      expect(nativeFactory, isNot(nullptr));
      // 所有権は一度しか移譲しない。
      expect(factory.native(), nullptr);
      lib.videoEncoderFactoryUniqueDelete(nativeFactory);
    });

    test('dispose() 後に native() を呼ぶと nullptr を返す', () {
      final inner = _createBuiltinFactory(lib);
      final factory = SimulcastVideoEncoderFactory(lib, inner);
      factory.dispose();
      expect(factory.native(), nullptr);
    });
  }, skip: ffiTestEnvironment.skipReason);
}
