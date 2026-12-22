# 生成器（ps2xRecomp）現状棚卸し・レジスタ常駐＋pc ローカル保持＋直接呼び出しの生成器レベル設計（2026-12-23・調査・文書化のみ・未着手）

対象: `scratch/vendor_unified/PS2Recomp/ps2xRecomp`（生成器本体）。生成物 17 parts（5,599 関数）はこの生成器の発行結果。現行の shadow 化・pc-shadow・インライン化は後段テキスト変換（`docs/ai/tmp/apply_gpr_shadow.py`／`apply_pc_shadow.py`／`inline_leaf.py`）で適用している。

## 1. 発行テンプレートの所在（ファイルと箇所）

| 発行対象 | ファイル | 箇所・内容 |
|---|---|---|
| 関数ヘッダ・entry switch・per-instruction pc store・ラベル | `src/lib/function_emitter.cpp` | ヘッダ発行 `function_emitter.cpp:147`・entry `switch (ctx->pc)` `:154`・関数先頭 `ctx->pc = function.start` `:163`・命令ループ `:173`・ラベル発行 `:181`・pc store `:259`/`:277`・関数末尾 pc `:306`・`bodyReadsPc()`（pc store 省略判定）`:27-59` |
| 制御フロー・pc 更新・dispatch・直接呼び出し境界 | `src/lib/control_flow_emitter.cpp` | pc 更新 `:156`/`:181-183`/`:199`/`:287`/`:408`/`:462`/`:598-651`（18 箇所）・`dispatchGuestBranch` `:218`/`:324`・直接呼び出し `emitDirectFunctionCallIfAvailable` `:249-289`（`eeCheckpointDue` 前置・post-call 規律・fallthrough pc）・`emitDirectCallIfAvailable` `:245`（`functionName(rdram, ctx, runtime); return;`）・`emitExternalJumpDispatch` `:291` |
| GPR マクロ発行（`GPR_*`／`SET_GPR_*`） | 各 Translator／Helper | `mmi_translation_helpers.cpp` 113・`special_translator.cpp` 57・`instruction_translator.cpp` 54・`cop0_translator.cpp` 41・`mmi_translator.cpp` 31・`elf_parser.cpp` 28・`vu_translator.cpp` 23・`regimm_translator.cpp` 8・`fpu_translator.cpp` 6・`control_flow_emitter.cpp` 11・`jump_table_switch_emitter.cpp` 1・`gif_dma_kick_analyzer.cpp` 1（計 375 箇所・`fmt::format("GPR_U32(ctx, ...")` 形式） |
| pc 書き込み（Translator 側） | `cop0_translator.cpp:145,148`（`ctx->pc = ctx->cop0_epc` 等）・`special_translator.cpp` 1 箇所・`ps2_recompiler.cpp` 1 箇所 | 命令セマンティクスとして pc を直接書き換える少数箇所 |
| ジャンプテーブル | `src/lib/jump_table_switch_emitter.cpp` | `switch (GPR_U32(ctx, ...))` `:18`・直接呼び出し `:27` |
| 関数テーブル・設定・デコーダ・レポート | `function_table_emitter.cpp`・`config_manager.cpp`・`r5900_decoder.cpp`・`recompiler_reporter.cpp` | 発行対象外（関数名解決・設定・デコード・報告のみ） |

## 2. 生成器レベル変更の範囲（変更要／不要）

### 変更要

| 領域 | 内容 | 規模見積もり |
|---|---|---|
| `function_emitter.cpp` | shadow モード時の 2 パス化: 命令 body を先に収集し liveness（後方伝播）を計算してから発行。`shadow[32]` 宣言・`Ps2ShadowLoad` ガード（switch 終了・各ラベル）・direct call 前 spill／後 reload・return 前全量 spill の発行。pc-shadow モード時の `pc_local` 宣言・switch 終了直後の初期化・per-instruction pc store の `pc_local` 化・`bodyReadsPc()` の pc_local 対応 | 1 ファイル・主要リファクタ（現行は命令ループで直接 `ss` に書くストリーミング発行） |
| `control_flow_emitter.cpp` | direct call 前の spill／後 reload・pc 同期の発行。`emitDirectFunctionCallIfAvailable`／`emitDirectCallIfAvailable` の pc 参照を `pc_local` 化。直接呼び出しのインライン化（対象関数集合のとき、callee の命令列をラベル名前空間化して展開・`return;` → `goto done;`） | 1 ファイル・18 pc 箇所＋9 dispatch/呼び出し箇所 |
| Translator／Helper 12 ファイル | `GPR_*`／`SET_GPR_*` の発行先をモードで切り替える（`ctx` → `shadow`・マクロ名 `SHADOW_*`）。375 箇所は機械的置換だが、発行ヘルパー（例: `codegen_helpers.h`）への集約が望ましい | 12 ファイル・375 箇所（機械的） |
| `code_generator.h`／`code_generator.cpp` | shadow/pc-shadow/インライン化の対象関数集合とモードの設定・callee 命令列の参照（インライン化用） | 2 ファイル |
| `jump_table_switch_emitter.cpp` | shadow モード時の `GPR_U32(ctx, ...)` → `SHADOW_GPR_U32(shadow, ...)`・直接呼び出し前 spill | 1 ファイル・2 箇所 |
| `cop0_translator.cpp`／`special_translator.cpp` | pc 書き込み 3 箇所の `pc_local` 化 | 2 ファイル |

合計: **約 16 ファイル・約 400 発行箇所**（機械的置換が大半・主要リファクタは `function_emitter.cpp` と `control_flow_emitter.cpp` の 2 ファイル）。

### 変更不要

- `r5900_decoder.cpp`（命令デコード）・`elf_parser.cpp`（ELF 解析・28 箇所の GPR マクロはスタブ発行側で、shadow モード対象外として残す）・`config_manager.cpp`・`function_table_emitter.cpp`・`recompiler_reporter.cpp`・`gif_dma_kick_analyzer.cpp`（分析用 GPR 参照・発行対象外）・`ps2xStudio`／`ps2xTest`／`ps2xIOP`／`ps2xRuntime`（実行時ヘルパー `ps2_runtime_macros.h` は流用）。

## 3. 後段変換の置き換えと検証の変化

### 不要になる運用手順

- `apply_gpr_shadow.py`／`apply_pc_shadow.py`／`inline_leaf.py` の staging コピー変換と `audit_shadow_spill.py`／`transform_precheck.py` の後段チェック（liveness は生成器側で計算・発行時に担保）。
- 関数 1 件ずつの staging 再構築・1 part 差し替え・mtime 更新・`force-rebuild-part0NN-114` の個別運用（全量再生成になるため、生成物全体の差し替え＋フルビルドが前提）。
- stage 2／pc-shadow／インライン化の投入順序表とチェックリストの関数単位ゲート（生成器の対象関数集合の追加単位に置き換わる）。

### 新たに必要になる検証

- **全量再生成の差分検査**: 生成器変更後の全 17 parts を再生成し、現行 live（後段変換適用済み）と比較。`generated_equiv_gate.py` のハードゲート（関数集合・stub 集合・re-entry case・noinline 数）＋ count drift の明示理由で差分を記録し、後段変換と生成器発行の差分が発行順序・空白・コメントの差に限られることを確認する。
- **対象関数集合の段階追加**: 1 件ずつ追加し、各追加で `generated_equiv_gate`（現行 live 基準）→ smoke compile → dev precheck → judge → harness delta/full → 2-seat verify を通す（後段変換と同じ固定順序）。
- **liveness 計算の単体検証**: 生成器側の後方伝播が `audit_shadow_spill.py` と同一の live-out マスクを出すことを、既存の試験変換（`sub_0021D6F0` 等）との差分比較で確認する。
- **生成器の再現性**: 同一入力 ELF から同一生成物が出ること（生成器バージョン固定・`generated_equiv_gate` の全量比較で担保）。

## 4. hot cluster 1 件の生成器レベル pilot 案

- **対象**: `sub_001D64B0_0x1d64b0`（part_007・scalar 3,717・reads 2,398／writes 1,321／spills 70・spill 比率 1.9%・blocks 565・dispatch 安全）。理由: hot cluster 候補の中で spill 比率が最も低く、pc-shadow との合成も可能。`sub_00270A50`（pilot の後段変換対象）は dispatch 不安全で pc-shadow との合成ができないため、生成器 pilot としては 2 件目以降に回す。
- **範囲**: GPR shadow のみ（pc-shadow／インライン化は OFF）。対象関数集合に `sub_001D64B0` のみを入れて全量再生成し、現行 live（後段変換適用済み）との差分が対象関数 1 件に限られることを `generated_equiv_gate` と差分確認で担保する。
- **測定方法**: judge → harness delta/full → 2-seat verify。step 比較は harness burst（d1/d8 p50）を権威とし、ベースラインは pc-shadow pilot 判定時の値（`pcshadow-2acb20-verdict-branch.md` のベースラインに置き換える）。
- **合格基準**: harness delta/full PASS・決定論 mismatch=0・battle 成立・**かつ** step p50 で 400〜500µs 以上削減（または 10% 以上）、p95 悪化なし、depth 4／8 burst でも同方向、再測で再現すること（測定契約: `measurement-contract.md`）。100µs 未満の改善、p95／burst 悪化、spill 相殺は中止条件。
- **停止条件**: 全量再生成で `generated_equiv_gate` のハードゲート違反が 1 件でも出たら生成器変更を取り消す。harness/verify FAIL・決定論 mismatch・step 悪化（d1/d8 がベースライン比 +2% 超）なら対象関数集合から除外し、後段変換への切り戻しで復旧する。生成器変更が `ps2xRecomp` の他機能に波及する場合は着手を見直す。
- **着手条件**: pc-shadow pilot（`sub_002ACB20`）の判定で効果が確認できること（実測改善）。効果なし／回帰の場合は生成器恒久化に着手しない。

## 期待寄与

**未実測・上限見積もりのみ。** 後段変換の実測が harness 等価だった現状では、生成器側恒久化の寄与も同水準が見込みで、depth 4 残差 −1,043µs（model (a)）を単独では埋めない。恒久化の価値は「1 件ずつ投入する運用コストの解消」と「全関数の網羅適用による累積効果」にあり、寄与は実測で確定する。
