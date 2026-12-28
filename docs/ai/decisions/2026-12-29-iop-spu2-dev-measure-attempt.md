# IOP restore / spu2.ram 測定試行（dev exe・2026-12-29）

**Date**: 2026-12-29

## 試行

- incremental dev ビルド（`scratch/build/PS2Recomp_unified_dev_noltcg_ninja`、56,584,704 bytes、4:00:05 JST・1分5秒）で計装入り exe を作成。`PS2X_IOP_RESTORE_PROF` 付き GGPO loopback（VS2P・StateLoadAt 4200・target 14000・FrameDelay 8）を実行した。

## 結果

- 計装出力は動作する: `[iop-restore-prof] frame=97.. kind=ramOnly us=4-7`（39 件）。ramOnly の IOP restore は数 µs で無視できる。
- ただし dev exe は対戦入りで `missing-target` spin（0xab300c）に陥り、対戦フェーズの restore/save 計測ができない（既知の dev 黒化・最適化レベルの要因）。
- したがって IOP restore / spu2.ram skip の測定は Release LTCG exe が必要。nested HEAD（計装入り）からの Release LTCG ビルドを .114 で投入済み（profile `prof-release-ltcg-build-114`・buildDir `PS2Recomp_unified_release_ltcg_prof`）。
- 判定基準は 100µs 以上の改善。既定化・性能主張更新は行わない。
