# 変更履歴

- CHANGE
  - 下位互換のない変更
- ADD
  - 下位互換がある追加
- UPDATE
  - 下位互換がある変更
- FIX
  - バグ修正

## develop

- [UPDATE] libwebrtc-c を `0.160.0` に更新する
  - libwebrtc を `m160.8195.0.1` に更新する
  - @t-miya
- [UPDATE] libwebrtc-c の worker thread 設定 API の削除に追随する
  - 削除された worker thread 設定 API への参照を削除する
  - @t-miya
- [FIX] Dart 3.14 で接続時にアプリが終了する問題を修正する
  - SimulcastVideoEncoderFactory の callback を C ブリッジへ移す
  - @t-miya
- [FIX] `Sora.supportedVideoCodecTypes` が正しいコーデック一覧を返さない問題を修正する
  - `webrtc_SdpVideoFormat_get_name` の戻り値を `std_string` として扱い、正しいコーデック名を取得する
  - @t-miya

### misc

- [ADD] Windows CI に SimulcastVideoEncoderFactory の FFI テストを追加する
  - @t-miya

### misc

- [FIX] devtools と e2e_test_app でローカルプラグインが再帰的にコピーされる問題を修正する
  - Flutter 3.50 系の SwiftPM 統合でリポジトリ全体がビルドディレクトリへコピーされないようにする
  - Android のネイティブ依存取得先を実体のパッケージルートに解決する
  - @t-miya

## 2026.2.0

**リリース日**: 2026-11-10

- [ADD] iOS の PrivacyInfo.xcprivacy を同梱する
  - Sora Flutter SDK 内の Required Reason API の利用理由を SDK 側で宣言する
  - @zztkm
- [UPDATE] iOS の画面キャプチャの時刻取得を `CACurrentMediaTime()` に変更する
  - Required Reason API に分類される `ProcessInfo.processInfo.systemUptime` の利用をなくすため
  - 公開 API と Dart 側の挙動は変わらない
  - @zztkm
- [FIX] redirect 直後に WebSocket が close されると接続に失敗するバグを修正する
  - @zztkm

### misc

- [ADD] E2E テストの結果を Slack に通知するジョブを追加する
  - @zztkm
- [UPDATE] WebRTC client の worker thread を network thread に統一する
  - @melpon
- [UPDATE] Required Reason API の再導入を検出する CI 検査を追加する
  - @zztkm

## 2026.1.0

**リリース日**: 2026-09-16
