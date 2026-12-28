# frame32 修正の両モード再検証（2026-12-28）

**Date**: 2026-12-28

## 結果

- full モード（Delta=0, BaseDiff）: `pass=true, first_mismatch_frame=-1, load_failed=false`（dev exe・修正入り、ローカル harness）。depth 1/2/4/8 各 count 10/9/9/9。exit=0。
- delta モード: `.114` runOnly ジョブで `pass=true, first_mismatch_frame=-1`（修正前から PASS）。

## 備考

- `.114` の build+run ジョブは source management 条件 2（未コミットの scratch 改変）で build 失敗したため、再検証は dev exe（11:40:48 ビルド・修正入り）で実施した。正確性判定のみが目的で、性能値は dev exe のもの。
- 修正内容: `rbLoad` の `!rbDelta` shortcut を外し、baseDiff 保存の slot も full base への連鎖再生（`loadStateBaseDiff`）に通す。
