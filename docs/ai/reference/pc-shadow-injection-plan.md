# pc-shadow 投入計画（2026-12-23・最終確定）

設計・証拠は `gpr-pc-shadow-design.md`。変換脚本は `docs/ai/tmp/apply_pc_shadow.py`（1 関数・staging コピー上）。

## 投入順序（全 5 件 staging 化・precheck・等価性ゲート PASS 済み）

| # | 対象 | part | staging aggregate | 静的消去数 | sync 比率 | 備考 |
|---:|---|---|---|---|---|---|
| 1 | `sub_002ACB20_0x2acb20` | 015 | `4843c838…` | 3,126 | 0.5% | pilot・direct 0・読み出し 0 |
| 2 | `sub_001D64B0_0x1d64b0` | 007 | `9cd0045b…` | 2,339 | 12.6% | direct 70 |
| 3 | `sub_001E5AC0_0x1e5ac0` | 007 | `92980ffe…` | 2,293 | 15.7% | direct 90 |
| 4 | `sub_0015DB10_0x15db10` | 003 | `abc60fac…` | 13,643 | 44.3% | direct 2,179・return 同期 6,573・最大効果候補 |
| 5 | `sub_001FAFF0_0x1faff0` | 008 | `8f800af1…` | 5,525 | 39.2% | `runtime->*` 同期 180・同期規則の厳密性確認 |

投入開始条件: iop delta 既定 ON 判定完了（nested HEAD が確定）かつ stage 2 投入キュー（`sub_00239440` → `sub_001F7AD0` → 予備 2 件）の判定完了。pc-shadow は stage 2 投入とは独立だが、generated aggregate が変わるため各件とも投入直前に staging を現行 live から再構築する（staging の aggregate は投入時点の値で再算出）。

1 件目（`sub_002ACB20`）の再構築準備は完了: 既存 `staging_pcshadow_2acb20`（aggregate `4843c838…`）は現行 live（`5d362f5f…`）との差分が pilot 関数 1 件のみであることを確認済み（iop delta 既定 ON commit `e69dd7d` は ps2xIOP のみで generated は不変のため、再構築不要）。投入時は `build_pcshadow_staging_next.ps1` で現行 live から再生成してゲートを再実行する。`sub_00239440` 投入後（live `571073bd…`）は既存 staging が part_010 のみ stale になるため、投入前に必ず現行 live から再構築すること。force-rebuild-part015-114・part003-114 は追加・push 済み（live 154 件目・対象 part 10 本すべて揃い）。

## 1 件ごとの固定ゲート順序

1. 現行 live から staging を再構築（`build_pcshadow_staging_next.ps1`）→ `transform_precheck.py` PASS・`generated_equiv_gate.py` PASS（全指標 drift 0 必須）。
2. 投入前に現行 live part を `docs/ai/tmp/live_backup_pcshadow_<fn>_part_<NNN>.cpp` へ退避し、live generated へ変換済み part をコピー（1 件のみ）→ mtime 更新 → aggregate を記録。
3. `smoke_compile_part.ps1 -Part <NNN>` PASS（実再コンパイル確認）。
4. dev precheck（`background_build.ps1 start` → `ninja_main_dev_noltcg.ps1 -Mode build`）PASS。
5. force-rebuild（`force-rebuild-part0NN-114`）→ judge（`unified-release-ltcg-judge-114`）→ manifest（vendor/generated/flagcheck）確認。
6. harness delta（`rb-harness-114`）→ harness full（`rb-harness-full-114`）: exit 0・1200 frames・`first_mismatch_frame=-1`。
7. 2-seat verify（投入版 GeneratedHash を渡した verify ラッパー）→ battle 成立・決定論 mismatch=0 → step p50/p95 を現行ベースライン（harness burst が権威）と比較。

## 回帰時の取り消し手順

step 悪化・harness FAIL・決定論 mismatch のいずれかで取り消す:

```powershell
Copy-Item -LiteralPath docs/ai/tmp/live_backup_pcshadow_<fn>_part_<NNN>.cpp -Destination scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_<NNN>.cpp -Force
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> 投入前の aggregate を確認
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug force_rebuild_part<NNN> -Profile force-rebuild-part<NNN>-114 -Detached
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug pcshadow_<fn>_revert_judge -Profile unified-release-ltcg-judge-114 -Detached
#    -> verify で step 復旧を確認し、棄却理由を gpr-pc-shadow-design.md と task ファイルに記録する。
```

## 完了条件

- 投入した対象は step 非悪化かつ全ゲート PASS のもののみ live に残す。
- 投入結果を task ファイルに記録し commit+push する。
- 期待寄与は静的消去数表（`gpr-pc-shadow-design.md`）で管理し、実測 step で差し替える。
