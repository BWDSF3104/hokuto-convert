# load 実測（PS2X_LOAD_DELTA_PAGES=1）の判定（2026-12-28）

**Date**: 2026-12-28
**Job**: `load_delta_pages_measure`（.114・08:39:43 完了・state=done・buildExit/runExit=0・両 seat loop end OK）。summary.txt 742 bytes（08:39:42）。

## 実測値

| seat | save p50 | load n / p50 / p95 / p99 | step p50 | baseDiffSave n | dirty_pages avg | baseDiffLoad n | fallback |
|---|---|---|---|---|---|---|---|
| 1 | 2425µs | 265 / 5438 / 8465 / 11556µs | 7642µs | 293 | 616 | 132 | 0 |
| 2 | 2420µs | 156 / 5599 / 8548 / 18328µs | 7656µs | 291 | 625 | 83 | 0 |

## 基準との比較（条件差を分離）

- 基準「load p50 ~3,900µs・memcpy mean ~2,795µs」は probe 前の full-load 実測由来（probe の memcmp mean 3,806µs / memcpy mean 2,795µs・differ mean 368.8 ページ）。今回の load p50 5,438／5,599µs は基準より約 40% 高い。
- 条件は揃っていない:
  - BASE_INTERVAL: 今回 60（probe/verify は既定 10 系）。60 フレーム分書き込みを蓄積するため dirty_pages avg 616／625（verify 381・probe differ mean 368.8 より大きい）となり、baseDiff payload が大きく partial apply コストが上がる。
  - load の内訳: baseDiffLoad は load 件数の約半分（132/265=49.8%・83/156=53.2%）。残り半分は full anchor load（全量 memcpy＋remainder）で p50 を押し上げる。BASE_INTERVAL=60 の交互 full/baseDiff 構造そのもの。
  - load n は 265／156（合計 421）と少ない。p95/p99 は高い（seat2 p99 18,328µs）。
  - 入力: 今回 alt_p1/alt_p2・FrameDelay 0。probe は target 24000・StateLoadAt 4400 で共通だが入力・interval が異なる。
- したがって measure 単独では load 削減の証拠にならない。判定には同 interval（60）での ON/OFF A/B が要る。

## 判定

- 正のシグナル: fallback 0（malformed payload 無し）、baseDiffLoad 215 件で経路が実際に通っている。
- 既定化しない（measure 単独では不十分）。depth 4／8 厳密 bracket 充足と合わせて判断する。full モード frame32 不具合（KI-20261228）も既定化の前提で未解決。
- 次: r9-delay8 投入 → frame32 診断（`rb-harness-deltapages-full-diag-114`）→ 必要なら BASE_INTERVAL=60 の ON/OFF A/B。
