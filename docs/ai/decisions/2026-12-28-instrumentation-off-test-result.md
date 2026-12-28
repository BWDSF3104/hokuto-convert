# IOP／spu2 計装の OFF 挙動確認（2026-12-28）

**Date**: 2026-12-28

## 実装（nested repo commit `ce3b84b`）

- `PS2X_IOP_RESTORE_PROF`（既定 OFF）: `ggpo_session.cpp` の IOP restore（ramOnly／subsystem）に計時・`[iop-restore-prof]` 行。
- `PS2X_SPU2_RAM_SAVE_SKIP`（既定 OFF）: `ps2_runtime.cpp` の captureState 直後に `spu2.ram.clear()`（iopRam／gsVram の clear と同パターン）。

## OFF 挙動テスト

- `docs/ai/tmp/test_instr_off.ps1`: env 未設定でローカル rb harness（delta モード）を実行し、`pass=true`・`first_mismatch_frame=-1` を要求。
- 結果: **PASS**（dev ビルド・計装入り exe）。OFF 時は現行と同一挙動。
- 判定 exe には混ぜていない（dev ビルドのみで確認）。
