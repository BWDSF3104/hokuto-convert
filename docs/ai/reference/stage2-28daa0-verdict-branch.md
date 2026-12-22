# stage 2 `sub_0028DAA0` 判定分岐（2026-12-23）

現状: judge PASS（manifest vendor `7d5f6b9`・generated `8ecd9ad4…`・flagcheck）・harness delta PASS（d1 7,525.7µs・d8 17,257.4µs・mismatch −1）・harness full 投入中。

## PASS 分岐（harness full・verify まで PASS）

```powershell
# harness full 完了確認後
#   rb_harness_judge_delta0.json: pass=true・first_mismatch_frame=-1・load_failed=false
# verify（ON 相当・env 無し・既定 OFF のまま）
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug stage2_28daa0_verify -Profile stage2-28daa0-verify-114 -Detached
# 完了後: scratch\stage2_28daa0_verify\summary.txt と seat1/seat2 err log を .114 から取得し
#   python docs/ai/tmp/verify_battle_established.py <seat1> <seat2>   (両 seat PASS)
#   python docs/ai/tmp/checksum_seat_compare.py <seat1> <seat2>       (mismatches: 0)
#   step p50/p95 をベースライン（4,183/4,837µs）と比較（verify step はメニュー支配の
#   場合 harness burst が権威。harness delta/full の p50 がベースラインと同等以上に
#   悪化していれば FAIL 扱い）
```

PASS なら次点 `sub_0023C8A0` を投入する:

```powershell
Copy-Item -LiteralPath scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_010.cpp -Destination docs/ai/tmp/live_backup_23c8a0_part_010.cpp -Force
Copy-Item -LiteralPath docs/ai/tmp/staging_23c8a0_next/ps2_recompiled_functions_part_010.cpp -Destination scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_010.cpp -Force
(Get-Item scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_010.cpp).LastWriteTime = Get-Date
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> 5d362f5fc09ba2b3c7c5f54a2f2fa83d8f09261460a3e2a9030e3d1a28a47f43 を確認
# smoke_compile_part.ps1 -Part 010 -> dev precheck -> force-rebuild-part010-114
#   -> unified-release-ltcg-judge-114 -> rb-harness-114 -> rb-harness-full-114
#   -> stage2-23c8a0-verify-114 (VendorPrefix 7d5f6b9・GeneratedHash 5d362f5f...)
```

## FAIL 分岐（harness full・verify・step のいずれか）

```powershell
Copy-Item -LiteralPath docs/ai/tmp/live_backup_28daa0_part_014.cpp -Destination scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_014.cpp -Force
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> 8f37a60d13a69000519d1aefa7f0dc9ab09f479c58fe18af909cd002148b7717 を確認
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug force_rebuild_part014_revert -Profile force-rebuild-part014-114 -Detached
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug stage2_28daa0_revert_judge -Profile unified-release-ltcg-judge-114 -Detached
#    -> verify で step 復旧を確認し、棄却理由を stage2-trial-audit-results.md に記録する。
# 次は sub_0023C8A0 へ（28daa0 の棄却は次候補の投入を止めない）。
```

## 判定記録

- 判定結果は task ファイルに §6.17x として記録し commit+push する。
- iop delta 既定 ON の適用は 28daa0 判定（PASS/FAIL いずれも復旧 judge 完了後）に回す。
