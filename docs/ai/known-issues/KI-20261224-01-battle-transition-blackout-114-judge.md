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

## 未切り分け

- .114 ホスト vs .104（probe 8 点 sweep は .104・ltcg_probe exe で
  frame 800 の battle UI 画像確認済み・2026-12-20）。
- judge exe（release_ltcg）vs probe exe の差。
- GGPO 決定論モードでの CD 復元／MC sync の待ち（エラー行は
  未確認・要 scene trace／stall 診断の別 run）。

## 次手（推奨）

1. .104 で同脚本（StateLoadAt 800・target 22000・LOAD_DELTA_PAGES
   OFF）を 1 回回し、.114 との差を切り分ける（推奨・最速）。
2. 対戦表示が出なければ `PS2X_ONLINE_SCENE_TRACE=1` 付き run で
   遷移直前の scene enum を採取する。
3. 対戦表示が出れば .114 側の GS／ホスト要因として切り分ける。
