# DriveReview Stage 3 の立て直し：Ghidra境界の分割再生成と main 側との比較ゲート

**Status**: 進行中（項目1保全コミット済み(a8c2ca7)。項目2〜3完了(commit e7975ce)。項目4 grouping完了、combined grouped準備済み(scratch/recomp_ghidra_map_out_review_split_combined_giant_gaps_grouped・17グループ)。項目5〜6未）
**Next Action**: combined groupedをReview vendorへ適用し項目5をNinja系統ビルド＋main側diag127(vblank 30700)との比較ゲートで進める。比較ゲートが想定外の落ち方をした場合は同じ分割ソースをVS系統で1回だけクロスチェックして原因を切り分ける。その後項目6報告。
**Date**: 2026-12-02
**Origin**: remote received
**Source**: 2026-12-02-drivereview-stage3-split-compare.md
**Received**: 2026-12-02

受領プロジェクト：HokutoConvert
受領フォルダ：`S:\Documents\Kilo_Commons\HokutoConvert`
対象ブランチ：`experiment/r010-callback-stack-isolation`

受領は次の形で、受領プロジェクトを --root で明示して行うこと：`task_manager --root "S:\Documents\Kilo_Commons\HokutoConvert" receive --file "2026-12-02-drivereview-stage3-split-compare.md"`
報告は受領プロジェクトの reports/ へ作成し、完了後はそのプロジェクト側で commit と push まで行うこと。

## 記録是正・確定方針（2026-12-02 セッション移行）

- 項目5のビルドには Ninja 系統を使う（`scratch/build/PS2Recomp_review_dev_noltcg_ninja`）。比較ゲートが想定外の落ち方をした場合は、同じ分割ソースを VS 系統で1回だけクロスチェックして原因を切り分ける。
- Ninja 側の `ninja_review_dev_noltcg_build4` は 2026-12-02 14:20 のユーザー判断で停止された（失敗ではない・再開しない）。Ninja 系統のベンチマーク実績は build_3（exit:0・約2時間）を用いる。詳細は `docs/ai/tasks/2026-12-02-ninja-build-line.md` §「記録是正（2026-12-02 セッション移行）」。
- VS 系統除外ビルドのゾンビ状態ファイル（`review_noltcg_exclusion_build` の無印・2026-12-01 21:39 初回試行の残骸。本番は `_2`）はユーザー承認のうえ除去済み。同名の状態ファイルが存在しないのは正常。
- `scratch/build/PS2Recomp_review_dev_noltcg_ninja` は build_3 の完成 EXE と build4 の部分コンパイル成果物が混在。削除しない（Ninja は増分で再開できる）。

## 背景と根拠資料

DriveReview（R004 外部レビュー計画）の進捗を第三者解析で棚卸しした結果、Stage 1・Stage 2 は完了している一方、Stage 3（Ghidra 境界再生成＋隔離ビルド比較）は次の2点で止まっていることが分かった。

- Ghidra 関数境界の品質問題：`FUN_001cc430` が内部の関数開始 3,977 件を飲み込んだ 62MB の単一翻訳単位になっており、除外（sentinel 化）なしではビルドできない。除外した開発ビルドは起動直後 vblank=2 の `0x11F570` で停止し、main 側（diag127、vblank=30700）との比較が成立していない。また巨人関数の範囲 `0x1cc430..0x2900c7` 内には main 側の主要 blocker `0x1fb5f0` 等が含まれるため、除外のままでは Stage 3 の肝心の検証ができない。
- 検証ツールの不整合：`tools/r004/r004_harvest_run_targets.py` と `tools/r004/audit_register_symbols.py` は `ps2_recompiled_functions_part_*.cpp` と `sub_` しか読み込めず、FUN_*.cpp 群を走査すると常に対象 0 件・PASS になる。前回報告（`reports/2026-12-01-review-noltcg-exclusion-report.md`）の「`0x11F570` は review generated 内に未生成」という記述は、この制約の下での出力であり、実態の証明になっていない。

解析の全文は同梱ファイル `drivereview-antigravity-analysis-2026-12-02.md`（このタスクファイルと同じ置き場所にある）を根拠資料として参照すること。プロジェクト内の根拠は `docs/ai/decisions/` の 2026-12-01 付 review 関連ドキュメントと `docs/ai/reference/r004-dispatch-candidate-loop.md`、`docs/ai/backlog.md`。

## 共通事項

- 変更前に現状態をコミットして保全すること。
- 変更対象ファイルの差分が必要分のみで内容が正しいことを確認すること。
- .114 側のジョブと FPS 調査は担当が別にいる。その作業の投入・変更は担当側の領分として扱い、こちらから行わないこと（状態の読み取り確認まで禁じる趣旨ではない）。開発ビルドの結果を FPS 比較・性能評価に使わないことは維持する。
- 用語は `docs/ai/decisions/2026-12-01-drive-review-terminology.md` の呼称分離（DriveReview と GhidraRebuild）に従うこと。

## 項目

### 1. 保全コミット

HokutoConvert の現状態を、対象を明示してステージしたコミットで保全する。

### 2. 状態記録の是正

`docs/ai/current-task.tsv` と、DriveReview に関係するタスク文書冒頭の Status が diag122/123 時点の記述で止まっているため、現状に合わせて更新する。現状とは：diag117〜diag127 の単体候補 apply はすべて完了済み、diag127 で候補ループの飽和が判定済み、`0x1fb5f0` の単体 apply は実施しないことが決定済み、Stage 3 は GhidraRebuild の境界品質と検証ツール不整合で停止中、であること。

### 3. harvest／audit の FUN_*.cpp 対応と 0x11F570 の実態確定

- `r004_harvest_run_targets.py` と `audit_register_symbols.py` が FUN_*.cpp 群（grouping 適用前後を含む）を正しく走査できるように直す。従来形式（`ps2_recompiled_functions_part_*.cpp`、`sub_`）への後方互換は保つこと。
- 直したツールで `scratch/vendor_review` を走査し、`0x11F570` が生成されているか・登録されているかを確定する。前回報告の「未生成」記述が正しかったかどうかを、確定結果とともに報告へ明記する。

### 4. Ghidra 境界の前処理と GhidraRebuild の再生成

- `ghidra_functions.csv` の重複境界（重複 5 件・巨大 4 件）を前処理し、特に `FUN_001cc430`（`0x1cc430..0x2900c7`、`starts_inside=3,977`）を内部開始点に基づく非重複区間へ分割した CSV を作成する。
- 分割した CSV から、`tools/r004/pipeline/r004_group_review_split_functions.py` の grouping を適用して GhidraRebuild を再生成する。`FUN_001cc430` は除外（sentinel 化）せず、分割した実体としてビルド対象に含めること。
- 分割後もビルド不能な部分が残る場合は、その部分の特定と記録までを行い、未分割の巨大ソース自体のコンパイル再試行を繰り返さないこと。

### 5. 開発ビルドと比較ゲート

- 再生成した GhidraRebuild を、開発ビルド系統（非LTCG。前回の `scratch/build/PS2Recomp_review_dev_noltcg` と同じ分離方法）で、`background_build_heavy.ps1` を使ってビルドする。
- EXE が生成できたら runner を実行し、main 側 diag127（到達 vblank=30700、terminal blocker `0x1fb5f0`）との比較ゲートを実施する。確認項目：到達 vblank、terminal blocker、state hash の DETERMINISTIC、heap margin の非悪化、画面確認。`0x11F570` を突破できるか、`0x1fb5f0` へ到達できるかを明示すること。
- Stage 3 の成否判定と、Stage 4 または別方式（共通 PC 解決機構・全実行領域エントリー網羅生成など）への移行要否についての所見を報告に含めること。

### 6. 報告

`reports/2026-12-02-drivereview-stage3-split-compare-report.md` に次を記録し、commit と push まで行うこと。

- 完了した件数／総数と、すべて完了したかどうか
- 各項目の結果（項目3は 0x11F570 の確定結果と前回記述の正否、項目5はゲート結果と Stage 3 の成否判定・移行所見）
- ビルド所要時間（heavy サイクルの停止／復帰時刻と所要を含む）
