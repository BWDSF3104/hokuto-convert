# evidence manifest シナリオ再現性の強化（2026-12-28）

**Date**: 2026-12-28
**Decision**: `ggpo_battle_evidence_run.ps1` の manifest にシナリオ再現性項目を必須化した。新 slug から適用し、既存 evidence は書き換えない。

## 追加項目

- `scenario`: `-Scenario` 指定値（未指定時は `Mode-state-load-StateLoadAt` で導出）。r4 は `vs2p-charselect-state-load-4200-depth48`。
- `recipe`: `ggpo_battle_evidence_run.ps1`／`online_seat_launch.ps1`／`launch_runner.ps1` のパス・SHA256・サイズ・mtime（版・hash）。
- `state_asset`: state asset のパス・SHA256・サイズ・mtime（欠けていれば fail-fast）。
- `environment`: 起動プロセスの `PS2X_*` 環境変数スナップショット（既定からの差分）＋ run パラメータ（frame_delay・capture_frames・target_frames・timeout_ms・port_base・state_load_at・state_load_path・入力ファイル）。

## 検証

- parse チェック 0 errors。DryRun で manifest に 4 項目が入ることを確認（`docs/ai/tmp/r4-dryrun2/`）。
- 既存 r3 等の manifest は変更しない。r4 再投入（`hist_current_ggpo_livegen_114_r4`）から適用される。
