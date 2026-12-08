**Status**: 進行中（0x11F570解消・実装不要。Review非LTCG exclusion検証完了。remote review LTCG linkは2026-12-01 stopped。host-fps-1000 FPS gate前提は廃止）
**Next Action**: 0x11F570原因調査完了・実装不要: mainline vendor_unifiedは登録済み（[32090]=sub_0011F540_0x11f540・register_functions.cpp:5301・generated case 0x11f570/label_11f570存在・harvest ALREADY_REGISTERED・mainline run vblank=30700到達によりboot heap init通過確認）。review tree（vendor_review）の0x11F570停止はgenerated table/host headerの[32090]欠落が原因・2026-12-02にFIX済み（FUN_0011f570登録・run2突破）。以前の「未登録（registered=False）」はreview tree基準のstale候補。remote review jobはread-only確認のみ。FPS remoteはhost-fps-1000系整理を後続Kilo作業でまとめて行う。
**Date**: 2026-11-30
**Origin**: remote received
**Source**: 2026-11-30-parallel-crash-safe-investigation.md
**Received**: 2026-11-30

追加指示：進行中のクラッシュ調査を保護した並行調査

目的

現在実行中の "ps2EntryRunner.exe" によるクラッシュ調査を一切妨げず、その待ち時間を利用して、次の調査に必要な静的解析・過去実験の比較・診断環境の準備を進める。

最優先事項は、現在のクラッシュ再現条件と実行結果の保全である。

現在のランナーの挙動、クラッシュ発生条件、実行速度、診断結果に影響を及ぼす可能性のある操作は禁止する。

---

1. 最初に現在の実験を保護する

ローカル環境を読み取り専用で確認し、次を把握する。

- 実行中の "ps2EntryRunner.exe" のPID
- 実行ファイルのパス
- 起動引数と作業ディレクトリ
- 実行開始時刻
- 対応するビルドディレクトリ
- 使用しているEXE・PDB・MAPの対応関係
- 現在の実験IDと実行条件
- 関連するログ・ステータスファイル

GitHub上の記録とローカルの実際のプロセス状態を混同しないこと。

現在の実行が "r019_pdb_diag67_run" であるかどうかも、ローカルで確認する。

確認結果を記録した後、現在のランナーとその実験環境を保護する。

絶対禁止事項

現在のランナーが終了するまで、次の操作を行わない。

- ランナーの停止・再起動・一時停止
- プロセスへのデバッガのattach
- ProcDump等のプロセスへのattach
- WPR、WPA、CPUプロファイラー等の計測開始
- プロセスの優先度・CPU affinityの変更
- 実行中プロセスのメモリやレジスタの直接操作
- 実行中のビルドディレクトリや成果物の変更
- 同じランナーの追加起動
- 同じビルドディレクトリを使う追加ビルド
- 大規模なGhidra解析・再インポートなど、CPUやメモリを大量に消費する処理
- Windowsのレジストリ、環境変数、電源設定、GPU設定、ドライバの変更
- 実行中のログ・ステータスファイルのローテーション、削除、上書き

また、実行中プロセスが読み込んでいるDLLや関連ファイルを差し替えない。

現在の実験に対して、設定変更や診断機能の追加を試みないこと。

---

2. 最優先：R004候補アドレスの静的解析

現在のランナーを動かさずに進められる、最も優先度の高い作業。

現在のdiag67で検証している "0x2394a0" を中心に、既存のGhidra解析結果、PS2Recomp生成コード、既存の解析レポートを読み取り専用で照合する。

調査項目

1. "0x2394a0" の命令列と関数境界
2. 関数の開始・終了アドレス
3. 関数内の分岐先・ジャンプ先
4. delay slotの命令と制御フロー
5. 呼び出し元・呼び出し先
6. 間接ジャンプ・関数ポインタの参照元
7. 使用するGPR、RA、SPなどの状態
8. 関数内で参照・更新する重要なメモリアドレス
9. 処理の後続で呼ばれる可能性がある未登録アドレス
10. PS2Recompの生成関数・dispatch tableとの対応

名前や関数境界だけで判断せず、実際の命令列と参照関係を根拠にする。

次候補の先行調査

"0x2394a0" の処理から先に到達する可能性のある関数・アドレスを調べる。

候補ごとに以下を整理する。

- Guest address
- 関数範囲
- 命令列の存在
- PS2Recomp生成コードの有無
- register tableの状態
- 関数境界の信頼度
- 呼び出し元と到達条件
- 実行時に確認すべき事項

ただし、静的解析だけでruntime成功扱いしない。

今回のrunnerの結果が判明する前に、次候補を無条件で登録・変更しないこと。

目的は、今回の実行が終わった後に必要な調査や次の候補検証へすぐ移行できるようにすることである。

---

3. PS2Recompのdispatch実装を静的監査する

候補アドレスを一つずつ追加するだけでなく、dispatch機構そのものに問題がないかを別途確認する。

既存ソースを読み取り専用で調査し、特に以下を確認する。

- Guest PCから関数テーブルを引く処理
- 関数テーブルの添字計算
- 範囲外アクセスの可能性
- NULL・不正な関数ポインタの扱い
- 未登録targetの処理
- generated functionの呼び出し規約
- generated functionからのGuest PC更新
- 関数終了・return処理
- branch delay slotの取り扱い
- GPR、RA、SP等の保存・復元
- schedulerやcallbackからのdispatch経路

今回のクラッシュとの関連が疑われる箇所については、根拠と再現確認の必要性を整理する。

一度に複数の原因候補を変更する方針にはしない。

制約

- ソースコードの変更は禁止
- register tableの変更は禁止
- generated codeの変更は禁止
- dispatch処理の修正は禁止
- 新しいrunner実行は禁止

現段階では静的監査報告のみ作成する。

---

4. 過去のクラッシュ実験を比較する

過去のrun105・106、run107、run108、およびPDB付きA/B1/B3実験について、既存の記録・ログ・成果物情報を比較する。

特に、"0x23f6f0" 登録時のAVと、その後のB1・B3実験で正常に進行した結果の違いを明らかにする。

比較項目

- source commit
- scratch vendor patchの差分
- generated codeの差分
- register tableの差分
- EXE・PDB・MAPの対応
- 実行ファイルのSHA-256
- ELFのSHA-256
- ビルド条件
- 起動引数
- 環境変数
- 起動フェーズ
- 最後に確認できたGuest PC
- 終了コード
- 実行時間
- heap / callback stackの状態
- 取得済み例外情報

各実験の条件が一致していない場合、単純なA/B結果として扱わない。

特に、GLFWの警告をアクセス違反の原因と決めつけない。

成果物

以下を明確にする。

1. 実際に確認できた事実
2. 実験間で異なる条件
3. 原因候補
4. まだ判断できない部分
5. 原因を確定させるために必要な次の検証

実験条件の違いが見つかった場合は、重要度順に並べる。

---

5. 次回実行向けのクラッシュダンプ取得準備

現在のクラッシュ実験を変更せず、次回のrunner起動に向けた準備だけを行う。

読み取り専用で確認する項目

- Windows Error Reporting LocalDumpsの現在の設定
- "ps2EntryRunner.exe" に適用される設定の有無
- 既存のダンプ保存先
- ダンプ保存先の空き容量
- WinDbgの導入状況
- PDBとMAPの対応確認方法
- 既存のクラッシュ解析スクリプト
- ダンプと実験IDを対応させる運用

WERの設定例・既存設定の復元方法・必要な権限を整理し、次回実行前に適用できる状態にする。

現在のランナーが実行中の間は、レジストリの変更、WER設定の追加、ダンプ保存先の変更を行わない。

現在の実験開始時点で設定されていなかったものを、今回の実行に後付けして実験条件を変えない。

次回起動前に適用する具体的な手順を報告する。

ダンプは個人環境のメモリ内容を含み得るため、リポジトリに追加せず、pushしない。

---

6. CPU・実行速度の調査は今回の実験と分離する

ランナーが遅い問題も重要だが、今回のクラッシュ再現条件を維持することを優先する。

現在のrunnerに対して、以下は行わない。

- WPR/WPAによる計測
- CPUプロファイラーのattach
- Process Monitor等の追加監視
- プロセス優先度やaffinityの変更
- 診断ログ設定の変更

既存のログ・完了済みの実験結果から、実行時間やGuest PCの進行を分析することは許可する。

実際のCPUホットスポット調査は、今回のクラッシュ実験が終了してから、別の実験ID・別の実行条件で実施する。

その際も、クラッシュ再現用のReleaseビルドを変更せず、独立した診断実験として扱う。

---

7. 並行作業の実行順序

現在のランナーの保護を最優先にして、次の順番で作業する。

順序| 作業| 実行条件
1| 現在の実験・プロセスの確認と保護| 読み取り専用
2| 既存成果物・ログ・過去実験の比較| 完了済み成果物のみ
3| "0x2394a0" 周辺の静的解析| 既存解析結果を優先
4| dispatch実装の静的監査| ソース読み取りのみ
5| 次候補の調査準備| 候補の登録・適用は禁止
6| 次回用WER・WinDbg手順の準備| 現在の設定変更は禁止
7| 統合報告| 現在のクラッシュ実験には介入しない

現在のランナーの進行を妨げるような重い処理が必要になった場合は、その処理を延期する。

既存Ghidraプロジェクトの閲覧や保存済み解析結果の確認を優先し、新規importや大規模な解析を始めない。

---

8. 成果物と報告

並行調査の結果は、現在のrunner実験とは独立した報告としてまとめる。

推奨保存先：

"scratch/parallel_review/"

既存ファイルや実験成果物を上書きしない。

報告書には次を含める。

A. 現在の実験保護状況

- PID
- 実行ファイル
- 実験ID
- 使用中の成果物
- 変更していないことの確認

B. 静的解析結果

- "0x2394a0" の関数・命令列
- 呼び出し元・呼び出し先
- 後続候補
- dispatch実装の懸念点

C. 過去実験比較

- run105・106・107・108
- PDB A/B1/B3
- 実験条件の差
- クラッシュ原因に関する確定事実と仮説

D. 次回実行準備

- WER設定状況
- ダンプ取得手順
- WinDbg解析手順
- 必要な権限・不足事項

E. 今回のランナー終了後に実施する作業

優先度順に、実験結果に応じた次の行動をまとめる。

---

9. 完了条件

次をすべて満たす。

- 現在のクラッシュ調査に介入していない。
- 現在のrunner・build・実験成果物を変更していない。
- 新しいrunnerや重いビルドを開始していない。
- 既存資料を利用したR004の静的調査が進んでいる。
- dispatch実装に関する確認事項が整理されている。
- 過去のクラッシュ実験の条件差が整理されている。
- 次回のWER・WinDbg準備が整っている。
- 次の候補を無根拠に登録せず、runtime結果を待つべき項目が明確になっている。

最終方針

今回の作業は、現在のクラッシュ再現実験と独立した読み取り専用の調査である。

現在のランナーを速くしたり、クラッシュを早く発生させたりすることは目的にしない。

クラッシュを待つ時間を利用して、原因候補・次のGuest PC・dispatch上の問題点を事前に絞り込み、現在の実験終了直後に次の検証へ移れる状態を作ること。

現在のクラッシュ実験を守るために少しでも影響が疑われる作業は延期し、安全に並行できる静的調査を優先する。

## 実施済みの並行作業（2026-11-30）

- 一時報告: `scratch/parallel_review/parallel-crash-safe-review-2026-11-30.md`
- `r020_pdb_diag68_candidate_24f680_build` 実行中に ps2EntryRunner を起動せず、build dir / vendor sources / logs を変更していない。
- `python tools/r004/test_audit_register_symbols.py` を実行し `AUDIT_SELFTEST_PASS` を確認。
- `sub_00280D00`, `0x2394a0`, `0x24f680`, `0x23f6f0` の dispatch / handler table / callee 静的観測を恒久参照 `docs/ai/reference/r004-dispatch-candidate-loop.md` へ追記。
- R010 heap blocker の状態を backlog と KI-20261126-13 / KI-20261126-14 で更新し、現行 blocker が R004 dispatch candidate loop 側であることを明示した。
- WER LocalDumps の現状（`ps2EntryRunner.exe` subkey 未設定、管理者権限必要、`C:\HokutoCrashDumps` 未作成）と次回用手順を scratch 報告へ整理。

## 実施済みの並行作業（2026-12-01）

- `diag114_fast_1fefe0_run` は wrapper status/meta が plugin adoption 後に削除済みだが、通知の `exit:0` と実ログで確認。
- 実測成果物: `scratch/diag114_fast_1fefe0_run.log` `939,890` bytes、`2026-12-01 02:16:56`、elapsed `13分2秒`。
- log末尾: `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x1f8490`, `Game thread returned. PC=0x1f8490 RA=0x280dd4`, `[r010:heap-callback-summary] ... allocFailCount=0 guardHits=0`, `[run] exiting loop`。
- heap/c callback margin は安定: `heapEnd=0x1fcb180`, `maxAllocEnd=0x1fcb180`, `callbackFloor=0x1f00000`, `callbackTop=0x1fd8000`, `minGap=0x10e80`, `worstGap=0xce80`。
- state compare `diag113_fast_1ff100_run.log` vs `diag114_fast_1fefe0_run.log`: `DETERMINISTIC`, common vblank `100..13700`, first_diff なし。
- terminal candidate: `0x1f8490`, verdict `REGISTER_BLOCK_ENTRY`, source `scheduler_missing_target`, confirmed_by_runtime_target `True`, hits `1`, range `0x1f7ad0..0x1f8b30`, registered before apply `False`。
- apply: generated edits 2, register lines 1。audit post-apply: `PASS exit_code=0`。
- next local build: `diag115_fast_1f8490_build` started pid `18240`, log `scratch/diag115_fast_1f8490_build.log`。
- remote FPS: `relay_run_fps_diag106_vendor_fps` は local poller log で configure/build 進行中を確認。remote vendor 側の成果が local crash vendor へ混入していないことを `scratch/vendor_fps` 側ログで確認した時点では維持。
- external review plan の読み取り精査は scratch audit のみ。静的 candidate 大量 apply は実施していない。
- `diag115_fast_1f8490_build` 完了: `exit:0`, log `23` lines, build log `2026-12-01 02:32:11`, exe `56,514,560` bytes @ `02:32:11`。LNK warning は `LNK4006` / `LNK4088` の既存許容相当。
- next local runner: `diag115_fast_1f8490_run` started pid `12464`, fast env: `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。
- external review 数値精査で、現行 scratch audit の `nop_addiu` 0 件は generated instruction comment の複数空白を `INSTR_RE` が拾えていない parser 側欠陥である可能性が高い。Ghidra compare 既存 report では `ps2recomp_functions=5463`, `ghidra_functions=6984`, `ghidra_only_inside_ps2_function=1486` を確認済み。

## Review build snapshot / overlap audit（2026-12-01 11:30 JST）

- Review build 非干渉確認: `review_ghidra_map_runner_build_1` は `cmake.exe` PID 10516、`MSBuild.exe` PID 9712、`cl.exe` PID 11204 が生存。`cl.exe` CPU `7580.19`、WorkingSet `440.8 MB`。exe 未生成。build obj は `2417` 個、`817,797,561` bytes。最新 obj `FUN_001cc430_0x1cc430.obj` size `0` @ `10:50:02`。
- Review grouping script: `python -m py_compile tools/r004/pipeline/r004_group_review_split_functions.py` PASS、`python -m py_compile tools/r004/pipeline/r004_apply_grouped_review_generated.py` PASS。
- Review grouping real: `scratch/r004_review_split_group_apply_real.txt` -> `source_files=7021`, `function_blocks=7021`, `group_count=23`, `max_bytes=6000000`。grouped 実出力 23 parts、`199,057,831` bytes。
- Review apply dry-run real: `scratch/r004_review_split_apply_dry_run_real.txt` -> `grouped_parts=23`, `old_fun_files=6842`, `old_cpp_files=7021`, `old_part_files=0`, `old_generated_register_exists=True`。
- Candidate `0x1fb5f0`: `python tools/r004/audit_register_symbols.py --candidate scratch/r004_candidates_diag127_fast_1fb770.txt` main crash vendor では `NOT_REGISTERED / verdict=FAIL`。Review vendor では `FUN_001cc430_0x1cc430.cpp` 内 `case 0x1fb5f0u` / `label_1fb5f0`、register `g_ps2RecompiledFunctionTable[257402] = FUN_001cc430_0x1cc430; // 0x1fb5f0` を静的確認。runtime 解消は未確認。
- Ghidra overlap audit: `python tools/analysis/r004/ghidra_function_overlap_audit.py --csv "S:\AppS\Ghidra_PS2\work\ghidra_functions.csv" --out scratch\ghidra_function_overlap_audit.txt --max-rows 20` 実行成功。`rows=6984`, `overlap_function_count=5`, `giant_function_count=4`。巨大 top は `FUN_001cc430` `801944` bytes / `200486` instructions / `starts_inside=3977` ほか 3 件。
- wakeup insurance: `wku_22f671c10001xK94NDVwidGUuw` @ `2026-12-01T02:50:16.265Z`。build 実行中は vendor/build tree を変更しない。

## FPS remote gate / Step1 GS diagnostics integration（2026-12-01 14:30 JST）

- Review build: `main_gs_diag_build` 完了通知 `exit:0`, elapsed `33秒`。成果物 `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` `57,108,480` bytes @ `14:25:43`。log末尾に `gs_cpu_backend.cpp` コンパイルと `ps2EntryRunner.exe` 生成を確認。warning は `LNK4006` / `LNK4088` 相当。
- local runner: `main_gs_diag_1_run` started pid `10392`, env `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`, `PS2X_GS_STATS=1`。log `scratch/main_gs_diag_1_run.log`。
- remote gate: `fps_remote_gate_diag_stop_only_off_2` completed `exit=0`, `buildExit=0`, `runExit=0`, run log `691,361` bytes / `5324` lines @ `14:18:50`。
- diag-stop-only terminal: `scheduler-collect-complete reports=1 last_pc=0x1fe6d0`, preceded by `source=0x281124 target=0x1fe6d0` missing target。これは minimal_test の `last_pc=0x1fc4c0` とは別経路。perf/state-hash なし。
- pure-unset triage conclusion: `PS2X_R004_DIAG_STOP=1` alone avoids immediate `exit 1`, but leaves `0x1fe6d0` scheduler missing-target blocker. Next scheduler-only gate is running.
- remote gate: `fps_remote_gate_sched_only_off_2` started local poller pid `13572`, profile `fps-pdb-vendor-fps-sched-only-off`。ntfy runner-start sent with `Priority 3`. insurance wakeup `wku_2301803630019oeepVjHExxisT` @ `2026-12-01T05:53:29.819Z`.
- source integration decision: `docs/ai/decisions/2026-12-01-import-fps-gs-diagnostics-step1-main-vendor.md`. Step1 GS diagnostics only; Step2 bounds/batching remains main vendor prohibited.
- `main_gs_diag_1_run` 途中観測: log `1,137,863` bytes @ `14:52:40`, latest state-hash `vblank=12400`。`diag127_fast_1fb770_run.log` に対する `vblank 100..10100` state compareは `DETERMINISTIC`, first diffなし。
- `fps_remote_gate_sched_only_off_2` timeout前の途中観測: remote log `689,586` bytes / `5325` lines @ `14:41:03`。末尾は `source=0x280dcc target=0x1fc4c0` missing target後、`source=0x1fc4c0 target=0x1fc4c0` self DirectJump。`run exit` 未観測、remote status `running`。scheduler-onlyは pure-unsetの immediate `exit 1` を回避するが、`R004_DIAG_STOP=1` が無い場合は known terminal 近傍でループしてFPS controlにならない線が前进。
- `fps_remote_gate_sched_only_off_2` は FPS向上目的では不足と判断し `14:59:51` に `stop` した。local poller statusは `failed`、partial artifactは `scratch/relay_artifacts/fps_remote_gate_sched_only_off_2/run.log`。
- FPS向上用 remote gateを `fps_remote_gate_debug_ui_off_1` / profile `fps-pdb-vendor-fps-debug-ui-off` に切り替えた。現状は `15:01:37` accepted、`15:03` JST で `building`。まだ runner 実行前。remote build.logは new build dir `scratch\build\PS2Recomp_fps_pdb_off_ui` configure、raylib populate、`ps2_runtime` / `ps2EntryRunner` optimize設定まで進行。
- local main runner: `main_gs_diag_1_run` はまだ実行中。15:10 JST実測: wrapper PID `10392`, elapsed `35分38秒`, log `1,403,108` bytes @ `15:10:08`, latest state-hash `vblank=29000`。Previous terminal candidateが `30700` 付近なので、普通に進めば残りは数分以内の可能性があるが、terminal観測前なので保証はない。
- local Review build: `review_ghidra_map_runner_build_1` は `09:48:34` wrapper開始、`cl.exe` PID11204は `09:52:27` 開始、15:10 JST elapsed `5.3時間`。logは `10:49:40` で停止、exe未生成。残り時間は推定不能。
- local main GS diagnostics build: `main_gs_diag_build` は完了済み。elapsed `33秒`, exe更新 `14:25:43`。
- 通知: ユーザー指示により当面ランナー通知は送らない。既存 scripts には自動通知ロジックはない。
- `main_gs_diag_1_run` 完了: `exit:0` / elapsed `38分48秒` / log `1,455,075` bytes @ `15:13:20`。terminal `scheduler-collect-complete reports=1 last_pc=0x1fb5f0`, `Game thread returned. PC=0x1fb5f0 RA=0x280f38`。heap `worstGap=0x8e80`, `allocFailCount=0`, `guardHits=0`。
- GS Step1 main反映の非干渉確認: `diag127_fast_1fb770_run.log` vs `main_gs_diag_1_run.log` は `DETERMINISTIC`, common vblank `100..30700`, `fields_first_diff={}`。記録: `docs/ai/decisions/2026-12-01-main-gs-diagnostics-step1-nonimpedance-validation.md`。
- harvest: `scratch/r004_candidates_main_gs_diag_1.txt` -> `0x1fb5f0 REGISTER_BLOCK_ENTRY` 1件。audit `NOT_REGISTERED / FAIL` は意図的未apply候補のため regressionではない。
- GS診断観測: main crash sideでは alone reasonがほぼ `reads_depth`、z_modesは `no_access` 支配。Step2 bounds batching未導入の現状を示す。
- Review build sample2: `15:23:39` JST, cl PID `11204` CPU `21126.578`, WorkingSet `1.863 GB`, Private `9.099 GB`, threads `7`, handles `4763`。sample1から CPU `+342.0`、WorkingSet `+20.6 MB`、private不変。log/obj/exe更新なし。CPU-boundだが成果物進行がない巨大関数最適化候補。
- Review response file inspection: current `cl.exe` rsp is `/c` with `/Fo"ps2EntryRunner.dir\Release\\"` directory and multiple generated sources, including giant `FUN_001cc430_0x1cc430.cpp`. This confirms `/MP` would not split the giant file itself.
- Isolated `/Od` test started: scratch script `docs/ai/tmp/run_review_od_test.ps1`, response `scratch\review_od_test\FUN_001cc430_one_source.rsp`, output `scratch\review_od_test\FUN_001cc430_0x1cc430_od.obj`. It is not integrated into Review vendor/build tree. Result pending.
- FPS remote UI-off gate at `15:26` JST: remote status still `building`, `build.log` unchanged since `15:09:21`, no `run.log`. Runner not started. Insurance wakeup `wku_23050ef0d001E1WWCA9e74z7HO` @ `2026-12-01T06:45:40.157Z`.
- `fps_remote_gate_debug_ui_off_1` 完了: remote status `done`, `exit=0`, `buildExit=0`, `runExit=0`, run log `946,630` bytes / `7433` lines @ `15:49:24`。terminal `scheduler-collect-complete reports=1 last_pc=0x1fc4c0`, heap `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`。
- UI-off state compare: `fps_remote_gate_minimal_test_1` vs `fps_remote_gate_debug_ui_off_1` は `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。debug UI OFFは guest stateを崩していない。
- UI-off perf compare: common 100-vblank buckets `300..13600` で minimal_test `host_avg=13.4` (n=86), debug_ui_off `host_avg=12.9` (n=87)。debug UI offは有意なFPS向上にならない。次FPS gateはhost pacing / VSync / `flush_transfer` 分離へ移る。
- Review build判定: `cl.exe` PID `11204` は `15:45` 時点で CPU `22422.47` に増加していたが log/obj/exe進行はなし。isolated `/Od` test実行中に競合させる理由が薄いため wrapper `review_ghidra_map_runner_build_1` を `stopped`、cl PID `11204` を force stopした。Review vendor/build tree自体は編集していない。
- Review isolated `/Od` test: cl PID `16736` started `15:35:21`, `15:49` CPU `802.44s`, WorkingSet `4.79 GB`, Private `8.78 GB`, obj未生成。`/O2`より`/Od`優先warningとC4653 PCH options warningのみ。10分保険 wakeup `wku_2305f86d6001NWSfdT8Nxa2wxs` @ `2026-12-01T07:01:36.350Z`。
- `/Od` isolated test停止: `16:01` JST で cl PID `16736` は CPU `1429.95s`, WorkingSet `4.384 GB`, Private `9.461 GB`, obj未生成。wrapper exit `-1`。24分以上で成果物なしのため停止。
- Giant方針更新: `docs/ai/decisions/2026-12-01-review-giant-od-split-hybrid-policy.md`。`/O2`だけでなく巨大translation unit自体が問題。次はGhidra internal start/switch境界のsplit feasibility、または `FUN_001cc430` exclusion feasibilityへ進む。
- Giant source structure audit: `FUN_001cc430_0x1cc430.cpp` is `1,616,652` lines. First switch `switch (ctx->pc)` contains `200,486` cases mapping `0x1cc430u` to `0x2900c4u` to local labels. There are `40` switches and `200,487` label definitions total. This is not just long linear code; MSVC must ingest an enormous entry switch/control-flow graph.
- Split experiment started: generated `scratch\review_giant_split\FUN_001cc430_split.cpp` by chunking the first `switch (ctx->pc)` into `49` nested `4096`-case switches. Response: `scratch\review_giant_split\FUN_001cc430_split_one_source.rsp`. Isolated `/O2` compile test started via `docs\ai\tmp\run_review_split_o2_test.ps1`, background id `bgp_23072f61c001vmRObR9WdDNCp2`. Review vendor/build tree is not modified.
- FPS GS async gate: `fps_remote_gate_gs_async_off_1` build completed `exit:0` elapsed `35秒`, run started. `16:07` JST remote status `running`, run log `825,306` bytes @ `16:07:13`. Mid-run host_fps is around `9.4..11.0`, currently lower than debug_ui_off. Insurance wakeup `wku_23068c66d001Cb2AhUMNdUl3mr` @ `2026-12-01T07:13:42.630Z`.
- `fps_remote_gate_gs_async_off_1` 完了: remote status `done`, `exit=0`, `buildExit=0`, `runExit=0`, run log `856,405` bytes / `6428` lines @ `16:10:30`。terminal `scheduler-collect-complete reports=1 last_pc=0x1fc4c0`, heap `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`。
- GS async off state compare: `debug_ui_off` と `minimal_test` に対して common vblank `100..13600`, `fields_first_diff={}`, `DETERMINISTIC`。
- GS async off perf compare aligned: `minimal_test host_avg=13.5`, `debug_ui_off host_avg=12.9`, `gs_async_off host_avg=14.0`。overall report host_avg `15.8` but `black_max=31` and GS stats absent because raster is moved to game thread. FPS改善がある代わりに初期blackFramesが増える可能性。次gate `fps_remote_gate_gs_threads_4_1` / `PS2X_GS_THREADS=4` 実行中。保険 wakeup `wku_23076258f001ud4x0Dt7dkVtoo` @ `2026-12-01T07:28:18.950Z`。
- `fps_remote_gate_gs_threads_4_1` 完了: remote status `done`, `exit=0`, `buildExit=0`, `runExit=0`, run log `945,746` bytes / `7423` lines @ `16:24:41`。terminal `scheduler-collect-complete reports=1 last_pc=0x1fc4c0`, heap `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`。
- GS threads4 state compare: `minimal_test` vs `gs_threads4` は common vblank `100..13600`, `fields_first_diff={}`, `DETERMINISTIC`。
- GS threads4 perf compare aligned: `minimal 13.5`, `debug_ui_off 12.9`, `gs_async_off 13.8`, `gs_threads4 13.0`。overall `host_avg=13.0`, `black_max=13`, GS statsあり。`GS_THREADS=4`はasync維持でhost_avg改善にならない。次gate `fps_remote_gate_gs_threads_8_1` / `PS2X_GS_THREADS=8` 実行中。保険 wakeup `wku_23082e1e5001sWO2aXyeDGUl5W` @ `2026-12-01T07:42:13.600Z`。
- Review split O2 test `16:28` 時点: cl PID `13484` CPU `927.47s`, WorkingSet `4.07 GB`, Private `10.24 GB`, obj未生成。entry switch chunkだけでは巨大CFG全体を救わない可能性あり。最終確認 wakeup `wku_23082bf44001P2oUx3op9BJJDK` @ `2026-12-01T07:38:04.732Z`。
- Review split O2 test `16:38` 時点: cl PID `13484` CPU `1677.56s`, WorkingSet `1.77 GB`, Private `1.84 GB`。objは `0` bytes @ `16:35:28` で作成されたがまだ最終化前。メモリが10 GB台から1.8 GBへ下がったため codegen完了後 write/link 段階の可能性あり。5分延長 wakeup `wku_2308aa6c2001CvvQtB5dEayzfN` @ `2026-12-01T07:43:42.748Z`。
- Review split O2 test停止: `16:43` 時点で cl PID `13484` は CPU `2018.52s`, Private `4.37 GB`, obj `0` bytes。entry switch chunkだけでは巨大CFG全体を救わないと判断し停止。新decision: `docs/ai/decisions/2026-12-01-review-giant-entry-split-o2-failed-exclusion.md`。次はReview scratchで `FUN_001cc430` exclusion build experimentを優先する。
- `fps_remote_gate_gs_threads_8_1` 完了: remote status `done`, `exit=0`, `buildExit=0`, `runExit=0`, run log `941,519` bytes / `7379` lines @ `16:38:05`。terminal `scheduler-collect-complete reports=1 last_pc=0x1fc4c0`, heap `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`。
- GS threads8 state compare: `minimal_test` vs `gs_threads8` は common vblank `100..13600`, `fields_first_diff={}`, `DETERMINISTIC`。
- GS threads8 perf compare aligned: `minimal 13.6`, `debug_ui_off 12.9`, `gs_async_off 13.6`, `gs_threads4 13.0`, `gs_threads8 12.7`。overall `host_avg=13.0`, `black_max=14`, GS statsあり。GS thread数 4/8 どちらも改善にならない。
- FPS次gate: host pacing分離として `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` に `PS2X_HOST_TARGET_FPS` envを追加し、remote `fps_remote_gate_host_fps_1000_1` / `PS2X_HOST_TARGET_FPS=1000` を実行開始。保険 wakeup `wku_230904a970016daFvbgsilLQf0` @ `2026-12-01T07:56:52.370Z`。
- Review exclusion experiment開始: original giant sourceは `scratch/review_giant_stub/FUN_001cc430_0x1cc430.cpp.orig` に backup済み。`scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated/FUN_001cc430_0x1cc430.cpp` を minimal stubへ置換し、`review_giant_stub_build_1` で Review build開始。background id `bgp_230944bfb0010vez5S0XbBHD4q`、確認 wakeup `wku_23094e5ab001J7ZPjjBRYs9jBk` @ `2026-12-01T07:59:54.214Z`。main crash vendorには無関係。
- 状態更正: `review_ghidra_rebuild_remote_1` は local poller の `run.log missing` で job失敗として扱わない。poller 検知時点では link 継続中で、その後 2026-12-01 23:47:26 JST に `state=stopped` へ遷移。EXE/run.log 未生成、stop コマンドは dispatch.log になく、.114 再起動もなく、原因は中継ログに記録なし。参照: `docs/ai/decisions/2026-12-01-remote-review-ltcg-link-stop-status.md`。
- FPS次gate更正: `PS2X_HOST_TARGET_FPS=1000` は 2026-12-01 時点で廃止決定。`fps_remote_gate_host_fps_1000_clean_3` は前提無効。host-fps-1000 系プロファイルと vendor_fps 側の env 読み取り除去は後続の Kilo 側まとめで実施。参照: `docs/ai/decisions/2026-12-01-host-fps-1000-abolition.md`。
