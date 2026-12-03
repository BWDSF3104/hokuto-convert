# R007 アーケード版（Atomiswave）との共通仕様調査

**Status**: 完了
**Date**: 2026-11-26
**Next Action**: Demul でのアーケード版動作確認と PS2 版との差分観測手順を確定

## 意図 / 背景

PS2 版の元となったアーケード版（Atomiswave）との共通性を調べ、コード・データ・演出の流用可能性を評価する。仕様書に記載された Dreamcast 移植開発者スレッドの URL は不完全（`viewtopic.php?t=.`）で到達不能だったため、到達できる一次情報に置き換えて調査した（`known-issues/KI-20261126-01`）。

## 調査結果 / 変更内容

### 確定

| 項目 | 内容 | 出典 |
|---|---|---|
| アーケード版 | 『北斗の拳』2005-12-06 稼働。基板 **ATOMISWAVE**（サミー）。販売セガ・開発アークシステムワークス。基板定価 198,000 円 | kakuge.info / 格ゲープレイヤーWiki |
| PS2 版 | アーケード版の移植。サブタイトル「審判の双蒼星 拳豪列伝」は **PS2 版から付与**（アーケード版の正式名称は『北斗の拳』） | hokutosite / kakuge.info |
| 基板アーキテクチャ | Atomiswave は SH-4 ベース。PS2 の MIPS R5900 とは命令体系が異なる | 基板仕様（一般情報）。**PS2 版実行コードとの直接流用は不可** |
| Dreamcast 移植 | 本タイトルの Dreamcast 版は存在確認できず。Dreamcast 関連言及は Demul 上で Atomiswave ROM を動かす話題 | dreamcast-talk / emuline |
| MAME での動作 | MAME の Atomiswave 対応 ROM セットに `fotns`（Fist Of The North Star）は登録されているが、**Atomiswave 版 Hokuto no Ken は MAME で動作しない** | MAME 公式 ROM セット情報・r/MAME |
| 実用的な AC 版エミュレーター | **Demul**（Dreamcast/NAOMI/Atomiswave）。Demul ベースの「Atoms」も存在。動作精度は報告ベースで未検証 | emuparadise / emuline |
| PS2 版の追加要素 | ヒストリーモード・サバイバルモード・トレーニングモード（PS2 版オリジナル）。トレーニングモードはコンボ接続確認に使用可 | ファミ通 |
| 移植品質の評 | 「完全移植とは言えないながらもほぼアーケード版に準拠」 | kakuge.info |
| プレイアブルキャラ | ケンシロウ・ラオウ・トキ・ジャギ・シン・レイ・ユダ・サウザー・ハート様・マミヤ の 10 名（AC/PS2 共通）。AC アーケードモード最終ボスは強化版ラオウ「拳王」 | hokutosite / 格ゲープレイヤーWiki |
| 共通システム | 8方向レバー＋5ボタン（弱P/強P/弱K/強K/ブースト）。北斗七星ゲージ（7星→死兆星→一撃必殺奥義）、ブーストゲージ（最大300%）、オーラゲージ、ガードゲージ、アジリティーディフェンス、ガードキャンセル、二段ジャンプ・空中ダッシュ（キャラ依存） | hokutosite / kakuge.info / ファミ通 |
| キャラ依存のシステム差 | レイのみジャンプ3段、ハート様のみ前方ダッシュ無し、ラオウのみバックステップ無し 等 | kakuge.info |

### 技データ・フレームデータの既存資料源（GAME_MECHANICS の入力）

- **Dustloop「Hokuto No Ken Wiki」**: フレームデータ＆ヒットボックス（note.com の AC 北斗解説が案内）。構造化された技データの既存源として最有力。**取得可否と網羅性は未確認**
- AC 北斗の拳 仕様Wiki / 攻略Wiki（www6.atwiki.jp/hokuto）、AC北斗の拳 初心者向けwiki、したらば掲示板
- hokutosite.com の全キャラ技コマンド一覧（コマンド・効果の説明文あり）
- 攻略本: 『北斗の拳 世紀末奥義秘伝之書』（SBクリエイティブ 2006・112p）／『北斗の拳 審判の双蒼星 拳豪列伝 コンプリートガイド』（2007・127p）
- PS2 版公式マニュアル PDF（segaretro 保管）— モード・操作の確定情報

### 未確定（推測で確定しない）

- PS2 版と AC 版のコード／データ共通性（同一アセットか変換済みか）。**未検証**
- AC 版アセット（スプライト・音声）が PS2 版 ISO 内と同一形式・同一内容か。未検証
- Demul の AC 版動作精度（入力遅延・描画正確性）。未検証
- PS2 版と AC 版のフレームデータ差分（移植で変更されたか）。未検証

## Verification

- 検索で到達した一次情報: kakuge.info（基板・価格・稼働日）、hokutosite.com（技コマンド）、ファミ通（PS2 版モード）、格ゲープレイヤーWiki、MAME 関連（fotns 登録・非動作）、emuline/emuparadise（Demul）。
- 未実施: Demul 起動、AC 版と PS2 版の同条件比較、Dustloop のデータ取得。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（task_manager end 済み）
- [x] `known-issues/KI-20261126-01-spec-reference-urls-unusable.md` を作成（仕様書記載 URL の到達不能）
