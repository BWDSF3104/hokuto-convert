# GPR liveness 単体検証テストケース一覧（2026-12-23・形式化のみ・未実装）

生成器側 liveness（`gpr-liveness-design.md` の後方伝播規則）の単体検証用ケース。生成器実装時にこの期待値で照合する。検証対象は「live_in／live_out の集合」と「direct call 前の spill マスク」「return／外部 `runtime->*` 前の全量 spill マスク」である。

## 記法

- ブロックは `B0, B1, ...`。文は `uN`（GPR `N` を読む）・`dN`（書く）・`uN+dN`（読んで書く）・`call`（直接 call）・`ext`（`runtime->*` 外部呼び出し）・`ret`（return）・`goto Bx`。
- `live_in(B)`／`live_out(B)` は r0 除外の集合。spill マスクは 31 ビット（`0xFFFFFFFE` は全量）。
- 部分幅: `d32N`（`SET_GPR_U32/S32` 相当・低位 32 ビットのみ書く）・`d64N`（`SET_GPR_U64/S64` 相当・低位 64 ビット）・`dvecN`（`SET_GPR_VEC` 相当・全 128 ビット）。読み取りも `u32`／`u64`／`uvec` と区別する。`Ps2SetGprLow64`（`ps2_runtime_macros.h:1121`）が上位ビットを保持するため、部分幅の def は低位ビットの live だけを殺す。

## ケース

| ID | 観点 | IR | 期待 live_in | 期待 live_out | 期待マスク／備考 |
|---|---|---|---|---|---|
| L01 | 直線 use/def | B0: `u4`, `d5`, `ret` | {4} | ∅ | return: 全量 `0xFFFFFFFE` |
| L02 | 合流点 | B0: `goto B1`（分岐）→ B1: `u4`, `ret`；B2: `u5`, `ret`。B0 の後継は B1・B2 | B0 {4,5} | B0 {4,5}；B1 {4}；B2 {5} | 合流後の live は各後継の和集合 |
| L03 | 分岐別 live-out | B0: `u4` → B1（`u6`）／B2（`d6` のみ）。B1・B2 終端 | B0 {4,6} | B0 {6}（B1 経由） | B2 で `d6` が殺すため B0 の live_out は {6} のみ。分岐で殺される reg は live-out に含めない |
| L04 | ループ後方辺 | B0: `d4` → B1: `u4+d4` → B2（終了）／B1（後方辺） | B1 {4} | B1 {4} | 固定点で安定（1 回の後方走査では B1 live_in に 4 が入らない） |
| L05 | ループ内定義の持ち越し | B0: `d4` → B1: `u4` → B2: `d4`, `goto B1` | B1 {4}；B2 {4} | B1 {4} | B2 の `d4` の前でも 4 は live（B1 が読む） |
| L06 | read-modify-write | B0: `u4+d4`, `ret` | {4} | ∅ | 同文内で use が先、def が後（順序が live を決める） |
| L07 | 連続上書き | B0: `d4`, `d4`, `u4`, `ret` | ∅ | ∅ | 2 回目の def が前の def を殺す。live は 3 文目以降のみ |
| L08 | call 前後 | B0: `u4`, `call`, `u5`, `ret` | {4,5} | ∅ | call 前 spill マスク = {4}（live-out）。call 後は全量 reload（callee が任意の reg を書き換え得る） |
| L09 | live-out 空の call | B0: `d4`, `call`, `ret` | ∅ | ∅ | call 前 spill マスク = ∅（0）でも call 後 reload は全量 |
| L10a | 部分幅 alias（上位ビット保持） | B0: `d64 4`, `d32 4`, `u64 4`, `ret` | {4} | ∅ | `d32` は低位のみ殺すため 4 は `d32` を跨いで live |
| L10b | 部分幅 alias（低位のみ使用） | B0: `d64 4`, `d32 4`, `u32 4`, `ret` | ∅ | ∅ | `u32` は低位のみ読むため 4 は `d32` 前に死んでいる |
| L10c | 全幅 def | B0: `d64 4`, `dvec 4`, `u64 4`, `ret` | ∅ | ∅ | `dvec` は全幅を殺す |
| L11 | レジスタ 0 | B0: `u0`, `d0`, `call`, `ret` | ∅ | ∅ | r0 は常に 0・書込み無視。live／マスクに絶対に入らない |
| L12 | 到達不能ブロック | B0: `d4`, `ret`；B1（到達不能）: `u5`, `ret` | B0 ∅ | ∅ | 関数 live_in は {5} を含まない |
| L13 | 外部 `runtime->*` | B0: `u4`, `ext`（`handleSyscall` 相当）, `ret` | {4} | ∅ | `ext` 前は live-out でなく**全量** `0xFFFFFFFE`（handler は `ctx->r[]` を読む）。call 後全量 reload |
| L14 | 解析不能ブロック | B0: `opaque`（動的 `READ*/WRITE*`・use/def 不透明）, `ret` | 全 reg（1〜31） | ∅ | 安全側フォールバック: live-in を全 reg とみなす |
| L15 | entry switch | entry: case A → B1（`u4`）／case B → B2（`u5`） | entry {4,5} | entry {4,5} | 関数 live_in は全 case 標的の和集合 |
| L16 | return は常に全量 | B0: `d4`, `ret` | ∅ | ∅ | live-out が空でも return 前は `0xFFFFFFFE`（設計規則） |
| L17 | goto は fallthrough を殺す | B0: `u4`, `goto B2`；B1: `u5`, `ret`；B2: `ret` | B0 {4} | ∅ | B0 の live_out は B1 を含まない（{5} は入らない） |
| L18 | delay slot の def | B0: 分岐文 `u4`、delay slot `d5` → B1: `u5` | B0 {4,5} | B0 {5} | delay slot は分岐文と同ブロック・文順序で処理（`d5` は `u5` の前に live） |
| L19 | 二重ループ（2 回の固定点） | 外ループ B1 ⇄ 内ループ B2 ⇄ B3 | B1 {4}；B2 {4,6}；B3 {6} | — | 1 回の走査では B1 に 6 が伝播しない（固定点まで繰り返す） |
| L20 | 長距離 live | B0: `d4` → B1: `call` → B2: `call` → B3: `u4`, `ret` | B0 ∅；B1 {4}；B2 {4} | B1 {4}；B2 {4} | 中間の全 call で spill マスクに 4 が含まれる |

## 検証方法

1. 上記 20 ケースを生成器の liveness 関数に入力し、`live_in`／`live_out`／spill マスクを期待値と一致させる。
2. 既存 stage 2 関数 5 件（`sub_0021D6F0`／`sub_0028DAA0`／`sub_0023C8A0`／`sub_00239440`／`sub_001F7AD0`）について、生成器側の live-out マスクを `audit_shadow_spill.py` の発行結果と差分比較する（`gpr-liveness-design.md` §単体検証 1）。
3. 候補 2 件の最大同時 live（`pilot-gpr-liveness-estimate.md`: 8／9）が `gpr_liveness_estimate.py` の出力と一致することを確認する。
4. 決定論ゲート: 対象関数を 1 件ずつ追加し harness delta/full → 2-seat verify（mismatch=0）を通す。

## 注意

- L10a／L10b の部分幅区別は現行の保守的実装（`gpr_liveness_estimate.py` は `SET_GPR_*` を全幅 def とみなす）より精密な仕様である。生成器実装が保守的モデルを採る場合は L10a は過剰 spill（性能低下のみ・安全側）となり、L10b の期待値はそのまま満たされる。部分幅を精密に扱う場合は両ケースとも満たすこと。
- L13・L14 は現行後段変換 `apply_gpr_shadow.py` の既存ギャップ（direct call のみ spill）に対する生成器側の修正要件である。候補 2 件の閉包には `ext` が無いため、候補 pilot では発動しないが、対象拡大時は必須。
