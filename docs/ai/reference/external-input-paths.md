# 外部入力パスとディスク公称値（常設参照）

## ISO・BIOS の扱い

- 原作 ISO・PS2 BIOS・抽出素材はリポジトリに含めない（`external/` は .gitignore 対象）。
- **ISO パスは未受領**（2026-11-26 時点）。受領後に本ファイルへ実際のパスを記録し、以後の解析はそこだけを読む。
- 待受（ユーザーが指定するまでの暫定）: `S:\Documents\Kilo_Commons\HokutoConvert\external\`
- ISO をリポジトリ内へコピーしない。解析スクリプトは引数で ISO パスを受け取る設計にする。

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
