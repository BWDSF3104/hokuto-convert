# load 削減 次候補設計（baseskip の次・2026-12-23・並行作業・未実装）

前提: `PS2X_LOAD_BASE_SKIP`（nested `330b308`・既定 OFF）は judge `load_baseskip_judge_114_r2` 検証中。
本書は baseskip の次を具体化する。実装着手は judge／harness 結果と別途判断を経る。

## 1. baseskip の寄与予測（harness ではほぼ 0 の見込み）

発火条件（`ps2_runtime.cpp` `loadState`）: `in.rdramSaveGeneration == g_ps2RdramWriteGeneration == m_lastFullLoadGeneration`。
すなわち base キャプチャ後・直近 full load 後に guest 書き込みが一切無い場合のみ発火する。
harness は load の直後に step が rdram を書き換えるため、通常の burst ループでは
同一 base の再ロードが書き込み無しで連続することはほぼ無い。delta モードでは
loadState（full）自体が稀（anchor 32 フレーム毎）である。
したがって harness delta/full とも基準と同等でも判定は「機構無害・寄与未実証」であり、
load p50 3,900µs の削減には寄与しない。baseskip は正しさの担保（no-op 除去）として保持する。

## 2. 残差の再帰属（コード実査・2026-12-23）

`restoreStateExceptRdram`（`ps2_runtime.cpp:7180`）の memcpy 対象は:

| 対象 | サイズ | 見積もり（32MB/2,819µs ≒ 11.3 GB/s 外挿） |
|---|---:|---:|
| gsVram | 4 MB | ~355 µs |
| iopRam | 2 MB | ~178 µs |
| scratchpad + VU code/data | ~16 KB | < 2 µs |
| レジスタ／TLB／RPC・SIF・audio・VU interpreter | — | 未計測（小さい見込み） |

合計 ~533 µs は `load-reduction-design.md` §1 の残り ~500 µs と整合する。
**load p50 3,900µs の内訳は rdram 2,819µs（72%）＋ gsVram/iopRam ~533µs（14%）＋ その他 ~550µs（推定）**。
「restoreStateExceptRdram は ~500µs・単独計測未実施」は、gsVram+iopRam の memcpy 支配と
裏付けられた（計測値は未取得のため推定のまま扱う）。

## 3. 次候補（優先順・推奨は (1) の診断から）

1. **load 分解 probe（推奨・診断のみ）**: `loadState`／`loadStateDelta` の memcpy・
   `restoreStateExceptRdram` の gsVram／iopRam memcpy・レジスタ系・delta ページコピーに
   env ゲート（既定 OFF・cached bool）の区間計測を追加し、load p50 を実測で分解する。
   実装は診断であり、既定 OFF で決定論に影響しない。judge 後 .114 で実証する。
   これが無いと §2 の見積もりは推定のまま残る。
2. **gsVram／iopRam の dirty ページ部分復元**: 書き込み chokepoint に dirty bitmap を
   記録し、load 時に dirty ページだけコピーする（`loadStateDelta` の rdram 版と同型・
   load 時の memcmp は使わない）。前提は GS VRAM 書き込み経路（DMA/GIF・host frontend）
   と IOP RAM 書き込み経路の監査で chokepoint が一箇所に集まること。集まらない場合は
   世代スタンプ型の no-op スキップ（baseskip と同型）に縮小する。
3. `PS2X_LOAD_DELTA_PAGES`（`load-reduction-design.md` §2）は loadState（full）へ
   適用する形では load 時の差分判定が要り、§6.179 の memcmp ≥ memcpy で不採用。
   delta エントリは `loadStateDelta` が既に dirty ページ部分復元を持つため、
   残作業は無い（設計書 §2 の「delta エントリだけが対象」は現行実装と重複）。
4. rdram memcpy 自体の高速化（AVX-512 等）は見送り: 11.3 GB/s は libc memcpy の
   正常域で、改善上限が小さい。

## 4. depth 2 残差 -361µs に対する寄与見積もり（更新）

model (b): depth 2 合計 17,031µs・残差 -361µs（load 3,900・step 4,183・save 194）。
load 削減 361µs は load p50 の 9.3% で、gsVram+iopRam 部分復元で dirty 率が
現行 probe の rdram 相違率（mean 0.05%・differ ページ median 3）並みなら
533µs のほぼ全額（-500µs 超）が削れ、depth 2 を単独で解消する見込み。
ただし gsVram は描画で毎フレーム書き換わる可能性が高く、dirty 率が rdram と
同等とは限らない。**寄与は dirty 率の実測（probe (1) の副産物として bitmap 件数を
記録する）が出るまで未確定**。depth 4 model (b) -1,823µs には load 削減単独では
届かず、step 削減との組み合わせ前提は不変。

## 5. 判断点

- probe (1) の実装は診断範囲で自律実施可。dirty 部分復元 (2) は新規実装であり、
  chokepoint 監査の結果と judge／harness 判定を経て着手判断する。
- 既定化は都度ユーザー判断。
