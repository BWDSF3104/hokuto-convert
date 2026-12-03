# その23 今後の計画（2026-12-03・ユーザー承認済み）

**Status**: Accepted（実施順序・担当境界を確定。実装は各項目のゲート内だけ）
**Date**: 2026-12-03
**Scope**: 主線 jump-in cycle、FPS/RAM 分岐調査の決着、GPU GS 実測、入力項目7の提案準備、主タスク報告書の作成時期。

## 承認済み計画

1. 主線: jump-in 単点サイクルを従来通り自律継続する。まず `main_capture_fullenv_16_run` を判定し、`0x237f90` 壁の解消・前進・新 blocker から次候補へ進む。
2. 分岐調査: float フィールド `0x9d2600` / `0x9d4600` / `0x1e58710` の owner 特定と FP / timer 原因の切り分けを行い、ゲーム進行への影響の有無を判定する。決着したら DriveReview v3 の最終報告を作成し、FPS 側 v3 を閉じる。報告には Step2 不統合の判断と分岐調査の結論を統合する。
3. GPU GS: その22 の決め方に基づく固定 control で GS のフレーム時間占有率を実測する。Fixer patch 精読と readback detector 設計は並行して進める。実測結果と閾値判定が出たら、実装へ進むかはユーザー判断を仰ぐ形で報告する。この段階では GPU GS 実装へ進まない。
4. 入力項目7: 第一候補を Fixer の SIO2 / DualShock 2 スタック採用の可否とし、従来の単一原因実験案と比較した提案をユーザー判断用に用意する。実験や採用の実施はユーザー判断の後。
5. 主タスクの報告書: 主タスク完了時に作成する。

## 進め方の境界

- 主線 jump-in cycle は止めない。
- 直近の実行軸は 2 → 3。主線 run の待ち時間に RAM 分岐調査と GPU GS の実測準備を進める。
- 入力項目7は新規実験を先に開始せず、Fixer SIO2 / DualShock 2 採用案と従来の単一原因実験案の比較表をユーザー判断用に作る。
- FPS v3 のクローズは、分岐調査が「ゲーム進行に影響あり / なし / 未確認」のいずれかで結論づいた時点で行う。影響が未確認のうちは「確認できない」と書く。
- GPU GS の実装可否判断は、その22で置いた固定 control・perf 窓・本指標・閾値・ばらつき幅の測定結果に基づき、ユーザー承認後にだけ実装フェーズへ進む。

## 関連正典

- 主線 jump-in 手順: `docs/ai/reference/r004-jump-in-gap-loop.md`
- FPS 分岐調査: `docs/ai/tasks/2026-12-03-fps-flavor-ram-divergence-investigation.md`
- GPU GS 測定の決め方: `docs/ai/decisions/2026-12-03-gpu-gs-feasibility-and-backend-switch.md` §その22
- 入力 KI: `docs/ai/known-issues/KI-20261128-17-r004-title-low-fps-input-unconfirmed.md`
