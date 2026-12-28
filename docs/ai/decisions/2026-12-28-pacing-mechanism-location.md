# guest pacing の発生箇所（コード実物）（2026-12-28）

**Date**: 2026-12-28

## 事実（コード）

- `EeScheduler::processDueDeadlines`（`EeScheduler.cpp:3675`）:
  - 決定論 ON（`PS2X_SCHED_DETERMINISTIC=1`）: `deadlineCycle <= m_eeCycle` の全イベントを即発火。wall-clock を参照しない。
  - 決定論 OFF: `hostDeadline`（steady_clock）で `wait_until` し、`hostDeadline <= pacedNow` を満たすイベントのみ発火。host が遅ければ guest 進行が wall-clock に縛られる。
- runtime 側の GIF 送信ゲートは無条件（前回読解）。送信量の差はこのスケジューラ分岐で説明できる候補。

## 推測（未確定）

- dev（低速）では決定論 ON でも EE cycle が host より先行し、vblank イベントと GIF 送信のタイミングがずれる可能性。決定論 OFF では hostDeadline 待ちで guest が host に追従し、描画分布が変わる可能性。
- 方向は単点テスト（決定論 on/off）で確認する。先行記録の判定基準どおり報告する。
