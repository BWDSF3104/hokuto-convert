# dev exe + StateLoadAt 黒化の発生箇所（2026-12-28）

**Date**: 2026-12-28

## 実物比較

- 正しい asset（`asset_vs2p_charselect_p2.bin` @4200）でも dev exe は f6000 以降黒。asset の違いでは説明できない。
- load 自体は成立: `ok=1`・rdram hash `0x57e882c2989f671d`（r9 と同一）・battle entry 5499（r9 の 5501 と 2 フレーム差）。
- dev exe は load 無しでも f1000/f3000 が黒（2328/3763 bytes）で、描画が始まるのは f4500 から。Release exe（r9）は f1000 から描画されている。
- したがって黒化は load 直後の単発ではなく、dev ビルドの提示経路（GS 提示が load 後に再開しない／初期フェーズで提示されない）側の問題。生成物鮮度・保持注入・nav・入力スクリプト・asset はすべて除外済み。
- r10 は Release LTCG build+run のため r9 と同じ描画経路で判定する。dev exe の capture は表示判定に使わない。

## noload のタイミングズレの発生箇所

- battle entry は noload 7008 vs 参照 5501（+1507 フレーム）。StateLoadAt による charselect へのジャンプがないため、nav だけでタイトル→キャラ選択→ステージ選択を進める分だけ遅れる。ズレは StateLoadAt の有無そのもの（構造的）であり、描画破損とは別件。
- 同一シーン・同一タイミングの比較は StateLoadAt 4200 + 正しい asset + nav + p1/p2 の条件でのみ成立する。
