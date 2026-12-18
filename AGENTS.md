# HokutoConvert

PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』（SLPM-66660 / 廉価版 SLPM-66941）の対戦部分を Windows ネイティブアプリとして再現し、ロールバックオンライン対戦まで実現するための調査・開発プロジェクト。

## 共通規約

言語・分かりやすい説明・実装開始ゲート・ターミナル安全・コマンド実行ルール・正典ツール（`bin/`）・コード検証の共通条・Memory Bank 運用・Git 規約は global 正典 `AGENTS.md`（`C:\Users\fujim\.config\kilo\AGENTS.md`）を参照。このファイルにはプロジェクト固有項目のみ記載する。

## 現行ソースツリー（宣言）

- **新GGPO版（現行作業ソース）**: `vendor/new-ggpo/PS2Recomp`（2026-12-18 に作業ツリー b446f36 状態から取込・main repo 追跡 372 ファイル・生成物 C++17＋register/ps2_recompiled_functions＋生成ヘッダ＋hand-written runner ソース＋ps2xStudio Font 同梱）。**third_party は非同梱**（復元手順＋SHA256 検証: `docs/ai/reference/vendor-new-ggpo.md`）。位置づけ・運用規則（改修は新GGPO版側・正典と混ぜない）・manifest 対応は同文書。
- repo 正典ソーススナップショット: `vendor/unified/PS2Recomp`（2026-12-07・ゲート承認済み着地・commit 6be68ff。以後 2026-12-16 状態 b941d5d まで同期済＝#2a/INPUT_TRACE/C1 世代まで・semantic 前・追跡 345 ファイル）。生成物（`generated/`・`register_functions.cpp`・`ps2_recompiled_functions.*`）と `third_party/` は repo 非同梱（`.gitignore` 除外・third_party は由来と SHA256 バイト同一検証済み 378/378）。**同期はユーザー決定 2026-12-18 で見送り（凍結・タイミング別途判断）**。
- build/edit 作業ツリー: `scratch/vendor_unified/PS2Recomp`（生成物 + third_party を含む・別 nested repo・push 禁止・runner ビルドはこちら）。同期方向: scratch（編集元）→ vendor/new-ggpo（新管理スナップショット）をマイルストーン時。vendor/unified へは同期しない（凍結）。scratch ツリーを repo の主ツリーへ昇格しない。
- 旧ツリー（`vendor/crash`・`vendor/fps`・`scratch/vendor`・`scratch/vendor_fps`）は削除済み。履歴文書中の旧ツリーへの言及は当時の記録であり、現行の作業場所を示さない。

## 続行手順（作業の入口）

1. `docs/ai/current-task.tsv` を読む（アクティブタスクと `next_action`。更新は canonical `task_manager`）
2. 現在の作業と blocker は `docs/ai/current-task.tsv` で確認する（本ファイルは状況依存の変化情報を持たない）。未解決一覧は `docs/ai/backlog.md` で確認する。run 単位の実測値は AGENTS.md へ書かない。
3. 対象別の入口:
   - semantic state 実装（native-first 主線）: `docs/ai/reference/semantic-implementation-design.md`（切替機構・A/B 判定基準・rollback harness）＋ `docs/ai/decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`（採用条件・実装承認・タグ）
   - R004 dispatch candidate loop: `docs/ai/reference/r004-dispatch-candidate-loop.md`
   - jump-in 欠落系統（未登録 address への self-jump spin）: `docs/ai/reference/r004-jump-in-gap-loop.md`
   - FPS / perf 調査: `docs/ai/reference/ps2-performance-baseline.md`
   - PS2Recomp 環境の再構成・L1〜L3 再現: `docs/ai/reference/ps2recomp-scratch-environment.md`
   - Ghidra 解析: `docs/ai/reference/ghidra-ee-environment.md`
   - 素材・アセット形式の実測値: `docs/ai/reference/hokuto-data-sources.md`
   - 検証手順とゲート: `docs/TEST_STRATEGY.md`、`docs/RESEARCH_RESULTS.md`
   - ISO・BIOS 入力パス: `docs/ai/reference/external-input-paths.md`
   - Memory Bank 構成・索引: `docs/ai/memory-bank-guide.md`
4. 導線の検査: `python tools/analysis/agents_pointer_check.py`

## 置き場の原則

- 状態の記録: tasks / backlog / known-issues。Status・Next Action は canonical `task_manager` と `docs/ai/current-task.tsv` で管理し、tsv を直接編集しない。
- **バックログは完了時点で消す**: 完了した項目をチェック済み（`- [x]`）として `docs/ai/backlog.md` に残さない。完了したらその時点でファイルから削除し、バックログは常に未完了の項目だけにする（ユーザー指示 2026-12-07）。
- 正典: docs/ai/reference / docs/ai/rules / docs/ai/decisions / docs/*.md / tools。恒久事実・判断・手順はそこへ書く。
- AGENTS.md には恒久事項と実働の入口だけを書く。索引・歴史的 ledger・Project Structure は memory-bank-guide / reference 側へ寄せる。
- 正典ポインタ規則の核は canonical-pointer-rule を参照。詳細索引は `docs/ai/memory-bank-guide.md`。
- ドキュメント整合更新（stale 訂正・正典入口間整合・todo stale 解消）は都度のユーザー確認なしで発見時点に最新へ更新する — ルールは global AGENTS.md「AI Memory Bank」、プロジェクト詳細: `docs/ai/rules/canonical-pointer-rule.md` §「ドキュメント整合更新」。判断そのものの変更（方針・既定化・優先順位）とは区別し、そちらはユーザー判断。

## 重要事項（本ファイルへ直接記載する必須情報）

### 実行環境（.104＝本端末・.114＝remote）

- **.104（192.168.2.104・DESKTOP-2FQON5Q）＝本端末（ローカルマシン）**。workspace `S:\Documents\Kilo_Commons\HokutoConvert` と実コントローラ（DualSense Edge）は本端末上にあり、「local runner」「local PC」といえば .104＝本端末を指す。すでに本端末上で動作中のため、.104 への SSH／リモートアクセスは発生しない（「.104 へのアクセス待ち」は blocker にならない）。
- **.114（192.168.2.114）＝別マシンのヘッドレス relay／build 検証用 — 同時に録画機でもある**. **録画プロセス（EpgDataCap_Bon・Amatsukaze・x264*・x265*）には絶対に触らない**。録画・変換サーバの稼働と予約を最優先で尊重し、ゲートを手動回避しない。HokutoConvert の使用は **投入前ホストゲート PASS 時のみ**（CPU>50%／録画プロセス稼働／空き内存<2048MB／録画予約30分以内のいずれかで FAIL・投入中止 — ゲート脚本と詳細: `docs/ai/reference/dot114-relay-build-usage.md`）。
- **並行使用方針（ユーザー決定 2026-12-16）**: .114 でよいもの（非性能の検証・決定論ゲート・再現性 run・判定ビルド等）は .114 へ回し .104 と並行実施する。直列待ちを作らない。性能 A/B・perf 判定は .104 のみ（host を混ぜた perf 比較はしない）。.114 使用前は稼働ジョブ・空き容量確認と exe・データ同一性確認を省略しない。報告は「完了した件数／総数」と「すべて完了したかどうか」を表示する。詳細: `docs/ai/decisions/2026-12-16-dot114-parallel-usage-policy.md`。
- live オンライン .104↔.114 は .104＝ローカル側（本端末・GUI・実コントローラ）／.114＝リモート側（headless・relay 経由）の P2P 構成。

### 必須住所と G1 定数

- 必須住所表（gp・ELF segment・game allocator 制御 block／関数・dlmalloc state／関数・sbrk cursor・syscall wrapper・record manager・移植側 heap 上限・初期化順序）: `docs/ai/reference/mandatory-addresses.md`（2026-12-18 本ファイルから移設・内容同一）。
- G1 heap / callback stack 定数（正典）: `kGuestHeapHardLimit = 0x02000000`・`kDefaultGuestHeapEnd = 0x02000000`・`kAsyncCallbackStackFloorLimit = 0x01F00000` — 旧値 `0x01F00000` の heap 終端記述は superseded。数値の単一算出元: `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md`（要求終端・不足量・上限での余裕は同 decision へのみ置く）。技術根拠: `docs/ai/reference/guest-heap-allocator-layout.md`。run 単位の watermark margin や guard 実験 flag は task / backlog 側の状態記録で管理する。

### 禁止事項（この調査）

症状回避だけの修正（`sub_001CDD40` の loop 回避、NULL manager を仮オブジェクトで埋める、callback 強制実行）／初期化順序の変更／heap 容量の根拠なき増量／allocator・runtime の大規模改修／**ELF・IRX 自体の変更**。修正実施は `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md` に対する判断後。

**ゲストコード／runtime ソースの変更は native-first 承認範囲内では許容**（ユーザー承認 2026-12-17・方針転換。設計正典: `docs/ai/reference/approach-native-rethink-design.md` §14）: 主軸は semantic state 抽出・構造体化で、可読性改善・サブシステム置換・決定論判定のゲーム状態一致化を含む。各実装は **env ゲート**（新挙動は既定 OFF・env ゲート無効化原則）・**決定論ゲート**・**ソース管理条件**（パッチ追跡・理由・差分・決定論影響・切り戻し記録・改変 manifest と上流更新の対応維持・commit+push 同時・ソース必須）を通す。**既定化は都度判断**（ユーザーへ戻す）。現行の実装承認条件（ゲスト改変 0 件見込み・必要時は理由/差分/決定論影響/切り戻し/env ゲートを明示、切替機構は hot path に per-frame overhead を持ち込まない）: `docs/ai/decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`。

**CPU GS フォールバック禁止・サイレントフォールバックなし（ユーザー決定 2026-12-11）**: GS バックエンドはデフォルト GPU（pcsx2gs）。CPU GS は `PS2X_GS_BACKEND=cpu`（レガシー `PS2X_GS_AUTHORITATIVE=0` も明示 CPU 指定）のときのみ。GPU 初期化失敗時はエラー終了（CPU へ黙って戻さない）。CPU GS は遅すぎて使い物にならないため、計測・run とも GPU GS 必須。詳細: `docs/ai/decisions/2026-12-11-gs-backend-gpu-default-no-cpu-fallback.md`。

### 候補リストと推奨の判断（記録規律）

- **候補リストの並び順は推奨を意味しない**。最初に書かれている候補が推奨というわけではない。並び順は列挙にすぎず、優先度・推奨として読んではいけない。
- **「推奨」は記録に明示的に「推奨」と書かれているものだけ**。候補はあくまで候補であり、推奨・非推奨の区別は記録に明記する。明記がなければ推奨は存在しないものと扱う。
- **候補を「本命」「推奨」と呼ぶには根拠（証拠・比較・トレードオフ）を記録に示すこと**。根拠なしに候補を推奨として扱わない。
- **判断待ちの候補は「自己判断で実装しない」と明記し、ユーザー判断を仰ぐ**。候補の並び順だけで判断しない。
- （由来: 2026-12-10 に列挙先頭の候補を本命と読み違え — 訂正済み。本節は再発防止の恒久ルール。）

### R004 dispatch candidate loop の恒久運用

- 状況によって変わる blocker / run status / candidate 数 / 直近 audit 値は本ファイルへ転記しない。現在作業は current-task、未解決は backlog、candidate loop 詳細は §「続行手順」の正典参照。
- local PC はクラッシュ / dispatch 調査と candidate loop だけ。FPS 調査は local runner 禁止で、必ず `.114` remote job で処理する（例外: 新規性能調査 perf-investigation（2026-12-15）のみ `.104` local — ユーザー決定・詳細 `docs/ai/decisions/2026-12-15-perf-investigation-location-dot104.md`）。クラッシュ側と FPS 側は並行で進め、`.114` を待機させない。local `ps2EntryRunner.exe` は同時に 1 本だけ。
- 速度判定 / GGPO 確認 / 本番形式 run の既定 exe = `scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe`（VS 2022 Release + LTCG/AVX2/fp:fast・正典 wrapper `tools/build/vs_main_release_ltcg.ps1`・= .114 unified-buildonly recipe・2026-12-14 ユーザー指示）。jump-in 単点サイクルは従来どおり ninja dev LTO OFF ツリー（`scratch/build/PS2Recomp_unified_dev_noltcg_ninja`）— **dev exe は性能比較禁止**（2026-12-01 rule・online wrapper の release-exe gate が dev/Custom/no-LTCG exe を `-DevExe` 明示なしで開始前ブロック）。`scratch/build/PS2Recomp`（旧 VS ツリー）と `PS2Recomp_release_pdb` は legacy。build 素性 = `build-manifests/` + `tools/build/source_manifest.py`（exe 隣 sidecar manifest・run header は `tools/run/run_log_header.ps1`）。
- dispatch / GS の作業場所: `scratch/vendor_unified` に統一（統合前の「FPS source / クラッシュ側分離」方針はツリー統合により廃止）。dispatch 改善は R004 candidate evidence overlay 限定で、静的 / Ghidra 候補の一括 apply は禁止。当面は hybrid static + runtime register。
- candidate runner fast env は local dispatch candidate loop 既定として heap / sched / state diag のみ。PERF_LOG / GS_STATS / full diagnostic は FPS・GS・heap 原因解析の個別 run だけ。
- hybrid batch 評価は registration correctness / execution confirmation / runtime stability を分離する。DETERMINISTIC は candidate が実際に呼ばれた保証ではない。当面は A 候補 1 件を基本にし、B/C 候補は同一 dispatch 系統の根拠があるときだけ 1〜3 件添える。
- 実行中 runner / build を理由なく停止しない。完了判定は status だけでなく log 末尾と成果物の更新日時・サイズを併せて見る。
- **ビルドの完了を同期で待たない**: `background_build.ps1 start` で起動したら、その場でターンを終えるか無依存の作業に進む — blocking wait（`Wait-Process`・`Start-Sleep`）と `.status` ポーリングは禁止。通知待ちの間に進める並行作業の具体例: Memory Bank の記録・Status 更新、ログとコードの解析、次工程の脚本・計測準備、ドキュメント整合維持、ツール/プラグイン保守（stale 通知対策など）、ビルドと競合しない reference 読解。ビルド対象ソース・生成物・build directory は変更・削除しない。完了は `bg-build-notify` の通知で受け、通知の state（exit:0）・elapsed・ログパスを確認し、exe の更新時刻・サイズとログ末尾で完了を実確認してから次工程へ進む。
- 低 FPS 制約: GS raster 律速が主因候補。GS 実処理・DMA/GIF/VIF・frame buffer 診断を無効化して FPS を稼ぐ方針は取らない。
- FPS 線は決着済み（歴史的方針）。FPS 作業を再開する際は `docs/ai/decisions/2026-12-01-main-gs-diagnostics-step1-nonimpedance-validation.md` と `docs/ai/reference/ps2-performance-baseline.md` の main integration admission 規則（nonimpedance gate 等）に従う。
- Snapshot 運用: `scratch/vendor_unified` を編集元、main snapshot を正典とし、snapshot 出力先だけへ恒久物を置かない。Runner watch 正典 rule: `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`。WinDbg が必要な場合は `docs/ai/reference/windbg-ps2recomp-crash-analysis.md`。
- 長時間ジョブ投入は turn を保持せず、local は terminal `.status` / milestone / `bg-build-notify` / ntfy で拾う。remote は detached launcher 既定（worker 分離・即 exit）。**launcher の呼び出し自体を agent のフォアグラウンド（bash 直呼びなど）で実行しない — `background_build.ps1 start`（-Command で remote launcher を包む）など即座に制御が戻る形を使う**（2026-12-05 事例: 直呼びで親プロセスが残留し turn が約2分ブロック）。同期は build 系統 profile でジョブ（worker）側が自動実施、run-only は非同期。`-SyncVendorFps` 引数は実スクリプトに存在しない（2026-12-10 訂正）。wakeup は想定最大＋余裕の保険を 1 本だけ持つ。FPS gate run は通知原則の例外: run 中に remote status/log を能動確認し、前回壁の通過証跡と perf サンプル十分がそろった時点で remote stop する。
- ntfy はランナー開始時と画面確認依頼時に `kilo-ntfy-send` を Priority 3 で明示的に使う。自動送信や重複抑制ロジックを build / remote スクリプトへ組み込まない。詳細 topic 解決順序は R004 正典参照。

### jump-in 欠落系統の標準手順（要点）

単点サイクル手順／env 固定 5 変数／前進判定／候補状態表の正典は `docs/ai/reference/r004-jump-in-gap-loop.md`。

- 止点の分類が先: 未登録 target への self-jump spin / semaphore wait / loop に分類してから修正に入る（根拠は採取ダンプ diff と `[guest-branch:missing-target]` ログ）。候補の列挙は静的にまとめてよい。優先順位は runtime 証拠 > refs 多数 > 隣接登録行。
- テーブル追加は常に 1 件ずつ（1 件追加 → 増分ビルド → 検証 run）。後退したら 1 件取り消し、棄却理由を候補状態表へ記録して次へ進む。一括再生成・一括登録は禁止 — 例外は return stub 型のみ（形状条件・退行時の二分探索: `docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md`）。
- 判断ゲート: jump-in 登録のテーブル行追加は本タスク範囲内で 1 件ごとのユーザー判断を不要。それ以外（wait 機構・IOP 側・入力・FPS 変更など）は単点変更案として報告しユーザー判断を仰ぐ。

### ビルド実行経路の使い分け（heavy / normal）

- **ビルドはすべて `background_build.ps1 start` 経由で実行する（増分・短時間を問わず。ユーザー指示 2026-12-11）**: `ninja_main_dev_noltcg.ps1`・`cmake --build`・MsBuild 等のビルドコマンドを agent の bash フォアグラウンドで直呼びしない。「短時間だからフォアグラウンドでよい」という例外はない。根拠: 2026-12-11 に増分ビルドをフォアグラウンド直呼びし、シェルツールタイムアウト（420s）でビルドごと強制終了され半完成状態になった（long-running run への「turn を保持しない」条は run 用でも同様に build へ拡張）。
- **長時間 build の前には高速事前チェックを必ず通す**（ユーザー指示 2026-12-18・標準手順・例外ではない — ルール正典は global AGENTS.md「ビルド監視と並行作業」）: C++ 変更＝対象 TU の syntax check / compile-only（dev 増分 `tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build`・link 不要）、スクリプト変更＝PowerShell パース確認 / Python `py_compile` 等の構文確認。見つかったエラーは修正して再チェックし、通ってから本 build へ進む。報告には実施有無・結果・本 build との所要時間の対比を含める。事例と詳細: `docs/ai/decisions/2026-12-18-build-fast-precheck.md`。
- **heavy build ＝ Strata を意図的に停止する（ユーザー決定 2026-12-18）**: heavy 経路 `background_build_heavy.ps1`/`heavy_build_run.ps1` は Strata 停止→build→Strata 復旧（RAM 確保）を行う。旧ルール「heavy build 時は Strata 停止が標準運用／Strata 稼働中の heavy 並列コンパイル禁止」（decision 2026-12-03-build-route-heavy-vs-normal・commit 49dabfd）は「ユーザー指示」と自称するが **Strata 停止条はユーザー決定ではなく agent が補筆**（根拠「RAM 実績」も実測なし＝semantic-state-mapping:522「記録に実測なし→見積り」）→ ユーザー決定 2026-12-18 で書き換え。heavy build の基準: フル／クリーンビルド、ビルド時間そのものの計測、巨大 TU を含む大量ステップ、見込み 10〜15 分超。
- **heavy build を進めるか（ユーザー決定 2026-12-18）**: **他に並行可能な作業がないなら heavy build を進める**（待機・逐次より早い）。heavy build に伴う Strata 意図的停止は**その場合の前提として受け入れる**（都度の判断仰ぎは不要）。適用順序: ① まず並行可能な作業（記録・解析・次工程準備・.114 待ちの間に進められる検証等）があるか確認 ② 並行作業がある間はそれを進め、**.114 が空くか heavy にならない経路が使えるか**を併せて見る ③ 並行作業が尽きたら待機で時間を空けず heavy build へ進む。
- **Strata 再起動 ＝ 現行構成**: build 完了後、現行構成（プロセス／ログで確認した構成）で Strata を再起動する。再起動時は**タスク名で選ばず、Actions が指すバッチ／config が現行構成と一致することを確認**する。
- **報告**: heavy build へ進んだ判断、Strata 停止・再起動の実施、**並行作業の有無の根拠**（どの並行作業がありいつ尽きたか）を報告に含める。
- **ランナーのパフォーマンス診断目的（run／計測段階）で Strata を止めない** — Strata の有無はランナー性能と関係なく、止めても計測は正確にならないのに常駐の効用を失う（この条は維持・build 段階の Strata 停止＝RAM 確保とは別物）。
- 通常ビルド（Strata 停止なし）: 増分ビルド、ランナー実行、jump-in 単点サイクル（1 件追加 → 増分ビルド → 採取 run）を回す。
- jump-in 単点サイクルの増分ビルドは ninja ツリーで行う: `tools/analysis/r004/ninja_main_dev_noltcg.ps1`、出力は `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`（迷ったらスクリプト param default を正とする・旧ツリーは 2026-12-15 削除済み、詳細 KI-20261215-48）。`cmake --build scratch/build/PS2Recomp`（VS/MSBuild ツリー・unity ではない）はサイクルでは使わない。
- 迷う場合は「計測目的か」「ビルド中に並行で進める解析・記録があるか」で判断。前者なら heavy、後者があるなら normal。

### 正典コマンド

```text
# jump-in cycle incremental build
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug>_build -Command "pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch

# full env capture runner for main jump-in cycle
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug>_run -Command 'pwsh -NoProfile -File tools/analysis/r004/main_run_capture_fullenv.ps1 -DumpDir scratch/<dump_dir>' -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch

# FPS remote submit (launch only; do not hold turn — background_build.ps1 start 等で即座に制御が戻る形に包み、
# launcher を agent フォアグラウンドで直呼びしない（2026-12-05 事例）。下行は -Command で包む内部コマンド。
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug <slug> -Profile <profile> -Detached

# harvest / state compare / audit / apply
python tools/r004/r004_harvest_run_targets.py --log scratch/<slug>_run.log --out scratch/r004_candidates_<slug>.txt --generated-dir scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated --register scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp
python tools/analysis/r011_state_hash_compare.py scratch/<prev>_run.log scratch/<slug>_run.log
python tools/r004/audit_register_symbols.py --candidate scratch/r004_candidates_<slug>.txt
python tools/r004/pipeline/r004_apply_dispatch_entries_v2.py scratch/r004_candidates_<slug>.txt --apply
python tools/analysis/agents_pointer_check.py

# Strata 隔離 run（build+run 統合入口・三層構成: heavy_build_run + ps2_build + launch_runner）
# 詳細: docs/ai/rules/script-toolification-rule.md。-ConfigName は明示必須（worker 文脈の auto-detect 不可 reliance）。
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\heavy_build_run.ps1" -Slug <slug> -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -ConfigName <strata config 名> -SkipBuild -RunnerScript tools/run/launch_runner.ps1 -RunnerArgumentsJson '<json>'
```

## フェーズと実装ゲート（本プロジェクト固有）

- Phase 00〜05 は調査フェーズ。解析報告は統合結果正典・`docs/RECOMPATIBILITY.md`・research 配下に置き、解析スクリプトは tools / docs/ai/tmp、記録は docs/ai に置く。
- Phase 06 以降（ゲーム本体・ランタイム・ネットコードの本実装）は、ユーザーの明示的な実装開始指示があるまで開始しない。方式選定（Phase 05）まで大規模実装に進まない。
- **現在地（2026-12-18 時点・ライブ状態は `docs/ai/current-task.tsv`）**: Phase 06 相当の実装＝semantic state 抽出・構造体化（native-first 主線・scheme (b) 再導出）が**実装着手承認済み・実装済**（ホスト側 capture/restore＋旧/新形式切替・ゲスト改変 0 件見込み）。**既定は新形式（semantic）・`PS2X_SEMANTIC_STATE=0` で旧形式（2026-12-18 既定化・回帰 ON vs OFF state hash DETERMINISTIC）**、切替機構は hot path に per-frame overhead を持ち込まない（分岐は起動時／セッション開始時確定・条件充足）。scheme (b) は**採用確定＋既定化**: 条件 1 充足（scope 裁定確定: 対戦到達可能 class 全称＋全 id 静的補完）、条件 2 rollback test PASS、scheme (a)（content 保存）は堅牢代替として保持。旧形式保持点＝タグ `checkpoint/old-format-ggpo-20261218`（c64e205・**指し先変更禁止**）。正典: `docs/ai/decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`＋`docs/ai/reference/semantic-implementation-design.md`（§6 切替／§7 A/B 基準事前固定／§8 rollback harness）。
- ゲート定義の正典: `docs/PROJECT_SPEC.md` §11・§14・§16、`docs/TEST_STRATEGY.md`、`docs/RESEARCH_RESULTS.md` §9・§10・§11、`docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md`。
- 各 Phase は客観的な完了条件とテスト結果を要求する。ビルド成功だけで完了扱いしない。
- G1 相当の旧 heap / record manager blocker は解消済み。現 blocker／run 状態は状況依存の変化情報のため本ファイルへ転記しない（R004 恒久運用の規則）— `docs/ai/current-task.tsv` と `docs/ai/backlog.md` を参照。手順は jump-in / candidate loop 正典参照。
- Phase 02 の PS2Recomp 適合性評価: `docs/RECOMPATIBILITY.md`。適合性が低ければ無理に採用しない。

## 入力データと著作権境界

- 原作 ISO・PS2 BIOS・抽出素材はリポジトリに含めない。ユーザー指定のローカルパスから読み込む。待受パスは external-input-paths 正典参照。
- **ソースは push/commit の除外対象にしない**。`runner_sources/generated/` の再コンパイル済み C++17（`ps2_recompiled_functions_part_*.cpp`）および `runner_sources/` の手編集ソース（GGPO セッション・charselect 同期等）は**必須ソース**であり commit・push 対象に絶対に含む（ユーザー確定 2026-12-14・詳細 `docs/ai/decisions/2026-12-14-push-scope-source-retain.md`）。除外するのは**ゲームデータ（原作 ISO・PS2 BIOS・抽出素材）とビルド生成物（binary/obj/build）だけ**。`vendor/unified/PS2Recomp` 内の `generated/` は従来どおり `.gitignore` 除外で repo 非同梱（「現行ソースツリー（宣言）」参照）。
- **新規ソースファイル追加時は `.gitignore` で黙って未追跡になっていないか必ず確認する**（落とし穴対策: 2026-12-18・`semantic_state.h/cpp` の新規ソースが生成物除外規則に飲み込まれ掛かり negation rule 追加）。手順: 追加後に `git status --short` / `git check-ignore -v <path>` で新規ファイルの追跡可否を確認し、ignored なら該当 `.gitignore` に negation rule（`!` パターン）を追加して追跡を再確認する。
- 公開・配布前に著作権・商標・素材の利用許諾を確認する（技術的実現性とは別に扱う）。注意事項は `docs/PROJECT_SPEC.md` §17。

## 静的解析環境（補足）

- 導入済み（バージョン・置き場所詳細は reference）: Ghidra + Eclipse Temurin JDK + ghidra-emotionengine-reloaded。置き場所は `S:\AppS\Ghidra_PS2`（プロジェクト外）。使い方・実測制約・MCP 判断は `docs/ai/reference/ghidra-ee-environment.md` 1 本。
- 対象 ELF（`scratch/extracted/SLPM_666.60`）は読み取り専用。Ghidra の解析結果・プロジェクト・報告は Ghidra 側置き場に置き、リポジトリへコミットしない。
- 既存 PS2Recomp 環境と生成 C++ は Ghidra 側から変更しない。Ghidra は補完であり置換ではない。
- Ghidra の出力は推定として扱い、命令・アドレス・参照関係との照合を経てから確定扱いにする。特に syscall 名・関数境界・decompiler の変数名は単独で正解としない。
