# VS 2P キャラ選択からスタートの検証（展望項目）

**Status**: 検証完了（項目1〜5・rematch 入力ありで項目2〜4 連続対戦まで実測・2026-12-16）
**Date**: 2026-12-16
**Backlog**: GGPO オンライン stage 残課題関連
**Next Action**: 残る論点（post-combat 画面の独立検出要不要・current-task.tsv 登録・vendor probe 計装の保存/除去）はユーザー判断待ち。本体検証（キャラ選択→開始→試合終了→復帰→連続対戦）は完了。

**current-task.tsv 例外の範囲（2026-12-16 ユーザー訂正）**: 本タスクファイル（手動作成・task_manager add 未経由）の「行だけ追加」のみ今回限りの例外として手追加を承認したものであり、一般的な直接編集の許可ではない。今后は新規タスク＝task_manager add、status/next_action 更新＝task_manager update、完了＝task_manager end を必ず使う。current-task.tsv 直接編集禁止は不変。なお perf-investigation 行の direct 編集は承認範囲外（内容が正しければ戻さず、以降の更新は task_manager update で行う）。タスクファイルを先に手動作成してから行追加に困る形も避け、開始時に task_manager add で作成する。

## 意図 / 背景

ユーザー指示（2026-12-16 深夜監視モード）: 展望項目として「vs2Pキャラ選択からスタート」を進める。

### 背景

1. **VS 2P 経路の到達は実測済**（追加46・2026-12-14）:
   - f3200/f3400 メニューハイライト＝VS 2P（DOWN@3000 の P0 注入がメニュー方向移動として機能）
   - P2（port 1）カーソル操作成立（RAOH→SHIN→REI と P2 方向入力に同期して変化）
   - per-port 独立性確認（1P は KENSHIRO のまま不変・P2 入力は青グリッドのみ動かす）

2. **キャラ選択同期 frame-tagged 再設計は実装・検証済**（追加72・2026-12-15）:
   - Release LTCG 検証 PASS（3条件すべて drift 0・checksum rate 1.0・entry-gate MATCH）
   - 旧 csSync ordering 方式の drift（aligned 724f / 無入力 86f / 非対称 1474f）が frame-tagged 方式で 0 に解消
   - entry-gate: blackout 解除（battle entry）で両 seat hash 交換→MATCH→GGPO 開始

3. **試合終了後の挙動は未検証**:
   - 設計書（ggpo-battle-integration-design.md §7.3）: rematch は新規 session（§128「rematch は新規 session」）
   - 実測（ggpo-hid-controller-test.md）: 「試合終了後自動停止CPU戦」観察—online runner は scene/match/CPU 遷移を日志しない・logs から確認不能
   - post-match 遷移は START 30000/45000 で発火（mc_battle_verify_1・vblank 1100 以降 [MC] ゼロ）

### 検証項目

1. **VS 2P キャラ選択から開始できるか**:
   - 入力同期・frame-tagged 同期・battle entry gate が成立するか
   - drift・checksum 一致で確認

2. **試合終了後の動き**:
   - 試合終了（勝敗確定・試合終了画面・次画面遷移）の検知方法
   - その時点の状態を記録

3. **キャラ選択復帰**:
   - 試合終了検知後に、再度キャラ選択時の動作へ戻せるか
   - 戻す場合の再同期手順と drift・checksum 一致を確認

4. **連続対戦**:
   - キャラ選択→試合→キャラ選択→試合で2試合目以降も成立するか

5. **阻害要因と代替案**:
   - 戻せない場合の阻害要因と代替案（再起動要求、snapshot 再LOAD等）と根拠を記録

### 完了条件

- 「試合終了検知→キャラ選択動作へ復帰」を含める

## 調査結果 / 変更内容

（調査中・記録は後述の「調査結果」節に追記）

## 条件

- 採取・検証は判断待ちにせず自律的に進める
- 主線の測定・build を汚染しない範囲とし、CPU競合を入れる作業は主線の待ちが終わるまで保持
- 同時に検証可能な内容は、.114 事前確認（CPU使用率・録画中でないこと）とソース同一性確認のうえで .114 も使用
- 既定挙動の変更、削除、外部接続の実実施、システム設定変更は行わない
- 実装の既定化は検証PASSと承認後
- Strata は停止しない
- 変更前に現状態をコミットして保全し、対象ファイルだけ明示ステージ
- commit と push は同時、ソース必須
- ドキュメント整合チェックを完了条件に含め、正典入口（AGENTS／backlog／current-task.tsv／todo／reference／runbook／decisions）を検索して同じ作業で整合
- 直せない既知不整合は必要な承認と一緒に報告
- 報告に「完了した件数／総数」と「すべて完了したかどうか」を表示
- 判断待ちには推奨と理由・経緯・条件・数値を付ける

## 調査結果

### 検証項目 1: VS 2P キャラ選択 → battle entry — **PASS**（2026-12-16・判定 exe = Release LTCG bbcc266・manifest 3b060199d62590d3・run-exe-gate RELEASE_OK）

2seat online（csSync frame-tagged ON・`PS2X_ONLINE_CHARSELECT_SYNC=1`）＋ VS 2P asset LOAD 4400＋ObsChecksum：

- **entry drift 0**（seat1=5505 / seat2=5505）
- **checksum rate 1.0**（common=1496・matched=1496・diff=0）
- **entry-gate MATCH**（hash `0x15adf9999b186a51` → starting GGPO・両 seat）
- **inBattle=1** at loop end（battle が target まで維持・session 確立）
- run: `vs2pv_nav_p2`（nav mode・target 7000・P2 存在 asset v2・`docs/ai/tmp/vs2p_verify_run.ps1`）
- 比較: `python docs/ai/tmp/csync_verify_compare.py scratch/vs2pv_nav_p2_seat{1,2}_err.log` → RESULT: PASS

### 重要 finding: VS 2P asset は **P2 存在状態**で dump しなければならない

- **v1 asset**（`scratch/runs/vs2p/asset_4400_vs2p.bin`・rdram `0x960c2c20064637a1`・single-seat 参照 run で **P2 script 無**＝dump 時点 P2 port 不在・useP2=false）: 2seat csSync の nav / script 両モードとも **FAIL**（inBattle=0・battle entry 無し）。charselect 画面が「KENSHIRO 1P / SELECT YOUR CHARACTER」で停留（capture f4500/f4650 不変）。
- **v2 asset**（`scratch/runs/vs2p/asset_4400_vs2p_p2.bin`・rdram `0xd76f72c411ce136a`・single-seat 参照 run で `-InputP2 4580:4620@START`＝dump 時点 P2 存在）: 2seat csSync nav **PASS**（上記 drift 0・rate 1.0・gate MATCH）。
- **帰属**: csSync のルーティング（own→own-buffer・peer→peer-buffer・両ポート常時注入）は正常（v2 asset で動作実証）。blocker は **asset 状態側**: P2 port 不在状態の charselect はゲームが進行させない（VS 2P は両者確定前提のため P2 不在では確定フローに入らない）。v1 は無効な VS 2P 起点 asset だった。
- **恒久手順**: VS 2P asset は P2 を存在させて dump する（single-seat 参照 run に `-InputP2`、または 2seat 参照 run）。`vs2p_asset_run.ps1` は **v2 方式（`-InputP2 4580:4620@START` 追加・asset `asset_4400_vs2p_p2.bin`）へ更新済（2026-12-16）**。v1 asset（`asset_4400_vs2p.bin`・P2 不在）は無効として残置（対照証拠）。

### 単機 control（ゲーム側 VS 2P フローの独立検証）

- 単機（csSync OFF・asset LOAD 無し・自然 boot）: P0 nav（DOWN@3000→VS 2P メニュー→START@3500→charselect）＋ P0 nav START 確定 ＋ P2 script START@4580 確定 → **battle entry 5581**（のち peer sync failed＝peer 不在・loop end）。
- 結論: VS 2P charselect→battle はゲーム側で START 確定により成立する（csSync 非依存）。2seat 側は v2 asset で成立（上記）。

### 検証項目 2-4（試合終了検知 / キャラ選択復帰 / 連続対戦）: **未検証・原因切り分け済**

- long run `vs2pv_long`（nav mode・target 30000・P2 存在 asset v2）**完走**: `loop end frames=30000 inBattle=1`・**battle end 0 回**。battle 窓 5505→30000（session 24496 frame）で**idle 入力（nav 窓経過後は攻撃なし）では試合が終了しない**（KO に至らない）。
- session 安定性: **checksum rate 1.0**（common=24496・matched=24496・diff=0）・drift 0・gate MATCH → 2seat VS 2P online session は長時間 battle でも決定論的・安定（desync なし）。
- **原因切り分け**: 試合終了（scene≠2・`[online] battle end`）は試合が実際に終了すること（KO／判定）を要する。idle 入力は試合を終結させない（本 control run で実測＝idle は終結せず）。runner の battle end 検知コードは存在する（main.cpp:2031 `readScene != 2` → shutdown）が、試合が終了しないため未発火。game 側 post-match charselect 復帰は single-seat auto-op（格闘あり）で実測済み（mc_battle_verify_1: KO により battle→charselect 遷移）。
- **格闘入力 run（`vs2pv_fight`・target 25000・両 seat mash（approach＋SQUARE mash・`-InputScriptFile`）・P2 存在 asset v2）**: 戦闘は triggered した。f16000 で KENSHIRO vs RAOH ＋ Counter Hit（攻撃が当たっている）、f20000 で「1WIN / PLAYER SELECT / STAGE SELECT」の post-combat 画面（ ラウンド勝利＋rematch select）。**しかし runner の scene ベース battle end 検知（scene≠2・main.cpp:2031）は未発火**: 両 seat `loop end 25000 inBattle=1`・battle end 0 回・checksum が 25000 まで流れる（session 維持）→ post-combat rematch-select 画面は **scene=2 のまま**（または scene 読取 untrusted）であり、scene 遷移による試合終了検知がこの画面をカバーしない。決定論: **checksum rate 1.0**（common=19496・matched=19496・diff=0）・drift 0 → mash 対戦でも session は決定論的。
- **未検証（更新）**: online 2seat での (2) 試合終了検知（scene≠2 battle end）・(3) キャラ選択復帰（scene=1）・(4) 連続対戦（2戦目 battle entry）は仍未検証。切り分け結果: scene enum（0x30bfc1）信号は post-combat rematch-select 状態に不十分（同画面は scene=2 のまま）。ラウンド勝利/rematch-select は scene≠2 遷移ではない。
- **次回手順（推奨）**: (a) env-gated scene-enum trace 計装で post-combat 画面の enum を読み（scene=2 か untrusted かを弁別）、(b) 試合終了の正しい信号（scene enum か他アドレスの match-state flag か）を確定してから charselect 復帰＋連続対戦の run を再実行。推測で実装しない。

### 検証項目 2-4 信号弁別実測（scene-enum trace・2026-12-16・判定 exe manifest 6f2cf1be489e5450・run-exe-gate RELEASE_OK）

env-gated scene-enum trace（`PS2X_ONLINE_SCENE_TRACE=1`・既定OFF・既定挙動不変）を main.cpp online loop に追加し、2seat 格闘入力 run（`vs2pv_scenetrace`・target 21000・csSync ON・v2 asset・mash 入力）で post-combat 画面の enum を弁別：

- **scene-trace 結果**: frame 0 enum=0（attract）→ frame 4627 enum=1（charselect）→ frame 5505 enum=2（battle・trusted・raw=2,2,2,2）→ **以降 frame 21000 まで変化なし**。post-combat／rematch-select 画面（capture f20000 で「1WIN / PLAYER SELECT / STAGE SELECT」実視確認）も **enum=2（trusted）**。seat2 も同様。
- **結論**: post-combat 画面は scene=2（trusted）であり **scene enum は試合終了信号ではない**（scene≠2 検知が不発の理由を確認）。readScene untrusted でもない（quad 一致・trusted）。
- **決定論**: entry drift 0（5505/5505）・checksum rate 1.0（common=15496・matched=15496・diff=0）・gate MATCH `0x15adf9999b186a51` → 格闘対戦も決定論的・安定。
- **試合終了信号は未確定**: scene enum を除く match-state flag（候補: gate_8744 `0x2FC7B4` / gate_874c `0x2FC7BC`・意味未確認）のアドレス特定は静的解析（逆アセンブル）を要する。推測で実装しない。
- **連続対戦（項目3-4）の追加阻害**: ゲームは post-combat 画面で停留し charselect へ自動復帰しない（rematch 入力なし）。項目3-4 は rematch 入力スクリプト＋試合終了信号の両方が必要。

### 試合終了信号 runtime 差分観測（rdram snapshot diff・2026-12-16・manifest 5aa7bfb2c4a7523f）

主軸を runtime 差分観測とし、raw rdram multi-frame dump（`PS2X_ONLINE_RDRAM_DUMP_FRAMES` 既定OFF・snapshot のみ・per-frame cerr なし）で battle〜post-combat を frame 16000/17000/18000/19000/19500/20000/20500 で snapshot（run `vs2pv_rddump`・21000 loop end）、offline word 差分（`docs/ai/tmp/rdram_diff.py`・`rdram_narrow2.py`）で絞り込み：

- **隣接 frame 差分（word 数）**: 16000→17000=1,039,865 / 17000→18000=320,085 / 18000→19000=293,989 / 19000→19500=16,083 / 19500→20000=325,535 / 20000→20500=310,544。post-combat（20000→20500）でも 31 万 word が変動＝post-combat 画面に継続 animation があり「post-combat で安定」の素の diff 判定が不可能。
- **的を絞った絞り込み**（stable_post=20000==20500 ∧ changed=16000!=20000）: 757,011 word。window（19500!=20000）でさらに絞ると 36,630 word。候補は 0x2fcxxx／0x308xxx（allocator・game state 構造体・float 行列）に集中し、単一の match flag に収束しない。
- **結論**: raw rdram 差分では試合終了 flag を cleanly 単 isolation できない（heap/allocator 変動と post-combat animation が候補集合を支配）。gate_8744/874c は gp-relative アクセスで absolute xref が頭打ちの既往あり（ユーザー指示 2026-12-16: match-state 候補と断定しない・同じ absolute xref 探索を主軸にしない）。
- **次の判別手段（未実施・記録）**: (a) 遷移 frame 近傍の密 dump（10 frame 間隔）で正確な KO/結果遷移 frame を特定し、その frame のみで変化する word を抽出。(b) 已知の状態変数群（scene enum 近傍・match-state machine 候補）の遷移 trace 拡張。(c) 静的解析は gp-relative の限界を踏まえた新的判別法（reader/writer を runtime 計装で特定）でのみ実施。推測で実装しない。
- **裁定（2026-12-16 ユーザー）**: probe 計装は **scene-trace 保持・rdram-dump 除去**。rdram-dump 除去のコード変更は進行中ビルドと競合しない-build 完了後に実施し、除去時はドキュメント整合チェック＋検証runを完了条件とする（再ビルド要否は §rdram-dump 除去箇所特定参照・今夜スケジュール影響は明示済み）。scene-trace は恒久保持。

### 検証項目 2-4 連続対戦実測（rematch 入力あり・run `vs2pv_rematch`・2026-12-16・manifest 5aa7bfb2c4a7523f）— **完了**

rematch 入力（post-combat 画面で START@20300＋START@20600・`vs2p_rematch_p1/p2.txt`・frame-tagged）を与えた 2seat run で項目 2〜4 を実測：

- **フロー成立**: battle entry f5505 → 試合終了・post-combat（scene=2）→ rematch 入力で scene 2→1（charselect 復帰）f20425＝**scene≠2 検知が発火し session shutdown** → rematch 確定で scene 1→2（2戦目 battle entry）f21303＝**新規 session・entry-gate MATCH**。
- **決定論**: entry drift 0（5505/5505）・checksum rate 1.0（common=14922）・両 battle entry gate MATCH（1戦目 `0x15adf9999b186a51`・2戦目 `0x661f2ad873583b9a`）・seat1/seat2 同 frame（20425/21303）。
- **訂正（前節の「scene enum は試合終了信号ではない」の精査）**: 実測では **scene enum（0x30bfc1・scene≠2）は session 終了信号として機能する**。post-combat 画面（1WIN/PLAYER SELECT）は scene=2 のまま＝battle session の sub-state であり、session 終了は charselect 復帰（scene=1）で発火する。従って既存の scene≠2 検知（main.cpp:2031）は正しく**新たな match-state 信号は不要**。前 run（vs2pv_scenetrace）で不発だったのは rematch 入力が無く scene が 2 のまま停留したため（検知ロジックの欠陥ではない）。rdram 差分観測は「別 signal の探索」だったが、結果は既存 scene≠2 で十分と判明。
- **項目2〜4 完了**: 試合終了検知（scene≠2 が charselect 復帰で発火・session shutdown）、キャラ選択復帰（scene=1）、連続対戦（2戦目 battle entry・新規 session・gate MATCH）を実測確認。
- **残る論点**: post-combat 画面そのもの（scene=2）を独立検出する要不要は未定義（session 管理は charselect 復帰で成立するため必須ではない）。rematch 入力は START 2 発で成立・決定論維持。

## Verification

- **判定 run**: `vs2pv_nav_p2`（Release LTCG・csSync ON・v2 asset・target 7000）。比較 `csync_verify_compare.py` → PASS（drift 0・rate 1.0・gate MATCH・common=1496）。
- **連続対戦 run（項目2〜4）**: `vs2pv_rematch`（rematch 入力 START@20300/20600・target 22000・manifest 5aa7bfb2c4a7523f）。charselect 復帰 f20425（scene≠2 発火・session shutdown）＋2戦目 battle entry f21303（新規 session・gate MATCH）。drift 0・rate 1.0（common=14922）。
- **rdram 差分 run**: `vs2pv_rddump`（frame 16000〜20500 dump・manifest 5aa7bfb2c4a7523f）。raw 差分は候補集合過大で単一 flag に収束せず（次節参照）→ 結論は既存 scene≠2 で十分。
- **control**: 単機 `vs2p_ctl_seat1`（battle entry 5581・peer 不在で終端）。
- **失敗対照**: `vs2pv_nav` / `vs2pv_script`（v1 asset・P2 不在）→ FAIL（inBattle=0）。asset P2 存在が決定変数であることを実測で分離。
- **ログ**: `scratch/vs2pv_nav_p2_seat{1,2}_{out,err}.log`・`scratch/vs2p_ctl_seat1_err.log`・`scratch/vs2pv_nav_seat{1,2}_err.log`・`scratch/vs2pv_script_seat{1,2}_err.log`。
- **asset**: `scratch/runs/vs2p/asset_4400_vs2p.bin`（v1・P2 不在・無効）/ `asset_4400_vs2p_p2.bin`（v2・P2 存在・有効・46,911,950 B）。

## 既知の不整合（報告要・承認付き）

- **current-task.tsv へのタスク行登録ができない**: 本タスクファイルは手動作成（commit 91eced9）されており `task_manager add` が「task file already exists」で拒否、`task_manager update` は「no row for this task in current-task.tsv (task file only)」で行なしを報告するだけ。task_manager.py（正典 `S:\Documents\Kilo_Commons\Common_Operations\bin\task_manager.py`）を全読し確認した結果、**既存タスクファイルに対して TSV 行を追加する正規手段は存在しない**（`add` はファイル新規作成＋行追加、`update` は既存行のみ更新、`receive` はリモートタスク用・既存ターゲット拒否、`end` は行削除）。AGENTS.md 規律（current-task.tsv を edit ツールで直接編集しない）のため手編集による強行登録は行わない。**必要な承認**: (a) ユーザー承認下的 current-task.tsv への行 1 件手追加、または (b) ファイルのみ追跡（TSV 行なし）の容認。いずれかの方針判断を仰ぐ。本検証の停止理由にはしない（指示どおり）。
- **vs2p_asset_run.ps1 v1 asset の残置**: v1（P2 不在・無効）asset `asset_4400_vs2p.bin` は対照証拠として残置（削除しない）。v2（P2 存在・有効）が `asset_4400_vs2p_p2.bin`。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
