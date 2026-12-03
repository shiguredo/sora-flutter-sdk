# `SoraRemoteVideoWidget` のコンストラクタを `const` にする

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-remote-video-widget-const
- Polished: 2026-12-03

## 目的

`SoraRemoteVideoWidget` のコンストラクタを `const` にし、`const` な引数を渡せる箇所で `const` 呼び出しを可能にする。`SoraLocalVideoWidget` は既に `const` であり、公開 Widget の const 性を揃える。

## 現状

`lib/src/sora_video_widget.dart` の `SoraRemoteVideoWidget` のコンストラクタは `const` ではなく、initializer list で `assert(track.kind == 'video', 'track must be kind=video')` を実行している。

`assert` initializer 自体は `const` コンストラクタに書けるが、条件式は potentially constant expression でなければならない。`track.kind` はコンストラクタ引数 `track` のプロパティアクセスであり、potentially constant expression でインスタンスのプロパティアクセスとして許されるのは `.length` だけなので、この assert は `const` コンストラクタでは受理されない。

現在のコンストラクタに `const` を付けた次のコードを Dart 3.10.0 と Dart 3.14.2 の `dart analyze` で解析すると、`Invalid constant value. - invalid_constant` になる:

```dart
const SoraRemoteVideoWidget({
  super.key,
  required this.track,
  this.fit = BoxFit.contain,
  this.mirror = false,
  this.placeholder = _defaultPlaceholder,
}) : assert(track.kind == 'video', 'track must be kind=video');
```

`const SoraRemoteVideoWidget(track: ...)` の呼び出しを書くと、さらに `The property 'kind' can't be accessed on the type 'RemoteMediaStreamTrack' in a constant expression. - const_eval_property_access` が報告される。

したがって、initializer list の assert を残したまま `const` を付けることはできない。

## 設計方針

- `SoraRemoteVideoWidget` のコンストラクタを `const` にし、initializer list から `assert` を外す。
- debug ビルドでの音声トラック検出は維持する。`build()` の先頭で `assert(track.kind == 'video', 'track must be kind=video')` を実行する。
- `SoraRemoteVideoWidget` の dartdoc の「音声トラック（ `kind == 'audio'` ）を渡した場合は debug 時に assert で検出する」を、build 時に assert で検出する旨に更新する。
- `test/sora_video_widget_test.dart` の「kind が audio の RemoteMediaStreamTrack を渡すと assert エラーになる」テストを、構築時ではなく build 時の assert を検証する形に更新する。`pumpWidget` 後に `tester.takeException()` が `AssertionError` を返すことを確認し、テスト名も build 時の assert を表す名前に更新する。
- `SoraLocalVideoWidget` は既に `const` であるため変更しない。
- `test/sora_video_widget_test.dart` 以外の呼び出し側 (`devtools` / `e2e_test_app` / `skills/sora-flutter-sdk/SKILL.md` のサンプル) は変更不要。既存の非 `const` 呼び出しはそのまま動作する。
- リリースビルドの実行時挙動は変わらない。debug ビルドでは assert の発火タイミングだけが構築時から build 時に変わる。

## 完了条件

- [ ] `SoraRemoteVideoWidget` のコンストラクタが `const` になっている。
- [ ] initializer list から `assert` が外れ、`build()` の先頭で `track.kind == 'video'` の assert が実行される。
- [ ] `SoraRemoteVideoWidget` の dartdoc が build 時の assert に合わせて更新されている。
- [ ] `test/sora_video_widget_test.dart` の audio トラックのテストが build 時の assert を検証する形に更新されている。
- [ ] `flutter analyze` と `flutter test test/sora_video_widget_test.dart` が成功する。
