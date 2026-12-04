# `test/` の `src/` 配下 import 依存を `public` / `internal` に分離する

- Created: 2026-08-27
- Completed: {YYYY-MM-DD}
- Branch: feature/refactor-test-directory-split
- Polished: 2026-12-04

## 目的

`test/` 配下の 14 ファイルが `package:sora_sdk/src/*` を直接 import し、実装詳細に密着している状態を整理する。公開 API のみを使うテスト (`test/public/`) と `src/` 直接 import が必要な内部実装テスト (`test/internal/`) にディレクトリ分離してリファクタリング耐性を上げる。振り分け基準は import 経路とする。`src/*` を直接 import するか `test/support/ffi_test_environment.dart` を import するテストを `test/internal/`、公開 API だけを使いどちらも import しないテストを `test/public/` とする。

## 現状

2026-12-04 時点の `test/` 直下にはテストファイルが 17 個ある。

`src/*` を直接 import しているテストは 14 ファイルである:

- `test/sdp_negotiation_test.dart`
- `test/simulcast_video_encoder_factory_test.dart`
- `test/sora_connect_message_test.dart` (`sora_sdk.dart` との二重 import を含む)
- `test/sora_connection_test.dart`
- `test/sora_data_channel_controller_test.dart`
- `test/sora_media_device_platform_test.dart` (`src/media/sora_media_device_platform.dart` を import する)
- `test/sora_media_stream_test.dart`
- `test/sora_remote_track_manager_test.dart`
- `test/sora_signaling_session_state_test.dart`
- `test/sora_validator_test.dart`
- `test/sora_video_capture_error_test.dart`
- `test/sora_video_device_test.dart` (`src/sora_video_device.dart` を import する)
- `test/webrtc_client_recording_device_test.dart` (`src/ffi/webrtc_client.dart` を import する)
- `test/webrtc_client_test.dart`

`src/*` を import していないテストは 3 ファイルである (`test/sora_connection_config_test.dart` / `test/sora_error_code_test.dart` / `test/sora_video_widget_test.dart`)。この 3 ファイルは `test/support/ffi_test_environment.dart` も import していない。

`test/support/ffi_test_environment.dart` は共有 helper であり、`src/ffi/bindings.dart` を import する。この helper を import しているのは上記 14 ファイルのうち次の 6 ファイルである:

- `test/sdp_negotiation_test.dart`
- `test/simulcast_video_encoder_factory_test.dart`
- `test/sora_connection_test.dart`
- `test/sora_data_channel_controller_test.dart`
- `test/sora_media_stream_test.dart`
- `test/webrtc_client_test.dart`

同一パッケージ内テストなので `src/*` の import は Dart 的には合法だが、実装詳細に密着しリファクタリング時にテストが連鎖破損する構造である。

本 issue の起票時点 (2026-08-27) は `src/*` を import するテストを 11 ファイルとしていたが、その後に `test/sora_media_device_platform_test.dart` / `test/sora_video_device_test.dart` / `test/webrtc_client_recording_device_test.dart` が追加され 14 ファイルになっている。固定の一覧は再び陳腐化し得るため、移動対象は実装時点の `test/` 直下を import 経路で分類し直して確定する。

## 設計方針

- `test/` を次の 2 ディレクトリに分割する:
  - `test/public/` — `src/*` と `test/support/` を import しないテスト (2026-12-04 時点では 3 ファイル) を移動する
  - `test/internal/` — `src/*` または `test/support/` を import するテスト (2026-12-04 時点では 14 ファイル) を移動する
- 移動対象は実装時点の `test/` 直下の `*_test.dart` を import 経路で分類して確定する。実装中に追加されたテストも同じ基準で振り分け、分類結果が上記のファイル数と異なる場合は移動対象の一覧を PR 本文に記録する。後から `src/*` または `test/support/` の import が加わった `test/public/` のファイルは `test/internal/` へ移動する。
- 振り分け表は「`test/` 直下の各テストファイル → `test/public/` または `test/internal/`」の対応表とし、`0136` が `CODEBASE.md` に転記する。2026-12-04 時点の内容は、`test/public/` が `test/sora_connection_config_test.dart` / `test/sora_error_code_test.dart` / `test/sora_video_widget_test.dart`、`test/internal/` が現状に列挙した 14 ファイルである。実装時点で分類が変わった場合は、最新の対応表を `0136` に渡す。
- `test/support/` は移動せず残置する。`test/internal/` 配下の該当 6 ファイルは `import '../support/ffi_test_environment.dart';` に書き換える。`test/public/` のテストは `test/support/ffi_test_environment.dart` を import しない (同 helper は `src/ffi/bindings.dart` に依存するため)。
- `.github/workflows/ci.yml` のパス直書きを新配置に合わせて更新する。CI ジョブの構成は変更せず、現在のジョブ内のパスだけを更新する (別ジョブ化は行わない)。
  - `Reject silent FFI test returns` の `ffi_test_files` は 4 パスを `test/internal/` 配下に更新する: `test/internal/webrtc_client_test.dart` / `test/internal/sdp_negotiation_test.dart` / `test/internal/sora_data_channel_controller_test.dart` / `test/internal/simulcast_video_encoder_factory_test.dart`
  - `Run FFI-dependent package tests` の `flutter test` 対象は 6 パスを `test/internal/` 配下に更新する: 上記 4 パスと `test/internal/sora_media_stream_test.dart` / `test/internal/sora_connection_test.dart`
  - `ci.yml` の `paths: - "test/**"` トリガは配下を再帰的に含むため変更不要である。
  - `test/sora_media_device_platform_test.dart` / `test/sora_video_device_test.dart` / `test/webrtc_client_recording_device_test.dart` は FFI ライブラリを要求しないため、上記 2 つのリストへ追加しない。
- `test/internal/` 配下の各ファイルの先頭 (import より前) に `// 内部実装テスト (リファクタリング時に更新する)。` の 1 行コメントを付ける。
- 移動により open issue の `test/<file>.dart` 参照が陳腐化する。行番号は使われていない (`0106` は「位置は行番号ではなく逐語引用で示す」と明記し、`0133` も group 名で参照している) ため、行番号の更新は不要である。パス参照は各 issue の実装時に `test/public/` または `test/internal/` 配下へ読み替える。`0062` / `0126` / `0127` / `0128` / `0132` は既にこの読み替え注記を持つ。本 issue の作業では他 issue の本文を更新しない。
- 他 issue の「`0135` 確定まで」という表現は、本 issue の実装完了まで現行配置を使うという意味である。本 issue の実装完了後は、他 issue の `test/<file>.dart` 参照は新配置に読み替える。
- `0151` (boilerplate 整理。helper 抽出は行わない) と同じ 2 ファイル (`test/sora_media_stream_test.dart` / `test/sora_connection_test.dart`) を編集する。実施順は固定しない。`0151` を先に完了させる場合は本 issue が現行配置を移動し、本 issue を先に完了させる場合は `0151` の対象が `test/internal/` 配下の同ファイルになる。`0151` の完了条件に直書きされた 2 パスは、本 issue 完了後は `test/internal/` 配下に読み替える。
- `0104` / `0133` は本 issue の実装完了までは現行配置に従う。`0106` は改名のみで配置非依存のため先行可とする。`0104` が新設する `test/sora_media_devices_test.dart` / `test/sora_push_audio_test.dart` は `prepareFfiTestEnvironment()` を使うため `test/support/ffi_test_environment.dart` を import する。本 issue の実装完了後に作成する場合は `test/internal/` 配下に置き、実装前に作成された場合は本 issue の実装時点の分類で `test/internal/` へ移動する。

## 完了条件

- [ ] `test/public/` に `src/*` と `test/support/` を import しないテストが配置され、`test/internal/` に `src/*` または `test/support/` を import するテストが配置されている。`test/` 直下に `*_test.dart` が残っていない。
- [ ] `test/support/` が残置され、`test/internal/` 配下の該当 6 ファイルが `../support/ffi_test_environment.dart` を参照している。
- [ ] `ci.yml` の `Reject silent FFI test returns` と `Run FFI-dependent package tests` のパスが `test/internal/` 配下に更新され、対象ファイル数が変更前と同じ (4 / 6) である。
- [ ] CI の `Run FFI-dependent package tests` が新配置の 6 ファイルを対象に成功する。
- [ ] `test/internal/` の各ファイルの先頭に `// 内部実装テスト (リファクタリング時に更新する)。` がある。
- [ ] 実装時点の分類結果 (移動したファイルの一覧と `public` / `internal` の別) が PR 本文に記録されている。
- [ ] `test/` 直下のパス参照を持つ open issue の扱い (各 issue 実装時に `test/public/` または `test/internal/` 配下へ読み替える) が本文に明記され、既存の注記済み issue (`0062` / `0126` / `0127` / `0128` / `0132`) と矛盾しない。
- [ ] `dart format --output=none --set-exit-if-changed lib test`、`flutter analyze --fatal-infos lib test`、`flutter test` が成功する。
