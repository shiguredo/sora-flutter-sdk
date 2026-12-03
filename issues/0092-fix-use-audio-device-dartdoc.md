# `SoraConnectionConfig.useAudioDevice` の dartdoc に `kDummyAudio` と書かれているが実装は `soraCreatePushAudioDevice`

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/fix-use-audio-device-dartdoc
- Polished: 2026-12-03

## 目的

公開 API `SoraConnectionConfig.useAudioDevice` の dartdoc と SDK 利用ガイド (`skills/sora-flutter-sdk/SKILL.md`) の説明が実装と乖離している問題を解消する。dartdoc は「`false` にすると一切の音声デバイスを掴まず、`kDummyAudio` ADM を利用する」と説明しているが、実装は macOS / Windows / Linux の 3 プラットフォームで `soraCreatePushAudioDevice()` を使う。

## 現状

`lib/src/sora_connection_config.dart` の `SoraConnectionConfig.useAudioDevice` の dartdoc:

- 「`false` にすると一切の音声デバイスを掴まず、`kDummyAudio` ADM を利用する。」
- 「実マイクを使わずにカスタム音声ソース (BeepAudioSource 等) を使いたい場合に指定する。」

一方 `lib/src/ffi/webrtc_client.dart` の `_ensureSharedFactory` は `requestedUseAudioDevice == false` の場合、macOS / Windows / Linux のいずれでも `sharedLib.soraCreatePushAudioDevice()` を呼ぶ。`kDummyAudio` は Dart の `lib/` 内では `lib/src/ffi/bindings.dart` の `WebrtcConstants` の定義と当該 dartdoc 言及以外に参照が無い。なお native 側では `soraCreatePushAudioDevice()` が生成する PushAudioDevice が audio 層値として `kDummyAudio` (0) を報告する (`push_audio_device.cc` 等 5 ファイルの `*audio_layer = 0; // kDummyAudio`)。ADM の選択としては `soraCreatePushAudioDevice` が正しく、dartdoc の「`kDummyAudio` ADM を利用する」は不正確である。

`_ensureSharedFactory` のプラットフォーム分岐は Android / macOS / Windows / Linux のみで iOS 分岐が無い。iOS では `useAudioDevice` の値にかかわらず ADM 設定を行わない。Android では `requestedUseAudioDevice` を参照せず `createAndroidAudioDeviceModule` を使うため設定が無視される。

また dartdoc 中の `BeepAudioSource` はリポジトリ内に実体が無い stale な参照である (当該 dartdoc と本 issue の引用のみに存在する)。

同じ誤りが `skills/sora-flutter-sdk/SKILL.md` の `SoraConnectionConfig` 表の `useAudioDevice` 行にも残っている:

- 「既定 `true`。`false` は音声デバイスを掴まず kDummyAudio ADM を使う (Android では無視され常に実デバイス)」

この表は SDK 利用ガイドとして公開しており、dartdoc だけを直すと同じ誤った説明が利用者向けドキュメントに残る。

利用者が dartdoc や SDK 利用ガイドを信じて「`useAudioDevice: false` にすると PushAudio が使えない」と誤解する、あるいは「BeepAudioSource 相当のダミー音源が入る」と誤解する余地がある。

## 設計方針

- `lib/src/sora_connection_config.dart` の `SoraConnectionConfig.useAudioDevice` の dartdoc を実態に合わせて修正する:
  - `false` では一切の音声デバイスを掴まず PushAudioDevice を利用する旨を書く。PushAudioDevice は物理デバイスを開かないため「一切の音声デバイスを掴まず」は維持する。
  - 音声の送出は `PushAudio.pushPcm`、受信音声の取り出しは `PushAudio.pullPcm` で行う旨を書く。受信音声は物理出力デバイスへ再生されないため、必要なら `PushAudio.pullPcm` を 10 ms ごとに呼び出すことを明記する。
  - `false` が有効なのは macOS / Windows / Linux のみである旨を明記する。
  - Android は `createAndroidAudioDeviceModule` を使うため設定が無視され、常に実デバイスが使われる旨の既存記述は維持する。
  - iOS でもこの設定は無視され、常に実デバイスが使われる旨を追記する。実装用語の「ADM 設定を行わない」ではなく、Android と同じ利用者向けの表現にそろえる。
  - `kDummyAudio` への言及は削除する。native 側の audio 層値が `kDummyAudio` (0) である事実は利用者向けの情報ではないため dartdoc には書かない。
  - `BeepAudioSource` への言及は実体が無いため削除し、`PushAudio` への参照に置き換える。
  - 既存の `MediaDevices.setUseAudioDevice()` の事前呼び出しと、共有 `PeerConnectionFactory` 生成後に設定を変更できない旨は維持する。
  - `sora_connection_config.dart` は `sora_push_audio.dart` を import していないため、dartdoc のリンク記法ではなく `` `PushAudio.pushPcm` `` / `` `PushAudio.pullPcm` `` のコード表記で参照する。リンク解決のための import 追加は行わない。
- 修正後の dartdoc の例:

  ```dart
  /// 音声デバイスを利用するかどうか。
  ///
  /// デフォルトは `true`。
  /// `false` にすると一切の音声デバイスを掴まず、PushAudioDevice を利用する。
  /// 音声の送出は `PushAudio.pushPcm`、受信音声の取り出しは `PushAudio.pullPcm`
  /// で行う。受信音声は物理出力デバイスへ再生されないため、必要なら
  /// `PushAudio.pullPcm` を 10 ms ごとに呼び出すこと。
  ///
  /// メディア API を接続前に呼び出す場合は、先に
  /// `MediaDevices.setUseAudioDevice()` で指定すること。
  /// 共有 `PeerConnectionFactory` 生成後に設定を変更することはできない。
  ///
  /// `false` が有効なのは macOS / Windows / Linux のみである。
  /// Android では `createAndroidAudioDeviceModule` を使用するため、
  /// この設定は無視され、常に実デバイスが使用される。
  /// iOS でもこの設定は無視され、常に実デバイスが使用される。
  ```
- `skills/sora-flutter-sdk/SKILL.md` の `SoraConnectionConfig` 表の `useAudioDevice` 行を同じ内容にそろえる。例:
  「既定 `true`。`false` は音声デバイスを掴まず PushAudioDevice を使う (`PushAudio` で PCM を送受信する。macOS / Windows / Linux のみ。Android / iOS では無視され常に実デバイス)」
- 本 issue はドキュメント修正のみを所有する。変更対象は `lib/src/sora_connection_config.dart` の当該 dartdoc と `skills/sora-flutter-sdk/SKILL.md` の当該行に限定する。
- `kDummyAudio` 定数の存廃判断と削除実施は `0125-remove-ffi-bindings-dead-symbols` に委譲済みであり、本 issue では行わない。`0125` は `lib/` に削除シンボルの参照が残らないことを完了条件にしているため、本 issue の完了後に着手する前提とする。
- 挙動を変更しない。ドキュメントのみの修正。

## 完了条件

- [ ] `useAudioDevice` の dartdoc が PushAudioDevice の利用を説明し、`PushAudio.pushPcm` (送出) と `PushAudio.pullPcm` (受信、物理出力なし) を参照している。
- [ ] dartdoc に `false` が有効なのは macOS / Windows / Linux のみである旨、Android では設定が無視され常に実デバイスが使われる旨、iOS でも設定が無視され常に実デバイスが使われる旨が書かれている。
- [ ] `useAudioDevice` の dartdoc から `kDummyAudio` と `BeepAudioSource` への言及が削除されている。
- [ ] `skills/sora-flutter-sdk/SKILL.md` の `useAudioDevice` 行が dartdoc と同じ内容になっている。
- [ ] `flutter analyze` と `flutter test test/sora_connection_config_test.dart` が成功する。
