# pc-shadow pilot `sub_002ACB20` 判定分岐（2026-12-23）

現状: 現行 live `c2020f65…`（fixed2 + stage 2 `sub_0021D6F0`/`sub_0028DAA0`/`sub_0023C8A0`/`sub_00239440`/`sub_001F7AD0` + インライン化 1 件目 `sub_0020D340` + pc-shadow pilot `sub_002ACB20`）。staging は現行 live（`3bfc842d…`）から再構築済み（`staging_pcshadow_2acb20_current`・transform precheck・等価性ゲート PASS・drift 0・rewrites 3,143・syncs 16・restores 1）。judge 投入済み（`unified-release-ltcg-judge-114`）。

## ベースライン（判定比較対象・インライン化 1 件目 judge・§6.177）

| 指標 | 値 |
|---|---|
| harness delta d1 p50 | 7,330.1µs |
| harness delta d8 p50 | 16,877.4µs |
| harness full d1 p50 | 5,202.2µs |
| harness full d8 p50 | 32,833.8µs |

## 判定基準（数値）

- **効果あり**: harness delta の d1 **かつ** d8 の p50 がベースラインより **2% 以上改善**（d1 ≤ 7,183.5µs かつ d8 ≤ 16,540.0µs）し、harness full も悪化していないこと。→ pc-shadow 次点群（`1d64b0` → `1e5ac0` → `15db10` → `1faff0`）を投入する（1 件ずつ・現行 live 再構築）。
- **効果なし**: harness delta の d1/d8 がベースラインの **±2% 以内**（d1 7,183.5〜7,476.7µs・d8 16,540.0〜17,215.2µs）。→ **残りの pc-shadow は投入停止**し、pilot は live に残してよい（等価・非悪化）。
- **回帰**: harness のいずれかが FAIL（`first_mismatch_frame != -1`・`load_failed=true`・exit != 0）、または harness delta の d1/d8 のいずれかがベースラインより **2% 以上悪化**（d1 > 7,476.7µs・d8 > 17,215.2µs）、または verify で battle 不成立・決定論 mismatch ≠ 0。→ 取り消し手順で復旧する。

## 実行コマンド列

```powershell
# 1. judge 完了確認: manifest（vendor e69dd7d・generated c2020f65…・flagcheck・exe 更新日時/サイズ）
# 2. harness delta
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug pcshadow_2acb20_harness -Profile rb-harness-114 -Detached
#    -> relay_artifacts/pcshadow_2acb20_harness/run.log の [rb-harness] pass=true・mismatch -1・d1/d8 p50 を確認
# 3. harness full
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug pcshadow_2acb20_harness_full -Profile rb-harness-full-114 -Detached
# 4. verify（profile pcshadow-2acb20-verify-114 を投入版ハッシュ c2020f65… で作成・push・投入）
#    -> seat err log を .114 から取得し verify_battle_established.py / checksum_seat_compare.py
```

## 回帰時の取り消し手順

```powershell
Copy-Item -LiteralPath docs/ai/tmp/live_backup_pcshadow_2acb20_part_015.cpp -Destination scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_015.cpp -Force
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> 3bfc842d780468c7403ed4624cc624aa7d10fe6e0368aa40f7e05ba5b0d6968e を確認
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug force_rebuild_part015_revert -Profile force-rebuild-part015-114 -Detached
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug pcshadow_2acb20_revert_judge -Profile unified-release-ltcg-judge-114 -Detached
#    -> harness delta/full で d1/d8 復旧を確認し、棄却理由を gpr-pc-shadow-design.md と task ファイルに記録する。
```

## 記録先

- 判定結果は task ファイルに §6.17x として記録し commit+push する。
- 効果あり/なし/回帰のいずれでも、次点群の投入可否を `pc-shadow-injection-plan.md` に反映する。
