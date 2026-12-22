# save remainder 内訳の次点（`vuInterpreter` 以外・2026-12-23・既存実測のみ）

実測: `save-breakdown`（iop delta 既定 ON・env 未設定・§6.174）。remainder は 88/89µs/save。`iopSubsystem` 41/40µs は iop delta で既にゲート済み。

## 内訳と効果天井

| セクション | us/save（seat1/seat2） | 効果天井（depth 4 合計換算） | 着手条件 | 状態 |
|---|---:|---:|---|---|
| `vuInterpreter` | 22/23 | 最大 −115µs（実現見込みなし） | dirty 発生頻度の実測（バトル中常時 true の見込み） | 保留 |
| `rpcSifAudio` | 3/3 | 最大 −15µs | dirty ゲートの設計・実測（未着手） | 未着手 |
| `ioRegisters` | 1/1 | 最大 −5µs | dirty ゲートの設計・実測（未着手） | 未着手 |
| `scratchpad` | 1/1 | 最大 −5µs | dirty ゲートの設計・実測（未着手） | 未着手 |
| `vuCodeData` | 4/4 | 最大 −20µs | dirty ゲートの設計・実測（未着手） | 未着手 |
| `gsRegs`/`tlb`/`eeTimers`/`codeRegions`/`rngCpuHeap`/`transient`/`gsVram`/`iopRam` | 0/0 | 0 | 削減対象なし | 対象外 |

天井はセクションを完全にスキップできた場合の上限で、実現可能性は未検証。`scheduler`（7/8µs/save）は scheduler delta 対象（`scheduler-delta-verdict-branch.md`）。

## 結論

- `vuInterpreter` 以外の次点は合計でも 9µs/save（depth 4 合計 −45µs 上限）で、depth 4 残差 −1,043µs への寄与は無視できる。個別の dirty ゲートは実装コストに対して効果が小さく、優先順位は低い。
- 削減の主経路は save 側ではなく step（hot cluster・pc-shadow）と load（帰属分析）にある。save remainder の次点は、主経路の判定が終わった後の余力作業とする。
- 個別候補に着手する場合は `vuInterpreter` と同じ手順（dirty 頻度の実測 → ゲート設計 → harness 両モード → verify → save-breakdown で us/save の低下確認）を通す。効果が測定不能な場合は実装を進めない（合格基準 (d)）。
