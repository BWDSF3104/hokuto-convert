# RDRAM COW スナップショット設計（調査記録）

正典: task 2026-12-19 §6.79-5・§6.85/§6.87/§6.90。実装未着手。着手条件は load dirty プローブの dirty fraction 中央値 < 0.35（§6.99 次工程）。本書は調査記録であり、既定化・mainline 統合の判断を含まない。

## 現行の全文コピー箇所（コード実査・2026-12-22）

- `PS2Runtime::loadState`（`ps2_runtime.cpp`）: 32MB 全量 `memcpy` で `PS2Memory::m_rdram` へ復元（load avg ~2.9ms の支配因）。
- `PS2Runtime::saveState`（`ps2_runtime.cpp:6834`）: `out.rdram.assign(m_memory.getRDRAM(), ...)` で 32MB をベクタ化。
- delta 経路（`saveStateDelta`/`loadStateDelta`）は既に dirty ページ単位。COW は base の全文コピーだけを置換する。

## ポインタキャッシュ監査（2026-12-22・実査）

| キャッシュ | 場所 | COW 対応 |
|---|---|---|
| `PS2Memory::m_rdram`（所有権あり・`new uint8_t[ramSize]`） | `ps2_memory.cpp:432`・破棄は `delete[]` | `setRdram(uint8_t*)` 新設: 所有権移譲のみ（旧バッファは呼び出し側が保持・解放しない） |
| `EeScheduler::m_rdram` | `EeScheduler.cpp:549`（`reset` 内）・全利用はこのメンバ経由 | `setRdram(uint8_t*)` 新設: 単純代入のみ。先例: `bindMainContextForSyscall`（`EeScheduler.cpp:3251`）が既に bare 代入で差し替えしている |
| `ps2RdramWriteTrace` の `g_rdramBase` | `ps2_rdram_write_trace.cpp:75,320` | 差し替え後に `ps2RdramWriteTraceStart(newBase, size)` を再呼出（診断ビルドのみ・既定 OFF 経路） |
| スタブ helper の `m_rdram` | `Stubs/Helpers/Support.h:908,941` | コンストラクタ引数で受け取る使い捨てオブジェクト（キャッシュなし・安全） |
| 生成関数 | `function(rdram, ctx, runtime)` | 毎回 `EeScheduler::m_rdram` から引数渡し（`EeScheduler.cpp:1663`）・安全 |

`EeScheduler::reset` はスケジューラ全体の再初期化（キュー・スレッド・セマフォ・`m_eeCycle=0`）であり、バッファ差し替え専用には使えない（§6.90 確定）。

## 設計（案）

1. save（base）: 現在バッファをスナップショットとして保持し、dirty ページだけを新バッファへ複製した「次世代」バッファを用意する（COW: 旧バッファを共有し、書き込み時にページ単位で分離）。
2. load（base）: `setRdram(snapshot)` でポインタを戻すだけ（32MB メモリコピー不要）。delta 適用は既存の dirty ページ経路をそのまま使う。
3. メモリ上限: 保持世代は 1 世代まで（anchor 間隔で回収）。世代数 > 1 への拡張は dirty fraction 実測後に判断。

## 効果の前提

load の節約上限は `(1 - 2*fraction) * 2.9ms`（§6.63 式）。fraction 中央値が 0.35 以上なら期待利得は薄く、COW は後回し（delta 経路の改善に集中）する。

## 検証

(i) `setRdram` 差し替え前後の全ポインタキャッシュ監査（本書の表を機械照合）、(ii) 決定論ゲート（judge・同レシピ基準 mismatch=0）、(iii) load 時間の p50/p95 改善実測（M0 基準と比較）。
