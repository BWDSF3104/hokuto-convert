# R006 アセット形式の調査

**Status**: 進行中
**Date**: 2026-11-26
**Next Action**: PALH / TEXH / FARC / VAGP / SDRV / SMLT の内部構造を解析し、抽出・再エンコード仕様を作る

## 意図 / 背景

高画質化（REQ-007/008）とアニメーション復元（MVP）に必要な素材の形式を特定し、抽出経路と再エンコード経路を決める。既存 OSS を先に調査して不要な独自実装を避ける。

## 調査結果 / 変更内容

### 確定（PSRetrox の状態・機能）

- 原本は `joacolns/psretrox`（作者 Joaquín Lucas Nieto）。**作者自身が「数ヶ月前から paused / not currently under active development」と明言**。コミット 12・報道時点で進捗約 8%。fork 多数（KesshouRyuu/cualquiercosa327 等）。
- 公称機能: ISO からのファイル抽出、`.MB` `.MH` `.BD` `.BH` `.PSS` `SLUS_XXX` 等の PS2 形式処理、`.vag` 音声の mp3/wav 変換、3D モデル処理、Capstone による逆アセンブル、C への再コンパイル、"Retrox Engine"。
- 判定: **メイン基盤には採用しない**（開発停止・完成度低）。ISO9660 走査・VAG 音声変換・TIM2 扱いなどの**一部処理の参照実装としてのみ評価**する。ライセンスは LICENSE.md 同梱（種類未取得）。

### 確定（PS2 素材の一般形式・本タイトルへの適用は未検証）

| 種別 | 一般形式 | 高画質化での扱い |
|---|---|---|
| 画像/テクスチャ | GS テクスチャ形式（PSM 系）、TIM2 等 | 抽出 → AI 超解像 → GS 形式へ再エンコード。元画像との対応表必須 |
| 音声 | VAG / PS-ADPCM（SPU2 経由） | 抽出して標準形式へ変換し SDL3 Audio で再生 |
| 動画 | PSS（PS2 動画） | DVD 特典・演出で使われている可能性（未確認） |
| モデル/2D | 独自アーカイブ（`.MB/.MH` 等が他タイトルで知られる） | **本タイトルが使用するかは未確認** |

### 実測（ISO 受領後・2026-11-26）

- 主要アーカイブ: `/data/hk_i.idx`（6,688 bytes）と `/data/hk_b.bin`（611,346,432 bytes）。
- `hk_i.idx` は `FARC` magic、version `1`、category count `18`、参照先ファイル名 `hk_b.bin` を持つ索引。
- `hk_b.bin` の先頭は `PALH` magic。内部に `Hokuto for Atomiswave. ARC System Works co.` 文字列が複数現れる。
- 索引カテゴリと観測件数:
  - `GICH`: 385 件。ヘッダ内訳は `PALH` 171、`TEXH` 11、`FARC` 192、`VAGP` 11。
  - `GIBG`: 72 件。`PALH` 37、`FARC` 35。
  - `GICP`: 146 件。`FARC` 74、`PALH` 72。
  - `GIOT`: 4 件。`FARC` 3、`PALH` 1。
  - `GIFT`: 2 件。`FARC` 2。
  - `GISY`: 4 件。`0xfdff0000` 2、`SDRV` 1、`SMLT` 1。
  - `GIS2`: 92 件。`PALH` 47、`FARC` 45。
  - `GIBM`: 21 件。先頭 4 bytes が 0 始まりのデータが中心。
  - `GIVC`: 20 件。`FARC` 11、`VAGP` 9。
  - `GISE`: 3 件。`VAGP` 2、`FARC` 1。
  - `GIOB`、`GICN`、`GIBU`、`GIS1`、`GIIT`、`GIMS`、`GIEF`、`GIET` は索引上の件数 0。
- 外部参照: ResHax の同タイトル BIN/IDX 依頼スレッドと、UniPyX commit `fe78d9165756c161b4a5438fe166ede540ae1f9f` に「Hokuto No Ken IDX+BIN」抽出ロジックが追加されている。UniPyX のロジックは `FARC` 索引からカテゴリ別 offset/size を読み、`hk_b.bin` から `PALH` / `TEXH` / `FARC` 等を判別する。
- 素材名: 索引にはカテゴリタグのみがあり、ファイル名らしき文字列は `hk_b.bin` 参照名以外には観測できない。ResHax の回答でも「there aren't any more filenames than folder names」とされている。

### リード（未確認・調査価値あり）

- PS2Recomp 側に **GIFtag**（PS2 の画像タグコンテナ）解析の修正コミットがある（#384・2026-10-23「treat FLG=3 like IMAGE everywhere a GIFtag is parsed」）。本タイトルの画像が GIFtag 系であれば、PS2Recomp 経路で既存の扱いを流用できる可能性がある。**未確認**
- ArcSys の 2D 格闘は独自アーカイブ形式を使う傾向（一般論）。本タイトルのアーカイブ形式は ISO 実測まで不明。
- 独自圧縮形式の有無（仕様書の未確定事項）は未解決。

## Verification

- `joacolns/psretrox`（および fork）の README で「paused / not under active development」と機能一覧を確認。報道（gamersky 2025-04）で進捗約 8% を確認。
- `docs\ai\tmp\pycdlib_probe.py` で ISO 内ファイル一覧とサイズを取得。
- `docs\ai\tmp\asset_probe.py` で主要ファイルの先頭 64 bytes を取得し、`FARC` / `PALH` / `RESET` / ELF / ICO を確認。
- `docs\ai\tmp\hk_asset_index.py` で `hk_i.idx` のカテゴリ索引と `hk_b.bin` のヘッダ分類を集計し、`scratch\hk_asset_index_report.txt` に保存。
- `reshax.com/topic/19255-ps2-hokuto-no-ken-shinpan-no-sousousei-kengou-retsuden-hk_bbin-hk_iidx` と `github.com/smiRaphi/UniPyX/commit/fe78d9165756c161b4a5438fe166ede540ae1f9f` を取得し、既存抽出ロジックを確認。
- 未実施: `PALH` / `TEXH` / `FARC` / `VAGP` / `SDRV` / `SMLT` のペイロード詳細、素材名対応、音声/動画形式の確定。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（ISO 実測完了まで保留）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
