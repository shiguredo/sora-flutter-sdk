# pub.dev の障害復旧後に公開ワークフローの回避策を削除する

- Created: 2026-09-11
- Completed: {YYYY-MM-DD}
- Branch: feature/remove-publish-oidc-workaround
- Polished: 2026-12-12

## 目的

pub.dev 側の package metadata 障害が復旧したあとに、`.github/workflows/publish.yml` に入れた暫定回避策を取り除き、検証をスキップしない公開フローに戻すこと。

## 現状

`.github/workflows/publish.yml` の `Publish to pub.dev` ジョブには、次の回避策が入っている。

- `dart-lang/setup-dart` が登録する OIDC トークンを `OIDC トークンを削除する` ステップで `dart pub token remove https://pub.dev` により外し、`dart pub get` と `dart pub publish --dry-run` をトークンなしで実行する
- 公開直前に `dart pub token add https://pub.dev --env-var PUB_TOKEN` でトークンを再登録し、`dart pub publish --force --skip-validation` で依存解決をスキップしてアップロードする
- ファイル冒頭に回避策の理由と復旧後に外す旨のコメントがある

これは、pub.dev の package metadata エンドポイントが `Authorization` ヘッダ付きのリクエストに 403 を返す障害 (https://github.com/dart-lang/pub-dev/issues/9576) のためである。
`dart-lang/setup-dart` はトークンを `https://pub.dev` ホスト全体に登録するため、依存解決と dry-run が巻き添えで失敗していた。

upstream の障害は 2026-09-12 (UTC) に closed (completed) になり、2026-12-12 時点で `curl` により
`Authorization: Bearer` 付きの `https://pub.dev/api/packages/sora_sdk` と
`https://pub.dev/api/packages/sora_sdk/advisories` がともに 200 を返すことを確認済みである。
前者はパッケージメタデータ、後者は advisory の取得に使われ、どちらも `dart pub get` と、
`--skip-validation` を付けない `dart pub publish` の依存解決で参照される。
障害は復旧済みであり、この回避策は不要である。`--skip-validation` は公開ステップのクライアント側検証と依存解決をスキップするため、恒久的に残すと公開ステップの検証が効かなくなる (dry-run は別途実行されるが、公開ステップの検証も省略される)。

## 設計方針

- 回避策の `OIDC トークンを削除する` ステップを削除する。
- `Publish to pub.dev` ステップから `dart pub token add` と `--skip-validation` を削除し、`--ignore-warnings` を付けない `dart pub publish --force` にする。
- ファイル冒頭の回避策コメントと、`Publish to pub.dev` ステップ内のトークン再登録・`--skip-validation` の理由コメントを削除する。
- `--ignore-warnings` を `--dry-run` のみに限定する形は回避策ではなく恒久修正のため、そのまま維持する (`dart pub publish` の `--ignore-warnings` は `--dry-run` と併用しないと usage error になる)。
- `0181-other-publish-after-ci-and-e2e.md` の設計方針には「公開手順 (`dart pub token add` と `dart pub publish`) は変更しない」とあるが、本 issue は `dart pub token add` を削除する。0181 の実装時は、この記述を本 issue の変更後の公開手順に合わせて読み替えること。

## 完了条件

- [ ] `.github/workflows/publish.yml` からトークン削除・トークン再登録・`--skip-validation` が除去されている。
- [ ] ファイル冒頭と `Publish to pub.dev` ステップ内の回避策の理由コメントが除去されている。
- [ ] develop にマージした後、未公開の canary バージョン (`canary.py` で採番) のタグを push し、pub.dev への公開が成功する。

## 対象外

- upstream の障害 (https://github.com/dart-lang/pub-dev/issues/9576) そのものへの対応。復旧済みのため、本 issue では扱わない。
