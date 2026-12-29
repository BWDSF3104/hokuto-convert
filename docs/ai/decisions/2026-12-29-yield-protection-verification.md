# yield 保護の検証結果（2026-12-29）

**Date**: 2026-12-29

## 検証

- dev ビルド（nested `944d1c7`・SHA256 `6841E21F50739F9782EEA47746748D929D2BACBE7949D5955B233E500646D205`・56,961,024 bytes）。
- dense capture（local play・500-5000・step 250）: 17/19 描画（f500/f750 は早期フレームのみ）。f1000 は爆発シーン、f5000 はタイトル画面で Release 参照と一致。旧 dev は 4/21 描画だった。
- VS2P 標準形（GGPO loopback・StateLoadAt 4200・`asset_vs2p_charselect_p2.bin`・target 14000・FrameDelay 8・13 capture）: 全 capture 非黒（191KB-473KB）。f8300 は KENSHIRO vs RAOH・Counter Hit で r15 参照と一致。contact sheet でメニュー・バトル中・最終フレームを確認。
- evidence: `evidence/dev_yield_protect_vs2p_20261229/`（README.txt・seat2 capture 13 枚・contact_sheet.png）。
- rb-harness（dev exe・delta）: `pass=true`・`first_mismatch_frame=-1`・`load_failed=false`。gif_bytes vsyncs=1024 で 769,535,216（旧 dev 黒化時の 168,784 から回復）。
- checkpoint 自体の意味は変えていない（時間スライス yield の遅延のみ・deadline/pending/stop は不変）。

## 判定

- dev 黒化は yield 保護で修正された。既定化・性能主張更新は行わない。mainline 統合は行わない（scratch nested repo のみ）。
