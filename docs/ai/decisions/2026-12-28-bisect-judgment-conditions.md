# bisect各段階の判定条件（機械検証可能な形）

**Date**: 2026-12-28
**適用**: `hist-20261220-bisect-*` の全段階（9f4ccdd・4627461・2556eb7・d09ce14 livegen）

**Superseded（2026-12-28）**: both-off livegen で表示正常が確認されたため bisect は実施しない。本判定条件は未使用のまま記録する。

## 機械検証（visual_gate_check.ps1 + run_summary）

- session: 両seat `session_established >= 1` かつ `session_frame > 0`（`[online] battle entry frame=... session established`）。
- inBattle: 両seat `loop_end_frames >= 14000` かつ `inBattle=1`（`[online] loop end frames=14000 inBattle=1`）。
- rollback: 両seat `rollback_lines >= 1` かつ `ggpo_event_1003 >= 1`。max-depth rollbackはcaptureで前後が挟めること（`seat*-rollback-bracket`）。
- capture: 両seatで17 capture生成・manifest `capture_conditions.count` と一致・全captureが非黒（black_ratio < 1）・最終captureが target-100 以上・menu capture（<=6000）が存在。
- 条件成立: exe `RELEASE_OK`・extracted-hash-check PASS・両seat `[state-load] frame=4200 ok=1`・入力hashがmanifestと一致。

## 画像直接判定

- 上記機械検証を全て満たしても、メインセッションで17 capture（両seat）とcontact sheetを直接Readし、メニュー・対戦・最終フレームの表示を目視確認する。checksum一致だけでは正常としない。
- bracket不足のみのFAILは表示FAILと分ける。表示正常だがbracket不足の場合は表示正常として記録し、次段階のbisectを進める。

## 判定の分岐

- 正常: 黒化はそのcommitより後に入る。後半（14〜19番目）へ絞る。
- 黒（全capture純黒・session不成立）: 黒化はそのcommit以前に入る。前半へ絞る。
- 条件不成立（extracted hash失敗・state-load失敗・exe gate失敗）: `invalid_run` とし、bisect対象から除外して条件を直す。
