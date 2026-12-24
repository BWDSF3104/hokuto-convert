# rdram dirty ページ部分復元 設計具体化（2026-12-24・未実装）

> **現状注記（2026-12-24 外部レビュー対応）**: 本書は実装前の設計時点の
> 記録。下記の通り実装済み: nested `6d76415`（`PS2X_LOAD_DELTA_PAGES`・
> 既定 OFF・judge 投入済み）。条件 1 の書き込み網羅監査は
> `rdram-dirty-audit-report.md` §1 で完了、条件 2 のフォールバックは
> 計数付きで実装、anchor 寿命の実測診断（`PS2X_RDRAM_ANCHOR_DIAG`）で
> stale load 96% を確認し load 後の base bitmap 再基準化で対処。
> 検証手順 1 の precheck は廃止され judge 直行。行番号
> （`ps2_runtime.cpp:7535` 等）は実装後の編集でずれがある
> （現行: `saveState` ~6989・`loadStateBaseDiff` ~7905）。

depth 2 解消（load ≤ 3,539µs）を単独で埋められる唯一の項目（`depth-budget-table.md`）。
dirty 率の実測までは寄与を主張しない。

## 書き込み経路の観測可能性（コード実査）

- `ps2MarkRdramDirty` の呼び出し点は集中している:
  - guest store: `PS2Memory` の write 系（`ps2_memory.cpp:1117/1163/1229/1286/1352`・
    8/16/32/64bit＋128bit）。
  - DMA コピー: `ps2_memory.cpp:1906`（scratchpad↔rdram・chunk 単位）。
  - IPU 出力: `ps2_memory.cpp:2228`。
  - IOP host 書き込み: `ps2_iop_host.cpp:172/195`。
  - runtime ハンドラ: `ps2_runtime.cpp:3788/3936/4449/4478/4500` 等。
- 直接書き込みの実査: `m_rdram[...]` への書き込みは上記 write 系と
  `ps2_memory.cpp:1903`／`2225` の memcpy のみで、いずれも直後に
  `ps2MarkRdramDirty` が呼ばれる。`getRDRAM()` 経由の書き込みは save/load の
  コピー（復元側）と診断読み取りのみ。
- したがって rdram については gsVram／iopRam と違い **書き込み記録の chokepoint が
  実在する**。ただし「全経路網羅」の監査は未完了（VU／GIF パケット経路の
  書き込みがすべて `PS2Memory` write 系を通ることの網羅確認が残る）。

## anchor 差分の成立条件

- `saveStateDelta`（`ps2_runtime.cpp:7535`）は `g_ps2RdramDirtyBitmap` から
  dirty ページを収集し bitmap を消費する。差分基準は **anchor（直前の full save）
  からの変更ページ集合**であり、`loadStateDelta` は「現行 rdram == delta の base」
  という呼び出し契約の下で dirty ページだけを上書きする（既存実装・動作中）。
- full/base ロード（`loadState`）に適用するには、base 取得以降の dirty ページ集合
  （base-union bitmap `g_ps2RdramDirtyBitmapBase`・`PS2X_PAGE_DIFF_BASE` が使う
  機構）が要る。`saveState(baseDiff=true)`（`ps2_runtime.cpp:6842`）はその集合を
  `rdramDirtyPages`／`rdramDirtyData` として保持し、`loadStateBaseDiff` が適用する。

## 前例と失敗要因（再試行の前提）

- `PS2X_PAGE_DIFF_BASE` はこの設計の先行実装であり、§6.155（2026-12-22）の再測で
  **既定 OFF を維持**された: ON で load p50 約 +700µs 悪化、決定論は seat mismatch
  18,236/18,502（frame 266 から持続的乖離）で FAIL。原因分類は「dirty ページ判定
  取りこぼし疑い」。
- したがって再試行は「同じ方式の再投入」ではなく、取りこぼしの監査と
  フォールバック設計が先行条件になる。

## 失敗要因との対応表（§6.155 再確認・2026-12-24）

| §6.155 の失敗要因 | 新設計での回避 | 回避できていないか |
|---|---|---|
| load p50 約 +700µs 悪化（部分復元が全量より遅い） | dirty 率 30% 未満の事前固定閾値（条件 4）＋ `delta pages avg` の実測で利得を先に確認 | dirty 率が閾値を満たしてもページ単位コピー＋ループのオーバーヘッドで悪化する可能性は残る。検証手順 2 の ON vs OFF load p50 比較で判定 |
| 決定論崩壊（seat mismatch 18,236/18,502・frame 266 から持続的乖離） | 書き込み網羅監査（条件 1）で取りこぼしを実装前に排除。フォールバック（条件 2）で anchor 寿命切れ時に全量復元 | 監査が未完了のため回避は未確定。**条件 1 が未完了の間は実装禁止**（本書の結論どおり） |
| 原因分類「dirty ページ判定取りこぼし疑い」 | 監査の対象を VU／GIF／DMA 全経路に明記し、漏れがあれば方式自体を不採用とする | 同上 |
| 既定 OFF 維持（判定表 6 項目中 3 項目 FAIL） | 新 env `PS2X_LOAD_DELTA_PAGES` で既存 `PS2X_PAGE_DIFF_BASE` と分離し、既定 OFF のまま検証 | 既定化は別途ユーザー判断（条件 3・検証手順 4） |

## 実装条件（全て満たすまで実装しない）

1. **書き込み網羅監査の完了**: VU／GIF／DMA 全経路が `ps2MarkRdramDirty` を通ることの
   列挙監査（上記実査の網羅化）。漏れがあれば dirty リスト方式は不採用。
2. **フォールバック**: anchor が無い／dirty ページ集合が空でないのに bitmap の
   寿命が切れている場合は全量 memcpy へフォールバックし、発火頻度を計測する。
3. **env ゲート**: 既存 `PS2X_PAGE_DIFF_BASE` を再利用しない（既定 OFF のまま）。
   新 env `PS2X_LOAD_DELTA_PAGES`（既定 OFF・cached bool）で分離する。
4. **dirty 率の実測閾値**: base 間 dirty ページ率が **30% 未満**でない限り実装しない
   （30% 以上なら部分復元の利得が memcpy 削減を上回らない見込み）。
   閾値は事前固定。

## 検証手順（実装した場合の固定順）

1. dev precheck（compile-only）→ judge（manifest 照合）→ harness delta/full
   （必須ゲート: `pass=true`・`first_mismatch_frame=-1`・`load_failed=false`）。
2. `pagediff-remeasure-off-114`／`-on-114` と同レシピで load p50・base avg を
   ON vs OFF 比較し、seat mismatch=0 を必須とする。
3. `load-decomp-verify-114`（ON）で `rdramMemcpy avg_us` と `delta pages avg` を
   記録し、depth 2 閾値（load ≤ 3,539µs）に対する寄与を実測で判定する。
4. 決定論不一致は即時 OFF 復帰。既定化は別途ユーザー判断。

## 現行結論

rdram には chokepoint が実在し、delta 経路では部分復元が動作中であるため
適用可能性は gsVram／iopRam より高いが、前例（§6.155）の取りこぼし未解明のため
**再試行は監査（条件 1）完了が前提**。実装はしない。
