# r3 rollback bracket 厳密確認と checkpoint 有効範囲の訂正（2026-12-28）

**Date**: 2026-12-28
**対象**: `hist_current_ggpo_livegen_114_r3`（gate PASS・checkpoint 登録・promotion PASS）

## 実物確認結果

- gate_result の bracket 判定は緩い判定だった: capture が loaded 以前／以後になればよい（直前・直後フレームの一致は要求しない）。seat2 は post-session rollback が無いため bracket が真空で PASS していた。
- seat1 の rollback event は depth 最大 2（`loaded=5586 lastSaved=5588 depth=2`）で、全 8 件とも depth <= 2。visual_selection の rollback_before=f4500／rollback_after=f6000 は loaded=5586 を挟むが直前・直後ではない（loaded=null）。
- seat2 は depth 6 が `loaded=2`／`loaded=101` の session 前のみ。post-session rollback は無い。
- r3 には post-session depth 4・8 の rollback は存在しない。20日 livegen 既定（ON）対照も post-session 最大 depth 2 で同じ。原因は既定 `PS2X_GGPO_FRAME_DELAY=2` が予測深度を 2 に抑えるため。

## checkpoint 有効範囲の訂正

- r3 checkpoint は「表示正常・session・inBattle・depth <= 2 の rollback bracket」に有効。
- depth 4・8 の巻き戻し直前／直後／再実行後 capture は未証拠。depth 4・8 の bracket を前提とする既定化・性能主張は r4 取得まで停止する。
- ledger の r3 エントリ自体は削除しない（gate PASS の記録は当時の判定基準どおり）。有効範囲の限定を本記録で明示する。

## 厳密化と r4 計画

- `visual_gate_check.ps1` を厳密化: post-session rollback は capture が `loaded-1` と `(loaded, lastSaved]`（再実行パス）／`lastSaved+1` に存在する場合のみ bracket とみなし、seat ごとに depth >= 4 と depth >= 8 の両方を要求する。
- r4（`hist_current_ggpo_livegen_114_r4`・profile `hist-current-ggpo-livegen-114-r4`）: 同一 exe・同一入力、 `-FrameDelay 8`（予測深度 8 まで許容）・capture を 6400-6800 を毎フレーム密に取得・`-RequireLiveGenerated`。DryRun PASS 確認済み。
