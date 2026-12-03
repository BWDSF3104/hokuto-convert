# FPS ランナー通知原則の例外（2026-12-03 その5）

## 決定

その4「完了検知は通知を原則とする」に対する FPS 系統限定の例外を追加する。

FPS gate run は通知待ちにしない。FPS ランナーは run 中に remote status / log を能動的に確認し、その3で決めた目安 2 点:

1. 前回壁の通過証跡があること
2. 計測区間の perf サンプルが十分そろっていること

が充足した時点で、自ら remote stop する。

## 適用範囲

- 適用: FPS 系統の remote gate run（例: `fps_rebase_gate_*`, `fps_full_rebase_gate_*`）。
- 対象外: main 系統の jump-in / stall capture run。main 側はクラッシュ・dispatch 停止点観測であり、目安2点だけで早期打ち切りしない。

## 目的

その4の wakeup 保険限定・通知原則を FPS gate の遅延に持ち込まないため。FPS gate は本来「壁通過証跡と perf 区間確保」が完了条件であり、terminal まで待つ必要がない。

## 実装

AGENTS.md §恒久運用の wakeup 条に「FPS gate run は通知原則の例外」を追記した。

## 関連決定

- `docs/ai/decisions/2026-11-30-wakeup-notification-first.md` を FPS gate に限り補足。
- `docs/ai/decisions/2026-12-03-fps-gate-early-stop.md` の運用を確認する手順として位置づける。
