**Status**: 進行中（guard0_diag全suite 529/529 PASS、guard1_diag進行中）
**Next Action**: guard1_diag全suite確認 → diag63 runner regression → tracked snapshot反映判断
**Date**: 2026-11-28
**Origin**: remote received
**Source**: 2026-11-28-hokuto-audit-remediation.md
**Received**: 2026-11-29

プロジェクト監査指摘と改善要求

目的

現行リポジトリのソースコード、解析ツール、設計資料を対象に、解析結果の信頼性、runtimeの正確性、決定論性、性能測定、再現性に関する問題を改善する。

以下は現行ソース・資料との照合で妥当性を確認できた指摘である。

未検証の推測を確定事項として扱わず、実装変更の前に証拠を収集すること。

既存のR004作業・build・runnerを保護し、実行中の処理を理由なく停止・再起動しないこと。

また、全ての指摘への対応を完了（対処なしの決定も含む）したら、その後は調査の続行をすること。
---

P0：優先して確認する問題

1. R010 heapとcallback stackの衝突防止に関する実装・記録の不一致

確認された問題：

- tracked sourceでは "kGuestHeapHardLimit = 0x02000000"、"kAsyncCallbackStackFloorLimit = 0x01F00000" と分離されている。
- 当初の指摘時点では "allocateGuestBlockLocked()" の heap確保時に callback stack との衝突を防ぐ検査が確認できないとされた。現在の tracked source 照合では検出専用 guard が存在するが、realloc / callback stack 予約経路に迂回が残る（下記「P0-追加1」参照）。
- 一方、R010のdecision資料には "allocEnd > callbackTop" によるguardが存在するとの記録がある。

対応要求：

1. 実際のbuildに使用されたscratch source、tracked source、snapshotの差分を確認する。
2. heap guardの実装位置・条件・有効状態を特定する。
3. callback stackの予約領域とheapの利用領域が重複しないことを検証する。
4. 同一runでheapの最大使用終端、callback stackの最小top、残余領域を記録する。
5. 後続の確保やcallback予約によって衝突するケースも検査する。
6. 検証結果をもとにtracked sourceと恒久資料を整合させる。

単に定数が分離されていることを安全性の証明としない。heap guardが必要な場合は、確保失敗時のゲーム側挙動も確認する。

2. 方式Bの決定論性を早期に検証する

確認された問題：

- "EeScheduler.cpp" はVBlankやタイマーイベントのスケジューリングに "std::chrono::steady_clock" を使用している。
- VBlank periodは16,667μsの固定値である。
- IOP CDVDの "readClock()" は "std::time()" とローカル時刻を使用している。
- 設計資料では実時間依存・未固定乱数・スレッド競合をゲーム状態に持ち込まない方針だが、現行runtimeがその要件を満たすことは実証されていない。

対応要求：

1. ゲーム状態に影響する実時間時計、乱数、スレッド間順序、OS依存処理を洗い出す。
2. VBlank、タイマー、IOP、DMA、GS、音声の実行順序とゲーム状態への影響を整理する。
3. 同一初期状態・同一入力列で複数回実行し、結果を比較する。
4. RAMだけでなく、CPUレジスタ、scheduler、IOP、DMA、allocatorなど将来のゲーム進行に関わる状態も比較対象に含める。
5. 非一致が起きた場合は原因を分類し、決定論的なstep実行への変更案を提示する。

単純なRAMハッシュ一致だけで決定論性達成と判定しない。最終的にはSaveState/LoadStateとrollback再実行の一致を目標とする。

この検証はR004の完了を待たず、小規模な独立検証として進める。

3. PS2Recomp analyzerのstub誤分類を一括監査する

確認された問題：

- "scePad2Read"、"scePad2GetButtonProfile"、"scePad2GetState"への誤分類候補がある。
- "sceSDC"、"sceMcInit"への誤分類候補も記録されている。
- ゲーム固有の処理が汎用ライブラリ名に基づくstubへ置換されると、本来の処理が失われる。

対応要求：

1. 現行TOMLのstub 159件を一覧化する。
2. 各stubについて、ELF内の命令列、呼び出し元、引数・返り値の使用方法、stub実装を照合する。
3. 以下に分類する。
   - 正当なライブラリstub
   - ゲーム固有処理の誤分類
   - 判定保留
4. 誤分類の原因がanalyzerの名前照合、symbol解決、設定のどこにあるか調べる。
5. 誤分類候補は隔離した生成環境で個別に再コンパイルし、元の生成コードとの差分と実行への影響を検証する。
6. 個別修正だけでなく、今後同種の誤分類を検知する監査手段を整備する。

159件すべてを一律にstub解除しないこと。実際の処理内容に基づいて判断する。

---

P1：性能と実行時の正確性

4. 診断負荷と本来の性能を分離する

確認された問題：

- "ps2_memory.cpp" の "storeScalar()" には全guest store経路でwatch用のアドレス比較が存在する。
- ログ上限に達しても比較処理は残る。
- "ps2_runtime.h" の "ps2TraceGuestWrite()" にも診断用staticカウンタとログ出力がある。
- 現在の性能資料では診断負荷を分離できていない。

対応要求：

1. 現行の診断有効状態と、通常実行時に残る処理を整理する。
2. 性能測定用の診断無効ビルドを用意する。
3. 診断有効版と無効版を同一条件で比較する。
4. guest VPS、host FPS、EE処理時間、GS処理時間、IOP処理時間、ログ出力量を記録する。
5. 診断処理の負荷を特定した後、watchのコンパイル時無効化や専用計測経路への分離を検討する。
6. GS CPU backendが主因と判断する前に、診断、IOP、同期、CPU rasterの負荷を切り分ける。

診断を取り除く際は、現在の解析に必要な観測機能を失わないよう、実験用buildを分離する。

5. 診断用staticカウンタのスレッド安全性

確認された問題：

- runtime診断コードに非atomicなstaticカウンタが複数存在する。
- "ps2TraceGuestWrite()"など、複数スレッドから到達する可能性のある関数にも存在する。

対応要求：

1. 各対象関数の実際の呼び出しスレッドを確認する。
2. 複数スレッドから同時にアクセスされるカウンタを特定する。
3. 該当箇所のみatomic化、スレッドローカル化、mutex保護など適切な方式を選択する。
4. 診断ログの順序や出力量への影響を確認する。

全カウンタを機械的にatomic化しない。スレッド共有がない箇所は現状維持でよい。

6. invalid 0xFF pathの暫定置換を根本解析する

確認された問題：

- "CD.cpp" ではゲストパスに "0xFF" が含まれる場合、 "\\DATA\\HK_B.BIN;1" に置き換える処理が存在する。
- この処理は元のパス生成不整合を隠す可能性がある。

対応要求：

1. 元のパスを組み立てるゲスト命令列と呼び出し元を追跡する。
2. 引数、文字列バッファ、終端文字、文字コード、sprintf等のstubの影響を確認する。
3. "HK_I.IDX"など他のファイル検索にも影響するか調べる。
4. 正しいパスが生成されない原因を特定する。
5. 暫定置換を維持したまま、隔離実験で元のパス生成経路を検証する。
6. 置換なしでも正しいアセット検索ができる状態を目指す。

原因を特定する前に現在の回避処理を削除しない。

7. R004 dynamic entryの収束性を改善する

確認された問題：

- 現在のR004は動的に到達した未登録handlerを収集し、登録・再ビルド・再実行するサイクルを繰り返している。
- 起動シーケンスを再実行するコストが大きい。
- PS2Recompのunresolved JR/JALRとfallback entryの問題は残っている。

対応要求：

1. 既存のcandidate・harvest・register情報を集約し、未登録候補の全体像を整理する。
2. candidateを関数入口、関数内block、データ混入、判定保留に分類する。
3. Ghidraの関数境界とPS2Recompの関数境界の差を比較する。
4. 静的解析から登録可能なblock入口を一括抽出できるか検証する。
5. 実行時の間接分岐targetを広く収集する方法を検討する。
6. 一括登録は、命令境界、関数範囲、同一関数内のcase/label、register tableの整合性を確認した候補に限定する。

prologue候補を無条件に一括登録しない。誤った入口を登録して実際の状態不整合を隠すことを避ける。

現在のR004作業を継続しながら、静的・動的候補収集の効率化を進める。

---

P2：再現性・開発基盤・資料の整合性

8. PS2Recomp scratch patchと再構成手順の同期

確認された問題：

- "ps2recomp-scratch-modifications.patch"は11ファイルを対象としている。
- 現行tracked sourceに存在する"/STACK:16777216"、"s4primary/s4probe"、"watch_call_diag_enabled"等の一部変更がpatchに含まれていない。
- scratch環境再構成手順がpatch適用を前提としているため、再構成後の環境と現行runnerの差が生じる可能性がある。

対応要求：

1. 固定SHAのPS2Recompを基準に、scratchとtracked sourceを比較する。
2. patchに含まれる変更と含まれない変更を一覧化する。
3. 現行環境を再現するために必要なpatch、追加patch、再生成手順を整理する。
4. patch適用だけで現行環境が再現できるか、クリーンな隔離cloneで検証する。
5. 再現結果を恒久資料へ反映する。

稼働中のscratchやrunnerを破壊しない。再構成試験は隔離cloneで行う。

9. 古い数値・状態情報の訂正

確認された問題：

- R010のheap関連で旧数値が複数資料に残っている。
- 修正後の正しい数値は以下。
  - 要求終端："0x1FCB180"
  - 不足量："0xCB180"
  - 0x2000000上限での余裕："0x34E80"
- "AGENTS.md"や"RESEARCH_RESULTS.md"に現在の進捗と一致しない記述が残っている。
- "AGENTS.md"のG1 blockerや"RESEARCH_RESULTS.md"の結論が古い。

対応要求：

1. 正しい数値の算出元を一つに定める。
2. 古い数値が残る資料を検索する。
3. 正典への参照を整理し、誤値が新しい作業へ伝播しないようにする。
4. 現在のblocker、達成済み事項、未達事項を最新状態へ更新する。
5. "memory-bank-guide.md"の更新ルールと既存資料の運用を整合させる。

作成後不変とされているdecisionは直接書き換えず、必要なら訂正・置換の新しい資料を用意する。

10. スクリプトの重複と危険なunapply処理

確認された問題：

- R010解析スクリプトなどに同名・重複したファイルがある。
- 絶対パスが複数の解析ツールに散在している。
- "r004_unapply_dispatch_entries.py"には"if True"や"or True"などの恒真条件があり、削除対象の判定が不適切。
- 既に過剰削除の事故が記録されている。

対応要求：

1. 重複スクリプトを一覧化し、正典と用途を決める。
2. 絶対パスを共通設定または引数へ集約する。
3. unapply処理を通常運用から外す。
4. 既存行とツール挿入行を区別できる安全な適用・撤回方式を設計する。
5. dry-run、変更件数、事前diff、事後auditを必須にする。
6. テスト用コピーで既存case/label/registerを誤削除しないことを確認する。

重複スクリプトを一度に削除せず、参照元・用途・結果の一致を確認してから整理する。

11. watch設定のテンプレート化

確認された問題：

- watch JSONが多数蓄積し、runごとの差分以外は似た設定が繰り返されている。
- 古いwatch設定には現行の"progress.stallSeconds: null"がなく、正常な低FPS区間で誤検知する可能性がある。

対応要求：

1. 現行watch設定を基準に共通テンプレートを整備する。
2. runごとの違いは対象アドレスと監視パターンに限定する。
3. 旧設定の再利用条件を整理する。
4. 正常なsparse tickを停止理由にしない現行規則を維持する。

監視プラグイン自体は変更対象にしない。

12. GPL-3.0と最終成果物の配布方式

確認された問題：

- PS2RecompはGPL-3.0として資料に記載されている。
- 最終成果物には単体アプリとしての配布要件がある。
- 配布可能性について設計上の結論が出ていない。

対応要求：

1. 現在使用しているPS2Recompと依存ライブラリのライセンス・バージョンを確認する。
2. 生成コード、runtime、変更patch、リンクするライブラリの関係を整理する。
3. 想定する配布形態ごとのGPL上の義務を確認する。
4. 単体配布、ソース提供、別実装への切り替えなどの選択肢を比較する。
5. Phase06以降の実装に影響する制約を設計資料へ反映する。

ライセンス上の判断は推測で確定せず、必要に応じて専門家による確認を推奨する。

---

進め方・完了条件

- 最初に最新のGit状態、current-task.tsv、稼働中build/runnerの状態を把握する。
- R004の既存作業を止めずに、独立した静的調査・比較・監査を並行して進める。
- 各問題について「確認済みの事実」「未確認事項」「原因仮説」「検証方法」「修正案」を区別する。
- 修正は小さな単位に分け、隔離検証後に採用する。
- 生成コードを変更する場合は元生成物と再生成手順を保全する。
- 破壊的な変更、既存の回避処理の削除、mainへの統合は検証根拠を確保してから行う。
- audit・build・必要なrunner検証を通した変更だけをcheckpoint commit/pushする。
- 同じ内容のtaskや資料を重複作成しない。既存の正典を更新し、current-taskの参照を整える。

最終報告で必要な内容

1. 各指摘の妥当性と現行状態
2. 実際に発見したソース上の問題と再現条件
3. 実施した検証・build・runの結果
4. 修正した内容とcommit
5. 未解決事項と次の優先順位
6. 方式Bの成立性に関する現時点の評価

問題を発見しただけで完了扱いにせず、可能なものは根拠を取得し、隔離環境で検証する。判断が必要な事項以外は、細かく作業を中断せず連続して進めること。

---

## 対応結果（2026-11-29 更新・状態の記録）

### P0-1 heap / callback stack の実装・記録の不一致

- 確定: tracked / scratch 両側で `kGuestHeapHardLimit = 0x02000000`（`ps2_runtime.cpp:95`）・`kAsyncCallbackStackFloorLimit = 0x01F00000`（`:96`）・`kDefaultGuestHeapEnd = 0x02000000`（`System.cpp:575,615`）。AGENTS.md の旧値 `0x1F00000` 記述は superseded → 訂正済み。
- 確定: `allocateGuestBlockLocked` に `allocEnd > callbackTop` の**検出専用** guard（`[r010:heap-guard]`） exists。抑止は `PS2X_GUEST_HEAP_GUARD=1` の実験 flag（既定 off）。decision 資料の「guard あり」記録は検出専用である点を明示して整合させた。
- run91 実測（`scratch/r004_gen_diag53_run91_batch.log`）: `[r010:heap-callback-summary] ... maxAllocEnd=0x1fcb180 heapLimit=0x2000000 callbackFloor=0x1f00000 minCallbackTop=0x1fd8000 minGap=0x10e80 worstGap=0xce80 allocCount=3 allocFailCount=0 guardHits=0 guard=off`
- decision の検証値との一致: 要求終端 `0x1FCB180` = 実測 `maxAllocEnd`。floor 超過分 `0xCB180`、上限での余裕 `0x34E80`（`0x2000000 - 0x1FCB180`）を実測で確認。単一算出元は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` とし、他の正典へ転記せず参照Only に統一。
- 恒久転記: `docs/ai/reference/guest-heap-allocator-layout.md` §7（watermark タグ一覧・`minGap` / `worstGap` の意味・run91 実測値）。

### P0-2 決定論性（実時間・乱数・スレッド）

- 静的棚卸しを `docs/RECOMPATIBILITY.md` §「決定論性: 実時間・乱数・スレッドの実装棚卸し」へ恒久化（確定/未確定分離）。壁時計が guest 可視値になる 5 経路、scheduler の host 壁時計依存（late-vblank 再アンカー分岐を含む）、`ps2_stubs::rand` の host static state、SaveState/LoadState 不在を記録。
- 測定手段として `[r011:state-hash]` を scratch vendor `EeScheduler.cpp` へ追加（env `PS2X_STATE_HASH=<interval>`、未設定時は無負荷）。diag54 build に含まれ **ビルド成功**（exit:0・exe 更新 2026-11-29 4:05:56）。run 間比較の実測は run92 以降。
- 未解決: IOP / GS / DMA / host static はハッシュ対象外。状態保存機構の設計未着手（Phase 08 前必須）。
- **D2 相当の実測（2026-11-29 確定・diag55 / run93-95）**: 同一 exe（diag55・`ps2EntryRunner.exe` 56,467,456 bytes @ 2026-11-29 4:32:21）・同一 ELF・入力なしの 3 run を `[r011:state-hash]` で比較 → **NON_DETERMINISTIC**。run94 / run95 の通知完了確認は `exit:0`、status `exit:0`、log tail `[run] exiting loop`、heap summary 同一、`last_pc=0x24f790`、成果物更新時刻とサイズを併せて確認済み。

```text
run=run93 hashes=126 vblank_range=100..12600 last_pc=0x24f790
run=run94 hashes=126 vblank_range=100..12600 last_pc=0x24f790 progress=13080 log=1,037,572 bytes @5:10:24
run=run95 hashes=126 vblank_range=100..12600 last_pc=0x24f790 progress=13560 log=1,037,025 bytes @5:10:28
common_vblanks=126
identical_fields=['heapEnd']
FIRST_DIFF field=ram vblank=100 run93=0x3dfc05e92559c564 / run94=0x276345c9ef648cf5 / run95=0x276345c9ef648cf5
FIRST_DIFF field=ctx vblank=100 run93=0x59110a925cf3d320 / run94=0xb9be3171e0af9d47 / run95=0xb9be3171e0af9d47
FIRST_DIFF field=sched vblank=100 run93=0x5c3d66f1da0da404 / run94=0x32a05d68e1ad4233 / run95=0x32a05d68e1ad4233
FIRST_DIFF field=eeCycle vblank=2600 run93=12779777400 / run94=12779777416 / run95=12779777400
verdict=NON_DETERMINISTIC
```

- 観測の読み取り（確定）: 全 run vblank 12600 / `last_pc=0x24f790` / heap summary 同一だが、`ram` / `ctx` / `sched` は vblank 100 から分歧し、`eeCycle` は vblank 2600 で 16 cycle 差。
- 逐次比較（確定・`tools/analysis/r011_state_hash_compare.py` 再実行）:
  - run93 vs run94: `ram` / `ctx` / `sched` = vblank 100、`eeCycle` = 2600
  - run94 vs run95: `ram` / `sched` = vblank 200、`ctx` = 300、`eeCycle` = 2600
  - run93 vs run95: `ram` / `ctx` / `sched` = vblank 100
- 現時点の解釈（未確定・要追加実験）: `ram` / `sched` が `ctx` より先に分歧するため、主因候補は壁時計由来値（`std::time(nullptr)`・file mtime→`system_clock`）の guest RAM 書き込み。host 速度依存（`EeScheduler` pacing / late-vblank 再アンカー）は RAM 分歧後に効く寄与要因の可能性がある。run94/95 同時起動の CPU 競合だけではない可能性を残す。
- 追加実験実行（2026-11-29・diag57）: 同一 exe で run97 baseline（`PS2X_GUEST_VIRTUAL_CLOCK` 無し）と run98 virtual（`=1`）を単独実行した。両者 `exit:0` / vblank 12600 / `last_pc=0x1e2ad0` / heap summary 同一。run97 log 1,016,417 bytes @06:19:39、run98 log 1,016,509 bytes @06:32:04。
- run97 vs run98 state hash 比較:
  - `heapEnd` は一致。
  - `ram` / `ctx` / `sched` は vblank 100 で分歧。
  - `eeCycle` は vblank 3200 で 13 cycle 差。
  - `verdict=NON_DETERMINISTIC`
- 現時点の読み取り（確定）: `PS2X_GUEST_VIRTUAL_CLOCK=1` は実行状態を変える（virtual on/off で guest RAM / kernel state が違う）。ただしこれは env 間比較であり、同一 env の run 間で决定論性が回復した証明にはならない。env 同一の反復実験が必要。
- 反復実験結果（run100 まで）: diag57 exe 固定で baseline 反復（run97 / run99）と virtual 反復（run98 / run100）をそれぞれ単独実行した。全 run で `heapEnd` 以外（特に `ram` / `ctx` / `sched`）が早期 vblank から一致しない。virtual-clock 反復も一致しないため、`PS2X_GUEST_VIRTUAL_CLOCK` 単独では决定論性ギャップを解消できない。


### P0-3 stub 誤分類監査

- 恒久ツール `tools/analysis/hk_stub_audit.py`、出力 `scratch/hk_stub_audit_report.txt` / `scratch/hk_stub_audit.csv`。
- 実測: 現行生成物の active stub 148・analyzer TOML の stub 166。監査指摘の「159 件」とは一致せず（現行ビルドとの差を記録）。
- 分類: `MISCLASS_CANDIDATE=66` / `UNDECIDED=1` / `LEGIT_STUB=81`。誤分類候補の例 `sceRead` / `sceClose` / `sceDmaSendN` / `malloc_extend_top` / `sceFsInit` / `sceFsReset`。
- 原因機構（確定）: `ps2xAnalyzer/src/toml_generator.cpp` の `stubs` は symbol name 由来で、`FunctionClassifier::hasRuntimeHandler(name)` は host handler 名のみ参照。命令列検証なし。
- 未解決: 66 件の semantic legitimacy 個別レビュー。ELF symtab 側は解なしとして確定: 対象 ELF は `.symtab` / `.strtab` が size 0 の strip 済み（`docs/ai/tmp/elf_section_dump.py` 実測。`.reginfo` は存在）。シンボル名由来の自動分類は不可能で、分類は命令列照合と host handler 照合に依存する。この事実は `docs/RECOMPATIBILITY.md` §移植性の制約へ転記済み。

### P1-4 / P1-5 診断負荷と thread safety

- P1-5 静的監査結論: guest memory write 経路の static カウンタ（`ps2_memory.cpp` storeScalar の watch 比較、`ps2_runtime.h` ps2TraceGuestWrite の counters）は GameThread 単一実行で、機械的 atomic 化は不要と判断（根拠: gameThread が `EeScheduler::run()` を回す、GS backend thread は guest memory を参照しない、`ps2xIOP`・audio に `std::thread` なし）。新規 heap / callback watermark は mutex 領域跨ぎのため relaxed atomic を採用。
- P1-4: `PS2X_ENABLE_AGRESSIVE_LOGS` が CMake cache で ON であることを確認。診断無効 control build と env-off 比較は未実施（full rebuild 28 分級のコスト。次サイクルで実施）。

### P1-7 静的 dispatch 候補

- `tools/r004/r004_static_dispatch_candidates.py`（恒久）。出力 `scratch/r004_candidates_static_pointer.txt` / `scratch/r004_static_pointer_report.txt`。
- 実測: functions 5582 / instruction boundaries 437041 / registered 72202 / unique code pointers 2361 / switch function 内未登録 917。applier v2 dry-run `candidates_applied=917`。
- 未実施: 917 件の一括 apply は run92 の次 blocker 確定後（動的 harvest と突き合わせてから）。
- 突合結果（2026-11-29・`docs/ai/tmp/static_vs_applied_overlap.py`）: 静的 candidate ファイルの `REGISTER_BLOCK_ENTRY` は 919 行。動的 harvest 由来の applied 系（diag49 / diag50 / diag51 の生 candidate 一覧 166 行）とのアドレス重複は **2 件のみ**。静的 pointer 走査と実行確認で見つかる住所はほぼ別集合であり、静的 batch の一括 apply は根拠が弱い（監査 item 10 の「既存行とツール挿入行の区別」「dry-run / audit 必須」の趣旨に沿って、動的確認のない batch は保留とする）。
- 静的候補の所属関数上位: `0x1FAFF0`（145 件。run91 で `0x1fff80` を通った関数）、`0x213510`（39）、`0x1F7AD0`（36）、`0x1F8B30`（36）。関数単位での部分適用（実行で到達確認済みの関数内だけ登録）が現実的な次の検証形態。


### P2-8 patch 同期（恒久化）

- 恒久ツール `tools/analysis/ps2recomp_patch_sync.py`（base SHA 照合・probe への stage・patch 出力・`--verify-probe` で往復検証）。
- 往復検証結果: `base_sha=ccc1655f4fe015b1615eb1a5d63e15acf6d69561 staged_files=12 patch_files=12 gap_files=0`（CRLF 変換は正規化して比較）。
- 旧 patch は 11 files のみで stale だった。更新 patch は 12 files（`main.cpp` を含む）。

### P2-9 古い数値・状態記述の訂正

- `AGENTS.md` §現在の G1 blocker を run91 実測基準へ更新（heap blocker 解消・R004 側が現行 blocker・数値の単一算出元を decision へ固定・watermark の恒久転記先）。§必須住所 の `kDefaultGuestHeapEnd` / `kGuestHeapHardLimit` を `0x02000000` + floor `0x01F00000` へ訂正。remote task item 9 の明示指示に基づく。
- `docs/RESEARCH_RESULTS.md` §10 の残存 blocker 行と §11 の次実行項目を最新状態へ更新（决定論性棚卸しの参照を追加）。
- 検査: `python tools/analysis/agents_pointer_check.py` → `checked=199 result=OK`。
- decision 資料は作成後不変の規則に従い書き換えず、AGENTS / reference 側だけ更新した。

### P2-10 危険な unapply とスクリプト整理

- `docs/ai/tmp/r004_unapply_dispatch_entries.py` の恒真条件（`if False else`・`or True`・`if True`）を退役 shim へ置換。
- 安全撤回ツール `tools/r004/r004_revert_dispatch_entries.py`（dry-run 既定・baseline 照合・`--apply` 後 audit）。検証: `0x247150` 対象で `targets=1 / planned_gen_removals=2 / planned_register_removals=1`、既存 entry `0x2700e0` は `PROTECT`（case/label/register 元から存在 → 削除しない）。
- harvest の恒久化: `tools/r004/r004_harvest_run_targets.py`（既定パスは tracked snapshot。`target=0x0` sentinel は既定除外）。絶対パスの集約は「既定値 + 引数上書き」の形へ寄せた。未実施: 各スクリプトの絶対パスを 1 か所の設定ファイルへ集約する作業（`tools/analysis/config/` への拡張は次の候補）。

### P2-11 watch テンプレート

- `docs/ai/reference/r004-dispatch-candidate-loop.md` §5 に必須フィールド（`logStallSeconds:300`・`progress.stallSeconds:null`）と run ごとに変わる `patterns` だけを記載。run92 の watch JSON は run91 基準で `dispatch-247150` → `dispatch-1fff80`、`state-hash` を追加しただけ。監視プラグイン自体は未変更。

### P2-12 GPL-3.0 と配布

- ユーザー指示により不採用（実施不要）。対応打ち切りとして記録。

### R004 cycle の進捗（このタスクとは別枠の継続作業）

- `0x247150` apply → run91: `exit:0` / 17分11秒 / tick 13200 / vsync 12606。`0x247150` の missing-target は消滅。
- run91 harvest（恒久ツール）: `runner_config/harvest/r004_candidates_diag53_run91.txt` = `0x1fff80`（scheduler missing-target・初出 blocker）+ `0x29a324` / `0x29a354`（既存 case/label・register 行のみ追加）。
- apply 結果: generated edits 2、register lines 3（slot `262110` / `420039` / `420051`）。audit: raw PASS、combined `runner_config/harvest/r004_candidates_diag49_53_applied.txt` = `candidate_count=80 / block_count=76 / func_start_count=4 / PASS`。selftest PASS。
- diag54 build `exit:0`（3分30秒。state-hash 追加後の再ビルド。exe 56,466,944 bytes @ 2026-11-29 4:05:56。error なし・warning は `C4819`（EeScheduler.cpp の非 ASCII。日本語コメント由来）と既存許容 `LNK4006` / `LNK4088`）。
- run92（`r004_gen_diag54_run92_batch`）: `exit:0` / tick `13200` / vsync `12680`。`0x1fff80` の missing-target は消滅（apply 有効）。次 blocker: `pc=0x23f800`（`branch_pc=0x281124`・`ra=0x28112c`）。heap / callback summary は run91 と同一（`maxAllocEnd=0x1fcb180` / `minCallbackTop=0x1fd8000` / `minGap=0x10e80` / `worstGap=0xce80`）。`black_frames` は run91 で max 176（195 sample 中 189 が 0）、run92 で max 178（188 sample 中 182 が 0）と両 run で断続的に観測（guest_vps min 5.2-5.3 / max 53）。run 間で黒枠区間の位置が異なるが、量自体は同程度。frame buffer 内容の違いか scene 遷移の違いかは未解析。
- 0x23f800 を apply（part_010 に case/label、register slot `327166` = `sub_0023F5D0_0x23f5d0`）。audit: combined 78 件 PASS・selftest PASS。diag55 build `exit:0`（2分10秒・生成物 `ps2_recompiled_functions_part_010.cpp` と `unity_0_cxx.cxx` 再コンパイル。exe 56,467,456 bytes @ 2026-11-29 4:32:21。error なし・warning は既存許容 `LNK4006` / `LNK4088`）。
- run92 の s4 harvest（次 blocker 直前）: `s4primary_obj[0x68]=READ_OK:0xab085c`、`s4primary_hnd[0x68+0x0]=0x23f800`、`+0x4]=0x23f6f0`、`+0x8]=0x0`、`+0xc]=0x0`。run91 の `{0x2000d0, 0x2000c0, 0x1fffa0, 0x1fff80}` から table 内容が進んでおり、primary 経路の read OK 値が blocker 住所と一致する。
- run93（`r004_gen_diag55_run93_batch`）: `exit:0` / 13分37秒 / vblank 12600 / state-hash 126 件 / `last_pc=0x24f790`。heap / callback summary は run91 / run92 と同一。run93 harvest: `scratch/r004_candidates_diag55_run93.txt`。s4 primary 直前値: `s4primary_obj[0x68]=READ_OK:0xab201c`、`s4primary_hnd[0x68+0x0]=READ_OK:0x24f790`、`+0x4]=0x24f680`、`+0x8]=0x1fc9e0`、`+0xc]=0x24f670`。
- `0x24f790` apply（scratch vendor）: `ps2_recompiled_functions_part_011.cpp` に `case 0x24f790u: goto label_24f790;`・`label_24f790:`・命令先頭 `ctx->pc = 0x24f790u`。register: `g_ps2RecompiledFunctionTable[343522] = sub_0024F780_0x24f780; // 0x24f790`。raw candidate audit PASS。apply 後の run94 / run95 harvest は `ALREADY_REGISTERED=1` となり、同じ住所が remaining blocker ではなく既存登録済みであることを再確認した。
- run94 / run95（diag55・決定論測定のため再実行）: `exit:0` / status `exit:0` / vblank 12600 / `last_pc=0x24f790`。run94 14分2秒 progress 13080・log 1,037,572 bytes @5:10:24。run95 13分52秒 progress 13560・log 1,037,025 bytes @5:10:28。`[r010:heap-callback-summary]` は `maxAllocEnd=0x1fcb180` / `minCallbackTop=0x1fd8000` / `minGap=0x10e80` / `worstGap=0xce80` / `allocFailCount=0` / `guardHits=0`。
- applied ledger 再構築: `scratch/r004_candidates_diag49_55_applied.txt` = `candidate_count=82 / block_count=78 / func_start_count=4 / verdict=PASS / AUDIT_SELFTEST_PASS`。apply 前 baseline（`scratch/pre_diag53_register/register_functions.cpp`・`scratch/pre_diag54_snapshot`）を使い、apply 後 harvest の `ALREADY_REGISTERED` 化で ledger から欠落する挙動を補正した。diag56 build を `r004_gen_diag56_build` で開始（`0x24f790` 登録を exe へ反映するため）。
- diag56 build 完了確認: `exit:0` / elapsed `2分0秒` / log tail で `ps2EntryRunner.vcxproj -> ... ps2EntryRunner.exe`。成果物 `ps2EntryRunner.exe` 56,467,968 bytes @ 2026-11-29 05:36:33。warning は既存許容 `LNK4006` / `LNK4088`。
- run96（`r004_gen_diag56_run96_batch`）: `exit:0` / elapsed `13分4秒` / log 1,030,822 bytes @ 05:52:49 / `last_pc=0x1fca30` / heap summary 同一（`heapEnd=0x1fcb180` / `callbackTop=0x1fd8000` / `minGap=0x10e80` / `allocFailCount=0` / `guardHits=0`）。run91-96 で `0x247150` → `0x1fff80` → `0x23f800` → `0x24f790` → `0x1fca30` と blocker が前進。
- run96 harvest: `scratch/r004_candidates_diag56_run96.txt` = `candidate_count=1` / `REGISTER_BLOCK_ENTRY=1`。`0x1fca30` range `0x1FAFF0-0x200220`。scratch vendor へ apply: `ps2_recompiled_functions_part_008.cpp` に `case 0x1fca30u: goto label_1fca30;` / `label_1fca30:`、register `g_ps2RecompiledFunctionTable[258698] = sub_001FAFF0_0x1faff0; // 0x1fca30`。raw audit PASS、combined `scratch/r004_candidates_diag49_56_applied.txt` = `candidate_count=83 / block_count=79 / func_start_count=4 / PASS`、snapshot audit PASS。
- virtual-clock 分離実験: `PS2X_GUEST_VIRTUAL_CLOCK=1` で `std::time(nullptr)` / file mtime→`system_clock` / timezone offset を固定値（`2000-01-01 UTC` 基準、timezone offset 0）へ差し替える edits を scratch vendor の `iop_cdvd.cpp` / `CD.cpp` / `MemoryCard.cpp` / `Runtime.h` / `ps2_vfs.cpp` へ追加。`snapshot_runner_sources.py` の instrumentation list に `MemoryCard.cpp` / `Runtime.h` / `ps2_vfs.cpp` を追加し tracked snapshot へ反映。patch sync 往復検証: `patch_files=15` / `gap_files=0`。
- diag57 build 完了: `exit:0` / elapsed `2分30秒` / exe 56,468,480 bytes @ 06:03:46。run97 baseline: `exit:0` / 11分49秒 / log 1,016,417 bytes @06:19:39 / `last_pc=0x1e2ad0`。run98 virtual: `exit:0` / 12分0秒 / log 1,016,509 bytes @06:32:04 / `last_pc=0x1e2ad0`。run99 baseline repeat: `exit:0` / 13分30秒 / log 1,031,378 bytes @06:46:09 / `last_pc=0x1e2ad0`。run100 virtual repeat: `exit:0` / 12分30秒 / log 1,023,410 bytes @06:59:16 / `last_pc=0x1e2ad0`。全 run heap summary 同一。
- diag57 determinism 4 run 比較: run97 vs run99（baseline 反復）は `ram` / `ctx` / `sched` vblank100分歧、`eeCycle` vblank3200分歧。run98 vs run100（virtual 反復）も `ram` / `ctx` / `sched` vblank100分歧、`eeCycle` vblank2600分歧。4 run 全体の vblank100 一致 field は `heapEnd` のみ。run99 baseline と run100 virtual は `ram` / `ctx` / `sched` が一致したが、env 反復の一致にはならなかった。
- 現時点の実験結論: `PS2X_GUEST_VIRTUAL_CLOCK=1` だけでは决定論性を回復しない。壁時計由来 guest 可視値だけでなく、`EeScheduler` の host clock pacing / late-vblank 再アンカー、host static 初期化順序、I/O 状態など他の非决定要因が残っている可能性が強い。次実験として `PS2X_SCHED_DETERMINISTIC=1` を scratch vendor `EeScheduler.cpp` に追加した。due deadline を EE cycle だけ選択、late-vblank 再アンカーを host `now` 依存から分離、`waitForEvent` を cycle-based へ分離する。まだ diag60 build 実行中で実測未検証。R004 側は `0x1e2ad0` apply / audit / snapshot / patch sync まで完了し、diag58 build 完了（exit:0 / 1分30秒 / exe 56,467,456 bytes @07:07:20）。run101 baseline 完了: `exit:0` / 12分30秒 / log 1,025,625 bytes @07:20:20 / `last_pc=0x23a330` / heap summary 同一。次 candidate `0x23a330` apply / audit / snapshot / patch sync 完了。diag59 build 完了: `exit:0` / exe 56,468,992 bytes @07:24:25。run102 baseline 完了: `exit:0` / 14分37秒 / log 1,042,719 bytes @07:45:12 / `last_pc=0x2472c0` / heap summary 同一。次 candidate `0x2472c0` apply / audit / snapshot / patch sync 完了。scheduler host-clock 固定 env `PS2X_SCHED_DETERMINISTIC` を scratch vendor `EeScheduler.cpp` に追加し snapshot / patch へ反映。diag60 build 完了: `exit:0` / exe 56,470,528 bytes @07:49:25。run103 baseline 完了: `exit:0` / 15分47秒 / log 1,059,073 bytes @08:19:18 / `last_pc=0x23f6f0` / heap summary 同一。run103 candidate: `0x23f6f0` `REGISTER_BLOCK_ENTRY` / range `0x23F5D0-0x23FDD0` / `code_loc=True`。apply 済み: generated part_010 `case 0x23f6f0u` / `label_23f6f0`、register slot `327098`、symbol `sub_0023F5D0_0x23f5d0`。raw audit PASS、combined `r004_candidates_diag49_60_applied.txt` 87件 PASS、tracked snapshot audit PASS。run104 scheduler deterministic 完了: `exit:0` / log 1,016,281 bytes @08:32:36 / `tick=6360` / `last_pc=0x23f6f0` / heap summary 同一。run103 vs run104 state-hash compare: hashes 126/124、common 124、identical field `heapEnd` のみ、`ram` / `ctx` / `sched` vblank100分歧、`eeCycle` vblank2400分歧、verdict NON_DETERMINISTIC。diag61 build 完了: `exit:0` / exe 56,471,040 bytes @09:04:35。run105 baseline 失敗: status `exit:-1073741819` / log 490 bytes @09:29:48 / tail `WARNING: GLFW: Failed to determine Monitor to center Window` before `[r004:diag] missing-stop-limit=1` / heap summary 無 / harvest candidate_count=0。run106 retry 同一 failure: status `exit:-1073741819` / log 490 bytes @10:01:57。`0x23f6f0` 通過未確認。`InitWindow` 付近の初期化 access violation が candidate起因か環境(display/GPU)起因か未分離。diag62 revert-diag61 build 完了: `exit:0` / exe 56,470,528 bytes @10:08:27（scratch vendor だけで `0x23f6f0` revert）。run107 revert baseline 実行中: status `running` @10:13:38 / log 960,518 bytes @10:20:58、初期停止未再現。
- run97 harvest 次 candidate: `0x1e2ad0` `REGISTER_BLOCK_ENTRY` / generated `ps2_recompiled_functions_part_007.cpp` / function range `0x1E20C0-0x1E2D80` / register slot 想定 `232114`（`sub_001E20C0_0x1e20c0`）。まだ apply していない。反復决定論比較が end するまで vendor 編集を保留し、次 candidate apply はその後の diag58 build へ回す。
- 運用上の発見（item 10 系）: `snapshot_runner_sources.py` は `runner_config\harvest` を rmtree して `scratch\` の `r004_candidates_diag*.txt` を再コピーする。candidate file を `runner_config\harvest` へ直接書いていた運用は snapshot で消えるため、harvest 出力先を `scratch\` 正へ変更（手順正典 §1・§2・Applied candidate 分離へ反映）。あわせて apply 後に harvest を再生成すると verdict が `ALREADY_REGISTERED` になり ledger から欠落する挙動を確認し、ledger は apply 前生成が正とする規則を記録した。

- diag61 candidate-registered run105/106 failure vs diag62 candidate-reverted run107 comparison: diag62 run107 `exit:0` / 12分33秒 / log `1,026,765` bytes @10:26:11 / `last_pc=0x23f6f0` / heap summary 同一。run107 harvest: `0x23f6f0` `REGISTER_BLOCK_ENTRY` / registered=False。candidate登録と初期access violationの相関は強いが、failure logが `[r004:diag]` 以前で終わるため初期停止地点の正確な原因は未確定。local tracked snapshotは診断として revert 済みだが、GitHub HEADの candidate commitはまだ revert していない。断定は追加の静的解析または隔離再実験まで保留する。
- diag63 run108 (`r010_diag63_runner_guard0_diag`): `exit:0` / elapsed `16分2秒` / log `1,063,014` bytes @ `2026-11-29 14:43:17` / `tick=6360` / `last_pc=0x23f6f0` / `RA=0x280dd4` / heap summary は run107 と同一。log tail は `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x23f6f0` から `[r010:heap-callback-summary]`、`[run] exiting loop` まで到達。harvest `scratch/r004_candidates_diag63_run108.txt` は `candidate_count=1` で `0x23f6f0` 1件、run107 harvest と同じ verdict。log size の増加は diag63 の追加診断出力によるもの。R010 guard regression と R004 candidate harvest の再現時条件では PASS。
- PDB exe component pair 2 run (`r013_pdb_statepair_diag64`) 完了: `exit:0`。run1 log `1,036,656` bytes @ `2026-11-29 16:16:00`、run2 log `1,033,341` bytes @ `16:27:31`。両 run `last_pc=0x23f6f0` / `RA=0x280dd4` / heap summary 同一。compare: `hashes=124` / `vblank_range=100..12400` / `common_vblanks=124` / `verdict=DETERMINISTIC` / `fields_first_diff={}`。一致 field は `ctx`, `eeCycle`, `heapEnd`, `ram`, `sched` と `parts_cpu`, `parts_gpr128`, `parts_cop0`, `parts_cop1`, `parts_cop2`, `parts_vu0`, `parts_delay`, `parts_sched`, `parts_ready`, `parts_pending`, `parts_alarm`, `parts_deadline`, `parts_ram`, `parts_heapend`。この結果は `PS2X_SCHED_DETERMINISTIC=1` を設定した同一 env 反復であり、env 無し baseline の决定論性回復を示すものではない。harvest は run1 / run2 とも `candidate_count=1` / `REGISTER_BLOCK_ENTRY`。
- 2026-11-29 17:17 時点: `r014_pdb_generated_diag64` で generated candidate B1 (`case=True label=True register=False`) を build 中。`link` pid `3844` / CPU `6637.53` sec / WS `128,581,632` bytes。link/code generation 段階で、最終 exe/map/pdb はまだ更新前。baseline PDB 成果物は `.none.*` と SHA-256 を記録済み。
- WinDbg 解析の恒久手順を `docs/ai/reference/windbg-ps2recomp-crash-analysis.md` へ追加。実際のクラッシュ捕捉時は EXE/PDB/MAP 対応確認と native/guest PC 分離を行う。

## 追加監査指摘（2026-11-29・ソース照合）

### P0-追加1: heap / callback stack 境界検査の迂回

- 現行 tracked source `runner_sources/vendor_runtime/ps2xRuntime/src/lib/ps2_runtime.cpp` で次を確認。
  - `allocateGuestBlockLocked()` は `m_diagCallbackTop.load()` を読み、`allocEnd > callbackTop` で guard hit を記録し、`PS2X_GUEST_HEAP_GUARD=1` で skip する。既定は observe-only。
  - `guestRealloc()` の隣接 free block 拡張は `allocateGuestBlockLocked()` を呼ばず、callback stack 検査も `observeGuestHeapAllocDiagLocked()` も通さない。拡張後に `m_guestHeapEnd` だけ更新し、watermark / guard / alloc stats に反映しない。
  - `reserveAsyncCallbackStack()` は `m_asyncCallbackStackMutex` の下で `m_asyncCallbackStackTop` を下げるが、heap block との重複を検査しない。
  - `excludeAsyncCallbackStackRange()` も callback mutex 側だけで top を動かす。heap 側は `m_guestHeapMutex` を使い、heap 確保と callback 予約は共通の排他区間になっていない。
- 対応状態: scratch vendor で heap境界検査を実装済み・未commit。`reserveAsyncCallbackStack()` / `excludeAsyncCallbackStackRange()` は `m_guestHeapMutex` → `m_asyncCallbackStackMutex` 順で lockし、used heap blocks overlapを検査してrejectする。`guestRealloc()` の隣接free拡張は callback top overlapを検査し、既定はobserve allow、`PS2X_GUEST_HEAP_GUARD=1`ではskip後に新規確保へ遷移する。拡張observeは `countAllocation=false` でalloc countだけ水増ししない。isolated test は完了済み。`r010_heap_guard_tests_fix2_guard0_diag` / `r010_heap_guard_tests_fix2_guard1_diag` が `exit:0` / `529/529 PASS`。diag63 exe runner regression `r010_diag63_runner_guard0_diag` も `exit:0` / log `1,063,014` bytes @ `2026-11-29 14:43:17` / `tick=6360` / `last_pc=0x23f6f0` / heap summary 同一。diag63 build `r010_heap_guard_diag63_build` は完了済み。
- 検証条件:
  - malloc → callback reserve
  - callback reserve → malloc
  - realloc in-place extension
  - top 降下後の realloc
  - boundary exact / 1 alignment overlap
  - multithread concurrent reserve / alloc
  - guard on/off
  - realloc extension watermark, guard hit, alloc count 更新
  - heap block と callback reserved range の overlap なし

### P0-追加2: R011 state hash の CPU / scheduler 対象不足

- 現行 tracked source `runner_sources/vendor_runtime/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp` の `[r011:state-hash]` は `ctxHash` として PC と 32 GPR の下位 32 bit のみハッシュする。
- 現行 `R5900Context` は tracked source `runner_sources/vendor_runtime/ps2xRuntime/include/ps2_runtime.h` に 128-bit GPR、HI/LO、HI1/LO1、SA、VU0 VF/VI/Q/P/I/R/ACC/status/MAC/clip/TPC/CMSAR/FBRST、COP0、COP2 CCR、COP1 FPU/FCR31、LL/SC、delay slot、branch PC を持つ。state hash はこれらを含まない。
- scheduler hash は件数・thread/semaphore/event flag snapshot を含むが、ready queue の順序、deadline イベント内容、pending invocation、waiter 順序、alarm 実行予定、scheduler 内部の実行位置までは明示比較していない。
- `EeThreadSnapshot`、`EeSemaphoreSnapshot`、`EeEventFlagSnapshot` は `sizeof(struct)` で raw memory をハッシュしており、padding による不定値混入リスクを排除できていない。
- 対応状態: scratch vendor `EeScheduler.cpp` に `[r011:state-parts]` component hash を追加済み。full CPU / GPR128 / COP0 / COP1 / COP2 / VU0 / delay / scheduler core / ready queue / pending invocation / alarm / deadline を出力する。比較 tool `tools/analysis/r011_state_hash_compare.py` も両行を読めるように拡張済み。未実施: component hash 付き exe での同一 env 反復、first-difference 実測。run93～104 の NON_DETERMINISTIC 判定は有効のまま維持する。

### P1-追加3: 診断無効 control build 未実施

- 現状: `PS2X_ENABLE_AGRESSIVE_LOGS` は CMake cache で ON。現行診断は build に有効。
- 未実施: `PS2X_ENABLE_AGRESSIVE_LOGS=OFF` 等の診断無効 control build、別 build directory、別 exe、同一条件比較。
- 稼働中 runner・既存 build を保護する前提で、次段階で隔離 control build を作る。

### P1-追加4: invalid 0xFF path 根本解析未完了

- `CD.cpp` の `0xFF` 検出・`\\DATA\\HK_B.BIN;1` 置換は回避策として現行維持。
- 未実施: 呼び出し経路、guest 側パス生成命令列、呼び出し元、引数、バッファ内容、string 終端、文字コード、メモリ破壊、stub 実装の影響、`HK_I.IDX` / `HK_B.BIN` 検索経路の隔離比較、暫定置換なし挙動確認。

### P2-追加5: 進捗資料の状態更新

- `docs/ai/current-task.tsv` の `2026-11-26-r004-instruction-coverage.md` 行が run92 / diag54 基準で古い。canonical `task_manager update` で現在の R004 状態へ更新した。
- AGENTS / reference / task の R004 状態を run105 / run106 / run107 まで更新した。
- local tracked snapshot、scratch vendor、GitHub HEAD の状態を分離して記録する。

### 未解決事項と次の優先順位

1. diag57 build 完了確認と run97 baseline（virtual-clock 無し）→ `0x1fca30` 通過確認と次 blocker harvest。
2. run98 同一 exe で `PS2X_GUEST_VIRTUAL_CLOCK=1` を実行し run97 と state hash 比較。固定 virtual-clock が guest RAM 分岐を消すか確認。
3. 状態ハッシュ対象拡張: 1 MB 単位 region hash、IOP / GS / DMA / host static / VU / alarm host deadline を追加。
4. 診断無効 control build（`PS2X_ENABLE_AGRESSIVE_LOGS=OFF`）との性能比較。
5. stub 誤分類候補 66 件の個別レビュー。ELF symtab 解なしは確定済みで、命令列と host handler 照合で進める。
6. 状態保存機構の設計（Phase 08 ゲート G3 前提）。D1 同一プロセス 3 回試験は reset 機構ができるまで実施不能。
7. 静的候補 919 件の一括 apply は保留。動的に到達確認済みの住所、または関数単位で境界検証できた候補だけを対象にする。

