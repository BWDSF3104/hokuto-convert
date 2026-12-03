# 主線 return stub 残存候補のユーザー判断用提案（2026-12-03 その27）

**目的**: 主線 jump-in cycle の return stub 型残存候補について、一括適用可否を判断できる材料を出す。適用はしない。

## 数値の再実測

その27本文は「return stub 残り59件」を前提にしているが、2026-12-03 22:17 時点の current main scratch では同じ除外条件の 59 件を再現できなかった。実測は次の 2 系統に分かれる。

| 測定 | 件数 | 根拠 |
|---|---:|---|
| 旧 global return stub nop-run 候補（2026-12-03 09:15） | 75 | `scratch\jumpin_return_stub_global_list.txt` / `scratch\r004_candidates_return_stub_global_probe.txt` |
| 現行 global return stub nop-run 候補（2026-12-03 22:17） | 70 | `scratch\jumpin_return_stub_all_candidates_now.txt` / `scratch\jumpin_return_stub_all_list_now.txt` |
| 旧限定範囲 return stub（sub_001FAFF0 系）形状外 | 138 | `scratch\jumpin_return_stub_list.txt` |
| 旧限定範囲 return stub（sub_001FAFF0 系）バッチ形状一致 | 16 済み | `tools/analysis/r004/candidates/r004_candidates_jumpin_return_stub_batch.txt` |

したがって「59 件」は、75 件 / 70 件からさらに何を除外した数値かを指定しないと現行 scratch で一意に再構成できない。以下は現行 70 件を全候補として提示する。59 件版が必要なら、除外条件（例: 未到達関数除外、runtime observed candidate chain 近傍のみ、特定 part 除外など）を決める必要がある。

## 形状監査

現行 global candidate file に対する audit 結果:

```text
candidate_count=70
block_count=70
not_in_register_count=70
case_missing_count=0
label_missing_count=0
range_violation_count=0
symbol_mismatch_count=0
other_problem_count=0
total_problems=70
verdict=FAIL exit_code=1
```

FAIL は「未登録候補を audit した」ためであり、形状不良という意味ではない。`case_missing_count=0` / `label_missing_count=0` / `range_violation_count=0` / `symbol_mismatch_count=0` はすべて良好で、生成物側には `switch case` と `label` が存在し、apply が挿入可能な return stub 候補 70 件として扱える。

## 過去の一括 16 件の結果

- 決定: `docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md`
- 一括許可対象: nop 列末尾の `jr $ra` 形状かつ同一 stub 本体への `REGISTER_BLOCK_ENTRY` のみ。
- 適用 16 件: 0x1fb9e0, 0x1fc110, 0x1fc300, 0x1fc640, 0x1fc790, 0x1fc960, 0x1fd4e0, 0x1fd550, 0x1fd700, 0x1fd890, 0x1fd8e0, 0x1fe490, 0x1fe5a0, 0x1fe670, 0x1fe6c0, 0x1ffe00。
- 検証 run: `main_capture_fullenv_9_run`
- 結果: 壁 0x1fd700 から 0x1e3050 へ移動、vblank 115788→135500、dma/gif 16900→17222 (+322)、missing-target は次壁のみ、バッチ起因の new unresolved は 0 件、退行なし。

## 候補グループ（現行 70 件）

一覧ファイル: `scratch\jumpin_return_stub_all_list_now.txt`

| 関数領域 | 候補数 | 判断メモ |
|---|---:|---|
| `sub_00123790_0x123790` | 3 | 旧 low range。runtime wall 近傍証拠は薄い。優先度低。 |
| `sub_0013E850_0x13e850` | 1 | 同上。 |
| `sub_0015AB40_0x15ab40` | 1 | 同上。 |
| `sub_001B48B0_0x1b48b0` | 1 | 同上。 |
| `sub_001CFF00_0x1cff00` | 1 | 同上。 |
| `sub_001EF220_0x1ef220` | 10 | 0x1e15a0 / 0x1e1bc0 / 0x1e3050 系が適用済み。主線 wall 近傍と重なる可能性があり、バッチ候補として中〜高優先。 |
| `sub_00209FF0_0x209ff0` | 6 | 旧 return stub バッチ 16 件と同関数系統。ただし runtime observed ではない個別住所には低優先。 |
| `sub_00224A70_0x224a70` | 12 | 0x2275d0 近傍の別領域候補を含む。現行 wall 0x1fad40 より前方の future candidate 候補として観察向き。 |
| `sub_0023FE30_0x23fe30` | 9 | 0x237f80 / 0x237f90 が適用済み。主線 wall 近傍と重なる可能性があり、バッチ候補として中〜高優先。 |
| `sub_0025A630_0x25a630` | 6 | 0x259500 / 0x25aca0 系近傍の候補があるが、形状外通常 epilogue 側とは別。runtime evidence が出るまでは中優先。 |
| `sub_002706F0_0x2706f0` | 10 | まだ runtime wall 証拠は薄い。優先度中低。 |
| `sub_002A4260_0x2a4260` | 9 | まだ runtime wall 証拠は薄い。優先度中低。 |
| `sub_002EF348_0x2ef348` | 1 | 単発。優先度低。 |

## 推奨（未実施）

1. まず主線 single-point cycle を `0x1fad40` 検証 run まで進め、runtime evidence を増やす。
2. その結果次第で、バッチ候補は「runtime wall 近傍」と「同じ関数に適用済み wall がある候補」に限定する。
   - 候補 16 件上限を置くなら `sub_001EF220` (10) と `sub_0023FE30` (6) の計16件が最も説明しやすい。
3. `sub_00224A70` 以降は、runtime unresolved target として実際に観測されるまで単点サイクル側で扱う。
4. 59 件という数字を判断単位にするなら、75/70 から除外した 11〜16 件の除外条件を先に固定する。現時点では「return stub 70 件」が正典数値。

## 関連ファイル

- `scratch\jumpin_return_stub_all_candidates_now.txt`
- `scratch\jumpin_return_stub_all_list_now.txt`
- `scratch\jumpin_return_stub_global_list.txt`
- `scratch\r004_candidates_return_stub_global_probe.txt`
- `tools/analysis/r004/candidates/r004_candidates_jumpin_return_stub_batch.txt`
- `docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md`
- `docs/ai/reference/r004-jump-in-gap-loop.md` §候補状態表
