# KI-20261224-01: GGPO バトル遷移で黒画面が続く（.114・judge exe）

状態: **未解決**（2026-12-24 発見・目視検証中）。LOAD_DELTA_PAGES／
FINAL_REMAINDER／IOP_FINAL 既定 ON とは無関係（後述の切り分け）。

## 症状

2-seat GGPO loopback（StateLoadAt 800・charselect VS 2P asset
`asset_vs2p_charselect_p2_judge2.bin`・nav 既定 `3500:75|4500:75|
5500:75`）で、STAGE SELECT／必殺技リスト画面まで正常に描画された後、
vblank tick ~7900-8000 から純粋な黒画面（2328 B・全ファイル完全同一）
が 22000 フレームまで続く。対戦キャラ／背景／HUD は表示されない。

## 証拠

- `visual_battle_on`（target 8000・LOAD_DELTA_PAGES=1・`ef3a601` exe）:
  f5500 STAGE SELECT・f7000 黒＋CHALLENGER・f7900 純黒。
- `visual_battle_on_dense`（target 12000）: 非黒は f7750（必殺技
  リスト）まで・f8000 以降純黒。battle entry（セッション開始）
  framesSimulated 4499・loop end 12000・stall／CD エラー行なし。
- `visual_battle_on_long`（target 22000）: f7900〜f22000 全て
  2328 B 純黒。
- `visual_battle_off`（既定 OFF）: f6500 `9D0530DF…`・f7500
  `66E7C92F…`・f9000 `A32437E3…` と ON arm のハッシュ完全一致。
- `visual_battle_nofinal`（`PS2X_LOAD_CHAIN_FINAL_REMAINDER=0`・
  `PS2X_LOAD_CHAIN_IOP_FINAL=0`）: 同一パターン（f8000 以降純黒）。
- キャプチャは `docs/ai/tmp/visual_battle_on_dense/`・
  `docs/ai/tmp/visual_battle_off/` に回収済み（seat1 代表フレーム）。
  判定は画像判別（ハッシュ非代替）。

## 切り分け済み（原因ではない）

- `PS2X_LOAD_DELTA_PAGES` ON/OFF: フレームがバイト同一。
- `PS2X_LOAD_CHAIN_FINAL_REMAINDER`／`PS2X_LOAD_CHAIN_IOP_FINAL`
  既定 ON/OFF: フレームがバイト同一。

## .104 切り分け結果（2026-12-24・完了）

`.104`（本端末・管理者権限直接起動）で同レシピ（StateLoadAt 800・
target 22000・LOAD_DELTA_PAGES OFF・`ef3a601` ビルドの release_ltcg
exe・58,844,160 B・.114 judge と同サイズ）を実行した結果:

- f7750 はバトルイントロの粒子エフェクト＋「KEHRO」ロゴ
  （画像判別済み・正常描画）。
- f8000 以降は純黒（2328 B）。f7500 ハッシュ `66E7C92F…`・
  黒 `A32437E3…` と .114 arm と**完全一致**。
- 結論: **ホスト非依存**（.104／.114・同一バイナリで同一挙動）。
  GPU／ドライバ／実行環境の差ではない。

## 未切り分け

- judge exe（release_ltcg・`ef3a601`）vs probe exe（ltcg_probe・
  2026-12-20 の 8 点 sweep で battle UI 画像確認済み）の差。
- GGPO 決定論モードでの CD 復元／MC sync の待ち（エラー行は
  未確認・要 scene trace／stall 診断の別 run）。

## 次手（推奨）

1. `PS2X_ONLINE_SCENE_TRACE=1` 付き run で遷移直前の scene enum
   を採取する（推奨・原因候補を絞る）。
2. ltcg_probe exe で同レシピを 1 回回し、judge exe との差を
   切り分ける（probe exe が現行ツリーに残っているか要確認）。
