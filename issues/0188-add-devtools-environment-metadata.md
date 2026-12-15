# DevTools の環境設定で metadata を指定できるようにする

- Created: 2026-12-15
- Completed: {YYYY-MM-DD}
- Branch: feature/add-devtools-environment-metadata
- Polished: {YYYY-MM-DD}

## 目的

Sora Labo への接続に必要な metadata を DevTools の環境設定から指定できるようにし、起動するたびに画面から入力する手間をなくす。

## 現状

- `devtools/lib/configs/environment.example.dart` の `Environment` には `urls` と `channelId` のみが定義されている。
- `devtools/lib/main.dart` の `initState` は URL とチャネル ID を環境設定から初期化するが、`_metadataController` は空欄で初期化している。
- metadata の入力欄と送信経路は既に存在する。`_buildConnectRequest` が入力値を `parseOptionalJsonValue` で変換し、`devtools/lib/src/devtools_connection_controller.dart` の `buildSoraConnectionConfig` が `SoraConnectionConfig.metadata` へ渡している。

## 設計方針

- `Environment` に JSON として表現可能な値を指定する `static const Object? metadata` を追加し、設定例の既定値は `null`（未指定）にする。
- `devtools/lib/main.dart` の `initState` で、`Environment.metadata` が `null` なら既存どおり空欄、それ以外なら JSON にエンコードして `_metadataController` の初期値にする。
- 起動後は既存の入力欄で編集できるようにし、接続時には環境設定を直接参照せず、既存の入力検証と送信経路を利用する。
- `devtools/README.md` の初期設定に metadata の設定方法を追記する。既存のローカル環境設定にも `metadata` の追加が必要なことを案内する。
- 設定例と説明には認証情報の実値を記載せず、必要な場合はプレースホルダを利用する。Sora Labo 専用の認証処理や SDK API の追加は対象外とする。

## 完了条件

- [ ] 環境設定で指定した metadata が起動時の入力欄へ反映され、接続設定へ渡る。
- [ ] metadata が未指定の場合は入力欄が空欄となり、従来どおり metadata を指定せず接続できる。
- [ ] 入力欄を編集した場合は編集後の値が使われ、空欄にした場合は未指定になる。
- [ ] JSON オブジェクトだけでなく既存の入力欄が対応する JSON 値の型を維持し、文字列の二重エンコードが発生しない。
- [ ] 設定例と初期設定の説明が更新され、認証情報の実値が含まれていない。
- [ ] 設定例をコピーした環境で DevTools の静的解析とビルドが成功する。
- [ ] 有効な接続情報をローカル環境設定に指定し、Sora Labo に接続できることを確認する。認証情報やその実値を含むログはリポジトリに残さない。
