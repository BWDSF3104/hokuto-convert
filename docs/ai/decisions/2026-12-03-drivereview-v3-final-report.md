# DriveReview v3 最終報告書: FPS Step2 不統合と RAM 分岐調査（2026-12-03）

**Status**: 正式クローズ（FPS 側 DriveReview v3）
**Date**: 2026-12-03
**正典**: `docs/ai/decisions/2026-12-03-fps-v3-step2-not-integrated.md`、`docs/ai/decisions/2026-12-03-gpu-gs-feasibility-and-backend-switch.md`、`docs/ai/decisions/2026-12-03-its24-approved-gpu-input-drivereview-close.md`

## 1. 結論

- DriveReview v3 の本命候補だった GS Step2 bounds batching は、main dispatch tree へ統合しない。
- 理由の中心は、CPU GS の帳簿最適化 Step2 が deterministic control で FPS 改善を出していないこと。
- RAM flavor 分岐調査は、その分岐自体がゲーム進行 blocker ではないことを確認して終了する。
- 以後の FPS 向上探索は CPU GS 微調整ではなく GPU GS プロトタイプ調査へ移す。これは DriveReview v3 の延長ではなく、その24 で承認された別系統として扱う。

## 2. Step2 不統合の根拠

- Step2 を含む LTO OFF deterministic control `fps_v3_minimal_ltoff_1` は `demo:9000-13700 host_avg=11.3` で、`fps_full_rebase_gate_2` と同水準。
- 速い LTO ON / PDB family run は `host_avg` が上がるが、main / gate2 / LTO OFF deterministic 側と `vblank3800` の `ram` / `parts_ram` で分岐する。
- main integration admission gate は「ビルド構成差が混ざらない deterministic control で host_avg が改善し、state compare first diff がゼロまたは説明可能」を要求する。Step2 はこれを満たさない。
- `alone` 率などの代理指標改善だけでは FPS 効果ありとしない。その22で定めた固定 control / 本指標（host_avg）方針では、Step2 改善は確認できない。

## 3. RAM 分岐調査の最終判定

- 採取点 `fps_rambranch_diag_lton_3` / `fps_rambranch_diag_ltoff_3` の target vblank13700 では、`gp_watch.txt`, `gs_registers.txt`, `scheduler.txt`, allocator list, target `pc/ra/dma/gif` が一致した。
- 分岐 byte は 64KB chunk で `0x009d0000` と `0x01e50000`、256B chunk で `0x009d2604`, `0x009d4604`, `0x01e58710` に限定。
- owner mapping:
  - `0x9d2600` / `0x9d4600`: heap object `0x009d2400` 内の `{x,y,z,command-ish word}` 列。static descriptor `0x00308970` が参照。GS / draw primitive packet または vertex buffer 候補。
  - `0x1e58710`: record pool `0x01e51440` の record idx `124` field `+0x80`。record manager slot `0x2fc4c0` から辿れる manager object `0x01e51040` 配下。値は child object 系の `±15.524` / `±3.871` 前後 float pair の LSB 差。
- frame PNG compare: byte diff `8949/1310720` (`0.683%`)。差は輪郭縁の色差中心。allocator / scheduler / request state の進行分岐ではない。
- 最終判定: この採取点ではゲーム進行状態の分岐は確認できない。RAM 分岐は draw / scene float の丸め差または表示 packet 差として扱う。main dispatch 継続の blocker ではない。

## 4. DriveReview v3 の検証方法への反省

- 比較に LTO ON / LTO OFF / logs-on / GS_STATS 有無などビルド構成差が混ざると、FPS 改善と RAM 分岐を切り分けられない。
- 固定 control が必要: LTO OFF deterministic control、gate2 同一ビルド構成、perf 窓 `demo:9000-13700`、同一 candidate chain / dispatch table / build tree。
- 代理指標ではなく host_avg / frame time を主指標にする。
- 閾値を測定前に置き、複数 run のばらつき幅を報告に含める。

## 5. FPS 側 v3 のクローズ

- Step2 bounds batching は main へ統合しない。
- Step2 小変更 A/B の追加 remote 投入は、FPS v3 自体の目的としては行わない。
- RAM flavor 分岐調査はクローズ済み。以後、RAM 分岐そのものは main jump-in blocker として扱わない。
- FPS 向上のための次系統は GPU GS プロトタイプ調査。判定は事前登録済み閾値:
  - 同一 control の gate2 `host_avg=11.3` に対して `+25%` 以上で FPS 系統候補として採用評価。
  - `+10%〜+25%` なら visual / state / readback gate の成否で次判断。
  - `+10%` 未満なら net cycle 効果は確認できないと報告。
- GPU GS プロトタイプでは診断なし control との比較を含め、GS_STATS 診断負荷を最終判定から分離する。

## 6. 完了時 Memory Bank 操作

- FPS 側 v3 はこの報告で正式に閉じる。
- `docs/ai/backlog.md` の FPS v3 項目は、GPU GS プロトタイプ調査へ引き継ぐ形で整理する。
- RAM 分岐調査 task は既にクローズ済み。`docs/ai/known-issues/KI-20261203-22-fps-pure-speed-off-log-ram-divergence.md` は owner mapping 完了を反映済みだが、exact update code 完全特定が未残存のため archive 保留。
