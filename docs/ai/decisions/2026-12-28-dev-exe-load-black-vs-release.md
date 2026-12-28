# dev exe + StateLoadAt の黒化と Release exe の差分（2026-12-28）

**Date**: 2026-12-28

## 実物比較（同一シーン・正常時参照 r9）

| run | exe | StateLoadAt | f4500 | f6600 |
|---|---|---|---|---|
| r9（参照） | Release LTCG（.114） | 4200 | PLAYER SELECT（正常） | 対戦中（正常） |
| hold-capture2 | dev（Custom・LTO OFF） | 4200 | ステージ選択（描画正常） | 黒（2328 bytes） |
| noload-capture | dev | なし | タイトル（描画正常・進行遅） | ステージ選択（描画正常） |

## 判定

- 「何か映っている」では正常としない。同一シーン比較では、dev exe + StateLoadAt の f6600 は r9 の対戦中と一致せず黒化している。
- 生成物鮮度は prelaunch PASS（19 ファイル live 一致）で除外。保持注入は OFF で除外。nav・入力スクリプト差は hold-capture2（nav 有り・p1/p2）でも黒化するため除外。
- 残る差分は exe ビルド種別（dev Custom/LTO OFF vs Release LTCG）と loadState 後の描画。load 自体は ok=1・battle entry 5499 で成立している。
- r10 は Release LTCG build+run のため、r9 と同じ描画経路で判定する。dev exe の黒化は r10 の投入条件に含めないが、dev exe のテスト用 capture 判定には使わない。
