# save 内訳分解設計（約 2.7ms の正体特定・2026-12-22）

## 計測の正体（訂正・§6.114）

- `[ggpo:timing] save`（p50 ~2,710µs）は `onSaveGameState` の計測範囲＝**save + checksum**（`ggpo_session.cpp` L1163 コメント）。ObsChecksum 有効時は毎フレーム rdram 32MB の FNV ハッシュが支配的で、saveState 本体ではない。
- 本番 saveState の実測（`PS2X_SAVE_PROFILE`・`alloc_off` run）: **saveDelta 平均 223µs**（dirty 平均 113 + remainder 平均 110）／**saveFull 平均 3,327µs**。anchor 32 なら加重平均 ~320µs。depth 算定は SAVE=320µs を使う（`depth_recalc.py` 更新済み）。

## remainder セクション内訳（`[save-prof] remainder sections us/save`・alloc_off）

| セクション | µs/save | 備考 |
|---|---:|---|
| iopSubsystem | 49 | 最大。IOP エミュレータ全体の captureState |
| vuInterpreter | 23 | VU0/VU1 実行状態 |
| codeRegions | 14 | `PS2X_CODEREGION_DELTA` で dirty 時のみ |
| transient | 0 | |
| rpcSifAudio | 4 | |
| vuCodeData | 5 | |
| ioRegisters | 2 | scratchpad 2 |
| gsRegs / eeTimers / tlb / rngCpuHeap / iopRam / gsVram | 0 | iopRam・gsVram は clear 済み（dead buffer／GPU backend） |

## 削減候補（効果見積もり・harness 合格後に実装）

1. **iopSubsystem の delta 化**（最大候補・~49µs/save のうち owned bitmap 除外は delta エントリのみ実施済み・`PS2X_REMAINDER_DELTA`）。full/base エントリでの owned 2MB コピー削減と、IOP RAM ページダーティ差分化（`PS2X_IOP_RAM_PAGE_DIFF` は既定 ON 済み・要再確認）。見積もり: delta 平均 −20〜−40µs、full 平均 −200〜−300µs。
2. **saveFull の rdram コピー削減**: full base は 32MB `assign`（~3.3ms の大半）。page-diff base（`PS2X_PAGE_DIFF_BASE`・env OFF・§6.109 未証明）は half の base を dirty ページのみにし、full 平均を ~2.9ms 削減する見込み。load 側の効果とセットで再測する。
3. **vuInterpreter の dirty ゲート**: VU 実行状態が変化したフレームのみ capture（dirty フラグ方式・codeRegions と同型）。見積もり: −10〜−23µs/save。
4. **checksum の計測分離**: `[ggpo:timing] save` から checksum を別計器に分離し、性能報告で誤解釈しない恒久対策（実装は観測のみ・決定論影響なし）。

## 計測手順

`PS2X_SAVE_PROFILE=1`（`[save-prof]` 全体＋battle 区間）＋ `PS2X_REMAINDER_PROF=<N>`（先頭 N 回のセクション別 footprint＋変更バイト数）で、変更前後を同レシピ（mash・StateLoadAt 4400・target 8500）で比較する。判定は harness ゲート PASS ＋ saveDelta/saveFull 平均の改善。
