# chain バッファ構築関数特定（2026-12-29）

**Date**: 2026-12-29

## 構築関数

- タグバッファ（0x437500 / 0x4b7500）は `sub_001234D0`（part_000）が順次呼び出す関数群で構築される。`sub_00297D80` は 1 タグを書き、ポインタを 16 進めるだけのヘルパー。
- 呼び出し列: func_123020 → func_28FE90 → (guard) → func_1235E0 → func_298460 → func_2920F0 → func_2C0710 → func_122F10 → func_291F90 → func_2984D0 → func_297D80 → func_120150 → func_123A30 …。
- guard: 0x1234f4 の `sltu $v0,$zero,$v0; xori $v0,$v0,1; bnez $v0 → 0x123578`（func_28FE90 の戻り値が 0 なら後続を skip）、0x123504 の `beqz $v0 → 0x123578`。

## dev の実測

- terminator（id=0）の後にはゼロ埋めのみ（有効タグなし）。guest は本当に短い chain を書いている。
- chain 長: shown=3-16（16 は cap）。tags 平均 23.7・chainBytes 平均 37,243。
- Release は qwc ヒストグラムで約 20 倍のタグを処理。

## 判定

- なぜ dev で短いか: guard の分岐値（func_28FE90 / func_1235E0 の戻り値）が dev で異なり、後続のタグ書き込み呼び出しが skip される（推測）。生成コードは MIPS の忠実な翻訳であり、最適化で意味が変わる箇所は、guard 値の元になる guest 状態（メモリ読み取り）の乖離である可能性が高い（推測）。**断定しない**。
- 修正案: guard 値の元（func_28FE90 / func_1235E0 の入力メモリ）を確認し、未最適化で乖離する読み取りを特定して生成コード側で安定化する。generator・transform・mainline への統合は設計判断であり、本記録では実施しない。
- 次の単点切り分け: guard 分岐直前の $v0 値を dev / Release で記録し、どの入力が乖離しているか特定する。
