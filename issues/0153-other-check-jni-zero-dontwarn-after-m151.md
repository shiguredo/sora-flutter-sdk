# libwebrtc M151 以降で R8 の jni_zero dontwarn が不要か確認する

- Created: 2026-09-02
- Completed: {YYYY-MM-DD}
- Branch: feature/remove-jni-zero-dontwarn-after-m151
- Polished: 2026-12-04

## 目的

libwebrtc を M151 以降へ更新した際に、R8 の `-dontwarn org.jni_zero.**` が不要になるかを確認し、不要であれば削除する。

[指定コミット](https://github.com/shiguredo-webrtc-build/webrtc-build/commit/a36e66ced18c0215b81d121c8ecd22a065ebb92c) では、Android の `libwebrtc.jar` に生成 JNI Java ターゲットと JNI 登録を含める `android_jni_zero_generated_java.patch` が追加されている。主目的は別 (`generated_swcodecs_jni_java` 等の `NoClassDefFoundError` 解消) である。このパッチは `generate_jni_java` に加えて `libwebrtc_jni_registration_java` を `dist_jar` の依存へ追加しており、`GEN_JNI.class` も収録される。実際の収録状況は配布物で検証する。

## 現状

- `scripts/native_deps.json` の `webrtc.version` は `m150.7871.3.1` である (`0154` で更新済み)。
- M151 系の配布物は公開済みである。`m151.7922.0.1` (2026-09-30 公開) の `webrtc.android.tar.gz` 内の `webrtc.jar` には、`org/jni_zero/JniZero.class`、`org/jni_zero/JniZero$Natives.class`、`org/jni_zero/JniZeroJni.class`、`org/jni_zero/GEN_JNI.class` の 4 クラスが含まれる (2026-12-04 に確認)。`m150.7871.3.1` の `webrtc.jar` には `JniZeroJni` と `GEN_JNI` が含まれない。
- M151 以降の配布物を使うための pin 更新は `0177` で行う予定である (0.156.2 以降、現時点の最新は 0.157.0 / m157.8103.4.0)。本 issue では pin を更新せず、`0177` の完了後に更新後の配布物で確認する。
- `android/build.gradle` は `_deps/webrtc/jar/webrtc.jar` を依存として利用している。
- `devtools/android/app/build.gradle.kts` は Android release build で R8 を有効にしている。
- `devtools/android/app/proguard-rules.pro` に `-dontwarn org.jni_zero.**` が設定されている (ファイル冒頭の説明コメント付き)。
- `android/consumer-rules.pro` は `org.jni_zero.**` を keep している (本 issue では変更しない)。
- `issues/pending/0040-fix-webrtc-jar-missing-jnizeronji-class.md` は、生成 JNI クラスが `webrtc.jar` に含まれない問題を扱っている。同 issue の提案パッチ (`include_gen_jni` 追加等) と指定コミットのパッチは名称・内容ともに別物である。ただし、指定コミットのパッチは `libwebrtc_jni_registration_java` を追加しており、M151 の実物には `GEN_JNI` が含まれる。

## 設計方針

`0177` で更新された pin を使い、実際の `webrtc.jar` と R8 の release build を確認する。

1. `jar tf` で配布物の `webrtc.jar` に `org/jni_zero/JniZero.class`、`org/jni_zero/JniZero$Natives.class`、`org/jni_zero/JniZeroJni.class`、`org/jni_zero/GEN_JNI.class` の 4 クラスが含まれることを確認する (`0040` の対象 4 クラス)。
2. `devtools/android/app/proguard-rules.pro` から `-dontwarn org.jni_zero.**` と古い説明コメントを削除した状態で、`flutter build apk --release --target-platform android-arm64` と `flutter build appbundle --release --target-platform android-arm64` を実行し、R8 を有効にした release APK / AAB をビルドする。
3. 実機で DevTools を起動し、Sora 接続 (音声・映像・再接続) 時に JNI Zero のクラス不足によるエラーが発生しないことを確認する。`ClassNotFoundException` と `NoClassDefFoundError` が logcat に出ていないことも確認する。
4. 4 クラスのいずれかが含まれない等で不要と判断できない場合は、必要性の根拠と不足しているクラスを記録し、回避設定を維持する。この場合は `0040` のパッチ案が依然必要なため、`0040` を維持する。不要と判断できた場合は `0040` を reopened にしてから closed にする。

## 完了条件

- [ ] M151 以降の WebRTC 配布物の `webrtc.jar` に `0040` の対象 4 クラス (`JniZero`, `JniZero$Natives`, `JniZeroJni`, `GEN_JNI`) が含まれることを `jar tf` で確認した。
- [ ] `-dontwarn org.jni_zero.**` の要否を R8 release build と実機動作 (音声・映像・再接続でエラーなし) で判断した。
- [ ] 不要と判断した場合は `devtools/android/app/proguard-rules.pro` から設定と古い説明コメントを削除した。
- [ ] 判断結果を記録し、`0040` を維持するか、reopened にしてから closed にした。
- [ ] `flutter analyze` と `flutter test` が成功する。

## 関連 issue

- [0040: webrtc.jar に JniZeroJni クラスが欠落している問題の修正](pending/0040-fix-webrtc-jar-missing-jnizeronji-class.md)
- [0177: webrtc-rs の worker_thread 削除に追随する](0177-remove-worker-thread.md)
- [0154: WebRTC build を M150 の最新リリースに更新する](closed/0154-update-webrtc-build-to-m150-latest.md)

M151 以降の配布物で生成 JNI クラスの欠落が解消され、`dontwarn` が不要と判断できた場合は、0040 を reopened にしてから closed にする。解消されない場合は 0040 を維持する。
