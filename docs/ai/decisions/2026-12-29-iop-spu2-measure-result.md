# IOP restore / spu2.ram 測定結果（2026-12-29）

**Date**: 2026-12-29
**exe**: 計装入り Release LTCG（`scratch/build/prof_release/ps2EntryRunner.exe`、58,870,272 bytes・2026-12-29 04:55:15 JST・nested HEAD からの .114 ビルド `prof-release-ltcg-build-114`）。ビルドジョブの exit=1 は後段検証系で、exe 本体は正常。
**シナリオ**: GGPO loopback・VS2P・StateLoadAt 4200・target 14000・FrameDelay 8。baseline = `PS2X_IOP_RESTORE_PROF` のみ、probe = + `PS2X_SPU2_RAM_SAVE_SKIP`。両 run とも exit 0・loop end frames=14000 inBattle=1。
**判定基準**: 改善 100µs 以上。

## 結果

- IOP restore: 全 restore が `kind=ramOnly`・us=4-11（baseline 37 件・probe 96 件）。`kind=subsystem` は両 run とも発生せず。restore 自体は数 µs で無視できる。
- spu2.ram skip probe（saveState）: seat1 p50 256→204µs（-52µs）・avg 355→334µs（-21µs）、seat2 p50 260→229µs（-31µs）・avg 348→349µs（±0）。**100µs 基準未達**。
- save 全体は baseline 2900/2938µs 対 probe 3077/3044µs で悪化傾向（load n の差 4/3 対 13/11・rollback 数差によるノイズ）。load は再シミュレーション支配（avg 数 ms）で restore 本体とは別物。
- 早期フレーム（frame ~700）には depth=8 の rollback が両 run にあったが、post-session（対戦フェーズ）の depth は従来どおり 7 で上限。構造的上限の結論は変わらない。

## 判定

- IOP restore 計装・spu2.ram skip probe とも高速化効果は 100µs 基準未達。既定化・性能主張更新は行わない。計装は既定 OFF のまま保持する。
