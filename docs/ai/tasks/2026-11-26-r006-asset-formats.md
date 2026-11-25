# R006 アセット形式の調査

**Status**: 進行中（既存ツールと既知形式を確定。ISO 実測はブロック中）
**Date**: 2026-11-26
**Next Action**: ISO 受領後にファイルヘッダを実測して素材形式一覧を作成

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

### リード（未確認・調査価値あり）

- PS2Recomp 側に **GIFtag**（PS2 の画像タグコンテナ）解析の修正コミットがある（#384・2026-10-23「treat FLG=3 like IMAGE everywhere a GIFtag is parsed」）。本タイトルの画像が GIFtag 系であれば、PS2Recomp 経路で既存の扱いを流用できる可能性がある。**未確認**
- ArcSys の 2D 格闘は独自アーカイブ形式を使う傾向（一般論）。本タイトルのアーカイブ形式は ISO 実測まで不明。
- 独自圧縮形式の有無（仕様書の未確定事項）は未解決。

## Verification

- `joacolns/psretrox`（および fork）の README で「paused / not under active development」と機能一覧を確認。報道（gamersky 2025-04）で進捗約 8% を確認。
- 未実施: ISO 内ファイル一覧とヘッダ実測（**ISO パス未受領**）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（ISO 実測完了まで保留）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
