# GS queue backpressure fix 検証結果と root cause 確定（2026-12-08）

## 決定

`gs_pcsx2_backend.cpp` の GS queue backpressure 修正（fix A: worker drain 後の `m_cv.notify_all()`・fix B: `enqueueWork` の unlock/waitLock/再ロック除去 → `m_cv.wait(lock, pred)` のみ）を**採用**とし、root cause（queue > 64MB 時の backpressure 分岐での m_mutex double-lock + worker drain の lost wakeup）を確定記録する。設計正典: `docs/ai/reference/gs-queue-backpressure-fix-design.md`。本エントリはその検証結果の記録であり、設計を supersede しない。

## 検証結果（2026-12-08 15:3x-15:4x）

- **.114 並行 5 run（gsfix_run1..5・unified-runner-only・target 700000）全 clean**: exit 0・crash マーカー（ee-scheduler:system-error / throw-site / EDEADLK / deadlock）ゼロ・`reason=stall` ゼロ・meta reason=target-vblank（vblank 700010-701225・elapsed 2940-3166s）→ 旧 stall 窓（vblank >1800）通過・crash/stall 消滅。
- **backpressure 発火の直接確認は不完全**: `[pcsx2gs-summary]`（1024 vblank ごと）の queue_bytes サンプル peak は run1-3 で 67,038,288 B（64MB limit の 99.9%）・run4 26,744,320・run5 2,108,288 → above-limit サンプルゼロ。enqueue 時点 block は log を残さず、サンプル間隔の真 peak は不明。
- **step 4 state hash 非退行は実施不能**: gsfix run は PS2X_STATE_HASH 未設定（hash_lines=0）、pre-fix exe 成果物は gsfix_build で上書き済み → known-good の hash 付 log 不在。代替証拠として修正 exe 上の scenario 経路決定論ペア（common vblank 50 点 DETERMINISTIC・fields_first_diff={}・系統B task 記録）を確認。
- **targeted 発火実験（ローカル・env override・コード変更なし）**: 8MB limit は attract queue peak 52,160 B で発火せず clean。16KB limit は**発火したが EDEADLK ゼロ（fix B 有効）一方 guest が vblank 143 で凍結** → stall 検出 + watchdog exit 93（`scratch/runs/gsfix_bp_target_2/`・原因未診断）。rules により記録＋報告して停止・スコープ拡張なし。

## 残る検証ギャップ（open）

1. backpressure 発火の直接確認（5 run のサンプル above-limit ゼロ）。必要なら queue_bytes の enqueue 時点ログ計装または発火可能環境での再実験が要る。
2. `gsfix_bp_target_2`（16KB limit）の guest 凍結原因: 想定スロットリング（limit が持続 drain 率未満）か、backpressure 待ち経路の残存欠陥（guest 駆動 presentation との循環待ち等）か未診断。

## KI-20261208-37

クローズ候補として報告（crash/stall 消滅・root cause code-level 確定・fix 採用）。known-issue の更新 / archive はユーザー判断に委ねる（エージェント側では行わない）。