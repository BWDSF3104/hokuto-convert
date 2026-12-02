# Ninja ジェネレータによるビルド系統の新設とベンチマーク

**Status**: 進行中（項目1保全コミット済み。項目2 Ninja configure wrapper確立済み。項目3 Ninja build tree構成済み。項目4 heavy build3 exit0/exe 99,109,376 bytes、run3 exit0でtick2 terminal blocker 0x11F570確認済み。項目5 bench4 idle待ち、項目6未）
**Next Action**: ninja_review_dev_noltcg_build4完了確認後にmetrics/log/exeを比較し、NTFY disabled dummy検証と報告 commit/pushをCommon_Operations側で進める。
**Date**: 2026-12-02
**Origin**: remote received
**Source**: 2026-12-02-ninja-build-line.md
**Received**: 2026-12-02

受領プロジェクト：HokutoConvert
受領フォルダ：`S:\Documents\Kilo_Commons\HokutoConvert`
対象ブランチ：`experiment/r010-callback-stack-isolation`

受領は次の形で、受領プロジェクトを --root で明示して行うこと：`task_manager --root "S:\Documents\Kilo_Commons\HokutoConvert" receive --file "2026-12-02-ninja-build-line.md"`
報告は受領プロジェクトの reports/ へ作成し、完了後はそのプロジェクト側で commit と push まで行うこと。

## 背景

現行の Visual Studio ジェネレータのビルドでは、生成ソース約7,000ファイルがほぼ1個のターゲットに集中し、MSBuild がソース一覧を応答ファイルにして cl.exe を1回だけ起動するため、ファイルが直列にコンパイルされている。`--parallel` はプロジェクト間並列にしか効かず、実測でも cl プロセスは常に1個だった。結果として、開発ビルド（除外ビルド）の heavy サイクルは 5時間4分17秒（2026-12-01 22:19:29 開始、build_exit 2026-12-02 03:22:37）を要した。

Ninja ジェネレータはファイル単位で cl を起動し、ジョブプールで並列スケジューリングするため、この直列化が構造ごと解消できる。本タスクでは、既存系統を置き換えず、新しい系統として Ninja 系統を別枠で追加し、同一構成での等価性と所要時間の実測までを行う。

## 共通事項

- 変更前に現状態をコミットして保全すること。
- 変更対象ファイルの差分が必要分のみで内容が正しいことを確認すること。
- 既存の Visual Studio ジェネレータ系統・既存ビルドディレクトリ・既存プロファイルは変更も削除もしないこと。新設はすべて別枠の追加とする。
- .114 側のジョブと FPS 系統には触れないこと。
- 構成（フラグ・定義）を現行開発ビルドと一致させられない場合は、フラグを黙って変えず、その旨を記録して止まること。

## 項目

### 1. 保全コミット

HokutoConvert の現状態を、対象を明示してステージしたコミットで保全する。Common_Operations 側にプロファイル追加等が必要になった場合も同様に、そちらで保全コミットを先に行う。

### 2. Ninja の用意と起動方法の確立

- Visual Studio Build Tools 同梱の ninja.exe の有無を確認し、あればそれを使う。無い場合は公式リリースを取得し、`S:\AppS\Ninja` へ配置する。
- Ninja は MSVC 環境（vcvars 相当）を初期化した状態で使う必要があるため、その前提を満たす起動方法（ラッパースクリプト等）を確立し、報告に使い方を残す。

### 3. Ninja 系統の新設

- 新しいビルドディレクトリ（例：`scratch/build/PS2Recomp_review_dev_noltcg_ninja`）に、現行開発ビルド（`scratch/build/PS2Recomp_review_dev_noltcg`）と同一のソース・同一の構成で Ninja 系統を構成する。単一構成ジェネレータのため、構成は CMAKE_BUILD_TYPE 等で明示し、LTO 無効（PS2X_ENABLE_LTO=OFF）、`/O2 /Ob2 /DNDEBUG`、`/INCREMENTAL:NO` などの現行フラグと一致させる。
- 並列数はメモリ使用量を見ながら調整し（例：-j 8〜12）、使った値を報告に残す。

### 4. 等価性の確認

- `ps2EntryRunner.exe` が生成されること。
- 起動プローブが通ること（ELF ロード、entry `0x100008`）。
- 挙動が現行開発ビルドの記録と一致すること：除外対象 `FUN_001cc430` の sentinel により vblank=2 で停止し、terminal blocker が `0x11F570` であること。差異があれば内容を記録する。

### 5. ベンチマーク

- `background_build_heavy.ps1` を使ってフルビルドを実行し、総所要時間とコンパイル相の所要を計測する。必要なら Common_Operations 側へは新しいプロファイルの追加のみを行い、既存プロファイルは変更しない。
- 計測中に、同時に動く cl プロセス数とピークメモリ使用量を記録する。
- Visual Studio 系統の実績（同一構成の除外ビルド：サイクル 5時間4分17秒）と比較する。

### 6. 報告

`reports/2026-12-02-ninja-build-line-report.md` に次を記録し、commit と push まで行うこと。

- 完了した件数／総数と、すべて完了したかどうか
- Ninja の配置場所と起動方法（ラッパーの使い方）
- 等価性確認の結果
- ベンチマーク結果（総所要・コンパイル相・同時 cl 数・ピークメモリ・並列数）と Visual Studio 系統との比較
- 先行タスク `2026-12-02-drivereview-stage3-split-compare` のビルドにこの Ninja 系統を使ってよいかどうかの所見（本採用の判断材料。本タスクでは既存系統の置き換えはしない）
