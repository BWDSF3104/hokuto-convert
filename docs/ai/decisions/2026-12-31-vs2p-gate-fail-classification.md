# VS2P 機械 gate FAIL 149 件の分類（2026-12-31・実測）

**Date**: 2026-12-31

## 比較対象

- 参照: `evidence/hist_current_ggpo_livegen_114_r15_p2p_capture`（checkpoint exe `ea776c29`）。
- 今回: `evidence/vs2p_latest_114`（Release LTCG exe `94A14FF3…`、nested `ad41053`）。

## ずれている項目（数値）

- シナリオ・capture フレーム・StateLoadAt・入力スクリプト・seat 割当: **同一**（scenario-match PASS、f1000〜f6000 は統計が完全一致: lum/black/colors が 0.00 差）。
- exe: 異なる（`ea776c29` vs `94A14FF3`）。ただし pre-battle フレームは byte 単位で一致するため描画差ではない。
- 戦闘フェーズ（f8300 以降）: 乖離。例: seat1 f8300 参照 colors=4196 vs 今回 1056（比率 0.25）、seat2 f8393 参照 5888 vs 今回 1012（0.17）、seat2 f13990 参照 1268 vs 今回 5631（4.44）。mean_lum 差は最大 20.69（f13990）、black_ratio 差は最大 0.0213 で概ね許容内。失敗の主因は **色数の乖離**。
- 原因: capture は step() 境界で取るため、seat のローカル view が予測状態か確定状態かで戦闘フェーズがずれる。今回 seat1 の post-session rollback は 3 件（r15 は 0 件）、seat2 は 139 件（r15 は 457〜497 件）。予測タイミングの run 間変動であり、表示欠陥ではない（直接確認で両 seat とも通常の対戦画面）。
- seat1 bracket 不成立: post-session rollback 3 件すべて strict bracket なし（capture が loaded-1 / lastSaved+1 を挟まない）。r15 の seat1 は rollback 0 件で bracket 判定自体が別経路（any-seat で seat2 が成立）。条件側の問題ではなく実測側（seat1 の rollback が少なく、かつ capture 密度が 8300-8500 のみ）。

## 分岐

- 参照側の取り方が今のランナーと合っていない（参照は checkpoint exe、今は latest exe）ため、参照を今のランナーと同じシナリオ・同じ条件で取り直す。gate 基準は緩めない。
- 表示欠陥は混ざっていない（直接確認で通常の対戦画面）。
