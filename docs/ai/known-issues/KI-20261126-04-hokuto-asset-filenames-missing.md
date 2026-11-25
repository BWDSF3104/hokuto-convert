# KI-20261126-04 Hokuto アセット索引に素材名がない

**Status**: Open
**Date**: 2026-11-26
**Related**: R006

## 症状

`/data/hk_i.idx` は `FARC` 索引であり、カテゴリタグ（`GICH`、`GIBG`、`GICP` など）と `hk_b.bin` 内の offset/size を持つが、素材ファイル名らしき文字列は `hk_b.bin` 参照名以外に観測できない。

## 影響

アセット抽出後の「どのテクスチャがどのキャラ・ステージ・効果に対応するか」を索引だけでは復元できない。高画質化・演出再現には実行コード内の参照、PCSX2 デバッグ、または Ghidra 解析による ID 対応表が必要になる。

## 暫定対処

- 索引からカテゴリ・offset・size・ヘッダ形式（`PALH` / `TEXH` / `FARC` / `VAGP` など）を一覧化する。
- 素材名は推測で埋めず、`<category>/<index>.<ext>` のような機械名で扱う。
- 後続で ELF 内の `GetFreeFARCBurstInfo` 等の文字列と PCSX2 実行時参照を突き合わせて ID 対応表を作る。

## 参考

- `scratch/hk_asset_index_report.txt`
- `https://reshax.com/topic/19255-ps2-hokuto-no-ken-shinpan-no-sousousei-kengou-retsuden-hk_bbin-hk_iidx`
- `https://github.com/smiRaphi/UniPyX/commit/fe78d9165756c161b4a5438fe166ede540ae1f9f`
