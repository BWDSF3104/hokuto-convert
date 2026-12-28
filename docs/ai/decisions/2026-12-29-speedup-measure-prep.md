# 高速化候補の測定準備（2026-12-29・実施しない）

**Date**: 2026-12-29
**対象**: `2026-12-29-speedup-next-candidates.md` の候補 2（saveState 内訳）と候補 3（load の peer-wait 除外）。

## 共通準備

- exe: 計装入り Release LTCG（`scratch/build/prof_release/ps2EntryRunner.exe`、58,870,272 bytes）。nested HEAD からの .114 ビルド `prof-release-ltcg-build-114`。
- シナリオ: GGPO loopback・VS2P・StateLoadAt 4200・`asset_vs2p_charselect_p2.bin`・target 14000・FrameDelay 8・InputLog/SeatLog/ObsChecksum。測定スクリプト `docs/ai/tmp/iop_spu2_measure.ps1`（baseline / probe）。
- 判定基準: 改善 100µs 以上（saveState / load の p50・avg を baseline 対 probe で比較）。
- 決定論確認: 測定前に rb harness full/delta 両モード PASS（`first_mismatch_frame=-1`）を確認する（frame32 修正 528910a1 済み）。
- 表示確認: 測定 run の capture（標準 17 フレーム）で表示正常を確認する。checksum 一致だけで正常としない。

## 候補 2: saveState 内訳

- env: 既存 `PS2X_IOP_RESTORE_PROF` 相当の save 側計装を追加する（サブシステム単位の us 記録）。既定 OFF。
- 測る量: saveState p50 ~256µs の内訳（IOP / GS / VU / 汎用）。
- 判定基準: 100µs 以上の改善。IOP save は restore（4-11µs）から小さいと推測（**推測**）。
- 戻し方: 計装は既定 OFF・env で復旧可能。既定化はしない。

## 候補 3: load の peer-wait 除外

- env: load 処理の開始/終了と peer-wait 待機を分離する計装を追加する。既定 OFF。
- 測る量: load のうち peer-wait を除いた restore + 再シミュレーション時間。現状の load avg（数 ms）は peer-wait 支配で評価に使えない（**実測**）。
- 判定基準: 100µs 以上の改善。
- 戻し方: 計装は既定 OFF。既定化はしない。

## 状態

- 準備のみで、計装追加・測定実行は未実施。既定化・性能主張更新は行わない。
