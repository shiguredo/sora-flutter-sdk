# libwebrtc を m160 に上げる

- Created: 2026-12-08
- Completed: 2026-12-16
- Branch: feature/update-libwebrtc-to-m160
- Polished: 2026-12-08
- Deps-Open: 0177

## 目的

現在の SDK は libwebrtc M150 (`m150.7871.3.1`) を pin しており、M151 から M160 までの上流の変更が入っていない。最新の webrtc-build リリースである [`m160.8195.0.1`](https://github.com/shiguredo-webrtc-build/webrtc-build/releases/tag/m160.8195.0.1) に追随し、WebRTC 本体と libwebrtc_c を M160 へ更新する。libwebrtc_c は M160 対応の [`0.160.0-canary.0`](https://github.com/shiguredo/webrtc-rs/releases/tag/0.160.0-canary.0) を pin する (`0.160.0` の安定版が公開されていて、ビルド元が `m160.8195.0.1` である場合に限りそちらを優先する)。

M151 以降には、Android の `webrtc.jar` に JNI Zero の生成クラスが収録される変更 (M151)、libwebrtc_c の `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` の削除 (webrtc-rs `0.156.2`)、統計項目 `totalEncodedBytesTarget` の削除 (M157) など、この SDK のビルドと実行に影響する変更が含まれている。M160 へ更新してこれらの上流変更を取り込み、今後の libwebrtc 更新の基点を最新化する。

## 現状

- `scripts/native_deps.json` の `libwebrtc_c.version` は `0.150.3`、`webrtc.version` は `m150.7871.3.1` である。
- Android / Linux / Windows は `scripts/fetch_native_deps.dart` が `libwebrtc_c` と `webrtc` のアーカイブを取得する。`libwebrtc_c` は webrtc-rs のリリース、`webrtc` は webrtc-build のリリースから取得する。
- iOS / macOS は `ios/sora_sdk/Package.swift` と `macos/sora_sdk/Package.swift` が webrtc-rs の `libwebrtc_c.xcframework.zip` (`0.150.3`) を参照している。
- `lib/src/sora_sdk_version.g.dart` は `libwebrtc_c` `0.150.3` と `Shiguredo-Build M150` を表示している。
- `lib/src/sora_connection_signaling.dart` の connect メッセージは `SoraSDKVersionGen.libwebrtc` を `libwebrtc` として送信する。SDK が申告する libwebrtc のバージョンも M150 のままである。
- `README.md` の libwebrtc バッジは `150.7871` で、`branch-heads/7871` を参照している。
- `lib/src/ffi/bindings.dart` の `pcFactoryDependenciesSetWorkerThread` と、`lib/src/ffi/webrtc_client.dart` の `_ensureSharedFactory()` が `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` を参照している。`android/src/main/cpp/libwebrtc_c_api.ldflags` と `linux/libwebrtc_c_api.ldflags` にも同シンボルが列挙されている。
- libwebrtc_c `0.156.2` で `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` が削除されている。`0.160.0-canary.0` の `libwebrtc_c.a` にもこのシンボルは存在しない。
- webrtc-rs の最新の安定版は `0.157.0` (`m157.8103.4.0`、2026-11-11 公開)、最新の canary は `0.160.0-canary.0` (`m160.8195.0.1`、2026-12-08 公開) である。
  - `0.160.0-canary.0` の `Cargo.toml` の `package.metadata.external-dependencies.webrtc-build.version` は `m160.8195.0.1` であり、ビルド元が本 issue の対象と一致する。
  - webrtc-rs の develop も `m160.8195.0.1` に更新済みである。
  - `0.160.0` の安定版は 2026-12-08 時点で未公開である。
- webrtc-build `m160.8195.0.1` は 2026-12-07 に公開されている。Android / Linux / Windows 向けアーカイブのチェックサムは `m160.8195.0.0` と異なる。

## 設計方針

- `scripts/native_deps.json` を依存関係の正本として更新する。
  - `webrtc.version` を `m160.8195.0.1` に更新する。
  - `libwebrtc_c.version` を `0.160.0-canary.0` に更新する。`0.160.0` の安定版が公開されていて、ビルド元が `m160.8195.0.1` である場合に限りそちらを優先する。いずれも `Cargo.toml` の `package.metadata.external-dependencies.webrtc-build.version` が `m160.8195.0.1` であることを確認する。
  - `libwebrtc_c.apple_xcframework.checksum` を対象リリースの `libwebrtc_c.xcframework.zip` の SHA-256 に更新する。
  - Android / Linux / Windows の各アーカイブの SHA-256 を対象リリースの値へ更新する。`linux_ubuntu_22_04_x86_64` が残っている場合は、その SHA-256 も `0.160.0-canary.0` / `m160.8195.0.1` の値に更新する。
- `0.160.0-canary.0` は canary のため、同一バージョンでアーカイブが差し替えられると SHA-256 が変わりうる。`scripts/fetch_native_deps.dart` の `skipFetch` はバージョンとファイル名だけを比較し SHA-256 を比較しないため、差し替えが判明したら `third_party/libwebrtc-c/.state.json` を削除して再取得する。
- M160 へ更新するには libwebrtc_c の M160 対応リリースが必要である。`webrtc` と `libwebrtc_c` のビルド元を揃えて同時に更新する。
- iOS / macOS は `dart run scripts/update_apple_native_binary.dart` で `Package.swift` を更新する。`scripts/native_deps.json` の `apple_xcframework.checksum` を先に更新しておく。
- `lib/src/sora_sdk_version.g.dart` は `dart run scripts/generate_sdk_version.dart` で更新する。
- `lib/src/ffi/bindings.dart` の `pcFactoryDependenciesSetWorkerThread` と `_ensureSharedFactory()` の呼び出し、Android / Linux の `libwebrtc_c_api.ldflags` の該当行を削除する。0177 で削除済みの場合は確認のみ行う。M160 では network thread が worker thread を兼ねるため、worker thread を指定しない。`_ensureSharedFactory()` の「未設定にすると libwebrtc 内部で専用の worker thread が生成されるため、明示的に渡す」というコメントは M160 の仕様と矛盾するため削除し、network thread が worker thread を兼ねる旨に更新する。
- libwebrtc_c のリリース差分として、次を `lib/src/ffi/bindings.dart` とその呼び出し側へ反映する。0177 で追従済みの場合は確認のみ行う。
  - `webrtc_PeerConnectionFactoryInterface_CreateAudioSource` に `const struct webrtc_AudioOptions* options` 引数が追加されている。`lib/src/ffi/bindings.dart` に `webrtc_AudioOptions_new` と `webrtc_AudioOptions_delete` のバインディングを追加し、`lib/src/sora_media_devices.dart` の `pcFactoryCreateAudioSource` 呼び出しで既定の `AudioOptions` を生成して渡し、呼び出し後に削除する。
  - `webrtc_Thread_Start` の戻り値が `void` から `int` に変わっている。`lib/src/ffi/bindings.dart` の `threadStart` を `Int32 Function` に変更し、`_ensureSharedFactory()` で 0 が返った場合は起動失敗として扱う。
  - `const` 修飾の追加 (`webrtc_*_Release` など) は Dart FFI の `Pointer<T>` では区別しないため、バインディングの型変更は不要である。
  - 上記以外に削除・変更された C API があれば、`0.160.0-canary.0` の `bindings.rs` と `include/webrtc_c` を正として追従する。
- Windows は libwebrtc_c `0.156.2` 以降 clang-cl と libc++ でビルドされており、MSVC でビルドする既存の Windows プラグインとは STL が衝突する。`libwebrtc-c.lib` を静的リンクせず、Windows 専用の `webrtc.dll` に分離する。
  - `libwebrtc-c.lib` と `webrtc.lib` は clang-cl + libc++ でビルド済みであり、それらをリンクする `webrtc.dll` を別の CMake プロジェクトで作る。DLL 側でコンパイルするのは STL を使わないダミーだけなので MSVC ツールセットでビルドできるようにする。C API シンボルは MSVC では `link.exe /dump /symbols`、clang-cl では `llvm-nm` で列挙した `.def` でエクスポートし、`WHOLEARCHIVE` は使わない。
  - `webrtc.dll` は Dart FFI が利用する C API シンボルをエクスポートする。
  - `sora_sdk_plugin.dll` は `webrtc.dll` の import lib にリンクし、C API を `__declspec(dllimport)` で呼び出す。
  - import lib は既存の `webrtc.lib` (webrtc-build の libwebrtc) と名前が衝突するため、`webrtc_dll.lib` などの別名にする。
  - `webrtc.dll` は Flutter アプリのバンドルに含める。
  - Dart 側は Windows のみ `webrtc.dll` から C API シンボルを解決する。プラグインから再エクスポートする方式でもよいが、シンボル数が多いため Windows 専用の読み込み分岐を優先する。
- `README.md` の libwebrtc バッジを `160.8195` と `branch-heads/8195` に更新する。
- `CHANGELOG.md` に `## develop` が無ければ作成し、`[UPDATE]` で libwebrtc の更新を追記する。worker thread の削除は 0177 の `### misc` エントリで扱う。0177 で未追記の場合は本 issue で追記し、重複させない。
- `issues/0177-remove-worker-thread.md` の `set_worker_thread` の参照削除は 0177 で行う。本 issue は 0177 の完了後に実施し、参照が残っていないことを確認する。残っている場合は本 issue で参照削除を行う。
- `issues/0153-other-check-jni-zero-dontwarn-after-m151.md` の R8 の確認は 0153 側の作業とし、本 issue の対象外とする。0153 は 0177 の完了後の配布物で確認する。

## 実装メモ

- `libwebrtc_c` は `0.160.0` の安定版を採用した。`Cargo.toml` の `package.metadata.external-dependencies.webrtc-build.version` は `m160.8195.0.1` であり、対象の webrtc-build リリースと一致する。
- `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` の参照削除は、0177 を待たずに本 issue で行った。M160 の pin 更新と同時に削除しないとビルドが成立しないためである。
- M160 の C API 差分として、設計方針に記載した `AudioOptions` と `Thread_Start` に加えて次を追従した。
  - `webrtc_PeerConnectionObserver_cbs` に `OnSignalingChange` が追加され、非 null のコールバックが必須になった。ネイティブブリッジは Dart 側で利用しない no-op を登録する。
  - `webrtc_RTCStatsCollectorCallback_cbs` に `OnDestroy` が追加され、callback オブジェクトの破棄時に必ず呼ばれるようになった。Dart 側で `NativeCallable` を保持し、`OnDestroy` で callback 構造体と `NativeCallable` を解放する。
- Android は JNI Zero へ移行し、`webrtc.jar` の native メソッドが `Java_J_N_*` シンボルへ変わった。`android/src/main/cpp/webrtc.ldflags` を `J/N.class` の native メソッドに合わせて再生成し、`Java_org_webrtc_SimulcastVideoEncoder_nativeCreateEncoder` は残した。
- libwebrtc_c `0.160.0` の Apple 向け XCFramework は、同一アーカイブ内に同名オブジェクトが重複して収録されている。`-all_load` を使うと重複シンボルでリンクできないため、`macos/sora_sdk/ffi_symbols.txt` と `ios/sora_sdk/ffi_symbols.txt` に Dart FFI が解決するシンボルを列挙し、`-u` でリンク対象へ残す方式へ変更した。一覧の drift は `test/apple_ffi_symbols_test.dart` で検出する。
- ローカルで `dart analyze`、`flutter test`、Android debug APK のビルド、iOS / macOS の Swift Package Manager ビルドを確認した。macOS / iOS のビルド成果物には `ffi_symbols.txt` の全シンボルが含まれること、Android の `libsora_sdk.so` には `webrtc.ldflags` の全シンボルと新しい C API が含まれることを確認した。
- macOS で M160 の libwebrtc_c と Apple ブリッジから検証用 dylib を作成し、`SORA_FFI_TEST_LIBRARY_PATH` を指定して `flutter test` を実行した。FFI 依存テストを含む全 255 件が成功した。
- Windows 向け `libwebrtc-c.lib` には、Android / Apple 専用シンボルを除く Dart FFI の全シンボルが含まれることを確認した。Linux 向け `libwebrtc_c_api.ldflags` の C API シンボルも新しいアーカイブに存在することを確認した。
- Linux / Windows のビルドと macOS の E2E は CI または実機で確認する。
- Windows の CI で、`libwebrtc-c.lib` を MSVC の Windows プラグインへ静的リンクすると、libc++ と MSVC STL の `std::terminate` / `std::bad_variant_access` が重複し、`ntdll` / `synchronization` / `userenv` / `unwind` 系のシンボルが未解決になることを確認した (2026-12-14)。`libwebrtc-c.lib` には `buildtools/third_party/libc++` のオブジェクトが含まれる。このため Windows は `webrtc.dll` に分離する方針へ変更した。
- Windows の `webrtc.dll` を `WHOLEARCHIVE` でリンクすると、`libwebrtc-c.lib` 内の `bcryptprimitives.dll` などの import library が通常のオブジェクトとして扱われ、`lld-link` が `.idata$4 should not refer to special section 0` で失敗する。`llvm-nm` で Windows 版ライブラリの C API シンボルを列挙して `.def` を生成し、必要なオブジェクトだけをリンクする方式に変更した。
- `webrtc.dll` の data シンボル (`webrtc_VideoRotation_0`、`webrtc_DataChannelInterface_DataState_k*` など) をプラグインから参照すると、`common.h` が `WEBRTC_EXPORT` を無条件に `__declspec(dllexport)` に定義するため、import lib の data シンボルを解決できず `LNK2001` になる。`common.h` の定義を `#ifndef` ガード付きにし、Windows プラグインでは `WEBRTC_EXPORT=__declspec(dllimport)` を定義する。ヘッダのパッチは `scripts/fetch_native_deps.dart` で取得時とキャッシュ利用時に適用する。Windows 向けアーカイブのヘッダは CRLF の場合があるため、パッチ前に LF へ揃える。
- Linux / macOS は M160 のビルドが通り、E2E の media 系テストで `remote_track_added` の `trackId` が UUID 単体で届く事象が残っている。Sora サーバー側の track ID 形式か、SDK の `{connection_id}-audio` / `-video` 前提のどちらかを切り分ける。
- E2E の切断中に届く `remote_track_added` の古い trackId が error event になっていたため、`_disconnecting` 中の remote track イベントを無視するようにした。
- M160 では `webrtc_MediaStreamTrackInterface_id()` が UUID を返し、Sora の `{connection_id}-audio` / `-video` 形式にならない。`webrtc_RtpReceiverInterface_stream_ids()` の先頭 (msid) から `{connection_id}-{audio|video}` を組み立てるよう、Linux / Windows / macOS / iOS / Android の C ブリッジを修正した。
- macOS ローカルで `video codec` E2E (VP8 / VP9 / AV1 / H264) がすべて成功した。receiver の trackId が `{sender_connection_id}-video` になり、remote track の attach / detach と stats 検証まで通った。
- `remote media stream` E2E で、sender 切断後の `remote_track_removed` が UUID のまま届き、`remote_track_removed requires trackId with Sora connection id format` になっていた。remove 時は receiver の stream id が空になるため、add 時の raw track ID と Sora 形式の track ID の対応を C ブリッジでキャッシュし、remove 時に再利用するよう修正した。
- 2026-12-15: Visual Studio 18 Community で ClangCL ツールセットが無い環境では、`webrtc_dll_target` が `MSB8020` で失敗した。DLL 側でコンパイルするのは STL を使わないダミーだけなので、MSVC ツールセットでビルドし、MSVC では `link.exe /dump /symbols` から `.def` を生成するように変更した。ClangCL ツールセットで生成済みの `webrtc_dll` ビルドディレクトリが残っている場合は手動で削除する。
- 2026-12-14 の CI で、Linux / Windows の `adapted_video_track_source.h` のパス変更と Linux の `-Wno-visibility` を修正し、Windows E2E の Flutter SDK 展開を Windows 標準 bsdtar に変更した。
- 2026-12-16: 2026-12-15 の CI ([run 49476319864](https://github.com/shiguredo/sora-flutter-sdk/actions/runs/49476319864)) が Linux / macOS / Windows / Android の全ビルドで成功し、E2E Test ([run 49476319874](https://github.com/shiguredo/sora-flutter-sdk/actions/runs/49476319874)) が全ジョブで成功した。Windows での動作も確認した。

## 完了条件

- [x] `scripts/native_deps.json` の `webrtc.version` が `m160.8195.0.1`、`libwebrtc_c.version` が `0.160.0` または `0.160.0-canary.0` になっている。
- [x] `libwebrtc_c` のリリースのビルド元が `m160.8195.0.1` であることを確認している。
- [x] `scripts/native_deps.json` の `libwebrtc_c.apple_xcframework.checksum` が対象リリースの `libwebrtc_c.xcframework.zip` の SHA-256 と一致している。
- [x] Android / Linux / Windows 向けの各アーカイブの URL と SHA-256 が対象リリースの値と一致している (`linux_ubuntu_22_04_x86_64` が残っている場合はその分も含む)。
- [x] `dart run scripts/fetch_native_deps.dart android_arm64`、`dart run scripts/fetch_native_deps.dart linux_ubuntu_24_04_x86_64`、`dart run scripts/fetch_native_deps.dart windows_x86_64` がそれぞれ成功し、`required_paths` がすべて揃っている。`linux_ubuntu_22_04_x86_64` が残っている場合は同プラットフォームでも成功する。
- [x] iOS / macOS の `Package.swift` が新しい libwebrtc_c を参照している。
- [x] `lib/src/sora_sdk_version.g.dart` が新しい libwebrtc_c と `Shiguredo-Build M160` を表示している。
- [x] `lib/`、`android/`、`linux/` に `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` と `pcFactoryDependenciesSetWorkerThread` の参照が無い。
- [x] `_ensureSharedFactory()` の worker thread に関するコメントが、M160 で network thread が worker thread を兼ねる記述になっている。
- [x] `lib/src/ffi/bindings.dart` が参照する C API シンボルが新しい libwebrtc_c にすべて存在し、シグネチャ変更に追従している。
- [x] `webrtc_PeerConnectionFactoryInterface_CreateAudioSource` に既定の `AudioOptions` を渡し、`webrtc_Thread_Start` の戻り値を確認している。
- [x] `flutter analyze` と `flutter test` が成功している。
- [x] Android / Linux のビルドが成功している (CI で確認)。
- [x] Windows のビルドが成功している (`webrtc.dll` 対応後)。
- [x] iOS / macOS の Swift Package Manager による XCFramework 取得とビルドが成功している (CI で確認)。
- [x] Windows の `webrtc.dll` が libwebrtc-c の clang-cl + libc++ オブジェクトを含んでビルドされ、`sora_sdk_plugin.dll` から C API 経由でリンクできる。ClangCL ツールセットのない Visual Studio でもビルドできる。
- [x] Windows の Dart FFI が `webrtc.dll` の C API シンボルを解決できる。
- [x] Windows の E2E が成功している。
- [x] Linux / macOS の E2E が成功している (`remote_track_added` の `trackId` 対応後)。
- [x] `README.md` の libwebrtc バッジが `160.8195` と `branch-heads/8195` になっている。
- [x] `CHANGELOG.md` の `## develop` に `[UPDATE]` が追記されている。worker thread の削除の `### misc` エントリが 0177 で追記済みであることを確認し、未追記なら本 issue で追記して重複させていない。
- [x] 更新対象の設定・生成物に `m150.7871`、`150.7871`、`0.150.3` が残っていない。
- [x] モックやスタブを使用していない。

## 解決方法

libwebrtc を M160 に更新し、M160 の C API 変更とプラットフォーム差分へ追従した。

- `scripts/native_deps.json` の pin を `m160.8195.0.1` / `0.160.0` に更新し、各プラットフォームのアーカイブ、Apple XCFramework、`Package.swift`、`lib/src/sora_sdk_version.g.dart`、README バッジを更新した
- worker thread 設定 API の削除、`AudioOptions` 追加、`Thread_Start` の戻り値変更、`RTCStatsCollectorCallback` の `OnDestroy` 追加など M160 の C API 差分へ追従した
- Android の JNI Zero 移行、Apple XCFramework の重複シンボル対応、Windows の `webrtc.dll` 分離と MSVC ビルド対応を行った
- M160 で変わったトラック ID を receiver の stream id から組み立て、remove 時のキャッシュで追従した
- `README.md` の libwebrtc バッジと `CHANGELOG.md` の `[UPDATE]` を更新した

確認:

- CI ([run 49476319864](https://github.com/shiguredo/sora-flutter-sdk/actions/runs/49476319864)) が Linux / macOS / Windows / Android の全ビルドで成功した
- E2E Test ([run 49476319874](https://github.com/shiguredo/sora-flutter-sdk/actions/runs/49476319874)) が全ジョブで成功した
- Windows での動作を確認した

## 関連

- [0154: WebRTC build を M150 の最新リリースに更新する](0154-update-webrtc-build-to-m150-latest.md) (native 依存の pin 更新手順)
- [0177: webrtc-rs の worker_thread 削除に追随する](../0177-remove-worker-thread.md) (本 issue の前提。0177 で `set_worker_thread` の参照削除を行う)
- [0153: libwebrtc M151 以降で R8 の jni_zero dontwarn が不要か確認する](../0153-other-check-jni-zero-dontwarn-after-m151.md) (本 issue の対象外。0177 の完了後に 0153 側で確認する)
- [0184: linux_ubuntu_22_04_x86_64 のネイティブ依存定義を削除する](../0184-remove-linux-ubuntu-22-04-native-deps.md) (本 issue の対象外。22.04 定義の削除)
- webrtc-build `m160.8195.0.1`: https://github.com/shiguredo-webrtc-build/webrtc-build/releases/tag/m160.8195.0.1
- webrtc-rs `0.160.0-canary.0`: https://github.com/shiguredo/webrtc-rs/releases/tag/0.160.0-canary.0
