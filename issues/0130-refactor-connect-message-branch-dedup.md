# `sora_connect_message.dart` の `case true` / `case null` 分岐の重複を統合する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-connect-message-branch-dedup
- Polished: 2026-12-04

## 目的

`lib/src/sora_connect_message.dart` の `case true` に相当するブロックと `case null` の body が fallback 以外一致している 4 箇所（audio 2 か所、video 2 か所）を統合し、30 行程度削減する。

## 現状

`lib/src/sora_connect_message.dart` の `buildOptionalAudioConnectValue` は `case true` で `_audioConnectValueWhenExplicitlyOn` を呼び、`case null` では同じ内容の Map 構築をインラインで持っている。`buildOptionalVideoConnectValue` も同様に `_videoConnectValueWhenExplicitlyOn` と `case null` のインライン実装を持つ。`case true` 側と `case null` 側の違いは空マップのときの返り値（`true` と `null`）だけであり、他の body は完全に一致している。同じロジックが 4 ブロックに散っている。

audio 側の body には `_buildAudioOpusParams` による `opus_params` の構築と、`opus_params` 指定時に `codec_type` を `OPUS` で上書きする処理が含まれる。この部分も `case true` と `case null` で重複している。

将来 audio / video の connect メッセージフィールドが増えたときに 4 箇所全部を揃えて直す前提が発生する。

`test/sora_connect_message_test.dart` には `audio: true` かつ追加オプションなしで `true` を返すことを検証するテストがある。`video: true` かつ追加オプションなしで `true` を返すことを検証するテストはない。

## 設計方針

- `case true` と `case null` の body を、空マップのときの fallback だけを引数で受けとるヘルパーへ統合する。audio 用と video 用にそれぞれ 1 本ずつ、合計 2 本のヘルパーを用意する。既存の `_audioConnectValueWhenExplicitlyOn` / `_videoConnectValueWhenExplicitlyOn` はこのヘルパーに置き換え、`case null` のインライン実装は削除する。例 (audio 用):
  ```dart
  /// connect メッセージ用の `audio` 値を構築する。
  ///
  /// 追加オプションが 1 つも指定されていない場合は [emptyFallback] を返す。
  Object? _buildAudioConnectValue(
    SoraConnectionConfig config, {
    required Object? emptyFallback,
  }) {
    final audio = <String, Object?>{};
    if (config.audioCodecType case final value?) {
      audio['codec_type'] = value.value;
    }
    if (config.audioBitRate case final value?) {
      audio['bit_rate'] = value;
    }
    if (_buildAudioOpusParams(config) case final opusParams?) {
      // opus_params は codec_type: OPUS と併記しないと Sora が
      // invalid_audio_format で接続を拒否する。
      audio['codec_type'] = AudioCodecType.opus.value;
      audio['opus_params'] = opusParams;
    }
    if (audio.isEmpty) {
      return emptyFallback;
    }
    return audio;
  }
  ```
  video 用も同型 (codec_type / bit_rate / vp9_params / h264_params / h265_params / av1_params の 6 フィールド版) とする。audio 側の `opus_params` 構築と `codec_type: OPUS` の上書きを落とさないこと。
- `case true` / `case null` の分岐は共通ヘルパーの呼び出しに書き換える (`true` 側は `emptyFallback: true`、`null` 側は `emptyFallback: null`)。
- ヘルパーには日本語の DartDoc コメントを付け、`emptyFallback` が空マップ時の返り値であることを明記する (AGENTS.md 準拠)。
- 挙動変更なし。`audio.opus_params` を含む connect メッセージの出力内容も変えない。

## 完了条件

- [ ] audio / video の Map 生成が共通ヘルパー 2 本経由に統合されている。
- [ ] `case true` / `case null` の重複が消えている。
- [ ] `video: true` かつ追加オプションなしで `true` を返すことを検証するテストが `test/sora_connect_message_test.dart` に追加されている (`audio: true` 側は既存テストで検証済み)。
- [ ] 既存の `audio.opus_params` 関連テストが変更なしで通り、connect メッセージの出力が変わっていない。
- [ ] `flutter analyze` と関連テストが成功する。
- [ ] モックやスタブを使用していない。
