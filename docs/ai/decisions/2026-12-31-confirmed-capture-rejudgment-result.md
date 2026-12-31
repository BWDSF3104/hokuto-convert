# confirmed-capture 修正後の再判定結果（2026-12-31・FAIL・タグ付けしない）

**Date**: 2026-12-31

## 検証

- 修正: capture を確認済みステップのみに（nested `51f5751`）。新 exe SHA256 `DF6B8018…`、manifest `2d161d61500d6cf3`、`check_run_exe` RELEASE_OK。
- 参照取り直し（`evidence/vs2p_latest_ref/`）と再判定 run（`evidence/vs2p_latest_114/`）を同一 exe・同一シナリオで実施。両 seat 対戦完走・capture 各 207。
- gate: FAIL 39 件（seat2-reference 38 件 + depth7-strict-bracket 1 件）。depth4 strict bracket は PASS。

## 解釈

- 確認済み capture でも色数乖離が残る（例: f8315-8318、f8394-8400）。re-simulation 中の snapshot が直前の提示フレームを映す可能性があり、capture の確定性は完全には保証されない。
- 盲目的な再 run はしない。次は capture 機構の精査（re-simulation 中の snapshot 挙動）に戻る。
