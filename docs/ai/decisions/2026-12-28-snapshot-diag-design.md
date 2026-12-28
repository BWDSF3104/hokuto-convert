# Snapshot 診断計装の設計と判定基準（2026-12-28）

**Date**: 2026-12-28
**状態**: 設計のみ。実装は frame32 診断完了後。

## 検証対象の読み

「capture は GS worker のフレームバッファを非同期 Snapshot で読む。黒はその vblank 時点で新しい描画が入っていない場合に限る」。

## 計装設計（既定 OFF）

- env: `PS2X_GS_SNAPSHOT_DIAG=1`（既定 OFF）。`gs_pcsx2_backend.cpp` の worker 側のみ。
- `snapshot()`（enqueue 時）: enqueue 時刻（steady_clock µs）と queue 深さを記録。
- `process()` の `WorkType::Snapshot` 処理時: 処理開始時刻・`m_vsyncs` 値・直近 VSync 処理からの経過 µs を記録。
- 1 行/スナップショット出力: `[gs:snapshot-diag] path=... enqueue_us=... process_us=... lag_us=... queue_depth=... vsyncs_at_process=... last_vsync_age_us=...`
- 既定 OFF では挙動・性能に影響しない（記録のみ）。

## 判定基準（先行記録）

- 読みが成立: 黒 capture の `lag_us` が大きい（16ms 以上）または `vsyncs_at_process` が capture vblank 未満（worker が描画に追いついていない）場合。
- 読みが不成立: 黒 capture の `lag_us` が小さい（2ms 未満）かつ `vsyncs_at_process` が vblank 以上なのにフレームバッファが黒な場合。描画は完了しているのに画面に出ていない（提示欠陥）。
- 描画 capture は両条件で lag_us が小さいことを確認し、黒 capture との差で区別する。
