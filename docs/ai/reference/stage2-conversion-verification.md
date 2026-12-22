# stage 2 変換投入時の検証チェーン（1 関数ずつ）

変換は 1 関数ずつ・コピーで試験し、監査 PASS 後に live generated へ適用する。投入順は固定（順序を飛ばさない）。

## 1. コピー上試験（live 未変更）

```powershell
# 変換（<part_file> <function_name>）— 監査より先に実行すること
python docs/ai/tmp/apply_gpr_shadow.py <copy_part.cpp> <function_name>
# ローカル監査＋precheck を一括（変換済みコピーに対して実行）
pwsh -NoProfile -File docs/ai/tmp/stage2_convert_check.ps1 -PartFile <copy_part.cpp> -FunctionName <function_name>
```

ローカル監査＋precheck の一括脚本は `docs/ai/tmp/stage2_convert_check.ps1`（変換済みコピーに対する実行を前提とし、未変換の生 part に対しては spill 監査が FAIL する）。

## 2. live 適用＋dev precheck

1. 変換済み part を `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/` にコピー。
2. `background_build.ps1 start` で `ninja_main_dev_noltcg.ps1 -Mode build`（compile-only）を通す。
3. 失敗時は変換を 1 件取り消し、原因を記録して次へ。

## 3. judge＋harness（.114）

```powershell
# judge（unified-release-ltcg-judge-114・manifest vendor/generated/flagcheck を確認）
# harness delta
background_build_remote.ps1 -Slug stage2_<fn>_harness_delta -Profile rb-harness-114 -Detached
# harness full
background_build_remote.ps1 -Slug stage2_<fn>_harness_full -Profile rb-harness-full-114 -Detached
```

両モード PASS（1200 frames・`first_mismatch_frame=-1`）が必須。

## 4. battle 成立＋決定論＋step 比較

```powershell
# 2-seat verify（unify-fixed-verify-114）
# battle 成立ゲート
python docs/ai/tmp/verify_battle_established.py <seat1_err.log> <seat2_err.log>
# 決定論（同レシピ judge 間・mismatch=0）
python docs/ai/tmp/checksum_seat_compare.py <seat1_err.log> <seat2_err.log>
```

step p50/p95 を fixed2 ベースライン（4,183/4,837µs）と比較し、改善方向であること（悪化時は取り消し）。

## 5. 記録

task ファイルに §6.13x として、変換関数・spill 監査結果・harness 両モード・battle・決定論・step 比較を記録して commit+push。

## 投入前チェックリスト（完成形・1 関数ごと）

- [ ] 試験変換コピーで `stage2_convert_check.ps1`（spill 監査＋transform precheck）PASS
- [ ] staging dir で `stage2_preconvert_check.ps1`（上記＋等価性差分）PASS・ドリフト 0
- [ ] live generated へ変換済み part をコピー（1 件のみ）
- [ ] `smoke_compile_part.ps1 -Part <NNN>` PASS
- [ ] dev precheck（`ninja_main_dev_noltcg.ps1 -Mode build`）PASS
- [ ] judge manifest（vendor `e984ebb`・generated aggregate・flagcheck PASS）確認
- [ ] harness delta PASS（`rb-harness-114`・1200 frames・mismatch −1）
- [ ] harness full PASS（`rb-harness-full-114`・同条件）
- [ ] battle 成立ゲート PASS（`verify_battle_established.py` 両 seat）
- [ ] 決定論（`checksum_seat_compare.py` mismatch=0・同レシピ judge 間）
- [ ] step p50/p95 がベースライン（4,183/4,837µs）より悪化していない
- [ ] task ファイルに §6.13x 記録＋commit+push

## FAIL 時の取り消し手順（実コマンド列）

step 回帰や決定論 FAIL が判明した場合は変換を 1 件取り消し、棄却理由を記録する。

```powershell
# 1. live generated を変換前の aggregate に復旧（例: fixed2 f2bc5729）
Copy-Item -LiteralPath scratch/genproof_unify_test/ps2_recompiled_functions_part_009.cpp -Destination scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_009.cpp -Force
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> f2bc57299484062c07b917b2e4fb77307455cae024f0d52d9ec5ec474a1f7291 を確認
# 2. stale object を削除してから judge（mtime 更新に頼らない）
background_build_remote.ps1 -Slug force_rebuild_part009 -Profile force-rebuild-part009-114 -Detached
background_build_remote.ps1 -Slug <fn>_revert_judge -Profile unified-release-ltcg-judge-114 -Detached
# 3. verify で step 復旧を確認（unify-fixed-verify-114）
```

## 既存脚本・profile 一覧

| 手段 | 用途 |
|---|---|
| `docs/ai/tmp/apply_gpr_shadow.py` | GPR shadow 変換 |
| `docs/ai/tmp/audit_shadow_spill.py` | spill 監査（violations=0） |
| `docs/ai/tmp/transform_precheck.py` | 変換 TU compile-only |
| `tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build` | dev precheck |
| `unified-release-ltcg-judge-114` | judge ビルド |
| `rb-harness-114` / `rb-harness-full-114` | harness 両モード |
| `unify-fixed-verify-114` | 2-seat verify |
| `docs/ai/tmp/verify_battle_established.py` | battle 成立ゲート |
| `docs/ai/tmp/checksum_seat_compare.py` | 決定論比較 |
