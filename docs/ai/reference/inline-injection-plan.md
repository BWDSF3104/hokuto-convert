# direct-call インライン化投入計画（2026-12-23）

前提: stage 2 `sub_0028DAA0` の判定（judge→harness→verify）が PASS の場合に開始する。変換脚本は `docs/ai/tmp/inline_leaf.py`（適格 leaf の 1 呼び出し元展開・callee は残置）。

## 投入順序表

| # | 対象 | sites | 試験結果（1 呼び出し元） | 期待寄与（step・推定） |
|---:|---|---:|---|---:|
| 1 | `sub_0020D340_0x20d340` | 834 | PASS（`sub_001EA620`・transform・等価性 drift −1 明示） | −30〜−100µs |
| 2 | `sub_001CE800_0x1ce800` | 647 | PASS（`sub_00127CA0`） | −20〜−80µs |
| 3 | `sub_001CDBE0_0x1cdbe0` | 420 | PASS（`sub_0012B560`） | −20〜−60µs |
| 4 | `sub_001B5EC0_0x1b5ec0` | 265 | PASS（`sub_0011FFD0`） | −10〜−40µs |
| 5 | `sub_001CDB50_0x1cdb50` | 274 | PASS（`sub_001321A0`・part_001） | −10〜−40µs |
| 6 | `sub_00122CD0_0x122cd0` | 251 | PASS（`sub_001342D0`・part_001） | −10〜−40µs |
| 7 | `sub_0028EB00_0x28eb00` | 184 | PASS（`sub_0014E490`・part_002） | −5〜−30µs |
| 8 | `sub_001CCB40_0x1ccb40` | 156 | PASS（`sub_0014A420`・part_002） | −5〜−30µs |

適格 leaf 8 件はすべて試験変換で transform precheck・等価性ゲート PASS（direct_calls のみ −件数 明示・他 drift 0）。

期待寄与は計画見積もりで、採用判定は judge step 実測のみ。1 件目は 1 呼び出し元で効果を確認し、効果が確認できたら同対象の全呼び出し元へ拡張する（各拡張も 1 part ずつ・ゲート順序は同じ）。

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
