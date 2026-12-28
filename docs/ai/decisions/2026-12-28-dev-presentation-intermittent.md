# dev exe の提示断続（2026-12-28）

**Date**: 2026-12-28

## 事実（capture 実物）

- dev exe・local play・StateLoadAt なし・250 フレーム間隔の dense capture: 描画されるのは f2500（97KB・雲）・f3750（21KB）・f4750（86KB・タイトル）・f5000（86KB・タイトル）のみ。f500〜f2250、f2750、f3000（3763 bytes）、f3250、f4000、f4250、f4500 は黒（2328〜2445 bytes）。
- 描画開始の単一フレームは存在しない（断続的）。「描画が始まる正確なフレーム」は特定できない。
- GS 活動は継続している: local play ログの pcsx2gs-summary で gif_calls・vsyncs が単調増加（vsyncs 1024→7168、dropped=0）。step も進んでいる。したがって活動停止ではなく、画面への提示が断続的。
- capture 自体は毎 vblank 成功（result=1）。フレームバッファ内容が黒である。

## 推測（推測と明記）

- 推測: dev ビルド（Custom・LTO OFF）の GS 提示経路が Release LTCG と異なり、フレームバッファの提示が間欠的になる。StateLoadAt 後の黒化も同じ提示断続の現れ（load 直後の数フレームだけ提示され、以後断続）。
- 推測: interlaced 提示のフィールド取りこぼしでもあり得るが、250 間隔では parity と一致しないため断定しない。

## 次の単点切り分け

- .114 の checkpoint Release exe で同じ dense capture（StateLoadAt なし・local play 相当の単独起動）を回し、フレーム単位で提示パターンを dev と比較する。Release が全フレーム描画なら dev ビルド固有の提示欠陥と確定する。
- r10 は Release build+run のため、この dev 提示問題は r10 の投入条件に含めない。ただし r10 の gate は参照比較（r9）必須で、描画が正常と判定できる場合のみ PASS。
