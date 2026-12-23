# 境界意味論の分類（生成器 pilot 前提・2026-12-23・外部レビュー反映）

停止チェック 34,808 箇所と checkpoint 37,097 箇所（現行 live `c2020f65…`・静的箇所数）を、materialize の必要性で分類する。**通常経路で materialize しないこと**を設計要件とする。静的箇所数と動的実行回数は分離して記録する（静的箇所数は `boundary_inventory.py`、動的回数は harness 実行時のカウンタで別途計測する）。

## 分類

| クラス | 意味 | 対象 | materialize の扱い |
|---|---|---|---|
| A: 状態を観測しない高速確認 | 呼び出し先が ctx の状態を読まない | `runtime->isStopRequested()`（`m_stopRequested` の atomic 読みのみ・`ps2_runtime.cpp:4350`）・`eeCheckpointDue` の判定部分（`m_eeScheduler->checkpointDue` のみ・`:4370`）・`ctx->pc == target`／`ctx->pc == 0u` の比較（`pc_local` に置換すれば ctx を読まない）・perf サンプリング（`dcSample`・`gPerfPcFnNs` の累積） | materialize 不要。通常経路では何もしない |
| B: 条件成立時だけ観測 | 通常は A と同じだが、成立経路でのみ ctx を読む／書く | `eeCheckpointDue` の `if (...) { return; }`（成立時は return 経路で materialize）・`Load*`／`Store*`（通常は `m_memory` のみ・例外時のみ `SignalException` が `ctx->pc`／`ctx->cop0_*` を書く）・`isStopRequested() \|\| ctx->pc == 0u` の return 経路 | 成立経路（return／例外）でのみ materialize。`Load*`／`Store*` は pc のみ同期（GPR spill は不要: handler は `ctx->r[]` を読まない） |
| C: 常に観測・保存 | 呼び出し先が ctx の状態を常に読む／書く | `handleSyscall`（`getRegU32(ctx, 3)`・`ctx->r[]` を読む）・`handleBreak`／`handleTrap`／`SignalException`（`raiseCop0Exception` が `ctx->pc`／`ctx->cop0_*` を書く）・`clearLLBit`・`vu0StartMicroProgram`・`dispatchGuestBranch` | 呼び出し前に `ctx->pc = pc_local`＋全量 spill、呼び出し後に `pc_local = ctx->pc`＋全量 reload |

## 監査対象（非ローカル化状態）

- **memory/MMIO helper**: `READ*`／`WRITE*`（dynamic）は `runtime->Load*`／`Store*` へ分岐する。`bodyReadsPc()` の判定対象に含め、B クラスとして扱う（pc のみ同期）。
- **例外・trap**: `SignalException` は C クラス。`handleBreak`／`handleTrap` も C クラス。
- **debug/trace**: `PS_LOG_ENTRY`／`PS_LOG` は ctx を読まない（A クラス）。perf サンプリング（`dcSample`）も A クラス。
- **state hash**: `ObsChecksum` は host 側で ctx を読むため、save/load の境界（関数 return・dispatch）での materialize で担保する。生成コード内に state hash の呼び出し箇所はない。
- **host callback**: `runtime->*` のすべてが ctx ポインタを受け取る。ctx ポインタのエスケープは C クラスとして扱い、全量 spill／全量 reload を発行する。
- **HI/LO・FPU**: `ctx->hi`／`ctx->lo`／`ctx->f[]`／`ctx->fcr31` はローカル化しない（ctx のまま）。GPR 常駐と PC ローカルは `ctx->r[]` と `ctx->pc` のみを対象とする。

## 設計要件

- 通常経路で materialize しないこと（A クラスは何もしない、B クラスは成立経路のみ、C クラスのみ毎回 materialize）。
- 静的箇所数（生成コードの出現回数）と動的実行回数（harness 実行時のカウンタ）は分離して記録する。静的箇所数だけで spill コストを推定しない。
