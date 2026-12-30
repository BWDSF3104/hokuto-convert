# 画面確認機械ゲートと投入入口1本化の照合（2026-12-31）

**Date**: 2026-12-31

## 画面確認の機械ゲート

- 実装済み: `visual_gate_check.ps1` は `-ReferenceDir` 未指定で FAIL（同一 seat+frame の参照比較必須）、`ggpo_battle_evidence_run.ps1` は gate verdict を `run_summary.result` へ反映し、gate FAIL で result を FAIL にする。
- 欠落だった項目: `single` モードが `PENDING_IMAGE_REVIEW` で PASS でき、機械ゲートを通していなかった。commit `bb7016f4` で single モードにも `visual_gate_check` を適用し、gate FAIL で result を FAIL に強制（テスト `test_single_mode_gate_enforcement.ps1` ALL PASS、`test_visual_gate_check.ps1` ALL PASS）。
- 回帰テストの残存 fixture 問題（`Copy-Item` 先の既存 dir）も同 commit で修正した。

## 投入入口1本化

- 実装済み: local は `tools/run/launch_job.ps1`（preflight fail-fast＋`background_build.ps1 start`）、remote は `background_build_remote.ps1`（profile＋precheck-114）。`background_build.ps1` 自体にも投入前機械検証がある。`test_launch_job.ps1` ALL PASS。
- 残り（コード欠落ではない）: `docs/ai/rules/agents-detail.md` 等の例示が直接 `background_build.ps1 start` のまま（ドキュメント drift）。tmp スクリプト経由の run は launch_job が拒否する設計（tools/ 配下必須）で、preflight は `background_build.ps1` の検証に委ねる。
- 既定化・性能主張更新は行わない。

## 結論

- 機械ゲートの不足分は single モード適用で解消。入口1本化は local/remote で入口が分離されている状態が実物確認できた。ドキュメント例示の整理は判断不要だが、tmp スクリプト run の移行は scripts の置き場変更を伴うため別判断として分離する。
