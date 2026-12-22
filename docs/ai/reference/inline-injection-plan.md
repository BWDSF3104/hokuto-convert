# direct-call インライン化投入計画（2026-12-23・最終確定）

前提: stage 2 `sub_0023C8A0` の判定（judge→harness→verify）が PASS の場合に開始する。変換脚本は `docs/ai/tmp/inline_leaf.py`（適格 leaf の 1 呼び出し元展開・callee は残置）。

## 投入順序表（最終確定・2026-12-23）

順序は sites 降順のみで決める（呼び出し頻度は静的情報にないため他指標なし）。全呼び出し元は現行 live で GPR shadow 未変換のため、寄与は呼び出し自体の除去のみ（spill 除去は含まない・`inline_caller_shadow_check.py` 実査）。

| # | 対象 | sites | 呼び出し元（part） | staging aggregate | 試験結果（1 呼び出し元） | 期待寄与（step・推定） |
|---:|---|---|---|---|---|---:|
| 1 | `sub_0020D340_0x20d340` | 834 | `sub_001EA620`（007） | `3bfc842d…` | 投入済み・judge 進行中（`staging_inline_20d340_current`・precheck・等価性 drift −1 明示） | −30〜−100µs |
| 2 | `sub_001CE800_0x1ce800` | 647 | `sub_00127CA0`（001） | `3e87ed7f…` | PASS（`staging_inline_1ce800_current`・transform・等価性 drift −1 明示） | −20〜−80µs |
| 3 | `sub_001CDBE0_0x1cdbe0` | 420 | `sub_0012B560`（001） | `d4ffcfc4…` | PASS（`staging_inline_1cdbe0_current`・同上） | −20〜−60µs |
| 4 | `sub_001B5EC0_0x1b5ec0` | 265 | `sub_0011FFD0`（000） | `3e03d147…` | PASS（`staging_inline_1b5ec0_current`・同上） | −10〜−40µs |
| 5 | `sub_001CDB50_0x1cdb50` | 274 | `sub_001321A0`（001） | `899ae2de…` | PASS（`staging_inline_1cdb50_current`・同上） | −10〜−40µs |
| 6 | `sub_00122CD0_0x122cd0` | 251 | `sub_001342D0`（001） | `e9b5dbc7…` | PASS（`staging_inline_122cd0_current`・同上） | −10〜−40µs |
| 7 | `sub_0028EB00_0x28eb00` | 184 | `sub_0014E490`（002） | `29f6c411…` | PASS（`staging_inline_28eb00_current`・同上） | −5〜−30µs |
| 8 | `sub_001CCB40_0x1ccb40` | 156 | `sub_0014A420`（002） | `2e3b4505…` | PASS（`staging_inline_1ccb40_current`・同上） | −5〜−30µs |

適格 leaf 8 件はすべて現行 live（`3bfc842d…`）から再構築した `*_current` staging で transform precheck・等価性ゲート PASS（direct_calls のみ −1・他 drift 0）。force-rebuild profile は全対象 part（000/001/002/003/007/008/009/010/014/015）live 154 件目まで push 済み。旧 staging（`staging_inline_20d340`／`staging_inline_1ce800` 等・`5d362f5f…` ベース）は**廃止扱い**。各件とも投入直前に現行 live から再構築してゲートを再実行すること（`build_inline_stagings_current.ps1`・aggregate は投入時点の値で再算出）。

期待寄与は計画見積もりで、採用判定は judge step 実測のみ。1 件目は 1 呼び出し元で効果を確認し、効果が確認できたら同対象の全呼び出し元へ拡張する（各拡張も 1 part ずつ・ゲート順序は同じ）。**判定結果（§6.177）: 1 件目は効果なし**（harness delta d1 −2.45%・d8 −1.54%、full d1 −0.4%・d8 +0.12%・モード間で一貫しない・回帰なし）。**残り 7 件は投入停止**（`inline-20d340-verdict-branch.md`）。1 件目は live に残す。

## 1 件ごとの固定ゲート順序

1. 試験インライン（staging コピー上）→ `transform_precheck.py` PASS・`generated_equiv_gate.py` PASS（direct_calls −1 を明示理由で許容・他 drift 0 必須）。
2. live generated へ変換済み part をコピー（1 件のみ・投入前に `docs/ai/tmp/live_backup_<fn>_part_<NNN>.cpp` へ退避）→ mtime 更新（Copy-Item の mtime 維持で ninja が再コンパイルをスキップする罠回避）。
3. `smoke_compile_part.ps1 -Part <NNN>` PASS（実再コンパイル確認）。
4. dev precheck（`ninja_main_dev_noltcg.ps1 -Mode build`）PASS。
5. force-rebuild（`force-rebuild-part0NN-114`）→ judge（manifest 確認）→ harness delta/full → 2-seat verify（battle 成立・決定論・step 比較）。

## 回帰時の取り消し手順

step 悪化・harness FAIL・決定論 mismatch のいずれかで取り消す:

```powershell
Copy-Item -LiteralPath docs/ai/tmp/live_backup_<fn>_part_<NNN>.cpp -Destination scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_<NNN>.cpp -Force
python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> 投入前の aggregate を確認
background_build_remote.ps1 -Slug force_rebuild_part<NNN> -Profile force-rebuild-part<NNN>-114 -Detached
background_build_remote.ps1 -Slug <fn>_revert_judge -Profile unified-release-ltcg-judge-114 -Detached
#    -> verify で step 復旧を確認し、棄却理由を direct-call-inlining-design.md に記録する。
```

## 完了条件

- 投入した対象は step 非悪化かつ全ゲート PASS のもののみ live に残す。
- 投入結果を task ファイルに記録し commit+push する。
