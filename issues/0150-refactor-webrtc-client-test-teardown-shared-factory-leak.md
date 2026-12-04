# `WebrtcClient.dispose()` の共有リソース非解放を意図として明文化する

- Created: 2026-08-31
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-webrtc-client-test-teardown-shared-factory-leak
- Polished: 2026-12-04

## 目的

`test/` 配下の FFI 依存テストが `WebrtcClient.dispose()` を tearDownAll で
呼んで後始末しているつもりでも、共有 factory (`_sharedFactoryRef`) / 共有 ADM
(`_sharedAdmRef`。macOS / Windows / Linux) / 共有 simulcast factory /
生成された network / signaling thread / Linux の keep-alive PeerConnection
がプロセス寿命まで解放されない。テスト実装者が「`WebrtcClient.dispose()` を
呼べば FFI 経路が全て閉じる」と誤解しやすい状態を、`dispose()` の dartdoc
明文化で解消する。

## 現状

`lib/src/ffi/webrtc_client.dart` の `WebrtcClient.dispose()` は
`closePeerConnection()` で per-client のリソース (DataChannel / RtpSender /
PeerConnection / observer bridge / NativeCallable など) を解放したうえで
`_factoryRef` を `null` にする。`_factoryRef` は `_sharedFactoryRef` の raw
pointer alias であり、`null` にしても factory 本体は解放されない。以下の共有
リソースは解放しない (成功系に解放経路は無い。解放は factory 生成前の失敗時の
`_releaseSharedFactoryResources` のみ)。

- `_sharedFactoryRef` (`sharedFactory` getter などの初回利用で lazy 初期化される
  PeerConnectionFactory)
- `_sharedAdmRef` (macOS / Windows / Linux で生成・保持する Audio Device Module。
  Android は生成した ADM を factory に渡し、Dart 側の `_sharedAdmRef` は保持しない)
- `_sharedSimulcastVideoEncoderFactory` (`_ensureSharedFactory` 内で生成される)
- `_ensureSharedFactory` が生成する native スレッド (network / signaling の 2 本。
  worker は network thread を流用するため専用スレッドは生成しない)
- `_sharedKeepAliveClient` (Linux のみ。`_ensureSharedFactory` の最後に生成され、
  MediaEngine の Terminate を防ぐためにプロセス寿命で保持する keep-alive
  PeerConnection。keep-alive 側の `dispose()` は呼ばれない)

`disconnect()` の docstring は共有 factory と共有スレッドが残ることを明記している。
一方、`dispose()` の docstring は「`disconnect()` 相当の片付け」と孤立 stats request
の扱いを書くが、共有リソースの限定破棄が読み取れない。

未 dispose の native track が生き残ると後続テストを汚染し得る懸念がある
(観測事実ではなく懸念である)。`test/sora_media_stream_test.dart` と
`test/sora_connection_test.dart` の複数 group が `late WebrtcClient wc;`
パターンで `tearDownAll` に `wc.dispose()` を呼んでいる。

## 設計方針

- (a) 現状の「shared リソースはプロセス寿命」の設計を意図として明文化する案を採用する。
  `WebrtcClient.dispose()` の dartdoc に「per-client のみ解放し、共有
  factory / ADM (macOS / Windows / Linux の `_sharedAdmRef`。Android は factory
  が保持する ADM) / simulcast factory / network / signaling thread / Linux の
  keep-alive PeerConnection は解放しない」旨を明記する。共有 factory の生成が
  成功した後は、生成された共有リソースをプロセス寿命まで保持し、生成前の失敗時は
  `_releaseSharedFactoryResources` が作成済みの thread / deps / ADM / simulcast
  factory を解放する (keep-alive PeerConnection は生成されない)。
- (b) 共有 dispose API 追加案は取らない。成功系の解放・再生成の安全性が未検証であり、
  失敗経路の cleanup (`_releaseSharedFactoryResources`) が既存のためである。
  leak が実測された場合は別 issue で再検討する。
- テスト側の `late WebrtcClient wc;` パターン整理は `0151` が所有するため、
  本 issue では `dispose()` の dartdoc 明文化のみ行う。
- dartdoc には issue 番号を書かず、理由そのものを日本語で書く。全角と半角の間には
  半角スペースを入れ、絵文字を使わない (`AGENTS.md` と `shiguredo-issues` に従う)。
- `WebrtcClient` は公開 API ではないため、`CHANGELOG.md` への記載は不要である。
- 挙動変更なし。ドキュメントのみ。

## 完了条件

- [ ] `WebrtcClient.dispose()` の docstring に per-client のみ解放する旨と、
      共有 factory / ADM / simulcast factory / network / signaling thread /
      Linux の keep-alive PeerConnection の寿命 (成功時はプロセス寿命、
      生成前の失敗時は `_releaseSharedFactoryResources` で解放。
      keep-alive PeerConnection は factory 生成成功後に生成を試み、
      成功した場合のみ保持する) が明記されている。
- [ ] `flutter analyze --fatal-infos lib test` と
      `flutter test test/webrtc_client_test.dart` が成功する。
