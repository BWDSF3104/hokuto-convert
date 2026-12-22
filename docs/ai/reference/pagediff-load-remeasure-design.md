# page-diff base load 再測設計（§6.109 未証明の切り分け・2026-12-22）

## 診断: load サンプルが稀な理由

- `[ggpo:timing] load` は `onLoadGameState` 完了時に 1 サンプル記録される（`ggpo_session.cpp` L1662-1663）。すなわち load n = rollback 回数そのもの。
- 現行 recipe（`pagediff_verify_114.ps1`・loopback 127.0.0.1・`PS2X_GGPO_FRAME_DELAY` 未設定＝既定 2・`PS2X_GGPO_BASE_INTERVAL` 既定 60／anchor 32・target 12,000）では load n=3–25/6,500 frames。原因は 3 層:
  1. **loopback 低遅延**: 2 seat が同一 .114 内で並列起動し UDP 遅延がほぼ 0 のため、frame delay 2 の予測窓内に遠隔入力が到着し、予測ミス（rollback 契機）が稀。
  2. **入力スクリプトの周期性**: `vs2p_mash_p1.txt` は 30 frames 周期の SQUARE 連打、`vs2p_rollback_heavy_p2.txt` も ~20 frames 単位の区間入力。GGPO の「直前入力の繰り返し」予測が当たる区間が支配的。
  3. **計測窓**: StateLoadAt 4400 後の battle 区間が ~7,600 frames で、base（anchor 32 frames ごと）のうち page-diff ベースは半分のみ。load が base まで遡るのは rollback depth が anchor を超えた場合に限られる。
- 結果として ON/OFF の load p50 差は n≤25 のノイズ支配で、§6.100 の dirty fraction（0.0355）から期待される ~2.7ms 削減を検証できていない。**default-ON 判断は本再測まで保留**（env 既定 OFF 維持）。

## 再測レシピ（サンプル確保条件）

目的: seat あたり load n≥100・base load n≥30（`PS2X_LOAD_PROF=1` の `[load-prof]` で分離確認）。

- 入力スクリプト: 予測が当たりにくい高頻度切替。seat 1: 1–2 frames 単位で SQUARE/CIRCLE を交互（5600 以降）。seat 2: 1 frame 単位で方向（UP/DOWN/LEFT/RIGHT）を交互（5600 以降）。`docs/ai/tmp/gen_rollback_heavy_p2.py` の生成方式を流用し、交互パターン生成版を作成する。
- `PS2X_GGPO_FRAME_DELAY=0`（既定 2 から下げ、予測依存を最大化）。
- `PS2X_GGPO_BASE_INTERVAL=10`（anchor = min(20, 32) = 20 frames。base 頻度が上がり page-diff ベースへの当たりが増える）。
- `PS2X_LOAD_PROF=1`（base/delta/semantic 別 avg を取得。page-diff の効果は base 側に現れる）。
- target 24,000 frames・StateLoadAt 4400・2 attempts・ON/OFF 同レシピ・judge exe のみ。
- 判定: 決定論ゲート seat 間 mismatch=0（`checksum_diff.ps1`）＋ ON の base avg / load p50 が OFF より有意に低い（n≥30 の base 母数で比較。p50 単独でなく avg＋n を併記）。効果が load p50 で ~1ms 未満なら既定 OFF のまま次工程へ。

## 注意

- frame delay 0 は実プレイ条件ではないため、性能判定は「page-diff 機構の効果分離」専用。step p50 の A/B には使わない。
- 本 recipe は測定用であり、page-diff の既定化判断材料のみ。実装変更を伴わない。
