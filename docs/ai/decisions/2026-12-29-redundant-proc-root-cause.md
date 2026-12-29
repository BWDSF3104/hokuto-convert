# 冗長率計装の発火しない原因（2026-12-29）

**Date**: 2026-12-29

## 原因

- 生成コードの書き込みは `PS2Memory::write*` を経由せず、`Ps2FastWrite8/16/32/64/128`（`ps2_runtime_macros.h`）が `rdram` ポインタへ直接書き込み、`ps2MarkRdramDirty` を直接呼ぶ（fast-write chokepoint）。
- 計装は `PS2Memory::write*` と DMA 経路にのみ追加されていたため、支配的な書き込み経路を捕捉できず、変化 bitmap は一度もマークされず redundantPages == dirtyPages となった。
- 診断で確認: write32 入口印字は発火（flag=1・physAddr=0x10000000 の IO レジスタ書き込み）したが、rdram 分岐の印字は一度も発火しなかった。

## 修正（nested `70e46eb`）

- `Ps2FastWrite8/16/32/64/128` の全 5 関数に変化判定（旧値との比較・変化時のみ `g_ps2RdramDirtyBitmapChange` をマーク）を追加。ラップ（非連続）経路はバイト単位で比較。
- 既定 OFF・既定挙動不変（flag OFF 時は `Ps2NoteRdramChange` は即時 return）。
- 診断印字は除去済み。

## 次

- prof Release ビルド（`prof-release-ltcg-build-114-fastwrite`）で冗長率を再測定し、74% 基準で判定する。
