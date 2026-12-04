# pub.dev 公開版を利用する Flutter example を追加する

- Created: 2026-09-01
- Completed: {YYYY-MM-DD}
- Branch: feature/add-pubdev-examples
- Polished: 2026-12-04

## 目的

pub.dev に公開されている `sora_sdk` を利用して、利用者が Sora Flutter SDK の
代表的なユースケースを最小構成で確認できる Flutter example を提供する。

実際にビルドできるコードを SDK 本体と同じリポジトリで管理し、利用者だけでなく
LLM も公開 API の正しい利用方法を参照できる状態にする。

## 現状

- Dart / Flutter パッケージの標準位置である `example/` が存在しない。
- `README.md` は sendrecv とメッセージング専用接続の Dart コード例を持たず、
  使い方とサンプルをドキュメントサイトと `devtools/` に委ねている。そのため、
  pub.dev 公開版を利用する起動可能な example アプリが存在しない。
  - 2026-09-11 の README 整理で sendrecv とメッセージング専用接続の Dart コード例と
    `構成` 節が削除された。使い方の詳細はドキュメントサイトを参照する構成になっている。
- `devtools/pubspec.yaml` と `e2e_test_app/pubspec.yaml` は `sora_sdk` を
  `path: ..` で参照するため、リポジトリ内の SDK は検証できるが、pub.dev の
  公開物を利用者と同じ条件では検証できない。
- `devtools/` と `e2e_test_app/` は `.pubignore` で公開対象から除外されており、
  pub.dev の Example タブにも表示されない。

## 設計方針

### ディレクトリ構成

単数形の `example/` を利用し、次の 2 アプリだけを追加する。

```text
example/
├── README.md
├── sendrecv/
└── messaging/
```

`example/README.md` は 2 アプリの目的、前提条件、起動方法を示す索引とする。

各アプリは `flutter create` で生成した Flutter アプリとし、SDK が対応する
iOS / macOS / Android / Windows / Linux のプラットフォームディレクトリを含める。
web は SDK の対応外のため含めない。CI では macOS のみ build する。

### pub.dev 公開版への依存

各アプリの `pubspec.yaml` では、実装時点で pub.dev に公開されている
`sora_sdk` の最新安定版を完全一致で指定する。安定版が存在しない場合は
本 issue に着手しない。

- `path` 依存を使用しない。
- `dependency_overrides` でリポジトリ内の SDK へ差し替えない。
- 未公開バージョンを指定しない。
- アプリとして `pubspec.lock` をコミットし、`sora_sdk` の取得元を
  `source: hosted` に固定する。
- 各アプリ自身には `publish_to: none` を指定する。

これにより、SDK 本体の開発中コードを確認する `devtools` / `e2e_test_app` と、
公開済みパッケージを確認する `example` の責務を分離する。

### アプリのプラットフォーム設定

- 各アプリの `pubspec.yaml` の `flutter` セクションで `config` の
  `enable-swift-package-manager` を `true` に指定する。`sora_sdk` の
  macOS / iOS プラグインは Swift Package Manager の `Package.swift` のみを
  提供し、CocoaPods 用の podspec を持たないため。
- 各アプリの `pubspec.yaml` の `environment` は `sora_sdk` の要件
  (Flutter 3.44.0 以上 / Dart 3.10.0 以上) を満たすようにする。
- 各アプリの macOS の deployment target を 15.0、iOS を 16.0 に設定する。
  `macos/sora_sdk/Package.swift` と `ios/sora_sdk/Package.swift` の最小要件に
  合わせるため。
- sendrecv アプリはカメラとマイクを使うため、macOS / iOS の Runner に
  `NSCameraUsageDescription` / `NSMicrophoneUsageDescription` を設定する。
- macOS の App Sandbox 有効時にシグナリングを行えるよう、両アプリの
  `DebugProfile.entitlements` と `Release.entitlements` に
  `com.apple.security.network.client` を設定する。sendrecv アプリはさらに
  カメラ・マイクの entitlements を設定する。`devtools` と `e2e_test_app` の
  設定を参照する。
- Android では両アプリの `AndroidManifest.xml` に `INTERNET` を宣言する。
  sendrecv アプリは `CAMERA` / `RECORD_AUDIO` も宣言し、`MainActivity` で
  カメラとマイクの runtime permission を要求する。`devtools/android` の
  実装を参照する。
- 各アプリは独立した Flutter アプリのため、`analysis_options.yaml` を置き、
  ルートの `analysis_options.yaml` が有効にする `public_member_api_docs` を
  そのまま継承しないようにする。

### sendrecv example

`MediaDevices.getUserMedia`、`Sora.createConnection`、`SoraConnection.connect`、
`localVideo`、`SoraLocalVideoWidget`、`SoraRemoteVideoWidget` を利用し、
次を確認できる最小アプリにする (`role: sendrecv`)。

- シグナリング URL、チャネル ID、認証 metadata の入力
- カメラとマイクを利用した sendrecv 接続
- `SoraConnectionStateChangedEvent` と `SoraConnectionErrorEvent` の購読による
  接続状態とエラーの表示
- `localVideo` と `SoraTrackEvent` で得た映像トラックを使った
  ローカル映像とリモート映像の表示
- 明示的な切断と `dispose`

### messaging example

音声と映像を無効化し、DataChannel シグナリングを利用する最小アプリにする。
接続設定は `e2e_test_app/integration_test/messaging_only_e2e_test.dart` の
messaging-only 構成に準拠する (`role: sendonly`、`audio: false`、`video: false`、
`useAudioDevice: false`、`dataChannelSignaling: true`、`dataChannels` に
`#messaging`)。

- シグナリング URL、チャネル ID、認証 metadata の入力
- メッセージング専用接続
- `SoraConnection.sendDataChannelMessage` による `#messaging` への送信
- `SoraDataChannelOpenEvent` と `SoraDataChannelMessageEvent` の購読による
  `#` で始まるユーザー定義 DataChannel の送受信
- 受信メッセージと接続状態の表示
- 明示的な切断と `dispose`

### 接続情報

シグナリング URL、チャネル ID、認証 metadata は画面から入力し、
リポジトリへ実値を保存しない。README、ソースコード、テストにも実際の
認証情報や内部エンドポイントを含めない。

### ドキュメントと検証

- ルート `README.md` の「サンプル」節に `example/` を追加する。
- `.pubignore` に `example/` を追加せず、公開パッケージに含める。
- `.github/workflows/ci.yml` の `paths` トリガーに `example/**` を追加し、
  両アプリの format、analyze、macOS の build (代表プラットフォーム) を確認する。
  format と analyze は `build-android`、macOS build は `build-apple` に追加する。
- `dart pub publish --dry-run` で `example/` が公開対象に含まれることを確認する。
  Example タブ表示自体は dry-run では確認できないため完了条件には含めない。
- 送受信の動作確認は CI では行わず、実装者が実 Sora 環境で人手確認し、
  結果を PR 本文に記録する。接続を必要とする自動テストのために認証情報を追加しない。

## 完了条件

- [ ] `example/README.md` が sendrecv と messaging の目的、前提条件、
      起動方法を案内している。
- [ ] `example/sendrecv/` が pub.dev 公開版の `sora_sdk` を利用して起動し、
      映像音声の送受信、接続、切断を確認できる。
- [ ] `example/messaging/` が pub.dev 公開版の `sora_sdk` を利用して起動し、
      DataChannel メッセージの送受信、接続、切断を確認できる。
- [ ] 両アプリの `pubspec.lock` で `sora_sdk` が `source: hosted` になっている。
- [ ] 両アプリに `path` 依存と `dependency_overrides` が存在しない。
- [ ] 両アプリの `pubspec.yaml` で `flutter.config.enable-swift-package-manager` が
      `true` になり、macOS の deployment target が 15.0、iOS が 16.0 になって
      いる。
- [ ] 両アプリの macOS の entitlements に `com.apple.security.network.client` が
      ある。
- [ ] sendrecv アプリの macOS / iOS にカメラ・マイクの usage description があり、
      macOS にカメラ・マイクの entitlements が設定され、Android に runtime
      permission の要求がある。
- [ ] 接続情報や認証情報の実値がリポジトリに含まれていない。
- [ ] ルート `README.md` から両アプリへ到達できる。
- [ ] `dart pub publish --dry-run` の公開対象に `example/` が含まれている。
- [ ] 両アプリの format、analyze、macOS の build が CI で成功する。
- [ ] 実 Sora 環境での人手確認結果が PR 本文に記録されている。
