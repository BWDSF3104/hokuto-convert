# guard 分岐仮説の却下（2026-12-29）

**Date**: 2026-12-29

## 実測

- `sub_001234D0` の guard 計装（`[chain-guard]`）は 3 行のみ: `site=1234ec raw_v0=1`・`site=1234f4 v0=0 taken=0`・`site=123504 v0=1 taken=0`。両 guard とも skip していない（正常値）。
- chain 開始は 2686 回。`sub_001234D0` は switch で label に直接再入される state machine で、guard は入口経路の 1 回だけ通る。

## 判定

- 2 つの guard 分岐は chain 短縮の原因ではない（仮説却下）。chain 長の差は `sub_001234D0` の後段の分岐（label_123510 以降の呼び出し列）で決まる。
- `sub_001234D0` は 0x1234d0-0x12359c の state machine で、func_298460 / func_2920F0 / func_2C0710 / func_122F10 / func_291F90 / func_2984D0 / func_297D80 / func_120150 / func_123A30 などを順次呼ぶ。各呼び出しが 1 タグを書くため、後段の分岐で skip されると chain が短くなる。
- なぜ dev で後段の分岐が skip されるかは未特定。推測: 後段の分岐条件の元になる guest 状態（メモリ読み取り）が未最適化で乖離する。**推測であり断定しない**。
- 修正案: `sub_001234D0` の後段分岐を 1 つずつ記録し、skip される分岐とその入力を特定する（計装は scratch 分離・既定 OFF）。generator・transform・mainline への統合は設計判断であり、本記録では実施しない。
