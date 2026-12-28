# 高速化の次の候補整理（2026-12-29）

**Date**: 2026-12-29
**根拠**: 計装入り Release LTCG exe での GGPO loopback 測定（VS2P・StateLoadAt 4200・target 14000・FrameDelay 8）。baseline / probe とも exit 0・loop end frames=14000 inBattle=1。

## 実測値（測定済み・推測ではない）

- step: p50 10,271µs（seat2 baseline）— 全コストの支配項。
- save: p50 2,621µs（seat2 baseline）。内訳: saveState p50 260µs・checksum p50 2,337µs。**save の大半は checksum**。
- saveState: p50 256-260µs。spu2.ram skip probe で最大 -52µs（seat1 p50 256→204µs）、avg では -21µs。100µs 基準未達。
- IOP restore: ramOnly 4-11µs（37-96 件）。`kind=subsystem` は発生せず。restore 本体は無視できる。
- load: avg 数 ms（n=3-13）。再シミュレーションと peer-wait が支配的で、restore 本体（数 µs）とは別物。

## 候補（実施しない・記録のみ）

### 候補 1: checksum の残コスト（既に深掘り済み・優先度低）

- 測る量: 周期 checksum の per-frame コスト（現状 p50 2,337µs）。
- 計装箇所: 既存の `[ggpo:timing] checksum` 行で測定可能。dirty-page 追跡は導入済み。
- 判定基準: 100µs 以上の改善。既存調査（perf-shortfall）で N=30・候補 #1 はいずれも 2 sample で基準未達（+0.064 / +0.080）。
- 戻し方: 周期 N の変更は env で復旧可能。既定化はしない。

### 候補 2: saveState の内訳（次に見るべき）

- 測る量: saveState p50 ~256µs の内訳（IOP / GS / VU / 汎用）。
- 計装箇所: `PS2X_IOP_RESTORE_PROF` 相当の save 側計装（サブシステム単位の us 記録）。
- 判定基準: 100µs 以上の改善。IOP restore が 4-11µs なら IOP save も小さいと推測（**推測**）。GS/VU が支配的かは未確認。
- 戻し方: 計装は既定 OFF・env で復旧可能。省略 probe は個別に env で切り戻す。

### 候補 3: load の純粋 restore 時間（peer-wait 除外）

- 測る量: load のうち peer-wait を除いた restore + 再シミュレーション時間。
- 計装箇所: load 処理の開始/終了と peer-wait 待機の分離計装。
- 判定基準: 100µs 以上の改善。現状の load avg は peer-wait 支配で restore 本体の評価に使えない（**実測**）。
- 戻し方: 計装は既定 OFF。既定化はしない。

### 候補 4: step の内訳（支配項・既存深掘り済み）

- 測る量: step p50 10,271µs の内訳（guest 実行 / GS / DMA）。
- 計装箇所: 既存の deep decomposition（run7/run8b）と dma_prof（gifNs）で測定可能。
- 判定基準: 100µs 以上の改善。GS/DMA 削減はクローズ済み（2026-12-18 記録）。不足分 ~0.35ms は perf-shortfall タスクで追尾中。
- 戻し方: 計装は既定 OFF。既定化はしない。

## 結論

- 測定済みで効果が小さいもの（IOP restore・spu2.ram skip）は次候補から外す。次は **候補 2（saveState 内訳）** と **候補 3（load の peer-wait 除外）** が優先。いずれも計装追加が必要で、既定化・性能主張更新は行わない。
