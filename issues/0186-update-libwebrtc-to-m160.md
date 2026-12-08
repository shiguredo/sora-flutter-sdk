# libwebrtc を m160 に上げる

- Created: 2026-12-08
- Completed: {YYYY-MM-DD}
- Branch: feature/update-libwebrtc-to-m160
- Polished: {YYYY-MM-DD}

## 目的

現在の SDK は libwebrtc M150 (`m150.7871.3.1`) を pin しており、M151 から M160 までの上流の変更が入っていない。最新の webrtc-build リリースである [`m160.8195.0.1`](https://github.com/shiguredo-webrtc-build/webrtc-build/releases/tag/m160.8195.0.1) に追随し、WebRTC 本体と libwebrtc_c を M160 へ更新する。

M151 以降には、Android の `webrtc.jar` に JNI Zero の生成クラスが収録される変更 (M151)、libwebrtc_c の `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` の削除 (webrtc-rs `0.156.2`)、統計項目 `totalEncodedBytesTarget` の削除 (M157) など、この SDK のビルドと実行に影響する変更が含まれている。M160 へ更新してこれらの上流変更を取り込み、今後の libwebrtc 更新の基点を最新化する。

## 現状

- `scripts/native_deps.json` の `libwebrtc_c.version` は `0.150.3`、`webrtc.version` は `m150.7871.3.1` である。
- Android / Linux / Windows は `scripts/fetch_native_deps.dart` が `libwebrtc_c` と `webrtc` のアーカイブを取得する。`libwebrtc_c` は webrtc-rs のリリース、`webrtc` は webrtc-build のリリースから取得する。
- iOS / macOS は `ios/sora_sdk/Package.swift` と `macos/sora_sdk/Package.swift` が webrtc-rs の `libwebrtc_c.xcframework.zip` (`0.150.3`) を参照している。
- `lib/src/sora_sdk_version.g.dart` は `libwebrtc_c` `0.150.3` と `Shiguredo-Build M150` を表示している。
- `lib/src/sora_connection_signaling.dart` の connect メッセージは `SoraSDKVersionGen.libwebrtc` を `libwebrtc` として送信する。SDK が申告する libwebrtc のバージョンも M150 のままである。
- `README.md` の libwebrtc バッジは `150.7871` で、`branch-heads/7871` を参照している。
- `lib/src/ffi/bindings.dart` の `pcFactoryDependenciesSetWorkerThread` と、`lib/src/ffi/webrtc_client.dart` の `_ensureSharedFactory()` が `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` を参照している。`android/src/main/cpp/libwebrtc_c_api.ldflags` と `linux/libwebrtc_c_api.ldflags` にも同シンボルが列挙されている。
- libwebrtc_c `0.156.2` で `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` が削除されている。M160 対応の libwebrtc_c にはこのシンボルが存在しない。
- webrtc-rs の最新の安定版は `0.157.0` (`m157.8103.4.0`、2026-11-11 公開)、canary を含めた最新は `0.157.1-canary.0` (`m157.8103.4.0`、2026-11-25 公開) である。webrtc-rs の develop は `m160.8195.0.0` に更新済み (2026-12-07) だが、`m160.8195.0.1` に対応する libwebrtc_c のリリースは 2026-12-08 時点で未公開である。
- webrtc-build `m160.8195.0.1` は 2026-12-07 に公開されている。Android / Linux / Windows 向けアーカイブのチェックサムは `m160.8195.0.0` と異なる。

## 設計方針

- `scripts/native_deps.json` を依存関係の正本として更新する。
  - `webrtc.version` を `m160.8195.0.1` に更新する。
  - `libwebrtc_c.version` を M160 対応の webrtc-rs リリースに更新する。リリースのビルド元が `m160.8195.0.1` であることを確認する。
  - Android / Linux / Windows の各アーカイブの SHA-256 を対象リリースの値へ更新する。
- M160 へ更新するには libwebrtc_c の M160 対応リリースが必要である。`webrtc` と `libwebrtc_c` のビルド元を揃えて同時に更新する。
- iOS / macOS は `dart run scripts/update_apple_native_binary.dart` で `Package.swift` を更新する。
- `lib/src/sora_sdk_version.g.dart` は `dart run scripts/generate_sdk_version.dart` で更新する。
- `lib/src/ffi/bindings.dart` の `pcFactoryDependenciesSetWorkerThread` を削除し、`_ensureSharedFactory()` の呼び出しと、Android / Linux の `libwebrtc_c_api.ldflags` の該当行を削除する。worker thread を指定しない場合、libwebrtc は network thread を worker thread として使う。
- libwebrtc_c のリリース差分を確認し、ほかに削除・変更された C API があれば `lib/src/ffi/bindings.dart` とその呼び出し側を追従する。
- Windows は libwebrtc_c `0.156.2` 以降 clang-cl と libc++ でビルドされている。MSVC でビルドする既存の Windows プラグインがリンクできることを確認する。
- `README.md` の libwebrtc バッジを `160.8195` と `branch-heads/8195` に更新する。
- `CHANGELOG.md` に `## develop` が無ければ作成し、`[UPDATE]` で libwebrtc の更新を追記する。worker thread の削除は `### misc` に置く。
- `issues/0153-other-check-jni-zero-dontwarn-after-m151.md` の R8 の確認は、本 issue の更新後の配布物を使って行う。`issues/0177-remove-worker-thread.md` の `set_worker_thread` の参照削除は本 issue で行う。

## 完了条件

- [ ] `scripts/native_deps.json` の `webrtc.version` が `m160.8195.0.1`、`libwebrtc_c.version` が M160 対応の webrtc-rs リリースになっている。
- [ ] `libwebrtc_c` のリリースのビルド元が `m160.8195.0.1` であることを確認している。
- [ ] Android / Linux / Windows 向けの各アーカイブの URL と SHA-256 が対象リリースの値と一致している。
- [ ] `dart run scripts/fetch_native_deps.dart` による取得が成功し、`required_paths` がすべて揃っている。
- [ ] iOS / macOS の `Package.swift` が新しい libwebrtc_c を参照している。
- [ ] `lib/src/sora_sdk_version.g.dart` が新しい libwebrtc_c と `Shiguredo-Build M160` を表示している。
- [ ] `lib/`、`android/`、`linux/` に `webrtc_PeerConnectionFactoryDependencies_set_worker_thread` と `pcFactoryDependenciesSetWorkerThread` の参照が無い。
- [ ] `lib/src/ffi/bindings.dart` が参照する C API シンボルが新しい libwebrtc_c にすべて存在し、シグネチャ変更に追従している。
- [ ] `flutter analyze` と `flutter test` が成功している。
- [ ] Android / Linux / Windows のビルドが成功している (CI で確認)。
- [ ] iOS / macOS の Swift Package Manager による XCFramework 取得とビルドが成功している (CI で確認)。
- [ ] macOS の E2E で Sora に接続できることを確認している。
- [ ] `README.md` の libwebrtc バッジが `160.8195` と `branch-heads/8195` になっている。
- [ ] `CHANGELOG.md` の `## develop` に `[UPDATE]` が追記されている。
- [ ] 更新対象の設定・生成物に `m150.7871`、`150.7871`、`0.150.3` が残っていない。
- [ ] モックやスタブを使用していない。

## 関連

- [0154: WebRTC build を M150 の最新リリースに更新する](closed/0154-update-webrtc-build-to-m150-latest.md) (native 依存の pin 更新手順)
- [0177: webrtc-rs の worker_thread 削除に追随する](0177-remove-worker-thread.md) (本 issue で `set_worker_thread` の参照削除を行う)
- [0153: libwebrtc M151 以降で R8 の jni_zero dontwarn が不要か確認する](0153-other-check-jni-zero-dontwarn-after-m151.md) (本 issue の更新後の配布物で確認する)
- webrtc-build `m160.8195.0.1`: https://github.com/shiguredo-webrtc-build/webrtc-build/releases/tag/m160.8195.0.1
