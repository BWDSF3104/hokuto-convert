# frame32 診断の判定（2026-12-28）

**Date**: 2026-12-28
**ジョブ**: rb_harness_deltapages_full_diag（再投入・-ExePath 修正済み）。`.status` done 11:24:45、buildExit=0、runExit=1。local-mirror `exit:1`（11:25:24）一致。

## 判定: restore 時乖離（load 側）

- save 診断行は全 1336 件出力（frame 0-1199）。frame 31 は `kind=baseDiff`（count=31、奇数）。
- 初の error は f=32（depth 1）。rollback は loadTarget=31 を復元し、frame 32 を再 step する。
- full モード（Delta=0）では `rbLoad` が `!rbDelta` のため plain `loadState` で復元する（`main.cpp:583-586`）。baseDiff 保存の state を plain `loadState` で復元すると不一致になる。
- delta モードでは `rdramBaseDiffEncoded` を見て `loadStateBaseDiff` を呼ぶ（`main.cpp:611-613`）ため PASS する。
- load 診断行は full モードでは構造上出ない（plain `loadState` 経路に診断出力がない）。re-step 側の乖離ではない。

## 修正方針

- `rbLoad` の `!rbDelta` shortcut を `rdramBaseDiffEncoded` の場合は `loadStateBaseDiff` に振るよう修正する（harness の ggpo_session ミラー整合）。実 runtime の `loadState` が baseDiff state を扱えないのは既知の制約として記録する。
- 修正後、full モードと delta モードの両方を再検証する。
