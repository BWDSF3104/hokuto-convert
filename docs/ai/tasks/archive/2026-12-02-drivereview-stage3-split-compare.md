# DriveReview Stage 3 の立て直し：Ghidra境界の分割再生成と main 側との比較ゲート

**Status**: 完了
**Next Action**: ユーザーの継続可否判定待ち(指示により次の壁の追跡はしない)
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
- Ninja 側の `ninja_review_dev_noltcg_build4` は 2026-12-02 14:20 のユーザー判断で停止された（失敗ではない・再開しない）。Ninja 系統のベンチマーク実績は build_3（exit:0・約2時間）を用いる。詳細は `docs/ai/tasks/archive/2026-12-02-ninja-build-line.md` §「記録是正（2026-12-02 セッション移行）」。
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

## 項目5 進捗記録（2026-12-02）

### combined grouped の Review vendor 適用

- dry run: `python tools/r004/pipeline/r004_apply_grouped_review_generated.py --grouped-dir scratch\recomp_ghidra_map_out_review_split_combined_giant_gaps_grouped --report scratch\r004_review_combined_group_vendor_apply_dry.txt` → grouped_parts=17・old_cpp_files=7022（うち FUN_ 6843）・register_functions.cpp なし（present 形式）。
- 本適用（同一 script に `--apply -backup-dir scratch\old_vendor\vendor_review_pre_combined_grouped`）: 報告 `scratch\r004_review_combined_group_vendor_apply.txt`。適用後 `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated` は part 17 本・FUN_ 0 本。旧 7022 本は backup へ退避（復元可能）。
  - 補足（2026-12-02 15:2x 再確認）: apply コマンドが2回実行される痕跡がある（backup 内 7039 件 = 旧 7022 + part 17 の重複写し。報告ファイルは2回目の走査値 old_fun=0/old_part=17 で上書き済み）。初回適用直前の状態は dry 報告（15:22:07・old_fun_files=6843/old_cpp_files=7022/old_part_files=0）が証跡。最終状態（vendor=part17・FUN 0・旧ファイルは backup に完全退避）は意図どおりで data 損失なし。
- 内容照合（適用前に確認）: combined 入力 10008 ブロックは entry 31・thunk 74・syscall wrapper 群を含む（grouped parts 側にも該当コードが入り欠落なし）。`FUN_001cc430` は分割実体（split/gap 系 2218 ファイル、うち先頭ブロック `FUN_001cc430_0x1cc430.cpp` は `0x1cc430 - 0x1cc43f` の実コードで sentinel ではない）。main 側 blocker 領域 0x1fb510/0x1fb5f0 の参照が `ps2_recompiled_functions_part_006.cpp` に 8 箇所存在。sentinel（旧 vendor の 2433 bytes 版）は grouped に引き継いでいない。

### heavy ビルド起動（Ninja 系統）

- slug `review_combined_grouped_ninja_build_1`（`background_build_heavy.ps1` 起動・pid 19144・worker_task=Kilo-Background-Build-Heavy-Worker）。コマンド: `pwsh -NoProfile -File tools/analysis/r004/ninja_review_dev_noltcg.ps1 -Mode build -Parallel 8`（build tree は build_3 完成 EXE 99,109,376 bytes/13:56:58 と build4 部分 obj を保持した増分状態。grouped 17 obj の再コンパイル＋link が主な作業になる見込み）。
- metrics sampler 並走: `tools/analysis/r004/sample_build_processes.ps1`（background_process pid 4028・10秒間隔・上限3時間・build status の exit: 検知で自動終了）→ `scratch/review_combined_grouped_ninja_build_1_metrics.csv`（同時 cl 数・ピークメモリを今回の本番実績として取得）。
- 完了後の次ステップ: runner 実行 → main 側 diag127（到達 vblank=30700・terminal 0x1fb510）との比較ゲート。確認項目: `0x11F570` 突破有無、`0x1fb5f0` 以上への到達、state hash の DETERMINISTIC、heap margin の非悪化、画面確認。ゲートが想定外の落ち方をした場合は同じ分割ソースを VS 系統で1回だけクロスチェックする。

### build_1 link 失敗と原因（2026-12-02 16:0x）

- `review_combined_grouped_ninja_build_1`: elapsed 28分07秒。grouped 17 obj（unity 含む）は全てコンパイル成功、link のみ失敗。未解決外部シンボルは `FUN_0026d860_0x26d860` の1件だけ（`unity_0_cxx.cxx.obj` の `GeneratedFunctionTableInitializer` から参照）→ LNK2019 → LNK1120。
- 監視側の誤報告: wrapper は `command failed with exit 1` で throw したが、heavy script の log 末尾は `build_exit=0` を記録し bg-build-notify も `exit:0`（成功）で通知した。実完了判定は通知だけでなくログ末尾（`LNK` / `ninja: build stopped`）と成果物 mtime/size の併用が必要 → `known-issues/KI-20261202-19` へ記録。
- 成果物: link 失敗で `scratch/build/PS2Recomp_review_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`（build_3 の 99,109,376 bytes）は消失。build tree の部分 obj は保持（削除しない）。
- 原因: combined 入力に頭区間の欠落がある。`scratch/recomp_ghidra_map_out_review_split_combined_giant_gaps` の `FUN_0026d860_*` は `0x26d87c` 開始の gap ファイルのみで、`FUN_0026d860_0x26d860`（entry 0x26d860 の定義ファイル）が存在しない。dense table `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp` の `[374294] = FUN_0026d860_0x26d860; // 0x26d860` は今回の適用で再生成されず元生成参照のまま → シンボル未定義で link 失敗。
- 頭区間のGuest意味（backup の巨大関数 `FUN_0026d860_0x26d860.cpp` 11,245,729 bytes・`Address: 0x26d860 - 0x28fc37`・switch dispatch から実読: `label_26d860`〜`label_26d87c`）: `swc1 $f12,0xC8($a0)` @0x26d860 → `j func_28FC30` @0x26d864（delay `swc1 $f13,0xCC($a0)` @0x26d868）→ nop @0x26d86c → `lui $v0,0x2F` @0x26d870 → `jr $ra` @0x26d874（delay `addiu $v0,$v0,0x51E8` @0x26d878）。`FUN_0026d800_0x26d800` は `0x26d800 - 0x26d85f` までしか覆わず、0x26d860 以降の頭区間を覆うファイルは combined に無い。
- オーバーレイ修正（今回の検証用・実施済み): backup の `FUN_0026d860_0x26d860.cpp`（11,245,729 bytes・switch 巨大 body）を vendor generated へそのまま復元（18 本目）。gap body は未登録のまま → 0x26d860-0x28fc37 領域は旧 switch 巨大 semantics で動作する。比較ゲート解釈ではこの領域を「分割 body 未反映・旧 semantics 保持」と明示する。
- 恒久課題: combined 生成パイプラインの頭区間欠落修正と、分割 body 対応の `register_functions.cpp` 再生成（split境界に基づく table 再構築）が本採用品質の前提 → backlog へ記録。

### build_2 起動（head 復元後）

- slug `review_combined_grouped_ninja_build_2`（`background_build_heavy.ps1`・pid 18688・16:19:51 起動）。コマンドは build_1 と同一（`pwsh -NoProfile -File tools/analysis/r004/ninja_review_dev_noltcg.ps1 -Mode build -Parallel 8`）。CMake `CONFIGURE_DEPENDS` glob が復元 head を拾い、head 1 obj 追加コンパイル＋再 link の増分ビルドになる見込み。
- metrics sampler 再設定: background_process pid 18208 → `scratch/review_combined_grouped_ninja_build_2_metrics.csv`（build_1 / build_4 の旧 sampler は停止済み）。build_1 実績: 同時 cl ピーク 8・cl 合計ピーク 5050.1 MB・単一 cl ピーク 1405.4 MB。

### build_2 完了（16:32・link 解消）

- `review_combined_grouped_ninja_build_2`: `exit:0` / elapsed 13分52秒（idle_wait 含む）。ログ末尾確認済み: `[0/4] Re-checking globbed directories` → `[1/4] Linking CXX executable ps2EntryRunner.exe` → `build_exit=0`。`Building CXX` 0行・`LNK` / `ninja: build stopped` 0行。
- head obj は再コンパイル不要だった: obj `FUN_0026d860_0x26d860.cpp.obj` 19,805,027 bytes @ 2026-12-02 13:11:14（build_3 時代のコンパイル残存）。復元した source は Copy-Item が元の LastWriteTime を保持（2026-12-01 09:44:14）→ ninja は up-to-date 判定。build_1 で link 失敗した理由は source 削除で glob 計画から head ターゲットが落ち link 入力から外れたことで、obj 自体は build tree に残っていた。
- EXE: `ps2EntryRunner.exe` 70,149,632 bytes @ 16:32:42（build_3 の全 vendor 7022 本時 99,109,376 bytes に対し、source 18 本（part 17 + head 1）化で縮小。head switch 巨大 body 含む）。
- metrics csv: cl 0（コンパイル無し）で peak 0。
- runner 起動: `review_combined_grouped_ninja_run1`（`background_build.ps1`・wrapper `-Mode run`）。判定基準（diag127 比較ゲート）: `0x11F570` 突破有無 / `0x1fb5f0` 以上到達 / state hash DETERMINISTIC / heap margin 非悪化 / 画面確認。0x26d860-0x28fc37 は head switch 巨大 body の旧 semantics 保持、dense table の巨大内部 pc エントリは head 関数参照のまま（table 未再生成）である点を解釈に反映する。

### run1 結果（2026-12-02 16:38・terminal 0x11f570）

- `review_combined_grouped_ninja_run1`: exit:0 / elapsed 3秒（diagnostic stop・クラッシュなし）。terminal は build_3 時代 run3/run4 と同じ `0x11F570` missing-target（`source=0x11f620 target=0x11f570`→ self-jump ループ）。missing-target 2件・scheduler reports=1（候補は `0x11f570` の1件だけ）。
- 進行確認: trace に `0x26da70 → 0x26de40 → 0x28fe60 → 0x26d860 → 0x26d800 → 0x26d7d0 → 0x26d880 → 0x290090 → 0x28ff30 → 0x29b020 → 0x28fe50 → 0x28fff0 → 0x120210 → 0x11f620` の巨大領域執行が現れ、head switch body 経由で起動チェーン（heap init 0x123054 → 0x11eb30 → 0x11a700 系）が通っている。0x11f620 の j 先 `0x11f570`（request init・a0=0x1700000）が table 未登録のため停止。
- heap summary: allocCount=0 / allocFailCount=0 / callbackTop=0x1fdc000（停止点が early で heap 確保前。build_3 時代と同一）。state hash サンプルは run4/run1 とも vblank100 前に終了のため 0 件（`r011_state_hash_compare` は hashes=0・比較不能。state hash ゲートは deeper progress まで N/A）。
- candidate: `0x0011F570 registered=False range=0x0011F570-0x0011F61F code_loc=True func_start=True case=True label=True verdict=REGISTER_FUNC_START confirmed_by_runtime_target=True hits=3`（`scratch/r004_candidates_review_combined_grouped_run1.txt`）。body `FUN_0011f570_0x11f570`（entry switch case 0x11f570/0x11f594/0x11f5ac/0x11f5cc/0x11f5d8/0x11f5e4/0x11f5f4/0x11f60c 持ち）が part_000 に実在。table は `[32078]=0x11f540`・`[32086]=0x11f560` まで登録で `[32090]`(0x11f570) 未登録。

### 恒久スクリプト修正（audit / apply の review ツリー対応）

- 初回 audit FAIL は誤診だった: `audit_register_symbols.py` の既定が main vendor（`scratch\vendor`）で、`r004_apply_dispatch_entries_v2.py` は main 固定パス + `sub_` 名 frontmatch（review 生成は `FUN_` 名）。audit 側は `--generated-dir` / `--register` で review ツリーを指定可能と確認。
- apply 脚本を修正（git 追跡・既定挙動不変）: `--gen-dir` / `--register` 追加、`header_re` / `reg_anchor_re` を `(?:sub_|FUN_)` 対応（entry group 修正）。
- 適用: `apply --gen-dir scratch\vendor_review\...\generated --register scratch\vendor_review\...\register_functions.cpp --apply` → `APPLIED: 0 generated edits, 1 register lines`。新規 line `[32090] = FUN_0011f570_0x11f570; // 0x11f570`（register_functions.cpp:234447）。post-audit（review ツリー指定）`verdict=PASS total_problems=0`。16 件の SKIP 行は part 走査反復による同一候補の「instruction comment なし」で実害なし（candidates_applied=1）。
- 意味判断: `0x11f570` は guest 実 entry point（request init・初期化順序 `0x1230ec` 相当）で専用 switch body が解決先。`FUN_0011f540`（`0x11f540-0x11f56b`）とは range 重複なし。main 側 candidate chain でも通過済みの同一地址。

### build_3 起動（registration 反映）

- slug `review_combined_grouped_ninja_build_3`（heavy・pid 15408・16:4x 起動）。`register_functions.cpp` 変更の反映は unity_0 再コンパイル＋link のみ（head body 変更なし）。sampler pid 4076 → `scratch/review_combined_grouped_ninja_build_3_metrics.csv`。
- 次 run: `review_combined_grouped_ninja_run2` → `0x11F570` 突破確認 → 次の blocker の harvest / evidence / apply を 1 候補ずつ繰り返す（review candidate loop）。`0x1fb5f0` 到達まで同ループ。

### build_3 失敗と apply 脚本欠陥（2026-12-02 16:47）

- `review_combined_grouped_ninja_build_3` は失敗（elapsed 4分01秒・`ninja: build stopped`・wrapper exit 1）。notify はまた `exit:0` を報告（KI-20261202-19 再発 2 件目）。実エラーは unity_0 コンパイル: `register_functions.cpp(234447)` の C4430（型指定子無し）/ C2369（`g_ps2RecompiledFunctionTable` 再定義・添字違い）/ C2065（`FUN_0011f570_0x11f570` 未定義）。
- 欠陥1: apply 脚本の register 行アンカーは「同一シンボルの既存 line」が無ければ EOF（`len(reg_lines)-1`）に挿入した。`register_functions.cpp` の代入文群は `namespace { struct GeneratedFunctionTableInitializer { GeneratedFunctionTableInitializer() {...} }; ... }` の中にあり（10 行目に配列定義、234443-234446 で閉じる）、EOF 挿入はブロック外 → compile 失敗。候補シンボルは table 未登録（= 登録目的そのもの）なので必ず EOF アンカーになっていた。
- 欠陥2: review 側 `ps2_recompiled_functions.h` の prototype は 6842 本で `FUN_0011f570_0x11f570` が欠落していた（元生成が table 入口を持たなかった関数と一致）。宣言なしの table 参照は C2065。
- 恒久修正（`tools/r004/pipeline/r004_apply_dispatch_entries_v2.py`）: (1) table 挿入を slot 順の直前 line アンカーへ変更（initializer 内・index 順が保証され EOF 挿入がなくなる）。(2) `--decl-header`（既定 main vendor 側 include）による prototype 自動注入と dry 表示 `planned new prototypes` を追加。review ツリーでは `--gen-dir / --register / --decl-header` を必ず明示する。
- 手動修復（scratch・git 外）: `register_functions.cpp` の `[32086]` 行直後へ `[32090] = FUN_0011f570_0x11f570; // 0x11f570` を挿入、EOF の誤挿入行を削除。review 側 header へ prototype 1 本追加（`FUN_0011f540` の直後）。
- 混入と掃除: 修正 apply の検証実行で `--decl-header` 未指定だったため main vendor header（`scratch/vendor/PS2Recomp/ps2xRuntime/include/ps2_recompiled_functions.h:505`）に prototype 1 行が注入された。即削除（main header は sub_ 系 5583 prototype のみへ復旧）。main vendor ソースツリーへの review 名混入は禁止事項として今後の運用に反映。
- 再検証: 同一 candidate での apply 再実行は `0 generated edits / 0 register lines`（table 冪等確認）、post-audit `verdict=PASS total_problems=0`、`[32090]` count 1。
- build_4 起動: slug `review_combined_grouped_ninja_build_4`（heavy・pid 16804・16:5x）。sampler pid 5140 → `scratch/review_combined_grouped_ninja_build_4_metrics.csv`。unity_0 再コンパイル＋link のみ。

### build_4 完了（2026-12-02 17:50・registration 反映成功）

- `review_combined_grouped_ninja_build_4`: `exit:0` / elapsed 56分23秒。ログ検証: 22 ステップ完走（`[21/22] Linking ps2EntryRunner.exe`）、`error` マッチは `strata_stop` の空 `error=` 1 行のみ、`LNK` / `ninja: build stopped` / `command failed` 無し。EXE 70,154,752 bytes @ 17:50:34（build_2 比 +5,120 bytes = table line 1 追加相当）。
- 再コンパイル範囲: prototype header（`ps2_recompiled_functions.h`）変更で part 17 本 + head + unity_0 が全て再コンパイルされ 56分23秒 になった（build_2 の 13分52秒 は link のみ）。sampler 実測: 同時 cl 8・単一 cl ピーク 25,279 MB（総計も 25,279 MB）— part/head の `/O2` 再コンパイルで 1 プロセスが 25 GB 級に膨らむ。次回 build 報告のメモリ実測として扱う。
- run2 起動: `review_combined_grouped_ninja_run2`（pid 17768・wrapper `-Mode run`・ntfy 画面確認依頼送信済み）。`0x11F570` 突破有無と次 blocker を確認する。

### run2 結果: 0x11F570 突破 → 0x2900c0 head 自己ループで停止（2026-12-02 18:1x-18:17）

- `0x11F570` 突破を確認（missing-target 0 件・run1 では 2 件）。tick 5160〜27840 で `pc=0x2900c0` 一定（ra=`0x1cab54` 不変、`dma=1 gif=1 activeThreads=2`）。ユーザー画面確認「何も映らない」。ループ有意性無しと判断し 18:17 手动停止（state=stopped・ack済み）。
- 原因解析（main 側通常クラッシュ調査 source との比較で確定、正典: `decisions/2026-12-02-review-giant-head-selfloop-table-reattachment.md`）: review table `[409646] = FUN_001cc430_0x1cc430; // 0x2900c0` が switch 無し head（16 bytes・末尾 `j func_2900C0`）を指し、head 末尾 dispatch → 同一 head へ循環。main 側は同一 slot が `sub_002900B0_0x2900b0`（`case 0x2900c0u` + `jr $ra` 実 body）で進行（diag127 tick5040: gif=5586 activeThreads=4）。guest 実コード 0x2900c0 は `jr $ra`（巨大 end 0x2900c7 の関数終端）、caller 0x1cab4c `jal func_2900C0`。head ループは每反復 `sw $v0,-0x7BB4($gp)`（0x2FC4BC）で record manager 領域を汚染。
- 修正実施: `[409644..409647]`（0x2900b8/0x2900bc/0x2900c0/0x2900c4）を `FUN_001cc430_gap_0x2900b8_0x2900b8`（`0x2900b8-0x2900c7`・`case 0x2900c0u: goto label_2900c0` + `label_2900c0: jr $ra`）へ行置換。prototype 6380 行目へ注入。post-audit PASS。candidate: `scratch/r004_candidates_review_combined_grouped_loopfix1.txt`（verdict=REGISTER_BLOCK_ENTRY・source=runtime_tick_loop_analysis）。
- 脚本修正 2 件目（恒久）: apply のシンボル regex が gap 名（`_gap_` を含む）に不一致で plan 空・prototype 0 報告 → `[0-9A-Za-z_]+` 系へ修正し prototype 1 注入を実測。
- 段階所見: `0x11F570` 突破は Stage3 項目5の初成果（request init 実行・巨大領域执行・起動チェーン到達）。画面空白の原因は分割 body と table 不整合の系統問題の runtime 実証であり、単点修正の当面運用と table 再生成の恒久解を decisions へ分離記録。
- build_5 起動: slug `review_combined_grouped_ninja_build_5`（heavy・pid 9864）。header 変更で generated 18 本 + unity_0 再コンパイル見込み（~56分）。sampler pid 2608。完了後 run3 で `0x2900c0` 通過確認。

### build_5 完了・run3 起動（2026-12-02 19:24-19:29）

- `review_combined_grouped_ninja_build_5`: `exit:0` / elapsed 56分台。ログ検証済み: 22 ステップ完走（`[21/22] Linking`）、`error` マッチは `strata_stop` の空 `error=` 1 行のみ、`LNK` / `ninja: build stopped` / `command failed` 0 行。EXE 70,154,752 bytes @ 19:23:54（build_4 と同一サイズ = table 参照差し替え・prototype 追加はサイズ差になりにくい変更）。
- 再コンパイル範囲: header prototype 1 行追加で unity_0 + generated 18 本が全て再コンパイル（build_4 と同型・56分）。
- run3 起動: `review_combined_grouped_ninja_run3`（pid 14004・wrapper `-Mode run`）。ntfy 画面確認依頼送信済み。確認項目: `0x2900c0` 通過、`[run:tick]` pc 一定（ループ検出）有無、missing-target 候補、画面変化。

### run3 結果（0x2900c0 通過確認 → 次止点 0x27e7f8）

- `[run:tick]` は `pc=0x2900c0 ↔ 0x27e7f8` の振動（ra=`0x27e7f8` 一定・`activeThreads=4`・tick 9120 まで進行・missing-target 0 件）。gap 化した `0x2900c0`（`jr $ra`）が実行され復帰先 `0x27e7f8` へ戻る循環。run2 の activeThreads=2 から進行している。
- 次止点 `0x27e7f8` の table 参照は `[391676] = FUN_001cc430_0x1cc430; // 0x27e7f8`（head 参照のまま。main 側同一 slot は `sub_0027E7D0_0x27e7d0`）。guest 断片: `// 0x27e7f4: 0x240403e8 addiu $a0, 0x3E8 (Delay Slot)`（part_013:97430・0x27e7f0 の jal 相当）。`dma=1 gif=1` のまま変化なし。
- run3 は tick 27840 手前で手动停止 + ack。原因解析は R013 採取装置（下記）で実測するまで head 参照循環と実待機の切り分けを確定扱いしない。

### R013 run 採取装置（ユーザー決定 2026-12-02・実装ゲート通過）

- 決定正典: `docs/ai/decisions/2026-12-02-review-runtime-stall-capture-device.md`（perf 計測・停滞検出+full state dump・2 回比較・0x27e7f8 正体特定・target vblank 高速フォワードの 5 手順。変更は review コピー `scratch/vendor_review/PS2Recomp/ps2xRuntime` のみ・`ps2_runtime.cpp` 実装）。

### run4_perf 計測（R013 手順1・2026-12-02 19:45-19:56）

- 起動: `docs/ai/tmp/r013_run_perf.ps1` 経由（`PS2X_PERF_LOG=1`）。`background_build.ps1` の `-Command` 内直接 `$env:` 代入は引用崩壊で 2 回失敗（`launcher-error: 用語 '=1'`）→ スクラッチスクリプト化で解決（gitignore 対象）。
- ループ進入は `tick=120`（壁時計 ~2 秒・vblank 到達前）: `pc=0x27e7f8/0x2900c0` 振動・ra=`0x27e7f8`・sp=`0x1feff70`・activeThreads=4・`dma=1 gif=1 gsw=0 vif=0` が tick 1800+ まで固定。`dispfb1=0x1400`（main diag127 tick5040 は `0x80000001400`）。
- vblank は進行し続けている: `[callback-stack:*] GsCallback seq=253-258 pc=0x297fe0 ra=0x0 sp=0x1fdfff0 a0=vblank 数(0xdb-0xe0)`。perf: `vsync 230→424`・`guest_vps=4.6-7.4`（host_fps 60）・`black_frames=23-37`/5s・`last_black(tick=<vsync> dispfbp=0x0 srcfbp=0x0)`・audio_rate 3685-5938・underruns +9-14/窓。
- 解釈（確度明示）: グローバル停止ではない（vblank callback 0x297fe0 は毎 vblank 実行）。EE main thread の 0x27e7f8↔0x2900c0 循環内で DMA/GIF/GS 書込/VIF 書込が 1 回も増加せず（gsw=0・vif=0・dispfbp=0x0）、表示リストが一度も提出されない = 画面全面 black（ユーザー確認と一致）。R013 の停滞判定（DMA/GIF/GS/VIF の 4 カウンタ、vblank は ring 記録のみ）はこの実測と整合。
- 監視異常（KI-20261202-19 系の運用注意）: `background_build.ps1 stop` が `state=not-running pid=` と報告して actual kill せず、`ack` は ledger 消失（neither .meta nor .status exists）。notify は `state: lost` / elapsed 1分24秒 だったが pid 18876（wrapper pwsh）と 17952（ps2EntryRunner.exe）は生存し log 書込み継続中だった。`Get-CimInstance Win32_Process` で command line を確認後 `Stop-Process`（17952→18876 順）で手动停止、残プロセス 0・log 停止（239,385 bytes @ 19:56:07）を確認。通知受信済みなので ack 不要。EXE ロック解除 → build_6 投入可。

### build_6 完了（R013 装置コンパイル・2026-12-02 20:01）

- `review_combined_grouped_ninja_build_6`: `exit:0` / elapsed 3分2秒（idle_wait・strata stop/restore 含む）。ログ検証: `[1/4] Building CXX ps2_runtime.cpp.obj` → `[2/4] Linking ps2_runtime.lib` → `[3/4] Linking ps2EntryRunner.exe` → `build_exit=0`。`LNK` / `ninja: build stopped` / `command failed` 0 行。R013 装置コードはコンパイル成功。
- 増分実測（実行環境のみ変更）: ninja 4 ステップ・sampler 実測 cl 1 プロセス（単一 234.2 MB）・稼働区間 20:00:20→20:00:50。generated 18 本の header 変更時 56 分に対し runtime 単体変更はけた違いに短い（実測 1 obj + link 2）。
- 注意 1 件: `ps2_runtime.cpp(3054)` の warning C4819（コードページ 932 で表示不可の文字を含む=追加 R013 部の日本語コメントが原因候補。影響はコメントのみと判断）。正式 patch 化時には Unicode(BOM) 化を検討。
- EXE: `ps2EntryRunner.exe` 70,171,136 bytes @ 20:00:43（build_5 の 70,154,752 比 +16,384 = R013 コード部）。

### capture run a 起動（R013 手順2・2026-12-02 20:0x）

- 起動 script: `docs/ai/tmp/r013_run_capture.ps1`（`PS2X_R013_STALL_DUMP=1`・`STALL_SAMPLES=20`・`STALL_SAMPLE_TICKS=120`・`-DumpDir` 引数）。slug `review_combined_grouped_ninja_run5_capture_a`（pid 6352・dump 先 `scratch/r013_stall_dump_a`）。ntfy 送信済み。停滞 20 サンプル継続で full state dump + requestStop による自動終了を見込む。

### capture a/b 結果・ダンプ diff（R013 手順2〜3 完了・2026-12-02 20:04-20:07）

- capture a: `exit:0` / 46秒。`[r013:capture] reason=stall vblank=214 elapsed_s=42.09 dir=scratch/r013_stall_dump_a` → dump 9 件生成（rdram.bin 33,554,432・iop_ram.bin 2,097,152・ee_context・gp_watch・scheduler・gs_registers・iop_state・meta・tick_ring）→ requestStop で自動終了（`Game thread returned.`・`[run] exiting loop`）。capture b: 45秒 / `vblank=201` → `r013_stall_dump_b`（両 run 通知受信済み・ack 済み相当）。
- ダンプ分析（a）: gp_watch `3088d4=3088d8=0x1700000`（request 記録済み）・`2fc4bc=0x1`（巨大 head delay slot `sw $v0,1` の毎反復書き込み痕跡）・`2fc4c0=0x0`。dlmalloc `2c7ed8=0xc top=0x90d168 top_size=0x1e98`・sbrk `2c4b0c=0x90f000`。scheduler: thread1 pc=0x27e7f8（wait=0・spin）、thread2・3・4 は semaphore 4/9/14 で wait=2（pc=0x1027a8 SleepThread 系・entry=0x2984a0/0x29daf0/0x29d7b0）。iop_state: `loaded_modules=11 iop_threads=13 rpc_servers=7`（MCSERV・dbcman・libsd active=0・reported_version=784）→ IOP はモジュール/RPC サーバ起動済み。
- diff（`docs/ai/tmp/r013_diff_dumps.py`）: **ee_context.txt・gp_watch.txt は完全一致（sha256 同一）**、tick_ring は 21 サンプルすべて dma/gif/gsw/vif/threads・sp・ra 同一で vblank フェーズのみ差。差は timing フィールド（ee_cycle・vblank・csr=0x0↔0x2000・emulator_cycles）と rdram/iop_ram の timing 依存部のみ → 停滞状態は決定論的・レース不明なし（再現性 PASS）。
- 正体特定（手順4・確定的根拠）: 0x27e7f8 は待機ではなく **table head 誤参照による spin**。loop 本体 `FUN_0027e7d0`（0x27e7d0-0x27e803・part_013:97376）= `jal 0x27EA10` → `jal 0x27E8A0` → `jal 0x29D9B0` → `jal 0x1037D8`（delay `addiu $a0,0x3E8`=DelayThread(1000μs)）→ `label_27e7f8: ld $ra; jr $ra`。entry slot `[391666]` と jal 先 `[391718]/[391810]/[423530]/[3572]`（0x27e8a0・0x27ea10・0x29d9b0・0x1037d8）はすべて正しい registration 済み（0x27e8a0/0x27ea10 は guest 実コードの 8 byte `jr $ra` stub）。**landing `[391676] // 0x27e7f8` だけ head 参照** → DelayThread 復帰毎に head 実行 → `j 0x2900c0` → gap `jr $ra`（ra=0x27e7f8 不変）→ 0x27e7f8 dispatch → head… の無限循環（0x2900c0 と同型の fan-in 誤参照）。main thread は DelayThread(1000μs) を繰り返すだけで calling 先が進行せず gsw/vif=0 → black。threads 2-4 の semaphore 待機は次の層（rpc_servers=7・active=0）。
- 修正実施: candidate `scratch/r004_candidates_review_combined_grouped_loopfix2.txt`（verdict=REGISTER_BLOCK_ENTRY・source=r013_stall_capture_loop_analysis）→ `[391676] = FUN_0027e7d0_0x27e7d0; // 0x27e7f8` 再付着。apply は既存 head 行を置換せず直前に挿入するため重複行（210359）を manual 削除（apply 脚本の恒久改善候補: 同一 slot の head 参照置換）。post-audit は `RANGE_OVERLAP` 1 件（巨大 overlay と split body の領域重複）→ 受理判断を `decisions/2026-12-02-giant-overlay-range-overlap-handling.md` に記録（landing 命令は巨大 body:166554 と split body で同一と実測照合済み）。loopfix1 再 audit は PASS（0x2900c0 は巨大 range 外）。
- build_7 起動: slug `review_combined_grouped_ninja_build_7`（heavy・table line 1 行変更のみ → unity_0 再コンパイル + link の見込み）。完了後 run7 で `0x27e7f8` 通過と次 loop を確認（R004 candidate loop 継続）。

### 方針転換（ユーザー指示 2026-12-02 20:18）: review table 再生成ゲートへ

- per-entry 追跡を終了。`register_functions.cpp` を body 宣言（`// Address: lo - hi`）の包含関係だけで再生成し、巨大領域内部 entry の head 参照を生成側で解消する。検証は build＋採取 run 1 回だけ（到達 vblank・dma/gif/gsw・止点を現状 vblank214/0x27e7f8/描画なし と比較）。次の壁の追跡はしない。正典: `decisions/2026-12-02-review-table-regen-from-body-ranges.md`（per-entry 一括置換禁止規定を table 再生成に限り supersede）。
- build_7 完了（20:19:26・`exit:0`・4分46秒・unity_0+part_013+link・`build_exit=0` 確認）: 0x27e7f8 単点修正を含む EXE だが run7 は方針転換により実施しない。

### table 再生成実施（2026-12-02 20:2x）

- 恒久スクリプト新規: `tools/r004/pipeline/r004_regen_dispatch_table_from_bodies.py`（包含 body 中最小 span 選択・同 span tie は現行 sym 優先・包含無しは現行維持・sym トークンのみ差し替え・prototype は欠落分を `#endif` 前へ追記）。
- dry→apply 実測: bodies=9,837（宣言重複 0）・table_rows=234,429・**changed=196,513**（unchanged 37,916）・head 参照 196,504 件のうち **196,500 再付着**（head 自身 range の 4 slot のみ head 維持）・unresolved=169（kernel/library の self 参照行を維持）・ambiguous tie 0・prototype **+2,986**（gap 系 prototype 0→2,987 へ）。report: `scratch/r004_table_regen_report.txt`・backup: `scratch/old_vendor/register_functions_pre_table_regen.cpp`。
- 単点修正の取り込み確認（dry key slot + apply 後 rg 実測）: `[32090]//0x11f570`・`[409646]//0x2900c0`(gap)・`[391676]//0x27e7f8`(split) はいずれも再生成後も同じ向き先（失われていない）。`[391670..391674]//0x27e7e0/e8/f0` は head→`FUN_0027e7d0` へ解消、`[409634/409635]//0x290090/94` は head→`FUN_00290090` へ解消（run1 trace で head 経由だった内部 pc）。
- 脚本修正 1 件: 検証用 ROW_RE に `re.MULTILINE` 不足で apply 後 `rows_after=0` 表示（実データは無傷: rg 実測 234,430 行 = 234,429 代入 + 定義 1）。修正後の dry 再実行で changed_rows=0（冪等）確認・py_compile OK。
- 検証投入: build_8（heavy `-AutoRunCommand`=採取 run `r013_run_capture.ps1 -DumpDir scratch/r013_stall_dump_regen1`・`-AutoRunName=review_combined_grouped_ninja_run7_regen1`）でビルド成功直後に採取 run 自動起動（Strata 復帰待ちしない）。

### 検証 1 回完了・比較（build_8 + run7_regen1・2026-12-02 21:29-21:30）

- build_8: `exit:0` / 58分11秒 / 22 ステップ完走（prototype +2,986 で generated 18 本 + unity 全再コンパイル）。ログ末尾に `LNK` / `ninja: build stopped` / `command failed` 無し。EXE 70,744,064 bytes @ 21:29:01（build_6 比 +572,928）。`auto_run slug=review_combined_grouped_ninja_run7_regen1 ... started pid=18524` @21:29:09 — 採取 run が Strata 復帰（21:30:17）前に自動起動する設計どおり動作を実測。
- run7_regen1: `exit:0` / 53秒 / `[r013:capture] reason=stall vblank=2523 elapsed_s=42.05`（dump 9 件 `scratch/r013_stall_dump_regen1`）。missing-target 0 行・`callback-stack` 0 行・`GsCallback` 0 行・旧止点（0x11f570/0x27e7f8/0x2900c0）の痕跡 0 行。
- 比較（再生成前 = run4_perf/capture a・214 vblank 段階 → 再生成後 = run7_regen1）:
  | 項目 | 再生成前 | 再生成後 |
  |---|---|---|
  | 到達 vblank | 214（42 秒） | **2523**（42 秒・vblank 進行 ~60/s） |
  | 描画 | なし（dma=1 gif=1 gsw=0 vif=0 で不動） | **なし**（dma=0 gif=0 gsw=0 vif=0 全期間） |
  | 止点 | 0x27e7f8↔0x2900c0 head 循環 | **0x10cac0 / 0x10ca98**（main 側 `sub_0010CAC0_0x10cac0`(0x10cac0-0x10cb00)・`sub_0010CA88`(0x10ca88-0x10cac0) の `lw $v0,0($a0)` フラグ読取り loop・ra=0x0・sp=0x1fdfff0・thread1 のみ） |
  | request init | 実行済み（allocator 3088d4/d8=0x1700000・head 痕跡 0x2FC4BC=1） | **未実行**（gp_watch 全 0・sbrk cursor 0x39b100=ELF 静的値・dlmalloc top 0x2c81d8=初期値・0x2FC4BC=0） |
  | GsCallback | 毎 vblank 実行（seq 253-258） | 0 件 |
  | activeThreads | 4（sem 4/9/14 で 3 thread 待機） | 1（semaphore 残 2・library threads 消滅） |
- 単点修正 3 件（0x11f570 登録・0x2900c0 gap・0x27e7f8 split）は再生成に取り込まれ維持（失われた修正なし）。
- 解釈（確度明示・指示により次の壁の追跡はしない）: 旧 head fan-in 循環は消滅。ただし vblank 進行は scheduler 時間の進行で、game 進行証拠（DMA/GIF/GS 書込・heap 確保・request init）は再生成前より减少し、boot は request init より手前の kernel フラグ待機 loop（0x10cac0）で停止。改善と退行が混在する結果。
- 状態: 検証 1 回まで実施完了。継続可否はユーザー判定待ち（次の壁の追跡・修正は未実施）。

## 閉鎖（2026-12-02・ユーザー決定・本 task 完結）

- 判定ゲート検証結果（vblank 2523 到達も request init 未実行・0x10cac0 kernel polling 停止・描画なし）を受けて **review 系統は閉鎖**。正典: `docs/ai/decisions/2026-12-02-review-line-closure.md`。review tree は読み取り専用で保持。
- 得られた知見: 分割 body は fall-through 前提のコードで境界跨ぎの線形継続の仕事が抜け、巨大 head（`FUN_0026d860` switch body）の線形実行がブートを運んでいた面がある。per-entry 追跡・bulk 再生成の両方で境界品質の根本問題は解決しないことを実証。
- 保持資産（削除禁止）: `tools/r004/pipeline/r004_regen_dispatch_table_from_bodies.py`・R013 採取装置（`scratch/vendor_review/.../ps2_runtime.cpp`）・decisions 一式（selfloop / overlap / regen / closure）・backup 一式（`scratch/old_vendor/`）。
- 項目6 報告発行: `reports/2026-12-02-drivereview-stage3-split-compare-report.md`（6/6 項目完了・ゲート不成立判定・ビルド所要時間表）。
- 以降: クラッシュ調査はメイン側（diag128・終端 0x1fb510）で継続。後続タスク `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md` へ引き継ぎ。
