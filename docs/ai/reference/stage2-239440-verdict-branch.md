# stage 2 `sub_00239440` 投入・判定分岐（2026-12-23）

前提: `sub_0023C8A0` 判定 PASS・採用済み（§6.173・generated `5d362f5f…`）。staging は現行 live から再構築済み（`staging_239440_next`・preconvert 全 PASS・期待 aggregate `571073bd962cf676bcfbcab1ceb20d64469a9ac7257de60c20c84cb810f874ab`）。

## 投入（1 part のみ・iop delta 既定 ON 判定完了後）

```powershell
Copy-Item -LiteralPath scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_010.cpp -Destination docs/ai/tmp/live_backup_239440_part_010.cpp -Force
Copy-Item -LiteralPath docs/ai/tmp/staging_239440_next/ps2_recompiled_functions_part_010.cpp -Destination scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_010.cpp -Force
(Get-Item scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_010.cpp).LastWriteTime = Get-Date
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> 571073bd962cf676bcfbcab1ceb20d64469a9ac7257de60c20c84cb810f874ab を確認
# smoke_compile_part.ps1 -Part 010 -> dev precheck -> force-rebuild-part010-114
#   -> unified-release-ltcg-judge-114 -> rb-harness-114 -> rb-harness-full-114
#   -> verify: stage2_239440_verify_114.ps1 -GeneratedHash <上記 aggregate>
#      (ラッパーは準備済み・.114 配置・SHA256 照合済み・VendorPrefix 既定 e69dd7d)
```

## 判定基準

- judge manifest: vendor HEAD（投入時点の nested HEAD）・generated `571073bd…`・flagcheck PASS・exe 更新日時/サイズ確認。
- harness delta/full: exit 0・1200 frames・`first_mismatch_frame=-1`・`load_failed=false`・全 depth サンプリング。d1/d8 p50 を `sub_0023C8A0` judge（d1 7,424.5µs・d8 16,823.8µs／full d1 5,278.2µs・d8 32,463.5µs）と同等以上に悪化していれば FAIL 扱い（harness burst が権威）。
- verify: 両 seat `inBattle=1`・決定論 mismatch=0／3,002 frames。

## FAIL 分岐（harness・verify・step のいずれか）

```powershell
Copy-Item -LiteralPath docs/ai/tmp/live_backup_239440_part_010.cpp -Destination scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_010.cpp -Force
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> 投入前 aggregate（23c8a0 採用時点・571073bd 前の値）を確認
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug force_rebuild_part010_revert -Profile force-rebuild-part010-114 -Detached
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug stage2_239440_revert_judge -Profile unified-release-ltcg-judge-114 -Detached
#    -> verify で step 復旧を確認し、棄却理由を stage2-trial-audit-results.md と task ファイルに記録する。
# 次は sub_001F7AD0 へ（239440 の棄却は次候補の投入を止めない。staging_1f7ad0_next の aggregate は再算出）。
```

## 判定記録

- 判定結果は task ファイルに §6.17x として記録し commit+push する。
- 23c8a0 の FAIL 分岐は §6.173 の PASS 判定により不要となった（復旧は不要）。
