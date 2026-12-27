# both-off livegenでも黒い場合のcommit bisect手順

**Date**: 2026-12-28
**前提**: 18日（`b446f36`）は表示正常、20日（`d09ce14`）は両レバーOFFでも黒い。実施はboth-off livegen結果を見てから。

**Superseded（2026-12-28）**: both-off livegen で表示正常が確認されたため、本 bisect は不要となった。黒化要因は陳腐化した生成物であり、commit 境界の絞り込みは不要。`decisions/2026-12-28-both-off-judgment-basis.md` の livegen 結果を参照する。

## 対象commit（古い順・19件）

1. `14f1bad` perf-probe P2/P1/P3（既定OFF）
2. `d23cdba` per-PC dispatch probe（既定OFF）
3. `c1347b7` dispatch fast mech（既定OFF）
4. `18ecd51` f-1 flag＋DMA prof（既定OFF）
5. `54c3a98` shutdown flush＋CD registry sidecar（既定OFF）
6. `4627461` IOP gate（既定OFF）
7. `26be028` SPU2 RAM save skip（既定OFF）
8. `d80952a` pre-loop早期load（loadAt==0のみ）
9. `d3d7e98` SPU2 RAM save skip 既定ON
10. `0716d72` SPU2 audio probe（既定OFF）
11. `33dca0e` iop page probe（既定OFF）
12. `a1cd34a` page probe bulk経路
13. `9f4ccdd` iop page-diff（既定OFF）
14. `3a9c68a` SPU2 rollback fade（既定OFF）
15. `db368b4` iop page-diff 既定ON
16. `2556eb7` semantic act probe（既定OFF）
17. `cd5b86e` load-chain final-remainder＋semantic load-check（既定OFF）
18. `229d928` MC trigger（`mc`指定のみ）
19. `d09ce14` semantic fullCrc（既定OFF）

## 手順

1. **中点から**: `9f4ccdd`（13番目・page-diff導入直前）でRelease LTCGをlive生成物でビルドする。workRootは `C:\Build\HokutoConvert_20261220_bisect`、buildDirは `scratch\build\PS2Recomp_bisect_9f4ccdd_release_ltcg`、profileは `hist-20261220-bisect-9f4ccdd-build-114`、slugは `hist_20261220_bisect_9f4ccdd_release_ltcg_build_114`。
2. **検証**: `hist-20261220-ggpo-both-off-bisect-9f4ccdd-114`（両レバーOFF・同条件・17 frames・PortBase 25502）で表示を判定する。正常なら黒化は14〜19番目、黒ければ1〜13番目に絞る。
3. **絞り込み**: 正常側と黒側の境界を半分ずつ絞り、黒化が入る単一commitを特定する。最終候補が既定OFFゲートなら、OFF時経路の副作用をコードで追う。
4. **生成物**: 全段階でlive生成物（`check_generated_origin.py --require-live`）を使い、regen生成物は使わない。hand-writtenは対象commitのcheckoutから取る。

## 判定条件

- 正常: session established・inBattle=1・rollback発生・17 captureすべて非黒（直接画像確認）。
- 黒: 全capture純黒（black_ratio=1）かつsession不成立。条件（exe・extracted hash・state-load・入力）が成立している場合のみ有効な不合格とする。
- bracket不足のみのFAILは表示FAILと分ける。
