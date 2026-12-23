# 生成器 pilot 実装のファイル別変更計画（2026-12-23・設計のみ・未着手）

対象: 最終候補 `sub_001D64B0_0x1d64b0`（part_007・scalar 3,717・spill 比率 1.9%・dispatch 安全）の B 構成（GPR 常駐＋PC ローカル）から実装する。C 構成（ホット direct call 連結）は B の合格後に別段で追加する。変更は `scratch/vendor_unified/PS2Recomp/ps2xRecomp` のみ。生成物は再生成して差し替える。

## 対象関数集合の段階追加の仕組み

- 設定: `CodeGenerator` に `shadowTargetFunctions`（`std::unordered_set<std::string>`・関数名）を持たせる。既定は空集合（現行発行と同一）。
- 入力: 生成器 CLI／設定ファイル（`config_manager`）で対象関数名の一覧を指定する。env 変数での実行時指定はしない（生成物が再現可能であることが前提のため、設定ファイルに記録する）。
- 段階追加: 1 件ずつ対象集合に追加し、各追加で `generated_equiv_gate`（現行 live 基準）→ smoke compile → dev precheck → judge → harness delta/full → 2-seat verify を通す（`injection-precheck-checklists.md` の固定順序と同一）。
- 切り戻し: 対象集合から除外するだけで現行発行に戻る（生成器変更自体は残してもよいが、対象集合が空のときは現行発行と同一になることを差分検査で担保する）。

## `function_emitter.cpp`（主要リファクタ）

現行は命令ループ（`:173`）で直接 `ss` に書くストリーミング発行。変更:

1. **2 パス化**: 命令ループを 2 回に分ける。1 回目は各命令の `translatedBody`（`cg.translateInstruction`／`cg.handleBranchDelaySlots` の戻り値）をブロック単位のベクターに収集し、2 回目は liveness 計算結果を参照して発行する。`gifDmaKickPlan`・`constantRegisters` の状態は 1 回目で確定させ、2 回目で再利用する（現行の `updateConstantRegisters` 呼び出し箇所と同位置で評価する）。
2. **宣言発行**（対象関数のみ・`:147` のヘッダ直後）: `__m128i shadow[32]; bool shadowLoaded = false; uint32_t pc_local = 0;` を追加。
3. **entry switch**（`:154`）: switch 終了直後に `pc_local = ctx->pc;` と `Ps2ShadowLoad(ctx, shadow, &shadowLoaded, 0xFFFFFFFFu);` を発行する。
4. **ラベル**（`:181`）: 各 `label_<address>:` の直後に `Ps2ShadowLoad(...)` ガードを発行する（初回のみ実ロード）。
5. **per-instruction pc store**（`:259`／`:277`／`:306`）: 対象関数では `ctx->pc` → `pc_local` に置換。`bodyReadsPc()`（`:27-59`）は `ctx->pc` を読む body を検出する判定であり、pc_local モードでは `pc_local` を読む body を検出する pc_local-aware 版に置き換える（`runtime->`／`ps2_stubs::`／`ps2_syscalls::`／`eeCheckpointDue`／`Load`／`Store`／dynamic `READ*`／`WRITE*` のトークン判定は維持し、対象は `pc_local` の読み書きに移す）。
6. **fallthrough pc**（`:306`）: `pc_local = function.end` に置換（関数末尾の pc 公開は次フレームの dispatch が ctx を読むため、関数末尾では `ctx->pc = pc_local` へ materialize する）。

## `control_flow_emitter.cpp`（境界の materialize）

1. **direct call**（`emitDirectFunctionCallIfAvailable` `:249-289`）: 呼び出し前に `ctx->pc = pc_local; Ps2ShadowSpill(ctx, shadow, &shadowLoaded, liveOutMask);`、呼び出し後に `pc_local = ctx->pc; Ps2ShadowLoad(ctx, shadow, &shadowLoaded, 0xFFFFFFFFu);` を発行する。post-call 規律（`isStopRequested`／`ctx->pc == 0`／`ctx->pc == target`／`ctx->pc != fallthroughPc`）の `ctx->pc` は `pc_local` に置換し、return 経路で materialize する。
2. **直接呼び出し `emitDirectCallIfAvailable` `:245`**: `functionName(rdram, ctx, runtime); return;` の前に spill＋`ctx->pc = pc_local` を挿入する（return なので後 reload は不要）。
3. **dispatch**（`:218`/`:324`）: 呼び出し前に `ctx->pc = pc_local`＋spill。後 reload は不要（再入は entry switch で `pc_local` 初期化）。
4. **branch／jump の pc 更新**（18 箇所）: `ctx->pc = ...` を `pc_local = ...` に置換。`ctx->branch_pc`／`ctx->in_delay_slot` は ctx のまま（host が読むフィールド）。
5. **C 構成のインライン化**（B 合格後）: `emitDirectFunctionCallIfAvailable` で対象 callee の命令列を展開し、ラベルを名前空間化・callee の `return` を `goto done;` に置換する。callee の境界（外部 call・dispatch）は callee 側の materialize を維持する。

## Translator／Helper 12 ファイル（機械的置換）

- `GPR_*`／`SET_GPR_*` の発行先を対象関数モードで `SHADOW_*`／`shadow` に切り替える。375 箇所の `fmt::format("GPR_U32(ctx, ...")` は発行ヘルパー（`codegen_helpers.h`）への集約が望ましいが、最小変更では各ファイルの文字列をモード条件で分岐させる。
- `cop0_translator.cpp`／`special_translator.cpp` の pc 書き込み 3 箇所は `pc_local` に置換。
- `elf_parser.cpp` の 28 箇所はスタブ発行側のため対象外（現行発行のまま）。

## 変更不要

`r5900_decoder.cpp`・`config_manager.cpp`（設定の追加のみ）・`function_table_emitter.cpp`・`recompiler_reporter.cpp`・`gif_dma_kick_analyzer.cpp`・`ps2xRuntime`（`ps2_runtime_macros.h` の `SHADOW_*`／`Ps2ShadowLoad`／`Ps2ShadowSpill` は流用）。

## 規模見積もり

約 16 ファイル・約 400 発行箇所。主要リファクタは `function_emitter.cpp` の 2 パス化と `control_flow_emitter.cpp` の境界発行の 2 ファイル。Translator 側は機械的置換が大半。
