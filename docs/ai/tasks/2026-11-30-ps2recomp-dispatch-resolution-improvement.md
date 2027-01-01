**Status**: 進行中（diag128で0x1fb5f0 apply/run完了。terminal 0x1fb510、vblank30700横ばい。Stage3 grouped準備済み）
**Date**: 2026-11-30
**Origin**: remote received
**Source**: 2026-11-30-ps2recomp-dispatch-resolution-improvement.md
**Received**: 2026-11-30

**Next Action**: R004 dispatch candidate loop（docs/ai/reference/r004-dispatch-candidate-loop.md）に従いdynamic entry供給の観測を継続。NinjaベンチマークとStage3項目5は完了済みのため次アクションから外す

新規調査：PS2Recompのdispatch解決方式の改善可能性

目的

現在の個別登録方式への依存を減らすため、PS2Recompの解析・コード生成・実行時解決の仕組みを改善できるか調査する。

調査と小規模な実証を優先し、大規模な実装変更は行わない。

1. PS2Recomp標準機能の活用・改善

現在使用しているPS2Recompの実装を対象に、以下の機能を調査する。

- Analyzerによる関数・基本ブロックの検出
- 静的エントリー検出
- 関数内部エントリーの処理
- 間接分岐の解決
- wrapper生成
- runtime lookup
- dispatch tableの自動生成

上流の公開版に存在する機能と現在の実装を比較し、既存機能の活用やAnalyzer・Recompilerの改善によって個別登録を削減できるか判断する。

2. Ghidraによる一括解析

Ghidraの解析結果をdispatch候補の生成に活用できるか調査する。

特に以下を検証する。

- 関数入口の一括抽出
- 基本ブロック入口の抽出
- 関数内部エントリーの検出
- 間接分岐先・ジャンプテーブルの解析
- 実行コードとデータ領域の識別
- 解析結果からdispatch登録用データを自動生成できるか

既存の候補を利用した小規模な実証を行い、検出精度・誤検出・適用可能範囲を確認する。

3. 動的な実行先解決方式

PCSX2などの動的リコンパイル方式を参考に、PS2Recompに応用できるか調査する。

以下の方式を比較する。

- 静的解析による事前一括登録
- runtime lookupによる動的解決
- 未登録コードの動的コンパイル
- インタープリターへのフォールバック
- 事前コンパイルと動的解決を組み合わせるハイブリッド方式

特に、静的に解決できない間接分岐先を個別登録せずに処理できるかを重視する。

実現には、レジスタ・スタック・メモリ状態、関数境界、実行状態の整合性が必要となるため、単に未登録アドレスを別の関数へ割り当てる方式は対象外とする。

4. 方式の比較と推奨

各方式について以下を評価する。

- 技術的な実現可能性
- 現在の実装への導入難易度
- 実行時性能・FPSへの影響
- ビルド時間への影響
- クラッシュ解消への効果
- 実装・保守コスト

最終的に、現在の個別登録方式を維持するよりも効率的な解決方法があるか判断する。

成果物

1. 活用できるPS2Recomp標準機能
2. Ghidra連携による自動抽出の実現可能性と実証結果
3. 動的解決方式の実現可能性
4. 各方式の比較表
5. 最も有効と考える推奨方式
6. 導入する場合の段階的な実装計画と検証条件

調査結果は、公開版の仕様と現在のローカル実装を区別し、ソースコードに基づいて報告すること。

## 調査結果 / 変更内容（2026-11-30 04:30 時点）

### 1. PS2Recomp 標準機能の実装状態

公開版の ran-j/PS2Recomp と、現行ローカル vendor `scratch/vendor/PS2Recomp` で同じ名前の機構を確認した。ローカル側は上流 base SHA `ccc1655f4fe015b1615eb1a5d63e15acf6d69561` を前提に、実行時診断用の local patch を乗せている。

- 公開版の機能:
  - `ps2xRuntime` は guest memory model と function dispatch table を持つ。
  - `lookupFunction(address)` は dense table を lookup し、未登録なら missing function を報告する。
  - `registerFunction` / `replaceFunction` は生成済み dense table slot を更新できる。
  - 上流 README は unresolved static J/JAL sites を runtime lookup fallback に落とすと説明している。
  - Recompiler は internal static entry targets を発見し `entry_...` wrapper を生成すると説明している。
- ローカル実コードで確認した箇所:
  - `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` の `generatedFunctionTableSlot`, `replaceFunction`, `registerFunction`, `hasFunction`, `lookupFunction`, `[guest-branch:missing-target]`。
  - `scratch/vendor/PS2Recomp/ps2xRecomp/src/lib/elf_parser.cpp` の `ScanDataFunctionPointerTables`, `ScanAdjacentLeafThunkRuns`, `loadGhidraFunctionMap`, `m_ghidraMapStarts`。
  - `scratch/vendor/PS2Recomp/ps2xRecomp/src/lib/control_flow_analyzer.cpp` の `result.entryPoints`, `result.jumpTableTargets`, `result.indirectFallbackEntryPoints`。
  - `scratch/vendor/PS2Recomp/ps2xRecomp/src/lib/config_manager.cpp` の `[general].ghidra_output`, `entry_points`, `[jump_tables]`。
  - `scratch/vendor/PS2Recomp/ps2xRecomp/tools/ghidra/ExportPS2Functions.java` は Ghidra から `Name,Start,End,Size` CSV と TOML の `ghidra_output` を出力する。

### 2. 現行 candidate loop が個別登録に寄っている理由

- 現行 runner の停止は generated code の命令境界に `case` / `label` が無く、dense register table にも slot が無い guest PC である。
- `r004_harvest_run_targets.py` は runtime での `[EeScheduler:missing-target]` と `[guest-branch:missing-target]` を抽出する。したがって A 候補は実行観測済みで最も安全。
- 静的 data pointer scan と analyzer の jump table detection は存在するが、本作で必要な handler table は object field の runtime value 経由で変わることがある。静的 ELF の `.data` 初期値だけでなく、heap 上の `[$s1+0x68]` / `[$s1+0x64]` table から選ばれる target がある。
- 生成コードの switch case/label と dense table registration は別の必須要素。register だけ先行させると prologue 誤実行リスク、case/label だけだと scheduler dispatch で table lookup により default 経路になる可能性がある。

### 3. 小規模静的実証（実行済み・本番 apply は未実施）

#### 3A. Ghidra と PS2Recomp 関数境界比較

実行:
```text
python tools/analysis/r010_compare_ghidra_ps2recomp.py
```

結果:
```text
ps2recomp_functions: 5463
ghidra_functions: 6984
common_starts: 5378
ps2recomp_only_starts: 85
ghidra_only_starts: 1606
ghidra_only_inside_ps2_function: 1486
ps2_only_inside_ghidra_function: 47
```

所見:
- Ghidra は PS2Recomp 関数内部の additional entry candidates を 1,486 件持つ。
- ただし Ghidra function boundaries が PS2Recomp の連続区間と常に一致するとは限らない。境界差分 4,192 件あり、Ghidra のみを正典にはできない。

#### 3B. 静的 data pointer candidate 抽出

実行:
```text
python tools/r004/r004_static_dispatch_candidates.py --elf scratch/extracted/SLPM_666.60 --out scratch/r004_candidates_static_pointer_20261130.txt --report scratch/r004_static_pointer_report_20261130.txt
```

結果:
```text
data_words_pointing_to_code=2361
on_instruction_boundary=2359
already_registered=1479
has_case=37
has_label=38
in_switch_function=878
candidate file lines=880
```

Dry-run apply:
```text
python tools/r004/pipeline/r004_apply_dispatch_entries_v2.py scratch/r004_candidates_static_pointer_20261130.txt
```

要約:
```text
planned new table lines = 878
planned generated edits = 1281 across parts 000-015
many candidates skipped for no instruction comment
```

所見:
- 静的 pointer scan は大量の dispatch 候補を出す。特に `0x1e0000..0x1f2000`, `0x212000..0x240000`, `0x29ec00..0x2a0000`, `0x2b3000..0x2bad50` などに集中する。
- ただし `source=static_pointer_scan` だけでは実行観測がない。全件一括 apply は危険。
- `case=True label=True registered=False` の候補は、generated switch entry はあるのに dense table registration が欠けている可能性があり、audit 済み subset を追加登録する価値が高い。
- Ghidra と静的 candidate の重複を照合した:
```text
candidate_count=880
candidate_in_ghidra_functions=672
candidate_case_label_in_ghidra=0
candidate_no_case_label_in_ghidra=672
```
  出力: `scratch/r004_dispatch_improvement_overlap.txt`
- Ghidra は未登録 candidate の 672 件を関数入口として持っている一方、それらは現行 generated code に case/label を持たない。したがって Ghidra map を入力に recompile し直せば case/label 生成候補を増やせる可能性がある。

### 4. 動的実行先解決方式の評価

| 方式 | 技術的実現可能性 | 導入難易度 | FPS影響 | クラッシュ解消への効果 | 判断 |
|---|---|---|---|---|---|
| 静的解析による事前一括登録 | 高。analyzer / Ghidra / static pointer scan で候補を出せる | 中。candidate 分類と audit が必要 | 低〜中。生成 size 増 | 未登録 PC の解消に有効 | 最有望 |
| runtime lookup による動的解決 | 既存 `lookupFunction` はあるが、生成済み table entry が必要 | 低 | 中。dispatch hot path | 既存登録済み target の補助に限定 | 併用可能だが単独解決ではない |
| 未登録コードの動的コンパイル | 上流に runtime JIT なし。recompiler を runtime へ組み込み、code cache / memory safety が必要 | 高 | 中〜高。compile pause、code cache 管理 | 最終的に有望 | 大規模変更。当面対象外 |
| interpreter fallback | runtime に対応 interpreter なし。MMI/VU/GS とレジスタ状態を正確に再現する必要がある | 高 | 高。速度低下 | 部分的回避 | 当面対象外 |
| hybrid static + runtime register | 高。static 候補で generated case/label を作り、runtime で table を補強 | 中 | 低〜中 | 現行 loop の延長として有効 | 当面推奨 |

### 5. 現在の推奨

1. 短期: 現行 R004 loop を止めない。A 候補 1 件を基本に、handler table dump と instruction boundary が一致する B/C 候補だけを小 batch 登録する。
2. 中期: `static_pointer_scan` と Ghidra entries を合成し、`confirmed_by_runtime_target=True` / handler table 証拠 / audit PASS の subset を candidate file として作る。全 878 件の一括 apply はしない。
3. 検証候補: scratch recompile で `ghidra_output` に Ghidra CSV を指定し、`entry_points` や `[jump_tables]` を増やした生成物を作る。比較基準は関数数、decode failure、unhandled instruction 数、unresolved JR/JALR warning、生成行数、ビルド時間、boot probe、full runner の次 blocker。mainline vendor 更新は判断後。
4. 長期: PCSX2 風の dynamic JIT ではなく、static 再コンパイルで generated entry を増やす方向を優先する。runtime dynamic compile は guest state 保存・決定論性・ロールバックへの影響が大きく、Phase 08 前に本格導入しない。

### 5A. handler candidate 分類（追加実測）

実行:
```text
python docs/ai/tmp/r004_handler_candidate_classification_20261130.py
```

出力: `scratch/r004_handler_candidate_classification_20261130.txt`

結果:
```text
runtime_handler_addrs=11
runtime_handler_unregistered_nonzero: 0xAB1A0C, 0x19AA344, 0x19AA350, plus 0x0 sentinel
static candidates case/label unregistered: 37
static candidate case/label overlap with Ghidra starts: 0
static candidate inside 0x1e0000..0x1f2000 with Ghidra only: 0x1e0eb0, 0x1e0fb0, 0x1e1130, 0x1e1160
```

静的 filtered candidate file:
```text
scratch/r004_candidates_static_pointer_case_label_20261130.txt
count=37
```

Dry-run apply:
```text
planned new table lines = 37
planned generated edits = 0
```

所見:
- 37 件は generated code に `case` / `label` が存在するのに dense table register が欠けている候補。登録だけなら wrapper の switch へ到達させる候補。
- ただし実行観測はない。runtime handler field の non-zero 値は object/data 領域 pointer を拾っており、dispatch candidate とは別物。
- 次行動では runtime blocker 前進または handler table evidence がある subset だけ apply する。37 件の一括 apply は保留する。

### 5B. candidate evidence overlay helper（実装完了）

恒久 script: `tools/analysis/r004/r004_candidate_evidence_annotator.py`

実行:
```text
python tools/analysis/r004/r004_candidate_evidence_annotator.py scratch/r004_candidates_diag92_run.txt scratch/r004_candidate_evidence_diag92.txt
```

結果:
- diag92 candidate `0x001F8590` は `classification=A`
- `runtime_confirmed=True`
- `static_present=True`
- `ghidra_present=False`
- apply 後の generated `case=True`, `label=True`, register comment `True`

意味:
- 静的 pointer scan は blocker を事前に検出していたが、apply 許可の根拠は runtime evidence と audit であることを helper 出力からも分離できる。
- diag93 harvest 候補の順位付けに使う。

### 5C. dispatch region candidate ranker（実装完了）

恒久 script: `tools/analysis/r004/r004_dispatch_region_candidate_ranker.py`

実行:
```text
python tools/analysis/r004/r004_dispatch_region_candidate_ranker.py --range 0x1f7ad0-0x1f8b30 --anchor 0x1f8580 --runtime-file scratch/r004_candidates_diag92_run.txt --runtime-file scratch/r004_candidates_diag93_run.txt --out scratch/r004_region_candidate_rank_1f7ad0_anchor.txt --limit 40
```

結果:
- target function range `0x001F7AD0-0x001F8B30` 内の静的 pointer candidate は 31 件。
- 現行 register で未登録は 29 件。
- 高順位候補: `0x1f8610`, `0x1f8650`, `0x1f8490`, `0x1f8a70`, `0x1f8aa0`, `0x1f7ba0`, `0x1f7af0`。
- これらは current generated code に `case` / `label` がまだ無いが、Ghidra CSV 上の関数入口でもある。
- top 5 の dry-run: `planned generated edits = 10`, `planned new table lines = 5`。
- region code inspection: applied block `0x1f8580` は `jr $ra` return block。隣接 handler `0x1f8590` prologue は direct JAL で `0x20d340` と `0x20b920` を呼び、両者は register line 確認済み。同一 region の次候補 batch を評価する場合、直接 callee の未登録有無を一緒に見る必要がある。

評価:
- これは「次 blocker が同じ dispatch 系統で続く可能性が高い」証拠。
- ただし runtime confirmed ではないため、apply するには diag94 以降の runtime blocker または handler table evidence が必要。
- 次 runner harvest が top candidates と一致した場合、audit 済みの小 batch 化を検討できる。

### 5D. Ghidra map recompile config generator（準備完了）

恒久 script: `tools/analysis/r004/make_ghidra_map_recompile_config.py`

実行:
```text
python tools/analysis/r004/make_ghidra_map_recompile_config.py --base-config tools/analysis/config/ps2recomp_analyzer_jump_tables2.toml --ghidra-csv "S:\AppS\Ghidra_PS2\work\ghidra_functions.csv" --out-config scratch/ps2recomp_config_ghidra_map.toml --output-dir scratch/recomp_ghidra_map_out/
```

生成物:
- `scratch/ps2recomp_config_ghidra_map.toml`
- `ghidra_output = "S:\AppS\Ghidra_PS2\work\ghidra_functions.csv"`
- `output = "scratch/recomp_ghidra_map_out/"`

評価計画:
1. この scratch config で analyzer を再実行し、現行 `scratch/ps2recomp_out_skip/` または current generated tree と比較する。
2. 比較指標:
   - 関数数
   - `case` / `label` 数
   - decode failure 数
   - unresolved indirect jump warning 数
   - 生成行数
   - analyzer 実行時間
3. 差分が望ましい方向なら scratch recompile → build → boot probe → runner へ進む。
4. mainline vendor 更新は比較結果を確認してから判断する。

### 5E. scheduler dispatch field 静的観測（diag94）

diag94 runtime log の `EeScheduler:missing-target`:

```text
pc=0x1f8570 branch_pc=0x280df8 ra=0x280e00 s1tbl[0x64]=0xab0cac s1tbl[0x68]=0xab026c
```

generated code 側:

```text
label_280df8: // 0x280df8: jalr $v1
  jumpTarget = GPR_U32(ctx, 3)
  SET_GPR_U32(ctx, 31, 0x280E00u)
  ... dispatchGuestBranch(..., 0x280DF8u, 0x280E00u, IndirectCall, "JALR")
label_280e00: // 0x280e00: lw $v0, 0x64($s1)
label_280e0c: // 0x280e0c: lw $v1, 0xC($v0)
```

解釈:
- 次候補は `[$s1+0x64]` が指す handler table の `+0xC` 値から来る。
- diag94 では `$s1+0x64 = 0xab0cac` で、その handler table entry が `0x1f8570` になった可能性が高い。
- 同一 dispatch 系統の次 blocker は、同じ handler table の他 slot、または別 object の `[$s1+0x68]` table slot である可能性が高い。
- 次診断強化案: scratch runtime 側で `[$s1+0x64]` / `[$s1+0x68]` table の `+0x0..+0xC` を missing-target 検出時に dump する。実装は scratch 内のみ、生成 guest code とは分離して logs だけにする。

### 6. 次の実証予定（未実施）

- Ghidra CSV を `ghidra_output` にした scratch recompile を remote build で実施し、生成物差分を測る。ただし `runner_sources` の現行 candidate patch と混同しないため、出力先は別 scratch にする。
- 静的 880 candidate を handler table dump の offset pattern で分類し、`0x1e0000..0x1f2000` 周辺の A/B/C 候補だけ audit する。
- 次 runner の diag92 以降で、未登録 blocker が静的候補と Ghidra 候補で説明できるかを追跡する。

### 5F. diag95 candidate 0x246570 の dispatch evidence 反映

`diag95_fast_1f8570_run` harvest:

```text
0x00246570 registered=False range=0x002464A0-0x002474B0 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1
```

runtime field:

```text
[EeScheduler:missing-target] thread=1 entry=0x100008 pc=0x246570 branch_pc=0x135814 ra=0x13581c
```

caller 側 generated code:

```text
label_135814: // 0x135814: jalr $v0
...
jumpTarget = GPR_U32(ctx, 2)
SET_GPR_U32(ctx, 31, 0x13581Cu)
dispatchGuestBranch(..., jumpTarget, 0x135814u, 0x13581Cu, IndirectCall, "JALR")
```

評価:
- `classification=A`。runtime confirmed であり、apply 根拠は runtime evidence。
- 静的 pointer scan でも同じ候補が存在していた。Ghidra old overlap には出ない。
- `0x246570` は `sub_002464A0_0x2464a0` 内。prologue の direct `jal` 先 `0x20d090` と `0x1f3860` は register 済み。candidate 適用自体は新たな未登録 callee を増やさない。
- region ranker (`scratch/r004_region_candidate_rank_246570.txt`) は同一 range の未登録候補として `0x246500`, `0x247400`, `0x2472e0`, `0x246780`, `0x246870`, `0x2464f0` を挙げる。これらは static/Ghidra overlap の補助証拠だが、runtime confirmed ではないため次 runner evidence まで apply しない。
- この結果により「static pointer scan + Ghidra CSV overlap + region ranker」は candidate 予測の補助として有効。apply 許可は runtime evidence / raw audit のまま分離する。

### 5G. diag96 candidate 0x239e50 と同一 block の static small batch

runtime field:

```text
[EeScheduler:missing-target] thread=1 entry=0x100008 pc=0x239e50 branch_pc=0x13575c ra=0x135764
```

candidate:

```text
0x00239E50 registered=False range=0x00239440-0x0023A860 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1
```

region ranker (`scratch/r004_region_candidate_rank_239e50.txt`):
- target range: `0x239440-0x23a860`
- static candidates in range: 6
- unregistered selected: 5
- candidates: `0x23a780`, `0x23a810`, `0x23a1e0`, `0x23a410`, `0x23a850`
- 内訳: `0x23a780` / `0x23a810` / `0x23a1e0` / `0x23a410` は Ghidra overlap true。`0x23a850` は Ghidra overlap falseだが `jr $ra` return block。

static small batch 実験:
- `scratch/r004_candidates_diag96_region_batch_dry.txt` で 5 件を scratch vendor へ apply。
- dry run: `planned generated edits=10`, `planned new table lines=5`。
- apply: `APPLIED: 10 generated edits, 5 register lines`。
- audit: `candidate_count=5`, `not_in_register_count=0`, `total_problems=0`, `verdict=PASS`。
- この batch は current `diag97_fast_239e50_run` には反映しない。次の `diag98` build で runtime への影響を確認する。

静的候補全体の現行状態:
- `python tools/r004/audit_register_symbols.py --candidate scratch/r004_candidates_static_pointer_20261130.txt`
- 結果: `candidate_count=880`, `not_in_register_count=870`, `total_problems=870`。
- 全 870 件の一括 apply は行わない。次は runtime blocker 周辺で同一 dispatch lineage / handler table / instruction boundary 証拠が揃う subset だけを増やす。

### 5H. diag97 完了と candidate 0x1ffc10

runner metadata:
- `diag97_fast_239e50_run` 完了: `exit:0`, elapsed `14分49秒`, log `1,094,420` bytes @ `16:01:59`。
- status file ではなく `scratch/diag97_fast_239e50_run.notify-done` に `exit:0`。
- final: `last_pc=0x1ffc10`, `RA=0x28112c`, `branch_pc=0x281124`。
- heap summary: `heapEnd=0x1fcb180`, `callbackTop=0x1fd8000`, `minGap=0x10e80`, `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`, `guard=off`。

state compare:
- diag96 vs diag97: common vblank `100..13500`, `hashes=135`, `verdict=DETERMINISTIC`, `fields_first_diff={}`。
- diag97 は `vblank=13600` まで観測。

candidate:
- `scratch/r004_candidates_diag97_run.txt` = `0x001FFC10 registered=False range=0x001FAFF0-0x00200220 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1`。
- evidence annotator: `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。
- region ranker: target range に静的 candidate 129 件、selected 40 件。高順位は `0x1ffbc0`, `0x1ffb70`, `0x1fb000`, `0x1fb1a0`, `0x1ffe10`。これらは runtime confirmed ではない。

apply:
- dry run: generated `ps2_recompiled_functions_part_008.cpp` に `+2 edits`, planned register lines `1`。
- apply: `APPLIED: 2 generated edits, 1 register lines`。
- audit: `candidate_count=1`, `not_in_register_count=0`, `total_problems=0`, `verdict=PASS`。
- register line: `g_ps2RecompiledFunctionTable[261890] = sub_001FAFF0_0x1faff0; // 0x1ffc10`。

diagnostic:
- final handler table dump: `s4primary_obj[0x68]=READ_OK:0xab1b8c`, `s4primary_hnd[0x68+0..0xc]=0x1ffc10 / 0x1ffbc0 / 0x1ffb70 / 0x1ffb30`。
- `0x1ffc10` だけ apply したが、同一 handler table の `0x1ffbc0` / `0x1ffb70` / `0x1ffb30` も未登録候補として region ranker 上位に出ている。次 build が `0x1ffc10` 通過後にどこへ落ちるかを見て batch 化するか判断する。

## Build / runtime 実験注意
- 現在 scratch には `0x239440` block の static batch 5 件が apply 済み。diag97 exe には入っていなかったが、diag98 build には入る。
- したがって diag98 の初回 blocker 変化は `0x1ffc10` 単独効果ではなく、`0x239440` block static batch の複合効果も含む。次 run の `last_pc`, handler table, harvest candidate を見て attribution を行う。

### 5I. diag98 完了と candidate 0x1ffbc0

diag98 metadata:
- status / notify: `exit:0` @ `16:28:07`
- log: `1,075,863` bytes @ `16:28:07`
- final: `last_pc=0x1ffbc0`, `RA=0x280dd4`, `branch_pc=0x280dcc`
- heap summary: 同一 (`heapEnd=0x1fcb180`, `callbackTop=0x1fd8000`, `minGap=0x10e80`, `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`, `guard=off`)

state compare:
- diag97 vs diag98: common vblank `100..13600`, `hashes=136`, `verdict=DETERMINISTIC`, `fields_first_diff={}`。
- final vblank は `13600` で同じだが、scheduler 到達 PC は `0x1ffc10` から `0x1ffbc0` へ進んだ。

candidate:
- `scratch/r004_candidates_diag98_run.txt` = `0x001FFBC0 registered=False range=0x001FAFF0-0x00200220 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1`。
- evidence: `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`。
- generated 静的確認: `label_1ffbc0` の直接 `jal` 先は `0x20d340`, `0x20d260`, `0x28eae0`。3件とも register line 確認済みで、apply により新たな未登録 callee は増えない。

apply:
- dry / apply: `APPLIED: 2 generated edits, 1 register lines`。
- audit: `candidate_count=1`, `not_in_register_count=0`, `total_problems=0`, `verdict=PASS`。
- register line: `g_ps2RecompiledFunctionTable[261888] = sub_001FAFF0_0x1faff0; // 0x1ffbc0`。

解釈:
- diag98 前に `0x1ffc10` と `0x239440` block static batch が入っているため、`0x1ffbc0` 到達は複数 apply の複合結果。単独 attribution は行えない。
- 次 `diag99` は `0x1ffbc0` 反映後の挙動を見る。もし `0x1ffb70` / `0x1ffb30` 等の同一 handler table family へ進むなら、同一 dispatch lineage の static batch 候補として raw audit と runtime evidence を組み合わせて評価する。

### 5J. diag99 完了と candidate 0x1ffb70

diag99:
- notify: `exit:0` @ `16:51:05`, elapsed `15分11秒`, log `1,096,761` bytes @ `16:51:05`
- final: `last_pc=0x1ffb70`, `RA=0x280e00`, `branch_pc=0x280df8`
- heap summary 同一、`[run] exiting loop` あり
- diag98 vs diag99 state compare: `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`

candidate:
- `0x001FFB70 registered=False range=0x001FAFF0-0x00200220 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1`
- evidence: `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`
- generated: `label_1ffb70` の直接 `jal` 先は `0x122cd0`, `0x205c90`, `0x1cfbe0`。3件 register 済み。
- apply / audit: PASS。register line `g_ps2RecompiledFunctionTable[261850] = sub_001FAFF0_0x1faff0; // 0x1ffb70`

FPS:
- `scratch/ps2_perf_window_diag99_fast_1ffbc0_v5.txt`
- demo `9000-13600`: host_avg `6.6`, low `108`, high `0`, alone `87.9`, upload `7.3`, transfer `2.3`, untracked/s `9.34`, prims/batch `187.1`
- diag98 demo host_avg `8.7` に対し local FPS は低下。dispatch進行と FPS の単調改善は成立していない。remote diag99 baseline を取り、同一 remote build 条件で比較する。

次:
- `diag100_fast_1ffb70_build` 実行開始。
- `0x1ffb30` 等同一 handler family の batch 化は、diag100 の runtime evidence を待ってから判断する。

### 5K. diag100 完了と candidate 0x246870

diag100:
- status: `exit:0` @ `17:12:28`
- log: `1,095,856` bytes @ `17:12:28`
- final: `last_pc=0x246870`, `RA=0x1b3158`, `branch_pc=0x1b3150`
- heap summary 同一、`[run] exiting loop` あり
- diag99 vs diag100 state compare: `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`

candidate:
- `0x00246870 registered=False range=0x002464A0-0x002474B0 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1`
- evidence: `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`
- generated: `label_246870` 直接 `jal` 先 `0x1f4c00`, `0x20d090`, `0x2464a0`。3件 register 済み。
- apply / audit PASS: generated part_011 2 edits, register line `g_ps2RecompiledFunctionTable[334362] = sub_002464A0_0x2464a0; // 0x246870`。

FPS:
- `scratch/ps2_perf_window_diag100_fast_1ffb70_v5.txt`
- demo `9000-13600`: host_avg `8.3`, low `89`, high `0`, alone `87.9`, upload `7.1`, transfer `2.2`, untracked/s `11.47`, prims/batch `199.4`
- diag99 `6.6` から回復したが diag98 `8.7` には戻らない。dispatch 進行と FPS は非単調のまま。

batch 判断:
- diag100 は `0x1ffb30` ではなく `0x246870` へ進んだ。
- 同一 handler family batch 化は保留。次 candidate family は `0x2464A0-0x2474B0` 側。
- 次は `diag101_fast_246870_build` / run evidence を取り、`0x246780` 等の同一 block candidate を評価する。

### 5L. diag101 完了と candidate 0x1ff9a0

diag101:
- status: `exit:0` @ `17:34:23`
- log: `1,104,497` bytes @ `17:34:22`
- final: `last_pc=0x1ff9a0`, `RA=0x28112c`, `branch_pc=0x281124`
- heap summary 同一、`[run] exiting loop` あり
- diag100 vs diag101 state compare: `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`

candidate:
- `0x001FF9A0 registered=False range=0x001FAFF0-0x00200220 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1`
- evidence: `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`
- generated: direct `jal` 先 `0x20d340`, `0x122cd0`, `0x20d290`, `0x200cc0`, `0x28f320`, `0x20b920`。6件 register 済み。
- apply / audit PASS: generated part_008 2 edits, register line `g_ps2RecompiledFunctionTable[261734] = sub_001FAFF0_0x1faff0; // 0x1ff9a0`。
- scheduler handle probe: `0x1ff9a0`, `0x1ff990`, `0x1ff950`, `0x1ff920`。次候補は同一 block の `0x1ff950` / `0x1ff990` / `0x1fb000` などが高い。

FPS:
- `scratch/ps2_perf_window_diag101_fast_246870_v5.txt`
- demo `9000-13600`: host_avg `7.1`, low `107`, high `0`, alone `87.1`, upload `7.8`, transfer `2.3`, untracked/s `9.40`, prims/batch `189.8`, boxpx `74295.8`
- diag100 `8.3` から低下。dispatch 進行と FPS は非単調。

batch 判断:
- `0x246780` 等 `0x2464A0-0x2474B0` batch より、diag101 runtime evidence は `0x1ff9a0` 同一 block を強く支持。
- ただし `0x1ff990` / `0x1ff950` は scheduler handle に現れているが runtime confirmed ではないため、apply は `diag102` evidence まで保留。
- remote `relay_run_fps_diag101` を同一 current scratch 状態で送信済み。remote profile 内比較で次candidate反映のFPS変化を見る。

### 5M. diag102 完了と candidate 0x1ff990

diag102:
- notify: `exit:0` @ `18:03:11`
- status: `exit:0`
- log: `1,097,503` bytes @ `18:03:10`
- final: `last_pc=0x1ff990`, `RA=0x280dd4`, `branch_pc=0x280dcc`
- heap summary stable
- diag101 vs diag102 state compare: `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`

candidate:
- `0x001FF990 registered=False range=0x001FAFF0-0x00200220 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1`
- evidence: `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`
- apply / audit PASS: generated part_008 2 edits, register line `g_ps2RecompiledFunctionTable[261730] = sub_001FAFF0_0x1faff0; // 0x1ff990`。

FPS:
- demo `9000-13600`: host_avg `7.5`, low `96`, high `0`, alone `88.3`, upload `7.0`, transfer `2.2`, untracked/s `10.78`, prims/batch `202.2`, boxpx `70792.9`
- diag101 `7.1` から微小改善だが state compare同一のため host variationとして扱う。

candidate loop判断:
- `0x1ff990` は scheduler handle probe由来の静的示唆と一致し、runtime confirmedへ昇格。
- 次の候補評価は `diag103` final PCで決める。static reviewでは `0x1ff950` / `0x1fb000` が候補だが、まだ runtime confirmed ではない。

### 5N. diag103 完了と candidate 0x1ff950

diag103:
- notify: `exit:0` @ `18:21:53`
- log: `1,074,065` bytes @ `18:21:53`
- final: `last_pc=0x1ff950`, `RA=0x280e00`, `branch_pc=0x280df8`
- heap summary stable
- diag102 vs diag103 state compare: `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`

candidate:
- `0x001FF950 registered=False range=0x001FAFF0-0x00200220 code_loc=True func_start=False case=False label=False verdict=REGISTER_BLOCK_ENTRY source=scheduler_missing_target confirmed_by_runtime_target=True hits=1`
- evidence: `classification=A`, `runtime_confirmed=True`, `static_present=True`, `ghidra_present=False`
- apply / audit PASS: generated part_008 2 edits, register line `g_ps2RecompiledFunctionTable[261714] = sub_001FAFF0_0x1faff0; // 0x1ff950`。
- direct callees `0x122cd0`, `0x20d340` register済み。

FPS:
- demo `9000-13600`: host_avg `8.7`, low `79`, high `0`, alone `87.9`, upload `7.3`, transfer `2.3`, untracked/s `12.61`, prims/batch `192.3`, boxpx `73446.6`
- diag102 `7.5` から上昇したが、state compare同一のため candidate反映による guest進行改善とは断定しない。

candidate loop判断:
- `0x1ff950` は `diag101` scheduler handle probe `+8` からの静的示唆と一致し、runtime confirmed Aへ昇格。
- 同一 handler tableの候補は `0x1ff9a0` -> `0x1ff990` -> `0x1ff950` と進行している。次候補は `0x1ff920` ではなく、`diag104` final PCで `0x1fb000` 等を確認する。

### 5O. remote diag101 完了と remote track分離

remote job:
- slug: `relay_run_fps_diag101`
- local notify: `exit:0` @ `18:28:58`
- copied run.log: `1,046,297` bytes @ `18:28:40`
- final: `last_pc=0x1ff990`, `RA=0x280dd4`
- heap summary stable

remote source反映:
- build開始時 local scratchは `0x1ff9a0` apply済み、`0x1ff990` 未apply。
- remote final target `0x1ff990` は、local diag102が候補applyする前に remoteが独立に到達した blocker。
- remote harvestは local現行 register状態では `ALREADY_REGISTERED` として報告。これはremote build時点では未登録だが、localが先行apply済みであることを意味する。

FPS:
- demo `9000-13500`: host_avg `9.1`, perf_samples `75`, guest_avg `11.8`, low `72`, high `0`, alone `87.5`, upload `7.4`, transfer `2.3`, untracked/s `13.22`, prims/batch `192.4`, boxpx `74577.9`
- remote diag99 `9.1` とほぼ同じ。candidate `0x1ff9a0` 反映は remote profile内 FPS窓を変えていない。

state:
- remote diag99 vs remote diag101: `DETERMINISTIC`
- remote relay2 vs remote diag101: `DETERMINISTIC`
- local diag102 vs remote diag101: `NON_DETERMINISTIC`
- 解釈: remote profileは再実行再現性が高いが、local fast buildとは初期schedulerから異なる。candidate反映がterminal blockerを進めても、sampled FPS窓への影響は remote/local両trackでまだ出ていない。

### 5P. diag104 完了と candidate 0x1ff5a0

diag104:
- notify: `exit:0` @ `18:43:13`
- status: `exit:0`
- log: `1,091,213` bytes @ `18:43:13`
- final: `last_pc=0x1ff5a0`, `RA=0x28112c`, `branch_pc=0x281124`
- heap summary stable
- diag103 vs diag104 state compare: `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`

candidate:
- `scratch/r004_candidates_diag104_run.txt`: `0x1ff5a0` registered=False、`confirmed_by_runtime_target=True`、hits=1。
- `scratch/r004_candidate_evidence_diag104.txt`: classification A / runtime confirmed。
- apply / audit PASS: generated part_008 2 edits, register line `g_ps2RecompiledFunctionTable[261644] = sub_001FAFF0_0x1faff0; // 0x1ff5a0`。
- direct callees `0x20d340`, `0x20d290`, `0x20d260`, `0x122cd0`, `0x28f320` register済み。
- scheduler handle probe: primary object `0xab1adc` の handler table `+0x68` に `0x1ff5a0`, `0x1ff4a0`, `0x1ff3e0`, `0x1ff3d0` が Read OK。次候補は同一 tableの `0x1ff4a0` 以降だが、applyは runtime evidence待ち。

FPS:
- demo `9000-13600`: host_avg `8.8`, perf_samples `83`, guest_avg `10.9`, low `82`, high `0`, alone `87.8`, upload `7.3`, transfer `2.3`, untracked/s `12.52`, prims/batch `192.5`, boxpx `73248.9`
- local FPS variationと candidate反映の効果は分離不能。dispatch進行は terminal blockerで確認できるが、sampled FPS窓は.diag98系と同じ。

candidate loop判断:
- `0x1ff5a0` は diag104 runtime targetで確認。同一 handler table進行は `0x1ff9a0` -> `0x1ff990` -> `0x1ff950` -> `0x1ff5a0`。
- `diag105` は `0x1ff5a0` apply後の次 final PCで候補を確定する。static候補 `0x1ff4a0`, `0x1ff3e0`, `0x1ff3d0` は次run evidenceがあるまで保留。

### 5Q. diag105 完了と candidate 0x1ff4a0

diag105:
- notify: `exit:0` @ `19:09:36`
- log: `1,105,858` bytes @ `19:09:36`
- final: `last_pc=0x1ff4a0`, `RA=0x280dd4`, `branch_pc=0x280dcc`
- heap summary stable
- diag104 vs diag105 state compare: `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`

candidate:
- `scratch/r004_candidates_diag105_run.txt`: `0x1ff4a0` registered=False、`confirmed_by_runtime_target=True`、hits=1。
- `scratch/r004_candidate_evidence_diag105.txt`: classification A / runtime confirmed。
- apply / audit PASS: generated part_008 2 edits, register line `g_ps2RecompiledFunctionTable[261414] = sub_001FAFF0_0x1faff0; // 0x1ff4a0`。
- direct callees `0x122cd0`, `0x20d340`, `0x20d260`, `0x20cdd0`, `0x28eb00`, `0x20cdc0`, `0x1b6010` register済み。
- scheduler handle probeでは `s4primary_obj[0x68]` が `0x0` / `POINTER_ZERO`。この run は terminal blocker 直前に scheduler primary object が消えているため、次候補は final PC evidence で決める。

FPS:
- demo `9000-13600`: host_avg `7.9`, perf_samples `95`, guest_avg `9.5`, low `95`, high `0`, alone `87.6`, upload `7.4`, transfer `2.3`, untracked/s `10.91`, prims/batch `182.5`, boxpx `72587.4`
- candidate反映によるFPS有意差は未確認。state compare同一のまま terminal blockerのみ進む。

candidate loop判断:
- 進行順は `0x1ff9a0` -> `0x1ff990` -> `0x1ff950` -> `0x1ff5a0` -> `0x1ff4a0`。
- 同一 handler table進行は runtime chainとして安定しているが、sampled FPS窓には影響が出ていない。
- `diag106` は `0x1ff4a0` apply後の次 final PCで候補を確定する。static候補 `0x1ff3e0`, `0x1ff3d0` は runtime evidence待ち。

### 5R. diag106 完了と candidate 0x1ff3e0

diag106:
- notify: `exit:0` @ `19:31:41`
- log: `1,092,747` bytes @ `19:31:41`
- final: `last_pc=0x1ff3e0`, `RA=0x280e00`, `branch_pc=0x280df8`
- heap summary stable
- diag105 vs diag106 state compare: `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`

candidate:
- `scratch/r004_candidates_diag106_run.txt`: `0x1ff3e0` registered=False、`confirmed_by_runtime_target=True`、hits=1。
- `scratch/r004_candidate_evidence_diag106.txt`: classification A / runtime confirmed。
- apply / audit PASS: generated part_008 2 edits, register line `g_ps2RecompiledFunctionTable[261366] = sub_001FAFF0_0x1faff0; // 0x1ff3e0`。
- direct callees `0x122cd0`, `0x20d340`, `0x20d290`, `0x205c90`, `0x20bb30` register済み。

FPS:
- demo `9000-13600`: host_avg `7.6`, perf_samples `94`, guest_avg `9.6`, low `93`, high `0`, alone `87.1`, upload `7.8`, transfer `2.3`, untracked/s `11.01`, prims/batch `193.5`, boxpx `71867.7`
- candidate反映によるFPS有意差は未確認。state compare同一のまま terminal blockerのみ進む。

candidate loop判断:
- 進行順は `0x1ff9a0` -> `0x1ff990` -> `0x1ff950` -> `0x1ff5a0` -> `0x1ff4a0` -> `0x1ff3e0`。
- remote diag102 terminal `0x1ff5a0` は local diag104 terminalと一致した。remote/local両trackで `0x1ff5a0` 以降の候補同一系統が見える。
- diag107 は `0x1ff3e0` apply後の次 final PCで候補を確定する。静的距離候補 `0x1ff3d0` が最も近い。
