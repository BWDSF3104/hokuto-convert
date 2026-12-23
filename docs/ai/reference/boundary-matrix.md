# boundary matrix（境界検証の行列・2026-12-23・設計のみ）

生成器ローカライズの境界検証を、呼び出し元／先が対象か、ctx 読み取り／変更、
再入、例外・早期 return の軸で網羅する。

## 軸

- 呼び出し元／先が対象関数か（対象→対象／対象→非対象／非対象→対象）。
- ctx 読み取り／変更（読み取りのみ／変更あり）。
- 再入（entry `switch (ctx->pc)`・re-entry case）。
- 例外・早期 return（`SignalException`・早期 `return;`）。

## 行列

| 境界 | 分類 | 呼び出し元／先 | ctx 読み取り／変更 | 再入 | 例外・早期 return | 検証層 |
|---|---|---|---|---|---|---|
| `isStopRequested` | A | — | 読み取りのみ | — | — | 静的検査 |
| `eeCheckpointDue` | A／B | — | 読み取りのみ／戻り値で変更 | — | — | 静的検査・境界単体 |
| `pc_local` 比較 | A | — | — | — | — | 静的検査 |
| direct call（対象→対象） | B | 対象→対象 | 変更あり | — | — | 静的検査・境界単体・統合 |
| direct call（対象→非対象） | C | 対象→非対象 | 変更あり | — | — | 静的検査・境界単体・統合 |
| direct call（非対象→対象） | C | 非対象→対象 | 変更あり | — | — | 静的検査・境界単体・統合 |
| `runtime->*` 外部 call | C | 対象→外部 | 変更あり | — | — | 静的検査・境界単体・統合 |
| `dispatchGuestBranch` | C | 対象→dispatch | 変更あり | — | — | 静的検査・境界単体・統合 |
| entry `switch (ctx->pc)` | C | 再入 | 変更あり | 再入 | — | 静的検査・境界単体・統合 |
| `return;` | C | 対象→呼び出し元 | 変更あり | — | 早期 return | 静的検査・境界単体・統合 |
| `SignalException` | C | 対象→例外 | 変更あり | — | 例外 | 静的検査・境界単体・統合 |
| `handleSyscall` 等 | C | 対象→外部 | 変更あり | — | — | 静的検査・境界単体・統合 |
| save/load | C | 境界 | 変更あり | — | — | 統合（harness delta/full・2-seat verify） |

## 検証層

1. **静的検査**: 生成コードの目視＋差分検査（境界ごとの materialize 発行を確認）。
2. **境界単体**: 境界ごとに同期記録を取る。C 分類は境界ごとの同期記録、
   B 分類の例外パスは `SignalException` の書き込み全経路を確認する。
3. **統合**: harness delta/full の決定論ゲート＋2-seat verify の mismatch=0。

## 段 3 実装との差分（2026-12-23・nested `a1f9ceb`）

- direct call（対象→対象含む）は B 分類の設計どおりの条件付き spill ではなく、全量 spill（`0xFFFFFFFEu`）＋reload を発行する（liveness／2 パスは未実装のため）。`apply_gpr_shadow.py` 版も direct call 前 spill＋return 前 spill のみで、generator 版の `pc_local` materialize は含まれない。
- `dispatchGuestBranch`・relocation call・外部 register jump は `ctx->pc = pc_local`＋全量 spill を発行し、fall-through 後のみ `pc_local = ctx->pc`＋reload する。
- 静的検査は完了（対象関数テキスト検証 Stage 1/2/3 全 PASS・part_000 コンパイル PASS）。統合検証（harness delta/full・2-seat verify）は段 4 judge（`pilot_1018c0_judge_114`）完了後に実施予定。
