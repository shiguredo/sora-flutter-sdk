// ignore_for_file: public_member_api_docs

import 'dart:ffi';

import 'package:meta/meta.dart';

import 'bindings.dart';

/// simulcast 対応の `VideoEncoderFactory` を生成するラッパーです。
///
/// 既存の encoder factory を包み、WebRTC が C ブリッジ側の `Create`
/// callback を呼び出したときに simulcast adapter を挟んだ encoder を返します。
///
/// コールバックはプラットフォームごとの C ブリッジで実装します。
/// Dart の `NativeCallable.isolateGroupBound` は Dart 3.14 では
/// `--experimental-shared-data` を渡さないと実行時に abort するため、
/// Dart 側に `NativeCallable` を置きません。
///
/// この factory から生成した encoder は初期化時に inner factory を参照する
/// ため、生成した encoder がすべて破棄されるまで、この factory を破棄しては
/// なりません。
class SimulcastVideoEncoderFactory {
  // テスト専用フック。true の間は生成を失敗させ、所有権の後始末を検証する。
  // 通常実行では常に false のまま。
  @visibleForTesting
  static bool forceCreateFailureForTest = false;

  static int _innerDeleteCountForTest = 0;

  // テスト専用フック。生成失敗時に破棄した inner factory の累積数を返す。
  // 通常実行では参照しない。
  @visibleForTesting
  static int get innerDeleteCountForTest => _innerDeleteCountForTest;

  /// [inner] を所有する simulcast 対応の factory を生成します。
  ///
  /// C ブリッジが NULL を返した場合は [inner] を破棄して `StateError` を
  /// 投げます。生成用シンボルの lookup 失敗など生成時の例外でも [inner] を
  /// 破棄して元の例外を再送出します。削除用 FFI シンボルの lookup に失敗した
  /// 場合だけは解放手段がないため [inner] が残ります。
  SimulcastVideoEncoderFactory(
    this._lib,
    Pointer<WebrtcVideoEncoderFactoryUnique> inner,
  ) {
    // 生成に失敗した場合は、呼び出し元から渡された inner をこのクラスで
    // 破棄する。生成用 FFI lookup の例外時も同じ経路で破棄できるよう、
    // 削除用の lookup を先に解決しておく。削除用 lookup 自体の失敗時は
    // 解放できない。
    final deleteFactory = _lib.videoEncoderFactoryUniqueDelete;
    try {
      if (forceCreateFailureForTest) {
        throw StateError('Forced failure for test.');
      }
      final factory = _lib.soraSimulcastVideoEncoderFactoryCreate(inner);
      if (factory == nullptr) {
        throw StateError('Failed to create SimulcastVideoEncoderFactory.');
      }
      _native = factory;
    } catch (_) {
      if (inner != nullptr) {
        deleteFactory(inner);
        _innerDeleteCountForTest++;
      }
      rethrow;
    }
  }

  final LibWebrtcC _lib;
  Pointer<WebrtcVideoEncoderFactoryUnique> _native = nullptr;

  /// `PeerConnectionFactoryDependencies` へ渡す所有ポインタ。
  ///
  /// 呼び出しにより delete 責務をネイティブ側へ移譲し、以降の `dispose()` は
  /// 何もしない。移譲後は `_native` を nullptr にして二重解放を防ぐ。
  Pointer<WebrtcVideoEncoderFactoryUnique> native() {
    final result = _native;
    _native = nullptr;
    return result;
  }

  /// 未移譲の native factory を破棄する。
  ///
  /// 移譲済みの場合は何もしない。破棄すると内包する元 factory も解放される。
  void dispose() {
    if (_native != nullptr) {
      _lib.videoEncoderFactoryUniqueDelete(_native);
      _native = nullptr;
    }
  }
}
