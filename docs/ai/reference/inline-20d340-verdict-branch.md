# インライン化 1 件目 `sub_0020D340` 判定分岐（2026-12-23）

現状: 現行 live `3bfc842d…`（fixed2 + stage 2 `sub_0021D6F0`/`sub_0028DAA0`/`sub_0023C8A0`/`sub_00239440`/`sub_001F7AD0` + インライン化 1 件目 `sub_0020D340` → `sub_001EA620` 1 呼び出し元展開）。staging は現行 live から再構築済み（`staging_inline_20d340_current`・transform precheck・等価性ゲート PASS・direct_calls −1 のみ）。judge 投入済み（`unified-release-ltcg-judge-114`）。

## ベースライン（判定比較対象・`sub_001F7AD0` judge・§6.176）

| 指標 | 値 |
|---|---|
| harness delta d1 p50 | 7,514.3µs |
| harness delta d8 p50 | 17,141.0µs |
| harness full d1 p50 | 5,223.5µs |
| harness full d8 p50 | 32,795.5µs |
| step p50（固定2 基準・verify はメニュー支配で harness burst が権威） | 4,183µs |

## 判定基準（数値）

- **効果あり**: harness delta の d1 **かつ** d8 の p50 がベースラインより **2% 以上改善**（d1 ≤ 7,364µs かつ d8 ≤ 16,799µs）し、harness full も悪化していないこと。→ 残り 7 件のインライン化を投入する（1 件ずつ・現行 live 再構築）。
- **効果なし**: harness delta の d1/d8 がベースラインの **±2% 以内**（d1 7,364〜7,665µs・d8 16,799〜17,484µs）。→ **残りのインライン化は投入停止**し、候補群の前提（呼び出し除去の寄与）を見直す。1 件目は live に残してよい（等価・非悪化）。
- **回帰**: harness のいずれかが FAIL（`first_mismatch_frame != -1`・`load_failed=true`・exit != 0）、または harness delta の d1/d8 のいずれかがベースラインより **2% 以上悪化**（d1 > 7,665µs・d8 > 17,484µs）、または verify で battle 不成立・決定論 mismatch ≠ 0。→ 取り消し手順で復旧する。

## 実行コマンド列

```powershell
# 1. judge 完了確認: manifest（vendor e69dd7d・generated 3bfc842d…・flagcheck・exe 更新日時/サイズ）
# 2. harness delta
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug inline_20d340_harness -Profile rb-harness-114 -Detached
#    -> relay_artifacts/inline_20d340_harness/run.log の [rb-harness] pass=true・mismatch -1・d1/d8 p50 を確認
# 3. harness full
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug inline_20d340_harness_full -Profile rb-harness-full-114 -Detached
# 4. verify（profile stage2-239440-verify-114 相当を投入版ハッシュ 3bfc842d… で作成・push・投入）
#    -> seat err log を .114 から取得し verify_battle_established.py / checksum_seat_compare.py
```

## 回帰時の取り消し手順

```powershell
Copy-Item -LiteralPath docs/ai/tmp/live_backup_inline_20d340_part_007.cpp -Destination scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_007.cpp -Force
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> 5a77be8b9081fd0d08a20e019a6f193e93ec488a70dad47c945ba469f250afb9 を確認
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug force_rebuild_part007_revert -Profile force-rebuild-part007-114 -Detached
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug inline_20d340_revert_judge -Profile unified-release-ltcg-judge-114 -Detached
#    -> harness delta/full で d1/d8 復旧を確認し、棄却理由を direct-call-inlining-design.md と task ファイルに記録する。
```

## 記録先

- 判定結果は task ファイルに §6.17x として記録し commit+push する。
- 効果あり/なし/回帰のいずれでも、残り 7 件の投入可否を `inline-injection-plan.md` に反映する。
