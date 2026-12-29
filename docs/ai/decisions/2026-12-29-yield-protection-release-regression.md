# yield 保護の Release 回帰確認（2026-12-29）

**Date**: 2026-12-29

## 検証

- Release LTCG exe（fast-write 計装版・nested `70e46eb`・yield 保護 `944d1c7` 含む・57,872,384 bytes）。
- VS2P 標準形（GGPO loopback・StateLoadAt 4200・`asset_vs2p_charselect_p2.bin`・target 14000・FrameDelay 8・13 capture）: 両 seat exit 0。f8300 は KENSHIRO vs RAOH・Counter Hit で r15 参照と一致。capture サイズは dev 検証とバイト一致（決定論）。
- rb-harness（Release exe・delta）: `pass=true`・`first_mismatch_frame=-1`・`load_failed=false`。gif_bytes vsyncs=1024 で 769,535,216（dev 検証と一致）。

## 判定

- Release 側に回帰なし。checkpoint 自体の意味は変えていない（時間スライス yield の遅延のみ）。
