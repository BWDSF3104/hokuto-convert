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

## 診断結果（2026-12-24・scene trace・.104・`ef3a601`）

- scene enum: frame 0 → 0、3623 → 1、**4499 → 2（対戦）**で
  以後変化なし。ゲストは対戦シーンに到達・維持している。
- step timing: n=17509・p50 245µs・p99 509µs（stall／CD エラー
  行なし・loop end 22000 到達）。ゲストは正常に step を進めている。
- キャプチャ: f7800／f7850 は VS イントロ（KENSHIRO vs RAOH・
  正常描画）、**f7900 から純黒**。黒化はイントロ直後・対戦開始
  の提示段階で、GS 提示側（フレームバッファ／表示）の停止と
  判断される。ゲストシーケンスの停止ではない。
- 12/20 正常 exe（vendor `d09ce14`）以降の差分: BASE_DELTA
  既定 ON・interval 60 は `d09ce14` に既に含まれていた。
  FINAL_REMAINDER／IOP_FINAL・LOAD_DELTA_PAGES は切り分け済み。
  残る有力候補: `PS2X_IOP_DELTA` 既定 ON（`e69dd7d`）・
  GPR shadow（空集合時バイト同一とされるが要確認）。

## 除外済み（2026-12-24）

- `PS2X_IOP_DELTA=0`: 同一パターン（f7800/f7850 イントロ・
  f7900 以降純黒・同サイズ）で除外。
- GS バックエンド: `d09ce14` 以降変更なし。
- BASE_DELTA 既定 ON・interval 60: 正常 exe `d09ce14` に既に
  含まれていた。
- 生成コードの shadow 変換は 7 関数（`sub_001018C0`・
  `sub_001F7AD0`・`sub_0021D6F0`・`sub_00239440`・
  `sub_0023C8A0`・`sub_00261470`・`sub_0028DAA0`）に適用済み。
  harness 決定論ゲートは通過するが GS 提示は未検証。

## 二分特定（進行中）

`d09ce14` worktree（手書きコードのみ旧・生成物は現行 shadow
版）+ third_party をコピーして release_ltcg をビルド中。
対戦表示が出れば手書きコード側の変更が原因、黒なら生成
コード（shadow）側と判定する。

## キャプチャ方式の確認（2026-12-24・従来方式で再現確認）

- 12/20 正常確認（f8000 タイマー 71）はオンライン capture
  （`PS2X_ONLINE_CAPTURE_FRAMES` → `pcsx2gs::snapshot`・step
  境界）で採取。現行診断も同一方式（`capture_f*.png`）。
- 12/6 対戦 frame.png は R013 dump（ホストループ・
  `PS2X_R013_TARGET_VBLANK`・GPU authoritative・GS 表示
  バッファ `read_local(display1)` 直読み）が primary。
  target 13700 で対戦画像（nonblack 290729）を得ていた
  （`docs/ai/decisions/2026-12-05-gpu-backend-frame-png-dump-capture.md`）。
- 方式は変更していない。PrintWindow／CopyFromScreen による
  ウィンドウ突き合わせは 104a-104j で試行したが 104j は
  ユーザー指示で中止し、判定には一切使っていない。
- 従来方式で再現: `r013_dump_check_104b`（`ef3a601` exe・
  `tools/rollback_gate/r013_dump_check_104.ps1`）で
  target 8000 はロゴ表示（108,496 B）・**target 13700 は
  純黒 2,328 B**。12/6 と同一 target・同一方式で対戦画像
  だったものが黒＝**GS 表示バッファ自体が黒**。snapshot
  の採取アーティファクトではない（ホストループでも再現＝
  GGPO step 固有でもない）。KI-20261205-31 の単発
  snapshot 黒化パターンとは異なる持続的黒化。

## 次手（推奨）

1. 全コミット単位の再生成 bisect（手書き＋生成物の混在
   ビルドは禁止・`d09ce14` 混在試行 1-5 は全棄却）:
   HEAD で再生成忠実度を先に検証してから、
   `d09ce14..ef3a601` の生成器差分（shadow 段 1-3・
   direct-call・noinline・pc-store omit・checkpointDue
   direct）を 1 コミットずつ切り分ける。
2. `ea776c2` judge（rollback capture 搭載）→ 画面確認
   ゲート（メニュー・対戦中・最終フレーム＋ロールバック
   前後・depth 4/8）を通してから既定化・性能主張の更新。
