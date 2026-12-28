# chain 早期終了の guest 関数特定（2026-12-29）

**Date**: 2026-12-29
**計装**: `PS2X_DMA_CHAIN_PROF`（chain 開始 PC 記録・既定 OFF・scratch のみ）。同一シナリオ（local play・deterministic・target 5000）。

## 呼び出しチェーン（dev・2686 回全て同一）

- chain 開始 PC は全て `0x293bd8`（`sub_00293BA0` の JAL 戻り番地）。tadr は `0x437500` と `0x4b7500` の 2 つが交互。
- `sub_00293BA0`（part_014）→ `sub_001014E8`（sceDmaSend stub・part_000）→ `submitDmaSend`（MOD=1 chain）。
- `sub_00293BA0` の呼び出し元は `sub_00297D80`（part_014）。`sub_00297D80` は `sd $v1, 0x0($v0)` で 1 タグを書き、次に `sub_00293BA0` を呼ぶ。タグバッファ（0x437500/0x4b7500）自体は `sub_00297D80` の上流で構築される。
- dev の chain 長: tags 平均 23.7（min 3・max 240）、chainBytes 平均 37,243。Release は qwc ヒストグラムで約 20 倍のタグを処理（bucket 1 最大 1,217,536 対 dev 61,440）。

## 判定

- 早期終了の分岐（id=0 endChain）は確定済み。タグ列を書くのは `sub_00297D80` の上流（タグバッファ構築関数）で、静的 grep では特定できない（生成 parts は IO アドレスを直接書き込む形）。
- なぜ dev で短いか（最適化依存分岐の箇所）は未特定。推測: タグバッファ構築ループの条件が、未最適化では早期に終了する（生成コードの UB 的挙動の可能性を含む）。**推測であり断定しない**。
- 修正案: タグバッファ構築関数を特定し、生成コード側でループ条件を最適化非依存にすること。generator・transform・mainline への統合は設計判断であり、本記録では実施しない。scratch 分離での検証は構築関数特定後。
- 次の単点切り分け: tadr バッファ（0x437500/0x4b7500）への書き込み PC を記録し、構築関数を特定する。
