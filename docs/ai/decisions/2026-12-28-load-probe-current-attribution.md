# load probe 現行結果と帰属分析（2026-12-28）

**Date**: 2026-12-28
**Job**: `load_base_diff_probe_current`（checkpoint 済み exe `703AD9AB…`・target 24000・06:52:49 終了 exit 0）。summary.txt 1,246,748 bytes（2026/12/28 06:52:49）。

## 集計結果（`aggregate_load_probe.py`）

| seat | n | fraction mean | median | p95 | max | memcmp mean | memcpy mean | memcmp>=memcpy |
|---|---|---|---|---|---|---|---|---|
| 1 | 6,869 | 0.0469 | 0.0416 | 0.0808 | 0.1742 | 3,784.5µs | 2,796.9µs | 6,471/6,869 |
| 2 | 6,675 | 0.0431 | 0.0284 | 0.0804 | 0.4272 | 3,828.0µs | 2,793.8µs | 6,336/6,675 |
| pooled | 13,544 | 0.0450 | 0.0294 | 0.0807 | 0.4272 | 3,806.0µs | 2,795.4µs | 12,807/13,544（94.6%） |

全件 fraction < 50%（>=0.5 は 0 件）。differ_pages mean 368.8（8192 ページ中）。

## 分岐判定

- 相違率 < 50% → 部分上書きの設計資格あり（`load-probe-result-branches.md`）。
- memcmp_us >= memcpy_us が 94.6% → **load 側全ページ走査型**の部分上書きは不採用。ただし本分岐の共通条件は走査型に限る。save 側 dirty リスト＋sanity check＋全量フォールバック型は走査を load 側で行わないため対象外（同分岐記録 §24・実装計画 §2）。

## 帰属分析（differ ⊆ dirty リスト）

- probe の differ は full load 時点の live rdram と保存済み base image のページ差分。base bitmap は最後の rebase（full load／baseDiff 適用）以降の全書き込みを記録する。base capture は rebase 以降にあり、differ は base capture 以降の書き込みの部分集合であるため、書き込み経路が dirty 記録を漏らさなければ differ ⊆ dirty 集合となる（過剰マークは安全側）。
- 書き込み経路網羅性は `load-write-path-audit.md` で確定（guest store／DMA／メモリコピー／host ハンドラ／ゼロ初期化・生成コード側 VU／MMIO 再確認済み）。
- 結論: 帰属は成立。dirty リスト型の部分上書きに進む資格がある。probe 単独では bitmap 側のページ集合を直接比較しないため、最終保証は harness 決定論＋fallback 頻度で取る。

## 実装現状の訂正

- `PS2X_LOAD_DELTA_PAGES` は未実装ではない。scratch `vendor_unified`（nested head `ea776c29`）に実装済み: save 側 baseDiff union（`ps2_runtime.cpp:7000`）、`loadStateBaseDiff` の部分上書き＋malformed 時 fallback 計数（`:7905-7944`）、`[rdram-dirty-pages]` 計数（`ggpo_session.cpp:2088`）。checkpoint exe もこのコードでビルド済み。full `loadState` の全量 memcpy は anchor 経路として不変。
- 残る作業は検証のみ: harness delta/full → `load-delta-pages-verify-114` → load 実測。`load_delta_pages_verify_114.ps1` の生成物 hash pin は現行 manifest（`2ec1896f…`）に更新済み。full harness profile `rb-harness-deltapages-full-114` を追加した。
- harness delta 実測（2026-12-28 07:36:47・`rb_harness_deltapages_delta`）: PASS（`pass=true`・`first_mismatch_frame=-1`・`load_failed=false`・depths 1/2/4/8 count 10/9/9/9・load_p50_us 6170-6627）。
- harness full 実測（2026-12-28 07:39:30・`rb_harness_deltapages_full`）: FAIL（`pass=false`・`first_mismatch_frame=32`・`load_failed=false`）。frame 32 は最初の base 間隔境界。baseline full（`rb-harness-full-114`・2026-12-28 07:42:22）は PASS（`first_mismatch_frame=-1`）のため、BaseDiff 系の組み合わせ起因と確定。BaseDiff 単独（`rb_harness_deltapages_full_nofinal`・07:46:36）でも frame 32 で FAIL → full モードの BaseDiff 本体不具合（`KI-20261228-deltapages-full-mode-mismatch-frame32`）。
- `load-delta-pages-verify-114`（2026-12-28 07:50:21）: exit 0・両 seat loop end。`[rdram-dirty-pages]` baseDiffSave n=47・dirty_pages avg=381（probe differ mean 368.8 と整合）・fallback n=0。ただし baseDiffLoad は seat2 のみ 1 件と薄い（seat1 load n=0）。決定論の直接比較は harness delta（PASS）で担保。
