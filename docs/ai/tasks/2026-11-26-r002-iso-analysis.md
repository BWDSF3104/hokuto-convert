# R002 ISO 構造解析

**Status**: 完了
**Date**: 2026-11-26
**Next Action**: なし（R003/R004/R006 へ引き継ぎ）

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

### 実測（ユーザー ISO 受領後・2026-11-26）

- ISO パス: `D:\ISO Files\PS2\HOKUTONOKEN.ISO`
- 実測ハッシュ: SHA-1 `A0392092A456A9C1A6373AE174138C48DCB471CA`、MD5 `8C53697ACC3B0E63ED055938BE85649B`、CRC-32 `0xa77eedb6`、サイズ `4610785280`、セクタ数 `2251360`
- 判定: redump 公称値と完全一致。通常版/廉価版の区別なく同一内容として扱う。
- 構造: ISO9660 PVD は volume label `HOKUTONOKEN` を持つが、ファイル一覧は UDF が正。pycdlib での認識は `has_udf=True`、`has_joliet=False`、`has_rock_ridge=False`。
- UDF ルート: `/modules`、`/data`、`/SLPM_666.60`、`/SYSTEM.CNF`、`/icon`
- 主要ファイル: `/SLPM_666.60` 2,082,224 bytes、`/SYSTEM.CNF` 57 bytes、`/modules/module.pak` 270,064 bytes、`/modules/ioprp310.img` 278,353 bytes、`/data/hk_b.bin` 611,346,432 bytes、`/data/hk_i.idx` 6,688 bytes、`/icon/ICON.ICO` 11,698 bytes
- `SYSTEM.CNF`: `BOOT2 = cdrom0:\SLPM_666.60;1`、`VER = 1.00`、`VMODE = NTSC`
- 特典ディスク: 本 ISO には通常版同梱特典ディスクは含まれない（単一 DVD イメージとして観測）
- 圧縮・独自アーカイブ: `/data/hk_i.idx` が `FARC` 索引、`/data/hk_b.bin` が `PALH` ヘッダ付きデータ本体。詳細は R006。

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
- `Get-FileHash -LiteralPath "D:\ISO Files\PS2\HOKUTONOKEN.ISO" -Algorithm SHA1; Get-FileHash -LiteralPath "D:\ISO Files\PS2\HOKUTONOKEN.ISO" -Algorithm MD5` を実行し、公称 SHA-1/MD5 と一致を確認。
- `docs\ai\tmp\iso_probe.py` でサイズ・セクタ数・CRC-32 を計算し、公称値と一致を確認。
- `docs\ai\tmp\pycdlib_probe.py` で UDF ツリーと主要ファイルサイズを取得し、`scratch\pycdlib_probe_report.txt` に保存。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（ISO 解析完了まで保留）
- [x] `known-issues/KI-20261126-03-release-date-source-conflict.md` を作成
- [ ] `backlog.md` の完了項目を削除（該当する場合）
