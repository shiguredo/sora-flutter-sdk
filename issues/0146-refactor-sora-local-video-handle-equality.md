# `SoraLocalVideoHandle` に `==` / `hashCode` を override する

- Created: 2026-08-31
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-sora-local-video-handle-equality
- Polished: 2026-12-04

## 目的

`SoraLocalVideoHandle` は公開の `@immutable` かつ単一 field (`textureId: int`) の値オブジェクトとして宣言されているが、
`==` / `hashCode` を override していないため、`textureId` が同じ 2 つのハンドルは
identity 比較で別物と判定される。値オブジェクトとしての用法に合わせ、value equality
に依存する想定の使い方 (`Stream.distinct()` などの de-duplication、`Set` 格納、テスト
での value 比較。いずれも現行コード内の実使用は無い) を安全にする。

## 現状

`lib/src/sora_local_video_handle.dart` の `SoraLocalVideoHandle` は
`@immutable` かつ単一 field (`textureId: int`) の value class として export
されている (`lib/sora_sdk.dart` から export)。しかし `==` と `hashCode` は
override されていないため、Dart のデフォルト実装 (identity 比較) が使われる。

`SoraConnection.localVideo` (`lib/src/sora_connection.dart`) は broadcast
`StreamController` で毎回新しい `SoraLocalVideoHandle(textureId: ...)`
インスタンスを生成して emit するため、同じ `textureId` でも都度別インスタンス
になる (再接続・再 replace で同一 `textureId` が再 emit されうる)。

## 関連

- `issues/pending/0147-refactor-texture-id-semantics.md`
- `issues/0149-add-local-video-release-notification.md`
- `issues/closed/0078-bug-fix-external-video-texture-id-leak.md`

## 設計方針

- `SoraLocalVideoHandle` に `operator ==` と `hashCode` を override し、
  `textureId` を根拠とした value equality にする。現行の `int` 契約を前提とする。
  `0149` は `SoraLocalVideoHandle` の契約を変えないため本設計に影響しない。
  `0147` が `textureId` の型・契約を変える場合は本設計を見直す。
- 実装は Dart の慣用に沿い、`@override` を付けた
  `operator ==` (`other is SoraLocalVideoHandle && other.textureId == textureId`) と
  `hashCode` (`textureId.hashCode`) の形にする。`==` / `hashCode` の契約が読み取れるよう、
  両方に dartdoc を付ける。
- `SoraConnection.localVideo` の emit 挙動と既存 API のシグネチャは変更しない。
  変わるのは `==` / `hashCode` の比較結果だけであり、現行コードに value equality 依存の
  使用が無いためリポジトリ内の実行挙動には影響しない。`toString()` の追加は行わない
  (必要になった場合は別 issue で扱う)。
- 公開 API の `==` の結果が変わるため、`CHANGELOG.md` の `## develop` に
  `[UPDATE]` エントリを追記する (`## develop` が無い場合は作成する)。

## 完了条件

- [ ] `SoraLocalVideoHandle` が value equality (`textureId` 基準) を持つ。
- [ ] `test/sora_local_video_handle_test.dart` (`0135` 完了後は
      `test/public/sora_local_video_handle_test.dart`) を新規作成し、`==` / `hashCode` を検証する
      (同一 textureId で `==` が true、異なる textureId で false、同一 textureId 2 件 add 後の
      `Set` length が 1)。同一 textureId の検証では `const` を使わずに別インスタンスを生成し、
      `identical` が false であることを前提にする (const 正規化された同一インスタンスでは
      override が無くてもテストが通ってしまうため)。
- [ ] テストは `package:sora_sdk/sora_sdk.dart` から import する (`0135` の振り分けでは
      `test/public/` に該当する)。
- [ ] テスト名とテストのコメントは日本語で書く (`AGENTS.md` の「テストのログメッセージは
      全て日本語にすること」「テストはコメントを重視すること」)。
- [ ] `flutter analyze --fatal-infos lib test` と
      `flutter test test/sora_local_video_handle_test.dart` (`0135` 完了後は
      `flutter test test/public/sora_local_video_handle_test.dart`) が成功する。
- [ ] `CHANGELOG.md` の `## develop` に `[UPDATE]` エントリが追記されている。
