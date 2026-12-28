# dev 黒化の開始時期の絞り込み（2026-12-28）

**Date**: 2026-12-28

## 記録から確認できた anchor

| 日付 | 記録 | 出典 |
|---|---|---|
| 2026-12-11 | dev ninja 増分ビルド（exit 0）後、env 無し run で `[gs-backend] mode=gpu (default)` + GPU DX11 + boot 2.26 ms/vblank（2041 vblank / 4.61s）。dev 表示が動作していた。 | `docs/ai/decisions/2026-12-11-gs-backend-gpu-default-no-cpu-fallback.md` |
| 2026-12-14 | dev_noltcg を既定から外し、速度判定／GGPO の既定 exe を Release LTCG に切替（g1）。dev exe は性能比較禁止となった。 | `docs/ai/tasks/2026-12-09-ggpo-online-stage.md`（追加27・ユーザー指示） |
| 2026-12-24 | 黒化は judge exe（Release）で発生（vblank ~7900 以降純黒）。dev での黒化再現・デモ表示確認の記録は**記録なし**（本セッションで検索したが該当記録がなかった）。 | `docs/ai/known-issues/KI-20261224-01-battle-transition-blackout-114-judge.md` |
| 2026-12-28 朝 | dense capture で dev 黒化を確定（描画 4/21）。 | `docs/ai/decisions/2026-12-28-dev-presentation-intermittent.md` 等 |

## 結論

- dev が正常だった最後の記録は 2026-12-11。dev 黒化の最初の記録は 2026-12-28 朝。
- 12-11 から 12-28 の間の dev 表示確認記録は**記録なし**。推測で埋めない。
- 過去ソースの dev ビルド二分は、機構特定（/O2 切り分け）の結果を見てから判断する。候補時期は 12-11（正常）〜12-28（異常）の間、ビルド回数は nested repo の commit 数で見積もる（数十回規模）。
