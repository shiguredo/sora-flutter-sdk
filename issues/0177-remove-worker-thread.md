# webrtc-rs の worker_thread 削除に追随する

- Created: 2026-09-15
- Completed: {YYYY-MM-DD}
- Branch: feature/remove-worker-thread
- Polished: 2026-12-12
- Deps-Closed: 0176

## 目的

libwebrtc の issue 558821261「Deprecate and remove PeerConnectionFactoryDependencies::worker_thread」で `PeerConnectionFactoryDependencies::worker_thread` が非推奨になり、最終的に削除される。webrtc-rs は 0.156.2 で C API の `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` を削除した。

本リポジトリは libwebrtc を直接使わず、shiguredo/webrtc-rs が提供する C API (libwebrtc_c) のリリース済みバイナリを `scripts/native_deps.json` で pin して使っている。C API から `set_worker_thread` が削除されると、現行のバインディングと `libwebrtc_c_api.ldflags` が解決できなくなる。`issues/closed/0176-refactor-unify-worker-thread.md` (方針 1) で専用 worker thread は使わなくなっているが、C API の参照が残るため、pin を更新するのと同じ変更で参照を全て削除する。本 issue は安定版 0.157.0 (M157) への追随までを扱い、M160 系への更新は `issues/0186-update-libwebrtc-to-m160.md` で行う。

## 現状

- 方針 1 の後も C API の `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` を参照する箇所が残る。
  - `lib/src/ffi/bindings.dart` の手書きバインディング `pcFactoryDependenciesSetWorkerThread`
  - `android/src/main/cpp/libwebrtc_c_api.ldflags` と `linux/libwebrtc_c_api.ldflags` の `-Wl,--undefined=webrtc_PeerConnectionFactoryDependencies_set_worker_thread` (dart:ffi が実行時にシンボルを解決するため、リンカから消えないように列挙している)
- 方針 1 で `pcFactoryDependenciesSetWorkerThread` に network thread を渡している `_ensureSharedFactory()` の呼び出しも本 issue で削除する。
- 前提条件は満たされている。webrtc-rs 0.156.2 が C API から `set_worker_thread` を削除してリリース済みであり、0.157.0 も同じく削除済みである。0.156.2 以降の libwebrtc_c に更新すれば着手できる。
- 現在の pin は `scripts/native_deps.json` の `libwebrtc_c` が `0.150.3`、`webrtc` が `m150.7871.3.1` である。
- iOS / macOS の `ios/sora_sdk/Package.swift` と `macos/sora_sdk/Package.swift` は `libwebrtc_c` の XCFramework を参照している。`lib/src/sora_sdk_version.g.dart` は `libwebrtc_c` のバージョンを表示している。
- `libwebrtc_c` 0.150.3 から 0.157.0 の間で、`webrtc_PeerConnectionFactoryInterface_CreateAudioSource` に `const struct webrtc_AudioOptions* options` 引数が追加され、`webrtc_Thread_Start` の戻り値が `void` から `int` に変わっている。現行の `lib/src/ffi/bindings.dart` の `pcFactoryCreateAudioSource` は 2 引数、`threadStart` は `Void` 戻り値で宣言しており、`lib/src/sora_media_devices.dart` の `createAudioTrack` は `pcFactoryCreateAudioSource` を 2 引数で呼んでいる。`webrtc_AudioOptions_new` / `webrtc_AudioOptions_delete` のバインディングは無い。
- `_ensureSharedFactory()` には「未設定にすると libwebrtc 内部で専用の worker thread が生成されるため、明示的に渡す」という、0.157.0 では成り立たないコメントが残っている。

## 設計方針

- `scripts/native_deps.json` の `libwebrtc_c` を `0.157.0`、`webrtc` を `m157.8103.4.0` に更新する。`libwebrtc_c.apple_xcframework.checksum`、`libwebrtc_c.archives` と `webrtc.archives` の Android / Linux / Windows 向け SHA-256 も対象リリースの値に更新する。Apple 側は `scripts/update_apple_native_binary.dart` で `Package.swift` を同期し、`lib/src/sora_sdk_version.g.dart` は `scripts/generate_sdk_version.dart` で更新する。
  - 0.157.0 は `set_worker_thread` を削除した 0.156.2 以降の安定版であり、`webrtc` のビルド元は `m157.8103.4.0` である。M160 系への更新は `issues/0186-update-libwebrtc-to-m160.md` で行うため、本 issue では扱わない。
  - `linux_ubuntu_22_04_x86_64` が `issues/0184-remove-linux-ubuntu-22-04-native-deps.md` で削除済みの場合は、その定義を復活させず残りのアーカイブだけを更新する。
- `README.md` の libwebrtc バッジを `157.8103` / `branch-heads/8103` に更新する。M160 への更新時に 0186 で `160.8195` へ更新する。
- 同じ変更で `lib/src/ffi/bindings.dart` の `pcFactoryDependenciesSetWorkerThread`、`lib/src/ffi/webrtc_client.dart` の `_ensureSharedFactory()` の呼び出し、`android/src/main/cpp/libwebrtc_c_api.ldflags` / `linux/libwebrtc_c_api.ldflags` の該当行を削除する。`_ensureSharedFactory()` の「未設定にすると libwebrtc 内部で専用の worker thread が生成されるため、明示的に渡す」というコメントは削除し、network thread が worker thread を兼ねる旨に更新する。
- バインディングを残したまま C API が削除されると、`late final` の lookup が初回アクセス時に `Failed to lookup symbol` で失敗する。`libwebrtc_c_api.ldflags` の該当行を残したまま C API が削除されると Android / Linux のリンクが失敗する。このため pin の更新と削除は同時に行う必要がある。
- `webrtc_AudioOptions` の `Opaque` 型と、`webrtc_AudioOptions_new` / `webrtc_AudioOptions_delete` を lookup するバインディングを `lib/src/ffi/bindings.dart` に追加する。`pcFactoryCreateAudioSource` を 3 引数に変更し、`lib/src/sora_media_devices.dart` の `createAudioTrack` で既定の `AudioOptions` を生成して渡し (nullptr は不可)、呼び出し後に削除する。
- `webrtc_AudioOptions_new` / `webrtc_AudioOptions_delete` は dart:ffi が実行時に解決するため、`android/src/main/cpp/libwebrtc_c_api.ldflags` と `linux/libwebrtc_c_api.ldflags` に `-Wl,--undefined=webrtc_AudioOptions_new` と `-Wl,--undefined=webrtc_AudioOptions_delete` を追加する。
- `threadStart` を `Int32 Function` に変更し、`_ensureSharedFactory()` で戻り値が 0 の場合はスレッド起動失敗として扱う。
- 0.157.0 の `bindings.rs` と `include/webrtc_c` を正として、`lib/src/ffi/bindings.dart` が参照する libwebrtc_c の C API シンボル (`sora_*` を除く) がすべて存在し、シグネチャが一致することを確認する。上記以外の差分があれば、同じ変更でバインディングとその呼び出し側を追従する。
- Windows 向け `libwebrtc_c` は 0.156.2 以降 clang-cl と libc++ でビルドされている。MSVC でビルドする既存の Windows プラグインがリンクできることを確認し、リンクできない場合は原因を記録して実装を止める。

## 完了条件

- [ ] `scripts/native_deps.json` の `libwebrtc_c` が `0.157.0`、`webrtc` が `m157.8103.4.0` に更新され、`apple_xcframework.checksum`、`libwebrtc_c.archives` と `webrtc.archives` の各プラットフォームの SHA-256 も対象リリースの値に更新されている。
- [ ] iOS / macOS の `Package.swift` と `lib/src/sora_sdk_version.g.dart` が 0.157.0 を参照し、`lib/src/sora_sdk_version.g.dart` の libwebrtc 表示が `Shiguredo-Build M157` になっている。
- [ ] `README.md` の libwebrtc バッジが `157.8103` と `branch-heads/8103` になっている。
- [ ] `scripts/native_deps.json`、`ios/sora_sdk/Package.swift`、`macos/sora_sdk/Package.swift`、`lib/src/sora_sdk_version.g.dart`、`README.md` に `0.150.3`、`m150.7871.3.1`、`150.7871` が残っていない。
- [ ] `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` と `pcFactoryDependenciesSetWorkerThread` の参照が `lib/`、`test/`、`android/`、`linux/`、`windows/` に 0 件になっている (issue ファイルと `CHANGELOG.md` は対象外)。
- [ ] `_ensureSharedFactory()` から worker thread を明示的に渡す理由のコメントが削除され、network thread が worker thread を兼ねる旨になっている。
- [ ] `lib/src/ffi/bindings.dart` が参照する libwebrtc_c の C API シンボル (`webrtc_*` / `std_*` / `jni_*`) が 0.157.0 の配布物に含まれる libwebrtc_c と webrtc の静的ライブラリにすべて存在し、`pcFactoryCreateAudioSource` の 3 引数化と `threadStart` の `int` 戻り値化に追従し、`threadStart` が 0 を返した場合を起動失敗として扱っている (`sora_*` はプラグイン側のシンボルのため対象外)。
- [ ] `webrtc_AudioOptions_new` / `webrtc_AudioOptions_delete` のバインディングが追加され、`lib/src/sora_media_devices.dart` の `createAudioTrack` が既定の `AudioOptions` を渡して呼び出し後に削除しており、`android/src/main/cpp/libwebrtc_c_api.ldflags` と `linux/libwebrtc_c_api.ldflags` に両シンボルが追加されている。
- [ ] `flutter analyze --fatal-infos lib test` と `flutter test` が成功する。
- [ ] Android / Linux / Windows のビルドが成功する (Windows は clang-cl / libc++ 製の `libwebrtc_c` を MSVC のプラグインからリンクできること。リンクできない場合は原因を記録して実装を止める)。
- [ ] iOS / macOS の Swift Package Manager による XCFramework 取得とビルドが成功する (CI で確認)。
- [ ] `build-apple` の iOS privacy manifest 検査が成功する (WebRTC の更新で Required Reason API のカテゴリが増えた場合は `ios/sora_sdk/Sources/sora_sdk/Resources/PrivacyInfo.xcprivacy` を更新する)。
- [ ] macOS の E2E で接続できることを確認する。
- [ ] モックやスタブを使用していない。
- [ ] `CHANGELOG.md` の `## develop` に `[UPDATE]` で libwebrtc_c の更新を追記し、worker thread の参照削除を `### misc` に追記する (`## develop` が無い場合は作成する。`shiguredo-changelog` に従う)。

## 関連

- `issues/closed/0176-refactor-unify-worker-thread.md` (方針 1。専用 worker thread をやめて network thread に統一する。マージ済み)
- `issues/0186-update-libwebrtc-to-m160.md` (後続。M160 系への更新は 0186 で行う。0186 は本 issue を `Deps-Open` に持つ)
- `issues/0153-other-check-jni-zero-dontwarn-after-m151.md` (本 issue の pin 更新後に M151 以降の `webrtc.jar` を確認する)
- `issues/0184-remove-linux-ubuntu-22-04-native-deps.md` (`linux_ubuntu_22_04_x86_64` の削除。削除済みなら 22.04 の SHA-256 更新は不要)
- `issues/closed/0154-update-webrtc-build-to-m150-latest.md` (native 依存の pin 更新手順)
- webrtc-rs 0.156.2: https://github.com/shiguredo/webrtc-rs/releases/tag/0.156.2
- webrtc-rs 0.157.0: https://github.com/shiguredo/webrtc-rs/releases/tag/0.157.0
- webrtc-rs 0.160.0-canary.0: https://github.com/shiguredo/webrtc-rs/releases/tag/0.160.0-canary.0
- libwebrtc issue 558821261: https://issues.chromium.org/issues/558821261
