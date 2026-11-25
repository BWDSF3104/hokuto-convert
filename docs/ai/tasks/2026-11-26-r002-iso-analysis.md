# R002 ISO 構造解析

**Status**: 進行中（公開データの基準値を確定。実 ISO 解析はブロック中）
**Date**: 2026-11-26
**Next Action**: ユーザーの ISO パス受領後、redump 公称ハッシュと照合してディスク構造を解析

## 意図 / 背景

対象ディスク（通常版 SLPM-66660・廉価版 SLPM-66941）の構造・ハッシュ・バージョン差分の基準を確立し、ユーザー所有 ISO の検証手順を定義する。ISO・BIOS・抽出著作物はリポジトリへ含めず、ユーザー指定のローカルパスから読み込む。

## 調査結果 / 変更内容

### 確定（redump.org disc 44595・2026-03-26 更新）

| 項目 | 値 |
|---|---|
| システム / メディア | Sony PlayStation 2 / DVD-5 / Games / Japan / Japanese |
| Serial | **SLPM 66660, SLPM 66941**（1 エントリに両方） |
| Edition | Original, Sega the Best |
| EXE date / Version | **2007-01-22 / 1.00** |
| Barcode | 4 974365 831882（通常版）, 4 974365 832032（廉価版） |
| Track 1 | Sectors **2251360** / Size **4610785280** / CRC-32 **a77eedb6** / MD5 **8c53697acc3b0e63ed055938be85649b** / SHA-1 **a0392092a456a9c1a6373ae174138c48dcb471ca** |
| Rings | Mastering code `SLPM-66660   1` / Mastering SID `IFPI L271` / Mould SID 45VC, 45V9, 45W3 |
| Comments | Internal Serial SLPM-66660。Volume Label HOKUTONOKEN。**通常版は特典ディスク「一本の悔なし! 新世紀映像集」（redump disc 45917）同梱** |

### 重要な判定（タイトル ID で決めつけない方針に対する回答）

- redump は通常版と廉価版を **同一エントリ・同一トラックハッシュ**で管理している。→ **ディスクイメージは同一である可能性が高い**（廉価版は特典ディスク同梱の有無とパッケージ違い）。
- 補強: 国内の運用解説に「ベスト版との違いはおまけディスクの有無のみ」（note.com・2024）。
- 既存改造（R008 hack #6903）も両 Serial に対して同一 SHA1 を対象としている。
- **ただしユーザー ISO がこのハッシュと一致するかの実測までは「同一バイナリ」と確定しない**（redump の記載は検証済み dump の集約であり、廉価版独自リビルドが存在しない証拠ではない）。

### 実施手順（ISO 受領後に実行）

1. ISO の SHA-1 / MD5 / CRC-32 とセクタ数を取得し、上の公称値と照合（一致→通常版/廉価版の区別なく同一内容として扱う）
2. ISO9660/UDF ディレクトリツリーとファイル一覧（サイズ・セクタ位置）を `tools/iso-analyzer` で出力
3. 実行ファイル（ELF）の検出（通常 `SLPM_666.660` 等の実行名）→ R003 へ
4. 特典ディスクの有無（通常版同梱版かどうか）を記録
5. 圧縮・独自アーカイブの検出 → R006 へ

### 資料間の不一致（記録）

- 発売日: ファミ通・公式系は **2007-03-29**、一部販売/解析サイトは **2007-03-27**。→ 確定できず `known-issues/KI-20261126-03` に記録。プロジェクト内の日付参照は公式マニュアル/ファミ通（03-29）に寄せる。

## Verification

- `redump.org/disc/44595/` を取得し、Serial・EXE date・トラックハッシュ・リング情報を確認。
- `romhacking.net/hacks/6903/` の ISO 情報（SHA1）が redump と一致することを確認。
- 未実施: 実 ISO のハッシュ取得・構造解析（**ISO パス未受領**）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（ISO 解析完了まで保留）
- [x] `known-issues/KI-20261126-03-release-date-source-conflict.md` を作成
- [ ] `backlog.md` の完了項目を削除（該当する場合）
