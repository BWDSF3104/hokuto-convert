# 「noload 描画正常」判定の取り消しとタイミングズレの定量化（2026-12-28）

**Date**: 2026-12-28

## 取り消し

- 前回の「noload は描画正常で進行が遅いだけ」という判定は誤り。タイミングがズレている run で正常判定を出さない。ズレ自体を異常として扱う。
- r10 は投入済みだったため即座に停止した（scheduled task 停止＋.114 ビルド pid 12868 を taskkill、state=failed・build-failed）。投入条件（正常時参照との同一シーン比較で正常と判定できること）は未達。

## タイミングズレの定量化

| run | exe | StateLoadAt | battle entry | f4500 | f6600 |
|---|---|---|---|---|---|
| r9（参照・正常） | Release LTCG | 4200 | 5501 | PLAYER SELECT | 対戦中 |
| noload-capture | dev | なし | 7008（+1507） | タイトル | ステージ選択 |
| hold-capture2 | dev | 4200 | 5499（-2） | ステージ選択 | 黒 |

- noload は battle entry が参照より 1507 フレーム遅れる。f4500・f6600 のシーン差は進行遅延そのもの。同一シーン・同一タイミングの比較条件が成立していないため正常判定できない。
- hold-capture2 は battle entry は一致（5499）するのに f6600 が黒。タイミングズレでは説明できず、dev exe + StateLoadAt の描画破損として扱う。
- 正常時参照との同一シーン・同一タイミングの比較が成立する条件（Release LTCG + StateLoadAt 4200 + nav + p1/p2）では r9 が正常。dev exe では未達。
