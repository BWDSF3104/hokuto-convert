# 外部入力パスとディスク公称値（常設参照）

## ISO・BIOS の扱い

- 原作 ISO・PS2 BIOS・抽出素材はリポジトリに含めない（`external/` は .gitignore 対象）。
- ISO パス（ユーザー提供・2026-11-26 受領）: `D:\ISO Files\PS2\HOKUTONOKEN.ISO`
- 実測: SHA-1 `A0392092A456A9C1A6373AE174138C48DCB471CA`、MD5 `8C53697ACC3B0E63ED055938BE85649B`、CRC-32 `0xa77eedb6`、サイズ `4610785280`、セクタ数 `2251360`。redump 公称値と一致。
- ISO をリポジトリ内へコピーしない。解析スクリプトは引数で ISO パスを受け取る。抽出物は `scratch/extracted/`（gitignore 対象）にのみ置く。
- 待受（旧・未使用）: `S:\Documents\Kilo_Commons\HokutoConvert\external\`

## redump 公称値（正典・disc 44595・2026-03-26 更新時点）

| 項目 | 値 |
|---|---|
| Serial | SLPM 66660（通常版）/ SLPM 66941（SEGA THE BEST）— **同一エントリ** |
| Edition | Original, Sega the Best |
| EXE date / Version | 2007-01-22 / 1.00 |
| Barcode | 4974365831882（通常版）/ 4974365832032（廉価版） |
| Track 1 | Sectors 2251360・Size 4610785280・CRC-32 `a77eedb6`・MD5 `8c53697acc3b0e63ed055938be85649b`・SHA-1 `a0392092a456a9c1a6373ae174138c48dcb471ca` |
| 特典ディスク | 通常版は「一本の悔なし! 新世紀映像集」同梱（redump disc 45917） |

照合コマンド（ISO 受領後・1 行）:

```powershell
Get-FileHash -LiteralPath "<ISOパス>" -Algorithm SHA1; Get-FileHash -LiteralPath "<ISOパス>" -Algorithm MD5
```

一致すれば通常版/廉価版の区別なく同一内容として扱う。不一致なら差分解析（R002）を実施する。

## 外部依存のバージョン固定（採用時）

| 依存 | 場所 | ライセンス | 状態 |
|---|---|---|---|
| PS2Recomp | `github.com/ran-j/PS2Recomp` | GPL-3.0 | 活発（v0.4 pre-release）。使うコミット SHA は採用時に本ファイルへ記録 |
| GGPO | `github.com/pond3r/ggpo` | MIT | 2019-10-03 公開・master |
| PCSX2 | `pcsx2.net` | 本体は独自ライセンス | 現行版の導入未実施 |
| PCSX2-MCP | `github.com/hkmodd/PCSX2-MCP` / `github.com/michaaels/PCSX2-MCP` | 未取得 | 評価待ち |
| PSRetrox | `github.com/joacolns/psretrox` | LICENSE.md 同梱（種類未取得） | **開発停止**。参照実装のみ評価 |
| Demul | アーケード版（Atomiswave）比較用 | 未取得 | 導入未実施 |
