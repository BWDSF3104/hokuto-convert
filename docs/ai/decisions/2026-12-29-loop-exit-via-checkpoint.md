# chain 短縮の発生箇所（2026-12-29）

**Date**: 2026-12-29
**計装**: `sub_001234D0` の `0x123570` bnez 直前の $v0 記録（既定 OFF・scratch のみ）。

## 実測（dev）

- `0x123570` の bnez は **2686 回全て `v0=1 taken=1`**。ループは自然には終了しない。
- guard（0x1234f4 / 0x123504）は入口経路の 1 回のみ発火し、両方とも正常値（skip なし）。
- chain 長: tags 平均 23.7（min 3・max 240）。terminator の後はゼロ埋めのみ。

## 判定

- chain の終了は guest の分岐ではなく、**host の `eeCheckpointDue()` による関数 yield** で決まる。未最適化の guest コードは 1 guest 命令あたり host CPU を多く消費するため、壁時計予算の checkpoint が chain 構築の途中で頻発し、chain が短い断片に分断される（推測だが、2686 回全て taken=1 で自然終了しない実測と整合する）。
- Release では最適化により 1 命令あたりの host CPU が少なく、chain 構築が checkpoint 前に完了するため長い chain になる（qwc ヒストグラムで約 20 倍のタグを処理）。
- 修正案: checkpoint の粒度を guest 命令数基準にするか、chain 構築ループの途中で yield しないよう host 側で保護する。いずれも host/runtime の設計変更であり、generator・transform・mainline への統合は設計判断。本記録では実施しない。
- 次の単点切り分け: `eeCheckpointDue()` の発火頻度を dev / Release で記録し、chain 長との相関を確認する。
