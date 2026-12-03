# 本タイトルの調査に使う資料源（常設参照）

## 一次情報・確度の高い資料

| 資料 | URL | 用途 |
|---|---|---|
| redump disc 44595 | `redump.org/disc/44595/` | ディスクハッシュ・EXE date・バージョン（正典） |
| PS2 版公式マニュアル PDF | `segaretro.org/images/9/9d/HokutonoKenSnSKR_PS2_JP_Manual.pdf` | モード・操作・キャラ（OCR 品質は低い） |
| ファミ通 記事 | `famitsu.com/sp/070313_hokuto` | PS2 版モード（ヒストリー/サバイバル/トレーニング）、システム解説、10 キャラ |
| kakuge.info レビュー | `kakuge.info/d/t/hokuto_asw.htm` | AC 基板（Atomiswave）・価格・稼働日・システム詳細・キャラ依存差・廉価版情報 |
| hokutosite.com | `hokutosite.com/sakuhin/game/other/VS.html` | 全キャラ技コマンド一覧と効果 |
| 格ゲープレイヤーWiki 北斗 | `fgamers.jp/?北斗` | 作品概要・キャラ・大会・リンク集 |
| romhacking hack #6903 | `romhacking.net/hacks/6903/` | 640×480p 化改造の内容（R008） |
| ran-j/PS2Recomp | `github.com/ran-j/PS2Recomp`（README/Wiki/Issues/Releases） | 再コンパイル適合性（R001/R004） |
| pond3r/ggpo | `github.com/pond3r/ggpo`（doc/DeveloperGuide.md）・`ggpo.net` | ロールバック要件（R009） |
| PCSX2 Debugger 公式 | `pcsx2.net/docs/advanced/debugger/` | 原作観測手段（R005） |

## フレームデータ・判定データ（GAME_MECHANICS の入力候補）

- **Dustloop「Hokuto No Ken Wiki」**: フレームデータ＆ヒットボックス。note.com の AC 北斗解説が案内している。**取得可否・網羅性は未確認**（次の調査で確定）
- AC 北斗の拳 仕様Wiki / 攻略Wiki: `w.atwiki.jp/ac_hokutonoken`、`www6.atwiki.jp/hokuto`
- したらば 北斗の拳掲示板: `jbbs102.xrea.com/`（旧 `jbbs.livedoor.jp/game/41667/`）
- 攻略本: 『北斗の拳 世紀末奥義秘伝之書』（SBクリエイティブ 2006・112p・4-7973-3460-6）／『北斗の拳 審判の双蒼星 拳豪列伝 コンプリートガイド』（2007・127p・978-4-7973-4140-9）
- AC 北斗の拳 大型大会アーカイブ: `shiroueno.github.io/hnk-tournament-archive/`（挙動の動画証拠源）

## 原作実行環境

- PCSX2（原作基準の観測・比較）。国内 wiki の動作報告は「◎」（`w.atwiki.jp/emups2/pages/76.html`）。公式互換性 DB の現行版評価は未取得。
- Demul（アーケード版 Atomiswave の比較用）。MAME では `fotns` は動作しない。

## 未解決の参照

- 仕様書に記載された assemblergames の開発者スレッド（URL 破損・到達不能。状態記録は `known-issues/archive/KI-20261126-01`。再検索は backlog で追跡）
