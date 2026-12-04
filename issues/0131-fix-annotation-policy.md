# `@nodoc` / `@internal` / `@immutable` / class modifier の付与ポリシーを統一する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/fix-annotation-policy
- Polished: 2026-12-04

## 目的

同種の宣言に対して annotation / class modifier の付け方が不揃いで、保守時に判断根拠が読み取れない状態を解消する。方針を `CODEBASE.md` に明文化して既存コードに反映する。

## 現状

以下の不揃いが確認されている (2026-12-04 時点の実測):

- `@nodoc` と日本語 dartdoc の混在:
  - `SoraConnectionConfig`, `GetUserMediaOptions`, `SoraTimeoutOptions`, `SoraRpcOptions`, `SoraRpcError` のコンストラクタが `/// @nodoc` タグで dartdoc から消える (形式は annotation ではなく dartdoc タグ)
  - `lib/` 全体の `/// @nodoc` は 42 件あり、上記 5 件以外にも event 系・state 系・device 系・track 系・enum 系・Widget 系などに分散している
- `@nodoc` と `@internal` の使い分けが曖昧:
  - `@nodoc` は生成 dartdoc から外すだけで利用者コードから呼べる
  - 公開コンストラクタへの `@internal` 付与は `invalid_use_of_internal_member` 警告の対象になる破壊的変更であり、一律置換はできない
- `@immutable` の有無が data class ごとにまちまち:
  - あり (10 クラス): `AudioInputDevice`, `AudioOutputDevice`, `SoraDisconnectCloseInfo`, `SoraLocalVideoHandle`, `VideoCaptureSettings`, `GetUserMediaOptions`, `SoraRpcOptions`, `VideoInputDevice`, `VideoInputFormat`, `SoraTimeoutOptions`
  - なし (10 クラス): `SoraConnectionConfig`, `ExternalVideoFrame`, `SoraDataChannelEvent`, `SoraLogEvent`, `SoraDataChannelMessage`, `SoraTimelineEvent`, `SoraSignalingEvent`, `SoraRpcError`, `RemoteMediaStreamTrack`, `SoraConnectionErrorDetails`
  - `@immutable` が付いている 10 クラスは、すべてフィールドの静的型が `bool` / `int` / `String` / `Duration` などの不変型であり、可変コレクションや `Object?` を持たない
  - `VideoCaptureSettings` は `lib/sora_sdk.dart` で export されていない内部型である
- `final class` / `sealed class` の使い分け:
  - `SoraConnectionState` / `SoraConnectionEvent` / `SoraDebugEvent` の階層は `sealed` + `final class` で統一
  - `SoraConnectionErrorDetails` は階層外で `final class`、`MediaDevices` は `abstract final class` であり、「独立 data class は modifier 一切なし」ではない
  - 上記 20 クラスのうち、`SoraConnectionErrorDetails` 以外の 19 クラスには `final` / `sealed` の modifier が付いていない
- 継承・実装の実測: `lib/` / `test/` / `e2e_test_app/` / `devtools/` に、上記 20 クラスを `extends` / `implements` / `with` している宣言は無い (0 件)

`CODEBASE.md` は存在するが annotation 方針の記載は無い。`0099` は完了済みであり、`0129` (`@internal` 二重付与解消) と `0118` (非変更 view 化) は個別 issue で扱うため、本 issue の範囲外とする。`0095` は 2026-09-10 に完了済みであり、本 issue の実施を妨げない。`pending/0005` (deep immutable 化保留) との関係では、本 issue は現状の浅い不変性の方針に留め、deep 化には踏み込まない。

## 設計方針

- `CODEBASE.md` に以下の方針を追記する。置き場所は `0136` が新設する「API 規約」節とし、`0136` 未実施の場合は本 issue で同節を新設する。節構成の再編は `0136` が所有し、競合する場合は `0136` を優先する:
  1. 公開 data class (event / state の階層に属さず、値を保持して利用者へ渡す公開クラス。データクラス、ハンドル、例外型を含む) は `@immutable` + `final class` を原則とする。
     - `@immutable` は、すべてのフィールドの静的型が不変 (`bool` / `int` / `String` / `Duration` など) であり、可変コレクション (`Uint8List` / `List` / `Map` / `Set` など) や `Object` / `Object?` のような参照先が不明な型を持たない場合に付与する。これらを持つ場合は `@immutable` を付けず、クラス dartdoc にどのフィールドが可変かを理由として明記する。
     - `final class` は、`lib/` / `test/` / `e2e_test_app/` / `devtools/` に `extends` / `implements` / `with` が無いことを確認したうえで付与する。`final` は外部利用者の継承・実装・mixin 適用を禁止するため、付与はソース互換性の変更として扱う。
     - event / state の階層は、基底を `sealed`、末端を `final class` で統一する (`@immutable` の要否は、階層に属さない値オブジェクトに限り上記に従う)。
  2. dartdoc は `///` のみで統一する (同一宣言で `///` と `//` を混在させない)。`0095` は完了済みであり、`lib/` に `///` の直後へ `//` が続く箇所は残っていないため、本 issue では方針の明文化のみを行う。
  3. 公開コンストラクタの `/// @nodoc` は、利用者が直接構築する公開型 (`SoraConnectionConfig`, `GetUserMediaOptions`, `SoraTimeoutOptions`, `SoraRpcOptions`, `SoraRpcError`) についてドキュメント記述に置き換える。SDK が生成して利用者へ渡す型 (event / state / device / track / handle) のコンストラクタ、enum の const コンストラクタ、クラス dartdoc に構築例がある Widget のコンストラクタは `@nodoc` を維持する。`@internal` への置換は破壊的変更になるため行わない。内部限定が真に必要な宣言のみ `@internal` とし、判断基準は「`lib/sora_sdk.dart` の export に含まれない宣言、または export されても `lib/` 内の実装だけが参照する宣言であること」とする。
- 決まったポリシーに沿って既存コードを本 issue のスコープで一気に修正する (小分けしない)。本 issue での適用結果は次のとおり:
  - `@immutable` + `final class` を付与する: `RemoteMediaStreamTrack`, `SoraConnectionErrorDetails` (`SoraConnectionErrorDetails` は `final class` 付与済みで、`@immutable` のみ追加する)
  - `final class` を付与し、`@immutable` を付けない理由をクラス dartdoc に明記する: `SoraConnectionConfig`, `ExternalVideoFrame`, `SoraDataChannelEvent`, `SoraLogEvent`, `SoraDataChannelMessage`, `SoraTimelineEvent`, `SoraSignalingEvent`, `SoraRpcError`
  - 既に `@immutable` の 10 クラスに `final class` を付与する: `AudioInputDevice`, `AudioOutputDevice`, `SoraDisconnectCloseInfo`, `SoraLocalVideoHandle`, `VideoCaptureSettings`, `GetUserMediaOptions`, `SoraRpcOptions`, `VideoInputDevice`, `VideoInputFormat`, `SoraTimeoutOptions` (`VideoCaptureSettings` は非 export の内部型だが、`lib/` 内の data class として同じ方針を適用する)
- 挙動変更なし。annotation / modifier / dartdoc の整理のみ。
- 公開コンストラクタの `@internal` 化は行わない (破壊的変更になるため)。
- `final class` の付与は、外部利用者が `extends` / `implements` / `with` している場合にコンパイルエラーになるソース互換性の変更である。`CHANGELOG.md` の `## develop` に `[CHANGE]` として記録する (`## develop` が無い場合は作成する)。

## 完了条件

- [ ] `CODEBASE.md` に annotation / class modifier / dartdoc の方針が明記されている。
- [ ] 公開コンストラクタ 5 件 (`SoraConnectionConfig`, `GetUserMediaOptions`, `SoraTimeoutOptions`, `SoraRpcOptions`, `SoraRpcError`) の `/// @nodoc` がドキュメント記述に置換されている (他の `/// @nodoc` 37 件は対象外とする)。
- [ ] `RemoteMediaStreamTrack` と `SoraConnectionErrorDetails` に `@immutable` が付与されている。
- [ ] 可変内部を持つ 8 クラス (`SoraConnectionConfig`, `ExternalVideoFrame`, `SoraDataChannelEvent`, `SoraLogEvent`, `SoraDataChannelMessage`, `SoraTimelineEvent`, `SoraSignalingEvent`, `SoraRpcError`) に `@immutable` が付いておらず、クラス dartdoc にその理由が明記されている。
- [ ] 上記 20 クラスすべてに `final class` が付与されている (`SoraConnectionErrorDetails` は付与済み)。
- [ ] `CHANGELOG.md` の `## develop` に `[CHANGE]` エントリが追記されている。
- [ ] `flutter analyze --fatal-infos lib test` と `flutter test` が成功する。
