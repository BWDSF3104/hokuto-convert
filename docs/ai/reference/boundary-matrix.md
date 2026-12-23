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
