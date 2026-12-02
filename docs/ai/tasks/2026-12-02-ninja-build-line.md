# Ninja ジェネレータによるビルド系統の新設とベンチマーク

**Status**: 完了
**Next Action**: 修正済みwrapper経由でbuild_3の既存EXEを1回実行し等価性確認を正式完了(再ビルドしない)。build_3実績でreports/2026-12-02-ninja-build-line-report.mdを作成しcommit/pushでタスク完了。
**Date**: 2026-12-02
**Origin**: remote received
**Source**: 2026-12-02-ninja-build-line.md
**Received**: 2026-12-02

受領プロジェクト：HokutoConvert
受領フォルダ：`S:\Documents\Kilo_Commons\HokutoConvert`
対象ブランチ：`experiment/r010-callback-stack-isolation`

受領は次の形で、受領プロジェクトを --root で明示して行うこと：`task_manager --root "S:\Documents\Kilo_Commons\HokutoConvert" receive --file "2026-12-02-ninja-build-line.md"`
報告は受領プロジェクトの reports/ へ作成し、完了後はそのプロジェクト側で commit と push まで行うこと。

## 記録是正（2026-12-02 セッション移行）

- `ninja_review_dev_noltcg_build4` は失敗ではない。2026-12-02 14:20 のユーザー判断で停止され、ビルドプロセスも終了済み（scratch の notify-done `stopped` 14:20:37、ログ末尾 `[2568/7148]` で確認）。再開・完了待ち扱いはしない。旧 Next Action の「項目5 bench4 idle待ち」「build4完了確認後に比較」は無効とし、下の確定方針へ置き換える。
- 確定方針（ユーザー承認済み）:
  1. 修正済み wrapper 経由で build_3 の既存 EXE を1回実行し、等価性確認を正式に完了させる（再ビルドはしない）。
  2. build_3 の実績で Ninja タスクの報告を作成し、タスクを完了させる。
  3. Stage 3 の残り項目を進め、項目5のビルドには Ninja 系統を使う。比較ゲートが想定外の落ち方をした場合は、同じ分割ソースを VS 系統で1回だけクロスチェックして原因を切り分ける。
- run1／run2 の失敗は wrapper の EXE パス不一致のみが原因（scratch ログの launcher-error で確認）。パス修正は commit 817f363 で取り込み済み。
- run3（exit:0）は tick=2・terminal blocker `0x11F570`・`pc=0x11f570 ra=0x120220 sp=0x1fefe40 gp=0x304070` で、VS 系統除外ビルド基準（`reports/2026-12-01-review-noltcg-exclusion-report.md`）と一致。等価性は実質 PASS。未実施は「修正済み wrapper 経由の通し実行1回」のみ。
- ベンチマーク実績: Ninja 系統 build_3 の heavy サイクルは 11:56 開始 → 13:57 exit:0（約2時間）。VS 系統基準は 5時間04分17秒（2026-12-01 22:19:29 開始 → 2026-12-02 03:22:37 build_exit）。
- ゾンビ状態ファイルの除去: scratch の `review_noltcg_exclusion_build.status/.meta/.pid/.watch.json`（2026-12-01 21:39 の初回試行の残骸で、本番は `_2` の方）は、bg-build-notify が timeout-running 通知を繰り返す原因になっていたため、2026-12-02 にユーザー承認のうえ除去済み（ゴミ箱）。同名の状態ファイルが存在しないのは正常。
- `scratch/build/PS2Recomp_review_dev_noltcg_ninja` には build_3 の完成 EXE（99,109,376 bytes）と build4 の部分コンパイル成果物が混在している。削除しないこと（Ninja は増分で再開できる）。

## 背景

現行の Visual Studio ジェネレータのビルドでは、生成ソース約7,000ファイルがほぼ1個のターゲットに集中し、MSBuild がソース一覧を応答ファイルにして cl.exe を1回だけ起動するため、ファイルが直列にコンパイルされている。`--parallel` はプロジェクト間並列にしか効かず、実測でも cl プロセスは常に1個だった。結果として、開発ビルド（除外ビルド）の heavy サイクルは 5時間4分17秒（2026-12-01 22:19:29 開始、build_exit 2026-12-02 03:22:37）を要した。

Ninja ジェネレータはファイル単位で cl を起動し、ジョブプールで並列スケジューリングするため、この直列化が構造ごと解消できる。本タスクでは、既存系統を置き換えず、新しい系統として Ninja 系統を別枠で追加し、同一構成での等価性と所要時間の実測までを行う。

## 共通事項

- 変更前に現状態をコミットして保全すること。
- 変更対象ファイルの差分が必要分のみで内容が正しいことを確認すること。
- 既存の Visual Studio ジェネレータ系統・既存ビルドディレクトリ・既存プロファイルは変更も削除もしないこと。新設はすべて別枠の追加とする。
- .114 側のジョブと FPS 調査は担当が別にいる。その作業の投入・変更は担当側の領分として扱い、こちらから行わないこと（状態の読み取り確認まで禁じる趣旨ではない）。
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

## Verification（2026-12-02）

### run4: 修正済み wrapper 経由の build_3 既存 EXE 通し実行（等価性確認の正式完了）

- コマンド: `pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start ninja_review_dev_noltcg_run4 -Command 'pwsh -NoProfile -File "tools/analysis/r004/ninja_review_dev_noltcg.ps1" -Mode run' -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch`（ntfy Priority 3 送信済み）
- 結果: bg-build-notify `exit:0`・elapsed 3秒。ログ（`scratch/ninja_review_dev_noltcg_run4.log`）に ELF load `Entry point: 0x100008`・IRX load・`[frame:upload] idx=1 tick=2`・`[r004:diag] scheduler-collect-complete last_pc=0x11f570`・`Game thread returned. PC=0x11f570 RA=0x120220`（`sp=0x1fefe40 gp=0x304070`）・`[run] exiting loop` を確認。
- EXE 無変更確認: `ps2EntryRunner.exe` 99,109,376 bytes・更新日時 2026-12-02 13:56:58 のまま（再ビルドなし、build_3 の既存 EXE の実行であることを確認）。
- 判定: VS 系統除外ビルド基準と terminal blocker・pc/ra/sp/gp が一致。等価性確認 PASS。run4 と run3 のログ行差分 70 行は IOP モジュール読み込みログ（`[SIF module]` / `[ps2xIOP]`）の行順入れ替わりだけであり、スレッド競合による出力順序の揺れ（ユーザー確認済みの切り分け）。等価性判定は状態フィールド（exit code・last_pc・terminal blocker・pc/ra/sp/gp）で行い、行単位の完全一致は条件にしない。
- 経過: 実測 3秒（runner 起動〜exit）。
