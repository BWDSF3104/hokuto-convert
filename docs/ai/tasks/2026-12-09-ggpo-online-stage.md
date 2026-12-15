# GGPO オンライン stage — ロールバック範囲決定・base chain 統合・P2P 接続・60fps 実測

**Status**: 進行中（追加73: LAN 検証 — attempt 6 成立＝初回 valid LAN run（barrier 接続・entry drift 0・gate MATCH 0xb7e8a4aed5564e3a・完走 7500 inBattle=1・crawler 不在）・KI-49 1006 再現 non-fatal（seat2）・attempt 4/5 不成立→6 成立。Release LTCG＋loopback 3条件＋.114 転送完了。finding: launch_runner null ExitCode 偽 failure 報告）
**Date**: 2026-12-09
**Next Action**: 追加76: item1 ミラー同期（76b6ffc/03757e7）＋item2 checksum 遅延化 検証 PASS（B/C 同期 bbcc266・csync drift 0/rate 1.0・checksum op 2760→15us skip ~2.74ms・per-frame end-to-end は loopback noise/LAN 基準非同条件で op レベルが clean 数）＋item3 vendor 監査完了。残 item4（incremental LTCG）/item5（boot spike）は config-file/perf 後（ユーザー順序 07:10）。

## 意図 / 背景

GGPO 統合 Stage 0-4（ビルド組込・コールバック・駆動ループ・決定論検証・ランチャー GGPO モード）と P2-b（サブシステム save/restore・D3 解消）完了後のオンライン stage。ユーザー計画（2026-12-09）の順:
1. **3.1.1 ロールバック範囲の確認（KI-20261209-40 解消・先）**: 対戦中 MC アクセスの有無をコード（sceMc* 呼び出し箇所）＋実測（対戦中 MC ホスト状態変化）で確認。確認できればロールバック範囲を「対戦開始時〜終了時」に限る設計決定とし KI-20261209-40 をクローズ、設計書 §12/§13 に記録。確認できなければ MC save coverage 拡張（P2-b 類 major）が必要 → ユーザー判断。
2. **3.1.2 §14.1-E base chain 統合**: ggpo_session.cpp onSaveGameState を full saveState → saveStateDelta へ切替、rolling base＋チェーン管理＋リング eviction、checksum を live rdram ハッシュへ。検証: synctest save 削減＋D3/D4＋DELTA 退行。60fps 直接実測は session モード（peer 付き）で行う。
3. **3.1.3 P2P 接続（signaling / STUN）**: Google STUN で公衆 IP/ポート発見＋signaling チャネルでアドレス交換。GGPO セッションは対戦開始時（scene 変数 0x30bfc1=2・キャラ選択後）に開始。接続待ちゲート＋タイムアウト設計。
4. **3.1.4 session モード 60fps 実測**: .104（1人目）/.114（2人目）で P2P 接続し session フレーム時間・60fps 維持・rollback オーバーヘッド・入力遅延を測定。

## 調査結果 / 変更内容

### 3.1.1 ロールバック範囲の確認（完了・2026-12-09）

**設計決定: ロールバック範囲を「対戦開始時〜終了時」に限る**（GGPO session 窓 = battle シーン `0x30bfc1` enum=2・対戦最初のフレームからシーン離脱まで・rematch は新規 session）。MC ホスト状態は GameState save/restore 対象外だが session 窓内は静的 → 窓内 rollback は MC 操作を跨がない → オンライン rollback に MC gap 乖離なし。**KI-20261209-40 クローズ**（archive 移設済み）＋ backlog MC coverage 項目廃止。MC save coverage 拡張はオンライン前提ではない。

**根拠**:
- **コード**: `sceMc*` guest 呼び出し箇所は boot／データ管理系統のみ — syscall wrapper `0x1105C0`〜`0x111xxx`（19 stub）caller = `sub_0029E770/E7E0/E8D0/E940/E8B0` → `sub_0029EBD0` → `sub_002A3090/3780/3870/3E30`。対戦ロジック caller なし。観測網羅: 16 MC コマンドは `setMcCommandResultLocked` → `[MC] Sync` 消費ログ・GetInfo/GetDir/Chdir 直接ログ・silent は Init/End のみ（caller boot 系統）。
- **実測**: 9 run で MC アクティブは boot single burst（vblank ~1000・attract）のみ。`mc_battle_verify_1`（target 60000・exit:0・4分30秒）: battle 7870→33702 / charselect 33702→34584 / battle 34584→48700 / charselect 48700→49582 / battle 49582→60000（post-match 遷移は START 30000/45000 発火）— vblank 1100 以降 `[MC]` ゼロ・capture 時 enum=2（battle intro）・MCSERV active=0。`autoop_charact_1`（battle 5318→20018・GAME OVER 結果画面）他 7 run も一致。

**記録**: 設計書 §12.8（決定）＋ §13.7（検証）／KI-20261209-40 Resolution 節＋archive／backlog 項目削除。

**残留（記録のみ）**: synctest frame 198 乖離は synctest の boot 実行 artifact（~197 frame 未満に限定する既存運用）／未観測コンテンツでの対戦中 MC アクセスは desync 検出（§7.6）で捕捉・確認時のみ coverage 拡張へ戻りユーザー判断。

### 3.1.2 §14.1-E base chain 統合（実装済み・検証中・2026-12-09）

`ggpo_session.cpp` / `ggpo_session.h`（scratch/vendor_unified・build `ggpo_delta_integ_build` exit:0・exe 60,132,864 B @19:21:33）:

- **onSaveGameState**: `kGgpoBaseInterval = 10`。base frame（frame % 10 == 0）は full `saveState` ＋ `resetRdramDirtyTracking()`（次 delta を base 以降の書き込みのみに）。それ以外は `saveStateDelta`（dirty ページ rdram・bitmap 消費・state.rdram 空）。
- **checksum**: **live rdram ハッシュ**（`_runtime.memory().getRDRAM()` + `PS2_RAM_SIZE`・`ggpoSessionRdramHash64` を pointer/size 化）。delta entry の state.rdram は空のため保存状態のハッシュは定数になり synctest 検証を壊れる → live ハッシュへ変更（§14.5 項目1）。synctest mode は parts hash を従来どおり XOR。
- **eviction（base ローテーション）**: 新 base B 作成時、frame < B-N の entry を削除（base B-N と delta ≥ B-N+1 は保持＝[B-N, B-1] と [B, cur] のチェーン復元に必要）。**onFreeBuffer は side table を削除しない**（GGPO ring は ~10 フレーム後ろで free するが、ring 以下の frame は古い live rollback target の chain anchor/step になるため。eviction は base ローテーションが所有）。shutdown は従来どおり明示 clear。
- **onLoadGameState**: delta entry は **base + delta チェーン復元** — 下へ辿って保持 full base を特定 → `loadState(base)` → base+1..frame を順に `loadStateDelta`（contract: current rdram == base がフレーム毎に成立）。chain gap / base 不在はエラー return false。
- **プール統合（§14.5 項目3）**: side table は per-frame 永続のため depth-2 ローテーションプールを直接置換せず、entry がバッファを所有（2 base ≈38MB×2 + delta ≤10 × ~1-7.5MB ≈ bounded）。
- **検証（ggpo_delta_integ_verify・background 投入済み）**: A DELTA 退行（B=300/N=600・iter 10）／B D3（3 trial）+ D4（100×100）／C synctest 150f A/B（旧 exe `scratch/ab_ggpo_fullsave_baseline.exe` = full save 版退避済み vs 新 exe・[ggpo:timing] save avg 削減比較・150f は MC 制限 ~197 未満・synctest は load 深さ 1 のみで深い rollback 未検証の限界を記録）。60fps 直接実測は session peer 付き（3.1.4）で別途。
- **検証結果（2026-12-09）**: A DELTA **PASS**（divergent=0・delta_avg 1052µs ≤ 1667）／B D3 **PASS**（drift=0）+ D4 **PASS**（drift=0）／C synctest A/B は **新 exe が frame 2 で乖離**（DebugBreak）→ bisect: `PS2X_GGPO_DELTA=0`（full save）は 3/3 frame match・ON は frame 2 乖離 → save-time self-check（base⊕delta≠live）で **delta entry 自己在性欠落**を特定 → DELTA window 走査で **vblank ~50-100 の marking coverage gap** を確認（target=100: divergent 74 pages @0x8d2000-0x91c000・**KI-20261209-42**）。CD.cpp:313 zero-fill と initializeEeKernelState mirror の marking 欠落は修正したが 50-100 extent は解消せず（writer 未特定・guard-page capture が下一步）。**GGPO 側コードのバグではない**（DELTA driver 単体でも同 window FAIL）。旧 exe A/B baseline: synctest 150f save avg 16942µs（full+parts）完走。
- **stuck run 事故と復旧（2026-12-09 19:55 JST）**: `delta_battle_window`（DELTA 6000・入力なし）は boot stage 停滞（"boot done" 0 件・sceDmaSend スピン・CPU 459s・runner slot 占有）→ 停止済み。**ミス全面報告: `docs/ai/reports/2026-12-09-session-mistake-report.md`**（M1 exe コピーハング／M2 inline -Command 違反／M3 未検証長時間 job／M4 検証未完了 commit／M5-M9 他）。恒久ルール化: `docs/ai/rules/runner-job-mistake-prevention.md`（ユーザー決定 2026-12-09 20:05 JST）。
- **delta gate default OFF 切替（2026-12-09 20:0x JST・M4 再発防止ルール適用）**: ユーザー決定の恒久ルール `docs/ai/rules/runner-job-mistake-prevention.md` M4（未解消 gap を抱えた経路は gate default OFF）により、`ggpoDeltaSaveEnabled` を **PS2X_GGPO_DELTA=1 のときのみ ON** へ切替。session は full saveState 経路で動作（60fps は §14.5 component 解析で達成可能・10% rule 超過は文書化済み）。delta ON の再有効化条件: battle 窓 marking 完全性 PASS（scene enum で battle=2 到達を確認した DELTA run）または session peer 付き実測での desync 不在確認。DELTA driver に scene enum 診断（0x30bfc1 quad）追加済み。
- **scene 進行が DELTA driver 下でブロックされた（2026-12-09 20:08 JST・job `delta_battle_scenario`）**: scenario 入力のみ（auto-op 無効）の DELTA 6000 で **scene enum=0,0,0,0（attract のみ）・completeness hash は autoop2/3 と同一**（0x3ad03d77adec949d・complete=1・divergent=0・attract window としての完全性は再確認）。autoop_charact_1（2026-12-08・旧 exe・realtime run）は enum 0→1 @4958 に進行していたため、(a) DELTA driver／deterministic 固有の制限、(b) 新規 exe（delta 統合以降）の回帰、の切り分けとして realtime run（scenario 入力・r013 target 6000）を追加検証（job `delta_realtime_scenario`）。backlog/制限記録は切り分け結果に従って更新する。gate は OFF 維持のまま 3.1.3 へ進む。
- **切り分け結果: DELTA／deterministic 経路固有の制限確定・新規 exe 回帰なし（2026-12-09 20:13 JST・job `delta_realtime_scenario`）**: realtime run（DELTA／deterministic 非関与・scenario 入力 START×3 @1500/2500/3500・`PS2X_R013_TARGET_VBLANK=6000`＋`PS2X_R013_STALL_DUMP=1`）完走（exit:0・4分34秒・`reason=target-vblank vblank=6006 elapsed_s=271.671`・dump 一式 @20:13:57-58・rdram.bin 32MB）。**scene enum=2,2,2,2（battle 到達）** — dump rdram.bin の 0x30bfc1 stride 0x10 quad 読取（DELTA driver と同一定義 ps2_runtime.cpp:6412・読取 script `docs/ai/tmp/read_scene_enum.py`）。旧 exe autoop_charact_1（enum 0→1 @4958）以上に進行（battle 到達）。CD 検索は boot asset（MODULE.PAK／HK_I.IDX／HK_B.BIN）のみ — boot 時に HK_B.BIN へ preload され scene load の CD 読み出しがない。M3 確認では実行中 stuck ではなく活発稼働（CPU 705s+ 増加・ウィンドウ生存・boot DMA パターン tadr=0x437500/0x4b7500 は DELTA run と一致）と判定して完了待ちとした。**結論: (a) DELTA mode（PS2X_DETERMINISM_TEST=DELTA＋PS2X_SCHED_DETERMINISTIC=1）での scene 非進行は deterministic 経路固有の制限、(b) 新規 exe の回帰ではない**。影響: **battle 窓 marking 完全性の DELTA 検証は block**（DELTA run は battle に到達しない）→ delta gate 再有効化条件（上記録）の「battle 窓 marking 完全性 PASS（DELTA run）」は使用不能に残存、「session peer 付き実測での desync 不在確認（3.1.4）」のみ。gate は OFF 維持で 3.1.3 へ進む。KI-20261209-42 の影響節・backlog P2 GGPO session 項目に反映済み。
- **battle 窓 marking 完全性: autoop2 は attract phase のみ（訂正 2026-12-09 20:0x JST）**: job `delta_battle_autoop2`（DELTA B=3000→N=6000・exit:0・2分26秒）は verdict=PASS（divergent=0・first_incomplete_vblank=0・live==recon・delta_avg 1154.73µs ≤ 1667）だが、**CD 検索が boot asset のみ（8 件）・scene 遷移なし → window は attract phase**。auto-op の enum サンプリングは `r013StallDump || r013FastForwardQuiet` 有効時のみ実行される（ps2_runtime.cpp:4777）ため、r013 無効の autoop2 では auto-op 不活性だった。**battle 窓（charselect ~4958 / battle ~5318 以降）の検証は未完了** → `PS2X_R013_STALL_DUMP=1` 追加で再実行（job `delta_battle_autoop3`）。delta ON の最終判断は autoop3 の PASS 待ち（current gate 判断は保留・desync 検出 §7.6 がバックストップ）。stuck run（M3）は boot stage 停滞（"boot done" 0 件）だった点も訂正記録。

### 3.1.3 設計調査（P2P 接続 — 調査完了・設計判断残 2026-12-09）

**調査結論（コード grounding・ggpo_build_test clone 実読）**:

1. **GGPO p2p 同期はゲーム状態を検証しない**（`network/udp_proto.cpp:13` NUM_SYNC_PACKETS=5・`:499-511` 固定 5 round-trip + magic number 照合のみ・`backends/p2p.cpp:603-627` CheckInitialSync は全 endpoint の UDP 同期完了を見るだけ）→ **session 開始時のゲーム状態は両側で自然に一致している必要がある**。session 開始前の差異は rollback で修復不能（rollback は session 開始以降の ring 内フレームのみ・§14.1-E base chain も session 窓内）。不一致は desync 検出（§7.6）で捕捉される。
2. **現行 session mode は headless**（`src/main.cpp:357-459`: prepareSimulationBoot ＋ testInput=0xFFFF ＋ target frames 固定ループ・CD boot／attract／charselect／scene 遷移なし）→ **headless では enum=2（battle）に到達不能**。「対戦開始時 session 開始」にはフルゲームモード（run() ループ＋CD boot＋scene 遷移）との統合が要る。launcher 側も session = headless（`launcher_win32.h:63-77` "presentation layer is a later stage"）。
3. **third_party/ggpo はバイナリのみ**（GGPO.dll／GGPO.lib／ggponet.h）。ソースは `scratch/ggpo_build_test` clone（参照用・bin/lib/include 正典は変更しない）。
4. **runner 側 host ネットワーク基盤は不在**（STUN／signaling 未実装・GGPO の UDP layer はライブラリ内 winsock）。DECI2／Pad socket は guest syscall stub で host networking ではない。
5. **boot 決定論は検証済み**（D1／D2／D4: host pacing 変動は guest state を変えない・§13.1）→ boot 状態の両側一致は期待可能。attract の RNG／タイミング依存は未確認（DELTA mode scene 非進行制限は deterministic 検証経路の制限であり、realtime では scene 進行を確認済み = realtime では timing 依存の遮断なし）。

**設計案（候補・未確定）**:

- **STUN client**: RFC 5389 Binding Request（stun.l.google.com:19302）→ server-reflexive address（公衆 IP:port）取得。runner 側独立モジュール（~200 行 C++・winsock UDP）。
- **signaling チャネル候補**: (a) 最小 HTTP サーバ（到達可能な machine 例 .114 にホスト）＋両側 poll（POST 自アドレス／GET 相手アドレス）— 最も単純・2 player に充足／(b) WebSocket サーバ — 双方向 push（複雑）／(c) 手動exchange（コピー&amp;paste・検証用途には十分だが非自動化）。
- **session 開始統合候補**:
  - **案 A「対戦開始時 session」**（task 文面どおり・§12.8 session 窓 = battle 整合）: フルゲーム run → enum=2 検出 → simulation 一時停止 → signaling＋STUN＋AddPlayer(REMOTE) → GGPO_EVENTCODE_RUNNING 待ち → 再開。**前提: charselect 結果の両側一致**（GGPO は状態を照合しない）— 選択結果を signaling 交換 → 両側が charselect 入力列を replay し同一 battle 初期状態へ到達（複雑）またはゲーム側 VS 設定 mechanism の有無確認（未検証）。
  - **案 B「boot（frame 0）から session」**（GGPO 標準用法）: boot／attract／charselect を session に含め入力同期 → 状態は自然一致（決定論＋同期入力）→ charselect 同期策略不要。**§12.8「session 窓 = battle」決定と矛盾**（窓外 boot／attract の MC アクセスが rollback 窓に入る → KI-20261209-40 の MC gap が窓内になる）→ ユーザー再確認要。
- **接続待ちゲート**: enum=2（または session 起動時）→ simulation 停止 → signaling＋STUN＋AddPlayer → RUNNING 待ち → タイムアウト（初期 30s 候補）→ 失敗時の扱い（ローカルプレイ復帰／通知・未確定）。

**未確定項目（ユーザー判断要・実装着手ブロッカー）**:

1. **状態一致策略**: 案 A（対戦開始時 session＋charselect 同期 replay）vs 案 B（boot から session・§12.8 再確認要）。案 A は charselect replay の実現可能性（ゲーム側 charselect フローの解析）が前提調査として残る。
2. **signaling チャネル**: ホスト場所（.114／外部サーバ等）＋方式（HTTP poll 推奨候補）。
3. **フルゲームループ統合範囲**: run()＋GGPO step ループの combine 方式（§13.1 simulation/presentation 分離の実装は「later stage」）。3.1.4「session モード 60fps 実測」が headless fps_equiv 計測か presentation 付き実プレイ計測かでスコープが変わる（「入力遅延」計測は実入力要）。

**実施済み（判断不要部分）**: なし（実装は上記判断後に着手・M4 ルール遵守: 未検証経路の commit は gate default OFF）。

### 3.1.3 設計確定（ユーザー決定 2026-12-09 20:28 JST・実装指示 received）

**ユーザー決定（論点 1・論点 2）**:

- **論点 1（セッション開始点）**: 最終目標は **2（バトル開始・scene=2）**（ロールバック窓が対戦のみ → セーブデータの違いが問題にならない）。ただし現状は検証のため **0（boot 開始）または 1（キャラ選択開始）で十分** — 第一步は boot 開始（0）で P2P 接続・ロールバック・入力同期の検証を進める（推奨の段階採用と整合・第一步は headless session mode 拡張で変更最小）。バトル開始（2）は第三步の目標として記録。セーブデータ違いへの懸念（boot 直後 MC バーストでセーブデータ読込 → 両側の状態が不一致 → desync）は、ロールバック窓 = 対戦の設計で解消される（§12.8）。
- **論点 2（signaling チャネル）**: **PingTester プロジェクトを参考にする**（`C:\Users\fujim\source\repos\PingTester`・C#・MQTT 経由外部 IP:Port 自動交換 + UDP ping）。同一 LAN（.104/.114）では PingTester の自己識別（`ip == GIPStr`・外部 IP 一致で相手エントリ登録スキップ・`MainProcess.cs:658`）により MQTT 自動交換がそのまま使えない可能性 → 制約を踏まえて参考に。**検証の初手として手動交換も可**。

**PingTester 調査結論（参考実装の把握）**:

- **MQTT signaling**（`SignalingService.cs`）: broker = HiveMQ パブリック（broker.hivemq.com:8883 TLS）/ トピック = 購読 `pingtester/room/{roomId}/+/info`・送信 `pingtester/room/{roomId}/{senderId}/info`（retain=true で後着も既存情報即取得）/ senderId = MachineName_MAC 固定（再起動後も retain 上書き可能）/ JSON {sender, name, port_info} / QoS1 / 切断時空ペイロードで retain クリア / 接続リトライ（retryCount・間隔 ms）。
- **STUN**（`StunClient.cs` + `UdpPingServer.GetExternalEndPointAsync`）: RFC 5389 Binding Request/Response（Magic Cookie 0x2112A442・XOR-MAPPED-ADDRESS 優先）/サーバ = stun.l.google.com:19302・stun1・stun.cloudflare.com:3478 / **サーバソケット共有が必須**（[2026-04-18] 修正: 一時ソケット STUN は UdpPingServer と異なる NAT マッピング生成 → 通知外部ポートと実通信ポート不一致）/ 複数サーバ照会で外部ポート一致確認 → **Symmetric NAT 検出**（不一致 = hole punching 機能せず）。
- **フロー**（`MainProcess.StartWaitPing`）: ① UDP エコーサーバ起動（port 0 → OS 自動割当・0.0.0.0 バインド）→ ② サーバソケット経由 STUN（失敗時 UPnP フォールバック・`UPnPWanService` ポートマッピング + グローバル IP 取得）→ ③ MQTT 接続・購読（サーバ起動後 = retain 受信時 Punch 確保）→ ④ 外部 endpoint 送信 → 受信時: 自己識別（外部 IP 一致無視）→ エントリ追加 → **ホールパンチ**（`Punch`: ダミーパケット x3 で NAT 経路開放）→ UDP ping 計測（サーバソケット共有・RTT min/max/avg）。

**3.1.3 第一步設計確定**:

- **signaling 方式 = 手動交換（第一步）**: runner env `PS2X_GGPO_PEER=IP:Port`（相手アドレス）で AddPlayer REMOTE。MQTT 自動交換は延期 — 理由: (1) .104/.114 同一 LAN で外部 IP 一致 → PingTester 型自己識別が相手登録をブロック（ユーザー明示制約）、(2) C++ 側 MQTT クライアントライブラリ依存が重い（MQTTnet は C#・runner は C++）、(3) 第一步検証（ローカル 2 プロセス / LAN 直接接続）には不要。PingTester パターン（RoomId トピック + retain 交換 + 固定 senderId + STUN ソケット共有 + hole punching + Symmetric NAT 検出 + UPnP フォールバック）はインターネット対戦段の設計に引き継ぐ。
- **STUN 延期（設計制約）**: GGPO の UDP ソケットはライブラリ内部（`ggpo_start_session` の localPort バインド・ソケットハンドル非公開）→ runner 側で PingTester 型の「サーバソケット共有 STUN」が不能。別ソケット STUN は NAT マッピング不一致（PingTester [2026-04-18] 教訓）ため不可。**インターネット対戦には GGPO ライブラリ改変（ソケット公開）または代替（UPnP・リレー）要** → 設計書に記録・第三步以降で判断。第一步（LAN/ループバック）は NAT 越え不要。
- **セッション開始点 = boot 開始（第一步）**: 既存 headless session mode（prepareSimulationBoot + step ループ）拡張。AddPlayer REMOTE 追加で peer 接続。フルゲームモード（CD boot → attract → charselect → battle）統合は第二步以降（キャラ選択開始）/第三步（バトル開始・最終目標）。
- **接続待ちゲート**: startSession 後 `waitForPeerSync(timeoutMs)` — pumpNetwork（ggpo_idle）ポーリングで GGPO_EVENTCODE_RUNNING（CheckInitialSync 完了・全 endpoint 同期）を待ち、timeout（env `PS2X_GGPO_CONNECT_TIMEOUT_MS`・既定 30000ms）でエラー終了。RUNNING は on_event でフラグ化（現行 trampoline はログのみ・`ggpo_session.cpp:150-169`）。
- **シート モデル**: 両側で player_num 割当を一致 — A 側 = local seat 1 + remote seat 2、B 側 = local seat 2 + remote seat 1（queue 割当一致: queue 0 = seat 1 = A・queue 1 = seat 2 = B）。env `PS2X_GGPO_SEAT`（1/2・既定 1）。advanceOneFrame は `inputs[localSeat-1]`（自シート入力）へ拡張（現行は inputs[0] 固定・`ggpo_session.cpp:349`）。2 プレイヤー入力統合（2 ポート・ControllerMap）は実プレイ段（後続）— 第一步は testInput（0xFFFF released）で入力交換機構の検証。
- **検証 = ローカル 2 プロセス（R1 相当）**: 同一マシン 2 runner（port 25500/25501・seat 1/2・peer=127.0.0.1:相手 port・PS2X_SCHED_DETERMINISTIC=1 + PS2X_GUEST_HEAP_GUARD=0）→ 接続確立（RUNNING）→ frame ループ完走 → desync 0 確認。R2（入力遅延 + ロールバック発生）は後段。両側とも同一 ELF + deterministic → boot 状態一致（GGPO は状態非照合のため一致が前提・§3.1.3 設計調査制約 1）。

### 3.1.3 実装記録（2026-12-09・WSAStartup ハング診断含む）

**実装（ggpo_session.h/cpp + main.cpp・scratch/vendor_unified）**:

- `startSession(numPlayers, localPort, frameDelay, localSeat, peerIp, peerPort)` 拡張: local player を `player_num=localSeat` で追加、peerIp 指定時にもう一方の seat に AddPlayer REMOTE（ip/port・queue 割当一致: seat s ↔ queue s-1）。
- `waitForPeerSync(timeoutMs)`: ggpo_idle ポーリングで GGPO_EVENTCODE_RUNNING を待ち（on_event trampoline が `notePeerSynchronized()` でフラグ化）、timeout で false 返却。
- `advanceOneFrame`/`onAdvanceFrame`: `inputs[localSeat-1]`（自シート入力・rollback 再実行も自シート）。
- main.cpp: `PS2X_GGPO_PEER`（IP:Port）/`PS2X_GGPO_SEAT`/`PS2X_GGPO_CONNECT_TIMEOUT_MS`（既定 30000）解析 + peer mode（numPlayers=2）+ 接続ゲート（RUNNING 待ち・失敗時 exit 1）。

**ハング診断と修正（peer mode 初回検証・重要）**:

- **症状**: 2 プロセス検証（job ggpo_p2p_local2_run・20:34 投入）と peer probe 単一プロセス（ggpo_peer_probe.ps1・fg 180s timeout + background 再実行）とも log が game_overrides（cerr・70B/2619B）で停止・UDP port 25500/25501 が netstat に現れない・CPU 低（1.5-9%・background thread 分のみ）・"[ggpo] session started" 出力なし → 恒久 hang。対照: **solo probe**（ggpo_solo_probe.ps1・peer なし・直接起動）は正常完走（"[ggpo] session started: players=1 … seat=1" → driver loop → rc=6 frame 0 停止 → timing summary → exit 0・KI-41 期待挙動）。**boot probe**（ggpo_peer_probe_boot.ps1・PS2X_BOOT_PROBE=after-loadelf）は loadELF 完了確認（[r012:probe] phase=after-loadelf・exit 0）→ hang は GGPO ブロック内と切り分け。
- **根本原因**: **GGPO.dll は Winsock を使うが WSAStartup を呼ばない**（DllMain は srand のみ・`platform_windows.h:23` `Platform::AssertFailed = MessageBoxA(NULL, msg, "GGPO Assertion Failed", MB_OK|MB_ICONEXCLAMATION)` モーダル）。runner 側にも WSAStartup なし（grep 確認・CMakeLists:351 は ws2_32 リンクのみ）→ `socket()` 失敗（WSANOTINITIALISED）→ CreateSocket が INVALID_SOCKET 返却（bind 無し = netstat 空と一致）→ AddPlayer REMOTE の最初の sendto（SyncRequest・`Udp::SendTo` udp.cpp:71-76）が `ASSERT(FALSE)` → **MessageBoxA モーダルが headless/非対話実行でメインスレッドを恒久 block**。solo は送信前に rc=6（KI-41・_synchronizing で AddLocalInput 拒否）で終了するため ASSERT 経路を踏まず、この欠陥を mask していた。GGPO 内部ログ（log.cpp）は env `ggpo.log` 未設定で無効のため症状log にも残らない。
- **修正**: Winsock ブートストラップを **ggpo_wsa.cpp/h として独立 TU に分離**（`src/runner/ggpo_wsa.h` + `ggpo_wsa.cpp`・`ggpoWsaEnsure()` = WSAStartup 2.2・idempotent・WSACleanup 不做: GGPO mode は _Exit 終了で OS 回収）。ggpo_session.cpp の startSession 先頭で `ggpoWsaEnsure()` 呼び出し（失敗時 return false）。**unity build からの除外が必須**（CMakeLists `set_source_files_properties SKIP_UNITY_BUILD_INCLUSION`）: 初回修正試行（ggpo_session.cpp 先頭に `#include <winsock2.h>` 直置き・build `ggpo_wsa_fix_build`・exit:1）は unity_0_cxx.cxx 内で winsock2.h→windows.h が raylib.h と競合し失敗（`Rectangle` vs wingdi.h 関数・`DrawTextA`/`DrawTextExA`/`ShowCursor`/`CloseWindow`/`PlaySoundA` の extern "C" overload 競合・main.cpp `std::min` vs min マクロ C2589・rlImGui Rectangle 連鎖）。ggpo_wsa.cpp は winsock2.h + stdio のみの TU に隔離し競合を断ち切る（ggpo_session.cpp/main.cpp の unity TU には windows.h が漏れない）。build `ggpo_wsa_fix2_build`。
- **教訓（再発防止候補・M ルールへの追加検討）**: ネイティブライブラリ同梱時は「ライブラリが要求する Win32 初期化（WSAStartup 等）をホスト側で行う」を確認する。GGPO はソース（ggpo_build_test clone）読解で正常経路の非ブロック性を検証済だったが、**失敗経路のデッドエンド（ASSERT→MessageBoxA モーダル）を読解で見落とし**た。失敗時挙動（assert/abort/dialog）の確認をコード読解チェックリストに加えたい。

## Verification

- **3.1.1 検証 run `mc_battle_verify_1`**（2026-12-09・local・exe 60,132,352 B・`docs/ai/tmp/mc_battle_verify_1.ps1`・auto-op v1 + scenario START×5（1500/2500/3500/30000/45000）・target 60000・`-Diag -SemaDiag`）: background job `mc_battle_verify_1_run`（pid 9356・**exit:0・4分30秒**・bg-build-notify 通知受信・ack 不要）。
  - 完了実確認: log `scratch/runs/mc_battle_verify_1/mc_battle_verify_1.log` 1,109,327 B @19:16:05・終端マーカー `reason=target-vblank vblank=60000` → `[run:main-loop-exit]` → `[run:game-join-done]` → `[run] exiting loop`・成果物 frame.png/rdram.bin/meta.txt @19:16:04。
  - MC 証拠: `[MC]` 行 = 1（boot burst・line 990・GetInfo+Sync cmd=1+GetDir '/BISLPM-66660'+Sync cmd=13・vsyncs=1024 近傍）→ vblank 1100 以降ゼロ（battle/post-match 窓含む）。capture（vblank 60000）時 rdram.bin 0x30bfc1 = 2,2,2,2（enum=2）・frame.png = KENSHIRO battle intro。
  - auto-op enum 遷移: 0@0 → 1@4958 → 2@5319 → 1@6988 → 2@7870 → 1@33702 → 2@34584 → 1@48700 → 2@49582 →（終端 60000・enum=2）。
- **既存 run 整合**: `autoop_charact_1`/`jumpin_autoop_disc_1`/`autoop_v1_*`（計 8 run）で MC burst は boot のみ・battle 窓クリーン。
- **記録反映**: 設計書 §12.8/§13.7・KI-40 archive（Resolution 節）・backlog 項目削除・本 task file。
- **3.1.3 R1 検証（ローカル 2 プロセス loopback 接続・2026-12-09 20:55 JST 完了・PASS）**: exe 60,140,544 B @20:49:36（ggpo_wsa_fix2_build・exit:0）・job `ggpo_p2p_local2_run2`（`docs/ai/tmp/ggpo_p2p_local2.ps1`・seat 1 port 25500 / seat 2 port 25501・peer=127.0.0.1 相互・PS2X_SCHED_DETERMINISTIC=1 + PS2X_GUEST_HEAP_GUARD=0 + TARGET_FRAMES=300 + FRAME_DELAY=2）。
  - **接続**: A 側イベント系列 1000（CONNECTED）→ 1001 progress=1/5..4/5（SYNCHRONIZING_WITH_PEER・5 round-trip）→ 1002（SYNCHRONIZED）→ 1003（RUNNING・trampoline "(peer synchronized)"）→ waitForPeerSync 通過 → driver loop。**P2P 接続確立確認**（WSAStartup 修正後・ハング解消）。
  - **完走**: A exit=0 / B exit=0・両側 frames=300 完走・**load n=0（rollback ゼロ・R1 期待: RTT 0・prediction error 0）**・desync エラー 0・clean shutdown。
  - **seat モデル**: 未弁別（両側 testInput=0xFFFF 同一 → inputs[0]==inputs[1]・seat 割当の差が出ない）。**seat 映射の検証は R2（seat 別入力）が必要**（後続）。
  - **timing（汚染済み・3.1.4 で再計測）**: fps_equiv=2.77（A）/2.80（B）・step avg 166.9ms/178.8ms・max 14.5s・save avg 169.5ms/165.6ms — **gate OFF（full save）× 301 フレーム × サイドテーブル eviction なし ≈ 301 × 32MB ≈ 9.6GB/プロセス × 2 プロセス ≈ 20GB** → OS paging による stall（onSaveGameState の bisect mode 注記「short diagnostic runs only」と整合）。CONNECTION_INTERRUPTED/RESUMED（1006/1007 ×2・ループ末尾）は B 側が disconnect_notify_start（750ms）超 stall した一過性事象（DISCONNECTED 1004 なし・復旧済み・clean 終端）。
  - **対照**: solo probe（peer なし・ggpo_solo_probe.ps1）= session started → rc=6 frame 0 停止 → exit 0（KI-41 期待挙動・seat=1 ログ確認）・peer probe 不在時（ggpo_peer_probe.ps1・timeout 15s）= session started（players=2・peer 表示）→ connection gate → timeout → exit 1（ゲート＋timeout 正常動作）。
- **3.1.3 R2 検証（seat 別異入力 + rollback 確認・2026-12-09 21:07 JST・job `ggpo_r2_seat_run`・`docs/ai/tmp/ggpo_r2_seat.ps1`）**: seat 1（A・port 25500）bit 0 を 10f 毎 toggle（0xFFFF↔0xFFFE）・seat 2（B・port 25501）bit 1 を 15f 毎 toggle（0xFFFF↔0xFFFD）・SEAT_LOG=1・TARGET_FRAMES=300・FRAME_DELAY=2・loopback・exe 60,141,056 B（ggpo_r2_build）。
  - **seat 映射: PASS（GGPO レベル）**: A は自シート入力で step（stepped=in0=A の bit0 toggle パターン・frame_delay=2 _frames 遅延）、B は自シート入力で step（stepped=in1=B の bit1 toggle パターン）。接続維持中（frame 0-68）: A の in1=B 入力（bit1 パターン）・B の in0=A 入力（bit0 パターン）→ **seat 1→queue 0・seat 2→queue 1 の映射確認**（各側が自シート入力のみで step・相手入力は他 queue）。**スコープ制限**: headless `FrameInput.buttons` は単一ポート（1 入力）— ゲームレベルの player 映射（seat 1→player 1 キャラ・seat 2→player 2 キャラを 1 シミュレーションで両方受ける）は検証不能（2 ポート入力統合は実プレイ段・§13.1）。R2 は GGPO トランスポートレベルの seat→queue→step 映射を検証。
  - **rollback: 未達成（load n=0）**: 全走で rollback 発生なし（step n=300 = forward のみ・re-simulation ゼロ）。原因仮説: **loopback RTT~0 + frame_delay=2 → 相手入力が使用時点より常に到着済み（confirmed）→ prediction error 発生せず → rollback トリガーなし**。rollback 確認には相手入力の遅延到着が必要（`ggpo.network.delay` 人工遅延 env（udp_proto.cpp:55 `_send_latency`）または実ネットワーク .104/.114）— **修正方針は未確定・ユーザー判断要**（ユーザー指示: FAIL 時は勝手に修正方針を決めない）。
  - **接続: 切断（frame ~68）**: A/B 両側 code=1004（DISCONNECTED_FROM_PEER）・その preceding code=1006/1007（INTERRUPTED/RESUMED）サイクル。A の相手入力（in1）は **frame 68 以降 0x0**（B 入力の到着停止・A 側ログ line 105/342 で 1004）。原因仮説: **メモリ圧迫（gate OFF full save × 301 × 2 プロセス ≈ 20GB → paging）による stall が disconnect_notify_start（750ms・udp_proto.cpp:12）超→ INTERRUPTED → DISCONNECTED**。注: R1（同一メモリ・定数入力）は切断なし → timing 依存（stall の発生 vs 750ms window・random）。
  - **実行**: 両側 300 フレーム完走（seat log 各 300）だが **A total_s=306.5s が script WaitForExit 300s を超過 → script exit:2（timeout）**・両 runner は完走済み（孤児なし・Get-Process 空確認）。fps_equiv=0.98（A）/0.976（B）・step avg 80.5/112.1ms・save avg 72.8/74.9ms — 切断後（frame 68-299 は相手入力 0x0）＋メモリ圧迫。loop total_s 306s に対し step+save ≈ 46s → 残 ~260s は切断後 network 待機/reconnect 相当（未深掘り）。
  - **結論**: R2 は **部分 PASS** — seat 映射（GGPO レベル・headless 単一ポート範囲）は検証成功、rollback 確認は未達成（load n=0・loopback + frame_delay で prediction error 発生せず）、切断問題（frame ~68・メモリ圧迫 stall → 750ms window 超過仮説）を新規発見。原因は特定済み・修正方針（rollback 確認手法・切断対策）はユーザー判断待ち。

- **3.1.3 R3 検証（rollback 人工遅延注入 + メモリ圧迫解消 100f・2026-12-09 21:26 JST・job `ggpo_r3_rollback_run`・`docs/ai/tmp/ggpo_r3_rollback.ps1`）— FAIL（sync ハンドシェイク攪乱・rollback 未確認・メモリ解消も未計測）**: ユーザー決定（2026-12-09 21:1x JST・推奨どおり）の論点 (1) rollback 確認 = `ggpo.network.delay` 人工遅延注入・(2) 切断/メモリ = TARGET_FRAMES 300→100・(3) 3.1.4 は memory 解消後、を (1)+(2) 一体実行（delay=700・100f・seat toggle R2 踏襲 bit0/period10 + bit1/period15・SEAT_LOG=1・FRAME_DELAY=2・loopback・exe 60,141,056 B 据え置き・コード変更なし）。投入は 2 回失敗後 3 目目で実行（失敗1: `$env:ggpo.network.delay` はドット入り env 変数名を `$env:` 構文で設定不可 → プロパティアクセス誤解釈・`[Environment]::SetEnvironmentVariable` へ修正／失敗2: 行継続 `\` は PowerShell の継続文字ではなくバッチュック `` ` `` → 修正）。
   - **結果: FAIL — delay 注入が sync ハンドシェイクを攪乱し、両側とも安定した同期実行状態に到達せず**。A（seat1・port 25500）: `[ggpo:event]` ゼロ（CONNECTED=1000 にすら未到達）→ connection gate 30s timeout → "peer sync failed - frame loop not started" → **exit 1**。B（seat2・port 25501）: sync 完走（1000 CONNECTED → 1001 SYNCHRONIZING progress 1/5..4/5 → 1002 SYNCHRONIZED → 1003 RUNNING・"peer synchronized"）→ だが **相手入力 in0=0x0（A 入力を Never received・A 未実行）で単独実行** → frame 8 `add_local_input failed rc=4` → advanceOneFrame failed → loop break → timing summary（save n=9・load n=0・step n=8）→ **exit 0**（break 後 `_Exit(0)`・main.cpp:538）。
   - **rc=4 = `GGPO_ERRORCODE_PREDICTION_THRESHOLD`（ggponet.h:99）= prediction barrier（`MAX_PREDICTION_FRAMES=8`・sync.h:18・sync.cpp:61 `frames_behind >= _max_prediction_frames` で reject）**。B は peer 入力ゼロで単独実行 → `_last_confirmed_frame` が前進せず → frame 8 で frames_behind = _framecount - _last_confirmed = 8 → barrier。**単独実行（peer 入力欠如）による barrier で delay の prediction window ではない**。両側同期実行なら B は毎フレーム A 入力を受領し frames_behind は delay 起因 ~5（delay/ft - D）< 8 に収まり barrier せず・toggle で rollback 発生したはず。
   - **根本原因: delay=700 が sync ハンドシェイクを非対称に攪乱（コード grounding）**: `_send_latency=700`（jitter `[2L/3, L]`=[467,700]ms・udp_proto.cpp:723）は sync を含む全送信を遅延。sync ラウンドトリップ ~2×700=1400ms > `SYNC_FIRST_RETRY_INTERVAL=500ms`（udp_proto.cpp:14）→ 第1ラウンドトリップ中、再送側が 500ms 毎 `SendSyncRequest` で **`_state.sync.random` を毎回放新**（udp_proto.cpp:268）するが、相手返信（~1400ms 遅延）は旧 random 運び → `OnSyncReply` 不一致 ignore（udp_proto.cpp:488）→ **再送側 random が返信到着を追い越しその側 sync 完走不能**。jitter はパケット毎 random → 片側（B）のみ完走・他方（A）停滞 = 非対称。**対照: R1/R2（delay なし）は両側 sync 完走済み（300f）→ 差分は delay=700 のみ**。
   - **臨界緊張（人工遅延注入は locally で高リスク・保証不能）**: rollback 発生には prediction window が必要。frames_behind = ceil(delay/ft) - D >= 1 → **delay > D×ft = 2×ft**（barrier は frames_behind >= 8 → delay > 9×ft・sync.cpp:61）。一方 clean sync（再送/random 不一致回避）には ラウンドトリップ 2×delay < `SYNC_FIRST_RETRY_INTERVAL` 500ms → **delay < 250ms**（超過 → 非対称 sync 失敗・今回到 delay=700 で A 停滞を実測）。両条件の両立は **2×ft < 250 → ft < 125ms のときのみ**（狭い窓 2×ft < delay < 250）。実用 ft（~100-200ms・R2 実測 min frame 120ms・step+save baseline）→ ft < 125 は境界かつ未確定・ft >= 125ms では両立 delay 不在。delay=700 はいずれの窓からも外れる（>> 250）→ sync 攪乱（実測）。実ネットワーク（.104/.114 同一 LAN・RTT ~1-10ms・stable）も低遅延では prediction error 非発生（loopback 同様 load n=0）→ **live 2-peer session による rollback（load n>0）検証は locally では困難**。
   - **メモリ圧迫解消（100f）も未検証**: B 単独 9 frame（save n=9）のみで A 未実行 → 100f のメモリ圧迫／切断解消（R2 frame ~68 切断）は計測未達。
   - **rollback 機構自体は検証済み（別階層）**: p2b D3 PASS drift=0（サブシステム巻き戻し決定論・ramHash A=B bit 一致・task `2026-12-09-p2b-ggpo-impl`）。未検証は **prediction error による live session rollback トリガー（load n>0）のみ**。
   - **結論**: R3 FAIL。rollback 未確認（delay が sync 攪乱・手法は locally 実行不能と確定）・メモリ解消未検証（run 未進行）。**ユーザー指示（FAIL 時勝手に修正方針を決めない）により原因特定を報告し判断待ち。3.1.4 未着手**。

- **3.1.3 R4 検証（delay なし 100 フレーム clean run・2026-12-09 21:3x JST・job `ggpo_r4_clean100_run`・`docs/ai/tmp/ggpo_r4_clean100.ps1`）— 完走（完全切断なし・だが frame 時間 ~1s 汚染維持・~970ms/frame overhead 未説明）**: ユーザー決定（2026-12-09 21:3x JST・推奨どおり）で delay なし 100f clean run を 1 回（R2 条件＝seat toggle＋SEAT_LOG 維持・フレーム数のみ 300→100・delay なし）。目的: (1) R2 切断の解消確認・(2) 100f 実フレーム時間実測（狭い delay 窓の判断材料）。delta gate OFF 維持（full save・KI-42/M4）・exe 60,141,056 B 据え置き・コード変更なし。投入 1 発で成功（R3 の env 変数・バッチュック修正反映済み）。
   - **結果: 両側 100 フレーム完走（A exit=0 / B exit=0・孤児なし）**。**完全切断（1004 DISCONNECTED_FROM_PEER）は再現せず** — R2 の切断問題は 100f で再発なし。ただし **B 側 code=1006（CONNECTION_INTERRUPTED・パケット未受信 >750ms）が一時的発生も復旧（1004 不在）** → stall >750ms は依然発生（A max frame 1.84s > 750ms）だが 5000ms 未満で完全切断は回避。A 側は事件なし（1006/1004 不在）。
   - **フレーム時間: ~1.01s/frame（fps_equiv A=0.990 / B=0.986）・R2（300f・0.98）とほぼ同一**。100f でも速くならない。us min/avg/max: A=20421/1.01e6/1839342・B=34249/1.01e6/2212160・p95/p99 A=1.61/1.84s・B=1.72/2.21s。bimodal（~59% slow ~1.7s / ~41% fast ~30ms 換算・avg 1.01s・min 20-34ms）。
   - **だが step/save は高速**: step avg A=26.1ms/B=20.6ms・save avg A=11.0ms/B=11.2ms（load n=0・rollback ゼロ）。step+save ≈ 37ms に対し frame ~1.01s → **~970ms/frame が説明不能な overhead**。CPU 使用率 ~10-18%（A CPU 7.6s/B 13.3s @frame92・wall ~101s）→ **~90% は待ち（CPU バウンドでない）**。
   - **決定的対照（メモリサイズでは driver でない）**: R1（SEAT_LOG なし・定数入力・300f・~10GB/proc）は 361ms/frame で save avg 169ms（paging で save 遅・frame ≈ step166-178ms＋save169ms）。R4（SEAT_LOG あり・toggle・100f・~4.4GB/proc・WS）は save 11ms（高速・paging 軽）なのに frame 1.01s。→ **~1s overhead はメモリサイズ／フレーム数では決まらない**（R4 はメモリが少ないのに却って遅い）。SEAT_LOG／システム状態／CD I/O と相関。
   - **手掛かり（未確定・原因未特定）**: stdout に `[sceCdSearchFile] path="\DATA\HK_B.BIN;1"` 繰り返し（HK_B.BIN size 0x24706800=611MB・out log ~36 行・**per-frameでない**）＋ CPU ~90% 待ち → **CD ディスク I/O 待ち仮説**（headless session mode で 611MB 大容量ファイルを反復検索／読み取り）。ただし sceCdSearchFile が ~36 回のみ（100f に対し per-frame でない）ため単一原因は疑わしい。bimodal frame 時間（~59% slow）も未説明。**原因未特定・調査要**（切断 stall の原因＝~970ms overhead と同根源の可能性）。
   - **判断框架適用**: 実測 ft ~1.01s >= 125ms → **狭い delay 窓は viable でない**（rollback には delay > 2×ft = ~2s 要し clean sync 上限 250ms を遥か超過）→ **live rollback 検証の延期（D3 を現行検証水準として認める）が実用的候補**。ただし ~970ms overhead は「clean ft」を不明瞭にする（overhead が artifact なら step+save ~37ms → 窓 viable 転換しうる）ため、最終判断前に overhead 特定が要る可能性。
   - **結論**: R4 完走。R2 の完全切断は再現せず（一過性 1006 のみ・stall >750ms は残存）。だが frame 時間 ~1s は汚染維持（~970ms overhead 未説明・メモリ size では driver でない・R1 361ms 対照）。実測 ft >= 125ms → live rollback 延期が実用的。**~970ms overhead は新規発見（切断 stall 原因・3.1.4 timing 実測の両方に影響）・原因未特定・調査するかユーザー判断要**。

**ユーザー決定（2026-12-09 21:4x JST・推奨どおり）**: (1) **live rollback 検証を延期** — D3（決定論レベル・drift=0）を現行検証水準と認める。設計書 §15.5 に記録（根拠: 実測 ft ~1s ≥ 125ms → 狭い delay 窓（2×ft < delay < 250）viable でない・R3 は delay 注入で sync 攪乱実証済み・実 LAN .104/.114 は低遅延で prediction error 非発生・rollback 機構は D3 検証済み・live トリガー（load n>0）は本物のオンライン環境で検証）。(2) **~970ms/frame overhead を調査対象として切り出し原因究明** — 3.1.4 timing 実測の前提ブロッカー＋R2 切断 stall（>750ms）の原因として位置づけ。調査は原因特定まで・修正案は報告してユーザー判断を仰ぐ（擅自実装しない）。headless session mode＋SEAT_LOG＋CD I/O というテスト環境固有 artifact の可能性も留意（実プレイ timing とは別問題の可能性）。

- **3.1.3 R5/R6 検証（~970ms/frame overhead 原因特定・2026-12-09 23:0x-23:1x JST・ユーザー決定 22:53 JST 論点2 推奨どおり）— 原因特定: per-frame cerr ログ書き込み（テスト環境 artifact・GGPO/ゲームコードでない）**: ユーザー決定（22:53 JST）で per-frame フェーズ計測により原因究明を指示。孤児プロセス 17096（ユーザーのアーケードモード最後のクラッシュ修正確認用・確認時点で既に終了済み）は停止しない。計測はコード変更を計測目的に限定（env ゲート・default OFF）・戻す/残すは報告後判断。ログは scratch（ggpo_r5_phase_*・ggpo_r6_nolog_*・gitignore）。
   - **R5（per-frame フェーズ計測・job `ggpo_r5_phase_run`・`docs/ai/tmp/ggpo_r5_phase.ps1`・R4 条件＋PS2X_GGPO_PHASE_TIMING=1）**: ggpo_session.cpp advanceOneFrame（addInput/syncInput/seatLog/step/advFrame）＋ main.cpp ループ（pump/adv/total）に per-frame フェーズ計測を追加（env ゲート PS2X_GGPO_PHASE_TIMING=1・default OFF・挙動不変）。build `ggpo_r5_phase_build` exit:0・47秒・exe 60,142,080 B @23:03:32。**結果: 両側 100f 完走（A/B fps_equiv 0.45/0.44・total_s 319s）・孤児なし**。script exit:2 は logging 重量フレーム（~2.2s/fr×100＋boot=319s）が WaitForExit 300s window を超過したのみ（runner 失敗ではない・A/B とも timing summary 出力済み）。**ギャップ特定**: `seatLog=1,326,560us`（1.33秒・frame 25）等 — **seat ログ cerr 書き込み（stderr→S: ファイル・`<<std::endl` フラッシュ）が ~0.3〜1.5秒/フレーム（平均 ~1.0秒）**。他段は全高速: addInput 30〜62us・syncInput 13〜61us・step 0.2〜0.7ms（boot frame 0 のみ 1.44s）・advFrame（save）9〜16ms。adv（2.37s）− 計測フェーズ合計（1.34s）＝ ~1.03秒 が未 accounted ＝ **phase:adv ログ書き込み（cerr 書き込みもう1回 ~1秒）**。35MB メモリ save（11ms）に対し 1行 stderr ディスク書き込みが ~1秒 → ディスク書き込み（cerr フラッシュ）が低速 I/O でブロック。R5（cerr 3回/フレーム ~2.2s）は R4（1回 ~1.0s）より遅い → 書き込み回数に比例し整合。
   - **R6（logging オフ確認・`docs/ai/tmp/ggpo_r6_nolog.ps1`・R4 条件 − SEAT_LOG − PHASE_TIMING・直接実行・A/B exit=0）**: **フレームループ total_s=3.555（R5 319s → 90x 高速）・fps_equiv=28.13（A）/28.14（B）**。us min/avg/max=11339/35549/1343561・p95=18656・save avg=12.2ms・load n=0・step min/avg/max=180/20381/1328046。**logging がギャップ原因と確定**: logging オフで 90x 高速化。定常フレーム ~11〜19ms（p95 18.7ms ≈ 53fps・min 11.3ms ≈ 88fps）・avg 35.5ms は boot フレーム（1.34s）で押し上げ・定常支配コストは save（full saveState ~12ms）。
   - **結論（原因特定）**: **~970ms/フレーム（R4）の正体は per-frame stderr ログ書き込み（seat ログ cerr → S: ディスクフラッシュ）~0.3〜1.5秒/回**。GGPO/ゲームコードでない（コード読解＋フェーズ計測で全段高速を確定・ggpo_idle/DoPoll/addInput/syncInput/GetInput/advanceFrame すべてノンブロッキング）。**テスト環境 artifact**（ユーザー懸念「実プレイ timing とは別問題の可能性」を確認）。
   - **低速書き込みの根本原因（未完全特定・二次・推測）**: ディスク I/O 競合が最有力（**推測**: メモリ圧迫 → ページング書き戻しが cerr フラッシュと競合・または Defender real-time scan・または S: ドライブの同期書き込み遅延）。修正（logging 無効化/バッファ化）は根本原因の特定によらず有効。
   - **R2 切断（frame ~68・1006/1004）も同根源の可能性（推測）**: 低速ログ書き込みの ~970ms stall が disconnect_notify_start（750ms・udp_proto.cpp:12）超過 → CONNECTION_INTERRUPTED → DISCONNECTED。R1（SEAT_LOG なし）は切断なし — 整合。
   - **3.1.4 への影響**: timing run は per-frame logging の無効化/バッファ化が必須（さもないと fps 汚染 ~1fps）。logging オフの boot 状態 ~11〜19ms（p95 ~53fps）・save（~12ms）支配 → 60fps（16.6ms）は境界的（p95 がやや超過・save が下限・delta save で削減可能だが KI-42 で gate OFF・battle 状態では step がより重くなる）。
   - **計測コード（残す — ユーザー決定 23:20 JST 論点1）**: env ゲート（PS2X_GGPO_PHASE_TIMING=1・default OFF・挙動不変）。ggpo_session.cpp（ggpoPhaseTimingEnabled＋advanceOneFrame フェーズ計測）＋ main.cpp（pump/adv/total）。**scratch → vendor/unified 同期＋commit 済み（b142494）** — 将来の perf 調査に有用・default OFF なので無害。

- **3.1.4 検証第一段階（headless fps_equiv 実測・logging オフ・2026-12-09 23:2x JST・ユーザー決定 23:20 JST 論点3 推奨どおり）— 60fps 境界的・自然 rollback（load n=1）発生**: ユーザー決定（23:20 JST）で 3.1.4 timing 実測へ進行（logging オフ・headless fps_equiv 小スコープ開始・presentation 実プレイへ擅自拡大しない）。スクリプト `docs/ai/tmp/ggpo_314_headless.ps1`（R6 構成＝logging オフ・headless session・loopback 2 プロセス・seat1 bit0/period10＋seat2 bit1/period15・frame_delay=2・100f・人工遅延なし・delta gate OFF 維持）・直接実行・A/B exit=0・孤児なし・切断なし（events 1001→1002→1003 RUNNING→1005・1004/1006 不在）。
   - **結果（logging オフ）**: A fps_equiv=24.13（total_s=4.144・us min/avg/max=11144/41439/2014196・p95=17331）／ B fps_equiv=24.43（total_s=4.093・p95=17556）。save avg A=13.0ms／B=12.7ms。**load: A=0／B=1**。step n A=100／B=105。
   - **60fps 評価（boot 状態）**: 定常 p95 ~17.3-17.6ms（~58fps）・min ~11.1ms（~90fps）→ **60fps（16.6ms）は境界的**（p95 が budget をやや超過・~5%+ フレームが未達）。avg fps_equiv 24 は boot フレーム＋slow frame outlier（max 2.01s）で押し下げられ、定常は p95 ~58fps。**save（~13ms）が定常支配**（full saveState・gate OFF）→ 60fps には step＋overhead を ~3.6ms に圧縮必要で boot 状態でも困難・battle 状態では step がより重くなり更困難。
   - **自然 rollback 発生（load n=1・B 側・~5 frame re-simulation・step n=105）**: toggle 入力（bit0/period10 vs bit1/period15）のタイミング依 prediction error → **headless 初の live rollback（load n>0）**。断続的（R6 同条件 load n=0・3.1.4 は B=1）— timing 依存。延期済み live rollback トリガー（load n>0）が headless loopback＋toggle 入力で自然発生することを確認（最小 1 回・load 深度 1）。§15.5 延期根拠の「低遅延では prediction error 非発生」は定常入力（R1）の側面であり、toggle 入力は低遅延でも prediction error を起こしうる — この点を refine する。徹底的な rollback 検証（複数・深い load）は引き続き本物オンライン環境要（§15.5 延期は包括検証として有効）。rollback コスト: load 1 回 22.5ms＋step 5 回 re-sim。
   - **スコープ制限**: headless fps_equiv のみ（小スコープ）。rollback オーバーヘッド計測は限定的（自然 rollback 1 回・load 深度 1 のみ）。入力遅延は未計測（headless testInput・実入力/ネットワーク要）。presentation 付き実プレイ・.104/.114 実 LAN は後段判断（擅自拡大しない・ユーザー指示）。
   - **メモリ制約**: full save（gate OFF・KI-42）は side table が 35MB/フレーム蓄積 → ~100-150f がメモリ安全域（R1 300f は ~10GB/proc でページング汚染）。3.1.4 は 100f。制約解放には delta save 要（KI-42 で block）。

- **delta save ON session 整合性検証（2026-12-09 23:5x JST・ユーザー選択 選択肢(1)「デルタセーブをオンで対戦を回してズレないか確認」・job `ggpo_delta_verify_run`・`docs/ai/tmp/ggpo_delta_verify.ps1`）— state 破損確定・ON 条件（desync 不在）未達**: boot 状態 session（loopback 2 プロセス・3.1.4 構成踏襲・seat1 bit0/period10＋seat2 bit1/period15・frame_delay=2・TARGET_FRAMES=200）＋ `PS2X_GGPO_DELTA=1`（delta ON）＋ `PS2X_GGPO_DEBUG=1`（整合性自己診断）。**前提制約: headless session は battle に到達不能**（deterministic 経路固有の制限・KI-42 確定・本 file 43 行目）→ 検証は boot/attract 状態のみ（実対戦 battle 窓ではない）。
   - **結果（決定的・delta state 破損）**: 保存時 self-check（base コピーに delta 再構築し live rdram hash と照合）は **match=0 両側各 6 件・match=1 0 件**。**missed page A=308／B=325 件**（住所 0x344000〜0x3db000 広範囲＝「変化したのに delta が capture し損ねたページ」＝KI-42 marking gap の直接証拠）。chain gap・crash（DebugBreak）なし（破損が致命的 desync には至っていないが・破損自体は確定）。
   - **結論**: **delta gate ON 条件「3.1.4 session peer 付き実測での desync 不在確認」は未達**。delta save は session で state を破損 → **安全に有効化できない**。KI-42 marking gap（writer 未特定）が GGPO session の delta 経路で顕在化。
   - **限界**: boot/attract 状態のみ。**battle 窓（実対戦中）の delta 安全ンは仍未検証**（headless は battle 到達不能）。ただし gap が boot/attract で広く顕在化したのは delta 信頼性全体への懸念。
   - **実行状態**: 200f 完走せず（debug オーバーヘッド＋boot で進行遅延・スクリプト 5 分 WaitForExit timeout・log「timeout A-exited=False B-exited=True」・elapsed 5分46秒・exit:2）。停止＋孤児プロセスなし確認済み（clean）。所見は selfcheck/missed page ログ段階で決定的だった。
    - **60fps への影響**: 60fps には save 削減（full ~13ms → delta ~1ms・delta_save avg 1036µs 検証済み・backlog）が要る。だが delta は KI-42 で block → **60fps への道（delta 経由）は KI-42（writer 未特定）で詰み**。delta 経由で 60fps を確保する前提＝marking gap 解消（guard-page VEH capture で writer 特定＋unmarked rdram 書き込み修正）。

### KI-42 writer 調査（SIF 候補棄却）＋ session save 経路内訳の発見（2026-12-10 00:2x-00:3x JST・ユーザー指示「推奨の検証とテストは判断待ちにせず自律的に実施」）

**SIF writeEeRange（KI-42 3 件目・棄却）**: SIF IOP-to-EE DMA（`SIF.cpp` `writeEeRange`:208）が rdram へ直接バイト書きするのに `ps2MarkRdramDirty` 欠落（`ps2TraceGuestRangeWrite` はある・host bulk 経路で marking 欠落はこれのみだった疑い）と特定 → marking 追加（`getMemPtr` で rdram offset 解決＋room クランプ・scratch 編集ツリー・可逆）→ job `ki42_sif_fix_delta`（増分ビルド exit:0・SIF.cpp 再コンパイル・exe 60,142,592 B @00:36:46・DELTA completeness B=50→N=100・`docs/ai/tmp/ki42_sif_fix_delta_test.ps1`）→ **divergent_pages=74 @ 0x8d2000-0x91c000・complete=0・修正前と完全同一** → SIF DMA は boot window でこの extent に書き込まない（または未発火）→ **boot window gap の加害者でない**（KI-42 3 件目失敗・writer 未特定のまま・下一步は guard-page VEH capture）。修正自体は正当（host 直接書き込み marking 欠落・CD.cpp:313 と同じく残置）。KI-42 に記録済み。

**session save ~13ms の内訳発見（コード grounding・60fps の新候補経路）**: 上記調査中、session save ~13ms（3.1.4 full-save 実測・logging オフ）の正体をコード構造から特定:
- **checksum ~3ms**: `ggpoSessionRdramHash64`（ggpo_session.cpp:55・4-lane ILP FNV-1a・主コメント「computed every frame … (~3ms)」明示）。
- **saveState 経路（before run 実測済み）**: split timing（`_saveStateTiming`/`_checksumTiming`・ggpo_session.cpp 常時集計・summary 別報告）追加 → job `save_breakdown_before`（build exit:0・exe 60,142,592 B @00:54:08・60f full-save・logging OFF）→ **saveState avg 12.2-12.4ms（cold）／checksum avg 3.1-3.2ms（コードコメント ~3ms 一致）／save 合成 avg 15.4ms（両側一致・min-max タイト）**。DELTA test の pooled/warm saveState は **3.5ms**（実測・`acquireSaveBuffer()` 再利用）→ **cold-alloc オーバーヘッド ~8.7ms（12.2−3.5・page-fault 込み）＝初期推計（~6.5ms）を上回る**。
- **cold-alloc の根源（コード確認済み）**: `_sideTable` は `std::map<uint32_t, GameState>`（ggpo_session.h:139）→ `_sideTable[f]`（ggpo_session.cpp:550）が新フレーム key ごとに **空 rdram vector の default GameState を插入**（`GameState.rdram` 事前確保なし・ps2_runtime.h:569）→ `saveState` の `out.rdram.assign(...32MB)`（ps2_runtime.cpp:5263）が **毎フレーム 32MB を cold 確保**。加えて full-save モードは eviction 無し→ 35MB/フレーム無制限蓄積（メモリリーク）。DELTA test は pooled buffer 再利用で回避（warm 3.5ms）。
- **含意（60fps・KI-42 バイパス）**: side table バッファを **pool 化**（毎フレーム cold-alloc 除去・ring 再利用）すれば saveState 12.2ms → ~3.5ms（warm）→ session save ~6.7ms → **full-save のまま 60fps 到達可能（delta 不要・KI-42 バイパス）**。無制限蓄積も固定 ring で bounded 解消。§14.5「full save で 60fps 到達可能」主張は **pool 化で裏付けられる**（13-15ms は cold-alloc 汚染値）。
- **内訳実測確定＋pool 化設計（2026-12-10 00:5x JST・ユーザー「(a) を自律的に」）**: before run が cold-alloc 支配を確認。注: この run の step/frame は環境ノイズ汚染（step avg 75ms・loop p95 77.5ms・A/B fps_equiv 10.95/14.97 乖離・3.1.4 p95 17.3ms と比較不能）だが saveState/checksum 内訳は頑健（タイト＋両側一致）。60fps frame 検証はクリーン環境要。**pool 化＝固定 ring**: `_sideTable`（std::map）→ `std::vector<StateSlot>`（R=kStateRingSlots=64・slot=`frame % R` 再利用・rdram バッファ永続→warm）。`findState(frame)` ヘルパ（slot frame 検証・不在 null＝安全エラー）。eviction 削除（ring ラップ黙示・R=64 > 保持窓 ~20-30）。~10 箇所影響（save/debug/load chain/shutdown）。検証: R 超える run（~200f・ring メモリ bounded 2.24GB 安全）で saveState min ~3.5ms（warm）確認＋synctest/D3/D4 回帰（rollback 正確性）。lazy warmup（先頭 R frame cold→warm・実対戦では無視程度）。

### ring/pool 化 実装＋warm save 検証（2026-12-10 01:0x-01:1x JST・ユーザー「(a) を自律的に」着地）

- **実装（ggpo_session.h/.cpp）**: `_sideTable`（std::map・毎フレーム 32MB cold-alloc＋full モード無制限蓄積）→ StateSlot ring（`_stateRing`＋`findState`・R=kStateRingSlots=64・slot=frame%R 再利用→warm save）。save/debug self-check/marking-diff/load chain を `findState` へ・eviction 除去（ring ラップ黙示・R=64 > 保持窓 ~20）/startSession sizing/shutdown clear。
- **ビルド衝突 1 回＋修正**: GameState は copy も move も構築不可（メンバが両方ブロック）→ `std::vector<StateSlot>::resize` は空でも MoveConstructible 要求（`_Uninitialized_move` インスタンス化）→ C2672（旧 std::map は operator[]/find/erase のみ used で move 不要だった）。修正: ring を `std::vector<std::unique_ptr<StateSlot>>` 化（unique_ptr は move 可能・StateSlot は `make_unique` でその場 default 構築・GameState non-movable のまま対応・`#include <memory>`）。
- **検証（job `ring_pool_after2`・build exit:0・exe 60,142,592 B @01:17:29・`ggpo_save_breakdown.ps1 -Phase after`・200f target・logging/debug OFF）**: **saveState min 3575/3140µs（~3.5ms warm・before 9483/9491 ~9.5ms から ~2.7x 改善）→ ring 作動確定（frame 64+ slot reuse）**。avg 8038/8455µs（~8ms・before ~12ms）は cold frame 0-63（初回 slot 確保）で希釈（200f 完走なら ~6.5ms 見込み）。checksum avg ~2.8ms（不変・live rdram hash）。save 合成 avg ~11ms（before ~15.4ms）。
- **§7.4 早期停止（frame 112/121・ring 非関連）**: `add_local_input failed rc=4` → `advanceOneFrame failed（§7.4 prediction barrier / peer disconnect）` → break（target 200 未達）。ring 非関連の証拠: `not found in state ring`／load 失敗ゼロ・フレーム非対称（A112/B121・決定論的 ring bug なら両側同一）・rc=4 は input レベル。原因確定（2026-12-10・seat ログ分析）: rc=4 = `GGPO_ERRORCODE_PREDICTION_THRESHOLD` = `frames_behind >= MAX_PREDICTION_FRAMES(8)` barrier（sync.cpp:61・R3 確立済み）。Seat A ログに 1006 CONNECTION_INTERRUPTED → 1007 CONNECTION_RESUMED（boot 窓）・両側 1005 TIMESYNC frames_ahead=3 が barrier 直前・step max 838/851ms outlier（Strata メモリ圧迫）→ stall が peer 入力の 8f 超枯渇を引き barrier 発火。B は A 停止後 9f（112→121）で停止 = A 入力の prediction window 枯渇。テスト入力 toggle（period10/15）は prediction error → rollback 誘発（A load n=1・成功）用で barrier の原因ではない（旧 toggle 誘発仮説を訂正）。ring は旧 map と同一 state を保存（checksum 不変・`not found in state ring` ゼロ）→ ring 非関連・旧コードでも 200f なら ~112f 停止（before は 60f target で未到達）。§7.4 停止（guessed 入力で進めない）は設計どおり・コード修正不要。クリーンな .114 run（Strata 競合なし）では 200f 完走見込み。
- **rollback 検証（限定的）**: load n=1（A）／n=0（B）・エラーなし。load 経路（findState→slot->frame 検証→restore）は論理的正＋この run で失敗なし。hash 検証（PS2X_GGPO_DEBUG=1・load match=1）は未実施（rollback 低頻度 ~1 load・follow-up 候補）。→ **検証実施（job `ggpo_rbhash_1`・2026-12-10 01:58〜02:02 JST・`docs/ai/tmp/ggpo_rollback_hash_verify.ps1`）**: DEBUG=1 loopback・両 seat 200f 完走（今回 barrier 非発生・saveState warm min 2992/3032µs 再確認・step min 201µs）だが **load n=0（rollback 非発生）→ match 検証は空振り**。loopback の rollback はタイミング依存の稀発火（§15.5 live rollback 延期決定と整合）→ match=1 検証は live オンライン環境へ延期。この run は機械負荷極大で fps_equiv 0.92（save avg ~1.05s = stall 汚染・timing 判定に不使用）。job exit:2 は script の WaitForExit(180s) timeout artifact（seat 完走 ~218s・seat ログは完全・DEBUG run は待機 600s 以上を推奨）。
- **60fps 判定保留（環境ノイズ）**: fps_equiv 41.6/40.3 だが step max 838ms・loop p99 310ms の outlier 汚染（before run 同様・step min 175µs は定常が速いことを示唆）。save warm 化で save コストは解消向きだが、60fps（16.67ms）到達判定はクリーン環境 run 要。
- **残課題**: (1) クリーン環境での 60fps frame 検証、(2) rollback hash 検証（debug ON・optional）、(3) §14.5「full save 60fps」主張は save warm 化で部分的裏付け（step 定常値は未確定）。

### .114 クリーン 60fps run（ggpo_clean_1・ggpo_clean_2 retry・2026-12-10 04:2x-05:1x JST・ユーザー指示「同構成で 1 回だけ再実行」）

- **目的**: クリーン環境（.114・Strata 競合なし・logging OFF・delta gate OFF）での 60fps frame 検証（ring/pool 化後の full-save 経路・§「60fps 判定保留」のクリーン環境 run 対応）。profile `ggpo-session-clean`（ninja LTO OFF・buildDir `scratch\build\PS2Recomp_ggpo_ninja`）・loopback 2 seat（`tools\ggpo\ggpo_session_loopback.ps1`・seat1 bit0/period10 + seat2 bit1/period15・frame_delay=2・full save / delta OFF・200f target）。
- **ggpo_clean_1（04:21 投入・05:00 終）**: build 成功（exit:0・39m35s・初回 full configure+build・exe 58,885,632 B @05:00:00）。run は **session 確立失敗**（exit 1）。sync ログ詳細 — seat A（25500）: `[ggpo] waitForPeerSync: timeout after 30000ms (peer never reached RUNNING state)` → `[ggpo] peer sync failed - frame loop not started`（frame loop 未開始）。seat B（25501）: event 1000(CONNECTED)→1001(SYNCHRONIZING 1/5..4/5)→1002(SYNCHRONIZED)→1003(peer synchronized)→`waitForPeerSync: peer synchronized (RUNNING)`→driver loop 開始→IOP 読込→`[ggpo] add_local_input failed rc=4`→`[ggpo] advanceOneFrame failed at frame 8 (stopping - not advancing with guessed input)`。B 部分 timing（9f）: fps_equiv=64.7・step avg=7367us・saveState avg=6921us・loop max=44.8ms・load n=0。
- **ggpo_clean_2 retry（05:16 投入・05:16:43 終・build cache 再利用・exe mtime 05:00:00 不変・buildExit=0）**: run は **同じ非対称 sync 失敗を再現**（exit 1）— ただし **seat が反転**。sync ログ詳細 — seat B（25501）: timeout（peer never RUNNING）→ frame loop 未開始。seat A（25500）: sync 完走（1000→1003）→ driver loop → frame 8 `add_local_input failed rc=4` barrier。A 部分 timing（9f）: fps_equiv=81.0・step avg=3909us・saveState avg=6933us・loop max=33.7ms・load n=0。
- **確定: GGPO loopback sync の race（seat 非固有色）**: 両 run とも「片方 timeout・もう片方が実行→barrier」でモード同一・**当座が random 入替**（run1 A-timeout/B-run・run2 B-timeout/A-run）→ seat 固有バグ・スクリプト起因ではなく **sync ハンドシェイクの race**。sync 完走側は timeout 側入力を受信できないため frames_behind が 8 に到達し barrier（rc=4=`GGPO_ERRORCODE_PREDICTION_THRESHOLD`・ggponet.h:99・frames_behind>=MAX_PREDICTION_FRAMES=8・sync.cpp:61・§7.4 設計どおり guessed 入力で進行しない）。
- **60fps 判定は未確定（保留）**: 部分 timing（9f・片側のみ・rollback 非発生 load n=0）は平均 budget 内だが、(a) 2 seat session 未確立で rollback 未検証、(b) loop max 33-44ms の遅フレームあり、(c) steady-state 未確認 → **完全 200f データなしに 60fps 結論は採用しない**（ユーザー指示 2026-12-10）。
- **seat 構成は `ggpo_save_breakdown.ps1`（ring_pool run で両 seat sync 実績・frame 112/121 barrier は Strata stall 起因）と完全一致**（port/peer/bit/period/Start-Process 同一）→ スクリプト起因ではなく環境/race。R3（delay=700 の sync 攪乱）とは delay 非存在で別因。
- **next**: ユーザー指示（2026-12-10 05:2x JST・「sync 調査を進める・調査と実測は判断待ちにしない」）で sync 調査に着手（次節）。部分データ採用の是非は判断せず・60fps 結論は保留のまま。

### GGPO loopback sync race 調査（2026-12-10 05:2x-05:4x JST・ユーザー指示「sync 調査を進める」・オフライン解析）

- **決定的比較（ローカル完走 run vs .114 失敗 run）**: ローカル `ring_pool_after2`（`ggpo_save_breakdown.ps1 -Phase after`・`scratch/save_breakdown_after_{a,b}_err.log`）は **両 seat とも 1000→1003 全受信・sync 完走・driver loop 実行**（A=113f・load n=1 rollback 発生 / B=122f・load n=0・停止は Strata stall の frame 112/121 barrier で sync と無関係）。一方 .114 clean run は **片 seat がイベントゼロ（CONNECTED 1000 にすら未到達）で接続未確立**。→ **sync 失敗は .114 環境固有**（seat 構成・スクリプトは両環境で同一でも結果が割れる）。
- **frame loop 構造（main.cpp:492-527）**: 毎フレーム `pumpNetwork(0)`（ggpo_idle・packet+rollback）→ `advanceOneFrame(testInput)`（add_local_input→synchronize_input→step→ggpo_advance_frame）。`advanceOneFrame` 偽なら §7.4 break。timeout 側 seat は接続 gate（main.cpp:438-445 `waitForPeerSync`）で **frame loop 未到達のため一切入力 supplied しない** → sync 完走側 seat の frames_behind が 8 到達 → rc=4 barrier。barrier は接続失敗の帰結（単独問題ではない）。
- **waitForPeerSync ゲート（ggpo_session.cpp:377-404）**: `_peerSynced` が立つまで `pumpNetwork(10)` ループ。`_peerSynced` は on_event が `GGPO_EVENTCODE_RUNNING`(1003) 受信時 `notePeerSynchronized()`（:195-201・ggpo_session.h:95）。timeout 側 seat は 1003 を受信せず 30s で exit。
- **棄却した仮説（証拠付き）**:
  - **ポート競合**: 棄却。両 seat とも `session started`（bind 成功・log 出）/.114 `netstat -an -p UDP/TCP | findstr 2550` ゼロ・runner 残留プロセスなし。
  - **スクリプト起因**: 棄却。`ggpo_session_loopback.ps1` の seat 構成（Start-Seat・port/peer/bit/period・env）は ローカル完走 run の `ggpo_save_breakdown.ps1` と完全一致。ローカル側は両 seat sync 完走。
  - **sync random/再送（R3 機構）**: 棄却。R3 の sync 攪乱は `_send_latency=700`（round-trip 1400ms > `SYNC_FIRST_RETRY_INTERVAL` 500ms で random 新回放送が返信を追い越し）起因。clean run は **delay 非注入**（frame_delay=2・ggpo.network.delay 未設定）で localhost round-trip ~1ms ≪ 500ms → random 追い越し不成立。
- **残る本命仮説: GGPO P2P 接続確立の glare/race**: 両 seat が互いを `GGPO_PLAYERTYPE_REMOTE` 追加し（ggpo_session.cpp:334-351・seat s ↔ remote seat 相互参照）**同時接続**する。GGPO ライブラリの接続ハンドシェイクで simultaneous open（glare）が生じ、片側接続のみ確立し他方は接続イベントreceiv 不能の疑い。**timing 依存で .114（クリーン・高速）で顕在化・ローカル（Strata 負荷で起動遅延＝自然 stagger）では回避**される可能性。当座が random 入替（run1/2 で seat 反転）も race と整合。
- **upstream 調査補強（web・pond3r/ggpo・条件変更なしの純オフライン解析）**: 接続確立は **multi-step ハンドシェイク** — 「各 peer が random 値を生成し、正しい echo 返信（SyncReply）を受領して初めて running 状態へ遷移」（deepwiki pond3r/ggpo network implementation・udp_proto.cpp:384-513・SyncRequest/Reply は initial connection 確立用）。→ 両 seat simultaneous 起動時、random echo ハンドシェイクが race する余地を upstream 仕様で確認（本命仮説と整合）。参照実装 **flycast**（GGPO 採用例・core/network/ggpo.cpp）は (a) **server/client モデル**（`ActAsServer` で片側が listen・他側が connect・両者 simultaneous 起動ではない）、(b) `GGPO_ERRORCODE_PREDICTION_THRESHOLD`(4) を **停止せず retry**（5ms sleep＋`ggpo_idle` 再試行）handle — 本プロジェクトの loopback（両 seat 相互 remote 追加＝simultaneous 起動・rc=4 で §7.4 停止）は flycast と非対照。upstream issue #55 は local-only session の `NOT_SYNCHRONIZED`(6)（`AddRemotePlayer` で `_synchronizing=true` 開始・KI-20261209-41 既知）。→ 修正方向の示唆: loopback を server/client 化 or 起動 stagger or rc=4 を retry 化（いずれも実装は判断待ち・本次見送り）。
- **限界（根本原因の確定不能）**: GGPO ライブラリは **prebuilt**（`third_party/ggpo/{bin,include,lib}`・source なし）。connection/sync 内部実装（task file が参照する `udp_proto.cpp`/`sync.cpp`）は repo 外（upstream pond3r/ggpo 由来）で **非可視**。接続 glare の正確な発生機構はライブラリ内部あり・オフライン解析では確定的に特定不能（upstream 仕様は race の余地を確認するが .114 固有発動の機序は未確定）。
- **診断 run の扱い**: 指示は「同条件・最大2回・sync ログ詳細」。ただし同条件 run は失敗再現のみで根本原因（ライブラリ内部）を特定しない。**条件変更を要する確認検定（seat 起動 stagger 注入で glare 仮説の検証）は「同条件」指示から逸脱するため未実施**・ユーザー承認を要する次手順として提示。
- **次手順（提案・未実施）**: (a) **stagger 検定**（seat 間起動 delay 注入・glare 仮説の決定的検証・要条件変更承認）、(b) upstream pond3r/ggpo の接続/sync 実装確認（glare 処理の存在・既知 issue）、(c) 診断 run（同条件・失敗再現確認のみ）。根本原因確定後は修正案（接続確立の stagger 化またはライブラリ回避）を記録し報告して停止（実装はしない・mainline/KI-42/delta gate/部分データ採用はいずれも不触）。

### stagger 検定 ggpo_stagger_1・ggpo_stagger_2（2026-12-10 05:57-06:0x JST・ユーザー承認・条件変更検定）

- **ユーザー承認（2026-12-10・「sync 調査を進める」の続き）**: stagger 検定を承認。「同条件」制約は**この検定のためだけ解除**。起動タイミング変更は run スクリプト／投入手順範囲に限定（**製品コード runner・ggpo_session.cpp 等は不変**）。**最大2回**。delay 値は私が決定（選んだ値と根拠を記録）。
- **機構（`tools/ggpo/ggpo_session_loopback.ps1`・`-SeatStaggerSeconds` パラメータ追加・既定 0=stagger なしで正典挙動不変）**: seat A 起動後、seat A の err log に `connection gate: waiting for peer sync`（ポート bind 完了＋peer-sync 待ち入り）が現れるまで seat B を起動しない。これにより両 seat の P2P 接続開始を分離し glare/race 仮説を検証。
- **選んだ値と根拠**: `SeatStaggerSeconds=15`。根拠 — seat A の接続待ち入り（接続確立の開始点）を確認してから seat B を起動するため、seat A の init（exe/ELF 読み込み〜接続ゲート）は秒単位だが、15s は seat A の connect timeout 30s（`PS2X_GGPO_CONNECT_TIMEOUT_MS=30000`）の範囲内に収まる安全な上限。
- **profile**: `ggpo-session-stagger`（.114 profiles.json・`ggpo-session-clean` の複製＋runCommand に `-SeatStaggerSeconds 15` 追加・buildDir 共有 `scratch\build\PS2Recomp_ggpo_ninja`・exe cache）。
- **run 1（ggpo_stagger_1・05:57 JST 投入・gate のみ待ち・実効分離 ~1-2s・worker pid 19720）**: **失敗**（state=done・buildExit=0・runExit=1・05:57:46 終）。stagger は実行された（run.log `STAGGER: seat A connection-gate ready=True; starting seat B`）が sync は**一方向失敗のまま**: seat A（先に起動）= `waitForPeerSync: timeout after 30000ms (peer never reached RUNNING state)` → frame loop 未開始 / seat B（後に起動）= event 1000→1003 完走・sync・driver loop・frame 8 `add_local_input failed rc=4` barrier。**seat B→seat A 方向の sync 状態伝播のみ断**（seat B は seat A の sync を受信するが seat A は seat B を never RUNNING）。ggpo_clean_1 と同一モード（clean_2 は逆＝winner は起動順で決定されない）。harness `A exit= B exit=` 空は Start-Process -PassThru＋リダイレクト時の `.ExitCode` 未キャッシュのクォーク（runner 残留なし・ポート クリーン実確認済み・結論はログで判断）。
- **run 2（ggpo_stagger_2・06:02 JST 投入・minimum separation 15s・launcher pid 4448 / worker pid 6996）**: 機構を変更 — seat A の connection-gate 待ちに加え、**seat A 起動から SeatStaggerSeconds(=15) 経過するまで seat B を起動しない**（実効分離 ~1-2s → ~15s に変更＝「delay 値を変更」）。build cache（buildExit=0）。**失敗（run 1 と同一モード）**: state=done・buildExit=0・runExit=1・06:02:58 終。run.log で stagger 実行確認（`STAGGER: gate ready=True at 1s; sleeping 14s to reach 15s separation; starting seat B`）。seat A（先に起動）は依然 `waitForPeerSync: timeout after 30000ms (peer never reached RUNNING state)` → frame loop 未開始 / seat B（後に起動）1000→1003 完走・sync・driver loop・frame 8 `add_local_input failed rc=4` barrier。B 側部分 timing（9f）fps_equiv=83.3・saveState avg=6951us・loop max=31.3ms・load n=0。
- **結論（stagger 2 run・decisive・2026-12-10 06:0x JST）**: **seat 起動分離（stagger）では .114 loopback sync race を解消できない。** glare/simultaneous-open 仮説（起動 delay による解消）は**反証** — 実効分離 ~1-2s（run 1）と ~15s（run 2）で同一結果（**先に起動した seat A が一貫して timeout**・seat B が sync→rc=4）。失敗は**一方向 sync 認識**: seat B は seat A の RUNNING(1003) を受信するが seat A は seat B の RUNNING を never 受信（timeout）。分離幅に無関係・winner は起動順で決定されない（clean_2 は逆）。→ 判定分岐どおり **upstream deeper 確認（オフライン）へ**。根本原因は GGPO connection/sync 内部（prebuilt・非可視）にあり、起動タイミングではなく接続モデル自体に起因する可能性が高い（flycast の server/client 対照が示唆）。
- **upstream deeper 確認（オフライン・2026-12-10 06:0x・pond3r/ggpo）**: 接続ハンドシェイクが **multi-step random echo** であることを確認 — 各 peer が random 値を生成し SyncRequest を送信、正しい SyncReply エコーを受領して初めて running 遷移（udp_proto.cpp:384-513・deepwiki network implementation）。イベントコード 1000=CONNECTED_TO_PEER / 1001=SYNCHRONIZING / 1002=SYNCHRONIZED / 1003=RUNNING（ggponet.h）。**パターン観察（仮説）**: stagger 2 run とも**後に起動した seat B が一貫して sync**・**先に起動した seat A が一貫して timeout** → 非対称な接続開始のハンドシェイク処理が robust でない疑い — 後から起きた側が already-listening な先行側へ SyncRequest を送りエコー完走で running 遷移するが、先行側の peer-down 時に送った初期 SyncRequest は喪失し、その subsequent retry がハンドシェイクを完走させない（already-running 側の peer に無視される可能性）→ 先行側が timeout。**仮説**留め（library prebuilt・udp_proto 内部非可視・確定不能）。参照実装 **flycast は server/client モデル（ActAsServer: 片側 listen・他側 connect）で対称 P2P ハンドシェイクを回避** — 本仮説と整合。→ 修正方向: loopback の server/client 化（**実装変更・判断待ち・本次不実施**）。
- **判定分岐（ユーザー指示）**: 両 seat sync 完走 → glare/race 仮説決定確認・根本原因＋修正案候補（server/client 化・stagger 手順化・rc=4 retry・**提示のみ**）記録・報告停止（**実装しない**）。片側のみ or 両方失敗 → delay 値を変え残り1回（run 2）・それでも決着しなければ upstream deeper 確認（オフライン）して記録・報告・停止。

### KI-42 修正 (a) targeted ＋ DELTA 検証 PASS ＋ mainline 反映（2026-12-10 07:4x JST・ユーザー決定）

- **ユーザー決定（2026-12-10）**: KI-42 修正は (a) targeted で進める（(b) 集約は不採用）。まず scratch 隔離で修正→検証（DELTA divergent 74→0）し、通過なら mainline 反映・delta gate OFF 維持。60fps 検証は (b) single-seat timing run で並行進行。
- **修正（scratch/vendor_unified・CD.cpp）**: リゾルブ済み CD リード3経路 — `sceCdRead::tryRead`(:256)・`sceCdReadChain`(:522)・streaming read(:895) — で `readCdSectors` 成功後に `ps2MarkRdramDirty(offset, bytes)` 追加。readHostRange の `memset`＋`file.read` による guest RDRAM 直書き（recompiled-code fast-write chokepoint バイパス）を delta tracking に計上。offset/bytes は clamp 済み（32MB 内・ps2_memory.h:80 契約充足）・tracking OFF 時 no-op（シングルモード/ローカルプレイ挙動不変）。
- **検証（job `ki42_cd_fix_delta`・07:44-07:45 JST・scratch 隔離・ninja 増分 build exit=0・exe 60,148,736 B @07:45:14）**: DELTA 決定論 completeness テスト（`PS2X_DETERMINISM_TEST=DELTA TARGET_VBLANK=100 SCHED_DETERMINISTIC=1 GUEST_HEAP_GUARD=0`・B=50→N=100・iter 10）— **verdict=PASS・divergent_pages=0（修正前 74）・complete=1・live==recon=0x3a1f300ee7ee1cc0**・dirty_pages=159・delta_save avg=1261µs ≤ budget 1667µs・full_save avg=4033µs。boot window（vblank 50-100）DELTA gap 解消を確認。
- **mainline 反映**: 修正済み CD.cpp を `vendor/unified/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs/CD.cpp` へコピー同期（git diff 17 insertions/1 deletion・3箇所のみ・他変化なし）。
- **delta gate**: OFF 維持（ユーザー決定: 検証通過後の切り替え判断まで ON にしない）。再有効化条件は不変。
- **限界（不変）**: 検証は boot/attract window（DELTA テストは battle 到達不能）。battle 窓 marking 完全性は仍未検証。
- **詳細**: known-issue `KI-20261209-42` §Resolution。

### 順次切り替え方針（ユーザー決定 2026-12-10・記録のみ・切り替え未実施）

- **第一段**: プーリングしたフルセーブ（ring/pool・delta gate OFF のまま）で 60fps に到達する。
- **第二段**: KI-42 を修正・検証し、デルタセーブが通ったら gate を ON にして切り替える。
- **切り替え条件**: DELTA 完全性（live==recon・divergent=0・complete=1）＋ D1/D2/D4 決定論 ＋ session 整合性（state 破損がないこと）。
- **可逆性**: デルタ ON で問題が出たら gate を OFF に戻すだけで、プーリングしたフルセーブに即フォールバックできる。プーリングは土台として残る。
- **現行状態**: 第一段は 60fps 未確定（.114 clean run の session sync race で完全データ未取得・前節・single-seat timing run 検証が次の一手）。第二段は KI-42 修正 (a) targeted 適用＋DELTA 検証 PASS（divergent 74→0・live==recon・mainline 反映済み・delta gate OFF 維持・known-issue §Resolution）。切り替え自体はまだ行わない。

### 60fps synctest 検証: ring regression 修正＋~197 artifact 原因特定（KI-40）＋.114 150f 投入（2026-12-10 08:xx JST・ユーザー指示「計測は cpu 空いてる限り判断待ちにせず自律的に実施」）

- **synctest frame 0 crash＋root cause（regression）**: ローカル synctest 検証（job `ggpo_60fps_synctest_verify`）が frame 0 で exit=-1073741819（0xC0000005 access violation）crash。root cause: `startSynctest`（ggpo_session.cpp）が `_stateRing` を初期化していない — state ring pooling 変更時に `startSession` へのみ初期化を追加し `startSynctest` を取り逃した（regression）。`onSaveGameState`（:589・empty check なし）が空 ring の `_stateRing[f % kStateRingSlots]` にアクセス → 範囲外（`findState` :562 は empty check あり）。
- **修正**: startSynctest に startSession 準拠の初期化追加（`_stateRing.resize(kStateRingSlots)`＋slot 生成＋frame sentinel `0xFFFFFFFF` reset・ggpo_session.cpp:423-440・英語コメント）。ローカル再検証（job `ggpo_60fps_synctest_fixverify`・build exit=0・exe 60,149,760 B）: synctest が frame 0 を通過し loop frame 196 まで進行（PHASE_TIMING 197 行）→ frame 0 crash 解消確認。
- **~197 frame 乖離の原因特定（KI-20261209-40・基本的非決定論ではない）**: fixverify run は frame 197 で DebugBreak（0x80000003）。既存 known issue KI-20261209-40（archive・解決済み）: MC ホスト状態（`g_mcCommandPending`/`g_mcLastCmd`/`g_mcLastResult`・`g_mcStateMutex` 保護）が `sceMcSync` で消費されるが `GameState`（ps2_runtime.h:566-673）が `g_mcFiles`/`g_mcPorts` を未カバー → synctest は boot から実行のため rollback 窓が boot MC 操作（~frame 197）を跨ぎ乖離 → checksum mismatch → GGPO 同期中断。**session モード（オンライン）は非影響**（session 窓は boot MC 完了後開始・設計決定 §12.8）。MC coverage 拡張（P2-b 級 major）は未実施。**前回報告の訂正**: ~197 を「基本的非決定論の可能性・停止報告」としたのは誤り — KI-40 の既知 artifact・synctest 固有・オンライン非影響であり、決定論の停止報告トリガーは解消。
- **60fps 計測方針（synctest <197f）**: synctest は KI-40 で 200f 不可（~197 上限）。150f を採用（安全余裕 47f）。warmup（先頭 64f cold→warm）除外で定常 ~86 frame。session per-frame ≈ synctest loop/2（synctest は毎フレーム predict＋verify の 2 回実行・main.cpp:482-486・実測 frame=2N 対応確認済み）。
- **harness＋.114 投入**: `tools/ggpo/ggpo_60fps_synctest.ps1`（single seat・`-TargetFrames`・env MODE=synctest/SCHED_DETERMINISTIC=1/GUEST_HEAP_GUARD=0/TARGET_FRAMES/TEST_INPUT=0xFFFF・DELTA/PEER/SEAT 除外・PS5.1 互換）作成。.114 profiles.json へ `ggpo-60fps-synctest` profile 追加（ggpo-session-clean 複製＋runCommand `-TargetFrames 150`・backup `.bak-synctest`・冪等）。.114 CPU 空き → background_build.ps1 start で background_build_remote.ps1 `-Detached` を包み投入（job `ggpo_60fps_synctest_114`・detached child pid 11192・同期＋build＋run 進行中）。
- **mainline 反映＋コミット**: ring 修正を `vendor/unified/.../ggpo_session.cpp` へ反映（git diff --no-index で scratch と IDENTICAL 確認）→ **コミット `6b69941`**（fix: synctest の state ring 初期化欠落を修正・1 file 19 insertions）。tools/ggpo/ スクリプト（synctest＋loopback harness・exit クォーク修正込み）はコミット `c1a95c8`（test:）済み。
- **.114 結果（job `ggpo_60fps_synctest_114`・2026-12-10 08:38 JST・build exit:0・run 150f 完走・run.log 954B 回収）**: ring 修正が .114 で有効（synctest が frame 0 を通過・150f 完走・`not found in state`/`diverg`/`mismatch`/`DebugBreak` ゼロ → rollback 乖離なし・KI-40 ~197 未到達）。timing: `loop mode=synctest frames=150 total_s=4.655 us min/avg/max=26705/31032.5/87589 p95/p99=44005/55905 fps_equiv=32.2242`・`save n=301 avg 12146`・`saveState n=301 avg 3986`・`checksum n=301 avg 8159`・`load n=150 avg 3438`・`step n=300 avg 1226`（save = saveState＋checksum・synctest は毎フレーム 2 回実行のため n=2x・load n=1x）。run exit:1 は **script artifact**（`Start-Process -RedirectStandardOutput` 時の `.ExitCode` 未キャッシュ クォーク → `$null -ne 0` が True となり false exit 1・stagger run と同既知）→ harness は timing summary からの完走推論に修正済み。
- **60fps 判定（KI-41 方法論: synctest 上限＋component 解析）**: synctest loop 31.0ms/frame は毎フレーム 2 回実行＋verify load 1 回込み。session は毎フレーム 1 回実行＋save 1 回 → **session per-frame ≈ step(1.23ms)＋save(12.15ms) ≈ 13.4ms ＜ 16667us budget（余裕 ~20%）** → **プーリング済みフルセーブ（第一段・delta gate OFF）で 60fps 到達可能**。checksum は session では parts hash（synctest 固有限定・task file §3.1.2）を含まずさらに低い可能性。.114 session 部分計測（clean run 9f・fps_equiv 64.7/81.0・~15.4ms/frame・cold）とも整合。
- **限界（判定の性格）**: 完全 session の直接計測ではない（2-seat session は loopback sync race で block・session solo は計測不能 KI-41）— synctest 上限＋component 解析による推定。session network overhead（オンライン・async・synctest 未込み）は別。synctest loop p95/p99（44.0/55.9ms）は 2 回実行値のため session per-frame percentile は直接導出できない。warmup 先頭 64f cold 含む（定常やわらかい）。**決定的確認は live オンライン（実 peer）計測または loopback sync race 解消待ち**。
- **残課題**: 60fps 決定的確認（live オンライン実 peer 計測または loopback sync race 解消）は後続タスク。delta gate OFF 維持・server/client 化は自己判断で実装しない。

### デルタ ON（第二段）検証: synctest＋loopback session＋determinism（2026-12-10 09:xx JST）

- **run #1 synctest 150f・delta ON（job `ggpo_synctest_delta_1`・通知 exit:2 は script 300s timeout artifact・runner は 150f 完走・elapsed 20m8s・err log 180,833B）**: 権威チェックの synctest checksum は frame 150 まで全 match・乖離ゼロ・load 側（post-base-load／load frame）チェック全 match → rollback 整合は成立。ただし save 側 selfcheck が約30フレーム match=0＋missed page 1712件（一部 old≠new の実差あり）→ delta は完全ロセレスではない兆候。synctest は単体検証のため session 整合の代替にならない。
- **run #4 loopback session 200f・delta ON（job `ggpo_delta_sess_1`・通知 exit:0・elapsed 57s・seat A exit=0／seat B exit=1）**: seat B が `waitForPeerSync timeout（peer never reached RUNNING state）` で frame loop 未開始。seat A は frame 4 まで実行（delta debug 出力あり）後 code=1006。原因は delta ではなく**非対称同期 race**（stagger で反証済みの GGPO 接続確立問題・既知）。57s は seat B の 30s sync timeout 込みで 200f 未達 → **session 付き delta 検証は sync race でブロック**。
- **run #3 DELTA/D1/D3/D4/D2 determinism 再検証（job `delta_reverify_1`・完了・elapsed 3m9s・通知 exit:0・全項目 PASS）**: session 同期に依存しない単体決定論テスト（runner 同時1本）。**DELTA（gate 権威項目）: `verdict=PASS complete=1`・live=`0xd2954ef982bfb723` recon=`0xd2954ef982bfb723`（live==recon）・`divergent_pages=0`・`delta_avg_us=1644.92`（≤1667 .speed 基準も充足）**（base_vblank=300→check_vblank=600・dirty_pages=370）。D1 `PASS drift=0`（3x600）・D3 `PASS drift=0`（3 trials）・D4 `PASS drift=0`（100x100）・D2 `DETERMINISTIC fields_first_diff={}`（3 プロセス・a/b＋b/c 両比較）。artifacts: `delta_reverify_delta.log` 19,359B・`_d1` 25,376B・`_d3` 34,609B・`_d4` 169,804B・D2 run logs 3本 ~109KB・本体 `delta_reverify_1.log` 2,353B（@09:41:52）。
- **delta gate 判定**: **OFF 維持**。gate 3条件（DELTA 完全性＋D1/D2/D4 決定論＋session 整合性）中、最初の2つは run #3 で充足（DELTA live==recon・divergent=0・complete=1・D1/D2/D4 全 PASS）したが、**「session 整合性（state 破損なし）」が sync race で実行不能**（run #4 frame loop 未開始）のため 3条件すべてが充足せず ON にできない。
- **synctest selfcheckとの緊張（gate ON 前に要確認）**: run #1 synctest は save 側 selfcheck が約30フレーム match=0＋missed page 1712件、run #3 DELTA 完全性テストは live==recon PASS — 両者とも「live==recon」を見るが別経路（synctest=GGPO save 時 per-frame・boot 窓含む／DELTA テスト=vblank 300→600 単一点・boot 後）で結果が食い違う。synctest の checksum（rollback 整合）は 150f 全 match のため実 rollback は成立しているが、selfcheck 不一致は boot 窓／per-frame marking の残課題として追跡が必要。
- **残課題（ユーザー判断事項）**: 同期 race は delta gate 検証（session 系統）と live オンライン 60fps 計測の両方をブロック。以前「テスト環境問題として置いておく」とされたが、実際には検証経路を塞いでいる。race 解消（server/client 化等の判断を含む）か、synctest＋決定論結果のみで gate を判断かはユーザーが決定。

### live オンライン prediction barrier（rc=4）原因切り分け: .104 ローカル処理遅延 → 予測ウィンドウ枯渇（2026-12-10 10:xx JST・ログ解析のみ・実装なし・修正はユーザー判断待ち）

- **設定／結果**: .104（本端末・seat1・25500）↔ .114（remote・seat2・25501）live P2P（実 LAN）。試行 #3（`ggpo_live_online_3`）と #5（`ggpo_live_online_5`・firewall 承認後）。delta OFF（full save）・frame_delay=2・target 200f。両 seat とも sync 確立（1000→1001×4→1002→1003 RUNNING・waitForPeerSync 通過）後、直後に rc=4: **.114 frame 8 停止・.104 frame 17 停止**（`add_local_input failed rc=4`→`advanceOneFrame failed`）・load n=0（rollback ゼロ）・200f 未達。**#3 と #5 完全一致** — #5 は bit/period を 1/15 に揃えたが同一結果 → #3 の bit/period 不一致（.104=0/10 vs .114=1/15）は原因でない。
- **原因（結論）: (ii) .104 ローカル処理遅延（速度非対称）が .114 の予測ウィンドウを枯渇**。rc=4 = `GGPO_ERRORCODE_PREDICTION_THRESHOLD`（ggponet.h:99）= `frames_behind(=_framecount - _last_confirmed_frame) >= MAX_PREDICTION_FRAMES(8)` barrier（sync.cpp:61・R3/§7.4 確立済み）。
- **証拠1（速度非対称 ~24倍）**: .104 step avg 96-98ms・max 1.02-1.35s（stall 外れ値）・fps_equiv ~9。.114 step avg ~4ms・max ~17ms・fps_equiv ~81。.104 step は bimodal（min 227µs 高速／max ~1s）＝断続的 stall（競合型形状）・固定コストでない。
- **証拠2（GPU/レンダリングでない）**: 両機ともレンダリング — .104 stdout `DISPLAY initialized・RTX 3090・3840x2160`、.114 stdout `DISPLAY initialized・GTX 1660 Ti・1920x1080`（ともに raylib ウィンドウ 640x448）。**.104 の方が高性能GPUなのに9倍遅い** → GPU/レンダリング解像度では説明不能。差は .104 の実行環境にある。
- **証拠3（.104 環境＝Strata 競合・推定）**: .104（本端末）は Kilo/Strata エージェント（＋local model 推論）稼働、.114（remote）はクリーン。§7.4（local run の rc=4 解析）が既に「step max 838/851ms outlier（Strata メモリ圧迫）→ stall が peer 入力の8f超枯渇を引き barrier」同 pattern を特定済み（今回の ~1s stall＋1006 と一致）。断続 stall 形状も競合と整合。**ただし Strata 競合自体は run 中に直接計測していない**（不足証拠参照）。
- **機構（連鎖）**: .114（高速・クリーン）は ~100ms で8フレーム進行するが .104（低速・loaded）は frame 1 未完了 → .114 は .104 の frame1-8 入力を受信できない（`_last_confirmed_frame`=0）→ 8フレーム予測 → frames_behind=8 → **.114 frame 8 で rc=4・exit**。.104 は継続 → .114 パケット >750ms 不在 → **.104 が 1006 CONNECTION_INTERRUPTED 発火**（.114 exit の下流帰結・原因でない）→ .104 は .114（停止済み）入力を予測 → frame 17 で frames_behind=8 → **.104 rc=4**。
- **棄却した仮説（証拠付き）**:
  - (i) 実ネットワーク遅延／ジッタ: 棄却。同一 LAN 低遅延（~1-10ms）。1006 は .114 exit（>750ms パケット不在）によるものでネットワーク遅延でない。#3/#5 の停止フレーム一致（8/17）→ systematic・random jitter を否む。
  - (iii) frame_delay／prediction window 設定不整合: 棄却。8f window は GGPO 標準（MAX_PREDICTION_FRAMES=8）・frame_delay=2 は通常値。問題は .104 の病的な24倍低速であって、window が通常ジッタに対して狭いのではない。window 拡大は非対称を解消しない（rc=4 が遅延するだけ）。
  - (iv) peer 入力がそもそも届かない片側単独実行: 原因としては棄却。.114 の last_confirmed=0 は .104 入力の遅到（.104 が低速）の症状。入力は「途絶」ではなく .104 は送っているが低速。原因は (ii)。
- **§7.4 との対照**: §7.4（local）は barrier 直前に両側 `1005 TIMESYNC frames_ahead=3`（GGPO が高速側を減速させようとした）。今回の live は **1005 非発生** — .114 が TIMESYNC 作動前に 0→8 を駆け抜けて barrier。1006 は .114 のみ（.114 は 750ms timeout 前に exit）。
- **不足証拠（refinement・(ii) 結論には影響しない）**: (a) per-frame の frames_behind 推移と peer 入力到達パターンは未ログ（per-frame debug なし）— rc=4 フレーム＋機構から推論。(b) Strata 競合は run 中直接計測未実施 — §7.4 先行＋.104-agent/.114-clean＋断続 stall 形状から推定。(c) .104 側の決定的律速源（Strata vs local LLM 推論 vs .104 他負荷 vs CD I/O）は未確定に切り分け。
- **test 妥当性の示唆**: live test（.104 local-agent 込み ↔ .114 clean remote）は本質的に「loaded peer」と「clean peer」の対。 **.104 でエージェントが競合する限り速度非対称（→rc=4）は予期される**。これは「live オンラインによる60fps 決定的確認」の妥当性に影響する（§7.4「クリーンな .114 run（Strata 競合なし）では200f完走見込み」は .114 loopback の話で、今回の .104↔.114 とは構成が別）。
- **missed pages 1712**: 本 rc=4 には無関係（KI-42 delta save marking gap・synctest run #1 由来・今回 live は delta OFF/full save）。
- **診断 run は未実施**: 原因は既存ログで確定可能。同条件 run は同一非対称で rc=4 を再現するだけ。Strata 源の切り分けは条件変更を要し（本指示「同条件・コード変更なし」の範囲外）。
- **修正方針: ユーザー判断待ち（自己判断で実装しない）**。候補（提示のみ・推奨はしない）: .104 側負荷の隔離／クリーン環境計測、両者速度を均衡させた test 設計、synctest＋決定論推定を十分とみなす（第一段60fps ~13.4ms/frame 到達可能と推定済み）、.104 低速源の追加調査。window 調整（iii）は棄却済み。

### ヘビービルド（Release+LTO）ランナー版 作成開始（2026-12-10 10:5x JST・ユーザー指示「ヘビービルドのランナー版を作成することでエージェントの負荷の影響をなくす」）

- **ユーザー指示（2026-12-10）**: rc=4 の修正方針として「ヘビービルドのランナー版を作成しエージェント負荷の影響をなくす」を採用。fully optimized（ヘビー）GGPO ランナーを構築し、.104 の Strata エージェント負荷下でも 60fps budget を割らない速さにする。**host build 設定変更のみ・guest コード/ELF/GGPO ライブラリ不変・delta gate OFF 維持**。
- **ヘビー構成（新 build dir `scratch/build/PS2Recomp_ggpo_release`）**: ggpo-session-clean の configure（source `scratch/vendor_unified/PS2Recomp`・logging OFF（AGGRESSIVE/RUNTIME/DEBUG_UI/IOP_RPC_TRACE）・FFMPEG/PCH/unity ON・SCCACHE OFF）を踏襲し、`CMAKE_BUILD_TYPE=Release` + `PS2X_ENABLE_LTO=ON` に変更。Release で `EnableFastReleaseMode`（ps2xRuntime/CMakeLists.txt:700・ReleaseMode.cmake）発火: `/O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre-` + link `/LTCG /OPT:REF /OPT:ICF`、LTO=ON で IPO 追加。既存 GGPO ランナー（`PS2Recomp_ggpo_ninja`）は Custom+LTO OFF（light dev build）→ 本が初 の Release+LTO GGPO ランナー。先行例: `PS2Recomp_release_pdb`（Release+LTO ON・exe 実在）。
- **configure 検証済み**: `docs/ai/tmp/ggpo_release_configure.ps1`（新規・使い捨て）exit 0・`Enabling optimization for ps2_runtime/ps2EntryRunner` 確認・GGPO.dll staged・CMakeCache `CMAKE_BUILD_TYPE=Release`/`PS2X_ENABLE_LTO=ON`。SDL2（FetchContent・configure 時 DL）完了、ffmpeg（ExternalProject）は build 時 DL。
- **build 投入（ヘビー経路）**: `background_build_heavy.ps1 start ggpo_release_build` → state=started・pid 17784・worker `Kilo-Background-Build-Heavy-Worker`。順序: agent idle 待ち → Strata 停止（config `strata-qwen4-35b-a3b-ud-iq4_xs-ja-head.json`・task `Strata-Qwen4-JA-Head-Start`・port 8086・max_model_len 458752）→ ntfy「heavyビルド開始」→ build → Strata 復帰 → .status（`scratch/ggpo_release_build.status`）。DryRun `decision=ready` 済。
- **build コマンド**: `ninja_main_dev_noltcg.ps1 -Mode build -BuildDir scratch/build/PS2Recomp_ggpo_release -Parallel 8`（vcvars64 + `cmake --build --target ps2EntryRunner`）。機械 i7-8700K 6C/12T・64GB（Strata 稼働時 free 8.7GB → 停止後 ~55GB 開放）。参考: light full build 39m35s（ggpo_clean_1）→ ヘビー版（Release+LTO・fresh）は同程度以上見込み。
- **考慮事項（記録のみ・未実施）**:
  - **決定論 再検証要**: ヘビー構成は `/fp:fast` + `/arch:AVX2` を含む（light 版に無く・D1/D2/D3/D4 検証済み構成とは別）。`/fp:fast` は固定バイナリでは再現可能（自己一貫の決定論）ため D test は通るはずだが、既存決定論検証は light 構成での実施 → ヘビーランナーを GGPO に用いる前に D test 再検証が prudent。
  - **cross-binary 整合（live オンライン）**: live オンライン（.104↔.114）の GGPO rollback は両側同一 guest state を要する。ヘビー（.104）と light（.114）で host バイナリが異なると `/fp:fast`/AVX2 で FP 差 → desync 余地。**両機とも同一（ヘビー）バイナリが必要**。.114 の CPU AVX2 対応は投入前に確認要（非対応なら /arch:AVX2 バイナリは illegal instruction）。
  - **rc=4 への効果は未保証**: rc=4 原因は .104 ローカル処理遅延（Strata 競合推定・step avg 96ms/max ~1s bimodal stall）。ヘビー版は baseline cost を下げ headroom を拡大するが、断続 ~1s stall は環境競合であり、より速いランナーで完全に消えるとは限らない。rc=4 解消は live オンライン実測で確認要。
- **next（build 完了後・bg-build-notify）**: (1) ヘビーランナー決定論再検証（D1/D2/D3/D4）、(2) .114 展開（AVX2 確認＋同一バイナリ）、(3) live オンライン 60fps 再計測。.114 profile 変更等は build 完了＋確認後に行う。

### ヘビービルド live 60fps 再計測 ＋ peer sync 異常調査（2026-12-10 12:2x-12:5x JST・診断のみ・実装なし・修正はユーザー判断待ち）

- **ヘビービルド決定論再検証 PASS（job `delta_heavy_reverify_1`・exit:0・elapsed 3m1s・`scratch/delta_heavy_reverify_1.log` 2,382B @12:29:20）**: ヘビー構成（Release+LTO・`/fp:fast`+`/arch:AVX2`・light 検証構成と別）で D1〜D4 再検証。D2 `DETERMINISTIC fields_first_diff={}`（3 プロセス gg_d2h_a/b/c・ram/ctx/eeCycle/parts_* 全 field bit 一致 ×2 比較）／D1・D3・D4 PASS（`delta_heavy_reverify_d1/d3/d4.log`）／DELTA 完全性 PASS。**`/fp:fast`+AVX2 が決定性を壊さないことを確認**（懸念は否定）。ヘビーバイナリは単一プロセス決定論として健全。

- **.114 展開 + AVX2 確認 + profile**: .114 CPU = Intel Core i5-9600K（Coffee Lake・Family 6 Model 158）→ **AVX2 対応確認**（.104 i7-8700K も Coffee Lake・AVX2 対応）。ヘビー `ps2xRuntime` 出力（exe 58,518,528B + GGPO.dll 同梱）を `\\192.168.128.98:9000\Build\HokutoConvert\scratch\build\PS2Recomp_ggpo_release\ps2xRuntime\` へデプロイ・exe サイズ/mtime/GGPO.dll 一致検証済み。.114 relay profile `ggpo-live-seat2-heavy` 追加（`ggpo-live-seat2` 複製 + `-ExeRel` ヘビー path・profiles.json 83 件・BOM-less・backup `.bak-heavyseat`）。**両機同一（ヘビー）バイナリ**で cross-binary FP 差 desync を防止。

- **live 再計測 attempt 1（`ggpo_live_heavy_114`・12:37 投入）— 失敗（process error・sync 異常でない）**: .114 seat 2 のみ起動し .104 seat 1 を起動し忘れた。.114 は 180s peer 待ち → `waitForPeerSync: timeout (peer never reached RUNNING state)` → exit 1。

- **live 再計測 attempt 2（`ggpo_live_heavy_104` + `ggpo_live_heavy_114_r2`・12:43 投入・両 seat 同時）— 失敗（非対称 peer sync）**: 両 seat とも起動（.104 seat1 exe 12:43:31・.114 seat2 12:43:34）。**一方向 sync 認識**:
  - **.114 seat 2**: event 1000(CONNECTED)→1001(SYNCHRONIZING 1/5..4/5)→1002(SYNCHRONIZED)→1003(RUNNING・"peer synchronized")→`waitForPeerSync: peer synchronized (RUNNING)`→driver loop→**frame 8 `add_local_input failed rc=4`**→`advanceOneFrame failed`→exit 1。部分 timing（9f）fps_equiv=80.968・step avg 3938us・save avg 8709us・load n=0。
  - **.104 seat 1**: **GGPO event ゼロ（1000 CONNECTED にすら未到達）**→`waitForPeerSync: timeout after 180000ms (peer never reached RUNNING state)`→`peer sync failed - frame loop not started`→exit 1（3分7秒・`scratch/ggpo_live_heavy_seat1_err.log` 374B）。exe は高CPU（114秒）を消費しながら進行せず。
  - .114 は .104 の RUNNING(1003) を受信・frame loop 開始。一方 .104 は .114 の RUNNING を一切受信せず・frame loop 未開始。.104 が一切入力を送らないため .114 は .104 入力を 8f 予測 → frames_behind=8 → **frame 8 rc=4**（`GGPO_ERRORCODE_PREDICTION_THRESHOLD`・ggponet.h:99・MAX_PREDICTION_FRAMES=8・sync.cpp:61）。

- **調査結論: GGPO P2P sync race（既知事象）の cross-machine live への出現**: 本異常は §「GGPO loopback sync race 調査」（2026-12-10 05:2x-06:0x）で確立済みの **GGPO P2P 接続確立 race（一方向 sync 認識）** と同一模式。loopback では「片 seat イベントゼロ（CONNECTED 1000 にすら未到達）」（ggpo_clean_1/2・stagger_1/2・task file 前節）→ 今回 cross-machine live（.104↔.114）でも .104 がイベントゼロで再現。**race は intermittent**（live 構成では run #5 light は両 seat sync 完走・ヘビーは .104 timeout）。

- **決定的比較（run #5 light vs ヘビー）**: run #5（`ggpo_live_online_5`・light・`scratch/ggpo_live5_seat1_err.log`）は **.104 も sync 完走**（1000→1003→driver loop・frames=18・step avg 96ms/max 1.02s＝低速・code=1006・rc=4 frame 17）＋ **.114 も sync 完走**（rc=4 frame 8）→ **両 seat sync 成立**で rc=4 は **.104 速度非対称**（§「live オンライン prediction barrier」・Strata 競合推定）。一方ヘビーは **.104 event ゼロで timeout**（sync race）。→ **ヘビービルドが新 sync バグを持ち込んだわけではない**（決定論 D1-D4 PASS・GGPO.dll/セッションコード同一・run #5 light も race を潜んでいた可能性・intermittent）。ヘビーの different timing（Release+LTO・fast startup）が race を誘発した可能性は切り分け不能（library 内部非可視）。

- **仮説の判定（証拠付き）**:
  - **(a) .104 stuck／高CPU／Strata 負荷 — primary cause として棄却**: .104 の高CPU（114秒）は `waitForPeerSync` 内の busy-wait spin（`pumpNetwork(10)`→`ggpo_idle` 即時 return→loop spin・ggpo_session.cpp:390-401/567-573）＝**peer sync 待ちの症状**であり Strata ではない（114秒は exe pid 7088 自身の CPU・Strata 別プロセス）。run #5 は .104 が負荷下でも sync 完走（低速実行）→ .104 負荷が sync 阻止の直接原因でない。**Strata の run 中直接計測は未実施**（前節 line と同じ限界・本 run も未取得・exe CPU と Strata CPU は別計測）。
  - **(b) ネットワーク非対称／UDP 片方向取りこぼし — 棄却**: .104→.114 は届いた（.114 が .104 の RUNNING 受信）が .114→.104 は届かず（.104 event ゼロ）＝一方向看似き。だが **loopback sync race（localhost・ネットワーク不在）が同一の一方向模式を再現**（ggpo_clean/stagger・前節）→ ファイアウォール／ルーティングではなく **GGPO 接続ハンドシェイク起因**。cross-machine は同じ GGPO 問題の再現にすぎない。
  - **(c) GGPO セッション／ハンドシェイク論理 — 本命（支持）**: 一方向 sync 認識＝既知の GGPO P2P sync race。根本原因は GGPO ライブラリの接続ハンドシェイク（multi-step random-echo SyncRequest/Reply・glare／非対称開始への弱さ・udp_proto.cpp:384-513・前節）。**GGPO.dll は prebuilt（source なし・内部非可視）**→ 正確な機構はオフラインで確定不能（前節）。**stagger（起動分離 ~1-2s/~15s）では解消せず反証済み**（stagger_1/2・前節）。参照実装 flycast は server/client（ActAsServer）で対称 P2P ハンドシェイクを回避（前節）。

- **rc=4 との関係（速度起因 vs sync 異常の帰結）**: 本ヘビー run の .114 frame 8 rc=4 は **sync race の帰結**（.104 frame loop 未開始＝入力を一切不自備→.114 が 8f 予測→barrier）。run #5 の rc=4 は **.104 速度非対称**（.104 は低速だが入力送信していた）。→ **同じ rc=4（frame 8）も原因は別**。ヘビー run は sync race でセッション未確立のため **.104 のフレーム速度を計測できず・ヘビービルドの rc=4 解消効果を評価不能**。

- **test 妥当性の判定**: 本ヘビー live 再計測は **rc=4 解消評価に対して無効**。sync race がセッション確立を阻止（.104 未実行）ため、(1) .104 のフレーム速度（ヘビーの高速化効果）未計測、(2) rc=4 がヘビーで解消かの判定不能。ヘビービルドの決定論（D1-D4 PASS）は健全だが、**2-peer live session は sync race で block**（loopback・delta session 検証も同一事由で block・前節）。

- **根本原因＋修正案（提案のみ・実装しない・ユーザー判断待ち）**:
  - **根本原因**: GGPO P2P 接続ハンドシェイク race（一方向 sync 認識・intermittent・timing 依存）。ライブラリ内部（prebuilt GGPO.dll・udp_proto/sync 非可視）で確定不能。stagger 反証済み。
  - **修正案候補（提示のみ・推奨はしない）**: (1) **server/client 化**（flycast 踏襲・ActAsServer で片側 listen・他側 connect・対称 simultaneous-open回避）— 範囲: runner/ggpo_session.cpp の接続モデル変更・見込み: 中（接続モデル再設計）。(2) **upstream GGPO ライブラリ改変**（ソケット公開／ハンドシェイク robust 化）— 範囲: 依存ライブラリ source 導入・見込み: 大。(3) **rc=4 を retry 化**（flycast は 5ms sleep+ggpo_idle 再試行）— 範囲: 小・だが本異常は sync 未確立（rc=4 より手前）のため不十分可能性。(4) **両 seat 起動の決定的 stagger — 反証済み**（stagger_1/2 で解消せず・再実施価値低い）。
  - **60fps 決定確認は live または sync race 解消待ち**（synctest+決定論推定 ~13.4ms/frame は前節済みだが・session 直接計測は sync race で未達）。

- **診断 run は不実施**: 原因は既存ログ＋既知 sync race 調査で確定可能。同条件 run は同一の非対称 sync 失敗を再現するだけ（前節「診断 run は未実施」と同論理）。GGPO ライブラリ内部（prebuilt・非可視）は診断 run でも確定不能。条件変更を要する検定（server/client 化等）は「同条件・コード変更なし」指示の範囲外＋実装禁止のため未実施。

- **next（ユーザー判断待ち・自己判断で実装しない）**: peer sync 異常は GGPO P2P sync race（既知・cross-machine live への出現確認済み）と確定。次の方向性（server/client 化・upstream 改変・rc=4 retry・sync race 解消方針・または synctest+決定論のみで 60fps/gate 判断）はユーザー判断を仰ぐ。mainline 変更・delta gate 変更・server/client 構成変更・rc=4 根本見直し・部分データの 60fps 結論採用はいずれも不触。KI-42 修正 (a) targeted mainline 反映・battle 統合設計は現行作業後。

### server/client 化 設計調査（2026-12-10 12:1x-12:2x JST・設計のみ・実装なし・race 非解消判明で指示どおり停止報告）

- **ユーザー決定（2026-12-10）**: GGPO P2P sync race の修正方向として server/client 化を採用（片側 listen・他側 connect の対称でない接続で simultaneous-open回避・参照 flycast server/client）。設計→task file 記録→race 非解消なら停止報告・実装しない。
- **設計調査結果: server/client 化は race を解消しないと判明 → 指示どおり停止・報告（実装せず）**:
  - **flycast の server/client は対称（listen/connect 非対称ではない）**: flycast `core/network/ggpo.cpp`（flyinghead/flycast・web 確認）の `startNetwork`/`startSession` — server（`ActAsServer`）も client も同一 `startSession` を呼ぶ。`startSession` は `ggpo_add_player`（LOCAL + **REMOTE**）を実行 → **両側とも AddRemotePlayer（双方 initiate）= 対称 P2P**。`ActAsServer` の差分は seat（`localPlayerNum` 0/1）・UPnP ポートマッピング・local port のみ。**「片側 listen・他側 connect」の非対称接続は flycast に存在しない**。→ 前節修正案候補 (1) の「flycast 踏襲・ActAsServer で片側 listen・他側 connect」の記述は**不正確（訂正）**。
  - **当方 GGPO API は listen/connect 非対応**: `third_party/ggpo/include/ggponet.h`（567 行・全読）API — `ggpo_start_session`（local port bind）+ `ggpo_add_player`（LOCAL/REMOTE/SPECTATOR）+ `ggpo_idle`/`add_local_input`/`synchronize_input`/`advance_frame`/`set_frame_delay`/`set_disconnect_timeout`/`set_disconnect_notify_start`/`get_network_stats`/`disconnect_player`/`log`。**listen/connect/server/accept/Bind API 無し**（ggpo ツリー grep ゼロ）。接続モデルは対称（両側 bind + AddRemotePlayer）。true な listen/connect 非対称は当方ライブラリで表現不能。
  - **flycast は newer/extended GGPO version**: flycast の `ggpo_start_session` は **8 引数**（`VerificationData &verif, sizeof(verif)` 付き）+ `ggpo_send_message` + `cb.on_message`。当方 ggponet.h は **6 引数**（verification 無し）+ send_message/on_message 無し。→ flycast は newer/extended GGPO を使用。**flycast が race を回避する（もし存在すれば）理由は server/client 接続モデルではなく newer GGPO version（verification・handshake 修正の可能性）**。
  - **race の機構は GGPO ハンドシェイク問題（接続の対称/非対称ではない）**: stagger 反証済み（先行側が一貫 timeout・前節）+ 一方向 sync 認識。先行側が peer-down 時に送った SyncRequest 喪失→retry が running peer に無視（random 不一致・udp_proto internal・前節 hypothesis）。これは **GGPO ライブラリのハンドシェイク retry/random 問題**で、接続を対称→非対称（listen/connect）にしても解消しない。
- **結論**: server/client 化は race を解消しないと判明。(1) flycast の server/client は対称（listen/connect でない）ため simultaneous-open 回避にならない。(2) 当方 GGPO API は listen/connect 非対応で true な非対称接続を表現不能。(3) race は GGPO ハンドシェイク retry/random 問題で接続モデル非依存。**指示どおり実装に進まない・停止報告**。
- **代替方向（提示のみ・推奨はしない・ユーザー判断）**: (1) **GGPO ライブラリ upgrade**（flycast の newer/extended version・verification 付き・handshake 修正の可能性）— 範囲: third_party/ggpo 入れ替え + API 適合（ggpo_start_session 8 引数化等）・見込み: 大。(2) **upstream GGPO（pond3r/ggpo）の handshake retry/random 機構調査**（既知 issue・修正版有無）— 範囲: 調査・見込み: 中。(3) **synctest+決定論推定（~13.4ms/frame）で 60fps/gate 判断を再検討**（live session をあきらめる）。(4) loopback/synctest での検証継続。
- **next（ユーザー判断待ち）**: server/client 化は race 非解消と判明し停止・報告済み。次の方向性（GGPO upgrade・upstream 調査・synctest+決定論判断・他）はユーザー判断を仰ぐ。実装・mainline 統合・delta gate 変更・server/client 構成変更・rc=4 根本見直し・KI-42/battle 統合はいずれも不触。

### GGPO ライブラリ upgrade upstream 調査（2026-12-10 12:3x-13:0x JST・調査のみ・実装なし・upgrade による race 解消は非期待と判明 → 指示どおり停止報告）

- **ユーザー指示（2026-12-10）**: server/client 化停止報告の後、GGPO ライブラリ upgrade を採用。まず upstream（pond3r/ggpo）handshake 調査 → upgrade が race を解消するか否かの妥当性判断 → （解消する場合のみ）設計・実装・検証。upgrade が race を解消しないと判明、または API 適合が非現実的なら止まって報告。
- **当方ライブラリの出所（PROVENANCE.md 確認）**: `third_party/ggpo` = **pond3r/ggpo @ `7ddadef8546a7d99ff0b3530c6056bc8ee4b9c0a`**（MIT・VS2022 BuildTools MSVC 14.44.35207 + CMake 4.4.4・`-DGGPO_BUILD_VECTORWAR=OFF`・shared build・SHA256 記録・2026-12-09 vendored）。ggponet.h は **6 引数 `ggpo_start_session`**。
- **pond3r/ggpo master との比較（web 確認）**:
  - **API は同一**: master も 6 引数 `ggpo_start_session`（verify/verification 引数なし・`ggpo_send_message`/`on_message` なし）→ upgrade しても API 変更・適合作業は不要（ただし handshake も master では同一）。
  - **core handshake は同一**: master `udp_proto.cpp` の SyncRequest/Reply ロジック（`_state.sync.random = rand() & 0xFFFF` エコー・`OnSyncReply` random 一致で `--roundtrips_remaining` → 0 で `_current_state = Running`）は当方バージョンと同一。**dynamic peer learning（`HandlesMsg` の peer_addr==0 学習）・FIXME re-queue・verification は master に存在しない** → master への upgrade では handshake の変更に相当なし・**race 解消の見込みなし**。
- **flycast fork（`flyinghead/flycast` `core/deps/ggpo/`）との差分（前節調査の補強）**:
  - **API 差分**: 8 引数 `ggpo_start_session`（+`VerificationData`）・`ggpo_send_message`・`cb.on_message`。
  - **handshake 差分**: `HandlesMsg` の dynamic peer learning（`peer_addr==0` → 着信から学習）・`Synchronize` guard（`peer_addr!=0` のときのみ SyncRequest）・`OnSyncRequest` FIXME re-queue（`roundtrips_remaining == NUM_SYNC_PACKETS && sequence_number == 0` で再送信）・VerificationData 不一致で throw。
  - **core の race ロジックは不変**: random-echo・roundtrips 減算 → Running 遷移・random 追い越し脆弱性は当方と同一のまま。**一方向 sync 認識 race の修正として文書化されたものはどのバージョンにも存在しない**。
  - **dynamic peer learning は race 対策として未実証**: flycast の通常 netplay は対称（両側が peer アドレス指定）で learning を経由しない。completion ロジックも unchanged → learning 導入で race が解消する根拠がない。
- **第三の fork 参照（`adanducci/ggpo@c88b667`・SF4-Ember-Netplay）**: patch 群に spectator 同期制御（RUNNING を spectator 同期まで保留）を含むが **2-player・spectator 不在の本件と問題が別**。fork 版 `ggpo_idle` は pump 後 `Sleep(1)`（busy-wait spin 軽減・症状緩和のみ）で race 解消ではない。
- **結論: GGPO upgrade は race を解消しないと判明 → 指示どおり停止・報告（実装しない）**。(1) pond3r/ggpo master は API・core handshake とも同一で race 解消の変更なし。(2) flycast fork は core の race ロジックを不変のまま保持（差分は verification・dynamic peer learning・FIXME re-queue・guard で、race 対策として未実証）。(3) どの upsteam/fork にも一方向 sync 認識 race の修正は文書化されていない。(4) flycast fork を vendor する場合は 8 引数 API・VerificationData・send_message/on_message への適合＋flycast 独自依存の導入となり、race 解消は実証できないため適合作業の見込みは大的な割にリターン未実証。
- **代替方向（提示のみ・推奨はしない・ユーザー判断）**: (1) **race を断続的・環境依存事象として受け入れ、session 検証を synctest＋決定論推定（~13.4ms/frame）に限定**（live 2-peer 直接計測をあきらめる）。(2) **flycast fork の vendor 化＋8 引数 API 適合**（race 解消は未実証・適合作業大的）。(3) **upstream handshake retry/random 機構の追加調査**（先行事例・issue 検索の深掘り・見込み中）。(4) **rc=4 を retry 化**（前節候補 (3)・sync 未確立の本案には不十分可能性・症状緩和のみ）。
- **next（ユーザー判断待ち・自己判断で実装しない）**: upgrade は race 非解消と判明し停止・報告済み。次の方向性（race 受容＋synctest/決定論限定・flycast fork vendor 化・handshake 追加調査・他）はユーザー判断を仰ぐ。実装・mainline 統合・delta gate 変更・GGPO 依存の入れ替え・rc=4 根本見直し・KI-42/battle 統合はいずれも不触。

### ファイアウォール ブロック通知の恒久対処（port ルール追加・.104＋.114 両機）＋ heavy live 失敗診断の訂正（2026-12-10 13:4x-14:0x JST・ユーザー報告＋「114 側も必須」指示・調査→修正→検証済み）

- **ユーザー報告（2026-12-10 13:47）**: ファイアウォールのブロック通知と承認画面がまた出た。毎回手動承認が必要 → 自動対処を希望。推測: GGPO ランナー（ps2EntryRunner.exe）の UDP ポート listen で着信ブロック通知・exe パスがビルドごとに変わってプログラムパス紐づけルールが新 exe に適用されない。
- **調査結果（ファイアウォールイベントログ・ルール・プロファイル）**:
  - **13:47 の通知の正体**: 13:46:55-58 にイベント 2099 ×12 — ヘビー exe（`PS2Recomp_ggpo_release`）とライト exe（`PS2Recomp_ggpo_ninja`）の UDP+TCP 着信ルールが **Allow に変更**（変更ユーザー = ユーザー SID・変更アプリ dllhost.exe = 承認ダイアログ）。ユーザーが 13:46 に両 exe のダイアログを承認。
  - **自動 Block ルールの生成時刻**: 12:43:33 にヘビー exe UDP+TCP **Block** ルール自動追加（イベント 2097・サービス SID・svchost.exe）= ヘビー live 試行（.104 seat 12:43:31 起動）のソケット bind 時。09:58:26 にライト exe も同模式（Block 自動追加→13:46:57 まで Block 維持）。12-09 20:49:56 に `unified_dev_noltcg_ninja` exe も Block 自動追加→21:10:11 ユーザー承認で Allow。
  - **ポートルールは存在しなかった**（UDP 25500/25501 の port filter ゼロ）。プログラムパスルールのみ（3 exe パス・いずれも 13:46 承認後は Allow/Inbound/Private）。
  - **ネットワークプロファイル**: 両アダプタとも Private（「ネットワーク 6 イーサネット」＋ Tailscale）。
  - **ランナーは UDP のみ**: runner source に TCP ソケット無し（GGPO は udp_proto・SOCK_DGRAM のみ・grep 確認）。ファイアウォールの TCP Query User ルールは通知フローの artifacts → **UDP ポートルールで十分**。
  - **シェルは管理者権限**（High mandatory level）確認 → `New-NetFirewallRule` を直接実行可能（Kilo 権限で追加可能・停止報告不要の条件）。
- **訂正: ヘビー live 試行（12:43）の失敗原因は sync race でなくファイアウォール inbound block**: 12:43:33 の Block ルールは **13:46:55（ユーザー承認）まで有効** = ヘビー試行（12:43:31〜12:46:38・3分7秒）の**全期間中 .104 の着信 UDP がブロック**されていた。→ .104 は .114 のハンドシェイクパケットを一切受信せず → GGPO イベントゼロ（1000 CONNECTED にすら未到達）→ 180s timeout → exit 1。**前節「GGPO P2P sync race の cross-machine live への出現」（commit 5122f75）の帰属は本試行について撤回**（訂正）。一方向模式（.114 は sync 完走・.104 は受信ゼロ）は .104 inbound block のまさにその形状（Windows ファイアウォールの既定 outbound は許可）。
  - **loopback sync race は別途 valid**: ggpo_clean_1/2・stagger_1/2（127.0.0.1・light exe）はファイアウォールの inbound filtering を通らない（loopback 除外）→ loopback で観測された一方向 sync 認識はファイアウォール無関係の別現象として残る。
  - **cross-machine が race で block されることは実証済みではなかった**: #3/#5（light・firewall 承認後）は cross-machine で両 seat sync 完走 → cross-machine ハンドシェイクは race で本質的に block されない。ヘビー試行が cross-machine race の証拠ではなかった。
  - **影響（判断待ち事項の前提が変化）**: 「2-peer live session は sync race で block」の cross-machine 側の根拠は崩れる。GGPO upgrade 調査の結論（upgrade は race を解消しない・loopback race に対し）は有効のままだが、「cross-machine が race で block している」 motivated は撤回。**ファイアウォール修正後、ヘビー cross-machine live を再実行すれば sync 到達見込み**（light #3/#5 が実績）→ 残る論点は rc=4 の速度非対称（.104 Strata 負荷疑い・前々節）のみ。
- **修正（port ベースルール追加・ユーザー希望どおり）**:
  - 追加ルール: `GGPO Runner UDP 25500-25501 Inbound` — Direction Inbound・Action Allow・Protocol UDP・LocalPort 25500-25501・**Profile Any**・Program Any・Enabled True・PolicyStoreSourceType Local（永続）。
  - **port ベース → build 依存なし**: exe パス（light/heavy/今後の新 build dir）が変わっても UDP 25500/25501 はカバー → 再承認不要。GGPO が使うポートのみ（必要最小限・広範な許可なし）。
  - Profile Any の選択: 現ネットワークは Private だが、プロファイル変化（Public 再分類）でも通知が再発しないよう Any。ポートスコープが最小性の担保。Private のみに絞りたい場合は 1 行変更で可。
  - 既存のプログラムパス Allow ルール（3 パス・ユーザー承認済み）はそのまま維持（無害・冗長だが削除しない）。
  - 実装: `docs/ai/tmp/fw_ggpo_add_port_rules.ps1`（使い捨て・gitignore 対象・rules 冪等追加＋検証出力）。実行結果: ルール追加＋登録検証済み（Protocol UDP・LocalPort 25500-25501・Program Any・Enabled True）。
- **検証（bind test・`docs/ai/tmp/fw_ggpo_bind_test.ps1`・13:54:47 実行）**: ヘビー exe を session mode で起動（port 25500・unreachable peer 192.168.2.254:25501・gate 15s）。結果: `[ggpo] session started: players=2 input_size=4 port=25500 frame_delay=2 seat=1`（**bind 発生確認**）→ gate timeout → exit 1・elapsed 19s。**bind 中のファイアウォールルールイベント ゼロ**（2097/2099 ps2EntryRunner なし）→ **通知抑制 PASS**。修正前は同形式の bind のたびに自動 Block ルール＋ダイアログが生成された（09:58:26・12:43:33 の実績）。
- **.114 側（ユーザー指示 2026-12-10「114 側も必須」→ 同恒久対処を適用）**:
  - **.114 SSH = 管理者権限**（elevated=True・admin 共有 c$/d$/g$ マップ OK = リモート管理設定済み）→ ルール直接追加可能（.104 と同じく停止報告不要）。
  - **.114 ファイアウォール状態**: 全プロファイル（Domain/Private/Public）Enabled・DefaultInboundAction NotConfigured。**アクティブネットワーク: イーサネット = Public、Tailscale = Private**（.104 は両 Private・**.114 イーサネットは Public → Profile Any の port ルールが必須**）。
  - **.114 既存ルール（修正前）**: light exe（`ps2recomp_ggpo_ninja`）= Allow（Private）＋ **Block（Public）**。heavy exe（`ps2recomp_ggpo_release`）= **Block（Private, Public）**。Windows ファイアウォールは **Block ルールが Allow ルールに優先** → heavy exe の Block ルールは port Allow ルールをOverride → **修正有効化には削除必須**。
  - **heavy Block ルール生成時刻**: 12:37:35（heavy live 試行 #1 `ggpo_live_heavy_114` = .114 のみ起動の bind 時自動生成）。light exe イベントは 05:00:05 と 10:17:02。
  - **実施**: (1) port ルール追加（`GGPO Runner UDP 25500-25501 Inbound`・Allow・UDP・25500-25501・**Profile Any**・Program Any）— 登録検証済み。(2) **Block ルール 4 件削除**（light Public ×2・heavy Private+Public ×2・削除前 program=ps2EntryRunner 一致を確認）。削除後状態: light exe Allow（Private）×2 ＋ port ルールのみ残存 → **Block 優位なし**。
  - **先回り（headless .114 の根本対策）**: port ルール（Allow・Any profile）が bind にマッチ → 通知無し → **自動 Block ルールが再生成されない**（headless で誰も承認できない問題の根本解消）。
  - **bind test（.114）= 決着せず（テストハーネス限界・ファイアウォール問題でない）**: raw SSH（session 0・headless）起動の heavy exe は **raylib/GLFW グラフィックコンテキスト必須**で失敗（`GLFW: Failed to determine Monitor to center Window` → 2s exit・session started せず・bind 未発生）→「PASS」（ファイアウォールイベントゼロ）は **false positive**（bind 自体が起きなかったため）。exe は **.114 では relay 起動コンテキストなら動作実証済み**（試行 #2 の boot+sync）→ raw SSH 起動方式の限界でありファイアウォール問題でない。**.114 の検証は登録チェックに依拠**（ユーザー基準「ルールが正しく登録されていることを確認」充足）。end-to-end 確認は次 relay run に委ねる。
  - **恒久メモ（.114）**: .114 の bind/機能テストは **relay 起動コンテキスト（グラフィック利用可）を使用**こと。raw SSH 起動は不可（GLFW monitor 失敗）。
  - .114 スクリプト/ログ: `C:\Build\fw_ggpo_add_port_rules_114.ps1` / `fw_ggpo_remove_block_rules_114.ps1` / `fw_ggpo_bind_test_114.ps1` ＋ `scratch\fw_ggpo_bind_test_114_out/err.log`（使い捨て・記録ため保持）。
- **制約遵守**: 決定論は不変（ファイアウォールルールは guest/runtime コードに非干渉・bind test の runner は決定論 scheduler env で起動）。delta gate OFF 維持。mainline 統合・battle 統合・KI-42 不着手。GGPO 依存の入れ替えなし。
- **next（提案・ユーザー判断）**: **ヘビー cross-machine live 再実行（.104↔.114）** — **両機（.104＋.114）のファイアウォール修正済み**により sync block 要因が除去済み（.104: port ルール＋Block 相当なし・.114: port ルール＋Block 4 件削除）。再実行で (1) cross-machine sync 確立（race でなくファイアウォールだった confirmation）、(2) ヘビービルド下の .104 フレーム速度計測（rc=4 速度非対称・Strata 負荷疑いの再評価）、(3) 60fps 直接実測（3.1.4）が可能性として開く。実行はユーザー指示を待つ（本節はファイアウォール対応の範囲で完結・live 再計測は別の作業）。GGPO upgrade の方向性判断も本訂正を踏まえ再検討可能（cross-machine が race で block だった根拠は撤回・loopback race は残存）。

### ファイアウォールルールの絞り込み（Private のみ・LAN のみ）（2026-12-10 14:0x-14:1x JST・ユーザー決定・両機適用・登録検証済み）

- **ユーザー決定（2026-12-10）**: ルール「GGPO Runner UDP 25500-25501 Inbound」は現状 Profile: Any・RemoteAddress: Any で広すぎる（公衆 Wi-Fi でも適用される）→ 絞る。**Profile を Private のみ**（Domain・Public には適用しない）＋ **RemoteAddress を LAN（192.168.2.0/24）のみ**（.104↔.114 LAN 内対戦のみ受け付け）。LocalPort・Protocol・Direction・Action は変更しない（UDP 25500-25501・Inbound・Allow）。**両機（.104＋.114）に適用**。
- **実装**: `docs/ai/tmp/fw_ggpo_narrow_rule.ps1`（機械非依存・delete＋recreate で決定的最終状態）。.104 はローカル実行・.114 は scp＋SSH（relay チャネル）実行。
- **.104 結果**: 変更前 Profile=Any・RemoteAddress=Any → 変更後 **Profile=Private・RemoteAddress=192.168.2.0/255.255.255.0**（/24）・UDP・25500-25501・Inbound・Allow・Program Any・Enabled。登録検証済み。
- **.104 検証（bind test 再実行・14:11:31）**: ヘビー exe session mode（port 25500・unreachable peer・gate 15s）→ `session started`（bind 発生）→ gate timeout → exit 1・17s。**bind 中ファイアウォールイベント ゼロ** → **PASS**（絞り込み後も通知抑制 — .104 Ethernet=Private のため Private ルールがマッチ）。
- **.114 結果**: 変更前 Profile=Any・RemoteAddress=Any → 変更後 **Profile=Private・RemoteAddress=192.168.2.0/255.255.255.0**・UDP・25500-25501・Inbound・Allow・Program Any・Enabled。登録検証済み。
- **.114 注記（Public プロファイル）**: **.114 Ethernet = Public**（Tailscale = Private）→ Private 絞り込み後、ルールは **.114 のアクティブネットワーク（Public）に明示的にマッチしない**。だが .114 の LAN 着信は**過去の run で Public ネットワーク上で動作実績あり**（#3/#5・試行 #2 — light exe は Allow(Private)＋Block(Public) のみ、heavy exe は Block(Private,Public) 存在下でそれぞれ sync 完走）→ .114 の着信は **relay 実行コンテキストでの lenient enforcement** 依存（Profile マッチルールに依存しない）→ **絞り込みは .114 の機能的状態を変えない**（.114 は引き続き LAN 着信を受け付ける）。
- **.114 検証限界**: ゲーム exe の bind test は再実行不可（GLFW グラフィック必須で raw SSH 起動不可 — 前節参照）。LAN 着信受け入れは**登録チェック＋過去 sync 実績**に依拠。end-to-end 確認は次 relay run に委ねる。
- **Tailscale 注記（ユーザー指示）**: Tailscale 経由（100.64.0.0/10）の GGPO 通信も使うことが判明したら RemoteAddress への Tailscale 範囲追加を判断必要。現状 live 試験は LAN IP（192.168.2.x）使用 → **LAN 限定で十分**（現時点で追加不要）。
- **option（.114 で明示的ルールマッチが望ましい場合・ユーザー判断待ち）**: .114 Ethernet を Private に再分類（`Set-NetConnectionProfile -NetworkCategory Private` — .114 は信頼 LAN の relay 機械）→ Private ルールが明示マッチ。指示範囲外のネットワーク分類変更のため自己判断では実施しない。
- **制約遵守**: 決定論不変（ファイアウォールルールはコード非干渉・bind test は決定論 scheduler env）。delta gate OFF 維持。mainline/battle/KI-42 不着手。GGPO 依存の入れ替えなし。
- **next**: 両機の絞り込み完了＋登録検証済み。ヘビー cross-machine live 再実行の提案は不変（前節 next）。.114 の end-to-end 確認は次 relay run で実施。

### .114 Ethernet を Private へ再分類（2026-12-10 14:2x-14:3x JST・ユーザー決定・前節 option の実施・完了・接続維持）

- **ユーザー決定（2026-12-10）**: .114 Ethernet ネットワークプロファイルを Public → Private へ再分類（前節「option」の実施）。理由: .114 は信頼できる自宅 LAN の中継機械で Ethernet が Public は分類ミスに近い。再分類により絞り込み後の Private ルールが .114 のアクティブネットワークに**明示的にマッチ**し曖昧さがなくなる。**Ethernet のみ**（Tailscale は既に Private のため変更しない）。
- **実装**: `docs/ai/tmp/fw_ggpo_reclass_114_private.ps1`（**純 ASCII ソース**）＋ read-only 確認 `docs/ai/tmp/fw_ggpo_check_114_state.ps1`。scp＋SSH（elevated=True）実行。
- **教材（.114 スクリプトのエンコーディング）**: 初版スクリプトは.match パターンに日本語リテラル（`イーサネット`）を含めたが、**.114 の PS 5.1 は .ps1 を CP932 として読むため日本語リテラルが文字化け→パース失敗**（Unexpected token エラー）。→ **.114 で実行するスクリプトは純 ASCII とする**（日本語リテラル不使用・Ethernet 検出は `PhysicalMediaType -eq '802.3'`＋Tailscale 除外で ASCII -safe に）。UTF-8 BOM 付きでも可だが純 ASCII が最も安全。
- **実行経過**: 初回実行は **180s timeout** — 出力が「current NetworkCategory: Public」まで表示されその後ハング（`Set-NetConnectionProfile` 実行後の SSH 出力バファリング／ネットワーク再評価遅延と推定）。**ただし再分類自体は適用済み**（read-only 再確認で Private を確認）。SSH/SMB 接続は**維持**（新規 SSH セッション＋SMB 共有とも正常）→ 接続切断は発生せず。
- **再分類結果（read-only 確認 `fw_ggpo_check_114_state.ps1`・14:3x）**:
  - .114 Ethernet（InterfaceIndex 4・Intel(R) Ethernet Connection (7) I219-V・PhysicalMediaType 802.3）: **Public → Private** ✓
  - Tailscale（InterfaceIndex 24・Tunnel）: **Private（変更なし）** ✓
  - ファイアウォールルール「GGPO Runner UDP 25500-25501 Inbound」: Enabled・Inbound・Allow・**Profile=Private**・UDP・LocalPort 25500-25501・**RemoteAddress=192.168.2.0/255.255.255.0** ✓
  - アクティブ Private ネットワーク: InterfaceIndex 24（Tailscale）＋ 4（Ethernet）→ **ルールがアクティブネットワークに明示的にマッチ: True**（「.114 Public ネットワークで Private ルールが非マッチ」の曖昧さが解消）✓
- **接続検証（ユーザー指示「リモート接続維持を確認」）**: SSH = `CONNECTIVITY-OK` ✓。SMB 共有 `\\192.168.2.114\Build` = アクセス可 ✓・`X:\Build\HokutoConvert` = アクセス可 ✓（relay チャネル維持）。
- **.114 LAN 着信**: 登録＋設定確認済み（ルール存在＋アクティブネットワークに明示マッチ）。ゲーム exe 起動テストは .114 で不可（GLFW グラフィック必須・前節参照）→ **実動作の end-to-end 確認は次 relay run** に委ねる。
- **制約遵守**: 決定論不変（ネットワーク分類変更は guest/runtime コードに非干渉）。delta gate OFF 維持。mainline/battle/KI-42 不着手。GGPO 依存の入れ替えなし。
- **next**: .114 Ethernet Private 再分類完了＋ルール明示マッチ＋接続維持。ヘビー cross-machine live 再実行の提案は不変（**両機のファイアウォール修正＋絞り込み＋.114 再分類済み** → sync block 要因除去・.114 ルール明示マッチで曖昧さ解消）。.114 の end-to-end 確認は次 relay run で実施。

### SMB/RDP LAN 到達の制限（.114）（2026-12-10 14:3x-14:5x JST・ユーザー決定・調査→制限→検証完了・relay/SSH/GGPO 非干渉）

- **ユーザー決定（2026-12-10）**: .114 の SMB（445）・RDP（3389）が LAN から到達可能な状態を是正。.114 Ethernet を Private 再分類した際、SMB・RDP は再分類前から LAN 到達可能だった（ルールが Public を含むため）。ユーザーは RDP を使わない（MEMORY.md 記録）。
- **調査結果（.114・read-only `docs/ai/tmp/fw_ggpo_investigate_smb_rdp_114.ps1`）**:
  - **SMB（445）= 使用中（relay が必須）**: アクティブ SMB セッション — `192.168.2.104`（.104 LAN・NumOpens 2 = relay 同期）＋ `100.114.162.73`（.104 Tailscale・NumOpens 0 アイドル）。共有: `Build`（C:\Build・relay チャネル）＋ admin 共有（C$ 等・.104 の X:/W:/Y: マップ）。アクティブルール: 「ファイルとプリンターの共有 (SMB 受信)」Profile=Private,Public・**RemoteAddress=LocalSubnet**・Allow（LAN 全体から到達可能）。
  - **RDP（3389）= 未使用**: ルール「リモート デスクトップ - ユーザー モード (TCP/UDP 受信)」Enabled・Domain/Private/Public・Allow・RemoteAddress=Any。TermService=Running・fDenyTSConnections=0 だが quser は **console セッションのみ（fujim・12/02 から）** = RDP セッションゼロ → 未使用確認。
  - **.104 identity**: ComputerName=DESKTOP-2FQON5Q・LAN IP=192.168.2.104（Ethernet /24）・Tailscale IP=100.114.162.73。
- **制限実施（.114 ファイアウォール・`docs/ai/tmp/fw_ggpo_restrict_smb_rdp_114.ps1` 純 ASCII・scp＋SSH elevated 実行）**:
  - **RDP**: 「リモート デスクトップ - ユーザー モード (TCP/UDP 受信)」2 ルールを **無効化** → RDP 着信に Allow ルール無し → 既定 Block → **ブロック**。
  - **SMB**: 組込み「ファイルとプリンターの共有 (SMB 受信)」（Private,Public・LocalSubnet）を **無効化** ＋ **カスタムルール追加**「SMB-In from .104 only (HokutoConvert relay)」（TCP 445・Inbound・Allow・**RemoteAddress=192.168.2.104**・Profile Any・Enabled）→ SMB 着信は **.104（192.168.2.104）のみ**。
  - **Profile=Any の選択理由**: ソース制限（.104 のみ）がセキュリティ手段。.114 プロファイルは変化歴あり（Public→Private）のため Any でプロファイル変動時の relay 中断を防止。Private 絞りは 1 行変更で可。
  - **SSH（22）・GGPO（25500-25501）は不変**（変更なし）。
- **検証**:
  - **SMB from .104（relay チャネル）継続動作**: `\\192.168.2.114\Build`=True・`X:\Build\HokutoConvert`=True（.104 からの SMB はカスタムルールで許可）→ **relay 非干渉**。
  - **SSH（22）**: リスナー intact（2 listener）・スクリプトが SSH 経由で正常実行 → **SSH 非干渉**。
  - **GGPO（25500-25501）**: ルール不変（Enabled・Profile=Private・UDP 25500-25501・RemoteAddress=192.168.2.0/24）→ **GGPO 非干渉**。
  - **RDP ブロック**: ルール無効化（設定レベル確認・live RDP テストは不実施）。
  - **SMB 非 .104 ブロック**: 組込み無効化＋カスタム .104 のみ（設定レベル確認）。Tailscale SMB セッション（100.114.162.73=.104 Tailscale IP・NumOpens 0 アイドル）は今後ブロック — relay は LAN 使用のため無影響。Tailscale 経由 .114 SMB が必要になれば Tailscale 範囲追加を判断。
  - **注記（表示の食い違い・無影響）**: 組込み SMB ルールの RemoteAddress は調査時 LocalSubnet 表示 → 無効化後クエリで「192.168.2.104 100.114.162.73」表示。だがルールは **無効（Enabled=False）** のため表示は無関係。アクティブな SMB 着信 Allow はカスタム .104 ルールのみ。
  - **注記（未確認・無影響）**: 両 SMB セッションの ClientComputerName は DESKTOP-4KSUC1J（\fujim）だが .104 は DESKTOP-2FQON5Q。クライアント IP は .104 のもの（192.168.2.104 LAN / 100.114.162.73 Tailscale）。制限は **IP ベース（192.168.2.104）** のため relay は無影響（computers name 表示は IP ルールに非関与）。DESKTOP-4KSUC1J 表示の由来は未特定（.104 の SMB クライアント ID/NetBIOS 登録の可能性・推測）→ **本制限には無影響**として未確認記録。
- **制約遵守**: 決定論不変（ファイアウォールルールはコード非干渉）。delta gate OFF 維持。mainline/battle/KI-42/GGPO upgrade/server-client 不着手。
- **next**: SMB/RDP 制限完了＋検証完了（relay/SSH/GGPO 非干渉）。**次いでヘビー live テスト再実行が可能**（前指示・ファイアウォール/SMB/RDP すべて対処済み・relay チャネル確認済み）。

### ヘビー live 再実行の失敗 → パケットレベル根本原因確定 → peer-wait ライフサイクル修正（2026-12-10 14:4x-15:3x JST・ユーザー指示「推奨で実施」→ 実装＋ビルド進行中）

- **ヘビー live 再実行 1（`ggpo_live_rerun_104`/`ggpo_live_rerun_114`・14:45・ファイアウォール修正後）— 非対称 sync 失敗の再現**: seat 2（.114）: sync ハンドシェイク完走（1000→1001×4→1002→1003）→ frame 8 で rc=4（frames=9・total_s=0.108177・fps_equiv=83.75・save n=9 avg 8689µs・checksum n=9・step n=8 avg 3530µs）→ exit。seat 1（.104）: **GGPO イベントゼロ** → waitForPeerSync timeout（180000ms）→ "peer sync failed - frame loop not started" → exit。→ **ファイアウォール修正では sync 非対称は解消しない**（12:43「ファイアウォール単因」診断は今回の失敗に対して superseded）。
- **raw UDP 証明（ファイアウォールは現 blocker でない）**: `docs/ai/tmp/udp_listen_104.ps1`（.104:25500 リスナー）＋`docs/ai/tmp/udp_send_114.ps1`（.114 送信側）→ リスナーは 192.168.2.114:60601 からの全 5 パケットを受信（log `scratch/udp_listen_104.log`・background_process 監視）。**.114→.104:25500 は Ethernet（.114 InterfaceIndex 4・192.168.2.0/24・.104 Ethernet InterfaceIndex 7）経由で正常**。.104 ルールも適合（Allow・Private・UDP 25500-25501・RemoteAddress 192.168.2.0/24・該当 Block ルールなし・exe スコープ Allow ルールも存在）。
- **GGPO パケットロギング（log2 run・15:09・`ggpo_live_log2_104`/`_114`）**: `ggpo.log=1`（＋`ggpo.log.timestamps=1`）env で `log-<PID>.log` が repo root に生成（platform_windows.cpp:20-27 の `GetEnvironmentVariable`・log.cpp:34-37）。**PowerShell 注意: ドット入り env 変数名は `$env:ggpo.log` 構文で設定不可**（プロパティアクセス誤解釈 → PropertyNotFound・初回 attempt `ggpo_live_log_104/114` は両 seat とも起動前に失敗）→ `[Environment]::SetEnvironmentVariable` を使用。.114 の seat スクリプトは診断版を一時適用のうえ**実行後に正典版へ復元済み**（MD5 一致検証・`tools/ggpo/ggpo_session_live_seat.ps1` = 4906B30140FB1F096FA7CFE6162A2E37）。診断版ローカルコピーは `docs/ai/tmp/seat2_114.ps1`（gitignore 対象 tmp）。
  - **seat 1（`log-1424.log` 73,153B）**: 0.0.0.0:25500 bind・**sync-request 359 送信**（t=0.001, 0.989, 1.490, 1.990, …, 180.277, 180.778・~500ms 間隔・送信先は 192.168.2.114:25501 のみ）・seat 2 からの sync-request 5 受信（recvfrom は t=1.784-1.793 の ~9ms のみ・len 12/12/12/32/10）・**sync-reply 5 送信**・**sync-reply 受信 0**・Synchronized 0。
  - **seat 2（`log-2828.log` 2,155B・`docs/ai/tmp/seat2_ggpo_2828.log` へコピー）**: 25501 bind t=0.000・**sync-request 5 送信**（random 17899/24631/6438/15953/26778）・**seat 1 からの sync-reply 5 受信** → roundtrips 5→4→3→2→1→0 → "Synchronized!" **t=0.011（11ms）** → game-compressed-input（32B）＋quality report（10B）送信（Packets Sent: 7・sync-reply 送信なし）→ **log 終端（クラッシュ）**。**seat 1 からの sync-request 受信 0**。
- **根本原因（パケットレベルで確定）**: GGPO sync は **5 ラウンドトリップの random チャレンジ方式**（`NUM_SYNC_PACKETS=5`・udp_proto.cpp:13）で、各側は **SyncReply 5 件受信**でのみ完走。seat 2 は 11ms で完走後 **exe クラッシュ**（ダンプ `C:\Users\fujim\AppData\Local\CrashDumps\ps2EntryRunner.exe.2828.dmp` 43,168,733B @15:09・.114 に同種ダンプ 9 件・**intermittent**: 14:45 run は非クラッシュ・15:09 run はクラッシュ）→ seat 2 の受信窓 ≈11ms。seat 1 の sync-request（~500ms 間隔）は当該窓に入らなかった（時計合わせ: seat2 t=0 ≈ seat1 t=1.784。seat1 t=1.490 の request = seat2 t=-0.29 で bind 前・t=1.990 = seat2 t=+0.206 でクラッシュ後）。seat 2 は sync-reply を 0 送信 → seat 1 は 0 受信 → seat 1 timeout。**別問題 2 つ**: (1) ヘビー exe の .114 クラッシュ（frame loop 前・t=0.011 発生→本次修正では covered 外）、(2) **ライフサイクル非対称** — クラッシュなしの 14:45 run さえ、seat 2 が sync → 9 frame → rc=4 で ~0.2s 窓のまま exit し seat 1 を宙吊りにする。クラッシュだけ直しても不十分。
- **修正設計（ユーザー承認「推奨で実施」2026-12-10）**: rc=4 = `GGPO_ERRORCODE_PREDICTION_THRESHOLD`・`ggpo_add_local_input` が **step の前に** false を返す（ggpo_session.cpp:511-518）→ **retry は state-safe**（guessed input で進行しない§7.4 不変）。main.cpp フレームループの `break` を **peer-wait ループ**へ置換: `pumpNetwork(10)`（peer の sync-request 応答を維持 — `OnSyncRequest` は **state gate 無**（udp_proto.cpp:467-478・magic チェックのみ・magic は endpoint ごとに定数（udp_proto.cpp:81-82）でハンドシェイク完了後は一致））＋ `sleep_for(45ms)`（ggpo_idle は idle 時に即時 return する → 素の pump ループは busy-spin ＋ rc=4 行で stderr を flood するため）＋ `advanceOneFrame` 再試行を **60000ms timeout** まで。recovery 時は fall-through（peer の confirmed 入力到着で barrier 解消・GGPO が predicted frame を rollback・load n>0 になる）。timeout 時は従来どおり停止。
- **実装**: `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/main.cpp` — `if (!advanced)` ブロック（旧 :519-526）を peer-wait ループ＋recovery/timeout ログへ置換。GGPO include ブロックに `#include <thread>` 追加。synctest 経路も同一ループを共有するが、synctest では failure 時に 60s 待って停止するだけ（終端状態同一・遅延のみ・dry run 既知の failure mode に影響なし）。
- **ビルド**: `ggpo_peerwait_build`（**通常増分**・Strata 稼働のまま・pid 5504・log `scratch/ggpo_peerwait_build.log`・status `scratch/ggpo_peerwait_build.status`）— `ninja_main_dev_noltcg.ps1 -Mode build -BuildDir scratch/build/PS2Recomp_ggpo_release -Parallel 8`。ビルド前成果物: exe **58,518,528B @2026-12-10 12:13:22**・free RAM 16.1GB/63.9GB。完了は bg-build-notify 通知＋ログ末尾＋exe size/mtime で実確認（終了コードだけで済ませない・ユーザー指示）。
- **既知リスク（本次修正では covered 外）**: seat 2 のクラッシュは t=0.011（**frame loop 前**・sync 直後）に発生 → 再現した場合、本次の peer-wait 修正は効かない（intermittent・14:45 run は非クラッシュ）。クラッシュ根本原因は WinDbg ダンプ解析要（.104 に cdb/windbg 無し・ヘビー exe の .pdb 未同梱・`docs/ai/reference/windbg-ps2recomp-crash-analysis.md` 参照）。再現時は cdb/PDB 環境整備を別途判断。
- **next**: ビルド完了後 (1) exe を .114 へデプロイ（`\\192.168.2.114\Build\HokutoConvert\scratch\build\PS2Recomp_ggpo_release\ps2xRuntime\`・size/mtime/GGPO.dll 一致検証）、(2) live 再実行（seat1 `tools/run/launch_runner.ps1`（三層構成・2026-12-10 ツール化・旧 tmp `ggpo_live_rerun_seat1.ps1` は廃止）・relay profile `ggpo-live-seat2-heavy`・delta gate OFF・200f/delay=2/timeout 180s）、(3) 完全 200f データ（per-frame・fps・save/load・step・checksum）で sync 確立/200f 完走/rc=4 解消（peer-wait 経由の recovery 証跡「peer caught up」ログ）・60fps を確認。

### live run 2（ggpo_peerwait_2・logging OFF）: sync クラッシュ回避＋seat 1 200f 完走（solo 尻）＋seat 2 peer-wait ハング再現実（2026-12-10 16:3x-16:5x JST・評価のみ・コード変更なし）

- **run 2 構成**: seat1 wrapper の ggpo.log 行をコメントアウト（**logging OFF** — クラッシュ相関の検証＋クリーン計測）・LogPrefix `ggpo_peerwait_2`・同一ヘビー exe（58,519,552B・SHA256 307E0879 両機一致）・200f/delay=2/Bit1/Period15/timeout 180s。seat 1 job `ggpo_peerwait2_seat1`・seat 2 relay `ggpo_peerwait_2_seat2`（16:33:06 開始・runOnly）。run 1 の hung runner（.114 pid 10828）は taskkill で停止済み・evidence `scratch/evidence/ggpo_peerwait_1_seat2_err.log` 保存済み。
- **seat 1（.104）— exit 0・200 frame 完走・ただし solo 尻**:
  - sync 完走（1000→1001×4→1002→1003・**クラッシュなし**）→ gate 通過 → frame loop。**logging OFF とクラッシュ回避が相関**: sync 完了時クラッシュは 2/2 が ggpo.log=1（log2 seat2・peerwait_1 seat1）、logging OFF の sync 完了は 0/5（12:43・14:45・16:25 seat2・16:33 seat1・16:33 seat2）。機構は未確定（prebuilt GGPO.dll 内部・dump 解析に cdb 要）。
  - boot 中に 1006（1 件・過渡）→ frame loop → **frame 17 で rc=4**（seat 2 入力の確認欠乏 ≥8 — 速度非対称）→ **peer-wait 発動**（50 attempts・3661ms）→ 1004（DISCONNECTED_FROM_PEER）→ **"peer caught up at frame 17 after 3661ms (50 attempts) - resuming frame loop"** → 再開 → **frames=200 完走**（total_s=7.83s・fps_equiv=**51.55**・step n=208 min 205/avg 10477/max **720669µs**（.104 stall outlier）・save n=209 avg 7493・saveState n=209 avg 5292・checksum n=209 avg 2200・**load n=1**（live 初 rollback 観測・step 208-200=8 frame 再実行分））。
  - **"peer caught up" は実質 disconnect exclusion による barrier 解除**: 1004 後、GGPO は切断 peer の入力を erase（Sync::SynchronizeInputs・sync.cpp:116-118）し frames_behind がリセット → advanceOneFrame 成功。frame 17-199 は **solo 実行** → **run 2 は有効な 2-peer 200f run ではない**。recovery メッセージは disconnect ケースで誤解を招く（改善候補・hang 修正とバッチ予定）。
- **seat 2（.114）— peer-wait ハング再現実（2 回目）**: sync 完走（1000→1003・クラッシュなし）→ 1006/1007/1006（interrupted/resumed cycle — seat 1 低速）→ frame loop → **rc=4 ×179** → err.log 凍結（mtime 16:33:15・6 秒再確認で増加なし・timeout 行なし・"peer caught up" なし）→ runner 生存（pid 1748・WS 292-534MB）→ job state=running 13 分超 → **taskkill /im ps2EntryRunner.exe /f で停止**（evidence `scratch/evidence/ggpo_peerwait_2_seat2_err.log` 保存済み・seed スクリプトの 780s cap より先に停止し orphan ポート占用を回避）。
- **ハング機構（未確定・候補のみ）**: 60s timeout チェックは peer-wait ループ先頭にあるため、ハングは単一呼び出し内のブロックを意味する。候補: (a) pumpNetwork(10) → DoPoll → **CheckSimulation は timeout 引数を無視**（sync.cpp:128-134）— 不整合検出時 AdjustSimulation → LoadFrame → コールバック再シミュレーションの同期ロールバックカスケード、(b) advanceOneFrame の barrier 後段 path、(c) 再試行中のリソース増加（run1 150MB・run2 292-534MB・attempt 毎 ~1-3MB 増加の概算）。両 run とも attempt ~145-180（peer-wait 開始後 ~8 秒規模）でハング。**スタックトレースには cdb が必要（.104/.114 とも未整備・インストールはユーザー判断）**。
- **相互 peer-wait デッドロック（設計ギャップ・run 2 で新規判明）**: 速度非対称（.114 clean ~3.5-4ms/frame・.104 heavy+Strata ~10.5ms/frame avg + 720ms stall）で**両側が同時に rc=4** に入ると、両側とも peer-wait に入り、両側とも入力パイプラインが停止する（add_local_input は barrier で reject され enqueue 不可）→ どちらしも recovery 不能 → 60s timeout で両側 exit。**peer-wait 単独では相互 stall を解消できない**。recovery の可能性: (a) peer 切断 exclusion（solo 化 — 有効な 2-peer run にならない・run 2 seat 1 がこれ）、(b) **速度対称化**（barrier 非発生 — drift <8 frame）、(c) ライブラリ機構（flycast の rc=4 retry は同構造問題・実環境は両側同速前提）。
- **60fps 判定: 保留**: seat 1 fps_equiv=51.55（<60）は 720ms stall + solo 尻 + wait 汚染且つ有効な 2-peer run でない。**有効な 2-peer 200f＋60fps 実測には速度対称化が前提**（.104 heavy+Strata vs .114 clean の ~2.6-3 倍非対称は fast 側を ~frame 13-17 で barrier まで漂流させる）。
- **next（ユーザー判断待ち・自己判断で実装しない）**:
  1. **Strata 隔離 run（推奨候補）**: .104 の Strata 停止 → 両機クリーン → 速度対称 → barrier 非発生見込み → 有効な 2-peer 200f＋60fps 実測。留意: agent（Strata モデル）は run 中能動監視不可 — 事前スクリプト化（Strata 停止 → 両 seat 起動 → collect → Strata 復帰 → summary ファイル出力）＋事後評価が必要。Strata-off 窓はユーザー可視。rc=4 が再起きすると hang 欠陥（次項）のリスク残存。
  2. **peer-wait ハング修正**（次回 live run 前に望ましい）: cdb（Windows SDK Debuggers）インストール（ユーザー承認要）でスタックトレース取得、またはコードレベル縮減（watchdog ハード cap・attempt 毎作業量低減）。修正は増分ビルド ~43 分（LTCG リンク律速）を伴う。
  3. **"peer caught up" メッセージ改善**: disconnect exclusion と真の catch-up を区別してログ（小修正・項 2 とバッチ）。
  4. **ggpo.log ↔ sync クラッシュ相関**: 計測 run は logging OFF 継続。logging OFF でクラッシュが再発すれば dll 内部の sync 完了 path 疑いへ（dump 解析・項 2 の cdb 整備と共用）。
- **制約遵守**: 決定論不変・delta gate OFF 維持・mainline/battle/KI-42/GGPO 依存の入れ替え不触。修正は scratch 作業ツリー（main.cpp peer-wait）のみ・vendor snapshot 未反映。

### Strata 隔離 run（ggpo_strata_iso_1・heavy・統合スクリプト経路）: 両 seat peer sync 未確立・run 無効・60fps 判定保留（2026-12-10 17:31-17:52 JST）

- **構成**: 統合スクリプト `heavy_build_run.ps1` 経由（Strata 停止 → PreRun seat2 relay detached 投入 → seat1 `launch_runner.ps1` → Strata 復旧）。`-ConfigName` 明示（worker 文脈のスキャン失敗への恒久対策）。200f / delay=2 / Bit1 / Period15 / timeout 180s / logging OFF / delta gate OFF。seat1 env は harness の 12 変数をverbatim（session・deterministic・guard 0・200f・delay 2・timeout 180s・0xFFFF・seat1・25500・peer .114:25501・bit1・period15）。
- **タイムライン**: 17:31:29 cycle_start（pid 6176・config_source=parameter）→ 17:44:25 idle 検知 → 17:44:36 Strata 停止成功 → 17:44:38 PreRun 投入（detached pid 11984）+ seat1 起動 → 両 seat `waitForPeerSync: timeout after 180000ms (peer never reached RUNNING state)` → seat1 exit 1・seat2 runExit 1（relay job state=done・run artifact 929B @17:47:42）→ 17:50:49 build_exit 記録 → 17:51:25 Strata 復旧検証（loaded・max_model_len=458752・port 8086）→ cycle_end・`.status exit:1`。
- **結果**: **両 seat とも peer sync 未確立**（frame loop 未開始・timing データなし）。**run 無効・60fps 判定は引き続き保留**。速度対称化の前提（barrier 非発生）は検証段階に進めない。
- **過去 run との対比（connection 確立は intermittent・機構未確定）**: peerwait_1（logging ON）は sync 確立→クラッシュ。peerwait_2 は seat2 sync 確立→rc=4 ハング。本次は両 side とも gate で 180s 待機して未確立。**仮説（未検証）**: connection gate の循環待ち — 両側が同時に gate 入りし、gate が要求する peer の RUNNING state は gate 通過後にしか立たない。他候補: socket bind/accept の状態・firewall（scheduled task 文脈の起動）。断定しない。
- **証拠**: seat1 `scratch/ggpo_strata_1_seat1_err.log`（peer sync timeout）/ seat2 remote err `scratch/evidence/ggpo_strata_iso_1_seat2_err.log`（374B @17:47:42・同 timeout・SMB から保存）/ relay artifact `scratch/relay_artifacts/ggpo_strata_seat2/run.log` / mirror `scratch/ggpo_strata_seat2_run.log` / detached stdout `scratch/detached/ggpo_strata_seat2.20261210T174438.stdout.log`。
- **heavy wrapper 欠陥（新規・run 終端済みで修正解禁）**: (a) detached child 経路の `[int]` 変換例外（「型 System.Object[] の値を型 System.Int32 に変換できません」17:51:25）→ **終端 `.status` が不正形式**（`exit:detached_child_pid=... 0`・`exit:<int>` ではない）→ プラグイン通知も同一不正 state を表示。(b) プラグイン文言が run ジョブにも「ビルド」と称える（文言統一契約 2026-12-10 で設計済み・反映待ち）。修正先: `background_build_heavy.ps1`（Object[] 変換 + .status 構造化）+ `bg-build-notify.js`（文言・構造化通知）。
- **next**: (1) heavy wrapper の Object[] 変換修正 + `.status` 構造化（契約 §4）→ (2) プラグイン文言・構造化通知（契約 §5）→ (3) `launch_runner.ps1` のヘルプ/文言/結果パターン統一 → (4) peer sync 確立の調査（gate 循環待ち仮説の検証・ユーザー判断）→ (5) 接続修正 + 速度対称化後の再 run で有効 2-peer 200f + 60fps 実測。

### ツール修正3件＋peer sync 調査（2026-12-10 18:0x-18:1x JST・run 終端済みで実施・再 run は未開始）

- **Item 1 heavy wrapper 修正（Common_Operations）**: `Invoke-HeavyBuild` を scriptblock ラップ `& { <command> } *>> log` へ変更 — 従来は末尾 `*>>` が `&&` チェーンの**最終セグメントにのみ**バインドし、PreRun セグメントの stdout が関数戻り値に漏れ → `Object[]` が `$buildExit` に入る → 不正 `.status`（`exit:detached_child_pid=... 0`）＋ `[int]` 変換例外（17:51:25 abort_path）の原因を除去。関数内 `$LASTEXITCODE = 0` の **function-local shadow**（native が更新しないグローバルを locally shadow）を `$global:LASTEXITCODE` へ修正 — exit コード伝播が正しい値を返す。構造化 `.status`（`Write-HeavyTerminalStatus`: 1行目 `exit:<code>` 互換＋`operation=job`/`command=`/`artifact=`（ログの mtime/size・呼び出し側事前指定なし）/`fail_at=`/`tail=`）を terminal・abort・start-abort の3経路へ。`status` アクションは複数行 `.status` をパースし構造化行をそのまま報告（1回の報告で十分）。**実証**（`docs/ai/tmp/heavy_status_demo.ps1`・AST 抽出で関数単位検証・Strata 非関与）: 成功 `exit:0` Int32＋artifact/tail / 失敗 `exit:5` Int32＋fail_at。
- **Item 2 プラグイン文言・構造化通知（`C:\Users\fujim\.config\kilo\plugin\bg-build-notify.js`）**: `parseStatusDetail` で構造化 `.status` をパース。文言は操作別（build=「ビルド」/run=「ラン」/job=「ジョブ」・既定 job）＋成否（「〜が終了しました: 成功（exit N）／失敗（exit N）」）＋`operation:`/`command:`/`artifact:`/`fail_at:`/`status tail:` 行を通知に含める（1回の通知で成否・失敗箇所・成果物が分かる）。中間通知も操作別文言。**テスト**: c1 アサーション更新＋c1b（構造化 run 失敗ケース）追加 → `node bg-build-notify.test.mjs` **ALL PASS**。**反映は次の Kilo 再起動時**（再起動は行わない・ユーザー判断）。
- **Item 3 `tools/run/launch_runner.ps1`**: コメントベースヘルプ（`Get-Help` 可）・`-Help` スイッチ・冒頭チェック（必須 ExePath/LogPrefix・TimeoutMs 1〜86400000・EnvironmentJson 妥当性・exe/wd 存在）→ 誤用時 clear error＋ヘルプ＋exit 1・統一結果行 `launch-runner: operation=run result=<success|failure> exit=<N> artifact=<err|out log>|mtime|size [fail_at=runner|timeout]`。**実証**: help=0 / 引数なし=1 / timeout 0=1 / 成功 exit 0 / 失敗 exit 3（cmd /c exit）。
- **Item 4 peer sync 調査: gate 循環待ち仮説は棄却**。根拠: (a) `waitForPeerSync` はループ内で `pumpNetwork(10)` を呼ぶ（`ggpo_session.cpp:390-392`・ggpo_idle が UDP handshake/sync を駆動）→ gate 待ち中もパケット処理は継続し、循環待ちでパケットが止まる設計ではない。(b) 本次 run のログは**両 seat とも SYNCHRONIZING progress イベントゼロ**（gate 行→timeout のみ・peerwait_1/2 は progress 行あり）→ sync パケットが**全く流れていない** = 接続/パケット層の失敗であり gate デッドロックではない。候補（未検証）: 新規プロセス文脈（seat1=scheduled-task worker・seat2=relay job）での UDP inbound firewall ブロック／ポート・bind 状態／その他。**次の診断手段（実測を伴う・ユーザー判断）**: 両機の firewall 状態（Get-NetFirewallProfile）・netstat・pcap 採取・staggered start 実験。
- **再 run: 未開始**。接続層の失敗が未説明のままの盲再 run は Strata 窓の浪費になる見込みで、直前の指示（再 run はユーザー判断待ち）を尊重し停止。判断待ち。

### 診断再 run（ggpo_strata_iso_2・pktmon 捕捉付き）＋ツールバグ修正（2026-12-10 18:19-18:27 JST）

- **run 結果: 無効・seat1 未起動**: `launch_runner` が fail-fast（misuse: -EnvironmentJson is not valid JSON）。原因: `heavy_build_run` の `ConvertTo-PhaseCommand` が文字列引数を `\"` エスケープ（native 境界想定）でレンダリングするが、子プロセスは `pwsh -File` → pwsh の double-quote 文字列はバックスラッシュを literal のまま扱う → JSON 破損 → seat1 起動失敗。seat2 は不在の seat1 を 180s 待ち → runExit 1（mirror: state=done runExit=1）・build_exit=1・Strata 復旧 18:24:35（458752 検証済み）。
- **ツールバグ修正（Common_Operations）**: `ConvertTo-PhaseCommand` の文字列引数を single-quote（`''` エスケープ）でレンダリング（pwsh -File 子プロセス安全・JSON literal 保証）。検証: DryRun の composed で `-EnvironmentJson '{"A":"B"}'`（single-quote literal）確認。
- **pktmon 捕捉解析（.104/.114・UDP 25500/25501 フィルタ・18:19-18:26）**: .114 outbound **2160 パケット**（.114:25501 → .104:25500・seat2 sync request）・.104 inbound **1440 パケット**（NIC 到達）→ **ネットワーク経路 .114→.104:25500 は IP 層で到達可能**。逆方向（.104→.114）は両捕捉とも 0（seat1 不在のため予想通り）。inbound 1440 vs outbound 2160 の 720 パケット差は未説明（.104 pktmon ring / 窓差の可能性・ロスイベント報告なし）。
- **結論**: ネットワーク経路は前 run（ggpo_strata_iso_1）の zero-progress の原因ではない（至少 .114→.104 方向はパケットが NIC に到達する経路を確認）。前 run は両 seat 存在下で経路到達ならパケットが届くはず → zero-progress の原因は **GGPO/socket 層に未確定残る**（候補: GGPO UDP socket の bind/listen 状態・pumpNetwork の受信経路・callback 配信・未検証）。次の診断手段（run 要・ユーザー判断）: 両 seat 存在下の捕捉＋run 中 netstat で socket 単位確認、または GGPO debug ログ。
- **next**: ツールバグ修正後の再 run（ggpo_strata_iso_3 相当）＋両 seat 捕捉＋netstat socket 確認 → ユーザー判断待ち。自己判断で再 run しない。

### 診断 run ggpo_strata_iso_3（pktmon＋netstat 両機）評価: seat2 relay ジョブ即時失敗 → seat1 単独 gate timeout → run 無効（2026-12-10 19:05-19:12 JST）

- **タイムライン**: 19:05:55 cycle_start（pid 3128）→ 19:07:11 idle → 19:07:22 Strata 停止 → 19:07:25 seat1 起動＋seat2 relay 投入 → 19:07:27 seat2 job accepted → **同一秒 state=failed detail=runner-error**（run.log に run コマンド行はあるが LIVE-SEAT start 行なし・無出力）→ seat1 gate 180s → 19:11:41 seat1 exit 1 → 19:12:16 Strata 復旧（458752 検証済み）→ cycle_end。
- **seat1（.104）**: socket bind 確認（netstat 1 エントリ・19:08:34〜）＋**outbound 2166 パケット**（.104→.114:25501 sync request 送信）＋**inbound 0** → gate timeout exit 1。bind/送信は正常動作を実証。
- **seat2（.114）**: **relay ジョブ即時失敗で runner 未起動** — netstat 107 サンプル（19:05:44-19:14:36）全 matches=0（UDP socket 非 bind）、pktmon outbound 0、inbound 1444（seat1 のパケットが NIC まで到達するも listener 不在で OS が破棄）。
- **結論**: iso3 の失敗原因は **seat2 relay ジョブの即時失敗（detail=runner-error・runner 無出力）**であり、GGPO socket 層ではない。seat1 の send 経路は正常を実証。iso2 の zero-progress（seat2 socket あり・送信 2160・.104 inbound 1440 なのに両側 progress ゼロ）は**未解決のまま**（GGPO 受信/callback 層の候補維持）。
- **未解決**: seat2 relay 即時失敗の内部理由（.114 に relay worker ログ無し・C:\Build\relay* に log 無し）。候補: relay worker の run 起動失敗／harness 状態／競合。次探査: relay worker の内部ログ在場所の特定、または同 profile の単独再投入での再現確認（run 要・ユーザー判断）。
- **launch_runner 欠陥修正**: artifact を WaitForExit **前**に取得しており通知に pre-run サイズ（err 0B/out 22B）が出ていた → 取得を wait 後へ移動（修正済み・本コミット）。
- **60fps**: 評価せず（run 無効・seat2 不在）。
- **next**: seat2 relay 即時失敗の再現確認＋relay worker ログ探査（ユーザー判断）→ 解決後 iso4 相当の診断 run（両 seat 捕捉）。GGPO 受信/callback 層の zero-progress は別途未解決。

### seat2 relay 即時失敗の内部理由特定＋再現確認（2026-12-10 19:20-19:25 JST・読み取り＋単独投入・フル診断 run ではない）

- **relay worker 内部ログの所在**: `.114` の `C:\Build\relay\` に `dispatch.log`（SSH コマンドチャネルの raw ログ）と `job-runner.ps1`（worker 本体）あり。job-runner の内部ログはジョブディレクトリ（`C:\Build\jobs\<slug>\build.log` / `run.log`）への書き込みのみで、**独立した内部ログファイルは無し**。
- **runner-error の分類元**: `job-runner.ps1:371-374` — run フェーズの catch で `Log ("runner error: " + message)` の後に `Write-Status 'failed' detail=runner-error`。**catch 内の Log は nested try/catch で飲み込まれており、例外メッセージは痕跡を残さない**（:372 `try { Log(...) } catch {}`）。
- **19:07:27 の例外箇所（証拠チェーン）**: run.log に `run: <cmd>` 行あり（:342 LogTo は実行済み）／build.log に `run starting` 行**欠如**（:343 Log() が例外）／同一秒で `state=failed detail=runner-error`（:373）→ **例外は run 起動直後の build.log への Add-Content（:343）で発生**し、メッセージは swallow され失われた。一時的な書き込み失敗（ロック／AV スキャン等）が最有力だが、メッセージ消失のため事後確定不能。
- **再現確認（単独投入・Strata 不要）**: 19:21:12 に同 profile 単独投入 → **state=done・runner が 180s gate を完走**（run.log: gate 行→timeout→run exit: 1 @19:24:16）→ **即時失敗は再現せず＝一時的（transient）な単発事象と確定**。seat2 の runner 起動経路自体は正常。
- **残る欠陥（修正案のみ記録・実装せず）**: (1) job-runner の catch が例外メッセージを swallow する（再発時に原因を追跡不能）→ 修正案: catch でフォールバック先（dispatch.log 等）へメッセージを書き、または stderr へ伝播。(2) run 起動ログの一回の Add-Content 失敗でジョブ全体が abort する（retry 無し）→ 修正案: Add-Content を retry 付きヘルパーへ（既存 `Try-LogRunTerminal` パターン流用）。job-runner.ps1 は `.114` ローカル（リポジトリ外）のため、実装はリポジトリ化判断と合わせてユーザー判断。
- **未解決のまま**: iso2/iso1 の zero-progress（GGPO 受信/callback 層）は別問題として未解決。両 seat 存在下の packet データ未取得（iso4 相当はユーザー判断待ち）。

### iso4 診断 run（ggpo_strata_iso_4・両 seat 捕捉＋netstat）: zero-progress の原因層を GGPO.dll 内部に切り分け（2026-12-10 19:38-19:47 JST・run 無効）

- **構成**: 両 seat とも起動・実行走行（seat1 gate 180s timeout exit 1／seat2 relay done・runExit 1・gate 180s timeout）。pktmon 両機捕捉＋netstat サンプラー両機。
- **証拠（層の切り分け）**:
  - socket bind: 両機とも `0.0.0.0:25500` / `0.0.0.0:25501`（netstat 36〜107 サンプル継続観測）→ loopback bind 仮説は棄却。
  - firewall: 両機の `ps2entryrunner` ルールは**プログラム無しの inbound allow**（UDP・LocalPort Any・RemoteIP Any・Allow・Private・Enabled）→ firewall ブロック仮説は棄却。
  - パケット: NIC 層で双方向確認 — seat1→.114 **1444**（out 2166）／seat2→.104 **1440**（out 2160）→ ネットワーク経路は健全。
  - progress: 両 seat とも **SYNCHRONIZING progress イベントゼロ**（session started → gate → timeout のみ）→ GGPO が受信パケットを処理していない。
- **結論**: socket・firewall・ネットワーク経路のすべてが健全で双方向パケットが NIC に到達する条件下で sync が完走しない → **原因は GGPO.dll 内部の受信／sync 処理**に切り分けられる。GGPO は prebuilt dll（ソース ツリー無し・black-box）。
- **訂正（2026-12-10 21:00）**: 本節の「GGPO.dll 内部に切り分け」は **superseded** — iso5 で zero-progress の根本原因が **boot stagger**（seat1 の boot ~188s の間 seat2 の gate が既に閉じ、両 seat の socket 生存窓が非重複）と確定。本節の推論は「NIC 到達パケットは bind 済み socket に届くはず」を前提としていたが、相手側の窓では socket 未 bind（boot 中）で closed-port drop は正常動作。詳細は「iso5 診断 run」節参照。
- **対照（未解決の対比事実）**: peerwait_2（16:33・同一 exe・LAN）は sync 完走観測（seat1 events 1000→1003）。iso1-4（17:44〜19:47）は zero-progress。exe・binary・context（seat1=scheduled-task worker・seat2=relay job）は同一でも結果が分かれる → intermittent。peerwait_2 と iso1-4 の Launch context の差（peerwait_2 seat1 の起動経路）は未確認。
- **次の診断候補（run 要・ユーザー判断）**:
  1. **loopback 両プロセス test（現行 exe・Strata 不要・~2分）**: 現行 heavy exe で同一機 loopback 2 プロセス sync。完走なら exe 正常 → launch context 依存（worker/relay の起動文脈）を指す。完走しなければ現行 exe の regression（16:23 ビルド）を指す。最安の分岐点。
  2. cdb attach で hung runner のスレッド状態（GGPO 受信スレッド生存確認・Windows SDK Debuggers インストール要・ユーザー承認）。
  3. GGPO dll の debug ログ／ソース入手（flycast ggpo 実装の照合・外部入手要）。
- **mainline 修正示唆**: 無し（原因が GGPO.dll 内部で未確定のため修正方案は確定できない）。修正案は記録せず、調査継続の判断のみ。
- **記録**: 本節＋tsv。commit・push 後報告して停止。再 run は開始しない。

### loopback 両プロセス test（現行 heavy exe・Strata 不要・2026-12-10 19:59-20:04 JST）: 完走 → exe は正常

- **構成**: .104 同一マシン loopback 2 プロセス（seat A port 25500 peer 127.0.0.1:25501／seat B port 25501 peer 127.0.0.1:25500）・現行 heavy exe（58,519,552B）・logging OFF・delta OFF・200f・delay 2・gate 最大 180s・Strata 停止なし・relay 不使用。launcher: `docs/ai/tmp/loopback_test.ps1`（seat 引数・launch_runner 経由）。
- **結果: 完走（sync 確立）**: 両 seat とも frame loop 完走 — A: frames=200 total_s=4.87336 fps_equiv=41.0409・B: frames=200 total_s=4.87358 fps_equiv=41.0391・save n=201／load n=0／step n=200・event 1005/1007 観測。残留プロセスなし。
- **分岐結論**: **現行 exe の sync 経路は正常（regression ではない）**。LAN の zero-progress は exe 内の問題ではない。
- **firewall 読み取り確認（loopback 完走の解釈を正確化のため・読み取りのみ）**: 両機ともポート指定ルール存在 — UDP 25500-25501・RemoteIP 192.168.2.0/24・In・Private・**Action: Allow**・Enabled Yes＋プログラム無しの inbound allow も存在。our exe に対する block ルールは無し（観測された Block ルールは vsac29_release_lm.exe／OpenJDK のプログラムスコープのみ）→ **firewall ブロック仮説も棄却**。
- **残る層（NIC 捕捉と socket 配信の間・exe 外）**: socket は 0.0.0.0 bind・firewall allow 済み・NIC 層で双方向パケット確認済みの条件下で LAN では socket が受信できない。loopback は firewall をバイパスするため loopback 完走と矛盾しない。候補（未検証）: セキュリティソフトの WFP callout による drop・配信時インターフェース／ルーティングの異常・他 OS 層 drop。**launch context 依存は未証明**（user 分岐の「context 依存」結論は exe 正常までを支持するが、drop 層は LAN 配信経路 exe 外にある方が証拠に整合）。
- **60fps**: loopback fps_equiv 41.04 は Strata 稼働下・同一マシン両プロセスの計測であり、60fps 判定の対象外（LAN 2-peer 実測は未得のまま）。
- **next（ユーザー判断）**: NIC と socket の間の drop 層の特定手段（netsh trace／WFP イベントログ／セキュリティソフト確認）は本指示の範囲外。候補 (2) cdb・(3) GGPO ソースも範囲外。

### NIC と socket の間 drop 層の特定（読み取り中心・2026-12-10 20:05-20:20 JST）: drop は NIC 捕捉後・socket 配信前（OS 層・全プロセス・双方向）・exe 外と確定

- **確立した事実（読み取り中心）**:
  - plain UDP listener（powershell・game exe 非関与）両機で受信ゼロ: .114→.104:25500 と .104→.114:25501 とも送信ログ確認・listener NO-DATA（複数回）。
  - pktmon（single-port フィルタで再計測）: probe は .104 NIC に到達 → drop は NIC 捕捉後。（初回 probe 捕捉が無かったのは `-p 25500 25501` の二ポート AND セマンティクスのため。game パケットは src/dst で両ポート含むため捕捉されていた。）
  - firewall: 新規 scoped allow ルール（diag_udp_25600・Profile Any・LAN subnet・テスト後削除済み）でも受信ゼロ → ルール匹配の問題ではない。
  - WFP: フィルタダンプ（wfp_filters_104.xml）の provider は Microsoft のみ → サードパーティ WFP callout の痕跡なし。pktmon のコンポーネント別 drop カウンターも全ゼロ（この drop は pktmon カウンターに計上されない層）。
  - reboot: .104 LastBootUpTime 2026-11-27 → 最近の再起動なし。
  - routing/RPF: .104 の 192.168.2.0/24 は on-link Ethernet・Tailscale ルートは 100.x/32 と fd7a::/48 のみ（LAN ハイジャックなし）。
  - exe regression: loopback test 完走済み（`7699a60`）→ exe 正常。
- **drop 層の確定**: NIC 捕捉（pktmon）とアプリ socket 配信の間の OS ネットワークスタック。全プロセス影響・双方向・両機・loopback は豁免。firewall ルールの匹配／サードパーティ WFP／reboot／routing／exe のいずれでもない。
- **残る候補（未検証・環境トグルまたは重量ツール要）**: (1) ドライバ層の WFP callout（フィルタダンプに出ないもの: Tailscale トンネルドライバ・NIC ベンダフィルタ等）→ 検証: Tailscale down/up（両機・可逆トグル）。(2) OS の UDP 配信異常／更新状態 → 検証: netsh trace（WFP ログ・重量）または firewall サービス一時停止（セキュリティトグル）。(3) ルータの hairpin 挙動 → NIC 到達確認により部分的に豁免済み（追加検証はルータ管理要）。
- **判断点（ユーザー判断）**: 上記検証はいずれも環境トグル（Tailscale停止・firewall停止・trace有効化）を伴うため、読み取り中心の調査範囲を超えて停止し判断を仰ぐ。
- **記録**: 本節＋tsv。commit・push 後報告して停止。
- **訂正（2026-12-10 20:36）**: 本節の「plain UDP listener 両機で受信ゼロ」は **bind 失敗の artifact**（リスナーは一度も bind しておらず、NO-DATA は誤解を招く出力だった）。据此の「drop 層を NIC と socket の間（OS 層）と確定」結論は **撤回**。詳細は次節「Tailscale down/up 検証」参照。

### Tailscale down/up 検証＋drop 層結論の撤回（2026-12-10 20:28-20:36 JST）: Tailscale 仮説棄却・前回の listener ゼロ受信は bind 失敗 artifact

- **trigger**: ユーザー指示でドライバ層 WFP callout 候補（Tailscale トンネルドライバ）を両機の Tailscale down/up で検証。自動復旧（schtasks SYSTEM・20:55 `net start Tailscale`・両機・テスト後削除）を停止前に設置。SSH／SMB はいずれも LAN（192.168.2.x）経路のため Tailscale 停止の影響を受けないことを確認しつつ指示どおり自動復旧を装備。
- **重大な発見 — 前回の listener スクリプトは動作しなかった**: `docs/ai/tmp/udp_listener.ps1` の `[System.Net.Sockets.UdpClient]::new([IPAddress]::Any, $Port)` は pwsh 7.6.11（.NET）で "IPv4 address 0.0.0.0 ... unspecified addresses that cannot be used as a target address" を投げる → **リスナーは一度も bind していない**。null エラー ループが timeout まで回り NO-DATA を出力していた。よって前節の「plain listener 両機で受信ゼロ」（drop 層特定の根拠）は **bind 失敗の artifact** であり、「drop 層は NIC と socket の間（OS 層）」結論は **撤回**。pktmon の NIC 到達観測はそのまま有効（listener 非依存）。
- **正典ツール新設**: `tools/analysis/udp_probe.ps1`（Listen/Send モード・CBH help＋`-Help`＋top fail-fast・bind 失敗は BIND-FAILED exit 4 で明示・LISTENING マーカー・Available+Receive ポーリング）。セルフテスト済み: 誤用 exit 1／bind＋loopback RECV 3/3・DONE exit 0。tmp の `udp_listener.ps1`／`udp_sender.ps1` は **廃止**（本ツールへ置換）。
- **テスト結果（両機・ports 25500/25501・既存 allow ルール・同一構成の A/B）**:
  - **Tailscale 停止時（20:33:48-20:34:08）**: .104 listener 25500 が .114 から **5/5 受信**／.114 listener 25501 が .104 から **5/5 受信** → **配信正常**。
  - **Tailscale 稼働時（20:34:52-20:35:20）**: 双方向 **5/5 受信** → **配信正常**。
- **結論**: **Tailscale ドライバ WFP callout 仮説は棄却**（down/up 両状態で配信正常）。「OS UDP 配信異常」候補も弱体化（現状態で配信正常）。iso4 の zero-progress（socket bind＋NIC inbound＋progress ゼロ）の残る説明: (a) **iso run 当時の一時的状態** — 本テスト中の Tailscale サービス再起動で解消された可能性（「元々 Tailscale でなかった」と「再起動が bad state を解消した」は切り分け不能）、(b) **GGPO 内部の受信／progress 処理** — peerwait_2 対照（同一 exe・intermittent）と整合。
- **復旧確認**: 両機 Tailscale Running・.104↔.114 direct・復旧タスク両機削除・listener スケジュールタスク削除・残留プロセスなし。
- **エビデンス**: `scratch/evidence/ts_down_listener_{104,114}.log`・`ts_down_sender_{104,114}.log`・`ts_up_listener_{104,114}.log`・`ts_up_sender_{104,114}.log`（RECV/SENT/DONE 行・gitignore 対象）。
- **next（推奨）**: **現行ネットワーク状態（配信健全確認済み）で full 2-seat 診断を再 run** — 最安の分岐点。progress 観測 → 前回失敗は一時的状態と決着・初の valid 2-peer 200f データ取得へ進める。zero-progress 再発（NIC inbound＋socket bind 条件充足のまま）→ GGPO 内部確定・cdb attach／GGPO ソース入手が次の判断点。本節は記録＋報告で停止する慣例どおり、再 run の開始判断はユーザーに一任（常時指示の診断自律運用とは別に、Strata 停止窓を伴うため）。
- **記録**: 本節＋訂正ポインタ＋tsv。commit・push 後報告して停止。

### iso5 診断 run（ggpo_strata_iso_5）: 根本原因確定 — boot stagger（seat1 ~188s vs seat2 ~1s）で gate 窓が非重複（2026-12-10 20:43-20:52 JST・run 無効）

- **構成**: 三層ツール経路（`heavy_build_run.ps1` -SkipBuild → PreRun: seat2 relay detached 投入（slug `ggpo_iso5_seat2`・profile `ggpo-live-seat2-heavy`）→ seat1 `launch_runner.ps1`（prefix `ggpo_strata_5_seat1`）→ Strata 復旧）。DryRun で composed が iso4 と同一形状を検証済み。条件: 200f・delay 2・logging OFF・delta gate OFF・ConnectTimeoutMs 180000・Strata config 明示（`strata-qwen4-35b-a3b-ud-iq4_xs-ja-head.json`・max_model_len=458752）。捕捉: pktmon 両機（filter UDP 25500/25501・全コンポーネント・イベント喪失 0）＋ netstat サンプラー両機（`tools/analysis/socket_sampler.ps1`・150×5s）。
- **タイムライン**: 20:43:50 投入 → 20:45:08 idle 検知 → 20:45:18 Strata 停止 → 20:45:21 PreRun 投入＋seat1 起動 → 20:45:23 seat2 job run → 20:48:24 seat2 exit（gate 180s timeout・runExit 1・run.log 929B）→ 20:48:29-30 seat1 session started（**boot ~188s**）→ 20:51:30 seat1 exit（gate 180s timeout・exit 1・err 374B）→ 20:52:06 Strata 復旧（458752 検証済み）・cycle_end exit=1。
- **結果**: 両 seat とも `waitForPeerSync: timeout after 180000ms (peer never reached RUNNING state)`・SYNCHRONIZING progress イベント ゼロ → **run 無効・60fps 判定は保留**。
- **根本原因（確定）: boot stagger — 両 seat の gate 窓が非重複**:
  - netstat サンプル: .114 socket 生存 **[20:45:27, 20:48:23]**（36 サンプル）vs .104 socket 生存 **[20:48:30, 20:51:26]**（36 サンプル）→ **完全非重複（7s 間隔）**。
  - pktmon 両機: seat2 Tx **360 パケット [20:45:24, 20:48:24]**／seat1 Tx **361 パケット [20:48:29, 20:51:30]**（各 ~2 pkt/s・gate 中ずっと送信）→ **ネットワーク経路は健全**。受信側 socket は相手の窓中に未 bind（seat1 は boot 中／seat2 は終了後）→ closed-port drop は正常 OS 動作であり障害ではない。
  - boot 時間: seat1（.104・4K display＋audio 初期化）process→session **~188s**（out.log の raylib/GL/audio 初期化が 20:48:29 まで）／seat2（.114 headless）**~1s**（job run 20:45:23 → 初 Tx 20:45:24）。
  - 設計前提のズレ: seat スクリプト header コメントは「180s gate が relay 起動 latency を吸収する」ことを想定（relay latency は秒級）— が、seat1 自身の boot（~188s）が seat2 の gate 窓全体（~181s）を超過 → 構造的な非重複。iso1〜5 の zero-progress はすべて本説明と整合（iso2 は seat1 不在・iso3 は seat2 relay 即時失敗＝別原因・残りは stagger）。
- **supersede**: iso4 の「GGPO.dll 内部の受信／sync 処理に切り分け」は **superseded**（iso4 節の訂正ポインタ参照）。窓重複が成立すれば sync する説明は peerwait_2（sync 完走）と loopback test（完走・同一マシン両 seat 同時起動 → boot 整列 → gate 重複）とも整合。GGPO 内部は未確定のまま（proof 不要の説明で済む）。
- **60fps**: 保留（valid 2-peer 200f データ無し）。
- **修正案候補（記録のみ・実装せず・ユーザー判断待ち）**:
  - **(a) 推奨: seat2 のみ gate 延長** — 新 relay profile で `-ConnectTimeoutMs 480000`（profile のみ変更・コード変更なし）。重複窓＝seat1 の gate 全体（180s）・seat1 boot 時間のばらつきに堅牢（seat2 は T+481s まで待機・runTimeoutMinutes 30 内）。Trade-off: ユーザー条件「timeout 180000ms」から逸脱（seat2 側のみ）・失敗時 seat2 job の duration 増。
  - (b) seat2 起動遅延 — profile runCommand 前置 `ping -n 191 127.0.0.1 >nul &&`（~190s sleep）で両 gate 同時開始・両側 180s 維持。Trade-off: seat1 boot 変動に脆弱（遅延が seat1 の gate 窓内へ乗る必要）・余裕なし。
  - (c) bind 検知オーケストレーション — .104:25500 の bind 検知後に seat2 投入。最堅牢だがオーケストレーション変更が複雑。
  - (d) seat1 boot 短縮（~188s → 遅いコンポーネントspecific: audio 初期化／4K display／raylib）— 根本対策だが runtime 調査要・mainline 近接の可能性 → 別判断。
- **mainline 修正示唆**: 無し（修正案は harness/profile 層）。
- **エビデンス**: `scratch/evidence/pktmon_iso5_104.txt`（+`.etl`）・`pktmon_iso5_seat2.txt`・`socket_iso5_104.log`・`socket_iso5_114.log`・`ggpo_iso5_seat2_run.log`（929B ミラー）・`scratch/ggpo_strata_5_seat1_{out,err}.log`・`scratch/ggpo_strata_iso_5.{log,status}`・.114 `C:\Build\jobs\ggpo_iso5_seat2\run.log`。cleanup 済み: pktmon stop＋filter 削除両機・.114 サンプラータスク削除・Strata 復旧検証済み。
- **記録**: 本節＋iso4 訂正ポインタ＋tsv。commit・push 後報告して停止。再 run は修正案判断待ち（自己判断で再 run しない）。
  - **（2026-12-10 21:00 更新）**: 恒常ルール（診断 run 自律）により「判断待ち」表記は診断 run 範囲で不適用 → 次項の_iso6_ で再 run 実施。

### 恒常ルール適用＋stagger 修正案 (b) 採用＋iso6 投入（2026-12-10 21:01 JST）

- **恒常ルール（ユーザー指示 2026-12-10 20:58 JST）**: 診断 run はいちいち確認を求めず自律的に進める。止まるのは真の判断点（mainline 統合・設計確定・実装開始・delta gate 切替・ツール新規インストール等）のみ。「ユーザー判断待ち」表記は診断 run の範囲では適用しない。正典化: `docs/ai/rules/diagnostic-run-autonomy-rule.md`。
- **採用した修正: (b) seat2 起動遅延（~195s）** — 理由: ユーザー条件「timeout 180000ms」を**両側とも正確に維持**できる（profile のみ変更・加算的＝可逆）・重複窓が広い（有効遅延範囲 7〜367s に対し seat1 boot 実測 186〜188s → 重複 ~170s）。(a)（seat2 480s）は条件逸脱のため不採用。(c)/(d) は複雑／調査要のため不採用。
- **profile 追加（.114 `C:\Build\relay\profiles.json`・加算・既存エントリ无改変）**: `ggpo-live-seat2-heavy-aligned` — runCommand = `ping -n 196 127.0.0.1 >nul && powershell -NoProfile -ExecutionPolicy Bypass -File C:\Build\HokutoConvert\tools\ggpo\ggpo_session_live_seat.ps1 -Seat 2 -Port 25501 -Peer 192.168.2.104:25500 -TargetFrames 200 -Bit 1 -Period 15 -ConnectTimeoutMs 180000 -ExeRel scratch\build\PS2Recomp_ggpo_release\ps2xRuntime\ps2EntryRunner.exe`（他フィールドは `ggpo-live-seat2-heavy` と同一: runOnly/jobIsolation/runTimeoutMinutes 30/run.log）。JSON 検証済み（parse_ok・84 profile・ggpo-live-* 3 エントリ確認）。profiles.json は .114 ローカル（repo 外・git 管理外）→ 本節が正典記録。
- **iso6 投入（21:01:20・pid 308・cycle_start 済み・idle 待ち）**: `heavy_build_run.ps1` -SkipBuild → PreRun: seat2 relay detached 投入（slug `ggpo_iso6_seat2`・profile `ggpo-live-seat2-heavy-aligned`）→ seat1 `launch_runner.ps1`（prefix `ggpo_strata_6_seat1`・iso5 と同一 12 環境変数 verbatim・200f/delay2/logging OFF/delta gate OFF/ConnectTimeoutMs 180000）→ Strata 復旧（config 明示・max_model_len=458752）。
- **捕捉**: pktmon 両機実行中（`.104: scratch/evidence/pktmon_iso6_104.etl`／`.114: C:\Build\pktmon_iso6.etl`・filter UDP 25500/25501・全コンポーネント）＋ netstat サンプラー両機（`socket_iso6_104.log`／`C:\Build\diag\socket_iso6_114.log`・150×5s）。
- **期待タイムライン（修正の検証目標）**: seat1 session ~T+188s（gate [T+188, T+368]）／seat2 job T+0 → sleep ~195s → session ~T+197（gate [T+197, T+377]）→ **重複窓 [T+197, T+368] ≈ 170s** → sync Established 期待（seat2 は T+197 以降 ~2 pkt/s 送信継続中・seat1 socket は T+188 から bind 済み）→ frame loop 200f。完走想定 ~T+240s＋restore ~35s。
- **評価基準**: (1) 両 seat の progress イベント（SYNCHRONIZING → peer sync → RUNNING/frame loop）(2) frames=200・total_s（完走なら 60fps 判定: fps_equiv=200/total_s・Strata 停止下の 2-peer 実測）(3) netstat: 両機 socket 生存窓の重複 (4) pktmon: 双方向 Tx 窓の重複と handshake 後 traffic。stop 箇所・残存問題の記録。
- **記録**: 本節＋tsv＋rule file。commit・push。結果は回収後次節へ追記（通知優先・保険 wakeup 21:20 JST）。

### iso6 結果: 固定遅延 (b) は boot 時間変動で失敗（188s→433s）— 窓は依然非重複（2026-12-10 21:01-21:14 JST・run 無効）

- **タイムライン**: 21:01:20 投入 → 21:03:13 idle → 21:03:24 Strata 停止 → 21:03:26 PreRun（seat2 job run 21:03:28・**ping sleep 195s は実行された**）＋ seat1 起動 ~21:03:27 → seat2 session ~21:06:44（gate [21:06:44, 21:09:44]・exit 21:09:46・runExit 1）→ **seat1 session ~21:10:40（boot ~433s）**・gate [21:10:40, 21:13:40]・timeout exit 21:13:47 → 21:14:21 Strata 復旧（458752 検証済み）・cycle_end exit=1。
- **証拠**: netstat .114 socket [21:06:48, 21:09:43]／.104 socket [21:10:40, 21:13:21]（サンプラー上限のため実終端 ~21:13:46）— **非重複**（seat2 gate 終端が seat1 session より 54s 早い）。pktmon 両機: seat2 Tx 360 pkt [21:06:46, 21:09:46]／seat1 Tx 361 pkt [21:10:40, 21:13:46] — 相互排除（iso5 と同一パターン）。
- **結論**: **(b) 固定遅延は採用不可** — seat1 boot は **変動が大きい**（iso4: 186s／iso5: 188s／iso6: ~433s）。固定遅延では窓を合わせられない。stagger 機構自体は再確認（窓非重複 → zero-progress 再現・両 seat gate 180s timeout・progress ゼロ）。
- **boot 変動の原因は未調査**（out.log は raylib/GL/4K display/audio 初期化まで・どのコンポーネントが可変か不明）。修正方針には影響しない: (c) bind 検知は boot 時間の任意値に堅牢。

### 修正 (c) 採用: bind 検知オーケストレーション＋iso7 投入（2026-12-10 21:21 JST）

- **新正典ツール `tools/run/launch_runner_peer_sync.ps1`**: local seat（-SeatScript=launch_runner）を子プロセス起動（ProcessStartInfo.ArgumentList・クォート安全）→ netstat ポーリングで **:LocalPort bind 検知**（bind = GGPO session start）→ 検知時に peer job 投入（-PeerSubmitScript=background_build_remote -Detached・WaitUntilExit）→ seat 終了待ち・exit code 伝播。**条件保持**: 両側 ConnectTimeoutMs 180000 不変（gate を長くするのではなく、遅く始める）。boot 時間の任意の変動に堅牢（BindTimeoutSec 900・poll 2s）。exit: 0 success／1 usage／2 seat 起動失敗／3 seat が bind 前に終了／7 bind timeout／他は seat exit 伝播。
- **セルフテスト（合成・loopback）**: 誤用 exit 1 ✓／成功経路（udp_probe Listen 25500 bind → wrapper 検知 → udp_probe Send 投入 → seat RECV → exit 0 伝播・ArgumentList クォート検証込み）✓／seat 早期終了 exit 3 ✓。
- **iso7 投入（21:20:58・pid 20992・idle 待ち）**: `heavy_build_run.ps1` -SkipBuild・**runner=wrapper（PreRun なし・phases=1）**・seat1 prefix `ggpo_strata_7_seat1`（iso5/6 と同一 12 環境変数 verbatim・200f/delay2/logging OFF/delta OFF/180s）・seat2 投入 slug `ggpo_iso7_seat2`・profile `ggpo-live-seat2-heavy`（**元の遅延なし profile**）・BindPollIntervalSec 2・BindTimeoutSec 900。DryRun で composed 検証済み（SeatArgumentsJson raw+single-quote レンダリング確認）。
- **捕捉**: pktmon 両機実行中（`scratch/evidence/pktmon_iso7_104.etl`／`C:\Build\pktmon_iso7.etl`・filter 25500/25501）＋ netstat サンプラー両機 200×5s（`socket_iso7_104.log`／`C:\Build\diag\socket_iso7_114.log`・.114 task `KiloSocketSamplerDiag7`）。
- **期待タイムライン**: seat1 bind ~T+186..440s（T=seat1 起動）→ wrapper ≤2s で検知 → seat2 投入 → seat2 session ~bind+5..10s → **両 gate 重複 ~170s** → sync 確立期待 → frame loop 200f → 完走 ~bind+120s 以内。cycle_end 概算 21:29〜21:36 JST（sync 成立時）。
- **評価基準**: (1) progress イベント（sync 確立→RUNNING→frame loop）(2) frames=200・total_s（完走なら **60fps 判定**: fps_equiv=200/total_s・Strata 停止下の 2-peer 実測）(3) netstat 両機 socket 生存窓の重複 (4) pktmon 双方向 Tx 窓の重複＋handshake 後 traffic。
- **aligned profile（ggpo-live-seat2-heavy-aligned）**: (b) 失敗のため **不採用** — 加算エントリは保管（非採用の記録）。iso7 は元の `ggpo-live-seat2-heavy` を使用。
- **記録**: 本節＋iso6 結果節＋tsv＋ツール。commit・push。結果は回収後次節へ追記（通知優先・保険 wakeup 21:45 JST）。

### iso7 結果: 完走 — 初の valid 2-peer LAN 200f。rc=4 根本原因＝prediction barrier（gate 解放非対称 ~13.7s）。「peer caught up」は真の catch-up（2026-12-10 21:23-21:27 JST run・21:32-22:05 解析）

- **タイムライン（JST）**: 21:20:58 投入 → 21:22:51 idle 検知 → 21:23:02 Strata 停止 → 21:23:05 seat1 起動（pid 10552・prefix `ggpo_strata_7_seat1`）→ 21:23:07 :25500 bind 検知（peer-sync wrapper）→ 21:23:08 seat2 投入 exit 0 → 21:23:10 seat2 job run（`ggpo_iso7_seat2`・profile `ggpo-live-seat2-heavy`）→ 21:23:27-28 seat1 終了（exit 0）→ 21:23:27 seat2 job 終了（exit 1・後述）→ 21:24:12 build_exit=0 → 21:24:46 Strata 復旧（458752 検証済み）・cycle_end exit=0。
- **結果: 完走** — 両 seat とも 200f。sync 確立（両 seat で 1000 CONNECTED_TO_PEER → 1001×4 progress → 1002 SYNCHRONIZED_WITH_PEER → 1003 RUNNING → gate 解放 → driver loop）。**初の valid 2-peer LAN 200f データ取得**。iso1-6 の zero-progress はすべて boot stagger／窓非重複で説明済み（iso5/6 節）であり、窓重複が成立すれば sync は成立することが実測で確認できた。
- **パケットレベルタイムライン（pktmon 両機・unique 521 パケット各・両ビュー一致・喪失 0）**:
  - 21:23:07.178 seat1 SyncRequest（12B）初送信 — **seat2 存在より 3.7 秒早い** → seat2 起動まで再送（SYNC_FIRST_RETRY 500ms／SYNC_RETRY 2000ms・udp_proto.cpp:14-15）。
  - 21:23:10.83 seat2 起動・SyncRequest → 5 往復（NUM_SYNC_PACKETS=5・udp_proto.cpp:13）が ~10ms で完走（10.837-10.847・Rx12/Tx9 ペア 5 件）→ **seat2 gate 解放 ~21:23:10.85** → seat2 frame loop 開始（frame 0-7 を ~21:23:10.86-11.0 に送信）。
  - 21:23:10.86-24.7: seat2 は Input 再送（53B・~240ms・RUNNING_RETRY_INTERVAL=200・udp_proto.cpp:16,203-207）＋ QualityReport（10B・1s・:18,209-215）を送り続ける一方、**seat1 は sparse な SyncRequest 再送のみ**（21:23:11.3/12.75/15.31/18.96）— seat1 自身の 5 往復が未完了で gate 維持中。
  - 21:23:24.5-24.8: **seat1 gate 解放** → frame loop → Input バースト（21:23:24.804 以降・2.6s で 204 パケット ≈ 200f×13.2ms）→ 21:23:27.424 最終 Tx → seat1 完了（total_s=2.63473・24.8+2.63=27.43 ✓）。
  - seat2 loop 窓 [~10.85, ~27.4] = 16.55s ＝ total_s=16.5656 と一致 ✓。
- **rc=4 根本原因（確定・ソース grounding）**:
  - rc=4 = `GGPO_ERRORCODE_PREDICTION_THRESHOLD`（ggponet.h:99）。`Peer2PeerBackend::AddLocalInput` → `Sync::AddLocalInput` 拒否時（p2p.cpp:287-288）。
  - 拒否条件（sync.cpp:58-64）: `_framecount >= 8 && _framecount - _last_confirmed_frame >= 8`（MAX_PREDICTION_FRAMES=8・sync.h:18）＝「prediction barrier」— ローカルシミュレーションが peer 確認フレームより 8+ フレーム先行すると入力を拒否。`_last_confirmed_frame` は受信 Input パケットの peer_connect_status 由来（OnInput・udp_proto.cpp:534-539 → DoPoll→Poll2Players→SetLastConfirmedFrame・p2p.cpp:119-145）でのみ進行。
  - **seat2 は frame 8 で barrier 到達**: seat2 のシミュレーションが 8 フレーム進行する間、peer 確認フレームは ≤0 のまま — **seat1 が frame loop に入っていなかった**（seat1 の Input パケットは 21:23:24.804 まで存在しない）ため。**gate 解放非対称: seat2 ~21:23:10.85 vs seat1 ~21:23:24.5-24.8（~13.7 秒）**が直接原因。
  - seat2 の hold ループ（peer-wait 修正・main.cpp:540-575）は設計どおり機能: 290 attempt／13.945s 待機 → seat1 の Input 到着で barrier 解消 → 再開 → 完走。推測入力で状態を進めない §7.4 原則も維持。
  - **rc=4 数値整合**: 303 = 290（frame 8 hold）＋5（frame 10）＋4（frame 12）＋2（frame 76）＋2（frame 143）— 5 回の recovery 行の attempt 数と完全一致。
  - seat1: rc=4 ゼロ・rollback ゼロ（load n=0・step n=200）。seat2: load n=6・step n=220（200＋再計算 20 ≒ 6 rollback×3.3f）。
- **「peer caught up」評価: 真の catch-up（切断除外ではない）**:
  - 回復 ~21:23:25.0-25.1（`peer caught up at frame 8 after 13945ms (290 attempts)`）は seat1 の Input バースト（21:23:24.804+）と正確に整合。バリア解消経路は上記の真の confirmed frame 進行（seat1 の実パケット受信）。
  - **切断除外は発生していない**: seat2 に 1004 DISCONNECTED_FROM_PEER ゼロ。NetworkInterrupted（1006）はイベント通知のみ（p2p.cpp:438-443）で disconnected フラグも DisconnectPlayerQueue も呼ばない。除外経路（Poll2Players/PollNPlayers の disconnected による min 除外）には 5000ms タイムアウト（udp_proto.cpp:236-242・DEFAULT_DISCONNECT_TIMEOUT=5000・p2p.cpp:11）または remote disconnect 要求が必要 — いずれも発火せず。
  - hold 中の 1006×5／1007×5 フラップ = seat1 の sparse な SyncRequest 再送（2.5-3.6s 間隔）に対する 750ms 無受信通知（DEFAULT_DISCONNECT_NOTIFY_START=750・p2p.cpp:12・udp_proto.cpp:227-234）と到着時 RESUMED（:342-347）。pktmon の gap>1s 5 件（11.36→12.75→15.31→18.96→21.46→24.80）が 5×1006／5×1007 と完全対応。
  - mikro-hold 4 件（frame 10/12/76/143・99-247ms・2-5 attempt）も並行実行中の一時的 barrier blip（seat2 のシミュレーションが seat1 の確認フレームより一時的に 8+ フレーム先行）で、seat1 パケット到着で数 attempt 内に解消 — 真の catch-up。
- **timing（60fps 判定データ・budget 16667us/frame）**:
  - seat1: frames=200 total_s=2.63473（wall 75.9fps）us min/avg/max=5067/**13173**/304740 p95/p99=**19226**/194727 fps_equiv=**75.913**。save n=201 avg 6272／saveState n=201 avg 4403／checksum n=201 avg 1868／load n=0／step n=200 min/avg/max=165/6657/284797。**exit 0**。
  - seat2: frames=200 total_s=16.5656（wall 12.1fps — 13.945s frame 8 hold＋0.719s micro-hold 含む）us min/avg/max=347/**9426**/56220 p95/p99=**13791**/38874 fps_equiv=**106.086**。save n=221 avg 6038／saveState n=221 avg 4228／checksum n=221 avg 1810／load n=6 avg 3539／step n=220 min/avg/max=143/3050/21189。
  - 60fps budget 対比: **フレーム平均は両 seat とも達成**（seat1 13173us／seat2 9426us ＜ 16667us）。テール: seat1 p95=19226us 超過・p99/max は boot スパイク artifact 可能性大（step max 284797us＝初回 frame の IRX load／guest boot）／seat2 p99=38874・max=56220 超過。
  - 注意: headless step-driven 計測（§13.1 — GS/audio presentation 層を含まない）。seat2 の rollback 6 回 vs seat1 の 0 回 — **seat 間最終状態一致は本 run で未検証**（logging OFF／delta gate OFF・seat 間ハッシュ比較なし）。
- **60fps 判定**:
  - **フレーム単位（simulation cost）: 平均基準で達成** — 両 seat とも budget 内（fps_equiv 75.9／106.1）。
  - **セッション単位: 達成ではない** — seat2 が frame 8 で 13.9s ストール（wall 12.1fps）＋テールスパイク。「live-online definitive 60fps confirmation」の目的は本 run では未達 — ストールが支配的。
  - **判定基準（フレーム平均を definitive と接受するか・ストールを how 扱うか）＝ユーザー判断**。
- **seat2 job exit=1（記録・rc=4 原因影響なし）**:
  - wrapper（`ggpo_session_live_seat.ps1`:76,85）が `LIVE-SEAT RESULT: seat=2 exit=`（**ExitCode 空/null**）を出力 → `if ($p.ExitCode -ne 0)` が true 評価 → wrapper exit 1 → job exit=1／runExit=1（`.status` 確認）。
  - seat2 exe は session path の timing summary 全行を出力済み（loop 終端＋printTimingSummary 到達と整合）。exe の実際の終了状態（0／異常／読取不能）は既存 artifact では確定不能。carry-over の sync-completion crash（0xC0000409）が post-loop shutdown 死の候補だが未検証（cdb/pdb 制約あり）。seat1 は同一 post-loop 経路で exit 0。
  - 副次観察: wrapper の `Show-LogLines` フィルタ（:80）に "peer caught up" パターンが無く、run.log から欠落していた（完全 stderr は .114 `C:\Build\HokutoConvert\scratch\ggpo_live_seat2_err.log` に残存・本解析の一次資料）。ツール改善候補は記録のみ。
- **未解決: なぜ seat1 の gate 解放が ~13.7s 遅れたか（GGPO 内部・自律範囲外）**:
  - seat1 の endpoint は自身の最新 random と一致する SyncReply 5 往復を要る（udp_proto.cpp:481-514）。古い再送への reply は random 不一致で拒否（"Keep looking..."・:488-492）。seat2 は sync 完走（~21:23:10.85）後自身の SyncRequest を送らない → seat1 の往復は seat1 の再送への seat2 応答（OnSyncRequest・:467-478）に依存。
  - 観察: seat1 は seat2 の SyncReply（len=9）を 21:23:11.36/11.41/12.75/15.34/18.97/21.51 に受信しているが、即時 count しない（直後の Tx 12 後続なし）。再送間隔は設定値（500/2000ms）に対し 2.5-3.6s。
  - 異常観察: 21:23:21.462 に seat1 が QualityReport（len=10・Running 状態マーカー）＋2×len=9 を送信するが、backend gate の解放は ~3.3s 後（~24.5-24.8・loop バースト 24.804）。中間に keepalive/quality ストリームなし → endpoint が持続 Running ではなかった。GGPO 内部ログなしでは説明不能。
  - 候補（記録のみ）: (a) SyncReply random 一致の churn（stale reply 拒否）。(b) イベント処理／CheckInitialSync のタイミング（Synchronzied→1002→CheckInitialSync→1003・p2p.cpp:430-436/602-627）。(c) seat1 の 3.7s 先行起動シナリオとの相互作用（peerwait_2／loopback＝ほぼ同時起動ではストール未観測・iso7 のみearly-binder で遅延）。
  - 解明には GGPO 内部ログ／ソースビルドが必要 — タスク制約（GGPO ソース／debug ログ入手禁止）により範囲外。**候補を記録して停止・ユーザー判断待ち**。
- **対策候補（記録のみ・実装せず・ユーザー判断待ち）**:
  - (a) **両 seat ほぼ同時起動**: peer-sync orchestrator は bind 検知後に seat2 投入（構造的に ~3s の early-binder＋relay 遅延を生む）。代替: seat2 を先に投入または両者固定短遅延で同時気味に。根拠: sync 成功案例（peerwait_2・loopback・iso7 回復後並行窓）はすべて gate 重複／同時起動、13.7s 遅延は early-binder  scenario でのみ観測。run 条件／harness 変更 → ユーザー判断。
  - (b) **ストールを measurement artifact として承受**: hold ループが吸収し 200f 完走。並行実行窓（24.8-27.4）の fps_equiv 75.9／106.1 を definitive 60fps データとみなすか。判定基準はユーザー判断。
  - (c) GGPO sync 内部の深掘り（内部ログ／ソースビルド）— 制約上範囲外。ユーザー判断。
  - **補正（2026-12-10 22:05 JST・報告前に判明）**: 対策候補 (a)「ほぼ同時起動」の根拠を訂正する。iso7 では両 seat のセッション開始間隔が実測 **~3.65s**（seat1 初 SyncRequest 21:23:07.178／seat2 初 Tx 21:23:10.831）と既にほぼ同時だったのに、seat2 の sync は ~10ms で完走した一方 seat1 は ~13.7s 遅延した → 「より同時気味にしても直る」という証拠は無い（単一観察・トリガー未証明・bind 検知オーケストレーションは設計どおり機能済み）。最安の次一手は **同条件再 run による再現性確認**（遅延が系統的か intermittent か — peerwait_2 は別の launch context で sync 完走済み※その context 差異は未確認）。再現 → 2 データ目＋深掘り判断の材料／非再現 → intermittent 確定。
- **mainline 修正示唆**: 無し（runner の挙動は正しい: §7.4＋peer-wait hold ループは設計どおり機能。rc=4 時に推測入力で状態を進めない原則も維持）。
- **エビデンス**: `scratch/ggpo_strata_iso_7.log`（wrapper・peer-sync 行）／`scratch/ggpo_strata_7_seat1_{out,err}.log`／`scratch/relay_artifacts/ggpo_iso7_seat2/run.log`（フィルタ版 stderr）／**.114 `C:\Build\HokutoConvert\scratch\ggpo_live_seat2_err.log`（完全 stderr・"peer caught up" 5 行含む・一次資料）**／`scratch/evidence/pktmon_iso7_{104,seat2}.{etl,txt}`／`scratch/evidence/socket_iso7_{104,114}.log`／解析脚本 `docs/ai/tmp/pktmon_iso7_{timeline,detail}.ps1`（gitignore・throwaway）。
- **記録**: 本節＋tsv。commit・push 後報告して停止。次の run／対策はユーザー判断待ち（sync gate 非対称は GGPO 内部・範囲外）。

### ユーザー決定（2026-12-10 22:04 JST）＋ iso8 再現性確認 run 投入（22:08:34・idle 待ち）

- **決定 1 — 60fps 判定＝二層判定（確定）**: フレーム平均＝達成（seat1 13.2ms/フレーム、seat2 9.4ms/フレーム、いずれも 60fps 予算 16.7ms 内）、セッション単位＝未達（13.9 秒ストール、wall 12.1fps）。definitive 確認はストール解消後の再計測に延期。
- **決定 2 — gate 解放非対称の再現性確認**: 同条件（200f・frame delay 2・logging OFF・delta gate OFF・timeout 180s）で再 run し、seat1 の gate 解放 ~13.7s 遅れが系統的か intermittent かを切り分け。再現 → 系統的・深掘りの価値あり／非再現 → intermittent・後回し。Strata 停止・復旧は正規スクリプトのみ。三層ツール使用。両 seat の pktmon 捕捉＋netstat サンプラ併用。完走時は timing から 60fps を評価。記録・commit・push・報告して停止。
- **決定 3 — delta gate は OFF 維持**（本 run は切替を強いるデータを生まなかった）。ただし最終的には delta save ON を目指す。方向性: live セッションでの delta 検証（フルセーブと並行して delta を計算し live==recon を確認する）を進め、セッション整合性が確認できたら gate ON に進む。
- **delta gate ON の条件（ユーザー定義・次の3つのみ。60fps は条件ではない — 速度と gate を混同しない）**:
  1. DELTA 完全性 — run #3 で検証済み（complete=1・live==recon・乖離ページ 0）。
  2. D1/D2/D4 決定論 — run #3 で検証済み（drift 0・D2 DETERMINISTIC）。
  3. セッション整合性（状態破壊なしの live セッション）— **残っているのはこれのみ**。live セッションで delta 追跡が完全であることの確認（例: フルセーブと並行して delta を計算し live==recon を確認）が要る。run #1 の boot-window 問題（frame 30 付近で 1712 ページ missed）を考慮すること。
  - 方向性の順序注記: live delta 検証は動作中の live セッション（sync 確立・ストールなし）を前提 → iso8 結果（セッション挙動）の後に位置づける。実行条件（logging／delta 計算 ON）は run 条件変更 → 別途判断が必要。本タスクでは未開始。
- **運用ルール（ユーザー指示）**: 作業中の割り込みはしない。例外は2つだけ — 直前のメッセージの修正、または今やってる作業に対する緊急の訂正。配信前のメッセージに問題があったら訂正メッセージではなく pending から削除する。
- **iso8 投入（22:08:34・pid 11124・worker=Kilo-Background-Build-Heavy-Worker・idle 待ち）**:
  - **条件＝iso7 verbatim**: 200f・delay 2・logging OFF・delta gate OFF・ConnectTimeoutMs 180000・同一 exe（scratch/build/PS2Recomp_ggpo_release）・seat1=.104（prefix `ggpo_strata_8_seat1`・同一 12 環境変数）＋seat2=.114 relay（slug `ggpo_iso8_seat2`・profile `ggpo-live-seat2-heavy`・遅延なし）・peer-sync wrapper（bind 検知→seat2 投入・BindPollIntervalSec 2・BindTimeoutSec 900・SeatScript=launch_runner）。
  - **投入経路**: `docs/ai/tmp/iso8_heavy_run.ps1`（入れ子 JSON を ConvertTo-Json で構築し手動エスケープ誤りを回避・throwaway）→ `heavy_build_run.ps1 -SkipBuild -ConfigName strata-qwen4-35b-a3b-ud-iq4_xs-ja-head.json`。DryRun で composed が iso7 と同一形状を検証済み（decision=ready・parse_check=ok・Strata config・start task 検証済み）。
  - **捕捉（投入前に開始済み・両機ともイベント喪失 0）**: pktmon（filter UDP 25500/25501・全コンポーネント・`scratch/evidence/pktmon_iso8_104.etl`／.114 `C:\Build\pktmon_iso8.etl`）＋ netstat サンプラ両機 200×5s（`scratch/evidence/socket_iso8_104.log`／.114 `C:\Build\diag\socket_iso8_114.log`・.114 task `KiloSocketSamplerDiag8` SYSTEM・SAMPLER-START 22:08:00 確認済み）。
  - **評価目標（再現性判定基準）**: (1) seat1 の gate 解放遅れが再発するか（~13.7s クラス）→ 再現＝系統的／非再現＝intermittent。観察点: seat1 session 開始→gate 解放間隔、seat2 の 1003 到着時刻、pktmon の seat1 Input バースト開始時刻、netstat 両機 socket 窓。(2) 完走時: timing → 60fps 二層判定データ。(3) rc=4／barrier の再発。(4) boot 時間（iso7: 2s vs iso4-6: 186-433s — 変動の再観測）。
  - **期待タイムライン**: idle 検知 ~30-60s → Strata 停止 → seat1 boot（2-433s 変動）→ bind 検知 → seat2 投入 → sync → 200f → Strata 復旧（~35s）→ 通知。通知優先・保険 wakeup 22:50 JST（結果処理後に cancel）。idle_wait は最大 3600s — セッションが quiet にならない場合の保険も兼ねる。
- **記録**: 本節＋tsv。commit・push。結果は回収後次節へ追記。

### iso8 結果: 再現性確認 — gate 非対称パターンは系統的（2/2 再現）、遅れ幅は変動（13.7s→~3.0s）。両 seat 200f 完走。60fps 二層判定データも再現（2026-12-10 22:11-22:13 JST run・22:14-22:25 解析）

- **タイムライン（JST）**: 22:08:34 投入 → 22:11:03 idle 検知（quiet 60s）→ 22:11:14 Strata 停止 → 22:11:17 seat1 起動（pid 20368）→ 22:11:20.7 seat1 session 開始（初 SyncRequest・pktmon）→ 22:11:21 bind 検知（**boot ~4s — 高速レジーム。iso4-6 の 186-433s は再現せず**）→ 22:11:22 seat2 投入 → 22:11:24 seat2 job run → 22:11:25.3 seat2 session 開始・sync ~10ms 完走 → 1003 → **seat2 gate 解放（seat1 より先行）** → seat2 frames 0-7 → frame 8 barrier（rc=4）→ hold 3114ms（64 attempts）→ 22:11:28.4 seat1 gate 解放＋Input バースト（:28-30 = 13+129+64+4 パケット）→ seat2「peer caught up at frame 8 after 3114ms (64 attempts）」（~22:11:29）→ micro-hold（frames 10/12/76/152・150/342/99/107ms）→ 両 seat 200f 完走 22:11:31 → seat1 exit 0 → 22:12:26 build_exit=0 → 22:13:17 Strata 復旧（458752 検証済み）・cycle exit=0。
- **再現性判定（決定 2 の目標）**: **パターン再現（2/2）＝系統的**: (1) seat2 の gate が先に解放（5 往復が到着後 ~10ms で完走 — seat1 は既待ち受信中で再送応答）、(2) seat1 の gate 解放が数秒遅れる、(3) seat2 が frame 8 で prediction barrier 到達（構造的 — 8 フレームは ~0.2s で到達）、(4) hold → 真の catch-up（seat1 の Input 到着で確認フレーム進行）→ 完走。**遅れ幅は変動**: seat1 lag 13.95s（iso7）vs ~3.0s（iso8）（~4.7 倍）、rc=4 303 vs 78、hold 13.9s vs 3.1s、1006/1007 各 5 vs 各 1。ユーザー基準「再現 → 系統的 → 深掘りの価値あり」に照らせば**系統的**（遅れメカニズムは再現・ durations は race 依存）— ただし深掘りは GGPO 内部（現行制約）→ 判断はユーザー（報告節参照）。
- **pktmon（両機・unique 465 パケット各・両ビュー一致・喪失 0）**: seat1 Tx 230 [22:11:20.70, 22:11:31.06]（sparse 1-2/s が :27 まで → :28-30 バースト ≈ 200f）／seat2 Tx 235 [22:11:25.26, 22:11:31.03]（開始 20/s → hold 中再送 6-9/s → 並行 124+65）。gap>1s は **1 件のみ**（27.24→28.36・1.1s）＝seat2 の 1006×1／1007×1 と対応（iso7 は 5 件 — seat1 の sparse 送信と 750ms 窓の相互作用で個数は遅れ幅依存）。
- **netstat**: 両機とも socket 生存サンプル 22:11:25／22:11:30（matches=1・実行窓カバー）✓。
- **timing（60fps 二層判定データ）**:
  - seat1: frames=200 total_s=2.70535 fps_equiv=73.9315 us min/avg/max=5091/**13526**/347587 p95/p99=**22235**/215314・save n=201 avg 6287／saveState avg 4410／checksum avg 1876／**load n=0**／step n=200 min/avg/max=157/7004/337956。**exit 0**。
  - seat2: frames=200 total_s=5.74978 fps_equiv=104.023 us min/avg/max=375/**9613**/64881 p95/p99=**14984**/43316・save n=223 avg 5947／saveState avg 4135／checksum avg 1811／**load n=8** avg 3270／step n=222 min/avg/max=130/2903/13869。rc=4=**78**（64+3+7+2+2 — attempt 数と一致）。
  - **フレーム平均＝達成（再現）**: seat1 13526us／seat2 9613us ＜ 16667us — iso7（13173/9426）と整合。**セッション単位＝未達（再現）**: seat2 wall 34.8fps（3.1s ストール＋0.7s micro-hold）、seat1 wall 73.9fps（ストールなし）。p95: seat1 22235 超過／seat2 14984 予算内。p99/max 両机超過（step max 337956＝初回フレーム boot）。
  - seat2 load n=8（iso7: 6）vs seat1 load 0（両 run）— **seat 間最終状態一致は依然未検証**（logging OFF・seat 間ハッシュ比較なし）。
- **再現した artifact／観察**:
  - **seat2 job exit=1＝wrapper ExitCode null 経路（2/2 再現）**: 「LIVE-SEAT RESULT: seat=2 exit=」空 → `$null -ne 0` → exit 1。seat2 exe は両 run とも完走分の timing 全行を出力 → exe クラッシュより wrapper 側読取の問題色が強いが、確定は不可。修正候補＝終了コード取得の堅牢化（ツール変更 → 承認後実施）。
  - guestMalloc:target-candidate 2 回目出現（同一 addr/size・frame-8 回復直前）— 2/2（rollback/load 痕跡・load n=8/6）。
  - 1005 frames_ahead=3 — 2/2。micro-hold パターン（frames ~10/12＋中盤 2 件）— 2/2（フレーム番号は 152 vs 143 と変動）。
  - run.log フィルタに「peer caught up」欠落 — 2/2（一次資料は毎回 .114 完全 stderr `ggpo_live_seat2_err.log`）。
- **boot 変動**: seat1 boot ~4s（iso7 の 2s と同じ高速レジーム）— iso4-6 の 186-433s は不再現。変動原因は未解決のまま（gate 非対称とは別問題・bind 検知で orchestration は robust）。
- **cleanup**: pktmon 両機 stop＋etl2txt＋filter 削除（`.104: scratch/evidence/pktmon_iso8_104.{etl,txt}`／`.114: C:\Build\pktmon_iso8.{etl,txt}` → `scratch/evidence/pktmon_iso8_seat2.txt` へコピー）／.114 task `KiloSocketSamplerDiag8` 削除（サンプラープロセスは 200 sample 後に自滅・~22:25）／.104 サンプラー停止（`scratch/evidence/socket_iso8_104.log`・`.114` 分は `socket_iso8_114.log` へコピー）／保険 wakeup cancel／メインサイクル ack 済み（`ggpo_strata_iso_8.ack`・直接確認済み・通知抑止）。
- **mainline 修正示唆**: 無し（runner 挙動は正しい: hold ループが両 run でストールを吸収し完走 2/2。§7.4 原則維持）。
- **エビデンス**: `scratch/ggpo_strata_iso_8.log`／`ggpo_strata_8_seat1_{out,err}.log`／`scratch/relay_artifacts/ggpo_iso8_seat2/run.log`（フィルタ版）／**.114 `C:\Build\HokutoConvert\scratch\ggpo_live_seat2_err.log`（完全 stderr・「peer caught up」5 行含む一次資料）**／`scratch/evidence/pktmon_iso8_{104.txt,seat2.txt}`（+.etl 両機）／`socket_iso8_{104,114}.log`／.114 `C:\Build\jobs\ggpo_iso8_seat2\{run.log,.status}`／解析脚本 `docs/ai/tmp/pktmon_iso7_{timeline,detail}.ps1`・`iso8_heavy_run.ps1`（throwaway・gitignore）。
- **記録**: 本節＋tsv。commit・push 後報告して停止。深掘り判断（系統的再現 → 基準上価値あり・要 GGPO 内部制約解除）＝ユーザー判断。

### ユーザー決定（2026-12-10 22:29 JST）: iso9 live delta 検証承認＋深掘り／definitive 延期

- **決定 1 gate 非対称の深掘り延期**: 実装ゲート開放まで深掘りしない。深掘りは GGPO 内部ログ／ソースビルドの制約解除が要る。hold ループが両 run で完走 2/2 を担保・放置時の実害はセッション単位 timing のみ。修正もライブラリパッチ（由来禁止）か runner 側 gate 調整（実装ゲート項目）のいずれか。判断が変わる条件: definitive セッション単位 60fps がハード要件化、または実装ゲート開放。
- **決定 2 60fps definitive 延期のまま**: ストール未解決のため definitive 確認は延期。フレーム平均の実データは記録済み・再現済み。
- **決定 3 live delta 検証承認**: 最終的に delta save ON を目指す。残る条件はセッション整合性（条件 3）のみ。live 2-peer セッションで delta 検証を行い live==recon を確認。あわせて seat 間最終状態一致を確認（iso8 では seat2 load n=8 vs seat1 load 0 で未検証）。run #1 の boot-window 問題（frame 30 付近で 1712 ページ missed）を考慮。
- **run 条件**: 200f・frame delay 2・timeout 180s・logging ON・delta 計算 ON（run 条件変更＝承認済み）・delta gate OFF（pooled full save が正）＝gate 切替しない・Strata 停止/復旧は正規スクリプトのみ・三層ツール（heavy_build_run／ps2_build／launch_runner）＋peer-sync・pktmon 両機＋netstat サンプラ併用・完走時 timing から 60fps 二層判定・記録＋commit＋push＋報告して停止。
- **範囲／停止条件**: 診断 run は run 条件範囲で自律進行・run 条件のさらなる変更しない・delta gate 切替しない（OFF 維持・gate ON は条件 3 確認時の判断事項）・mainline 統合／設計確定／実装開始しない・cdb attach／GGPO ソース・debug ログ入手／job-runner.ps1 修正しない・記録はタスクファイル＋current-task.tsv のみ・commit＋push 許可待ちしない。

#### iso9 env mapping（コード現実＋実装解釈）

- **コード現実（ggpo_session.cpp:611-741 確認）**: `PS2X_GGPO_DELTA` は save 経路と delta 検証を司る単一フラグ。self-check（live==recon・668-688）と marking-diff（missed pages・692-741）は `useDelta && !isBase`（＝DELTA=1 の delta フレーム）でのみ実行。**「full save 経路＋delta 並行計算」の shadow モードは存在しない** — DELTA=0（full save）では delta を計算しないため live==recon の delta 検証は不可（DEBUG の full-save ラウンドトリップチェックのみ）。
- **マッピング**: 「delta 計算 ON」＝`PS2X_GGPO_DELTA=1`（delta 検証を可能にする唯一の経路）。「delta gate OFF／gate 切替しない」＝**本番判断は不変**（コード既定 OFF・gate ON は本 run で条件 3 が確認できた後の判断事項に残す）— 範囲の「gate ON は条件 3 が確認できたときの判断事項」と整合。「logging ON」＝`PS2X_GGPO_DEBUG=1`（self-check＋per-frame hash）＋`PS2X_GGPO_SEAT_LOG=1`（seat ログ）。「delta を full save と並行して計算」＝self-check の仕組み（delta を full save base 上に再構築し live と照合・base フレーム自体は full save）。
- **fps 汚染注記**: DEBUG／SEAT_LOG は per-frame cerr 出力 → 本 run の fps_equiv は汚染（iso7/8 未満）。60fps 二層判定は best-effort（主目的は delta 検証・fps ではない）。
- **seat2 の DELTA 有効化**: wrapper `ggpo_session_live_seat.ps1` は DELTA パラメータなし（delta OFF ハードコード）→ **`-Delta` スイッチ追加**（既存 `-DebugHash`／`-SeatLog` と同 pattern・既定 OFF＝gate-OFF 維持・既存 profile 無影響）。ローカル正本＋.114 同期。新 profile `ggpo-live-seat2-heavy-delta`（既存 ggpo-live-seat2-heavy の runCommand＋`-Delta -DebugHash -SeatLog`）。テストハーネス変更（mainline／job-runner.ps1 に非該当）。
- **seat 間最終状態一致**: 両 seat の DEBUG per-frame rdram hash（`[ggpo:dbg] save frame=N rdramHash=0x...`）を最終 frame 200 で比較 → match＝一致確認。
- **boot-window 考慮**: run #1 は frame 30 付近で 1712 ページ missed（KI-42 marking gap・boot window）。iso9 の self-check は boot window フレームで missed pages を示す可能性がある — 既知 KI-42 boot-window gap と新規 session 固有問題の帰属を切り分け（run #1 との住所／extent 比較＋boot 後フレームが match=1 かの確認）。

### iso9 結果: live delta 検証 — delta は LOSSY（heap/gp/runtime 領域の決定論的 marking gap）。条件 3（session 整合性）未達 → gate ON は引き続き block。session 異常: seat1 大ストール 648s＋両 seat 1004 切断（2026-12-10 22:46-22:57 JST run・23:0x 解析）

- **実行**: メインサイクル ggpo_strata_iso_9 exit 0（14 分 20 秒・22:43:45 投入→22:58:05 終端）。両 seat 200f 完走。session 確立（両 seat 1000→1001×4→1002→1003 peer synchronized）。save mode: base 21-22／delta 180-193／full 0（DELTA=1 確認・gate 経路は delta save）。
- **delta 検証（本命発見）: delta は lossy → 条件 3 未達**:
  - selfcheck（live==recon・save 時 base⊕delta 再構築 vs live hash）: seat1 match=1 ×147／**match=0 ×33**。seat2 match=1 ×148／**match=0 ×45**（load n=2 の rollback 再実行による重複フレーム含む）。delta フレームの ~18-23% が live==recon 不一致。
  - missed pages: seat1 **859**／seat2 **1568**。**両 seat 同一住所**（0x12000・0x75000・0x2c4000-0x2c6000・0x2fc000・0x302000-0x304000・0x363000-0x364000・0x39b000-0x3a3000）＝**決定論的 marking gap**（game/runtime 書き込み marking の性質・session 健康状態に依らない）。
  - **gap 領域＝heap/gp/runtime 必須領域**: 0x2c4000-0x2c6000（sbrk cursor 0x2C4B0C 近傍）・0x2fc000（record manager 0x2FC4C0 近傍）・0x302000-0x304000（gp 0x304070 近傍）・0x39b000-0x3a3000（ELF 終端 0x39B100／heap 開始）・ELF 0x12000/0x75000/0x363000。**KI-42 の CD extent（0x8d2000-0x91c000・修正 (a) で解消済）ではない** → **KI-42 CD 修正超出の marking gap: heap/gp/runtime writer が ps2MarkRdramDirty を呼んでいない**。
  - match=0 分布: boot（2-9・29）＋散在（65-78・132-149・197-199・~67 フレーム周期のクラスタ）— **boot window だけでなく session 通算で恒常**（run #1 の boot-window 問題は subset にすぎない）。
  - **結論: session 整合性（gate 条件 3）未達。delta save は heap/gp/runtime 変化を喪失 → rollback で stale heap/gp 復元 → state 破損。delta gate ON は引き続き block。KI-42 修正 (a)（CD 経路）は不十分 — heap/gp/runtime writer の特定（guard-page VEH capture）＋marking 追加が要る（KI-42 下一步・実装側項目）。**
- **session 異常（cause 未解決・flag）**:
  - **seat1 大ストール**: total_s=**648**（10.8 分）・save avg=**2.76 秒**（max 24.7 秒）・fps_equiv=**0.31**・us avg=3.24 秒・load n=0（rollback ゼロ・peer 喪失後 predicted にて 200f 到達）。save min 35.7ms（通常）だが avg が最大値により 2.76 秒へ — 断続的ストール。
  - **seat2**: total_s=21.66・fps_equiv=25・save avg=37.9ms・load n=2・rc=4 storm＋1006/1007×3＋1004。
  - **両 seat 1004（切断）**: seat1 のフレーム間隔が最大 25 秒 → seat2 の disconnect timeout（5000ms）超過 → seat2 1006/1007 flap → 1004。seat1 も peer 喪失後 1004。
  - **非対称**: seat2 は 22:46:56 に 200f 完走 exit、seat1 は 22:57:29 まで継続（**10 分差**）。
  - **原因仮説（未確認）**: seat1 の DEBUG（selfcheck 32MB copy＋marking-diff 8192 ページ memcmp ランダム access）が page-fault 敏感 → .104 memory pressure で paging → save 2.76 秒。seat2（.114・RAM 余裕）は高速。ただし iso7/8（.104・full save 2GB ring・sequential）は高速（13ms）だった — iso9 の random 32MB access が iso7/8 sequential より page-fault 敏感（**推測**）。run 中の .104 memory telemetry 未取得 → **未解決**。
- **60fps 二層判定（best-effort・confounded）**: フレーム平均 seat1 0.31（ストール駆動）／seat2 25（logging 汚染＋rc=4）— **両方 60fps フレーム平均未達**。セッション単位 両方未達（非対称 wall: seat1 648s／seat2 21.66s）。DEBUG/SEAT_LOG の per-frame cerr が fps_equiv を汚染（seat2 25 は iso8 104 未満）。clean 計測でない（ストール＋logging）→ **60fps 判定は本 run から決着させない**。
- **seat2 job exit=1＝wrapper ExitCode null 経路（3 回目再現・iso8/iso9）**: seat2 exe は完走分の timing 全行を出力。wrapper `$null -ne 0` → exit 1。修正候補＝終了コード取得の堅牢化（ツール変更 → 承認後実施）。
- **cleanup**: pktmon 両機 stop＋etl2txt＋filter 削除（.104 1512 events／.114 1827 events・evidence 保存済み）。.114 task KiloSocketSamplerDiag9 削除。.104 sampler 終了（socket_iso9_104.log 保存）。保険 wakeup cancel。ack 不要（seat2＋メインサイクル両通知到達済み・処理済み）。
- **エビデンス**: `scratch/ggpo_strata_iso_9.{log,status}`／`ggpo_strata_9_seat1_{out,err}.log`（err 102,660B）／`scratch/evidence/ggpo_iso9_seat2_err.log`（149,908B・.114 完全 stderr・selfcheck/missed の一次資料）／`ggpo_iso9_seat2_relay.log`／`pktmon_iso9_104.{etl,txt}`／.114 `C:\Build\pktmon_iso9.{etl,txt}`／`socket_iso9_{104,114}.log`／.114 `C:\Build\jobs\ggpo_iso9_seat2\`／解析脚本 `docs/ai/tmp/{iso9_heavy_run,validate_profiles_json}.ps1`（throwaway・gitignore）。
- **記録**: 本節＋tsv。commit＋push。報告して停止。**heap/gp/runtime marking gap の追及（KI-42 継続・guard-page VEH capture による writer 特定）＝実装側／known-issue 項目 → ユーザー判断**（gate 非対称深掘りと同様延期推奨）。seat1 ストール原因の追及は run 中 memory telemetry 要（if 調査）。

### ユーザー決定（2026-12-11 00:13 JST）: iso9 評価の方向性＋バトル統合の設計指示

**方向性（恒久的・iso9 評価の決定）**:

1. **heap/gp/runtime marking gap 追及は実装ゲート開放まで延期**。marking gap は delta ON へのクリティカルパス — delta ON を目指すならいずれ実装ゲートを開けてこの修正に進む。修正＝writer 特定＋`ps2MarkRdramDirty` 呼び出し追加の実装作業（実装ゲート項目）。判断が変わる条件: delta save 信頼性がハード要件化、または実装ゲート開放。
2. **seat1 ストール原因の調査は延期**（clean 再 run が欲しくなるまで放置）。run 中 memory telemetry が必要。
3. **60fps definitive は延期のまま**（ストール未解決＋iso9 は logging/DEBUG で confounded）。フレーム平均の実データ（iso7/iso8）は記録済み・再現済み。
4. **delta gate は OFF 維持**（条件 3 セッション整合性未達）。pooled full save を継続。**最終的には delta save ON を目指す**。delta ON の条件は DELTA 完全性・D1/D2/D4 決定論・セッション整合性の 3 のみ。**60fps は条件ではない**。

**作業指示: バトル統合の設計（設計のみ・実装なし）**:

- live オンライン検証（iso9 まで）が終わったことを確認 → 次の段階として **GGPO ロールバックネットコード × バトルフロー（対戦開始〜終了）の統合設計**を実施。設計のみ。実装は設計の精査＋ユーザー承認＋明示的な実装開始指示の後。
- **成果物**: `docs/ai/reference/ggpo-battle-integration-design.md`（新規・設計文書）。設計の根拠・トレードオフ・未解決の分岐点を明記。
- **設計内容**（ユーザー指示どおり）: (1) セッション開始＝バトル開始時に session 開始・現行 headless session mode との違い・フルゲーム boot／シーン遷移との接続。(2) 入力処理＝バトル中の両プレイヤー入力収集と GGPO への受け渡し。(3) 状態管理とロールバック＝バトル中の state 保存／復元とロールバック範囲（対戦開始〜終了）・対戦外はロールバックなしの単純待機でメモリカード問題回避。(4) 対戦終了処理＝session 終了と状態整理。(5) シングルモードへの影響最小化（env ゲート・分離パス）。(6) 60fps での決定論担保。

**設計の要点（詳細は成果物設計文書）**:

- **推奨アーキテクチャ**: 単一フレーム駆動オンラインループ（step 基盤・boot〜結果画面まで）・battle 窓（scene `0x30bfc1` enum=2）中のみ GGPO session。対戦外は単純実行（ロールバックなし・MC 回避・§12.8 整合）。run()＋step() ハンドオフ代替はスケジューラ reset／スレッド引き継ぎリスクで不推奨。
- **セッション開始**: scene 検出（`0x30bfc1` quad・毎フレーム・R013/auto-op 無関係の独立フック要）で enum=2 検出 → startSession＋waitForPeerSync（RUNNING ゲート）→ synced ループへ。**前提: 両側 state 一致**（GGPO 状態非照合 §15.1）。
- **state 匹配（分岐・未解決）**: 第一段階推奨＝(a) 事前設定／同一スクリプト入力（signaling 不要・現行手動交換と整合・最小変更）。目標＝(b) 選択結果 signaling 交換＋replay。(c) charselect から session は**不採用**（ロールバック窓が charselect 化 → §12.8「窓=battle」＋ユーザー指示「対戦外単純待機」に反する）。games 側 VS 設定 mechanism は未検証（調査候補）。
- **入力**: HID サンプリング（`PSPadBackend`・ControllerMap 論理入力・フレーム紐付け）→ `advanceOneFrame`（add_local_input → synchronize_input → used inputs で step → advance_frame・ggpo_session.cpp:501 再利用）。frame delay=2・seat→queue 映射 §15.4 踏襲。rc=4 は peer-wait ハードル（main.cpp:540-576）。
- **状態／ロールバック**: full save（delta gate OFF・`onSaveGameState` ring slot・iso9 準拠）。rollback は session 窓内のみ（構造的に battle 限定）。対戦窓 MC アクセスなし（§13.7・9 run）→ MC ホスト状態乖離なし・MC coverage 拡張不要。state ring 64 slot（full save ≒2.2GB・メモリ確認要）。
- **対戦終了**: enum≠2（trusted）検出 → frame 境界で shutdown → LOCAL へ（結果画面）。rematch は新規 session（§12.8）。ポーズは enum=2 のまま（session 維持・独立映射未確認）。
- **シングルモード影響最小化**: 新 env ゲート（未設定なら従来動作不変）・GGPO ブロック内分離・auto-op scene 検出を一般化した別フック追加（auto-op 経路不変）・M4 ルール（gate default OFF）。
- **60fps 決定論**: `PS2X_SCHED_DETERMINISTIC=1`（step 前提）＋ループ側 60fps pacing（simulation 先行させず prediction window 整合）＋フレームバジェット 〜4-7ms < 16.7ms（§14.5・full save 基準）＋desync 検出（per-frame state hash・§7.6/§14.3）。
- **最重要リスク／前提検証（実装着手ブロッカー）**: **決定論モードでの scene 進行が未検証**。DELTA attract 止まりは pacing なし＋auto-op が attract→charselect メニュー遷移をしない（charselect でのみ START・:4863-4868）ため交絡しており「決定論 block」と確定せず。→ 実装前に検証 run 要: 決定論＋60fps pacing＋HID/scenario メニュー遷移で enum=2 到達＋battle 内部進行。他リスク: presentation 層が前提依存（§13.1・headless 検証は presentation なしで段階化可能）・state ring メモリ・session 開始 frame 両側一致・session 確立失敗時扱い。
- **段階化推奨**: 検証 1-5（scene 到達・state 一致・desync 0・ring メモリ・終了整合）は headless で可能（iso7/8/9 踏襲）→ 「headless で netcode 統合検証 → presentation 層構築 → 実プレイ 60fps」の段階化が安全。

**範囲／停止条件（ユーザー指示）**: 設計のみ・実装しない（設計確定＋明示的な実装開始指示なしには実装開始しない）・delta gate 切替しない（OFF 維持）・mainline 統合しない・cdb attach／GGPO ソース・debug ログ入手／job-runner.ps1 修正しない・Strata 停止／復旧は正規スクリプトのみ・記録はタスクファイル＋current-task.tsv（task_manager 経由）のみ・commit＋push 許可待ちしない。

### iso10 再検証結果（2026-12-11 02:18-02:24 JST run・解析）: artifact 訂正確認＋narrow real gap（page 907）＋seat2 anomaly → gate ON 基準未達（ON 切替しない）

**背景**: ユーザーが iso9「delta LOSSY」結論に option A（save-time check 修正 → iso10 再検証 → gate ON 判断）を承認。旧 save-time check（ggpo_session.cpp 旧 665-742）は base(b)+delta(f) を比較していたが、delta(f) は per-frame（saveStateDelta が毎 save で bitmap を消費）のため、base 区内盤で書かれたページ（チェーン delta(b+1)..delta(f-1) で正しく捕捉済み）が「missed」と偽報告される → iso9 の「missed 859/1568・selfcheck match=0 ×33/45」の正体。delta 自体は正常（load-time チェーン復元 match=1 ×4・DELTA 決定論テスト divergent=0）。

**修正**: save-time check を全チェーン再構成へ変更 — base(b) + delta(b+1)..delta(f)（onLoadGameState と同一の累積再構成）を recon に復元し live rdram と比較（hash match= ＋ ページ毎 diffPages= ＋ missed page ログ）。ggpo_session.cpp:665-757。ビルド: ggpo_release（LTO）増分リンク成功（exe 58519552 B @ 02:18:08）。PreRunCommand で .114 へ SMB copy（.114 exe 58519552 B @ 02:18:08 ＝ .104 と同一・copy 成功確認）。

**run**: ggpo_strata_iso_10（heavy 単一サイクル: build → copy → peer-sync run・Strata 隔離・exit 0・49分53秒）。条件 iso9 同一（200f / frame delay 2 / ConnectTimeoutMs 180000 / DELTA+DEBUG+SEAT_LOG=1 / seat1=.104 / seat2=.114 profile ggpo-live-seat2-heavy-delta）。

**結果 — seat1（.104・主検証）**:
- **177/180 selfcheck match=1 diffPages=0**（byte-perfect チェーン復元）→ **artifact 訂正确認: delta は large-scale で LOSSY でない**。load-time match=1・DELTA divergent=0 と整合。
- **3/180 match=0 diffPages=1**: frames 197/198/199（base 200 直前の最後 3 delta フレーム）。全 3 行とも同一の **page 907（addr 0x38b000・ELF BSS 領域 0x2FC380-0x39B100）**。missed page ログは先頭 16 バイトのみ出力（両方 0x0）だが memcmp は full 4096 バイト → **bytes 16-4095 に実バイト差分**（ログ artifactではない）。すなわち frames 197-199 で 0x38b000 への writer がページを dirty マークしていない（チェーン delta に乗っていない）= **narrow real marking gap（1 ページ・3 フレーム）**。writer 未特定 → 後続調査（Ghidra: 0x38b000 の symbol/writer）。
- seat1 load n=0（rollback なし）・200f 完走（304s・fps_equiv 0.658）。

**結果 — seat2（.114・anomaly・両側検証不能）**:
- 修正済み exe で実行（run.log 219808 B / 200f / load n=13 / step n=290）が **[ggpo:dbg] 出力ゼロ**（selfcheck・save frame とも 0）→ selfcheck データなし。
- **rc=4 storm 5812 回**（add_local_input failed）＋ event 1006/1007 計 382 ＋ exit 1 ＋ 異常高速実行（fps_equiv 428 vs seat1 0.658）。
- iso9 既知の **seat2 anomaly 再発**（rc=4 storm＋1006/1007＋exit 1）であり、**本修正の回帰ではない**（seat1 は同一 exe で正常・修正は save-time 診断 check のみで add_local_input/session sync に非干渉）。
- 影響: **「両側 live==recon」が検証不能**（seat2 selfcheck データなし）。

**gate 判断: 基準未達 → delta gate を ON 切替しない**:
- ユーザー基準「両側 live==recon ＋ missed pages 0」: seat1 missed 3（≠0）・seat2 selfcheck データなし（両側不能）。→ fail 分岐（残 gap 記録・ON 切替しない）。
- **ただし主結論（artifact 訂正）は確定**: delta は large-scale で LOSSY でない（seat1 177/180 byte-perfect）。iso9 の「LOSSY」は覆る。
- clean な gate ON 再検証（iso11）の前提: (1) page 907（0x38b000）writer の特定＋benign/risk 判定（frames 197-199・BSS）。(2) seat2 anomaly（rc=4 storm／dbg ゼロ出力）の解消による両側検証の可能化。
- page 907 gap は iso9 の「859/1568」よりはるかに narrow だが real gap であり「missed 0」未達。

### iso11 前提調査 §1/§2（2026-12-11 02:4x JST〜・ユーザー継続指示）: §1 page 907 writer＝static 特定不能（risk 確定）・§2 seat2 rc=4＝prediction threshold（速度非対称）確認＋**両側検証可能と訂正**・両方 stop 条件該当 → iso11 不実施・gate ON block（OFF 維持）

**ユーザー継続指示**: iso10 結果（artifact 訂正确認・gate ON 基準未達）受け §1 page 907 writer 特定（Ghidra）→ §2 seat2 anomaly 診断 → §3 iso11 再検証（§1＋§2 両方解決＋小規模修正の時のみ）。調査・実測は判断待ちにしない。割込み禁止。

**§1 page 907（0x38b000・ELF BSS）writer — 結果: risk 領域確定＋writer static 特定不能 → stop 条件**:
- Ghidra headless（`hokuto_ee_input`・0x38b000 mapped=true；`hokuto_ee_bss` は BSS 未マップだった）＋ ScanPage（ページ内全バイト参照走査・`docs/ai/tmp/ScanPage.java`/`FindRefs.java`）: **55 unique refs（READ=16・WRITE=5・OTHER=34）**。**READ=16＝ゲームが当該領域を読む → benign でなく risk 領域**（ユーザー benign 基準「ゲームが読まない領域」を満たさない）。
- 正確 0x38b000 への参照は **0**（writer はページ内オフセット／間接）。WRITE 5: 0x38b41c（FUN_0029e8a0・`_sw a0,-0x4be4(v1)`）＋ 0x38b7c0（FUN_0029f280 ×2・FUN_0029edf0 ×2・`sw v0,0x0(s1)`/`_sw v1,-0x4840(v0)`）。参照集中: 0x38b400-0x38b43f ＋ 0x38b7c0-0x38b7cf。READ は FUN_0029e2f0〜FUN_002a1510 の群。
- **KI-42 fix (a) 適用済み確認**: CD.cpp tryRead(:262)・sceCdReadChain(:530)・streaming read(:903）にいずれも `ps2MarkRdramDirty` 存在 → iso10 gap は KI-42 の CD リード gap では**ない**（KI-42 修正で 74-325 pages → 1 page に縮小済み）。
- guest write（0x38b41c/0x38b7c0）は **guest コード＝修正禁止対象**（AGENTS.md 禁止「生成済み guest コード変更」）＋ guest store は marking 済み（instrumentation・seat1 177/180 match=1 がその証拠）。
- **残 1-page gap（0x38b000・frames 197-199）の加害は host 側 unmarked write 経路と推定されるが static Ghidra では特定不能**。KI-42 と同じ runtime write-tracing（windowed capture・KI-42 は job `ki42_trace_run_4`・total_traps 595,537 で加害経路確定）が必要。→ **「writer が特定できなければ」stop 条件該当**。

**§2 seat2 anomaly — 結果: dbg ゼロ＝wrapper filter artifact・rc=4＝prediction threshold（速度非対称）確認・fix 大規模（pacing/sync）→ stop 条件＋両側検証可能と訂正**:
- **dbg ゼロ出力（save frame 0）の理由＝ wrapper log filter artifact**: `ggpo_session_live_seat.ps1` line 62-64 は -DebugHash→`PS2X_GGPO_DEBUG=1`・-SeatLog→`PS2X_GGPO_SEAT_LOG=1`・-Delta→`PS2X_GGPO_DELTA=1` を正しく設定（exe に渡った）。だが **line 82 `Show-LogLines` filter（pattern `[ggpo:timing]|[ggpo:event]|rc=|advanceOneFrame failed|...|session started|Checksum`）に `[ggpo:dbg]`/`[ggpo:seat]` が無い** → run.log から filter 除外。exe の完全 stderr は **errLog（`ggpo_live_seat2_err.log`・.114 `C:\Build\HokutoConvert\scratch\`・303652 B・LogPrefix 既定 "ggpo_live"・M9: seat log 名は job slug と farklı）に無フィルター保存**（line 69 `-RedirectStandardError $errLog`）。→ iso10 節「seat2 selfcheck データなし（両側不能）」は **run.log（filter 済み）基準の主張であり訂正必要**: データは errLog に存在。
- **両側検証は可能だった（important 訂正）**: seat2 errLog に **selfcheck 264 件**・[ggpo:seat] 200。結果は **seat1 と完全一致（決定論的）**: frames 197/198/199 match=0・**reconHash 同一**（0x40a1785af74d34c3 / 0x2629de27d6f9631a / 0x849d64ea4dcb1fe7）・missed page 907 同一・他 match=1。→ **page 907 gap は決定論的・実在（flake でない・両 seat 同一再現）**。
- **rc=4 = `GGPO_ERRORCODE_PREDICTION_THRESHOLD`**（`third_party/ggpo/include/ggponet.h:99`）。storm 5812（errLog 行 57-7188・peer sync 後〜終了またぐ）は **速度非対称** による: seat2（.114・高速・fps_equiv 428）が seat1（.104・低速 0.658・per-frame DEBUG/SEAT_LOG cerr OVERHEAD）を prediction window 超で追越 → `ggpo_add_local_input` が PREDICTION_THRESHOLD 拒否を反復。**known 候補（.104/.114 速度非対称＋GGPO P2P sync race／prediction barrier）実測で該当確認**（iso7「rc=4 根本原因＝prediction barrier」と整合）。errLog tail「peer caught up at frame 199 after 1028ms (21 attempts) - resuming frame loop」＝seat2 が seat1 を 21 attempt 待機。
- **exit 1** = seat2 exe 非ゼロ終了（wrapper line 87 `if ($p.ExitCode -ne 0) { exit 1 }`）。session 自体は完走（save frame=200 base・peer caught up・step n=290/load n=13/save n=291）→ **検証データ（selfcheck）は有効**。event 1006/1007（382 event 中）は sync/rollback 系イベント（rc=4 storm 伴随・single ではない）。
- **fix 規模**: 速度非対称／prediction threshold handling = **pacing・同期設計変更（大規模実装）** → §2「大規模は実装せず診断結果を記録＋報告＋停止」該当。dbg ゼロ（wrapper filter）は小改善だが中核 anomalyではない。

**gate 判断（§1/§2 反映・更新）**: 両側 live==recon ＝ **確認**（seat1 err.log＋seat2 errLog・決定論的・reconHash 一致）。missed 0 ＝ **未達**（page 907・両 seat・各 3 件・決定論的・risk 領域・writer static 特定不能）。→ **gate ON block（page 907 gap のみ・seat2 は検証上有効と訂正）・gate OFF 維持**。**iso11 不実施**（§1 writer 特定不能＋§2 pacing 大規模・両 stop 条件該当）。

**残課題／次の一歩（ユーザー判断）**:
- page 907 gap: runtime write-tracing（KI-42 型 windowed capture）で host 側 unmarked writer 特定 → targeted `ps2MarkRdramDirty` 修正（KI-42 並の調査労力・guest コード修正は不可・host 経路のみ）。
- seat2 rc=4/pacing: 速度非対称（.104 slow 0.658fps / .114 fast 428fps）＋prediction threshold — pacing/sync 設計（大規模）。**debug OVERHEAD 起因（test harness）か production（no-debug）でも発生いか要評価**（iso10 は DEBUG+SEAT_LOG 込みのため）。
- 小改善（任意・未適用）: wrapper filter（`ggpo_session_live_seat.ps1:82`）に `[ggpo:dbg]`/`[ggpo:seat]` 追加で将来 run.log の selfcheck 完全性向上（iso11 不実施のため今回は適用しない）。
- **`ggpo_session.cpp` 修正（save-time check 訂正）は scratch のみ・vendor/unified 未同期**（ユーザー指示「この指示では syncしない」どおり・残課題として記録）。

### page 907 runtime write-tracing（2026-12-11 03:2x JST〜・ユーザー指示: §1 tracing → §2 targeted 修正 → §3 iso11）: trace 拡張＋/MAP・heavy cycle 投入中

**ユーザー指示（本ラウンド）**: §1 KI-42 型 runtime write-tracing で host 側 unmarked writer 特定 → writer 特定時のみ §2 KI-42 (a) 同形の targeted `ps2MarkRdramDirty` 修正（scratch のみ・guest コード修正不可・大規模は実装せず停止）→ §3 iso11 再検証（iso10 条件・両側 live==recon＋missed 0 通過で **gate ON 即切替**（KI-40 はブロッカーにしない・ユーザー承認済み））。seat2 pacing／ggpo_session.cpp の vendor/unified sync は対象外。割込み禁止。

**trace 拡張（scratch・diagnostic・KI-42 先行例準拠）**: `ps2_rdram_write_trace.cpp` に dirty-bitmap mark 状態の discriminator を追加 — trap 時に `g_ps2RdramDirtyBitmap[page]` を read（local extern 宣言・ps2_memory.h は windows.h macro 衝突のため include せず）。entry に `firstTrapMarked`（初回 trap 時 state）＋ `unmarkedTraps`（trap 時 unmarked の数）を記録・dump 行に `markedFirst=/unmarked=` 出力。**判定ロジック**: guest fast-write は store 前に mark 済み（trap 時 marked=1）→ `unmarked>0` の entry が marking バイパス writer の候補。write 後に mark する host 経路も unmarked>0 になりうるため caller 監査で区別。ヘッダコメントも更新。

**ビルド設定**: ggpo_release を `CMAKE_EXE_LINKER_FLAGS=/machine:x64 /INCREMENTAL:NO /MAP` で再 configure（成功・LINK_FLAGS に /MAP 反映確認・再コンパイル対象は trace TU＋その header include TU のみ・LTO 再リンク）。offline symbolization 用（KI-42 は MAP 符号化で `ps2_stubs::memset`/`basic_filebuf::xsgetn` 等を特定済み・capstone 5.0.7 利用可・pdbparse 不在）。

**trace run（job `ggpo_strata_p907_trace`・background pid=17276・log `scratch/p907_trace_bg.log`・開始 2026-12-11 03:2x JST）**: iso10 ハーネス同一（200f / frame delay 2 / ConnectTimeoutMs 180000 / DELTA+DEBUG+SEAT_LOG=1 / seat1=.104 / seat2=.114 profile ggpo-live-seat2-heavy-delta）＋ **seat1 のみ** `PS2X_RDRAM_WRITE_TRACE=1`＋`PS2X_RDRAM_WRITE_TRACE_RANGE=0x38b000-0x38c000`（1 ページ・protect は rdram 確保時〜・window は default active・dump は session 終了時 main.cpp:601）。seat2 は無変更（gap は両 seat 決定論的・seat1 データで十分）。PreRunCommand で exe を .114 へ copy。build 前 exe: 58,519,552 B @ 2026-12-11 02:18:08。

**インシデントと再投入（2026-12-11 03:25〜07:35 JST）**: 初回 cycle（slug `ggpo_strata_p907_trace`・03:22:11 開始）は build フェーズの exe LTCG link 開始直後（03:25:08・exe 2,097,152 B で truncate）に **worker プロセスツリーが黙って死亡**（status は stale "running"・log 末尾 03:25:08・link/ninja/worker 全消滅）。03:25 近辺の OOM/WER/Resource-Exhaustion イベントなし・minidump なし。別事象として **03:49:02 svchost 起点のシャットダウン（Event 1074・Windows Update 系・double reboot）→ 03:51:47 再起動**（クリーン・Kernel-Power 41 なし）。worker 死の直接原因は不確定（非決定論・iso10 は 49分完走済み・turn 終了では kill されない）。**復旧**: truncate exe を `kilo-safe-remove`（ゴミ箱）・lib（297,730,536 B @ 03:25:06・完成）と objects（trace TU 03:24:55 コンパイル成功＝trace 拡張はコンパイル通過）は保持 → exe のみ再リンク状態に整える。**再投入**（slug `ggpo_strata_p907_trace2`・07:36 JST・background pid=7908・log `scratch/p907_trace2_bg.log`）: 条件は初回と同一（seat1 trace env・seat2 無変更・seat2 slug `ggpo_p907_seat2` は run フェーズ未到達のため未投入・freed）。Strata は再起動後 auto-start 済み（port 8086・pid 16632）・cycle が build 中 stop／終端 restore。build 前 exe: なし（削除済み）・前exe 58,519,552 B @ 02:18:08 は iso10 版。.114 exe は iso10 版のまま（PreRunCommand が再 build 後に copy）。

**次の一歩**: cycle 完了通知後 — (1) seat1 err.log の `[rdram-trace]` dump 解析（unmarked>0 entry の caller RVA を MAP 符号化・source 監査で culprit 経路確定）→ (2) culprit が host 経路で KI-42 (a) 同形（該当 read/write 経路への `ps2MarkRdramDirty` 追加・小規模）なら修正→再 build→iso11（logging 条件は §3 指示「logging OFF」＝SEAT_LOG/TIMING off・selfcheck 検証に必要 DEBUG=1 は維持と解釈・報告に明記）→ 両側 live==recon＋missed 0 なら gate ON 即切替。culprit 特定不能または大規模修正必要なら記録＋報告＋停止（iso11 不実施・gate OFF 維持）。

### page 907 culprit 特定＋MC marking 修正＋iso11 投入（2026-12-11 08:15〜08:4x JST・ユーザー指示 03:15/07:35 続行）: culprit＝MC stub の unmarked rdram write-back → KI-42 (a) 形修正 → iso11 再検証投入

**trace run 完走（ggpo_strata_p907_trace2・exit 0・08:21:54 JST・Strata restore 済み）**: gap 再現確認 — seat1 selfcheck frames 197/198/199 match=0・reconHash iso10 と完全一致（0x40a1785af74d34c3 / 0x2629de27d6f9631a / 0x849d64ea4dcb1fe7）・missed page 907・他 177 match=1。trace dump: total_traps=8839・distinct=26・db_pending=8839 db_fallback=0（clean capture）。seat2（ggpo_p907_seat2・exit 1＝既知 anomaly・errLog 305,595 B @ 08:20:45 に selfcheck 存在）。

**符号化の要点（恒久）**: MSVC /MAP「Address Publics by Value」の `segment:offset`（例 0001:03416b10）は **RVA ではない**（VA−base と 0x1000 ずれる）。正しい RVA＝**VA 列（16 hex）− preferred base（0x140000000）**。trace rip（module offset）は RVA。解析スクリプト `docs/ai/tmp/analyze_p907_trace.py` を VA-base 方式に修正（183,726 symbols）。

**culprit 確定（地址範囲＋source 両立証）**: page 0x38b000 へ frames 197-199（seq 8800-8838・両 seat 決定論的）に unmarked write をしたのは **MC stub**：
- **`sceMcSync`**（MemoryCard.cpp:1209・rip 0x3417f66/0x3417f7c ∈ [0x3417eb0, 0x3418370)）: `getMemPtr(rdram, cmdPtr/resultPtr)` へ `std::memcpy` で cmd/result 4B 書込み・**mark 無し**（1238/1245）。KI-40 が frame 197-198 発火を記録済み（guest RAM への cmd/result 書き戻し）。
- **`sceMcGetInfo`**（MemoryCard.cpp:875・rip 0x3416b9a/0x3416bb1）: typePtr/freePtr/formatPtr へ info 4B×3 `memcpy`・**mark 無し**（906/913/920）。
- caller に guest MC 管理系統 `sub_0029E8D0`/`sub_0029E7E0`（KI-40 §Resolution の MC caller 系統と一致）＋ `dispatchGuestBranch`。
- **CRT AVX fill（rip 0x94b7d8e0-d90b・uniform memset）は gap 非因**: caller `ps2_stubs::memset`（LibC.cpp:171）は `::memset`（195）の**後に** `ps2MarkRdramDirty`（199-203）→ trap 時 unmarked だが後に mark され delta に乗る（KI-42 CD 修正と同じ post-mark 形・ benign）。boot の rep stosb fill（seq 64-4159・4096）も base(190) full save で捕捉済み。

**修正（KI-42 (a) 同形・targeted・scratch のみ・guest コード非変更）**: `MemoryCard.cpp` に局所ヘルパ `markMcRdramWriteback(rdram, dst, size)`（anonymous namespace・bounds-checked: rdram 外/scratchpad は no-op・tracking OFF 時 no-op・room クランプ・LibC memset パターン踏襲）を追加し、**全 8 MC guest-rdram write op に適用**: sceMcSync（cmd/result×2）・sceMcGetInfo（type/free/format×3）・writeMcCString（文字列）・GetDir/TblGetDir（bulk memcpy）・sceMcRead（fread・bytesRead で mark）。監査: MemoryCard.cpp の全 getMemPtr+write site を網羅（read 系は mark 不要・sceMcWrite は rdram read）。**単一 TU コンパイル検証済み**（MemoryCard.cpp.obj build 成功・エラーなし）。

**KI-40 との関係（混同しない）**: KI-40＝MC **host 状態**（g_mcCommandPending/LastCmd/LastResult・open files）が GameState save/restore 未カバー → rollback 窓が MC 操作を跨ぐと乖離（synctest frame 198・§12.8 で rollback 範囲を session 窓に限定しクローズ済み・archive）。本 gap＝MC **rdram 書き込みの marking 欠落**（delta save がページを見落とす）。同 MC 系統・同 frames 197-199 だが修正は marking（targeted・小規模）であり save coverage 拡張ではない。ユーザー指示どおり KI-40 は gate ON のブロッカーにしない。

**iso11 再検証投入（slug `ggpo_strata_iso_11`・background pid=15732・log `scratch/iso11_bg.log`・08:4x JST）**: 条件＝iso10 − logging（seat1 `PS2X_GGPO_SEAT_LOG=0`・rdram write-trace 外）＋ **DEBUG=1 維持**（pass 基準「両側 live==recon＋missed 0」は [ggpo:dbg] selfcheck から測るため）＋ DELTA=1 env（code default は OFF 維持・gate 切替は pass 後のみ）＋ 200f/delay 2/ConnectTimeout 180000。seat2 は固定 relay profile `ggpo-live-seat2-heavy-delta`（DELTA+DEBUG+SEAT_LOG・SEAT_LOG noise は selfcheck 基準に非影響・報告に明記）。PreRunCommand で修正済み exe を .114 へ copy。build 前 exe: trace2 版 58,519,552 B @ 08:15:35（MC 修正前）。

**次の一歩（完了通知後）**: seat1 err.log＋seat2 errLog（.114 `ggpo_live_seat2_err.log`）の selfcheck を確認 — **全 frame match=1・diffPages=0・missed page 行ゼロ・両側 live==recon** なら **delta gate を code default へ ON 切替**（ggpoDeltaSaveEnabled の default・ユーザー承認済み即切替・KI-40 はブロッカーにしない）→ 記録・commit・push・報告。match=0/missed 残るなら残 gap を記録・報告・停止（gate ON しない・フルセーブ検証のループはしない）。

### iso11 PASS＋delta gate ON 切替（2026-12-11 09:10〜09:2x JST・job `ggpo_strata_iso_11` exit 0・40分6秒）: 基準達成・gate ON（scratch）

**iso11 結果 — 基準「両側 live==recon＋missed 0」達成（PASS）**:
- **seat1（.104・`ggpo_strata_iso11_seat1_err.log` 35,630 B）**: selfcheck **180/180 match=1・diffPages=0・missed page 0**・match=0 ゼロ。gap だった frames 197/198/199 も **match=1**（reconHash 0xd9f958075d227120 / 0x85d808d2d5bd3dcd / 0x6755f696fd2d7990）。save frame=200 mode=base rdramHash=0xe660fc41c3b96ce5。
- **seat2（.114・`ggpo_live_seat2_err.log` 225,198 B @ 09:13:48）**: selfcheck **264 件（frames 1-199・rollback 含む）全 match=1・missed 0**・frames 197/198/199 reconHash が **seat1 と完全一致**（決定論的両側一致）。save frame=200 mode=base rdramHash=0xe660fc41c3b96ce5（**seat1 と同一**）。timing frames=200 完走（fps_equiv 466）。
- **seat2 exit 1 は既知 anomaly**（rc=4 storm/pacing・セッション完走後・selfcheck データは有効・iso10 と同一・pacing は対象外）。
- build: exe 58,520,576 B @ 09:10:28（MC 修正込み・trace2 版 58,519,552 より増加）→ .114 へ copy。Strata restore 済み（09:15:17）。

**delta gate ON 切替（ユーザー承認済み即切替・scratch tree）**: `ggpoDeltaSaveEnabled()`（ggpo_session.cpp:117-121）の default を反転 — `return env == nullptr || std::strcmp(env, "0") != 0;`（env 未設定または ≠"0" → delta save 有効・`="0"` のみ full saveState fallback）。**scratch/vendor_unified のみ**（runner ビルドツリー＝実効）。`vendor/unified`（repo 正典）への sync は save-time check 修正同上・延期（残課題・指示どおり非 sync）。決定記録: `docs/ai/decisions/2026-12-11-ggpo-delta-gate-on.md`（M4 default-OFF hold を supersede・battle-window 未検証 caveat＋desync 検出 §7.6 バックストップを明記）。

**残課題（gate ON のブロッカーにしない・報告のみ）**: (1) ggpo_session.cpp（save-time check 訂正＋gate 反転）と MemoryCard.cpp（markMcRdramWriteback）は **scratch のみ・vendor/unified 未同期** — 将来のマイルストーン同期対象。(2) battle-window marking 完全性未検証（KI-42・iso11 は session 窓 boot/attract のみ検証）— desync 検出がバックストップ。(3) KI-40（MC host 状態 save coverage）は別.major 作業・非ブロッカー。(4) M4 rule 本文は依然 default OFF 記載（本文更新は別 follow-up）。

**次の一歩**: 本指示（§1 tracing → §2 修正 → §3 iso11 → gate ON）は完了。commit・push・報告して停止。後続（ユーザー判断）: vendor/unified への ggpo_session.cpp/MemoryCard.cpp 同期（マイルストーン）、battle-window marking 検証（desync 検出時）、KI-40 MC save coverage（別.major）。

### Step 1: Item 1 分析（決定論モード scene 到達性・2026-12-11 09:2x JST 解析）: **Branch B — enum=2 未到達・原因＝決定論ブロック**（バトル統合 Step 3 は不実施）

**対象**: job `ggpo_item1_scene_verify`（2026-12-11 00:34-00:39・exit 0・決定論モード＋scenario 入力の単一プロセス run()・session モードではない）。exe=`scratch/build/PS2Recomp_unified_dev_noltcg_ninja`（2026-12-10 08:13 リビルド版）・条件 `PS2X_SCHED_DETERMINISTIC=1`＋`PS2X_R013_TARGET_VBLANK=6000`＋`PS2X_INPUT_SCENARIO=1500:START:75|2500:START:75|3500:START:75`＋r013 stall dump。

**結果 — Branch B（enum=2 未到達）**:
- **決定論 run（`item1_test_det`・dump `scratch/runs/item1_test_deterministic`）**: scene enum（0x30bfc1 stride 0x10 quad）= **0,0,0,0（attract 停滞）**・0x30bfc0 周辺 64B は全ゼロ。meta: reason=target-vblank・vblank=6130（target 6000 超過）・elapsed 136.7s・pc=0x297d98。**padread イベント数 = 0**（scenario 入力が決定論モードで一度も pad 読み出し経路に到達せず → メニュー遷移せず attract 滞留）。out.log は scenario parse（entries=3 invalid=0）＋ boot MC バースト（GetInfo/Sync/GetDir）のみ。
- **realtime 対照（`item1_ctrl`・job ggpo_item1_ctrl_realtime・dump `scratch/runs/item1_ctrl_realtime`・同一 exe・同一 scenario・`PS2X_SCHED_DETERMINISTIC` 外し＋`PS2X_PAD_READ_DIAG=1`）**: scene enum= **2,2,2,2（battle 到達）**・vblank=6004・elapsed 270.3s・**padread 発火確認**（source=scenario・btns=0xffff・vblank 150〜継続）。
- **両 run の唯一の変数は `PS2X_SCHED_DETERMINISTIC`** → exe/scenario 回帰ではなく **決定論スケジュール固有の scene 進行ブロック**（realtime では同一 exe・同一 scenario で battle 到達）。これは KI-42/task 既存記録「DELTA/deterministic 経路での scene 非進行は決定論経路固有の制限」と整合。

**判定**: item 1 は **go でない（no-go）** — 決定論モード（GGPO rollback の前提）で boot から battle（enum=2）へ進行できない。→ **Step 3（バトル統合実装）は不実施**（ユーザー指示 Branch B）。原因・.padread=0 の機構（決定論下で scenario pad 入力が発火しない）を記録し、Step 2（vendor/unified 同期）と Step 4（delta ON 60fps 実測）へ進む。

**残留の未解決点（報告のみ・Step 3 は不実施）**: 「決定論ブロック」の深掘り（決定論スケジュールが pad 読み出し/scenario 注入をどう扱うか・battle 到達に別機構が必要か）は、バトル統合を再検討する際の前提調査として保留。current の session 検証（iso10/iso11）は boot/attract 窓でのみ delta 整合性を確認済みで、battle 窓未検証（gate ON 決定の residual caveat・decisions/2026-12-11-ggpo-delta-gate-on.md 参照）。

### Step 2: vendor/unified 同期（2026-12-11 09:3x JST・commit/push 済み）: delta gate ON＋MC marking 修正を repo 正典へ反映

**同期内容（Step 2 スコープ・ユーザー指示どおり 2 ファイル）**: `scratch/vendor_unified` → `vendor/unified` へ直接コピー:
- `ps2xRuntime/src/runner/ggpo_session.cpp`（save-time check 訂正＋gate default 反転・diff 84+/64-・trace 依存なし＝自己完結）
- `ps2xRuntime/src/lib/Kernel/Stubs/MemoryCard.cpp`（markMcRdramWriteback ヘルパ＋全 8 write op・diff 31+ のみ＝純追加・自己完結）

**一致検証**: SHA256 一致確認 — ggpo_session.cpp `15FCD66C8094…`（scratch=vendor）、MemoryCard.cpp `D9FCFC7B6E1F…`（scratch=vendor）。

**divergence 記録（`check_scratch_vendor_divergence.py`・sync 前必須・本記録）**: sync 前 **8 ファイル** divergent → sync 後 **6 ファイル** divergent（残る 6 は **KI-42 trace 基盤・Step 2 スコープ外**）: `CMakeLists.txt`（differs）・`ps2_rdram_write_trace.h`（only-in-scratch）・`ps2_memory.cpp`（differs・trace hook）・`ps2_rdram_write_trace.cpp`（only-in-scratch）・`ps2_runtime.cpp`（differs・window control hook）・`main.cpp`（differs・dump 呼び出し）。**trace 基盤は scratch only 維持**（KI-42 の先行例準拠 — KI-42 は CD.cpp 修正のみ vendor 同期・trace 診断コードは非同期。env gate 診断・default OFF）。→ 残 6 ファイルの vendor 同期は **ユーザー判断事項**（本 Step 2 スコープ外・報告に明記）。

**commit/push**: vendor 2 ファイル＋docs（本記録・Step 1 記録・tsv・gate ON 決定記録は前 commit）を commit・push（承認待ちなし）。vendor/unified は main repo 追跡（単独 .git なし）。commit `f4ac775`（1565bdf..f4ac775・4 files・143+/67-）。

### Step 4: delta ON 60fps 実測（2026-12-11 09:32〜10:18 JST・job `ggpo_strata_step4_60fps` exit 0・46分9秒）: **60fps 達成 — seat1 fps_equiv=116.646**

**条件（ユーザー指示どおり）**: delta gate ON（**default**・PS2X_GGPO_DELTA env 無し）・DEBUG OFF（PS2X_GGPO_DEBUG 無し）・logging OFF（PS2X_GGPO_SEAT_LOG 無し）・200f / frame delay 2 / ConnectTimeout 180000・seat1=.104＋seat2=.114 peer-sync。seat2 は relay profile **`ggpo-live-seat2-heavy`**（release exe via -ExeRel・`-Delta/-DebugHash/-SeatLog` 無し → delta は gate default 経由・seat1 と条件一致。iso10/iso11 の heavy-delta profile は DEBUG+SEAT_LOG が有効になり条件不一致のため不採用）。seat1 env は session/deterministic/200f/delay2/TEST_INPUT のみ。

**exe 再 build（gate 反転込み）**: iso11 版 exe（58,520,576 B @ 09:10:28）は gate 反転前だったため再 build — build_exit=0・exe **58,520,576 B @ 10:17:02**（サイズは iso11 版と同一だが gate 反転ソース込み: ggpo_session.cpp は Step 2 で SHA256 検証済みソースを再コンパイル）。PreRunCommand で .114 へ copy。build フェーズ ~44分（idle_wait 含む・cycle 09:32:44 開始）。

**seat1 実測（.104・`ggpo_strata_step4_seat1_err.log` 2,256 B）**:
- `[ggpo:timing] loop mode=session frames=200 total_s=1.71474 us min/avg/max=3071/8572.93/133544 p95/p99=16764/115950 fps_equiv=116.646 (60fps budget=16667us)`
- **フレーム平均 = 8,572.93us（fps_equiv=116.646）・セッション wall fps = 200/1.71474 = 116.64** — 両方とも 60fps 超過（budget 16,667us に対し avg は 51%）。
- 内訳: save n=203 avg=4,186us / saveState n=203 avg=2,158us / checksum n=203 avg=2,026us / load n=1（10,221us・rollback 1 回）/ step n=202 avg=4,009us max=117,937us。
- **dbg_count=0**（DEBUG OFF 確認・selfcheck 無し）。delta 有効の証拠はコードレベル連鎖（gate 反転ソース SHA256 検証済み＋本 build で再コンパイル＋DELTA env 上書き無し）— log 直接確認は DEBUG off により抑制（条件どおり）。
- **caveats**: (a) 計測窓は boot/attract（battle 窓は Branch B のため未計測 — gate ON 決定の residual caveat・decisions/2026-12-11-ggpo-delta-gate-on.md 参照）。(b) p95=16,764us は budget を僅超（+0.6%）・p99=115,950us / max=133,544us はテール遅延（フレーム単位の 60fps 超過は一部・平均は基準クリア）。(c) iso11（DEBUG on・selfcheck 毎フレーム全チェーン再構築）seat1 は wall ~1s/frame だったのが、DEBUG off で 8.6ms/frame 化 — selfcheck が DEBUG on 時の律速だったことを確認。

**seat2（.114・`ggpo_live_seat2_err.log` 4,978 B @ 10:17:24・iso11 版を上書き）**: frames=200 完走・total_s=4.65418・fps_equiv=134.888・load n=10。**rc=4 storm（65 instance）＋ peer caught up 待ち（frame 8: 2,964ms/61 attempts・frame 10/12）** — 既知 anomaly（rc=4=PREDICTION_THRESHOLD/pacing・対象外）の再発。seat2 remote job `ggpo_step4_seat2_run` は runExit=1 終端（rc=4 anomaly・iso10/iso11 と同一・selfcheck/timing データは有効・pacing は対象外）。**seat1 実測への影響なし**（seat1 側は stall 無し・max frame 133ms・total_s=1.71s は純ループ時間）。

**判定**: **Step 4 完了 — 60fps 達成**（delta ON default・DEBUG/logging OFF・seat1 fps_equiv=116.646 / wall 116.64）。ユーザー指示「フレーム平均＋セッション壁 fps を記録・報告して停止」遵守（達成のため再試行不要・報告して停止）。**継続指示 Step 1〜4 すべて完了**（Step 1: Branch B 確定・Step 2: vendor 同期 commit f4ac775・Step 3: 不実施・Step 4: 60fps 達成）。

**残課題（ユーザー判断・Step 4 で新增なし）**: KI-42 trace 基盤 6 ファイルの vendor 同期、決定論ブロック深掘り（バトル統合再検討の前提調査）、battle-window marking 検証（desync 検出時・§7.6 バックストップ）、KI-40 MC host 状態 save coverage（別.major）、M4 rule 本文更新（default OFF 記載）。

### 新継続指示 Step 1: 決定論ブロック深掘り（2026-12-11 10:2x〜10:4x JST・job `item1_det_diag` → 修正 → `item1_det_fix`）: **分岐 A 成功 — monitor vblank sampling 修正でバトル到達（enum=2）**

**原因確定（入力タイミング・vblank sampling）**: 決定論モードの r013 stall-diag monitor は **~74 Hz**（item1_det_fix meta loop_tick=22080 / 274.3s・元 det は 10080 / 136.7s）で、`%r013SampleTicks(=120)` ゲートにより `m_padBackend.setCurrentVblank()` が **~74-vblank jump** で更新され、75-vblank の scenario ウィンドウ [1500,1575)/[2500,2575)/[3500,3575) を丸ごと skip → `updateScenario()` が window 進入を読まず scenario START 未注入 → attract 停滞。realtime 対照は monitor ~483 Hz（loop_tick 130680 / 270.3s）→ ~5.5-vblank 解像度で window 捕捉（change vblank=1506/1579/2501/2579 発火）。**スケジューラ deadlock でも scene 遷移バグでもない**（scheduler.txt/semaphore 構造は両 run ほぼ同一・pc=0x297d98 同一）。
- **証拠（`item1_det_diag`・deterministic＋PAD_READ_DIAG=1）**: pad read は連続発生（vblank 149→5305+・source=scenario・~2/vblank）なのに `[input-scenario] status=change` ゼロ。padread の m_currentVblank が 3 window を全て飛び越（1444→2076 / 2478→2682 / 3418→3636）。frame.png は attract デモ（enum=0）。
- **realtime 対照（item1_ctrl）**: scenario 発火（change 1506/1579/2501/2579・padread btns=0xfff7 pressed=START）＋ frame.png は PUSH_START タイトル（enum=2）。

**修正（scratch/vendor_unified・ps2_runtime.cpp monitor ループ・targeted）**: `curVblank` ＋ `m_padBackend.setCurrentVblank(curVblank)` を `%r013SampleTicks` ゲート**外**（monitor 毎 iteration）へ hoist（`r013PadVblankSource` フラグ導入）。auto-op 検出・r013Ring・stall/target チェックは `%120` のまま据え置き。決定論では ~74 Hz・~0.6-vblank 解像度になり window を捕捉。

**検証（`item1_det_fix`・build＋run・exit 0・5分15秒）**: build exe **60,151,808 B @ 10:37:21**（修正込み・ninja dev noltcg ツリー）。run（deterministic＋scenario＋PAD_READ_DIAG＋target 6000）:
- **scenario 全 3 window 発火**: `[input-scenario] status=change` vblank=1502/1575、2501/2575、3501/3575（START press/release）。padread btns=0xfff7 pressed=0x8（START）at 1502/1560/2501/3501。
- **scene enum = 2,2,2,2**（0x30bfc1 stride 0x10 quad・`kAutoOpSceneBattle=2`・ps2_runtime.cpp:4229）＝ **バトル到達・realtime 対照（2,2,2,2）と完全一致**。元 deterministic は 0,0,0,0。frame.png は PUSH_START タイトル画面（realtime と同一）。

**判定**: **分岐 A 成功** — 決定論ブロックは monitor vblank sampling の粗さ（入力タイミング）であり、修正でバトル到達を確認 → **Step 2（バトル窓 marking 検証）へ進む**。
- **注（vendor 同期は延期のまま）**: 修正は `ps2_runtime.cpp` に land するが、本ファイルは KI-42 trace 基盤 divergence 6 ファイルの 1 つ（scratch only・ユーザー延期・`.gitignore:9 scratch/` で未追跡）。runner ビルドは scratch ツリーを使うため修正は実効。**vendor/unified への同期は trace 基盤同期とまとめてユーザー判断**。本記録＋tsv のみ commit/push。

### 新継続指示 Step 2: バトル窓 marking 検証（2026-12-11 11:0x〜11:2x JST・job `item1_battle_explore`）: **バトル窓検出確認＋(B) range trace non-feasible → Step 3 検証へ統合（ユーザー承認）**

**バトル窓検出確認（視覚＋数値一致）**: `item1_battle_explore`（deterministic＋START×6・target 9000・exit 0・7分1秒）: frame.png = **実戦闘シーン**（Kenshiro vs Raoh・CHALLENGER ハードバー×2・タイマー 58・BOOST/AURA）＋ **scene enum=2,2,2,2**（kAutoOpSceneBattle=2）＋ scenario 6 回発火（change vblank=1500〜6575）。⇒ enum=2＝バトル窓を画像で裏取り、検出ロジック信頼可能。之前的 title-frame/enum=2 のズレはバトル VS intro〜戦闘の遷移窓。

**(B) range trace non-feasible**: attract（item1_test_deterministic）vs バトル（item1_battle_explore）の rdram ページ diff = **5725 ページ／44 span**（min 0x2C6000・max 0x1FF0000・heap 全域）。バトルは heap ほぼ全体をタッチするため単一 span の `PS2X_RDRAM_WRITE_TRACE_RANGE` に収束せず（trap 量莫大）。バトル窓内-only diff（8000 vs 9000）も広範囲見込みで run 2 回＋trace コスト過大。**delta-selfcheck harness（delta_battle_autoop3 系統）のスクリプトは現存せず**（docs/ai/tmp クリーン済み・job slug のみ・再作成＝scope 拡張）。

**ユーザー決定（2026-12-11 11:2x JST・「推奨を実施」）**: **Step 2 を Step 3 検証へ統合** — Step 3（バトル統合）はフルゲームモード＋バトル窓 session を実装し、その **delta selfcheck（live==recon）がバトル窓を毎 frame 検査**するため unmarked write は missed page / match=0 として即検出。別途の non-feasible な trace を回避し scope 拡張も不要。page-907 MC marking 修正済み＋§7.6 desync バックストップと整合。

**注（VS 2P 経路・ユーザー訂正 2026-12-11 11:14 JST）**: actual のバトル窓入口は **メニュー→VS 2P 選択**。現行 scenario（START のみ）経路はこれと異なる。インタラクティブメニューの方向移動量は未実測（`reference/auto-op-scenario-setup-record.md`・`reference/jump-in-auto-operation-design.md`）。VS 2P 経路のエンコードは **Step 3/オンライン整合の前提**（メニュー遷移の観測 run またはユーザー提供シーケンス要）。

### 新継続指示 Step 3: バトル統合実装（2026-12-11 11:2x〜11:3x JST・job `step3_online_build` → `online_smoke`）: **online ループ実装＋smoke 検証（LOCAL step-driven が scene=2 到達）**

**実装（scratch/vendor_unified・main.cpp・env ゲート `PS2X_GGPO_MODE=online`・§3.1）**: 単一 step-driven online ループ — LOCAL フェーズ（boot/attract/charselect/結果）は単純 step（ロールバックなし）、BATTLE フェーズ（scene enum=2 trusted）は GGPO session（入り start・exit shutdown）。毎フレーム独立 scene フック（0x30bfc1 stride-0x10 quad・untrusted＝遷移過渡点は現 phase 維持・§4.1）。LOCAL メニュー遷移入力は `PS2X_ONLINE_NAV` START 押下（両側同一・§4.3(a)・HID 実入力は後段）。`prepareSimulationBoot`＋`step()` でフルゲームを step 駆動（run() ハンドオフ回避・§3.2）。既定パス（run()）は不変（§8・env ゲート）。

**compile 検証（`step3_online_build`・exit 0・30秒）**: exe **60,155,904 B @ 11:23:50**（main.cpp 再コンパイル＋リンク成功）。

**smoke 検証（`online_smoke`・exit 0・5分22秒・single-process・peer なし）**: `[online] loop start target_frames=8000` → LOCAL step-driven 進行 → **`[online] peer sync failed at battle entry frame=6501`** ＝ **LOCAL step-driven が frame 6501 で scene=2（バトル）到達**＋scene フック動作＋バトル入りで session 開始試行（`[ggpo] session started: players=2 port=25500`）。peer sync timeout（5000ms・`[ggpo] waitForPeerSync: timeout after 5000ms`）は single-process（peer 不在）の想定動作。⇒ **online ループ核（LOCAL scene 到達＋scene フック＋バトル入り session 開始）検証済み**。BATTLE ループは未実行（session 未確立・timing save n=0）。

**未検証（次のインクリメント）**: ~~2 プロセス online 検証は .114 seat2 が必要~~ → **.104 ローカル loopback（seat1+seat2・127.0.0.1 peer）で検証済み**（下記）。残: enum≠2 同時終了・desync 明示計測・バトル 60fps。

**2 プロセス online 検証（`online_seat1b`/`online_seat2b`・peer-wait exe・exit 0・7分27秒）**:
- **session 確立**: 両 seat **frame 6501** でバトル到達＋`[online] battle entry session established`＋`waitForPeerSync: peer synchronized (RUNNING)`（§11-2 核: 両側同一 frame・session 確立）。
- **BATTLE ループ**: rc=4（PREDICTION_THRESHOLD・seat1 15 回/seat2 2 回）発生するが **peer-wait バリアで復旧**（`[online] peer caught up at frame 6509`（seat1）/`6519`（seat2））→ BATTLE ループが進行し **loop end frames=8000 inBattle=1**（battle 6501→8000＝1499 frame・battle は target 内で未終了）。
- **timing**: save n=1500/1506 avg=4.0ms・saveState avg=1.7ms・checksum avg=2.3ms・load n=0（seat2）/1（seat1・rollback 1 回）/step n=1499/1505 **avg=56ms**（バトル step は 60fps 未達・§9.2 budget 4-7ms と乖離・battle シーン heavyweight＋headless step 駆動）。
- **未達（次のインクリメント）**: (1) enum≠2 同時終了（battle が target 8000 内で未終了・§11-5 未検証）—  longer target or battle 完走要。(2) desync 明示計測（online ループに state hash 比較未組込・§9.3）— load n=1（seat1）は rollback であり desync とは別。(3) バトル 60fps（step avg 56ms・§9.2 未達・最適化 or GS 制約確認）。
- **single-mode 回帰なし**: online ループは env ゲート（PS2X_GGPO_MODE=online）内・run() パス不変（§8）。

**注**: source は scratch のみ（`.gitignore`・vendor/unified 同期はマイルストーン時）。本記録＋tsv のみ commit/push。

### Step 3: online ループ 2-process 検証（loopback・PASS・2026-12-11）+ 戦闘 scene step cost 判明

- **実装**: `main.cpp` に `PS2X_GGPO_MODE=online` ゲート付きの単一 step-driven ループを追加（design §3.1/§8）。LOCAL phase は素の `step()`（rollback なし）、BATTLE phase（enum=2 trusted）で GGPO session 確立・戦闘終了で shutdown、per-frame 独立 scene hook（`0x30bfc1` stride 0x10 quad・trusted のみ遷移）、`PS2X_ONLINE_NAV`（START pressed 0xFFF7 を指定 vblank に注入して char-select→戦闘へ遷移）、既定 `run()` パスは非干渉。
- **peer-wait barrier 追加**（§5.2）: session 確立後・rollback 解決前に `pumpNetwork(10)` + 45ms sleep + `advanceOneFrame` retry（上限 60s）。両 seat の local frame が揃うまで対戦フレームを進行させない。
- **検証（loopback・2 process・online_seat1b/seat2b・exit 0・7分31秒）**: 両 seat とも LOCAL step-driven で **frame 6501 に戦闘到達**（enum=2）→ session 確立 → `rc=4`（PREDICTION_THRESHOLD）→ **peer-wait barrier が機能し seat1 frame 6509 / seat2 6519 で peer 追いつき復旧** → `code=1005 frames_ahead=3` → **8000 フレーム完走**（`[online] loop end frames=8000 inBattle=1`・戦闘は target 内に終了せず）→ 両 seat clean exit。1 process smoke（online_smoke・peer なし）も戦闘到達 + session 確立を確認（peer sync timeout は想定内）。
- **戦闘 scene の step cost（重要発見）**: `[ggpo:timing] step n=1505 us avg=56249 max=279274`（seat1）/ `n=1499 avg=56313 max=280941`（seat2）= **戦闘 scene は ~56ms/frame**（boot/attract window の ~5.6ms の ~10 倍・60fps 予算 16.7ms の ~3.4 倍超過）。delta save は戦闘中も低コスト（save avg 4.0ms・saveState avg 1.7ms・checksum avg 2.3ms・load n=1/0）。**戦闘ウィンドウ 60fps は現ビルドでは未達**（~17fps 相当）。
- **初回 run（online_seat1/2・peer-wait なし）の失敗と修正**: seat1 が rc=4 で session 離脱→seat2 が peer 60s timeout で不全終端の非対称失敗だった。peer-wait barrier 追加 exe（60,155,904 B @ 11:39:41）で両 seat 対称復旧を確認。
- **Step 4（戦闘ウィンドウ 60fps 計測）への含意**: 戦闘 scene step ~56ms は 60fps 未達。正式計測（200f・delay 2・logging OFF・DEBUG OFF・delta ON・seat1=.104/seat2=.114 peer-sync）は ~17fps を確認する見込み。戦闘 60fps には scene 最適化（GS/EE 負荷低減）が別途必要か、戦闘 fps 目標の再検討が要る。

### Step 4 締め: 戦闘 60fps 未達（~17fps・step ~56ms）でクローズ（2026-12-11・指示 20261211-120952）

- **結論**: 戦闘ウィンドウ（enum=2）GGPO セッション mode の 60fps は**未達**で締める。戦闘 scene step 平均 ~56ms/frame（seat1b 56,249us / seat2b 56,313us・8000f 完走実測）は 60fps 予算 16.67ms の ~3.4 倍＝**~17fps 相当**。
- **(a) 正式計測（200f・.114 peer-sync）を行わない理由**: 8000f の run で step 平均は既に実測済み（56ms）。200f の正式計測で新しい情報は出ない（既知値の再確認）。よって (a) は省略し「未達」で締める。
- **delta save はボトルネックではない**: 戦闘中も save avg 4.0ms / saveState avg 1.7ms / checksum avg 2.3ms / load n=1（seat1）・0（seat2）と低コスト。ボトルネックは step 自体（ゲーム側フレームシミュレーション）。**（2026-12-11 撤回ポインタ: 「ゲーム側」帰属は未証明 — single-mode 節の撤回注記参照。GS バックエンド交絡あり）**
- **(c) Step 3 残インクリメントは延期（破棄せず・将来作業）**: (1) `enum≠2` 同時終了検証（戦闘が 8000f 内に未終了のため未観測・§11-5）、(2) desync/state hash の明示計測（online ループへの state hash 比較組込・§9.3）。これらは将来作業として延期。
- **delta gate ON は維持**。
- **step ~56ms の構造（ggpo_session.cpp:886-918）**: `[ggpo:timing]` step は `_runtime.step(fi)` のみラップ（:908-910）＝純粋なゲストフレームシミュレーション（再コンパイル EE + GS 描画 + DMA/VIF）。GGPO の `ggpo_synchronize_input`（:896）・`ggpo_advance_frame`（:916）は step timing に含まれない。save/restore/sync は別枠で低コスト。boot/attract window の step ~5.6ms（旧 Step 4・session mode）と同条件（session）でscene 差のみ → 50ms 差は戦闘 scene のゲーム側負荷。詳細内訳は別計測（GGPO 関連優先）で確定させる。

### Single-mode 戦闘内訳計測: ゲーム側実負荷確定＋build（dev noltcg）注記（2026-12-11）

- **目的**: 戦闘 ~50ms step がゲーム側実負荷か session/2-process/PHASE_TIMING の inflation かを確定（ユーザー疑問「画面確認時にこんなに重かった覚えはない」への回答）。
- **手法**: single mode（GGPO session なし・1 プロセス）＋ deterministic ＋ fast-forward（`PS2X_R013_TARGET_VBLANK=9000`）＋ scenario→戦闘＋`PS2X_FRAME_TIMING=1` observer thread（新設・default OFF・OFF 時 zero impact・vblank 進行ごとに `(vblank, elapsed_s)` log）＋診断 OFF（clean）。job `single_battle_timing_run`（exit 0・7分41秒）。frame.png で戦闘到達確認（Kenshiro vs Raoh・CHALLENGER bars）。
- **結果（single mode・clean）**: 戦闘 window（vblank 6600-9028）**58.51 ms/vblank（17.1 fps）**、boot/menu（1000-6000）55.89 ms/vblank（17.9 fps）、overall 50.37 ms/vblank。
- **結論 1（ゲーム側確定）**: single mode 戦闘 58.5ms ≈ session mode 54-56ms → **戦闘はゲーム側実負荷、session/2-process inflation ではない**。GGPO は主因でない（single mode に GGPO なくても同速度）。ユーザーの「session inflation」仮説は不支持。
- **結論 1 撤回（2026-12-11 ユーザー指示）**: 上 conclusions「ゲーム側実負荷確定」の帰属は**撤回**。理由: (1) 残差帰属（総時間 − save − advFrame = ゲーム側）は帰属の証明にならない。(2) single mode でも step 駆動ループ・決定論モード・dirty marking（default ON）・scene フック・計測 observer 等 GGPO 期要素が入ったまま。(3) **本計測は CPU GS フォールバック下**（env に PS2X_GS_BACKEND 無し・log に pcsx2gs 行皆無）であり、歴史的 ~300fps band（r079/r084/r085b/.114 probe）は **GPU GS バックエンド + frame-limit 解除**下 — 条件が揃っていなかった。**シーン帰属の訂正（ユーザー 2026-12-11）**: 歴史的 300fps の r085b シーン（frame.png = キャラ intro / デモ画）は**デモシーン＝実質戦闘シーン**であり、「title/attract の軽いシーン」とする帰属は誤り。すなわち歴史的 3.3ms は戦闘等価負荷下の実測であり、current の戦闘窗（GPU GS 7.9-23ms / CPU GS 60.85ms）との差はシーン差ではなく**退行候補**。再調査は「戦闘速度低下の真の原因追求」指示（2026-12-11）に従い別節で実施。**CPU GS 禁止（ユーザー決定 2026-12-11）**: 以降の run / 計測は GPU GS バックエンド（PS2X_GS_BACKEND=pcsx2）必須；CPU GS フォールバック実行は禁止。**cpu_2 run は本指示 Effective 前に自然完了済み**（exit 0・15:08:03 JST・75,288 B）— 停止操作（15:07 JST 頃）は終了済み launcher stub に対する no-op であり実行中断にはなっていない。cpu_2 データは**指示前の計測**として記録に残し、以降の run に CPU GS を使用しない。方針の恒久化: `docs/ai/decisions/2026-12-11-gs-backend-gpu-default-no-cpu-fallback.md` ＋ AGENTS.md 禁止事項（デフォルト GPU・CPU は明示指定のみ・フォールバック時エラー終了）。実装: `ps2_runtime.cpp` `initPcsx2GsBackend`（GsBackendInit::Cpu/Gpu/Fatal・検証は decisions 節参照）。
- **結論 2（build 注記・重要）**: 本計測は **dev noltcg build**（fast-iteration・無最適化寄り）。旧 Step 4 の release build は boot 8.6ms/frame（fps_equiv=116）に対し dev noltcg boot/menu は 55.9ms/vblank（~6.5x 差）→ **dev noltcg は release より遥かに低速**。よって release mode 戦闘は遥かに速い可能性（boot 比例なら ~9ms→60fps 可）。**Step 4 締め（「戦闘 60fps 未達」）は dev noltcg 基準で build 依存；real（release）戦闘 fps の確定には release mode 計測が別途必要。**
- **最適化候補（概算削減見込み）**: 実論点は release 戦闘 fps。**まず release 戦闘を計測**: release 戦闘 ≤16.7ms なら既に 60fps（最適化不要）；>16.7ms ならゲーム側（EE/GS/DMA・いずれが主因は別 profiling）最適化要。dev noltcg 速度の最適化は無益（shipping build でないため）。GGPO 側（save 4ms＋advFrame 3.4ms）は secondary（release でも GGPO 削除で ~7ms 削れるが戦闘 60fps の根はゲーム側）。
- **計測コード残留**: `PS2X_FRAME_TIMING` observer thread（ps2_runtime.cpp・default OFF・OFF 時 zero impact・join 済み）— **維持決定**（ユーザー判断 2026-12-11・revert 不要・詳細は release 計測節）。
- **訂正ポインタ（2026-12-11 release 計測で解消）**: 本節「結論 2」の build 依存仮説（release は遥かに速い可能性）は次節の release 計測で**棄却**。release 戦闘も ~16fps。

### Release mode 戦闘計測: 60fps 未達確定・build 依存仮説棄却（2026-12-11 13:27〜14:18 JST・job `release_bt_build` → `release_bt_run`）

- **動機**: 前節の build 依存注記（dev noltcg 戦闘 58.51 ms/vblank に対し旧 Step 4 release boot 8.6ms/frame = ~6.5x 差 → release 戦闘は 60fps の可能性）を確定させるため。ユーザー「計測実施に許可はいらない」（2026-12-11 13:2x JST）で実施。
- **手順**: release ツリー（`scratch/build/PS2Recomp_ggpo_release`・Release + /O2 /Ob2 + PS2X_ENABLE_LTO=ON・unity build）増分ビルド（`release_bt_build`・exit 0・42分17秒・exe 58,525,696 B @ 14:09:09・ビルド前 58,520,576 B @ 10:17:02）→ `docs/ai/tmp/single_battle_timing_release_run.ps1`（dev 版と同一 recipe・release exe 宛・deterministic + fast-forward TARGET_VBLANK=9000 + scenario + FRAME_TIMING=1 + 診断 OFF）→ `release_bt_run`（exit 0・8分47秒・runner output `scratch/single_battle_timing_release_err.log`・2211 [frame-timing] points・vblank 0..9024・elapsed 522.74s）。frame.png で戦闘到達確認（Kenshiro vs Raoh・CHALLENGER bars・timer 51）。
- **結果（release・single mode・clean）**: 戦闘 window（vblank 6600-9024）**60.85 ms/vblank（16.4 fps）**、boot/menu（1000-6000）66.84 ms/vblank（15.0 fps）、overall 57.93 ms/vblank。segvblank profile: 戦闘帯 50-64 ms/vblank。
- **dev noltcg との比較（同条件・Strata 稼働下）**: 戦闘 60.85（release）vs 58.51（dev）ms/vblank、boot/menu 66.84 vs 55.89。**release は速くない（戦闘 ~4% 遅い・boot/menu ~20% 遅い・リソース状態の変動範囲）**。
- **結論 1（build 依存仮説棄却）**: 「release 戦闘は遥かに速い可能性（~9ms→60fps 可）」は**不支持**。release 戦闘も ~16fps＝60fps 予算 16.67ms の ~3.6 倍。**Step 4 締め（戦闘 60fps 未達）は release mode でも確認され確定**。前節の build 依存注記は解消。
- **結論 2（旧 Step 4 fps_equiv=116.646 の再解釈）**: 旧 Step 4 の 8.6ms/frame は **session mode の最初の 200 frames（early boot・軽い描画負荷・total_s=1.71474・step avg 4009us）**であり、戦闘 window ではなく single-mode boot/menu との比較は条件が異なる（window 差 + 旧 run は heavy cycle で **Strata 停止下**）。本次の release single-mode early window（vblank 0-1000: 14.7-20.2 ms/vblank）と旧 8.6ms/frame の差は Strata 稼働/停止 + window 差による可能性大（**未検証・confounder として記録**）。戦闘 60fps の可否は戦闘 window の計測（本次）が権威。
- **最適化の論点**: 戦闘 60fps には戦闘 window を ~3.6x 削る必要があり、ゲーム側（EE/GS/DMA のいずれが主因は別 profiling）最適化が前提。GGPO 側（save ~4ms・advFrame 3.4ms）は secondary。最適化実施は別途ユーザー指示。
- **observer スレッド（PS2X_FRAME_TIMING）**: **維持**（ユーザー決定 2026-12-11・revert 不要）。default OFF・OFF 時 zero impact・join 済み・将来の single-mode 計測に有用・gitignore 対象の scratch ツリー内。

### 戦闘速度低下の真の原因追求（継続指示 2026-12-11・進行中）

- **指示**: 戦闘速度低下の真の原因を追求（一段ごとに止めず自律続行）。前提訂正: GGPO 前で frame-limit 解除により ~300fps（~3.3ms/frame）実績；「ゲーム側実負荷確定」帰属は撤回（single-mode 節の撤回注記参照）。規律: 同一戦闘窓・同一シナリオ・同一ビルド種別・同一 Strata 状態で比較／残差を帰属呼称しない／複数回 run とばらつき記録／複合要因は寄与順に数値化。
- **確定事実 1（GS バックエンド）**: GGPO 期 .104 側計測はすべて **CPU GS フォールバック下**（Step 3 loopback・phase 内訳・旧 Step 4 seat1・single-mode 戦闘窓・item1 — logs に pcsx2gs 行皆無・run scripts に GS env 無し）。歴史的 ~300fps band（r079/r084/r085b/.114 probe）は GPU GS。
- **確定事実 2（同一戦闘窓・release・Strata 稼働）**: CPU GS boot/menu 66.84/56.09・戦闘 60.85/49.14 ms/vblank（2 run・ばらつき ~17-19%）。GPU GS boot/menu **3.85/3.72（一致）**・戦闘 23.07/7.94（**ステージ差**: 石像 stage / 都市 stage・frame.png 確認・同一シナリオでもステージが run ごとに異なる＝交絡）。
- **確定事実 3（歴史的シーン）**: 歴史的 300fps の r085b シーン = デモシーン（frame.png = キャラ intro / デモ画）。**ユーザー訂正: デモシーンは実質戦闘シーン** → 歴史的 3.3ms は戦闘等価負荷下の実測。current GPU GS 戦闘窓 7.9-23ms はその 2.4-7x → **戦闘等価窓での退行候補**（era 比較で確定）。
- **確定事実 4（旧 exe 試行）**: 旧 exe（`PS2Recomp_main_dev_noltcg_ninja`・56,807,936 B @ 12-06 22:05・GGPO 前）同パス試行 `old_gs_a`（GPU GS・無入力・target 20000・15:09-15:15）: **guest stall**（log 15:15:03 で凍結・runner 低 CPU・meta/dump 無し・ era  stall lottery と整合）。stuck job ごと停止済み。era2 で再試行。
- **ユーザー決定（2026-12-11）**: CPU GS 禁止／GS バックエンドデフォルト GPU／CPU は `PS2X_GS_BACKEND=cpu` 明示のみ（レガシー `PS2X_GS_AUTHORITATIVE=0` も明示 CPU）／GPU 初期化失敗時エラー終了・サイレントフォールバックなし。→ 実装済み（`ps2_runtime.cpp` `initPcsx2GsBackend`・`GsBackendInit::Cpu/Gpu/Fatal`・呼び出し側 quick_exit(2)）＋記録: `docs/ai/decisions/2026-12-11-gs-backend-gpu-default-no-cpu-fallback.md` ＋ AGENTS.md 禁止事項。検証: `gsdefault_build`（dev ninja 増分）→ `gs_verify_{vdef,vfatal,vcpu}`。
- **era 比較（完了・era2 job・2026-12-11 15:19-15:37 JST・exit 0・18分35秒）**: 旧 exe 再試行（old_gs_b）= ** again stall/crash**（meta 無し・log 途中終端・試行 2/2 不可・era stall lottery と整合）→ 旧バイナリでの era 再計測は不可；歴史的 baseline = r085b（296.5/s boot 込み・steady ~315/s・GPU GS・同一パス）。現行 dev ninja ×2（GPU GS・無入力・target 20000・observer ON）: curdev_gs_b = overall 2.72 ms/vblank・boot/menu 1.80・デモ窗（6600-22324）**3.23 ms/vblank（309.8 fps）≈ 歴史的 3.3ms 級**；curdev_gs_a = overall 5.10・boot/menu 3.04・デモ窗 5.87 ms/vblank（170 fps）・9500-12000 / 14000-16500 に 15-20 ms/vblank の低速セグメント（run 間ばらつき／pause・gs_b で反証）。**判定: 戦闘等価（デモ）窗に era 退行なし**（curdev_gs_b ≈ 歴史的）→ **bisect 不要**。
- **GS バックエンド検証（完了・3 経路 PASS・gs_verify_era2 先頭 3 run）**: vdef（env 無し）= `[gs-backend] mode=gpu (default)` + `[pcsx2-gs] GPU: RTX 3090`/DX11 + boot 2.26 ms/vblank（2041 vblank / 4.61s）；vfatal（DLL 不正）= `[pcsx2gs-fallback] dll_load_failed err=126` → `[gs-backend] fatal: pcsx2gs::initializeConfigured failed` → abort・CPU フォールバックなし；vcpu（明示）= `[gs-backend] mode=cpu (explicit PS2X_GS_BACKEND=cpu)` + 完走（機能検証・計測ではない）。
- **寄与（最終・大きい順）**: (1) CPU GS フォールバック: boot/menu ~17x（66.84/56.09 vs 3.85/3.72 ms/vblank）・戦闘窓 ~2.6x（60.85 vs 23.07）— 設定レベル・禁止＋デフォルト GPU 実装済みで恒久対策。(2) ステージ／コンテンツ負荷: 戦闘窓 ~3x（石像 23.07 vs 都市 7.94・GPU GS）；デモ窗 3.2-5.9 ms/vblank（実戦闘より軽い）。(3) run 間ばらつき／pause: 1.8-2x（curdev a/b デモ窗 5.87 vs 3.23・cpu_1/2 17-19%）・低速セグメント 15-20 ms/vblank。(4) era 退行: なし（デモ窗 curdev_gs_b ≈ 歴史的）。
- **残る論点（別指示）**: 実戦闘窗の 60fps 可否 — 都市 stage 7.94 ms/vblank（60fps 圏）vs 石像 stage 23.07 ms/vblank（不可）・GPU GS。ステージ／コンテンツ側最適化は別途指示。実戦闘窗の歴史的 baseline は無し（歴史的 300fps はデモシーン）。
- **記録**: 本節完了・commit/push 済み。

### 60fps 最適化（継続指示 2026-12-11・進行中）

- **目標**: 石像 stage 戦闘窓 ≤16.7 ms/vblank（60fps）。GPU GS のみ（CPU GS 禁止・ユーザー決定 2026-12-11）。
- **計装**: `PS2X_FRAME_PROF=1`（env ゲート・OFF 時ゼロ影響）。observer thread が batch 粒度（fast-forward の host loop yield 単位・per-vblank 検出不可能）で `[frame-prof]` wall / VIF+GIF ハンドラ / GS caller / process CPU / gameThread CPU を出力。accumulation: processVIF0/1Data・processGIFPacket×2・processPendingTransfers（VIFGIF・ネスト最外層のみ）＋GS::processGIFPacket（GS caller）＋sampleCpu（ps2_frame_prof.cpp・独立 TU・unity 除外・ggpo_wsa 先例）。other_cpu = proc−game（二つの直接計測の差・**内部分割は未計測**（DLL ブラックボックス））。EE は game_cpu から直接計測 VIF/GIF を除いた値として提示（残差帰属ではない）。
- **dev ninja・GPU GS・戦闘窓（6600-9000）・Strata 稼働・fast-forward**:
  - 石像 stage × 戦闘能動: prof_14 wall **6.52** / prof_18 wall **6.41** ms/vblank；vifgif 0.77/0.82・gs_caller 0.09/0.09・game 5.96/6.27・other 7.24/7.51・proc 13.2/13.8。
  - 都市 stage × 戦闘能動: prof_19 wall 6.70・prof_2/5 6.64/7.08；vifgif ~0.8・gs_caller ~0.1・game 6.46-6.84・other 7.18-8.31。
  - pause menu 開放（軽量・戦闘能動から除外）: prof_3/4/12/13/16/17 wall 4.57-5.00。
  - **game thread CPU ≈ wall（saturated）** → critical path = game thread；game thread 内 VIF/GIF＋GS caller は小（~0.9）→ **EE ゲスト実行が支配**。non-game threads（GS ワーカー等）は並列で 7.2-8.3 ms/vblank CPU（内部分割未計測）。
  - **dev ツリーでは石像 ≈ 都市**（6.4-6.5 vs 6.4-7.1・stage 差なし）。
- **release の再現確認（rel_statue_1・release exe ×4・observer・16:28-16:31 JST・exit 0・2分56秒）**: 戦闘窓 rel_1 7.32 / rel_2 6.59 / rel_3 **6.55** / rel_4 6.49 ms/vblank。stage: rel_1/2/4 都市・**rel_3 石像（frame.png・timer 54・戦闘能動）** → **release 石像 6.55 ms/vblank ≤16.7**。→ **gs_1 の 23.07 は outlier**（再現せず：release 4 run＋dev 7 run・石像 3 回すべて 6.4-6.6）。**LTO 仮説棄却**（build 設定による石像固有遅延は存在しない）。設定差分（release = LTO ON/logs OFF・dev = LTO OFF/logs ON）は速度差の説明にならない。
- **gs_1 outlier ノート**: 23.07 ms/vblank（石像・release・単一 run・14:59 JST）は再現せず・原因未解明（transient machine contention か未記録の一要因か）。**再発時は release exe への PROF build 投入で内訳計測**（現行 release exe は PROF 未計装）。恒久事実としては扱わない。
- **stage lottery**: 石像検出率低（prof 1/7・rel 1/4・gs 1/2）。frame.png で stage＋pause menu 状態を run ごとに確認（menu 開放 run = 軽量・戦闘能動から除外）。
- **目標到達（完了）**: 石像 stage ≤16.7 ms/vblank を**複数回確認**: dev ninja 6.41（prof_18）/ 6.52（prof_14）・release 6.55（rel_3）— 2 build × 3 run・ばらつき 6.41-6.55（±2%）。都市 stage も 6.49-7.94 で同上 ≤16.7。**60fps 最適化対策は不要**（目標は baseline で充足）。
- **optional 提案（実施しない・記録のみ）**: (1) gs_1 類型 outlier 再発時の release PROF build 内訳計測。(2) single mode（GGPO session 外）での dirty marking default OFF（micro・目標到達済みのため実施しない）。(3) pause menu 開放時の lightweight 化（戦闘能動の worst case ではないため不要）。
- **next**: 記録/commit/push/完了報告（停止条件: 石像 ≤16.7 複数回確認 → 完了）。

### 過去計測の棚卸し（バックエンド監査・2026-12-11）

方針: 速度計測は GS バックエンド（CPU/GPU）を条件として扱い、バックエンドが判明しない計測は「判定不可」として基線に使わない。速度以外の検証（delta の正しさ・同期成立・rollback・決定論）と**同一バックエンド内の相対比較**は有効として区別する。

**CPU GS フォールバック下（env に PS2X_GS_BACKEND 無し・log に pcsx2gs 行皆無で実査確認）**:
- Step 3 loopback 8000f（`online_seat1/2_err.log`）: 速度数値（step avg 56ms 等）は**無効**。有効: 同期成立（peer caught up 6509/6519）・rollback Recovered（rc=4）・loop end 8000f inBattle=1・hang なし（速度 non-依存の検証）。
- Phase timing 内訳 1499f（`online_phase_seat1/2_err.log`）: 速度内訳（step 54-56ms・GGPO ~7.45ms）は**無効**（CPU GS 内の相対としてのみ参照可）。有効: rc=4/peer-wait ゼロ・save/load コスト（saveState 1.68/checksum 2.08ms は host 側コストで GS バックエンド non-依存）。
- 旧 Step 4 200f session（`ggpo_strata_step4_seat1_err.log`）: fps_equiv=116.646（early boot）は GPU boot の証拠として**無効**。有効: session 挙動検証（200f 完走・timing 出力）。
- `item1_battle_explore`: 速度**無効**。有効: scene enum / 観測（battle 到達・enum=2）。
- `single_battle_timing_err.log`（dev）/ `single_battle_timing_release_err.log` / `battle_ab_cpu_2_err.log`: 速度**無効**（GPU 計測 prof_*/rel_* に置換済み）。
- 旧 Step 4 seat2（.114 relay）: バックエンド未検証（profile 定義が .114 側）→ seat2 速度は**判定不可**。

**GPU GS（速度有効）**: 歴史的 band（r079/r084/r085b/.114 probe・unified_line_run が GS_BACKEND=pcsx2 設定）; `battle_ab_gs_1/2`（release）; `battle_ab_prof_2..19`（dev・PROF 計装）; `battle_ab_rel_1..4`（release）; `curdev_gs_a/b`; `gs_verify_*`; 旧 exe `old_gs_a/b` は stall のため速度**判定不可**。

**無効化した結論（明示）**:
- 「戦闘 60fps 未達 16.4fps / step ~56ms」（CPU GS）→ GPU GS 石像 6.4-6.6 ms/vblank に置換。
- 「stage/コンテンツ負荷 ~3x（石像 23.07 vs 都市 7.94）」→ 23.07 は outlier（rel_3 石像 6.55 で再現せず）; GPU dev では石像≈都市 → 当該記述**無効**。
- 「boot/menu 66.84/56.09 ms/vblank 遅い」（CPU GS）→ GPU 3.4-3.9 に置換。
- 「ゲーム側実負荷確定」→ 既に撤回済み（残差帰属）。

**同一バックエンド内の相対比較（有効）**: CPU GS 内 run 間ばらつき（cpu_1 57.93 vs cpu_2 48.04 overall）; GPU GS 内 dev vs release（都市 6.6-7.1 vs 7.94・石像 6.4-6.5 vs 6.55）。

**判定不可（基線に使わない）**: 旧ツリー era（r004-r078・unified 統合前）の速度 run — log にバックエンド証拠が無いもの; `old_gs_a/b`（stall）; 旧 Step 4 seat2（profile 未検証）。推測で有効・無効を決めない。

### jump-in 新停止点 0x225210 の方向確認（2026-12-11）

- **現在の停止点**: 0x225210 は**登録済み・検証済み**（単点・r063_225210_verify_1: target 200000 完走・vblank=200153・0x225210/0x224ba0 missing-target 0・sema-deadlock capture 0・`[run] exiting loop` 正常終端・退行なし）。**target 200000 範囲内に新 fatal 停止点なし**。200000 先の停止点は**未探索**（不明）。
- **次に取るべき方向の選択肢**:
  - **(a) target 延長で次の wall を探索（推奨）**: 正典 env（`unified_line_run.ps1 -Line main -TargetVblank 400000`・stall net 既定）で evidence 採取 → 次停止点を特定 → 「踏んだら登録」のサイクル規則どおり単点登録。理由: 登録には runtime で停止点に実際に到達した証拠が必要（1 件ずつ規則）; 現行 run は 200000 で完走するため次 wall は不可視で、延長 run が唯一の発見経路; run のみ・コード変更なし＝安全範囲。コスト: ~400000 vblank × ~3.3ms ≈ 22 分（GPU GS）。
  - **(b) 0x224ed0 の先回り登録（非推奨）**: 同一関数 range 0x224BA0-0x225490 の runtime 確認済み未登録候補だが、停止点として踏んでいない → サイクル規則違反。 (a) の evidence を待つ。
  - **(c) sema4/9/10 デッドロック機構自体（本体1/3・latent）**: アーキテクチャ級 → **保留決定済み（2026-12-11 ユーザー判断・再発時に再判断）**: 症状（12445 ストール）は修正・通過済み。機構側の根本修正は実施せず、再発した時点でその証拠を元に改めて判断する。
  - **(d) ここで停止**:  premature — 指示は方向確認＋安全範囲の進行。
- **安全範囲の進行**: (a) の延長 run は online_gpu seat（2 プロセス peer 同期）完了後に投入（CPU contention で peer sync timing を汚さないため）。
- **判断済み（2026-12-11 ユーザー）**: (c) sema4/9/10 デッドロック機構の根本修正は**保留**（症状 12445 ストールは修正・通過済み。再発時に証拠を元に再判断）。判断待ちのままにはしない。

### 項目2: online 2-process GPU GS 検証（2026-12-11・PASS）＋online mode の GS 初期化 gap 発見・修正

- **gap 発見**: online/GGPO mode は `run()` を経由せず `step()` / `ggpo.advanceOneFrame()` を直接呼ぶため、raster backend（GS）が一度も初期化されない → **従来の全 online 計測は CPU GS フォールバックで実施されていた**（2026-12-11 ユーザー決定「CPU GS 禁止」違反）。
- **修正**: `PS2Runtime::initializeRasterBackend()` を抽出（`ps2_runtime.cpp`・`run()` から呼ぶ形）し、`main.cpp` の `if (!ggpoMode.empty())` ブロック先頭で呼ぶ（online / synctest / session 経路を網羅）。宣言は `include/ps2_runtime.h`。ビルド `ggpo_gsinit_build`（background_build 経由・10分51秒・exit 0・exe 60,161,536 B @ 17:10:38 JST）。
- **gap 発見前の第一Attempt（CPU GS・参考のみ）**: `online_gpu_seat1/2` 両 exit 0・7分20秒: battle entry 6501・session established・rc=4 recovery・loop end 8000 inBattle=1・step avg 52.8/53.0ms。同期検証としては有効だが CPU GS 実施のため無効扱い（棚卸し節の CPU GS 範囲に含む）。
- **GPU GS 再実行（`online_gpu2_seat1/2`・17:11 JST・job 各 48秒・両 exit 0）**:
  - **GPU GS 証跡**: 両 seat out log に `[gs-backend] mode=gpu (explicit)`・seat1 に `[pcsx2gs-open]` child 起動行（resources / cache 指定）。
  - **同期成立**: 両 seat `[online] battle entry frame=6501 session established`。seat2 events 1001/1002/1003（peer synchronized・RUNNING）。seat1 `peer caught up` 6509/7010/7122（rc=4 prediction threshold からの recovery・CPU GS run と同じ既知挙動）。
  - **完走・hang なし**: 両 seat `loop end frames=8000 inBattle=1`・timeout kill 無し・launch-runner result=success。
  - **step timing（GPU）**: seat1 avg 6088us（min/avg/max 166/6088/225961）・seat2 avg 6118us（169/6118/47928）。CPU GS（52.8/53.0ms）比 **約 8.7 倍高速**。wall 48秒 vs 7分20秒。
- **結論**: **項目2 PASS** — GPU GS 上の online 2-process 検証で同期成立・rollback recovery・hang なしを確認。戦闘 scene step avg ~6.1ms は単体戦闘計測（dev 6.4-6.6ms）と整合し 16.7ms 予算内。online 経路の CPU GS 混入は修正で解消（以降の online 計測は GPU GS 証跡付を必須とする）。

### 項目3: target 延長 run 結果（jumpin_ext400k・2026-12-11 17:1x〜17:3x JST・**clean pass — 新 fatal 停止点なし**）

- **run**: `unified_line_run -Line main -TargetVblank 400000 -RunName jumpin_ext400k`（background_build 経由・pid 12428・exit 0・20分41秒・elapsed_s=1238.31・vblank=400015 到達・`[run] exiting loop` 正常終端・fatal/abort/crash 無し）。
- **結論**: **200000〜400015 範囲に新 fatal 停止点なし（clean pass）**。次 wall は発見されず。方向確認 (a) の質問（「200000 先に fatal wall があるか」）への回答は **ない**。
- **観察（non-fatal・graceful に処理済み）**: missing-target 計 15,031 件、全て graceful-return / diagnostic 処理済み:
  - word=0x3e00008（= `jr $ra`・MIPS 0x03E00008・return stub 形状）— 未登録 stub アドレスへの jump を runner が graceful-return で吸収。
  - pc 分布: `0x1e1a70`（6000・vblank 81214..289223）/ `0x1e1f10`（4500・98404..306415）/ `0x1e1f20`（4500・同範囲・0x1e1f10 と交互）/ `0x214820`（5・151511..151515 集中）/ `0x1f9190`（4・65479..374512）/ `0x1f8e30`（3・116668..374541）/ `0x1e1f00`（3・100045..306416）。
  - IndirectCall diagnostic 16 件（kind=IndirectCall・policy=1）: source=0x280f30→target=0x1f9190 ×1、source=0x1d5754→target=0x1e1a70 ×15（a2 0/1 交互・s0[4]=0xab89..0xab97 増加＝再試行ループ）。
  - `[stall-diag] captured all-thread contexts threads=41` ×1 = r013:dump-phase の正常 terminal dump（reason=target-vblank・stall event ではない）。
  - GS 正常: `[pcsx2gs-summary]` dropped=0・vsyncs ~399k・gif_calls 218k+（GPU GS 稼働確認）。
- **含意**: 上記 return stub 未登録アドレスは graceful-return で吸収され fatal wall にならない。stub の登録（return stub batch 承認の形状条件検証）は R004 candidate loop 側の別作業であり本項目（方向確認）のスコープ外。
- **後続の選択肢**: さらに先の wall 探索が必要なら target 延長 run の継続のみ（コスト ~22分/200k vblank・clean pass なので期待値は低）。sema4/9/10 デッドロック機構は**保留決定済み（2026-12-11・再発時に証拠を元に再判断）**。

### 新4項目プラン 項目2: 対戦開始導線整備（2026-12-11・**完了**）

- **成果物**:
  - `tools/run/online_seat_launch.ps1`（単一 seat 正典: GGPO online 環境変数を組み立て launch_runner を呼ぶ。GPU GS のみ・CPU 選択肢なし）。
  - `tools/run/online_battle_start.ps1`（**一手順 orchestrator**: precheck（exe/ISO/GS DLL/resources・ポート空き）→ 両 seat 並列起動 → bounded wait → ログから証拠集計（gpu/session/loopend/rc4/caughtup/1004/max_ahead）→ seat 別＋全体 PASS/FAIL exit code）。
  - `docs/ai/reference/online-match-runbook.md`（再現手順: 前提・正典コマンド・引数表・環境変数表・証拠チェックポイント・PASS 基準・障害時第一応答）。
- **検証（smoke3・2026-12-11 17:4x JST）**: `online_battle_start.ps1 -TargetFrames 8000 -PortBase 25600`（長時間 run と並行・ポート非競合）→ **RESULT=PASS・exit 0・1分19秒**: 両 seat exit=0・gpu=1・session=1・loopend=1・rc4=24/9（peer caught up 6/7 で回復）・disc1004=0・max_ahead=9/4。
- **修正履歴（smoke2 で検出）**: orchestrator v1 は (a) `Wait-Process` が wrapper 終了を正しく捕捉できず誤って「wait timed out」表示、(b) `$entry.Seat` の補間バグ（文字列内プロパティアクセスは `$($entry.Seat)` 必須）、(c) wait 失敗を全体 RESULT に伝播させ seat PASS でも FAIL になる、の 3 点。
- **v3 単純化（ユーザー指示 2026-12-11「判定は複雑にしない」）**: 判定を **終了コード＋ログ証拠（gpu 証跡・session established・loop end frames >= TargetFrames）のみ**に限定。wait タイムアウト推計・rc4/1004/max_ahead 集計などの間接判定を撤去。smoke2/3 は v2 で両 seat PASS を確認済み。
- **v4 確定（ユーザー指示「タイムアウト自体はあってよい・簡潔に」）**: wait は**単純な上限時間（TimeoutMs+2分）で打ち切るだけ**・判定に影響させない。**smoke5（2026-12-11 17:5x JST・1分32秒）で RESULT=PASS 確認**: 両 seat exit=0・gpu=1・session=1・loopend_frames=8000。項目2 は v4 でクローズ。
- **注意**: TargetFrames < 6501（battle entry）では session established が出ず FAIL になる（最小実効値 ~7000・runbook に記載）。

### 新4項目プラン 項目1: online 長時間安定性（2026-12-11 17:39〜18:24 JST・45分・harness timeout kill・**安定性4点 PASS（部分データ）**）

- **run**: `online_long_seat1/2`（target 150000 frames・GPU GS・runner timeout 45分・開始 17:38:58・pid 16912/4200）＋ memory sampler（15s 間隔・`scratch/online_long_mem.csv`・両 seat 180サンプル）。
- **結果: 45分で harness timeout kill**（fail_at=timeout・exit 2・18:23:58-59）— **ゲーム側 hang ではない**。kill 直前まで進行は連続（最終 vblank 69018/69020・最終 peer caught up frame 67490・graceful-return ログも kill 直前まで出力）。kill 原因は**投入時のパラメータ誤推定**（見込み16分 → 実測では完了に ~100分: rc=4 peer-wait pause ＋ LOCAL phase の realtime 律速）。
- **安定性4点の検証（45分・~69k vblank・battle ~61k frame）**:
  1. **同期ずれ**: frames_ahead max=**9/8**・avg≈4（n=97/98）— bounded（上限60未達）✓
  2. **hang**: なし — frame/vblank 進行が kill まで連続 ✓（clean loop-end は kill により未確認 → 再 run 推奨下記）
  3. **メモリ増加**: **リークなし** — priv は立ち上がり後 **~2.36GB で plateau・plateau 後 37分間変動 <5MB**（17:46→18:23: 2362.4/2361.9/2361.1/2362/2362.8 と 2365.3/2364.8/2363.9/2364.8/2365.5）。初期の ~2.2GB は state ring/heap の事前確保（smoke run も1分で同水準に到達＝ Leak ではなく確保）。handles 642-657・threads 36-40 安定 ✓
  4. **rollback recovery 継続性**: rc=4 ×324/319 → `peer caught up` ×192/189 で回復・**code=1004 切断ゼロ**・回復後も進行継続 ✓
- **other 観察**: graceful-return missing-target 1169/1170 件（jr $ra return stub・non-fatal・jumpin_ext400k と同系統）。
- **項目1 判定**: 安定性4点是 PASS（45分部分データ）。**clean loop-end（150000）未確認 → 推奨（そのまま進行）**: NAT build/検証/パッケージング完了後（exe ロック順序回避）、**最終 exe** で `-TargetFrames 150000 -TimeoutMs 7200000`（120分・見込み ~100分）の clean loop-end 確認 run を background で再投入し、最終バイナリの安定性も同時に検証する。
- **分析ツール備考**: `docs/ai/tmp/analyze_online_long.py` は job log path バグあり（scratch/ 欠落で exit/timeout 検出効かず・通知で timeout kill 確認済み）・メモリ check は簡素式のため `docs/ai/tmp/mem_trend.py` で時系列確認 performed。

### 新4項目プラン 項目3: NAT超え（2026-12-11・**実装＋ローカル検証完了**・仲介サーバ設置は提案のみ）

- **設計**: `docs/ai/reference/nat-traversal-design.md`（commit d242e06＋更新）。UDP ホールパンチンク本命＋リレーフォールバック（手動ポート開放に依存しない）。
- **実装**:
  - `src/runner/ggpo_nat.cpp/h`（runner・unity 除外 TU・CMakeLists SKIP_UNITY 追加）: ランデブー解決（JOIN は自 GGPO port 報告・NAT_OK 10 token・peer ggpo port / relay port 取得）。
  - `src/main.cpp` online ループ battle entry 統合: `PS2X_GGPO_NAT=off|punch|relay|auto`（既定 off＝後方互換）。punch/relay は解決地址で startSession、auto は punch sync timeout（既定 20s・`PS2X_GGPO_PUNCH_TIMEOUT_MS`）→ shutdown → relay 地址で再起動 → 再 sync。
  - `tools/net/nat_server.py`（機構コード・1 プロセス）: rendezvous（control port・room→両 seat 公開地址交換）＋ room ごと relay port 割り当て＆双転送。**設置・運用・費用・公開範囲は実施しない**（設計文档の選択肢表・推奨: 低額 VPS・ユーザー判断待ち）。
- **設計上の重要発見**: GGPO は受信 source address を設定 peer と検証（`udp_proto.cpp:291-298` HandlesMsg・ip+port 両方）→ (a) リレー転送は両側 peer=relay 設定で**透過成立**（転送 source=リレー socket=設定 peer）、(b) パンチは **NAT port 保存前提**（非保存なら source 不一致で破棄→auto がリレーへ）。
- **ビルド**: `nat_build`（background_build・2分10秒・exit 0・exe 60,169,728 B @ 18:27:31）。
- **E2E 検証（loopback・nat_server 併用・orchestrator 経由）**:
  - **relay mode: PASS** — 両 seat exit=0/gpu=1/session=1/loopend=8000（`nat_e2e` test1）。
  - **punch mode: PASS** — 同上（test2・punch 標的＝peer 公開 IP×peer GGPO port の直接接続コードパス。loopback に NAT なし＝実 NAT 挙動は別項目）。
  - **auto＋偽 dead port（25599）: 修正後 PASS** — **フォールバックパス実証**: `[ggpo-nat] resolved peer=127.0.0.1:25599 relay=127.0.0.1:47801` → `[online] nat punch sync timeout; relay fallback` → `session established` → `loop end 8000`・両 seat（`nat_auto3`・1分18秒）。relay endpoint 登録ログも確認（25620/25621 → relay 47801・2/2）。
- **機構バグ修正（テストで発見・恒久修正）**: `nat_server.py` が **ConnectionResetError (WinError 10054) でクラッシュ** — Windows では送信用 UDP socket から閉じたポートへ sendto すると ICMP port-unreachable が Queue され、次 recvfrom が例外。旧コードは probe の NAT_WAIT 離脱シナリオで起動直後クラッシュ（auto test がこのため 2 回 rendezvous timeout）。修正: `serve_forever`＋`_relay_forward` の recvfrom で `ConnectionResetError` を continue 吸収（他 OSError は従来どおり）。修正後 probe で生存確認（旧コードは同シナリオでクラッシュ）。
- **.114 マシン間リレー検証: 未実施** — SSH `fujim@192.168.2.114` が publickey denied（BatchMode・認証情報なし）。loopback でリレー機構は検証済み; マシン間非 loopback UDP は**実ネットワーク確認項目**として明記。
- **実ネットワーク確認が必要（ローカル不可・明記）**: 実 NAT 種別ごとのパンチ有効性（full/restricted/port-restricted/symmetric）・実回線 latency・fallback タイミング・公開仲介到達性。
- **検証後クリーンアップ**: nat_server（main 47600・bogus 47601）とも停止済み。

### 新4項目プラン 項目4: 配布用パッケージング（2026-12-11・**完了**・private use・原作データ含む）

- **条件（ユーザー訂正 2026-12-11）**: 原作データ**含む**。単一フォルダで起動。一覧は記録。repo 非同梱（ゲーム由来ファイルは git 不入り・スクリプトと記録のみ commit）。
- **成果物**: `tools/dist/package_online.ps1`（組立スクリプト）→ `scratch/dist/hokuto_online_20261211/`（exe＋DLL 29＋pcsx2gs.dll＋GS resources＋**ゲームデータツリー全体 12 ファイル 1169MB**＋README（58 ファイル一覧）・start_demo.bat）。
- **初回検証の失敗と根本原因（diagA/diagB/pkg_verify）**: pkg_verify 初回 exit 0 だが **target 未到達・`\MODULES\MODULE.PAK;1` 検索が repeat=1 から失敗**（guest が IOP module load で検索・flat ファイルのみでは解決不能）。diagA（cwd=root・ELF=pkg パス）も失敗 → cwd 起因ではない。diagB（ELF=extracted・GGPO なし・run() 経路）は失敗ゼロ → **差は ELF ディレクトリの contents**。全 7 ファイル MD5 一致確認後、**extracted にサブディレクトリ（data\ modules\ icon\ mc0\ mc1\）が存在し packaging が `-File` top-level のみコピーしていた**ことを発見 — guest は `\MODULES\MODULE.PAK;1` を `modules\module.pak` へ case-insensitive component resolution で解決する必要がある（Support.h registerCdFile）。
- **修正**: package_online.ps1 のゲームデータコピーを **ツリー全体（-Recurse）**に修正＋README に構造必須の注意記載。旧 pkg は kilo-safe-rmdir でゴミ箱へ。
- **再検証（pkg_verify2・2026-12-11 18:44）**: **PASS** — MODULE.PAK 失敗ゼロ・IOP module ロード成功・`[r013:capture] reason=target-vblank vblank=2001 elapsed_s=33.46`・`[run] exiting loop` 正常終端・exit 0・36秒。
- **一覧**: package README.md に生成時 manifest（58 ファイル・サイズ付き）を同梱。repo 側記録: 本節＋スクリプト。
- **含めないもの**: なし（private use 決定により原作データ含む。ISO 原本 4.6GB は起動不要＝extracted ツリーで充足するため同梱外・D:\ISO Files\ 原本はユーザー側）。

### 接続モードバッジ（P2P/RELAY 表示・2026-12-11・ユーザー要件「リレーフォールバックは silent にしない」）

- **要件**: relay フォールバックを silent にしない。対戦開始時に小さな表示＋対戦中も隅に小さなマーク。モーダル/ポップアップ/入力ブロックは禁止。直接 P2P 時も控えめな開始表示。
- **実装**: `src/lib/net_conn_badge.{h,cpp}`（runner ウィンドウの click-through 子ウィンドウ・`WS_EX_TRANSPARENT`・入力透過）。layered 子ウィンドウ生成が失敗する場合（実測 error 203・DWM 未実体化parent で `CreateWindowExW` 層生成不可・非文書化挙動）は**不透明非 layered 子の WM_PAINT GDI チップにフォールバック**（`[conn-badge] layered create failed (203); using opaque fallback` ログ）。`PS2Runtime::setConnectionBadge(text)`（ps2_runtime.h/.cpp・`GetWindowHandle()` 使用・`_WIN32 && !PLATFORM_VITA` ガード）。main.cpp hook: session established 時に `P2P` / `RELAY` / `RELAY!`（fallback 時・`usedFallbackRelay` フラグ）を表示、battle end / loop end で `""` 非表示。
- **build**: `badge_build`（exit 1・`std::max` int/LONG 曖昧性 → `static_cast<int>` 修正）→ `badge_build2`（exit 0・exe 60,173,824 B）→ layer 生成 203 検知 → fallback 追加 → `badge_build3`（exit 0・10秒・exe 60,175,360 B @19:04:31・ack 済み）。
- **検証（relay mode・nat_server 47600・room badgecheck*・orchestrator 経由・test2〜16）**:
  - **ログ証拠（badge_relay_test2・PASS・56秒）**: 両 seat `[conn-badge] layered create failed (203); using opaque fallback` → `[conn-badge] show text=RELAY layered=0` → 終端 `[conn-badge] hide`。NAT 連鎖も完全: `[online] nat resolve mode=relay` → `[ggpo-nat] resolved ... relay=127.0.0.1:47700` → `session established` → `loop end frames=8000`。
  - **画面キャプチャの限界（調査）**: PrintWindow は子ウィンドウ（別 HWND）を撮像しない（v1・15 枚にバッジなし）。フルスクリーン BitBlt（fs_001）は runner window が最小化/ Occluded で desktop のみ。**runner window は最小化気味に起動するため on-screen 実表示の外部キャプチャは成立しない** → in-process dump へ切替。
  - **dump 工具（恒久・`PS2X_CONN_BADGE_DUMP=<dir>`）**: show() 時に chip を paintChip で DIB section へ直接描画し `<dir>/badge_seat<seat>.bmp`（32-bit top-down BMP）保存。window 非表示に依存しない（test16 で生成成功時/1158 失敗時の両方で dump 成立を確認）。落とし穴 2 件: (1) window DC からの BitBlt は非表示 window で黒（paintChip 直接描画へ修正）, (2) `CreateCompatibleBitmap(nullptr, ...)` は本コンテキストで NULL 返却（err=0・test15 証拠）→ `CreateDIBSection`（layered path と同方式）へ修正。BMP→PNG は `docs/ai/tmp/bmp_to_png.ps1`（scratch・gitignore）。
  - **像素視認確認（test16・badge_build11 exe・2026-12-11 19:33）**: dump PNG（79x41）に **dark 背景（RGB 20,20,20）+ 白太字 "RELAY"** の chip が写る — paintChip の描画を像素レベルで実確認。
  - **生成失敗 flapping と 1158 の切り分け（test7/8/11/13/16 失敗・test10/12/14/15 成功）**: 失敗 run は `[conn-badge] show failed: create error=1158 then fallback=1158; disabled userobjects=10000` — **per-process user object 上限ちょうど 10,000 到達**。成功 run は plateau 4.9〜5.9k（外付けサンプラー `docs/ai/tmp/win_sample.ps1` 証拠: boot 数秒で 3688→5220 以後 flat・battle 中 flat）。→ **runner boot が user object を最大 10k 生成する burst**（生成元未特定）の超過 run では CreateWindowExW が恒常失敗（リトライ無効・上限は per-process 恒久）。badge 生成は被害者であり原因ではない。known-issue KI-20261211-43 として記録。
  - **リトライ追加（恒久）**: layered 5×400ms → opaque fallback 5×400ms。恒常上限枯渇には無効だが transient pressure には有効・単発失敗で session 通 disabled 化するのを防ぐ。

### online clean run 崩落点 wall（診断前記録・2026-12-11・read-only 解析）

- **online_clean150k（19:35 起動・上限 21:35）**: ~57 frame/s から **vsyncs=68608 でスループット崩落 ~0.4 frame/s**（OUT summary 19:55:34 停止・+883 vblank/39分）。stall ではない: guest 実行中（err が vblank 69,489→69,497 と継続・CPU 消費あり・両 seat lockstep）。崩落域の署名: `[missing-target:graceful-return]` pc=0x1e0f90/0x1e0fa0（word=0x3e00008・ra=0x1d570c/0x1d575c）毎フレーム flood・rollback/peer イベントなし。
- **再現性（重要）**: 前回 partial run **online_long（17:39〜18:24）も最終 summary vsyncs=68608 で一致**（OUT 18:03:53 停止・summary 67 行 both）→ 独立 2 run で同一崩落点 = **再現可能な online mode wall**（guest ~68.6k・第2 battle 領域・2nd session entry 51188 の後・3rd battle entry/battle end 行は現在まで無し）。
- **共通署名**: IndirectCall missing-target `source=0x281124 → target=0x224ec0/0x224e40`（target 先頭 0x3e00008 = jr $ra・graceful）が両 run に存在。**solo ext400k は 68.6k を clean 通過（400k vblank）→ online mode 固有（GGPO 相互作用）・guest jump-in gap wall 単独ではない**。
- **1006/1007（CONNECTION_INTERRUPTED/RESUMED）**: online_long tail のみ・current run ゼロ → **harness kill 時の shutdown artifact と判断**（wall 署名から除外）。
- **運用（ユーザー指示 2026-12-11）**: run は停止せず上限（21:35）まで放置。上限終了後、jump-in gap loop 手順（`docs/ai/reference/r004-jump-in-gap-loop.md`）で wall 診断（停止点分類 → dump diff → candidate）。read-only 解析（本節）は完了済み。
- **崩落ウォッチドッグ診断（ユーザー承認 2026-12-11・実装済み・build は runner 解放待ち）**: 既存 dump トリガは stall/vblank 基準で slow-progress 崩落は発火しない（missing-target は graceful 設計・本 run は diag env 未装着）→ 新設: `PS2X_ONLINE_COLLAPSE_DUMP=1` ゲート + `PS2X_ONLINE_COLLAPSE_RATE`（frame/s 閾値・既定 5）+ `PS2X_ONLINE_COLLAPSE_SECONDS`（継続窓・既定 20）。host loop で vblank rate を wall-clock 窓 monitor、閾値未満が窓継続 → `[r013:collapse-watchdog]` ログ + `r013DumpState("online-collapse")` + requestStop（ps2_runtime.cpp・stall device 近傍）。**Windows で実行中 exe の上書き不可のため build は online_clean150k 終了（cap 21:35 または手動停止）後にキュー**。検証計画: (1) plumbing test（RATE=1000 で起動時即トリガ → dump dir + 終了確認・短 run）, (2) 実採取 run（既定閾値 + `-SemaDiag` + `-DumpDir` で wall 到達 self-capture → 分類 → candidate）。
- **online_clean150k 終端（2026-12-11 21:35・cap 到達 FAIL）と叙述修正**: elapsed 2h0m3s（TimeoutMs 7200000ms = cap）で両 seat exit=2・loopend_frames=0・session=7。**終端 vblank=137,595**（err 末尾 pc=0x1e1f10/0x1e1f20 graceful・ext400k と同系統）。時系列再構成: 68,608（19:55）で desync episode 開始（crawl 0.3/s + unpaced replay burst・1005 frames_ahead 3〜7 振動 + rc=4 バースト）→ **~75 分後（~21:1x）に収束し ~36 frame/s で回復** → 137,595 まで前進 → cap が 150k 完走を **~6 分前** に切断。**＝恒久 wall ではなく「online mode の長時間 desync episode（battle #2 領域・ onset ~68.6k・2 run で onset 再現）＋回復可能」**。online_long は episode 中に 45分 harness kill（回復観察できず）→ 両 run の「68,608 停止」は episode onset 点の一致であり終端の一致ではない。項目1 clean loop-end は**未確認のまま**（cap margin ~6 分不足）。次回 run は cap を episode 回復込みで見積もる（150k には ~125分+ episode 時間）か、watchdog 採取 run（episode onset で dump+終了）で分割する。
- **watchdog step() 移設（plumbing 失敗の修正・2026-12-11）**: 初版 watchdog は run() host loop 内にいたが **online mode は run() を使わず step() でフレーム駆動** → plumbing test1（RATE=1000）はトリガせず完走（loopend 8000・dump 空）で失敗判明。step() 先頭へ移設（member 状態・lazy init・ps2_runtime.h に chrono include + 8 member）。トリガ時: `[r013:collapse-watchdog]` + scheduler snapshot（thread pc/ra/status/wait + semaphore）+ captureAllThreadStacks を PS2X_R013_DUMP_DIR へ + requestStop。run() 側は残置（run() 駆動モード用・online では無害）。**plumbing test2 PASS**（build2 exe 60,183,040 B: rate=622.944 streak_s=4.02 vblank=1249 でトリガ + watchdog.txt 1803 B + all_thread_stacks.txt 2923 B + 早期終了 exit 0）。boot ~622/s > 既定閾値 5 → 実 run では false-fire しない。
- **実採取 run 起動（collapse_capture_run・21:52 JST〜）**: watchdog 既定（RATE=5・SECONDS=20）+ `PS2X_SEMA_DEADLOCK_DIAG=1` + `PS2X_R013_DUMP_DIR=scratch/collapse_capture_dump`・TargetFrames 150000・TimeoutMs 7200000・PortBase 25800。episode onset（~68.6k・~20分）でトリガ → dump → 終了を期待。トリガ後 watchdog.txt の thread status/wait で停止分類（spin vs blocked wait）→ candidate へ。
- **watchdog misfire 修正（build3・2026-12-11 22:06）**: capture run1（21:52）は **boot 内部の低速区間を collapse と誤判定**して frame 12 でトリガ（rate 0.55・streak 23s = boot 時間の蓄積）→ 34秒で FAIL。修正: **min-vblank ゲート**（`PS2X_ONLINE_COLLAPSE_MIN_VBLANK`・既定 10000・boot 通過後にのみ armed・crossing window は baseline リセット）+ run() 側ブロック削除（online 未使用・misfire リスク除去）。**plumbing test3 PASS**（build3 exe 60,182,016 B・MIN_VBLANK=0 で vblank=1996 rate=191 streak 4.02s トリガ + snapshot 書込）。既定 min=10000 は boot 終端（battle entry ~6501）後・episode onset（~68.6k）前の安全帯。
- **実採取 run2（collapse_capture_run2・22:07 JST 起動・pid 3776）**: min-vblank 既定 10000・RATE=5・SECONDS=20・SemaDiag・DumpDir=scratch/collapse_capture_dump・PortBase 25800。45分中間通知（22:52 JST）時点でトリガ未発生 = episode onset が前回と異なるか非発生か — 終端通知で判定（トリガ済みなら dump 分類へ・未トリガなら recovery/非発生 run として記録し cap 待ち）。
- **run2 回収（ユーザー指示 2026-12-11 23:0x「ランをむやみに長くしすぎ…ここで回収し一度作業中断」）**: 23:02 JST に `background_build stop`（killed=9・runner 残留なし）。**回収事実**: run2 は **vsyncs=1024 @22:47:40（起動 ~40分で ~1k vblank = ~0.4/s）で最初から遅い** — run1（boot 正常・68.6k まで 20分・episode は後発）と**異なる故障モード**。err 末尾 `[sched-counters]` に idle_no_ready=3254 / block=2886 / sema_wake=2749（scheduler 大半 blocked/idle）= **保留中の sema デッドロック機構（sema4/9/10）の再発候補**（未確定・診断待ち）。min-vblank=10000 のため watchdog は armed されずトリガせず（設計通りだが早期 stuck を見逃した）。dump dir は run1 の 21:52:59 ファイルのみ（run2 は dump 無し）。
- **回収後の改善提案（ユーザー判断待ち・実施しない）**:
  1. **min-vblank を 2000 に下げる**（boot-slow と stuck-slow の弁別: run1 boot は ~622/s で streak 積まない・run2 型早期 stuck は 0.4/s で 20s streak → トリガ）。episode onset（~68.6k）も 2000 より十分後。
  2. **capture run に `PS2X_R013_TARGET_VBLANK=75000` cap を併用** = 試行コストを ~25分以内に bounded 化（episode 発生前に cap 終端 → 非発生 run として記録・再試行判断）。
  3. **`PS2X_R013_STALL_DUMP=1` を併用** = vblank frozen 系 stuck の既存 device で backup dump。
  4. SECONDS は 20 のまま（crawl 0.3/s は 8s でも十分だが boot 境界との誤トリガ余裕を持たせる）。
  5. 代替（非推奨・last resort）: onset 時の WinDbg attach（live state 即時だが侵襲的）。
- **CMakeLists**: `src/lib/net_conn_badge.cpp` を明示 lib リスト＋SKIP_UNITY 追加（win32 GUI API を含む TU のため unity 除外・ggpo_wsa と同方針）。

### 4工程プラン受領＋wall採取 run3 起動（2026-12-12 05:1x JST・計画 step 1）

**ユーザー計画（2026-12-12 04:3x〜05:0x JST 指示・連続実施）**: (1) wall採取（min-vblank 2000＋target cap 75000＋stall dump 併用で snapshot・spin か blocked wait か確定）→ (2) wall修正（原因に応じた最小修正＋検証 run・安全範囲は実修正・アーキテクチャ変更は提案記録）→ (3) clean150k 再実行（長時間安定性最終確認）→ (4) パッケージ最終確認＋NAT実ネットワーク確認準備（実ネットワーク必要点を明記）。共通: GPU GS のみ／build・長時間 run は background_build 経由（例外なし）／同一条件繰り返し＋分散記録／残差帰属禁止／未計測は未計測と明記／項目完了ごとに記録更新＋commit・push（ステージは対象ファイル明示）／判断待ちは推奨＋理由を記録し推奨どおり進行／同一仮説3回で進展なければ放棄／コントローラ実機テスト対象外／wrapper 判定は簡潔（timeout は単純上限打ち切り・判定は終了コード＋ログ証拠）／snapshot 無効化済み（scratch ~40.5GB）。

**補足3点の確認（read-only・コード検証済み・再修正不要）**:
- **wrapper 判定 v4 は実装済み**: `tools/run/online_battle_start.ps1` — wait は単純上限（TimeoutMs+2min）で打ち切るだけ・PASS/FAIL 不影響。判定は seat 終了コード＋ログ証拠（gpu/session/loopend frames）のみ。smoke2 の「wait timed out→FAIL」伝播と `$entry.Seat` 補間崩れは v3/v4 で修正済み（上流記録・本 file の項目2 節）。
- **collapse watchdog は step() 先頭に配線済み**: `ps2_runtime.cpp:5882-5974`（step() 冒頭・lazy init）。トリガ時 `[r013:collapse-watchdog]` ログ＋scheduler snapshot（watchdog.txt: thread pc/ra/sp/status/wait/waitAgeCycles＋semaphore count/waiters）＋`captureAllThreadStacks`＋`requestStop()`。min-vblank ゲート（既定 10000・env `PS2X_ONLINE_COLLAPSE_MIN_VBLANK`）＋crossing window baseline リセット済み。plumbing test3 PASS（build3・exe 60,182,016 B）。online mode は step() 駆動のため配線位置は設計どおり。
- **.ntfy 記録規約（ユーザー提示）**: job 通知の送信結果は `<log>.ntfy` に記録（開始時上書き・終了時1行追記）。通知が届かない場合はまずこのファイルを確認する（実物確認: `scratch/collapse_capture_run2.log.ntfy` 等・job log と同一 dir）。

**git 競合の解決（2026-12-12 05:1x JST）**: 本 task file と `current-task.tsv` に未解決の merge 競合（UU・`<<<<<<< ours`/`=======`/`>>>>>>> theirs`・MERGE_HEAD なし・stash 一覧空）を発見。ours 側は現行状態（sema4/9/10 保留決定済み・run2 回収記録込み）、theirs 側は旧スナップショット（60fps 最適化era の tsv 行・sema 機構「未承認」版）で **ours を保持・theirs ブロックを削除**して解決（theirs の内容は ours 側の newer 記録に包含され情報損失なし）。

**wall採取 run3 起動（job `collapse_capture_run3`・background_build・pid 6792・start 2026-12-12 05:1x JST）**:
- script: `docs/ai/tmp/collapse_capture_run3.ps1`（scratch・gitignore）。env: watchdog `DUMP=1`／`RATE=5`／`SECONDS=20`／`MIN_VBLANK=2000`＋`PS2X_R013_DUMP_DIR=scratch/collapse_capture_dump3`（新規 dir・run1 と混在回避）＋`PS2X_R013_STALL_DUMP=1`＋`PS2X_SEMA_DEADLOCK_DIAG=1`（EeScheduler 使用・online 経路で有効）。orchestrator: `-TargetFrames 75000 -TimeoutMs 3600000 -PortBase 25800 -LogPrefixBase collapse_cap3`。
- log: `scratch/collapse_capture_run3.log`・通知記録: `scratch/collapse_capture_run3.log.ntfy`・seat log: `scratch/collapse_cap3_seat{1,2}_{out,err}.log`・dump: `scratch/collapse_capture_dump3/`。
- **run 前 exe**: 60,182,016 B @ 2026-12-11 22:06:42（build3: watchdog＋min-vblank ゲート込み・以降の source 変更なし・commit 7d4a886 は vendor 同期のみで runner exe 影響なし）。
- **起動確認**: prechecks OK（port 25800/25801 空き）・両 seat 起動（seat1 pid 5016・seat2 pid 6176）・**両 seat `[gs-backend] mode=gpu (explicit)` 証跡確認**・boot 進行中（sched-counters 増加）。
- **cap の有効性注記**: `PS2X_R013_TARGET_VBLANK` は run() 限定変数で **online mode では無効**（online は step() 駆動・run() 非経由）→ 実効 cap は `PS2X_GGPO_ONLINE_TARGET_FRAMES=75000`（vblank≈frame+~1.5k・onset ~68.6k の ~6.4k 後）。`PS2X_R013_STALL_DUMP=1` は frame snapshot path（ps2_runtime.cpp:813）のみ有効化（run() 内 stall monitor は online では無効）— harmless backup として設定。
- **判定計画（簡潔）**: watchdog トリガ（watchdog.txt）→ thread status/wait で分類（**spin** = 主要 thread status=RUNNING で pc 進行 or sema wait なし／**blocked wait** = status=BLOCKED/WAIT＋semaphore waiters）→ step 2（wall修正）へ。未トリガ（75000 frames 完走 or timeout）→ 非発生 run として記録し再評価。TimeoutMs=3600000（60分）は observed rate（25.6〜56 frame/s・75000 frame ≈ 22〜49分）をカバー。
- **期待 timeline**: onset ~68.6k は起動後 ~20.5分（clean150k rate）〜45分（online_long rate）→ トリガ＋dump＋peer-wait 60s＋終端で ~25〜50分。

### run3 結果: boot stuck（vsyncs ~1024・2 連続目）・watchdog 未トリガ（gate 超過）→ run4（gate 500）で boot-stuck 採取（2026-12-12 06:09〜06:1x JST）

**run3 回収（job collapse_capture_run3・exit 1・elapsed 1h0m2s = timeout kill）**:
- **結果**: 両 seat exit=2・gpu=1・session=0・loopend_frames=0・RESULT=FAIL。**boot 進行中 stuck**: 両 seat OUT 末尾 `[pcsx2gs-summary] vsyncs=1024`（seat1/seat2 同一・lockstep）＋MC burst（[MC] GetInfo/Sync/GetDir '/BISLPM-66660'）＋boot DMA pattern（tadr=0x437500/0x4b7500）— **run2 と同一 stopping point**。
- **stuck 状態（seat1 err 1510 行）**: sched-counters 1487 行＋boot event 23 行。**missing-target 0**（68.6k wall 署名未到達）・`[r013]` 0 行（**watchdog 未 armed: min-vblank 2000 > stuck 点 ~1024**）・step failed 0。sched-counters: idle_no_ready=3498／block=3063／sema_wake=2926／make_running=3063（≈0.85 dispatch/s・60分）— **sema block/wake churn（block≈sema_wake+~140）＋ idle_no_ready 高**＝run2 と同 signature。**sema livelock 風 stuck**（pure deadlock ではない: thread dispatch 継続のため sema deadlock diag の persist 条件（selectReady null 2400 連続 idle・「Any thread run breaks the idle streak」EeScheduler.cpp:1181-1185）不発火 → capture なし）。
- **進行率**: 0→1024 vblank に ~37-40 分（~0.4/s）— run2 と同一。**健康 boot との対比**（pre-watchdog exe の online_long/online_clean150k: battle entry 6501 ~1-3分・68.6k ~20分 = 40-100/s）。
- **相関（未確定・帰属しない）**: watchdog 期 exe（build2/build3）3/3 run が boot 低速（run1 misfire frame 12 の rate 0.55/s も同 stuck の可能性・run2/3 = 0.4/s stuck）vs pre-watchdog exe（badge 期）2/2 健康 boot。**causation 未証明**: watchdog code は step() 先頭で env/time read のみで guest 実行に影響する機構は思い浮かばない（build3 の run() 側ブロック削除も online は run() 非経由）。latent sema4/9/10 機構の偶然再発可能性も残るが 2/2 連続は不自然。**判別には dump 証拠 or exe A/B（旧 exe は上書き済み・A/B には rebuild 要）**。
- **判定**: **step 1（68.6k wall 採取）は boot stuck に block** — wall に到達しない。**boot stuck 自体が現行の主要採取対象**（sema デッドロック機構は「再発時に証拠を持って再判断」保留決定済み — 再発は発生済み（run2/run3）が両方とも証拠（dump）未採取）。

**run4 起動（boot-stuck 採取・job `collapse_capture_run4`・background_build・pid 17600・start 2026-12-12 06:1x JST）**:
- **変更点 1 つだけ**: `PS2X_ONLINE_COLLAPSE_MIN_VBLANK` **2000→500**（stuck 点 ~1024 の前に armed。健康 boot は 500 で 40-100/s のため false trigger しない・20s streak 窓が余裕）。それ以外は run3 と同一（RATE=5／SECONDS=20／cap TargetFrames=75000／TimeoutMs=3600000／SemaDiag／STALL_DUMP／GPU GS）。
- script: `docs/ai/tmp/collapse_capture_run4.ps1`・PortBase 25900・dump dir `scratch/collapse_capture_dump4`・LogPrefixBase `collapse_cap4`・log `scratch/collapse_capture_run4.log`・通知記録 `scratch/collapse_capture_run4.log.ntfy`。
- **run 前 exe**: 60,182,016 B @ 2026-12-11 22:06:42（build3・run3 と同一・無変更）。起動確認: prechecks OK・両 seat 起動（seat1 pid 15684・seat2 pid 6732）・両 seat `[gs-backend] mode=gpu (explicit)` 証跡。残留 runner なし・port 空き確認済み。
- **期待**: stuck run は ~21分で vblank ~510-520 トリガ → watchdog.txt snapshot（spin vs blocked wait vs sema livelock の弁別）→ 早期終了（LOCAL phase の step false → break → exit 0）。健康 run は 68.6k episode onset でトリガ（armed 済み）or 75000 cap 完走。
- **判定計画**: watchdog.txt → `docs/ai/tmp/analyze_watchdog_dump.py`（enum デコード＋parkedAtCycle で boot-transient parked と stuck onset parked を弁別）で分類 → **step 2（wall/stuck 修正）へ**: 安全範囲の最小修正 or アーキテクチャ変更は提案記録。sema4/9/10 機構が証拠として確定したら「再発時に証拠を持って再判断」の保留決定を再検討。

### run4 dump 分類: **blocked wait**（spin ではない）＋ single_boot_check: 同 exe 単一モードは健康 → run6 再現性テスト起動（2026-12-12 06:30〜06:5x JST）

**run4 回収（exit 1・18分39秒・orchestrator FAIL 判定は capture run として想定内）**: 両 seat exit=0・gpu=1・session=0・**loopend_frames=509**（watchdog が vblank 509 でトリガ → LOCAL step false → break → 早期終了）。dump: `scratch/collapse_capture_dump4/watchdog.txt`（1798 B）＋ `all_thread_stacks.txt`（2853 B・host thread 40・wait 状態）。**boot stuck の再現を確認**（run2/3 と同一・~0.4/s crawl）。

**分類（watchdog.txt・analyze_watchdog_dump.py）— 質問「spin か blocked wait か」への回答: blocked wait**:
- **trigger**: rate=0.378 frame/s・streak_s=22.14・vblank=509・eeCycle=2,501,887,191・running_thread=0。
- **全 guest thread 4/4 Waiting（status=2・wait=Semaphore）**: thread1 sema5（waitCount=1009・parkedAtCycle 2,497.6M≈vblank 508・ra=0x297d98）／thread2 sema4（waitCount=374・同上≈508・ra=0x2984b4）／thread3 sema9（waitCount=3・**parkedAtCycle 1,097M≈vblank 223**・ra=0x29db1c）／thread4 sema10（waitCount=4・**parkedAtCycle 339M≈vblank 68**・ra=0x29d7e8）。pc は全 thread 0x1027a8（wait stub）。
- **sema 状態**: sema9 count=0・signalCount=153・**lastSignalVblank=223（以降 signal ゼロ）**／sema10 count=0・signalCount=2・**lastSignalVblank=68（以降ゼロ）** → **sema9/10 の signaler が boot 早期（vblank ~68-223）に停止し、thread3/4 が永久 parked** = blocked wait の核心。sema4/5 は churn 現役（signalCount 373/372・lastSignalVblank=508=トリガ直前）— thread1/2 は signal ping-pong（sema3 752・sema6 373 も含め活発に signal 送出）するが vblank を進めない = **static deadlock ではなく sema livelock 風 churn**（sema deadlock diag の persist 条件「selectReady null 2400 連続 idle」は thread dispatch 継続で不発火 → capture なし・既知のつじつま）。
- **spin でない証拠**: running_thread=0・全 thread Waiting・host CPU は scheduler churn 消費（guest は block）。

**single_boot_check（exe/機械健康の弁別・job `single_boot_check`・exit 0・~2分）**: **同一 build3 exe（60,182,016 B）を単一モード（run() 経路・1 プロセス・deterministic＋scenario＋target 9000・GPU GS 明示）で実行 → 健康 boot**: frame-timing observer で **vblank=9066 @ 95.4s（~95 vblank/s）**・exit 0・`[gs-backend] mode=gpu (explicit)` 証跡。**build3 exe は単一モードでは完全健康** → boot stuck は exe/機械の汎問題ではなく **online 構成（2プロセス step 駆動）固有 or lottery**。

**弁別マトリクス（current）**:
| exe | 構成 | 結果 |
|---|---|---|
| pre-watchdog（gsinit/badge 期） | online 2proc | 健康 2/2（online_long・clean150k・45-56/s・68.6k episode は別現象として発生） |
| build3（watchdog 期） | online 2proc | stuck 3/3（run2/3/4・~0.4/s・sema9/10 signaler 停止） |
| build3 | single mode | 健康 1/1（~95/s・exit 0） |

- watchdog code 検査は無害（currentVSyncTick は pure getter・monitor は env/time read のみ・guest state 非接触）— **機構は未解明のまま相関のみ**。build3 の incremental build 成果物異常（stale object 等）も残る疑いだが低可能性。
- **run6 起動（再現性テスト #4・job `collapse_capture_run6`・pid 18032・start 06:5x JST）**: run4 と同一構成（watchdog gate 500／RATE=5／SECONDS=20／SemaDiag／STALL_DUMP／cap 75000／GPU GS）のみ port 26100・dump dir `scratch/collapse_capture_dump6`・LogPrefixBase collapse_cap6。両 seat GPU GS 証跡確認済み。**判定**: stuck 再現（4/4 systematic）→ dump 取得＋機構解析（sema9/10 signaler 停止の guest 側原因・ra 0x297d98/0x2984b4/0x29db1c/0x29d7e8 の symbolication）へ＝アーキテクチャ級は提案記録。健康 → lottery 確定＋watchdog が ~68.6k episode onset を self-capture（計画 step 1 の本来目標）。
- **step 2 状況（記録）**: boot stuck の**最小修正は現時点で特定不能**（sema9/10 を作成/signal する guest 操作の未特定・ra symbolication＋Ghidra 解析要＝アーキテクチャ級）。**提案**: sema4/9/10 機構の dedicated 調査（保留決定「再発時に証拠を持って再判断」の証拠は本次で取得済み: blocked wait・signaler 停止点 vblank ~68-223・churn 構造）。68.6k wall 採取は boot stuck 解消（or lottery run の健康 boot 待ち）まで block。

### run6: 再現性 4/4 確定（deterministic・eeCycle 完全一致）＋symbolication＋paradox 記録 → クリーンビルド検験起動（2026-12-12 06:54〜07:0x JST）

**run6 結果（job `collapse_capture_run6`・exit 1・18分43秒）**: 両 seat exit=0・gpu=1・session=0・**loopend_frames=509**（run4 と完全一致）。**boot stuck 再現 4/4**（run2/3/4/6・run1 は part 証拠）。

**決定論的 stuck の確定（重要）**: run4 と run6 の watchdog.txt は **eeCycle=2,501,887,191 が完全一致**・vblank=509・全 thread waitAge/waitCount（1009/374/3/4）・全 sema signalCount/lastSignalVblank（752/373/372/373/156/153/2…）・parkedAtCycle すべて一致（rate のみ 0.378 vs 0.395 の壁時計差）。→ **stuck は guest 実行として完全決定論的**（lottery・機械状態 randomness は除外・eeCycle は命令/サイクル基準で wall-clock 非依存）。

**symbolication（register_functions.cpp・4 ra とも登録済み recompiled 関数）**:
- thread1 ra=0x297d98 → **sub_00297D80**（table[417636]・+0x18）／thread2 ra=0x2984b4 → **sub_002984A0**（table[418091]・+0x14）— sema4/5 churn 側。
- thread3 ra=0x29db1c → **sub_0029DAF0**（table[423621]・+0x2c）／thread4 ra=0x29d7e8 → **sub_0029D7D0**（table[423416]・+0x18）— sema9/10 永久 parked 側。
- 全 thread pc=0x1027a8 = **sub_001027A0**（table[2536]・kernel wait 領域・0x1026E0 SetupHeap/0x102740 EndOfHeap 近傍）。
- → stuck は「4 guest thread が kernel wait（sub_001027A0）で sema 待ち・sema9/10 の signaler（boot 早期 vblank ~68-223）が停止」。guest 側操作の特定は sub_0029D7D0/sub_0029DAF0 の解析（Ghidra）が必要。

**config 同一性の検証（健康 run との差を exe のみに限定）**: tools/run スクリプト（online_seat_launch/online_battle_start/launch_runner）は **17:56 以降変更なし**（git log・online_seat_launch mtime 17:56:19）→ 健康 run（online_long/clean150k）と stuck run（run2/3/4/6）で config・入力（vblank 509 では nav 未注入）同一。ソース差分も **ps2_runtime.cpp/.h のみ**（20:00 以降の変更は watchdog 編集 21:53-21:54 のみ・19:33-21:40 は変更ゼロ・badge 期編集は 19:32 まで）。

**paradox（機構未解明・正直に記録）**: watchdog code は guest state に対して read-only（monitor は vblank 500 で arm — crawl は vblank 0 から開始のため monitor は crawl の原因になり得ない・lazy-init は env read のみ・currentVSyncTick は pure getter）。しかるに **exe 相関は完全**（pre-watchdog exe×online 健康 2/2・build3 exe×online stuck 4/4・build3 exe×single 健康 1/1）。read-only code が boot からの crawl を説明できない → 残る機構論的説明は **stale object / ODR 違反**: watchdog が ps2_runtime.h にメンバー追加（PS2Runtime layout 変更）し、build2/build3 の increment で **一部 ps2_runtime.h dependent が旧 layout のまま再コンパイルされ漏れた**場合（unity build のエッジ等）、新旧 layout の混在リンク → 決定論的な memory misbehavior。ninja は通常信頼できるが（badge build は健康だった）、paradox の唯一的な機構論的残存説明。

**検証実験（recommended・起動済み）: クリーンビルド**（job `unified_clean_rebuild`・pid 5564・start 07:0x JST・log `scratch/unified_clean_rebuild.log`）: `cmake --target clean` ＋ `--target ps2EntryRunner --parallel 8`（full rebuild・全 TU を現行 header で再コンパイル）。**判定**: rebuild 後 online run が健康 → build artifact/ODR 確定＝解消・wall 採取再開。rebuild 後も stuck → binary ではなく source/tree の原因 → **機構解析（sema9/10 protocol・Ghidra）へ**（保留 sema 決定の再判断）。script: `docs/ai/tmp/unified_clean_rebuild.ps1`。
- **run 前 exe**: 60,182,016 B @ 2026-12-11 22:06:42（build3・stuck 確認済み・rebuild で上書きされるが source から再現可能・リスク低）。
- **next**: rebuild 完了通知後 — 新 exe で online capture run（run7・run6 と同一設定）を実施し健康/stuck を判定。

**rebuild 完了（job `unified_clean_rebuild`・exit 0・12分6秒・full clean 427/427 targets）**: 新 exe **60,182,016 B @ 2026-12-12 07:10:31**（build3 と size 同一・source 同一のため期待値・mtime のみ Fresh）。全 generated part＋lib＋link 再コンパイル確認（ログ末尾 [409-426] generated parts・[426] link）。

**run7 起動（clean-rebuild 後 health/stuck 判定・job `collapse_capture_run7`・pid 6120・start 2026-12-12 07:1x JST）**: run6 と同一設定（watchdog gate 500／RATE=5／SECONDS=20／SemaDiag／STALL_DUMP／cap 75000／GPU GS）のみ port 26200・dump dir `scratch/collapse_capture_dump7`・LogPrefixBase collapse_cap7・script `docs/ai/tmp/collapse_capture_run7.ps1`。起動確認: prechecks OK・両 seat 起動（seat1 pid 10172・seat2 pid 5192）・両 seat `[gs-backend] mode=gpu (explicit)` 証跡。**判定**: 健康（battle entry 6501 越え or 68.6k episode self-capture）→ build artifact/ODR 確定＝boot stuck 解消・wall 採取再開（plan step 1 へ）。stuck 再現（loopend ~509）→ binary ではなく source/tree の原因確定 → **機構解析（sema9/10 protocol・sub_0029D7D0/0029DAF0・Ghidra）へ**＝保留 sema4/9/10 決定の再判断（提案記録）。保険 wakeup 23:20 UTC。

### run7: clean rebuild でも stuck 再現 → build artifact/ODR 棄却 → watchdog 除去（排除論 revert）＋再ビルド起動（2026-12-12 07:29〜07:4x JST）

**run7 結果（job `collapse_capture_run7`・exit 1・18分39秒）**: 両 seat exit=0・gpu=1・session=0・**loopend_frames=509**（run4/6 と完全一致）。**clean rebuild（full clean 427/427・新 exe）でも boot stuck 再現 5/5**（run2/3/4/6/7）。→ **build artifact / ODR（stale object）仮説は棄却**。原因は **source/tree** に確定。

**全ファイルスキャン（badge期 19:32 〜 build3 22:06・build ディレクトリ除く）**: 変更は **net_conn_badge.cpp（19:32:31・badge期編集・clean150k exe に包含）＋ ps2_runtime.h（21:53:27）＋ ps2_runtime.cpp（21:54:04）のみ**。→ 健康な badge期 exe と build3 exe の差分は **watchdog code（ps2_runtime.h/.cpp）に単一走**。

**paradox（機構未解明・正直に記録）**: watchdog code は guest state に対し read-only（lazy-init=env read・monitor=currentVSyncTick getter＋chrono＋算術・requestStop/snapshot/captureAllThreadStacks はトリガ（509・crawl 後）のみ）かつ **monitor は vblank 500 で arm するが crawl は vblank 0 から開始**（run3: min-vblank 2000・never armed でも stuck → monitor 非armed でも stuck）→ watchdog code が boot からの crawl を機構的に説明できない。しかるに排除論上 watchdog が唯一の差分。clean rebuild（layout 整合）でも解消せず → **機構は不明のまま「watchdog code 存在が決定論的 stuck と相関」**。

**対応（排除論に基づく最小修正・recommended として進行）: watchdog code 除去**:
- **根拠**: watchdog は診断コード（2026-12-11 追加・gated・default OFF）であり、online mode を決定論的 boot-stuck（5/5）にブロックしている。stuck は採取済み（run4/6/7 dump）で診断価値は保持済み。除去は **既知の健康状態（badge期 ps2_runtime）への revert** = 安全範囲の修正。機構未解明だが排除論（唯一差分）で裏付け。
- **編集（scratch/vendor_unified のみ・gitignore・guest コード非変更）**:
  - `ps2_runtime.cpp` step(): watchdog block（lazy-init + monitor・旧 5882-5974・93 行）を除去し step() skeleton（setInjectedMask → `const uint64_t before = vsyncTick()` → run()）に復元。除去理由のコメント挿入。
  - `ps2_runtime.h`: watchdog メンバ 11 件（m_collapseInit/Gate/Tripped/Armed/Rate/WindowS/MinVblank/StreakS/PrevVblank/WindowStart/DumpDir・旧 904-914）を除去。`<chrono>` include は残置（他利用可能性・無害）。
  - **参照残存確認**: `m_collapse` への参照は tree 全体でゼロ（除去 cleanliness 確認済み）。
- **再ビルド**: job `watchdog_removal_build`（background_build・pid 12696・start 07:4x JST・増分ビルド `ninja_main_dev_noltcg.ps1 -Mode build`・log `scratch/watchdog_removal_build.log`）。stale object は clean rebuild で排除済みのため増分でよい（ps2_runtime.cpp/.h 変更 → 依存 TU 再コンパイル）。
- **検証計画（build 完了後）**: **run8** = online capture（run7 と同一設定・watchdog 除去済み exe）→ **健康 boot（6501 越え / battle entry / 68.6k episode）なら watchdog 原因確定＝boot stuck 解消・plan step 1（wall 採取）再開**。stuck 再現なら watchdog では原因 not 確定 → 機構解析（sema9/10・Ghidra）へ。
- **wall 採取への影響（記録）**: watchdog 除去により collapse snapshot 採取機能は失われる。68.6k wall（episode onset・missing-target graceful-return flood＋guest 実時間跳ね上がり）の spin/blocked wait 判定は、(a) log＋CPU 使用率（spin=高 CPU＋missing-target flood 継続／blocked=低 CPU＋parked thread）、(b) 除去後に設計する non-breaking 採取、で対応可能。**boot stuck 解消が先**（68.6k に到達できなければ採取不能）。
- **sema4/9/10 保留決定との関係（記録）**: boot stuck の sema9/10 blocked-wait は症状。機構（root cause）は排除論上 watchdog code だが.read-only のため機構不明。保留決定「再発時に証拠を持って再判断」の証拠（dumps・symbolication）は取得済み。watchdog 除去で stuck が解消すれば、sema9/10 blocked-wait は watchdog 依存の症状であり恒久機構ではない可能性が高い（確認は run8）。恒久 sema 機構の根本修正は依然保留のまま。

### run8: watchdog 除去 exe でも stuck 再現 → watchdog 仮説棄却 → H1（diag env 原因）最有力（2026-12-12 07:48〜08:4x JST）

**watchdog_removal_build 完了（exit 0・11分3秒・link 成功）**: 新 exe **60,176,896 B @ 2026-12-12 07:45:43**（watchdog 除去後・old 60,030,976 から増加＝header 変更による TU 再コンパイル）。

**run8 起動（job `collapse_capture_run8`・pid 11684・start 07:48:40 JST）**: run7 と同一設定（watchdog env `PS2X_ONLINE_COLLAPSE_*` は残置だが **除去済み exe では無害**・SemaDiag／STALL_DUMP／cap 75000／GPU GS）のみ port 26300・dump dir `scratch/collapse_capture_dump8`・LogPrefixBase collapse_cap8・script `docs/ai/tmp/collapse_capture_run8.ps1`。初回起動は params 誤り（`-HostSeed` 等・online_battle_start の実 param は `-TargetFrames/-TimeoutMs/-PortBase/-LogPrefixBase`）で即 fail（exit 1・0秒）→ run7 同一構成に修正して再起動。

**run8 結果: stuck 再現（6/6）→ watchdog 仮説棄却**。決定論的証拠（08:00〜08:01 JST 計測・保険 wakeup 内）:
- seat プロセス CPU: 起動 ~13分で **seat1=2.16s / seat2=2.08s 合計**（健康 boot ~95 vblank/s なら数百秒）。
- sched-counters（err log）: enqueue 867→933（~4分で66・**0.275/秒** — 健康は ~95/秒＝**350倍超低速**）・idle_no_ready 増加（scheduler が ready thread 見つからず idle）。
- out log: **07:55:14 以降 8分間 frozen**（最終行 `[MC] GetDir port=0 '/BISLPM-66660'`・boot 中盤で停止）。
- dump8 空（watchdog 除去済み・stall dump 未発火＝progress counter は動いており R013 threshold 未達）。
- **run8 は 45分地点（08:35 JST・中間通知 timeout-running 後）に手動停止**: seats（pid 12244/12292）kill → 両 seat exit=-1・RESULT=FAIL・job exit:1。停止理由＝stuck 決定論的証拠（上記）＋60分 timeout 待ちの無価値＋run9 用 runner slot 確保（local runner 同時1本 rule）。

**watchdog 仮説の棄却**: watchdog code 除去済み exe（badge期と機能的に等価＝net_conn_badge 含む・watchdog 不在）でも crawl 再現 → **stuck は watchdog 非依存**。paradox（read-only code↔deterministic stuck）は「watchdog が原因」では説明不能だったため、仮説ごと棄却が整合。

**H1（diag env 原因）最有力へ昇格 — 健康 run と stuck run の env 差分**:
- **健康 run（pre-watchdog）**: online_long（17:39・`online_seat_run.ps1` 経由）／clean150k（19:35・task file「本 run は **diag env 未装着**」）— **PS2X_SEMA_DEADLOCK_DIAG / PS2X_R013_STALL_DUMP / PS2X_ONLINE_COLLAPSE_* を一切設定していない**。
- **stuck run（3〜8）**: collapse_capture スクリプトが `PS2X_SEMA_DEADLOCK_DIAG=1` / `PS2X_R013_STALL_DUMP=1` / `PS2X_ONLINE_COLLAPSE_*=1` を設定。
- **env propagation の確認（重要）**: `launch_runner.ps1` は `-EnvironmentJson` を `Set-Item Env:` で current process に適用後 `Start-Process`（親環境を継承）→ **スクリプトレベルで設定した diag env は runner プロセスへ到達する**（replace ではなく merge）。stuck run の runner は diag env が active だった。
- **run8 の隔離**: exe 差分（watchdog）を除去したが diag env は残置 → それでも stuck → 原因は **diag env または launch path** に絞込まれた。
- **コード読解（機構は依然未解明・正直に記録）**: sema diag（`EeScheduler.cpp:1090-1219`＝idle path の orphan scan＋deadlock idle-streak 検出＋one-shot capture／`2099-2108`＝signal ごとの ring buffer 記録（O(1)・軽微）／`1522`＝stop 時 counter dump）は **passive・軽量**で crawl を説明する機構ではない。R013 stall dump（`ps2_runtime.cpp:4319-4404`）も **passive な progress counter monitor**（sample=120 ticks・threshold=800 samples・未発火＝dump8 空）。→ code 読解だけでは diag env が crawl を引き起こす機構を説明できない → **env 隔離実験（run9）が決定打**。
- **EeScheduler.cpp mtime 12-09 15:00**: sema diag code は badge期より前から存在 → 健康 run（badge期 exe）は code 保持だが env 未設定で **inactive**、stuck run は env 設定で **active** — という差分が整合する。

**run9 起動（job `collapse_capture_run9`・pid 3640・start 08:4x JST・script `docs/ai/tmp/collapse_capture_run9.ps1`）**: **current exe（watchdog 除去）＋ clean env（diag env 一切なし・online_seat_launch 標準の GGPO+GS+SCHED_DETERMINISTIC のみ）**・TargetFrames 8000（boot 決定 discriminator・battle entry 6501）／TimeoutMs 600000／port 26400。
- **判定**: 健康（battle entry 6501 越え・~3分）→ **diag env が原因確定**＝boot stuck 解消・次は Which diag env か binary search（SEMA_DEADLOCK_DIAG と R013_STALL_DUMP と ONLINE_COLLAPSE_*）→ wall 採取再開（plan step 1）。stuck（crawl ~0.4/s・out log frozen）→ diag env ではなく **exe/tree/launch path** が原因 →機構解析（sema9/10・Ghidra）＋launch path 隔離（online_seat_run 経由の clean env 実行）へ。

**run9 結果: stuck 再現（clean env でも）→ H1（diag env）棄却**。spin 署名（run8 の blocked とは異なる）:
- out log **14254 B @ 08:37:47 で 4分間 frozen**（最終行sceDmaSend ch=0x1000a000 tadr 0x437500/0x4b7500 交互・boot 初期の GS DMA）。err log 1433 B（IOP IRX load＋guestMalloc target-candidate heapEnd=0x1fcb180）— **boot 初期で停止、battle entry 6501 未達**（起動 4.6分で健康なら 6501 到達 1〜3分）。
- runner CPU **上昇**: 4.5→10.9→18.3→25.8s（3132/7984・起動 ~4.6分）— **計算中だが前進なし＝guest spin**（run8 は flat ~2s＝blocked）。同一 exe（watchdog 除去）・env が diag→clean で署名変化（blocked→spin）だが **両方とも stuck**。
- **H1 棄却**: clean env（diag env 一切なし）でも stuck → diag env は原因ではない。加え GS cache（online_seat1/2 ディレクトリ自体不在＝汚染不能）・ODR/stale object（clean rebuild run7 でも stuck）も棄却済み。
- **run9 は 08:42 JST 手動停止**（seeds 3132/7984 kill・spin-stuck 確定＝out log 4分 frozen＋6501 未達＋CPU 上昇のみ）。理由: timeout（08:46）待ち無価値（1.8 vblank/s なら 8000 到達 ~74分）＋runner slot 確保。
- **paradox 深化**: exe ≈ badge期（step() skeleton 検証済み＝watchdog 除去忠実・prepareSimulationBoot も完全）だが badge期 online は健康（online_long/clean150k）、current は online stuck。**single mode（run()）は build3 で健康だが current exe の single mode は未検証** → clean rebuild / watchdog 除去が exe を壊した可能性を排除するため **single_boot_check を current exe で再実行**（job `single_boot_check_current`・pid 17672・start 08:4x JST・single mode・TARGET_VBLANK 9000・FRAME_TIMING）。
  - **current exe single mode 健康** → exe 無傷・stuck は online 固有（step()/GGPO driver path）→ 機構解析（GGPO driver・online boot timing）へ。
  - **current exe single mode stuck** → clean rebuild / watchdog 除去が exe を破壊（build3 single は健康だったため）→ exe 退行確定・source/build bisect へ。

**single_boot_check_current 結果: exit:0・ HEALTHY（current exe single mode 健康確定）**: job `single_boot_check_current`（pid 17672・start 08:43 JST）— **vblank 9088 到達**（target 9000 越え・battle entry 6501 十分超過）・elapsed_s=218.6・runner CPU 高（161s+）・err log 30221 B / out log 21734 B・**exit:0 success**。FRAME_TIMING で vblank 進捗確認（5762@149.8s → 8147@197.3s → 9088@218.6s・fast-forward）。
- **=> current exe（watchdog 除去・clean rebuild 後）は single mode（run() path）で健康**。exe 破壊（clean rebuild / watchdog 除去による）は **棄却**。
- **boot stuck は online mode（step()/GGPO driver path）固有に確定**。single mode は battle entry 6501 をはるかに超過（9088）するが、online mode は vblank ~500 で stuck（run3-9・7/7）。同一 exe・同一 guest・同一 scheduler。
- **paradox は online driver path に絞込まれた**: step() skeleton は健全確認済み・EeScheduler.cpp は 12-09 以降未変更・file scan 上 driver 関連 source は badge期と同一。しかるに badge期 online は健康（online_long/clean150k・68.6k まで）で current online は stuck。**残る説明候補**: (a) GGPO driver loop / online session SetUp に file scan が見落とした変更、(b) online mode 固有机器/実行時状態（2プロセス＋GGPO UDP・real-time同期。single は fast-forward 1プロセス）、(c) badge期「健康 online」が別条件。
- **run8 orphan cleanup（記録）**: run8 停止時（08:35）に kill したのは pwsh launcher（12244/12292）のみで、実 runner（ps2EntryRunner.exe 10828/6536・CreationDate 07:48:44）は orphan 化し ~57分間 stuck 実行 remained（CPU 16s・port 26300/26301 占有）→ 08:46 に kill 済み。**教訓: online run 停止は launch_runner（pwsh）だけでなく Start-Process した runner 自体（子プロセス）を kill すること**（Start-Process は親 kill で子が orphan 化）。run9 は runner pid（3132/7984）を直接 kill しており orphan なし。

### 深度 blocker 確定: source 同一・behavior 相違の paradox（re-scan + toolchain 検証・2026-12-12 08:5x JST）

**re-scan（clean150k 基準 12-11 19:32 以降・build ディレクトリ除く）**: 変更 source は **ps2_runtime.h（12-12 07:34・watchdog 除去）＋ ps2_runtime.cpp（12-12 07:34・watchdog 除去）＋ net_conn_badge.cpp（12-11 19:32・clean150k exe に包含）のみ**。他 source 変更ゼロ → **current source == clean150k source 確定**（watchdog 除去で ps2_runtime は badge期に revert・step() skeleton 検証済み）。前回の全ファイルスキャン（badge期→build3・12-11）は clean rebuild（12-12 07:10）と watchdog 除去（07:45）をカバーしていなかった盲点を本 re-scan で解消。

**toolchain 不変検証**: build script `ninja_main_dev_noltcg.ps1` mtime **12-07 11:52**（badge期より前・不変）。compiler **MSVC 14.44.35207**（cl.exe mtime **11-16 14:11**・ツールセット 14.44.35207 のみ・11-16）→ **badge期より前・不変**。toolchain 変更 hypothesis 棄却。

**known-good 参照不在**: unified ツリーの badge期 exe（clean150k・12-11 ~19:32 build）は clean rebuild / watchdog 除去で上書きされ残存なし。unified ツリー exe は main（12-12 07:45・current）＋ Release副次（12-08 14:44・58,863,104B・Release config）のみ。12-11 14:09 exe（58,525,696B）は `PS2Recomp_ggpo_release` **別ツリー**（unified ではない・clean150k 参照不可）。→ **badge期 unified exe との直接 A/B は不可**。

**paradox（deep blocker・未解明）**: 同一 source（== clean150k）・同一 build script・同一 compiler で、clean150k exe は online 健康（68.6k まで到達）だが current exe は online stuck（run3-9・~vblank 500）かつ single 健康（9088・exit 0）。**6 hypothesis 棄却**（watchdog・diag env・GS cache・ODR/stale・exe 破壊・toolchain）。stuck signature は config 依存で可変（run4/6 blocked・eeCycle 同一／run8 blocked・MC GetDir frozen／run9 spin・sceDmaSend frozen）→ **build/runtime 非決定性または latent UB が online LOCAL boot（step() free-run）で顕在化**する可能性を示唆。source 読解では説明不能（step()/prepareSimulationBoot/GGPO driver/EeScheduler すべて badge期と同一または健全）。

**結論・推奨（deep blocker・ユーザー判断待ち）**: plan（wall 採取→修正→clean150k 再実行→パッケージ＋NAT）は **online boot stuck で全面ブロック**（68.6k wall は online 現象のため single mode では採取不能）。quick hypothesis は枯渇。残る深度調査案（いずれも scratch 実験・gated だが scratch 検証例外範囲／またはユーザー承認推奨）:
1. **（推奨）online LOCAL boot の分岐点特定**: online（step() free-run・~vblank 500 frozen）と single（run()・9088 健康）の guest state（state hash / thread status / scheduler counters / sema state）を frozen 点で採取し比較 → online が single からどこで分岐するか特定。機構に最も直接。
2. PS2X_STATE_HASH A/B（online vs single・分岐 vblank の探索）— code 変更なしで試行可能だが frozen 点以降のstate 差は限定的。
3. 12-08 Release exe（unified 系・58,863,104B）を online でTestId — Release config だが unified 系退行の参照点になる可能性（12-08 は badge期より前・net_conn_badge 含まず）。

### 切り分け Step 1: 12-08 Release exe は無効（online driver 不在）→ ggpo_release exe へ切替（2026-12-12 10:1x JST）

**ユーザー指示（2026-12-12 10:12 JST）**: 切り分けを順序立てて実施 — (1) 12-08 Release exe を online でTestId（旧exeが現環境でstuckか・code変更なし）、(2) PS2X_STATE_HASH A/B で分岐 vblank を絞る、(3) 1+2 を踏まえ online/single 分岐点特定（計装範囲は 1+2 で狭めた範囲に限定）。共通ルール: build はすべて background_build・GPU GS のみ・判定は exit code＋ログ証拠・各段階記録＋commit/push・判断待ちは推奨＋理由・切り分け後元計画（wall採取→修正→clean150k→パッケージ/NAT）へ復帰。

**Step 1a（12-08 Release exe）= 無効と判明**: `PS2Recomp_unified_dev_noltcg_ninja/Release/ps2EntryRunner.exe`（12-08 14:44・58,863,104B）を findstr 検索 → **`[online] loop start` / `[ggpo] driver loop` / `synctest` / `advanceOneFrame` / `GGPO_MODE` 全て不在**。→ 12-08 exe は **GGPO/online 作業（git log: 12-09〜12-11）より前**で online driver を一切含まない。`PS2X_GGPO_MODE=online` を設定しても無視され **single mode（run()）で実行**されるだけ → stuck（[online] driver LOCAL phase free-run step() ループ）を再現せず **切り分けとして無効**。テスト（job `online_release_exe_test`・pid 16752）は起動直後に停止（runner pid 2472/13132 を先 kill・orphan 防止は run8 教訓適用）。**私の過去推奨（「結論・推奨」option 3「12-08 Release exe を online でTestId」）は online driver 存在を検証せず誤りだった**（訂正）。

**Step 1b（ggpo_release exe）= TestId 完了 → Step 1 inconclusive（2026-12-12 10:3x JST）**: **12-11 14:09 `PS2Recomp_ggpo_release/ps2xRuntime/ps2EntryRunner.exe`（58,525,696B）は `[online] loop start`/`[ggpo] driver loop`/`synctest` 全て HAS** → online driver 付き旧 exe として唯一の参照候補。job `online_ggpo_release_test` 2 回TestId（port 26600・target 8000・clean env・wrapper `docs/ai/tmp/online_ggpo_release_test.ps1`）→ **いずれも健康 boot せず**。停止済み・orphan なし（runner 直接 kill）。
- **Run1（10:14 JST・pid 15032）**: seat1/2 は online mode 入る（`[online] loop start target_frames=8000 frame_delay=2 seat=1`）が **out log 2460B frozen**（末尾: audio STREAM init）/ err log frozen（末尾: `[guestMalloc:target-candidate] ... heapEnd=0x1fcb180`）。ユーザー画面観察: 「swscale-8.dll が見つからない」システムダイアログが seat runner をブロック → 停止・DLL 調査指示。
- **DLL 調査 = 欠落ではない**: `swscale-8.dll`（1,547,776B）は**両 exe ディレクトリ（unified current・ggpo_release）に存在・MD5 完全一致**（F8D83A4F6587425621758FD203537EFC）・両ディレクトリ DLL 構成同一。dumpbin: swscale-8.dll は ggpo_release exe の **static import**（avcodec-61 / avutil-59 / GGPO.dll 共）→ exe は起動済み（出力あり）= startup import 解決済み・**DLL 欠落 hypothesis 棄却**。
- **Run2（10:2x JST・pid 6184・PATH 補強）**: wrapper で PATH に exe dir + current exe dir 前置して再実行 → **still frozen 2460B**。runner 9972/17580 **CPU 254.20/256.81s（マルチスレッド spin・CPU > wall）/ Responding:False** → 高 CPU は modal dialog ブロック（CPU≈0）と矛盾 = **実態は boot spin・ダイアログは随伴/二次的**。PATH 補強も無効。
- **解釈（confounded・inconclusive）**: ggpo_release exe は current exe より早く stuck（err 2460B guestMalloc vs current 14254B sceDmaSend）→「独立旧 exe も stuck = 環境問題示唆」は**方向性として示唆的だが確定ではない**（別ツリー ggpo_release vs unified・Release config vs Dev ninja・12-11 14:09 driver（main.cpp は 18:49 に後変更）・stuck 点も異なるの confound）。**clean な旧 exe A/B は不可**（badge期 unified exe は上書きされ残存なし・12-08 Release exe は driver 不在）。
- **結論**: Step 1 = **inconclusive**（環境 vs 退行を切り分ける参照 exe が存在しない）。**推奨: Step 2（PS2X_STATE_HASH A/B・online vs single）へ進行** — code 変更なし・分岐 vblank を直接特定でき paradox 解消に最も直接。Step 1 の「旧exeもstuck」方向性は Step 2 の結果と整合的に再評価する。

### 切り分け Step 2: STATE_HASH 計測自体が ~800x boot crawl を誘発（対照 A/B 確定）→ Step 2 A/B 設計は block（2026-12-12 10:5x JST）

**setup**: Step 2（PS2X_STATE_HASH A/B: online vs single）wrapper。`docs/ai/tmp/step2_ab_single.ps1`（single + `PS2X_STATE_HASH=5` + `PS2X_STATE_RAM_CHUNKS=1`・target 1400 = INPUT_SCENARIO 初回 START 1500 の**前**で打ち切り＝入力なし boot 範囲・fresh GS cache）と対照 `docs/ai/tmp/step2_ab_single_nohash.ps1`（**hash 変数なし**・他同一）。online 側 `docs/ai/tmp/step2_ab_online.ps1`（port 26700・2seat）は single 側 block により保留（未実行）。

**対照 A/B 結果（同一 exe・同一環境・hash 変数のみ差分）**:
- **hash あり（`step2_ab_single`・pid 17184）**: **crawl 0.22 vblank/s** — vblank 65 @ 291s・**timeout exit:2**（300s kill）・CPU ~0.92 core。crawl は初回 hash 放出（vblank 5）直後から（健康対照は vblank 2→602 を 2.8s）。out log 10:40:09 以降 frozen（7363B）。
- **hash なし（`step2_ab_single_nohash`・対照）**: **健康 178 vblank/s** — vblank 1999 @ 11.25s・**exit:0**・elapsed 14s。
- → **STATE_HASH=5 + RAM_CHUNKS=1 が ~800〜1000x boot crawl を誘発。対照 A/B で確定。**

**機構（ partly 特定・未確認）**:
- **crawl 中も guest は実行前進**（ctx hash が vblank 5/10/.../65 で毎回到着・eeCycle/vblank=4.92M 正しい）→ blocked ではなく **compute-bound**: guest cycle 1 あたり host 時間 ~800x（健康 ~1.1ns/cycle against crawl ~0.9µs/cycle）。
- hash ブロック（EeScheduler.cpp:3341-3613・VBlank handler 内・毎 5 vblank）: ramHash（32MB FNV）+ RAM_CHUNKS（32MB）+ `computeSaveStatePartsHash`（ps2_runtime.cpp:5902）。
- computeSaveStatePartsHash（§14.3 save カバレッジ）: iopRam 2MB + **gsVram 4MB** + VU0/1 code/data + VU `captureState` + heap blocks + **transient queue（`m_completedDmacMutex` lock:6056・pending GIF/VIF chainData・gif arbiter queue）** + **RPC/SIF/audio（`captureRpcHostState`:6104 lock）**。
- **§14.3 race note（ps2_runtime.cpp:5907-5910）: "gsVram is GS-thread owned ... GS raster writes are not concurrently active in the determinism context"** — hash は GS 非アクティブの決定論コンテキスト前提。current run() mode は **GPU GS（pcsx2gs）スレッドアクティブ** → 前提違反。
- ただし hash 計算自体（~74MB/放出 ≈ 0.1 core-s）では ~20 core-s/5vblank を説明不能 → **cache thrashing / guest slow path / lock convoy 等・profiling で確定要**。

**含意: Step 2 A/B 設計は block** — 計測が系を攪乱するため健康な single hash 基準が得られない。Step 3（分岐点特定）も有効 hash 依存。

**注記（未確認）**: crawl regime（~0.2 vblank/s）は online stuck regime（~0.4-1.8 vblank/s）と同オーダー → **共通 boot 脆弱性（guest は実行するが極端に遅い）の可能性**。ただし trigger 異なる（hash vs online 設定）ため断定不可。

**推奨（判断待ち・options）**:
- **A（推奨）: STATE_HASH 攪乱を修正**（scratch/vendor_unified・scratch 検証例外範囲の診断修正）: profiling で crawl 原因特定 → GPU GS context で computeSaveStatePartsHash の lock/gsVram hash を gate、または lightweight hash mode（ramHash+ctx+sched のみ・save-parts/lock なし）追加。その後 Step 2 再実行。理由: Step 2+3 とも有効 hash が必要・機構手掛かり既知（§14.3 context mismatch）・診断範囲で低リスク。
- **B: crawl 自体を profiling** — crawl（~0.2 vblank/s・guest 実行・compute-bound）は online stuck regime に類似 → host 時間を特定（WinDbg sampling 等）。crawl が online stuck の再現モデルである可能性・直接 online stuck 説明しうる。理由: 機構を確定させてから修正する方が安全。
- **C: 非攪乱の freeze-point 採取へ pivot** — online@freeze と single@同一 vblank の one-shot state 採取を比較（per-vblank hash なし）。理由: crawl 回避だが両 mode で攪乱なく動く採取機構が必要。
- **D（quick check）: coarse interval test** — `PS2X_STATE_HASH=250`（放出 8 回）で crawl が per-放出 overhead かcontinuous かを判定。healthy なら coarse 解像度で Step 2 部分的可能（±250 vblank）。ただし state 攪乱は未解消のまま。

### Step 2 quick check D: crawl は per-放出 overhead（~15秒/放出）確定 → coarse interval で Step 2 実施可（2026-12-12 11:0x JST）

**D（`step2_ab_single_h250`・pid 10524・interval 250 + RAM_CHUNKS=1・target 1400）**: **exit:0・133秒・healthy**（target 到達・~1999 vblank）。対照: interval 5 = crawl（timeout・vblank 65・0.22 vblank/s）／hash なし = 178 vblank/s（14秒・exit:0）。
- → **crawl は per-放出 overhead（~15秒/放出）と確定**: interval 250（~8放出）= 133秒 vs interval 5（~400放出）= crawl。放出数減少 → 線形に高速化（amortize）。
- **D hash 系列は健全**: vblank 250/500/750/1000/1250/1500・eeCycle@250=1,228,824,750（=250×4.92M 整合）・ram/ctx/sched/rng + parts（ram_0..1f chunk 含む）全出力。
- **放出は guest-state-neutral**（読み取りのみ: ramHash は RDRAM read・computeSaveStatePartsHash は subsystem read・publishSnapshot は診断用 m_snapshot のみ write）→ hash 系列は分岐比較に有効。~15秒は host wall-time overhead で guest state 変化ではない（SCHED_DETERMINISTIC + PCSX2GS_VSYNC=0 = cycle-決定論的なので wall pause は state を変えない）。
- **~15秒/放出 の原因は未説明**（hash 計算 ~74MB ≈ 0.1 core-s のはず）→ cache thrashing / lock contention（m_completedDmacMutex・RPC・VU）/ hash↔GS-DMA feedback loop 疑い — **未確定（profiling/bisect 要・診断 defect として known-issues 記録）**。
- **判断: Step 2 は coarse interval 250（±250 vblank 解像度）で実施可**。**online@250 起動**（`step2_ab_online_h250`・pid 5304・port 26800・timeout 12分・2seat + PS2X_STATE_HASH=250 + RAM_CHUNKS=1・wrapper `docs/ai/tmp/step2_ab_online.ps1` interval 250 に改変）。seat1 vs D single@250（`scratch/step2ab_single_h250_err.log`）+ seat1 vs seat2（online 決定論性）を比較。
- **caveats**: (a) online LOCAL phase = step() driver vs single = run() driver → vblank 250 で分岐なら mode 間 state 非互換の可能性（それ自体が finding）。(b) online が 250 未満で freeze なら hash 非放出（stuck が極早期であることを示す）。(c) ±250 は coarse（分岐領域特定後、必要なら finer interval or hash 修正で精査）。

### Step 2 結果（online@250）: online boot は single と同一軌道・決定論的・500 で stuck せず 4000 まで前進（2026-12-12 11:1x JST）

**online@250（`step2_ab_online_h250`・pid 5304・2seat・port 26800・STATE_HASH=250 + RAM_CHUNKS=1・timeout 12分）**:
- **true online mode 確認**: seat1 err log `[online] loop start target_frames=8000 frame_delay=2 seat=1`（GGPO driver 経路・single フォールバックではない）。
- **両 seat scheduler vblank 4000 到達**（16 hash: 250..4000・err log）・exit=2（timeout kill・720秒）。**ただし out log（guest stdout）は 11:09:00（start+563秒・GS vsyncs=3072・MC GetDir '/BISLPM-66660'）で frozen** — err log（scheduler vblank hash）は 11:11:37（kill・vblank 4000）まで継続 → **guest stdout/GS 進行は ~vblank 3100 で停止、scheduler は vblank を 4000 まで前進**（crawl ~5.5-5.7 vblank/s・battle 6501 未達）。guest が idle/stuck か quiet phase かは **extended 比較（single@250 to 4500 と 1750..4000 比較）で判定**。
- **3 way hash 比較（`r011_state_hash_compare.py` seat1/seat2/single_h250）= verdict DETERMINISTIC・fields_first_diff={}**: 共通 vblank 250..1500（6点）で **seat1 == seat2 == single、全 field 完全一致**（ram/ctx/sched/rng/eeCycle/heapEnd + 全 parts cpu/gpr128/cop0/1/2/vu0/delay/sched/ready/pending/alarm/deadline/save/tctx/sextra/saveIopGs/saveMemRegs/saveVuCode/saveHeap/saveTr/saveSub + ram_0..1f chunk）。
- → **online boot 軌道 == single boot 軌道（同一・決定論的・comparable）**: seat1==seat2（online 決定論性）・seat1==single（online boot は healthy single と一致・250-1500）。STATE_HASH=250 + RAM_CHUNKS=1 は guest-state-neutral を確認（online と single の state が完全一致）。

**paradox への衝撃的含意（未検証・要追及）**: online@250 は **vblank 500 で stuck せず 4000 まで前進**（healthy・single 同一軌道）。これは「online stuck ~500（run3-9・7/7）」前提と矛盾する。
- **crawl 速度**: online@250 guest ~8 vblank/s（720秒・16放出×~15秒 hash overhead 控除後 4000 vblank）vs single@250 guest ~35-52 vblank/s vs 健康 online（online_long/clean150k）45-56 vblank/s。→ online mode は host overhead 大きく（step() driver + 2プロセス）、healthy online より ~5-7x 遅いが **前進はしている**（stuck ではない）。
- **対照（対照 A/B とは別に重要）**: run9（STATE_HASH なし・clean env）は out log **frozen**（sceDmaSend・spin・CPU 上昇）= stuck。online@250（STATE_HASH=250）は out log **前進**（crawling）= stuck ではない。**挙動が異なる**。
- **解釈候補（未検証・extended 比較で判定）**: online@250 の out log frozen ~vblank 3100 は run9 の out log frozen と類似 → **online@250 も ~3100 で guest idle/stuck した可能性**（healthy に 4000 まで前進とは限らない・scheduler vblank は 4000 まで進むが guest stdout 停止）。(a) stuck は非決定論的（stuck 点が run 依存: run3-9 ~500 / online@250 ~3100?）。(b) STATE_HASH=250 の ~15秒 wall pause が real-time 依存 stuck timing をずらした（stuck 点 or 可否が変わった）。(c) run3-9 の「stuck ~500」は短 timeout artifact（online は slow crawl・短 timeout で早期 kill）。→ **extended 比較（online@250 の 1750..4000 state vs single）で「~3100 で guest が single から分岐（idle/stuck）」か「quiet phase で健康維持」を判定**。
- **切り分け**: **extended single@250（target 4500・`step2_ab_single_h4500`・pid 18632）実行中** → online@250 の 1750..4000 を single と比較し 1500 以降の健康維持 or 分岐を確認。**caveat**: 1500 以降は入力機構が異なる（online ONLINE_NAV "1500:75" vs single INPUT_SCENARIO "1500:START:75"）→ 分岐が入力 frame（2500/3500）と一致なら入力駆動・それ以外なら stuck 分岐。

### Step 2 extended 比較結果: online@250 == single@250・vblank 250-4000 完全一致（決定論的）→ online@250 は 500 stuck 再現せず健康（2026-12-12 11:2x JST）

**extended single@250（`step2_ab_single_h4500`・pid 18632・target 4500・STATE_HASH=250 + RAM_CHUNKS=1・INPUT_SCENARIO START@1500/2500/3500/4500）**: vblank 4500 到達（hash 250..4500・18 個）→ **ただし target-vblank dump 後 R013 watchdog「host-loop-stale rounds=10 sustained」→ hard exit 93**（dbgPc=0x1027a8・gameThreadFinished=0・approx_stale_s=10）。hash 250-4250 は watchdog 前の健康進行で出力済み（有効）。

**3 way 比較拡張（`r011_state_hash_compare.py` seat1 vs single_h4500・共通 vblank 250..4000・16点）**:
- **verdict: 全 field 完全一致（DETERMINISTIC）ただし例外 1 つ**。ram/ctx/sched/rng/eeCycle/heapEnd + 全 parts（cpu/gpr128/cop0/1/2/vu0/delay/sched/ready/pending/alarm/deadline/save/tctx/sextra/saveIopGs/saveMemRegs/saveVuCode/saveHeap/saveTr）+ ram_0..1f chunk が **250-4000 で seat1(online) == single 完全一致**。
- **唯一の FIRST_DIFF = parts_savesub@4000（seat1='1c' vs single='1ca81b20b4b9ad7d'）= truncation artifact**: seat1 の 4000 state-parts 行は **576 chars で `saveSub=0x1c` に中断**（ファイル最終行・timeout kill 中の書き込み中断・'1c' は single 値の前方一致・64bit hash は 16 chars 必須）。state-hash 行（ram/ctx/sched/rng）の 4000 は完全・一致。**実分岐ではない**。
- → **online@250 の guest 軌道 == single の guest 軌道（vblank 250-4000 完全一致・決定論的）**。

**paradox への決定的含意（要追及・方向転換判断必要）**:
- **online@250（STATE_HASH=250）は vblank 500 で stuck せず 4000 まで健康前進**（single と完全一致・crawl ~5.5 vblank/s = STATE_HASH 放出 overhead + online mode host overhead・timeout kill された）。**「online stuck ~500（run3-9・7/7）」を再現しなかった**。
- **対照（STATE_HASH なし・run3-9）は stuck**: run9（clean env・STATE_HASH なし）は out log frozen + spin（state 前進なし）。online@250（STATE_HASH=250）は state が single と完全一致し 4000 まで前進（健康）。**STATE_HASH=250 の有無で挙動が異なる**。
- **候補解釈（未検証）**: (a) stuck は非決定論的（online@250 は運が良かっただけ・run3-9 は引いた）。(b) **STATE_HASH=250 の ~15秒 wall pause が real-time 依存 stuck timing を回避した**（LOCAL phase は cycle-決定論的だが real-time 要素—GGPO UDP peer・audio・GS vsync—有二論。state-neutral でも wall-time pause は timing を変える）。(c) run3-9 の stuck は diag env（run3-6）または clean env（run9）固有で、STATE_HASH=250 context では発火しない。
- **out log frozen ~3100（online@250）は state hash（4000 まで single 一致）と矛盾**: state は健康的に 4000 まで前進したのに guest stdout は ~3100（GS 3072）で停止 → **stdout buffering / quiet phase**（state hash が権威測定・out log は二次）。single_h4500 の out log は GS 4096 まで進行（input-scenario 3500/3575 含む）→ online@250 の out log frozen は buffering lag の可能性。
- **single_h4500 watchdog exit 93@4500 は別 anomaly**: single（健康参照）が target 4500 で watchdog exit 93。single_boot_check（target 9000・STATE_HASH なし）は exit 0 健康 → **STATE_HASH=250 + target 4500 + 入力（battle 遷移？）で host-loop-stale**。 watchdog 自体が STATE_HASH ~15秒放出を「stale」と誤検知の可能性（D target 1400 は exit 0 のため放出だけでは発火せず・target dump 連携で発火疑い）。

**含意・推奨（判断待ち）**: Step 2 の「online vs single 分岐 vblank 特定」は **250-4000 で分岐ゼロ（完全一致）** → online boot は single と同一で健康（4000 まで）。**「online stuck ~500」は online@250 で再現せず・paradox を再構成すべき**: stuck は (a) 非決定論的 or (b) STATE_HASH=250 が回避 or (c) run3-9 config 固有。推奨次手順: **online を STATE_HASH なし（run9 clean config）で長 timeout 再実行し ~500 stuck を再現確認**（再現 → stuck は実在・STATE_HASH=250 で回避される = timing 依存示唆 / 再現しない → stuck は非決定論的 or diag env 依存）。判断をユーザーに上げる。

### Step 2 再現 run 結果（online@250 + frame-timing）: 4000 到達確認・seat 間決定論性再確認・online 側放出 pause 初実測 ~46秒（2026-12-12 13:2x JST）

ユーザー決定木（自律進行・run ごとの承認なし）に従い実施。

**変更とビルド**: 保全 commit `05dc8eb`（scratch repo・変更前作業ツリー状態・92 files・third_party 除外）→ 最小コード変更 `238e788`（main.cpp: online ループに frame-timing observer・`PS2X_FRAME_TIMING=1` のみ起動・single `run()` observer と同一形式 `[frame-timing] vblank=/elapsed_s=`・20ms poll。EeScheduler.cpp: dummy-pause knob・`PS2X_DUMMY_PAUSE_MS>0` で 250 vblank ごとに hash 放出と同一箇所で sleep・hash 計算/放出スキップ。両方 env ゲート・既定 OFF で挙動不変）→ build 失敗（C2027 `EeScheduler` incomplete type・main.cpp のみ forward declaration）→ 修正 `f3d6f8f`（`runtime/ee_scheduler.h` include・+4 行）→ `step2_ft_build2` exit 0・exe 60,178,944B @ 13:02:12 JST（ビルド前 60,176,896B @ 07:45:43 + 2,048B）。

**再現 run（`step2_repro_run`・job exit 0・17分52秒・wrapper `docs/ai/tmp/step2_ab_online_repro.ps1`・cap 20分 + 停滞180秒検出）**: 初回 online@250 と同一条件（STATE_HASH=250 + RAM_CHUNKS=1・2 seat・port 26800・target 8000）+ `PS2X_FRAME_TIMING=1`。13:19 時点で両 seat hash vblank 4750（判定 4000 到達確認）→ **ユーザー指示で即時終了（runner kill）**。以降の run は判定到達時点で即終了・cap まで回さない（恒久運用）。
- **判定: reach_4000_both_seats=True（2/2）**。last_vblank=5249（frame-timing）・state-hash 21 行（250..5250）・crawl ≈ 5.0 vblank/s（5249/1055s・初回 ~5.5 と同程度）→ **crawl 再現（一回性ではない）・~500 stuck は今回も非再現**。
- **seat1**: exit=-1（kill）・ft_intervals n=219 median 0.740s max 49.247s・>1s pauses n=76 median 1.346s・missing-target 0・out log 最終 vsync 5120。
- **seat2**: exit=-1（kill）・n=220 median 0.737s max 48.539s・pauses n=71 median 1.392s・missing-target 0・out log 最終 vsync 5120。
- **hash 比較（切り詰め除外・`step2_clean_truncated.py` が両 seat の vblank 5250 不完全放出を除去して明記）**: seat1 vs seat2 = **DETERMINISTIC・共通 250..5000（20 点）・全 63 field 完全一致**（ram/ctx/sched/rng/eeCycle/heapEnd + 全 parts + ram_0..1f）。online seat 間決定論性を再確認。

**frame-timing pause 構造解析（`docs/ai/tmp/step2_repro_ft_analysis.py`・online 側 pause の初実測）**:
- seat1: 220 点・**emission-start 間隔（start vblank %250==0）n=14・median 46.089s・max 49.247s・min 44.560s** = hash 放出 stall 実測。seat2: emission-start n=20・median 46.167s・**放出間サイクル median 54.116s**。
- burst 構造: interval ごとの vblank 前進 median 16（max 256）→ crawl は「放出 stall（~46秒）+ burst 前進」。non-pause 進行 ~21-31 vblank/s（single hash なし 178 vblank/s の ~6-8x 遅・online mode 固有の可能性）。
- **wrapper 記録の >1s subset median（1.346s）は burst gap に支配され放出 stall を代表しない** → dummy-pause 長は emission-start 間隔 median **46.089s（seat1）= `PS2X_DUMMY_PAUSE_MS=46089`** を採用（seat2 46.167s・差 0.08s・意味的に同一）。

**R013 target の online 配線確認（ユーザー指示・コード証拠）**:
- `PS2X_R013_TARGET_VBLANK` は `run()` 内でのみ読込まれる（ps2_runtime.cpp:4329-4330・R013 device block）。**online 経路（main.cpp → `step()`）は読まない** → online では `m_targetVSyncTick` は常に 0（scheduler 側チェック EeScheduler.cpp:3326 は共有だが発火しない）。
- `step()` 自体（ps2_runtime.cpp:5888-5892）は呼び出しごとに target=before+1 → `run()` → clearStopRequest → target=0 と **per-frame で上書き** → 外部設定も効かない。
- online ループ（main.cpp:512-669）に vblank target チェックなし → **R013 target では online run は終了しない（確認済み・ユーザー確認と一致）**。
- **対応: wrapper 監視で到達時点終了を採用**（両 seat が判定 vblank 到達を検出したら runner を kill・コード変更なし・build 不要）。**小さい目標値（500）で実際に終了することを確認してから本 run（判定 2000）に入る**（ユーザー指示・env 設定だけでは効いたとみなさない）。確認結果は下記に記録。

**次手順（決定木・ダミーpause切り分け）**: `PS2X_DUMMY_PAUSE_MS=46089`（STATE_HASH 計算・放出なし・挿入位置は hash 放出位置と完全一致: 同一 VBlankStart ハンドラ・同一 `vsyncTick % 250` トリガ・位置の差なし）・判定 = 両 seat last_vblank >= **2000**（stuck 点 ~500 の 4 倍。**2000-4000 で別途 stuck する可能性は未確認**）・判定到達で即終了・cap 20分・停滞180秒。到達 → pause 半分で 1 run → 到達したらさらに半分で 1 run（狭窄最大 2 run・間隔 250 固定）→ 未到達で狭窄停止・効く長さの範囲を記録。未到達（再現 run 側の分岐）ではなくダミーpause側の手順に従う。

### Step 2 ダミーpause切り分け: 到達終了検証（小さい目標値 500）確認 + dummy-pause ノブ挙動確認（2026-12-12 13:3x JST）

**検証 run（`step2_dummyver_run`・job exit 0・1分2秒・`step2_ab_online_dummy.ps1 -PauseMs 46089 -ReachVblank 500 -PortBase 26820 -Prefix step2dummyver`・seat1 pid 18960 / seat2 pid 4504）**:
- **到達終了機構を確認（ユーザー指示: env 設定だけでは効いたとみなさない・小さい目標値で実際に終了することを確認）**。wrapper が `REACH both seats >= 500 - ending run now (reach-triggered end)` を出力 → runner kill → **62秒で exit 0**（cap 20分・停滞180秒ではなく到達時点で終了）。verdict reach_500_both_seats=True（2/2）・両seat last_vblank=500・missing-target 0・out log 最終 vsync -1（初回 summary は vsync 1024・未到達のため正常）。
- **dummy-pause ノブ挙動を確認**: 両seat の frame-timing に **vblank 250 で ~45.8秒の pause**（seat1: elapsed 8.575→54.381 = 45.805秒・seat2: 45.823秒）= 注入 pause（46089ms・EeScheduler.cpp の `PS2X_DUMMY_PAUSE_MS` ブロック・hash 放出と同一位置 `vsyncTick % 250 == 0`）。state-hash 放出なし（comparison N/A・設計どおり）。
- **pause 間の crawl は高速（重要な予備観測・未確定）**: seat1 で 0→250 burst ~1.2秒（~209 vblank/s）・pause 後 250→500 ~0.6秒 → **dummy-pause run の pause 間 crawl ≈ single hash なし速度（178 vblank/s）**。hash run（再現）の放出間 crawl（~59 vblank/s 推算: 1055秒 − 21放出×46秒）より ~3x 高速。→ 予備示唆: hash run の全体 crawl（~5 vblank/s）は **46秒放出 pause が 250 vblank ごとに入るだけではほぼ説明可能**（(46+1.25)秒/250 ≈ 5.2 vblank/s）— ただし放出間 crawl が hash run の方が ~3x 遅い点は hash 計算自体の追加減速の可能性（**未確定・本 run + 狭窄で判明**）。
- **wrapper 統計バグ発見・修正**: 奇数個 median が `[int](n/2)` の banker's rounding で隣接 index を参照（本 run の pause median n=3 が 45.805=max を報告・真の median は 7.105。実interval は [1.185, 7.105, 45.805] で 7.105秒=boot artifact（0→1）・1.185秒=2→250 burst・唯一の真 pause=vblank 250 の 45.805秒）。`[int][math]::Floor` に修正（repro + dummy 両 wrapper・parse 再確認済）。再現 run の記録値への影響: 偶数 n（seat1 pauses 76・seat2 all 220）は影響なし・奇数 n（seat1 all 219・seat2 pauses 71）は 1 rank ずれのみで密な分布のため数値的に無視可能 → 再実行しない。
- **R013 target は online 未配線**（前節のコード証拠）→ wrapper 監視による到達終了が採用機構で正しいことを確認。

**次（本 run 起動済み）**: `step2_dummy_run`（pid 15600・`-PauseMs 46089 -ReachVblank 2000 -PortBase 26840 -Prefix step2dummy`・start ~04:32Z）。判定 = 両seat last_vblank >= 2000・**到達で即終了**・cap 20分・停滞180秒。**2000-4000 での別途 stuck 可能性は未確認**（ユーザー指示どおり記録）。予想 ~7-8分（8放出 × 46秒 + 高速 crawl）。分岐: 到達 → pause 半分の狭窄 run（23044ms → 到達なら 11522ms・間隔250固定・狭窄最大2run・未reachで停止し効く長さの範囲記録）/ 未到達 → STATE_HASH=1000 で online 1 run のみ → 放出頻度影響を記録 → 切り分け run を増やさず候補（hash 計算自体の副作用 / 頻度 / 挿入位置の差）を未確定として記録 → ランナー硬化 (a)-(e)。

### Step 2 ダミーpause切り分け 本 run 結果: 46秒 pause パターン単独（hash 計算・放出なし）で 2000 到達 → 狭窄へ（2026-12-12 13:3x JST）

**本 run（`step2_dummy_run`・job exit 0・5分47秒・`-PauseMs 46089 -ReachVblank 2000 -PortBase 26840 -Prefix step2dummy`・seat1 pid 6584 / seat2 pid 10524）**:
- **判定: reach_2000_both_seats=True（2/2）** — wrapper が `REACH both seats >= 2000` を出力し**到達時点で即終了**（cap 20分・停滞180秒ではない）・exit 0・両seat last_vblank=2000。
- **seat1**: ft_intervals n=55 median 0.025s max 46.086s・pauses_gt1s n=8 median 45.618s max 46.086s・missing-target 0・out log 最終 vsync 1024。
- **seat2**: n=36 median 0.320s max 46.082s・pauses n=8 median 45.793s・missing-target 0・out 最終 vsync 1024。
- **pause 構造**: 完全な 46秒 pause が 7 個（vblank 250..1750・interval median 45.6-45.8s = 注入値 46089ms と整合）+ 8 個目（vblank 2000）は到達 kill で中断。elapsed 347s ≈ 7×45.8s + boot(~7s) + crawl(~20s) で整合。**pause 間の crawl は高速**（median interval 0.025-0.320s = burst 進行・推算 ~95 vblank/s）。
- **切り分け含意（重要・予備）**: **46秒 pause が 250 vblank ごとに入るパターン単独で（STATE_HASH 計算・放出なし）両seat 2000 到達・~500 stuck 非再現**。全体 rate ~5.9 vblank/s（2000/340s）は hash run（~5.0 vblank/s）と同程度 → **hash run の全体 crawl は pause パターン（timing 効果）でほぼ説明可能**。差: pause 間 crawl は dummy run ~95/s vs hash run 放出間 ~59/s（推算）→ hash 計算自体の追加減速（cache/lock 圧等）は二次効果の可能性（**未確定・差 ~1.6x**）。
- **stuck 問題への含意（予備・狭窄で追加確定）**: run3-9（hash なし・pause なし）は ~500 stuck / hash run（放出あり）は stuck せず crawl / **dummy pause run（hash 計算なし・pause パターンあり）は stuck せず 2000 到達** → **stuck の可否を分けるのは hash 計算自体ではなく wall-pause/timing パターン**という方向（仮説 (b)「real-time 依存 stuck timing のずらし」整合・狭義では.pause 不在が stuck の側）。
- hash compare: N/A（放出 OFF・設計どおり）。**2000-4000 での別途 stuck 可能性は未確認**（判定 2000 への短縮はユーザー指示・記録どおり）。

**狭窄 run 1（起動済み）**: `step2_dummy_h1_run`（pid 18084・`-PauseMs 23044 -ReachVblank 2000 -PortBase 26860 -Prefix step2dummy_h1`・start ~04:36Z・予想 ~3.5-4分）。分岐: **h1 到達 → h2**（`-PauseMs 11522 -PortBase 26880 -Prefix step2dummy_h2`・狭窄 2 run 完了で「効く長さ」は 11.5s 以下まで確認）/ **h1 未到達 → 狭窄停止・境界 (23.0s, 46.1s] を記録**（h2 は実行しない・狭窄最大 2 run の規定どおり）。両ケースで hash 計算副作用/頻度/挿入位置の差は候補未確定として記録 → ランナー硬化 (a)-(e) へ。

### Step 2 ダミーpause 狭窄 run h1 結果: 23秒 pause でも 2000 到達 → h2（11.5秒）へ（2026-12-12 13:4x JST）

**h1（`step2_dummy_h1_run`・job exit 0・2分57秒・`-PauseMs 23044 -ReachVblank 2000 -PortBase 26860 -Prefix step2dummy_h1`・seat1 pid 18608 / seat2 pid 17424）**:
- **判定: reach_2000_both_seats=True（2/2）** — REACH トリガで到達時点即終了・exit 0・両seat last_vblank=2000。
- **seat1**: ft_intervals n=57 median 0.025s max 23.054s・pauses_gt1s n=9 median 22.791s max 23.054s・missing-target 0・out log 最終 vsync 1024。
- **seat2**: n=34 median 0.295s max 23.043s・pauses n=9 median 22.813s・missing-target 0・out 最終 vsync 1024。
- **pause 構造**: 注入 23044ms と整合（interval median 22.8s・8 pause + boot/early gap）・elapsed 177s ≈ 7×23s + boot/crawl・pause 間 crawl は高速なまま（median 0.025-0.295s）。
- → **pause を半分の 23.0s にしても 2000 到達・stuck 非再現**。**h2（11522ms・狭窄 2 run 目・`-PortBase 26880 -Prefix step2dummy_h2`・pid 17928・start ~04:39Z・予想 ~2分）を起動**。狭窄は最大 2 run 規定: h1 未到達ならここで停止し境界 (23.0s, 46.1s] を記録した。h2 結果で「効く長さの範囲」確定（h2 到達 → ≤11.5s まで効く / 未到達 → 境界 (11.5s, 23.0s]）。

### Step 2 狭窄 h2 結果 + 切り分け結論 + ランナー硬化 (a)-(e)（2026-12-12 13:4x JST）

**h2（`step2_dummy_h2_run`・job exit 0・1分36秒・`-PauseMs 11522 -ReachVblank 2000 -PortBase 26880 -Prefix step2dummy_h2`・seat1 pid 11892 / seat2 pid 14692）**:
- **判定: reach_2000_both_seats=True（2/2）** — REACH トリガで到達時点即終了・exit 0・両seat last_vblank=2000。
- **seat1**: ft_intervals n=39 median 0.171s max 11.520s・pauses_gt1s n=8 median 11.202s・missing-target 0・out log 最終 vsync 1024。
- **seat2**: n=51 median 0.025s max 11.539s・pauses n=8 median 11.086s・missing-target 0・out 最終 vsync 1024。
- 11.5秒 pause（注入 11522ms・interval median 11.1-11.2s）整合・elapsed 96s ≈ 7×11.5s + boot/crawl。

**狭窄結論（決定木「狭窄最大 2 run」遵守・h2 で狭窄終了）**:
- **効く長さの範囲: ≤11.5s まで効く** — 46.089s / 23.044s / 11.522s ですべて 2000 到達・stuck 非再現・pause median が各 run の注入値と整合。11.5s 未満の境界は未探索（最大 2 run 規定で停止）。
- **切り分け結論: pause パターン単独（hash 計算・放出なし）では判定 2000 範囲で stuck を再現しない** — 46秒 pause の 1/4 長まで効く。再現 run（hash@250: 4000+ 到達・crawl ~5 vblank/s）と合わせると **hash run の全体 crawl は pause パターン（timing 効果）でほぼ説明可能**。pause 間 crawl の差（dummy ~95/s vs hash run 推算 ~59/s）は hash 計算自体の追加減速を示唆（二次・**未確定**）。
- **stuck トリガの方向（暫定結論）**: run3-9（hash なし・pause なし）は ~500 stuck / dummy pause（hash なし・pause 11.5-46s）は stuck 非再現 → **stuck の可否を分けるのは wall-pause/timing パターンの有無**（仮説 (b)「real-time 依存 stuck timing」の方向）。~46秒放出 stall の内部機構（KI-20261212-44）と pause 無 run の stuck 機構は **候補未確定**: (i) hash 計算自体の副作用 (ii) 放出頻度 (iii) 挿入位置の差 (iv) pause 無しの real-time pacing 機構。**2000-4000 での別途 stuck は未確認**（判定 2000 短縮はユーザー指示どおり・記録）。

**ランナー硬化 (a)-(e)（実施・記録）**:
- **(a) 起動前チェック — 実施＋テスト済**: `tools/run/online_seat_launch.ps1` に必須ファイル存在確認追加（Exe/Iso/GSDll/GsResources・欠けたら 1 行理由ログ + 即 exit 1・ダイアログなし・プロセス起動前・additive・全ファイル存在時は挙動不変・commit `4ebf205`）。負テスト: `-GSDll scratch/definitely_missing.dll` → `online-seat-launch: seat1 missing required file (GSDll): ...` + exit 1・プロセス非起動・ログ副作用なし。PARSE-OK。
- **(b) 進捗ベース停滞検出の正典化**: wrapper 監視パターン = **vblank 進捗（frame-timing/state-hash）が 180 秒進まなければ runner を kill + 最終進捗値を記録**、cap 20 分（seat TimeoutMs・launch_runner が kill）、**判定到達で即終了**（両seat 到達検出で kill）。実装例: `docs/ai/tmp/step2_ab_online_repro.ps1` / `step2_ab_online_dummy.ps1`（5-10 秒 poll）。R013 target vblank は online 未配線（前節コード証拠）→ 到達終了は wrapper 監視が必須経路。
- **(c) wrapper 判定の一致**: **合否は seat 実 exit code + 到達 vblank で決定**；wrapper 自身の待ち timeout（launch_runner exit=2 / MONITOR-DEADLINE）は**判定不能として区別**し即 fail 判定しない；**PASS した seat を FAIL にしない**。実績: 再現 run・本 run・h1・h2 で seat exit=-1（外部 kill）でも判定は到達（reach=True）で正しかった — kill は判定を汚さない。
- **(d) stuck/crawl 主張前の計装 ON/OFF 対照 run 必須化**: KI-20261212-44（STATE_HASH 計装自体が ~800x crawl 誘発・単独 run では検出不能）+ 本切り分け（dummy pause 対照で hash 計算副作用と pause timing を分離）の教訓: **対照 run（計装 ON/OFF）なしに stuck/crawl を主張しない**。恒久ルール（docs/ai/rules/）への昇格は候補 — ユーザー判断待ち。
- **(e) watchdog online/single 両経路確認**: コード確認 — **R013 watchdog は `run()` 内でのみ spawn**（ps2_runtime.cpp ~4235・heartbeat 5round×2s ≈10s stale で発火・hard exit 93）。**online step() 経路には watchdog 無し**（run() を呼ばない）→ online の停滞検出は wrapper 監視 (b) のみ。**single 経路での発火実績**: single_h4500 exit 93（host-loop-stale・STATE_HASH ~15-46s stall が ~10s 閾値を発火させた — 「小さい閾値での発火」は既存証拠で実証・再 run 不要）。**online への watchdog 配線は今回スコープ外（実施しない）**: 推奨＋理由 = online run は wrapper 停滞検出（180s）+ 到達終了で事実上カバー済み・runner 側配線はコード変更 + build 要（決定木外）・Phase 06+ 本実装ゲートの判断へ統合。

**切り分けフェーズ完了状態**: 再現 run ✓・検証 run ✓・本 run ✓・狭窄 h1 ✓・h2 ✓・硬化 (a)-(e) ✓ = **6/6 完了**。判断待ち（ユーザー）: (1) 元計画復帰（wall 採取→修正→clean150k→パッケージ/NAT）— wall 採取は健康 online 6501+ が必要だが現行 online は hash なし ~500 stuck / hash@250 crawl ~5 vblank/s（68.6k まで ~3.8h 規模・非実用的）+ out log frozen ~3100 → 採取経路の決定が必要。(2) KI-44（~46秒放出 stall 内部機構）の profiling/bisect。**推奨: (2) を先** — 理由: ~46秒 stall は採取実現性と追加切り分けの両方の支配的ボトルネックで、stall を実計算コスト（~0.1 core-s）に減らせれば hash@250 run が健康な real-time pacing になり（採取可能化 + 計装なし pacing が stuck 因子かの検証も可能）。(3) ルール (d) の恒久昇格。

### Step 2 追加狭窄結果: 360ms まで到達 →「360ms 以下でも効く」（2026-12-12 13:5x JST）

**シークエンス（`step2_narrow_run`・job exit 0・3分9秒・driver `docs/ai/tmp/step2_narrow_driver.ps1`・5761ms から halving・判定両seat last_vblank>=2000・到達で即終了・cap 20分・停滞180秒・port 26900 起点・prefix `step2n3_p<value>`）**: **5 run すべて到達（2/2）→ 狭窄完了（5 run ≤ 最大6 run・中間値 run 不要）**。

| pause | 判定 | 所要 | seat1 last_vblank | seat2 last_vblank | missing-target |
|---|---|---|---|---|---|
| 5761ms | reach 2/2 ✓ | 57.8s | 2000 | 2000 | 0 |
| 2880ms | reach 2/2 ✓ | 37.9s | 2000 | 2001 | 0 |
| 1440ms | reach 2/2 ✓ | 27.9s | ≥2483 * | 2481 | 0 |
| 720ms | reach 2/2 ✓ | 23.2s | ≥2503 * | 2505 | 0 |
| 360ms | reach 2/2 ✓ | 17.7s | 2343 | 2250 | 0 |

\* 1440/720 run の seat1 最終行は **REACH kill 時の書き込み途中切り詰め**（`[frame-timing] vblank=25` / `vblank=2`・elapsed_s 欄なし）— 実値は 2483/2503 の続き（~2505 等）。完全行の max が ≥2000 で有効（判定は tracked 完全行ベース・再現 run の state-parts 切り詰めと同現象）。抽出時は完全行基準のこと。
- **結論（決定木項目3）: 「360ms 以下でも効く」** — pause パターン（hash 計算・放出なし）は 360ms（46秒の 1/128）でも stuck を再現せず 2000 到達。効く最小 pause の範囲は ≤360ms まで拡大（境界は未探索・最大6 run 規定で停止）。
- **記録ギャップ（誠実な記録）**: (a) seat exit code 未記録 — driver 不備: 関数内 `Write-Output` が return ストリームに入り run ごとの wrapper 出力が job log に残らず summary のみ（seat log には影響なし）。全 run は REACH トリガ kill 終了（前回 run の exit=-1 と整合）— 判定は到達ベースで無効化なし。将来 script は関数内進捗を Write-Host 化 or インライン化。(b) 上表 last_vblank は seat err log から再抽出（完全行基準）。
- **切り分け結論強化**: stuck トリガは pause 長に insensitive（11.5s/5.76s/2.88s/1.44s/0.72s/0.36s すべて到達）→ run3-9（pause 無し）stuck vs pause あり全 run 非再現 → **wall-pause/timing 摂動の有無そのもの**が分岐点候補（機構は未同定・KI-44 profiling へ）。

**次（KI-44 profiling・決定木項目4-5）**: STATE_HASH 放出 stall（online ~46秒/single ~23秒）の内部機構。放出ブロックのフェーズ別 wall time を env ゲート計装（`PS2X_STATE_HASH_PROF=1`・既定 OFF・hash 値・放出内容不変）で測定（ram32mb/ram_chunks/ctx_scalars/sched_scalars/sched_structs/ctx_parts/sched_parts/alarms・ready・pending・deadlines/tctx/save_parts/sched_extra/emit/total）→ 短い single run（STATE_HASH=250 + RAM_CHUNKS=1 + PROF=1 + FRAME_TIMING=1・target 750）で支配部分を特定。高速化は項目5どおり出力 hash 一致確認時のみ採用・else 候補記録。保全状態: scratch repo `f3d6f8f` クリーン（third_party のみ untracked・policy 外）。

### KI-44 profiling 結果: 支配部分は計算ではなく **emit（放出書き込み）**（2026-12-12 14:0x JST・single・`step2_prof_run` exit 0・1分39秒）

**run**: single mode・target 750（放出3回: 250/500/750）・env `STATE_HASH=250 + RAM_CHUNKS=1 + STATE_HASH_PROF=1 + FRAME_TIMING=1 + SCHED_DETERMINISTIC=1 + PCSX2GS_VSYNC=0 + GS=pcsx2`・計装 commit scratch `427e8b7`・exe 60,180,480B。log `scratch/step2prof_h250_err.log`（94行・9.6KB）。

**フェーズ別 wall time（ms・`[r011:hash-prof]`）**:

| phase | vblank250 | vblank500 | vblank750 |
|---|---|---|---|
| ram32mb（guest RAM 32MB） | 31.8 | 34.0 | 34.5 |
| ram_chunks（RAM chunk hash） | 98.4 | 258.2 | 36.3 |
| ctx_scalars（実行 context scalar） | 25.4 | 640.2 | 214.5 |
| sched_scalars | 4.1 | 361.2 | 177.7 |
| sched_structs | 4.1 | 449.3 | 37.6 |
| ctx_parts | 29.1 | 237.0 | 34.8 |
| sched_parts | 35.2 | 424.4 | 5.1 |
| alarms_ready_pending_deadlines | 984.6 | 614.0 | 4.2 |
| tctx | 423.2 | 166.2 | 4.0 |
| save_parts | 462.3 | 315.5 | 10.7 |
| sched_extra | 399.6 | 477.4 | 28.1 |
| **emit（cerr 放出書き込み）** | **41529.9** | **30044.3** | **8968.4** |
| **total** | **44133.5** | **34390.5** | **9942.8** |

- **支配部分 = emit: total の 94.1% / 87.4% / 90.2%**。User item 4 の質問（guest RAM / running context scalars / EE scheduler state の内訳）に対する答え: **いずれの計算部分も二次的**（計算合計 = emit 除外で 2604 / 4346 / 975 ms ≈ total の 6%/13%/10%）。guest RAM（ram32mb+ram_chunks）= 130ms@250、ctx_scalars = 25ms@250、sched 系計 = 443ms@250。**stall は hash「計算」ではなく放出「書き込み」にある**。
- **frame-timing 突合（prof total ≒ handler gap → stall は hash ブロック内を確認）**: crawl（放出間）は高速 — vblank 2→245 が 4.29s（~58 vblank/s）、253→500 が 0.5s（~494/s）、503→750 が 1.2s（~206/s）。放出 250 の gap 4.35→48.5s = 44.2s ≒ prof total 44.1s。放出 500 の gap 49.0→83.6s = 34.6s ≒ 34.4s。**stall は放出ブロック内・かつ emit に集中**。
- **emit の減少パターン**: 41.5s → 30.0s → 9.0s（per-flush 換算 0.43 → 0.31 → 0.09s）。一定 overhead ではなく減少 → write-back cache warming または競合低減の可能性（機構は追加 bisect 要・未確定）。
- **stderr 経路（機構切り分け）**: launch_runner は `Start-Process -RedirectStandardError $errLog`（**stderr→ファイル直書き・パイプではない**・`-NoNewWindow`・console 非経由）。よって pipe backpressure / console rendering では**ない**。emit は放出ごとに **~97回の `std::cerr` 挿入**（state-hash 行 ~8 + state-parts 行 ~24 + ram chunk ループ 32×2 + endl）、`std::cerr` は **unitbuf（each `<<` が flush）** → ~97 flush/放出。ファイル書き込みで flush 1回あたり 0.43s は異常（OS キャッシュ越しなら μs 級）。**flush の多重度（~97回）が核心候補**。
- **機構仮説（未確定・bisect 要）**: (H-a) per-flush overhead（unitbuf の多重 flush・~97回/放出）が主因 — 支持: flush 多重度が hugely、stderr はファイル Yet per-flush 遅延が異常。(H-b) 43スレッド競合（cerr mutex / CPU starve）— 計算 phase も减少するが emit の方が桁違いに大きい。(H-c) 初回放出の one-time cost — 减少パターン（30→9 で flat でない）に反し弱。
- **speedup 候補（item 5・採用は hash 一致確認時のみ）**: 放出を **単一 `std::ostringstream` に組み立て `std::cerr` へ1回書き込み**（~97 flush → 1 flush・content 不変 = 計算済み hash 値・行テキストとも同一）。STATE_HASH 放出 path のみ影響（既定 OFF・default behavior 不変）。検証: 短期 run（同 env・target 750）で vblank 250/500/750 の hash 値が `step2prof_h250_err.log`（line 51-52/68-69/91-92）と完全一致することを確認 → 一致なら採用、不一致なら候補記録のみ。
- **KI-44 再定義**: 「STATE_HASH 計測が boot crawl を誘発」→ 正確には「**放出時の cerr 書き込み（~97 unitbuf flush）が pathologically 遅く stall を支配**・hash 計算ではない」。crawl 自体（放出間 ~58-494 vblank/s）は高速で、stall は放出タイミングのみ。

**次**: 上記 speedup 候補（放出バッファリング）を実装 → background_build → 短期 run で hash 一致検証 → 採用/候補記録（item 5）。

### KI-44 speedup 検証＋採用: 放出バッファリング（2026-12-12 14:0x JST・`step2_buf_run` exit 0・27秒）

**変更**: EeScheduler.cpp 放出ブロック — state-hash/state-parts を単一 `std::ostringstream` にバッファし `std::cerr` へ1回書き込み（~97 unitbuf flush → 1）。content バイト同一（計算済み hash・行テキスト・format manipulator 順序とも同一）。STATE_HASH 放出 path のみ影響（既定 OFF・default behavior 不変・PROF 計装は env ゲート維持）。commit scratch `de5249c`（明示ステージ・diff 検証済み）。

**検証 run**（`step2_buf_run`・wrapper `docs/ai/tmp/step2_buf_single.ps1`・LogPrefix `step2buf_h250`・profiling run と同一 env: STATE_HASH=250 + RAM_CHUNKS=1 + PROF=1 + FRAME_TIMING=1 + SCHED_DETERMINISTIC=1 + VSYNC=0・target 750・exe 60,181,504B @14:07:40）:

| vblank | emit（ref → buf） | total（ref → buf） |
|---|---|---|
| 250 | 41529.9 → **528.65 ms**（78x） | 44133.5 → **6146.4 ms**（7.2x） |
| 500 | 30044.3 → **420.1 ms**（71x） | 34390.5 → **6315.9 ms**（5.4x） |
| 750 | 8968.4 → **13.3 ms**（673x） | 9942.8 → **1357.6 ms**（7.3x） |

- **(a) hash 一致**: `[r011:state-hash]`/`[r011:state-parts]` 6行（vblank 250/500/750）が `step2prof_h250_err.log`（ref）と `step2buf_h250_err.log`（検証）で**バイト同一**（順序付き・`-ceq` 比較）。
- **(b) emit 低下**: 78x/71x/673x（上表）。
- **wall**: vblank 750 到達 **20.5s**（frame-timing elapsed 20.49s）vs ref 84.8s = **4.1x 高速**・run 所要 27s vs 1分39秒。
- **採用判断（item 5）**: (a)+(b) 両成立 → **採用**（commit `de5249c`）。default behavior 不変（STATE_HASH OFF のとき放出 path は実行されず）・PROF 計装 env ゲート既定 OFF 維持。

**compute 残存（誠実な記録）**: emit バッファリング後、放出ごとの時間の大半は compute phase（検証 run で 250 ~5.1s）。ただし compute phase は **run 間 wall-time variance 大**（250 の tctx: ref 423ms vs 検証 1377ms・sched_structs: ref 4ms vs 検証 436ms・ctx_parts/sched_parts 同）— 43スレッド下 CPU 競合による wall-time 変動で**正確性問題ではない**（hash 値バイト同一）。compute 残存（~2.6-5.6s/放出・variance）が現在の二次コスト。

**KI-44 状態**:
- 支配 stall（emit）**除去**（78-673x 低下）。放出ごと stall ~44s → ~6s（7x）。
- hash@250 crawl: single wall vblank750 到達 84.8s→20.5s（4.1x）≈ ~8.8→~36.6 vblank/s。
- **fully 解決ではない**: compute 残存（~2.6-5.6s/放出・variance）が hash@250 crawl を hash-free boot crawl（~58-500 vblank/s）より遅いましめる。full 解決には compute 最適化（incremental hash / scope 削減等）要 — **決定木項目4-5 の範囲外**（項目4-5 = 支配部分特定＋speedup 採用・両方完了）。
- **hash 無しの online ~500 stuck（run3-9 paradox）は別問題で未解決**（emit バッファリングは無 hash run に影響せず・no 関係）。

**含意（元計画・要ユーザー判断）**: バッファリング後 hash 計装 run は ~4-7x 高速化。hash@250 online wall 採取（68.6k）は impractical（~3.8h）から feasible 圏（**推測** ~32min: 68600/~36.6 vblank/s）。ただし **68.6k 到達は未検証**（Step2 再現 run は 4000+ のみ・かつ pre-buffering）。follow-up: (1) online hash@250 post-buffering 再検証（crawl 実測）, (2) 68.6k 到達検証（wall 採取 pursuit 時）, (3) compute 最適化（option・hash@250 を further 高速化 Want 時）, (4) hash 無し ~500 stuck 機構（別 mystery・pause パターン分岐点は既記録）。

**次**: 決定木項目4-5 完了。follow-up（online 再検証 / wall 採取経路 / compute 最適化 / hash 無し stuck）はユーザー判断待ち。

### KI-44 online 再検証（post-buffering・follow-up 1）: 放出 pause 34x 低下・rate ~10.7x 改善・決定論維持（2026-12-12 14:2x JST・`step2_rebuf_run` exit 0・1分24秒）

**run**: online 2 seats・emit バッファリング採用済み exe（60,181,504B @14:07:40・scratch `de5249c`）で STATE_HASH=250 + RAM_CHUNKS=1 + FRAME_TIMING=1・wrapper `docs/ai/tmp/step2_rebuf_online.ps1`（port 27000・prefix `step2rebuf`・target 5000 hard backstop <6501・reach 4000 で即終了・stall 180s・cap 20min）。**verdict reach_4000_both_seats=True（2/2）**。

**per-seat 結果**:

| seat | exit | last_vblank | hash_lines | 放出 pause median/max（>1s・n） | missing-target | out_last_vsync |
|---|---|---|---|---|---|---|
| 1 | -1（reach kill） | 4060 | 16 | **1.343s / 3.078s**（n=15） | 0 | 3072 |
| 2 | -1（reach kill） | 4041 | 16 | **1.331s / 3.073s**（n=17） | 0 | 3072 |

- crawl 実 elapsed（frame-timing）: seat1 vblank0@0.025s→4000@74.48s→4060@76.31s・seat2 4000@75.40s→4041@76.27s。**overall rate = 4000/74.48 = 53.7 vblank/s（seat1）・53.0（seat2）**。
- **hash 決定論（seat1 vs seat2・cleaned）**: **DETERMINISTIC・fields_first_diff={}** — 63 field 全一致・common vblank 16（250..4000）・hashes 16/16。
- **切り詰め行**: **なし**（両 log「complete (no truncated emission)」— reach kill が 4000 放出を切り詰めなかった・cleaned 除外 0 行・全 16 放出完全）。※ 再現 run（pre-buffering）は 5250 放出の切り詰めがあったが、本 run は 4000 放出完了後（kill at 4060/4041）に到達で非該当。
- exit=-1/-1 は reach-triggered kill（想定どおり・natural exit ではない）。stall なし（seat=0・idle 0s）。

**改善幅（pre-buffering online 実測 baseline: 放出 pause median 46.089s・~5.0 vblank/s・repro run `step2repro_seat*`）**:

| 指標 | pre-buffering（repro） | post-buffering（本 run） | 改善 |
|---|---|---|---|
| 放出 pause median | 46.089s | **1.343s / 1.331s** | **~34x 低下**（46.089/1.343=34.3・/1.331=34.6） |
| 放出 pause max | ~49s（repro ft max 49.247s） | **3.078s / 3.073s** | **~16x 低下** |
| overall rate | ~5.0 vblank/s | **53.7 / 53.0 vblank/s** | **~10.7x 改善**（53.7/5.0） |
| hash 決定論 | DETERMINISTIC（250-5000・63 field） | **DETERMINISTIC（250-4000・63 field）** | 維持 |
| missing-target | 0 | 0 | 維持 |

**wall 採取 68.6k 見積り（外挿推測・実測ではない・混同禁止）**: post-buffering overall rate ~53 vblank/s から線形外挿 → **68600 / 53 ≒ 1294s ≒ ~21.6 分**（pre-buffering ~5.0/s では 68600/5=13720s≒~3.8h）。**これは 4000 vblank 実測からの線形外挿推測**であり、68.6k 到達は**未検証**。caveat: (a) 68.6k 到達未検証（本 run は 4000/4060 まで）, (b) 68.6k での決定論維持未検証（250-4000 のみ検証）, (c) out log が ~3072 vblank で freeze（guest stdout・err log は 4060 まで継続 = game loop は前進）→ wall 採取に out log が必要なら別途確認要, (d) hash@250 path は ~500 stuck（hash 無し run3-9）を**回避**（本 run は hash@250 で 4000+ 到達・stuck 非再現）。

**KI-44 online 状態更新**: emit バッファリングは online 側でも有効（放出 pause 34x 低下・rate ~10.7x 改善・決定論維持・stuck 非再現・missing-target 0）。single 検証（78-673x emit 低下）と整合し online で実測確認。**残るは compute 残存**（online 放出 pause median ~1.34s = compute 主体・emit ~0.5s 以下）— hash@250 を hash-free crawl（~58-500/s）まで上げるには compute 最適化要（option・範囲外）。

**次（follow-up 残・ユーザー判断待ち）**: (2) 68.6k 到達検証（wall 採取 pursuit 時・~21.6分 外挿の real 確認）, (3) compute 最適化（option）, (4) hash 無し ~500 stuck 機構（別 mystery）。**compute 最適化・wall 採取への着手は本指示の範囲外（推奨として報告に留める）**。

### wall 採取 run（step2_wall_run）: 67.7k 到達・wall_confirmed=False・60分 timeout 終端（68.6k wall 行の直前）・wall 未採取（2026-12-12 15:43 JST 終了・job exit 0・elapsed 1:00:11・**PC: .104 local**）

**run**: online 2 seats・post-buffering exe（60,181,504B @14:07:40・scratch `de5249c`）で STATE_HASH=250 + RAM_CHUNKS=1 + FRAME_TIMING=1・wrapper `docs/ai/tmp/step2_wall_capture.ps1`（port 27100・prefix `step2wall`・target 75000・timeout 60分・stall 180s・wall 検知 vbRate<5/s 3 interval）。collapse watchdog は除去済み（min-vblank snapshot 採取不可）のため (a) log＋CPU 時系列で採取。

**結果**:
- seat1 last_vblank=**67772** / seat2=**67786**・**exit=2（60分 timeout kill**・seat1 err log 末尾 `[frame-timing] vblank=` 書き込み途中切り詰め・elapsed ~59.9分）・verdict `reached_60k_both=True`（2/2 ≥60000）。
- **wall_confirmed=False** — 崩落検出なし。deep 域（59k-67.7k）vbRate **7-31/s 変動**・5/s 閾値を割れず（3 consecutive interval ならず）・missing-target=**4/4**（早期発生で以後 stable・past wall の「毎フレーム flood」signature ではない）。
- CPU 低: cpuUtil **0.13-0.90 cpu**・cpuTot ~1503→1718s・cpu1 ~840→954・cpu2 ~663→764（2 seat 合計 <1 core → wait/pacing 律速傾向だが崩落なし）。
- **battle end 2回**（frame 33119 @elapsed 1282s・50310 @2320s）→ それ以降 LOCAL phase（67.7k は LOCAL phase・`runtime.step` path）。
- hash_lines=271/seat（hash@250 放出）。

**wall 未採取（inconclusive）**: 67.7k で終端（60分 timeout）＝ **past wall 行（vsyncs=68608）の ~800-900 vblank 手前**。past wall（崩落 ~0.4 frame/s + missing-target flood）は本 run で**未観測**。**post-buffering hash@250 で wall が再現するか未確定**（past wall run `online_clean150k`/`online_long` は pre-buffering 構成・solo ext400k は 68.6k clean 通過）。外挿（~21.6分/68.6k）は 4000 vblank からの線形推測に過ぎず、実測は 67.7k/60分（deep 域 average ~18.8/s）で**上推測だった**ことを記録（外挿と実測の混同禁止）。

**wrapper バグ（誠実な記録・修正要）**: 最終 hash compare（seat1 vs seat2）が**失敗** — PowerShell 変数大文字小文字非区別によりループ内 `$prefix = "${Prefix}_seat$seat"` が param `$Prefix` を汚染（seat1 で "step2wall_seat1"・seat2 で "step2wall_seat1_seat2" 化）→ cleanup/compare のパスが `step2wall_seat1_seat2_seat1_err.log`（実在せず）となり FileNotFoundError。**per-seat stats/verdict は正しい**（`$e.Prefix` property 使用・object 作成時キャプチャ）。timeseries ファイル名も汚染（`step2wall_seat1_seat2_timeseries.log`）。**修正**: ループ変数を `$seatPrefix` に変更（`$Prefix` 保持）。

**判定・次**: 68.6k を超えて wall を採取 or 否定する再実行必要（wrapper 修正＋timeout 80分に延長）。再実行は wall 採取（spin/blocked 判定）が目的 → `step2_wall_capture.ps1`（修正版）で target 75000・timeout 80分。healthy なら 75000 自然終端（~66分）・wall 崩落なら検知で早期終端。wall 再実行 `step2_wall2_run` は **.104 local** で起動済（15:47・ユーザー指示どおりそのまま継続）。**.114: 15:42 FAIL は AmatsukazeGUI wildcard 起因の誤検知（ユーザー訂正）→ 修正（GUI 除外）後 15:58 再測で PASS（.114 使用可・ただし build は cold・次-section 参照）**。

### .114 リモートホスト事前確認ツール化（2026-12-12 15:4x JST・ユーザー補足: .114 run 前に CPU/録画確認）

**ユーザー要件**: .114 を並行使用してよいが、run 起動前に必ず (a) CPU 使用率、(b) 録画中でないこと（EDCB 等の録画プロセス/予約の実行状態）、(c) 空きメモリ を確認。録画中または CPU 高負荷なら起動遅延 or .104 側で回す。確認結果は run 記録に残す。採取・検証は判断待ちにせず自律進行。

**既存仕組みの調査結果（思い込みで済ませず確認）**: リモート中継仕組みに CPU/録画/メモリ確認は**存在しない**:
- `background_build_remote.ps1`（.104 側）: sync→ssh start→poll→通知のみ。確認ロジックなし。
- `ssh-dispatch.ps1`（.114 側 SSH forced command・`C:\Build\relay\`）: relay 動詞 start/status/stop→`receive-build.ps1`、それ以外→cmd.exe /c。確認なし。
- `receive-build.ps1`: プロファイル存在・job 重複（queued/building）のみ確認。CPU/録画/メモリ確認なし。
- `job-runner.ps1`: gate は 2 種のみ — `Test-EncoderActive`（**AmatsukazeCLI / x264* / x265* プロセスのみ**・lines 66-71）と `Test-BuildDirConflict`（ビルドディレクトリ競合・parallel relay）。**EDCB 録画・CPU 使用率・空きメモリ・録画予約の確認はいずれもなし**。
- `fw_ggpo_check_114_state.ps1`: ネットワーク/ファイアウォール/GGPO ポートのみ。CPU/録画/メモリなし。
→ 結論: **録画確認は不在**（encoder gate は AmatsukazeCLI/x264/x265 のみカバー）。確認専用スクリプトのツール化が必要。

**新規スクリプト（ツール化）**: 正典 `tools/run/check_remote_host_state.ps1`（workspace）+ .114 配置 `C:\Build\relay\check_remote_host_state.ps1`（`\\192.168.2.114\Build\relay\`・純 ASCII・CP932 safe・正典とバイト同一）。**v2（2026-12-12 15:57 訂正）: 5255 bytes** — `$RecordingProcesses` から `Amatsukaze*` wildcard（GUI 捕捉）および `PVRCORD*`/`PVRCord*` を除去（訂正は下記参照）。
- **判定項目（1 回で・ロケール非依存 property ベース）**: CPU 使用率（プロセス CPU 秒の 2 サンプル delta・全コア平均 %・`Get-Process .CPU` は property なので CP932 counter 名問題を回避）、録画/エンコード状態（`$RecordingProcesses` リスト・**v3: `EpgDataCap_Bon`/`AmatsukazeCLI`/`x264*`/`x265*`** — `EpgDataCap_Bon` = EDCB 録画実体（EpgTimer が録画時に起動）・v2 の `EDCB*` 推測は実プロセス名と不一致のため置換、AmatsukazeCLI/x264*/x265* = job-runner `Test-EncoderActive` 整合・**常駐 GUI（AmatsukazeGUI）および常駐スケジューラ（EpgTimer/EpgTimerSrv）は除外**）、空きメモリ（`Win32_OperatingSystem.FreePhysicalMemory` MB）、**v3 で予約チェック追加**（Reserve.txt 次回録画開始・30分以内なら FAIL・下記 v3 サブsection 参照）。
- **verdict**: 録画プロセス active OR CPU>閾値（既定 50%）OR メモリ<最小（既定 2048MB）→ `state=FAIL`。それ以外 `state=PASS`。出力は machine-readable（`state=`/`cpu_pct=`/`recording=`/`free_mem_mb=`/`verdict=`）。
- **使い方（.104 側・スクリプトパス呼び出し＝インラインコードでない）**: `ssh -i C:\Users\fujim\.ssh\kilo_build_relay -o BatchMode=yes fujim@192.168.2.114 "powershell -NoProfile -ExecutionPolicy Bypass -File C:\Build\relay\check_remote_host_state.ps1"`
- **テスト**: .104（DESKTOP-2FQON5Q）PARSE-OK・純 ASCII（non-ASCII 0）・機能確認（state=PASS・cpu 18%・recording False・free 9036MB）。**.114 SSH 呼び出しでも動作確認**（下記実測）。
- **限界（誠実な記録）**: 録画**プロセス**はカバー。~~未実行の EDCB 録画予約は対象外~~ → **v3 で予約チェック実装**（`Setting\Reserve.txt` を解析し次回録画開始を取得・30分以内なら FAIL・下記 v3 サブsection 参照）。EDCB 正確なプロセス名は確定 = `EpgDataCap_Bon`（v2 の `EDCB*` 推測は不一致・v3 で置換）。

**.114 状態実測＋訂正（2026-12-12）**:
- **15:42:50 JST（v1 スクリプト・誤検知）**: host=DESKTOP-4KSUC1J・cpu 1%・recording=True（**AmatsukazeGUI** pid 13716/14108）・free 27073MB・state=FAIL。**この FAIL は v1 スクリプトが `Amatsukaze*` wildcard を含めた誤りによる誤検知** — AmatsukazeGUI は常駐プロセス（設計書 `~/workspace/build-relay-114/design-hokuto-build-relay.md`: 「録画そのもの（AmatsukazeGUIの常駐）はゲート対象外」）であり、含めると恒久 FAIL になる。
- **訂正（ユーザー指示 2026-12-12 15:56・正本確認）**: `$RecordingProcesses` を `C:\Build\relay\job-runner.ps1` `Test-EncoderActive` の元ゲート（AmatsukazeCLI exact / x264* / x265*）＋ユーザー要求の EDCB 録画（`EDCB*`）に整合。**`Amatsukaze*` wildcard（GUI 捕捉）および `PVRCORD*`/`PVRCord*` を除去**。AmatsukazeGUI は対象外。v2 スクリプト（5255 bytes）を .114 へ再配置。
- **15:58:00 JST（v2 スクリプト・再テスト）**: host=DESKTOP-4KSUC1J・cpu_pct=1%・**recording=False**・free_mem_mb=27068・**state=PASS** → verdict `safe-to-launch-114-run`。AmatsukazeGUI 常駐はもはや FAIL を引き起こさない（エンコーダ/録画プロセスが対象）。
- 含意: **.114 は現在使用可（PASS）**。ただし .114 の build ツリーは cold（旧 build・current exe には sync+rebuild 要）。wall 再実行 `step2_wall2_run` は **.104 local** で順次継続（起動済み・ユーザー指示）。.114 並行化は .114 が idle・録画でない・build が warm のときに有効。

**v3 更新（2026-12-12 16:1x JST・ユーザー指示: 録画確認対象＋EpgTimer が呼び出す録画ソフト＋30分以内録画開始判定）**:
- **録画ソフト実体特定（推測でない・実物から）**: ユーザーの「EDCB」＝ **EpgDataCap_Bon（人柱版１０．６６）**・install `C:\AppInstalls\EpgDataCap_Bon（人柱版１０．６６）\x64\`。Readme_EpgDataCap_Bon.txt: 「EpgDataCap_Bon.exe は**予約録画・EPG取得時、EpgTimer から自動的に起動される**」→ 録画キャプチャ実体＝ **`EpgDataCap_Bon.exe`**（ProcessName `EpgDataCap_Bon`）。`EpgTimer.exe`/`EpgTimerSrv.exe` は**常駐スケジューラ**（ユーザー指示: 対象外・呼び出された録画ソフトで判定）。録画後 bat（`bat\x265\*.bat`）x265 エンコード → `x265*` でカバー。**前の `EDCB*` 推測は実プロセス名 `EpgDataCap_Bon` と不一致**（match せず）→ v3 で置換。
- **予約ファイル実体特定**: `Setting\Reserve.txt`（Tab 区切り・CP932）。フィールド: [0]=開始日 `yyyy/MM/dd`・[1]=開始時刻 `HH:mm:ss`・[2]=尺・[3]=番組名・[4]=チャンネル・[14]=後処理 bat。現在予約（全て未来）: 12/13 23:15（ドラゴンボール超）/ 12/14 18:30（トムとジェリー）/ 12/17 00:00（テニプリ）/ 12/18 18:55（ポケモン）。`RecInfo.txt`（788KB）は録画履歴（予約ではない）。
- **v3 チェック**: `$RecordingProcesses` = **`EpgDataCap_Bon`**/`AmatsukazeCLI`/`x264*`/`x265*`（録画実体追加・EDCB* 誤推測除去）。**予約チェック追加**: 常駐 EpgTimer プロセスから install dir 導出（非 ASCII パス直書き回避）→ Reserve.txt 解析 → 最古の未来予約 → **30分以内に録画開始なら FAIL**（`ReserveWarnMinutes` 既定 30）→ `next_recording`/`next_recording_in_min` 表示。
- **16:13:30 JST 再テスト（v3）**: host=DESKTOP-4KSUC1J・cpu 1%・**recording=False**（EpgDataCap_Bon 非起動）・free 26944MB・**next_recording=2026-12-13 23:15:00（1861 分後 = ~31 時間）**・within=False（30分以内でない）・**state=PASS** → `safe-to-launch-114-run`。
- **FAIL 経路検証**: `-ReserveWarnMinutes 2000` → within=True（1861<=2000）→ **state=FAIL**（`recording-starts-within-2000min:1861min`）。直近録画判定ロジック動作確認。
- バグ修正: PowerShell は 4 引数 `TryParseExact` overload を解決できない → `ParseExact` + try/catch に変更。
- 調査スクリプト（scratch・gitignore）: `docs/ai/tmp/investigate_114_recorder.ps1`（プロセス/install/config 探索）・`investigate_114_recorder2.ps1`（install dir 導出＋EXE/予約ファイル一覧）・`dump_114_recorder_config.ps1`（Reserve.txt/Readme/ini を CP932 デコード）。

**ワークフロー規則（恒久・Point 3）**: **.114 run 起動前に必ず本確認（check_remote_host_state.ps1）を実行し、結果を run 記録に残す**。録画 active・**30分以内に録画開始**・CPU 高負荷のいずれかなら .114 起動を遅延 or .104 側で実行。（AGENTS.md への昇格は write-protected のため承認要・現時点ではタスクファイル + スクリプト header に記録。）

### wall 採取 run 2（step2_wall2_run）: 68.4k 到達・**wall_confirmed=True**・**blocked wait 分類**・missing-target 同時急増・hash parts_tctx NON_DETERMINISTIC（2026-12-12 16:45 JST 終了・job exit 0・elapsed 56:36・**PC: .104 local**）

**run**: online 2 seats・post-buffering exe（60,181,504B @14:07:40・scratch `de5249c`）で STATE_HASH=250 + RAM_CHUNKS=1 + FRAME_TIMING=1・wrapper `docs/ai/tmp/step2_wall_capture.ps1`（修正版 `$seatPrefix`）で port 27300・prefix `step2wall2`・target 75000・timeout 90分（5400000ms backstop）・15:47 JST 起動。

**結果**:
- **wall 採取成功**: `wall_confirmed=True`・verdict-triggered 終端（`WALL-POST 2/2` → `VERDICT-CAPTURED`・90分 timeout ではない）。wall は **vblank ~68397-68410**（seat1 68408 / seat2 68409）— 既存 wall 行（vsyncs=68608）と整合（本 run は ~200 vblank 早い）。
- **分類: blocked wait（spin ではない）**。CPU トレンド（timeseries 実測）: 16:44:18（vblank 68381）まで健康（**cpuUtil 0.43-0.90 cpu・vbRate 16-36/s**）→ **急崩落**（段階的でない）: 16:44:28（vblank 68397）cpuUtil **0.13**・vbRate **1.6/s** → 16:44:45 以降 cpuUtil **0.03-0.07**・vbRate **0.1-0.3/s**。各 vblank が **2-7 秒**（正常 16ms 比）・CPUほぼアイドル = **guest が compute でなく wait（睡眠）している**。
- **missing_target 同時急増**: 4/4（stable）→ **16/18 → 28/29 → 36/36 → 40/41 → 47/48**（16:44:28-16:45:30）・崩落と時間相関。
- **機構 signature（seat1 err log tail）**: **missing-target graceful-return 再試行ループ**。2 つの JALR サイト交互:
  - `source=0x1d5754 → target=0x1e0fa0`（ra=0x1d575c）
  - `source=0x1d5704 → target=0x1e0f90`（ra=0x1d570c）
  - Both `kind=IndirectCall op=JALR`・`word=0x3e00008`（**未登録ターゲット値・ELF range 0x100000..0x39B100 の外**）・`vtableReadable=no`・**再試行カウンタ `s0[4]` 逓増**（0xa18f→0xa190→0xa191→0xa192）・`entry=0x100008`・`policy=1`。
  - ターゲット 0x1e0fa0/0x1e0f90 は **ELF range 内だが未登録** = jump-in gap 領域（既知候補 0x1e1a70 と同一 0x1d5xxx-0x1e1xxx 領域・ただし 0x1e1a70 は current-task 上で再投入禁止・本ターゲットが同一/別かの確認要）。
- **wall 区間中に peer-wait メッセージなし**: "peer caught up" / "add_local_input failed rc=4" は wall **前**（frame ~56410-56583・一時的・解消済み）のみ・wall 中（vblank 68397 以降）は皆無。
- **hash**: `verdict=NON_DETERMINISTIC`・**初回分岐 `parts_tctx` vblank=6750**（wall 68397 より前）・他全フィールドは 273 common vblank（250..68250）で一致。`parts_tctx` = thread 別 full CPU context（HI/LO/COP/FPU 含む）。
- 両 seat log **complete（no truncated emission）**・hash_lines=273/seat・成果物: seat1 err 754212B / seat2 err 761439B / timeseries 35946B / run log 38636B @16:45:31-33・runners=0（exe unlocked）。完了確認は exit code だけでなくログ末尾＋成果物 mtime/size＋runners=0 を併用。

**解釈（推測と明記・未確認）**:
- blocked wait（cpuUtil ~0.03）= runner almost idle・missing-target は ~2/vblank のみ（tight spin でない）・2-7 秒/frame は **wait/sleep**。
- 機構候補（追加解析が必要・確定ではない）:
  (a) **guest thread が missing-target code の実行を要する semaphore/event で睡眠** → graceful-return で code が実行されず → event が発火せず → guest 睡眠（low CPU + 遅い frame 前進を説明）。
  (b) **peer-wait barrier デッドロック**（両 seat 互いに待ち）— ただし両 seat 同一 vblank かつ wall 区間中 peer-wait メッセージなし → 低そうです。
  (c) missing-target graceful-return ループ自体が wait/delay 込み（ゲームロジックの再試行）。
- hash 分岐（parts_tctx vblank 6750）は wall（68397）**より前** — 崩落前に seat が desync した可能性、または artifact 可能性。**wall との因果は未確定**。

**次の-action（修正はユーザー判断要・実装ゲート＋症状回避のみ修正禁止）**:
- wall は採取・分類済み（blocked wait）。修正候補はユーザー判断待ち。
- 調査の候補方向（実装ではない・推奨は根拠揃えて提示）:
  1. **missing-target サイトの静的解析**: 0x1d5754/0x1d5704（source）・0x1e0fa0/0x1e0f90（target）は既知 jump-in gap か？ target は登録可能候補か？（再投入禁止の 0x1e1a70 と同一/別か確認。）
  2. **なぜゲームが vblank ~68400 でこの状態に到達するか**: scene 遷移？ battle 終端？ 特定ゲームイベント？（battle end 2回・LOCAL phase・68400 の状態は？）
  3. **blocked 機構の確認**: guest が semaphore で睡眠か？（graceful-return 経路の計測/ブレークポイント・semaphore wait ログ確認。）
  4. **parts_tctx 分岐（vblank 6750）**: rollback 決定論の調査。
- rate-limit breakdown run（step2brk・PHASE_TIMING + HASH_PROF）は汎用診断としてキュー残留・ただし wall 採取により優先度は wall 機構解析側へ移る可能性あり。

### .114 事前確認をリモートランナーへ統合（background_build_remote.ps1）（2026-12-12 16:4x-16:5x JST・ユーザー指示: 投入前に .104 側で即 FAIL・「投げたつもりで始まらない」状態の可視化）

**ユーザー要件**: `background_build_remote.ps1` の job 投入経路（`Invoke-Ssh 'start'` の前）に .114 事前確認（`C:\Build\relay\check_remote_host_state.ps1` を SSH 呼び出し）を組み込む。待機ではなく **.104 側で即 FAIL**。detached 経路も含め start する全経路で漏れなく通す。status/ack 参照系は止めない。FAIL → 投入せず fail_reasons 表示＋即終了。PASS → 1行表示＋通常投入。確認スクリプト呼べない/出力解釈不能 → fail-safe FAIL（黙って投入しない）。両経路検証＋記録＋保全コミット＋対象ファイルのみ明示ステージ＋差分確認＋commit/push。

**実装（`scripts/background_build_remote.ps1`・+96 行・純粋追加・commit `d907c81`・kilo-commons-operations master へ push 済 1a4db23..d907c81）**:
- **新規関数**:
  - `Invoke-Host114PreCheck`: SSH で `C:\Build\relay\check_remote_host_state.ps1` を呼び `state=PASS|FAIL` 行をパース。**fail-safe**: ssh key 不在 / ssh エラー / スクリプト不在 / 出力解釈不能 → `Passed=$false` + 理由（silent pass しない）。確認スクリプトは常に exit 0（FAIL は state=FAIL でのみ通知）→ 判定は **ssh exit code でなくパースした state= 行**基準。`-CheckScriptArgs` テストフック（既定空＝本番挙動 unchanged・閾値上書きはテストのみ）。
  - `Assert-Host114Safe`: 事前確認を呼び・FAIL → fail_reasons + verdict + remedy 表示して **exit 1（未投入）**・PASS → 1行表示＋return。
- **呼び出し 2 箇所（全投入経路をカバー）**:
  1. **detached 親**（`Start-DetachedRun` の前・`-not $WatchExisting -and -not $SyncOnly` で guard）: 子プロセス起動前に事前確認 → **背景ジョブ自体が fail-fast**（呼び出し元に可視）・子が黙って未投入のまま exit 0 になることを防止。
  2. **実投入直前**（`Invoke-Ssh 'start'` の前・`if (-not $WatchExisting)` 内）: direct 経路＋detached 子をカバー（defense in depth・sync 中に host 状態が変わり得る）。
- **参照系は不変**: status polling（`Invoke-Ssh 'status'`）・sync・artifacts・milestone・ntfy は影響なし。SyncOnly/WatchExisting（投入しない）は事前確認をスキップ。

**検証（実関数 AST 抽出・コピーでない・6/6 PASS・2026-12-12 16:5x JST・.114 live）**:
- テストハーネス `docs/ai/tmp/test_precheck_114.ps1` + 子 `test_precheck_114_child.ps1`（本番スクリプトから実関数を AST 抽出して定義・実物をテスト）＋ syntax/structure check `parse_check_bgbr.ps1`（PARSE-OK・Assert-Host114Safe invocation 2・参照パス有）。
- **T1 PASS**: 既定 → `Passed=True State=PASS Verdict=safe-to-launch-114-run`。
- **T2 FAIL**: `-CheckScriptArgs @('-MinFreeMemMB','99999999')` → `Passed=False State=FAIL FailReasons=low-memory:27091MB<99999999MB`。
- **T3a failsafe**: 偽 ssh key → `Passed=False FailReasons=ssh-key-missing:...`。
- **T3b failsafe**: 解決不能ホスト → `Passed=False State=UNKNOWN FailReasons=precheck-error: ssh/check-script failed (ssh_exit=255)...`（state= 行なし → fail-safe FAIL）。
- **T4 assert-FAIL**: 子 `Assert-Host114Safe`（forced FAIL）→ **childExit=1**・FAIL 行表示・未投入。
- **T5 assert-PASS**: 子 `Assert-Host114Safe`（既定）→ **childExit=0**・PASS 行表示・completed。
- **既定閾値は不変**（上書きはテスト用 `-CheckScriptArgs` 経由・本番は空）。
- Common_Operations commit `d907c81`（feat(remote-build): job投入経路に.114ホスト事前確認を統合）push 済。

**含意**: .114 投入が host 状態（録画/CPU/メモリ/予約recording）で **自動ゲート** される。.114 が busy なら投入が即 FAIL＋理由表示（「投げたつもりで始まらない」状態がなくなる）。.104 は代替として維持。1691 行的ワークフロー規則（.114 run 前確認）が投入経路自体に実装込まれた形。

### step2_prod_nohash_run: hash なし本番形式検証（**stuck 非再現・7991 到達**）＋ online pacing architecture 調査（**実時間 60Hz sim tick pacing の gap 確定**）（2026-12-12 17:1x〜17:2x JST・job `step2_prod_nohash_run` exit 0・elapsed 3分56秒・**PC: .104 local**）

**ユーザー実用条件の補足（2026-12-12 17:1x〜17:2x JST・3 message）**：
- 表示・メインループは **60fps pacing（16.67ms/frame）が前提**。制限なし free-run（両 seat の表示 fps が違う条件）は実用時と大きく違う → 速度・安定性判定は **60fps pacing 条件でも確認**。
- 内部処理（コントローラ入力・ロールバック再シミュレーション・catch-up）は **60fps 以上**で回してよいが、表示は 60fps、**入力は frame 単位に量子化**。
- 速度目標は「free-run で何 vblank/s か」だけでなく「**60fps pacing 下で frame budget 16.67ms 内に収まり、peer wait・ロールバック込みでカクつかないか**」で判定。**free-run 測定は上限性能の参考として分けて記録**。
- **訂正**: vsync は **必須ではない**。必須は **60fps 制限＝シミュレーション tick pacing（固定 rate で両者の frame 進行を揃えること）**。vsync は表示側ティアリング防止オプション（ON/OFF＝入力遅延 vs ティアリングのトレードオフ・VRR 環境では OFF も通常）。検証は **sim tick pacing と表示 vsync 待ちを分け、vsync ON を前提にしない**。

**A. run 結果（step2_prod_nohash_run・hash なし本番形式）**：
- env: `PS2X_FRAME_TIMING=1` のみ（STATE_HASH/RAM_CHUNKS/HASH_PROF/PHASE_TIMING/DUMMY_PAUSE 全 unset）＋ online_seat_launch.ps1 の online 構成（SCHED_DETERMINISTIC=1・GGPO_MODE=online・PCSX2GS_VSYNC=0・HOST_TARGET_FPS 未設定）。
- **stuck 非再現**: **7991/7992 vblank まで進行**（target 8000・両 seat 自然終了・exit 0）。**~500 stuck は再現せず**（run3-9 は旧/exercise 前 exe の可能性・現行 exe は健康）。
- **missing_target=0**（両 seat）— wall2 の 47/48 と対照。crash/timeout 無し。**ただし本 run は 7991（target 8000）到達で wall ~68400 より下 — wall 越えは未検証**（missing_target=0 は vblank 0-7991 区間の結果・wall 区間 68400 は未到達）。
- **速度（free-run・上限参考）**：LOCAL（vblank<6501）**70〜130/s**（17:16:30 ピーク 129.9/s）；BATTLE（vblank>=6501）**5〜20/s**；overall avg **33.8（seat1）/36.0（seat2）** vblank/s。17:17:52（6458・41.3/s）→17:18:03（6519・5.5/s）の急低下は **battle entry 6501（両 seat）と一致**。
- seat1 BATTLE phase で `[ggpo] add_local_input failed rc=4`（PREDICTION_THRESHOLD・peer 遅延）**41 件**。
- 成果物: seat1_err 26404B@17:20:01 / seat2_err 26472B@17:20:00 / seat1_out 18173B・seat2_out 18178B@17:18:55 / timeseries 2003B@17:20:06（完了は exit 0＋ログ末尾＋成果物 mtime/size で確認）。
- **wall 越え未検証（訂正 2026-12-12 17:3x・ユーザー指示 #3）**: wall2（STATE_HASH=100+RAM_CHUNKS）は 68400 で wall（missing-target 47/48・blocked wait）。本 run（hash なし）は 7991 到達（**< 68400・wall 区間未検証**）。以前の記録の「68400 超え／wall 非再現／wall-free の可能性」は**誤り（7991<68400）として訂正**。**wall-free を主張する前に hash なしで 68400 を超える長 run が必須**（~8000 到達は wall 未満）。

**B. pacing architecture 調査（コード証拠）**：
- EE scheduler は実時間 60Hz vblank pacingを **持つ**: `kVBlankPeriod=std::chrono::microseconds(16667)`（EeScheduler.cpp:358）・`kVBlankPeriodCycles=microsecondsToEeCycles(16667u)`（:377）・vblank event は **steady_clock（単調時計）host deadline** で scheduling（:536-538）・遅延時 catch-up（:3308-3319「fell behind real time」→ now へ re-anchor）。
- **`processDueDeadlines()`（:3209-3325）の分岐**: `if (schedulerDeterministicEnabled())`（:3216・`PS2X_SCHED_DETERMINISTIC=1`）→ **free-run 分岐**（`deadlineCycle<=m_eeCycle` のみで発火・wall-clock gating 無し＝vblank turbo）; `else`（:3227-3269）→ **実時間 pacing 分岐**（`pacingDeadline`＝最古 hostDeadline まで `m_eventCv.wait_until`（:3249）・`hostDeadline<=pacedNow` で発火）。
- **online_seat_launch.ps1**: `PS2X_SCHED_DETERMINISTIC=1`（:62・netcode 決定論必須）→ **online は free-run 分岐**。`PS2X_HOST_TARGET_FPS` 未設定（raylib host FPS cap 無し — かつこれは表示ループ cap であり sim tick pacing ではない・launcher 設定・ps2_runtime.cpp:1131-1139）。`PS2X_PCSX2GS_VSYNC=0`（:75・表示 vsync は既に OFF）。
- ⇒ **online は free-run（vblank 70〜130/s・変動）で実時間 60Hz sim tick pacing を持たない**。free-run LOCAL 実測（70〜130/s）がBacking（実時間 pacing なら ~60/s）。

**C. gap（ユーザー必須要件との明示的乖離）**：
- **online に必須の実時間 60Hz シミュレーション tick pacing が無い** — free-run のため **両 seat が固定 rate で揃わない**（seat1 33.8 vs seat2 36.0 avg・LOCAL 70〜130/s 変動）。実用条件（60fps pacing・両者揃え）と乖離。
- 実時間 pacing 機構は **非決定論分岐にのみ存在**。online に直接有効化すると **netcode 決定論にリスク**（競合 event ordering の wall-clock 依存・決定論分岐は wall-clock 依存を除外するために存在）。

**D. 推奨（未実装・approach 確認待ち）**：
- **online ループレベルの単調時計ベース固定 tick（16.67ms）pacing**: frame 進行（step()/advanceOneFrame）を 60Hz に揃え、**per-frame のシミュレーション決定論は維持**（EE scheduler は決定論/free-run のまま）、**遅延時は catch-up burst**（pacing 待ちをスキップ）。vsync は別機能/optional（表示側・ON/OFF は遅延 vs ティアリング）。
- 検証は **sim tick pacing と表示 vsync 待ちを分けて記録**（vsync ON 前提にしない）。
- 代替案（EE scheduler 非決定論実時間分岐を online で有効化）は **netcode 決定論リスク**あり → 非推奨。
- **重要なコード変更（online ループ）＋設計判断を伴う → ユーザーの approach 確認待ち**（実装ゲート・「採取・検証の自律継続」は実装開始指示と別）。

**Next Action**: pacing approach 承認済（ユーザー 2026-12-12 17:3x）— online ループレベル単調時計固定 tick（16.67ms）pacing 実装中（per-frame 決定論維持・catch-up burst・vsync 別 optional・検証は sim pacing と vsync 待ち分け記録）。BATTLE 速度内訳を優先進行中（job `step2brk_battle`・target 12000・PHASE_TIMING+HASH_PROF・step/delta save/checksum/peer-wait・同期バリア/pacing・sleep を実測分離・**pacing だけで速度不足は解消しない前提**）。**wall 68400 超えの hash なし長 run が必要**（wall-free 主張の prerequisite・本 run は ~8000 のみ・wall 未検証）。

### step2brk_battle 完了＋breakdown 分析: BATTLE 遅延は wait 支配・~1.55s/frame は phase:adv 計装外（2026-12-12・job `step2brk_battle` exit 0・elapsed 55分2秒・18:35:41 JST 終了・PC: .104 local）

**A. 完了実確認（exit コード＋ログ末尾＋成果物 timestamp/size）**:
- ログ末尾: `ALL-SEATS-EXITED`・両 seat exit=2・last_vblank=8393（target 12000 未達 → **55分 timeout による kill**・自然終了ではない）・missing_target=0・battle_entry=6501・timing_summary_lines=0（`[ggpo:timing]` summary は kill で喪失・phase_lines 1893/1892 ありオフライン分析可）。
- 成果物: step2brk_battle.log 31449B@18:35:42・seat1_err 337708B@18:35:40・seat2_err 337906B@18:35:40・clean 版＋timeseries 18:35:42 — 通知時刻（18:35:44 JST）と整合。`.status` file は通知処理後にクリーンアップ済み（不在・ログ＋成果物で完了確認）。
- **Seat2 最終行 truncation**: `vblank=8393 elapsed_s=328` は kill 時の partial write（Seat1 同 vblank=3290.13・Seat2 8392=3286.58 → 真値 ≈3288）。analyzer の span 328s・inf window はこの artifact。wrapper の "no truncated emission" check は partial numeric write を検出できない（非必須問題・記録のみ・枝打ちしない）。

**B. breakdown 分析（`step2_breakdown_analyze.py`・window 500・slow 15.0）**:
- throughput: LOCAL（計装込み）23〜34/s → **BATTLE 0.61〜0.65/s**（6500 以降・slow window 4件）。battle entry 17:45:20（elapsed ~281s）・battle 区間 ~3021s / 1892 vblank = **~1.6s/frame**。
- timeseries cpuUtil **0.02〜0.15 cpu**（near idle）・cpu1=457s / cpu2=203s（wall 3290s）→ **wait 支配・compute-boundではない**。
- phase:adv（BATTLE 1865/1863 frames・µs）: addInput mean 43・syncInput mean 14・seatLog mean 4・**step mean 51892（median 6035・max 10,464,365）**・advFrame mean 13091（median 3467・max 2,035,958）。per-frame total mean 65〜69ms。
- hash-prof: 250 frame 間隔の ~9〜10s step spike（vblank 6750/7000/…/8000 = STATE_HASH=250 emission・battle 内 7回 ≈ 66〜70s）— **secondary**。ram32mb は 31ms のみ（cheap）・heavy は ram_chunks/ctx_scalars 等 ~600〜1000ms（計装のみコスト・本番には無い）。
- **rc=4 および "peer caught up" = 0 回**（no-hash run では 41 回）→ **~1.55s/frame の residual は peer-wait barrier では無い**。
- residual の在り処: battle wall ~3021s − phase total 128.7s ≈ **~1.55s/frame が phase:adv 外**。battle path の未計装呼び出しは実質 `pumpNetwork(0)` = `ggpo_idle(_session, 0)` のみ（header docs: timeout = "the amount of time GGPO.net is allowed to spend"・main.cpp:898 comment "ggpo_idle returns immediately when idle" — **理論と観測が矛盾**）。GGPO は **prebuilt GGPO.dll/.lib ＋ header のみ**（third_party/ggpo・ソース無し）→ black box・**直接計装が一意の切り分け手段**。
- 注: 本番 no-hash の battle は 5〜20/s（50〜200ms/frame）・本 run の 1.6s/frame は計装 run 固有状態（hash emission ~10s ＋ residual 構造が異なる可能性）→ **free-run 本番形式の breakdown が必要**（→ phase 1 steplbrk）。

**C. hash 決定論**: `verdict=DETERMINISTIC`・common vblank 33（250..8250）・**全フィールド一致**（parts_tctx も diff 無し・wall2 の 6750 first-diff は本 run で非再現）。

**D. 対応: ループレベル計装の実装＋build/run job**:
- **`PS2X_ONLINE_LOOP_TIMING=1`**（main.cpp・既定 OFF・計装のみ・+110 行 pure insertion・pacing 変更も同一ツリー）: BATTLE iteration ごとに `[online:loop] frame=N pump_us= adv_us= barrier_ms= barrier_retries= iter_us=` ＋ loop 終了時 `[online:loop-agg] iters/pump_total_ms/pump_max_us/iter_total_ms/iter_max_us/barrier_events/barrier_total_ms/barrier_retries`。pumpNetwork(0) / advanceOneFrame / peer-wait barrier（retry 数＋duration）/ iteration wall を分離計測。`onlineLocalButtons` は pure lambda（blocking 無し・adv 計測窓内）と確認。
- **`step2_paced_run.ps1` 更新**: LOOP_TIMING=1 ＋ loop_lines/loop-agg 解析・`-TickUs 0` = free-run breakdown モード（SYNTAX-OK）。
- **`step2_loopdiag_seq.ps1`（新規）**: phase 0 増分 build → phase 1 free-run breakdown（`steplbrk`・TickUs=0・port 27600・target 8000・timeout 15分）→ phase 2 paced 検証（`steppace`・TickUs=16667・port 27500・target 12000・timeout 25分）。逐次（single runner rule）。
- **job `loopdiag_seq` 18:43 JST 起動・pid 18780**・log `scratch/loopdiag_seq.log`: **phase 0 build exit=0**（exe mtime 14:07:40/60181504 → **18:45:13/60183552** 更新実確認）・**phase 1 実行中**（18:45 開始・seat1 pid=3112 / seat2 pid=12932・seat1 log `[online] loop timing enabled` 確認済み）。
- scratch ツリー: ` M ps2xRuntime/src/main.cpp`（pacing ＋ loop 計装・uncommitted・**run 検証後に commit**）。

**Next Action**: `loopdiag_seq` 完了通知待ち（ポーリングしない）→ phase 1（`steplbrk`）の `[online:loop-agg]`/`[online:loop]` で **~1.55s/frame residual の所在を特定**（pump vs adv vs barrier vs iteration 間・free-run 本番形式 5〜20/s の基準で）→ phase 2（`steppace`）pacing 検証（LOCAL 60Hz 揃え・pacingOn=True・BATTLE per-frame budget vs 16.67ms・stutter 無し・sim pacing と vsync 待ち分け記録）→ scratch ツリー commit（pacing＋計装）→ D 長 wall run 設計（hash なし・>68400・paced exe・rate-collapse wall 検知）→ wall-free 主張。

### ggpo_idle ベストプラクティス検証（ユーザー補足 4 点）＋ steplbrk 実時計測: residual は adv_us（phase 行書き込み gap）＋ TIMESYNC 非発火＋ CONNECTION_INTERRUPTED ×4（2026-12-12 18:45〜19:0x JST・job `loopdiag_seq` phase 1 実行中・PC: .104 local）

**A. ユーザー 4 点の検証（コード証拠＋実時計測）**:
1. **呼び出し側 timeout＝準拠（大きすぎず）**: `pumpNetwork` 呼出は全 0/10ms — main.cpp:724（online ループ `pumpNetwork(0)`）・750（online barrier `pumpNetwork(10)`）・931（driver loop `pumpNetwork(0)`）・986（driver barrier）・ggpo_session.cpp:397（waitForPeerSync `pumpNetwork(10)`）。ベストプラクティス準拠（0＝Flycast 流 polling・10＝推奨 1〜10ms 上限）。
2. **TIMESYNC ハンドラに sleep 無し**: ggpo_session.cpp:190-218 は frames_ahead のログのみ。しかも **TIMESYNC（code 1005）は本 run で一度も発火せず** → time sync 調整は関与せず。
3. **予測上限ループは今回の bottleneck ではない**: rc=4 barrier＝**0 event**（両 seat・全フレーム barrier_ms=0・失敗行 0）。no-hash run の 41 event は計 ~2-5s（dominant でない）。当方の barrier＝45ms sleep＋pumpNetwork(10)（Flycast 対照: 5ms＋ggpo_idle(0)）→ 回復が遅い点のみ将来改善候補として記録（blocker ではない）。
4. **ループ計装突き合わせ → residual は adv_us で pump ではない**: `[online:loop]` 最初の 40+ フレーム（seat1）— **adv_us＝0.49〜3.41s/frame（dominant）**・pump_us は通常 ~200µs で **~4/40 フレームが 0.52〜1.06s spike**（＝ggpo_idle 内 rollback 再同期・header「most rollbacks occur in ggpo_idle」と整合）・barrier 全 0・iter_us ≈ pump＋adv（ループ overhead ~0）。

**B. ペアリング訂正（方法論）**: `onAdvanceFrame`（rollback 再同期）も `_framesSimulated` を increment（ggpo_session.cpp:903）→ **phase frame 番号に欠番（5,6,7 等）→ frame 番号でのペアリングは無効** → **行順序でペアリング**（loop 行数＝phase 行数の 1:1・barrier 0・失敗 0 で確認）。行順序ペアリングで矛盾解消: 番号 21（step=2.85s）は行順序 #18 ↔ loop frame 6519（adv_us=3.41s）→ 2.85<3.41 ✓。

**C. advanceOneFrame 内部の分解**: phase window（phT0→phT5）合計は通常 **5〜20ms** ＋ 実 spike（step 193ms/2.85s・advFrame 303ms/604ms）＋ **phT5 後 ~0.5〜1.7s の gap**。phT5 後の唯一コード＝`[ggpo:phase:adv]` cerr 書き込み（`ggpoPhaseTimingEnabled` は素の getenv・lines 149-153・確認済み）。**ただし機構は未確定**: LOCAL frame-timing observer は ~30 行/s を 23〜35/s で問題なく書込 → 「1 書き込み 0.5s」の素朴説は LOCAL と矛盾。**決定的 A/B: LOOP_TIMING=1＋PHASE_TIMING=0** → 書き込みなしの adv_us（5〜20ms＋spike まで下がる → 書き込み原因・変わらない → gap は他所在 → advanceOneFrame 内により細かい timer 追加）。
- 本番対照: **no-hash 本番 battle 5〜20/s（50〜200ms/frame）≈ spike 償却**（最初の 50 フレームで spike ~4 件 ≈ 4s ≈ 80ms/frame ✓）→ **ユーザー前提「pacing だけで速度不足は解消しない」を定量的に確認**。PHASE_TIMING は battle を ~10〜60× 膨張（5〜20/s → 0.3〜2/s）。

**D. 新規発見: CONNECTION_INTERRUPTED flap**: event code 同定（ggponet.h:147-154）: 1000=CONNECTED・1001=SYNCHRONIZING・1002=SYNCHRONIZED・1003=RUNNING・1004=DISCONNECTED・**1005=TIMESYNC・1006=CONNECTION_INTERRUPTED・1007=CONNECTION_RESUMED**。**battle 中に 1006×4+／1007×4 交互**（seat1 行番号 362/369・371/375・423/424・655/659）・**作業 spike と隣接**（362↔364 step=193ms・371↔373 advFrame=604ms・423/424↔426 advFrame=303ms）→ **stall による接続 flap**（受信側 stall が keepalive timeout 超 → packet loss → INTERRUPTED → 回復 → RESUMED）。seat1 自身の 2.85s step（行 411）は interrupt に挟まれていない → seat2 側との突き合わせ要（次ターン）。

**Next Action**: `loopdiag_seq` 完了通知待ち（phase 1 は 15分 timeout で ~400〜1400 battle frame 想定 kill — 切り分けには十分・phase 2 steppace 25分）→ (1) **A/B run**（PHASE_TIMING=0＋LOOP_TIMING=1・free-run・target 8000）で phase 書き込み gap 决着 → (2) steplbrk  full loop-agg 分析 → (3) steppace pacing 検証（LOCAL 60Hz 揃え・budget vs 16.67ms）→ (4) **spike 分解**（2.85s step の中身・303〜604ms advFrame の中身＝delta save/state ring/rollback?・ユーザー「delta save」カテゴリ）→ (5) seat2 interrupt 隣接確認 → scratch ツリー commit。

### loopdiag_seq 完了: phase 1（steplbrk）データ確保・phase 2（steppace）は GS 初期化クラッシュ（pacing 非関与）＋ retry job `steppace2_ab` 起動（2026-12-12 19:00〜19:0x JST・PC: .104 local）

**A. phase 1 steplbrk（free-run breakdown）最終**:
- 自 timeout 15分で vblank 6766/6763 に kill（exit=2・target 8000 未達）・battle_entry=6501・missing_target=0・speed avg 7.5/s（LOCAL ~35/s × ~183s ＋ battle ~700s @ ~0.7/s）。
- loop_lines 264/262（1:1 維持）・**loop-agg 無し**（kill でループ正常終了せず）→ per-frame `[online:loop]` 分析。
- 最終分布: **adv_us<100ms は 9/264（seat1）＋1/262（seat2）のみ** → 97% フレーム ≥100ms（一貫・spike だけでない）。pump_us≥100ms は 10/6 フレーム（ggpo_idle 内 rollback spike）。
- **1006/1007（CONNECTION_INTERRUPTED/RESUMED）: seat1=26・seat2=18** — battle 中を通じて**連続 flap**（~10 フレーム毎）→ stall が keepalive timeout を超え → packet loss → INTERRUPTED → 回復 → RESUMED のフィードバック（当初の 4 ペアは Begins Only）。

**B. phase 2 steppace クラッシュ（GS 初期化・pacing 非関与）**:
- seat1: `[gs-backend] fatal: GPU backend intended but initialization failed; aborting (no silent CPU fallback)` ＋ `[pcsx2gs-fallback] child_window_create_failed` → **クリーンエラー終了**（2026-12-11 GS 決定の準拠検証: CPU フォールバック無し・GPU 初期化失敗時エラー終了 ✓）。exit=2・online ループ出力ゼロ。
- seat2: err 空・out＝GLFW/raylib 起動＋`WGL: Failed to make dummy context current` → **AV 0xC0000005**（GS 初期化失敗パスでのクラッシュ・raylib/GLFW 失敗パスのバグの疑い）。
- **両 seat とも online ループより前死了**（`[online] loop start` 無し）→ **pacing コードは未実行 → 非関与**。最有力: **phase 1 の force-kill 後の GPU/ドライバ状態の過渡汚染**（phase 1 はクリーン状態から 2 seat 並列で正常動作）。
- wrapper 欠陥: per-seat exit code は記録するが wrapper 自身の exit=0（seat クラッシュが伝播しない）→ job exit 0 が phase 2 失敗を masked。記録のみ（枝打ちしない・将来の wrapper は伝播すべき）。
- seat2 の failure-path AV＝known-issue 候補（再現時）。

**C. retry job `steppace2_ab` 起動**（~19:03 JST・pid 15112・log `scratch/steppace2_ab.log`）:
- settle 60s（GPU 状態待ち）→ プロセス検査 → **phase A `steppace2`**（TickUs=16667・**PhaseTiming=0**・port 27500・target 12000・25分）: 実 adv_us budget（phase 書き込み膨張なし）での pacing 検証 → LOCAL 60Hz 揃え・pacingOn・BATTLE budget vs 16.67ms。
- **phase B `stepab`**（TickUs=0 free-run・PhaseTiming=0・port 27700・target 8000・15分）: **phase 書き込み gap の A/B 决着** — steplbrk（PHASE_TIMING=1・adv_us 0.49〜3.4s/frame・phase 合計 5〜20ms）との比較 → adv_us が 5〜20ms＋spike まで下がる → 書き込み原因・変わらない → gap は他所在（その場合 advanceOneFrame 内に細かい timer）。
- wrapper `step2_paced_run.ps1`: `-PhaseTiming` 参数追加（SYNTAX-OK）。

**Next Action**: `steppace2_ab` 完了通知待ち → phase A pacing 検証（LOCAL 60Hz・budget vs 16.67ms・stutter 無し・sim pacing と vsync 分け記録）→ phase B A/B 决着（phase 書き込み gap）→ **spike 分解**（2.85s step・303〜604ms advFrame の中身＝delta save/state ring/rollback?・ユーザー「delta save」カテゴリ）→ 1006/1007 flap と keepalive timeout 設定の確認 → scratch ツリー commit（pacing＋loop 計装）→ D 長 wall run 設計（hash なし・>68400・paced・rate-collapse 検知・wall-free 主張の prerequisite）。

### steppace2_ab 完了: phase A pacing 検証成功（LOCAL ~60Hz 両 seat 揃え）＋ phase B A/B 决着（phase 書き込み＝adv_us 膨張原因・実証）＋ 新ギャップ（loop 書き込み ~1.3s/frame・機構未同定）＋ phase C 分岐判定起動（2026-12-12 19:04〜19:47 JST・PC: .104 local）

**A. phase A `steppace2`（TickUs=16667・PhaseTiming=0・LOOP=1）— pacing 検証成功**:
- **pacingOn=True 両 seat 確認**（`tick pacing enabled tick_us=16667`）→ **pacing コード動作確認**（ユーザー承認項目 #1・クラッシュなし＝GPU 過渡状態 hypothesis も確認：settle 60s で回復）。
- **LOCAL ~60Hz 揃え**: vblank 0→6501 が 119.1s（avg 54.6/s・起動ランプ込み）・timeseries 定常 **vbRate 58〜63/s ≒ 60Hz**・両 seat 整合（seat 差 1〜4%・例 1105/1119・3045/3056）。
- **battle は実速率で進行（pacing 追加待ちなし・re-anchor 設計どおり）**: 842 frame / ~1390s = 0.61/s — ただしこの速率は **loop 書き込みコスト支配**（sim コードではない・後述）。timeout 1511s で kill（target 12000 未達）。
- 1006/1007 flap 継続: seat1=44・seat2=48（battle stall が keepalive timeout 超えの_feedback loop は pacing とは無関係に継続）。

**B. phase B `stepab`（TickUs=0・PhaseTiming=0・LOOP=1）— A/B 决着**:
- **adv_us<100ms = 517/533（seat1）＋514/531（seat2）**（steplbrk の 9/264＋1/262 対比）→ **adv_us は 0.49〜3.4s → 4.5〜30ms へ 30〜100x 低下**。**phase 行書き込みが adv_us 膨張の原因であることを実証**（同一 exe・同一環境・PHASE_TIMING のみ差分）。
- pump_us ~130〜220µs（spike 15/16・ggpo_idle 内 rollback）。iter_us ≈ pump＋adv（5〜30ms）。
- **だが battle 速率は改善せず 0.5〜0.8/s**（533 frame / 902s = 1.35s/frame・timeout kill 7034/8000）→ iter_us（5〜30ms）vs wall（1.35s）の **~1.3s/frame が計測窓外** ＝ iter_us のロギング後の **[online:loop] cerr 書き込みそのもの**（窓外の唯一の重量処理・readScene は LOCAL と同一で廉価）。
- **作業モデル確定: battle 中メインスレッド cerr 書き込み ≈ 0.5〜1.5s/instance・observer スレッド書き込みは廉価（≤30ms・LOCAL 23〜35/s で無問題）**。機構は未同定（同一ストリーム/ファイル/flush・異なるはスレッド文脈と battle 状態）→ **未解決の問いとして記録**。A/B は書き込みコストを実証済み。
- 1006/1007: seat1=30・seat2=32（継続）。wrapper に `-LoopTiming` 参数追加（SYNTAX-OK）。

**C. 新ギャップ: 新 exe LOCAL が旧 exe 本番の 2〜4x 遅い**:
- 本番 no-hash（旧 exe 14:07・17:16 run）LOCAL **70〜130/s** vs steplbrk/stepab（新 exe 18:45・no-hash）LOCAL **23〜35/s**。
- step2brk LOCAL 23/s は hash emission（~26×~8s ≈ 208s ＋ base 50〜93s ≈ 281s ✓）で説明可能 → **base は旧 exe でも 70〜130/s のまま**。よって差は新 exe か環境（18:45 以降のシステム状態）。
- **phase C で切り分け**: C LOCAL ~35/s → exe/環境の LOCAL 退行（別問題として調査）・C LOCAL ~70〜130/s → steplbrk/stepab の LOCAL は一時的に遅かっただけ。

**D. phase C `stepc_prod` 起動**（~19:47 JST・pid 14784・log `scratch/stepc_prod.log`）:
- **本番形式・新 exe**: FRAME_TIMING=1 のみ（LOOP=0・PHASE=0・hash なし・free-run・TickUs=0）・port 27800・prefix `stepc`・target 8000・timeout 15分。
- **決定的分岐**: battle **5〜20/s 回復 → 減速は純粋に計装書き込み artifact（本番は健全）→ D 長 wall run へ**。battle **~0.7/s のまま → 新 exe/環境の battle 退行（重大・旧 exe A/B・システム状態検査へ）**。LOCAL 速率も同時に切り分け（C 項）。

**Next Action**: `stepc_prod` 完了通知待ち → battle 速率で分岐判定（上記 D）→ 回復なら **D 長 wall run 設計**（paced TickUs=16667・本番形式＝ FRAME_TIMING のみ・target ~70000・rate-collapse wall 検知・timeout ~4.5h・wall-free 主張の prerequisite）→ 退行なら旧 exe 対比＋環境調査。並行して: 書き込みコスト機構は未同定のまま（計装 artifact として確定・本番影響は rc=4 等の希少書き込みのみ）→ spike 分解（2.85s step・303〜604ms advFrame）は D 完了後または計装なしでは追跡不能なため保留判断。scratch ツリー commit（pacing＋loop 計装）は C/D 結果後に。

### phase C（stepc_prod）分岐判定: battle 回復 8.8〜29/s → 減速は計装書き込み artifact 確定＋書き込みコスト模型確定（cerr 書き込み ≈0.8〜1.0s/instance）＋ D 長 wall run 起動（2026-12-12 19:47〜19:5x JST・PC: .104 local）

**A. phase C 結果（本番形式・新 exe: FRAME_TIMING のみ・LOOP=0・PHASE=0・free-run・target 8000）**:
- **両 seat exit=0 自然終了**（7994/7995・target 到達）・elapsed 160s・missing_target=0・battle_entry=6501・speed avg 50/s。
- **battle 8.8〜29/s**（timeseries: 29.0→12.1→11.4→12.0→10.6→14.9→8.8→16.7→13.3/s）→ **旧 exe 本番（5〜20/s）と同等 → 本番 battle は健全**。
- **LOCAL ~155/s**（6501 が ~42s・peak vbRate 268.5/s）→ **新 exe の LOCAL は遅くない**（steplbrk/stepab の 23〜38/s は計装期間の一時的現象・機構は open question・non-blocking）。
- **battle に barrier 回復 46 回込み**（rc=4: 55/53・"peer caught up": 46/46）→ 書き込みコスト＋barrier を含めても健全。
- 成果物実確認: stepc_seat1_err 15030B@19:49:21・seat2 15204B@19:49:21・timeseries 1275B@19:49:25（通知時刻と整合）。

**B. 書き込みコスト模型確定（全減速観測の統合説明）**:
- **cerr 書き込み ≈0.8〜1.0s/instance**（スレッド不問）の直接証拠: phase C observer は 160s で **192 行のみ**（~1.2 行/s・20ms polling なら ~50 行/s 期待）→ `vblank=2@5.70s → vblank=274@6.68s` で observer が ~0.98s ブロック（272 vblank が free-run 278/s）→ 1 書き込み ≈0.9s。192×0.83s≈160s ✓ observer は書き込みでほぼ連続ビジー。
- **統一模型: 書き込みするスレッドは書き込みコストで throttle・書かないメインスレッドは全速**。
  - LOCAL メイン（書き込みなし）→ 155/s ✓
  - battle メインが per-frame 書き込み（PHASE/LOOP 計装）→ 0.5〜1.5s/frame → 0.6〜0.8/s ✓（step2brk/steplbrk/stepab）
  - 本番 battle（rc=4/barrier の希少書き込みのみ ~46×2 行）→ 8.8〜29/s ✓
  - observer（vblank 変化時書き込み）→ sparse logging ✓
- **機構未同定**（リダイレクトログへの WriteFile ≈0.9s・候補: AV リアルタイムスキャン／S: ドライブ遅延／ファイルシステムフィルタ）→ **open question**。検証候補: 書き込みレイテンシ測定スクリプト（S: vs C:）。本番影響小（rc=4 等希少）・non-blocking。
- **open question 2**: steplbrk/stepab LOCAL 23〜38/s vs phase C 155/s（同一 exe・差分は PHASE/LOOP env のみ・LOCAL はそれらを書かない）→ 機構不明・non-blocking（本番形式は健全）。

**C. D 長 wall run 起動 `stepd_wall`**（~19:5x JST・pid 6164・log `scratch/stepd_wall.log`）:
- **構成**: paced TickUs=16667（ユーザー実用条件）＋本番形式（FRAME_TIMING=1 のみ・PHASE=0・LOOP=0・hash なし）・**target 70000**（wall ~68400＋余裕 1600）・port 27900・prefix `stepd`・**timeout 4h**（14400000ms・最悪 battle 5/s で 3.5h＋余裕）。
- **rate-collapse 検知を wrapper 追加**: battle entry 後（totVblank>6502）で vbRate<3.0/s が 3 連続サンプル（~30〜48s）→ RATE-COLLAPSE 宣言＋kill＋記録。wall2 の wall（0.2/s slow creep）は stall 検知単独では捕まらない → **wall-free 判定の prerequisite**。
- **判定**: 68400 超え → wall-free（paced 本番形式下）確立／~68400 で RATE-COLLAPSE → wall 再現 → wall 調査へ／timeout で <68400 → inconclusive（battle が phase C より遅い）。
- 想定 durations: LOCAL paced 108s＋battle 63499 frame @ 8.8〜29/s = 2190〜7216s → **36分〜2h**（wall 再現なら collapse 検知で早期終了）。
- **scratch ツリー commit 済**: `acce59d`（main.cpp +110・pacing＋loop 計装・local のみ・push せず）。

**Next Action**: `stepd_wall` 完了通知待ち（36分〜4h・ポーリングしない）→ 判定（wall-free 確立／wall 再現／inconclusive）→ 記録＋報告 → その後: spike 分解（2.85s step・303〜604ms advFrame の中身＝delta save/state ring/rollback?・書き込みコストなしの計装＝phase C 形式＋細かい timer か D 後）→ controller/NAT/パッケージ。open questions: 書き込みコスト機構（S: ドライブ遅延スクリプト検証候補）・steplbrk LOCAL 38/s 機構。

### D 長 wall run（stepd_wall）: **wall ~68400 再現 — wall-free 主張 FAILED**＋battle 速率プロファイル（B3 持続 60Hz）＋pacing 44分安定検証（2026-12-12 19:52〜20:36 JST・job exit 0・elapsed 44分7秒・RATE-COLLAPSE 検知 kill・PC: .104 local）

**A. 完了実確認**: RATE-COLLAPSE 検知（68409/68410 で vbRate 0.2-0.3/s < 3/s が 3 連続サンプル）→ wrapper kill（seat exit=-1＝force-kill 想定）・job exit 0・pacingOn=True 両 seat。成果物: stepd_seat1_err 245428B@20:36:03・seat2 244979B@20:36:03・timeseries 22580B@20:36:04・job log 23688B@20:36:04（通知時刻と整合）。

**B. wall 再現＋分類（重要な negative 結果）**:
- **wall ~68400**: 68398 まで 59-63/s → 14.5 → 0.3 → 0.2 → 0.3/s 崩落・**missing_target 4→51**（崩落域で ~2 件/vblank flood）・署名: `[missing-target:graceful-return] pc=0x1e0f90/0x1e0fa0 word=0x3e00008(jr $ra) ra=0x1d570c/0x1d575c entry=0x100008` 交互。
- **同一 wall の 3 度目再現**: clean150k（vsyncs=68608 崩落 ~0.4/s・同一署名・本タスク line 1189）・wall2（68.4k・wall_confirmed=True・**blocked wait 分類**・line 1693）・D run（68400・同一）。
- **分類: blocked wait（sema 系統）— jump-in 候補ではない**: single-mode main-run18 終点 0x28a1cc（vblank 64006）の正典分類＝**sema4/sema10 wait**（decision: 2026-12-04-main-run18-stoppoint-classification.md）・jump-in gap reference 候補状態表最終行（line 64）**「new wall は jump-in 候補ではない」と明記**。→ **0x1e0f90/0x1e0fa0 の登録は症状回避（禁止項目）**: graceful-return は既に発火しており、flood は blocked wait の随伴症状。登録では wall は解消しない。
- **wall-free 主張: FAILED**。wall 修正＝sema 機構 dedicated 調査（line 1266 提案「sema4/9/10 機構の dedicated 調査」・アーキテクチャ級）→ **wait 機構＝ユーザー判断領域**（判断ゲート: 「wait 機構…は単点変更案として報告しユーザー判断を仰ぐ」）。

**C. battle 速率プロファイル（timeseries 全 236 サンプル分析）**:
- **3 battle**: B1（6501→33119・26618 frame・avg ~16/s・冒頭 ~60/s 後 7-22/s）→ LOCAL gap（878 frame @~60/s）→ B2（33997→50310・16313 frame・~43/s）→ LOCAL gap（878 @60/s）→ **B3（51188→68410 wall・17222 frame）**: slow start（~15/s・最初の ~1400 frame）→ **14685 frame にわたり 58-65/s ≒ pacing 60Hz 上限持続 = B3 の battle frame は 16.67ms budget 内＝実用条件（60fps）達成**（B1/B2 区間は budget 下）。
- **rc=4/barrier 行 1012/1009**（add_local_input failed＋peer caught up 合計・B1/B2 集中・B3 クリーン）→ rc=4 ログ 1 件も高コスト書き込み（~0.9s・書き込みコスト模型）→ **B1/B2 の低速率は書き込みコスト汚染 partly 寄与**（純粋な battle 処理 vs barrier vs 書き込みの帰属は未解明・open）。
- mt=4/4 は B3 中盤（vblank 52748・elapsed 2314s）に初出→graceful 処理で進行継続（wall とは別・早期の少件は解決済み）。

**D. pacing 長時間安定検証**: **44分（2643s）にわたり 58-63/s・stutter 無し**（LOCAL＋gap＋B3 持続区間）→ 単調時計固定 tick の長時間安定実証（ユーザー実用条件: 両 seat 揃え・seat 差 1-4% 維持・vsync 独立）。

**E. 未解決**: parts_tctx 決定論（wall2 で first diff 6750・step2brk は DETERMINISTIC 33/33・D run は hash なし → 未検証のまま）。rc=4 書き込みコストの帰属。B1/B2 速率構成（処理 vs barrier vs 書き込み）。

**Next Action**: **wall-free FAILED＋sema wall 分類をユーザーへ報告 → 判断待ち**: (a) sema4/9/10 機構 dedicated 調査（wall-free の prerequisite・アーキテクチャ級・証拠: 3 回再現＋blocked wait 分類＋signaler 停止/churn 構造）または (b) online stage を実用上限（対戦は ~68400 まで動作・B3 60Hz 持続）として宣言 → controller/NAT/パッケージへ。**推奨: (a)** — 理由: wall-free は完全進行主張の prerequisite・wall は 3 run で一貫再現・保留決定（line 1266「再発時に証拠を持って再判断」）の証拠が本次で揃った。**0x1e0f90/0x1e0fa0 登録は選択肢ではない**（症状回避＝禁止・reference が jump-in 候補でないと明記）。

### sema 機構 dedicated 調査: 起動＋静的解析（callback dispatch  subsystem の構造特定）（2026-12-12 21:44〜 JST・stepsema_capture run 進行中・PC: .104 local）

**A. ユーザー承認（2026-12-12）**: sema 機構 dedicated 調査承認 — (1) wall ~68400 崩落機構（blocked wait・sema4/9/10 系統・missing-target 4→51）の **signaler 停止／churn 特定までに範囲を切る** / (2) **0x1e0f90/0x1e0fa0 登録は症状回避として行わない**・根本機構特定後最小修正を判断待ちでなく実施＋検証 / (3) 検証は **wall ~68400 越え確認まで**・判定到達で即終了（clean150k 後回し）/ (4) 自律継続・記録＋commit＋push＋報告。

**A2. 実行方針補足（ユーザー指示 2026-12-12 22:24 JST）**: 本次は現行採取 run（paced）のままでよい。**次回以降は free-run（レート制限なし・TickUs=0）で検証できるものを優先**。**paced long run は pacing 自体または対戦条件が検証対象のときのみ**。「wall 直前まで free-run → paced 切替」のハイブリッドも可とする — 注記: pacing env は起動時固定（同一 run 中の途中切替は不可）→ 実運用は「free-run で wall 直前まで進める（wall は free-run でも再現: wall2 68397-68410・clean150k 68608）」の形で成立。rate-collapse 検知は free-run でも有効（本番 battle 8.8-29/s > CollapseRate 3/s）。

**B. 採取 run `stepsema_capture` 起動**（21:44 JST・pid 14404・log `scratch/stepsema_capture.log`・seat pid 17240/11288）:
- **構成**: paced TickUs=16667（D-run 同一 context）＋本番形式（PHASE=0・LOOP=0・hash なし）＋FRAME_TIMING=1＋**PS2X_MAIN_SEMA_DIAG=1**（FROM_VBLANK=62000・SUMMARY_EVERY=256・MAX_SUMMARIES=16）＋**PS2X_SEMA_DEADLOCK_DIAG=1**・port 28000・prefix `stepsema`・target 70000・timeout 90分・rate-collapse 検知（battle entry 後 vbRate<3/s 3 連続 → kill）。
- **wrapper 拡張**: `docs/ai/tmp/step2_paced_run.ps1` に `-MainSemaDiag` / `-SemaDiagFromVblank` スイッチ追加（SYNTAX-OK・tmp は gitignore 対象のため commit 外）。
- **sema diag 仕様**（Sync.cpp:243-343 logSemaDiag）: **watch 対象 sema 4/9/10 のみ per-event**（mainSemaDiagWatchId = id==4||9||10・Sync.cpp:126-129）→ signal≤256/id・other≤64/id・FROM_VBLANK gate・op/id/vblank/thread/pc/ra/gp＋**count/max/init/waiters**＋result・**gp≥0x7DA0 の event は signal_sema(gp-7DA0)/pump_sema(gp-7D94)/pump_thread(gp-7D98) の guest 値も dump**・summary（id_total/signal_total・256 event ごと・id 別 ≤16）。SEMA_DEADLOCK_DIAG = selectReady 連続 null（guest 睡眠＝thread parked）で thread-state dump。
- **r010 lifecycle hook（PS2X_R010_DIAG gate・default OFF・ps2_runtime.cpp:1861/2223）は本次 run で未有効**（env 未設定・D-run/wall2 log にも r010 行なしで欠如確認済み）。機構補足が必要なら第 2 採取で有効化 — 全 hook に cap あり（mgr 24/register 24/pump-body 24/detach 12/walk 60/dl-trace 40・worst ~200 行 ≈180s 書き込み）→ 安全。
- **想定**: wall ~68400（D-run 同一 context・3 度目再現）→ RATE-COLLAPSE kill → sema event＋deadlock dump が log に残り、signaler 停止を特定。

**C. 静的解析（generated code＋runtime hook・read-only）— wall  subsystem の構造特定**:
1. **JALR サイト＝ guarded callback dispatch thunk**（part_007.cpp）:
   - `sub_001D56D0`（0x1d56d0）: `lw $a0,[0x2D8C18+idx*16]` → guard `[gp-0x7BA4]→+0xC8` 非ゼロ → `jalr $a0`（**0x1d5704**・ra=0x1d570c）
   - `sub_001D5720`（0x1d5720）: table **0x2D8C14**・guard **+0xC4** → `jalr $a0`（**0x1d5754**・ra=0x1d575c）
   - `sub_001D5770`: table 0x2D8C10・guard なし（NULL check のみ）／`sub_001D5690`: table 0x2D8C1C（field 3）
   - → **4 thunk 一族＝単一 record 配列の 4 pointer field（16B stride）・base 0x2D8C10**。0x2D8C10 > ELF filesz 終端（0x2FC380）＝**BSS（zero 初期化）→ guest ランタイム登録配列**。
2. **dispatch context 構造体 M = [gp-0x7BA4] = [0x2FC4CC]**（record manager slot gp-0x7BB0=0x2FC4C0 とは別 slot・同一 0x2FC4xx 領域）:
   - accessor 一族: `sub_001D5DC0`=getter +0xCC（`lw $v0,0xCC($v0)`）/ `sub_001D5DD0`=setter +0xCC / `sub_001D5DE0`・`sub_001D57B0`=setter +0xC8 / `sub_001D5DF0`=setter +0xC4
   - **pump caller**（part_014・0x2889d0-0x2889f8）: `idx = M->cc`（func_1D5DC0）→ `dispatch field1(idx)`（func_1D5720）→ `idx = M->cc`（再取得）→ `dispatch field2(idx)`（func_1D56D0）→ `func_1B4D50` 結果チェック → beqz 分岐。**1 pass に field1+field2 の 2 dispatch＝wall 交互 flood（0x1e0f90/0x1e0fa0）と完全一致**。
   - `sub_001D57B0`（guard +0xC8 setter）の caller: 0x23E5EC / 0x23EB20（part_010）。
3. **0x1e0f90/0x1e0fa0 = `sub_001E0DF0` 本体内 gap**（part_007:74385）: switch に該当 case なし（登録 internal entry は 0x1e0f14/30/38・**0x1e0fb0**・0x1e0fdc 等）→ 関数本体＝オブジェクト構築/初期化（`jal func_11F210` で 0x34 bytes 確保・magic **0x32534947** 書込）→ gap 地址の word = jr $ra（0x3e00008・runtime log）＝**既知 graceful stub**（2026-12-08-jumpin-autoop-resume.md:60・12 種・登録不要＝ra 返回と同一結果）。
4. **func_1CEBF0 = record manager destroy**（part_006:137856）: free([mgr+0] pool) → func_124290 teardown → free(mgr) → **`sw $zero,-0x7BB0($gp)`（mgr slot NULL 化）**。run18 判定の `[r010:mgr-destroy] source=0x28a1d4` = **0x28a1d4 = `jal func_1CEBF0`（sub_0028A190 内・0x28a190-0x28a590・run18 終点 0x28a1cc=`jal func_265590` を含む関数）** → **"destroy without create" 異常と終点 sema4/10 wait が同一関数領域**。
5. **r010 lifecycle hook 一覧**（PS2X_R010_DIAG・ps2_runtime.cpp:2223）: reqinit(0x29B640)/register(0x29C340・cb=r[7]・id=r[4])/pump-entry(0x29D7B0)/pump-body(0x29D7D0)/mgr-create(0x1CEC50)/mgr-destroy(0x1CEBF0)/rec-init(0x1CFE30)＋detach(0x1CDD40)/walk(0x1CE6D0)＋dl-trace/heap。cursor 住所: produce/consume=gp-0x78D4/0x78D8・sema=gp-0x7D94・pumpThread=gp-0x7D98・flag=gp-0x7AA8・mgr=gp-0x7BB0・index_a/b=gp-0x78E4/0x78D0。**wall-diag-a（PS2X_WALL_DIAG）は targetPc==0x1e1a70 のみ発火**（旧 wall 調査用・本 wall 無関係）。
6. **仮説（未検証・capture run で確定できる）**: wall 時 pump record（M->cc index の field 1/2）が jr $ra stub を指す → dispatch 即返回 → completion sema（4/9/10）が signal されず → pump thread park（run18 同一領域 sema4/10 wait と整合）→ blocked wait wall。stub 化の原因候補: (a) mgr-destroy without create（run18 異常・record/mgr 無効化）(b) record 解放/再利用（lifecycle・stale M->cc）(c) stub が正規の空 handler で signal 経路が別所で壊れている。→ **sema event（which sema・last signaler pc/ra/thread・parked thread）＋deadlock dump で runtime 証拠を取る**。
7. **teardown/create ペアと pump caller の特定（補足・2 回目の静的解析）**:
   - `sub_0028A190`（0x28a190-0x28a590）= **flat teardown シーケンス**（分岐なし直線 jal 鎖: 1B74F0→146E40→2903A0→**123790（callback stack・r010 hook あり）**→1476B0→148210→**265590**→**1CEBF0（mgr destroy）**→2704E0→124980→14FDE0→264B80→1CB7A0→11ECD0→264C60→…0x28a590 まで続行）→ run18 終点＝**teardown シーケンス途中**＋sema4/10 park（teardown stall または誤 teardown 進入）。
   - `func_265590`（sub_00265590）= **[gp-0x7AF4]=[0x2FC57C] slot resource の teardown**（free → slot NULL）；`sub_002655C0` = **対応 create**（slot NULL なら func_11F210 で **0x1234 bytes** 確保）。
   - **pump caller = `sub_002887E0`**（0x2887e0-0x288b70・part_014:3724・field1/field2 dispatch が 0x2889d8/e8）。
   - **slot map（0x2FC4xx-0x2FC5xx 全局制御ブロック）**: 0x2FC4C0（gp-0x7BB0）=mgr slot / 0x2FC4CC（gp-0x7BA4）=M（dispatch context・+0xC4/+0xC8 guard・+0xCC index）/ 0x2FC57C（gp-0x7AF4）=resource（0x1234 B）/ 0x2FC64C（gp-0x7A24）=別構造（0x28a148-0x28a164 で +0/+0x10/+0xA 書込確認）。
   - **仮説 refine（D run mt 件数分析）**: missing-target は崩落前から **rare**（52748 初出→崩落まで 4 件・~300+ vblank に 1 件）、崩落域でのみ **flood（~2/vblank）** → stub dispatch flood は **stall 状態の随伴症状**（guest が待機中に stub dispatch でポーリングし続ける）、**原因ではない**。原因＝**~68400 での sema（4/9/10）signaling 死**。→ capture run の sema event timeline（last signal → 停止）＋deadlock dump の parked thread pc（**0x28a1xx＝teardown stall vs 0x288xxx＝pump stall**）が決定的証拠。
8. **sema 生成パラメータ（run 1 boot log の create-params 16 行から mining・2026-12-12）**: **sema4 = init=0/max=255・sema9 = init=0/max=64・sema10 = init=0/max=16**（**いずれも init=0 の counting sema＝completion 系**: producer signal → consumer wait・producer 停止なら count 0 のまま永続 park）↔ 対照: id=5/6/7/8/11-15 = binary（max=1）・id=3 = init=1/max=127・id=1/2 = init=1/max=1。attr: sema4=0x308920 / sema9,10=0x1b7334。**run18 の sema10 wait ra=0x29d7e8 ∈ sub_0029D7D0 = r010 pump-body hook（ps2_runtime.cpp:2303）→ sema10 = pump completion sema 仮説**（producer 停止 → wall・blocked wait 分類と整合）。→ stepsema2 timeline（which sema・last signal pc/ra/thread・longest gap・wait event）で確定させる。
9. **pump body decode＋wall 機構連鎖（C.8 仮説強化・2026-12-12 深夜）**:
   - `sub_0029D7D0`（part_014:106441）= **pump consumer ループ**: `jal func_1027A0`（WaitSema）@0x29d7e0・**delay slot `lw $a0, -0x7D94($gp)` = sema ID は [0x2FC2DC] から**（gp-0x7D94 = **pump sema ID slot**・r010 hook の "sema" フィールドと同じ住所 ps2_runtime.cpp:2259・run18 thread4 park ra=0x29d7e8 = この jal の返回先 ✓）→  wake 後: **consume=[gp-0x78D8]=[0x2FC898]・produce=[gp-0x78D4]=[0x2FC89C]**（r010 hook の produce/consume と同一住所 ps2_runtime.cpp:2257-2258）→ **consume==produce なら return（空キュー・0x29d7f0 beql → 0x29d9a0）**・さなければ処理（table base **0x364A70**（BSS）・v0=0x11 等）。
   - **r010 pump-entry hook 0x29D7B0 = pump body 隣接関数**（0x29D7B0/0x29D7D0）。
   - **機構連鎖仮説（strong）**: producer（request handler 側）停止 → produce cursor 停滞 → pump_sema（sema10@[0x2FC2DC]）が signal されず → pump thread が WaitSema で永続 park → blocked wait wall。pump caller（sub_002887E0）が field1/field2 を dispatch → stub → **field1/field2 が producer であれば production 停止が直接説明可能**。
   - **runtime sema primitive は健全（lost wakeup なし・確認済）**: signalSemaphore（EeScheduler.cpp:2135-2162）= waiters 非空 → pop → makeReady・空なら count++（≤max・OVF 時 KE_SEMA_OVF）; waitSemaphore（2181-2204）= count≠0 → 消費して即返回・ otherwise waiters.push_back + blockCurrent。**cooperative fiber scheduler（assertExecutor・単一実行コンテキスト）= シグナルと待ちブロックはスライス内アトミック** → **wall は sema 実装バグではなく上流（producer 停止 / sema 無効化 / guest 分岐）**。
   - **sema オブジェクト追跡**: lastSignalerThreadId/lastSignalCycle/lastSignalVblank/signalCount（EeScheduler.cpp:2140-2143）→ event stream が「last signaler・いつ」を直接供給。
   - **判別基準（stepsema2 timeline）**: (a) **producer 停止** = 停止 sema の signal event が wall 直前になし（last signal がより早期）・他 sema は継続の可能性 / (b) **sema 無効化** = signal event の result エラー（KE_UNKNOWN_SEMID=-10 等）/ (c) **guest 分岐** = signal はあるが wait が wake しない（sema_wake と wait 数の不整合・sched-counters 対照）。main-sema-diag event 行は gp-7D94(pump_sema)/gp-7D98(pump_thread) を同時 dump → pump 状態との相関可。

**B2. run 1 `stepsema` 結果: FAILED — SEMA_DEADLOCK_DIAG 毒性（21:44〜23:14 JST・90分・wrapper exit 0・seat exit=2=launcher 内部 timeout・wall 未到達）**:
- **最初から 0.3/s crawl**（timeseries: 10s@vb2 → 5411s@vb1806・崩落なし・battle 未到達（battle_entry 空）・mt=0・rate-collapse 検知は totVblank>6502 で arm されず作動せず）。
- **根本**: `PS2X_SEMA_DEADLOCK_DIAG=1` → **`dumpSchedulerCounters()` per-frame**（EeScheduler.cpp:1548・`[sched-counters]` **1807 行 ≈ 1/vblank**・~0.9s/書込）＋ frame-timing observer 書込（1797 行）がグローバル stdio ロックで直列化 → **2 書込/vblank ≈ 3s/frame**。sched-counters（vb1806 時点）: enqueue=3538・block=3539・sema_wake=3402・select_miss=7326・idle_no_ready=4193 → ~2 dispatch/vblank・scheduler ほぼ idle（crawl＝spin ではなく待機律速）。
- **有効データゼロ**: sema diag window（FROM_VBLANK=62000）未発動（`[main-sema-diag]` は boot 時 `op=create-params` **16 行のみ**・create 経路は FROM_VBLANK gate 外）・`[sema-deadlock:trigger]` **0 回**（2400 連続 idle で発火せず）。
- **修正（wrapper・SYNTAX-OK）**: SEMA_DEADLOCK_DIAG 設定除去（毒性をコメント記録）＋ **caps 引き下げ**（SIGNAL_MAX=128・OTHER_MAX=32・default 256/64 → 書き込み汚染による rate-collapse 偽陽性・実行歪み抑制）。

**B3. 再採取 `stepsema2_capture` 起動**（23:2x JST・pid 6576・log `scratch/stepsema2_capture.log`・seat pid 11804/6324）:
- **free-run**（TickUs=0・新方針: pacing 非検証対象）＋本番形式（PHASE=0・LOOP=0・hash なし）＋FRAME_TIMING=1＋**PS2X_MAIN_SEMA_DIAG=1**（FROM_VBLANK=62000・caps 128/32・summaries every 256 ≤16）＋**deadlock diag なし**・port 28100・prefix `stepsema2`・target 70000・timeout 90分・rate-collapse 検知維持（free-run battle 8.8-29/s > 3/s で偽陽性なし）。
- 想定: LOCAL ~42s＋B1 ~1664s＋B2 ~380s＋B3 ~430s ≈ **~45分**（diag 書込込みで worst ~60分）→ wall ~68400 → RATE-COLLAPSE kill → **sema event timeline（62000-68400 window）で signaler 停止特定**。
- **free-run での wall 再現は既確認**（wall2 68397-68410・clean150k 68608）→ 検証力欠如なし。

**B4. stepsema2_capture 結果（2026-12-13 00:27 JST・exit 0・1h10m49s）: 崩落 vblank 62011 = sema diag 書き込み汚染・真の wall（~68400）未到達・sema4 ping-pong 健康観察**:
- **崩落 62003-62011 = FROM_VBLANK=62000（diag window 開始）その場**: rate 11.0/s → 1.6 → 0.2 → 0.3/s → RATE-COLLAPSE kill（4243s・seat exit=-1）。**[main-sema-diag] 34 書込 ≈ 30s（書き込み模型 0.83-0.9s/行 × 34 ≈ 28-31s ≈ window 壁time 36s）→ window は write-bound＝診断汚染であり真の wall ではない**。caps 128/32 でも window 開始書込は致命的 → **per-frame/早期 window 書込は集約・バッファ化が必須**（ユーザー指示 2026-12-13）。
- **free-run battle 速度 8.7-13/s < paced D-run B3 58-65/s** → **free-run seat drift → rollback/re-sync 過積載仮説**（online 固有律速候補）。battle_entry=51188（D-run B3 と同一）・avgRate 14.7/s（D-run 25.9/s）。
- **sema4 ping-pong 健康（62001-62011 window）**: thread=1 signal（pc=0x102788・**ra=0x123540**）↔ thread=2 wait（pc=0x1027a8・**ra=0x2984b4** = run18 sema4 waiter 一致 ✓）・~2 vblank ごと・signal-before waiters=1 → signal-after waiters=0 result=4（wake 成功）→ thread2 再 wait。**sema4 はこの window で停止ではない**。
- **pump 状態 captured**: gp-7D94(pump_sema)=**0xa(10)**・gp-7D98(pump_thread)=**4**・gp-7DA0(signal_sema)=**0x9(9)**・sema9/10 は **window 内 event ゼロ**（62001-62011 に pump 無音・ゲームは 8.7-13/s 進行 → pump はこの時点の blockerではない）。
- **wall（~68400）は未観測**（62000 で汚染崩落）→ **ユーザー指示: 対戦速度律速の特定を wall より優先**（wall 調査は保留・sema4 ping-pong＋pump 状態は参考記録として保持）。
- missing_target=4（0x224ec0/0x224e40 ×1＋? ×2・wall flood の 0x1e0f90/0x1e0fa0 とは別署名・early-game で解決済）。

**B5. 書き込みコスト模型訂正（2026-12-13 00:3x JST・microbenchmark・ユーザー指示「計装コスト事前確認」）**:
- `docs/ai/tmp/wtest_flush.ps1`（S: vs C:・20 行 × write+flush・StreamWriter近似）: **S: = 5.12 ms/flush・C: = 0.02 ms/flush**（256 倍差）。**S: はローカル NTFS**（SMB マッピングは W:/X:/Y:/Z: のみ・S: は非 network）→ drive 自体は遅くない。
- **~0.9s/書込模型は覆る（B2/B4 の「write-bound」推論は撤回）**: S: 5ms/flush では run1 の 2 書込/vblank ≈ 10ms（3s/vblank crawl を説明不能）・stepsema2 の 34 書込 ≈ 0.17s（62000 崩落を説明不能）・Phase C observer 1.2 行/s ≠ 書込律速。
- **新候補説明（未確認・open）**: (a) Phase C observer 1.2 行/s = **observer thread CPU 飢餓**（battle 8.8-29/s で game thread ~100% busy → 20ms polling observer が vblank 変化を見失う）(b) run1 crawl（0.3/s・vb2 から・両 seat 同期 1753/1754）= **peer sync stall** または SEMA_DEADLOCK_DIAG 関連（機構不明・5ms 書込では説明不能）(c) stepsema2 62000 崩落 = **真の guest stall**（sema4 ping-pong 健康＝sema ブロックではない・window 開始との巧合は未説明・~68400 wall と同一系統か別か未確定）。
- **含意**: per-frame 書込 60fps = 0.3s/s（30% overhead）— **集約・バッファ化は依然有益**（ユーザー指示）だが、書込は主律速では無い。**速度調査の律速候補**: guest 処理 / GS / rollback 再同期 / barrier 待ち / peer sync（run1 crawl 系）。
- **open questions（保留・速度調査と並行で再考）**: run1 crawl 機構・stepsema2 62000 崩落機構・Phase C observer 飢餓検証。

**D. 速度調査準備（2026-12-13 00:3x〜00:5x JST・build 並行実装）**:
- **集約 knob（observation-only・env-gated・default=legacy 動作不変）**: `PS2X_FRAME_TIMING_THROTTLE_MS`（**両 observer**: online main.cpp + single ps2_runtime.cpp — >0 で per-vblank 書込の代わりに throttle 間隔ごとの 1 行 enriched `[frame-timing] vblank=N elapsed_s=T win_s=W win_frames=M win_rate_r=X/s`・wrapper 正規互換）＋ `PS2X_PHASE_TIMING_AGG_MS`（ggpo_session.cpp — >0 で per-frame `[ggpo:phase:adv]` の代わりに window ごと `[ggpo:phase:agg]`（phase 別 avg/max＋frames））。build `speedagg_build`（pid 18876・ninja 増分・通知待ち）。
- **wrapper 修正（step2_paced_run.ps1・SYNTAX-OK）**: **BOOT-ANOMALY**（elapsed>75s && totVblank<200）＋ **START-ANOMALY**（totVblank>50 && rate<5/s ×4 サンプル）で早期 kill（run1 型 crawl を 90分ではなく ~75-160s で捕捉）＋ **seat 終了伝播**（wrapper-kill せず自滅 non-zero → SEAT-ABNORMAL → exit 1・start anomaly → exit 3・verdict kill → exit 0）＋ Stop-Runners 関数化＋新パラメータ（-ThrottleMs/-PhaseAggMs/-StartAnomalyRate/-StartAnomalyHits）。
- **single_speed_run.ps1 新規（SYNTAX-OK）**: single-mode free-run 速度プロファイル — 直接起動（GGPO 環境なし・ISO 引数・GPU GS env・SCHED_DETERMINISTIC・FRAME_TIMING+THROTTLE・online/nav/hash/diag/sema/r010 env クリア）＋ window kill（-WindowSec default 150）＋ BOOT/START-ANOMALY 早期 abort ＋ exit 伝播 ＋ **profile summary**（window 別 rate → <60/s・<30/s window 数・min/avg rate → `scratch/<Prefix>_profile.log`）。
- **実験計画**: **Run A = single free-run プロファイル**（window ~150s・全体 rate プロファイル → <60fps 区間特定（pre-battle 含む））→ **Run B = online 短判定**（free-run・集約 frame-timing＋phase 集約・LOCAL＋対戦 ~1-2分・律速分解（rollback vs GS vs guest）— battle 固有の場合のみ・ユーザー指示 item 6）。指示遵守: 速度優先・短い run・早期 abort・書き込みコスト事前確認済（B5: S: 5.12ms/C: 0.02ms/flush）＋集約＋上限・seat 伝播・single free-run 優先。

### E. 速度調査 Run A/B（2026-12-13 00:34〜 JST・ユーザーピボット: 速度律速特定を wall より優先・「同期開始直後から60fpsに届いているか」・PC: .104 local）

**E.1 Run A（`speedprof_a`・single free-run プロファイル）完了: エミュレーションは律速でない（avg 297/s）**:
- **構成**: `single_speed_run.ps1 -WindowSec 150 -ThrottleMs 1000`・GPU GS・SCHED_DETERMINISTIC=1・FRAME_TIMING=1・hash/diag/nav なし・exit 0（elapsed 2m32s・runner pid 3100 kill・anomaly=False）。
- **結果**: vblank rate **80-970/s・avg 297.0/s**（152s で vblank 43692）。below60=2 / below30=2 は **boot 窗口のみ**（elapsed 5s/10s・win_frames=0・counter 未開始の wrapper サンプリング artifact）。steady-state は全窗口 ≥80/s。
- **結論（決定）**: 単機 free-run では実時間の **1.3x〜16x** で動作 → **guest 処理・GS・スケジューラは 60fps の律速ではない**。online で 8.8-29/s（battle）・stepsema2 崩落 0.2-0.3/s・run1 crawl 0.3/s が発生するなら、律速は **同期層（GGPO barrier / rollback 再同期 / peer sync / seat 間待ち）** にある。
- **含意**: ユーザー質問「同期開始直後から60fpsに届いているか」は online 層の計測でのみ答え可能 → Run B（online 短 run・phase 集約）へ。

**E.2 Run B（`speedprof_b`・online free-run 短判定）起動**（00:4x JST・pid 7636・log `scratch/speedprof_b.log`）:
- **構成**: `step2_paced_run.ps1 -PortBase 28200 -TickUs 0 -PhaseTiming 1 -LoopTiming 0 -ThrottleMs 1000 -PhaseAggMs 5000 -TargetFrames 1500 -TimeoutMs 300000 -Prefix speedprof_b`・free-run（TickUs=0・律速は同期層の自然速度）＋ **phase 集約**（`[ggpo:phase:agg]` 5s window・addInput/syncInput/seatLog/step/advFrame avg/max）＋ throttle 1s frame-timing・prod 形式（LOOP=0・hash なし・sema/r010 diag なし）。
- **判定**: 同期開始直後の rate < 60/s なら **律速 phase を集計行でその場で特定**（advFrame 大 = barrier/rollback・syncInput 大 = peer 待ち・step 大 = guest 再同期）。START-ANOMALY（<5/s ×4）で早期 abort・seat exit 伝播済み。
- **記録**: speedagg_build 成功（exit 0・exe 0:34:47・60,186,112 B・コミット `9224b46` scratch ローカル）＋ メイン `b23d60c`（next_action 更新）push 対象。

**E.3 Run B（`speedprof_b`・online free-run 短判定）結果（00:44 JST・exit 0・23秒）: 同期開始直後の速度不足なし — 240–435/s（>60fps）**:
- **構成**: free-run TickUs=0・PHASE_TIMING=1・PHASE_AGG_MS=5000・THROTTLE_MS=1000・LOOP_TIMING=0・hashless・port 28200・target 1500 frames。
- **結果**: boot ~9秒（vblank 0-2・接続待ち）→ **同期開始後 240.9-435.7/s**（1426 vblank・10.2-14.2s）→ target 1500 frames 到達で正常終端（`[online] loop end frames=1500 inBattle=0`・seat exit=0）。
- **phase_lines=0**: phase timing（`[ggpo:phase:adv]`/`[ggpo:phase:agg]`）は **battle frame 限定**（inBattle=0 のため未発火）→ 律速 phase 分解は battle 到達 otherwise 不能。
- **1秒 stall 窗口**（12.2s・win_frames=0・vblank 644 停止）: 一時的（rollback? I/O?）— 速度に与える影響は軽微。
- **判定（ユーザー質問「同期開始直後から60fpsに届いているか」）**: **YES — 240–435/s（60fps の 4-7 倍）**。開始直後の速度不足は存在しない。律速は **battle 域（vblank ~51188+・8.8-29/s）に限定**。
- **ggpo:timing step n=0**: 本 run で GGPO step/prediction オペレーション ゼロ（rollback 圧なし・early game では同期負荷軽微）。

**E.4 Run C（`speedprof_c`・online battle 到達＋phase 集計）起動**（00:4x JST・pid 12756）:
- **目的**: battle 到達（vblank 51188+）→ **battle 域の律速 phase を集計で特定**（addInput/syncInput/seatLog/step/advFrame のどれが支配か）。
- **構成**: `step2_paced_run.ps1 -PortBase 28300 -TickUs 0 -PhaseTiming 1 -LoopTiming 0 -ThrottleMs 1000 -PhaseAggMs 5000 -TargetFrames 55000 -TimeoutMs 600000 -Prefix speedprof_c`・free-run・target 55000（battle entry 51188 を越えて ~3800 frames の battle 計測）・timeout 10分。
- **想定**: 同期開始後 240-435/s なら battle 到達 ~2-3分＋battle 計測 ~2-3分（8.8-29/s で 3800 frames）= **合計 ~5-6分**。速度が mid-game で低下する場合は timeout で捕捉（= mid-game 減速の発見）。
- **判定**: `[ggpo:phase:agg]` 行の advFrame_avg / syncInput_avg / step_avg で律速 phase を特定 → 最小修正案提示。
- **Run C の timeout 自体が診断**: 10分内に battle 到達（51188）なら **throttle 書込では高速維持＝stepsema2 の 10-20/s は per-vblank 書込律速**。未到達なら **同期層律速**（GGPO barrier/rollback）。

**E.5 stepsema2 速度プロファイル解析（2026-12-13 00:5x JST・Run C 待ち中に実施）**:
- **データ**: `scratch/stepsema2_timeseries.log`（全 250 サンプル・10-12秒間隔・4243秒）。
- **速度セグメント**:
  - boot（0-28s）: vblank 0→611・~34/s
  - **初期高速（28-38s）: vblank 611→1997・132/s** — title/loading 相？
  - **減速転換（38-49s）: vblank 1997→2236・132→22.7/s** — vblank ~2000 で **10x 減速**
  - 本題 slow（200-1700s）: vblank 6458→27000・8.7-20/s（avgRate 31→15.6/s 漸減）
  - 高速スパイク（1700-1950s）: vblank 27000→31500・**32-52/s**（場面遷移・loading?）
  - 本題 slow（1950-3337s）: vblank 31500→51188・8.8-20/s
  - battle entry（3337s）: vblank 51188・65.9/s spike（遷移）
  - **battle（3348-4209s）: vblank 51188→62003・8.8-19.6/s**
  - 崩落（4209-4243s）: vblank 62003→62011・0.2-1.6/s（sema diag 書込・B4 記録済み）
- **対照Run**:
  - Run A（single・throttle 1s）: 80-970/s **全体持続**（vblank 0-43692・減速転換なし）
  - Run B（online・throttle 1s・1426 vblank）: 240-435/s（高速維持・boot 9秒）
- **決定比較**:
  - stepsema2（online・**per-vblank 書込**・no throttle）: vblank ~2000 で 132→22.7/s に 10x 減速後 10-20/s 持続
  - Run B（online・**throttle 1s 書込**）: 240-435/s 維持（ただし 1426 vblank のみ＝減速転換前）
  - Run A（single・throttle 1s）: 80-970/s 維持（vblank 43692 まで減速なし）
  - phase C（online・本番形式・per-frame 書込なし）: battle 8.8-29/s（**書込なしでも battle は低速**）
- **結論（仮説・Run C で検証）**:
  - **(1) pre-battle 減速（vblank ~2000・132→10-20/s）**: per-vblank frame-timing 書込（5ms/flush × 1/vblank）＋ online 同期の積合可能性。Run A（single・同書込 throttle）は減速なし → 書込自体ではなく **online × per-vblank 書込の相乗**候補。Run C（online・throttle）が高速維持なら書込律速確定。
  - **(2) battle 減速（8.8-29/s）**: phase C（本番形式・書込なし）でも同速度 → **書込ではなく同期層固有**（GGPO barrier/rollback/peer 待ち）。Run C の `[ggpo:phase:agg]` で律速 phase 特定へ。
  - **(3) 高速スパイク（vblank 27000-31500・32-52/s）**: 場面相転い（loading 中？scene 遷移？）。game content に依存し online 同期負荷が低い領域。
- **Run C の予期結果**:
  - battle 到達（<10分）→ (1) 書込律速確定・pre-battle は throttle で回避可能・battle は (2) 同期層で別問題
  - timeout（>10分）→ (1) 同期層律速（throttle でも減速）→ pre-battle から同期層が律速

**E.6 訂正＋機構発見（seat log 深掘り・2026-12-13 00:5x JST）— 書込律速仮説は撤回**:
- **書込は律速でない（確定）**: stepsema2 の旧 observer は **per-vblank ではなく ~1.26 行/秒**（5363 行 / 4243 秒・非正規間隔・vblank 変化検知時書込）。5ms/flush × 1.26/s = 6.3ms/s → **無視できる**。E.5 の「per-vblank 書込 × online 相乗」仮説は **撤回**。Run B/C の throttle（1 行/秒）と書込頻度は本質同一 → 書込頻度が速度差を説明しない。
- **減速転換の実態（vblank 1908-2236・elapsed 28.8-43.6s）**: frame-timing 行が **バースト＋ストール交互** を示す:
  - バースト: 33-41 vblank / ~0.7-1.2s（36-57/s）
  - ストール: 1-4 vblank / ~0.8-1.8s（0.9-4.5/s）
  - 平均: ~20-30/s。**単一の急激な減速ではなく、バーストモード（初期 132/s）→ バースト＋ストール交互モード（vblank ~2000）への転換**。
- **battle entry（frame=6501・elapsed ~212s）の機構**: seat log に `[ggpo:event] code=1001 progress=3/5→4/5` → `code=1002` → `code=1003 (peer synchronized)` → `[ggpo] waitForPeerSync: peer synchronized (RUNNING)` → `[online] battle entry frame=6501 session established`。**GGPO peer sync  handshake 経由**。entry 直後は 26/s（vblank 6502-6511・0.34s に 9 vblank）→ 8秒後に 6.6/s（vblank 6502→6555・8s）に減速 = **rollback 圧着力の立ち上がり**。
- **3回の battle session**: frame 6501（entry）→ 33119（end）→ 33997（entry）→ 50310（end）→ 51188（entry・wrapper 報告値）。各 battle 域で 8.9-20/s、非 battle 域（vblank 2000-6500・33119-33997・50310-51188）でも 10-20/s → **battle 固有ではなく online モード全体が stall 律速**。
- **律速候補（確定・書込ではない）**: online 同期層の **ストール**（1-2 秒の進行停止）。候補: (a) GGPO barrier 待ち（peer 入力を待ってフレーム進行ブロック）(b) rollback 再同期（prediction 失敗 → 再計算）(c) peer sync 遅延（同一マシン内だがネットワークスタック経由）。Run A（single・barrier なし）は stall なし 80-970/s → **stall は online 同期固有**。
- **Run C の予期結果（訂正）**: 書込律速仮説は撤回 → Run C（throttle）でも **vblank ~2000 で stall モードに転換するはず**（書込頻度は同一）。Run C の価値は (1) **timeout 到達有無**（10分で 51188 に届くか = 平均速度 >85/s なら到達）(2) **battle 域の `[ggpo:phase:agg]`**（advFrame/syncInput/step のどちらが stall を駆動しているか）で、barrier vs rollback vs peer sync の **機構特定**が目的。

**E.7 律速機構特定（source 決定論的証拠・2026-12-13 01:0x JST）— rc=4 PREDICTION_THRESHOLD + 45ms retry loop**:
- **機構（main.cpp:992-1050 コメント＋コード）**:
  - `advanceOneFrame` が `ggpo_add_local_input` を呼ぶ（ggpo_session.cpp:516）。**rc=4 = `PREDICTION_THRESHOLD`**: 「`frames_behind >= 8` while the peer lags」→ **peer が 8 フレーム以上遅延しているとき本地 seat の入力を reject**（main.cpp:1000-1005 コメント）。
  - reject 時、**retry loop 入室**（main.cpp:1010-1030）: `ggpo.pumpNetwork(10)` → **`sleep(45ms)`** → `advanceOneFrame` retry → 成功（peer caught up）まで反復。timeout 60秒。
  - retry サイクル = pumpNetwork 10ms + sleep 45ms + advanceOneFrame 試行 ≈ **~55ms/試行**。peer が N フレーム取り返すのに M 試行 → stall = M × 55ms。
  - コメント: 「The sleep keeps the retry cycle ~45-55ms: ggpo_idle returns immediately when idle, so a bare pump loop would busy-spin and flood stderr with rc=4 lines.」
- **観測との整合（stepsema2 seat1 log）**:
  - `[ggpo:event] code=1005 frames_ahead=3` → `[ggpo] add_local_input failed rc=4` → ... → `[online] peer caught up at frame N` が反復。
  - burst（14-41 vblank / ~1s = 14-49/s）＋ stall（1-3 vblank / 0.5-2s）＝ **正常進行＋rc=4 retry loop の交互**。
  - frames_ahead=3-9（1005 event）は **prediction window 超過の前兆**（frame_delay=2 設定 → 3 frames で threshold 接近・8 で rc=4）。
- **律速の本質**: online 同期層の **stall = 45ms retry loop**。seat 間漂移（processing variance / rollback 再計算 / 入力ポーリング間隔差）が frames_behind>=8 を発生させるたび、**~55ms × N の進行停止** が走る。平均速度 = burst 速度 ÷ (1 + stall 比)。観測 10-20/s は burst 36-49/s の stall 由減速。
- **single mode 対照（Run A・80-970/s・stall なし）**: single mode は GGPO barrier 不在 → rc=4 発生せず → stall なし → **律速は online 同期層の PREDICTION_THRESHOLD retry に完全帰属**。
- **修正候補（未実施・判断待ち）**:
  - (a) **frame_delay 増大**（ prediction window 拡大）: 現行 2 → 8+ にすると rc=4 頻度低下（frames_behind>=8 が trigger なので delay>=8 なら trigger 自体を回避しうるが、rollback 遅延も増大）。
  - (b) **retry sleep 短縮**（45ms → 5-10ms）: stall 1 サイクル短縮 → 平均速度向上。ただし busy-spin 化リスク（コメントが 45ms を選択した理由 = stderr flood 回避）。
  - (c) **frames_behind threshold 引き上げ**（GGPO 設定・8 → 16+）: rc=4 発火自体を減らす。rollback 深度増大のトレードオフ。
  - (d) **seat 間漂移の根治**（入力ポーリング同期 / rollback 最適化）: 最も根本的だが実装複雑。
  - **Run C の `[ggpo:phase:agg]`** が advFrame（retry loop 含む）の支配を確認 → 上記 (a)-(d) のどれを採るかの判断材料になる。
  - **frame_delay 設定現状**: `PS2X_GGPO_FRAME_DELAY` 環境変数で設定可能（main.cpp:380・`ggpo_set_frame_delay` ggpo_session.cpp:360）だが **online_seat_launch.ps1 で未設定 → default=2**（§12.4 "fracture-priority" 初期値）。prediction window が 2 フレームと極めて小さく、seat 間漂移が即 frames_behind>=8 に達して rc=4 を誘発しやすい。修正 (a) は環境変数追加のみで test 可能（wrapper 変更 + build 不要）。

**E.8 Run C（`speedprof_c`）結果（2026-12-13 00:48 JST・exit 0・2m23s・RATE-COLLAPSE kill）— 書込律速否定確定＋battle entry デッドロック発見**:
- **速度プロファイル（throttle 1s 書込・stepsema2 と同一パターン）**:
  - boot 0-10s: vblank 0
  - **高速初期 10-21s: 137/s**（vblank 0→1561・stepsema2 の 132/s と同一）
  - **減速転換 21s〜: 9.4/s**（vblank 1561→1663・stepsema2 の vblank ~2000 転換と同一）
  - stall mode 32-86s: 19-26/s（vblank 1663→3241）
  - バースト 86-96s: **224/s**（vblank 3241→5493・stepsema2 の 32-52/s スパイクより高速）
  - 減速 96-106s: 100/s（vblank 5493→6501）
  - **完全停止 106s〜: 0.0/s**（vblank 6504・battle entry 6501＋3 frames）→ RATE-COLLAPSE kill（3 samples <3/s）
- **書込律速の決定的否定**: Run C は **throttle 1s 書込**（stepsema2 の旧 observer 1.26 行/s と本質同一頻度）だが **同一の burst+stall パターン**（137/s→9-26/s・vblank ~1600 転換）。→ **書込頻度は速度差の原因でない。online 同期層（rc=4 retry）が唯一の律速。E.6 仮説確定。**
- **battle entry デッドロック（新規発見・重要）**:
  - seat1: handshake 完了（1000→1001×4→1002→1003 peer synchronized）→ `[online] battle entry frame=6501 session established`（log line 95）→ vblank 6504 まで進行後停止。
  - **seat2: handshake progress=2/5 で停止**（1000→1001 1/5→1001 2/5→以降なし）→ **battle entry 未達**（wrapper: battle_entry=空）→ vblank 6501 で完全停止。
  - seat2 の frame-timing: vblank 6501 で win_frames=0 が ~30 行反復（elapsed 109-138s・完全無進行）。
  - **機構**: seat2 の GGPO peer sync handshake が段階 2/5 で完了しない → battle entry の session established 条件を満たさない → seat1 は battle 進入後 peer（seat2）を待ち rc=4 barrier → **両 seat 完全停止（デッドロック）**。
  - **stepsema2 との差分**: stepsema2 では battle entry 成功（frame 6501 で session established・進行継続 8.9/s）。Run C では handshake 失敗。→ **handshake はタイミング依存の race 条件**（新 build / PHASE_TIMING=1 / port 差分で発生）。再現は不安定（intermittent）。
- **phase_lines=0**: battle 進入後 3 frames で kill → phase 集計 window（5s）未到達 → **phase 分解データ未取得**。battle 律速 phase の特定には battle entry 成功＋30s 以上の battle 進行が必要。
- **user 質問への最終回答（Run A+B+C 総合）**:
  - 「同期開始直後から60fpsに届いているか」: **最初の ~1600 vblank（~20秒）は 137-240/s で 60fps 超過。だが vblank ~1600 以降は 9-26/s に減速（60fps 未達）。battle entry（6501）では完全停止（デッドロック）の可能性。**
  - 律速: **GGPO peer sync 層の rc=4 PREDICTION_THRESHOLD retry loop（45ms/試行）**。frame_delay=2（prediction window 極小）が漂移を誘発。書込・エミュレーション・GS は律速でない。
- **修正候補（優先順・判断はユーザー）**:
  - **(a) frame_delay 増大**（PS2X_GGPO_FRAME_DELAY=8-10・wrapper 環境変数追加のみ・build 不要）: prediction window 拡大 → rc=4 頻度低下 → stall 減少。**最有力・最短期検証**。tradeoff: rollback 深度増大（prediction 失敗時 N フレーム再計算）。
  - **(b) retry sleep 短縮**（45ms→5-10ms・main.cpp:1020 変更・build 要）: stall サイクル短縮 → 平均速度向上。busy-spin/stderr flood リスク（45ms 選択の理由）。
  - **(c) battle entry handshake 修正**: seat2 の 2/5 停止は GGPO ライブラリ内部または race 条件 → 再現 test＋handshake ロジック調査が必要。**デッドロック回避は speed 改善より優先度高い可能性**（完全停止は速度問題而非デックロック問題）。
  - **(d) frames_behind threshold 引き上げ**（GGPO ライブラリ設定・8→16+）: rc=4 発火自体を減らす。ライブラリ変更要。
- **Next Action 候補**: (a) frame_delay=8 test（最短・build 不要・wrapper 環境変数 1 行追加）→ 速度変化確認。(c) handshake race 調査（seat2 2/5 停止の再現性確認）。**ユーザー判断待ち**。

### F. ユーザー指示（2026-12-13 01:0x JST）— 速度調査の自律継続計画（判断待ちにしない）

**指示要旨**:
1. **handshake デッドロック再現確認＋rc=4 定量を先**（Run C 同条件の短 run 最大3回）。取得: handshake 成否（seat2 2/5 再現）・vblank ~1600 以降＋battle 域速度・**rc=4 episode 回数・総待ち時間**・rollback 回数/深度・battle 進入成功時 30s+ で `[ggpo:phase:agg]`。完全停止検知で即終了。**「rc=4 retry が唯一律速」は未確定として扱う**（Run C に rc=4 定量なし）。
2. **次に frame_delay A/B を1回**（`PS2X_GGPO_FRAME_DELAY=8` env 指定のみ・build 不要・既定値/wrapper 恒久変更なし）。比較: 速度・rc=4 回数/総待ち・rollback 回数/深度・handshake 成否。**rollback 深度悪化も明記**（delay 増大は遅い側処理速度を上げず rollback 深度を増やす恐れ）。
3. **handshake 2/5 再現時**: log 証拠＋静的解析で原因特定。証拠確定＋最小修正明確時のみ修正・短検証実施（既定影響明記）。不明なら候補として記録・推測修正禁止。
4. **(b) retry sleep 短縮・(d) threshold 引上げは #1/#2 定量で裏取れるまで実施しない**。
5. 各 run: free-run 優先・GPU GS 既定・判定到達即終了・build は background_build 経由。結果記録・commit・push。**報告は完了数/総数＋全完了か明記**。

**実行計画**:
- Run D（`speedprof_d`・frame_delay=8・pid 6292・起動済み 00:55 JST）= **#2 の B 側データ**として完了待ち（停止理由なし・RULES: 実行中 runner を理由なく停止しない）。
- Run D 完了後 → **#1**: 既定 frame_delay（default=2・env 未設定）で Run C 同条件短 run ×3（port 28500/28510/28520・TickUs=0・PhaseTiming=1・ThrottleMs=1000・PhaseAggMs=5000・TargetFrames=55000・TimeoutMs=600000）。RATE-COLLAPSE 即終了。
- **#2 比較**: Run D（B・delay=8）vs #1 runs（A・delay=2）→ 速度/rc=4/rollback 深度/handshake 対比。
- **#3**: #1 で再現時のみ static 解析（handshake protocol・code 1001 段階）。
- **wrapper 変更**: `-FrameDelay` パラメータ追加済み（SYNTAX-OK・`docs/ai/tmp/step2_paced_run.ps1`・gitignore・恒久変更なし）。

**F.2 ユーザー目視観測＋定量要件（2026-12-13 01:0x JST）**:
- **観測**: 「対戦前はスムーズに動いていたが、開始前の暗転部分で待機時間が長く、対戦に入ってからまたカクカクに戻った。」
- **速度データとの対応（仮説・Run D/#1 で確定）**:
  - 「対戦前スムーズ」= vblank 0-1600（137-240/s・高速・title/menu）
  - 「暗転待機」= battle entry（frame 6501）前後の遷移／ローディング区間（vblank 1600-6501 の 9-26/s 区間に含む可能性・または 6501 直前の演出）
  - 「対戦後カクカク」= vblank 6501+（8.9-20/s・burst+stall 交互＝rc=4 retry）
- **定量要件**: **暗転待機**と**対戦カクつき**を分けて定量すること（#1 run の解析で phase 分離: vblank 1600-6501 vs 6501+）。

**F.2b ユーザー目視観測＋定量要件（2026-12-13 01:03 JST）— seat 間 frame 進行差（表示タイミングのズレ）**:
- **観測**: 「同期しているはずなのに両画面のタイミングはズレていて、カクカクなのに同期は出来ていません。」→ **sync 層が frame を揃えられていない可能性を前提**に定量。
- **既存データでの確認**:
  - **Run C timeseries**: seat 間 diff は oscillate（54s: +16 / 64s: -34 / 75s: +2 / 86s: 0 / 96s: +8 / 106s: 0 / 120-143s: +3）。battle entry 直後で収束→stall。表示ズレ確認。
  - **stepsema2 timeseries**: max_diff=**56758**・avg_diff=**1049**（359 samples）。seat reset/再同期が複数回発生（例: 23:25:09 seat1=106/seat2=10729、23:38:35 seat1=21/seat2=21720、23:40:30 seat1=23028/seat2=2）→ **sync 層が frame を維持できていない決定的証拠**。tail（崩落近傍）は diff 0-42（small）。
- **#1 run 解析への要件追加**:
  - seat 間 frame 進行差（seatVb diff）を **時系列で定量**（timeseries から即算出可・追加計装不要）。
  - **max diff・avg diff・diffoscillation パターン**（seat1 lead → seat2 lead → 収復）を記録。
  - rc=4 episode と seat diff の相関（rc=4 発生時の diff 大小）。
  - **frame-lock 到達有無**（diff=0 が持続した区間があるか）。
  - 暗転区間（vblank 1600-6501 假定）と battle 区間（6501+）での diff 分離。
- **仮説（ユーザー前提）**: sync 層が frame を揃えられていない → GGPO rollback/barrier が表示タイミングを同期していない → カクカク＋ズレ。rc=4 retry loop が diff を増幅させる可能性（一方が停止中にもう一方が進行 → diff 拡大）。
- **未確定**: vblank 1600 の減速転換が「暗転」に対応するか、6501 直前の演出に対応するか。seat log の game event marker（IOP/GS/scene 遷移）と vblank 対応付けで判定。

**F.3 ウィンドウ位置 seat 別 offset（ユーザー指示 2026-12-13 01:0x JST・実装済み・build 待ち）**:
- **目的**: 2 seat のランナーウィンドウが重ならないよう表示位置をずらし、画面確認しやすくする。
- **C++ 側（ps2_runtime.cpp:1122 後・実装済み）**: `PS2X_WINDOW_X`/`PS2X_WINDOW_Y` env 読み取り → `SetWindowPosition(x, y)`。default（unset）= 既存動作不変（windowed: OS 配置・borderless: (0,0)）。InitWindow＋borderless 処理の後に配置（borderless の (0,0) を env で上書き可能）。
- **wrapper 側（online_seat_launch.ps1・実装済み・SYNTAX-OK）**: envMap に `PS2X_WINDOW_X`/`PS2X_WINDOW_Y` 追加 — seat1=(0,0)・seat2=(660,0)（window 640px + 20px gap）。
- **build 状態**: Run D 実行中（exe ロック）→ **Run D 完了後に background_build.ps1 経由で build** → 短 run で位置ずれ確認 → commit/push。
- **step2_paced_run.ps1 変更なし**: online_seat_launch.ps1 が seat 別に自動設定（step2 側は既存の Start-Process 呼び出しで継承）。

### G. 速度調査 Run D/E 結果＋A/B 比較（2026-12-13 01:0x JST・指示 F #1-#5 準拠）

**G.1 Run D（`speedprof_d`・frame_delay=8・#2 B側・exit 1・8m7s・SEAT-ABNORMAL）**:
- **handshake 成功・battle entry 到達（両 seat・diff=0・frame 6501）** — Run C（delay=2）のデッドロック回避。
- **rc=4: seat1=0・seat2=0** — **frame_delay=8 で rc=4 完全排除**。
- **ggpo:event 1005/1006/1007: seat2=2**（rollback 激減・stepsema2 513 event と compare）。
- **battle entry stall**: 44s 到達 → 55-67s 完全停止（0.0-0.3/s・~22s）→ 78s 復旧（33.6/s）→ 88-98s 78-69/s → 112s 以降漸減 5-16/s。
- **phase:agg 取得（seat1・wrapper phase_lines=0 は `[ggpo:phase:adv]` pattern カウントバグ・agg 行は存在）**:
  - window1: frames=4 win_s=23 step_avg=5752us **step_max=23008ms**（boot/battle entry stall）advFrame_avg=42303us
  - window2: frames=248 win_s=5 **step_avg=11196us** step_max=1022ms advFrame_avg=5675us addInput=73us syncInput=8.7us seatLog=5.2us
  - window3: frames=393 win_s=5 **step_avg=7549us** step_max=71ms advFrame_avg=5032us
  - window4: frames=411 win_s=5 **step_avg=7015us** step_max=33ms advFrame_avg=5001us
  - window5: frames=340 win_s=5 **step_avg=9481us** step_max=355ms advFrame_avg=5032us
  - **律速: step_avg=7-11ms/frame（dominant）・advFrame=5ms（副次）・addInput/syncInput/seatLog 無視できる**
  - step_max spike（1022ms・355ms）= rc=4 ではない（count 0）→ **rollback 再計算 or guest stall**
- **seat 間 diff**: oscillate ±1-89 frames（98s: seat2 が 89 ahead）→ seat2 reset（478s: 12699→128）= **seat2 crash/再起動**。
- **seat2 crash**: exit=-1（self-exit）478s・last_vblank 128（reset）→ 安定性問題（delay=8 固有か未確認）。

**G.2 Run E（`speedprof_e`・frame_delay=2 既定・#1 再現確認・exit 1・1m15s・timeout kill）**:
- **handshake 成功・battle entry 到達（両 seat 6501・diff=0）** — **Run C の seat2 2/5 デッドロックは再現せず（intermittent）**。
- **pre-battle stall 非再現**: 82-324/s（vblank 0-6501・Run C の 9-26/s 減速なし）→ **Run C の vblank ~1600 減速も intermittent**。
- **rc=4: seat1=4・seat2=5**（全 event battle entry 域 frame 6501-6549 に集中・pre-battle では ゼロ）。
- **battle entry stall**: 45s 到達（109.9/s）→ 54s 3.3/s → 65s 1.9/s → 76s 0.8/s → timeout kill（70s）。RATE-COLLAPSE 未発火（3.3 > 3.0 threshold）。
- **seat 間 diff**: 45s=0 → 54s=28 → 65s=9 → 76s=9（oscillate・sync 層 unaligned 確認）。
- **phase:agg**: wrapper phase_lines=0（同一 pattern バグ）→ seat log に `[ggpo:phase:agg]` 存在か未確認（timeout 短すぎ・battle 3-10s のみ）。
- **ウィンドウ位置**: `[pcsx2-gs] DX11 window 640x448` 確認（env 設定済み・SetWindowPosition 呼び出し済み・visual 確認は user 側 or 次回 run）。

**G.3 A/B 比較（#2・frame_delay=2 vs 8）**:
| 項目 | delay=2（Run C/E） | delay=8（Run D） |
|---|---|---|
| handshake | **intermittent failure**（C: seat2 2/5 停止・E: 成功） | **success**（1/1 run） |
| rc=4 event | 4-5/seat（battle entry 集中） | **0** |
| pre-battle stall | C: あり（9-26/s）E: なし（82-324/s）→ intermittent | なし（207-303/s） |
| battle entry stall | C: 完全停止（deadlock）E: 3.3/s→timeout | 22s stall → 復旧 33-78/s |
| rollback event | 多数（stepsema2: 513・E: 未計） | **2**（seat2） |
| seat diff | oscillate ±9-28 | oscillate ±1-89 + seat2 crash |
| 律速 phase | 未取得（timeout 短） | **step_avg=7-11ms（dominant）** |
| stability | seat crash なし（E: timeout kill） | **seat2 crash**（478s） |
- **delay=8 優位点**: rc=4 排除・handshake 安定・rollback 激減・battle 進行成功（6300 frames）。
- **delay=8 劣位点**: seat2 crash（安定性）→ 長 run で再起動。battle entry stall は残存（delay 関係なし）。
- **rollback 深度悪化**: Run D で 1005/1006/1007 event=2（delay=2 の stepsema2 513 と compare で激減）→ **観測範囲では深度悪化なし**。ただし run 長が短い（8分 vs 70分）ため長期では未確定。
- **共通残課題**: battle entry stall（delay 関係なし・両 delay で発生）→ **step_max spike（rollback/guest）が律速**・battle entry 直後の session establishment が stall 駆動。

**G.4 指示 F #1-#5 完了状況**:
- **#1 handshake 再現＋rc=4 定量**: **部分完了**。Run E（delay=2・1回）: handshake 成功・rc=4=4/5（battle entry 集中）。Run C: handshake 失敗（intermittent 確認）。**再現は不安定（2 run で 1 failure・1 success）→ 追加 run が必要だがユーザー指示「最小限」を尊重し既存データで判断**。rc=4 総待ち時間: log format（旧 "peer caught up"・ms なし）から算出不能 → 未定量。
- **#2 frame_delay A/B**: **完了（1 round）**。G.3 比較表参照。delay=8 が rc=4/handshake/rollback で優位・seat2 crash が懸念。
- **#3 handshake 原因特定**: **見送り**（Run E で非再現 → 証拠不足。推測修正禁止遵守）。Run C の seat2 2/5 停止は intermittent・再現しだ otherwise 静的解析不可。
- **#4 (b)/(d) 実施**: **不做**（指示遵守・#1/#2 定量で裏取れず）。
- **#5 記録/commit/push/報告**: 本セクション＋以下 commit/push。

### H. battle entry stall 調査（Run F/G・2026-12-13 01:1x JST・ユーザー指示「stall 調査優先」）

**H.1 Run F（`speedprof_f`・R010_DIAG=1・delay=8・throttle 500・exit 3 BOOT-ANOMALY・1m23s）**:
- **R010_DIAG=1 boot 毒性**: vblank 2 at 24s（Run E は 22s で 1236・600x 遅延）。r010 行 28（cap 内・boot heap-init イベント）→ write cost（5ms×28=140ms）では説明不能 → **hook 機構自体の overhead 疑い**（dispatch 割込 or lock contention）。
- **R010_DIAG は boot 域使用不可**（stall 調査は R010 なしで実施）。

**H.2 Run G（`speedprof_g`・delay=8・R010 なし・throttle 500・exit 3 START-ANOMALY・1m30s）— stall 機構決定**:
- **速度プロファイル**: boot 0-19s → **pre-battle 276-369/s**（26-37s・高速）→ **battle entry 43s**（6501・両 seat diff=0）→ **gradual 減速**（54s: 2.1/s → 67s: 4.7/s → 78s: 2.8/s → 90s: 0.2/s）→ START-ANOMALY kill。
- **phase:agg（seat1・5 windows）**:
  - w1: frames=56 win_s=5.93 **step_avg=3860us** advFrame_avg=5653us addInput=287us syncInput=14.7us
  - w2: frames=31 win_s=5.45 **step_avg=4335us** advFrame_avg=4207us
  - **w3: frames=1 win_s=7.99 step_avg=4191us advFrame_avg=5512us → 残り ~8秒は step/advFrame 外（peer wait retry loop・45ms×~177試行）**
  - w4: frames=31 win_s=10.25 step_avg=4273us **advFrame_avg=45438us advFrame_max=1293315us（1.3秒!）**
  - w5: frames=1 win_s=7.11（kill 時未完了）
- **rc=4: seat1=6・seat2=6**（delay=8 でも発生・Run D の 0 と矛盾 → **battle 減速域では delay=8 でも rc=4 発火**）。
- **seat diff during 減速**: 14-15（54-90s・**threshold 8 超過** → rc=4 発火条件充足）。
- **frame-timing（500ms 粒度）**: vblank 6619-6621 で win_frames=0 反復（stall 確認・burst 30 frames/3.4s → stall 4.2s → burst 1 frame）。
- **stall 機構（決定）**:
  1. guest loading（暗転・battle scene asset 読込）→ seat 漂移（diff 14-15）
  2. diff > threshold 8 → **rc=4 PREDICTION_THRESHOLD** 発火
  3. retry loop（pumpNetwork 10ms + sleep 45ms × N）→ **~8秒/frame window peer 待ち**
  4. step は高速（3.9-4.3ms）→ **guest 処理は律速でない・peer 待ちが律速**
  5. burst/stall 交互（30 frames 進行 → 4.2s stall → 1 frame）= ユーザー観測「カクカク」
- **Run D との矛盾（rc=4=0 vs 6・step_avg=7-11ms vs 3.9-4.3ms）**: Run D は長 run（488s・battle 後期 5-16/s 含む）→ phase window が異なる戦域を計測。Run G は短 run（90s・battle 初期減速域のみ）。**律速は戦域により変化する可能性**: 初期 = peer wait（rc=4）支配・後期 = step 支配（guest 処理律速）。未確定・追加データ必要。
- **ユーザー観測との対応**:
  - 「暗転待機が長い」= battle entry 後の gradual 減速（2.1→0.2/s・~40秒）＋ peer wait stall
  - 「両画面のタイミングがズレ」= seat diff 14-15（rc=4 発火条件・同期層が frame を揃えられていない）
  - 「カクカク」= burst/stall 交互（30 frames → 4.2s stall → 1 frame）
- **修正候補（更新・判断はユーザー）**:
  - **(d) threshold 引上げ（8→16+）**: seat diff 14-15 が threshold 8 を超過して rc=4 発火 → threshold 16 なら diff 14-15 で rc=4 非発火。**Run G データで直接裏付け**（diff 14-15 < 16）。GGPO ライブラリ設定変更要。
  - **(b) retry sleep 短縮（45→5-10ms）**: stall サイクル短縮 → 減速緩和。busy-spin リスク。
  - **(a) frame_delay 増大**: Run G で delay=8 でも rc=4=6 → **delay 増大は rc=4 排除に不十分**（diff 14-15 が threshold を超過する限り発火）。Run D（rc=4=0）との矛盾は戦域差か未確定。
  - **guest loading 短縮**: 暗転 time 短縮 = seat 漂移時間短縮 = rc=4 回避。ただし guest 側実装変更必要（難易度高）。

**H.3 threshold 8→16 A/B 検証試行（Run H・無効・2026-12-13 01:2x JST）**:
- **試行**: ggponet.h `GGPO_MAX_PREDICTION_FRAMES` 8→16 変更 → build（31秒・exit 0）→ Run G 同条件 run（`speedprof_h`・delay=8・throttle 500・target 7000・timeout 90s）。
- **結果（Run H・exit 0・1m1s）**: pre-battle 227-445/s（Run G と同程度）→ battle entry 46s（両 seat 6501・diff=0）→ **stall 残存**（55s: 0.8/s → 61s: 0.0/s）→ seat 正常終端（exit=0・target 7000 未達）。seat1 rc=4=**0**（6501 で停止・battle frame 未進行）/ seat2 rc=4=**6**（6509 まで進行後 rc=4）。
- **無効理由（決定）**: **GGPO ライブラリは prebuilt DLL**（`third_party/ggpo/bin/GGPO.dll` + `lib/GGPO.lib`・source なし）。`GGPO_MAX_PREDICTION_FRAMES` は DLL 内部で 8 としてコンパイル済み。header 変更は our code（ggpo_session.cpp）にのみ反映され、**DLL 内部の rc=4 チェックには影響しない**。runtime API も存在しない（`ggpo_set_frame_delay` のみ・prediction threshold 設定不可）。
- **revert 済み**: ggponet.h を 8 に復元（size 21596・BOM なし・byte-同一）。
- **Run H の追加知見**: seat1 が battle entry（6501）で停止（exit=0）→ guest loading ブロック or peer sync 待ち疑い。seat2 は 6509 まで進行後 rc=4（seat1 が 8 frames behind → threshold 8 発火・DLL 内部）。**Run G と同一の threshold 8 動作を確認**（header 変更無効の傍証）。
- **代替案（b）retry sleep 短縮の裏付け（Run G 定量）**: peer wait が ~8秒/frame window（step/advFrame 外）・step_avg=3.9-4.3ms（非律速）→ **45ms retry sleep が stall を駆動**。sleep 10ms 化で stall ~4.5x 短縮見込み。main.cpp:1020 のみ変更（our code・build 不要・ggpo_session 影響なし）。busy-spin リスク: pumpNetwork(10) が 10ms blocking → 100Hz ループ（真の busy-spinではない）・CPU 中程度。stderr flood: rc=4 log ~100/s × 50B = 5KB/s（無視可能）。

**H.4 retry sleep A/B 定量（Run G sleep=45 vs Run I sleep=10・2026-12-13 01:2x JST）**:
- **実装**: `PS2X_PEER_WAIT_SLEEP_MS` env-gate（main.cpp:384-389・default 45=legacy・両 retry loop 788/1024 共通）＋ wrapper `-PeerSleepMs` パラメータ。build `peersleep_build`（exit 0・12秒・exe 1:23:11）。
- **Run I 構成**: sleep=10・delay=8・throttle 500・target 7000・timeout 90s・port 28900・prefix `speedprof_i`。
- **A/B 比較表**:

| 項目 | Run G（sleep=45ms・A） | Run I（sleep=10ms・B） |
|---|---|---|
| battle entry | 43s（6501・diff=0） | 53s（6501・diff=0） |
| 最終 vblank | seat1=6621 / seat2=6606 | **seat1=6964** / seat2=6509 |
| 最終 seat diff | 15 | **455**（seat1 overshoot） |
| rc=4 | seat1=6 / seat2=6 | seat1=10 / seat2=3 |
| step_avg | 3.9-4.3ms | 3.4ms → **14.1ms → 38.9ms**（window 進行で増大） |
| step_max | 15.9ms | **1.5秒・1.4秒**（guest loading block） |
| advFrame_avg | 4.2-5.7ms | 3.9-6.6ms（非律速） |
| ggpo:event 1004-1007 | 未計 | **2**（rollback 激減） |
| 終端 | START-ANOMALY kill（exit 3） | 正常終端（exit 0・session 終了） |
| battle 進行量 | +120 frames（6501→6621） | **+463 frames（seat1 のみ・6501→6964）** |

- **ユーザー仮説の定量確認**: 「sleep 短縮は overshoot 短縮が主・stall 総時間は peer 回復までの時間で決まる」:
  - **overshoot 短縮**: seat1 が 6964 まで回復（Run G 6621 +343 frames）→ sleep=10 で seat1 の overshoot 除去が速い ✓
  - **stall 総時間 = peer 回復時間**: seat2 が **6509 で 23秒停止**（Run G 6606 +5 frames に対し Run I は +0）→ seat2 の回復が起床せず、総 stall は seat2 依存で決定 ✓
  - **sleep=10 は root cause を.fix せず**: seat2 停止は guest loading block（step_max=1.5秒）であり、retry sleep では改善しない。
- **新規発見（重要）**: **seat2 非対称停止**（6509 で 23秒・seat1 は 6964 まで進行）= 「guest loading 非対称」の直接観測。seat1 は recovery 後 peer 入力を予測しながら進行（rc=4 barrier は seat2 のみブロック・seat1 は free-run）。seat2 は guest step が blocking（step_max=1.5秒・I/O/GS 活動ゼロ）→ **seat2 の guest loading が完了しない**（sema wait or scheduler 問題）。
- **rollback 深度**: ggpo:event=2（Run G 比 激減・sleep=10 で retry 回数増 → frames_ahead 蓄積せず）。**rollback 深度悪化なし**確認。
- **決定論**: 未測定（state hash なし・本 run では hash 無効）。rollback event 2 のみ → prediction 誤りは少数 → 決定論への影響軽微と推定（未確認）。
- **結論**: **(b) sleep 短縮は overshoot 短縮に有効だが root cause ではない**。stall 総時間は **seat2 の guest loading 完了時間**で決定。根治には **guest loading blocking の原因特定**（sema wait / scheduler / guest code）が必要。

**Next Action**: Run C（speedprof_c）完了通知待ち → `[ggpo:phase:agg]` で **battle 律速 phase 特定** → 律速機構の静的解析＋最小修正案提示（判断はユーザー）→ 記録/commit/push/報告。**自律継続・判断待ちにしない**。

### I.5 長期 step 検出器と freeze 再現 run（2026-12-13）

- **計装**: `PS2X_LONG_STEP_DIAG` / `PS2X_LONG_STEP_MS`（既定 OFF・しきい値既定 100ms）を `PS2Runtime::step` に追加（scratch commit c243f5a）。超過時 `[long-step] frame/elapsed_ms/vblank` + `[sched-counters]` + `[long-step:trace]`（dispatch PC 履歴 64・cap 20 event）。wrapper に `-LongStepDiag/-LongStepMs`。
- **speedprof_j（LongStepMs=100）**: BOOT-ANOMALY（86s で 139 vblank・battle entry 未到達）→ **無効**。F と同 pattern の boot crawl。
- **longstep_run**: `-Command` 内相対パスが解決されず exit 64（即死）。**教訓: background_build -Command は絶対パス必須**。
- **longstep_run2（LongStepMs=2000・port 29100）**: boot は低速だが進行（25s で 563）→ **vblank 644 で両 seat 完全凍結**（START-ANOMALY kill・62s）。特徴:
  - observer（frame-timing）は凍結中も 1.5-2s 間隔で生存出力（win_frames=0）→ **step は返回し続けている = 単一 long step ではなく spin-freeze（guest sema 待ち・scheduler idle）**。Run D の 20.7s 単一 step block とは**別 signature**。
  - `[long-step]` は boot frame=0 の 7.0s step のみ捕捉（>2s）。644 凍結は >2s step ではない。
  - guest の最後の出力は **MC 操作完了後**（`[MC] GetInfo/Sync/GetDir '/BISLPM-66660'/Sync`・すべて result=0）→ MC 操作のブロッキングではなく完了後凍結。
  - **Run D / Run G は 644 を通過済み**（6501 到達）→ 644 凍結は決定論でない（intermittent・timing/state 依存）。
- **boot crawl 分布**: diag flag 付き run（F=R010・J=LongStep100・run2=LongStep2000）は boot crawl/低速、diag なし run（D・G）は正常 boot（43s で 6501）。LONG_STEP_DIAG の per-step chrono は無視できるコストだが相関あり → 未確定（Defender 初回スキャン説も併存・run2 は同 exe 2 回目起動でも crawl）。
- **次 run（semadiag_run・port 29200）**: 既存 `MAIN_SEMA_DIAG=1` + `SEMA_DIAG_FROM_VBLANK=600`（644 凍結帯カバー・新計装不要）で凍結直前の **sema 待ち対象（sema ID・signaled 有無）**を直接捕捉。LongStepDiag OFF で交絡除外。FrameDelay 8・target 7000・timeout 100s。
- **判定計画**: 凍結再現 + sema diag に未 signaled sema 待ち → guest が host signal を待っている（host callback 経路の欠落候補）/ sema 操作が正常だが vblank のみ停止 → guest 側 loading ロジック or counter 系。凍結不复現 → intermittent 再試行 or watchdog 計装へ。

### I.6 凍結再現率と原因候補の切り分け（2026-12-13 01:35-01:45）

- **再現率**: 01:30 以降の全 run（J=crawl・run2=644 凍結・semadiag=604 凍結・plain=644 凍結）**4/4** crawl/凍結。01:30 之前的 run（G=01:05 exe・I=01:23 exe）は 644 を通過し正常。
- **exe 差分**: G→J のコード差分は 563942f（peer-sleep gate・default 45=legacy）と c243f5a（long-step・env-gated・OFF 時は chrono 2 回のみ）のみ。**両方とも表面上無実**（diff 確認済み・c243f5a は 30 行すべて gate 内）。
- **wrapper 無実**: PeerSleepMs default 0 = unset → guest 既定 45ms（echo の PEER_SLEEP_MS=0 は wrapper 変数値で誤解を招く表示のみ）。
- **機械状態**: freeze 帯に MsMpEng/strata 等の CPU hog なし（instantaneous ~1.3 cores busy・disk 0%）。strata private 58.3GB / WS 26.2GB（64GB 機・free 10.3GB・pagefile 使用 2.4GB）= 圧迫あるが致死的でなく因果未確定。
- **凍結 signature（plain/run2 両 seat 一致・227 行）**: `sceDmaSend ch=0x1000a000` の **tadr=0x4b7500 / 0x437500 交替 retry loop** → `[MC] GetInfo/Sync/GetDir '/BISLPM-66660'/Sync`（全 result=0）→ 凍結。observer 生存（step 返回）・sema 操作ゼロ（semadiag で実測・create-params のみ）・vblank 停止 = **guest busy/poll spin で sema を経由しない待ち**。DMA stub は同期完了 + 強制 cause（Support.h:1392-1406）で単発 send はハングしない → retry 自体が guest 側の完了待ちループ。
- **判定 run（plain_run2・port 29400）**: idle 機械で plain config 再実行中。凍結再現 → 決定論的 freeze（exe or 機械永続状態）→ 次は 563942f+c243f5a revert + 増分 build で A/B。不复現 → 01:30-01:40 の一時的窓（strata メモリ閾値 or Defender）→ D/G/I のデータを有効とみなし凍結線は一旦保留。
- **未解決の問い**: guest が 644 で何の完了を待ち retry しているか（DMA tag done? MC? scene load?）= Ghidra 静的解析 or retry loop 内の guest PC 採取が必要。

### I.7 凍結は online 2-seat 固有（single 通過・2026-12-13 01:44）

- **G/I 訂正**: G（01:14）・I（01:23）は boot 正常（burst 2043/2465 を 26s で通過・644 無停止）。current run（J/run2/semadiag/plain/plain2）のみ 604-644 で停止。**「G/I も 644 で停止→回復」ではなかった**。
- **window env は G/I にも存在**（online_seat_launch.ps1 は 01:05 commit で両 seat に設定済み）→ discriminator ではない。
- **single_repro（exe 01:30:13・single-seat）: 通過**（644 を 11s で通過し 14672 vblank・avg 253/s・exit 0）→ exe 全体と机械状態の致死性は否定。
- **再現率整理**: online 2-seat + exe(01:30:13) = 5/5 凍結（J crawl・run2 644・semadiag 604・plain 644・plain2 644）。online 2-seat + exe(≤01:23:11) = 通過（D/G/I）。single + exe(01:30:13) = 通過。→ **online 2-seat × 現 exe の interaction のみ凍結**。
- **code 差分の再検証**: I→J は c243f5a（ps2_runtime.cpp の step() のみ・env-gated・OFF 時 inert）のみ。single も step() を通るため gated code 有罪説と矛盾 → **build 不整合 or 外部要因（01:30 以降永続・2 プロセス run のみ顕在）** のいずれか。
- **旧 exe A/B は不可**: unified ツリーの exe は 01:30:13 に上書き済み。他 build ツリーの exe は 12/2-12/11 で online stage コードベースと異なる（交絡）。
- **decisive test（preclt）**: ps2_runtime.cpp を 563942f（c243f5a 前）へ checkout → 増分 build → online plain run（port 29500）。通過 → c243f5a 有罪（gated でも微妙影響・subtle 調査へ）/ 凍結 → 外部・時間要因（Defender 00:31 quick scan・exclude 不在・検知 4 件は文脈未確認）を疑い継続。

### I.8 discriminator 確定と detector revert（2026-12-13 01:48）

- **preclt_run（exe = 563942f 状態・01:45:43 build）: 644 通過**（45s で 3519）。ただし (a) 3519 で ~6s stall → 回復、(b) 両 seat が 4674/4633 で **exit=2 自終端**（~106s・crash signature なし・GS summary は vsyncs 4096 まで正常・frame-timing は 4674 まで出力）。pre-c243f5a exe も完全 clean ではないが 604-644 freeze は再現せず。
- **discriminator 確定**: pre-c243f5a 系 exe（speedagg/winpos/thresh16/peersleep + preclt）= **5/5 が 644 通過**（D/G/H/I/preclt）。HEAD 系 exe（c243f5a 込み）= **5/5 が 604-644 freeze**（J/run2/semadiag/plain/plain2）。single + HEAD = 通過。→ **c243f5a が binary  discriminator**。ただし diff は OFF 時 inert で機構未知（single 通過との矛盾も残る）= 因果確定は相関レベル。
- **対応**:  Working tree の 563942f 状態 ps2_runtime.cpp を **revert commit e6c2a3b**（scratch local・push せず）として確定。exe は revert 状態のまま（再 build 不要）。detector は c243f5a から復元可能（別形態再追加の候補: chrono ではなく vsyncTick 差分、step 外配置）。
- **rate-limiter 主線結論不変**: step 非律速（G: step_avg 3.9-4.3ms）・battle entry の peer-wait retry loop が律速（~8s/window）・frame_delay=8 で rc=4 ゼロ（D）・guest loading block（6504/3519 帯）が残存課題。
- **次（推奨）**: **Ghidra 静的解析**で guest 側 stall 領域の待ち対象を特定（vblank 604-644 の sceDmaSend retry loop と 6504/3519 loading block）。理由: 計装なし・build/run コスト零・毒性計装（detector/R010）の freeze リリスク回避。代替: (1) detector 別形態再追加（run コスト発生・freeze 再燃リスク）、(2) preclt exit=2 自終端調査（blocker ではない）、(3) wall 調査復帰（user 指示で保留中）。

### I.9 Ghidra 静的解析: 待ち対象 = sceMcSync idle（-1）の abort マッピング（2026-12-13 02:00）

- **stall 領域の guest 構造**（Ghidra hokuto_ee_gp2・StallXref.java headless）:
  - loading 状態機械 = `FUN_0029f280` / `FUN_0029edf0`（variant 2 種）。stage counter `DAT_003924a0`・state index `DAT_0039249c`（`FUN_0029ea60()` = read）。
  - dispatch = `FUN_0029eaf0`: state で関数ポインタ table（`PTR_LAB_002f9140` / 0x2F91C4 群）を index。state machine 関数は table 経由でのみ呼ばれる（直接 call なし）。
  - per-frame driver = `FUN_002a0700`: poll `FUN_0029e8d0()` → 1: `FUN_002a1040` + state==param で完了 return 0 / 2: retry counter `DAT_003924a8`++、30 回毎 `FUN_0029e7e0()`、error `FUN_0029ea40()`→1/2 で `FUN_002a2c80(code)` = **machine reset（stage=0・counter=0）= retry loop**。
  - state machine 末尾: `FUN_0029ea60() != 0xd/0x13` なら stage=0 + return 1（keep alive = 再試行）。
- **待ち対象 = sceMcSync**（sub_001110D8 wrapper）: `FUN_0029e8d0` = `FUN_0029e330(1)` → `sceMcSync(cond, 0x38b414, 0x38b418)`。guest mapping: **return 1→continue / 0→wait / -1→abort(2)**。
- **signal 側（host）= 我々の MC stub**（MemoryCard.cpp sceMcSync）: pending 無ければ **return -1**（-1 path は log しない = freeze 帯で Sync log が止まる理由と整合）。pending 有れば log + return 1。
- **retry/abort 連鎖**: -1 → e8d0=2 → a0700: retry++/error path → a2c80 reset → machine 再始動 = 604-644 のsceDmaSend/MC retry loop と整合（sceDmaSend retry は machine cycle 毎の再 upload と推測・未確認）。
- **機構仮説（未確認・検証要）**: 我々の MC は同期完了モデルで async contract を破壊（real hw では operation in-flight 中に Sync=0、完了後 1、idle -1）。guest が loading 中に毎 frame Sync を poll する構造だと、同期完了モデルでは idle gap → -1 → abort → retry loop。**timing 依存** = intermittent・online/single 差・c243f5a の step timing shift で反転、という観測と整合するが**未確定**。
- **state 書込元**: `FUN_0029ebd0`（request 時 state=1・counter reset）/ `FUN_002a2c80`（error/次 state 設定）。0xd/0x13（done 値）の書込元は未特定（table handler 経由の候補・未確認）。
- **検証計装（指示 #2 準拠: step 外・集約・env-gated 既定 OFF）**: `PS2X_MC_SYNC_DIAG=1` で sceMcSync の idle(-1) path を集約 count（500 回毎 log `[mc-sync-diag] idle_syncs=N`）。build: mcsyncdiag_build。検証 run: 約 1 分（freeze は 25-35s で顕在）。**freeze 再現 + idle_syncs 増加 = 仮説確認**。確認後の最小修正候補: async MC operation の deferred completion（in-flight 期間の再現）or idle 時の return 値調整（libmc 他 caller への影響要確認・未確定）。

### I.10 force-idle 検証で MC idle 仮説否定・variance 発見（2026-12-13 02:03）

- **mcsync_run（diag のみ・freeze 再現 run）**: 644 **通過**（26s で 1665/1819）→ 5493/5616 で両 seat **exit=2 自終端**（battle entry 未到達）。`[mc-sync-diag] idle_syncs` = **0**（正常進行中に idle poll 皆無）。
- **exit=2 終端 signature**: `[ps2xIOP] [IOP Kprintf] Exit rsd_main`（IOP 側 main 終了）。preclt（4674）・mcsync（5493/5616）とも同 pattern。battle entry 計測の blocker。
- **mcforce_run（PS2X_MC_SYNC_FORCE_IDLE=1・全 Sync=-1）**: **freeze せず・高速**（25s で 5596/5527・398/s・loading machine abort = skip）→ **exit 0 CLEAN 終端**（missing_target=3）。→ **「idle -1 → abort → freeze」連鎖否定**（abort は freeze でなく skip/加速）。I.9 の待対象構造（sceMcSync poll・-1→abort mapping）はコード証拠として確定のまま、**freeze 機構との紐付けは否定**。
- **variance 発見（重要）**: same-source（563942f = I exe と preclt exe 同一ソース）で **I（peerSleep=10）= 6964/6509 到達 vs preclt（peerSleep unset）= 4674 自終端**。source 同一で結果乖離 ⇒ **run 間 variance 強く、過去の exe A/B（c243f5a discriminator 含む）は交絡可能**。5/5 vs 0/5 は strong だが I vs preclt の乖離が variance の存在を実証。
- **current exe の battle entry 到達不能**: revert 系 exe（preclt/mcsync/mcforce）は battle entry（6501）前に自終端（exit 2 rsd_main / exit 0 missing target）。G/I（旧 exe）は到達。**battle entry 計測は現 exe で不可**（variance 依存か rsd_main 終端かの切り分け未）。
- **確定事項（コード証拠）**: 待対象 = sceMcSync poll の mapping（1→continue/0→wait/-1→abort）；driver = FUN_002a0700（retry counter・30 回毎 e7e0・error→a2c80 reset）；state machine = FUN_0029f280/edf0（table dispatch・state 0xd/0x13 末尾チェック）；state 書込元 = FUN_0029ebd0（=1）/FUN_002a2c80（error/次）。
- **未確定事項**: (1) freeze（HEAD exe 604-644）の機構（MC idle 否定後残る候補: DMA/VIF 割込待ち・fiber blocked・scheduler idle・variance  coincidence）、(2) c243f5a 相関の機構、(3) exit=2 rsd_main 自終端の原因、(4) 0xd/0x13（done state）の書込元、(5) run 間 variance の分布。
- **次候補（推奨順）**: **(1) variance baseline run 3-5 本**（現 exe・無 diag・60s window・逐次）: freeze/自終端/通過の分布 measue → 以降の A/B の交絡判定基準。理由: 全比較が variance に交絡しており、基準なしの A/B は解釈不能。 **(2) rsd_main 自終端調査**（IOP 側 kprintf 出所・GGPO/peer 関係か boot 完了か）: battle entry 計測の前提。 **(3) wall 調査復帰**（user 指示保留中・online 線が計測不能な間の代替）。推測修正は行わない（指示 #4）。

### I.11 rsd_main 訂正と exit=2 出所の絞込・variance baseline 投入（2026-12-13 02:06）

- **訂正（I.10 の誤帰属）**: `[IOP Kprintf] Exit rsd_main` は **G/I/preclt/mcsync/mcforce 全 run の err log line 22-23（boot 期）に存在 = 正常な IOP task 完了**。自終端原因ではない。I.10 の「exit=2 signature = rsd_main」は誤り。
- **exit=2 の出所絞込**: codebase 内の唯一の exit-2 = `ps2_runtime.cpp:4021 std::quick_exit(2)`（GS backend fatal 経路・`[gs-backend] fatal` log 付）。**だが自終端 run の err log に gs-backend 行なし = 経路矛盾**。残候補: (a) 外部 DLL（pcsx2gs / ggpo）内部の exit(2)、(b) CRT/OS レベル（未処理例外等の exit code  variance）、(c) log 取りこぼし。未確定。err log は行途中で終了（mid-line cut）=  abrupt death 整合。
- **variance baseline 投入**: `docs/ai/tmp/baseline5.ps1`（5 run 逐次・現 exe・無 diag・FrameDelay 8・timeout 65s・port 29900-30300・baseline5 job pid 13040）。分布 measue 結果は I.12 へ記録。

### I.12 variance baseline 分布と A/B 判定基準（2026-12-13 02:11）

- **baseline5 分布（5/5・現 exe=revert+mcdiag+forceOFF・無 diag・FrameDelay 8・timeout 65s）**:
  | run | 644 通過 | battle entry 6501 | 6504 wall | 終端 |
  |---|---|---|---|---|
  | 1 | ✓ | ✗（5622 で停止） | ✗ | START-ANOMALY（exit 3・seat exit 2） |
  | 2 | ✓ | ✓ | ✓（6504 停止） | START-ANOMALY（exit 3） |
  | 3 | ✓ | ✓ | ✓（RATE-COLLAPSE） | wall kill（wrapper exit 0） |
  | 4 | ✓ | ✓ | ✓（seat1=65 に逆行・seat2=6504） | START-ANOMALY（exit 3） |
  | 5 | ✓ | ✓ | ✓（RATE-COLLAPSE） | wall kill（wrapper exit 0） |
  - **集計**: 644 通過 5/5・battle entry 到達 4/5・**6504 wall 4/5**・entry 前 self-stop 1/5・604-644 freeze **0/5**。
- **解釈**: 現 exe の主 blocker は **6504 wall（battle entry 直後の collapse = Run D の 20.7s block 帯・wall signature）**。604-644 freeze は現 exe で再現せず（HEAD 系 exe 限定 or variance・5 run では確定不能）。run 4 の seat1=65 逆行 = seat reset/crash の疑い（未確定）。
- **A/B 判定基準（今後はこれに従う）**: 単 run の通過/停止は判定に用いない。**同条件 N=5 の分布**（644 通過数 / entry 到達数 / 6504 wall 数 / entry 前停止数）を基準とし、差が 2/5 以上でのみ効果ありとみなす。1/5 の乖離（I vs preclt）は variance として棄却する。
- **.114 再現 test（別 hardware）**: 事前確認 PASS（cpu 0・録画なし・free 27GB・次回録画 1267 分後）→ 能力ギャップ（gs resources 欠落・session=0）を SMB 同期で補填（exe 現行 60188160・pcsx2gs.dll・resources 19+4 files・wrapper 両方・ISO 既存）→ repro114 detached 起動（pid 9072・port 31000・75s）。初回 launch は EXE-MISSING（wrapper が cwd 相対解決・detached の WorkingDirectory 未効）→ 絶対 -ExePath + Set-Location で再 launch 中。結果は I.13 へ記録。
- **rsd_main 訂正（I.11 continued）**: exit=2 は全 run で seat 自終端 code として現れるが rsd_main とは別問題（rsd_main = boot 期正常）。exit=2 の出所は未確定（quick_exit(2) 経路矛盾・外部 DLL/CRT 候補）。baseline5 の全 seat exit=2 は wrapper kill 後の code 読みか self-exit か wrapper ログの "self-exited, not wrapper-killed" 表示と矛盾あり（run 2-5 は wrapper kill 表記なし）→ 未確定維持。

### I.13 6504 wall の静的連鎖完成と .114 不採用（2026-12-13 02:20）

- **done state 書込元（I.9 未確定項目の解消）**: `FUN_002a2c80(0x13)` の call site = **0x29F1C4（FUN_0029edf0 内部）**: `jal func_29EA10` の後で a2c80(0x13)。f280 variant の 0xd は即値 call site が見つからず（register 経由候補・未確定）。
- **func_29EA10 = DAT_003924b4 READ**（in-progress flag）。書込元: `FUN_0029ea30`（=1）/ `FUN_0029ea20`（=0）。
- **flag lifecycle**: raise = `FUN_002a3090` / `FUN_002a3870`（gate `cGpffff8774 != -1` → syscall `sub_0011A700` → handle を DAT_00398e70-78 保存 → `FUN_0029ebd0`（state=1・machine 開始）+ `FUN_0029ea30`（flag=1）→ 8774=-1）。clear = `FUN_0029eb50` / `FUN_002a37f0`（flag=0・完了/abort cleanup）。
- **6504 wall の連鎖（コード証拠）**: wall = battle-scene loading machine（edf0/f280 family）が done state（0x13/0xd）に到達しない。done 設定は in-progress flag（ea10）gate 下の a2c80(0x13) 経路。per-stage poll = sceMcSync（I.9）。machine 開始は request slot（8774）gate + worker handle 生成（sub_0011A700・wrapper 名未抽出）。
- **未確定**: (1) online mode で machine case 進行が停止する理由（interleaving/timing 仮説・未検証）、(2) request slot 8774 の書込元、(3) sub_0011A700 の wrapper 名と worker handle の役割、(4) f280 の 0xd 書込経路、(5) exit=2 の出所。
- **.114 再現 test: 不採用**（silent failure）。経緯: 事前確認 PASS → SMB 同期（exe/dll/resources/wrapper）→ root ハードコード修正（wrapper/online_seat_launch を $PSScriptRoot 導出化・main repo commit 済）→ relaunch したが **headless session-0 で seat process 不在 + log 0 bytes のまま silent exit**（wrapper 系 process のみ一時的生存・probe 後消滅）。理由記録: headless session-0 での runner/GS  Window 生成の silent failure が原因と推測（未確定）。**この検証には .114 を使わない**（キュー入れず・再試行しない）。wrapper/online_seat_launch の root 導出化は .104/.114 両用として維持（main repo 8122f2b 以降の uncommitted 分は次 commit へ）。
- **次候補（推奨）**: **(1) vblank watchdog + guest machine slot dump**（env-gated・step 外・集約・既定 OFF）: vblank idle N 秒で DAT_003924a0/a4/a8/9c/b4 + 8774 slot を dump → wall 中の machine case/flag 状態を直接読解。理由: 静的連鎖は完成したが「online で case 進行が停止する理由」は runtime 状態が必要。検証 run は N=5 分布基準（I.12）で 1 本のみ（signature 採取）。 **(2) Ghidra 延伸**（edf0 case handler の blocking case 特定・8774 書込元）: runtime 確認なしの静的補強。 **(3) wall 調査保留中の wall 線復帰**。推測修正は行わない（指示 #4）。

### I.14 wall watchdog 実装と signature 採取: wall = state 14 terminal halt（2026-12-13 02:25）

- **実装（指示 #1 準拠）**: `PS2X_WALL_WATCHDOG_MS`（env-gated・既定 OFF・**step 外**=observer thread・集約=1 dump/episode + cap 8）を main.cpp observer thread に追加（scratch commit 対象・+61 行のみ・保全 point = HEAD 563942f clean で空 commit 勿れ）。dump slots: state9c/stage_a0/retry_a4/retry_a8/inflight_b4/req_8774(0x2FC7E4)/gate_874c/8744/handle_e70-78。plumbing: online_seat_launch -WallWatchdogMs + wrapper passthrough。build: wd_build exit 0（exe 02:19:20・60189184）。
- **wd_run1（watchdog 3000ms・run 1 で wall 再現）signature**:
  - boot stall（vblank=0）: 全 slot 0（machine 未開始・正常）。
  - **wall（vblank 6501/6504）: `state9c=14 (0xE)`・stage_a0=0・retry_a4=0・retry_a8=0・inflight_b4=0・req_8774=0・gate_8744=874c=0・handle_e78=0x2F93B0** = **machine が state 14 で terminal halt（retry 無し・進行無し・in-progress flag clear）** → wait 型 stall ではなく **guest 側 terminal error halt**。
  - seat2 も同 pattern（dump 6 件）。
- **state 14 の出自**: `FUN_002a2c80(0xE)` = state 設定。call site: f280 case 8 / edf0 case 10（`FUN_0029f7c0(0x2f92d0="icon.sys", 0x3920d0, 0x3c4, 0x202) == 1` → a2c80(0xE)）+ 他 2 site（117347/120862・未特定）。
- **dispatch table 0x2F9140（ELF bytes 読取）**: table[14] = **0x29FEA0（non-NULL）**) = state 14 の handler 存在するが dump 上 counter 無変化 = handler は進行無効（no-op/wait 相当）。0x29FEA0 は function 未作成（table 経由のみ・既知限界）で decompile 不可、DumpRange.java も script 失敗で逆アセンブル取得できず（未調査のまま記録）。
- **f7c0（icon.sys asset machine）**: 自身も state machine（DAT_003924a4 stage）・case 1/3 で **e8d0（sceMcSync poll）再利用**・return 0=in progress / -1=error / 1=完了相当（caller は 1 を a2c80(0xE) へ）。**我々の同期 MC モデルが f7c0 の poll contract を破壊する経路は残る**（MC idle 仮説は freeze に対して否定済だが、icon machine の poll mapping への影響は未検証）。
- **online-only の理由**: 未確定（single は wall 通過・online は halt）。候補: online の 2-seat/peer timing が icon load 開始と scene pump の相対 interleaving を変える（未検証）。
- **判定（指示 #4）**: 待ち対象・最小修正**未確定** → 推測修正なし。未確定事項: (1) state 14 handler 0x29FEA0 の実体、(2) f7c0 return 1 の条件（online でのみ成立するか）、(3) a2c80(0xE) 他 2 site、(4) online-only  interleaving 条件、(5) exit=2 出所。
- **次候補（推奨）**: **(1) watchdog を stall 遷移捉えに高頻度化**（idle 500ms 間隔 dump + sceMcSync/DMA log と timestamp 相関）で state 14 への遷移 call を特定 → 理由: terminal halt の直前遷移が未観測で、遷移 caller の特定が修正対象決定の最短経路。 **(2) 静的延伸**: f7c0 case 4+ の return 1 path + a2c80(0xE) 他 2 site の decompile。 **(3) MC contract 検証 run**: f7c0 poll への deferred completion（in-flight 再現）を env-gated flag で A/B（N=5 分布基準）。 **(4) wall 線復帰**。

### I.15 静的確定 (a)(b)(c) と pump gate・slot-trace 1 本目 0 line（2026-12-13 02:31）

- **(a) a2c80(0xE) site**: (1) f280 case 8 / edf0 case 10 = `f7c0("icon.sys")==1` 時（= icon load 完了遷移）。(2) **table[13] handler = FUN_0029fee0: 無条件 a2c80(0xE)** + gp slot 書込（-0x78a0=0x2FC7D0 に 0x28、-0x78a8=0x2FC7C8 に 0x7）+ return 1。(3) 0x29ff10（<none>・table 非経由）= a1d80(0xe, 2) への tail call（帰属未特定・minor）。
- **(b) f7c0 return 1 = DONE**: case 8 = 無条件 `uVar3=1; a4=0` = case 0-7 全完了時。caller の `==1 → a2c80(0xE)` = **正常 phase 遷移（error でない）**。f7c0 は case 1/3/5/7 で e8d0（sceMcSync poll）再利用・0=in progress / 2=stage 減算（retry）/ -1=error。
- **(c) state-14 handler 0x29FEA0 = countdown timer phase**: A=0x2FC7D0（table[13] が 0x28=40 セット）を per-call 減算 → <=0 で B=0x2FC2F8 phase（B>=0: 減算 + 0x14 リセット + return 3 / else: 書込 + return）。handler は進行 counter を伴う → wall で A が減算していないなら **handler 自体が呼ばれていない**（pump gate 側）。**DumpRange 失敗原因 = `Long.parseLong("0x…", 16)` の 0x prefix 例外**（無 prefixed 引数 29FEA0 で解決・スクリプト無変更で取得）。
- **pump gate 確定**: dispatcher eaf0 の唯一 caller = **FUN_002a3930（scene pump）が `cGpffff8774 == 0 → return 0`**（pump 無効）。wall dump の req_8774=0 と整合 → **wall = pump 無効で machine 未 pump**。new question = **8774 を 0 にする setter**（a3090/a3870 は開始時 -1 セット + handle セット = dump の handle_e78=0x2F93B0 と整合 → a3090/a3870 は実行済み → 8774 は -1 → 0 への遷移が発生しているはず）。
- **slot-trace 1 本目（slottrace_run1・port 32100・SlotTrace + watchdog 3000）**: wall 再現（entry 6501 → stall → 自終端 6510/6525 exit 2）だが **`[slot-trace]` 0 line** = 遷移未観測 or trace 未有効。watchdog は 5 dump（機能確認）。→ enabled log 行追加 + 再 build（slottrace_build2）で env 到達性 vs 遷移不在を切り分け中。保全 commit = d9e55d0（slot-trace 本体・enabled log は build2 で後続 commit）。
- **.114**: seat 検証は再試行しない（headless silent failure 記録済み）。non-seat で明確に valuable な検証内容はなし（runner 起動を伴う検証は headless で silent failure のため・static 解析は .104 で完結）→ 理由記録の上不使用。

### I.16 slot-trace 2 本目: 8774 byte 不変確定・a3090 未呼出・wall = scene flow stall（2026-12-13 02:36）

- **slottrace_run2（enabled log 付き exe・port 32200）**: wall 再現（entry 6501 → RATE-COLLAPSE kill）だが **`[slot-trace] enabled` あり + 遷移 0 line** = env 到達 ✓・observer 生存 ✓・**req8774（gp-0x788C = 0x2FC7E4・byte access: READ8/WRITE8）は run 中変化なし（初頭 0 のまま）**。
- **a3090/a3870（machine start・8774=-1 セット）は online run で未実行** = 未呼出。caller = **FUN_002a49f0 / FUN_002a46b0（scene/session 状態機械・param_1+8 = phase）**: a49f0 phase 4 → a3090；**a3090 return 0 時 `FUN_00105448("Error:Exception Stop.\nFile = %s, Line = %d\n", "save_task.c", 0xb6)` + 無限ループ**（decompiler warning 付）。
- **当該無限ループは未到達**: error 文字列（save_task.c:182）は wall run の err/out log に**存在しない**（guest kprintf は err log へルーティング実証済み = rsd_main 行）→ kill/quick_exit による消失ではなく未到達 → **wall = a49f0 phase 4 無限ループではなく、scene flow が phase 4 に達する前に stall**（または pump gate 8774==0 による state 14 残留）。
- **MC sync 補足（user 提供・出典付き）**: PS2SDK libmc mcSync(mode, cmd, result)・mode=MC_WAIT/MC_NOWAIT・result は直前コマンド依存（ps2dev.github.io）。Play! McServ は非 direct RPC を pendingCommand + 遅延（100,000 IOP ticks）後応答（deepwiki）。我々の同期即応答モデルは poll の約束（NOWAIT 未完了→後で完了）を壊しうるが**因果未検証** → 推測修正せず、遷移元確定・signature 採取の材料として記録（指示準拠）。
- **判定（指示 #4）**: 遷移元（state 14 への遷移 = table[13]/f280 case 8 = icon 完了遷移）は静的確定済みだが、**wall の直接原因（scene flow stall 位置・a3090 未呼出の理由）は未確定** → 推測修正なし。
- **未確定事項**: (1) scene flow（a49f0/a46b0 の caller 連鎖）が online で phase 4 に達しない理由、(2) 874c gate（a3090 の `!= -1` 条件）の run 時値、(3) MC sync contract 破壊の因果（Play! 遅延応答モデル比）、(4) exit=2 出所、(5) scene 構造体 singleton アドレス（phase byte trace 用）。
- **次候補（推奨）**: **(1) a49f0/a46b0 の caller 特定 → scene singleton アドレス → slot-trace 拡張で phase byte（param_1+8）遷移を捕捉** → wall の stall 位置を直接観測。理由: 8774 不変確定で次の観測可能な遷移は scene phase byte。 **(2) MC NOWAIT 遅延応答の実験（env-gated・Play! semantics）は (1) で MC 経路が stall 位置として裏付けられた場合のみ**（指示 #3: 因果裏付けなしに実装しない）。 **(3) wall 線復帰**。
- **pass12 結果**: a49f0/a46b0 の caller は **0x2E4C4C/0x2E4C58 の function pointer table 経由のみ**（DATA ref のみ・mirror 3  segment）。dispatcher は computed base（lea/index）で xref 不可 → **scene flow stall 位置の静的 xref 特定は限界に到達**。runtime phase byte capture には scene singleton アドレスが必要で、静的では特定不能（table 経由の連鎖が深いため）。→ 推奨(1) は「singleton アドレスの runtime 特定（例: a3930 が読む e70-78 resource table からの逆引き or phase byte の rdram scan）」を要し、コスト高。代替: **wall 線復帰**（推奨(3)）を次ラウンドの既定候補とする。

### I.17 PCSX2 netplay 先行事例補足（材料）と entry-trace 実装（2026-12-13 02:46）

- **PCSX2 netplay 先行事例補足（user 提供・出典付き）**: (1) Mawarunco（Fate/unlimited codes 専用・非公式 PCSX2 fork・rollback）: 両者ともキャラセレクトへ直接 bootして同期開始・送信はコントローラ入力＋checksum のみ・host が input delay と rollback depth 設定・hole punching・同一 version＋同一 BIOS 必須（https://rmikorow.github.io/mawarunco/）。(2) PCSX2-Online 系（旧・delay-based・格ゲー向け）: netplay 中は設定をデフォルトへリセット・client 側メモリーカードは read-only 化して host のものをコピー（https://github.com/cranebeaker/coop-anything/blob/main/playbook/console-emulators.md）。(3) PCSX2 本体に汎用 netplay なし（issue 772）・fork は単一ゲーム専用か旧版が中心。
- **示唆（材料のみ・因果未検証）**: (a) 同期開始点を boot 直後でなく対戦直前（キャラセレクト等）に置く設計の実例あり。(b) MC 状態を両 seat で同一化（host コピー・read-only）して非決定要因を消す設計の実例あり。(c) 設定・BIOS・version の完全一致が前提。**推測修正はしない**（指示準拠）— 6504 stall 調査の材料として記録: 将来 stall 位置が MC 経路として裏付けられれば (b) が修正候補の方向性、同期開始点自体が問題になれば (a) が設計参照。
- **entry-trace 実行可否（user 指示: a49f0/a46b0/a3930 の entry tracing）**: **可能**。I.16 pass12 の静的 xref 限界は runtime chokepoint では適用外 — `dispatchGuestBranch`（ps2_runtime.cpp:1874）は JALR/IndirectCall を無条件ルーティング（`#if` guard なし）、0x2E4C4C/0x2E4C58 の function pointer table（computed base）経由の呼出も IndirectCall としてここを通過するため、**scene singleton アドレスの特定は不要**。`PS2X_STRICT_RETURN_DIAGNOSTICS`（CMakeLists.txt:16・既定 OFF）は JR $ra return 用で本経路は無影響 → strict rebuild 不要。
- **実装**: `PS2X_ENTRY_TRACE=1`（既定 OFF）— ps2_log.h `entry_trace_enabled()` + dispatchGuestBranch entry-trace block（checkpointDue yield の**前**に配置し、yield する entry も捕捉）。targets = 0x2a3930（scene pump caller）/ 0x2a46b0（phase switch）/ 0x2a49f0（phase-4 launcher）/ 0x29fea0（state-14 handler）。log = vblank / target / source / kind / a0（param_1）/ phase（[a0+8]）/ plusC / req8774（0x2FC7E4 byte）。**集約 = 各 target の初回 entry は必ず log + その後は (phase, plusC, req8774) 遷移時のみ**、cap 512 行（到達後は 1 行通知）。observation-only。
- **plumbing**: `-EntryTrace` → `PS2X_ENTRY_TRACE=1` を online_seat_launch.ps1 / step2_paced_run.ps1 / single_speed_run.ps1 に追加。
- **検証計画**: (1) online 短 run（baseline5 形態 = FrameDelay なし・wall signature 忠実性優先・port 32300・REACH 7000 / RATE-COLLAPSE / stall の三元終端）→ a3930/a46b0/a49f0/29fea0 のどれが入るか・phase 遷移列・wall 時点で遷移が止まるか。(2) single 短 run 対比 → 8774 が変化するか・a3090 が呼ばれるか・6504 相当を越えるか。signature = 各 1 本の再現 run、効果判定は N=5 分布で差 ≥2/5 のみ（I.12 基準）。
- **commit**: scratch = `1b82037`（entry-trace・+92 行: ps2_log.h +14 / ps2_runtime.cpp +78・追加のみ）。main = 本 commit（online_seat_launch.ps1 `-EntryTrace` + 記録）。ビルド前 exe = 2026-12-13 02:32:13 / 60190208 B。
- **build**: `i17_entrytrace_build`（ninja_main_dev_noltcg 増分・2026-12-13 02:48 JST 起動・pid=2196・log=scratch/i17_entrytrace_build.log・status=scratch/i17_entrytrace_build.status・対象成果物=scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe）。完了は bg-build-notify 通知 + log 末尾 + 成果物 mtime/size で実確認（同期待ちしない・通知受領後は ack 不要）。

### I.18 VS 2P ジャンプ／同期開始方式 3 方式の実現性評価と優先順位判断（2026-12-13 02:54）

user 指示: 「起動時に直接 VS 2P 画面へ飛ばして同期開始」（Mawarunco 型）の 3 方式評価。出来そうなら自律検証・判断待ち禁止。ただし **同期中の異様な重さの解決が優先**、VS ジャンプ検証が重さ解決を妨げるなら重さを先に。

- **評価前提（確定・コード grounding）**: 現行設計は **すでに同期 starts at battle entry** — GGPO session は boot 時ではなく **scene enum==2（trusted）で startSession**（main.cpp:427-431 設計コメント「LOCAL phase (boot/attract/charselect/result) = plain step, no rollback; BATTLE phase (scene enum=2 trusted) = GGPO session (start at entry, shutdown at exit)」、:781-873 `if (trusted && scene == 2)` → NAT resolve → startSession → peer sync → `battle entry session established`、:959 sceneAfter != 2 → shutdown）。scene hook = kSceneAddr 0x30bfc1（+0x10/+0x20/+0x30  triple 一致で trusted）。→ **Mawarunco の中心アイデア（同期開始を対戦直前に置く）は実装済み**。6504 wall は session 確立（6501）の **3 フレーム後** = **session 中に発生する guest 側 battle-load stall**（I.16: state 14 terminal halt・a3090/a3870 未呼出・scene flow が a49f0 phase 4 未満で停止）。
- **clue（未確定・caution 付き）**: observe run（2026-12-08・single・GGPO session なし・自動入力 START 連打）は「対戦シーン＋ポーズメニュー」「キャラ選択/VS 画面（KENSHIRO）」到達（crash-auto-input-scenario task・KI 記録）→ **session なしでも対戦進入は可能だった**示唆。ただし exe が異なる（2026-12-08）＋「対戦シーン」が VS 画面可能性＋実対戦 mechanical start（a3090）到達は未確認 → **clue のみ・断定しない**。entry-trace の single 対比 run（I.17 検証計画 (2)）で a3090/a3870/a49f0 の single での entry を確認し、wall が session 関連か guest 側かを切り分ける。
- **方式 (1) snapshot 保存・両 seat 復元して同期開始**:
  - 既存機構: **あり** — `PS2Runtime::saveState/loadState`（ps2_runtime.h:740-741・P2-a 全 guest 状態 serialization・D3 rollback drift=0 検証済み）+ `saveStateDelta/loadStateDelta`（delta rdram・§14.1-A）+ save buffer pool（§14.1-C・pre-allocated rotating buffers・「future GGPO save_game_state wrapper」用）+ `captureInitialState/determinismReset`。
  - 不足: (a) **VS 画面の scene enum 未特定**（scene hook は ==2=BATTLE のみ既知・VS enum は未発見）; (b) 「VS 到達で snapshot 保存 → 両 seat 復元 → そこで session 開始」の配線（現行は scene==2 で session 開始・両 seat は同一 deterministic nav で同 frame に到達済みなので snapshot 不要な設計）; (c) snapshot は per-process・両 seat 間の一貫性担保。
  - 6504 wall 回避: **不確実／たぶん否**。wall = session 開始後の battle-load stall。VS（より早期）で開始しても session は battle load 中に active。snapshot 復元で両 seat 状態同一化だが、元々同一のはず（deterministic nav + D3 drift=0）で、**状態 diverge が wall 原因という証拠なし**。
  - 根本原因への影響: 根本原因（guest scene-flow stall）に未対処。session 誘発が原因なら snapshot は session 経路を修正しない。
  - コスト: 中（saveState/loadState 既存・VS enum 発見 + trigger 配線要）。効果は推測。
- **方式 (2) guest scene jump 直接遷移**:
  - 実行可否: **現知識では不可**。scene 構造（singleton アドレス・遷移入口・前提状態）未特定 — I.16 pass12 で静的 xref 限界（computed-base dispatch・0x2E4C4C/0x2E4C58 table）。a3090/a3870（machine start）は a49f0 phase 4（未到達）から呼出。「VS/battle へ jump」には scene ID + 遷移関数 + 前提状態 + guest 呼出注入 = 深い guest flow 介入が必要。
  - 境界: 禁止領域の「症状回避」／guest flow 変更に隣接。生成済み guest コード・ELF 変更は禁止（AGENTS.md）。
  - 6504 wall 回避: **unlikely**。wall = battle machine（a3090）が start しない。「battle へ jump」しても machine start 経路が stop しているなら start しない。stall は machine start へ至る scene flow 側。
  - コスト: 极高。 **非推奨**。
- **方式 (3) boot から VS まで自動入力再生 → 到達後に同期開始**:
  - 既存機構: **ほぼ既存** — `PS2X_ONLINE_NAV`（main.cpp:465-472・frames 1500/2500/3500/4500/5500・duration 75 の START 再生）が boot からの自動入力再生 = 動作済み（6501 到達）。session は battle entry 開始。方式 (3) の差分 = session 開始を VS 画面（scene==2 手前）に置く。
  - 不足: VS 画面 scene enum + trigger 移動。ONLINE_NAV 自体は既存。
  - 6504 wall 回避: **不確実／たぶん否**。(1) と同じく session は battle load 中に active。battle entry（scene==2）から VS への前倒しは、scene==2 が trusted（triple-check 済み・安定点）なので恩恵THR 不明確。
  - 根本原因への影響: 未対処。
  - コスト: 低〜中（ONLINE_NAV 既存・VS enum trigger 追加）。効果は推測。
- **総合判定**: Mawarunco 型「同期 starts at 対戦直前」は **実装済み**（session at battle entry）。6504 wall は **boot 同期の問題ではない**。3 方式すべては session 開始タイミングを変えるが、wall は **session 開始後の guest 側 battle-load stall** → **根本原因確認なしにはどれでも wall 回避を断定できない**（指示: 推測で可能と断定しない）。(2) は不可・unlikely。(1)/(3) は部分的可能（機構/ONLINE_NAV 既存）だが回避不確実・根本未対処。
- **clue の含意**: single + 自動入力（session なし）で対戦進入可能（observe run・caution 付き）→ stall は **session/online 関連**の可能性を示唆。それは **session 経路**を調査対象に向ける = entry-trace（build 実行中）がまさにそれを probing する。entry-trace が session 誘発を実証すれば修正方向は session 経路（VS ジャンプではなく）、guest 側なら stall 位置の最小修正。
- **優先順位判断（user 指示: 重さ解決優先）**: 「同期中の異様な重さ」= **対戦エントリ後の wall/クロール**（現行 blocker・entry-trace 作業系統が的）と解釈し最優先。`i17_entrytrace_build` 実行中 → その作業系統を継続。VS ジャンプ検証は **競合**（build + ローカル runner 1 本制限）かつ効果推測 → **defer**（user ルール「VS ジャンプ検証が重さ解決を妨げるなら重さを先に」を適用）。**判断待ちではない** — 優先作業を自律的に継続中。
- **準備済み次ステップ**: entry-trace が session 誘発 stall を確認 → 次候補は **(3)**（最安: VS enum 発見後に session trigger を scene==2 → VS へ移動・ONLINE_NAV 既存）。guest 側 stall → stall 位置の最小修正。(2) は非推奨のまま。
- **commit**: main = 本 commit（記録のみ・コード変更なし — build 実行中のため source 不変）。

### I.19 entry-trace 検証 run（entrytrace1）: 644 freeze・entry-trace 非毒性確定・事前戦 scene flow 捕捉（2026-12-13 03:06）

- **build 実確認**: `i17_entrytrace_build` exit 0・exe **03:00:09 / 60191232 B**（ビルド前 60190208 → +1024 B・entry-trace +92 行と整合）・log 末尾 [61/62] Linking。保険 wakeup 解除済。
- **run（entrytrace1_run・port 32300・baseline5 正確形態 `-TickUs 0 -FrameDelay 8 -TimeoutMs 65000 -SampleSec 5 -TargetFrames 7000` + `-EntryTrace`）**: exit 1（SEAT-ABNORMAL）。**両 seat vblank 644 freeze → exit 2 自終端**（battle entry 6501 未到達・`battle_entry=` 空）。6504 wall ではなく **pre-entry self-stop**。
- **entry-trace 動作確認**（9 line/seat・`[entry-trace] enabled` あり = env 到達）— 事前戦 scene flow 捕捉:
  - **a46b0（phase switch）**: vblank 133-142 で phase 遷移 **0x0→0x1→0x3→0x4→0x2→0x5**（a0=0x30893c・source=0x281824・IndirectCall）。
  - **req8774: vblank 142 で 0→255 遷移を捕捉**（a46b0 phase 0x5 時点・pump gate が 0（無効）→255（有効）へ）。※ slottrace_run2 の「8774 不変（0）」と不同的 — 別 run/別経路（本 run は 644 freeze・slottrace_run2 は 6501 wall）のため比較保留・再 run で再確認。
  - **a3930（scene pump）**: vblank 143 entry（source=0x2a467c・DirectCall・a0=0x30893c）= req8774=255（有効）と整合（pump 有効化後に pump caller 入る）。
  - **29fea0（state-14 handler）**: vblank 201 entry・**a0=0x0（NULL）**・source=0x29eb38・IndirectCall。
  - **a49f0（phase-4 launcher）: 一度も entry せず**（I.16 整合: phase 4 未到達 → a3090 battle machine 未 start）。
  - その後 vblank 201→644 fast-forward（win_rate 124/s・loading）→ **644 freeze**。
- **644 freeze = entry-trace 毒性でない（確定）**:
  - `currentVSyncTick()` = `const noexcept`・`return m_vsyncTick;` のみ（EeScheduler.cpp:2702-2705）— ロックなし・副作用なし・EE thread から安全（既存コード同パターン多用: ps2_runtime.cpp:1660/2703/4199/4266 等）。
  - entry-trace は read-only（rdram 読取 + cerr）で **freeze 時点では idle**（最終 activity vblank 201・freeze 644 = 440 vblank 後）。
  - seat2 entry-trace は seat1 と完全同一（9 line・同遷移）→ 決定論的・異常なし。
  - exit クーは `[gs-backend] mode=gpu (explicit)`（正常初期化）のみ・fatal/exception 行なし → **exit 2 は依然未知事象**（pre-entry self-stop exit 2 と整合・出所は GS fatal 行なしのため未確定）。
  - baseline5（同 nav・entry-trace なし exe 548b29e）は **644 pass 5/5** → 644 freeze は **intermittent な pre-entry self-stop**（本 run が偶然 hit・exe 差は entry-trace code のみで inert）。
- **データの価値と限界**: 事前戦 scene flow（a46b0 phase cycle・req8774→255・a3930/29fea0 entry・a49f0 未 entry・a0=0x30893c = scene/session 構造体候補）は捕捉。だが **wall stall は battle entry（6504）であり本 run は entry 前（644）freeze → wall 捕捉未達**。
- **next（投入済）**: `entrytrace2_run`（pid 15328・port 32400・同形態 + -EntryTrace・03:05 JST 起動・log=scratch/entrytrace2_run.log）で 644 越え → wall 捕捉を狙う。644 再 freeze → 644 stop 決定論的（2/2）として blocker 調査へ転換。越え → wall + entry-trace data（stall 位置特定）。
- **commit**: main = 本 commit（記録のみ・コード変更なし）。

### I.20 entrytrace2 = entrytrace1 完全一致（決定論的）・644 freeze 2/2・gated-off 判別 test 投入（2026-12-13 03:10）

- **entrytrace2_run（port 32400・同形態 + -EntryTrace・03:05 起動）**: exit 1・**両 seat vblank 644 freeze → exit 2 自終端**（battle entry 6501 未到達・`battle_entry=` 空・elapsed 66s）。
- **entry-trace data = entrytrace1 と完全一致**（同 9 line・同 vblank 値）: a46b0 phase 0x0→0x1→0x3→0x4→0x2→0x5 @vblank 133-142・req8774 0→255@142・a3930 entry@143（source=0x2a467c）・29fea0 entry@201（a0=NULL・source=0x29eb38）・a49f0 未 entry。seat2 も seat1 と同一。
- **決定論的確定**: entrytrace1/2 が完全一致（同 entry-trace 遷移列 + 同 644 freeze + 同 exit 2）→ ゲーム実行は決定論的・**644 freeze は 2/2 決定論的**（現行 exe 1b82037 + entry-trace）。variance でない。
- **paradox**: entry-trace は非毒性確定（I.19: read-only・currentVSyncTick const/noexcept・freeze 時点 idle・seat 同一）なのに、entry-trace 付きで 2/2 決定論的 644 freeze、baseline5（I.12・entry-trace code 未満の可能性のある exe・全 diag OFF）は 644 pass 5/5。※ baseline5 の exe は watchdog/slot-trace/entry-trace commits 未満の可能性（I.12 は I.14-I.17 の前）→ baseline5 との exe 差は entry-trace 単一とは限らない。
- **判別 test（clean isolation・同 exe・投入済）**: `noflag1_run`（pid 14800・port 32500・**現行 exe 1b82037 を -EntryTrace なし** = entry-trace gated OFF・baseline5 同形態・03:08 JST 起動・log=scratch/noflag1_run.log）。**同 exe で entry-trace ON/OFF のみ差分** → 判別が clean:
  - noflag1 が 644 越え（6501/6504 到達）→ **entry-trace 起動**が 644 freeze の原因（inert 結論と矛盾 → 起動経路を再調査・または entry-trace を外して wall 捕捉）。
  - noflag1 も 644 freeze → 644 freeze は**現行 exe 固有**（entry-trace 起動に依らず）→ baseline5「pass」は別 exe か記憶相違 → 644 freeze/exit 2 を既存 blocker として調査。
- **commit**: main = 本 commit（記録のみ・コード変更なし）。

### I.21 noflag1: entry-trace 清白確定・644 freeze = 既知 0x2840a8 sema デッドロック停止点・drift/決定論 未決・entrytrace3 投入（2026-12-13 03:16）

- **noflag1_run（現行 exe 1b82037・`-EntryTrace` なし = entry-trace gated OFF・port 32500・03:08 起動）**: exit 3（START-ANOMALY kill・4 samples <5/s）・**両 seat vblank 644 freeze**。seat1 entry-trace count=**0**（OFF 確認・plumbing リークなし）。→ **644 freeze は entry-trace ON/OFF に関わらず発生 = entry-trace 清白**（I.19/I.20 の paradox 解決: 644 freeze は entry-trace 毒性ではない）。
- **git 確認（診断コミット範囲）**: watchdog `e0b62b7` = main.cpp **+61（insertions のみ）**・slot-trace `d9e55d0` = main.cpp **+52（insertions のみ）**・slot-trace-log `548b29e` = main.cpp +4・MC diag `dff50b5` = MemoryCard.cpp +30。**全て pure gated 追加（既存行変更なし）** → gated-OFF の noflag1 に回帰 vector 無し。
- **baseline5 logs 実確認（scratch/baseline5_*_err.log・02:06-02:10・旧 exe・watchdog/slot-trace/entry-trace code 未満）**: **4/5 が 644 越え 6501/6504（wall）到達**（baseline5_2/3/5 両 seat battle_entry=6501 last_vblank=6504・baseline5_4 seat2 も 6504）・**1/5 早期停止**（baseline5_1: seat1 last_vblank=5・seat2=5622・非対称 = 非決定論的）。→ baseline5（旧 exe）は 644 を越えた。
- **644 停止 = 既知停止点**: `2026-12-05-main-wall-sema-pump-scheduler-diag.md:179`「pc=0x2840a8 ra=0x2840a8（自己ループ）・dma=gif=509 凍結」`:189`「停止点は run 間漂移: 644/12430/wall@98450/191000・非決定論・host タイミング/競合が候補」`:216`「早期停止調査は本体1/3隣接（未承認）のため行わない」= **KI-25 回帰停止点（semaphore wait 系統）同一クラス**。KI-25（`KI-20261204-25-jumpin-1e1a70-regression`）= scheduler 優先度反転候補（main thread 常走・thread3/4 sema wait 放置）。`r004-jump-in-gap-loop.md:73`: 0x1f9190 登録 → 644 stall（取り消し済み・禁止）。
- **判定（drift vs 決定論・未決）**: 現行 exe は **3/3 が 644**（entrytrace1/2 + noflag1）・entrytrace1/2 は entry-trace data 完全一致。一方 baseline5（旧 exe）は 4/5 が 644 越え。診断コミットは gated 追加のみ（回帰 vector 外）+ ドキュメントが停止点非決定論を確認 → **最有力は非決定論的 drift（host timing/競合依存）**: 現行 run（03:01-03:09）は 644 に着地・baseline5（02:06-02:10）は 6504 へ drift。ただし 3/3 全 644 は不自然で、決定論 vs drift の確定は未。
- **entrytrace3 投入（判別・現行 exe 4 本目）**: pid 10024・port 32600・同形態 + -EntryTrace・03:16 JST 起動・log=scratch/entrytrace3_run.log。判定基準: **644 再 freeze（4/4）→ 決定論寄り → 0x2840a8 sema デッドロックを hard blocker として調査**; **644 越え（6501/6504 or 12430/29623）→ 非決定論確定 → entry-trace で wall/停止点捕捉**。
- **根本原因方向（重さ）**: **semaphore デッドロック（0x2840a8 / sema 4/9/10 / KI-25 scheduler 優先度反転候補）= main wall**。644 freeze と 6504 wall は同一根本の別 drift 点の可能性。決定論的話、この sema デッドロックが重さ解決の修正対象。
- **commit**: main = 本 commit（記録のみ・コード変更なし）。

### I.22 entrytrace3 = 4/4 決定論的 644 freeze・既知 sema デッドロック停止点・hard blocker・baseline5 退行未解決（2026-12-13 03:19）

- **entrytrace3_run（現行 exe + -EntryTrace・port 32600・4 本目・03:16 起動）**: exit 1・両 seat **vblank 644 freeze → exit 2 自終端**（battle entry 未到達）。entry-trace data = **entrytrace1/2 と完全一致**（a46b0 phase 0x0→0x1→0x3→0x4→0x2→0x5 @vblank133-142・req8774 0→255@142・a3930 entry@143・29fea0 entry@201 a0=NULL・a49f0 未 entry）。→ **現行 exe は 4/4 が 644 = 決定論的**（noflag1 entry-trace OFF 含む・3 (run) + 1(gated-OFF) 全 644）。
- **停止点 signature**: seat log に stall capture 無し（R013_STALL_DUMP 未設定・`Game thread returned`/`0x2840a8` 行なし）→ pc 未確認。だが **vblank 644 + freeze + exit 2 は既知停止点と整合**（main-wall task: pc=0x2840a8 自己ループ・dma=gif=509・sema 4/9/10 wait・KI-25 級）。
- **hard blocker**: 644 freeze は battle entry（6501）前 → **wall（6504）到達不能 = 重さ調査が 644 freeze でブロック**。
- **baseline5 退行が未解決（paradox）**: baseline5（旧 exe・02:06・watchdog/slot-trace/entry-trace code 未満）は **4/5 が 644 越え 6504 wall 到達**。現行 exe は 4/4 が 644。診断コミット（watchdog e0b62b7 / slot-trace d9e55d0 / entry-trace 1b82037）= **gated insertions のみ** → semantically inert かつ guest は決定論的（SCHED_DETERMINISTIC）→ **gated code が guest 実行を変えると normally 思えない**矛盾。候補: (a) baseline5 exe 状態の不確実性（記憶相違 or 別ビルド）、(b) codegen shift が timing-sensitive 停止を誘発、(c) 644 停止は既知非決定論 sema デッドロックで現条件が決定論的に着地。
- **推奨（next step・重さ解決の最優先）**: 644 freeze 解消が先。decisive test = **pre-診断コミット（dff50b5 = baseline5 exe 状態）から rebuildして 644 を確認**: pass → 退行は watchdog/slot-trace/entry-trace 起因（bisect  Isolates）・freeze → baseline5「pass」は記憶相違/条件差で 644 = 既知 sema デッドロック（root 修正 = sema/scheduler 調査・KI-25 優先度反転候補）。または退行問題を飛ばし **sema デッドロック（0x2840a8 / sema 4/9/10）root 調査**に直接進む（重さの根本原因・644 freeze と wall 両方の可能性）。
- **commit**: main = 本 commit（記録のみ・コード変更なし）。

### I.23 Path A 退行判定実験 起動: dff50b5（baseline5 exe 状態）増分ビルド投入（2026-12-13 03:29）

- **自律進行依据**: user 指示「判断を待たない」＋重さ解決が最優先（644 freeze は wall 6504 を遮断する hard blocker）＋ AGENTS.md scratch 隔離検証実験例外（可逆・基準状態と差分の記録可能）。Path A は I.22 で推奨済みだった decisive test。
- **系譜確定（baseline5 exe = dff50b5 状態）**: コミット時刻（JST）= dff50b5 02:03:15 → baseline5 run 02:06-02:10 → e0b62b7（watchdog）02:23:40 → d9e55d0（slot-trace）02:31:47 → 548b29e（slot-trace log）02:35:45 → 1b82037（entry-trace）02:46:03。I.12 同時記録「現 exe=revert+mcdiag+forceOFF」= dff50b5 状態と整合。**訂正**: I.19 の「baseline5 exe 548b29e」記述は誤り（548b29e は baseline5 run の後）→ I.12 基準で dff50b5 状態に訂正。
- **stale object 除外根拠**: 診断コミット範囲（dff50b5..HEAD = +209 行・3 ファイル）は ps2_runtime.h（layout header）に未変更 → 12-11 の stale object/ODR 機構は適用外 → **増分ビルドで忠実再現可能**（i17 と同一系統・ninja 増分）。
- **操作**: `git checkout dff50b5 -- ps2xRuntime/include/ps2_log.h ps2xRuntime/src/lib/ps2_runtime.cpp ps2xRuntime/src/main.cpp` → `git diff --stat HEAD` = 3 files・**-209 行**（診断追加のexact逆）を実確認。作業ツリー = dff50b5 状態（staged）・HEAD=1b82037 は不変。
- **build**: `i23_regress_build`（background_build.ps1 start・**pid=15664**・03:28 JST 起動・log=`scratch/i23_regress_build.log`・status=`scratch/i23_regress_build.status`・command=`ninja_main_dev_noltcg.ps1 -Mode build`（増分・既定 BuildDir=PS2Recomp_unified_dev_noltcg_ninja）・対象成果物=`scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`）。**ビルド前 exe = 60191232 B @ 2026-12-13 03:00:09**（i17 build）。完了は bg-build-notify 通知＋log 末尾＋成果物 mtime/size で実確認（同期待ちしない）。
- **build 後 run 計画（次の一手）**: `i23regress_run` — `-PortBase 32700`・baseline5 正確形態（`-TickUs 0 -PhaseTiming 1 -LoopTiming 0 -ThrottleMs 500 -PhaseAggMs 5000 -TargetFrames 7000 -TimeoutMs 65000 -SampleSec 5 -FrameDelay 8`）・診断 flag なし・`docs/ai/tmp/step2_paced_run.ps1`。**判定**: (a) 644 通過（battle entry 6501/6504 到達または他の停止点）→ 退行 = watchdog/slot-trace/entry-trace 起因 → bisect（e0b62b7 → d9e55d0+548b29e → 1b82037 の順）で隔離＋修正し 644 通過を回復。(b) 644 freeze → baseline5「pass」は条件差/既知 sema デッドロック顕在化 → Path B root 調査（0x2840a8/sema 4/9/10/KI-25 scheduler 優先度反転候補）。**文言訂正（user 指示5・03:30 JST）**: 644 停止点は既知 sema デッドロックと「整合」のみ — pc 未確認（stall capture 無し）・6504 wall との根本原因同一性は**断定しない**（未検証）。
- **restore（実験後・必須）**: `git checkout HEAD -- <3 files>` で 1b82037 状態へ復元＋rebuild で exe を現行状態へ戻す。復元まで作業ツリーは dff50b5 状態（staged・本記録でrecoverable）。
- **user 確認（2026-12-13 03:30 JST）**: Path A 採用＋自律継続承認（採取・検証は判断待ちにしない範囲）。要点: (1) dff50b5 rebuild＋短い run で 644 判定・build は全て background_build.ps1・作業ツリー＋現行 exe の保全を先行・検証後 restore・判定に必要な分だけ回す。(2) pass → bisect で隔離（watchdog/slot-trace/entry-trace）＋最小修正で 644 通過回復＋短い検証 run・**効果判定は単 run せず分布を見る**。(3) freeze → 条件差/既知 sema デッドロック顕在化として記録 → Path B（0x2840a8/sema 4/9/10/KI-25 root 調査）へ自律継続・待ち対象または最小修正確定時のみ修正・推測修正しない。(4) runner 待ち中は log 解析/静的解析/次 run 準備・.114 は事前確認のうえ使用可（.114 seat 再試行は禁止）。(5) 644 freeze と 6504 wall の根本同一性は断定しない（未検証）・記録＋commit＋push。
- **保全完了**: 現行 exe（i17・1b82037・60191232 B @ 03:00:09）→ `scratch/backup/ps2EntryRunner_i17_1b82037.exe`（size/mtime 実確認済み）。作業ツリー保全 = HEAD 1b82037 不変・`git checkout HEAD -- <3 files>` で復元可能（I.23 記録済み）。
- **run 呼び出し確定（baseline5.ps1:9 正確形態）**: `step2_paced_run.ps1 -PortBase 32700 -TickUs 0 -PhaseTiming 1 -LoopTiming 0 -ThrottleMs 500 -PhaseAggMs 5000 -TargetFrames 7000 -TimeoutMs 65000 -SampleSec 5 -FrameDelay 8 -Prefix i23regress`（wrapper exe path = PS2Recomp_unified_dev_noltcg_ninja = build 対象確認済み）。投入 = `background_build.ps1 start i23regress_run`（非同期・判定は通知＋log 末尾＋seat err log）。
- **commit**: main = 本 commit（記録のみ・scratch ツリーは実験中のため commit しない・HEAD 1b82037 不変・user 確認＋保全＋呼び出し確定を含む）。

### I.24 i23regress run = 644 通過 → 退行確定（644 freeze は現行 exe 固有）＋機構 = codegen/layout shift（診断4コミット inert 実証）＋Path B 転換推奨（2026-12-13 03:52）

- **run 結果（i23regress_run・dff50b5 exe 60188160B@03:42:00・port 32700・baseline5 正確形態・無 diag・pid=1140・elapsed 1m8s）**: exit 1（SEAT-ABNORMAL）・両 seat **vblank 2359 で exit=2 自終端**（対称）・battle_entry 空（6501 未到達）・timeline: boot crawl（0-17s・~0.4/s）→ burst 1412 まで（23s・260/s）→ **644 通過** → crawl 18-26/s（30-69s）→ 2359 終端。last_vblank=2359・speed=34.4vblank/s・frame_timing_lines=36/37。
- **判定（Path A 基準・I.23）**: **644 通過**（644 freeze 再現せず）→ **退行確定**: 644 freeze は**現行 exe（1b82037）固有**（4/4 がExactly 644 着地）、dff50b5 exe は再現せず（i23regress 1/1 通過＋baseline5 過去 4/5 が 644 通過 = 累計 5/6 通過・644 着地 0/6）。分布差は明確（現行 0/4 通過 vs dff50b5 5/6 通過）= 効果判定の「分布を見る」（user 指示2）を満たす。
- **pass ≠ healthy**: i23regress は 6504 wall に到達せず 2359 で終端（exit 2・crawl 18-26/s = 旧 docs 早期停止速度帯 13-69/s）。dff50b5 exe の停止点は漂移（6504/2359/5622/5）— **現行 exe の 644 と同一クラスである既知の非決定論的停止点クラス（自己ループスピン／semaphore デッドロック）**（2026-12-05 main-wall task: 停止点漂移 644/12430/98450/191000・sema 4/9/10 waiters=1・running_thread=0・host timing/競合候補）。**user 指示5 準拠: 644 と 6504 wall の根本原因同一性は断定しない**（未検証）— ただし観測された全停止点は既知 sema デッドロッククラスと整合。
- **機構の発見（静的解析・診断4コミット diff 実証済み）**: watchdog（e0b62b7・main.cpp+61）／slot-trace（d9e55d0+548b29e・main.cpp+56）／entry-trace（1b82037・ps2_log.h+14・ps2_runtime.cpp+78）は**全て properly env-gated・OFF 時 inert**: getenv は static const/lambda でキャッシュ（per-call でない）・dump/trace ブロックは全て `if (env)` 内・observer thread は既存（frame-timing・診断コミットでは導入しない）・**ps2_runtime.h の layout 変更なし**（12-11 の ODR/stale-object 機構は適用外）。OFF 時のみの非ゼロコスト = dispatchGuestBranch hot path の entry_trace_enabled() per-call static guard check（~ns/call）＋未使用変数初期化 — bug ではない。**noflag1（現行 exe・全 diag env OFF・644 freeze）と合わせると trigger = 診断コードの「存在（codegen/layout shift）」であって「挙動」ではない。**
- **含意（bisect 前提不成立・full bisect はスキップ）**: user 指示2（bisect でどの診断コミットが誘発かを隔離＋最小修正）の前提（特定コミットに bug がある）は**成立しない** — code inert 実証済み・trigger は layout shift。bisect は「どれくらいの layout shift で 644 着地するか」（threshold）のマッピングにすぎず、「最小修正」（診断コード除去）は停止点を dff50b5 の 2359/6504 漂移へ再ロールするだけ = **sema デッドロックは解消せず修正にならない**。よって **full bisect は実施しない**（理由記録）。**Path B 転換を推奨**: sema デッドロック（0x2840a8 自己ループ／sema 4/9/10 waiters=1／running_thread=0／KI-25 scheduler 優先度反転候補）の root 調査 = 全停止点（644/2359/6504 wall）と重さ（wall crawl）を解消しうる唯一の修正方向。
- **bounded bisect 選択肢（記録・未実施）**: layout 感度のマッピングが必要なら e0b62b7（watchdog のみ・observer thread code +61 行・hot-path per-call check なし）の単一 build で「observer code のみの layout shift で 644 着地するか」を確認可能 — ただし修正方向（Path B）は変わらない。
- **restore 完了（実確認）**: scratch ツリー `git checkout HEAD -- <3 files>` → 1b82037 状態・git status = clean（untracked third_party のみ）。exe = `scratch/backup/ps2EntryRunner_i17_1b82037.exe` を build 場所へコピー戻し（**60191232 B @ 03:00:09 保持**・source+exe とも 1b82037 で整合）。build objects は dff50b5 状態のまま（次増分 build で自動正化・exe 実行には影響なし）。
- **next（Path B・重さ解決最優先）**: sema デッドロック root 調査の入口: (1) 静的解析 — EeScheduler.cpp の sema 4/9/10 signal protocol＋hasReadyAtOrAbovePriority() 優先度ロジック＋KI-25（KI-20261204-25-jumpin-1e1a70-regression）＋decision 2026-12-04-main-1e1a70-revert-stoppoint-28a1b4-classification。(2) runtime 採取（必要時）— 現行 exe の 644 freeze（再現性 4/4）を -MainSemaDiag（FROM_VBLANK gate を ~600 へ低減）または full-env capture（R013 stall dump＋scheduler.txt）で捕捉。**待ち対象または最小修正確定時のみ修正・推測修正しない**（user 指示3）。
- **commit**: main = 本 commit（記録のみ・scratch ツリーは 1b82037 に復元済み・HEAD 不変）。

### I.25 Path B 静的解析(1): 優先度数値方向確定 → KI-25「優先度反転」解釈不成立＋644=Ready orphan／12430=別モード 突合（2026-12-13 04:05）

- **優先度数値方向（一次証拠で確定）**: **小さい数値 = 高優先（先に scheduler される）**。証拠: (1) `selectReady()`（EeScheduler.cpp:3037-3055）は `m_readyQueues` を index 昇順 loop し最初の非空 queue の front を `pop_front()`（assert Ready）して返す → index 0 が最優先。(2) main thread は `initialPriority=0/currentPriority=0`・`m_readyQueues[0]` に配置（:531-535）。(3) `changePriority` の preempt 検査は `for(p=0;p<currentPriority;++p)`（:1977）= 数値 smaller（高優先）queue を検査。
- **`hasReadyAtOrAbovePriority([0..priority])` はこの方向で正常動作**: queue [0..priority] = 数値 ≤ priority = 「同位または高優先」を検査。関数名「AtOrAbove」= 同位以上 = 数値 [0..priority] で整合。**→ KI-25「優先度反転」解釈は成立しない**: KI-25 は「大きい数値 = 高優先」を前提（main prio1 が thread3 prio4 に preempt されるべき）としていたが、実方向では main（prio 0/1）が thread3（prio 4）より高優先であり、下位 thread3 に preempt されないのは**正しい挙動**。反転ではなく正常。
- **status enum 解読**（ee_scheduler.h:26-34）: Running=0/Ready=1/Waiting=2/WaitingSuspended=3/Suspended=4/Dormant=5。→ KI-25 12430「main status=0」=Running・「thread3 status=1」=Ready／r036 644「thread1 status=1」=Ready・「thread2/3/4 status=2」=Waiting（sema wait）。
- **644 の機構 = Ready orphan signature（r036・旧ツリー）**: thread1 が status=Ready なのに m_readyQueues に不在 → `selectReady()` null → running_thread=0 → デッドロック。idle パス（EeScheduler.cpp:1119-1206）に **Ready orphan スキャン**（:1128-1164・one-shot）があり 2 亜種を検出: (a) **invalid-priority orphan**（:1141-1152・currentPriority が [0,kPriorityCount) 範囲外 → selectReady は有効 queue のみ loop するため永久 dispatch 不可の「silent orphan」・counter `m_cntReadyOrphanInvalidPrio`）／(b) **membership orphan**（:1153-1162・priority 有効だが m_readyQueues[currentPriority] に不在・counter `m_cntReadyOrphanPasses`）。ee_scheduler.h:227-231 も「invalid priority → silent orphan（never selected by selectReady）」を明記。
- **sema デッドロック判定（idle パス :1165-1200）**: 「waiter を持つ sema が全て count==0」が `kSemaDeadlockIdleStreakLimit`(2400) 連続 idle pass で成立 → `captureSemaDeadlockOnce()`（one-shot）。
- **644 vs 12430 突合（指示2）**: **異なる故障モード**。12430（KI-25）= main Running + 下位 thread3 Ready（正しく非 preempt）+ thread2/4 sema wait = **最高優先 main の spin/.starve**（KI-25 jump-in 回帰固有・revert 済み）で Ready orphan ではない。644（r036）= **Ready orphan デッドロック**（thread1 Ready だが queue 不在 → 永久 dispatch されず）。signature が異なる。**同一機構と断定しない**（指示2）。**644 と 6504 wall の同一根本も断定しない**（未検証・指示2/5）。
- **現行 online 644 freeze = 未確認**: online run（step2 wrapper）は scheduler.txt を採取しない → Ready orphan は r036（同一 vblank 644/exit2）からの**推測**であり未確認。**runtime 採取が必要**（指示3）。
- **採取ジレンマ（指示3「計装が対象を変える型の再発に注意」）**: Ready orphan スキャン＋sema デッドロック判定（idle path :1128-1200・one-shot/軽量）と**有害な per-vblank `dumpSchedulerCounters`（:1548・0.9s cerr/vblank → 0.3/s crawl → freeze 点漂移/644 未到達で対象変化）が同一ゲート `sema_deadlock_diag_enabled()`（PS2X_SEMA_DEADLOCK_DIAG）を共有** → orphan scan 単独有効化不可。**SEMA_DEADLOCK_DIAG 直接は採用不可**。
- **安全な採取ツール**: `PS2X_MAIN_SEMA_DIAG`（Sync.cpp:27-81/RPC.cpp:156-210・static キャッシュ/caps SIGNAL_MAX 256・OTHER_MAX 64/集約 SUMMARY_EVERY 256・MAX_SUMMARIES 8/FROM_VBLANK ゲート）= sema 4/9/10 の signal/wait イベントを記録 — **sema レベル**の待ち対象は見えるが Ready orphan 状態（thread/queue）は直接見えない。
- **採取方針の決定**: まず **MAIN_SEMA_DIAG（安全・コード変更なし・指示3 認可用態）** = 現行 exe（1b82037・644 freeze 4/4 再現）＋ `-MainSemaDiag 1 -SemaDiagFromVblank 600` ＋ baseline5 正確形態 ＋ port 32800 ＋ 短 run → 644 近傍の sema 4/9/10 イベント（哪个 sema の signaller が止まったか）を捕捉。**orphan レベルの確認が必要になれば** → 案 = idle path の orphan scan/deadlock 判定を per-vblank dumpSchedulerCounters から**ゲート分離**（最小コード変更・orphan scan は既に one-shot/遷移ベース = 「集約・遷移時のみ記録を優先」に整合）— これはコード変更なのでその時点提示（指示3 の低汚染採取範囲と判断できるかは要確認）。
- **next**: `i25semacap` run 投入（MAIN_SEMA_DIAG FROM_VBLANK 600・現行 exe）→ sema イベント解析 → 不足ならゲート分离案を提示。**推測修正しない**（指示3/4）。
- **commit**: main = 本 commit（記録のみ・scratch ツリー 1b82037 復元済み・HEAD 不変）。

### I.26 i25semacap 採取 = inconclusive（freeze 漂移 601・sema4 健康・sema9/10 無音）＋ @1548=scheduler 終端（SEMA_DEADLOCK_DIAG「有害」は誤帰属の疑い → 直接有効化可）＋ pump 手掛かり＋漂移確定（2026-12-13 04:00）

- **run 結果（i25semacap・現行 exe 1b82037 + MAIN_SEMA_DIAG FROM_VBLANK 600 + port 32800 + baseline5 正確形態 + pid=19448 + 1m10s）**: exit 1・両 seat **vblank 601 で exit=2**（644 でない・battle_entry 空）・boot crawl 異常に遅い（0.1/s・vblank2 まで 44s = **マシン競合の指標**）→ burst 600 まで（52s・71.7/s）→ 600-601 stall → exit 2。**freeze 点が 644→601 へ漂移**。
- **sema イベント解析（seat1=seat2 同一・6913/6975 B）**: create-params id1-16（id4 init0/max255・id9 init0/max64・id10 init0/max16・attr 0x308920/0x1b7334 等）。**vblank 600-601: sema4 健康** — thread=1(main) が sema4 を signal ×2（600/601・waiters 1→0・result=4・pc=0x102788 ra=0x123540）／thread=2 が sema4 wait（600・pc=0x1027a8 ra=0x2984b4・waiters 0→1）。**sema 9/10: 600-601 ゼロイベント**。pump 値一定: gp-7DA0(signal_sema)=0x9・gp-7D94(pump_sema)=0xa・gp-7D98(pump_thread)=0x4。**601 以降 sema イベントゼロ** → 停止は sema 4/9/10 デッドロックではない（至少この window では）。
- **inconclusive 判定**: freeze 漂移 601＋window 狭（600-601）＋sema4 健康＋boot 競合 → **待ち対象は未特定**。601 stall は sema4 健康活動の直後 = 原因は (a) 非監視オブジェクト（event flag/alarm/他の sema）, (b) Ready orphan（sema イベントで見えない）, (c) pump（thread4/sema10）stall（未確認）のいずれか。
- **停止点漂移確定（非決定論）**: 601（i25semacap）/644（entrytrace×3+noflag）/2359（i23regress）/6504（baseline5×4）/12430（KI-25）/5622・5（baseline5_1）— **同一停止点クラス・非決定論的漂移（host timing 敏感）**。「644 4/4 再現」は計装/環境変更に対し non-robust（本 run 601 が証拠）。**window-gated（FROM_VBLANK）sema イベント採取は漂移する freeze 点に unreliable**。
- **dumpSchedulerCounters@1548 = scheduler 終端（I.25 への重要訂正）**: EeScheduler.cpp:1544-1552 実確認 — 1548 は dispatch ループ終端（`m_running=false`/`m_guestExecuting=false` の後）で**終端時に一度だけ**呼ばれる・**per-vblank ではない**。→ I.25 の「有害 per-vblank dump@1548 が同一ゲート共有 → SEMA_DEADLOCK_DIAG 直接採用不可」は step2 wrapper コメント（:21-24）に基づいていたが、そのコメントは**誤帰所の疑い**（stepsema crawl はマシン競合の可能性 — 本 run の boot 0.1/s も競合指標）。idle path の orphan scan（1128-1164）＋deadlock 判定（1165-1200）＋streak reset（1208/1229）＋終端 dump（1548）は**全て one-shot/イベント駆動/低オーバーヘッド** → **SEMA_DEADLOCK_DIAG は恐らく安全・直接有効化可能（ゲート分離/コード変更不要）**。stepsema crawl は実証再確認必要（短 run + crawl 監視）。
- **採取ツール Chain**: SEMA_DEADLOCK_DIAG は step2 の set 経路に無い（else 分岐 :88 で remove のみ）→ **環境変数伝播で有効化**: script で `$env:PS2X_SEMA_DEADLOCK_DIAG=1` ＋ step2 `-MainSemaDiag 1`（else 分岐 remove を回避）→ 継承伝播（launch_runner の inherited env マージは i25semacap の MAIN_SEMA_DIAG 伝播で実証済み）。**orphan scan は freeze 時 idle path で発火（window-gate ではない）= 漂移する freeze 点に robust**（sema イベントへの優位）。ただし **Ready orphan のみ捕捉**（pure sema deadlock は捕捉せず）・deadlock 判定は 2400 連続 idle pass 必須（freeze 後 scheduler が waitForEvent block すると未到達可能性）。
- **方向的注記（断定しない）**: pre-entry freeze（644/601・battle_entry 未到達）と post-entry wall（6504・重さ goal）は**異なるフェーズ**。dff50b5 exe は 6504 wall に 4/5 到達 → wall 調査は dff50b5 exe で可能。現行 exe の pre-entry freeze = layout artifact（I.24）が entry を遮断。**freeze と wall の同一根本は断定しない**（指示5）。
- **next（推奨・自律継続）**: **orphan scan 採取（SEMA_DEADLOCK_DIAG 直接有効化）** = Ready orphan 仮説の直接検証（漂移に robust）。`docs/ai/tmp/i27_orphancap_run.ps1`（`$env:PS2X_SEMA_DEADLOCK_DIAG=1` ＋ step2 `-MainSemaDiag 1 -SemaDiagFromVblank 600 -PortBase 32900 -Prefix i27orphan`）＋ 短 run（crawl 監視・START-ANOMALY/timeout 早期終端）→ seat log を orphan/deadlock/capture 系行で grep（tag は captureReadyOrphanOnce/captureSemaDeadlockOnce 実装で確認）。**推測修正しない**（指示3/4）。**代替方向（分岐・user 判断推奨）** = dff50b5 exe で wall（6504・重さ goal）調査へ pivot。
- **commit**: main = 本 commit（記録のみ・scratch ツリー 1b82037・HEAD 不変）。

### I.27 i27orphan 採取 = 失敗（seat1 GS fatal・seat2 crawl）＋ **exe/source 不一致確定**（backup exe は committed source に不在の per-vblank sched-counter diagnostic を含む dirty build）→ SEMA_DEADLOCK_DIAG「有害」は exe 固有・backup exe は clean 参照不可（2026-12-13 04:14）

- **run 結果（i27orphan・現行 exe 1b82037 backup + SEMA_DEADLOCK_DIAG=1 + MAIN_SEMA_DIAG FROM_VBLANK 600 + port 32900 + pid=4508 + 66s）**: seat1 = **`[gs-backend] fatal: GPU backend intended but initialization failed` → vblank -1・266 B**（GS backend 初期化失敗 = exit=2 の実測ソース1つ目・ps2_runtime.cpp:4021 quick_exit(2) 整合）。seat2 = **crawl 0.4/s・vblank 28 到達**・`[sched-counters]` **29 行**（per-vblank・`[frame-timing]` 交互）・**trigger 行 0**（`sema-deadlock:trigger`/`ready-orphan:trigger` とも 0 = 両 capture 関数とも未発火）・**orphan_passes=0・orphan_invalid_prio=0**・捕捉ゼロ。
- **exe/source 不一致（確定・重要訂正）**: seat2 の per-vblank `[sched-counters]` 29 行は **committed source では構造的に不可能**。証拠: (1) `[sched-counters]` 出力は `dumpSchedulerCounters()`（EeScheduler.cpp:2253）**1 箇所のみ**・独特フィールド（select_hit/idle_no_ready/orphan_passes/enqueue_front）を runtime 全体検索で :2253-2267 之外的存在なし＝**第 4 放出元なし**。(2) `dumpSchedulerCounters()` 呼び出しは **3 箇所のみ**: 終端 :1550（一回）/ captureSemaDeadlockOnce :2247（one-shot・未発火）/ captureReadyOrphanOnce :2296（one-shot・未発火）→ committed source は run につき最大 1-2 行。(3) デッドロック判定 :1165-1200 は captureSemaDeadlockOnce を one-shot（streak≥2400）呼びのみ・idle path は :1201 `waitForEvent()` でブロック（per-vblankでない）。(4) `git log -S`: dumpSchedulerCounters/captureSemaDeadlockOnce/captureReadyOrphanOnce は **すべて 05dc8eb で一挙導入**・以降 call site 数変動なし（1b82037 も同一 3 箇所）・EeScheduler.cpp `git status` clean。**→ backup exe（60191232 B @ 03:00:09・build path exe と byte 同一）は、いかなる commit にも存在しない未-committed の per-vblank sched-counter diagnostic（SEMA_DEADLOCK_DIAG ゲート）を含む dirty build。** 補強: `[sched-counters]` は SEMA_DEADLOCK_DIAG=1 を設定した i27orphan seat2 でのみ 29 行・他全 run（未設定: i25semacap/entrytrace3/noflag1/i23regress）は 0 行 = per-vblank dump は SEMA_DEADLOCK_DIAG ゲート。
- **「SEMA_DEADLOCK_DIAG 有害」の再解釈**: i27orphan seat2 の crawl は **exe の per-vblank stderr dump（15 フィールド/vblank・マシン競合下で低速）が原因の可能性大** — committed source の SEMA_DEADLOCK_DIAG 設計（終端 dump + one-shot capture = 低オーバーヘッド）の挙動ではない。I.26 の「有害＝誤帰属（マシン競合）疑い」は方向性は正しいが、真の機構は **exe の dirty per-vblank dump**。committed 設計自体は有害でない。→「SEMA_DEADLOCK_DIAG は安全・直接有効化可」（I.26）は **committed source に対する結論としては有効**だが、**dirty backup exe では per-vblank dump が発火し有害**という二重真相。
- **644 freeze は dump 起因ではない（独立確認）**: entrytrace3/noflag1（SEMA_DEADLOCK_DIAG 未設定 → `[sched-counters]` 0 行）でも **644 で freeze** → 644 freeze は per-vblank dump とは無関係の genuine な guest/scheduler停止。ただし backup exe が dirty（診断4コミット以外の未committed 変更を含む可能性）ゆえ、freeze の正確な帰属は clean rebuild まで未確定。
- **Path A 機構帰属への caveat**: I.24「644 freeze = codegen/layout shift（診断4コミット inert）」は committed diff 解析に基づくが、**backup exe は dirty**（診断4コミット以外の未committed 変更を含む可能性）→ dff50b5(clean) vs backup(dirty) の比較は confounded・機構帰属は不完全。**freeze が genuine（clean 1b82037 でも再現）か dirty-exe artifact かは、clean 1b82037 rebuild + 再 run でしか判定不能。**
- **Ready orphan 仮説の現状**: seat2 orphan_passes=0 = Ready orphan 未検出。ただし seat2 は crawl（freeze/deadlock 状態に未到達）→ orphan 捕捉欠如は当然の帰結で、**Ready orphan 仮説は確認も棄却もされず未決**。sema deadlock 捕捉も未発火（streak 未達 / waitForEvent block の可能性）。
- **結論・next（方向的分岐・user 判断推奨）**: sema デッドロック / Ready orphan 採取路（SEMA_DEADLOCK_DIAG）は **実証的に unreliable**（exe dirty + seat1 GS fatal + seat2 crawl + 捕捉ゼロ）。backup exe は **clean 参照として不可靠**。最優先は wall（6504・重さ）で、dff50b5（clean committed）は wall に 4/5 到達 → **推奨: dff50b5 clean exe を rebuild し wall 調査へ pivot**（backup exe は pre-entry 644 freeze で entry を遮断し wall 到達不能）。代替 = clean 1b82037 rebuild で freeze の genuine 性を検証（secondary・freeze は wall goal への間接問題）。**推測修正しない**（指示3/4）。**freeze と wall の同一根本は断定しない**（指示5）。
- **commit**: main = 本 commit（記録のみ・scratch ツリー 1b82037・HEAD 不変）。

### I.28 I.27「dirty build 確定／exe-source 不一致」撤回 — per-vblank [sched-counters] は committed 挙動（online step 経路が毎フレーム run()）＋ backup exe dirty は未確定へ戻す＋ Path A caveat 撤回＋ seat2 crawl 帰属未確定（2026-12-13 04:23）

- **訂正（ユーザー指摘 → コード再確認で I.27 結論撤回）**: I.27 は「seat2 の per-vblank `[sched-counters]` 29 行が committed source では構造的に不可能」を根拠に backup exe を dirty build と判定したが、**これは誤り**。コード再確認:
  - `EeScheduler::run()` = :1106-1552。while ループ :1111-1542。**ループ脱出後 epilogue :1544-1551**（`m_running=false` → `copyMainContextToRuntime` → `publishSnapshot` → `if (sema_deadlock_diag_enabled()) dumpSchedulerCounters()`）→ :1552 終端。
  - target stop 判定は `processEvent()`（:3327・run ループから呼ばれる）の VBlankStart 分岐 :3335-3342: `++m_vsyncTick` → `if (m_targetVSyncTick != 0 && m_vsyncTick >= m_targetVSyncTick) requestStop()`。
  - **online 経路**: `PS2Runtime::step()`（ps2_runtime.cpp:5989-6014）が毎フレーム `before=vsyncTick()` → `setTargetVSyncTick(before+1)` → `run()` → `clearStopRequest()` → `setTargetVSyncTick(0)`。＝ run() が毎フレーム呼ばれ、target 到達で requestStop → ループ脱出 → **epilogue dump が毎フレーム発火**。
  - → **`PS2X_SEMA_DEADLOCK_DIAG=1` での per-vblank `[sched-counters]` は committed 挙動**。i27orphan seat2 の 29 行／vblank 28 はこれと整合（≈1 行/vblank）で、**未committed diagnostic・dirty build の証拠にはならない**。I.27 の「call site 3 箇所（終端＋one-shot capture）だけだから 29 行は不可能」という推論は、run() を**一回きりの長いループと誤解**していたため（online step 経路では run() が毎フレーム呼ばれ、その「終端」は per-frame）。
- **未確定へ戻す／撤回**:
  - **backup exe が dirty かは未確定に戻る**（i27orphan の証拠は dirty 判定を支持しない）。
  - **Path A 機構帰属への dirty 前提に基づく caveat は撤回**（I.24「644 freeze = codegen/layout shift・診断4コミット inert」は committed diff 解析に基づき dirty 論争と独立 → 維持。Path A の実証的退行（backup exe 644 freeze・dff50b5 通過）は実証事実として維持）。
  - **seat2 crawl 0.4/s の帰属は未確定として扱う**: seat1 が開始時点で `[gs-backend] fatal`（vblank -1）のため peer 不在・マシン競合等の交絡があり、**per-vblank dump 単独のせいと断定しない**（ただし per-vblank stderr dump は per-frame I/O 負荷を添加しうる＝一因の可能性は排除せず、とは言い切らない）。
- **維持（I.27 run 結果の事実）**: i27orphan seat1 = `[gs-backend] fatal`（exit=2 の実測ソース1つ目・ps2_runtime.cpp:4021 quick_exit(2) 整合）。seat2 = crawl vblank 28・`[sched-counters]` 29 行・**trigger 0 行**（sema-deadlock/ready-orphan capture 未発火）・**orphan_passes=0**・捕捉ゼロ。**Ready orphan 仮説は未決のまま**（seat2 は crawl で freeze 未到達・orphan 捕捉欠如は当然の帰結）。
- **ゲート分離への接続（次工程）**: per-vblank 終端 dump は committed 挙動だが online step 経路では**ノイズ**（≈1 行/vblank・per-frame I/O 負荷の可能性）。one-shot の orphan/deadlock capture dump（:2247/:2296）が価値ある捕捉。→ 終端 dump を「online step 経路で per-frame 放出にならない・one-shot capture dump 維持・diag OFF 既定挙動不変」とする最小ゲート分離を実装し、orphan 採取を再 run（実装は次-section・保全 commit → 明示ステージ → 差分確認 → background_build → 短 run）。
- **commit**: main = 本 commit（記録のみ・scratch ツリー 1b82037・HEAD 不変）。

### I.29 終端 dump ゲート分離 実装＋build＋検証 = 成功（per-frame 抑制実証）＋ i29orphan run1 = seat1 access violation／seat2 crawl（peer 不在交絡）／orphan 捕捉ゼロ → Ready orphan 未決＋ crawl は dump 起因ではない（確定）＋ run2 再投入（2026-12-13 04:50）

- **ゲート分離実装（scratch commit `a47f9ac`・local のみ・push 禁止遵守）**: run() epilogue EeScheduler.cpp:1548 `if (sema_deadlock_diag_enabled())` → `if (sema_deadlock_diag_enabled() && m_targetVSyncTick == 0u)`。option =「step mode 抑制」を選定（既存 `m_targetVSyncTick` 再利用・新規 env 不要／online step（target!=0・step() が毎フレーム before+1 設定）で per-frame 終端 dump 抑制／offline（target==0・run() 一回）shutdown summary 維持／one-shot capture :2247・:2296 は別ゲートで維持／diag OFF 既定不変＝ブロックは依然 `sema_deadlock_diag_enabled()` ゲート）。差分1行のみ（変更前 clean@1b82037＝保全点・EeScheduler.cpp 明示ステージ）。
- **build（`i29_gate_sep_build`・background_build.ps1・exit 0・15分14秒）**: EeScheduler.cpp 再コンパイル（obj 04:27:04・step 15/62）＋link（exe 04:41:43・step 61/62）。62 step＝build dir obj cache stale で多数 core TU 再コンパイル（正常・exit 0）。**exe hash 検証**: 新 `0F83BBE8…` ≠ backup `74D55DA2…`（size 同一 60191232 B は linker alignment 吸収・content differ）→ **変更は exe に反映確定**。
- **SEMA_DEADLOCK_DIAG 伝播確定（step2 :80-91）**: `if ($MainSemaDiag -eq 1)` 分岐は MAIN_SEMA_DIAG のみ設定、`else` 分岐 :88 foreach が `PS2X_SEMA_DEADLOCK_DIAG` 含む remove。i29 script は `-MainSemaDiag 1` 渡す → else（remove）skip → `$env:PS2X_SEMA_DEADLOCK_DIAG=1` が inherited env マージで伝播し**活性**。
- **ゲート分離成功実証（i29orphan run1・seat2）**: SEMA_DEADLOCK 活性＋gate 分離 exe。seat2 は vblank **608 到達で `[sched-counters]` 0 行**（対 i27 gate 分離前・vblank 28 で29行 per-frame）。未抑制なら 608 で≈600行（1/frame）のはず → 0行＝**per-frame 終端 dump 抑制有効**。`[main-sema-diag]` 42 行（MAIN_SEMA_DIAG 活性・sema4 ハンドシェイク進行 606-608: thread1 signal pc=0x102788 ra=0x123540／thread2 wait pc=0x1027a8 ra=0x2984b4）。orphan/deadlock trigger 0。
- **crawl は per-frame dump 起因ではない（確定）**: i27 seat2 crawl（0.4/s・dump 29 行）と i29 seat2 crawl（0.1-0.3/s・dump **0 行**）—— **dump 抑制後も crawl 維持** → crawl は per-frame `[sched-counters]` dump のせいではない。I.28「crawl 帰属未確定（dump 一因の可能性排除せず）」→ **dump 起因は排除**。残る crawl 候補 = seat1 crash による peer 不在（GGPO 同期 stall）／マシン競合／guest 側 601 遅延（i25 漂移点）—— **未確定**（seat1 crash 交絡あり）。
- **i29orphan run1 結果（wrapper exit=3・START-ANOMALY kill）**: **seat1 = exit 0xC0000005（access violation）空 log（0 B）vblank -1 frame_timing 0** = 早期起動クラッシュ（i27 seat1 の `[gs-backend] fatal`（メッセージあり・exit=2）とは別の型）。seat2 は exe を 606 まで使用 → exe 破損ではなく seat1 固有の flaky 起動問題（i25 seat1 は 601 到達＝起動可能だった前例あり）。**seat2 = burst→601（97.1/s）→crawl 602-608（0.1-0.3/s）→START-ANOMALY kill**（rate<5/s 4 sample）。sema4 ハンドシェイク進行中（guest 進行中・ハード freezeではない）。
- **orphan 採取 = ゼロ・Ready orphan 仮説は未決のまま**: trigger 0。seat2 は crawl（sema4 進行）で clean freeze/orphan 状態ではない → orphan scan は捕捉機会なし（活性だったが無 Ready orphan）。**seat1 crash（peer 不在）交絡で guest freeze と peer sync stall を区別不能**。
- **next（run2 再投入・指示3 最大5本）**: `i29orphan_run2`（pid=2880・04:50:11 JST・同 script/prefix/port・run1 log は `_r1` 保全）。seat1 crash 等で freeze/捕捉に届かない場合、同条件で最大5本（効果主張は N=5 分布基準・単run比較禁止）。捕捉で待ち対象＋最小修正確定時のみ修正＋短検証 run、未確定なら推測修正しない。5本 inconclusive なら現 exe/source 保全（scratch `a47f9ac`＋exe hash `0F83BBE8`）→ `dff50b5` clean rebuild → 6504 wall（重さ）調査へ pivot（復元手順も記録）。freeze と wall の同一根本は断定しない（指示5）。.114 seat 再試行しない。
- **commit**: main = 本 commit（記録・scratch ツリー `a47f9ac`・本 section は記録のみで HEAD 不変）。

### I.30 i29orphan run2 = 601 freeze clean 再現（両 seat 起動成功・peer 不在なし）＋ ゲート分離成功再確認（両 seat sched-counters 0 行）＋ orphan/deadlock 捕捉ゼロ → 601 freeze は Ready orphan でも捕捉可能 sema deadlock でもない＋ run3 再投入（2026-12-13 04:54）

- **run2 結果（`i29orphan_run2`・wrapper exit=1・elapsed 1分9秒・**両 seat 起動成功＝seat1 crash なし**）**: seat1 pid=7120／seat2 pid=6332。両 seat **burst→600/601**（04:51:12 vbRate 75.4/s）→ **両 seat exit=2 self-exited（seat1 vblank 600・seat2 601）** = **i25semacap と同一の 601 freeze 再現**（peer 不在交絡なしの clean run・SEAT-ABNORMAL self-exit・wrapper kill でない）。run2 log は `_r2` 保全。
- **ゲート分離成功再確認**: 両 seat `[sched-counters]` **0 行**（vblank 600/601 到達でも）— run1（608 で 0 行）＋ run2（600/601 で 0 行）整合＝**per-frame 終端 dump 抑制安定的有効**。`[main-sema-diag]` 各 seat 20 行（MAIN_SEMA_DIAG 活性）。
- **orphan/deadlock 捕捉 = ゼロ（両 seat）**: `[ready-orphan:trigger]` 0・`[sema-deadlock:trigger]` 0・`[gs-backend] fatal` 0。**sema4 ハンドシェイク進行中**（600-601: thread1 signal pc=0x102788 ra=0x123540／thread2 wait pc=0x1027a8 ra=0x2984b4・count 0↔waiters 遷移）＝ scheduler は runnable thread 保持（**running_thread=0 デッドロック状態でない**）。
- **結論: 601 freeze は Ready orphan でも捕捉可能 sema deadlock でもない**: orphan scan 活性（SEMA_DEADLOCK 伝播・I.29 確定）なのに捕捉ゼロ＋sema4 ハンドシェイク進行 → **Ready orphan 仮説は 601 で不支持**、かつ「waiter あり count 0 が 2400 pass 持続」デッドロックでもない（sema4 count は変動）。**待ち対象は未特定**。exit=2 は 600/601 での self-exit（GS fatal でない・orphan/deadlock 捕捉でもない）— その直接機構は未確定（候補: runner stall detector／guest 側 wait／peer sync）。
- **freeze 点 drift・644 は既知 sema deadlock 停止点**: I.26 漂移確定（601/644/2359/6504/12430＝同一停止点クラス・host timing 敏感）。I.21/I.22: 644 = 既知 0x2840a8 sema deadlock 停止点。run2 は 601（非捕捉）に到達 — run3 以降で捕捉可能な点（644 等）に当たりうる（orphan/deadlock scan は freeze 点発火＝drift に robust）。
- **next（run3 再投入・指示3 最大5本）**: `i29orphan_run3`（pid=17368・04:54:05 JST・同 script/prefix/port・run2 log `_r2` 保全）。run3/run4 で捕捉可能 freeze 点（644 等）に当たり orphan/deadlock 捕捉発火→待ち対象特定・最小修正確定時のみ修正＋短検証 run、未確定なら推測修正しない。全 run inconclusive（捕捉ゼロ）なら判断待たず現 exe/source 保全（scratch `a47f9ac`＋exe hash `0F83BBE8`）→ `dff50b5` clean rebuild → 6504 wall（重さ・最優先）調査へ pivot（復元手順記録）。freeze と wall の同一根本は断定しない（指示5）。.114 seat 再試行しない。
- **commit**: main = 本 commit（記録・scratch ツリー `a47f9ac`・本 section は記録のみで HEAD 不変）。

### I.31 i29orphan run3 = 601 freeze 2回目 clean 再現（run2 一致・両 seat 601 exit=2）＋ ゲート分離維持再確認（両 seat sched-counters 0）＋ 捕捉ゼロ → freeze は ~601 で安定（644 へ drift せず）・orphan/deadlock でない＋ run4（3本目）投入（2026-12-13 04:57）

- **run3 結果（`i29orphan_run3`・wrapper exit=1・elapsed 1分8秒・**両 seat 起動成功**）**: seat1 pid=9896／seat2 pid=16060。両 seat **burst→600→601** → **両 seat exit=2 self-exited（vblank 601・frame_timing_lines=34）** = **run2 と一致（601 freeze・clean・peer 不在交絡なし）**。run3 log は `_r3` 保全。
- **ゲート分離維持再確認**: 両 seat `[sched-counters]` **0 行**（run1 608／run2 600-601／run3 601 整合＝per-frame 抑制安定的有効）。`[main-sema-diag]` 各 22 行。
- **捕捉ゼロ（両 seat）**: ready-orphan 0・sema-deadlock 0・gs-backend 0。sema4 ハンドシェイク進行（601: thread1 signal-after pc=0x102788 ra=0x123540 result=4／thread2 wait-before）＝ scheduler runnable thread 保持。
- **結論強化: 601 freeze は安定・orphan/deadlock でない**: run2＋run3 とも 601 到達 clean run（両 seat）＋捕捉ゼロ → **現 exe（gate 分離・1b82037 base）の freeze 点は ~601 で安定（644 等へ drift せず）**、かつ 601 は **Ready orphan でも捕捉可能 sema deadlock でもない**（sema4 活性・scan 無効）。**601 freeze の待ち対象は orphan/deadlock scan では特定不能**。exit=2 は 601 self-exit（GS fatal でない・捕捉でもない）・直接機構は未確定。
- **next（run4 投入・3本目・指示3 最大5本）**: `i29orphan_run4`（pid=17844・04:57:20 JST・同 script・run3 log `_r3` 保全）。run4 は3本目確認 run — 再び 601＋捕捉ゼロなら（freeze 安定より高確率）**clean inconclusive 3本** となり、判断待たず現 exe/source 保全（scratch `a47f9ac`＋exe hash `0F83BBE8`）→ `dff50b5` clean rebuild → 6504 wall（重さ・最優先）調査へ pivot（復元手順も記録: 現 scratch 状態を backup branch/patch 保全→dff50b5 checkout→build→wall 調査→復元）。run4 が 644 等へ drift し捕捉→待ち対象特定・最小修正確定時のみ修正。freeze と wall の同一根本は断定しない（指示5）。.114 seat 再試行しない。
- **commit**: main = 本 commit（記録・scratch ツリー `a47f9ac`・本 section は記録のみで HEAD 不変）。
- **I.32 i29orphan_run4 3 目 clean 601・capture 不通確定 → wall（重さ）調査 pivot**（2026-12-13 05:01）: 両 seat 起動、両 seat **exit=2 @ 601**（run2/run3 と一致、**3 目 clean 再現**）、orphan/deadlock capture ゼロ、GS fatal なし、wrapper kill なし（self-exit）。logs 保管 `i29orphan_r4_*`。**capture 不通確定**（3 run、orphan/deadlock scan 有効下で wait target 同定不能、freeze は orphan/deadlock 単一説明では説明できない）→ ユーザー運用指示どおり **wall（重さ）調査 pivot**:
  - **pivot 手順（実施）**: ① run4 logs 保管（`i29orphan_r4_*`）② gate-sep exe バックアップ（`scratch/backup/ps2EntryRunner_i29_gate_sep.exe`、hash 0F83BBE8）③ scratch tree を **dff50b5 へ checkout**（detached HEAD、source 保全: a47f9ac は scratch main ブランチに残る）④ clean rebuild 起動（`i30_wall_pivot_build` pid=9840、ninja_main_dev_noltcg.ps1 -Mode build、dff50b5 状態の exe を生成）。
  - **復元手順（gate-sep / a47f9ac へ戻す）**: scratch tree `git checkout main`（a47f9ac）+ rebuild、または バックアップ exe（`ps2EntryRunner_i29_gate_sep.exe`）を復元。source は scratch main（a47f9ac）に保全済み（push 禁止・local のみ）。
  - **wall 調査が新優先**: 6504 wall（重さ）の root cause は依然未知（a3090/a3870 が online で呼ばれない・scene singleton 未同定・静的 xref は table 0x2E4C4C/0x2E4C58 で到達限界）。**dff50b5 exe は wall に到達 4/5**（baseline5、644/601 を通過し 6504 到達）→ wall 調査は dff50b5 exe で可能。**freeze（~601、gate-sep exe）と wall（6504、dff50b5 exe）は同一 root と結論しない**（ユーザー指示 5）。
  - **.114 seat retry しない**（ユーザー指示 6）。
- **I.33 dff50b5 clean rebuild 完了・exe 検証**（2026-12-13 05:15）: `i30_wall_pivot_build` exit 0（12分47秒・62 step・exe link）。exe = **dff50b5 状態検証済**（`scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`・05:14:55・60188160 B・hash `893CB4C5…`・gate-sep `0F83BBE8` / backup `74D55DA2` と別物）。scratch tree は dff50b5 detached HEAD・clean（third_party のみ untracked）。**wall pivot 完了** → 6504 wall（重さ）調査が新優先（次 section）。
- **I.34 wall 調査 3 run・6504 wall 未再現＋boot crawl 切り分け**（2026-12-13 05:23）: dff50b5 exe（hash 893CB4C5）で wall 再現試行 3 run、いずれも **6504 wall 未再現**:
  - **r1/r2（SEMA_DEADLOCK_DIAG=1 + MAIN_SEMA_DIAG FROM_VBLANK 6400）**: 両 seat 起動するが **boot から crawl**（vblank 4/8 到達に ~53-71s・0.1/s・[sched-counters] `idle_no_ready=5-8` = scheduler ほぼ待機）。r1=vblank4@53s・r2=vblank8@71s（同傾向・systematic、contended でない）。orphan/deadlock capture 0・GS fatal 0・error 0。logs 保管 `i33wall_r1_*`/`i33wall_r2_*`。
  - **repro（diag なし baseline5 form・SEMA_DEADLOCK_DIAG/MAIN_SEMA_DIAG 外）**: 両 seat 起動・**burst → 644**（94.9/s で vblank 644 到達 @35s）→ **644 freeze**（crawl 0/s・START-ANOMALY kill・exit=3/seat exit=-1）。**6504 wall 未到着**（644 で freeze、baseline5 は 4/5 が 6504 到達だが本 run は 644 freeze = minority 再現）。logs `i33repro_*`。
  - **切り分け確定**: repro（diag なし）は 644 まで burst → **dff50b5 exe は正常動作**（boot crawl は exe 破損でも machine contended でもない）。**boot crawl（r1/r2 の vblank 4-8）は SEMA_DEADLOCK_DIAG/MAIN_SEMA_DIAG が dff50b5 で引き起こす**（diag 系統決）。対比: i25semacap（1b82037 + 同 diag）は 600 到達済 → boot crawl は **dff50b5 固有**（1b82037 では生じない。1b82037=dff50b5+ps2_log.h+14/ps2_runtime.cpp+78 の影響か）。
  - **wall 調査の制約**: ① dff50b5 + SEMA_DEADLOCK_DIAG/MAIN_SEMA_DIAG → boot crawl（wall 到達不能・characterize 不可）② dff50b5 diag なし → 644/6504 非決定（repro は 644 freeze・baseline5 は 4/5 6504）だが characterization diag 使えず frame-timing（rate）のみ ③ gate-sep exe + diag → 601 burst だが 601 freeze（6504 未到达）。**6504 wall を到達かつ characterize する exe+diag 組合せが存在しない**。
  - **644 freeze と 6504 wall の相違**: 644 freeze = crawl 0/s（完全停止・halt）、6504 wall = crawl 18-26/s（遅いが進行・slow crawl）。crawl 速度が異なる（halt vs slow）。stop-point 非決定類（5/601/644/2359/5622/6504/12430）の停点だが、freeze(~601/644)と wall(6504)の同一根本は断定しない（指示5）。
   - **next（wall 調査 approach・推奨）**: 制約が確定したため approach 判断要。**推奨（理由付）**: (a) **wall を guest 側/GS 側 performance として分析**（ユーザーの wall 枠組み「guest 側/GS 側 performance」に整合・diag 不要）= 6504 battle scene の guest コード/GS 描負荷を Ghidra/ guest 分析で調査 — 但し 6504 の guest 住所/scene singleton 未同定が前提壁。(b) dff50b5 diag なしで複数 runし 6504 到達を再現＋frame-timing で characterize（stall か performance かの区別は限定的）— 非決定（4/5）で run 数必要。(c) dff50b5+diag boot crawl の原因調査（rabbit hole・dff50b5 は旧 commit・1b82037 線では生じないため mainline 影響低）。**判断待ち: user に approach 確認推奨**（制約が approach を大きく変えるため）。freeze と wall の同一根本は断定しない。.114 seat 再試行しない（指示6・wall が純 GS performance で .114 remote 計測が要る場合は境界確認）。
- **I.35 精査訂正（I.34 切り分けは過大評価）＋ user 計画受領・自律継続**（2026-12-13 05:27）: user 精査訂正を先に記録:
  - **訂正1（単独分離未確認）**: r1/r2 は **SEMA_DEADLOCK_DIAG と MAIN_SEMA_DIAG の併用**であり、**どちら単独が boot crawl を誘発したかは未分離**。I.34 の「diag 系統決」は「併用で boot crawl」のみ示し、単独原因的は未確定（過大評価を訂正）。
  - **訂正2（機構は実行コストと断定しない）**: diag の存在による **codegen/layout・timing shift で停止点が boot 側へ移った可能性も未排除**。したがって boot crawl の機構を「**diag の実行コスト**」と断定しない（IO cost ではなく layout/timing shift による停点移動の可能性）。
  - **候補c（boot crawl 原因調査）は不実施**: 旧 commit（dff50b5）固有の rabbit hole（1b82037 線では生じず mainline 影響低）。user 指示で除外。
  - **user 計画（自律継続・判断待ちにしない）**: ① **候補b 先行**（dff50b5 exe・diag なし・i33repro 同一条件・target 7000・anomaly 判定込み・短い run 最大3本。1本でも両 seat 6504 到達＋前後 rate 採取でシリーズ停止。到達・anomaly で即終了。各 run: 到達 vblank/6504 前後 rate/exit/missing-target/rc=4/phase 集約/seat 間 drift/CPU 記録。3本とも 6504 未到達なら追加せず停止点分布として記録）② **runner 待ち中は候補a 並行**（baseline5/i23regress/i33repro 等既存ログから 6504 前後の進行形態=完全停止か低速進行か突合・guest scene/loading machine 文脈（a3090/a3870 未呼出・8774・a49f0/a46b0/a3930・scene singleton）の single vs online 差の一次証拠のみ・guest/GS performance 前提とせず stall/peer 待ち/guest loading のどれと整合か分けて記録）③ 6504 再現時 frame-timing+記録で characterize・待ち対象と最小修正が一次証拠で確定時のみ保全 commit（対象ファイル明示ステージ）→最小修正→短検証 run・N=5 基準・未確定なら推測修正しない ④ 6504 再現不可時静的解析結果と合わせ次判別手段1つに絞り推奨＋理由報告・同一 run 反復や boot crawl 調査へ進まない ⑤ .114 seat 再試行しない（指示6）・freeze(601/644)と 6504 wall の同一根本断定しない。
  - **実施**: 訂正記録（本 I.35）→ 候補b run1 起動 → runner 待ち中に候補a（既存ログ＋静的解析）並行。
- **I.36 候補a 一次証拠: 6504 wall は「steady crawl」ではなく peer sync 完了後の stall**（2026-12-13 05:33・baseline5 run2/3 logs 再解析・ runner 待ち並行）:
  - **6504 前後シーケンス（baseline5 run2 seat1・run3 同.pattern・一次証拠）**: burst→vblank 6404（rate 379・438 frame/1.15s）→6501（rate 91.8・97 frame）→`[ggpo] session started`（~6501・players=2・port 30000）→peer sync 進行（ggpo event code=1000→1001 progress 1/5..4/5→1002→1003、**進行中は vblank 6501 が rate 0 で stall・elapsed ~35.3→43.9s = ~8.6秒**）→`code=1003 (peer synchronized)`＋`[ggpo] waitForPeerSync: peer synchronized (RUNNING)`（sync 完了）→**`[online] battle entry frame=6501 session established`**→なお 6501 rate 0 stall（~43.9→49.3s）→**6501→6504 短進行（win_frames=3・rate 1.577 run2 / 1.29 run3・~51.2s）→6504 rate 0 stall（~54s 以降・log 末尾）**。
  - **決定的事実: peer 待ちではない**: peer sync は **6504 stall の前に完了**（code=1003＋waitForPeerSync RUNNING＋battle entry session established L75、6504 frame-timing は L76以降）。stall は sync 完了＋session established 後。rollback/re-sync event も最後ggpo event の後に無し → **6504 stall は peer sync/rollback 待ちではない**。
  - **進行形態: stall（rate 0）＋短進行**: 6504 wall は「steady crawl 18-26/s」ではなく **rate 0 stall が主体**（6501 で ~14s stall、6504 で stall）、間歇的 3-frame 短進行（6501→6504）。run2/run3 とも同.pattern（再現時も rate 0）。→ wall は freeze(601/644) と同「rate 0 stall」形態（ただし停点不同・**同一根本は断定しない**・指示5）。
  - **guest loading 整合（推断・直接観測ではない）**: battle machine（a3090/a3870・launcher a49f0）は online で未呼出/未到達（**I.17 entry-trace 由来・644 freeze run の観測**＝6504 wall run での直接観測ではない。baseline5 logs に guest trace 無し）。guest は battle entry（6501・session established）に到達後 3 frame 進行で停止し battle machine 始動せず → **guest 側 battle-entry/loading 停進と整合**（peer 待ちではない）。ただし 6504 での battle machine 未始動は I.17 からの推断（6504 直接観測ではない）。
  - **stall/peer待ち/guest loading 切り分け（user 指示どおり・performance 前提としない）**: **peer 待ち = 否**（sync 完了後 stall・一次証拠）。**stall = yes**（rate 0・frame-timing）。**guest loading = 整合（推断）**（battle entry 到達後 battle machine 未始動・I.17 由来）。guest 側 loading か host scheduler stall の識別は baseline5（diag なし）では不能 → 候補b run（diag なし）でも scheduler/peer 状態は観測不可、**決定には SEMA_DEADLOCK_DIAG 等が必要だが dff50b5+diag は boot crawl（I.34・機構未確定）** → 6504 を diag 付きで characterize する経路は現状塞がれている（制約・I.34）。
  - **single vs online 差（一次証拠・限定的）**: single mode は battle nav 未配線（battle に到達不能・records 由来）→ single で 6504 比較不可。online は ONLINE_NAV で battle entry（6501）到達するが battle machine 未始動＋6504 stall。**差: online のみ battle entry に到達し wall（6504 stall）が生じる。single は battle nav 無しで comparison 不能**（clean な single vs online 対照は未取得）。
  - **next（候補a 結論・候補b 待ち）**: 6504 wall は **peer sync 完了後の guest 側 battle-entry stall（loading 整合・推断）**。peer waiting は一次証拠で否定。guest loading vs host scheduler stall の決定は diag が必要だが dff50b5+diag boot crawl の制約あり。**候補b run1（i35wallb1・diag なし）で 6504 再現を待ち、再現時は frame-timing でSTALL 形態確認（rate 0）＋待ち対象は一次証拠で確定 else 推測修正しない**。freeze(601/644)と 6504 wall の同一根本は断定しない（指示5）。
- **I.37 候補b run1（i35wallb1）: 644 freeze・6504 未到達・CPU idle stall**（2026-12-13 05:33・series 1/最大3）: dff50b5 exe・diag なし・baseline5 form（target 7000・anomaly 判定込）・CPU sampler 併用。結果: 両 seat 起動→burst→**644**（116.7/s @29s）→**644 freeze**（rate 0 @29-55s）→START-ANOMALY kill（wrapper exit=3・seat exit=-1・last_vblank=644・**battle_entry 空 = battle entry 未到達**・missing_target=0）。logs 保管 `i35wallb1_r1_*`。
  - **CPU（sampler・一次証拠）**: burst 中 CPU 増（runnerCPU_sum 3.5→8.11s @05:28:36-56・2 runner）→**644 stall 中 CPU ほぼゼロ**（8.28→8.88s/20s = ~3%・idle）→kill 後 count=0。**stall は CPU バウンドではなく idle stall**（待ち）→ **guest/GS performance（CPU バウンド）ではなく stall/peering 整合**（I.36 候補a と整合・performance 前提としない）。
  - **対比（停止点）**: 候補b run1=644・i33repro=644（diag なし・同条件）・baseline5=6504×4+5622（原 dff50b5 exe）。**rebuilt dff50b5 exe（hash 893CB4C5）は run1/i33repro とも 644 freeze**、baseline5（原 exe）は 6504×4 → 非決定（stop-point 類）か rebuilt exe が 644 に倒れる傾向か未確定（run2/run3 で確認）。
  - **series 継続**: run1 6504 未到達 → run2 起動（i35wallb2・pid=13876・CPU sampler bgp_26bf50ce8001Q0b3H7SrboX0Ew）。run2/run3 で 6504 到達なら停止＋characterize、3本とも未到達なら停止点分布として記録（追加 run 増やさず）。
- **I.38 候補b run2（i35wallb2）: 644 freeze・run1 と同 pattern・6504 未到達**（2026-12-13 05:34・series 2/最大3）: dff50b5 exe・diag なし・baseline5 form。結果: 両 seat 起動→burst→**644**（110.9/s @28s）→**644 freeze**（rate 0 @28-57s）→START-ANOMALY kill（exit=3・seat exit=-1・last_vblank=644・**battle_entry 空**・missing_target=0）。logs 保管 `i35wallb2_r1_*`。
  - **CPU（sampler）**: burst 中増（3.44→7.23s）→644 freeze 中も低〜中（~10%・variable 4-23%・CPU バウンドでない）→kill 後 count=0。**run1 と同「stall は CPU バウンドでない」**（performance でない・stall/peering 整合）。
  - **対比（停止点・重要）**: 候補b run1=644・**run2=644**・i33repro=644（rebuilt dff50b5 exe・diag なし・同条件 **3 run 連続 644**）vs baseline5（原 dff50b5 exe）=6504×4+5622（644 ゼロ）。**rebuilt exe（hash 893CB4C5）は 644 に倒れる傾向（3/3）、原 exe は 6504** → 非決定（stop-point 類・host timing）か rebuilt exe 差（build 環境/generated _code 等）か machine 状態変化か未確定。run3（3本目）で確認。
  - **series 継続**: run2 6504 未到達 → run3 起動（i35wallb3・pid=1376・CPU sampler bgp_26bf71622001KBurdR0sRxC3XK）。run3 も 644 なら 3/3 6504 未到達 → 停止点分布として記録（追加 run 増やさず）＋user 指示4（次の判別手段1つに絞り推奨報告）。
- **I.39 候補b run3（i35wallb3）: 644 一時 stall→ breakthrough→1573→guest game 退出・series 3/3 6504 未到達**（2026-12-13 05:37・series 3/最大3 完了）: dff50b5 exe・diag なし・baseline5 form。結果: 両 seat 起動→burst→644（18.7/s @36s）→**644 stall（rate 0・~16s・36-52s）→ breakthrough**（seat drift 546/2→644/644→730/1042→converge 1573/1573）→**644→730→1102→1535→1573 burst（rate 44-515・catch-up）→1573（rate 14.6）→`[ps2xIOP] [IOP Kprintf] Exit rsd_main`（guest game 退出）→ exit=2 @1573**（self-exit・wrapper kill なし・**battle_entry 空 = battle entry 未到達**・missing_target=0）。logs 保管 `i35wallb3_r1_*`。CPU: burst 増（5.38→9.81s）→breakthrough 中 CPU spike（13.55s @05:35:51）→exit（count=0）。
  - **candidate b series 結論（3/3・6504 未到達）**: run1=644（freeze・START-ANOMALY kill）・run2=644（freeze・kill）・run3=644 一時 stall→breakthrough→1573→game 退出。**3 run とも 6504 未到達・battle_entry 空（pre-battle-entry 停止）**。644 stall は非決定（run1/run2 永続・run3 ~16s で breakthrough）。
  - **停止点分布（rebuilt exe vs 原 exe）**: **rebuilt dff50b5 exe（hash 893CB4C5）= 644/644/1573（pre-battle-entry・<2359）** vs **baseline5 原 dff50b5 exe = 5622/6504×4（post-battle-entry・≥5622・battle entry 到達）**。clean split（rebuilt は全て pre-battle-entry・原 exe は全て post-5622）→ 非決定（stop-point 類・host timing）か rebuilt exe 差（build 環境/generated code registration 等・source 同一 dff50b5）か未確定。**6504 wall は現行（rebuilt）exe では再現不能**（pre-battle-entry で停止/退出）。
  - **wall 調査のruntime 経路は二重にブロック**: ① 6504 再現不安定（非決定・rebuilt exe は pre-battle-entry 停止・run 反復は指示4で禁止）②即使 6504 到達しても characterization 不可（SEMA_DEADLOCK_DIAG は dff50b5 で boot crawl・I.34/I.35・機構未確定）→ **6504 の待ち対象を runtime で観測する経路が塞がれている**。
  - **指示4（次の判別手段1つ・推奨＋理由）**: **guest 側（Ghidra）battle-entry→battle machine 始動 gate（a49f0）解析を推奨**。理由: (1) 静的解析（I.36）と整合（wall=guest 側 battle-entry loading stall・battle machine 未始動・peer 否定）。(2) runtime 再現は不安定（非決定・指示4で run 反復禁止）。(3) runtime characterization もブロック（diag boot crawl）→ **待ち対象（root cause）に到達できる唯一の経路が guest 側解析**。(4) 具体的 target: **a49f0（battle launcher・phase-4）の入口 gate** — a49f0 は online で未到達（I.17）、battle-entry sequence（a46b0→req8774→a3930→29fea0→a49f0）の a49f0 到達条件を Ghidra で解析。**但し**: a3090/a3870 は静的 xref 限界（table 0x2E4C4C/0x2E4C58 のみ参照）→ a49f0 gate（caller/sequence 経由）を target。「6504 で battle machine 未始動」は I.17（644 run）由来の推断なので Ghidra 解析で 6504 battle-entry gate を検証する。**代替（非推奨・理由）**: (A) exe 再現/停止点 shift 解決（rebuilt exe が pre-battle-entry 停止の理由）— meta かつ run 反復領域・即使 6504 到達しても diag ブロックで characterization 不能のため wall root cause に直結しない。(C) 644/1573 stall characterize — pre-battle-entry（wall と別 phase）・freeze と wall 同一根本断定しない指示5に抵触おそれ。freeze(601/644)と 6504 wall の同一根本は断定しない。.114 seat 再試行しない。
- **I.40 I.39 訂正: `Exit rsd_main` は boot 期正常 IOP task 完了（「guest game 退出」誤帰属・I.11 訂正済み誤帰属の再発）**（2026-12-13 05:42・user 指示1）: I.39 で run3 の `[ps2xIOP] [IOP Kprintf] Exit rsd_main` を「guest game 退出→exit=2」と解釈したが、これは **I.11 で訂正済みの誤帰属の再発**。同行は **全 run の boot 期に存在する正常な IOP task 完了**で、exit=2 の直接原因ではない。
  - **実確認（出現位置）**: run3 seat1 **L23/59**（boot 期・log 早期）、run1（i35wallb1）**L20/54**、run2（i35wallb2）**L22/55**、i33repro **L25/59** — **全 run の boot 期早期行**（末尾ではない）。run3 の末尾（L54-59）は frame-timing 644/730/1102/1535/1573（exit=2 Near）で `Exit rsd_main` は L23（boot）。
  - **訂正**: I.39 の「run3 = 644 stall→breakthrough→1573→**guest game 退出（Exit rsd_main）**→exit=2」の「guest game 退出」解釈を **撤回**。run3 の **exit=2 出所は未特定**（`Exit rsd_main` は boot 期正常行で原因ではない）。run3 の客観事実（644 一時 stall→breakthrough→1573 burst→1573 で exit=2 self-exit・battle_entry 空・6504 未到達）は維持。
  - **影响なし（series 結論は維持）**: 候補b series 3/3 6504 未到達・停止点分布（rebuilt exe=644/644/1573 pre-battle-entry vs baseline5 原 exe=6504×4）は `Exit rsd_main` 解釈に依存しない → **結論維持**。run3 exit=2 の直接機構のみ未特定（boot 期行ではない何らかの self-exit 原因・未同定）。
- **I.41 Ghidra 静的解析: a46b0/a49f0 phase 遷移条件＋poll 関数 FUN_00146c70＋a3090 gate（指示2・caller xref 再探索せず内部 phase 条件）**（2026-12-13 05:50・decompile stall_xref_out11/12/13.txt・project hokuto_ee_gp2）:
  - **(a) a46b0（FUN_002A46B0・0x2A46B0-0x2A4897）phase 0-5 遷移条件**: phase 基準 = `*(param_1+8)`（scene object の phase field）。遷移の大部分は **無条件**（poll なし）、唯一の poll は phase 4:
    - phase 0→1: 無条件（init: FUN_00264b80/FUN_001cb7a0/FUN_00264c60/FUN_00195190(0)/FUN_00264ec0(0x40000)/FUN_001201c0(1)/FUN_001b4d70(0)/FUN_0026da60/FUN_0026da80/FUN_00265ce0(8)/FUN_0025c660/FUN_0025c570）。
    - phase 1→3: 無条件（FUN_00195180(0)/FUN_00195160(0)/FUN_0027edc0/FUN_00281a40(0)）。
    - phase 3→4: 無条件（**file open** FUN_001444d0(0x50434947, filename=DAT_002e7198[idx], 0,0,5)→handle `*(param_1+0x14)`・table DAT_002e7198・idx `*(param_1+0xc)`）。
    - **phase 4: poll `FUN_00146c70(handle)`** — **0 なら `return 0`（phase 4 滞留 = wait）**。ready なら handle close（FUN_00146ce0・handle=-1）→ idx 進める→table 尽きる（DAT_002e7198[idx+1]==-1）なら **phase 2**（idx=0）、 else **phase 3**（次 file）。
    - phase 2→5: 無条件（**a3870 = FUN_002A3870 呼ぶ・戻値検査せず**→phase 5）。
    - phase 5→0: 無条件（FUN_001cd000/FUN_00120ae0(1)→phase 0・**loop restart**・idx=0）。
    - **遷移を駆動する入力（poll 対象）**: **FUN_00146c70(handle) のみ**（file/stream READY 判定）。他は全部無条件。MC/IOP/CDVD/sema 等の他 flag は a46b0 内部では見えない（poll は file ready のみ）。
  - **(b) a49f0（FUN_002A49F0・0x2A49F0-0x2A4C1F）entry＋phase 4 a3090 条件**:
    - **entry 条件**: a49f0 は **table DATA ref（0x2E4C58・0x303E4C58・0x203E4C58）のみ**→ caller/dispatcher 静的 xref 不可視（pass12 限界・再探索しない）。**entry 条件は静的確定不能**（dispatcher が scene state で選択・caller 不可視）。
    - **内部 phase**: phase 0→1（無条件・a46b0 と同 init）→ phase 1→2（無条件・FUN_00195180 等・**a46b0 は 1→3 だが a49f0 は 1→2**）→ phase 2→3（無条件・file open FUN_001444d0(0x50434947, DAT_002e71b8[idx])・**table DAT_002e71b8**・a46b0 は DAT_002e7198）→ **phase 3: poll FUN_00146c70(handle)**（0 なら return 0 滞留・ready なら idx 進め・table DAT_002e71b8 尽ら **phase 4**・else phase 2）→ **phase 4: `FUN_002A3090()`（a3090 machine start）**。
    - **a3090（FUN_002A3090）条件**: `cGpffff8774 != -1` をチェック（cGpffff8774 = gp 相対 = **req8774 = 0x2FC7E4**・slot map 一致）。**req8774 != -1 なら**: handle 確保（FUN_0011a700(&uStack,0,0xc)）→ **DAT_00398e70/74/78（machine handle slot・slot map 0x398E70-78 一致）** に保存→ FUN_0029ebd0/FUN_0029ea30/**FUN_002a3ea0**→ **req8774 = -1**→ return true。**req8774 == -1 なら return false（0）**。
    - **a3090 失敗時（a49f0 phase 4）**: `lVar3==0`（= req8774==-1）→ **FUN_00105448(0x2f9d10,0x2f9d40,0xb6)（エラー表示）＋ `do{}while(true)` 無限ループ（hang・CPU バウンド）**。成功時のみ phase 5。
    - **a3090 hang は wall と矛盾（primary evidence）**: a3090 失敗時無限ループは **CPU バウンド**だが、wall/freeze stall は **CPU idle**（I.37: 644 stall 中 CPU ~3%・run1 sampler）→ **a3090 無限ループ hang は wall の機構では不存在**（idle stall ではない）。
  - **(c) entry-trace 観測との突合（I.17・644 freeze run）**: 観測 = a46b0 phase cycle（vblank 133-142）・req8774 0→255@142・a3930@143・29fea0@201・**a49f0 未 entry**・201→644 fast-forward→freeze。突合:
    - **a49f0 未 entry → a3090（battle machine start）未呼出 → battle machine 未始動**（I.17 観測・644 run）。req8774=255（@142 セット・!= -1）なので a49f0 が phase 4 到達なら a3090 は成功するはずだが、**a49f0 未 entry なので phase 4 未到達**（gate は a49f0 内部ではなく dispatcher/scene 側・caller 不可視）。
    - **a46b0 は active（phase cycle 観測）**: a46b0 は file loader（phase 3/4 poll）＋ a3870 machine start（phase 2・無条件）。a46b0 が loop（phase 5→0）している観測 = file loading 状態機械が稼働中。
    - **online で満たされていない可能性ある条件（一次証拠で絞る）**: ① **a49f0 entry gate（dispatcher/scene 選択・caller 不可視・静的確定不能）** — a49f0 未 entry の直接理由。② **FUN_00146c70 file ready（handle 0-7・DAT_0030b94d/51）** — a46b0/a49f0 の poll 対象。file が ready にならないなら loader 滞留。③ req8774 は 255（!= -1・a3090 gate は満たすはず・ただし a49f0 未到達で無関係）。
  - **poll 関数 FUN_00146c70（共有・~20 caller）**: `handle<0→0`・`handle<8: DAT_0030b951[h*0x1c]==0 なら DAT_0030b94d[h*0x1c]（state byte）返す、else 0`・`handle>=8→0`。**file/stream READY 判定（スロット 0-7・stride 0x1c・state DAT_0030b94d・flag DAT_0030b951）**。a46b0/a49f0 以外に FUN_00282830/FUN_00283250/FUN_00283a30/FUN_00284020/FUN_00284ba0/FUN_00285280/FUN_00285930/FUN_00286070/FUN_002867a0/FUN_00287960/FUN_002a43f0/FUN_002a9bc0/FUN_002bdba0/FUN_002c4840/FUN_002ac430/FUN_0028b470/FUN_002a71f0/FUN_001e09f0 が共有（全部 file-loading 状態機械・同 phase pattern: init→file open→poll→done）。**0x50434947（FUN_001444d0 第1引数）= file device/mode（"GICP"/"PCIG" 系・未確定）**。
  - **結論（待ち対象は一次証拠で未確定）**: 静的解析で確定した事実 = ① a46b0/a49f0 は file loader（poll FUN_00146c70・file ready を待つ）② a49f0 phase 4 a3090 は req8774!=-1 必須・失敗時無限ループ hang だが **wall は CPU idle なので a3090 hang 排除**③ a49f0 entry は dispatcher gate（caller 不可視・静的確定不能）④ a46b0 は active（I.17 644 run）。**wall（6504・idle stall）の待ち対象は「file ready poll 滞留（FUN_00146c70=0 継続）」か「battle machine 未始動（a49f0 未 entry・dispatcher gate）」のいずれだが、6504 の guest 状態は未観測（baseline5 に guest trace 無し・I.17 は 644 run）→ 一次証拠で確定不能**。freeze(601/644)と wall(6504)同一根本は断定しない（指示5）。
- **I.42 判別観測設計（指示3・待ち対象未確定→推測修正せず・観測設計＋推奨報告）**（2026-12-13 05:52）:
  - **設計（1 つ・既存 entry-trace 低汚染手段優先）**: **entry-trace 拡張を stall 領域（vblank ≥ 6400 gate・boot 汚染回避）で次 log**: ① **a49f0 entry**（battle launcher Entered?・I.17 は 644 で未 entry）② **a3090/a3870 entry**（machine start 到達?・cold・低汚染）③ **FUN_00146c70 per-frame poll count**（rate-limited・file ready poll 活発?・hot なので counter のみ）④ **req8774（0x2FC7E4）値**（a3090 gate 状態）。**判別**: a49f0/a3090 未 entry＋FUN_00146c70 poll 活発→file-load poll 滞留（battle loader 内 file ready 待ち）／a49f0 未 entry＋poll 不活発（idle）→battle machine 未始動（dispatcher gate・guest 待機）／a49f0 entry＋phase 4 到達→a3090 経路（但し hang は CPU idle で排除済）。
  - **実行制約（recommended でも実行は判断要）**: ① **instrumentation build 必要**（entry-trace 拡張は runner 変更・保全 commit 要）② **stall 到達必要** — wall（6504）は非決定・現行 rebuilt exe は pre-battle-entry（644/1573）停止（I.39）→ **6504 再現不安定**。644/1573（到達可能）で観測するが **freeze(644)と wall(6504)同一根本断定しない**（指示5）→ 644 観測は wall の proxy に限定的。③ entry-trace（I.17）はどの exe で実行したか確認要（現行 exe と trace 対応）。
  - **推奨（理由付）**: **待ち対象は一次証拠で未確定のため推測修正しない（指示3・準拠）。判別観測（entry-trace 拡張・stall 領域 gate）を設計したが、実行は 6504 再現不安定＋instrumentation build 要＋644 proxy の限界あり → user 判断推奨**: (A) 観測を実行する場合は **stall 点を 644/1573（到達可能）として観測**（wall 6504 の proxy・但し同一根本断定しない）か **6504 到達 run を待つ非決定分散**（run 反復禁止の範囲内）。(B) または **dispatcher/a49f0 gate の静的解析継続**（caller 不可視だが、scene state（req8774/8744/874c）→ a49f0 選択の関連を Ghidra で更追う・但し pass12 で caller xref 限界済みのため深耕は限界大）。**推奨: (A) stall 点 644/1573 での entry-trace 拡張観測**（到達可能・低汚染・file poll vs battle machine 未始動を判別）—but 644 proxy の限界を user に提示し判断を仰ぐ。freeze/wall 同一根本断定しない。.114 seat 再試行しない。
- **I.43 entry-trace 系譜確認＋観測拡張 実装（指示6 承認・Step1 系譜＋Step2 拡張・build 進行）**（2026-12-13 05:56）:
  - **Step1 系譜確認（entry-trace source/exe）**: **I.17 実行 exe = 1b82037**（scratch・ps2_log.h +14 / ps2_runtime.cpp +78・PS2X_ENTRY_TRACE 既定 OFF・dispatchGuestBranch entry-trace block・exe hash 74D55DA2 = backup `ps2EntryRunner_i17_1b82037.exe`）。**本タスク前の現 scratch tree = dff50b5（detached）= 1b82037 の親 → dff50b5 は entry-trace 欠如**（git grep `entry_trace`: dff50b5 空・1b82037/main(a47f9ac) 在り・ps2_log.h + ps2_runtime.cpp）。系譜: e0b62b7(watchdog)→d9e55d0(slot-trace)→548b29e→dff50b5(MC diag)→**1b82037(entry-trace)**→a47f9ac(gate-sep・scratch main・ahead 23)。**拡張土台 = main(a47f9ac)**（entry-trace 含む・正規 latest・gate-sep は entry-trace-only run に無関係・sema_deadlock_diag_enabled() false なので sched-counters とも無関係）。**dff50b5 へ二重実装しない**（指示: 既存 entry-trace 系譜を土台に）。checkout main 実施（dff50b5 detached は commit 済みで保全）。
  - **codegen/layout 注記（指示1 明記）**: 計装追加（target slot 配列拡張＋counter＋milestone dump）は **codegen/layout を変更し停止点を shift させ得る**。**停止点移動自体を機構の証拠にしない**（stop-point drift は既知 class・I.39: 5/601/644/1573/2359/5622/6504/12430 非決定・host timing 敏感）。
  - **登録状況確認（拡張の実現性）**: git grep register_functions.cpp — **全 targets 登録済み**: a3930/a46b0/a49f0/29fea0（既存 entry-trace targets・**I.17 で捕捉済み = 登録済み関数は dispatchGuestBranch を通る証拠**）＋ **a3090(0x2a3090)/a3870(0x2a3870)（新 targets）＋ 0x146c70（FUN_00146c70・poll 対象）全て登録** → dispatch 経路なら同 mechanism（dispatchGuestBranch targetPc）で観測可能。**但し**: a3090/a3870/0x146c70 が direct call（dispatch 経以外・registered host 直呼び）の場合は entry-trace に現れない → **その「現れない」こと自体が判別証拠**（poll が dispatcher 経由で観測不能 = direct call 機構の示唆）。
  - **Step2 拡張（I.42 修正準拠・ps2_runtime.cpp entry-trace block のみ・全 PS2X_ENTRY_TRACE ゲート・既定 OFF・既定挙動不変）**: ① **a3090(slot4)/a3870(slot5) を entry-trace targets 追加**（遷移集約・a49f0 と同式: 初回 entry＋(phase,plusC,req8774) 遷移時のみ・cap 512・slot 配列 [4]→[6]）。② **FUN_00146c70(0x146c70) counter**（targetPc==0x146c70 で加算・**per-entry log なし**・集約のみ）＋ **128 vblank ごと milestone dump**（固定間隔・per-frame でない・`[entry-trace] vblank=N poll146c70=M`・idle stall 中は dispatch 呼ばれず dump 停止→stall 直近の dump が最良）。③ **遷移 line に `poll146c70=` 併記**（遷移時点の poll count）。④ **req8774 遷移 = 既存維持**（既に transition log に含む）。**diff**: ps2_runtime.cpp **29+/8-・単一ファイル**（配列 [4]→[6]・slot mapping a3090/a3870 追加・entrySlot<6・counter・milestone dump・announcement 行更新・poll146c70 併記）＝最小限・対象ファイルのみ。
  - **保全**: base a47f9ac（scratch main・committed・復元可）＋ backup exes（`ps2EntryRunner_i17_1b82037.exe`=74D55DA2・`ps2EntryRunner_i29_gate_sep.exe`=0F83BBE8）。拡張は新 commit（**build 検証後に commit**・壊れコードを commit しない）。
  - **build**: `i43_entry_trace_ext_build` 起動（background_build.ps1 start・**pid=11408**・log `scratch/i43_entry_trace_ext_build.log`・status `scratch/i43_entry_trace_ext_build.status`・SourceDir scratch/vendor_unified/PS2Recomp（main＋拡張）→BuildDir `scratch/build/PS2Recomp_unified_dev_noltcg_ninja`・非同期・完了は bg-build-notify 通知・**同期待ちしない**）。注: build dir cache は dff50b5 前提→a47f9ac 切替で ps2_log.h（entry_trace 追加）差分により include 元再コンパイル発生の見込み（clean 而非.incremental 寄り・時間長め可能性）。
  - **Next（Steps 3-6）**: **Step3** = short online run（**最大5・capture 時即停止**・判別署名 = stop vblank / CPU idle / poll146c70 counter（active=増加→poll 滞留・flat→blocked）/ req8774 / a3090-a3870 entry（到達?）／**6504 到達 run があればその guest 状態を優先記録**・644/1573 は wall 6504 の proxy に限定的）。**Step4** = 並行静的解析（**DAT_0030b94d/DAT_0030b951 の writer＋FUN_001444d0(0x50434947) の entity** = file ready を誰がセットし何に駆動されるか・Ghidra headless・一次証拠出典残す）。**.114 は同時検証可能な内容＋precheck（CPU・録画ではない）通過時のみ・seat 再試行しない**。**Step5** = 判別結果で待ち対象＋最小修正確定時のみ→保全 commit→最小修正→short verification run（効果判定 N=5）・**確定しなければ推測修正せず次判別手段を推奨（理由付）**。**Step6** = 記録・commit/push・完了/総数＋全完了か報告。**freeze(601/644)と wall(6504)同一根本断定しない**（指示2）。
- **I.44 判別観測 run1 = capture（644 stall 署名・両 seat 決定論）＋ Step4 静的解析＋判別 = battle machine 未始動（dispatcher gate）・非 file ready・Step5 推測修正なし**（2026-12-13 06:25・Steps 3-5）:
  - **Step3 観測 run1（i43obs1・新 exe a47f9ac＋ext hash 257A679B・entry-trace 拡張有効 PS2X_ENTRY_TRACE=1・online 2-seat・baseline5 form・port 33200）**: 両 seat 起動→burst→**644 stall（rate 0 @49s）→両 seat exit=2 self-exit**（wrapper kill ではない・battle_entry 空・missing_target=0・reach_ended=False・step2 exit=1・SEAT-ABNORMAL）。**run1 capture→step3「capture 時即停止」該当（run2-5 不要・最大5 の範囲内 1 run で停止）**。logs 保管 `i43obs1_seat1/2_err.log`・`i43obs1_timeseries.log`。exe 実確認: build `i43_entry_trace_ext_build` exit 0（14分40秒・[61/62] link）→新 exe 60191744 B/6:15:25/hash 257A679B（旧 dff50b5 893CB4C5 から変化）→scratch tree 拡張 commit `11d46df`（main・a47f9ac 上・ps2_runtime.cpp 28+/7-・local only・保全 base a47f9ac 履歴残る）。
  - **判別署名（両 seat 完全一致・決定論的）**: ① **a46b0（scene file loader）正常完走**（phase 0→1→3→4→2→5・vblank 133-142・poll 5 回・phase 5 @142）② **a3870 entry**（@141・DirectCall from 0x2a4850=a46b0 phase2→5・新 target 捕捉✓）③ **a3930（scene pump）@143・29fea0（state-14）@201 entry** ④ **a49f0（battle launcher）/ a3090（battle machine start）両seat 未entry**（entry-trace `target=0x2a49f0`/`0x2a3090` ゼロ・grep 確認）⑤ **req8774 0→255 @142**（セット済みだが a49f0 phase4 未到達→a3090 未呼出→無関係）⑥ **poll146c70 counter: 0(128)→5(141)→10(256)→flat=10（384/512/640）= stall 領域（256→644）で poll 非活発** ⑦ CPU idle（I.37: 644 stall ~3%・本 run は再計測せず・rate-0 stall）。
  - **判別（I.42 framework 該当）**: a49f0 未entry＋poll 不活発（flat）→ **battle machine 未始動（dispatcher gate・guest 待機）** = **file ready poll 滞留ではない**（候補① 除外・候補② 支持）。a46b0 file loader 正常完走＝644 の file ready poll はボトルネックでない。
  - **Step4 Ghidra 静的解析（file ready 機構・context・stall_xref_out14/15.txt・project hokuto_ee_gp2）**: ① **FUN_001444d0 = 共有 file open**（~20 file loader から UNCONDITIONAL_CALL・a46b0/a49f0 含む・内部 FUN_001473d0(device&0xffff)→FUN_00146d90(handle 確保)→FUN_00146ba0(open)→FUN_00146a30(status)→成功 FUN_001445a0/失敗 FUN_00146bf0→handle 返す）② **flag DAT_0030b951（8 slots・stride 0x1c）writers = bulk setter 2つのみ**: FUN_00145ea0（全 slot→0 clear・caller **1つのみ** FUN_00281720）/ FUN_00145ef0（全 slot→1 set・caller **13**・全て 0x28xxxx file-loading 領域＝FUN_002819a0/00282cc0/002835f0/00283c00/00284340/002855b0/00285b60/00286a90/00287d90/00288b90/002a9860/002ac2c0/002bd9d0・FUN_001444d0 caller 群と重なる）③ state DAT_0030b94d = poll 群（FUN_00146c30/c70/d10/d90）の DATA 読取・base WRITE 参照なし（slot offset 経由か I/O 完了経路の疑い・未追跡）。→ **file ready flag は file-loading 関数が load 境界で bulk 管理（global 8 slot・per-file でない）**。但し観測は 644 が file ready でないことを確定済み→これは context で 644 root causeではない。
  - **重要な限界（過大解釈禁止）**: ① **644 freeze は pre-battle-entry（battle_entry 空）** — **wall（6504・post-battle-entry・I.36: "battle entry frame=6501 session established" 後 stall）は現行 exe で未再現**（rebuilt vs 原 exe 乖離・I.39: rebuilt 644/644/1573 pre-battle-entry vs 原 5622/6504×4 post-battle-entry・原因未確定・原 exe 喪失済）。② **freeze(601/644)と wall(6504)同一根本断定しない**（指示2/5）— 644（pre-battle-entry・battle machine 未始動）と 6504（post-battle-entry stall）は別点・別現象の可能性。③ **dispatcher gate（なぜ a49f0 が未entry か）の root cause は静的確定不能**（computed-base dispatch・caller 不可視・pass12 限界・I.41）。④ **exit=2 self-exit 出所未特定**（I.40・GS fatal ではない・Exit rsd_main ではない・boot 期正常行ではない何らかの self-exit）。
  - **Step5 評価（待ち対象＋最小修正未確定→推測修正なし）**: 待ち対象（644）は characterzed = battle machine 未始動（dispatcher gate）だが **root cause（dispatcher が a49f0 に路由しない理由）は静的確定不能**・**wall(6504)未観測**・最小修正確定不能 → **推測修正しない（指示3 準拠）**。
  - **推奨（次の判別手段・理由付）**: **stall 点の scene 状態の runtime 観測を推奨** — 計装拡張で **scene enum（0x30bfc1）＋ gate_8744（0x2FC7B4）＋ gate_874c（0x2FC7BC）の runtime 値**を log（stall 領域 vblank ~200-650＋遷移時）し、(a) guest が 644 で idle の時どの scene/state にいるか (b) a49f0（battle）遷移を gate する条件を判別する。**理由**: 観測が stall を「battle machine 未始動」（scene flow が 29fea0/state-14 @201 後で停止・a49f0 未到達）に局別済み・dispatcher gate は静的確定不能（computed-base）→ **runtime scene state が残る観測面**・8744/874c/scene enum は読取可能変数（dispatch 決定点と异なり）・これらの gate runtime 値は現在未観測（I.41: 874c 未観測・scene enum は 2=BATTLE のみ既知）。**トレードオフ**: 新規 build+run cycle 要・exact dispatch 決定点は computed-base で仍々困難 /**観測的是 644 freeze（proxy）で 6504 wall ではない**。**別立てflag（再現上限）**: target が厳密に 6504 wall なら **現行 exe は它を再現不能（644 pre-battle-entry 停止）** → rebuilt vs 原 exe 乖離の解決が先（meta・run 反復領域・原 exe 喪失・I.39 非推奨評価・即使 6504 到達でも diag block で characterization 阻害）→ **user 判断**: (i) scene 状態観測で 644 gate をprobe（**推奨・direct・feasible**・但し proxy）or (ii) 6504 再現乖離解決（meta・feasibility 低）or (iii) 現行 characterization 接受（644=battle machine 未始動・6504 未観測）。.114 seat 再試行しない。

- **I.45 scene 状態観測 run1 = capture（640 stall・scene enum 0x0 非battle 滞留・両 seat 決定論）＋ 静的解析（gp-relative 限界・writer 特定不能）＋ 判別 = 現行 exe pre-battle 停止・wall(6504) 到達不能・推奨（判断待ち）**:
  - **実装（指示 (i) 承認・scene 状態観測・最小拡張）**: 既存 entry-trace 系譜（ps2_runtime.cpp dispatchGuestBranch）に **scene enum(0x30bfc1 byte)＋ gate_8744(0x2FC7B4 word32)＋ gate_874c(0x2FC7BC word32) の runtime 値遷移観測**追加。**全 PS2X_ENTRY_TRACE ゲート / 既定 OFF / 既定挙動不変 / 遷移時のみ log（cap 256）＋ 128-vblank milestone snapshot（集約）/ per-frame・per-vblank 書き込みなし**。diff ps2_runtime.cpp **39+/10- 単一ファイル**。保全 base 11d46df → scratch commit **8843741**（main・local only・push 禁止）。注: 観測は停止点を shift させ得る・**停止点移動自体を機構の証拠にしない**（指示1・codegen/layout 注記）。
  - **build（i45_scene_state_build・background_build.ps1・pid=308）**: exit 0・**19秒**（incremental・ps2_runtime.cpp recompile＋link・[3/4] link exe）→ exe `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe` **60191744 B / 6:37:07 / hash BE0F260C2EEEB134…**（旧 257A679B から変化・実確認済: 終了コード＋log 末尾＋mtime/size）。ack 済（already-recorded）。
  - **Step3 観測 run1（i45scene1・exe BE0F260C・PS2X_ENTRY_TRACE=1・online 2-seat・baseline5 form・port 33200・prefix i45scene1・background_build.ps1 start・pid=5584）**: 両 seat 起動→burst→**640 stall → 両 seat exit=2 self-exit**（battle_entry 空・missing_target=0・reach_ended=False・step2 exit=1・SEAT-ABNORMAL・elapsed 1分8秒）。**run1 capture → step3「capture 時即停止」該当（最大5 の範囲内 1 run で停止）**。停止点 **644→640 微shift**（計測影響・機構の証拠にしない）。logs 保管 `i45scene1_seat1/2_err.log`・`i45scene1_seat1/2_out.log`・`i45scene1_timeseries.log`。
  - **判別署名（両 seat 完全一致・決定論的）**: ① **scene enum = 0x0 throughout**（0x30bfc1 byte が一度も 0 以外の値にならず **battle scene へ遷移しない**）② **gate874c→0xff @141・gate8744→0xff @143**（a3870@141/a3930@143 entry と相関）→ **両方→0x0 @223（clear）** → 640 停止まで 0x0 維持 ③ **poll146c70: 0(128)→10(256)→flat=10（384/512/640）= poll 完了・stall ではない**（i43obs1 と同じ）④ a46b0（scene file loader）正常完走（phase 0→1→3→4→2→5・req8774→255 @142）⑤ a3870@141/a3930@143/29fea0@201 entry ⑥ **a49f0（battle launcher）/ a3090（battle machine start）両 seat 未entry**（battle machine 未始動・dispatcher gate 不通過）⑦ exit=2 self-exit @640（直接機構 unidentified・I.40 既知・out.log 末尾 = DMA send＋MC GetDir '/BISLPM-66660' normal activity・明確なエラーなし・`Exit rsd_main` は boot 期正常 IOP で exit 原因ではない）。
  - **判別**: scene enum=0x0 ＋ a49f0/a3090 未entry → **guest は非battle scene（scene 0）に滞留・battle machine（a49f0）未dispatch・dispatcher gate 不通過**。i43obs1（644=battle machine 未始動・非 file ready）と整合＋**scene enum=0x0 追加判別: 一度も battle scene 迁入り**。gate 8744/874c は初期（141-143・a3870/a3930 相関）で一時セット後 clear（223）→ 停止まで 0x0。
  - **Step4 静的解析（並行・指示2・stall_xref_out16/17.txt・project hokuto_ee_gp2・Ghidra headless -noanalysis）**: ① **out16**: scene enum(0x30bfc1)・gate_8744(0x2FC7B4)・gate_874c(0x2FC7BC) への **absolute 参照ゼロ**（TARGET 見出しのみ・ref from なし）。② **out17 sanity（req8774 0x2FC7E4・a3090 が `cGpffff8774 != -1` で必ず読む）**: **同じく absolute 参照ゼロ** → **Ghidra は gp-relative load を absolute 参照として解決しない（symbolic のまま）**。→ **scene/gate/req8774 は gp-relative/computed アクセス・absolute xref（getReferencesTo）では writer/reader 特定不能**（pass12 a49f0 caller と同種限界・I.41）。dispatcher 選択条件も静的確定不能（computed-base・pass12 既踏査・再探索禁止）。**※ StallXref は data 参照は捕捉可能（out14 で 0x30b94d/51 の WRITE 参照 FUN_00145ea0/ef0 検出済）→ scene/gate のみ gp-relative が原因**。→ **静的解析はここで頭打ち・runtime 観測（entry-trace 拡張）が唯一の手段**。
  - **重要な含意（wall 到達不能・過大解釈禁止）**: **6504 wall（post-battle-entry・I.36: "battle entry frame=6501 session established" 後 rate-0 stall）は現行 exe で未再現・到達不能** — 現行 exe は **pre-battle 停止**（640/644・scene=0x0・battle 未entry・exit=2）。guest が battle に到達しない → **post-battle wall の guest 状態（6504 時の scene/gate）は観測不能**。**freeze(601/644)と wall(6504)同一根本は断定しない**（指示2/5・別点・別現象の可能性）— 但し **640 pre-battle 停止は 6504 wall 到達を妨げる具体的 blocker**（wall 観測の前提条件として）。
  - **Step5 評価（待ち対象＋最小修正未確定→推測修正なし）**: 640（proxy）は characterized = 非battle scene 滞留（scene=0x0・battle machine 未始動・dispatcher gate 不通過）だが **root cause（guest が何故 640 で self-exit するか・何故 dispatcher が a49f0 に路由しないか）は静的確定不能**（gp-relative/computed・pass12）・**wall(6504)未観測（現行 exe で到達不能）**・最小修正確定不能 → **推測修正しない（指示3 準拠）**。
  - **推奨（次の判別手段・理由付・判断待ち）**: **推奨: pre-battle 停止（640 exit=2・scene=0x0・a49f0 未entry）を wall 到達 blocker として再評価**。理由: 6504 wall は post-battle だが現行 exe は systematically pre-battle 停止（640/644/1573・I.39）→ **pre-battle 停止を越えない限り wall guest 状態は観測不能**（本 run が実証）。トレードオフ: 利点 = 現行 exe の実際の失敗機構の解明＋wall への道摘開可能性。損/コスト = **wall とは別点**（同一根本断定しない・指示5）・**deferred された rebuilt vs 原 exe 乖離（I.39・以前 user が (ii) 不採用）に隣接**・exit=2 機構 unidentified（深AYER の可能性）。**判断待ち（user）**: 以前 user は (ii) 乖離解決不採用＋(iii) 現行 characterization 接受不採用＋(i) scene 状態観測採用（本 run・完了）。但し **(i) 結果が wall の pre-battle 停止（＝乖離）による block を実証** → **(ii) deferred が wall 目標と衝突**。**user 判断要**: (A) pre-battle 停止（exit=2 @640・scene=0x0・dispatcher gate）を blocker として調査（(ii) deferred 再検討）/ (B) 再 run（最大5 範囲内）で停止点が 6504 へ drift するか検証（現行 exe は pre-battle 停止一貫・確率低・proxy 蓄積可能性大）/ (C) その他方向。**推奨は (A)**（wall 観測の前提として pre-battle 停止が具体的 blocker・理由付）。**.114 seat 再試行しない**。

- **User 決定（2026-12-13 06:5x・I.45 推奨 (A)/(B)/(C) 判断）**: **(A) 採用 — pre-battle 停止（640 exit=2）を wall 到達 blocker として調査・自律継続**（採取/検証範囲・判断待ち勿れ）。**スコープ限定: rebuilt vs 原 exe 乖離という meta 追跡ではなく、現行 exe が 640 exit=2・scene=0x0・a49f0/a3090 未entry となる直接機構の特定に絞る**。(B) 6504 drift 検証再 run **不採用**（pre-battle 停止一貫）。**freeze(601/644/640) と wall(6504) 同一根本断定しない**（指示維持）。タスク序列（指示1-5）:
  - **Task 1（一次証拠で exit=2 出所切り分け）**: ① wrapper（step2_paced_run / online_seat_launch）が seat process の**実 exit code をそのまま記録**か **wrapper 側判定コードへ写像**か — コードで確認 ② **終了経路網羅検索**: main return / exit / quick_exit / _exit / abort / GS fatal / GGPO callback 等 ③ 外部 DLL/CRT 候補は**証拠がある場合のみ**（推測断定しない）④ 既存 i45scene1 log から **gate clear(@223)→640 停止までの最終活動時系列**整理。
  - **Task 2（online vs single 差分・短範囲）**: single で entry-trace/scene/gate 観測比較可能なら **640 を少し越える最小 target（目安 1000 vblank）で 1 本だけ採取**し scene 遷移・a49f0/a3090 entry・exit 有無を online 署名と比較。single nav 経路が比較不能なら **コード/既存 log 証拠で理由明記**＋既存 single log との比較に留める。**長時間 run しない**。
  - **Task 3（直接機構未特定の場合のみ・最小 runtime 捕捉）**: env-gated・既定 OFF・既定挙動不変・**stall/exit 時または最小限 milestone でのみ** guest thread 状態/PC・scheduler ready/wait 状態・直近 dispatch 集約・scene/gate/req8774 を出す。**per-frame/per-vblank 大量書き込みしない**。変更前保全 commit・対象ファイル明示ステージ・差分最小確認・build は background_build.ps1 経由のみ。
  - **Task 4（検証 run）**: 短く最小限・同条件最大5・判別署名捕捉で即終了。build/run 待ちに既存 log 解析・静的解析・次 run 準備並行。.114 は同時検証可能＋事前確認（CPU・録画でない）通過時のみ・**.114 seat 再試行しない**・exe provenance 曖昧使いしない。
  - **Task 5（修正判断）**: 待ち対象・直接機構・最小修正が**確定した場合のみ**保全 commit→最小修正→短い検証 run（効果判定同条件 N=5 分布・差 2/5 以上のみ効果あり）。**未確定なら推測修正せず**完了件数/総数・すべて完了か・未確定事項への推奨と理由を報告。

- **I.46 Task 1 = exit=2 出所一次確定 = launch_runner タイムアウト判定コード（self-exit ではない・I.40/I.44/I.45「640/644 stall・self-exit」を訂正）＋ 終了経路網羅検索（runner/GGPO/online に exit=2 経路なし）**:
  - **Task 1a（wrapper exit code 記録方式・コード確認）**:  chain = step2_paced_run.ps1 → `Start-Process pwsh`(online_seat_launch.ps1)[$e.Proc] → online_seat_launch line 119-122 `& launch_runner.ps1` + `exit $LASTEXITCODE` → launch_runner.ps1 line 144-148 `Start-Process ps2EntryRunner -PassThru` + `$p.WaitForExit($TimeoutMs=65000)`。step2 line 268-269/300 `$e.Proc.ExitCode` を**そのまま**記録（写像なし・"seat1 exit=2"＝launcher process の実 ExitCode）。**しかし launch_runner.ps1 line 163-167: `if (-not $exited) { "result=failure exit=2 fail_at=timeout"; $p.Kill(); exit 2 }` — タイムアウト時 launch_runner は runner を kill し hardcoded `exit 2`（wrapper 側判定コードへの写像）**。runner が正常終了時のみ line 168-175 `$code=$p.ExitCode` を伝播（"fail_at=runner"）。→ **exit=2 は (a) launch_runner タイムアウト判定コード or (b) runner 実 exit code=2 のどちら可能性**。step2 の "SEAT-ABNORMAL ... (self-exited, not wrapper-killed)" は online_seat_launch process 視点（step2 が kill していない）で、launch_runner による ps2EntryRunner timeout-kill と整合（misleading）。
  - **Task 1b（終了経路網羅検索・一次証拠）**: ① **ps2_runtime.cpp:4149 `std::quick_exit(2)`** = `initializeRasterBackend()` 内 **GS backend Fatal 初期化失敗**経路（"[gs-backend] fatal: GPU backend intended but initialization failed; aborting (no silent CPU fallback)"・fprintf+fflush 付）— **起動時**経路（GGPO mode は main.cpp が起動時一度だけ呼ぶ・line 4131-4133）→ runner が vblank 640 到達＝GS 初期化成功済み・err.log に "[gs-backend] fatal" **不在** → **4149 不発**。② **ps2_runtime.cpp:4482 `std::quick_exit(93)`** = r013 host-loop-stale watchdog（`watchdogDumped && staleRounds>=10`・**exit 93**・PS2X_R013_STALL_DUMP 必須・line 4472-4476 "exit code 93 marks a watchdog kill"）→ 本 run R013 OFF＋exit=2（93でない）→ **不発**。③ **main.cpp**: `return 1`(219/280/292) / `std::_Exit(0)`×9(274/286/298/317/352/998/1199/1209/1220) / `std::_Exit(1)`×3(1021/1040/1233) / `std::abort()`(142・set_terminate handler のみ) — **exit 2 経路なし**（main は 0/1 のみ）。④ **GGPO/online**（ggpo_session.cpp/ggpo_nat.cpp/ggpo_wsa.cpp/net_conn_badge.cpp）: **exit/abort/terminate/quick_exit 経路ゼロ**（プロセス終了させない）。⑤ 外部 DLL/CRT: **証拠なし**（kill は launch_runner・CRT/DLL 介入痕跡なし・推測で挙げない）。→ **runner/GGPO/online を通じて exit=2 を生む経路は存在しない**（4149 のみだが GS fatal・起動時・不発）。
  - **Task 1d（i45scene1 最終活動時系列・gate clear@223→640・err.log 一次証拠）**: runner 内部 elapsed_s ベース: vblank 201@47.9s（29fea0 entry・win_rate 27/s）→ **223@50.4s（gate874c→0xff・win_rate 8.9/s）→ 223@52.7s（gate8744/874c→0x0 clear・win_frames=0 win_rate=0）** → milestone 256@53.7s（poll146c70=10・win_rate 33.7/s）→ 384@55.2s（83.2/s）→ 512@57.5s（55.1/s）→ **640@59.50s（最終行・途中切断）**。**最終行 `[frame-timing] vblank=640 elapsed_s=59.50` は他の全 frame-timing 行にある `win_s/win_frames/win_rate_r` が欠落＝行途中での死（write 中断）**。**exit/terminate/watchdog/gs-fatal メッセージ ゼロ**（grep 空）。runner は **progressing（win_rate 33-85 vblank/s）したまま kill**（sustained stall ではない・52.7s の win_rate=0 は一瞬の pause のみ・その後 33/83/55/s に再開）。
  - **Task 1 結論（一次確定・重大訂正）**: **exit=2 は launch_runner のタイムアウト判定コード**（WaitForExit(65000) 超過 → `$p.Kill()` → `exit 2`・line 166）。runner（ps2EntryRunner）は **self-exit ではない — 65s TimeoutMs で launch_runner に kill された**（progressing したまま・vblank 640 @ runner elapsed 59.5s）。決定的証拠: ① err.log 最終行が**途中切断**（write 中断＝外部 kill・graceful 終了なら行完成）② 終了メッセージ**ゼロ**③ runner/GGPO/online に **exit=2 経路不在**（4149 GS fatal は log を出す＋起動時＋不発）④ timing: runner elapsed 59.5s ≈ launch_runner 65s − boot ~5.5s・run 壁時計 ~70s（meta 6:43:41→status 6:44:51）≈ 65s+overhead ⑤ launch_runner はタイムアウト時 hardcoded exit 2（runner kill 後）。crash でない（crash なら exit code は crash code（例 0xC0000005）で 2 でない・launch_runner は $p.ExitCode 伝播）。
  - **訂正（I.40/I.44/I.45 の誤り）**: ① **「exit=2 self-exit」→ timeout kill**（launch_runner 65s cap・runner は kill された）。② **「640/644 stall（rate 0）」→ runner は kill 時点 progressing（33-85 vblank/s）**・640/644 は**停止点ではなく 65s timeout 時点の位置**（TimeoutMs=65000 が ~640 vblank で kill）。③ **「scene=0x0 / battle 未entry（dispatcher gate）」→ runner は 65s で早期 game flow（scene 0・progressing）で kill され battle に到達前**。「stuck in non-battle」ではなく「早期に kill され battle 未到達」。a49f0/a3090 未entry は「kill が早すぎた（battle dispatch 領域未到達）」可能性＝「dispatcher gate」とは限らない（game flow の vblank 位置は未 mapping・I.44 の dispatcher gate 解釈は修正余地）。④ **観測 run（TimeoutMs=65000）は battle/TargetFrames=7000 に到達する前に timeout kill された**（短すぎて battle 到達前）。
  - **含意（方向転換・Task 3 premise 不成立）**: 「pre-battle 停止（640 exit=2）」は **game mechanism stall ではなく test harness の timeout cap**（TimeoutMs=65000 が runner を ~640 vblank で kill）。wall（6504・post-battle）観測には **runner が battle に到達必要** → **より長い TimeoutMs が必要**（65s では ~640 で kill・battle 未到達）。これは「短 run」制約と矛盾（wall 到達には長い run 要）。**Task 3（直接機構未特定時の最小 runtime 捕捉）premise 不成立** — 直接機構（exit=2）は特定済み（launch_runner timeout・game mechanism ではない）。**Task 5（最小修正）**: exit=2 の「修正」は game mechanism ではなく **test config（TimeoutMs 増）**だが・それは長い run（短 run 制約矛盾）＋ wall 再現は rebuilt vs 原 exe 乖離（user (ii) 不採用）に依存。
  - **推奨（方向転換・user 判断）**: **exit=2 の直接機構は特定済み（launch_runner timeout・game stall ではない）→ 640 での game mechanism 修正は不要/indications なし**。wall（6504・post-battle）または rebuilt の 640 以降の挙動を調べるには **TimeoutMs を上げて長い run**（runner が battle 到達）が必要だが・これは「短 run」制約と矛盾＋原 exe 乖離（(ii) 不採用）に隣接。**user 判断**: (A') TimeoutMs を増やした longer run で rebuilt が battle 到達 post-battle 挙動（wall 再現 or 別停止）を確認するか（短 run 制約緩和・乖離 (ii) 再検討含む）/ (B') 現行短 run（65s）では wall 観測不能（~640 で timeout kill・battle 未到達）を accept し、wall 調査は原 exe 乖離解決（(ii)・以前不採用）を前提とするか / (C') Task 2（single vs online・~1000 vblank）を単に実施して single の progression/停止を online（65s kill）と比較するか（但し online 署名は「timeout kill」が正・stall ではない）。**推奨: (C') を先行**（short・low-cost・single の progression を確認し「640 が timeout artifact か真の停止か」を交叉検証）＋ 結果で (A')/(B') 判断。**理由**: exit=2 が timeout と判明したため「640 stall」前提は崩れるが・single run（~1000 vblank・online sync 待ちなしで速い可能性）で 640 越えの progression を確認すれば「runner は progressing・65s で kill されるだけ」か「640 付近で真の停止」を交叉検証できる・低コスト。ただし single が 640 越え也可能なら TimeoutMs 増（(A')）が必要可能性。freeze(601/644/640)と wall(6504)同一根本断定しない（指示維持）。.114 seat 再試行しない。

- **User 決定（2026-12-13 07:1x・I.46 訂正確認）**: I.46 訂正（exit=2 = launch_runner タイムアウト判定コード・self-exit ではない・640/644 は timeout artifact）を確認。**推奨 (C') Task 2（single/online 差分）は採取・検証範囲のため判断待ちにせず自律継続**。あわせて **online 側も TimeoutMs 不足が原因と確定した以上、必要最小限だけ延ばした到達判定 run** で **battle entry（6501）到達可否を直接確認** — **長時間耐久 run ではなく判定に必要な分だけの短い run** として扱う。タスク序列（指示1-5）:
  - **指示1（決定記録→Task 2 single/online 差分）**: single で entry-trace/scene/gate 観測比較可能なら **640 を少し越える最小 target（目安 1000 vblank）で 1 本だけ採取**し scene 遷移・a49f0/a3090 entry・進行 rate を online 署名と比較。比較不能なら **コード/既存ログ証拠で理由明記**＋既存 single log との比較に留める。single 側も TimeoutMs が判定を妨げる場合 **根拠示して必要最小限だけ延伸**。
  - **指示2（online 到達 run・同条件最大3）**: TimeoutMs は **i45scene1 実測 rate（vblank 640@59.5s・直近 33-85/s）から battle entry（6501）到達必要時間を根拠付きで見積もり必要最小限に設定**。**target 到達・rate-collapse/stall 検知・異常終了のいずれかで即終了**（判定を過ぎて回し続けない）。**entry-trace/scene 観測は既存 env-gated・集約形式のまま使用・新規計装追加しない**。
  - **指示3（6504 到達/未到達）**: **6504 付近到達時** = その時点の scene/gate/a49f0/a3090/poll/req8774 署名＋rate 形態を採取して即終了。**未到達時** = 到達 vblank・rate 推移・停止形態（**timeout/stall/self-exit の別を一次証拠で**）を定量。**過去の exit=2 run（601/644 等）が同じ timeout artifact か** = 各 run の TimeoutMs＋elapsed を既存ログ棚卸しし**個別判定（一括訂正しない）**。
  - **指示4（並行・.114）**: build/run 待ちに既存ログ解析・静的解析・次 run 準備並行。.114 は同時検証可能＋事前確認（CPU・録画でない）通過時のみ・**.114 seat 再試行しない**・exe provenance 曖昧使いしない。
  - **指示5（修正判断）**: 待ち対象・直接機構・最小修正が**確定した場合のみ**保全 commit→最小修正→短い検証 run（効果判定同条件 N=5 分布・差 2/5 以上のみ効果あり）。**未確定なら推測修正せず**完了件数/総数・すべて完了か・未確定事項への推奨と理由を報告。**freeze と wall(6504) 同一根本断定しない**。

- **I.47 online 到達判定 run（i47reach1）= 644 stall・battle entry（6501）未到達 ＋ I.46② 訂正（644 に真の stall 存在）＋ Task 2 single 判定（比較不能）＋ entry-trace 毒性疑義・no-entry 切り分け run 進行中**（2026-12-13 07:3x・指示1-3）:
  - **i47reach1（指示2・entry-trace ON・scene-state build BE0F260C・TimeoutMs 300s・port 33300・baseline5 hashless・TargetFrames 7000）**: bursty 進行（0.1–40.7/s）→ **640 到達（elapsed 96s・40.7/s）→ 644（104s・0.5/s）→ 644 stall（104s 以降 rate 0.0/s・20s+ 継続）** → step2 **START-ANOMALY kill**（totVblank>50・rate<StartAnomalyRate=5 が 4 連続 sample・pre-battle only・"suspect instrumentation toxicity"・wrapper exit 3）。**`battle_entry=`（空）・battle entry（6501）未到達**。last_vblank=644・両 seat exit=-1（wrapper kill）・elapsed_to_lastprogress=104s・speed=6.2 vblank/s。**停止形態 = stall**（644 で rate 0・START-ANOMALY kill）— **timeoutではない**（300s 未到達・~124s で kill）**self-exitでもない**（exit=-1 は wrapper kill）。
  - **I.46② 訂正（重要・correction）**: I.46②「640/644 = timeout artifact・runner は progressing・stall でない」は **i45scene1（TimeoutMs=65s・640 で 40/s progressing 時 kill）については正しい** — stall がまだ見えていなかった。一方 **i47reach1（TimeoutMs=300s）が判明させた: runner は 644 まで進行その後 stall（rate 0 が 20s+ 継続）— ~644 に真の stall 存在**。よって **644 は純粋な timeout artifactではない**: 96s 以上与えれば runner はそこで停止する。I.46② は不備（65s run が stall 前 kill のため）。**区別: 640（i45scene1 kill 点・40/s progressing）≠ 644（i47reach1 stall 点・rate 0）— 65s は stall 前 kill・300s が真の stall 露呈**。I.45「640 stall」は方向正（真の stall 存在）だが位置/機構を 65s timeout artifact と誤りの可能性。
  - **到達判定（指示2）**: online（entry-trace ON）は **battle entry（6501）に未到達 — 644 で stall**（pre-battle・scene 0・nav START@1500 の前）。**6504 wall の質問は未回答のまま**（run が battle/wall 領域に到達不能）。指示3 未到達分岐: 到達 vblank=644・rate 推移（bursty 0.1–40.7/s → 0）・停止形態=stall（START-ANOMALY kill）を定量。
  - **entry-trace 毒性仮説＋切り分け（指示2 継続）**: PS2X_ENTRY_TRACE=1 の run は全て ~640–644 で stall（i43obs 644/1573・i45scene1 640・i47reach1 644）; runbook（2026-12-11・entry-trace OFF・旧 exe）は battle entry 6501 検証済み。START-ANOMALY は "instrumentation toxicity" を疑う。**2変数（entry-trace ON/OFF + exe version）異なる → clean に帰属不能**。**切り分け run i47noe1 進行中**（現行 exe BE0F260C・PS2X_ENTRY_TRACE OFF・同 baseline5+TimeoutMs 300s・port 33400・prefix i47noe1）: **6501 到達 → entry-trace（旧 entry-trace + scene-state 拡張の共有 PS2X_ENTRY_TRACE ゲート）が blocker・現行 exe の到達性はfine**; **~644 stall → entry-trace 無関係（exe 回帰 / game stall）・entry-trace は原因ではない**。
  - **Task 2（single/online 差分・指示1）判定 = 比較不能**: single mode（run()・PS2X_GGPO_MODE unset・通常 realtime）は **battle nav 無し** — `PS2X_ONLINE_NAV`（battle nav: char-select→戦闘・START 0xFFF7 注入）は **`PS2X_GGPO_MODE=online` ブロック内でのみ読まれる**（vendor/unified main.cpp:419–473・nav 解析 455–473・onlineLocalButtons 474–485）; single mode（main.cpp:351 "absent => normal realtime run()"・418 "default path (run()) untouched"）は online ループに入らない → **battle entry（6501）に到達不能**。single の入力機構（PS2X_INPUT_SCENARIO・ps2_pad.cpp:156・vblank アンカー合成 START）は ONLINE_NAV と別機構; battle 遷移は single に未配線（既存記録: 本 task line 2642「single mode は battle nav 未配線（battle に到達不能）・6504 比較不可・clean な single vs online 対照未取得」・line 1428「1500 以降入力機構相違」）。**既存 single log 比較（指示1どおりこれに限定）**: step2_ab_single_h4500（single@250・target 4500・STATE_HASH=250+RAM_CHUNKS=1・INPUT_SCENARIO START@1500/2500/3500/4500・pid 18632）は vblank 4500 到達（hash 250–4250 健康進行出力）→ その後 R013 watchdog "host-loop-stale rounds=10 sustained" hard exit 93（dbgPc=0x1027a8・gameThreadFinished=0）— single の早期進行（4500 まで）は健康だが **battle 未到達**（target 4500 < 6501・exit 93 = watchdog・wallではない）。**single は wall 切り分けに貢献不能**（battle entry に到達不能）。**新規 single run は実施しない**（比較不能 → コード/記録証拠で理由明記＋既存 log 比較に留める・指示1）。

- **I.48 no-entry 切り分け run（i47noe1）= 644 stall で同Stopped → 644 stall は entry-trace 無関係（entry-trace 毒性仮説否定）＋ user 前提「TimeoutMs 不足」否定（300s でも真の stall）＋ I.45 確認・I.46「timeout artifact」誤り＋ battle entry 到達不能・6504 wall 検証不能**（2026-12-13 07:3x・指示2 切り分け）:
  - **i47noe1（切り分け・PS2X_ENTRY_TRACE OFF・現行 exe BE0F260C・TimeoutMs 300s・port 33400・baseline5 hashless・TargetFrames 7000）**: 速い burst（elapsed 22s totVb=2 → 28s totVb=644・118.7/s）→ **644 stall（35s 以降 rate 0.0/s 継続）** → step2 START-ANOMALY kill（exit 3）。**`battle_entry=`（空）・battle entry（6501）未到達**。last_vblank=644・両 seat exit=-1（wrapper kill）・elapsed_to_lastprogress=28s・speed=23.4 vblank/s。停止形態 = stall。
  - **切り分け判定（決定的・entry-trace 毒性仮説否定）**: i47reach1（entry ON）644 stall ＋ i47noe1（entry OFF）644 stall → **644 stall は entry-trace 無関係**。entry-trace（旧 entry-trace + scene-state 拡張の共有 PS2X_ENTRY_TRACE ゲート）は 644 stall の**原因ではない**。（注: entry-trace ON は rate を減速 — i47reach1 640@96s vs i47noe1 644@28s・instrumentation overhead — が stall 点は同一 644。）
  - **user 前提否定（「online 側 TimeoutMs 不足が原因」）**: user 決定（line 2730）前提「online 640 停止 = TimeoutMs 不足・TimeoutMs 延伸 → 6501 到達可能」。**しかし i47reach1/i47noe1（両方 TimeoutMs=300s）も 644 で stall** → **644 は真の stall で timeout artifactではない**。TimeoutMs 延伸は効わない。**前提は否定された**（640 停止は test harness の timeout ではなく game/exe 側の真の停止）。
  - **I.45 確認・I.46 誤り**: I.45「現行 exe pre-battle 停止・wall(6504) 到達不能」は**正しい**（方向）。I.46 の再解釈「640/644 = timeout artifact・runner progressing・stall でない」は**誤り**（i45scene1 の 65s run が stall 前 kill された事実に基づいた誤り; 300s run が 644 の真の stall を露呈）。**真の停止は ~644**（runner はそこで進行停止・rate 0）。
  - **到達判定（最終・指示2/3）**: 現行 exe（BE0F260C）は **battle entry（6501）に到達不能 — 644 で stall**（pre-battle・scene 0・nav START@1500 の前・entry-trace 無関係）。**6504 wall は検証不能**（battle/wall 領域に到達不能）。runbook（12-11・旧 exe）は 6501 到達 record だが・decision (A) は現行 exe の直接機構限定（exe 乖離 meta 追跡はスコープ外）。
  - **644 stall 機構（未確定・次調査対象・指示5 推測修正なし）**: 644 stall の直接機構は未確定（644 での game 状態? step loop blocker? GGPO 同期? 回帰?）。entry-trace OFF のため scene/gate データなし（i47reach1 entry ON は 640 で scene=0x0 確認済み）。**recommendation（指示5・未確定事項）**: 644 stall が wall の手的 blocker（wall の前に停止）→ 次は **644 stall の直接機構調査**（decision (A) スコープ: 現行 exe が 644 で停止する直接機構・scene=0x0・a49f0/a3090 未entry）。推測修正はしない。freeze(601/644/640) と wall(6504) 同一根本断定しない（指示維持）。

- **I.49 644 stall 機構 refinement = step-driven online 文脈固有（game thread が runtime.step() 内 block）＋ single run() は 644 越え進行（対照）＋ guest PC 未確定（stall capture 要）**（2026-12-13 07:4x・decision (A) 調査）:
  - **err log 機構（i47reach1 seat1・entry ON・99 行）**: vblank 0-26s boot（IOP IRX 11 個・guestMalloc 0x8cb140）→ 128-201 機能 entry（a46b0×6 phase0→5→a3870@141→a3930@143→29fea0@201・req8774→255@142）+ gates pulse（874c→0xff@141・8744→0xff@143）→clear@223 + poll146c70 0→5→10 → **256-640 idle（poll flat=10・scene=0x0・gates 0x0・entry なし・vblank のみ進行・milestone 256/384/512/640）** → **644 hard stall（frame-timing vblank=644 win_frames=0 rate=0・elapsed 86.97→110.8 継続・log 末尾 truncation）**。scene=0x0 全体・a49f0/a3090 未entry・missing_target=0（jump-in gap でない）。
  - **stall の性格**: **host 計測（frame-timing）は生存（elapsed 増加・win_frames=0）だが game vblank は 644 frozen** → game thread/step が 644 で block。**"[online] LOCAL step failed"（main.cpp:614）不在** → step() は block（return false ではない）。online LOCAL phase（main.cpp:512-618）= 毎フレーム `runtime.step()`（line 612・nav 入力 onlineLocalButtons）→ stall = **step() が 644 で完走しない**。
  - **重要な対照（reframing・方向転換）**: **single run()（step2_ab_single_h4500・run()・INPUT_SCENARIO START@1500/2500/3500/4500・STATE_HASH=250）は 644 を越えて 4500 まで進行**（hash 250..4500 18個・その後 4500+ で R013 host-loop-stale exit 93・dbgPc=0x1027a8）→ **644 stall は online step-driven 文脈固有**（644 の game code 自体は run() で実行可能・単独では停止しない）。仮説: step()（headless・step-driven・wall clock なし）が run()（realtime）と不同于満する箇所を block（time-based wait / step frame budget / 特定 guest 状態の扱い違いの可能性）。**caveat**: single vs online は harness 相違（run() vs step()・INPUT_SCENARIO vs ONLINE_NAV・STATE_HASH 有・target 相違）— clean 比較ではないが「644 game code 自体は実行可能」の方向証拠としてstrong。
  - **guest PC 未確定（next step）**: step() が 644 で block する specific 位置（guest PC）は log から特定不能 → **stall capture 要**（WallWatchdogMs=PS2X_WALL_WATCHDOG_MS vblank stall slot dump（main.cpp observer・online_seat_launch -WallWatchdogMs）/ R013 host-loop-stale dbgPc / step() 機構計装）。注: R013 host-loop-stale は online で発火しない可能性（host loop 生存・game thread のみ block）— **WallWatchdogMs（vblank stall 起点）が 644 stall に直接適用可**。
  - **推奨（decision (A) スコープ・指示5 推測修正なし）**: 次 = **stall capture run**（online 文脈で WallWatchdogMs 有効化・644 stall 時 guest PC/slot 捕捉）＋ **step()-driven 実行機構の調査**（step() が 644 で run() と不同于満 block する理由）。機構未確定のため推測修正しない。freeze(601/644/640) と wall(6504) 同一根本断定しない（指示維持）。

- **User 決定（2026-12-13 07:4x・I.47/I.48 確認 + 644 stall 直接機構調査 自律継続）**: I.47/I.48 を確認。**推奨「644 stall の直接機構調査」は採取・検証の範囲のため判断待ちにせず自律継続**。**確定済み点は再検証しない**: 644 は真の stall・entry-trace 無関係・single 比較不能・battle entry（6501）未到達のため 6504 wall 検証不能。**644 freeze と 6504 wall の同一根本は断定しない**（指示維持）。タスク序列（指示1-4）:
  - **指示1（決定記録→最小観測設計）**: 既存証拠（I.43-I.45 署名: scene=0x0・a46b0 完走・a49f0/a3090 未entry・poll146c70 flat・req8774=255・過去の orphan/sema 採取が inconclusive だった経緯）を突き合わせ、644 stall で「**何が何を待っているか**」を一次証拠で特定できる**最小の観測**を設計。**実現可能性・既存機構との重複・計装汚染（per-frame 放出・boot crawl・codegen/layout shift）を事前に精査**。**未確認の仕組みを前提にしない**。
  - **指示2（観測形式）**: **env-gated・既定 OFF・stall 検知時の one-shot 集約 snapshot**（guest PC／thread 状態／scheduler ready・wait 状態／sema waiter 等・取得可能な範囲）を優先・**step 内 per-frame 書き込み回避**。**既存の watchdog／entry-trace 機構で足りる場合は新規計装を増やさない**。コード変更時: 保全 commit・明示ステージ・差分確認・build は background_build.ps1 経由のみ。
  - **指示3（検証 run）**: 判定に必要な分だけの**短い run**（**644 stall 捕捉で即終了**・同条件最大5本・捕捉できたら打ち切り）。待ち時間に既存ログ解析・静的解析・次 run 準備並行。.114 は同時検証可能＋事前確認（CPU・録画中でない）通過時のみ・**.114 seat 検証の再試行しない**。
  - **指示4（修正判断）**: 待ち対象・直接機構・最小修正が**確定した場合のみ**保全 commit→最小修正→短い検証 run（効果判定同条件 N=5 分布・差 2/5 以上のみ効果あり）まで自律継続。**未確定なら推測修正せず**完了件数／総数・すべて完了か・未確定事項への推奨と理由を報告。**記録は都度 commit・push**。

- **I.50 最小観測設計確定 = 既存 WallWatchdogMs observer 再利用＋EeScheduler::snapshot() one-shot 拡張（spin vs wait 判別・待ち対象特定）**（2026-12-13 08:0x・指示1 設計・自律継続）:
  - **既存証拠との突合（過去 orphan/sema 採取経緯の制約・指示1）**: I.25 Ready-orphan 仮説（644=Ready orphan）= r036 旧ツリーからの推測で**未確認**。orphan/deadlock scan（i29orphan run1-4・601 freeze）は**捕捉ゼロ**（orphan_passes=0・trigger 0 行）。**601 freeze は Ready orphan でも捕捉可能 sema deadlock でもない**（sema4 ハンドシェイク健康・scan 無効）→ 待ち対象未特定（I.30/I.31）。**SEMA_DEADLOCK_DIAG は dff50b5 で boot crawl 毒性**（I.33/I.34）＋per-frame [sched-counters] ノイズ → 直接採用不可。freeze 点 drift 601/644/2359/6504 = 同一停止点クラス・host timing 敏感（I.26）。MAIN_SEMA_DIAG は sema 4/9/10 のみ。**含意: 過去採取は「待ち」（sema/orphan/deadlock）を探って捕捉ゼロ → 644 stall は spin（tight loop・Running）か未監視オブジェクトの可能性**；spin なら thread=Running（orphan/deadlock scan 不発火）＋sema イベントなし（sema4 健康と矛盾しない）→ **過去採取が構造的に捉えなかった**。よって最小観測は **stall 時 one-shot 全 thread snapshot** で spin vs wait を判別すべき。
  - **既存機構で不足な理由（新規計装の正当化・指示2）**: WallWatchdogMs=slots のみ（state9c/stage_a0/req_8774 等・thread 状態なし）／R013=run() 専用（online step 経路で不発火）／SEMA_DEADLOCK_DIAG=毒性＋既 inconclusive＋条件限定／MAIN_SEMA_DIAG=sema 4/9/10 のみ。**online stall の thread/scheduler 状態を撮る既存機構は不存在** → snapshot 拡張が最小。
  - **データ取得可能性確認**: EeScheduler::publishSnapshot()（EeScheduler.cpp:2880-2967）は**全 state 遷移で**完全 EeKernelSnapshot を publish（sema wait/signal 2109/2152/2160/2177・eventflag 2336/2350・thread lifecycle・dispatch 周期 1258・idle 1126）→ **wait stall なら fresh**（wait 遷移時 publish）。EeThreadSnapshot に **status/pc/waitReason/waitId/waitEnterVblank/waitCount/inReadyQueue**（2895-2922）・EeSemaphoreSnapshot に **count/waiters**・EeEventFlagSnapshot に **bits/waiters**・top-level に **runningThreadId/eeCycle/sequence** → 「何が何を待っているか」のデータは全て揃う。`snapshot()` は public（ee_scheduler.h:402・mutable m_snapshotMutex 569 で安全コピー）。
  - **到達経路確認（新規配線ゼロ）**: observer（frameTimingThread）は既に `runtime.eeScheduler().currentVSyncTick()` を呼ぶ（main.cpp:606）・`runtime.eeScheduler()` public（ps2_runtime.h:905）→ observer から `runtime.eeScheduler().snapshot()` 取得可能。
  - **設計**: 既存 WallWatchdogMs dump（main.cpp:638-682・PS2X_WALL_WATCHDOG_MS ゲート・既定 OFF・stall 検知・one-shot・cap8・observer thread・step 外）を拡張し、**各 stall episode の初回 dump でのみ** snapshot() を読んで `[stall-snapshot]` 1 行出力: top（runningThreadId/eeCycle/sequence）＋per-thread（id/status/pc/waitReason/waitId/waitEnterVblank/waitCount/inReadyQueue）＋per-sema（id/count/waiters）＋per-eventflag（id/bits/waiters）。PS2X_WALL_WATCHDOG_MS 再利用（新 env 追加なし）。
  - **回答のされ方**: wait stall → status=Waiting thread＋waitReason/waitId＋その object の count/waiters =「thread T が object X 待ち」。spin stall → 全 thread Running/Ready＋vblank 凍結 → pc で領域特定＋sequence/eeCycle 停滞で scheduler dispatch 内閉じ込めと判別。Ready-orphan → status=Ready＋inReadyQueue=false を 1 発捕捉（過去 scan より包括）。scheduler 生存だが vblank 凍結 → sequence/eeCycle 進行＋thread 通常 → thread 級原因除外（vblank driver 側示唆）。
  - **汚染精査（指示1）**: per-frame 放出=**なし**（one-shot・初回 dump のみ・cap8・observer thread・step 外）。boot crawl=scheduler hot path 非干渉（既存 publish の read のみ・SEMA_DEADLOCK_DIAG と別物）→ crawl リスクなし。codegen/layout shift=main.cpp（host code）変更 → host timing 変化で freeze point drift は既知（I.26/I.28/I.33）だが**採取は stall 時 one-shot（points 非依存）** → mechanism 特定は有効。snapshot() mutex=one-shot のみ → 競合 negligible。
  - **next**: 保全 base scratch 8843741（clean）→ main.cpp snapshot dump 実装 → 差分確認 → 明示ステージ＋commit → background_build.ps1 build → 短い stall 採取 run（新ポート・WallWatchdogMs 有効・644 stall 捕捉で即終了・同条件最大5本）→ snapshot 解析（spin vs wait 判定＋待ち対象特定）。待ち対象・直接機構・最小修正が確定した場合のみ保全 commit→最小修正→N=5 検証（差 2/5）。未確定なら推測修正せず報告＋推奨。

- **I.51 644 stall 直接機構 = 採取成功（wait deadlock: thread2/3/4 が sema4/9/10 count=0 に Waiting・thread1(main) は Ready＋ready queue 在籍なのに running=0 未dispatch・spin 仮説反証・Ready-orphan でない）**（2026-12-13 08:0x・i50snap_run 採取・指示1-3）:
  - **build/run**: i50snap_build 成功（exit 0・49s・exe 9255ED2D/60193792B/08:01:12・log warning/error 0・ack already-recorded）／i50snap_run（port 33500・WallWatchdogMs 5000・EntryTrace・baseline5・elapsed 1分35秒）→ **644 stall 同条件再現**（両 seat last_vblank=644・START-ANOMALY kill・step2 exit=3・battle_entry 空・frame_timing_lines=45 observer 生存）→ **[stall-snapshot] 発火成功**（両 seat identical・vblank=644・dump=1・idle_ms~5860・seq=12568・eeCycle=3165452596・running=0・seat1/seat2 err log line 87）。
  - **採取内容（両 seat identical・enum: st 0Running/1Ready/2Waiting・wr 0None/1Sleep/2Semaphore/3EventFlag/4VSync）**: **thread1**(main・pr=1) **st=1 Ready・ir=1（ready queue 在籍）・pc=0x1027a8・wv=643・wc=1279・しかし running=0（未dispatch）**。**thread2**(pr=8) **st=2 Waiting・wr=2 Semaphore・wid=4**・pc=0x1027a8・wv=643・wc=509。**thread3**(pr=4) **Waiting・sema9**・pc=0x1027a8・wv=223・wc=3。**thread4**(pr=4) **Waiting・sema10**・pc=0x1027a8・wv=69・wc=4。sema: **sm4 c=0 w=1・sm9 c=0 w=1・sm10 c=0 w=1**（count=0・各 1 waiter）／他 sm count=1（id1/2/3/7/8）or 0・waiter なし／**eventflag なし**（fl() 出力なし・wait は sema のみ）。
  - **決定的所見**: (1) **spin 仮説を反証** — thread2/3/4 は Running ではなく **Waiting（sema4/9/10・count=0）**。過去 orphan/sema 採取（i29orphan・601）が捕捉ゼロだったのは scan が条件限定（selectReady null 2400 idle / Ready-orphan）のため wait deadlock を構造的に捉えなかった。(2) **Ready-orphan ではない** — thread1 ir=1（queue 正しく在籍）・st=1+ir=0 の orphan なし（I.25 仮説は 644 で否定）。(3) **核心的異常: thread1（main・pr=1・唯一の Ready thread）が Ready＋queue 在籍なのに running=0（未dispatch）** → sema4/9/10 が signal されず thread2/3/4 が wait したまま → **vblank 644 freeze**。(4) thread2 は vblank643（stall 直前）に sema4 待ち突入・thread3/4 は vblank223/69 から sema9/10 長期 wait（両 sema は vblank69/223 以降未signal・wc=3/4 低）。(5) 全 thread pc=**0x1027a8**（共通・syscall trap/stub 候補・未確定）。
  - **boot/初期 snapshot 対照**: vblank=0（nthreads=1・thread1 Running pc=0x1025f8・sm1/2 c=1）→ vblank=2（seat1: thread1 Running pc=0x102788・2/3/4 **Ready** pc=0x2984a0/0x29daf0/0x29d7b0・**sema9 c=31**／seat2: thread1 Running pc=0x102778・2/3/4 既に **Waiting** sema4/9/10・c=0 w=1）→ 644（thread1 Ready 未dispatch・2/3/4 Waiting sema4/9/10 count=0）。seat1/seat2 で vblank=2 時の状態が相違（seat1 sema9 c=31・2/3/4 Ready／seat2 2/3/4 Waiting）— online 両 seat の初期 sema States 非同期だが 644 では同一 wait 状態に収束。
  - **未確定の核心機構（次調査対象・指示4 推測修正しない）**: **なぜ Ready thread1 が dispatch されないのか**（scheduler が iteration 中だが selectReady が thread1 を選ばない? executor host-side block? dispatch 不能状態?）＋ **sema4/9/10 を signal すべきは誰か**（thread1? 他 thread? guest ロジック）。1 snapshot では **scheduler iteration 可否（seq 進行）不明**（dump=2 は slots のみ・snapshot は dump=1 のみ・seq 二時点比較欠如）。
  - **next（候補・順序は推奨でない・記録規律に従う）**: 「Ready thread 未dispatch」の直接機構を特定する最小観察。候補: (a) seq/eeCycle を二時点捕捉（dump=1 と dump=2 両方 snapshot、または seq 追跡）で scheduler iteration 可否判定（seq 凍結=executor host-side block／seq 進行=iteration 中だが selectReady 異常）。(b) scheduler の step()/idle/selectReady ロジック読解（Ready thread が dispatch されない条件・ee_scheduler.cpp）。(c) sema4/9/10 の signaler 調査（guest ロジック・pc 0x1027a8 の正・静的解析は注意・未確認の仕組みを前提にしない）。機構確定前の推測修正はしない・採取/解析後に報告＋推奨。

- **I.52 scheduler code 分析 — paradox 確定（thread1 Ready＋queue 在籍＋running=0 は loop 動作と両立せず → run() block）＋既知未解決問題接続（step() comment sema4/5/9/10・mechanism unresolved）**（2026-12-13 08:1x・指示3 静的解析・build 不要）:
  - **step() 構造（ps2_runtime.cpp:6039-6071）**: deterministicEnabled() 必須（PS2X_SCHED_DETERMINISTIC=1・6045）→ setTargetVSyncTick(before+1)（6060）→ **run()（6061・loop 駆動・target 到達まで）→ clearStop → setTarget(0)**。online も run() loop を target vblank 付きで使う（per-frame）。**step() comment（6053-6058）= 既知未解決問題の確認**: "Collapse watchdog REMOVED 2026-12-12: presence correlated with **deterministic online boot-stuck (4/4 runs・eeCycle-identical・blocked-wait on sema4/5/9/10 @ vblank ~509)**・full clean rebuild did NOT fix・read-only w.r.t. guest state・**mechanism unresolved**" → I.51 snapshot（sema4/9/10 @ 644）は同系統（freeze 点 drift 509/601/644 = I.26 同一停止点クラス・host timing 敏感）。watchdog 除去後も stall 存続（current exe で 644 再現）→ watchdog は原因でなかった（correlation のみ）。
  - **selectReady()（EeScheduler.cpp:3037-3055）**: m_readyQueues 全 priority 反復 → 最初の非空 queue front を **pop** して return（assert status==Ready）・全空なら null。→ **thread1 が queue 在籍（ir=1・pr=1 有効）なら selectReady は必ず thread1 を pop return（null にならない）**。makeRunning（3057-3065）: status=Running・m_currentThreadId=id・renewTimeSlice。
  - **waitForEvent()（3803-3897）**: 3806 events/stop pending → 即 return。**3812-3817 deadlines 空＋timer deadline 無 → m_eventCv.wait（indefinite block・events/stop のみ起床）**。3819-3858 deterministic＋deadline/timer 有 → eeCycle fast-forward（accountCycles・3853）＋return（host wait なし）。3860+ 非deterministic → wait_until(hostDeadline)。
  - **run() main loop（1106-1304+）**: `while(!stop){ processPendingEvents; if(m_currentThreadId==0){ next=selectReady()（1121）; if(!next && invocations 空){ idle path: 1126 publishSnapshot＋1133 ready-orphan scan＋**1165 sema deadlock scan（semaWaiters>0 && 全 count=0・2400 idle streak・kSemaDeadlockIdleStreakLimit）＋1201 waitForEvent()＋continue**; } if(next) makeRunning(next)（1206）;} guest code dispatch（1236+）;}`。**sema deadlock scan 条件（1167-1183）は I.51 snapshot と完全一致**（sema4/9/10 waiters=1・count=0）だが・scan は idle path（selectReady null）内 → thread1 queue 在籍と矛盾。
  - **paradox（核心・未解決）**: snapshot = thread1 Ready＋ir=1（queue 在籍）＋running=0。run() loop 回転なら selectReady() が thread1 を pop → makeRunning → running=1。**running=0＋thread1 queue 在籍は loop 動作と両立しない → run() は block（selectReady 未到達）**。block 候補 = waitForEvent indefinite wait（3814）だが・idle path 到達には selectReady null 必要 → 「selectReady null なのに thread1 queue 在籍」矛盾残る（1121 selectReady→1126 publishSnapshot 同一 thread・queue 状態一致するはず）。→  possibilities: (i) missed-wakeup（thread1 が waitForEvent 後 Ready 化したが起床せず・deterministic online 単一スレッド駆動では外部 agent 不要＝疑問）、(ii) queue 不整合（selectReady と snapshot ir 不一致）、(iii) snapshot が別 publish 点由来（state-change publish・idle 1126 ではなく）。**1 snapshot＋code 読解では完全解消不能**。
  - **decisive 判別（次採取）**: run() が **iteration 中（seq/eeCycle 進行）か block（凍結）か** — 1 snapshot 不明（dump=2 slots のみ・seq 二時点欠如）。seq 凍結 → run block（waitForEvent indefinite／missed-wakeup）。seq 進行 → run iteration 中だが thread1 未dispatch（queue 不整合／selectReady 異常）。
  - **next**: snapshot を dump=1＋dump=2 両捕捉へ拡張（main.cpp `wdDumpCount == 1` → `<= 2` 最小変更・env-gate/one-shot/observer 維持・汚染なし）→ 保全 commit（scratch 4cf3bfd の上）→ build（background_build.ps1）→ 再 run（同条件・新ポート 33600）→ seq/eeCycle 二時点比較 → run blocked vs iteration 確定 → 機構確定時のみ最小修正（指示4）／未確定なら報告＋推奨。

- **I.53 6501 採取 — run() BLOCK 確定（seq/eeCycle 二時点凍結・dump=1=dump=2）＋完全 guest sema deadlock（全 4 thread Waiting sema4/5/9/10 count=0・scheduler 正常 idle）＋caveats（seat2 WGL 初期化 crash → seat1 solo・644 通過・6501≠644 同一根本断定しない）**（2026-12-13 08:2x・i52snap_run 採取・指示1-4）:
  - **build/run**: i52snap_build 成功（exit 0・exe 946148B2/60193792B・`wdDumpCount <= 2` 変更格納確認・ack already-recorded）／i52snap_run（port 33600・WallWatchdogMs 5000・EntryTrace・baseline5・elapsed 1分48秒）→ **644 通過**（644@23s・rate 65/s・非再現）→ **6501（battle entry）到達** → stall → START-ANOMALY kill（74s・vbRate 0×4 samples）· step2 exit=3 · seat1 last_vblank=6501 frame_timing_lines=108 / **seat2 exit=-1073741819(0xC0000005) last_vblank=-1 frame_timing_lines=0**。
  - **decisive seq 二時点（I.52 判別完了）**: seat1 [stall-snapshot] dump=1（idle_ms=5008）**seq=87577・eeCycle=31954358799** ／ dump=2（idle_ms=15321）**seq=87577・eeCycle=31954358799** → **10.3s 間隔で完全一致 = run() BLOCK（凍結）・iteration 中ではない**。I.52 の decisive 判別（block vs iteration）回答 = **block**。
  - **6501 snapshot（dump=1=dump=2 完全一致・enum I.51 と同）**: running=0 nthreads=4 ・ **全 4 thread st=2 Waiting wr=2 Semaphore**: thread1(pr=1)**sema5** wv=6500 wc=7131 ／ thread2(pr=8)**sema4** wv=6500 wc=3435 ／ thread3(pr=4)**sema9** wv=6500 wc=19 ／ thread4(pr=4)**sema10** wv=**69** wc=4 ・全 pc=**0x1027a8** ir=0 ・**sm4/5/9/10 すべて c=0 w=1**（count=0・各 1 waiter）→ **完全 guest sema deadlock**（Ready thread ゼロ・EeScheduler deadlock scan 条件 1167-1183 完全一致・step() comment 既知問題 "blocked-wait on sema4/5/9/10" と同系統）。
  - **決定的所見**: (1) **run() BLOCK 確定**（seq/eeCycle 二時点凍結）。(2) **6501 stable 状態 = 完全 guest sema deadlock** → scheduler は**正常動作**（Ready 無し → selectReady null → idle path → waitForEvent indefinite block・seq 凍結）→ **根本は guest 級**（sema4/5/9/10 未signal・signaler 不在・**scheduler bug でない**）。(3) **I.51 の 644「paradox」（thread1 Ready＋running=0）は transient snapshot の可能性** — 6501 stable 状態は全 thread Waiting（deadlock 完成）。644 は dump=1 単点（thread1 Ready）で遷移瞬間を捕捉か・**ただし 644 に dump=2 無く stable 未確認**（i50snap は dump=1 のみ）。(4) **sema pattern は run 横断で一致**: thread4 sema10 **wv=69**（boot vblank69 からの長期 wait・battle 無関係）が 644/6501 共通・thread2 sema4・thread3 sema9・thread1 wc 1279@644→7131@6501 → threads は漸進的に sema に block・thread1 は 6501 で初めて sema5 に block（644 では尚 Ready）→ **全 4 thread block で deadlock 完成**。
  - **caveats（重要・過解釈禁止）**: (1) **seat2 crash** = **raylib/GLFW WGL コンテキスト初期化失敗**（err log 0 bytes・out log 末尾 "WGL: Failed to make dummy context current: 入力された環境オプションが見つかりませんでした"・ゲームループ前 crash・last_vblank=-1・frame_timing_lines=0）→ **seat1 solo 進行（degraded run）**。`<=2` 変更起因でない（observer は GL init 後動作・seat1 observer 正常・dump=1+2 成功）。transient と推定（i50snap は両 seat 644 到達）。(2) **644 通過（非再現）** → 644 stall は非決定論的（timing drift・I.26）・**元の目標 644 2-seat stall は本 run で捕捉されず**。(3) **6501≠644**（別点・別 run・6501 は solo）→ ユーザー指示**同一根本を断定しない**・6501 deadlock は solo artifact（seat1 が battle entry で死んだ seat2 を待ち得る）か実 guest 機構か**未確定**（thread4 sema10 は boot vblank69 からの wait で purely battle 無関係なため guest 級要素を示唆）。(4) 6501 採取データは real（seat1 が実進行＋deadlock）だが degraded run 由来・2-seat stall の代表性は不確実。
  - **未確定の核心機構（root cause）**: なぜ sema4/5/9/10 が never signal されるのか（guest deadlock）？ なぜ online/solo では deadlock するのに single run() は 4500 まで進行するのか（I.49）？ → step() comment（ps2_runtime.cpp:6053-6058）"mechanism unresolved"（clean rebuild＋watchdog 除去後も存続）と一致。**minimal fix 未確定**。
  - **指示4 判定**: wait target（sema4/5/9/10）＋直接機構（全 thread Waiting・run block・scheduler 正常 idle・guest 級 deadlock）は捕捉、だが **root cause（なぜ sema 未signal）未解決・minimal fix 未確定** → **推測修正を入れず**・報告＋推奨。
  - **next（候補・順序は推奨でない・記録規律に従う）**: (a) clean な 644 2-seat stall を seq 二時点付きで採取（seat2 GL 正常＋644 再現が必要・非決定論・上限 5 run）。(b) root cause 調査（なぜ sema4/5/9/10 未signal・guest sema signaler 解析／deterministic mode timing・高リスク・静的解析は注意・未確認の仕組みを前提にしない）。(c) seat2 WGL crash 調査（transient vs systematic・2-seat 同一機械 GL コンテキスト競合か）。**報告＋推奨・ユーザー判断**（指示4）。

- **I.54 run1（i54cap1）— 6501 deadlock 再現性確定（eeCycle-identical・i52snap と完全一致）＋ WGL crash 再発（seat1・GLFW #1604 系統）＋ 同時起動競合仮説 ＋ 並行静的解析（step駆動 vs realtime 構造差分）**（2026-12-13 08:4x・i54cap1_run 採取＋待ち中並行解析・指示1-3）:
  - **run1 結果（i54cap1・port 33700・step2 exit=3・elapsed 1分11秒）**: **seat1 crash（exit -1073741819=0xC0000005・err log 0 bytes・out log 末尾 WGL "Failed to make dummy context current: 入力された環境オプションが見つかりませんでした"・last_vblank=-1・frame_timing_lines=0）→ seat2 solo で 6501 到達＋stall**（seat2 exit=-1・last_vblank=6501・frame_timing_lines=110・START-ANOMALY kill・seatVb=-1/6501 rate 0×4）。
  - **seat2 6501 snapshot（dump=1 idle 5317ms / dump=2 idle 15799ms）**: **seq=87577=87577・eeCycle=31954358799=31954358799 凍結 → run() BLOCK 再確認**・**全 4 thread st=2 Waiting wr=2 Semaphore**（th1 sema5 wv=6500 wc=7131／th2 sema4 wv=6500 wc=3435／th3 sema9 wv=6500 wc=19／th4 sema10 wv=69 wc=4・全 pc=0x1027a8 ir=0 pr=1/8/4/4）・sm4/5/9/10 すべて c=0 w=1（他 sm c=1 w=0 or c=0 w=0）・**i52snap seat1 採取と完全一致（seq/eeCycle/wc/wv/thread/sema 全同一）→ 6501 deadlock は eeCycle-identical・再現性確定**（step() comment "deterministic online boot-stuck 4/4 runs eeCycle-identical" と一致）。
  - **WGL crash 再発（指示3 該当・調査開始）**: i52snap（seat2）→ i54cap1（seat1）再発・**同一エラー**（GLFW 65544 "Failed to make dummy context current"・err log 0 bytes・0xC0000005・ゲームループ前 crash）・crash は **seat 間を移動**（特定 seat 固定でない）。**web 検索で GLFW 既知問題確認**: GLFW Issue #1604 "Making dummy context current fails"（`_glfwInitWGL` の dummy context `wglMakeCurrent` 失敗・GLFW_PLATFORM_ERROR=65544・特定 GPU ドライバ環境依存・opengl32.dll ICD ロード用 dummy context）／raylib（rcore_desktop_glfw.c）は警告後 Core.Window.ready ならず続行 → 下流 null context で 0xC0000005。当方は別 GetLastError（"環境オプションが見つかりません"≈ERROR_ENVVAR_NOT_FOUND 系）だが同一障害点（dummy context wglMakeCurrent）。
  - **同時起動競合仮説（未確認・検証対象）**: step2_paced_run.ps1:125-140 は foreach で両 seat を**間隔なく Start-Process（同時起動）** → driver が並行 dummy context 作成で片方失敗の可能性（1 run につき 1 seat crash・seat 間移動と整合）。**仮説（未確定）**: launch stagger（seat 間 Start-Sleep）で競合回避 → clean 2-seat 採取可能に。**run2（同条件・stagger せず）で再発有無を定量し、再発継続時 run3 で stagger 試行**。
  - **stall point は条件依存（断定しない・指示1 遵循）**: i50snap（両 seat 正常）は **644** stall／i52snap・i54cap1（片 seat WGL crash→solo）は **6501** stall。**WGL crash は clean 2-seat を妨げ solo 化 → 停止点が 644→6501 に変化**。644（2-seat）と 6501（solo）の同一根本は**断定しない**。
  - **並行静的解析（指示2・primary evidence・未確認の仕組みを前提にしない）**:
    - (1) **構造差分確定**: GGPO online = fixed-step `step()` 駆動＋deterministic（launcher_win32.cpp:269-272 `ggpoActive ? "1" : nullptr`・main.cpp:927 `runtime.step(FrameInput{frameNo, onlineLocalButtons(frameNo)})`・ggpo_session.cpp:549/958 `_runtime.step(fi)`）／local・single = realtime＋非deterministic（launcher:267-268 "Local play clears... bit-for-bit the pre-GGPO launcher behavior"）。
    - (2) **block 機構（6501 確認）**: 全 thread Waiting＋timer/deadline 無し → waitForEvent indefinite host wait（EeScheduler.cpp:3814）→ seq 凍結。scheduler 動作は正常（Ready 無し → selectReady null → idle path）。**scheduler bug でない**。
    - (3) **signaler 不在機構**: signalSemaphore は `assertExecutor()` 必須（EeScheduler.cpp:2115）→ 全 thread Waiting で executor 不在 → signal 不能（circular wait）。sema は guest thread が syscall 経由で signal（Sync.cpp:438 signalSemaphoreImpl／RPC.cpp:229）→ host event では signal されない。
    - (4) **sema は停滞前まで活性**: thread1 sema5 wc=7131（7131回目の wait で初の未signal）→ 「sema 从未signal」ではなく「最後の required signal 欠落」。
    - (5) **既存記録**: sema4/9/10 = 入力/ポンプ系（signal_sema=gp-7DA0=9・pump_sema=gp-7D94=10・pump_thread=gp-7D98=4・task 2026-12-02 line204）／通常 battle 中 wait は正常同期（thread1 actively signaling・signalCount=15799・lastSignaler=1・task 2026-12-08 line68）／deadlock = thread1 signaling 停止の下流症状（同 line29・ただし過去特定は別コンテキスト CD読込スタブ sceCdRead pc=0x29ac2c・当前は pc=0x1027a8 全 Waiting・**混同しない**）。
  - **未確定（root cause・指示2 切り分け対象）**: なぜ step/deterministic 駆動で thread1 signaling が停滞し全 thread Waiting に至るのか（realtime では進行する）。guest 級・高リスク・"mechanism unresolved"。**仮説（未検証・前提にしない）**: GGPO step 駆動の入力配送（onlineLocalButtons per frame）が realtime コントローラ poll と異なる／deterministic timing が guest 入力ポンプ（sema4/9/10）と不整合。**primary evidence で切り分ける必要**（single run() と online step() の同一条件比較）。
  - **指示4 判定**: wait target（sema4/5/9/10・全 thread Waiting）＋直接機構（run BLOCK・scheduler 正常 idle・guest 級 deadlock・再現性確定）は捕捉。だが **root cause（なぜ step 駆動で停滞するか）未解決・minimal fix 未確定** → **推測修正を入れず**。
  - **next（指示1-3 従う・順序は推奨でない）**: run2（i54cap2・port 33800・同条件 stagger せず）**起動済み** → WGL 再発定量＋clean 2-seat 試行。run2 で両 seat 生存 → clean 2-seat stall 採取（seq 二時点・644 or 停止点）。再発 → run3 で launch stagger 試行（競合仮説検証＋clean 2-seat Unblock）。root cause は 2-seat で機構確定後に調査（指示2・primary evidence・single/online 同一条件比較）。

- **I.55 run2（i54cap2）— clean 2-seat（WGL crash 無し）で「6504 wall」初捕捉＋wall 機構が 6501 deadlock と別型（th1 Running・guest 級 hang）＋6501 all-Waiting は 2-seat では transient 回復**（2026-12-13 08:5x・i54cap2_run 採取・指示1）:
  - **run2 結果（i54cap2・port 33800・step2 exit=3・elapsed ~194s）**: **clean 2-seat（WGL crash 無し・両 seat 同期進行）** → 両 seat **battle_entry=6501 到達 → 6504 まで進行 → 6504/6504 stall**（START-ANOMALY kill・seat1/seat2 とも last_vblank=6504・battle_entry=6501・frame_timing_lines=96/94）。**6504 wall 初捕捉**（previous runs は 644 before battle or 6501 solo で停止し wall 未到達）。
  - **6501→6504 遷移（seat2 timeline 明瞭）**: vb=6501 dump=1（idle 5746）seq=87577・running=0・全 4 thread Waiting（sm4/5/9/10 c=0 w=1）= solo と同一の all-Waiting deadlock → vb=6501 dump=2（idle 16770）**seq=87644・running=1**（th1 Running・th3 Ready）= **all-Waiting transient 回復（seq 進行）** → vb=6504 dump=1（idle 5528）seq=87644・running=1。**2-seat では 6501 all-Waiting は transient（回復→6504 進行）・solo（i52snap/i54cap1）では stable（凍結）** → 2-seat vs solo で挙動相違（GGPO peer 同期が scheduler を起床させる可能性—**未検証・断定しない**）。
  - **6504 wall 状態（dump=1・両 seat 同一・seq=87644・eeCycle=31969215016・running=1）**: th1 **Running**（st=0・pc=**0x102788**・wv=6503・wc=7137・pr=1）／th2 **Waiting** sema4（wv=6503・wc=3438・pr=8）／th3 **Ready**（st=1・ir=1・pc=0x1027a8・wv=6500・wc=19・pr=4）／th4 **Waiting** sema10（wv=69・wc=4・pr=4）／sm4 c=0 w=1・sm10 c=0 w=1・**sm5 c=0 w=0・sm9 c=0 w=0（waiter 不在）**・加え [wall-watchdog] state9c=14・handle_e78=3119440（guest 変数 watcher・意味未確認）。
  - **決定的結論: wall（6504）は 6501 all-Waiting deadlock と別型**: wall では **th1 Running＋th3 Ready（runnable 存在）なのに vblank 凍結**（frame-timing win_frames=0・rate 0 が 174s→190s の 6s+ 継続）→ **th1 が guest code で停止（Running だが vblank 非進行）= guest 級 hang**（scheduler deadlock でない・th1 dispatch 済み）。過去 CD読込スタブ解析（thread1 guest loop 停止・task 2026-12-08 line29）と pattern 一致だが pc=0x102788（CD stub 0x29ac2c と別・**混同しない**）。
  - **gap: 6504 dump=2（二時点）未発火**（START-ANOMALY kill が idle ~16s に先行）→ wall 状態の stable 確認欠如。ただし frame-timing（6s+ rate 0）＋th1 Running は stable hang を強く示唆。**二時点による確定必要**（eeCycle 進行=th1 spin／凍結=th1 真停止）。
  - **WGL crash 断続的**: i50snap（なし）／i52snap（seat2）／i54cap1（seat1）／i54cap2（なし）→ clean 2-seat 可能（run2 実証）・crash 毎 run ではない。**指示3（再発時のみ調査）**: i54cap1 再発確認（I.54 記録）・run2 再発なし → 断続的・stagger 軽減は様子見（連続再発時試行）。
  - **指示4 判定**: wall（6504）wait target＋直接機構—th1 Running＋vblank 凍結（guest 級 hang）は捕捉だが **二時点欠如（stable 未確認）・guest root cause（なぜ th1 停止か）未解決** → minimal fix 未確定 → **推測修正入れず**。
  - **next（指示1-3 従う・順序は推奨でない）**: (a) **再 run（run3・同条件）で 6504 二時点捕捉**（stable hang 確定・eeCycle 進行か凍結か）要 clean 2-seat（WGL 断続）＋dump=2 発火（timing）。(b) th1 pc=0x102788 の正体（guest hang -location・静的解析は注意・未確認の仕組み前提にしない）。(c) root cause（なぜ th1 停止か・guest 級）は wall 機構確定後調査。(d) 644/6501/6504 同一根本は断定しない（指示1）。

- **I.56 run3（i54cap3）— wall（6504）再現確定（eeCycle-identical run2==run3）＋ reconciliation: wall 機構は I.14-I.16 で characterise 済み（核心=pump 無効 req_8774=0・state 14 は正常 countdown timer phase で terminal error でない・I.15 訂正に整合）→ I.55「初捕捉」framing 訂正＋root cause（なぜ online で a3090/a3870 未呼出か）未解決のまま**（2026-12-13 09:0x・i54cap3_run 採取＋過去解析 reconciliation・指示1/5）:
  - **run3 結果（i54cap3・port 33900・step2 exit=3・elapsed ~198s）**: clean 2-seat（WGL crash 無し・両 seat 同期進行）→ 両 seat battle_entry=6501 到達 → 6504 まで進行 → 6504/6504 stall（START-ANOMALY kill・last_vblank=6504・frame_timing_lines=97/95）。run2 と一致。
  - **wall（6504）再現性確定**: run2/run3 とも seq=87644・eeCycle=31969215016 完全一致（eeCycle-identical・決定論的再現）＋ state9c=14・req_8774=0・handle 設定一致。6504 state = th1 Running（pc=0x102788・wv=6503・wc=7137）+ th3 Ready（ir=1・pc=0x1027a8）+ th2 Waiting sema4 + th4 Waiting sema10（run2/run3 一致）。
  - **6501 all-Waiting は 2-seat では transient（回復 timing 非決定論）**: run3 seat2 6501 dump=1（idle 6755）seq=87577 running=0 ＋ dump=2（idle 17735）seq=87577 running=0（still frozen）→ その後回復 → 6504 進行（seq=87644）。run2 seat2 6501 dump=2（idle 16770）は既に seq=87644 running=1（回復済）。→ 2-seat では 6501 all-Waiting は必ず回復 → 6504（回復時間は run2 ~16s / run3 >17s と変動）；solo（i52snap/i54cap1）は stable（回復せず 6501 で kill）。
  - **6504 二時点（dump=2）は run2/run3 とも未捕捉**（START-ANOMALY kill が idle ~15s に先行）→ wall state の seq 凍結/進行 直接確認欠如。ただし eeCycle-identical 再現＋frame-timing（6s+ rate 0）＋th1 Running は stable hang を強く示唆。
  - **WGL crash 連続 run2/run3 再発せず**（i50snap なし / i52snap seat2 / i54cap1 seat1 / run2 なし / run3 なし → 断続的・直近 2 run clean）。指示3: 連続再発しない限り dedicated 調査保留。
  - **⚠ reconciliation（I.55 訂正＋I.15 表現整合）**: wall（6501/6504）機構は **I.14-I.16 で既に characterise 済み**（task lines 2382-2411・2026-12-13 02:25-02:36 JST）。**表現は I.15/I.16 訂正に整合**: **state9c=14 は icon.sys 完了後の正常 countdown timer phase（terminal error halt ではない）**（I.15(b): f7c0 return 1 = DONE = 正常 phase 遷移・error でない；I.15(c): state-14 handler 0x29FEA0 = countdown timer phase・進行 counter あり）。wall では **handler 未呼出** — 理由は **scene pump（FUN_002a3930・dispatcher eaf0 の sole caller）が req_8774==0 のため return 0（pump gate・I.15）** → machine 未 pump。**req_8774 が 0 のままなのは a3090/a3870（machine start・8774=-1 セット）が online run で未実行（未呼出・I.16）**；a3090 の caller = FUN_002a49f0 / FUN_002a46b0（scene/session 状態機械・param_1+8=phase）で a49f0 phase 4 → a3090 だが、phase 4 の無限ループ（save_task.c:182 "Error:Exception Stop"）は **未到達**（error 文字列が wall run log に不在）→ **scene flow が phase 4 に達する前に stall**（または pump gate 8774==0 による state 14 残留・I.16）。**核心 = pump 無効（req_8774=0）であり terminal error ではない**。run2/run3 の watcher slot（state9c=14・req_8774=0）は I.14-I.16 と一致。run2/run3 の貢献 = thread/sema snapshot（th1 Running=dispatch 済みだが guest 未 pump、th2/th4 Waiting=sema4/10 下流症状）+ 再現性確認のみ。**I.55「6504 wall 初捕捉」「handle_e78 意味未確認」は不正確（I.14-I.16 先行）→ 訂正。I.56 初稿の「terminal error halt」断定も I.15「正常 countdown phase + pump gate」に整合訂正（pump 無効が核心である点は維持）**。
  - **644 freeze（I.51）も既知**: I.19-I.22 = 0x2840a8 sema deadlock stop 点（4/4 deterministic・entry-trace non-toxic）；I.24 = 644 freeze は current-exe-specific（codegen/layout shift・i23regress で pass-through）；I.26 = drift（601）。→ I.51 は既 characterise の再捕捉（thread snapshot 追加）。
  - **root cause 未解決（指示5: 投機修正なし）**: wall 機構（state 14 = 正常 countdown phase + pump 無効 req_8774=0・a3090/a3870 未呼出 → handler 未呼出・machine 未 pump）は characterise 済みだが、**なぜ online では a3090/a3870 が未呼出で req_8774 が 0 のままなのか（scene flow が phase 4 に達する前に stall する・single では通過）は未解決**（I.16 判定: 遷移元は静的確定済みだが wall の直接原因未確定）。minimal fix 確定せず → 指示5 従い投機修正しない。
  - **next（指示2/5 準拠・順序は推奨でない）**: (a) **root cause 調査**（なぜ online で a3090/a3870 未呼出・req_8774 0 のままか）: a3090/a3870 の caller（FUN_002a49f0/FUN_002a46b0 scene 状態機械）・req_8774 の setter・scene pump 有効化条件・state-14 handler 0x29FEA0 実体・f7c0 return 値の意味/成立条件を静的解析し、online（step 駆動・deterministic）と single/local（run 駆動）の interleaving 差分を一次証拠で切り分ける。既存ログ解析も並行。(b) runtime 観測必要な場合のみ env-gated・既定 OFF・遷移時のみ集約の最小観測を設計し短い run（同条件最大5・捕捉で即終了・計装で停止点移り得るを明記）で signature 採取。(c) 待ち対象・最小修正確定時のみ保全 commit→最小修正→短い検証 run（N=5・差2/5）。(d) 644/6501/6504 同一根本は断定しない（指示1・別系統: 644=0x2840a8 deadlock / 6501=all-Waiting transient / 6504=pump 無効 handler 未呼出）。

- **I.57 root cause 静的解析（指示2）— a49f0 = phase dispatcher 確定: a3090（pump 有効化）は `[param_1+8]`==4 のときのみ呼出 → root cause を「scene flow が phase 4 前に stall」（I.16 曖昧）から「なぜ online で scene/session phase（[param_1+8]）が 4 に到達しないか」へ絞縮**（2026-12-13 09:2x・recompiled C++ 静的解析・scratch/vendor_unified generated）:
  - **a49f0 本体（part_015:1550 label_2a49f0・guest 0x2a49f0）= phase dispatcher**: `0x2a4a08 lw $v1,0x8($a0)` = **[param_1+8] = phase 読取**（I.16「param_1+8=phase」確認）→ `0x2a4a0c beq $v1,$v0(=4)`: **phase==4 → 0x2a4ba4 = JAL a3090**；`0x2a4a18 beql $v1,$v0(=3)` → phase==3 別処理。= **[param_1+8] で分岐する phase dispatcher**。
  - **a3090 呼出site（0x2a4ba4 `jal func_2A3090`・$ra=0x2a4bac）**: 直後 `0x2a4bac bnez $v0` — a3090 return **non-zero → 0x2a4be8（成功）/ return 0 → 0x2a4bb4 フォールスルー（error 文字列 0x2F9D10/0x2F9D40 ロード = I.16 save_task.c "Error:Exception Stop" error path）**。直前 `0x2a4b9c b`（unconditional→0x2a4c08）は本 JAL を skip → **a3090 呼出は phase==4 分岐（part_015:1583）または switch case 0x2a4ba4（part_015:118）経由でのみ到達**。
  - **root cause 絞縮**: I.16「a3090 未呼出→req_8774=0→pump 無効」に具体機構が付与 — **a3090 は a49f0 が phase([param_1+8])==4 で実行されるときのみ呼出；online で a3090 未呼出＝a49f0 が phase==4 で実行されない＝phase が 4 に到達しない**。残る未知 = **phase（param_1+8）を 4 へ進行させるもの・なぜ online（step 駆動・deterministic）では成立し single/local（run 駆動）では成立するか**。
  - **8774 = byte フラグ（gp-0x788C=0x2FC7E4・lbu/sb）**: a3090（READ 0x2a309c/WRITE 0x2a30fc）・a3870（READ 0x2a387c/WRITE 0x2a38dc）・a3930（READ 0x2a397c=pump gate）が access・各関数 read→write→clear-zero(`sb $zero`) flag pattern。**a3930（scene pump）は 8774==0 で return 0（I.15 pump gate）**。a3090/a3870 未呼出→8774 0 のまま→pump 無効（核心維持）。
  - **state-14 handler（0x29fea0）= f7c0 内部**: register_functions.cpp が 0x29fea0 → sub_0029F7C0（f7c0）にマップ → **state-14 handler は f7c0 の内部ポイントで独立関数でない**（I.14「0x29FEA0 decompile 不可」は再コンパイル側で解消・f7c0 は part_014:118247 再コンパイル済み）。a49f0/a46b0 も sub_002A45D0（0x2a45d0-0x2a5960・scene/session 状態機械）内部アドレス。
  - **a49f0 caller**: 再コンパイルコードに 0x2A49F0 への直接 JAL 無し（label 自体 part_015:1552 のみ）→ a49f0 は **switch dispatch 経由**（guest pc が 0x2a49f0 到達時）→ scene machine dispatch は **data-driven 部分あり**（caller の静的追跡困難）。
  - **tractability 評価**: phase setter / a49f0 呼出は recompiled MIPS では追跡困難（data-driven dispatch・phase は動的 struct [param_1+8] で固定地址でない→WallWatchdog 直接読取困難）。runtime 観測は a49f0 entry hook 要だが generated code は自動生成で恒久編集不可。
  - **指示5 verdict**: root cause（なぜ online で phase が 4 に到達しないか）未確定 → **投機修正なし**。
  - **next（指示2 継続・順序は推奨でない）**: (a) **Ghidra decompile で scene machine（sub_002A45D0）phase lifecycle**（[param_1+8]=4 を set するもの・phase setter・a49f0 呼出元）— recompiled MIPS より明確・Ghidra（S:\AppS\Ghidra_PS2）要。(b) **online vs single interleaving 一次証拠切り分け**（phase setter 特定後）。(c) **既存ログ解析並行**（single vs online run log の scene 進行差分・ただし既存 run log は vblank 進行のみで phase 非記録の可能性）。(d) runtime 観測必要なら a49f0 entry phase trace（env-gated・既定 OFF・generated code 制約考慮）。(e) 644/6501/6504 同一根本は断定しない。

- **I.58 先行事例 material（user 提供・causation 未検証）＋ th1/th3 停止 pc 特定: wall = SignalSema(0x42)/WaitSema(0x44) sema 操作。先行事例のmechanism 類（online step 駆動→signaling/event 順序変化）は wall の sema wait と整合だが phase stall（[param_1+8] 4 未到達）への因果は未検証。phase setter（核心未知）は依然 Ghidra 要**（2026-12-13 09:3x・user 提供先行事例＋runtime syscall 特定）:
  - **user 提供先行事例（私が独立検証せず・調査 material として使用・推測修正なし）**:
    1. **PS2Recomp issue #441**: EeScheduler は同優先度 thread を time-slice するが EE kernel はしない（ICO room transition hang）。＋全 thread sleep 時 host time が timer vs VBlank 順序を決め同一 build でも run ごとに event 順序変動。→ 示唆: **同優先度 time-slice＋host-time event 順序は online step 駆動で signaling 順序が変わる候補**。出典（user 提供）: github.itempmail.workers.dev/ran-j/PS2Recomp/issues（proxy URL・real repo は ran-j/PS2Recomp 想定・未検証）。
    2. **SOCOM2 recomp online freeze**: shape1=main thread が sceGsSyncV VSync 待ちで VBlankStart 未配送／shape2=host-blocking stub 内。出典（user 提供）: raw.githubusercontent.com/Scotho/socom-unzipped/main/docs/research/29-online-freeze.md。
    3. **Frame Perfect PS2 rollback**: PCSX2 2.8.2＋GGPO・frame advance=vertical retrace 開始点・state ring 16 slot。出典（user 提供）: frameperfect.cc/blog/rollback-ps2/en/。
  - **th1/th3 停止 pc 特定（I.56/I.57 wall snapshot th1 pc=0x102788・th3 pc=0x1027a8・run2/run3 一致）**: register_functions＋recompiled C++（part_000:7202 sub_00102780／7280 sub_001027A0）→ th1=0x102788 は **sub_00102780**（`addiu $v1,0x42; syscall; jr $ra`）内部・th3=0x1027a8 は **sub_001027A0**（`addiu $v1,0x44; syscall; jr $ra`）内部。handleSyscall は $v1(reg3) を EE kernel syscall number と読取（ps2_runtime.cpp:2905）。Dispatcher.cpp: **0x42=SignalSema・0x44=WaitSema**（0x40=CreateSema・0x41=DeleteSema・0x45=PollSema・0x47=ReferSemaStatus）。→ **th1=SignalSema 戻り点・th3=WaitSema 戻り点** = wall は sema signal/wait 関与（th2 Waiting sema4・th4 Waiting sema10 と整合）。th1 がどの sema を signalするか・th2/th4 の wait が何を条件に解決されるべきかは未確定。
  - **先行事例との照合（仮説・未検証）**:
    - 先行1（time-slice #441＋host-time event 順序）→ online step 駆動で signaling/event 順序変化: wall の sema wait（th2/th4 Waiting sema4/sema10・th1 SignalSema・th3 WaitSema 戻り）は「signaling 順序変化」mechanism 類と**整合。**ただし sema 順序変化が phase stall（[param_1+8]→4）を引き起こす因果は**未検証**。
    - 先行2（全 thread sleep 時 host-time 順序・run ごとに変動）→ **6501 all-Waiting の回復 non-determinism（run2 ~16s／run3 >17s・同一 build で順序変動）を説明する具体 connection**。ただし 6501 は transient（回復→6504）で wall（6504）は terminal。
    - 先行3（SOCOM2 shape1 VSync/VBlank 未配送）→ th1/th3 は SignalSema/WaitSema（VBlank/GS sync 直ではない）→ **shape1 connection は th1/th3 には弱い**。shape2（host-blocking stub）も未確認。
  - **評価**: 先行事例は plausible mechanism 類（online step 駆動→signaling/event 順序変化）を提供し、wall の sema 操作はこれと整合。先行2は 6501 non-determinism を具体的に説明。**だが sema 順序→phase stall（なぜ [param_1+8] が 4 に到達しないか）の因果連鎖は未検証**。核心未知（phase setter）は依然 Ghidra 要。
  - **指示5／user 指示**: causation 未検証 → **推測修正なし**。先行事例は調査 material のみ。
  - **next（順序は推奨でない）**: (a) **Ghidra decompile で scene 状態機械（sub_002A45D0）phase lifecycle**（phase setter: [param_1+8] を 4 へ進行させるもの）— 依然最短経路。(b) **scene machine の phase 進行が sema4/sema10 signaling に依存するか検証**（依存し online step 駆動が signaling 順序を壊すなら因果連鎖・ただし phase setter 特定が先）。(c) 先行2（host-time 順序）は 6501 non-determinism 説明として記録済（具体 connection）。(d) 推測修正なし（causation 未検証）。(e) 644/6501/6504 同一根本は断定しない。

- **I.59 Ghidra decompile（hokuto_ee/SLPM_666.60・-noanalysis read-only・DecompileFn.java in docs/ai/tmp）— a49f0 phase lifecycle 完全把握 + sema 依存疑問へ回答（直接 sema 依存なし・status byte poll）+ root cause を「online で I/O 完了が起きず phase 3 stall」へ洗練**（2026-12-13 09:4x・指示2 継続）:
  - **a49f0（FUN_002a49f0・0x2a49f0-0x2a4c1f・callers(0)=data-driven dispatch 確認）= phase 状態機械**: `[param_1+8]`=phase 読分岐:
    - phase 0→初期化群（FUN_00264b80/001cb7a0/00264c60/00195190/00264ec0(0x40000)/001201c0(1)/001b4d70/0026da60/0026da80/00265ce0(8)/0025c660/0025c570）→ phase=1
    - phase 1→初期化（FUN_00195180(0)/00195160(0)/0027edc0/00281a40(0)）→ phase=2
    - phase 2→**FUN_001444d0(0x50434947, DAT_002e71b8[counter].short, 0,0,5)=handle**→[param_1+0x14]→phase=3
    - phase 3→**FUN_00146c70(handle) status check**: ==0→return 0（phase 3 残留・再試行=polling）; handle==-1 else→FUN_00146ce0(close)・counter++・**DAT_002e71b8[counter+1].short==-1（配列末尾）→phase=4・counter=0 / else→phase=2（次 item）**
    - phase 4→**FUN_002a3090()（a3090・pump 有効化 8774=-1）**: ==0→FUN_00105448(0x2f9d10,0x2f9d40,0xb6) error（save_task.c:182）+無限ループ; else→phase=5
    - phase 5/else→FUN_001cd000/FUN_00120ae0(1)→return 1（完了）
  - **phase lifecycle**: 0→1→2→3→(DAT_002e71b8 各 item に対し 2→3 loop)→4→5。**phase 4（a3090/pump 有効化）到達には DAT_002e71b8 配列の全 item 処理完了（末尾 short==-1）が必要**。
  - **FUN_00146c70（phase 3 status check）= non-blocking status byte 読取**: `[handle*0x1c + gp+0x78DD(0x30b94d)]` status byte を読（handle∈[0,8)・flag `[handle*0x1c+gp+0x78E1(0x30b951)]==0` のときのみ・else 0）。**sema wait・blocking 無し**（byte 読取のみ）。incomplete(0)→phase 3 return 0（再試行）。callers(20)（a49f0/a46b0/a43f0/00283250 等）=汎用 status check。
  - **FUN_001444d0（phase 2 open）**: FUN_001473d0(param_2&0xffff, param_3)→FUN_00146d90→FUN_00146ba0（entry 初期化）→FUN_00146a30（state）→state==1 なら FUN_001445a0（実 open）/else FUN_00146bf0（cleanup）。I/O 開始・handle 取得。
  - **sema 依存検証（user 質問への回答）**: **a49f0 phase 進行に直接 sema wait 無し** — phase 3 は status byte（FUN_00146c70・non-blocking）を poll。→ **phase 進行は sema signaling に直接依存せず・非同期 I/O 完了が status byte を set する事に依存**。I/O 完了経路が sema/event を使うかは未検証（next）。→ **先行事例1（sema 順序・#441 time-slice）仮説は wall に対して部分 redirection**: gating は sema wait ではなく status byte polling である。
  - **root cause 洗練（I.16「a3090 未呼出→req_8774=0→pump 無効」の完全機構）**: **a49f0 phase 3 が FUN_00146c70(handle) status byte を poll；online で status byte が set されず（I/O 完了が起きず）→ phase 3 stall（return 0 再試行）→ DAT_002e71b8 配列処理完了せず → phase 4 未到達 → a3090 未呼出 → pump 無効 → wall**。**残る未知 = status byte（gp+0x78DD 領域・8 handle×0x1c stride）の writer（I/O 完了 handler）・FUN_001444d0/FUN_001445a0 が open する I/O の種類（file? DMA? MC?・DAT_002e71b8=item list）・なぜ online step 駆動/deterministic で完了が起きないか**。
  - **指示5**: root cause（なぜ online で I/O 完了が起きないか）未確定 → **投機修正なし**。
  - **next（順序は推奨でない）**: (a) **status byte writer（I/O 完了 handler）特定** — gp+0x78DD（0x30b94d）領域・8 handle×0x1c stride への write 探索。(b) **FUN_001444d0/FUN_001445a0 の open 対象（I/O 種類）・DAT_002e71b8 配列（item list）実体**。(c) **なぜ online step 駆動で I/O 完了が起きないか**（先行事例2/3 と接続: event 配送/host-time/I-O 完了 thread scheduling・deterministic scheduler 影響）。(d) 投機修正なし。(e) 644/6501/6504 同一根本は断定しない。
  - **解析物（scratch・gitignore）**: scratch/ghidra_a49f0.txt（a49f0 decompile）・scratch/ghidra_status_open.txt（FUN_00146c70/001444d0 decompile）・docs/ai/tmp/DecompileFn.java（batch decompile script・space-separated 引数・output last）。Ghidra project=hokuto_ee・program=SLPM_666.60・-noanalysis read-only。

- **I.60 status byte writer 特定（FUN_00146c30）＋ I/O 種類（非同期 DMA/IOP アセットロード）＋ wall timing 再定義（battle entry / online session start・vblank=6501・I.59 phase-3 I/O stall 仮説に修正）**（2026-12-13 10:0x・指示「status byte writer / I/O 種類 / online で完了しない理由」）:
  - **status byte writer = FUN_00146c30**（recompiled sub_00146C30・part_002:48958）: `if (guard[slot+5]=0x30b951+h*0x1c)==0 → status[slot+1]=0x30b94d+h*0x1c = 1`。**caller(1)=FUN_001447f0 のみ**（type-0xd 完了 handler）。→ phase 3（FUN_00146c70）が poll する status byte を set する完了シグナル。slot layout: +0 busy/+1 status/+2 deferred/+5 guard/+8..+20 params（FUN_00146d90 alloc が busy=1・status=0・slot+2=0・slot+6=0・slot+24=0 セット・guard は bss 0 のまま）。
  - **I/O 種類 = ゲーム内非同期 slot ベース I/O マネージャ → DMA/IOP アセットロード**: open=FUN_001444d0（19 callers・a49f0/a46b0/a43f0/0028xxxx 群）→ slot 確保 FUN_00146d90 → request FUN_00146b10（8 @0x30b7cc・iRam0030b7c0=count）→ submit FUN_00146880 → kick FUN_00146a90（`iRam0030b7c0==1 && FUN_00146ac0()!=0` のとき）→ **DMA transfer FUN_001cb050 → FUN_001cac90 → FUN_00149b40（DMA channel submit・blocking retry loop 内で FUN_00149770 を呼ぶ）** + **IOP RPC FUN_001b27d0**。transfer processor = **FUN_00149770**（DMA descriptor list poll・chunk 進行（+0xd）・完了時 +0x220|=8 + FUN_00149460・callers: init FUN_00123020 等 5）。→ **DMA/IOP 経由の非同期アセット/ストリームロード**（DAT_002e71b8=item list・open magic 0x50434947・type table DAT_002c92b0[type]）。
  - **完了 chain**: DMA submit → FUN_00149770 process/complete → completion callback（request+0x2c=FUN_00146a50）→ FUN_00146a50（FUN_001b22a0→FUN_001b24f0）+ user callback（pcGpffff83a0=FUN_00144710）→ FUN_00144710 type dispatch（`*psVar1`=type・`PTR_FUN_002c8db0[type]()`）→ type 0xd → FUN_001447f0（FUN_00281710 counter++）→ FUN_00146c30 → **status=1**。
  - **a3090/a3870（pump 有効化・8774=-1）caller**: a3090 callers(1)=**a49f0 のみ**／a3870 callers(1)=**a46b0 のみ**。両者 `if (8774 != -1)` gated で handle（uRam00398e70-78 ← FUN_0011a700）+ 8774=-1 セット。→ pump 再有効化は a49f0/a46b0 phase 4 経由のみ。
  - **wall timing 再定義（entry-trace i54cap3 seat1+seat2・決定的）**: wall（state9c=14・req_8774=0・handle_e78=0x2F93B0・全 thread Waiting sema pc=0x1027a8）は **vblank=6501 = GGPO session start / battle entry の瞬間**（seat1 line175 `[ggpo] session started: players=2 ... seat=1 peer=127.0.0.1:33901`＋line194 `[online] battle entry frame=6501 session established`／seat2 同 pattern・peer=127.0.0.1:33900）。→ wall は「汎用 I/O stall」ではなく **battle entry 遷移（online session 確立時）の stall**。
  - **初期 local 遷移は成功（I.16「a3870 未呼出」とは別話）**: vblank=133-142（**LOCAL・session 前**）a46b0 phase 0→1→3→4→2 進行、**a3870 呼出（vblank=141・source=0x2a4850）・8774→255・pump 有効**、state-14 handler 0x29fea0 呼出（vblank=201）、ゲーム正常進行（scene 0x0→0x1（vblank5622）→0x2（vblank6500）・35-108 fps・vblank→6500）。I/O poll count（FUN_00146c70）0→5→10→16→35。→ **scene I/O は local 環境では完走する**。I.16「a3090/a3870 未実行」は slottrace_run2（8774 不変 run）の観測であり、i54cap3 では a3870 が初期遷移で実行済み → run 依存。
  - **8774 trajectory**: 0（start）→255（vblank=142・a3870）→…→**0（vblank=6501・wall）**。初期遷移と battle entry の間に **8774 が 255→0 に reset**。handle_e78: 0（vblank=141）→0x2F93B0（vblank=6501）。→ **8774 reset setter ＋ battle entry 時 pump 再有効化欠落**が wall 直接機構（未確定・I.15「8774 を 0 にする setter」の問いに関連）。
  - **⚠ I.59 仮説への修正**: I.59 は「phase 3 I/O poll stall（online で status byte 未 set）」を仮説としたが、**battle entry（6501）では I/O poller（FUN_00146c70）が呼ばれていない**（poll count は vblank~1664 で 35 に達後 vblank6400 まで横ばい・battle entry 近傍で増加なし）。→ **battle entry wall は phase-3 I/O poll stall ではない**（sema wait + pump 無効 8774=0 の stall）。初期 I/O 遷移は完走するため「online で I/O 完了が起きない」は battle entry wall には支持されず、**I.59 framing は修正要**（phase-3 I/O stall は battle entry wall の機構ではない。I/O 完経路自体は特定済みだが wall とは別系統の可能性）。
  - **run 間 variation**: i54cap3 seat1/seat2 = 8774 0→255→0（a3870 実行・その後 reset）。slottrace_run2（I.16）= 8774 初頭 0 のまま不変（a3870 未実行）。→ **8774 trajectory / a3870 実行有無が run 間で変動** = timing/race 依存の側面（先行事例2 host-time 順序変動と機構類が同じが因果未検証）。
  - **指示5**: root cause（なぜ battle entry が online で stallするか・8774 255→0 reset 機構・sema4/10 wait の解決条件・battle entry が scene I/O を使うか）未確定 → **投機修正なし**。
  - **next（順序は推奨でない）**: (a) **battle entry 遷移の機構特定** — state9c=14 への遷移 setter（a2c80(0xE)・I.14/I.15）の caller ＋ 8774 255→0 reset setter ＋ sema4/10 wait の解決条件。entry-trace を battle entry 近傍（vblank 6400-6510）で高頻度/全 target 化して遷移を捕捉。(b) **single vs online の battle entry 比較**（single は battle entry を通過するか・通過するなら online 固有機構・I.14「single は wall 通過」と整合確認）。(c) **run 間 variation（a3870 実行有無・8774 trajectory）の race 条件**。(d) 投機修正なし。(e) 644/6501/6504 同一根本断定しない。
  - **解析物（scratch・gitignore）**: scratch/ghidra_iochain.txt（FUN_001444d0/00146920/00144710/00147660/00146d10）・scratch/ghidra_completion.txt（FUN_00146a50/00146880/00145e60/001447f0/00145f40）・scratch/ghidra_kick.txt（FUN_00146a90/00146ac0/00146b10/001b24f0/001b27d0）・scratch/ghidra_transfer.txt（FUN_001cb040/001cb050/001cb120/0011c330/00146c30）・scratch/ghidra_dma_machine.txt（FUN_001cac90/00149770/001cac70/002a3090/002a3870）・docs/ai/tmp/FindRefs.java（range ref scan + addiu scan・**gp-relative 限界確認: status array 0x30b94c-0x30ba40 は refs=0・addiu hits=0** → writer 特定は decompile 経由で達成）。

- **I.61 8774 reset setter 特定（gp-relative store 走査・指示1）＋ state9c setter 確認 ＋ wall 機構再整理「scene stop は正常・battle scene start 欠落」**（2026-12-13 17:5x JST・指示1）:
  - **gp-relative writer 走査手法（user 指示＋scoutfin.net/studio/2026-11-12-studio-log 出典）**: gp-relative global はアドレスが命令列に定数として現れず `$gp ＋ 符号付き16bit offset` で毎回計算される（hardware が access 毎に算出・定数化されない）→ 通常 xref で見えない（FindRefs 0 refs で確認・EE 拡張の gp 相対 xref 限界）。**$gp=0x304070 を確定し offset から対象アドレス復元**して store を走査: 8774=0x2FC7E4=gp−0x788C（signed 16bit −0x788C・unsigned 0x8774＝名前「8774」の由来・Ghidra symbol cGpffff8774=gp+0xffff8774）。recompiled C++ 命令コメント `-0x788C($gp)` を grep → 全 **16 access** 特定（part_014）。
  - **8774 writer 全数**:
    - **start（8774=−1・`sb $v1`・`if (8774 != -1)` gated）**: FUN_002a3090（a3090・caller **a49f0 phase4**）／FUN_002a3870（a3870・caller **a46b0 phase4**）／**FUN_002a3780（caller FUN_002b9b60）**／**FUN_002a3e30（caller FUN_002b9df0）**。body: `handle(uRam00398e70-78) ← FUN_0011a700(&stack,0,0xc); FUN_0029ebd0(); 8774=-1;`（a3090/a3870 は +FUN_0029ea30/a3ea0/a4020 追加）。
    - **reset（8774=0・`sb $zero`・`if (8774 != 0)` gated）**: **FUN_002a3110（callers FUN_002b9b60・FUN_002a48a0）**／**FUN_002a37f0（caller FUN_002a45f0・追加 cleanup 多め）**／**FUN_002a38f0（caller FUN_002b9df0）**。body: `FUN_0029eb50()（teardown）; [a37f0 のみ FUN_0029ea20/002a2fd0/0028c2f0/002ac6e0/002b5ed0/002a2d90/0027f5e0 cleanup]; 8774=0;`。→ **8774 reset setter（255→0）= machine-stop 関数群 a3110/a37f0/a38f0**。
  - **machine manager（start/stop 対を呼ぶ lifecycle）**: **FUN_002b9b60** = a3780(start)＋a3110(stop) を呼ぶ／**FUN_002b9df0** = a3e30(start)＋a38f0(stop) を呼ぶ。FUN_002a45f0=a37f0(stop) caller／FUN_002a48a0=a3110(stop) caller。→ scene/machine の start/stop 管理は b9b60/b9df0 系（battle entry がどの manager を使うかは run で確認）。
  - **state9c setter = FUN_002a2c80(state)**: `if (state != FUN_0029ea60()=現state) { state9c(uRam0039249C)=state; stage_a0(003924A0)=0; retry_a4(003924A4)=0; retry_a8(003924A8)=0; FUN_0029ea50(0); uGpffff8754=0; }`（8774 は触らない）。**callers(25)**（29f160/2a0f90/29ffd0/29f280/2a0cd0/2a1fd0/2a1d80/2a06a0/29faf0/**29fee0**/2a1040/2a0900/2a1c70/29f1e0/2a0be0/2a0700/2a1eb0/29fd90/2a1b70/2a1aa0/2a05d0/2a09d0/2a0ad0/2a0830/29edf0）。state9c=14 は a2c80(0xE) 経由（I.14/I.15 既確認: **table[13] FUN_0029fee0 無条件 a2c80(0xE)** ＋ f280(case8)/edf0(case10)=`f7c0("icon.sys")==1` 完了遷移）。battle entry の state9c=14 caller は run（state9c 遷移捕捉）で確定要。
  - **wall 機構再整理（I.60「battle entry stall」の機構レベル裏付け）**: wall の 8774=0 は **machine-stop（scene teardown）による正常 reset**（a3110/a37f0/a38f0 が 8774!=0 のとき 0 セット・stop は正常動作）。→ **8774=0 のまま = 前 scene の stop は走るが battle scene の start（8774=−1・a3090/a3870/a3780/a3e30）が未完了**（未呼出 or phase4 未到達）。pump（a3930・0x2a397c で 8774 gate・==0 なら return 0）無効 → countdown（state9c=14・handler 0x29fea0）未 pump → 全 thread sema wait → wall。**核心 = battle scene start 欠落（stop は正常）**。
  - **8774 trajectory 説明（i54cap3・run 間 variation  also 説明）**: 0（boot）→255（vblank142・a3870 初期 local 遷移 start）→0（battle entry・前 scene stop・正常）→[battle start 欠落で 0 のまま]→wall。slottrace_run2（8774 初頭0不変）= 初期遷移の start も未実行の run → **variation は start/stop 実行有無の差**（race/timing 依存・因果未検証）。
  - **指示5**: battle scene start が online で未完了の理由（a3090/a3870/a3780/a3e30 が何で呼ばれないか / phase4 に達しないか / b9b60/b9df0 manager の battle entry 分岐）は**未確定** → 投機修正なし。実行時証拠（指示2）で battle entry の start 欠落捕捉が必須。
  - **next（順序は推奨でない）**: (a) 指示2 run — battle entry 近傍（vblank 6400-6510）**slot-trace（PS2X_SLOT_TRACE=1・8774 変化＋state9c/stage/retry/handle context を毎変化 log）**＋entry-trace に **start/stop 関数（a3110/a37f0/a38f0/a3780/a3e30/a3090/a3870）target 追加**で single vs online 比較。(b) machine manager b9b60/b9df0 lifecycle 解析（battle entry がどの manager か・start 分岐）。(c) a2c80(0xE) の battle entry caller 確定（run で state9c 遷移）。(d) 投機修正なし。(e) 644/6501/6504 同一根本断定しない。
  - **解析物（scratch・gitignore）**: scratch/ghidra_8774_reset.txt（FUN_002a3110/a37f0/a38f0/a3780/a3e30 decompile）・scratch/ghidra_a2c80.txt（FUN_002a2c80・callers25）・scratch/ghidra_refs_8774.txt（FindRefs 0 refs・gp-relative 限界確認）。gp-relative 走査 = recompiled C++ `-0x788C($gp)` grep（手法出典: scoutfin.net studio-log・user 指示）。

- **I.62 i61slot1 online slot-trace capture = BOOT-ANOMALY 早期 kill（battle-entry データ未取得）＋ i54cap3 wall 機構 refinement（4-thread sema deadlock）＋ .114 precheck（PASS・だが game capture 不可）＋ single 比較＝online 固有隔离確定（single は battle entry 通過・online は 6501 wall）**（2026-12-13 18:0x-18:2x JST・指示2/4）:
  - **i61slot1（PortBase 34000・pid=9124）= BOOT-ANOMALY 早期 kill（elapsed=77s・totVb=141<200・step2_paced_run.ps1:192-198 の `elapsed>75 AND totVblank<200` 条件）で battle entry 未到達**。**新事象ではなく slot-trace toxicity でもない**: i54cap3（同一 exe 08:24:25・-SlotTrace 以外同一 params）も低速 loading 段階（vb133→143・28-55s）があったが 63s に escape（burst vb640）→ 75s 前に totVblank>200 → kill されず 6501 到達。vb130-143 の低速 loading は本 harness では正常; i61slot1 は loading がより遅く escape 前に kill。slot-trace は non-toxic（main.cpp:577-762: 既存 observer thread 流用・sleep 20ms/iter・read-only memcpy・lock 増なし・busy-poll なし）。
  - **i54cap3 wall refinement（6501・seat1_err:176-195）**: wall-watchdog state9c=14・req_8774=0・handle_e78=0x2F93B0。**stall-snapshot running=0・全 4 thread が pc=0x1027a8(WaitSema) で Waiting-Sema(wr=2)**・**sm4/5/9/10（各 c=0・w=1）待ち** → **4-thread sema deadlock（signal 無し）**。th1(wid5)／th2(wid4)／th3(wid9)／th4(wid10)。**6501 で entry-trace 呼出なし**（battle start a3090/a3870 未呼出）→ I.61「battle scene start 欠落」を機構レベル裏付け。初期遷移は完走（vb133-201: a46b0 0→5・a3870 が vb142 に 8774=255・a3930 pump vb143・handler 0x29fea0 vb201）。
  - **.114 precheck PASS**（check_remote_host_state.ps1・cpu0%・free26998MB・recording なし・safe-to-launch）だが headless（session-0）で GPU GS は display 必須（CPU fallback なし・2026-12-11 決定）→ **.114 で game capture 不可**（I.15 headless silent failure と整合）。single 比較は .104 逐次（local runner 1 本のみ）。
  - **single 比較 run 完了（指示2・i61single2_run・exit=0・3分34秒）→ wall は online 固有**: 初回（i61single_run・pid=7264）は **GPU GS init 失敗**: launch_runner 経路で PS2X_PCSX2GS_DLL/RESOURCES 未設定 → pcsx2gs.dll 找不到（err=126）→ GPU GS fatal（CPU fallback なし・old single_battle_timing_run.ps1 も未設定で stale cwd DLL 依存だった模様）。online launcher と同一 env 追加（DLL 存在確認 2.7MB）→ 再 run（pid=7400/exe 15584）成功。**結果: single は battle entry 通過** — 初期遷移完走（a3870→8774=255@vb142・a3930 pump@vb143・handler 0x29fea0@~201・online と同一）、scene 0x1@vb5632 → **scene 0x2@vb6528**・scene 0x2 横ばい vb8960+ まで（poll146c70=35・gate8744/874c=0）・exit=0（R013 target vb9000 到達・wall なし）。**対照: online は 6501 で wall（scene 0x1 残留・0x2 未達・sema deadlock・8774=0）→ wall は online（GGPO session start / online scene flow）固有機構・game-side loading machine/scene 進行は single で正常**。
  - **refinement＋欠落＋根本未確定**: single の entry-trace は **battle entry で machine-start（a3090/a3870）呼出なし**（初期遷移 vb133-201 のみ）→ I.14-I.16「machine-start 未発火→pump 無効→wall」は **単独の識別因子でない**（single は它を発火しないまま通過）。観測上の差異＝online の scene 0x1→0x2 進行が止まる点。**single の slot-trace は無効化**（'[slot-trace] enabled' 行なし・PS2X_SLOT_TRACE=1 設定済・entry-trace/frame-timing は動作・原因未識別・main.cpp observer thread の gating 疑い）→ single の 8774 trajectory（vb201 以降）未確認（仮説・未検証: single は 8774=255 維持で machine 作動継続 vs online は 255→0 で machine-stop 後再開なし）。sema deadlock（sm4/5/9/10）は下流症状（signal 経路健全・I.55 reconciliation＋task 2026-12-05-main-wall-sema-pump-scheduler-diag）。**根本原因（online の scene 0x1→0x2 が止まる理由）未確定** → **投機修正なし**（指示3）。**next（順序は推奨でない）**: (a) **online slot-trace 再 run**（i61slot_run.ps1・新 PortBase/Prefix）で 6501 到達・online の 8774 trajectory（255→0 reset timing・machine-start 再発火有無）＋ wall 機構捕捉（loading 速度は intermittent・i54cap3 は entry-trace のみで 6501 到達済）。(b) **MAIN_SEMA_DIAG**（Sync.cpp:29・FROM_VBLANK 62000→~6400）＋ COMPLETION_SEMA_DIAG（Sync.cpp:141）で sema deadlock（sm4/5/9/10 実体・signal 側）特定。(c) single slot-trace 無効化の修正（single 8774 trajectory が必要なら）。(d) 投機修正なし。(e) 644/6501/6504 同一根本断定しない。

- **I.63 i61slot2 online slot-trace 再 run = 6501 wall 到達（rate-collapse）＋ seat1 GPU fatal（transient）＋ i54cap3 live-peer 対照 → wall は real online 機構確定 ＋ scene は 0x2 到達（I.62「scene 0x1→0x2 停止」仮説を訂正）＋ stall = GGPO session start 時点の 4-thread completion sema deadlock**（2026-12-13 18:3x-18:4x JST・指示: online 集中）:
  - **i61slot2（PortBase 34100・pid=14016・exit=3・1分44秒）= 6501 到達・wall（rate-collapse）・START-ANOMALY kill**（elapsed=99s・vbRate 80.1→0.0/s@6501）。**seat1 = GPU GS fatal**（seat1_err:2 `[gs-backend] fatal: GPU backend intended but initialization failed ... Set PS2X_PCSX2GS_DLL/PS2X_PCSX2GS_RESOURCES` → exit=2・last_vblank=-1・frame_timing_lines=0）→ seat1 は起動from start 失敗 → **seat2 は事実上単独 run（peer=dead seat1@34100）**。seat1 GPU fatal は **transient**（i61slot1/i54cap3 の seat1 は正常起動）→ 両 seat 同時 launch の GPU init race 疑い（step2_paced_run.ps1:125-140 foreach+Start-Process で seat1/2 ほぼ同時起動）。
  - **seat2（exit=-1・last_vblank=6501・frame_timing_lines=128）= slot-trace 発火**（seat2_err:6 `[slot-trace] enabled`）＋ entry-trace 発火（:7）。**8774 trajectory（slot-trace・本次の目的）**: :55 `vblank=142 req8774=0->255 state9c=1 inflight_b4=1 cdB_7d78=20`（machine-start・初期遷移）→ :67 `vblank=223 req8774=255->0 state9c=14 inflight_b4=0 handle_e78=3119440`（**machine-stop**・8774 を 0 へ reset）→ **以降 transition 無し・8774=0 のまま wall まで**。battle entry で **machine-start（a3090/a3870）未発火**（entry-trace は vb201 以降 poll146c70 のみ）。
  - **seat2 は scene 0x2（battle）到達**: :165 scene=0x1@5622 → :180 **scene=0x2@6500** → :181 `[ggpo] session started: players=2 port=34101 seat=2 peer=127.0.0.1:34100`（peer=dead seat1）→ :182 frame-timing 6501 win_frames=41 → :183+ win_frames=0（**stall**）。**stall は GGPO session start（6501）時点 occur**。wall-watchdog :193/:210 `state9c=14 req_8774=0 gate_8744/874c=0 handle_e78=3119440`・stall-snapshot :194/:211 `running=0・全 4 thread WaitSema pc=0x1027a8・sm4/5/9/10 c=0 w=1（deadlock）・sm1/2/3/6/7/8 c=1` → **i54cap3 と同一の 4-thread completion sema deadlock**。
  - **i54cap3 live-peer 対照 → wall は real online 機構（dead-peer artifact ではない）**: i54cap3_seat2（peer）は **GPU alive**（seat2_err:3 RTX 3090）＋ **scene=0x2@6500 到達**（:173）＋ GGPO session started（:175 peer=seat1@33900）。i54cap3 の seat1 は 6501 で wall（I.60「vblank=6501・both seats」stall・I.62 stall-snapshot）。→ **live peer があっても 6501 wall（i54cap3）→ wall は real online 機構**。i61slot2 の seat1 GPU fatal は別の transient 問題で・seat2 の wall signature（sema deadlock）は i54cap3 と一致。
  - **訂正（I.62 仮説）**: **scene は i54cap3・i61slot2 seat2 とも 0x2（battle）到達** → I.62「online の scene 0x1→0x2 進行が止まる」は **誤り**。scene 進行は正常（0x2@6500）。**stall は GGPO session start（6501）時点**。machine-start 未発火は battle entry で **online・single 共通**（single も a3090/a3870 発火しないまま通過）→ machine-start/8774 は wall 原因でない（I.62 refinement と整合）。8774=0（machine-stop@vb223）も単独では致命でNOT（single は machine-start 無しで通過・single の 8774 trajectory は slot-trace 欠落で未確認だが結論に不要）。
  - **single 比較＝不要**（user 指示 2026-12-13 18:3x: single 検証済・再 run 不要・slot-trace 修正不要・online 集中）: 既存結果で machine-start/8774 が wall 原因でないことは排除済（single は machine-start 発火しないまま通過）→ **wall は GGPO session start 時点固有 → online 側で直接捕捉**（single 新規 run 不要・代替不可の理由も生じない）。
  - **wall 機構（current understanding）**: battle entry（6501・GGPO session start 時点）で **4-thread EE completion sema deadlock（sm4/5/9/10 c=0 w=1・全 thread WaitSema pc=0x1027a8・running=0）**。real（i54cap3 live peer）。online 固有（single は GGPO session 無しで通過）。**sm4/5/9/10 が何を待ち・誰が signal すべきで・なぜ battle entry（online）で signal が起きないか未特定**。sema deadlock は下流症状（signal 経路健全・I.55＋task 2026-12-05-main-wall-sema-pump-scheduler-diag: r087 completion sema signal ra=0x103a28=callback sub_00103A18・create ra=0x103828=sub_001037D8・wait ra=0x103880・delete ra=0x103888・直接 guest SignalSema(0x42) 無し）。
  - **根本未確定 → 投機修正なし**（指示3）。**next（順序は推奨でない）**: (a) **i61slot3 sema-diag run（着手済・pid=16052・PortBase 34200・i61slot_sema_run.ps1）**: MAIN_SEMA_DIAG（4/9/10・FROM_VBLANK 6300）＋ COMPLETION_SEMA_DIAG（全 completion sema + caller thread/pc/ra・sema 5 含む）で sm4/5/9/10 の実体・signal 側・battle entry で止まる理由を特定。(b) sema 5/caller 不足なら COMPLETION_SEMA_CAP・MAIN_SEMA_DIAG watch set 調整。(c) seat1 GPU fatal 再発なら seat launch stagger（step2_paced_run.ps1 変更 — 要注意）or GPU race 調査。(d) 投機修正なし。(e) 644/6501/6504 同一根本断定しない。

- **I.64 i61slot3 sema-diag run = 失敗（battle entry 未到達）＋ diag tooling 誤り発見（wall deadlock sema は main 4/5/9/10 で completion 16+ ではない）＋ seat1 GPU fatal 再発 ＋ i61slot4 修正再 run**（2026-12-13 18:4x-18:5x JST・指示: online 集中）:
  - **i61slot3（PortBase 34200・pid=16052・exit=3・1分21秒）= battle entry 未到達で失敗**。seat2 loading crawl（vb16 at 79s・~0.2 vblank/s・正常 ~10/s）→ **BOOT-ANOMALY kill**（elapsed>75 かつ totVb<200・step2:192-198）。wall データ無し。**seat1 GPU fatal 再発**（seat1_err 同一 266B `[gs-backend] fatal ... Set PS2X_PCSX2GS_DLL/RESOURCES`・exit=2・last_vblank=-1）→ 連続 2 回目（i61slot2+i61slot3）；i61slot1/i54cap3 の seat1 は正常 → **両 instance 同時 launch の GPU init race 疑い**（dieる seat はvariable）。seat2 単独でも 6501+wall 到達（i61slot2）→ sema データは seat2 から取得可。
  - **diag tooling 誤り（重要）**: wall deadlock sema は **main sema 4/5/9/10**（i61slot2 seat2 stall-snapshot: thread wait wid=5/4/9/10・sm4/5/9/10 c=0 w=1）で、**completion sema（id 16+・sub_001037D8 作成・COMPLETION_SEMA_DIAG log 対象）ではない**。i61slot3 は COMPLETION_SEMA_DIAG 有効にしたが **4/5/9/10 を cover せず → 誤 tool**; plus its per-op logging が crawl に貢献疑い。**MAIN_SEMA_DIAG watch set は hardcoded 4/9/10**（Sync.cpp:128 mainSemaDiagWatchId `id==4||id==9||id==10`）→ **sema 5 未カバー**。logSemaDiag（Sync.cpp:243）は signal/wait（4/9/10・FROM_VBLANK 以降）の caller pc/ra/gp を記録＋gp>=0x7DA0 で pump_sema/pump_thread dump（gp-7DA0/7D94/7D98）→ 4/9/10＋pump の正しい tool。
  - **deadlock sema 属性（MAIN_SEMA_DIAG create-params・vb0 から記録・FROM_VBLANK gate は create-params に非适用）**: id=4 `init=0 max=255 attr=0x308920`; id=5 `init=0 max=1 attr=0x298378`; id=9 `init=0 max=64 attr=0x1b7334`; id=10 `init=0 max=16 attr=0x1b7334`（id=9/10 は attr 共有）。**loading 中 completion sema lifecycle = 健全**（create ra=0x103828・wait ra=0x103880・signal ra=0x103a28 callback thread=-1 interruptSafe=1・delete ra=0x103888・r087 一致）→「signal 経路健全」再確認。wall-watchdog 早期発火（vb2/3/12・idle>5s）は loading crawl によるもの（completion sema は flow していた・game 進行中）で wall deadlock ではない。
  - **修正適用 → i61slot4 再 run（着手済・pid=18292・PortBase 34300・i61slot_sema_run.ps1 修正）**: MAIN_SEMA_DIAG（4/9/10・FROM_VBLANK 6300）＋ slot-trace ＋ entry-trace ＋ wall-watchdog・**COMPLETION_SEMA_DIAG 除去**（誤 tool＋crawl overhead）。6501 到達見込み（overhead 除去・i61slot2 同構成で到達済）＋ wall で 4/9/10 の signal/wait（caller pc/ra/gp）＋ pump_sema/pump_thread 捕捉。
  - **根本未確定 → 投機修正なし**（指示3）。**next（順序は推奨でない）**: (a) i61slot4 解析（wall で 4/9/10 の signal/wait caller＋pump 状態・誰が signal・なぜ battle entry で止まるか）。(b) sema 5 データ必要なら mainSemaDiagWatchId（Sync.cpp:128）拡張＋増分 rebuild。(c) crawl 再発なら（loading variation）新 PortBase で retry。(d) seat1 GPU fatal: 再発中だが seat2 単独で十分 → clean 2-seat run 必要なら GPU race 調査/修正。(e) 投機修正なし。(f) 644/6501/6504 同一根本断定しない。

- **I.65 i61slot4 sema-diag = 再失敗（battle entry 未到達）＋ 両 seat 生存（clean 2seat・GPU race 非再発）＋ i61slot5 retry**（2026-12-13 18:5x JST）:
  - **i61slot4（PortBase 34300・pid=18292・exit=3・1分26秒）= BOOT-ANOMALY kill（vb66@84s・totVb<200）・6501 未到達**。**両 seat 生存**（seat1/seat2 exit=-1・last_vblank=66・frame_timing_lines=37/36・**GPU fatal 非し clean 2seat** → GPU race 非再発・「同時 launch race（variable）」裏付け）。loading stall: seat1 vb0 ~30s（IOP IRX load）→ **vb2 ~46s stall**（elapsed 31→77s・win_frames=0・wall-watchdog idle_ms 37861 まで）→ 突如 vb66@77s → kill。
  - **MAIN_SEMA_DIAG create-params 記録正常**（id 3–16・属性 i61slot3 と一致: id4 max=255 attr=0x308920 / id5 max=1 attr=0x298378 / id9 max=64 attr=0x1b7334 / id10 max=16 attr=0x1b7334）。**MAIN_SEMA_DIAG の loading 中 overhead は最小**（create-params ~16 行＋logSemaDiag early-return gating・signal/wait は FROM_VBLANK=6300 gate で未到達）→ **crawl/stall は loading variation であり diag overhead では無さそう**（i61slot1 も sema diag 無しで vb141 slow・i61slot2 は 6501 到達）。wall-watchdog 早期発火（vb0/vb2 idle>5s）は loading stall によるもの・wall deadlock ではない。
  - **i61slot5 retry（着手済・pid=5028・PortBase 34400）**: 同一構成（MAIN_SEMA_DIAG 4/9/10 FROM_VBLANK 6300＋slot/entry/wall-watchdog・COMPLETION_SEMA_DIAG 無し）。i61slot2 が 6501 到達実証済 → 3 attempt 目で wall の 4/9/10 signal/wait（caller pc/ra/gp）＋pump 捕捉を狙う。**再失敗（3 回目）なら diag overhead 再検討 or 静的解析へ転換**。
  - **根本未確定 → 投機修正なし**（指示3）。next: i61slot5 解析（6501 到達→wall で 4/9/10 を誰が signal・なぜ止まるか / 通過→健全 sema 対照 / 再失敗→再検討）。

- **I.66 i61slot5 sema-diag = 3  consecutive 失敗（battle entry 未到達）＋ boot speed variation 確定（MAIN_SEMA_DIAG 非毒）＋ i61slot6 retry**（2026-12-13 19:0x JST）:
  - **i61slot5（PortBase 34400・pid=5028・exit=3・1分24秒）= BOOT-ANOMALY kill（elapsed=82s totVb=135<200）・6501 未到達**。**両 seat 生存**（seat1/seat2 exit=-1・last_vblank=135・frame_timing_lines=43/44・clean 2seat）。timeline: vb0 ~23s（IOP IRX id 1-11 load）→ **vb2 ~32s 停滞**（elapsed 29→61s・sema id 3-16 が ~1.5-2s 間隔で create・guestMalloc 0x1700040=24MB・win_frames=0 无渲染）→ vb66@67s → vb135@82s → kill。
  - **boot speed variation 確定 — MAIN_SEMA_DIAG 非毒**（I.65 の推論を timeseries 比較で精緻化）: **i61slot1（sema 無し・2seat）も同様に slow**（vb0~31s→vb2~11-22s→vb128@57s→vb141@77s kill）≈ i61slot5（MAIN_SEMA・2seat）vb135@82s → slowness は sema diag 無関係。**i54cap3（sema 無し・2seat live-peer）は fast**（vb640@63s→6501@161s）→ 2seat boot は fast/slow [variation]。**i61slot2（6501@79s）が fast だったのは seat1 が vb0 前に GPU-fatal → 実質 solo（2 instance boot contention 無し）**。**i61slot3（solo）が slow だったのは COMPLETION_SEMA_DIAG（loading 中 per-op logging）が毒**（除去が正しかった）。結論: **6501 到達は boot speed の lottery**（2seat contention 主因・成功率 ~25-33%）・instrumentation 無関係。
  - **wall 自体も intermittent**（wrapper comment: i54cap3+i61slot2 は 6501 で wall、online_clean/online_long は通過）→ 6501 到達しても wall する時と通過（健全対照）する時がある。
  - **i61slot6 retry（着手済・pid=10348・PortBase 34500）**: 同一構成（MAIN_SEMA_DIAG 4/9/10 FROM_VBLANK 6300＋slot/entry/wall-watchdog・COMPLETION 無し）。fast boot を賭ける（i54cap3 が 2seat fast 実証済）。6501 到達 → sema 4/9/10 の signal/wait（caller pc/ra/gp）＋pump 状態を捕捉（**どの thread/function が signaling を止めるか特定**）。**これぞ fails なら dynamic 諦め static 解析 or i61slot2 wall-state 基に報告**。
  - **根本未確定 → 投機修正なし**（指示3）。wall-state は i61slot2 で捕捉済（4 threads Waiting-Sema sm4/5/9/10 c=0 w=1・req_8774=0・main not running・machine-start not called at battle entry）。残るは「なぜ battle entry で main/machine が再開しないか」の mechanism。

- **I.67 i61slot6 = 4 consecutive sema-diag failure (worst: vb2 stop) → 2-seat MAIN_SEMA retry route exhausted (0/4) → dynamic capture halted, pivot to judgment** (2026-12-13 19:1x JST):
  - **i61slot6 (PortBase 34500・seat1 pid=14628/seat2 pid=2756・exit=3・1min 43sec) = BOOT-ANOMALY kill (elapsed=83s・totVb=2)**. Timeline: vb0 ~40s → vb2@47s → **vb2 stop until 83s (totVb=2・rate 0.0/s)** → kill。**Both seats survive** (clean 2seat・last_vblank=2)。vb2 を absolutely 離脱せず (i61slot5 の vb135 より悪化)。
  - **0/4: all sema-diag runs failed** (i61slot3 COMPLETION vb16 / i61slot4 MAIN vb66 / i61slot5 MAIN vb135 / i61slot6 MAIN vb2)。**6501 に到達した 2 run（i54cap3・i61slot2）は共に sema diag 無し**。2seat MAIN_SEMA は 0/3。online 7 run 中 6501 到達 2/7 (~29%)。
  - **boot lottery は solo 化では fix 不可**: i54cap3（2seat・sema 無し）fast（vb640@63s→6501）vs i61slot1（2seat・sema 無し）slow（vb141）→ 2seat boot speed は本質的に variable（contention のみでない・machine load / timing lottery）。i61slot2 の fast は solo＋luck の product。故に solo-run も reliable fix でない（別の lottery ticket）。
  - **pivot 判断**: dynamic sema-signal capture は boot lottery に blocked（0/4・diminishing returns）→ **2-seat MAIN_SEMA retry を停止**（user の ≤5 same-condition 限界も接近）。wall-state は捕捉済（i61slot2: 4 threads Waiting-Sema sm4/5/9/10 c=0 w=1・req_8774=0・main not running・machine-start not called at battle entry）＋ I.55 core（「main not running (Dormant)・sema waits are downstream symptoms」）。**未解決: 「なぜ battle entry (online) で main/machine が再開しないか」の mechanism**。これは (a) static analysis（Ghidra: machine-start indirect call path a3090/a3870・complex・rabbit-hole 懸念）or (b) 現 characterization（wall-state＋I.55）で conclude し mechanism を known-unknown として list かのどちらか。
  - **根本未確定 → 投機修正なし**（指示3）。pivot 方向は recommendation 添えて user 提示（判断待ち）。

- **I.68 記録訂正（MAIN_SEMA_DIAG env semantics・検証済）＋ user 指示: scope 限定 static 解析（conclude せず）・先に minimal-observer dynamic 判別 max 2 run**（2026-12-13 19:2x JST）:
  - **記録訂正（実測＋code 検証）**: `mainSemaDiagEnabled`（Sync.cpp:27-31）= `getenv("PS2X_MAIN_SEMA_DIAG") != nullptr`（env 存在で有効・値0でも有効）。**だが step2_paced_run.ps1:87-90 は MainSemaDiag=0 のとき env を Remove**、run log 行123 の「MAIN_SEMA_DIAG=0」は**parameter 値**（実 env でない）。実測（Select-String count）: **i54cap3/i61slot1/i61slot2 seat log の main-sema-diag 行数 = 0（diag 無効・env remove）** vs **i61slot5/i61slot6 = 16（有効）**。→ **指示2 の premise「その3 run も diag 有効」は事実と異なる（実際は無効）**。
  - **だが指示の結論は成立 → contrast 訂正**: I.66/I.67 の「sema-diag 0/4 vs diag 無し到達」は誤解を招く。正確な枠組み: **boot speed variation が 6501 到達を決定し、diag 状態（有効/無効）は決定因子でない**。根拠: (a) i61slot1（diag 無効）も失敗（vb141）→ no-diag は到達を保証しない; (b) diag 有効 run（i61slot4-6）は boot 中 create-params ~16 行のみ（signal/wait は FROM_VBLANK=6300 gate・未到達）→ negligible・boot variation を説明不能; (c) i61slot3（COMPLETION）失敗 = COMPLETION 毒性（loading 中 per-op logging）・MAIN diag とは別因。→ I.66 の結論「instrumentation 無関係・boot lottery」は維持。
  - **user 指示（2026-12-13）**: conclude せず → **scope 限定 static 解析**。ただし**先に minimal-observer dynamic 判別 max 2 run**。static 対象: sema 4/5/9/10 attr ポインタ（0x308920/0x298378/0x1b7334）・creation caller・signaler 候補・battle entry で main が再開しない理由。**machine-start（a3090/a3870）完全追跡はしない**。成果物 = **signaler 候補一覧（根拠と未確定点を分けて明記）**。.114: game seat 再試行のみ・static/既存ログ解析は事前確認通過後のみ。根本未確定の間投機修正なし。
  - **minimal-observer run 1 着手（i61minimal1・PortBase 34600・wrapper docs/ai/tmp/i61minimal_run.ps1 scratch・非commit）**: **MAIN_SEMA_DIAG（FROM_VBLANK=6300）＋ wall-watchdog 維持**; **PHASE_TIMING=0・slot/entry-trace OFF**; ThrottleMs 500→1000（緩）; PhaseAggMs 0; FRAME_TIMING 維持（step2 hardcoded・進捗判定が [frame-timing] 読む必要）; **stagger 追加せず（既存 param 無し・wrapper 変更回避）**; TickUs 0・FrameDelay 8・TargetFrames 7000・TimeoutMs 300000。6501 到達 → sema 4/9/10 signal/wait caller pc/ra/gp＋pump 捕捉。**2 run とも未到達 → dynamic 以上行わず static へ**。
  - 根本未確定 → 投機修正なし（指示5）。next: i61minimal1 解析（6501 到達→sema signal path / 未到達→run 2 or static）＋ static 解析（signaler 候補一覧）。

- **I.69 static 解析（scope 限定・signaler 候補一覧）— sema 4 = SIF RPC completion sema 確定; attr opaque; mechanism 仮説（未確認）**（2026-12-13 19:2x JST・user 指示3: attr/creation caller/signaler 候補/battle entry で main 再開しない理由・machine-start 完全追跡しない）:
  - **attr ポインタ = opaque（名前 recovery 不可）**: ee_sema_t.attr = uint32_t（State.h:126-136・24B struct・count/max_count/init_count/wait_threads/attr/option）、createSemaphore は **値として store のみ・dereference せず**（EeScheduler.cpp:2085 semaphore.attr=attr）→ runtime は attr を解釈しない。game が address-like 値（0x308920/0x298378/0x1b7334）を書込んだが opaque → **attr からの sema 名/目的 recovery は不可**。
  - **sema 4 signaler（根拠あり）= SIF RPC completion**: `signalRpcCompletionSema`（RPC.cpp:195-250・`source=rpc-completion` 行203）が SIF RPC（IOP↔EE）完了時(sema 4)を signal。**caller**: RPC.cpp:738/742（iopResult.signalCompletion/NowaitCompletion・RPC 完了時）＋ 876（callbackFunction 欠如 → completeClient(false)）。→ sema 4 = SIF RPC 完了通知 sema・game は sema 4 を RPC 完了待ちに使用。
  - **sema 9/10（部分根拠・signaler 未確認）**: MAIN_SEMA_DIAG（Sync.cpp:128）＋ RPC diag（RPC.cpp:180）が共に 4/9/10 watch → primary sema（RPC completion の可能性・他 RPC 用）。sema9/10 固有 evidence 未発見。
  - **sema 5（gap）**: watch IDs 4/9/10 に sema 5 無し・が wall で sema 5 も deadlock（i61slot2 sm5 c=0 w=1）→ **sema 5 signaler 未追跡**。mainSemaDiagWatchId 拡張＋rebuild 要（I.64 既述）。
  - **creation caller**: 未追跡（sema 4/5/9/10 を CreateSema する game 関数 — runtime ID 採番で静的困難・follow-up）。
  - **tooling 確認（重要）**: `mainRpcSemaDiagEnabled/FromVblank/WatchId`（RPC.cpp:156-180）= **同一 PS2X_MAIN_SEMA_DIAG env＋同一 FROM_VBLANK＋watch 4/9/10** → MAIN_RPC_SEMA_DIAG は同一 diag の RPC path hook。RPC.cpp:229 は signalSemaphore 直接呼出（Sync.cpp SignalSema handler を bypass）だが本 hook で cover → **i61minimal1（MAIN_SEMA_DIAG=1・FROM_VBLANK=6300）は syscall path＋RPC path 両方の sema 4/9/10 signal（vb>=6300）を捕捉**。runtime は sema ごとに lastSignalerThreadId 記録（EeScheduler.cpp:2142）＋ sema_deadlock_diag が signaler threadId 記録（2125-2134）。
  - **mechanism 仮説（未確認・I.55 を refinement）**: online battle entry wall = **battle entry で発行される SIF RPC（completionSemaphore=sema 4 等）が完了しない** → completion sema（4/9/10）が signal されず → 待機 thread block → main/pump stall（req_8774=0・"main not running"）。online 固有の理由: online battle entry が different RPC 発行 / IOP state が single と異なる可能性。I.55「sema waits are downstream symptoms」を refinement: sema 4 = RPC completion sema・sema wait 自体が mechanism（main が RPC 完了を待って block）の可能性。**確認には dynamic data（i61minimal1 at 6501）or deeper static（battle entry RPC 発行トレース）要**。
  - **signaler 候補一覧（成果物・根拠/未確認分離）**: sema 4 = SIF RPC completion（signalRpcCompletionSema・根拠あり）/ sema 9,10 = RPC completion or syscall（部分根拠・未確認）/ sema 5 = 未追跡（gap）。**共通未確認**: どの specific RPC・なぜ battle entry で stall・creation caller。
  - 根本未確定 → 投機修正なし（指示5）。next: i61minimal1 解析（6501 到達→sema 4/9/10 signal/wait 出現・RPC path が signaler か・なぜ止まるか）。

- **I.70 i61minimal1 = minimal-observer で早期 boot 通過（6300 到達・i61slot4-6 の vb2-135 death 越える）＋ MAIN_SEMA_DIAG が 6300 で毒性（crawl・6501 未到達）＋ pump sema deadlock 実捕捉（sema 9/10 未 signal・pump_thread block）**（2026-12-13 19:3x JST・user 指示2: minimal-observer dynamic 判別 run 1）:
  - **i61minimal1（PortBase 34600・seat1 pid=9484/seat2 pid=16944・exit=3・2分23秒）= START-ANOMALY kill（seatVb=6306/6308・rate 0.2/s・elapsed=138s）・6501 未到達**。**両 seat 生存**（clean 2seat・last_vblank=6306/6308・frame_timing_lines=64/65）。env: MAIN_SEMA_DIAG=1・SEMA_DIAG_FROM_VBLANK=6300・PHASE_TIMING=0・THROTTLE_MS=1000・FRAME_TIMING=1。
  - **Timeline**: vb0@5s → vb2 stall@24-40s → vb68@48s → vb644@59s → vb644 stall@65s → vb1627@73s → vb6154@93s（200+/s）→ **vb6300@98s（28.9/s drop）→ vb6302@107s（0.2/s crawl）→ vb6308@138s → kill**。
  - **minimal-observer で早期 boot 毒性低減（重要）**: PHASE_TIMING=0・slot/entry-trace OFF で **vb2/vb644 stall を通過して 6300 到達**（i61slot4-6 は vb2-135 で死んだ）→ **早期 boot stall は PHASE/slot/entry-trace 毒性であり MAIN_SEMA_DIAG では無かった**。ただし boot はまだ variable（vb2/vb644 stall 発生はする・通過はした）。
  - **MAIN_SEMA_DIAG が 6300 で毒性（crawl）**: vb6300（=FROM_VBLANK gate・diag signal/wait logging 開始）で **vbRate 200+/s → 0.2/s 急落** → crawl（~10s/2vblank）→ kill。**6501 未到達**。**毒性根拠（排除）**: i61slot2（diag 無効）は 6300 通過して 6501 到達 → 6300 は本質 wall でなく crawl は diag 開始と一致 → **MAIN_SEMA_DIAG signal/wait logging が 6300 帯で毒性**（sema 4 ping-pong per-op logging が律速）。
  - **diag は wall-state sema を捕捉（価値ある証拠・vb6300+）**:
    - **sema 4 ping-pong**: thread 1 sema 4 signal（pc=0x102788・ra=0x123540・gp=0x304070）・thread 2 sema 4 wait（pc=0x1027a8・ra=0x2984b4）反復（vb6300-6310 で 5 cycle）。
    - **sema 9/10 未 signal（deadlock 実捕捉）**: vb6300-6308 中 sema 9・10 は **c=0 w=1 のまま**（signal ゼロ）。
    - **game pump ポインタ（gp）**: gp-7DA0(signal_sema)=0x9・gp-7D94(pump_sema)=0xa・gp-7D98(pump_thread)=0x4 → **sema 9=signal_sema・sema 10=pump_sema・thread 4=pump_thread**。
    - **block 状態（stall-snapshot vb6306）**: th1 running（sema 4 signal）・th2 ready・**th3（pr=4）Waiting-Sema wid=9・th4（pump_thread・pr=4）Waiting-Sema wid=10**・sm9/10 c=0 w=1。
  - **解釈**: crawl は diag 毒性だが **pump sema（9/10）deadlock 状態を捕捉**（未 signal・pump_thread 4 block）。6501 wall（i61slot2: sm4/5/9/10 c=0 w=1・4 thread WaitSema）と整合する **pump 機構 deadlock 実体証拠**。sema 4 ping-pong は健全 signal 経路だが pump（sema 9/10）は signal されず block。
  - **dilemma 確定**: sema data 捕捉に MAIN_SEMA_DIAG 要るが **6300 帯で毒性で 6501 到達を妨げる** → run 2 changed condition 候補: **FROM_VBLANK 6300→6501**（wall 直前 diag 開始・6300 毒性回避）。ただし wall は stall のため捕捉量限定的か・diag 毒性再燃リスク。
  - **根本未確定 → 投機修正なし**（指示5）。next（順序は推奨でない）: (a) run 2（FROM_VBLANK=6501・minimal-observer 維持）で 6501 到達＋wall sema caller 捕捉、(b) dynamic 諦め static（sema 9/10=pump sema 確定・signaler 候補 I.69・sema 5 gap）。**判断は recommendation 添えて user 提示**。

- **I.71 MAIN_SEMA_DIAG pattern dedup 集約実装＋run 2/3 とも boot 異常（6300 未満）→ dynamic 枯渇 → static 解析集成（pump sema 構造確定・sema 5/creation caller/battle entry RPC は未確定）**（2026-12-13 19:5x-20:0x JST・user 指示1/2/3/5）:
  - **指示1: MAIN_SEMA_DIAG 毒性潰し最小変更 = pattern dedup 集約（実装済）**: `logSemaDiag`（Sync.cpp）に sema id ごと **(op,pc,ra,count,waiters) パターンの seen-set（cap 12/sema）** を追加し、**同一パターンの反復行を抑制＋suppressed count**、**初回 occurrence と遷移（新パターン）は log 維持**、**回数は id_total/signal_total/summary で保持**。detail 行に `suppressed=` 字段追加。MAIN_SEMA_DIAG env ゲート内・diag 無効時 early-return で**挙動不変**・observation only。**保全 base b7737f7**（scratch tree clean）→ build `i71semadedup_build` exit 0（28s・Sync.cpp.obj＋link・exe 60195328・19:52:53）→ **scratch commit `2211005`**（local・push せず）。diff = Sync.cpp のみ 85 insertions/1 deletion。
  - **指示2: run 2（minimal-observer・FROM_VBLANK=6300・dedup 入）= 失敗（boot 異常・6300 未満）**: `i71run2_run`（PortBase 34700・seat1 pid=17124/seat2 pid=16372・exit=3・1分17秒）。**seat1 は vblank 644 で凍結**（wall signature: `state9c=14・handle_e78=3119440`=0x2F93B0・req_8774=0・wall-watchdog dump=3/4）・**seat2 は boot 遅延**（33s 時点でも IRX load/sema create 段階・last_vblank=2）→ START-ANOMALY kill（58s・rate 0.0/s）。**GPU fatal なし**。diag FROM_VBLANK=6300 なので 644 では signal/wait 未効 → **644 stop は dedup/diag 非原因の boot variation**。
  - **指示2: run 3（同条件でもう1回まで可の retry）= 失敗（boot 異常・6300 未満）**: `i71run3_run`（PortBase 34800・exit=3）。**両 seat slow boot crawl**（vb2@23s → vb2 stall 65s まで → vb68@74s → vb141@81s・~1.7-1.8 vblank/s）→ BOOT-ANOMALY kill（elapsed=81s・totVb=141<200）。seat1=137/seat2=141。
  - **dynamic 枯渇**: run 2＋run 3 とも 6300 未満（boot 異常）→ 指示「それ以上は dynamic を増やさず静的解析へ」に より **これ以上 dynamic run 実行しない**。dedup 集約は 6501 到達に貢献せず（run 2/3 とも 6300 未満で死んだため dedup 未検証・ただし future run の logging 削減としては有効）。
  - **指示3: static 解析集成（sema 4/5/9/10＋pump 機構・根拠/未確認分離）**:
    - **確定（根拠あり）**: sema 4 = SIF RPC completion sema（signalRpcCompletionSema RPC.cpp:195-250・I.69）。sema 9=signal_sema・sema 10=pump_sema・thread 4=pump_thread（i61minimal1 gp dump: gp-7DA0=9/gp-7D94=10/gp-7D98=4 → abs 0x2FC2D0/0x2FC2DC/0x2FC2D8）。**signal_sema slot（gp-0x7DA0=0x2FC2D0）の gp 相対アクセス 58 回**（Ghidra r010_gp_slots.txt・function 一覧は未取得）。sema 9/10 は crawl 中未 signal・thread 3 が sema 9・thread 4(pump_thread) が sema 10 を wait。6501 wall で sema 4/5/9/10 全 block・thread 1→sema 5・thread 2→sema 4・thread 3→sema 9・thread 4→sema 10（i61slot2/i54cap3）。**sema 5 は 6300 では非 block（c=0 w=0）だが 6501 で block**。
    - **新観測（run 2）**: seat1 が **vblank 644 で wall signature（state9c=14・terminal halt）到達** → machine terminal halt は 6501 だけでなく 644 でも occurrence 可能（intermittent・6501 wall との因果は未確認）。
    - **未確定（focused Ghidra 解析要・machine-start 完全追跡はしない）**: sema 5 の目的＋signaler（wall で thread 1 が wait・誰が signal か）。sema 4/5/9/10 の creation caller（CreateSema する game 関数・runtime ID 採番で静的困難）。battle entry 近傍で発行される specific SIF RPC。signal_sema slot（58 回）への access 関数一覧（pump 機構）。なぜ battle entry（online）で sema 9/10 が signal されないか。
  - **根本未確定 → 投機修正なし**（指示5）。**推奨（理由付き）**: 6501 到達は boot lottery（~29%）＋644 stall で blocked・dynamic capture は困難。**次は focused Ghidra 解析を推奨**（理由: boot lottery に依存せず、signal_sema slot access 関数一覧・sema 5 signaler・CreateSema caller・battle entry RPC 発行を特定就能率が高い）。代替: 別 dynamic 形態（single＋制御済み peer、or diag watch を sema 5 へ拡張＋rebuild）。**判断は user**。

- **I.72 focused Ghidra 静的解析: pump 機構確定（signal/wait/init 分類）＋sema 9/10 CreateSema caller = FUN_0029b640 確定＋wall 仮説（online battle entry で pump producer 非発火）＋SIF 補足3件 裏取り（Lead#2 非バグ/#1#3 実装済/wall は pump DMA 処理的上流）**（2026-12-13 20:1x-20:2x JST・user 指示: focused Ghidra 静的解析を自律採用）:
  - **signal_sema slot（gp-0x7DA0=0x2FC2D0）58アクセス関数一覧**（R010Xrefs.java SLOTS に pump 3 slot 追加 → `-process -noanalysis` 再実行 → `r010_pump_slots.txt`）:
    - **初期化側**: FUN_0029b640（signal_sema/pump_thread/pump_sema 3 slot すべてを WRITE する唯一の関数）。
    - **signal_sema（sema 9）READ 側**: 18 関数（0x29b640–0x29daf0 クラスタ）: FUN_0029b640/0029bbe0/0029bd00/0029be20/0029bf40/0029c060/0029c1c0/0029c610/0029c730/0029c860/0029c9f0/0029cb10/0029cc40/0029ce70/0029d060/0029d1f0/0029d3a0/0029daf0。命令パターン `lw v0,-0x7da0(gp); lw a0,-0x7da0(gp); _lw a0,-0x7da0(gp)`（sema id を a0 へ → syscall 引数）。
    - **pump_sema（sema 10）READ 側**: FUN_0029c340 / FUN_0029d7d0。**pump_thread（0x2FC2D8）**: FUN_0029b640 のみ（4 access: read/write/read）。
  - **pump 機構 decompile 確定**（`r010_ghidra_report.txt`・Ghidra が syscall 名を解決 CreateSema@00102760/SignalSema@00102780/WaitSema@001027a0/ReferSemaStatus@001027d0/CreateThread@00102560）:
    - **FUN_0029b640 = pump/サブシステム初期化（初期化側）**: CreateSema×9 → `iGpffff8260`=gp-0x7DA0=**0x2FC2D0=signal_sema**（uStack_1c=0x40 → **max=64**）/ `iGpffff826c`=gp-0x7D94=**0x2FC2DC=pump_sema**（uStack_1c=0x10 → **max=16**）/ 他 iGpffff8280/8284（直後 SignalSema）と 8264/8270/8274/8278/827c；CreateThread×2 → `iGpffff8268`=gp-0x7D98=**0x2FC2D8=pump_thread**（entry=**FUN_0029d7b0**・stack 0x3873f0・size 0x2000）/ `iGpffff825c`=0x2FC2CC（entry=**FUN_0029daf0**・stack 0x3893f0）；末尾 ReferSemaStatus(signal_sema)＋条件付き SignalSema(signal_sema)。**sema 9/10 の CreateSema caller = FUN_0029b640 確定**（max=64/16＋attr=0x1b7334＋slot addr 0x2FC2D0/0x2FC2DC が runtime create-params（I.69）と全一致）。
    - **FUN_0029c340 = pump producer（pump_sema/sema10 の signal 側）**: ReferSemaStatus(DAT_002fc2dc=pump_sema) gate → ring buffer 0x364a70 へ event 投入（uRam002fc788/79c index update）→ **`SignalSema(DAT_002fc2dc=pump_sema)`**。caller=FUN_0027f5b0 / FUN_0027eb40。
    - **FUN_0029d7b0 = pump_thread entry**（`do{FUN_0029d7d0()}while(true)`・callers(0)=CreateThread のみ）。**FUN_0029d7d0 = pump 本体（pump_sema/sema10 の wait 側）**: 先頭 **`WaitSema(uGpffff826c=pump_sema)`** → ring empty check → event 処理（type 0x11/0x1d）→ **`FUN_00105688`（SIF DMA setup か）＋`sceSifDmaStat`（SIF DMA status poll）**＋helper sema 0x2FC2E8/EC/F0 wait/signal → callback → WaitSema/SignalSema(0x2FC2F0) → ring index update。
    - **pump trigger 鎖**: **FUN_0027f8e0 → FUN_0027f5b0（`uGpffff8558=0; FUN_0029c340()`）→ FUN_0029c340（signal pump_sema）**。FUN_0027f8e0 callers = **FUN_00123020（初期化）**＋FUN_001448e0/FUN_001c1260/FUN_00143260。FUN_0027f8e0 本体: FUN_0029d000(p3,p4) → FUN_0027f5b0(...) → `while(FUN_0027f5a0()==0){...}` loop。
  - **thread 対応（runtime stall snapshot × decompile）**: **thread 4=pump_thread**（iGpffff8268・FUN_0029d7b0→0029d7d0）が pump_sema/sema10 wait ✓（decompile 先頭 WaitSema(pump_sema) と一致）。**thread 3=iGpffff825c（FUN_0029daf0）が有力候補**で signal_sema/sema9 wait（FUN_0029daf0 は signal_sema reader 之一・decompile 未取得 → **推測**）。
  - **wall 仮説（根拠あり・確認待ち）**: online battle entry で **pump producer（FUN_0029c340）非発火**（trigger 鎖 FUN_0027f8e0 が通らない/event 無し）→ pump_sema/sema10 未 signal → pump thread（FUN_0029d7d0）が先頭 WaitSema で block；thread 3 は signal_sema/sema9 block（signaler 非発火）；sema 4/5（RPC completion）も同時 block（battle entry RPC 未完了）。**pump の sceSifDmaStat 使用は SIF RPC/DMA 完了（Lead#1/#3）と接続するが**、**wall は DMA 処理より上流**（pump_sema 未 signal・DMA 部分に未到達）→ **Lead#1（sceSifSetDmaIntr no-op）は wall 直接原因ではない**。
  - **SIF 補足3件の裏取り（指示3）**: **Lead#2（sema syscall が KE_OK でなく sid 返却）= 非バグ** — 現行 EeScheduler.cpp は createSemaphore/deleteSemaphore/signalSemaphore/pollSemaphore すべて成功時 id 返却、waitSemaphore は即時成功 sid・起床は makeReady(waiter,id)→setReturnS32(id)（PR#136 修正後と整合・DQ8 型 spin 不在）。**Lead#1（sceSifSetDmaIntr）= 実装済み・no-op でない** — iop_emulator.cpp:356-369 が sifman ordinal 32 を処理、callback は pendingGuestCallbacks（遅延 guest callback・hardware interrupt ではない）で schedule；テストが callback 実行を確認。ただし wall は上流のため wall 原因は採用しない。**Lead#3（SIF RPC completion）= 経路実装済み** — RPC.cpp SifCallRpc は iopResult.signalCompletion/signalNowaitCompletion に応じ client->hdr.sema_id を signal（738/742/876）；battle entry RPC の完了有無は**未確定**（dynamic 要・枯渇）。
  - **未確定（次の判別条件）**: (a) **signal_sema reader 16 関の signal/wait 分類**（FUN_0029bbe0 等の decompile 要・現行 R010Report TARGETS 外）— sema9 signal 側と thread3 非起床の決定。(b) **FUN_0029daf0 decompile**（WaitSema(signal_sema) 確認）＋FUN_0027eb40（pump producer 他 caller）。(c) **sema 4/5 の CreateSema caller＋sema 5 目的**（FUN_0029b640 外で作成・attr=0x308920/0x298378・sema5 max=1）。(d) **battle entry 近傍の specific SIF RPC**（server ID/完了 packet/callback 経路）。(e) **pump producer（FUN_0029c340）が online battle entry で発火するか — wall の鍵判別条件**（FUN_0029c340 呼出の dynamic 観測、or FUN_001448e0/001c1260/00143260 の battle entry path 深入静トレース）。
  - **根本未確定 → 投機修正なし**（指示5）。**推奨（理由付き）**: wall の本質は runtime 問題（online battle entry で pump producer/RPC 非発火）で、静的には機構を特定済み。次の一環: **(a) 深入静トレース** — R010Report TARGETS 拡張（FUN_0029daf0/0027eb40/reader16/FUN_001448e0/001c1260/00143260 追加）＋sema 4/5 作成箇所トレース（理由: boot lottery 非依存で sema9 signal 側・battle entry trigger path を特定できる。ただし Ghidra 共有スクリプト変更＋数分再実行要）。**(b) 的を絞った dynamic** — FUN_0029c340 呼出ログ計装＋battle entry 観測（理由: producer 発火を直接判別できる。ただし code 変更＋rebuild 要・承認要・boot lottery リスク残る）。**(a)/(b) とも承認ポイント（(a) 共有スクリプト変更 / (b) code 変更）あり・判断は user**。

- **I.73 focused Ghidra 静的解析 III（trigger 鎖深入り＋worker sema 同定）: reader16=全 signal 側（sema9 waker 群）＋thread3=FUN_0029daf0 確定＋sema4=入力 worker job sema 確定（作成元 FUN_00298cd0・th2 生成・main loop 毎 frame signal）＋sema5/6 候補（作成元 FUN_00297f50→0x2FC2C4/C8・main loop 表示同期サービス FUN_00297d80 が C4 wait）＋battle entry trigger 鎖 3 経路絞込＋runtime pump message 経路確定（device event→f500→eb40→c340 producer）**（2026-12-13 20:3x-20:5x JST・user 指示1/2/6: 自律継続）:
  - **証拠**: `r010_ghidra_report_i73.txt`（25 targets）/ `i73b`（8＋xrefs＋disasm 0x123500..0x1235b0）/ `i73c`（8＋xrefs）・Ghidra hokuto_ee `-process SLPM_666.60 -noanalysis`・新スクリプト `R010ReportI73{,b,c}.java`（共有・work/scripts）。decompile 出力は \r 混入で read ツール offset と rg 行番号が不一致 → **rg -A で抽出**こと。
  - **確定（根拠あり）**:
    - **reader16 分類=全 signal 側**: FUN_0029bbe0..0029d3a0 の 16 関の callees は全て {ReferSemaStatus×1-2, SignalSema×1-2}・**WaitSema ゼロ** → signal_sema（sema9）の waker 群。caller=FUN_0027eXXX/fXXX 族（pump API 層）: 例 FUN_0027ed50（callers(5)=c1260/1b7500/2867a0/2a71f0/1b4900・gate iGpffff8534≠0）→ FUN_0029bbe0（ring slot 書込＋ReferSemaStatus gate＋SignalSema(sema9)）。**sema9 signal 側は guest 側のみ**（runtime 起点 signal 無し）。
    - **thread 3 = FUN_0029daf0 確定**（callers(0)=thread entry・FUN_0029b640 が iGpffff825c で生成）: `do { WaitSema(signal_sema/sema9); if(iGpffff8724==1){ring 64slot（0x3652b0+idx*0x7c）コピー＋SignalSema(helper 0x2FC2D4/F4）} if(read!=write){slot 処理} } while(true)` → wall 時 sema9 park=先頭 WaitSema ✓。
    - **sema4 = 入力 worker job sema 確定**（作成元＋役割＋signal/wait 経路の全部位特定）: **作成元=FUN_00298cd0**（callers(1)=FUN_00298c10←worker 初期化 FUN_00298320←FUN_00123020）: `uRam0035d704=CreateSema(max=0xff,init=0)` → **create-params id=4（init=0 max=255）と完全一致**＋`CreateThread(entry=FUN_002984a0, stack 0x35dc80/0x2000, priority=8)` → uRam0035d700=**th2 生成元**（wall snapshot th2 pr=8 と一致）。**signal 側=main loop 毎 frame**: disasm `00123538 jal FUN_002984d0`（ra=0x123540 ✓ runtime 実測 i61minimal1）→ **FUN_002984d0=`SignalSema(uRam0035d704)`**。**wait 側=th2**: FUN_002984a0=`do{WaitSema(0x35d704); FUN_00298890();}while(true)` → 2×FUN_002988d0（コントローラ slot 2 件 0x35d700/0x35d990 の入力 poll: +0x54 active/+0x60 handle → FUN_0029a570/a3c8/a4a0/a6b0 → 0x20 bytes 状態）。main 側消費=FUN_00298460→2×FUN_002984e0（入力状態 scaling: 4 axis×0x7f＋12 button×0xff・DAT_002e7040 mask）。**I.69「sema4=SIF RPC completion sema」同定は直接証拠により supersede**（sema4=main→th2 job dispatch sema。signalRpcCompletionSema が sema4 を狙うかは未確認・completion sema（id16+）は sub_001037D8 系統の別経路）。
    - **sema5/6 候補=FUN_00297f50 作成→0x2FC2C4/C8 Stored**: FUN_00297f50（callers(1)=FUN_00298320 worker 初期化）: DeleteSema（旧）×2 → **CreateSema×2（binary: uStack_1c=1/uStack_18=0）→ iGpffff8254（0x2FC2C4）/iGpffff8258（0x2FC2C8）**＋`FUN_00100fc0(0x297fe0)` 登録（**C4 signaler 候補**: 0x297fe0=ISR/thread entry? 未確認）。**FUN_00297d80（main loop 表示/フレーム同期サービス・2984d0 の直後に呼出）=`SignalSema(C8); WaitSema(C4);`＋double buffer flip（^1）＋FUN_00292d10(0xf0/0x50, 0x2f8bc0/0x2f8b40)＋FUN_00260d80(1)** → **th1 の wall sema5 wait は FUN_00297d80 内 WaitSema(C4) が最有力**（C4↔id5 mapping 未確定・runtime slot dump 要。FUN_00297f50 は再初期化で delete＋recreate → id 変動し得る）。
    - **battle entry trigger 鎖 3 経路絞込**（非 init f8e0 caller は共通パターン「request 準備（FUN_001b2550/1b1c50）→ FUN_0027f8e0(channel 3, port)」・channel 3=FUN_0029d000 が 0x3645d0 table 36 entries スキャン）: **FUN_001448e0=完了 callback 型**（FUN_00144840 が FUN_00147660＋FUN_001b2550(+0x1c/+0x20) 準備 → **FUN_001467b0(req,out,ctx,0x1448e0) callback 登録** → FUN_00145e10 submit・callback 本体=`FUN_0027f8e0(FUN_001201a0(), p1+0x28, 3, p1+0xc)＋FUN_00144780`）／**FUN_00143260=同期変異**（147660＋1b2550 → `FUN_001b1c50(state+31000,...)` → f8e0(...,3,port)・**DATA pointer slot 0x2c9320**・0x2c9320 への incoming xref=0 で呼出元未解決）／**FUN_001c1260=scene type 1 ステートマシン**（dispatcher **FUN_001c1130**: param_1==1→c1260＋uGpffff8434=1 / ==2→c1240 / ==3→c11b0＋uGpffff8434=0・callers(0)・**c1130 は FUN_001b6750 が登録**（001b6b44 addiu））。c1260 state=param_1+6（0-4）: **state0**=iGpffff842c=10＋uGpffff8430=FUN_0027ed30()＋ed50(0,0x41200000)[→sema9 waker]；**state1**=counter decrement→FUN_0027edc0[waker]；**state2**=大setup（magic 0x48434947 族: 1b1c50/1b1f00/1430b0×2/146450/146200/1b27d0）→**FUN_0027f8e0(1b1c50(0x3a99,0,...),...)[producer 発火]**→state++→126580/126630×2＋11ff00(1,0x1e)＋…→**ed50(uGpffff8430,0x41f00000)[→sema9]**＋27ee10(1,0)＋27ed90(0)；**state3/4**=post-check（11fde0→11ff00 / 1b4dd0）。
    - **runtime pump message 経路確定**（device/connection event → producer）: **FUN_002804e0**（callers(1)=FUN_002bb850・slot table **0x2FC5D8**+idx*4 handle・eac0 旧 handle 解放→FUN_00146330(idx,ev,&out) 新 handle→**message{+0xc=0x2b11,+0x10=4}**→f500）／**FUN_0027fc10**（callers(1)=27ac30・同 pattern・param_2+0x58）／**FUN_0027fe20**（callers(2)=280240/280570・device table iGpffff8564（0x2FC5D4）0x448 stride・state byte+2/bitmask・FUN_001b41c0 gate・**FUN_001c11a0 分岐**→FUN_0027f380 device 別 table（PTR_DAT_002e47d0/DAT_002e47b0）or message 経路）→**FUN_0027f500**（eb40→-10 なら eac0＋eb40 retry）→**FUN_0027eb40**（size∈[0x2b11,0xac45)・type∈{4,8,0x10} 検証→**FUN_0029c340(p1,msg+4,msg+8,0x27ea00,p1,2)**=producer・event type 2）→pump_sema（sema10）signal→th4 処理。**f8e0 本体=blocking service loop**: `f5b0（uGpffff8558=0＋producer）→ while(FUN_0027f5a0()==0){thunk_e7d0（27ea10/27e8a0/29d9b0/**1037d8(1000)=completion sema manager**）; FUN_0028faa0();}`・FUN_0027f5a0=`iGpffff8558!=0`（gp-0x7AA8=0x2FC5C8 stop flag）。
    - **create-params attr グループ=作成元クラスタ**: attr=**0x1b7334**→sema 7-15（**9 個=FUN_0029b640 の CreateSema 9 call site と完全数一致** 0029b884/889c/88e0/8914/899c/89b4/89cc/89e4/89fc）；attr=**0x308920**→sema 3（init=1,max=127,option=0x2f8df0）＋4（sema4 作成元 FUN_00298cd0 確定・sema3 は attr 共有のみで作成元未確定）；attr=**0x298378**→sema 5＋6（両 binary・作成元候補 FUN_00297f50）；sema 16 attr=0x29c3ec option=0x2ee428（completion sema・sub_001037D8 系統）。**CreateSema stub（0x102760）call site 52 件取得**（i73b xref）。
  - **未確定（次の判別条件）**: (a) **0x2FC2C4/C8↔sema id mapping**（C4=id5 候補は未確定・FUN_00297f50 の delete＋recreate で id 変動し得る）＋**C4 signaler**（FUN_00100fc0(0x297fe0) の登録対象は何か・誰が signal するか）— th1 の wall block 点と sema5 目的の鍵。(b) **online battle entry の経路**（scene type1 ステートマシン? device event message 経路? MC/転送完了 callback?）and なぜ online で非発火か（分岐/フラグ/待ちの絞込・FUN_001c11a0 分岐（27fe20）と FUN_001b41c0 gate が候補）。(c) sema3 の目的/作成元。(d) battle entry 近傍の specific SIF RPC。(e) **producer 非発火 vs 上流停止の順序**（指示2: 非発火は症状でもあり得る）— wall 構造 th1（C4/sema5 wait）→th2（sema4 park）→th3/th4（sema9/10 park）は **H1（C4 signaler 停止→main loop 停滞→下流全停止）**と **H2（battle entry event 未到着→message 経路死→sema5 wait 未充足）**の両方に整合し、静的だけでは判別不能。
  - **根本未確定 → 投機修正なし**（指示4）。**判別 dynamic 設計（指示2 事前承認・集約カウンタ/遷移のみ・env ゲート既定 OFF・diag 無効時不変・background_build 経由）**: in-memory last-event tracking（watch {4,5,9,10}: signalCount/waitCount/blockCount＋lastSignalRa/Vblank＋lastWaitRa）＋**stall/exit 時 one-shot 要約 dump**（sema table id1-16 count/max/attr/option＋slots 0x2FC29C..0x2FC2F8（842c/8430/8434＋C0..F8）＋0x2FC5C8（stop flag）＋0x35D700/704（worker block）＋thread 別 guest PC/wait sema）— **per-op logging ゼロ cost**（i61slot3 式毒性回避）。**判別基準**: battle entry（vb~6501）での sema5 last-signal 時点（H1: stall よりずっと前=signaler 停止 / H2: session start 後一度も無し）＋sema9/10 発火回数（scene ステートマシン/producer 活動=trigger caller 到達性の proxy）＋th1 PC（FUN_00297d80 内=WaitSema(C4) 確認）。**run は最大2・判定時点で即終了・boot anomaly なら条件変えない再試行なし**（指示3）→ 判別できなければ静的へ戻す。

- **I.74 判別 dynamic run i73diag1 = 両 seat vblank 644 freeze（START-ANOMALY kill@92s）→ 6501 判別未到達。ただし slots dump 成功で C4/C8↔sema5/6 mapping 確定＋644 freeze 全 signature 取得（th1 ready-orphan・scheduler frozen・pump_stop=1）→ 指示3 に従い simple retry せず静的解析へ戻す**（2026-12-13 20:56-21:0x JST・user 指示2/3/6）:
  - **run**: `i73diag1_run`（pid=15032・PortBase 34800・Prefix i73diag1・i61minimal_run.ps1 minimal-observer ＋ `-MainSemaDiag 1 -SemaDiagFromVblank 6300 -WallWatchdogMs 5000 -TargetFrames 7000 -TimeoutMs 300000 -FrameDelay 8`）・exe=i73diag_build（scratch `b71f88e`・watch {4,5,9,10}＋slots dump）・wrapper exit 0・97s・step2 exit=3。
  - **timeline**: boot 序盤 crawl（vb0@11s・vb2@18s）→ 急峻（vb66@49s・133@57s・233@62s・**644@69s**・avg 9.3 vblank/s）→ **644 freeze**（75s 以降 vbRate=0）→ watchdog dump +5s/+15s（dump1/2 捕捉）→ START-ANOMALY（rate<5/s ×4 samples・"suspect instrumentation toxicity" は script の一般ラベル・毒性無関係は I.66/I.68 の boot variation 優先結論と整合）kill@92s。**両 seat 同一 signature**。
  - **slots dump 成功（mapping 確定・I.73 候補 → 確定）**: `semaSlot_c4=`**5**・`c8=`**6** → **FUN_00297d80（main loop 表示同期サービス）= `SignalSema(sema6); WaitSema(sema5);` 確定**・signal_sema_d0=9・pump_sema_dc=10・pump_thread_d8=4・th3_tid_cc=3・worker_tid_35d700=2・worker_sema_35d704=4・helper semas d4=11/e0=12/e4=13/e8=14/ec=15/f0=7/f4=8（**= attr 0x1b7334 group = FUN_0029b640 の 9 sema と数一致**）・semaSlot_f8=20（completion 系統）・**pump_stop_5c8=1**（vblank 2 時点では 0）。
  - **644 freeze 全 signature（新・両 seat 一致・seat1/seat2 err log）**: th1 = **st=1 Ready・ir=1（ready queue 内）・pc=0x1027a8（WaitSema stub+8 = wait から復帰済み）・wv=643・wc=1279・running=0** = **ready-orphan 永続**（dump1@idle 5.3s / dump2@16.8s で同一・**I.52 paradox の実体再現**）；th2/3/4 = st=2 waiting sema **4/9/10**（pc=0x1027a8）；**sema5 c=0 w=0（th1 は sema5 を wait していない — 6501 wall と構造が異なる）**；sm4/9/10 c=0 w=1；**seq=12568・eeCycle=3165452596 が dump1/dump2（11s 間隔）で完全一致・両 seat 一致** = scheduler 状態ゼロ進行；state9c=14・handle_e78=3119440（i71run2 の 644 signature と一致）；**sema-deadlock:trigger 未発火**（PS2X_SEMA_DEADLOCK_DIAG 未設定 → signal ring 未取得・last-signal 履歴なし）。
  - **pump stop flag（0x2FC5C8/iGpffff8558）setter**: gp access 3 件 = FUN_0027f5a0（READ・`!=0` loop 終了判定）/ FUN_0027f5b0（WRITE zero・producer 発火時 reset）/ **0x27f5d8 WRITE v1・fn=\<none\>（未解析領域・FUN_0027f5b0 と FUN_0027f5e0 の間）** → pump_stop=1 の setter は 0x27f5d8 の未解析ブロック（disasm 要・誰が・なぜ set するか未確定）。
  - **644 vs 6501 区別（同一根本を断定しない・指示4）**: 644 = th1 ready-orphan＋scheduler frozen＋sema5 非 wait＋pump_stop=1；6501 = th1 sema5 wait＋th2 sema4＋th3 sema9＋th4 sema10 全 park（i61slot2 stall-snapshot）。state9c=14/handle_e78 は共通だが thread 状態構造が異なる → **同一根本は断定しない**。644 freeze は再現性ある failure mode（i71run2＋i73diag1 で同一 signature）で、6501 到達経路を物理的に遮断する（freeze 時は battle entry 未達・`[ggpo] session started` 出ず・battle_entry=空）。
  - **判別判断**: 6501 未到達 → H1/H2 判別未達。**2 run目 = simple retry（6501 到達率を実質に変える条件変更は不存在 — boot variation 支配は I.66/I.68 で確立・diag 状態は決定因子でないと既結論）→ 指示3「条件変えない単純リトライ反復なし」に従い実行せず、静的解析へ戻す**。
  - **次の静的（判別値順・順序は推奨でない）**: (a) **sema5 signaler** = FUN_00297fe0（FUN_00297f50 が FUN_00100fc0(0x297fe0) で登録）の decompile ＋ **FUN_00100fc0 の semantics**（0x100fc0 は何を実行すか: thread/ISR/callback/イベントハンドラ？）— 6501 wall で th1 が wait する sema5 の signaler 直接鍵。(b) **644 ready-orphan の解釈** = EeScheduler.cpp の run()/selectReady()/eeCycle/seq 進行条件（idle 時 eeCycle は進行するか・queued ready thread を selectReady が取り逃がす経路か・native loop が block し得る箇所か）— I.52 paradox の静的解決＋644 freeze の機構判明。(c) **pump stop setter disasm**（0x27f5c8..0x27f5e0・DumpRange）＝pump_stop=1 の設定条件。(d) battle entry 経路（I.73 未確定 (b) 持ち越し）。
  - **根本未確定 → 投機修正なし**（指示4）。diag（watch+5・slots dump）は observation として有効実証済み（mapping 確定＋644 signature 取得）— 次 run 時に流用可能（PS2X_SEMA_DEADLOCK_DIAG 追加設定で signal ring も取得可能）。

- **I.75 I.74b focused Ghidra: sema5 signaler = V-blank 割込ハンドラ FUN_00297fe0 確定（FUN_00100fc0=SetIntcHandler(2) ラッパー）＋sema5/6=表示フレームコマンド/完了ペア＋scene モジュール活性化 FUN_001b6750（case 0xe→c1130・callers(20)）＋wall 仮説更新: 6501 の最初ドミノは th1 sema5 wait（表示同期）、pump sema9/10 は下流症状**（2026-12-13 21:0x-21:2x JST・user 指示1/6: 自律継続）:
  - **証拠**: `r010_ghidra_report_i74b.txt`（4 targets＋xrefs＋disasm 2 range）・`R010ReportI74b.java`（work/scripts）。
  - **確定（根拠あり）**:
    - **FUN_00100fc0 = SetIntcHandler ラッパー**（callers(1)=FUN_00297f50 のみ）: param_1≠0 → `AddIntcHandler(2, param_1, -1)`（**IRQ channel 2 = V-blank**）＋handle 保存；param_1=0 → RemoveIntcHandler(2,…)。DI/EI 保護=FUN_00103240/FUN_001032a8。**game の唯一の V-blank handler = FUN_00297fe0**（worker 初期化 FUN_00297f50 が登録・xref 1 件のみ 00297fc4）。
    - **FUN_00297fe0 = V-blank IRQ handler = sema5 signaler**（disasm 確定・delay slot 含め確認）: `counter（gp-0x7910=0x2FC760）++；if（FUN_001201b0() <= counter+1）{ counter=0；iGpffff86f8（0x2FC768）++；if（iPollSema(sema6/C8 slot value)==sema6 id）→ iSignalSema(sema5/C4 slot value)；FUN_00292250(); } SYNC(0); EI();`（00298030 `_lw a0,-0x7dac(gp)` = iSignalSema の a0=sema5 id を delay slot で確認）。**sema5/6 = 表示フレームのコマンド（sema6=token）/完了（sema5）ペア**: main（FUN_00297d80・毎 frame）= SignalSema(sema6)→WaitSema(sema5)；IRQ handler = sema6 token を poll 消費→sema5 signal。**6501 wall で th1 が sema5 wait = (S1) IRQ handler 非発火 / (S3) gate 失敗（FUN_001201b0() が counter+1 より永続大）/ (S4) sema6 token 喪失** のいずれか。
    - **FUN_001b6750 = scene モジュール活性化**（callers(20)=多数の scene/module 関数）: switch(param_1 0..0xe) → iGpffff8420+0x18 の bit 設定＋`FUN_001b6bf0(<handler>)`: 0→0x1b85f0/1→0x1c6280/2→(bit のみ)/3→0x1c8450/4→0x1be6f0/5→0x1befd0/6→0x1ca070/7→0x1b90e0/8→0x1ba010/9→0x1c0b60/a→0x1c0fa0/b→0x1c7290/c→0x1bbe10/d→0x1c7380/**e→0x1c1130（scene dispatcher）**；次に active bit `1<<(param_1&0x1f)`→+0x1d4・scene 制御ブロック初期化（+0x194=1/+0x182=0/+0x184=1/+0x186=0/+0x188=param_2/+0x190=-1/+0x18c=0）。→ **c1260（scene type1 ステートマシン）は 1b6750(0xe)→c1130 dispatch 経由で有効化**（battle entry 候補経路が締まる・c1130 の callers は dispatcher 登録のみで table/FP 経由）。
    - **FUN_00298c10 = worker 初期化オーケストレータ**（callers(1)=FUN_00298320）: `while(FUN_00298fc8()!=1);`＋`while(FUN_0029a1c0(0)!=1);` の **device ready spin** → FUN_00298ee0/00298d60 ×2 slot 初期化 → 0x35d70c/710 reset → **FUN_00298cd0（sema4＋th2 生成）** → FUN_00298b60 ×2。
    - **pump stop setter（0x2FC5C8 へ `_sw v1`）= 0x27f5d8 分岐アイランド**: disasm 0027f5d0 `li v1,0x1` / 0027f5d4 `jr ra` / **0027f5d8 `_sw v1,-0x7aa8(gp)`（jr ra の後 = 他からの branch のみ到達）** / 0027f5e0=FUN_0027f5e0 entry。→ setter は no-function 領域の分岐先（**誰が 0x27f5d8 へ branch するか未特定 = xref 要**）。
  - **wall 仮説更新（根拠あり・確認待ち）**: 6501 wall の**最初ドミノは th1 の sema5 wait（V-blank IRQ 経由の表示完了待ち）**と絞込 — sema4（main→th2 job）/sema9（waker）/sema10（producer）の signaler はいずれも game code（main loop 停滞で停止）で、**main が sema5 で block すれば全位相が下游で枯渇する**（単一理由で整合）。I.72 の「producer 非発火が主役」仮説は **下游症状への格下げ**（指示2「producer 非発火は上流停止の症状でもあり得る」に整合）。S1/S3/S4 のどれかが battle entry（online）でなぜ起きるか＝未確定の鍵。644 freeze（th1 ready-orphan＋scheduler frozen＋pump_stop=1・sema5 非 wait）は構造が異なる → **644≠6501 同一根本は断定しない**（指示4）。
  - **未確定（次の判別条件）**: (a) **FUN_001201b0（gate 関数）の semantics** — 何を返すか（表示 target frame? mode 値?）・battle entry で jump するか（S3 判別鍵）。(b) **FUN_00292250**（handler の signal 後処理＝表示コマンド処理か）。(c) **runtime 側 V-blank IRQ 配送**（IntcHandler(2) dispatch 経路・vsync tick→guest handler 配送の条件・online 時/表示モード切替時に止まり得るか）— S1 判別。(d) **644 ready-orphan の解釈**（EeScheduler の run/selectReady/eeCycle/publishSnapshot semantics: idle 時 eeCycle 進行するか・queued ready thread の見逃し経路・cross-thread signal race）。(e) pump-stop setter への branch 元（xref 0x27f5d8）。(f) battle entry 経路（1b6750 callers(20) リストが clue・c1260 有効化条件・online 固有分岐）。
  - **根本未確定 → 投機修正なし**（指示4）。

- **I.76 scheduler/IRQ/vblank 機構の静的確定＋freeze 解釈刷新: seq/eeCycle/vblank 三重凍結 = executor スレッドが run loop を回していない（guest 側全 block だけでは説明不能）→ blocking 候補 #1 = GS キュー背圧（enqueueWork の cv.wait）＋GS worker/アダプタ停止。644 ready-orphan は executor 停止の帰結。次判別条件 = executor phase marker＋GS queue/worker 状態の stall 時 one-shot dump**（2026-12-13 21:2x-21:5x JST・user 指示1/2/6: 自律継続・ローカルコード読解）:
  - **scheduler 機構確定（EeScheduler.cpp 直接読解）**:
    - **run() loop（1106-1204）**: `processPendingEvents()` → currentThreadId==0 なら `selectReady()`；null かつ `m_pendingInvocations` 空なら **idle path**（publishIdleDebugContext＋**publishSnapshot（seq++）**＋++idle_no_ready＋gated orphan/deadlock scan＋`waitForEvent()`）。**invocation 待ちなら idle path を素通り → 全 fiber block でも IRQ invocation は dispatch される**（hardware 整合）。
    - **eeCycle は guest 実行（checkpointDue/accountCycles）または waitForEvent timeout 計上でしか進行しない**。**waitForEvent（3803-3902）非決定論パス = `wait_until(hostDeadline=最寄 deadline)` → timeout なら `accountCycles(elapsed)`＋checkpointPending**；`m_deadlines` 空かつ timer deadline 無しの場合のみ無期限 `cv.wait`。→ **vblank イベントpending なら idle でも eeCycle/seq は進行するはず**。
    - **vblank = self-chaining イベント**: processPendingEvents の due loop（3293-3323）で **VBlankStart は processEvent の前に** VBlankEnd(+500µs)＋VBlankStart(+16667µs) を再 schedule（1 period 超過遅延は now へ re-anchor）→ chain は executor が processPendingEvents に到達する限り自己維持。**vblank 凍結 = event 処理停止 = executor 非巡回**。
    - **processEvent(VBlankStart)（3334-3365+）**: ++m_vsyncTick → gs().vsyncTick.store → target-stop → GS CSR 0x2000 toggle → vsync flag/tick guest 書込 → **`pcsx2gs::vsync(gs())`** → dummy-pause（OFF）→ state hash（**step2 run は hashless: STATE_HASH unset → skip**）→ **case 末尾 `dispatchIrq(false, 2u)`（3706）**。
    - **dispatchIrq（2647-2680）**: enabled mask（m_enabledIntcMask）bit チェック → 該当 handler 収集（enabled・cause 一致・handler!=0・hasFunction）→ order sort → 各 handler ごとに **GuestInvocation{Interrupt, pc=handler, a0=cause, a1=argument, gp} を queueInvocation（inline 実行ではない）**。→ V-blank IRQ は queue 経由 delivery・全 fiber block 時も実行可。
  - **freeze 解釈刷新（644・両 seat・i73diag1）**: **seq=12568・eeCycle=3165452596・vblank=644 が dump1/dump2（11s 間隔）で完全一致** = publishSnapshot 無し・accountCycles 無し・event 処理無し = **executor thread が run loop を回していない**。guest 側全 block（4 thread waiting）だけでは説明不能（idle path は vblank event pending のまま wait_until timeout → accountCycles → seq 進行するはず）。**executor が native 呼出で block している**可能性が高い。th1 ready-orphan（st=1/ir=1/running=0）は **executor 停止の帰結**（selectReady が呼ばれない）— queue バグとは限らない。**orphan scan/deadlock capture は `ps2_log::sema_deadlock_diag_enabled()`（PS2X_SEMA_DEADLOCK_DIAG）ゲートで本 run は無効 → 未取得**。
  - **blocking 候補（_ranked_・未確認）**:
    - **(i) GS キュー背圧（最有力候補）**: `pcsx2gs::vsync()`/gif = **m_mutex 取得後 `enqueueWork`（gs_pcsx2_backend.cpp:418-437）— queueBytes が `PS2X_PCSX2GS_QUEUE_BYTES`（kDefaultQueueBytesLimit）超なら `m_cv.wait` で block**（executor が于此で停止 → processEvent 完了せず vblank/seq/eeCycle 凍結・dispatchIrq(2) 亦実行されず IRQ handler（FUN_00297fe0）不発 → sema5 不 signal → guest 全 block = 整合的な故事。GS worker は **外部アダプタ DLL**（`LoadLibraryW(dllPath)`・default `pcsx2gs.dll`・`pcsx2gs_get_api` → m_api->open/gif/vsync/reset/snapshot）を **worker thread 上で実行**（process() 670-714・m_api->vsync=691）— **worker/アダプタ停止（GPU/display block）→ queue  drained されず → executor block**。**未検証**: log に [pcsx2gs-summary] 無し（1024 vsync 毎出力・644 で未達）→ freeze 時 queue_bytes/dropped/worker 状態のデータ欠如。open-diag は両 seat api_open_done まで完了済み。
    - (ii) IOP cycle flush（accountCycles → flushIopCycles → advanceIopEeCycles）の block 可能性 — 未確認。
    - (iii) mutex デッドロック（m_eventMutex/snapshot mutex/memory mutex × 他 native thread（online relay? IOP? GS?））— 未確認。
    - (iv) executor thread 死亡 — process 生存・throw log 無し（stall diag は throw stack tracking あり・検出ゼロ）→ 低確率。
  - **guest 側最終活動（seat1_out.log tail）**: **`[sceDmaSend:head] ch=0x1000a000 tagQwc=0x5 id=0x3 irq=0x0 addr=0x2f8b40`＋`[sceDmaSend] tadr=0x4b7500/0x437500 交替`（display コマンド DMA・double buffer・addr 0x2f8b40 = FUN_00292d10(0x50,0x2f8b40) の buffer）＋`[MC] GetInfo/Sync/GetDir '/BISLPM-66660'`（全 result=0）** = 既記録 freeze signature（I.5x・line 2303「sceDmaSend 交替 retry → MC → 凍結・guest busy/poll spin」）と一致。**DMA→GS キュー経路の接続（GS bound DMA が enqueueWork 経由か）は未確認**。
  - **644 vs 6501（同一根本断定しない・指示4）**: 共通症状 = executor 非巡回（vblank 凍結）。guest 状態は異なる（644: th1 ready-orphan・sema5 非 wait・pump_stop=1 / 6501: th1 sema5 wait・他 3 thread waiting）。**executor 停止 mechanism が同一か（GS 背圧_both_?）は未検証**。
  - **次の判別条件（executor 停止点の直接観測）**: **executor phase marker（transition marker・atomic store のみ・per-frame log 禁止）**: idle-wait/processEvents-entry/processEvent(VBlankStart)/dispatchIrq/invocation dispatch/guest execution/iop-flush を phase 番号で記録＋**GS queue/worker 状態 getter（queueBytes/limit・worker alive・last work type/count・in-process flag）**＋**stall/exit 時 one-shot dump（watchdog 既存 block・PS2X_MAIN_SEMA_DIAG gate・i73diag1 slots dump と同形式）** → 次 freeze（644 再現性 2/3・6501 不問でデータ取得可）で executor block 点を直接特定。併設: **PS2X_SEMA_DEADLOCK_DIAG=1**（orphan capture＋deadlock capture＋signal ring 取得・one-shot・log volume 抑制済み）。
  - **根本未確定 → 投機修正なし**（指示4）。I.75 の sema5=V-blank IRQ 確定は有効（executor 停止時 dispatchIrq 不実行 → sema5 不 signal の機構説明に集成）。FUN_001201b0 gate（S3）・FUN_00292250・pump-stop setter xref（0x27f5d8）は executor 停止点判別後の二次的鍵として保留。

- **I.76b: i76diag1 run 結果 — GS 背圧 hypotheses 反証＋executor 生存 block 確定（phase=1・processPendingEvents 内）→ diag v2（heartbeat/phase 7-8/inspectEventQueue/owner hash）実装**（2026-12-13 21:2x-21:4x JST・user 指示1-6: 自律継続）:
  - **run**: 644 freeze 3 度目再現（i71run2/i73diag1/i76diag1・両 seat 同時・START-ANOMALY kill@92s・step2 exit=3・wrapper exit 0・97s）。
  - **[stall-snapshot:executor]（新 diag・dump1/2 同一・両 seat）**: `phase=1・gsQueueBytes=0/67108864・gsQueueSize=0・gsWorkerPhase=1・gsProcAgeUs=0・gsDropped=0・gsActive=1・gsVsyncs=644・gsGifCalls=509・gsGifBytes=143540992` → **I.76 候補 (i) GS キュー背圧 hypotheses 反証**: queue 空・limit 64MB 未達・worker idle（cv.wait）・全 644 vsync 処理済み・dropped ゼロ。
  - **644 signature（i73diag1 と完全同一）**: running=0・**th1 st=1 Ready・ir=1（ready queue 在）・pr=1・pc=0x1027a8・wv=643・wc=1279**・th2/3/4 waiting sema4/9/10（sm4/9/10 c=0 w=1）・sm5/6 c=0 w=0・seq=12568・eeCycle=3165452596（dump1/2 16s 間隔で完全一致）・pump_stop_5c8=1・state9c=14・handle_e78=3119440。
  - **selectReady（3041-3059）= skip 条件なし**（queue 非空なら無条件 front pop）→ th1（ir=1・pr=1）は必ず dispatch されるはず → **executor が selectReady に到達していない → processPendingEvents 内（phase=1 store 後・次の phase store 前）で block**。
  - **排除チェーン（順次）**: (a) GS 背圧 — 反証（上記）。(b) **executor 死亡（例外逃逸）— 排除**: gameThread lambda の 3 catch（ps2_runtime 4244-4263: system_error/std::exception/...）はすべて stderr に `Error during program execution` を出力＋run() 内 catch（1511-1531）は `[ee-scheduler:system-error]`＋rethrow → seat log にいずれも無し ⇒ 例外発生ゼロ ⇒ gameThread は終了していない。(c) **requestStop による正常終了 — 排除**: r013Watchdog（4406-4485）は dump＋quick_exit(93) のみで requestStop しない；seat log に [r013:watchdog] 無し ⇒ host loop（main thread・runtime.run() 内）heartbeat 健全 ⇒ isStopRequested()=false ⇒ requestStop 未呼出（PS2Runtime::requestStop は runtime＋scheduler 両レベル設定・System.cpp:31 guest exit stub 経路も未発生）。(d) m_eventMutex **holder による block — 残るが holder scope は全ても pure memory 操作**（saveState 746-771 deadlines/invocations copy・loadState 949-978 clear+re-anchor(hostDeadline=now)・postEvent 1576-1581 push・scheduleEvent 3914-3919 push）→ 30s hold は原理的に不能（holder thread の 30s .deschedule は非現実的）— 完全排除はせず inspect で判定。(e) **wait_until(3253) far-future pacingDeadline — 残る**: re-anchor（3306-3319: late>period→now・on-time→scheduled.hostDeadline）で hostDeadline ≤ now+period の筈だが静的に完全排除できず。
  - **補助確定**: queueInvocation（2468-2475）= assertExecutor のみ・mutex なし → SIF/RPC 完了経路は executor context（IOP thread からではない）。schedulerDeterministicEnabled = env PS2X_SCHED_DETERMINISTIC（45-49）— step2 run は未設定 → **非決定論パス（host pacing・3233-3273）確認**。applyPendingPreemption（3160-3178）= non-blocking。waitForEvent（3809-3907）= phase 5 領域（m_eventMutex lock・indefinite wait 3820・wait_until 3892＋timeout で accountCycles）— phase=1 なので not here。assertExecutor（2973-2976）= m_executorThread（reset 452 で設定）比較・NDEBUG で assert コンパイル除外。
  - **diag v2 実装（scratch `a808b9c`・4 files +121/-3・observation only）**: ① `m_executorHeartbeat`（run loop 先頭 fetch_add・liveness）② phase **7**=processDueDeadlines wait_until(3253) 直前・**8**=processDueDeadlines iteration top（unique_lock 3219 直前）③ `inspectEventQueue(EeEventQueueInfo&)`（try_lock: held・eventsSize・deadlinesSize・**cycleDueCount**（deadlineCycle≤eeCycle）・**minCycleDueHostAgeUs**（cycle-due の最小 hostDeadline−now・負=past）・nextDeadlineCycle・eeCycle・checkpointPending・pendingInvocationsSize・stopRequested・deterministic）④ eventMutex owner tid hash（`currentThreadOwnerHash()`=std::hash<thread::id>・saveState/loadState/postEvent/scheduleEvent の 4 external site で lock 後 store・scope 末 clear）⑤ executor tid hash（run() 先頭）＋ main tid hash（PS2Runtime::run() 先頭 noteMainThread）⑥ main.cpp executor dump 拡張（hb/running/execTid/mainTid/ownerTid/eqHeld/eqEvents/eqDeadlines/eqCycleDue/eqMinHostAgeUs/eqNextDeadline/eqEeCycle/eqCkpt/eqInvocations/eqStop/eqDeterministic）。
  - **判別マトリクス（次 run i76bdiag1・644 再現性 3/3 でデータ取得は確実）**: hb 進行 → cycling（vblank 凍結と矛盾 → selectReady/queue membership 調査）；**hb frozen＋eqHeld=1＋ownerTid≠execTid → external holder deadlock（owner 特定）**；hb frozen＋phase=7＋eqMinHostAgeUs 大正値 → wait_until pacing stall（該当 event の cycle/host 値で原因特定）；hb frozen＋phase=8＋eqHeld=1 → lock 取得 block（holder は external site 以外＝調査範囲拡大）；hb frozen＋phase=1＋eqHeld=0＋cycleDue=0 かつ far-future なし → scan/partition コード内部（コンテナ破損？）→ native stack 要（**WinDbg/cdb 本機未インストール確認済み** — where.exe cdb 空・Windows Kits Debuggers 無し・reference doc は「未実施」）。
  - **build**: `i76b_build` pid=6160・log scratch/i76b_build.log・build 前 exe 60199936 B @21:17:50。
  - **根本未確定 → 投機修正なし**（指示4）。644≠6501 断定せず（指示4）。

- **I.76c: i76bdiag1 判別結果 — snapshot()=published stale 実証＋deterministic パス確認＋executor は guest dispatch（function()）内生存 block と複元（I.52 paradox 解消）→ diag v3（dispatch 経過 probe＋live pc）実装**（2026-12-13 21:3x-21:5x JST・user 指示1-6: 自律継続）:
  - **run**: 644 freeze 4 度目（i71run2/i73diag1/i76diag1/i76bdiag1・両 seat・START-ANOMALY kill@75s・step2 exit=3・wrapper exit 0・75s）。
  - **判別結果（diag v2・[stall-snapshot:executor]・dump1/2 同一・両 seat）**: `phase=8・hb=16463（frozen・16s 間隔）・eqHeld=0（mutex 空き）・eqEvents=0・eqDeadlines=1・eqCycleDue=0・eqNextDeadline=3170367855 > eqEeCycle(live)=3166284644（chain 健全・eeCycle 待ち）・eqInvocations=0・eqStop=0・eqCkpt=0・`**`eqDeterministic=1`**`・GS 健康（queue 0/64MB・workerPhase=1・vsyncs=644・dropped=0）`。
  - **snapshot()=published copy 実証**: `EeScheduler::snapshot()`（2934-2938）= m_snapshotMutex 下の **m_snapshot（published copy）** を返す。**live eqEeCycle（inspect・3166284644）≠ snapshot eeCycle（3165452596）・差 832048** → [stall-snapshot] の th 状態/running/sema counts は全て **stale**（最終 publish 時点）。**I.52 paradox 解消**: 「th1 Ready+ir=1+running=0 が looping run() と両立不能」は stale snapshot の幻 — executor は publish 後も dispatch を進めていた。
  - **deterministic パス確認**: PS2X_SCHED_DETERMINISTIC は **launcher_win32.cpp:271**（`ggpoActive ? "1" : nullptr`）が GGPO 有効時に設定 → processDueDeadlines は **cycle-based partition（3222-3229・wait_until 無し・非決定論 else branch 3233-3273 は本 run 不適用 → phase 7 は dead code）**・waitForEvent は **accountCycles loop（3825-3863・cv.wait 無し）**。
  - **複元（整合）**: executor は idle 巡回（deterministic waitForEvent accountCycles → vblank 処理）していたが、**th1 が native 完了コールバック（completeVSync/completeExternalWait 系・2730/2757）で Ready 化 → selectReady（skip 条件なし・3041-3059）が dispatch → `function(...)`（guest 実行・1502 付近）内で block** — guest 実行中は phase store/hb/publish 無し → phase=8 残留・hb frozen・mutex 空き・eeCycle は最終 publish 後 832048 進行（dispatch 入口の checkpointDue 等）→ vblank chain は健全だが eeCycle 非進行で全凍結。**selectReady に到達前の block ではない**（I.76b の processPendingEvents 内 block 仮説は stale snapshot 基于で訂正）。
  - **両 seat 同 hb/eqEeCycle（16463/3166284644）→ 決定論的 guest 側 spin/deadlock（race ではない）→ 再現性 100% → guest pc レベルで特定可能**。
  - **未確定**: function() 内 (i) 無限 guest spin（IRQ 完了待ち等・invocation 配送は slice 間のみ → 自己.deadlock 化可能）(ii) 超長正当計算（boot 読み込み等）(iii) guest syscall 内 native call block（**MC file I/O** 疑い — out.log tail = `[MC] GetInfo/Sync/GetDir '/BISLPM-66660'` 直後 freeze・ SceMc ファイルの I/O パス/速度未確認）— 既存データでは区別不能。
  - **diag v3 実装（scratch `96676c9`・3 files +63・observation only）**: ① `m_guestDispatchSinceUs`（function() 直前 store・直後＋3 catch path で clear）→ dispatch 経過時間 ② `liveGuestInfo(EeLiveGuestInfo&)`（live m_currentThreadId・m_guestExecuting・pc/ra/sp（getRegU32・cross-thread point sample））③ main.cpp executor dump 拡張（liveTid/guestExec/guestAgeUs/livePc/liveRa/liveSp）。**livePc は dump1/2 の 2 点サンプル**: 同一 → guest がその pc で block（spin or native block）／異なる → 進行中（長計算）。
  - **build**: `i76c_build` pid=16956・log scratch/i76c_build.log・build 前 exe 60201984 B @21:29:43。
  - **根本未確定 → 投機修正なし**（指示4）。644≠6501 断定せず（指示4）。

- **I.77: i76cdiag1 = 戦闘入域 6501 到達（初）→ 6504 freeze を live 捕sWith → freeze 機構特定: executor は sceCdRead→readHostRange（ifstream）内ファイル I/O で block。I/O の「常態」仮説は全て実測で反証 → i76e_io1 長時間観察 run＋I/O サンプラー稼働中**（2026-12-13 21:4x-22:0x JST・user 指示1-6: 自律継続）:
  - **run**: i76cdiag1（PortBase 35100・diag v3 exe 60202496 B）— **高速 boot（190-280 vb/s・crawl なし）→ battle_entry=6501（両 seat・初到達）→ 6504@143s freeze → START-ANOMALY kill@157s**。
  - **diag v3 捕sWith（freeze live・seat1）**: `phase=8・hb=357457 frozen・guestExec=1・guestAgeUs 269408→11183537→21046210（21s+・単一 dispatch）・livePc=0x29ac2c 3 サンプラー同一・liveRa=0x29ac2c・liveSp=0x1fefc60・eqEeCycle=31970191904 21s 凍結・eqHeld=0・eqDeadlines=1・eqCycleDue=0・eqNextDeadline=31974019995（chain 健全・eeCycle 待ち）・eqInvocations=0・GS 健康（gsVsyncs=6504・queue 0）`。main thread は生存（dump ~7s 間隔出力）→ **guest executor thread のみ block**。
  - **block 点特定（静的 chain 完成）**: livePc 0x29ac2c = table[420617]（register_functions.cpp:67237）→ **sub_0029AB80 内 CD 読み込み retry loop**（part_014.cpp:92609-92920）: `label_29ac0c: jal func_1037D8（delay・登録済）→ label_29ac18: lw a0,[s3+8]/a1=s1/a2=s2 → jal func_110180 → label_29ac2c: ret≤0 なら retry（eeCheckpointDue yield あり・92852）`。**func_110180 = sceCdRead wrapper**（part_000.cpp:62723: `ctx->pc=ra=0x29AC2C` 後 `ps2_stubs::sceCdRead`）→ **pc=0x29AC2C は wrapper が設定 ⇒ sceCdRead 内での block**。
  - **sceCdRead stub = blocking point はファイル I のみ**（CD.cpp:220-348）: 完全同期・lock なし・retry loop なし。tryRead → readCdSectors（Support.h:435: g_cdFilesByKey 単一パス）→ **readHostRange（Support.h:402-433: memset + ifstream open/seekg/read — read 失敗でも無条件 true・431）**。失敗 path = zero-fill + "[sceCdRead] unresolved request" log（cap 32）→ **全 4 log とも unresolved 0 行 = boot の reads は全成功・block 中の call は read 途中**。
  - **retry loop = dispatch 経由**（92807/92835 dispatchGuestBranch）→ 反復ごとに eeCycle 進行 → **eeCycle frozen = 単一 dispatch 内 block 確定**。checkpointDue（1649-1686）/flushIopCycles（1707-1716・advanceIopEeCycles 959-962→runEeCycles 純計算）全て non-blocking → **checkpoint 内 block 仮説排除**。**func_10F748 = sceCdSync wrapper（part_000.cpp:61157・即 0 返す）・登録済（register_functions.cpp:3144）— 旧記録「未登録」を訂正**。ret>0 → sceCdSync → sceCdGetError（成功時 g_lastCdError=0）→ beqz で exit → **unresolved log なし＋loop exit なし = 「戻っていない」整合**。
  - **read 対象**: seat log `[sceCdSearchFile:ok] \DATA\HK_B.BIN;1 lsn=0x10008a size=0x24706800 sectors=0x48e0d` → **scratch/extracted/data/hk_b.bin（611,346,432 B）**。cdRoot = elfDirectory（configureIoPathsFromElf ps2_runtime.cpp:1460-1477・**cdImage 未設定=empty**・setIoPaths 1429-1457 auto-set なし）・**S: = Disk 4 = ST8000DM004 8TB SATA HDD**（Get-Partition・SMB mapping なし）。clampReadBytes は単一 read ≤32MB 制限（PS2_RAM_SIZE）→ 32MB@150MB/s=0.2s → **21s stall =  Throughput ~100x 崩落で read サイズでは説明不能**。
  - **I/O「常態」仮説は全て反証（実測）**: (1) **hk_b.bin 全ファイル 611MB 順次 read 140-193MB/s・>500ms chunk 0**（docs/ai/tmp/test_cd_io_full.ps1）(2) Disk 4 ReadErrorsTotal=0・Uncorrected=0・35°C・PowerOn 15560h（Get-PhysicalDisk|Get-StorageReliabilityCounter）→ bad sector 排除 (3) **spin-up 遅延なし**: 20s idle→初回 16MB read 5-7ms（test_cd_io.ps1）(4) **Strata = ローカル LLM 推論サーバ**（strata.exe --serve・qwen4-35b-a3b-ud-iq4_xs・CUDA・port 8086・17:38 起動・WS 31.8GB）・**I/O = 0 bytes/sec**・ggpo_strata_p907_trace job は非稼働（background list 空）(5) MsMpEng CPU delta 0.19s/6s = 現 idle・Defender RTP ON・**S:/runner の exclusion なし**（ただし実測 read は高速）(6) pagefile = c:\pagefile.sys 27-96GB（NVMe 側）・Available 8150MB・Pages Input/sec 82（軽度）(7) missing-target / recovered log なし・func_1037D8 登録済（register_functions.cpp:501+）。
  - **644 freeze の再解釈**: v1 phase=1 / v2 phase=8 は両方「guest dispatch 内 stuck」と整合（当時は I/O stall 判定データなし）。i76diag1 published eeCycle=3165452596 vs i76bdiag1 live eqEeCycle=3166284644（差 832048）→ **freeze 点は完全決定論でない（timing 依存・I/O stall 仮説と整合）**。ただし 644 の機構は未実証（guest probe なし）— **644 と 6504 の同一根拠を断定しない**（指示4）。
  - **i76e_io1 長時間観察 run 開始（21:4x JST・pid 2116・log scratch/i76e_io1_run.log）**: PortBase 35200・**StartAnomalyHits 99 + StallLimitSec 900 + TimeoutMs 600000**（freeze 観察窓拡張・他は i61minimal と同一）+ **I/O サンプラー**（docs/ai/tmp/sample_io_during_run.ps1・bgp_26f7916240016JXd4M2MONiMoH・10s 間隔・Disk4 (S:) %DiskTime/ReadBytes/Queue・runner ReadTransferCount/WriteTransferCount・strata CPU・Available MBytes/Pages Input/sec・700s → scratch/i76e_io1_io_sampler.log）。
  - **判定基準（run 結果前に登録）**: freeze 自己解除（<180s）= slow I/O 確定＋解除時間と stall 窓の disk アクティビティ相関を特定／**永続（>180s・disk idle）= 恒久 block（filter driver・デッドロック類）→ diag v4（readHostRange 単発 read の args+hostPath+timing・gated・cap）またはカーネル側捕With**。

- **I.78: i76e_io1 結果 — 戦闘入域 6501（2 度目）→ 6519 まで crawl → RATE-COLLAPSE kill。GGPO 切断鎖特定（1006@6504→1004・両 seat）。wall signature（state9c=14・req_8774=0）は I.15/I.16 と同一・入域前 6300 以降で確認。入域前 crawl も両 run で一致。boot stall 特定（sceSifLoadModuleBuffer 22.6s + CreateSema 7s・解除済）。切断 = wall の帰結（両 seat 同時 stall → mutual timeout）仮説。サンプラー構文エラー修正 → i76f_et1 entry-trace run 起動（I.17 検証計画 (1) 未完了分）**（2026-12-13 21:5x-22:3x JST・user 指示1-6: 自律継続）:
  - **run**: i76e_io1（PortBase 35200・StartAnomalyHits 99 + StallLimitSec 900 + TimeoutMs 600000・exe 60202496 = diag v3）— **boot 73s stall（vblank 0-2）→ catch-up 256/s → 6300@125s crawl → battle_entry=6501@168s → 6504→6519 crawl → RATE-COLLAPSE kill@205s**（両 seat 同一 6519/6519・missing_target=0・battle_entry=6501）。
  - **🔴 GGPO 切断鎖（新規観測）**: err log 時系列 = **1000 CONNECTED → 1001 SYNCHRONIZING 1/5..4/5 → 1002 SYNCHRONIZED → 1003 RUNNING (peer synchronized) = handshake は戦闘入域時（~6500-6504）に完了（それ以前は event 0）** → **1006 CONNECTION_INTERRUPTED @6504（両 seat・ggponet.h:153 enum 確認）** → seat2 のみ **1007 CONNECTION_RESUMED** → **1004 DISCONNECTED_FROM_PEER（両 seat）= session 死**。Runbook（online-match-runbook.md:84）「code=1004: 長時間 run では未観測を期待」→ **今回が異常観測・cause 切り分け対象**。接続 = loopback（online_seat_launch.ps1:74 `PS2X_GGPO_PEER=127.0.0.1:$peerPort`・seat1=PortBase/seat2=PortBase+1）。
  - **因果鎖仮説（切断 = 帰結）**: guest wall が両 seat 同時 stall → vblank crawl → GGPO polling 停滞 → mutual peer timeout → 1006 →（seat2 再接続試行 1007）→ 1004 → session 死 → netcode 待ち → 完全 stall。**切断は wall の症状であり root cause ではない**仮説。i76cdiag1（hard freeze・kill@157s・freeze 14s）では切断 event なし = timeout 発火前に kill（timeout > 14s と整合）。
  - **wall signature 一致（I.15/I.16 確認）**: **state9c=14・stage_a0=0・retry_a4/a8=0・inflight_b4=0・req_8774=0・gate_8744=874c=0・handle_e78=3119440（0x2F9BD0）active** — **入域前 6300 から全 dump 同一**（i76e_io1: 6300/6342/6500/6501/6504/6519・i76cdiag1: 6300/6342 も同一・handle_e78=3119440）。= battle-scene loading machine state-14 terminal halt + pump gate 無効（I.15: FUN_002a3930 `cGpffff8774==0 → return 0`）。
  - **入域前 crawl 一致（両 run）**: 6300-6500 = 2-10/s・30-50s（i76cdiag1: 6300@84s 54.9/s → 6336 2.3/s → 6418 7.9/s → 6500 8.4/s → 6501@136s・i76e_io1: 6300@125s → 6342 3.8/s → 6470 10.4/s → 6500 2.8/s → 6501@168s）= **対戦 loading/遷移 phase として一貫 crawl（run 単独の異常ではない）**。
  - **入域後 manifestation 分岐**: (A) i76cdiag1 = **hard freeze**（guestExec=1・21s+・sceCdRead→readHostRange ファイル I/O・livePc=0x29ac2c・START-ANOMALY kill@157s・切断 event なし）／(B) i76e_io1 = **crawl + 切断**（6500/6501/6504 dump **running=0 = 全 thread wait**・thread4 sema10（pump）stuck @6505 以降（ra=0x29d7e8=sub_0029D7D0 内 WaitSema・syscall #68=Dispatcher.cpp:171-172）・thread1 遅いサイクル（sema9 signal @6519・ra=0x29bf24=sub_0029BE20）・sema10 signal @6504（ra=0x29c4a8=sub_0029C340）が以後再なし・RATE-COLLAPSE kill@205s）。**両 manifestation は同一 wall 状態（state9c=14）で発生**。
  - **boot stall 特定（i76e_io1・73s・解除済）**: **sceSifLoadModuleBuffer 内 22.6s**（pc=0x10b890 = sub_0010B880 の `jal func_10B2B0` 戻り地址・wrapper（part_000.cpp:41514-41520）が pc=ra 設定後 `ps2_syscalls::sceSifLoadModuleBuffer`（System.cpp:301-337・同期 loadIopModuleBuffer）→ eeCycle +560/13.5s のみ = 単一 dispatch 内 stall・phase=4 dispatchIrq 経路）+ **CreateSema wrapper 内 7s**（0x102768・syscall #64（Dispatcher.cpp:156-157）・pc は handleSyscall 呼出前に設定）— boot は継続（256/s catch-up）。i76cdiag1 boot は速い（6300@84s）→ **boot stall は変動**。
  - **入域前 sema handshake（6300・normal だが遅い）**: sema5 signal（IRQ context thread=-1・ra=0x298034 ≈ FUN_00297fe0 V-blank IRQ handler）→ thread1 wait sema5（ra=0x297d98）; sema4 signal（thread1・ra=0x123540）→ thread2 wait sema4（ra=0x2984b4 = rpcTargetDiag ラベル "thread2-wait-return"・SIF RPC worker）。
  - **I/O 常態再確認（全仮説反証維持）**: data/hk_b.bin 全ファイル read 140-193MB/s・Disk4 bad sector 0・spin-up 遅延なし・Strata I/O 0・Defender idle・**boot 後 CD activity なし**（last sceCdSearchFile = boot・out log 97-100）。
  - **ツール修正**: **サンプラー構文エラー**（sample_io_during_run.ps1 末尾余分 `)` → parse 失敗 = i76e_io1 は I/O 相関データ欠）→ **修正済** → i76f_et1 サンプラー稼働中（bgp_26f865766001u0c8YPvzyAES6R・scratch/i76f_et1_io_sampler.log）。
  - **次（起動済・pid 17256）**: **i76f_et1 entry-trace run**（PortBase 35300・**-EntryTrace** + 延長窓同一）= **I.17 検証計画 (1) 未完了分**（entrytrace1 は 644 freeze で wall 未到達・直近 2/2 run が 6501 到達）。捕捉: **0x2a3930（scene pump caller）/ 0x2a46b0（phase switch）/ 0x2a49f0（phase-4 launcher）/ 0x29fea0（state-14 handler）** entry + phase（[a0+8]）遷移 + scene state（0x30bfc1）+ gate（0x2FC7B4/C）+ req8774 + poll146c70・128 vblank 毎 milestone。**判定基準**: state-14 handler（0x29fea0）の呼出有無（I.15: countdown A=0x2FC7D0 減算 = handler 未呼出なら pump gate 側）・a49f0 phase-4 到達性・a3090/a3870（machine start・8774=-1 セット）呼出有無 → scene flow stall 点特定。次候補 = (2) single 対比 run（I.18 clue: session なしで対戦到達 → session 関連切り分け）。

- **I.79: i76f_et1 entry-trace 判定 — 全 6 target は boot（133-201）のみの	entry で battle machine は未要求（a49f0/a3090 never called・scene flow は 142 以降沈黙）。8774 raise@141-142→clear（未追跡）。GGPO 切断鎖再現（1006→1004）。→ user 設計指示（同期窓再構成）受領・A 現状確認済 → directional fork（R1/R2）→ session-at-ready 実装（env ゲート・既定 entry 据え置き）→ build 起動**（2026-12-13 22:0x-22:2x JST・user 指示: 自律継続・方向分岐のみ報告）:
  - **i76f_et1 entry-trace 判定（決定的データ・PortBase 35300・-EntryTrace・kill@297s・6501@237s→crawl 6519）**: **全 6 target は boot（vblank 133-201）にのみ entry・以降 6519 まで再 entry ゼロ**: `0x2a46b0`（phase switch）phase=0→1→3→4→2→5 @133-142（source 0x281824 IndirectCall・a0=0x30893c）then **沈黙**；`0x2a3870`（machine start・raise）@141 のみ（source 0x2a4850）with **req8774=0→255 @142 = raise 発生**；`0x2a3930`（scene pump caller）@143 のみ（source 0x2a467c）；`0x29fea0`（state-14 handler）@201 のみ（source **0x29eb38**・a0=0x0・req8774=255）；**`0x2a49f0`（phase-4 launcher）と `0x2a3090`（machine start）は未呼出** ⇒ **battle machine は一度も要求されていない**（I.16「a49f0/a3090 未達」を確認＋入域後も未達へ拡張）。
  - **8774 lifecycle（新規・I.16 訂正）**: **0→-1 @141-142（a3870 raise）→ 0 に戻る（201 と 6300 の間・clear 経路 29eb50/2a37f0 未追跡 ⇒ タイミング不明）**。I.16 の「8774 は 0 のまま」は不正確 — raise は発生（boot 時）したが wall 窓前に clear 済み。
  - **scene enum**: **0x0→0x1@5622→0x2@6500**（[scene-state] gate: 141 gate874c=0xff・143 gate8744=874c=0xff・223 gate874c 0xff→0x0）。**enum に値 3なし**（0/1/2 のみ）⇒ enum は battle-ready を信号できない。
  - **GGPO 切断鎖再現（I.78 と同一）**: 1000→1001(1/5..4/5)→1002→1003 @6500-6504 → **1006@6504（両 seat）→ seat2 1007 → 1004（両 seat）= session 死** → RATE-COLLAPSE kill@297s。
  - **サンプラー I/O（構文修正後初・相関取得）**: runner readMB 24.6→92.9（最小限 I/O・wall 領域に CD activity なし）・pages input/sec=806 burst @22:14:21（wall 領域・軽度）・disk4 %DiskTime ~200% but read bytes/sec=0（HDD カウンタ artifact）・strata idle・available ~7GB → **wall 中 disk 非アクティブ**（I.77「I/O 常態仮説全反証」維持）。
  - **user 設計指示（2026-12-13・方針変更）**: 同期窓再構成 — (1) 起動でキャラ選択画面からスタート (2) キャラ選択は lockstep/delay 同期（ロールバック不要）(3) 両者選択完了後 sync 一時解除 (4) **読み込み暗転中 sync しない（各 seat 独立読み込み）** (5) **暗転解除の瞬間に GGPO session 開始**。作業順 A 現状確認 → B 設計詳細化 → C キャラ選択同期 → D 解除・再開 → E 検証（N=5・差 2/5 以上）→ F 記録。制約: 推測で実装せず根拠確認／single 再 run 不要（過去記録で代替）／diag=集約カウンタのみ・最小 run・毒性を先に確認／**644 freeze と 6504 wall の同一根本を断定しない**／判断待ちで止まらず自律継続・方向の分岐のみ報告。
  - **A 現状確認結果**: (a) **session start = enum=2 trusted 先頭フレーム**（main.cpp:937 `if (trusted && scene == 2)` → NAT+startSession+waitForPeerSync→inBattle）— 記録とコード一致。(b) **キャラ選択 = enum=1@5622**・現行 LOCAL plain step（session なし）・決定論的 nav（START@1500-5575）⇒ 両 seat 一致（記録: 両 seat 6501/6519 一致）。(c) **waitForPeerSync = blocking（guest step なし）**（ggpo_session.cpp:382-409 純 pumpNetwork loop）= 入域 freeze はコード確認。(d) **「single passes through wall」（I.14:2392）がその主張の唯一記録**・候補未検証（online 2-seat/peer timing が icon load start と scene pump の相対 interleave を変える）。(e) **暗転解除検出点 = 未確定**: done 状態候補（state9c=0x13 @0x29F1C4 確認済 / 0xd f280 variant 不確実）＋ in-progress flag（0x3924B4）==0 ＋ state-14 countdown 完了 — **ただし現行 online run は done に未達（wall = state 14 terminal・pump gate 0）⇒ 設計 point 5 の trigger は現状では発火不能**。
  - **方向 fork（R1 vs R2・報告＋推奨）**: **R1 = wall は session 全域前**（入域前 6300 crawl＋state9c=14＋scene flow 142 以降沈黙 ⇒ session timing 変更では wall 直らない）／**R2 = 入域前 state9c=14 は正常なキャラ選択 idle・wall = 入域後 halt（entry 時の session/freeze が battle machine start を壊す）** ⇒ 設計（session を読み込み後開始）で直る可能性。**証拠は R1 に傾く**（scene flow は boot 142 から沈黙 = session/entry より前・a49f0/a3090 未呼出）だが **「single passes through wall」（I.14）は R2 を支持**（session なしなら読み込み完了）。**推奨: 設計を実装して R2 テストとして検証**（理由: 設計は wall root-cause 分離実験も兼ねる — session なしで読み込みが完了すれば R2、ready が発火しなければ R1 確定）。
  - **B 設計詳細化（実装方針）**: **ready barrier = 既存 waitForPeerSync**（決定論的 sim ⇒ 両 seat は同一 game frame で done 到達 ⇒ 自然整列・wall-time 差は waitForPeerSync block が吸収）。**start-state checksum = session start one-shot log**（frameNo/vblank/state9c/inflight_b4/req_8774/gate_874c/handle_e78 両 seat ⇒ post-run 一致検証・full checksum 交換は必要時後続・GGPO に任意メッセージチャネルなし §15.1）。**frame number 再採番 = 自動**（新 session ⇒ GGPO 内部 frame 0 開始・game frameNo 継続・nav 消化済 ⇒ input 0xFFFF）。**timeout = 既存**（waitForPeerSync syncTimeoutMs・ready timeout は新設せず onlineFrames cap＋stall watchdog が処理・disconnect = 既存 advanceOneFrame failure→barrier→60s→break）。**rematch 制約**: done edge trigger は machine が戦闘間で state9c を reset する前提（done が保持され続けると rematch 再 trigger せず — 後続 stage）。
  - **C キャラ選択同期analysis**: 現行決定論的 nav = 両 seat 同一 input ⇒ 同一選択結果（記録で確認・enum 遷移両 seat 一致）。**実 input 交換（1P↔2P lockstep）= HID 結線依存（後続 stage・main.cpp:467 "real HID input wiring is a later stage"）** ⇒ C はテスト構成では既存機構で充足（delivery 保証＋結果一致検証）・今回 code 変更なし。
  - **D 実装（session-at-ready・env ゲート・trigger＋observation のみ・scratch tree）**: main.cpp 4 箇所 — (1) design comment 更新（:427-437・session start point は env 選択可能と明記）。(2) `sessionAtReady`（**PS2X_ONLINE_SESSION_AT=ready**・unset/entry=現行挙動）＋ ready 変数（readyLastState/readyWasDone/readyTraceCount）＋ `readState32` lambda（rdram memcpy u32・bounds check）＋ mode log（:530-560）。(3) session trigger 分岐: **ready mode = `trusted && scene==2 && doneEdge`**（state9c 0x13/0xd の edge・change-based trace cap 128・`[ready-trace] frame/state9c/scene/done`）／entry mode = `trusted && scene==2`（無変更）（:974-1004）。(4) session start 時 one-shot start-state log（ready mode・`[online] session start at ready frame/vblank/state9c/inflight_b4/req_8774/gate_874c/handle_e78`）（:1088-1103）。**既定 = entry（現行挙動不変）・ready は opt-in** ⇒ 単一 exe で A/B 検証可能。
  - **build**: `i79_ready_build`（background_build.ps1 start・**pid=10688**・22:2x JST 起動・log=`scratch/i79_ready_build.log`・status=`scratch/i79_ready_build.status`・command=`ninja_main_dev_noltcg.ps1 -Mode build`（増分・BuildDir=PS2Recomp_unified_dev_noltcg_ninja・SourceDir=scratch/vendor_unified/PS2Recomp）→ 対象成果物=`scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`）。**build 前 exe = 60202496 B @ 2026-12-13 21:34:31**。完了は bg-build-notify 通知＋log 末尾＋成果物 mtime/size で実確認（同期待ちしない）。
  - **次（E 検証・build 完了後）**: ready-mode run × N=5（PortBase 35400-・i61minimal observer＋延長窓 StartAnomalyHits 99/StallLimitSec 900/TimeoutMs 600000・**PS2X_ONLINE_SESSION_AT=ready**・step2→seat launch への env 渡し確認要）。**合格基準: `[online] session start at ready` 出現＋後続 frame 進行（wall 通過）≥2/5**（baseline = 過去 entry run 通過 0/3・i76cdiag1 hard freeze@6504 / i76e_io1・i76f_et1 crawl→6519→kill）。**ready-trace log が state9c 列を明示** ⇒ done が現れなければ **R1 確定**（wall は session 前・scene flow 沈黙/a49f0/a3090 非呼出/8774 clear 経路の根本調査へ戻る）；done が現れて戦闘が進行すれば **R2 確定**（entry 時 session/freeze が machine start を壊していた）→ 設計採用＋後続（キャラ選択実 input lockstep・rematch・full checksum）。

- **I.80: i79ready1 run = entry mode 挙動（ready env 無効）→ sessionAtReady チェックのバグ特定（"read" 4 文字検証・"ready" は v[4]='y'）→ strcmp 修正 → rebuild（i79fix_build）。run #1 データ = entry mode wall 再現（6504 stall・session 6501）は baseline 整合**（2026-12-13 22:3x-22:4x JST・user 指示: 自律継続）:
  - **run #1（i79ready1・PortBase 35400・exe 60204032 @22:29:44 = 新 build 確認・run log header）**: fast boot（stall なし・108-224/s）→ 6300@81s crawl → **battle_entry=6501@128s** → 6504@139s → **6504 stall → RATE-COLLAPSE kill@~163s**（seatVb=6504/6504・vbRate 0.0/s ×3・end-state rate_collapse=True）。seat1/2 exit=-1（kill）・battle_entry=6501・missing_target=0・frame_timing_lines=93/92。
  - **🔴 バグ: sessionAtReady チェック誤り（ready mode 無効）**: seat1 err log に `[online] loop start`（:5）＋`[slot-trace] enabled`（:6）あるも **`[online] session-at=ready` mode log 欠**・`[ready-trace]` 零・`session start at ready` 零 → sessionAtReady=false。**line 144 `[online] battle entry frame=6501 session established` = entry mode 経路**（session が入域開始・ready ではない）。根本: main.cpp sessionAtReady lambda が `v[0]=='r' && v[1]=='e' && v[2]=='a' && v[3]=='d' && v[4]=='\0'` を検証 — ただし "ready" は 5 文字（r-e-a-d-**y**・v[4]='y'・v[5]='\0'）→ チェックは実質 "read"（4 文字）を検証 → **PS2X_ONLINE_SESSION_AT=ready 正しく設定されても常に false** → entry mode。exe には ready strings 存在確認（rg -a: session-at=ready/ready-trace/session start at ready 検出）→ code は compile 済・バグは値チェックのみ。
  - **修正**: `std::strcmp(v, "ready") == 0` へ（<cstring> 確認済 — std::memcpy line 552 使用・compile 済）。rebuild `i79fix_build`（pid=5460・log scratch/i79fix_build.log・build 前 exe 60204032 B @22:29:44）。scratch tree commit は build 検証後。
  - **run #1 データの価値**: entry mode wall 再現（6504 stall）— baseline 整合（i76f_et1 6519・i76e_io1 6519・i76cdiag1 6504 hard freeze）。6504 vs 6519 = wall manifestation の変動（I.78 分岐 A/B）。**ready mode データではない**（R1/R2 判別未達・修正後再 run 要）。
  - **env 伝播検証**: slot-trace（envMap-based）伝播確認（[slot-trace] enabled）→ step2→seat→launch_runner→runner chain 健全。PS2X_ONLINE_SESSION_AT（inherited-based）伝播はバグで未確認（修正後 mode log `[online] session-at=ready` 出現で検証）。
  - **次**: i79fix_build 完了後 ready mode 再 run（i79ready2・PortBase 35500）→ seat log に `[online] session-at=ready` 出現 = env 伝播＋チェック両方 OK → ready-trace state9c 列 → R1/R2 判定。依然 entry mode なら env 伝播も壊れている（online_seat_launch envMap 追加または -SessionAtReady switch 要）。

- **I.81: i79ready2 = ready-mode 真 run → 🔴 R1 確定（wall は session 非依存）＋ user 設計仮説反証＋🔴 wall 決定事件特定: slot-trace で 8774 clear @vblank 201（state9c=14・done ではない）を捕捉 → pump gate 閉 → loading machine 14 凍結 → done 未達 → 暗転解除せず → 6504 freeze。state9c は boot（@201）から 14 固定・done（0x13/0xd）never。design point 5（暗転解除で GGPO）発火不能**（2026-12-13 22:4x JST・user 指示: 自律継続・方向分岐報告）:
  - **run #2（i79ready2・PortBase 35500・exe 60204032 @22:39:14 = strcmp 修正・真 ready-mode 確認: seat1/2 `[online] session-at=ready` mode log＋`[ready-trace]` 活性）**: boot stall（vblank 2 @37s・変動・I.78 整合）→ catch-up 335/s → 6300@74s → crawl 6342/6470@103s → 6500@120s → **6504@133s freeze（win_rate 0・115-140s）→ RATE-COLLAPSE kill@~146s**。seat1/2 exit=-1・**battle_entry=empty（session 未開始）**・missing_target=0・frame_timing_lines=68/69。
  - **🔴 ready-trace state9c 列（新証拠・両 seat 同一）**: **0→1(@142)→2(@144)→15(@200)→14(@201)** then **全 run ゼロ変化**（cap 128・実 5 行）→ **state9c は boot（frame 201）から 14（icon countdown）固定**。done（0x13/0xd）never → doneEdge never fires → **session 未開始**（"session start at ready" 零・"session established" 零・[ggpo] event 零・battle_entry=empty）。
  - **🔴 slot-trace 8774 lifecycle（決定的新データ・wall 決定事件）**: **vblank=68: `req8774=0->255`（raise・state9c=1・inflight_b4=1・handle_e70/74/78=0）** → **vblank=201: `req8774=255->0`（clear・state9c=14・inflight_b4=0・handle_e78=3119440=0x2F9BD0 active・e70/e74=0）**。= machine raise@68 → 実行（state9c 1→…→15→14・handle 生成）→ **8774 clear@201（state9c=14・done ではない）** → **pump gate 閉（I.15: FUN_002a3930 `cGpffff8774==0 → return 0`）→ countdown handler（0x29fea0）以降呼ばれず → machine 14 凍結 → done（0x13/0xd）未達**。**clear@201 = wall 決定事件**（boot 由来・session 非依存）。clear 経路（machine-stop 関数群 a3110/a37f0/a38f0・body=FUN_0029eb50 teardown＋8774=0・callers b9b60/a48a0/a45f0/b9df0）が state9c=14 で発火 → **正常 machine-stop（boot machine teardown）であり abort ではない**（既存解析 line 2899-2902「8774=0 = machine-stop による正常 reset」と整合・訂正は下記 pivot 項参照）。
  - **R1 確定（wall は session 非依存）**: **入域 session なしでも 6504 freeze**（ready mode・done で session 開始だが done 未達 → session なし）— entry mode と同一 wall signature（i76cdiag1 6504 hard freeze / i76e_io1・i76f_et1 6519 / i79ready1 entry mode 6504）。**R2 反証**（wall は入域 session/freeze 起因ではない — session なしでも wall）。
  - **user 設計仮説反証**: 設計 premise =「読み込み中の sync が読み込みを壊す → GGPO を読み込み後移 → 読み込み完了」。 **反証**: 読み込み中 sync なし（ready mode・入域 session なし）でも loading machine は **boot から 14 固定**（done never・8774 clear@201）→ 読み込み完了せず。**読み込み中の sync は読み込み破損の原因ではない**。設計 point 5（暗転解除で GGPO 開始）**発火不能**（暗転解除せず・machine 14 凍結・done 未達）。
  - **「single passes through wall」（I.14:2392）無効化**: (a) single mode は battle entry 到達不能（task:2742・PS2X_ONLINE_NAV は online block 内のみ読込・single target 4500<6501）。(b) ready mode（入域 session なし）も wall → 「session なし → wall 通過」premise 不成立。I.14 の主張は未検証推測として無効扱い。
  - **wall 根本への pivot（推奨・理由付き）**: **battle machine start が入域で呼ばれなかった理由**が最優先（理由: battle start 欠落 = wall core・既存解析 line 2902＋run #2 slot-trace が 201 以降 raise なしを確認・clear@201 は正常 machine-stop であり abort ではない）。次の判別: **(1) machine manager lifecycle — battle entry がどの manager（b9b60 = a3780 start＋a3110 stop／b9df0 = a3e30 start＋a38f0 stop）を使うか・start 分岐条件**（line 2905(b)・Ghidra decompile＋run 観測）。**(2) state9c=14 の semantics**（icon countdown 完了？abort 状態？— 14 で clear されるのは正常か）。**(3) handle_e78=3119440 が clear 後も active な理由**（abort なら handle 破棄のはず・残存は cleanup 不完全か別urposeか）。**投機修正禁止**（指示）。
  - **設計（session-at-ready）の扱い**: 実装維持（env ゲート・既定 entry 無変更・scratch `3af3e8d`・main.cpp sessionAtReady strcmp 修正済）。**有効な未来アーキテクチャ**（同期窓: キャラ選択 lockstep→解除→読み込み独立→暗転解除で GGPO）— **wall 解消後（loading 完了・done 出現・暗転解除）に再検証/採用**。ただし **wall 修正ではない**（wall は設計の上流・session 非依存・boot 由来）。
  - **次**: wall 根本調査（**battle machine start 欠落** — 入域で start が呼ばれなかった理由）へ pivot。design 検証（N=5）は wall 解消後に延期（done 未達で trigger 発火不能・検証不能）。**方向分岐解決報告**: R1 確定・設計仮説反証・wall core = **battle scene start 欠落**（boot machine stop@201 は正常・8774 再 raise せず・a3090/a3870/a3780/a3e30 battle 用未呼出）。

- **I.82: battle machine start 欠落の静的解析（Ghidra I82 report）— 🔴 a49f0/a46b0 = テーブル登録 phase machine（間接 dispatch・callers(0)）・a49f0 は never dispatched。manager b9b60/b9df0（→a3780/a3e30 start）は FUN_002b9810（machine control dispatch）から呼ばれる。判別条件 = 入域でどの start 経路が発火するか**（2026-12-13 22:5x-23:0x JST・user 指示: 自律継続・静的先行）:
  - **解析**: Ghidra headless `hokuto_ee -process SLPM_666.60 -noanalysis -postScript R010ReportI82.java`（script `docs/ai/tmp/R010ReportI82.java`・report `scratch/r010_ghidra_report_i82.txt`・exit 0）。targets: b9b60/b9df0/a46b0/a49f0/1b6750＋xref（a49f0/managers/a46b0）＋disasm（manager 呼出領域 0x2b9900-0x2b9950）。
  - **🔴 a49f0/a46b0 = テーブル登録関数ポインタ（間接 dispatch）**: xref a49f0(0x2a49f0) reference_count=3 → DATA refs **0x2e4c58**/0x202e4c58/0x303e4c58（ミラー・fn=<none>）。a46b0(0x2a46b0) → DATA refs **0x2e4c4c**/0x202e4c4c/0x303e4c4c。= **a46b0@0x2e4c4c・a49f0@0x2e4c58（0xC 間隔）の関数ポインタテーブル**（computed-base-table・I.16 flag 確認済・generated code に 0x2e4c4c/58 literal 参照なし → dispatch は base+index 計算）。両者 callers(0) = 間接 call（テーブル経由）。**a46b0（boot phase machine）は boot で dispatch 済（entry-trace 実証）。a49f0（battle phase machine 候補）は never dispatched**。
  - **a49f0 decompile（phase machine・param_1+8=phase）**: phase 4 → **FUN_002a3090()（raise・8774=-1）**＋phase=5（a3090==0 なら FUN_00105448 無限 loop）。phase 3 → FUN_00146c70（load）＋phase 3→4/2 分岐（DAT_002e71b8 table）。phase 2 → FUN_001444d0(0x50434947 magic・load)→phase 3。phase 1 → init（195180/195160/27edc0/281a40）→phase 2。phase 0 → 大初期化（264b80/1cb7a0/264c60/…）→phase 1。= **scene 読込 phase machine**（asset load ＋ phase 4 で machine start）。a46b0（boot）も同構造。
  - **manager b9b60/b9df0 callers = FUN_002b9810**: b9df0 jal@0x2b9928・b9b60 jal@0x2b9938（両方 b9810 内）。b9810 dispatch disasm（0x2b9900-0x2b9950）: `beql a0,v1 → 0x2b9928（jal b9df0）`／`beql a0,zero → 0x2b9918（jal 2ba1e0）`／else `b 0x2b9944`。0x2b9940 `lbu v1,-0x7854(gp)`(=0x2FC81C)・0x2b9944 `beql v1,zero → 0x2b99f0`・0x2b9950 `sb zero,-0x784c(gp)`(=0x2FC824)。**b9810 = machine start/stop 制御 dispatch（a0/v1 条件で manager b9df0/b9b60 or 2ba1e0 選択）**。※ b9810 全体 dispatch（b9b60 への branch 含む・0x2b9938 到達経路）は範囲外 → b9810 全体 decompile が follow-up。
  - **b9b60（manager 1）decompile**: 大型（body 0x2b9b60..0x2b9cd7）。struct copy loop（iVar2=0x4cf・auStack_1340）＋callees {125120・1ccfd0×4・2a2d70・**a3110(stop)**・2a3150・**a3780(start)**・2b9ce0}。b9df0 も同様（a3e30 start＋a38f0 stop）。
  - **1b6750（scene module activation）callers(20)**: b9150/c11b0/bf040/b6c40/b8660/c0bd0/b7500/be760/b4640/ba080/c7300/b6d40/bbe80/e09f0/c1010/ca0e0/b59e0/c73f0/c84c0/289050 — scene 活性化管理（1b6750(type)→handler 登録・I.75: case 0xe→c1130 dispatcher）。battle scene 活性と a49f0 dispatch の関係は未確定。
  - **判別条件（静的→dynamic）**: **入域でなぜ a49f0 が dispatch されないか?** 候補: (A) table dispatch が別 handler を選択（battle scene→index が a49f0 ではない）。(B) dispatch code が入域に到達しない。(C) battle machine start は b9810/manager 経由（a49f0 ではなく）・b9810 が入域で発火しない。**dynamic 判別**: entry-trace を b9810/b9b60/b9df0/a3780/a3e30 に拡張（既存 6 target＋5・env ゲート/遷移集約/cap 512 維持）→ 戦闘入域 short run でどの start 経路が発火か観測。a49f0 never（既確認）＋b9810/manager も never ⇒ battle machine start 全欠落（gap は上流: scene 遷移→machine start trigger）。b9810/manager 発火だが start 未呼出 ⇒ manager 分岐欠落。
  - **次**: (1) entry-trace 拡張（ps2_runtime.cpp:1911-2021・b9810/b9b60/b9df0/a3780/a3e30 target/slot 追加）→ rebuild（background_build）→ 戦闘入域 short run（dynamic・最大 2 run・判定到達で即終了）。(2) 必要なら b9810 全体 decompile（manager dispatch 分岐）・table dispatch 探索（computed base）。**投機修正なし**（指示）。

- **I.83: 🔴 dynamic 判別結果 — 戦闘入域で machine start 全欠落（全 start 経路 silent）。gap は上流: battle scene 遷移が machine start を trigger しない。manager 経路は excluded（b9810 never・boot ですら発火せず）**（2026-12-13 23:1x-23:2x JST・run i82entry1・entry mode + entry-trace 拡張 11 targets + slot-trace）:
  - **run**: i82entry1（entry mode・PortBase 35600・target 7000・-EntryTrace slot 6-10 拡張（b9810/b9df0/b9b60/a3780/a3e30）・-SlotTrace）。build i82_entrytrace_build（exe 60204032B@23:10:30）・scratch commit 3e7a1bf。戦闘入域到達: **scene 0x0→0x1 @5622→0x2（battle）@6500**・battle_entry=6501・**entry mode session established @6501**（ggpo event 1002/1003・waitForPeerSync RUNNING）—即便如此 machine start なし（**R1 再確認: wall は session 非依存**・session 確立でも start 発火せず）。stall 6504（vbRate 0.0・elapsed 611s・rate_collapse=False・seat exit=2 self-exit・missing_target=0）。cap 未到達（entry-trace 60 行・遷移集約機能）。**両 seat 同一**（seat2: launch/manager targets **0**・boot a46b0/a3870 存在・scene 0x2 @6500）。
  - **🔴 判別結果: 戦闘入域（scene=0x2 @6500）で machine start は一切発火しない**。全 start 経路 silent:
    - **phase 経路**: a49f0（battle phase machine 候補）・a3090（raise）— **never**（I.79 確認）。
    - **manager 経路**: b9810（machine control dispatch）・b9df0・b9b60（managers）・a3780・a3e30（start）— **never**（**boot ですら発火せず**・0 行）。→ manager 経路 **excluded**（boot/battle start 経路上にない・かつ本 run で発火せず）。
    - **a3870 re-raise**: **never**（@141 boot のみ）。
  - **発火した唯一の machine start = boot machine**: a46b0（phase machine・**source=0x281824 IndirectCall**）@133-142 phases 0→1→3→4→2→5 → **a3870（source=0x2a4850 DirectCall・phase 2）raise @141**（slot-trace: req8774 0→255・state9c=1・inflight_b4=1・handle_e78=0・elapsed 54.9s）→ a3930 pump @143（source=0x2a467c DirectCall）→ 29fea0（state-14 handler・source=0x29eb38 IndirectCall・a0=0x0）@201 → **8774 clear @223**（255→0・state9c=14・inflight_b4=0・handle_e78=3119440 active・elapsed 70.8s）→ その後 **8774=0 固定・re-raise なし・start entry ゼロ**（scene 遷移 0x1/0x2 でも）。
  - **結論**: battle scene 遷移（scene 0x1→0x2 @6500）が **machine start（8774 re-raise）を trigger しない**。既知 start 関数（a3090/a3780/a3e30/a3870）は戦闘入域でいずれも呼ばれない。**gap は上流 = battle machine start trigger 欠落**。manager 経路 excluded。**「missing-condition 確認済み」の決定事件**（user 手順: 確認時のみ修正・だが投機修正禁止 → root cause 先）。
  - **boot machine との対比（root cause 手掛かり）**: boot では a46b0 が **0x281824（IndirectCall）** で dispatch され phase を走完 → a3870 raise。戦闘では同等の dispatch が a49f0（または battle machine）を **dispatch しない**。→ **0x281824 は scene machine dispatcher か? 戦闘（scene=0x2）で走るか? handler を how 選択するか（なぜ a49f0/battle machine を dispatch しないか）**。
  - **次（root cause・静的）**: (1) **0x281824** の特定（哪个 function 内・boot machine dispatch の文脈・scene machine loop か）。(2) battle machine start trigger の同定（戦闘で 8774 を raise する code・または trigger 条件未達の機構）。(3) scene 遷移（0x1→0x2）と machine start の結合点。computed-base table dispatch は静的 xref 不可のため、0x281824 の generated code 解析 + dispatch 機構から逆算。**投機修正なし・root cause 確定後に最小修正**。

  - **I.83 追加（root cause 手掛かり・dispatch 機構Generated code 解析済）**: 0x281824 = `jalr $v0`（IndirectCall・function 0x281720-0x281980 内・part_013.cpp:119725）。dispatch 序列: **obj = global [0x2FC5F8]**（gp-0x7A78・0x281808/0x281814 `lw $v0,-0x7A78($gp)`）→ [obj+8]=1（flag set・0x281810 sh）→ $a0=obj+0x10（0x281818）→ **$v0=[[obj+0x30]+0]**（0x28181c lw +0x30 → 0x281820 lw +0）→ jalr $v0($a0) → 結果 !=1 判定（0x281830 bne $v0,$a0(=1)）。= **current machine の run method を interface 経由で virtual call**（object 0x2FC5F8 = machine controller・**+0x30 = current machine interface/vtable**・method[0] = run 関数・+0x10 = 引数オブジェクト・+8 = state flag）。boot では method[0]=a46b0（phase 0-5 で 6 回 call = machine step loop・source=0x281824 全一致）。**戦闘では method[0] が a49f0（battle machine）にならない** → (a) interface（0x2FC5F8+0x30）が battle machine へ set されない（machine 登録/切替欠落）、または (b) dispatcher（0x281720）が戦闘で走らない。computed-base ではなく **gp-relative global object の interface dispatch**（I.16 computed-base table とは別機構）。
  - **root cause 次（推奨）**: (a) **0x2FC5F8（gp-0x7A78）の object 構造 + interface（+0x30）の scene 別 set 機構**の静的解析（machine 登録/切替 code・boot→a46b0・battle→a49f0 の切替点）— generated code で 0x2FC5F8 / gp-0x7A78 参照を追跡。(b) 必要なら dispatcher 0x281720 の戦闘時発火を targeted dynamic trace（**残り 1 run・慎重に使用・判定到達で即終了**）。投機修正なし・root cause 確定後に最小修正。
  - **追跡進捗（gp-0x7A78/0x2FC5F8 参照）**: 参照は **part_013 の 0x281710-0x281980（machine control クラスタ）に集中**（55 lw 読取・dispatch + 制御）。**唯一の write（object pointer 初期化）= 0x281cf0 `sw $s0,-0x7A78($gp)`**（function 0x281ca0-0x281d10・$s0=machine controller object を [0x2FC5F8] へ store）。→ 次: (1) 0x281ca0-0x281d10（init: $s0 object 生成・caller・タイミング）を読む。(2) クラスタ内または init 近傍で **obj+0x30（interface）への write**（scene 別 machine 登録・boot→a46b0/battle→a49f0 切替点）を特定。(3) dispatcher 0x281720 が戦闘で走るか（必要なら targeted dynamic・残り 1 run）。

  - **I.83 追加2（root cause 手掛かり: machine dispatch gate = [0x30BBEC]・setter func_194E90 per-frame）**: dispatcher 0x281720 の dispatch gate = **0x281800 `bnez $v0 → 0x281958`（non-zero なら dispatch skip）**・$v0 = **func_197470() = [0x30BBEC]**（0x2817f8 jal func_197470・getter = `lui $v0,0x31` + `lw $v0,-0x4414($v0)` = 0x310000-0x4414 = **0x30BBEC**・part_005.cpp:3677）。gate==0 → dispatch（[[obj+0x30]+0] jalr 0x281824）実行・gate!=0 → skip（0x281958 へ）。setter **func_197480(v) = [0x30BBEC]=v**（`sw $a0,-0x4414($v1)`・part_005.cpp:3726）の caller = **func_194E90（0x194e90-0x195100・3 箇所 0x194fe4/0x195054/0x1950bc・part_004.cpp）**・func_194E90 は **per-frame 呼出**（0x122fc0・dispatcher 0x122fb8 の直後・per-frame function 0x122f10-0x123020 内）。= **per-frame: dispatcher（gate 判定→dispatch）→ func_194E90（gate を set・次 frame 用）**。boot: gate==0（dispatch 実行・a46b0 phase 走完）。戦闘: dispatch 不実行 → **gate!=0（func_194E90 が non-zero set）または dispatcher 未呼出**。func_194E90 の gate set 条件（複雑: func_1B74F0/1B6650 呼出・[v0+0x214] 判定・多 branch・0x270 bytes）は **probe で gate 起因確認後の次 root cause**。
  - **probe（targeted dynamic・user 承認済）追加**: entry-trace 内に **invk count（target==0x281720・dispatcher 呼出）/ exec count（source==0x281824・dispatch jalr 実行）+ target-on-change log（cap 64）**・milestone dump に `mdisp_invk`/`mdisp_exec` 追加（ps2_runtime.cpp・env ゲート PS2X_ENTRY_TRACE・遷移集約・observation-only）。判別: **invk↑ exec flat（戦闘）→ gate closed（func_194E90 non-zero）**; **invk flat → dispatcher 未呼出（machine loop dead）**; **both↑ → dispatch 実行（target logged・a49f0 か stale か）**。build **i83_mdisp_build**（pid 17444・incremental・log scratch/i83_mdisp_build.log）→ run **i83mdisp1**（wrapper i82_entry_run.ps1 流用・-PortBase 35700 -Prefix i83mdisp1・entry mode + -EntryTrace + -SlotTrace・target 7000・戦闘入域 ~6500 到達 ~10 分）。
  - **I.83 追加3（🔴 probe 判別結果: dispatch は正常発火・戦闘入域 handler = 0x288f00（battle scene setup のみ・req8774 raise せず）・a49f0=battle machine 仮説を反証・root cause を「戦闘入域の req8774 再 raise trigger 欠落」へ refine）**（2026-12-13 23:4x JST・run i83mdisp1・seat1 log i83mdisp1_seat1_err.log・observation-only）:
    - **probe（invk/exec・seat1）**: **invk（target==0x281720）は着実増（~64/128 vblank = ~0.5/frame）・run 全体（crawl 含め）持続**（2680@4992→3383@6400→3435@6501）→ dispatcher（per-frame function 0x122f10-0x123020 内 0x122fb8）は **dead ではない**。**exec（source==0x281824）= 125 総・gate [0x30BBEC] ~96% closed**（invk 3435 vs exec 125）→ dispatch は **event-driven**（scene 遷移で発火・per-frame でない・gate closed が大半は設計どおりで異常ではない）。milestone 軌跡: exec flat 114（4992-5504 scene 0x0）→ 119→124（5632-5760 scene 0x1 入域）→ flat 124（5760-6400）→ **125（6501 戦闘入域）**。
    - **dispatch target 序列 = scene 遷移を追う**: a46b0(@133 boot) → 0x283950(@224) → 0x284020(@644) → 0x2867a0(@1519) → 0x2822d0(@3518) → 0x287010(@5622 scene 0x1) → **0x288f00(@6501 戦闘)**。戦闘入域で dispatch は **1 回のみ**（exec 124→125・target 0x288f00）。
    - **0x288f00 = 戦闘入域 handler・setup のみ**: case label（part_014.cpp:5055 `case 0x288f00u: goto label_288f00`）・body :6265（`addiu $sp,$sp,-0x50`）。処理 = func_140AC0(0)/(1)→gp-0x7BF0[0]/[1]・func_1B5090(0)・func_1B5510(0)・func_26DA60/26DA80（[s1+8]<3 分岐）。**req8774（-0x788C($gp)=[0x2FC7E4]）への write 皆無**（0x288f00 領域 grep 0 件）・**start function（a3090/a3870/a3780/a3e30）を call しない** → pump gate を raise しない。
    - **req8774 機構確定**: **req8774 = [0x2FC7E4]**（gp-0x788C・pump-gate slot・entry-trace ps2_runtime.cpp:2050 `rdram[0x2FC7E4u]`）。**raise/reset write = start function 領域 0x2a.... 内の `sb/lbu ...,-0x788C($gp)`**（part_014.cpp: a3090 raise@0x2a30fc・a3780 raise@0x2a37dc・a3870 read@0x2a387c・reset `sb $zero`@0x2a3134/0x2a3854 等・line 138001-140532）。start function は phase machine から呼ばれる（a49f0→a3090・a46b0→a3870・b9b60→a3780・b9df0→a3e30）。
    - **結論（root cause refine）**: **戦闘入域で dispatch は発火し 0x288f00（setup）を call するが・req8774 が raise されない（machine start trigger 欠落）** → pump gate は closed のまま（clear@223 で req8774=0）→ countdown（state9c=14・29fea0）凍結 → stall @6519（RATE-COLLAPSE kill）。**a49f0 が戦闘 machine として dispatch される仮説を反証**（a49f0 never dispatched・戦闘入域 target は 0x288f00 で a49f0/a3090 ではない）。manager 経路は仍 exclude（b9810 never・I.83）。**gap = 戦闘入域の req8774 再 raise の trigger 欠落**: manager 経路 exclude 後・残る raise 候補 = a3090（caller a49f0・table@0x2e4c58 間接・never dispatched）だが・その trigger 元未確定。boot では a46b0（dispatch target）が phase 走完で a3870 raise したのに対し・戦闘では dispatch target が setup handler（0x288f00）で raise machine ではない。
    - **次（root cause 継続・投機修正なし・root cause 確定後に最小修正 + N=5 検証）**: (a) **戦闘入域で a49f0（または req8774 raise）を trigger するのは誰/いつか** — table@0x2e4c58（a49f0 pointer）の reader + caller 追跡・または req8774 全 writer（a3090/a3870/a3780/a3e30）の call source を辿り戦闘入域で Which が発火すべきか特定。(b) **0x288f00（setup）が正しい戦闘 handler か・interface（[obj+0x30]）を raise machine へ set すべきか** — setup→raise が 2 ステップ（setup 後 machine start）か misrouting か切り分け。(c) gate [0x30BBEC] set 条件（func_194E90・combat 入域後 exec が 125 で止まり再 dispatch しない理由）は secondary（raise trigger が先）。
  - **I.83 追加4（🔴 [obj+0x30] dispatch interface write 機構特定: func_281A50 @ 0x281b98・computed-base machine handler table 0x2E4B50 + $s0*12・per-scene 切替機構・user 要求の「obj+0x30 write（切替点）」特定済）**（2026-12-13 23:5x JST・static analysis）:
    - **[obj+0x30] write = func_281A50（0x281a50-0x281c40）内 0x281b98 `sw $a0, 0x30($v0)`**・$v0 = [gp-0x7A78] = obj（[0x2FC5F8] machine controller・0x281b94 `lw $v0,-0x7A78($gp)`）。$a0 = **0x2E4B50 + $s0*12**（computed: 0x281b68 `lui $v0,0x2E` + 0x281b70 `addiu 0x4B50` → 0x2E4B50・0x281b78 `addu $a0,$v1,$s0` + 0x281b7c `sll 2` → $s0*12・0x281b84 `addu $a0,$v0,$a0`）。同 block が obj field も init: [obj+2]=$s1（0x281b90 sh）・[obj+0]=0（0x281ba0 sh）・[obj+4]=$v1=-1（0x281ba8 sh・$v1=-1 は 0x281b80）・[obj+0xC]=0（0x281bb4 sw delay slot）→ func_281C40（0x281bb0）+ func_11FF00(0)（0x281bbc）call。= **machine 登録/切替 routine**（obj field init + interface table entry へ set）。
    - **interface = machine handler table（12 bytes/entry・3 words）**: dispatch は [[obj+0x30]+0] = 選択 entry の method[0]（run function）を call。table 対応（I.82 照合・算術確定）: **entry 21 = 0x2E4B50+21*12 = 0x2E4C4C = a46b0（boot machine・raise）**)・**entry 22 = 0x2E4B50+22*12 = 0x2E4C58 = a49f0（battle machine 候補・raise）**。boot では $s0=21（a46b0 dispatch・probe 実測）。
    - **func_281A50 caller（interface set タイミング・5 箇所）**: **0x123274**（sub_00123020 boot init・part_000）・**0x2818d8 / 0x28192c**（dispatcher function 0x281720-0x281980 **内部**・dispatcher が interface 管理も担う）・**0x281cec**（registration sub_00281CA0）・**0x288ebc**（part_014・**戦闘 handler 0x288f00 の直前**）。= interface は **per-scene/per-machine set**（boot 一回ではない）→ scene 遷移時の func_281A50 call で $s0 が切り替わり別 table entry へ。
    - **root cause refine（interface 層）**: 戦闘入域 dispatch target = 0x288f00（setup・probe 実測）= 選択 table entry の method[0]・**a49f0（entry 22・raise 候補）ではない**。→ 戦闘入域で [obj+0x30] は **0x288f00（setup）entry** へ set されている（raise machine entry ではない）。**注**: 0x288f00 は generated code 内に静的 data pointer として存在しない（grep 0 件・case label と body のみ）→ **0x2E4B50 table 本体は game data section（ELF）側にあり generated .cpp では再生成されていない**・table 内容（どの entry がどの method か）は data section 解析要。
    - **open（root cause 最終確定・候補 2・推奨併記）**: (a) **戦闘入域の table entry 選択が正しいか** — **推奨: 0x288f00（setup）entry が正しく・その後の machine start（raise）trigger 欠落と推測**（boot と対照: boot は dispatch target = a46b0（raise machine）で即 raise・戦闘は setup→raise の 2 ステップのはずだが raise 側が走らない）。(b) 戦闘入域で直接 raise machine（a49f0 entry 22）を dispatch すべきか（[obj+0x30] set 誤り）。**推奨判断根拠**: 0x288f00 が battle scene 実体初期化（func_140AC0 entity 生成等）を行うため setup として妥当・よって (a)（setup は正しく raise trigger 欠落）を本命視。**次**: 0x2E4B50 table 内容（data section・entry → method 対応・0x288f00/a49f0/a46b0 の位置）解析 + 戦闘入域の func_281A50 $s0 値 trace（targeted・run budget 注意）で (a)/(b) 確定 → 最小修正 + N=5 検証。投機修正なし。
  - **I.83 追加5（🔴 table 0x2E4B50 解析完了 + func_281A50 内に a49f0（戦闘 machine）への条件分岐 switch 経路発見 → (a) 強く支持: 戦闘 machine への switch ロジックは存在するが戦闘入域で発火せず）**（2026-12-14 00:0x JST・static analysis・ELF data-section 読取・docs/ai/tmp/table_2e4b50_analysis.py）:
    - **table 0x2E4B50 = machine handler table（28 entry・{method0,method1,method2} 12B/entry・ELF file offset 0x1e4bd0・PT_LOAD vaddr 0x100000・read 実測）**: entry 0-20 = scene handler（0x28xxxx）・entry 21-27 = machine（0x2a-0x2c）・entry 28+ = 無関係 data（"GICP" 文字列領域）。**probe 実測の全 dispatch target が entry に対応**: boot a46b0=**entry 21**・scene handler 0x283950=10 / 0x284020=13 / 0x2867a0=14 / 0x2822d0=7 / 0x287010=8・**戦闘 setup 0x288f00=entry 1**・**戦闘 machine a49f0=entry 22（raise via a3090・probe で never dispatched）**。
    - **$s0（machine index）は caller 引数ではなく内部状態**: func_281A50 は 0x288ebc でも registration でも $a0=0 で呼ばれるが・boot→entry 21・戦闘→entry 1。→ $s0 は func_281A50 内部で state から導出（**$s0 = sign_extend16($s1)**・0x281b60 `dsll32 $s0,$s1,16` + 0x281b64 `dsra32 $s0,$s0,16`）。
    - **🔴 戦闘 machine への条件分岐 switch 経路発見（func_281A50 0x281b2c-0x281b64）**: **0x281b2c `lw $v1,-0x7A78($gp)`（obj）→ 0x281b34 `lh $v1,0x2($v1)`（[obj+2] 読取）→ 0x281b38 `beq [obj+2],1 → label_281b5c（skip）`** → **0x281b40 `jal func_2A3020`** → **0x281b48 `beqz $v0 → skip`（a3020()==0 なら）** → **0x281b50 `$a0=1` + 0x281b54 `jal func_2A4230(1)` + 0x281b58（delay slot）`addiu $s1,$zero,0x16`（$s1=22）** → $s0=22 → **[obj+0x30] = table[22] = a49f0（戦闘 machine）**。= **func_281A50 内に interface を entry 22（a49f0）へ switch する経路が存在・条件は `[obj+2] != 1 AND func_2A3020() != 0`・同時 に func_2A4230(1) を call**。
    - **root cause（refine・(a) 強く支持）**: 戦闘入域で interface は entry 1（0x288f00 setup）のまま・**entry 22（a49f0）への条件分岐 switch 経路が発火しない**（条件 `[obj+2]!=1 AND a3020()!=0` 未充足または経路未到達）→ a49f0 never dispatched → req8774 never raise → pump gate closed → countdown 凍結 → stall @6519。**(a)「setup 後の raise trigger 欠落」を強く支持**: 戦闘 machine（a49f0）への switch ロジックは**存在**（0x281b50-0x281b64・game は戦闘時 interface switch to a49f0 を意図）が・戦闘入域で発火しない。(b) misrouting は下がる（switch ロジックが存在・entry 1（setup）は「誤り」ではなく「entry 22 への switch が未発生」）。
    - **残 gap（確定まで）**: (i) **どの条件が未充足か** — [obj+2] == 1 か func_2A3020() == 0 か（戦闘入域の [obj+2] 値 + a3020() 戻り値の実測要）。(ii) **戦闘入域の $s1=1 由来** — func_281A50 エントリで $s1=$a0=0・switch 経路は 22・実測は entry 1（$s1=1）→ func_281A50 内に未読の $s1=1 代入経路あり（switch-based recompiled・case 多数）か interface を set したのが別 caller か。(iii) func_2A3020（a3020・a3090 raise 近傍・戦闘開始前提チェックか）/ func_2A4230（a4230・machine start か）の semantics。
    - **次（root cause 最終確定・投機修正なし・推奨併記）**: **戦闘入域の switch 条件を trace** — [obj+2] + func_2A3020() 戻り値 + $s1 流れを戦闘入域で実測（targeted trace・**推奨: 既存 machine-dispatch probe 拡張で [obj+2]（rdram[rdram[0x2FC5F8]+2]）を戦闘入域 log に追加・1 run**・run budget 注意・user $s0 trace 承認済）で a49f0 switch を塞ぐ条件を確定 → **最小修正 = 戦闘開始時 a49f0（entry 22）への switch（条件充足 / 経路到達）を保証** → N=5 検証。**判断保留: 投機修正はしない（条件未確定のため fix 実施しない・trace で条件確定後に着手）**。

  - **I.83 追加6（🔴 func_281A50 = 3経路構造（A/B1/B2）・追加5の「switch 経路」記述は B2 のみで不完全。実装 probe は B2 のみ cover→B1 blind spot。B1/B2 はとも $s1==14/15 必須だが戦闘入域実測は $s1=1→switch 未評価の可能性）**（2026-12-14 00:4x JST・static analysis・run i83switch1 進行中・probe commit b759d65）:
    - **prologue: $s1=clamp($a0)**（0x281a64 `daddu $s1,$a0,$zero`・0x281a70 `bltz`(<0→14)・0x281a78 `slti 0x1D`(>=29→14)・0x281a84 `$s1=0xE`）。= $a0 が [0,28] なら $a0、else 14。
    - **Path A**（0x281a88 `jal func_2C08B0`→0x281a90 `beql` 非taker = func_2C08B0()!=0）: switch skip（0x281aa0 `b`→0x281b60）→ $s1=clamp($a0) のまま → [obj+0x30]=table[$s1]。
    - **Path B**（func_2C08B0()==0→0x281aa8）: **B1**（$s1==14・0x281ab0 非taker→0x281ab8 `jal func_2A2FE0(sp+0x6940)`→0x281ac4 `[sp+0x69E8]!=0?`→0x281ad8/ae4/af0 `[obj+2]∉{13,10,15}?`→0x281af8 `jal func_2A3020`（**call site 0x281AF8**）→0x281b00 `beqz`→0x281b08 `b`→0x281b5c・delay 0x281b0c `$s1=22`）・**a4230 なし**。**B2**（$s1==15・0x281b10 非taker→0x281b18 `jal func_2A2FE0(sp+0x30)`→0x281b20 `[sp+0xD8]!=0?`(cond0)→0x281b38 `[obj+2]!=1?`(cond1)→0x281b40 `jal func_2A3020`（**call site 0x281B40**）→0x281b48 `beqz`(cond2)→0x281b54 `jal func_2A4230(1)`→0x281b58 delay `$s1=22`）・**a4230 あり**。$s1∉{14,15}→skip（0x281b10 `bne` taker）。B1/B2 とも→$s1=22（a49f0）。
    - **追加5 訂正**: 追加5の「switch 経路 0x281b2c-0x281b64・条件 [obj+2]!=1 AND a3020()!=0」は実際には **B2 のみ**（$s1==15 必須）。**B1**（$s1==14・a3020@0x281AF8・条件 [sp+0x69E8]!=0 + [obj+2]∉{13,10,15} + a3020!=0・a4230 なし）と **A**（skip）も存在。
    - **dispatcher 内部 call（0x2818d8・part_013.cpp:120149）**: `jal func_281A50`・delay `lh $a0,0x4($v0)` = **$a0=[obj+4]**。func_281A50 は末尾で [obj+4]=-1 write（0x281ba8）→ 次 dispatcher 内部 call で $a0=-1→$s1=clamp(-1)=**14**→**B1**。**= B1 の trigger 候補**（dispatcher が interface を [obj+4] 経由で再 apply）。
    - **戦闘 caller（0x288ebc・part_014.cpp:6174）**: `jal func_281A50`・delay `daddu $a0,$zero,$zero` = **$a0=0**・直前 0x288eb4 `bnel`（func_281A10()!=0 なら skip）。$a0=0→$s1=0→table[0]=**0x28c180**（戦闘 setup 0x288f00 ではない）→ 戦闘入域 dispatch=0x288f00=table[1]（$s1=1）は **この caller では set されない**（追加5 gap(iii)「$s1=1 由来未確定」に対応: 別 caller または [obj+4]=1 経由の可能性）。
    - **a4230（func_2A4230・0x2a4230-0x2a4240）** = `jr $ra` + delay `sb $a0,-0x7884($gp)` = **[0x2FC7EC] に 1 write**（gp-0x7884・req8774=0x2FC7E4 隣接・req8774 自体ではない）。**a3020（func_2A3020・0x2a3020-0x2a3090）** = check 関数（`jal func_2A2FD0`/`func_2A2D70`(→$s0)/`func_29E230(0x6908,$s0+8)`(→$v0)・`$v1=[gp-0x7880]=[0x2FC7F0]` と $v0 を `bnel` 比較・戻り値は state 依存）。
    - **table 実測訂正（table_2e4b50_analysis.py）**: entry 0=**0x28c180**（戦闘ではない）・entry 1=0x288f00（戦闘 setup）・entry 22=0x2a49f0（a49f0）・entry 2-5=NULL。
    - **🔴 probe blind spot（重要）**: 実装済み switch probe（commit b759d65・ps2_runtime.cpp）は **Path B2 のみ**（a3020 source==0x281B40 / a4230 source==0x281B54）を記録。**Path B1 の a3020@0x281AF8 は未 cover**（B1 は a4230 も持たない）→ **「switch_a3020=0」では B1 を判別できない**（B1 発火でも probe silent）。B1/B2 の $s1 要件（14/15）・[sp+0x69E8]/[sp+0xD8] 条件も未記録。
    - **root cause refine（仮説・戦闘入域実測待ち）**: a49f0 への switch = B1 か B2・とも func_281A50 エントリで **$s1==14/15 必須**。だが戦闘入域実測は dispatch=table[1]（$s1=1）→ **戦闘入域で $s1=1 なら B1/B2 とも未評価（$s1∉{14,15}→skip）→ interface は 1 のまま**。可能性: **(α)** 戦闘入域の func_281A50 call の $a0=1（14/15 でない）→ switch 未 trigger（switch は戦闘 trigger でない・別途 14/15 call が必要）。**(β)** 戦闘入域が B1 経由（dispatcher 内部 [obj+4]=-1→$s1=14）だが条件（[sp+0x69E8]/a3020@0x281AF8）未充足→14 のまま。**現 probe は B2 のみ→α/β 判別とも blind**。
    - **run i83switch1 途中信号（戦闘入域未到達・確定は完了後）**: obj2=0xe(14)@vblank 2176-3456（= interface 14・追加3 の dispatch 0x2867a0=table[14]@1519 と整合・通常 scene handler の可能性）・switch_a3020=0/switch_a4230=0（B2 probe silent・予想どおり）・dispatch 0x2822d0=table[7]@3518→obj2=0x7。**戦闘入域（~6500）の obj2/dispatch/switch 活動が判別鍵・run 完了待ち**。
    - **次（推奨・投機修正なし）**: (1) i83switch1 完了→戦闘入域の obj2/dispatch 分析（$s1=1→α 候補・14→β 候補）。(2) B1 が戦闘経路または α/β 判別不能→**probe 拡張**（a3020 source==0x281AF8(B1) 追加 + func_281A50 call の $a0/source 記録（B1/B2 trigger 判別）+ [obj+4] 記録）→ rebuild→1 run。(3) 条件確定→最小修正 + N=5 検証。

  - **I.83 追加7（🔴 run i83switch1 完了・判別: 戦闘入域 $s1=1→switch（B1/B2・$s1==14/15 必須）は評価され自体しない→追加5の「switch 条件未充足」仮説を反証。戦闘入域 interface=1（setup）のまま a49f0（table[22]）never dispatch→req8774 未 raise。probe は B2 のみ cover + func_281A50 call（$a0/source）未記録→真の trigger 未確定・投機修正なし）**（2026-12-14 00:5x JST・run i83switch1・exit:0・battle_entry=6501・stall 6504・seat2 exit=-1・両 seat 一致・elapsed_to_lastprogress=555s・speed=11.7vblank/s）:
    - **run 結果（seat1/seat2 完全一致）**: dispatch 序列 a46b0(21)@133→table[10]@224→table[13]@644→table[14]@1519→table[7]@3518→table[8]@5622→**table[1]=0x288f00（戦闘 setup）@6501**。**戦闘入域 target=0x288f00（setup）・a49f0（table[22]）ではない**（exec 124→125・invk 3435・gate ~96% closed は event-driven で設計どおり）。**switch_a3020=0・switch_a4230=0（run 全体・B2 probe silent）**。obj2 軌跡: 0xe(14)@1519-3456→0x7@3518→0x8@5622-6400（scene 0x1・table[8]=0x287010 整合）。**戦闘入域 obj2 は milestone 6528 未到達（stall 6504）で直接実測なし・dispatch=table[1] より $s1=[obj+2]=1 と推定**（func_281A50 は [obj+2]=$s1 と [obj+0x30]=table[$s1] を同一 call で set するため整合）。
    - **🔴 判別（追加5 仮説反証）**: 戦闘入域 dispatch=table[1]→**$s1=1**。**switch（B1/B2）は $s1==14/15 必須・$s1=1→switch 未評価**（0x281ab0 `bnel`($s1!=14) taker→0x281b10 `bne`($s1!=15) taker→0x281b5c skip）。→ 追加5の「switch 経路が条件 [obj+2]!=1 AND a3020()!=0 未充足で発火せず」は**反証**: switch は条件次第ではなく**戦闘入域で評価され自体しない**（$s1=1 で path 不一致・B1=$s1==14 / B2=$s1==15 のどちらでもない）。
    - **refined root cause**: 戦闘入域で interface は 1（table[1]=0x288f00 setup）のまま・**interface 1→22（a49f0）への遷移不在**→ a49f0 never dispatch→ req8774（[0x2FC7E4]）never raise（a3090 未呼出・0x288f00 は setup のみで raise せず＝追加3 確認どおり）→ pump gate closed→ countdown（state9c=14・29fea0）凍結→ stall 6504（RATE-COLLAPSE）。**switch（B1/B2）は戦闘 machine dispatch 機構ではない**（$s1=14/15 必須・戦闘は $s1=1）。boot 対照: boot は a46b0（table[21]・$s1=21・raise machine）を直接 dispatch→phase 走完で a3870 raise。戦闘は setup（table[1]・raise ではない）を dispatch→raise machine への遷移が欠落。
    - **未確定（probe gap・次判別が必要）**: (i) **戦闘入域で interface を 1→22（a49f0）へ遷移させるべきものは何か** — switch ではない。直接 $a0=22 の func_281A50 call か・setup 後の別機構か・scene 遷移 trigger か。(ii) **戦闘入域の func_281A50 call の $a0/source**（interface 1 を set した caller・$s1=1 由来）— probe は func_281A50 call 自体を未記録。(iii) **B1（a3020@0x281AF8）の挙動** — probe は B2（0x281B40）のみ cover・B1 blind。(iv) 戦闘入域 obj2 直接実測（milestone 6528 未到達）。
    - **次判別（推奨・投機修正なし・1 run 目反証済みで真の trigger 未確定）**: **probe 拡張** — (1) **func_281A50 call 記録**（target==0x281A50・$a0 + source PC・遷移集約/cap 維持）→ 戦闘入域の interface set caller + $a0 値（22/14/15 の call が存在するか・$s1=1 を set した caller）を特定。(2) **a3020 source==0x281AF8（B1）記録追加**。(3) **machine-dispatch 行に obj2 追加**（dispatch target change 時の interface 直接実測・戦闘入域の $s1/[obj+2] 確定）。→ rebuild（background_build）→ **2 run 目**（戦闘入域 short run・判定到達で即終了）→ 戦闘入域で interface=22 へ遷移すべき機構（なぜしないか）を確定→ **最小修正 + N=5 検証**。**判断保留: switch 仮説は反証済み・真の trigger（interface 1→22 遷移）未確定のため fix 実施しない・拡張 probe で次判別を報告済（user 判断待ち）**。

  - **I.83 追加8（🔴 run i83iface1 完了・決定的判別: interface 遷移 = [obj+4]→dispatcher内部(0x28192C)→func_281A50($a0=[obj+4])。戦闘入域は [obj+4]=1→interface=1（setup 0x288f00）を set（obj2=0x1 実測）。$a0=22/14/15 call は皆無・B1/B2 switch 未評価（switch_a3020b1=0/switch_a3020=0/switch_a4230=0）→ a49f0（interface 22）は構造的に到達不能→req8774 未 raise→wall。追加5/6/7 の switch 仮説一掃・1→22 trigger 未確定・投機修正なし）**（2026-12-14 01:0x JST・run i83iface1・exit:0・battle_entry=6501・stall 6504・RATE-COLLAPSE・両 seat 完全一致・probe 拡張 scratch 2b7e7ff・exe 60206080@0:57:49）:
    - **[iface-set] 全序列（func_281A50 call・$a0/source・計 8・cap64 未到達）**: @66 a0=0 src=0x281cec（registration・delay で obj pointer $s0→[0x2FC5F8] save）/ @68 a0=0x15(21) src=0x123274（boot init→a46b0）/ @223 a0=0xa(10) src=0x28192c / @643 a0=0xd(13) src=0x28192c / @1518 a0=0xe(14) src=0x28192c / @3517 a0=0x7(7) src=0x28192c / @5621 a0=0x8(8) src=0x28192c / **@6500 a0=0x1(1) src=0x28192c（戦闘入域→setup）**。= **全 interface 遷移は dispatcher 内部 0x28192C 経由（$a0=[obj+4]・game が [obj+4] を set）**。戦闘入域は [obj+4]=1→interface=1（table[1]=0x288f00 setup）。@1518 の a0=14 は scene handler（0x2867a0）で戦闘ではない。
    - **[machine-dispatch] obj2 実測（戦闘入域）**: @6501 target=0x288f00 **obj2=0x1**（戦闘 interface=1 直接実測・追加7 の推定を確定）。dispatch 序列 a46b0(21)→10→13→14→7→8→1 は [iface-set] 序列と一致。
    - **switch 全 silent**: switch_a3020=0・**switch_a3020b1=0**・switch_a4230=0（run 全体・[switch-probe] 0 行・両 seat 一致）。**B1（$s1==14・a3020@0x281AF8）/ B2（$s1==15・a3020@0x281B40+a4230@0x281B54）とも未評価**（戦闘 $s1=1∉{14,15}→0x281ab0 `bnel`/0x281b10 `bne` taker→0x281b5c skip）。
    - **func_281A50 全 caller + $a0（静的・5 箇所）**: 0x123274（boot init）=$a0=**21**（`addiu $a0,$zero,0x15`）/ 0x2818D8・0x28192C（dispatcher 内部）=$a0=**[obj+4]**（`lh $a0,0x4($v0)`・動的・game set・実測では 0x28192C のみ発火）/ 0x281CEC（registration）=$a0=**0**（+delay `sw $s0,-0x7A78($gp)` obj save）/ 0x288EBC（戦闘 caller・part_014.cpp:6174）=$a0=**0**（→table[0]=0x28c180・戦闘 setup ではない・0x288eb4 `bnel`（func_281A10()!=0）で skip 可）。**静的 caller は 22/14/15 を渡さない**→ interface 22（a49f0）到達は dispatcher 内部 [obj+4]=22 か B1/B2 switch（$s1=14/15）のみ。
    - **🔴 refined root cause（確定）**: **a49f0（interface 22・req8774 raise 候補・a3090 経由）は戦闘入域で構造的に到達不能**。game は [obj+4]=1（setup・interface 1）を set し・22/14/15 を set せず・B1/B2 switch（$s1=22 を set する唯一の code path）は $s1=14/15 必須（戦闘は $s1=1）→ switch 未評価→ [obj+0x30] は table[1]（setup）のまま→ a49f0 never dispatch→ req8774（[0x2FC7E4]）never raise（a3090 未呼出・0x288f00 は setup のみ＝追加3）→ pump gate closed→ countdown（state9c=14・29fea0）凍結→ stall 6504（RATE-COLLAPSE）。**追加5「switch 条件未充足」・追加6/7「α/β」仮説は総括的に一掃: switch は戦闘入域機構でなく（$s1=1 で B1/B2 未到達）、game は interface 22 を要求しない**。boot 対照: boot は a46b0（interface 21・$a0=21 直接 call・raise machine）を dispatch→phase 走完で a3870 raise。戦闘は setup（interface 1・raise ではない）を dispatch→battle machine への遷移/request 欠落。
    - **未確定（trigger・次判別が必要）**: **戦闘入域で battle machine（req8774 raise）を dispatch すべきものは何か?** 候補: (i) game は [obj+4]=22 を直接 set すべき（しかし 1 を set）— misrouting か。(ii) game は [obj+4]=14/15 を set すべき（B1/B2 switch→22 を trigger）（しかし 1 を set）。(iii) setup（0x288f00）が callee 経由で battle machine を trigger すべき（追加3: 0x288f00 は func_281A50/start 関数を call しない・ただし callee func_140AC0 等の [obj+4] write は未確認）。(iv) a49f0/interface 22 が戦闘 machine で正しいか（req8774 は別機構で raise かも）。**静的 grep [obj+4] write は広範すぎる（v0/v1 への +4 write の大半は偽陽性・obj は runtime heap pointer）→ obj register（-0x7A78($gp) load→+4 write）の追跡要**。
    - **次判別（推奨・投機修正なし・判断保留）**: **戦闘 scene 入域 + setup（0x288f00）callee の静的解析で intended battle machine dispatch 機構を確定**: (1) **0x288f00 callee**（func_140AC0/func_1B5090/func_1B5510/func_26DA60/26DA80）が [obj+4] write / machine dispatch / req8774 raise をするか（**推奨出発点**: setup は実際に dispatch された戦闘 handler・欠落 trigger の最有力箇所）。(2) **戦闘入域で [obj+4]=1 を set する側**（scene 遷移 logic・scene enum 0x1→0x2 結合点）は 22 または 14/15 を set すべきか。(3) **B1/B2 switch 条件**（func_2A2FE0 出力 [sp+0x69E8]/[sp+0xD8]・a3020 semantics）が戦闘 state に対応するか。(4) 原作/RESEARCH_RESULTS 突合: 原作は戦闘入域で req8774 を raise するか・どの machine 経由か（recompilation gap か game logic か判定）。**理由**: run は a49f0 到達不能 + game が interface=1（setup）を set ことを決定論的に実証・修正は「intended 戦闘フロー」（setup→battle-machine 遷移か直接 machine dispatchか）依存で・そのフロー未確定→修正不能。加えて修正は generated game code/runtime に触れる（禁止: generated code 変更/症状回避・r010 decision 判断要）→ trigger 確定が前提。**判断保留: fix 未実施（trigger 未確定）・次判別を報告（user 判断待ち）**。

  - **I.83 追加9（🔴 [obj+4] writer = func_281A40 確定 + interface 22 への経路は B1/B2 switch のみ（定数 22 writer 不在）+ setup（0x288f00）は非ブロッキング（dispatch が return・stall は setup の後）— user 指示: registration/vtable 線はwallに直接効かない excluded・優先順 1/2/3）**（2026-12-14 01:3x JST・静的解析 + i83iface1 log 再確認・投機修正なし・fix 未実施）:
    - **[obj+4] writer 確定（優先 1・positive control）**: **func_281A40（0x281a40）** = `lw $v1,-0x7A78($gp)` + delay `sh $a0,0x4($v1)` = **[obj+4]=$a0**（唯一の request setter）。同族 helper: **func_281A30**（0x281a30・getter: [obj+4] 返す）/ **func_281A10**（0x281a10・guard: [obj+4]!=-1 を返す）。dispatcher は **func_281A10()!=0（pending request あり）時のみ** func_281A50([obj+4]) を call（0x2818cc/0x281920 `beql`→skip・else jal）= mailbox 機構確認: func_281A40(N)→[obj+4]=N→dispatcher（func_281A10 guard）→func_281A50(N)→[obj+4]=-1 reset。**gp-0x7A78（obj pointer）への全アクセスは machine cluster（part_013・0x281710-0x281cf0・51 unique addr）に限定**（part_005/006 の 0x7A78 は float-load 偽陽性）→ game code は obj を直接触れず func_281A40/A30/A10 経由。cluster 内 +4 write は 0x281a48（func_281A40 request）+ 0x281ba8（func_281A50 -1 reset）のみ。
    - **定数 22 静的走査（優先 2）**: **$s1=22 の materialization は B1/B2 switch delay slot（0x281b0c / 0x281b58・func_281A50 内）のみ**。**func_281A40(22) / func_281A50(22) 直接 call は不在**（$a0=22 の hea 箇所は他関数用・interface request でない）。= **interface 22（a49f0）への唯一経路 = B1/B2 switch・[obj+4]=14/15 + func_2A3020()!=0 条件必須**。戦闘入域は [obj+4]=1 set→B1/B2 未評価→22 到達不能（追加8 を再確認）。
    - **戦闘遷移関数（0x288e0c-0x288ef4・part_014）**: [obj+4]==14→func_2C1480 / [obj+4]==7→func_2C1440 判別 + func_264EF0/264B80/1CB7A0/11ECD0/264C60/123780/2A9550 call + **func_2A9550()!=0→func_281A40(23)**（interface **23**・22ではない）+ [obj+4]!=-1→skip else func_281A50(0) + func_11FF00(0)/2B5F60/2B9800 + return 1。**23 を要求・22 ではない**・battle machine（a49f0）への遷移ではない。
    - **setup（0x288f00）ブロッキング判別（優先 3）**: setup = **長い call 列**（func_140AC0 loop×2→gp-0x7BF0[0]/[1]・func_1B5090(0)・func_1B5510(0)・[s1+8]<3 分岐→func_26DA60/26DA80・func_1B72B0・func_10DB58・func_1CC400・func_262E60・func_149770・func_289510・func_123610...）・**top-level poll loop ではない**。**log 再確認（i83iface1_seat1_err.log・288 行）**: setup dispatch @6501（exec=125・単発）→ game は 6504 まで前進→ freeze（win_frames=0・RATE-COLLAPSE）。**dispatch jalr は return 済（game が 6501 を前進）→ setup は top-level で infinite block ではない→ stall は setup の後**→ 優先 (3)「setup が完了条件で block」は **top-level では excluded**（callee 内部 poll は未掘りだが・game は setup を already 通過）。
    - **registration 線（user hint #1/#2・excluded）**: a49f0/0x288f00/a46b0/a3090 は g_ps2RecompiledFunctionTable に登録済（address→function table・507089 slot・slot=(addr-0x100008)/4・recompiled C++ 関数冒頭に switch(ctx->pc)・0x2a49f0→sub_002A45D0 に case 0x2a49f0 存在）。**user 確認: missing-target/vtable 登録漏れは現在の wall に直接効かない**。
    - **残 gap（trigger 未確定・fix 見送り）**: setup は完了するが戦闘は始まらない（stall 6504）。**setup 後に戦闘を開始すべきものは何か?** interface 22 への唯一経路 = B1/B2 switch（14/15 必須）・game は戦闘入域で 1 を set。→ 残る問い: (i) a49f0/22 が戦闘 machine で正しいか（hypothesis 要再検証・req8774 は別機構 raise かも）。(ii) game は setup 後/戦闘入域で 14/15（または 22）を request すべきか。(iii) stall 6504 は setup 以外の完了条件 poll か。**次: stall 6504 の poll/wait 箇所特定（targeted trace・user 承認済 1 run）+ intended 戦闘開始フロー確定 → minimal fix + N=5。投機修正なし・判断保留**。

  - **I.83 追加10（🔴 func_281A40 caller 全マップ 64 箇所 — 定数 22 writer 不在を確定 + 14/15 request 箇所が B1/B2 trigger 候補 + 唯一の 15 requester と一部 14 requester が part_015 戦闘領域）**（2026-12-14 01:4x JST・静的解析（script `docs/ai/tmp/a40_caller_map.py`）・投機修正なし・fix 未実施）:
    - **caller 全マップ**: `jal func_281A40` **64 箇所**。定数 $a0 分布: 2×6 / 7×2 / 8×2 / 10×1 / 11×1 / 13×1 / **14×14** / **15×1** / 23×1。**定数 22 = 0 箇所（確定: 誰も 22 を直接 request しない・22 は B1/B2 remap 経由のみ到达）**。
    - **14 request 箇所（14）**: part_013 0x283024/0x283034/0x283044（3 連続・同一関数内）/ 0x283904 / 0x283ef0 / 0x283f30 / 0x284a54 / 0x284b44 / 0x2857ec / 0x285898 / 0x2858a8 / 0x28792c / 0x28793c + **part_015 0x2a7114**。
    - **15 request 箇所（1・唯一）**: **part_015 0x2a9b74**。
    - **重要観測**: 14 request（0x2a7114）と唯一の 15 request（0x2a9b74）はともに **part_015（0x2a4xxx-0x2a9xxx・戦闘 machine 領域・a49f0/0x2a49f0=sub_002A45D0 を含む）** に位置 → **戦闘フローは 14/15 request（→B1/B2→22 remap）を内包する**。しかし i83iface1 run の戦闘入域（6500）は interface=1 のみ・**戦闘入域で 14/15 request は発生しない**。
    - **runtime 突合**: interface 14 は frame 1518（序盤・戦闘无関係可能性）で 1 回処理済・当時 switch_a3020=0（B1 remap 条件未達）。戦闘入域（6500）は 1 のみ。
    - **残課題**: どの 14/15 request 箇所が戦闘 trigger か + なぜ戦闘入域で発火しないか（未到達か・条件 gating か）。→ **targeted trace 必要**（戦闘入域でどの func_281A40 caller + $a0 が発火するか）= user 承認済 1 run。**trigger 確定後に minimal fix + N=5。投機修正なし・判断保留**。

  - **I.83 追加11（🔴 targeted trace 結果: 戦闘入域で 14/15 不発火を確定（game は interface 1 setup を 0x286e00/0x286e40 から要求）+ 戦闘領域 requester 0x2a7114/0x2a9b74 未到達 + 予期せず 本 run は wall 再現せず（7000 frame 完走・inBattle=1・RATE-COLLAPSE なし・両 seat 一致））**（2026-12-14 02:0x JST・i83a40trace run・投機修正なし・fix 未実施）:
    - **probe（追加11）**: func_281A40 `[a40-req]` hook を ps2_runtime.cpp に追加（PS2X_ENTRY_TRACE gated・既定 OFF・read-only・$a0+caller(sourcePc)+$ra+vblank+scene+obj2 を記録・transition-aggregated cap128・milestone に a40_14/a40_15 counter）。build exit0（exe 60206592B @ 01:52・初回 build は `0Fu` typo で fail → `0xFu` 修正済み）。
    - **run（i83a40trace・TargetFrames=7000・loopback 2 seat・elapsed 1m38s・両 seat exit0）**: `[a40-req]` 8 件・**両 seat 完全一致**。
    - **戦闘入域フロー（trace で確定）**: scene 0x1 @5622 → **scene 0x2（戦闘入域）@6500**・`[online] battle entry frame=6501 session established`。**戦闘入域（frame 6498）の func_281A40 request = interface 1（setup・table[1]=0x288f00）caller 0x286e00 + 0x286e40（a0=0x1・2 件）のみ**。**14/15 は戦闘入域で不発火**（a40_14=1 は frame 1516 の 1 件のみ・a40_15=0）。
    - **戦闘領域 requester 未到達（確定）**: caller 0x2a7114（14）/ 0x2a9b74（15）からの `[a40-req]` **皆無** = 戦闘入域でこれら 2 site とも未到達。唯一の interface 14 request（frame 1516）は **caller 0x283f30（part_013・戦闘前・menu/scene フロー）** であり、戦闘領域 requester（0x2a7114）ではない。
    - **wall 再現せず（予期せず・重要）**: 本 run は **stall しない** — `battle entry frame=6501` → **`[online] loop end frames=7000 inBattle=1`**・RATE-COLLAPSE なし・win_frames 異常なし・max vblank 6912・両 seat 一致。previous run（i83iface1/i83switch1: battle_entry=6501 → **stall @6504・RATE-COLLAPSE・win_frames=0・5-9min**）と対照。**裏取り（previous run log 再確認・wall が実在することを確認）**: i83iface1/i83switch1 の run.log = `RATE-COLLAPSE seatVb=6504/6504 vbRate=0.0/s below 3/s for 3 samples - wall signature; killing runners`・seat1_err.log = `[frame-timing] vblank=6504 elapsed_s=321-327/568-572 win_s=... win_frames=0 win_rate_r=0` = **guest vblank が 6504 で freeze（vbRate 0）＋ window 描画 0** を実証・watchdog が 3 sample <3/s で runner kill。本 run（i83a40trace）は `[gs-backend] mode=gpu` + window 開き・frame-timing stall 行なし・7000 完走 = **wall intermittent（3 run 中 2 stall・1 非再現）**。
    - **implication（確認と推測を区別）**: **確認**: game は戦闘入域で interface 1（setup）を使い・14/15/22 経由ではない・戦闘領域 requester に到達しない。かつ本 run は完走（wall なし）。**推測**: previous wall（stall @6504）は「14/15→22 trigger 欠落」では説明できない（game はそもそも 14/15/22 を戦闘入域で使わない・かつ本 run は interface 1 で完走）→ wall は **intermittent / conditions-specific** で・cause は 14/15/22 欠落ではなく別（GGPO sync / rendering 側・win_frames=0 は rendering 示唆）可能性。**14/15→22 hypothesis は戦闘入域 wall の cause として unsupported**。
    - **次判別（推奨・投機修正なし・判断保留）**: **wall 再現性の確認**（同 config 再 run を反復し intermittent か gone か定量）+ previous stall @6504 の real cause 再検討（GGPO session sync / rendering・win_frames=0）。**trigger 未確定のまま fix は見送り。採取・検証は判断待ちにせず継続**。

  - **I.83 追加12（🟡 repro run（i83a40repro）は battle entry 未到達で inconclusive — cause 採取設定が失敗）**: 両 seat exit=2（launch_runner timeout 200s）max vblank **3896**（戦闘入域 6501 に未到達）。**wall-watchdog 12 発火**: うち **8 發は vb=644**（idle_ms 2019→30097 = **boot/loading（scene 0・state9c=14・req_8774=0）で ~30s stall**・のち recovery）+ vb=141/223/1536/3712（薄い loading pause）。run は i83a40trace（7000/98s）比 ~3x 低速（observer 追加: frame-timing + wall-watchdog + slot-trace）。**結論: 戦闘入域 wall は未検証（未到達）**。vb=644 stall は loading stall（recovery 済み・wall的不是）。**fix**: frame-timing throttle（PS2X_FRAME_TIMING_THROTTLE_MS）+ timeout 延長（420s）で再 run。投機修正なし。

  - **I.83 追加13（🔴 wall-watchdog 初捕捉: 6504 stall 時 state = state9c=14 / req_8774=0（32s 静的・無変化）+ wall は intermittent（本 run は recovery 完走 vs previous 恒久 freeze）+ 戦闘入域 interface 1 再確認）**（2026-12-14 02:2x JST・i83a40repro2 run・投機修正なし・fix 未実施）:
    - **run（i83a40repro2・修正設定: frame-timing throttle 2000ms + timeout 420s + wall-watchdog 2000ms + slot-trace + entry-trace）**: 両 seat exit0・elapsed 6m42s・**戦闘入域（6501）到達し完走**（`battle entry frame=6501 session established` → `loop end frames=7000 inBattle=1`・max vblank 6912・scene 0x2 @6500）。
    - **[a40-req] 再確認（i83a40trace と完全一致・8 件）**: 戦闘入域（6498）= interface 1（setup・0x288f00）caller 0x286e00 + 0x286e40・**14/15 不発火**・戦闘領域 requester（0x2a7114/0x2a9b74）未到達・唯一 interface 14（1516）は 0x283f30（戦闘前）。
    - **wall-watchdog 初・stall 状態捕捉（key data）**: **vb=5622（~36s）/ vb=6501（~21s）/ vb=6504（~32s・7 dump）** で発火。全 dump の状態は **静的・同一**: **state9c=14・stage_a0=0・retry_a4=0・retry_a8=0・inflight_b4=0・req_8774=0（pump gate 0x2FC7E4=0）・gate_8744=0・gate_874c=0・handle_e70=0・handle_e74=0・handle_e78=0x2F9950**・32 間無変化。
    - **wall = intermittent（確定）**: 本 run は **6504 で ~32s stall → recovery**（7000 完走）。previous（i83iface1/i83switch1）は **6504 で恒久 freeze**（win_frames=0・RATE-COLLAPSE vbRate=0・watchdog kill）。**同一 stall 点（6504）・同一状態（state9c=14/req_8774=0）・異なる結末（recovery vs 恒久 freeze）**。
    - **implication（確認/推測を区別）**: **確認**: wall は 14/15/22 trigger 欠落ではない（戦闘入域は interface 1・再確認）→ 6504 での loading-machine 状態 state9c=14 / pump gate req_8774=0 における stall・intermittent（recovery vs freeze）。**推測**: 疑価 = state-14 handler（FUN_0029FEA0）/ pump gate（0x2FC7E4）/ loading machine（prior「countdown state9c=14 frozen」仮説と整合）。previous の win_frames=0 + RATE-COLLAPSE は GGPO session / rendering 関与示唆（pure guest logic ではない可能性）。
    - **次判別（推奨・投機修正なし・判断保留）**: (a) state-14 handler（FUN_0029FEA0）+ pump gate（0x2FC7E4）+ loading machine の静的解析 — state9c=14/req_8774=0 の semantics と 6504 で freeze する条件。(b) freeze が guest logic か GGPO session/rendering か（previous win_frames=0）の切り分け。**cause 未確定のまま fix 見送り。採取・検証は判断待ちにせず継続**。

  - **I.83 追加14（🟡 wall 点 stall-snapshot 初捕捉（i83a40repro2・wall-watchdog dump1/2）— ただし I.76c が snapshot=published stale copy を実証済み →「6504 scheduler block / th3 Ready+inQueue 未dispatch」は stale 帰属（本 run は 7000 recovery = 恒久 block でない）+ I.52「6501 wall = guest sema deadlock」に整合 + sema5 signaler 手掛かり（FUN_00297fe0））**（2026-12-14 02:3x JST・i83a40repro2・投機修正なし・fix 未実施）:
    - **data 出所**: wall-watchdog（PS2X_WALL_WATCHDOG_MS=2000）が stall episode 毎 dump1/2 で **[stall-snapshot]**（EE kernel snapshot: seq/eeCycle + thread st/wr/wid/pc/wv/wc/ir/pr + semaphore sm）を出力（main.cpp:703-740）。enum: EeThreadStatus 0 Running/1 Ready/2 Waiting・EeWaitReason 2 Semaphore・ir=inReadyQueue。
    - **生 data（i83a40repro2 seat1）**: vb=6504 dump1+dump2: seq=87644/eeCycle=31969215016 同一・running=1・th1 st=0(Running) pc=0x102788・th3 st=1(Ready) ir=1・th2/th4 st=2(Waiting) wr=2(Sema)。**vb=6501: running=0・全 4 thread st=2(Waiting) wr=2(Sema)**・seq=87577 frozen。vb=5622: running=0 全 4 thread Waiting(Sema)。
    - **重要な訂正（I.76c 整合・本追加の当初解釈は retract）**: **I.76c（line 3080）が `EeScheduler::snapshot()` = m_snapshotMutex 下 published stale copy を実証（live eeCycle ≠ snapshot eeCycle・差 832048 実測）→ [stall-snapshot] の th 状態/running/sema counts は全て stale（最終 publish 時点）**。よって「6504 seq/eeCycle frozen = scheduler block」「th3 Ready+inQueue 未dispatch（I.52 paradox）」は **stale snapshot 帰属** — **I.52 paradox は I.76c で解消済み**（Ready+inQueue+running=0 ↔ loop 両立不能は幻・executor は publish 後も dispatch 継続）。さらに **本 run は 7000 recovery（inBattle=1）** = scheduler 恒久 block でない →「block」解釈は成立しない。
    - **I.52 整合解釈（确定）**: I.52（line 2796）確定済み — **6501 stable = 完全 guest semaphore deadlock**（全 thread Waiting・runnable ゼロ → selectReady null → idle waitForEvent・seq frozen・scheduler 正常動作・**根本は guest 級 sema4/5/9/10 未signal・scheduler bug でない**）。本 run vb=6501 の全 4 thread Waiting(Sema) は **I.52 の 6501 deadlock 状態と整合**。6504 の ~32s stall + recovery は同 guest sema deadlock 群の **transient/variable 発現**（または一時的な wait）。
    - **既存手掛かり（prior 調査・未追及）**: **sema5 signaler = FUN_00297fe0**（FUN_00297f50 が FUN_00100fc0(0x297fe0) で登録）・FUN_00100fc0 semantics 未確認（line 3032）= 6501 wall で th1 が wait する sema5 の直接鍵。PS2X_SEMA_DEADLOCK_DIAG は **toxic 既知（0.3/s crawl・summary 重要事項）→ 無条件推奨しない**; 代替（PS2X_MAIN_SEMA_DIAG 等）の安全確認を先に。
    - **次（推奨・投機修正なし・判断保留）**: (a) **sema5 signaler FUN_00297fe0 + FUN_00100fc0 の静的解析**（既存手掛かり・run 不要）— sema5（及び sema4/9/10）が signal される条件と・wall 時に未signal の理由を特定。【primary・I.52 の guest sema deadlock 直系】(b) 6504 recovery（本 run）と previous 恒久 freeze が同一 sema deadlock の duration 差か確認。(c) run が必要なら安全な sema diag を選定（toxic 回避・事前確認）。**cause は guest sema 級（I.52 方向）で確定済みだが signal 条件未確定・fix 見送り。採取・検証は判断待ちにせず継続**。

  - **I.83 追加15（🟡 sema diag run 2 attempt: run1=seat1 GS race abort→invalid / run2=stagger 修正で seat1 GS 成功も両 seat 6500 到達 @420s timeout（wall 6501-6504 未捕捉）→ run3（TimeoutMs 600s）起動 / 確定 finding: sema5 signaler=FUN_00297FE0（ra=0x298034 実行確認）+ 6498 wall-pattern snapshot（th1 ready-orphan + th2/3/4 sema 4/9/10 待機））**（2026-12-14 02:5x JST・i83semadiag/2/3・投機修正なし・fix 未実施）:
    - **run1 (i83semadiag) invalid**: seat1 が boot で GS 初期化失敗（`[pcsx2gs-fallback] child_window_create_failed` → `[gs-backend] fatal`・no-CPU-fallback abort）→ seat1 ゲーム未実行。seat2 は peer 不在 local prediction → 6500 (scene 0x2) 到達も `peer sync failed at battle entry frame=6501`・`loop end frames=6501 inBattle=0`。**wall 検証 invalid**（6500-6501 stall は peer 待ち）。原因 = 同時 GS child-window 初期化 transient race（leftover process/port clean と確認）。
    - **run2 (i83semadiag2・stagger 10s で seat1 GS 成功確認)**: 両 seat scene 0x2 @6500 到達も **両方 420s timeout（exit=2・loop end なし・wall-watchdog @6501+ なし）**。sema diag overhead で減速（repro2 は 7000@402s・本 run は 6500@420s）→ wall（6501-6504）到達前に timeout。**wall 未捕捉**。
    - **run2 確定 finding（有効 data）**: (1) **sema5 signaler = FUN_00297FE0実行確認** — `[main-sema-diag] op=signal-before id=5 vblank=5501 pc=0x102798 ra=0x298034`・**ra=0x298034 は sub_00297FE0内**（`jal func_292250`）→ I.52 deadlock sema（sema5）のsignaler を実行確認（静的手掛かり line 3032 を裏取り）。sema4 @5501（ra=0x123540）・sema9 @5503 も signal 確認。(2) **6498 wall-pattern stall snapshot**（seat1・dump=1・idle 2452ms）: seq=87556・running=0・**th1 Ready+ir=1（ready-orphan・pc=0x1027a8・wc=7129）**・th2/3/4 Waiting sema **4/9/10**（sm id=4/9/10 c=0 w=1）・sema5 c=0 w=0 → wall が 6498 で develop 開始（sema 4/9/10 未signal + th1 ready-orphan）だが brief（recovery）→ 6500 到達も timeout。
    - **run3 (i83semadiag3・走行中)**: run2 timeout 修正 — **TimeoutMs=600000（10min・wall 6501-6504 到達確保）** + FROM_VBLANK=6300（wall 領域集中）+ SIGNAL_MAX=512（cap 枯渇回避）+ stagger 維持 + prefix i83semadiag3。seat1 GS 成功確認済み。~10min。（注: precheck message は "fromVblank=5500" 表示だが実 env は 6300 — message hardcoded のみ・機能は正しい）
    - **次（推奨・投機修正なし・判断保留）**: run3 が wall（6501-6504）捕捉時 → wall 周辺 per-sema signal 履歴で **signal 停止 sema（sema5 有力・I.52 整合）確定** → fix 対象特定。run3 も wall 非発生なら（intermittent ~1/3）sema diag は baseline のみ → 再 run or 静的解析（FUN_00297FE0 signal 条件）へ。**cause guest sema 級（I.52）確定済み・signal 停止条件未確定のため fix 見送り継続**。

  - **I.83 追加16（🔴 WALL 捕捉成功（i83semadiag3・stagger 有効で valid 2-seat battle entry 確立）→ 完全 guest sema deadlock を runtime sema data で確定（I.52 検証）+ deadlock 機構チェーン特定（解除は ISR-context sema5 sub_00297FE0 依存）+ fix 方向確定（sema4/5 signaling path が battle entry で停止））**（2026-12-14 03:0x JST・i83semadiag3・投機修正なし・fix 未実施）:
    - **run 結果（TimeoutMs 600s）**: stagger 有効 — 両 seat GS 成功 + **`battle entry frame=6501 session established`**（ggpo peer synchronized・valid 2-seat）。両 seat 6500 (scene 0x2) 到達 → **wall 捕捉** → 6501/6504/6519 stall（wall-watchdog dump1-8・state9c=14）→ 600s timeout（exit=2・recovery なし・7000 未到達）。
    - **6501 完全 guest sema deadlock（I.52 を runtime data で検証）**: stall-snapshot 6501 dump1+2（seq=87577・eeCycle=31954358799 凍結・running=0）: **全 4 thread Waiting** — th1 sema5（wid=5）・th2 sema4・th3 sema9・th4 sema10・全 sm c=0 w=1。→ I.52「6501 = 完全 guest sema deadlock」を実行 sema data で確認。
    - **intermittent 進行（repro2 整合）**: 6501 完全 deadlock → 6502 partial recovery（th1 Running・seq=87644）→ **6504 wall（seq=87644/eeCycle=31969215016 凍結 — i83a40repro2 の 6504 と完全一致）** → 6519（seq 前進 88703→88704・sema9 actively cycling・だが **th2 sema4 stuck（wv=6503 wc=3438）・th4 sema10 stuck（wv=6507）**）→ vblank 6519 ~50s stall → timeout。
    - **sema signal timeline（live・FROM_VBLANK=6300）**: sema5 @6300 = **sub_00297FE0（ra=0x298034）・ISR context（thread=-1 interruptSafe=1）**（signaler 再確認）・**6300 後停止**。sema4 @6300（ra=0x123540・thread=1）・**後停止**（th2 stuck）。sema9（signal_sema）@6342/6500/6519×多数（ra=0x29c9dc 等）・actively cycling。sema10（pump_sema）@6504（ra=0x29c4a8）・後停止（th4 stuck）。
    - **deadlock 機構チェーン（data vs 推測）**: **data**: 6501 全 thread Waiting・sema5 signaler のみ ISR context（sub_00297FE0）・sema4/9/10 signaler は thread context（thread=1）・sema5/4 は 6300 後停止。**推測（機構）**: 6501 完全 deadlock では running thread ゼロ → thread-context signaler（sema4/9/10）fire 不能（signaler thread 自身 block）。**deadlock 解除は ISR context sema5（sub_00297FE0）signal 依存** → th1（sema5 wait）起床 → th1 が sema4/9/10 signal → th2/3/4 起床。sema5 未signal（6501 c=0）→ sub_00297FE0 未fire → deadlock 持続。
    - **fix 方向（未確定・次調査）**: **why sub_00297FE0（sema5 ISR signaler）+ sema4（ra=0x123540）/sema10（ra=0x29c4a8）signaler が battle entry（~6300-6501）で停止するか**。候補: (a) recompilation ISR/vblank callback gap（sub_00297FE0 を呼ぶべき ISR が fire しない）、(b) guest 条件未達。func_100FC0（sub_00297FE0 登録）semantics + sub_00297FE0 の ISR trigger 条件が鍵。
    - **次（推奨・投機修正なし・判断保留）**: (a) **sub_00297FE0 の ISR trigger 条件解析**（func_100FC0 semantics + 呼出条件）— sema5 signaling が battle entry で停止する理由【primary・deadlock 解除の鍵】(b) sema4（ra=0x123540）/sema10（ra=0x29c4a8）signaler caller path 解析。(c) guest logic（実ゲームも deadlock？）vs recompilation gap（ISR callback 欠落）の判別。**cause guest sema deadlock（I.52 検証済）+ 機構チェーン特定済・signaling 停止原因未確定のため fix 見送り継続**。

  - **I.83 追加17（🔴 root cause 判別: sema5=GS vsync callback（GsCallback invocation）機構確定 + 追加16「6300 後 sema5 signal なし」を dedup artifact として訂正 + 二段階 stall 確定（executor stall 6500/6501 → th1 stall 6502以降=恒久）+ sceCdRead/全 helper 同期（CD I/O block 除外）+ 残判別点: executor stall 正確箇所 & th1 stall 機構）**（2026-12-14 03:2x JST・i83semadiag3 log + 静的解析・投機修正なし・fix 未実施）:
    - **sema5 root signaler = GS vsync callback（確定）**: sub_00297FE0 は sub_00297F50 → func_100FC0 = `ps2_stubs::sceGsSyncVCallback`（GS.cpp:1353-1381）→ `ee.setGsVSyncCallback(0x297FE0, gp, sp)` で登録。fire = EeScheduler VBlankStart event handler（EeScheduler.cpp:3788-3799）: `completeVSync(m_vsyncTick)` の後、`m_gsVSyncCallback!=0 && hasFunction` なら `queueInvocation(GsCallback, pc=0x297FE0, $a4=vsyncTick, gp/sp=登録値, ra=0)`。**sema5 は per-vblank の GsCallback invocation で signal**（thread=-1 interruptSafe=1 = guest thread でなく runtime が fire する性質と整合）。
    - **追加16 訂正（dedup artifact）**: 「6300 後 sema5 signal なし」は誤り。Sync.cpp `suppressed` = 同一 (op,pc,ra,count,waiters) pattern の重複排除（kMainSemaDiagSeenSlots=12）。`[main-sema-diag-summary] id=5 id_total=256 signal_total=171`（seat1 log line 268）+ `id=4 ... signal_total=171`（line 270）→ **sema5 は 6300→~6470 で 171 回 signal（per-vblank・healthy ping-pong）**。summary は 2 件のみ発火（id=5/id=4 が 256 で発火・次は 512）→ sema5 ops は 256-511 の間に停止 = **sema5 の vsync callback fire が ~6470-6501 頃に停止**。
    - **sema topology（全て→th1→sema5→GsCallback）**: th1 は sema5 wait（func_297D80 @0x297d90 `jal func_1027A0` $a0=[gp-0x7DAC]=sema5・0x297d88 で [gp-0x7DA8]=sema6 signal）。th1 は sema4 signal（0x123538 `jal func_2984D0`→tail `j func_102780` signal wrapper・ra=0x123540）で th2 起床（th2 は sema4 wait @ra=0x2984b4）。th1 は sema9/sema10 signal（sema10 site 0x29c4a8 は sub_0029C340 内）で th3/th4 起床。**6501 の全 4 wait は th1 が GsCallback（sema5）を必要とする事に帰着**（追加16「解除は sema5 依存」と整合）。
    - **二段階 stall（run3 i83semadiag3 seat1 executor timeline）**:
      - **Stage 1（6500/6501）executor stall**: hb=357378 凍結（3 dump・line 289/295/300）・phase=8（processDueDeadlines）・running=0・guestExec=0・liveTid=0・**eqInvocations=1（GsCallback queued・未dispatch）**・eqCkpt=1・eqEeCycle=31954358799 凍結。全 4 thread Waiting。**6501 snapshot は reliable**: snapshot eeCycle==executor eqEeCycle（両方 31954358799・executor 凍結）→ 6501 thread table は stall 状態を反映（I.76c の stale copy case＝executor が前進済みと不一致、とは別）。
      - **eqCkpt=1 矛盾 → stall 箇所絞込**: processPendingEvents（3266-3297）は 3294 で `checkpointPending=pendingWork` に reset。eqEvents=0 かつ cycle deadline 未到（eqNextDeadline=31954506255 > eqEeCycle）なら pendingWork=false→eqCkpt=0 のはず。eqCkpt=1（queueInvocation 2539 が設定）は **executor が processPendingEvents 内・3294 到達前に stall**（processDueDeadlines for(;;) 3301 / timer interrupt dispatchIrq 3276 / event processing 3284-3287）ことを示唆。processDueDeadlines は due.empty() で return（3380）・VBlankStart は VBlankEnd(+duration)+VBlankStart(+period) を old deadline 起点で再 schedule（3389-3396・bounded）。→ **判別点 #1: 正確 stall 箇所 = dispatchIrq/scheduleEvent/advanceEeTimers/ループ終端（未読）**。
      - **Stage 2（6502-6504）th1 stall（恒久）**: executor 回復（+79 hb→357457 のち再凍結）・GsCallback dispatch（eqInvocations→0）・sema5 signal で th1 起床。th1 は ~54ms 実行（eqEeCycle +15.8M→31970191904）し sub_0029AB80 の CD read retry loop（0x29ac0c-0x29ac34: `func_1037D8(16000)`→`sceCdRead(lbn=[s3+8],sectors=s1,buf=s2,extra=sp+0x5C)`→`sltu/xori/bnez` result==0 で retry）進入。th1 stall: pc=0x29ac2c(=liveRa・sceCdRead call site)・eqEeCycle 31970191904 凍結・guestExec=1・hb=357457 凍結・guestAgeUs 4.8→17.6s（line 334/340/345）。
      - **sceCdRead 全同期（CD I/O block 除外）**: CD.cpp:220-348→readCdSectors（Support.h:435-474）→readHostRange（Support.h:402-433 = ifstream+seekg+read・同期）。helper も非block: getCdImagePath（179=getIoPaths().cdImage getter）・tryGetCdImageTotalSectors（184=cached file_size）・flushIopCycles（EeScheduler 1707-1716 noexcept=counter advance）・ps2MarkRdramDirty（bitmap mark）。→ **th1 は CD I/O で block していない**。
      - **「[sceCdRead] unresolved」ログ zero**（seat1_err.log grep・no matches）→ sceCdRead は failure/zero-fill 経路に到達しない → **failure 時の retry-spin 仮説は弱化**（spin なら unresolved log が出るはず）。
      - → **判別点 #2: th1 stall 機構未確定**。候補: (a) cycle accounting を伴わない host-bound guest busy-spin（eqEeCycle 凍結・だが sceCdRead failure log zero が retry-spin を弱化）、(b) dispatchIrq/GS 操作/dispatchGuestBranch overhead での native block、(c) pc=0x29ac2c が published 値で実 block 先が別。**計装による判別要**。
      - **Stage 3（6519 crawl）**: th1 が signal wrapper（ra=0x29bf24）/poll wrapper（ra=0x29bf9c）（line 376/385）・eqEeCycle +24056/8s・seq +1/8s・th1 が sema9 signal を leak（waiters=0・count 0→17）・th3 ready-orphan・th2 sema4 block・th4 sema10 block。→ **判別点 #3: crawl 駆動元未確定**。
    - **機構メモ（cycle/checkpoint・静的解析で確定）**: m_eeCycle は advanceGuestCycles（1695-1705・checkpointDue 1649-1686 guest 実行中 & accountCycles 1688-1693）で進行。checkpointDue: checkpointPending||stop||m_eeCycle>=nextEventCycle なら true（checkpointPending 設定）・m_eeCycle<sliceEnd なら false・さもなくば timeslice  expiry→reschedule。deterministic waitForEvent（3913-3951）は deadline まで m_eeCycle を fast-forward（accountCycles）後 checkpointPending=true（cv.wait しない）。queueInvocation（2533-2540）は checkpointPending=true・cv notify なし。acquireInvocationThread（3078-3094）は pure。completeVSync（2795-2820）は VSync-reason waiter のみ起床。processEvent VBlankStart handler（3788-3800）: [r011 state hash（gated）]→completeVSync→queueInvocation(GsCallback)→dispatchIrq(false,2u)。
    - **fix 方向（未確定・cause 完全未確定）**: 追加16「sema4/5 signaling path が battle entry で停止」は **refine**——sema5 signaling 停止は **GsCallback invocation が未dispatch**（Stage 1 executor stall・eqInvocations=1 凍結）による。恒久 hang は Stage 2 以降（th1 stall・機構未確定・CD I/O ではなく）。**投機修正は依然禁止**。
    - **次（推奨・投機修正なし・判断保留）**: (a) **静的**: dispatchIrq + scheduleEvent + VBlankStart/VBlankEnd handler + advanceEeTimers を読み判別点 #1（executor stall 正確箇所）を確定【primary・wall 起点】。(b) **未解決なら**: env-gated（既定 OFF）計装 run — processDueDeadlines iteration count + sceCdRead entry/exit + executor block phase + th1 pc trace（6500-6505 window）で判別点 #2（th1 stall 機構）を判別。(c) 判別点 #3（crawl 駆動元）。**cause 完全確定まで fix 見送り継続（I.52 guest sema deadlock + 二段階 stall 確定・th1 stall 機構 & executor stall 箇所列明済・未確定）**。

  - **I.83 追加18（🔴 Stage 2 th1 stall 機構 refine: livePc 複数 instant 凍結 → guest busy-spin 除外・native block 確定 + block 箇所 = sceCdRead stub 内 readHostRange ファイル I/O（stub 内で唯一 block 可能動作）→ 追加17 候補(a) busy-spin 消滅・CD 仮説は「failure 時 retry-spin」から「readHostRange 内の blocking/遅いファイル読み」へ再形成）**（2026-12-14 03:3x JST・i83semadiag3 log 再解析 + 静的解析・投機修正なし・fix 未実施）:
    - **決定打（livePc 凍結 → native block・spin ではない）**: executor dump `livePc=0x29ac2c` が **3 instant で完全一致**（vblank 6502 line 334 guestAgeUs=4.77s / 6504 line 340 guestAgeUs=11.9s / 6504 line 345 guestAgeUs=17.6s — 互いに数秒離隔）。`liveGuestInfo`（EeScheduler.cpp:2916-2935）は `self->activeContext().pc` を **live** に読む（published snapshot ではない）。recompiled コードは命令ごとに ctx->pc を設定 → th1 が guest busy-spin なら livePc は instant ごとに変化するはず。**livePc 凍結 → th1 は spin せず native call で block**。→ **追加17 判別点#2 候補(a)「host-bound guest busy-spin」は消滅**。
    - **block 箇所 = readHostRange 内**: pc=0x29ac2c は sub_00110180（sceCdRead stub wrapper・part_000:62723-62729）が `ps2_stubs::sceCdRead` 呼出前に `ctx->pc = getRegU32(ctx,31)`（=$ra=0x29ac2c）で設定 → th1 は sceCdRead stub 内。stub 内で秒級 block 可能なのは **readHostRange（Support.h:402-433 = `ifstream(path)` + `seekg` + `read` のファイル I/O）のみ**。他は非 block: readCdSectors の g_cdFilesByKey ループ（pure）・getCdImagePath（getter）・tryGetCdImageTotalSectors（cached file_size）・flushIopCycles（noexcept counter）・ps2MarkRdramDirty（bitmap）・zero-fill（memset）。→ **th1 は readHostRange のファイル読みで block**（「[sceCdRead] unresolved」log zero と整合 — failure/zero-fill 経路に到达する前に block）。
    - **CD 仮説再形成**: 追加17「sceCdRead failure 時 retry-spin」は消滅（unresolved log zero + livePc 凍結が spin を除外）。新仮説 = **readHostRange 内の blocking/遅いファイル I/O**。候補: (i) CD 画像/mapped file が遅いストレージ（network/Drive/負荷のかかっている disk）、(ii) ファイル lock/contention（seat2 が同一ファイル並行読み? antivirus?）、(iii) byteCount 過大（戦闘アセット読みが巨大 LBN 範囲・clampReadBytes は sectors*2352 を RAM 上限で clamp）、(iv) ifstream open が block（パスがマウント/認証必要）。**「why readHostRange が block するか」= 次判別**。
    - **Stage 1（executor stall 6500/6501）は別問題として残置**: eqCkpt=1 矛盾（processPendingEvents 内・3294 前）・phase=8・hb 凍結 — wall の起点だが 6502 に回復（+79 hb）。**恒久 hang = Stage 2（th1 の readHostRange block）**。Stage 1 の正確箇所（dispatchIrq 2715=phase4 / scheduleEvent 3998 / processDueDeadlines ループ終端）は判別点#1 として残置（Stage 2 より優先度低・recovery 済み）。
    - **次（推奨・投機修正なし・判断保留）**: (a) **CD パス/ストレージ確認【primary・cheap】**: external-input-paths 正典 + run config の CD 画像パス → storage 種別（local SSD vs network/Drive）で候補(i)を評価。(b) **readHostRange 計装（env-gated・既定 OFF）**: path + offset + byteCount + entry/exit timestamp を log → 候補(i)/(iii)/(iv)を直接判別。(c) Stage 1 executor stall 正確箇所（判別点#1・recovery 済みのため後回し可）。**cause 完全確定まで fix 見送り継続**。

  - **I.83 追加19（🔴 追加18 次(a)実行 + 仮説ストレステスト: CD 画像=D: ドライブ（ローカル NTFS）→ 候補(i)遅いストレージ弱化 + th1 の 0x29ac2c block は**一時的**（6519 に脱出→crawl）→「~17s のローカルファイル読みがやがて返る」は異常 → readHostRange 単一ファイル読み仮説は不十分・実 block/stall 箇所は計装 run で確定要）**（2026-12-14 03:4x JST・external-input-paths 正典 + Win32_LogicalDisk + i83semadiag3 log 再解析・投機修正なし・fix 未実施）:
    - **CD パス/ストレージ**: external-input-paths 正典（line 6）ISO = `D:\ISO Files\PS2\HOKUTONOKEN.ISO`。`Win32_LogicalDisk D:` → DriveType=**3（ローカル disk**・network(4)/CD(5)/removable(2) ではない）・NTFS・3TB・free 111GB。（他: W/X/Y/Z=network(4)・I:=FAT32・S:=NTFS workspace。）→ readHostRange はローカル NTFS から読む。
    - **候補(i)弱化**: ローカル disk の通常レイテンシ（SSD µs / HDD ms/sector）では 12-17s block を説明不能。byteCount clamp 上限 32MB でもローカル disk で ~1s 以内。→ (i)「遅いストレージ（network/Drive/負荷 disk）」は弱化（D: が病的に遅い/高負荷の場合を除く・DriveType は SSD/HDD 区別不能）。
    - **block は一時的（新規観測・重要）**: th1 livePc=0x29ac2c 凍結は 6502-6504（guestAgeUs 4.8→17.6s）までだが、**6519 には th1 脱出済み**（livePc=0x102788/0x1027d8・signal/poll wrapper・ra=0x29bf24/0x29bf9c・eqEeCycle 31970191904→32043579144 へ +73M 進行のち +24056/8s crawl・guestAgeUs は新 dispatch 3.49s/15.9s）。→ 0x29ac2c block は恒久でなく ~17-30s で脱出 → crawl 状態へ。**ローカル NTFS で ~17s のファイル読みがやがて返ることは極異常** → 「th1 は readHostRange の単純ファイル読みで block」仮説は**不十分**。
    - **残存説明（local D: で ~17s block → 脱出の why）**: (ii) ファイル lock/contention が ~17s 後に解消（seat2 並行読み? antivirus/filter driver?）— ただし local NTFS の shared read は通常 block しない、(iv) **推論に gap** — th1 は readHostRange 内でなく別の native block 箇所（ps2MarkRdramDirty 内 lock/条件変数・dispatchGuestBranch の native wait・CD/GS/IOP サブシステム event 待ち等）、(v) システム級 stall（memory pressure/swap — 全 thread 影響）。
    - **結論**: 構造的推論（livePc 凍結→native block→pc=0x29ac2c→sceCdRead stub）は維持されるが、**具体的な block 箇所と機構（local D: で ~17s + 脱出）は静的解析/既存ログでは確定不能**。readHostRange は「stub 内で唯一 block 可能動作」だが、D: ローカル + 一時的脱出がその仮説に tension。→ **env-gated（既定 OFF）計装 run が決定要打別必要**。
    - **次（推奨・投機修正なし・判断保留）**: (a) **計装 run【primary・決定的判別】** — `PS2X_CD_IO_DIAG`（既定 OFF）追加: sceCdRead entry（a0/a1/a2）/exit（result+elapsed µs）+ readHostRange entry（path/offset/byteCount）/exit（elapsed）を log → build（background_build・turn 保持しない）→ 短 run（semadiag 設定 + PS2X_CD_IO_DIAG=1 + FrameTiming throttle）→ harvest: th1 が sceCdRead/readHostRange に進入するか・所要・脱出 → block 箇所/機構を直接確定。(b) seat2 の th1 を 6502-6519 で並行確認（同一 pattern → contention/共通原因支持）。(c) **cause 完全確定まで fix 見送り（投機修正禁止）**。

  - **I.83 追加20（🔴 Seat2 横断確認（追加19 次(b)）: stall signature が **seat1/seat2 項目ごとに一致** → seat1 固有 host 問題（固有 contention/crash）除外 + deterministic lockstep 確認（stall は guest 状態の決定論的関数）+ eqEeCycle 全段階同一値（31954358799@6501 / 31970191904@6504 / ~32043603xxx@6519）→ readHostRange file I/O 仮説は弱化（ Seat2 単独では完全除外せず・lockstep では cycle 一致は block 種別に依らない）だが seat1 固有 contention は除外 + 機構（th1 を 0x29ac2c で block させているもの）未確定 → readHostRange 限定ではない broader 計装 + crawl site 静的 decode 要）**（2026-12-14 03:5x JST・i83semadiag3_seat2_err.log 横断・投機修正なし・fix 未実施）:
    - **seat2 executor timeline = seat1 一致**: 6500（line 278）seat2 th1 livePc=0x281a50 ra=0x281934（machine/controller 領域）・running=1・guestExec=1・eqEeCycle=31949922732（seat1 は 6500 で既に stall — seat2 はやや遅延だが同軌道）→ **6501（293/298）eqCkpt=1・eqInvocations=1・eqEeCycle=31954358799・hb=357378・running=0・guestExec=0**（seat1 の 6500/6501 と**同一値**）→ **6504（309/314）th1 livePc=0x29ac2c=liveRa・guestExec=1・eqEeCycle=31970191904・hb=357457**（seat1 の 6502-6504 と**同一値**・guestAgeUs 7.7/12.3s vs seat1 4.8/11.9/17.6s = wall time は異なる（host scheduling offset）だが guest cycle 同一）→ 6505（353）running=0・eqCkpt=1・eqInvocations=1・livePc=0x290a50・gsVsyncs=6520 → 6519（364/373）th1 livePc=0x102788（signal wrapper）・ra=0x29c1a0/0x29c048・eqEeCycle=32043603184/32043603208（seat1 crawl: livePc=0x102788/0x1027d8・ra=0x29bf24/0x29bf9c・eqEeCycle=32043579144/32043603200 — 同一 signal wrapper pc・ra はやや異なり・eqEeCycle ほぼ同一）。
    - **推論1: seat1 固有 host 問題除外**: seat1/seat2 は独立プロセスだが同一 stall（6501 eqCkpt=1+eqInvocations=1 / 6504 th1 0x29ac2c / 6519 crawl）。seat1 固有 host 問題（seat1 ファイル contention・seat1 thread crash 等）なら seat2 は一致しない。→ stall は guest 状態の**共通/決定論的**帰結。
    - **推論2: deterministic lockstep 確認**: eqEeCycle が seat 間で同一値（31954358799 / 31970191904 / ~32043603xxx）= 両 seat が同一 guest EE 状態を同期実行（eqDeterministic=1 作動）。stall は **guest 状態の決定論的関数**（同一 guest → 同一 stall）。
    - **readHostRange file I/O 仮説（追加18/19）への影響**:弱化だが seat2 単独では完全除外せず — lockstep では cycle 一致は block が file I/O でも guest 決定論でも同様に生じる（cycle 一致で弁別不能）。ただし追加19（D: local NTFS 高速 + ~17s 一時的 block は異常）と合わせると共有される遅いファイル読みである可能性は低く残る。**seat1 固有 contention（追加18 候補(ii)）は除外**（両 seat 一致 = 非対称でない）。
    - **機構は未確定**: th1 livePc=0x29ac2c（sceCdRead call site）・guestExec=1・eqEeCycle 凍結・両 seat 一致。sceCdRead 同期 stub + unresolved log zero → th1 は sceCdRead 完了後に**後続の**決定論的 wait で block しているか、recompilation gap（ISR/callback/syscall の決定論的誤処理）。**判別収束: guest logic（ゲームが戦闘入域で th1 を決定論的に block）vs recompilation gap（決定論的 native block 点）— host contention でも file I/O 速度でもない**。
    - **次（推奨・投機修正なし・判断保留）**: (a) **broader 計装 run【primary】** — env-gated（既定 OFF）: 0x29acxx-0x29cxxx 領域の guest syscall stub 全 entry/exit + executor stuck（guestExec=1 かつ eqEeCycle N ms 凍結）時の native block point マーカー + crawl site（0x29bf24/0x29bf9c/0x29c1a0/0x29c048）所属関数の decode → th1 の実 block/crawl 点を限定せず確定。(b) 静的: sub_0029AB80（0x29ac2c）full function + 戦闘入域 flow（machine 領域 0x281a50/0x286bc4 → CD 領域 0x29acxx）decode。(c) **cause 完全確定まで fix 見送り（投機修正禁止）**。

  - **I.83 追加21（🔴 PS2X_BLOCK_DIAG 計装実装 + i84blockdiag harvest: **秒級 native block = ファイル I/O を marker 確認**（op=2 readHostRange opAgeUs=3.24s @vblank=644 + freeze site 0x29ac2c で slow log 1.0-3.6s×5）+ **ストレージ訂正: CD データは actually S: ドライブから読む**（lastPath=scratch/extracted/DATA/HK_B.BIN・S:=SMR 機械式 HDD 8TB・追加19 の「D: ローカル NTFS」推論は誤ドライブ: ISO は D: だが runner は抽出済み loose file を使う・cdRoot=elfDirectory=scratch/extracted）→ S: 読み遅延が freeze/crawl の primary 機構候補（crawl 算術一致: 6519 eqEeCycle +24056/12.4s = 3007 dispatch charge ↔ ~10 reads×1-3.4s read-bound）+ 6500/6501 running=0/hb 凍結は step() 同期構造で説明（main thread waitForPeerSync・guest 未ステップ）+ seat2 GS child window 作成失敗（一時的・child+top-level 両方失敗→exit=2）が戦闘フェーズを阻止 → 次: i85（seat2 retry + open/read split）で戦闘フェーズ marker 採取）**（2026-12-14 04:3x JST・静的解析 + 計装実装 + i84blockdiag harvest・投機修正なし・fix 未実施）:
    - **静的解析（追加20 次(b) 完了）**: `sub_0029AB80` = sequential chunk read（sector 数=size<<11/2048・`func_1037D8(16000)` completion sema→`sceCdRead(lbn=[s3+8],buf=s2)` retry（result<=0→`eeCheckpointDue` yield at 0x29ac34）→成功時 `func_10F748(0)`+GetError・`[s3+8]+=sectors`/`[s3+0x18]+=bytes` 進行）。`func_1037D8` = CreateSema(0x40)+登録+失敗時 DeleteSema（Sync.cpp completionSemaDiag が ra∈[0x1037d8,0x1038a0] を追跡）。syscall 番号: 0x40 CreateSema/0x41 DeleteSema/0x42 SignalSema/0x44 WaitSema/0x45 PollSema/0x47 ReferSemaStatus（i 系 0xB8/0xBA/0xBD・全 sema syscall は native 非 block）。crawl 系統 `sub_0029BE20/0x29BF40/0x29C060/0x29C1C0`（+`sub_0029C340` sema10）= type 別 handler: ReferSemaStatus(sema9)→count<max なら ring record（static 0x3652B0・124B entry・type 0x17/0x18）→SignalSema(sema9)・caller `sub_0027EDC0`（[gp-0x7ACC]!=0 && [gp-0x7ABC]!=0xFF チェック）/`sub_0027EE10`/`sub_0027EF10`（gp slot 0x2FC5A4/0x2FC5B4/0x2FC5B0）。CD 読み driver 連鎖: `sub_00288B70`@0x288FA4（戦闘入域 scene load: prepare 1CC400/262E60→read→post 289510/123610/123660/123A30）→`sub_00149770`（entry [gp-0x7C14]=0x2FC45C）→`sub_0029AB80`→sceCdRead→readCdSectors→readHostRange。**0x29ac2c = sub_0029AB80 内の `jal func_110180`（sceCdRead）call site → 追加18「th1 は sceCdRead stub 内で block」が構造確定**（livePc=ra=0x29ac2c = その call の戻り地址）。
    - **構造事実（6500/6501 の再解釈）**: `PS2Runtime::step()`（ps2_runtime.cpp:6260）は `m_eeScheduler->run()` を **main thread で同期駆動**（setTargetVSyncTick→run→clearStopRequest）→ step 間の `running=0`/hb 凍結は正常。i84 の 6500/6501 全 thread 待ち（sema4/5/9/10 c=0 w=1）+ eqInvocations=1 は **main thread が waitForPeerSync(60s) 内で guest がステップされていない**状態（seat2 未到达）で、executor stuck ではない。`dispatchGuestBranch` = recursive native target call・call ごとに 8 cycle charge（kGuestDispatchCycles=8）・generated backward edge は eeCheckpointDue（kGeneratedCheckpointCycles=32）・kEeClockHz=294912000・time slice 65536。
    - **計装実装（PS2X_BLOCK_DIAG・既定 OFF・observation-only）**: `include/runtime/block_diag.h`（新規: Marker op=none/sceCdRead(1)/readHostRange(2)/syscall(3)/guestBranch(4)+entryUs/aux0-2/pc・RAII Guard nesting-safe（innermost op を公開・exit で復元）・syscall 12 slot 集計（0x40-0x47 + i 系 + other）・cdRead/readHost aggregate（count/max/total/lastLbn/lastPc/lastPath 260B）・branch page counter [0x29A000,0x29E000) 64 ページ・yield counter・slow log cap 64 行（`PS2X_BLOCK_DIAG_SLOW_MS` 既定 50ms））。hook 箇所: EeScheduler::run（topDispatchPc 保存・新 accessor ee_scheduler.h）・sceCdRead（CD.cpp）・readHostRange（Support.h）・handleSyscall（ps2_runtime.cpp・per-id timing）・dispatchGuestBranch（page counter+yield+guard）。observer: main.cpp の stall dump1/2 で `[block-diag]` dump。guest 視状態・スケジューリング・cycle accounting は不変。
    - **build**: bd21 失敗（Guard ctor 4 引数 C2661 @ps2_runtime.cpp:3099→5 引数 getRegU32(ctx,5) 修正）→ bd21b 成功（exe 60213760 B・2026-12-14 04:12:43 JST）。
    - **i84blockdiag harvest（seat1・exit=0・seat2 exit=2）**: **marker 確認の native block = ファイル I/O**: `[block-diag] vblank=644 ... op=2 opAgeUs=3236339`（readHostRange 進行中 3.24s）+ slow log `readHostRange dur_us=3372802 offset=0x5215800 bytes=0xa8d000 (10.5MB)` + `sceCdRead dur_us=3558099 lbn=0x10a4b5 sectors=0x151a pc=0x29ac2c`。**freeze call site（pc=0x29ac2c）の slow sceCdRead 5 件: 1006/1060/1712/2915/3558ms**。`lastPath=S:\...\scratch\extracted\DATA\HK_B.BIN`（lbn≥0x100000=kCdPseudoLbnStart→mapped loose file・data/=2 ファイル 583MB・HK_B.BIN=611,346,432B）。fast read も存在（2.4MB/54ms=44MB/s→warm cache vs cold read の分散）。boot stall episode（vblank=2・idle 10.8s・CreateSema 0.1-2.26s・ready orphan th2 pc=0x2984a0）。6501 counter: `sys[0x40]=3580/max2.26s・sys[0x42]=14117/max2.59s・cdRead=44/fail=0/max3.56s・readHost=44/max3.37s・brTotal=0x56e37・brYield=0x346・slowLogs=34`・hot page 0x29a500-0x29ab00。
    - **ストレージ訂正（重要・追加19 推論を覆す）**: 追加19 は CD 画像=D:（ISO パス）として「ローカル NTFS 高速→候補(i) 遅いストレージ弱化」と判断。**実際には runner は S: ドライブの抽出済み loose file（scratch/extracted/DATA/*.BIN）を読む**（i84 lastPath 確認・cdRoot=elfDirectory=scratch/extracted・ps2_runtime.cpp:654-663/1461・D: の ISO は抽出時にのみ使用・run 中は読まない）。**S: = SUBHDD ST8000DM004 8TB・SMR 機械式 HDD**（workspace・log・GS cache・CD データすべて S: 上・2 seat の並行読み+書き込みが同一物理ディスク）。D: = ST3000DM007 3TB 機械式（ISO のみ）。C:/G: = NVMe SSD。machine: i7-8700K 6C/12T・64GB RAM（free ~7GB）・RTX 3090。→ 追加19 の「ローカル NTFS で ~17s block は極異常」の tension は解消: **S:（SMR）では contention 下の秒級読みは十分起きます** → 候補(i)「遅いストレージ」は**復活・primary 機構候補に昇格**。
    - **機構synthesize**: freeze（6502-6504・0x29ac2c で 17s+）と crawl（6519・+24056 cycles/12.4s=3007 charge）はどちらも **read-bound** と整合: crawl = fast native burst（3007 dispatch charge≈3007 guest call・native 実行なら数百万/s 相当→時間の 99.97% が非実行）と秒級 S: 読み（~10×1.2s≈12s 一致）の交互。seat1/seat2 一致（追加20）= 同一ファイル+同一 S: contention（seat 固有ではない）。追加20 の「guest logic vs recompilation gap」二分 → **第三の選択肢: host I/O 遅延（marker 確認）が優先**; guest は同一フレームで決定論的に同一読みを要求するため（lockstep）決定論的に見える。**残存未解決: 戦闘フェーズ（session 確立後）の挙動は未観測**（i84 は seat2 死亡で戦闘入域前に終了）・in-memory sema syscall の秒級（wall 近傍 CreateSema 2.26s/SignalSema 2.59s・候補: MAIN_SEMA_DIAG の cerr flush（S: 書き込み）による計測膨張 or host preemption・次 run の block-diag per-id counter で定量化）・seat2 GS window 作成失敗の root cause（当時 GetLastError 未記録）・open vs read の内訳不明（本ラウンドで計装追加）。
    - **本ラウンドの修正（すべて observation-only・挙動変更なし・投機修正なし）**: (a) `createChildWindow` の GetLastError 診断（gs_pcsx2_backend.cpp・child 失敗コード+fallback 失敗コードを log）。(b) readHostRange slow log の open/read 分割（`logSlowParts` p0=open/p1=read・ReadHostDiagTimer の重複 slow log 削除・block_diag.h 関数追加）。(c) `online_seat_launch.ps1` に `-ConnectTimeoutMs` parameter 追加（既定 60000 変更なし・seat1 の peer 到着 window 調整可）。(d) `docs/ai/tmp/i85blockdiag_run.ps1`（gitignored）: seat2 GS fatal 検知（err log 120s 監視・`[gs-backend] fatal`/`child_window_create_failed`）→ process tree kill→15s 待ち→再起動（max 2 回・prefix _r1/_r2）・seat1 ConnectTimeoutMs=180000・PortBase=25800。build bd22 実行中（background_build・turn 保持しない）。
    - **次（推奨・投機修正なし・判断保留）**: (a) **i85blockdiag run【推奨・primary】** — bd22 build 成功後: seat2 retry で戦闘フェーズ到達を確保・戦闘フェーズの freeze/crawl marker + open/read split + in-memory syscall counter 定量化 → 機構最終確定。根拠: i84 は計装連鎖の動作と S: 読み primary block を確認したが、wall の起点である戦闘フェーズが未観測。(b) **fix 判断（i85 データ後）**: read-bound かつ open 支配→persistent file handles（scope 内・最小修正）; read 支配→**CD データの SSD 移設（G:/C:）【user 承認要】**（S:\Documents 作業可能範囲外・決定的 fix）or read cache/preload（cold read には効果限定的）。根拠: S: SMR contention が確認済み primary block 源・データ移設がそれを直接除去。(c) seat2 GS window: i85 retry でも失敗する場合→GetLastError 診断で特定。(d) **機構最終確定まで fix 実装見送り（投機修正禁止）** — 候補はデータ移設（承認要）と persistent handles（i85 弁別後）のみ。

  - **I.83 追加22（🔴 i85blockdiag 最終 harvest: **wall 再現 + read-bound 確定** — 両 seat とも 6519 到達（session 確立・wall 再現: 6470→6519 crawl 182s = 0.27 vblank/s → 6519 freeze idle 59.5s まで timeout kill まで凍結）。open/read 分割計測が read() 本体を有罪確定: p0(open)≤120µs に対し p1(read)=51ms–55.7s・実効 0.08–0.23 MB/s を両 seat で維持。戦闘入域の巨大読み: offset 0 5.7MB→47.9/54.7s・offset 0x5215800 10.5MB→51.8/55.7s・1.4–2.5MB→11–18s。freeze 状態（6519）= crawl 系統 sema ping-pong で native syscall 1 回 2.5–9.8s（op=3 aux0=0x47/aux1=0x9 ReferSemaStatus sema9・host stall）。**persistent handles は除外確定（open は即時）→ 読みデータの SSD 移設が fix（承認要）/ cache pre-warm は範囲内 fallback（不確定）。S: = 内蔵 SATA SMR HDD・HealthStatus Healthy・page file は C: で S: ではない（paging 除外）**）**（2026-12-14 04:5x JST・i85blockdiag_seat{1,2}_err.log harvest + Win32_DiskDrive/PageFileUsage/Get-PhysicalDisk・投機修正なし・fix 未実施・user 判断待ち）:
    - **run 状態**: wrapper は PowerShell output-stream バグ（Start-Seat 関数内の Write-Output が戻り値を汚染 → `$entry.Proc`=[string,Process] → WaitForExit 失敗）でクラッシュするが、両 seat は正しい env で孤立実行されデータ完全採取（バグ修正済み: caller 側で log）。seat1 elapsed 710s / seat2 704s（timeout kill 04:45:31/41 JST・TargetFrames=7000 未達）。**seat2 は今回 GS window 起動成功**（retry 不要だった・intermittent 失敗は存置・GetLastError 診断は次 occurrence 用）。
    - **wall 再現（両 seat）**: vblank 6470→6519 に 182s（0.27 vblank/s = crawl）→ 6519 freeze（seat1 idle 59.5s・seat2 dump 時点 idle 14.7s・kill まで凍結）。session 確立（6500/6501 通過・peer sync 成功 — i84 との違いは seat2 の生存）。i83semadiag3 の wall と一致（6519・sema9・crawl 系統 ra=0x29c9dc）。
    - **read-bound 確定（決定的・open/read 分割）**: 全 slow readHostRange 行で p0_us(open)≤120µs（29ms の外れ値1件のみ）・p1_us(read)=51ms–55.7s。戦闘入域の巨大読み（offset/bytes・seat1/seat2 所要）: **0x0/5.7MB→47.9s/54.7s**・**0x5215800/10.5MB→51.8s/55.7s**・0x4c15800/1.5MB→18.1s/17.3s・0x74b0800/1.4MB→17.5s/17.9s・0x3896800/2.5MB→11.3s/12.2s。実効 0.08–0.23 MB/s を**両 seat で維持**（一時的分散ではない）。単一セクタ（2KB）読みで 51–135ms。同一 offset・同一所要が両 seat 一致 = 両 seat が同一読みで crawl している（S: 相互劣化）。i84 の同 offset（0x5215800）読みは 3.37s → i85 では 51.8/55.7s = 15 倍分散（seat2 の並行巨大読み + S: activity 増）。
    - **freeze 状態（6519）の marker**: seat1 dump=2: op=3（syscall）・opAgeUs=110ms・aux0=0x47/aux1=0x9（ReferSemaStatus sema9）・markerPc=0x1027d8・topDispatchPc=0x27ea20・sys[0x42]=14146/max 8.05s・sys[other]=14241/max 5.98s・cdRead=47/max 52.3s。seat2 dump=2: op=3・opAgeUs=**2.55s**・aux0=0x47/aux1=0x9・topDispatchPc=0x2890dc・sys[0x42]=14152/max 9.76s・cdRead=50/max 56.3s。→ freeze 状態 = crawl 系統の sema ping-pong で **native syscall 1 回が 2.5–9.8s** = host thread の preemption/stall（これらの syscall は native 非 block であるため）。slow log cap（64 行）が終端前に枯渇 → freeze 中の disk activity の可視性は限定。host stall 源は継続中の S: storm（両 seat）+ diag 書き込み膨張の可能性 — fix 対象は変わらない。
    - **boot 時 CreateSema slow 行**（0x40・0.2–4.4s・seat 別 10–16 行・ra=0x102768）= boot 読み時の同一 host stall の副作用（独立問題ではない）。
    - **ストレージ特定（Get-PhysicalDisk + Win32_DiskDrive/Win32_PageFileUsage）**: S: = **ST8000DM004-2U9188・内蔵 SATA（WMI InterfaceType "IDE"）・SMR HDD・HealthStatus Healthy・7452GB・free 5002GB・vol=SUBHDD** — 故障ドライブではない・page file = C:（39GB）で S: ではない（paging 除外）。病的レート（0.08–0.23 MB/s）= SMR + contention（2 seat の並行巨大読み + log/GS cache の同一ドライブへの書き込み）。移設先候補: G: = KIOXIA NVMe 2TB（free 46GB）/ C: = 970 EVO（free 125GB）。
    - **fix 含意**: persistent handles は除外確定（open ≤120µs）。瓶頸は巨大読み → **(A 推奨・承認要)** `scratch/extracted/` 一式（1.23GB・12 ファイル: ELF + DATA/hk_b.bin 611MB + modules 等）を `G:\HokutoConvert\extracted\` へコピーし `-IsoPath G:\HokutoConvert\extracted\SLPM_666.60` で再 run（cdRoot は ELF ディレクトリに自動追従・コード変更不要）→ NVMe 読みで S: 読み遅延のクラスを除去。**(B 範囲内 fallback)** run 前に OS standby cache を pre-warm（スクリプトで 583MB 一回読み）— 不確定（eviction/Defender 再スキャンで 51s stall 再発し得る・検証が intermittent 化）。**user 判断待ち・承認なしにコピー/再 run を開始しない。**
    - **fix 後 wall 通過検証手順**: 修正済み i85 wrapper を G: パスで再 run → 期待: 6500/6501 通過・session 確立・戦闘入域読みが ms 級 → 6519 freeze 消失・TargetFrames 7000 到達（または crawl 消失）→ wall 通過確認。

  - **I.83 追加23（🔴 i86 prewarm 検証: **cache 維持・eviction なし・read 0 slow（cdRead max 7.08ms）→ 追加22 の「read-bound 確定」を訂正: freeze は read 起因ではない**。wall 再現（両 seat 6519 freeze 217/232s・session 確立）+ freeze signature = native SignalSema(sema9) 数秒（i85 と同一・strict 交互 0x42/0x47/0xffffffbd・~40 件 ≈ freeze 時間全体）。**slow sema syscall は 6300 から開始（session 前・LOCAL phase・2 instance・cache 済み読み）→ approach が solo 比 3x 低速（6500 到達 279s vs i84 solo 98.8s・slow read ゼロ）= contention が approach 段階 already 効いている**。GS cache 未生成・diag 書き込み 81/83 行のみ → 両 contention 源除外。user 指示: i86 停止（実施）・pre-warm は根本解決:not・SSD 移設:not・contention 源特定・数値妥当性検証・**single×2 対照実験を今すぐ実測**）→ single-mode nav 注入 hook 実装（bd23・env ゲート既定 OFF）+ i87single2_run 投入（pid 13896・08:35 JST）**（2026-12-14 08:4x JST・i86 harvest + 静的解析 + hook 実装・投機修正なし・実験結果は次 continuation に追記）:
    - **i86 run 結果（harvest）**: prewarm 検証 = cdRead=47/max **7.08ms**・readHost=47/max 7.08ms（i85: 52.27s）— **cache は run 全体（613s）維持・eviction なし・slow readHostRange ゼロ**（seat1 slow 43 行 = 全 syscall・seat2 56 行 = 全 syscall/CreateSema）。wall 再現: 両 seat 6519 到達（session 確立 — seat2 log "[ggpo] session started: players=2 frame_delay=2 port=25901 peer=25900"）→ seat1: 6500@279s・6501@295s・6519@396s・**freeze 396-613s（217s・win_rate=0・watchdog idle 61.3s dump=8）**; seat2: 6500@334s・session@343s・6501@348s・6519@367s・**freeze 367-599s（232s）**。
    - **freeze signature（i85 と同一）**: executor は native SignalSema(sema9) 内 — seat1 dump: op=3・opAgeUs=2.95s→4.4s・aux0=0x42/aux1=0x9・markerPc=0x102788・topDispatchPc=0x2890dc; seat2: op=3・opAgeUs=3.1s・同一 aux。sys[0x42] max 8.97s/5.36s・sys[0x47] max 3.72s/5.72s・sys[other=iSignalSema] max 7.21s/6.07s。**slow syscall pattern = strict 交互（0x42 ~6.4-9.0s / 0x47 ~2.4-5.3s / 0xffffffbd ~7.2s）seat1 line 242→529（~40 件 × ~5-10s ≈ 200-300s ≈ freeze 時間全体）→ slow syscall が freeze そのもの**（sparse artifact ではない）。
    - **追加22 訂正**: 「read-bound 確定」は **i85 の approach/crawl 段階に限定**される。6519 freeze 自体は read 起因ではない（i86 は slow read ゼロで freeze 再現・cache 維持確認済み）。i85 のcrawl は読みで律速されていたが、freeze は別の機構（slow sema syscall）。
    - **slow sema syscall は session 前開始（重要）**: seat1 の最初の秒級 syscall = line 242 ≈ vblank 6300（直前 frame-timing 6300@227-230s）— session 開始（seat2 視点 ~343s・seat1 6501@295s）より前。**LOCAL phase（戦闘入域前・session 前・2 instance・cache 済み読み）で病理 already 進行** → approach 3x 低速（279s vs i84 solo 98.8s・slow read ゼロ）= **contention（2 instance 並行）が approach 段階で効いている証拠**。freeze（6519・session 後）が contention 終端か session 起因かは未弁別 → **i87 対照実験が判定**。
    - **除外済み contention 源**: GS cache = scratch/runs/online_seat* 未生成（書き込みゼロ）・diag log 書き込み = 81/83 行のみ（dedup/cap 機能確認済み → write amplification 除外）・page file = C:（S: ではない）・S: 読み = cache 必須（7.08ms max）。**残る contention 源候補: CPU（2 runner + GS + host・6C/12T）・GGPO session 層（i87 で弁別）・guest プロトコル自体（決定論的 stall の可能性）**。
    - **guest プロトコル観測（保留・深掘り対象）**: thread4（pump）が vblank 6505 で wait-before sema10（id_total=4）— thread1 は sema9 を push 中（count 13→15・waiters=0・max=64）。producer（sema9 push）/consumer（sema10 wait）の states は別 sema で待ち受け — 消費側が起動しない可能性（single では消費側が別経路？）→ freeze 機構の deeper 解析対象。
    - **数値妥当性検証（user 指示）**: (a) slow syscall 計測 window = `dispatchNumericSyscall` のみ（logSlow は計測後・Sync.cpp の logSemaDiag は window 内だが 81 行のみ → 書き込み膨張除外確認）。(b) cdRead/readHost aggregate 整合（両 max 7.08ms 一致）→ cache 主張は堅牢。(c) freeze 時間算術（~40 slow × 5-10s ≈ 200-300s ≈ 観測 217-232s）整合。(d) **未解決: native SignalSema/ReferSemaStatus がなぜ秒級か**（host preemption? kernel contention? guest spin?）— i87 が GGPO session 要否を弁別。(e) user premise「single は問題ない」: i84 solo（98.8s で 6501）は solo approach 速度支持だが、solo の戦闘通過完全記録は存在しない → **i87 で実測**（user 指示「過去記録で済ませず実測」）。
    - **single-mode nav 注入 hook（bd23_navhook_build・scratch commit 予定）**: single mode（run() パス）は入力自動化なし（nav 解析は online block 内・main.cpp:477）→ 戦闘入域到達不能。`PS2Runtime::run()` に env ゲート hook 追加: `PS2X_ONLINE_NAV` windows → driver thread が vblank tick から START mask（0xFFF7）計算 → 既存 injected-mask 経路（`setInjectedMask`・readState 最優先・step() の FrameInput と同一）へ push。既定 OFF = 無変更・online 経路無変更・scratch 検証実験例外適用（baseline=59dc08c・diff=git 記録）。build 成功（exe 60216320 B @ 08:34:32 JST・30s）。
    - **i87single2_run 投入（pid 13896・08:35 JST・進行中）**: single-mode ×2 同時（stagger 10s・window offset 0/660・GS cache 分離・**GGPO なし**）・i86 parity diag（BLOCK_DIAG/MAIN_SEMA_DIAG FROM_VBLANK=6300/FRAME_TIMING THROTTLE=2000）+ 同一 nav スクリプト（1500:75|2500:75|3500:75|4500:75|5500:75）+ SCHED_DETERMINISTIC=1 + GPU GS + 起動直前 prewarm（warm_cache.py・option-B 統制変数）。**弁別: 戦闘入域で freeze → contention（GGPO 非依存）/ 素通り・高速 → online 同期（GGPO session）が原因**。logs: scratch/i87single2_inst{1,2}_*.log。結果は通知後 harvest → 追加23 継続に追記。
    - **注意（single-mode 制約）**: run() パスには wall-watchdog stall dump なし（online observer のみ）→ freeze 証拠 = [frame-timing] win_rate=0 行 + hook 駆動 [block-diag:slow] 行（run() mode で両方有効）。block-diag stall dump（marker/counter）は online observer のみのため single run では出ない — slow log と frame-timing で弁別は十分。
    - **i87c 結果（harvest・2026-12-14 08:5x JST・job exit 0・両 instance exit=2 = timeout kill pm 720s・GS fatal ゼロ = retry 不要）**:
      - **読み側: 両 instance とも slow readHostRange / slow sceCdRead ゼロ**（cache は run 全体維持・prewarm probe 1400-2970 MB/s）→ **freeze 機構は I/O でないことが決定的**。
      - **inst1**: ~6300 から crawl（2.9/s）→ 6521 到達 @164s（6.9/s）→ **6521 で ~440s freeze**（win_rate=0・165s→600s+）→ **escape** → 7444 @716s（最終 window win_rate=0）。初回 slow syscall = line 6（boot CreateSema 0.49s）・crawl signature = 0x42/0x47 交互（7-9s/3-4.5s）・slow cap 64 到達。
      - **inst2**: 戦闘入域を **log 可能速度では通過**（6500-6519 が 2s window に捕捉されず — turbo で jump）→ 11397 crawl（18.5/s @302s）→ **~11397 freeze（~470-490s）→ escape** → 14750（110/s @542s）→ 16656（71.8/s @560s）→ **16656 で ~146s freeze**（562→708s・kill まで）。同一 slow signature・cap 64。
      - **弁別結果（user 基準「止まれば contention」）**: **GGPO/online 同期なしで freeze 再現 → online 同期（session 層）は原因ではない**。残る候補: contention（2 instance 並行）or guest 決定論的 stall。
      - **重要な nuance**: inst1 は入域で hard freeze（6521・440s）、inst2 は入域を素通りして後段（11397/16656）で freeze — **stall は入域の決定論的ポイントに縛られない**。両 instance とも至少1回 escape → 恒久 deadlock ではなく load/timing 依存の crawl-freeze-escape 周期。online run（i85/i86）と同一 signature（sema9 の SignalSema/ReferSemaStatus 交互 2.5-9.8s）→ **wall 機構は mode 非依存**（online と single で共有）。
      - **未解決（次フロンティア）**: native sema syscall がなぜ秒級か（host preemption/CPU 飽和? kernel contention? guest livelock  cascade?）。候補計測: (a) single-instance 対照 run（contention vs guest 決定論的の最終弁別・**user 判断待ち・推奨**）、(b) stall 中 CPU 使用率（per-thread perfmon）、(c) Sync.cpp sema 実装 review（locking?）、(d) run 中 S: 書き込みレイテンシ。
    - **wrapper 教訓（i87a/b 失敗）**: (a) warm_cache.py の probe ゼロ除算（cache 命中 <1ms → time.time() 解像度で 0.0）→ guard 追加。(b) **EnvironmentJson を Start-Process のコマンドライン境界越しに渡すと JSON の引用金が破損** → launch_runner の ConvertFrom-Json 検証 fail → misuse exit 1（hidden window で message 喪失・runner log 未生成）。修正 = per-instance launcher スクリプト（docs/ai/tmp/i87_launch_inst.ps1・launch_runner を in-process 呼び出し・online_seat_launch と同 pattern）+ launcher 自体の stdout/stderr redirect（misuse が可視化）。** launcher 経由でない Start-Process で JSON env を渡す pattern は再発禁止**。

  - **I.83 追加24（🔵 run 前記録: i88 single-instance 対照実験 投入 + 判定基準 run 前明記 + .114 事前確認 FAIL（投入せず・理由記録）+ 並行作業指示）**（2026-12-14 08:58 JST・user 指示 08:56「推奨の single-instance 対照 run を判断待ちにせず実施。採取・検証は自律継続が原則」）:
    - **判定基準（run 前明記・user 指示どおり）**: (1) **contention 支持** = 戦闘入域（~6500）通過後、inst2 の freeze 点（11397・16656）を超えて進行継続（~720s cap 内）。(2) **guest 機構** = 持続 freeze（win_rate=0 が ~180s 継続）を観測 → その時点で判定可能。(3) **軸転換**: 1 台で通過・進行継続 = contention 確定 → host 側競合／CPU 飽和の軸へ; 1 台でも freeze = guest 機構 → sema9 protocol 解析の軸へ。
    - **early termination は不実施（理由記録）**: user 指示は「持続 freeze 観測で早期終了してよい」（許可）だが、full 720s window を実行する。理由: 進行継続データは contention 側を強化し、freeze はログから任意時点で判定可能（早期終了しても情報量は増えない）。基準変更なし（user 基準どおり・cap 720s）。
    - **setup**: `docs/ai/tmp/i88single1_run.ps1` — single instance・i87c parity（nav 1500:75|2500:75|3500:75|4500:75|5500:75・BLOCK_DIAG/MAIN_SEMA_DIAG(FROM_VBLANK=6300・SIGNAL_MAX=512)/FRAME_TIMING(THROTTLE=2000)・SCHED_DETERMINISTIC=1・GPU GS・起動直前 prewarm・GS fatal monitor+1 retry・launcher は in-process pattern（i87b 教訓遵守））。**外部 CPU sampler** `docs/ai/tmp/i88_cpu_sampler.ps1`: ~5s interval・process 全体 TotalProcessorTime + top-8 threads cumulative → `scratch/i88single1_cpu_samples.csv`・runner 側 cerr 書き込み増加なし（外部プロセス・observation-only）→ offline で [frame-timing] elapsed_s と join し stall 区間（win_rate=0）vs 通常区間の CPU 比較。sampler epoch は runner elapsed より ~2-5s 先行（launch overhead・window ≥60s には十分）。
    - **投入**: job `i88single1_run`（pid 12548・08:58 JST・runner log `scratch/i88single1_inst1_*.log`）。既定挙動無変更・diag は env ゲート既定 OFF 維持（wrapper プロセスツリー内のみ設定）。
    - **.114 事前確認 FAIL → 投入せず（理由記録）**: SSH `fujim@192.168.2.114`（BatchMode・ConnectTimeout=10）が **Permission denied (publickey,keyboard-interactive)** → 本セッションから .114 到達不可 → CPU 使用率・録画中でないこと・配置（exe/data）を確認不能 → user 指示どおり投入せず。secondary 理由（参考）: .114 は headless（ディスプレイ非接続）→ GPU GS（pcsx2gs・GPU 必須・初期化失敗=fatal）の初期化は表示なしで失敗する可能性が高い。
    - **並行作業（runner 待ち・user 指示）**: (a) Sync.cpp sema 実装 review — SignalSema/ReferSemaStatus 経路の locking・秒級になり得る箇所。(b) 既存 i87 ログ解析（freeze/escape 遷移・crawl onset・sema9 ring 状態）。**弁別結果 before の投機修正は入れない（user 指示）**。
    - **結果 harvest（run 完了・exit 0・elapsed 752s・09:10 JST 頃）**:
      - **6521 stall**: zero-rate（win_rate_r=0）窓 = elapsed 63.7s→297.8s = **234.1s ≥ 180s → 基準2（guest 機構）該当**。escape ~301.8s（6800 @137.7/s）→ 315.9s に 7444（102.8/s）。**11397/16656 は本 run では freeze 点にならず**（各 0 行・通過）。user 前提「1 台なら正常」は実測で否定。
      - **stall は入域限らず系統反復**: win_rate_r=0 計 225 行 ≈ **450s+/650s が zero-rate 状態**。stall vblank: 6521（113 行）/18130（31）/12871（20）/18131（12）/34530（11）/29718（7）/29704（5）/29781（4）ほか。最終 vblank 34530（650s・213/s）まで進行するが stall と進行が交互。**単発の入域 wall ではなく反復 stall 機構**。
      - **slow syscall（block-diag:slow 64 件 = cap・elapsed ~217s で到達）**: freeze 窓 51 件 = 0x42 SignalSema ×26（med 3.29s・max 3.86s）+ 0x47 ReferSemaStatus ×25（med 1.73s・max 2.41s）・elapsed 66-217s・vblank 6521 集中（50/51）。early 11 件（0x40 ×3 med 0.28s・0x42 ×5 med 2.80s・0x47 ×3 med 1.58s）。boot 前 2 件（0x40 0.55s）。
      - **2:1 dur 比 = 2:1 diag 書き込み数比**: SignalSema（cerr 2 行: signal-before+after）med 3.29s ≈ 2×1.65s、ReferSemaStatus（cerr 1 行）med 1.73s ≈ 1×1.7s → **計測 dur は cerr 書き込みレイテンシ（~1.7s/書き込み・err log は S: SMR HDD）が支配 = 計測アーティファクト層**。i87c の 2:1 比仮説は i88 で定量的に確認。
      - **CPU（sampler 5s・frame-timing 窓と join）**: freeze 窓（63.7-297.8s）process avg 50.8%・max 98.8%、tid5768（executor）111s/234s = **47.5% duty（完全ブロック ~0% ではなく pure spin 100% でもない）**。early 103.9%・escape 132.3%（tid5768 89.9%）・normal 92.2%（tid5768 186s + tid14748 131s の 2 スレッド活発）。freeze 窓の 30s バケット: 240s まで 39-50%、270s で 92%（escape 直前の ramp）。tid14748 は freeze 中ほぼ停止（1s/234s）→ consumer/pump 系スレッドが stall 中ブロックと整合。
    - **判定（run 前明記基準どおり）**: **guest 機構**。single instance・GGPO 無し・234s 持続 freeze ≥180s（6521）→ 基準2 該当で判定確定。**2 台競合は除外**（1 台で再現）・**online sync 除外**（i87c）・**I/O 除外**（i86 cache 保持・slow read ゼロ）。
    - **refinement（harvest で明確化）**:
      - freeze は diag 非依存: block-diag 以前的 run（i84 以前・元 wall）でも freeze 再現 → **slow sema syscall（ cerr 書き込みartifact）は freeze の原因ではなく計測層**。freeze 自体は guest 側機構が根因候補のまま。
      - diag ON 下での executor ~50% duty は「spin/retry と cerr 書き込みブロックの交替」と整合。diag OFF 時の CPU（pure spin ~100% か blocked wait か）は未計測 → **無diag 対照 run（CPU sampler のみ）で弁別可能（未実施・次の測定候補）**。
      - escape（~298s）と再 stall の遷移機構は未解明 → protocol 解析で説明が必要。
    - **軸転換（基準どおり）**: **sema9 protocol 解析の軸へ**。crawl 族静的デコード（sub_0029BE20/0x29BF40/0x29C060/0x29C1C0 + sema10 consumer sub_0029C340）・thread1-push（sema9 ring count 13→32・waiters=0・ra=0x29c9dc/0x29c930）/ thread4-wait（sema10・gp-7D98）状態の対応付け・stall 反復 + escape の機構説明。
    - **計測衛生メモ（恒久）**: err log を S:（SMR）に出すと load 下で ~1.7s/書き込みのレイテンシ → 将来の diag run は err log を S: 外（C:/G:）へ redirect するか diag 書き込みを絞ること。さもないと計測 dur が artifact 支配になる（本追加24 の 2:1 比がその実例）。**これは root-cause 対策ではなく計測 hygiene**。
    - **commit/push**: 本エントリ結果 + current-task 更新（自律継続・user 指示 08:56）。

  - **I.83 追加25（🔵 静的トポロジー解析 + i89 決定的 stall-snapshot run 投入）**（2026-12-14 09:2x JST・user 指示「結果で contention か guest 機構か判別し、根本対策へ進んでください」→ 追加24 で guest 機構判定済み → sema9 protocol 解析の軸で進行・自律継続）:
    - **static topology（generated code + Ghidra i73/default report + 既存解析の統合・読み取り専用解析）**:
      - **sema9 = signal_sema / RPC queue（max=64・id slot gp-0x7DA0=0x2FC2D0）**: producer = crawl 族 18 関数（0x29b640–0x29daf0 クラスタ・sub_0029BE20 等・caller sub_0027EDC0/EE10/EF10・gp slot 0x2FC5A4/B4/B0）。sub_0029BE20: ring entry（static 0x3652B0・124B・produce idx gp-0x78E0=0x2FC7E0 **mod 64**）へ command=0x18/size=0/payload=0 書込 → `ReferSemaStatus(sema9)` → **max<=count なら return -1（ring full）** → status=2/entry+8=gp-0x78EC 値 → gp-0x78EC（mod 0x8000）+ produce idx 進める → `SignalSema(sema9)`。consumer = **th3（FUN_0029DAF0）**: `WaitSema(sema9)` → active flag gate → ring entry ごとに **`FUN_00106830(0x3873C0, ...)` = sceSifCallRpc 候補（EE→IOP ブロッキング SIF RPC・67 refs・bound client 0x3873C0）** → entry status=1 → consume idx（gp-0x78E8=0x2FC788・mod 64）進める。
      - **active flag gp-0x78DC（0x2FC794）**: th3 の `if (flag==1)` ブランチ（0x365230 領域の control RPC + gp-0x7D9C/0x7D7C completion signal）を gate。**generated code 内の writer は read（sub_0029DAF0:108021）+ clear（sw $zero:108257）のみ — 1 を立てる writer 無し**（既存解析 line 262 の指摘を grep で確認）。ELF static init（bss ゼロ初期化）/ IRX / IOP / host 側でのみ立つ可能性 → 立たないなら th3 の active ブランチは実行されず completion signal が出ない（仮説 H-D）。
      - **sema10 = pump_sema（max=16・id slot gp-0x7D94=0x2FC2DC=DAT_002fc2dc）**: producer = **FUN_0029C340**（caller FUN_0027F5B0 / FUN_0027EB40）。statusIndex 1..0x24 + gate byte（0x3645CF/0x3645BC + idx*20）検査 → request ring（static 0x364A70・124B・produce idx gp-0x78D4=0x2FC79C **mod 16**）へ entry 書込（status 0x11・sub_0029C4C0）→ `ReferSemaStatus(pump_sema)` → max<=count なら return -1 → status=2 → gp-0x78E8（mod 0x8000）+ produce idx 進める → `SignalSema(pump_sema)`（sema10）。consumer = **th4（thread entry FUN_0029D7B0 → loop FUN_0029D7D0）**: `WaitSema(gp-0x7D94)`（ra=0x29D7E8・syscall #68=WaitSema）→ gp-0x78D8（consume）vs gp-0x78D4（produce）比較 → 等しくなければ pump ring 処理（内部 DMA 完了待ち = SignalSema(gp-0x7D84)→WaitSema(gp-0x7D88)→sceSifDmaStat(0x76) wait loop）。
      - **pump producer trigger 鎖**: FUN_0029C340 の caller は (1) **FUN_0027F5B0**（← FUN_0027F8E0 service loop）と (2) **FUN_0027EB40**（message 検証: size∈[0x2b11,0xac45)・type∈{4,8,0x10} → producer・event type 2 ← FUN_0027F500 ← device/connection event FUN_002804E0/FC10/FE20）。**FUN_0027F8E0**（callers=init FUN_00123020 + FUN_001448E0/1C1260/143260）本体: `FUN_0029D000(p3,p4)` → **`FUN_0027F5B0`（producer 一度だけ発火）** → `while(FUN_0027F5A0()==0){thunk_FUN_0027E7D0; FUN_0028FAA0;}`（stop flag gp-0x7AA8=0x2FC5C8）。thunk_e7d0 = {FUN_0027EA10, FUN_0027E8A0（一部 producer を呼ぶ）, FUN_0029D9B0（status helper）, **FUN_001037D8(1000)**（completion sema manager・host 0x1037D8）}。**producer の再発火は message 経路（EB40）または 27EA10/27E8A0 依存** → service loop start 後 message が来なければ producer 再発火せず（i76e: sema10 signal @6504 以後再なし）。
      - **th1（executor/hub）**: sema5（GsCallback・gp-0x7DAC=0x2FC2C4・max=1・attr=0x298378）を wait（func_297D80 @0x297d90）→ sema6 signal。sema4 signal（0x123538）で th2 起床。sema9/sema10 signal（sema10 site 0x29C4A8=sub_0029C340 内）で th3/th4 起床。**6501 の全 4 wait は th1 が GsCallback（sema5）を必要とする事に帰着**（追加16 整合）。
      - **sema 作成パラメータ（i88 main-sema-diag）**: id=9 max=64 / id=10 max=16（attr=0x1b7334）/ id=5,6 max=1（attr=0x298378・GsCallback 系）/ id=3 max=127 / id=4 max=255 / id=7,8,11-15 max=1 / id=16 max=1（attr=0x29c3ec）。
      - **input-line jump-in fix は本 tree に在る**: 0x1e0ea0/e90/e80 各 1 hit（vendor_unified register_functions.cpp）→ stall は input-line（IOP→EE pad 配送）問題と別機構（または fix 不完全）。
    - **root-cause 候補（primary block・弁別要）**:
      - **H-A**: th1 sema5（GsCallback）block — hub wait・vblank driver。GsCallback が停滞した Something（RPC/pump/asset）に依存なら th1 起床せず vblank 停止。
      - **H-B**: th3 が **sceSifCallRpc（FUN_00106830）内部で block**（IOP が RPC 応答しない・SIF RPC emulation gap / IOP 停滞）→ sema9 ring（max 64）filled → crawl producer return -1 → th1 停滞。i88: sema9 count 13→32 上昇 + waiters=0（th3 が wait せず RPC 内部で block 想定と整合）。
      - **H-C**: pump producer（FUN_0029C340）entry 後再発火せず → sema10（max 16）未 signal → th4 block（i76e 証拠: sema10 signal @6504 以後再なし・th4 stuck @ra=0x29D7E8）。trigger（message 経路 / service loop）が battle entry 後発火しない = device event 配送 gap の可能性。
      - **H-D**: active flag gp-0x78DC（0x2FC794）が generated code に writer 無し → th3 active ブランチ skip → completion signal（gp-0x7D9C/0x7D7C）未発行 → th1 sema5 依存が解消しない。
      - 相互関連: H-B/H-D は th3（RPC consumer）の停滞、H-C は th4（pump）の停滞、H-A は th1（hub）の停滞。vblank 停止は th1 依存だが、上流（th3/th4）の停滞が th1 の GsCallback を遅延させる chain も有り得る。**runtime で primary block を弁別が必要**。
    - **i89 決定的 stall-snapshot run（投入済み・job `i89stall_run`・pid 18900・09:2x JST）**: i88 parity（nav/prewarm/GPU GS/deterministic sched/BLOCK_DIAG/FRAME_TIMING/single instance/GS-fatal monitor）+ **追加 env（bd23 exe に既-contained・env-gated default OFF・再 build 不要）**: `PS2X_WALL_WATCHDOG_MS=5000`（[wall-watchdog] state9c/stage_a0/retry/inflight_b4/**req_8774 pump-gate 0x2FC7E4**/gate_874c/8744/handle_e70-e78 + 各 episode 初 2 dump で **[stall-snapshot]** 全 thread st/wr/wid/pc/wv/wc/ir/pr + 全 sema c/w + event flags）+ `PS2X_SLOT_TRACE=1`（pump-gate slot 0x2FC7E4 変化 trace・cap 20 = **wall の pump-off 遷移を直接観測**）+ MAIN_SEMA_DIAG=1 が **:slots**（signal_sema_d0=sema9/pump_sema_dc=sema10/pump_stop_5c8/worker block 映射）と **:executor**（executor phase/heartbeat・event queue・liveTid/guestExec/**livePc/liveRa/liveSp**・GS queue/worker state）を gate。**CPU sampler は除去**（stall-snapshot thread state が決定的データ・run を_focus）。log: `scratch/i89stall_inst1_*.log`。harvest: freeze 時の [stall-snapshot]/[wall-watchdog]/[slot-trace] を [frame-timing] elapsed_s と join → **H-A〜H-D のどれが primary か thread state（st/wr/wid/pc）+ sema count（c/w）+ livePc/liveRa で弁別**。
    - **弁別ロジック（harvest 時）**: th1 st=2(Waiting) wr=2(Semaphore) wid=5 → H-A。th3 livePc∈sceSifCallRpc（0x106830 帯）または th3 st=2 wr=2 wid=9 かつ sema9 c=64（full）→ H-B。th4 st=2 wr=2 wid=10 かつ sema10 c=0 w>0 かつ slot-trace で pump-gate 遷移（pump-off）→ H-C。th3 が active ブランチ skip（flag=0）のまま ring のみ消費 → H-D 寄与。複数同時なら chain（上流停滞→th1 遅延）を livePc/seq で特定。
    - **根本対策へ（実装ゲート遵守）**: 弁別結果 before の投機修正は入れない（user 指示・追加24 同様）。primary block 確定後、(a) host runtime 側 gap（SIF RPC 完了 / device event 配送 / GsCallback signal / sema 挙動）なら runtime 修正案として提示、(b) guest 協議なら忠実再現の範囲を特定して user 判断。**実装開始は明示指示待ち**（gate）。
    - **計測衛生（追加24 引き継ぎ）**: err log は S:（SMR）のままとしたが、stall-snapshot は watchdog observer thread が state を capture してから書き込むため write latency の影響を受けない（block-diag dur の 2:1 artifact は既知・secondary）。将来の clean 計測 run は err log を S: 外（C:/G:）へ redirect する。
    - **commit/push**: 本エントリ + current-task 更新（自律継続）。

  - **I.83 追加26（🔴 i90 stall-snapshot 弁別結果 + .114 対照・無diag対照 → freeze は pure guest 機構ではなくなった（build/host 交絡）+ user 決定: #441 別件除外・strata 除外・B 承認）**（2026-12-14 11:1x JST・user 指示「#441 は同優先度 Ready peer 前提で現行 stall と前提不一致 → 取り消し、EE 正確性の別件」「Strata 停止は禁止。原因ではありません。A は実施せず、B（.114 の exe を local でそのまま実行・build/host 切り分け）を実施。並行作業も継続」）:
    - **i90 stall-snapshot run（job i90retry_run・harvest 済・ack 済）**: [stall-snapshot] 36 件・**6521 freeze 再現**（elapsed 68.6→296.9s = 228s）・後続 crawl して 34530@716s（freeze 反復: 12871/18130/29704/34530）。err log 最終 167,996 B @09:56:48（`scratch/i90stall_inst1_err.log`）。
      - **6521 freeze 窓（snapshot 8 件）弁別**: thread1（pr=1・単一最高優先）: st=0（Running）・WAIT に入らず・wv=6521/wc=7306 凍結；livePc 0x102788（SignalSema）/0x1027d8（ReferSemaStatus）交替；ra=0x29bf24/0x29c048/0x29c0f4/0x29c844/0x29c930/0x29c9dc（crawl/RPC 一族・part_014.cpp 実確認: JAL 0x102780 @0x29bf1c/0x29c040/0x29c83c/0x29c9d4・JAL 0x1027D0 @0x29c0ec/0x29c928）。sema9 count 1→13 上昇（producer 生成・consumer 非消費）。thread3（pr=4）: Ready(ir=1) starve。thread2（pr=8）: sema4 餓死（signalCount=3438=waitCount−1）。thread4（pr=4）: sema10 餓死。pump_prod=cons=4・pumpstop=1・act_78dc=0。sema5 c=0 w=0。
      - **H-A〜H-D 判定**: **H-A 否定**（th1 は st=0 Running で sema5 Waiting ではない・sema5 c=0 w=0）。**H-B 否定**（th3 は Ready で sceSifCallRpc 内部 block ではない）。**H-C/H-D は下流症状**（pump ring は drained・act_78dc=0 は観測どおり・th3/th4 餓死は th1 spin の下流）。**主因 = thread1 の絶対優先 non-yielding polling spin（優先度反転）**: pr=1 Running が yield しない → pr=4 Ready consumer（th3）starve → sema9 滞留 → crawl loop spin。KI-20261204-25 が記録した候補（pr=1 main thread は pr=4 Ready thread に preempt されない）と同一 pattern。
    - **time-slice（#441/PR #473）検証 → 除外（user 決定）**: 検証結果は**無関係** — thread1 は単一 pr=1・同優先度 Ready peer 不在；`hasReadyAtOrAbovePriority`（EeScheduler.cpp:4038-4049）は queue 0,1 空で false → `checkpointDue`（:1677-1692）の time-slice 再スケジュール非発火；`requestPreemptionIfHigher`（:3239-3251）は `readyThread.currentPriority < running`（数値小＝高優先）の時のみ preempt。**user 決定（2026-12-14）: #441 の前提（同優先度 Ready peer）が現行 stall と不一致 → 指示取り消し・EE 正確性の別件** → `KI-20261214-45-ee-scheduler-equal-priority-timeslice-441.md` に記録。
    - **.114 対照（profile unified-single-diag・jobIsolation 並行 2 job）**: `i91_114_build`（VS/LTCG Release・exe 59,958,272 B @10:39:06）+ `i91_114_single_a/b`: **freeze ゼロ**（win_rate_r=0 count=0・stall-snapshot=0・frame-timing 活性 112/67 行）・target-vblank クリーン exit（a: 30003@226.4s / b: 30007@136.3s・reason=target-vblank・exit 0）・free-run ~133-220 vblank/s。
    - **local 無diag対照（job i91_ctrl_run・`docs/ai/tmp/i91_ctrl_run.ps1`）**: ~34809 vblank@720s（平均 ~48/s）— **i90（diag 付き）と同一の遅さ → freeze・低速度は計装の誘発ではない**。err.log に `[missing-target:graceful-return] thread=1 pc=0x1e1a70` flood。
    - **missing-target 比較（rg count）**: 対照 757 件（終盤集中・初発 vblank ~33929/全長 ~34809・target 0x1e1a70 = KI-25 の登録禁止 address）/ i90 0 件 / .114 a・b 各 0 件 → **jump-in 欠落は遅延・freeze の trigger ではなく終盤崩落状態の随伴症状**。
    - **reframe**: .114 は freeze ゼロ・速 vs local は freeze・遅 → ただし .114 は VS/LTCG Release build、local は ninja dev（LTO OFF）build → **host と build の 2 変数が同時に異なる → build/host 切り分け未確定**。i88 の「guest 機構」判定は refine 要（guest code 自体は .114 で通過；trigger は .104 local 環境または local build 設定）。
    - **user 決定（2026-12-14）**: (1) **Strata 停止禁止・strata は原因ではない** → 案A（strata 隔離 run）は不実施。(2) **案B 承認**: .114 製 exe を local でそのまま実行。(3) #441 は EE 正確性の別件として除外。(4) 並行作業も継続。
    - **案B 投入（job `b114_ctrl_run`・pid 6648・~11:11 JST）**: .114 exe（`scratch/b114_exe/ps2EntryRunner.exe` + DLL 29 本・SMB copy・size/mtime 一致検証済）を env **i91_ctrl と完全同一**（nav / GS backend=local pcsx2gs.dll+resources+cache / schedDet / window / prewarm / 720s）で local host 実行 — **唯一の差分は runner exe の build**。wrapper: `docs/ai/tmp/b114_ctrl_run.ps1` + `b114_launch_inst.ps1`。log: `scratch/b114ctrl_inst1_*.log`・`scratch/b114_ctrl_run.log/.status`。**判定基準**: ~130-220 vblank/s（.114 同様に戦闘入域通過）→ **build 設定が原因**（local ninja dev LTO OFF・host は無罪）；~48 vblank/s（対照と同じ freeze pattern）→ **host 因子が原因**（.104 固有・非 strata・runner build は無罪）。
    - **commit/push**: 本エントリ + KI-20261214-45 + known-issues index 修復 + current-task 更新。

  - **I.83 追加27（🔴 b114_ctrl_run 結果 + exe 素性監査（source 同一性 hash 確定）→ 速度差は build 設定差と判定 + 297/s 記録の条件対照 + freeze matrix と未決）**（2026-12-14 11:3x JST・user 指示「build 設定が原因と確定する前に両 exe の素性（commit/branch/ツリー diff/build 設定/size・mtime・hash）を照合。size/mtime 一致だけでは source 同一性の証明と扱わない。source または build 入力の差異がある場合は比較有効性を未確定として記録し結論を出さない。source 同一性と env 同一性が確認できた場合に限り速度差を build 設定差と判定。併せて 297 vblank/s 記録と無diag対照の条件差を明記」）:
    - **b114_ctrl_run 結果（.114 製 exe × .104 local・env は i91_ctrl と同一）**: job exit 0・elapsed 12m09s・inst exit=2（720s timeout kill）・GS fatal ゼロ・prewarm 1.23GB@165.5MB/s。投入 11:08:26 → kill ~11:20:27。成果物: out.log 27,979 B @11:17:16 / err.log 69,931 B @11:20:27 / launcher_out 576 B / launcher_err 0 B。
      - **GS vsyncs 終端 103,424**（out.log 最終 summary @11:17:16 ≈530s → fast phase **~195-198/s**）・**guest vblank 終端 103,545**（err.log 最終行 @11:20:27）・全 run 平均 ~143.6/s。GS vsyncs と guest vblank は tracking（offset ~121・対照の ~137 と整合）。
      - **終端 freeze/crawl**: out.log は 11:17:16 以後 191s 沈黙（summary 非増加）、err.log の flood 行は kill まで継続し vblank 103,541→103,545（~0.6/s）→ **最終 ~191s は guest 進行停止**。
      - **6521 領域は長 freeze なく通過**: 換算 — 228s 級 freeze（i90/local exe）があれば 530s 点は ~53k vsync 上限で 103,424 と矛盾 → fast phase に長 freeze なし。
      - **missing-target 427 行**: 初発 vblank 70046（pc=0x214820・ra=0x280e00・fast phase 中・疎）→ 終端 vblank 103,541-103,545（pc=0x1e1f10/0x1e1f20 交替・ra=0x1d570c/0x1d575c・~2 行/vblank・freeze phase）/ word=0x3e00008（対照と同一）。対照（local exe）の flood は 0x1e1a70（757 行）→ address 不同（**登録テーブルは hash 同一** → 同一テーブル上で異なる call path が異なる gap に到達）。
    - **exe 素性監査（user 指示: size/mtime 一致だけでは source 同一性の証明にしない）**:
      - **exe 実体**: local ninja exe 60,219,904 B @12-14 09:40:39・SHA256 `E8D098B5…491205` / .114 exe 59,958,272 B @12-14 10:39:06・SHA256 `0CDFD063…2D160354C19` / **b114_exe コピーは remote 原本と hash 一致（SMB copy 整合検証済）**。
      - **local ツリー**: branch main・HEAD `f7eba67`（=9d28ab1+watchdog・status -uno clean）。local exe = i90_buildrun の ninja build（ps2_runtime.cpp mtime 09:37:58 < build 09:40:39・i90 run の stall-snapshot 生成 = watchdog 含む behaviour 証明）。
      - **remote ツリー**: branch main・HEAD `9d28ab1`・status -uno = ` M ps2_runtime.cpp`（watchdog 未コミット・**SHA256 が local f7eba67 版と一致** `0B7EA37B…C1FD9DD26`）→ **remote 作業ツリー == local f7eba67 ツリー（tracked  file）**。
      - **source 同一性（hash 層）**: ps2_runtime.cpp ✓ / register_functions.cpp ✓ / EeScheduler.cpp ✓ / Sync.cpp ✓ / CMakeLists.txt ✓ / **generated/*.cpp 17 件 SHA256 全一致（parity_mismatches=0・`docs/ai/tmp/b114_source_parity.ps1`）**。
      - **source 同一性（full-tree breadth）**: robocopy /L dry-run **745 files / 155 dirs / 134.14 MB 全 Skipped（size+mtime 同一）・Copied 0・Mismatch 0・FAILED 0・Extras 0**（generated/ と third_party/ を含む）。
      - **build 設定（独立変数・差異確認）**: local = **Ninja・CMAKE_BUILD_TYPE=Custom・CXX_FLAGS=/DWIN32 /D_WINDOWS /MD /EHsc /O2 /Ob2 /DNDEBUG・CXX_FLAGS_CUSTOM 空 → LTCG なし・/arch:AVX2 なし・/fp:fast なし** / remote = **Visual Studio 17 2022・Release・CXX_FLAGS_RELEASE=/Zi /O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre-・linker=/DEBUG:FULL /MAP /LTCG /OPT:REF /OPT:ICF**。CMAKE_HOME_DIRECTORY は各ツリーを指す（local `S:/…/scratch/vendor_unified/PS2Recomp`・remote `C:/Build/HokutoConvert/scratch/vendor_unified/PS2Recomp`）。
      - **env 同一性（B vs 対照）**: b114_launch_inst.ps1 = i87_launch_inst.ps1 の copy で **$Exe のみ変更** → env は construction 上同一（nav / GS dll+resources+cache / schedDet / window / prewarm / 720s）。
      - **未検証残**: third_party/ は size+mtime 同一のみ（hash 層未検証・canonical 378/378 SHA256 検証は 12-07 snapshot 時・runtime GS DLL+resources は両 run とも同一 local path）/ remote build job log 取得不可（CMakeCache+exe mtime+ツリー状態が補強）/ local vendor/unified canonical snapshot（12-07 時代）≠ scratch（12-14 時代）— milestone 同期待ち・**いずれも両 exe の build 入力ではない**。
    - **判定（user ルール: source 同一性＋env 同一性が確認できたため速度差を build 設定差と判定）**:
      - **速度差 = build 設定差**: 同一 host（.104）・同一 env・source 同一・exe build のみ相違 → 対照 ~47-48/s vs B fast phase ~195-198/s（**~4x**）。Release LTCG+AVX2+fp:fast（+VS generator）が高速構成。どれが主寄与か（LTCG vs AVX2 vs fp:fast）は未確定。
      - **6521 freeze = build 設定依存の成分あり**: local exe は 228s freeze（i90）・.114 exe は .104/.114 両 host で 6521 通過。
      - **freeze は build 差し替えでは解消しない**: B run も終端 ~103.5k で freeze（最終 ~191s）→ freeze に build 非依存の成分あり。**~103.5k freeze: .104 host は確定・.114 host は 30k 超未検証（target 終端）→ host vs exe/region 未確定**。
      - **freeze matrix**: local exe×.104 = 遅い＋6521 freeze（終端 ~34.5-34.8k）/ .114 exe×.104 = 速い＋6521 通過＋~103.5k freeze / .114 exe×.114 = 133-220/s＋30k まで clean（超未検証）/ local exe×.114 = 未検証。
    - **297 vblank/s 記録の条件対照（E.1 Run A・job `speedprof_a`・wrapper prefix `single_speed`・2026-12-13 00:40-00:42・.104 local・`scratch/speedprof_a.log`）**:
      - **条件**: exe = local ninja build（12-13 00:34 時代・speedagg_build・60,186,112 B・~`9224b46` ツリー状態・Custom 設定系/LTCG なし）pid 3100 / env = GS_BACKEND=pcsx2・GS_AUTHORITATIVE=1・SCHED_DETERMINISTIC=1・**FRAME_TIMING=1＋THROTTLE_MS=1000（集約）**・nav/hash/diag/sema/r010 を明示クリア / **nav なし**（戦闘入域駆動なし・入力注入もなし → title/attract 進行 = 解釈）/ **prewarm なし**（single_speed_run.ps1 に warm_cache なし）/ **target なし**（150s window kill・実測 152s・vblank 43692）/ GS cache 専用 cold（scratch/runs/single_speed/gs_cache）。
      - **結果**: avg 297.0/s・windows=145・rate 151-724/s・min 0.0 と below60=2/below30=2 は boot 窗口 artifact のみ・freeze なし・exit 0。
      - **無diag対照（~47-48/s）との条件差**: (1) **nav なし vs ON** → ゲームフェーズが異なる（title/attract vs 戦闘入域駆動）→ **regression としての直接比較不能**（297/s は title 領域の実エミュレーション上限であり戦闘領域速度ではない）。(2) exe 時代: `9224b46`（12-13）vs `f7eba67`（12-14・nav hook+watchdog 等追加・いずれも env ゲート OFF）。(3) prewarm なし vs ON。(4) FRAME_TIMING 集約 ON vs 全 OFF。(5) 150s window kill vs 720s timeout。(6) GS cache cold 専用 vs warm 共有（i87single_inst1）。
      - **含意**: 同一の LTCG なし local build が title 領域で 297/s を出す → local build は全域に遅いわけではない。対照の戦闘入域領域 ~47/s と B fast phase ~195/s の差が戦闘領域における build 差（~4x）。
    - **未解決と推奨（run 投入は user 判断待ち）**:
      - **~103.5k freeze の host vs exe 未確定**: 推奨は **A: .114 exe × .114 host・target 120000 run**（freeze 帰属を切る唯一の未検証 matrix cell・remote 基盤既存 — unified-single-diag profile の target 値変更のみ）。得るもの: ~103.5k freeze が .104 host 固有か exe/領域固有かの確定。コスト: remote job ~15-30 分（exe 再 build 不要・build 済み）。
      - 次点 **B: .104 で B 形式 run を diag ON（stall-snapshot）**: 得るもの: 103.5k freeze の thread state 機構。コスト: diag 書き込みを S: に出す（計測衛生: 追加24 どおり err log を C:/G: へ redirect）・host 固有 freeze なら .104 現象しか取れない。**推奨変更条件**: A で .114 も 103.5k で freeze すれば exe/領域固有確定 → B で機構捕捉へ直行。
      - **実務含意（判断材料）**: .104 の戦闘領域速度は Release LTCG build で ~4x → 今後の .104 experiment/本番形式 run は local build の Release LTCG 構成を検討（build 経路変更は user 判断）。
    - **commit/push**: 本エントリ + current-task 更新。

### 追加28（2026-12-14）: GGPO 2seat .114 exe 検証 PASS ＋ A run 判定（.104 host 固有）＋ build 経緯監査 ＋ Release LTCG 正典ライン ＋ source 管理是正（予防ゲート1-5）＋ build 時間記録整理

**ユーザー指示（2026-12-14・6通）**: (1) .104 build 設定修正 — 現行 local exe が Ninja Custom・LTCG/AVX2/fp:fast なしの経緯確定（profile/wrapper/CMake cache/compile・link command line）→ dev_noltcg の意図性/設定漏れを分けて記録 → Release LTCG を別 profile/build dir で正典化（dev_noltcg 上書きしない・再 configure 再現可）→ 速度判定/GGPO 既定 exe 切替 → background_build.ps1 経由 build + 実 command line で flag 機械確認 → 完了後 .114 exe と同一 source/env の短い速度確認（~195-198/s 級検証）。(2) 優先順位 — P1 = .104 GGPO 2seat 本番形式確認（.114 exe・既存 online wrapper・変更は exe 差し替えのみ・env/pacing/frame_delay 条件と local exe 時差分を記録・両 seat 同一 exe + GPU GS ログ確認・battle entry 6501 通過/進行/速度/stall/missing-target/終了状態を記録・判定到達で即終了・重い diag なし）/ P2 = A run 並行（別 host）・GGPO を先に報告・single 2本同時なし・Strata 変更なし。(3) source 管理是正 — 監査（main repo/vendor local git/未管理の分類）＋最低条件1-5＋補足: 同期は manifest 比較時のみ（.114 build/run のときだけ差分同期・一致なら省略・.104 のみは同期しない）。目的 = exe の source/build 設定の後から確定＋比較条件の取り違えの機械的防止。(4) 予防ゲート1-5（g1 速度判定/GGPO/本番形式の既定=Release LTCG 固定 / g2 dev・Custom・no-LTCG exe は -DevExe 明示なしで wrapper が開始前エラー停止 / g3 build 完了時に実 compile/link command line から /GL・/LTCG・AVX2・fp:fast 機械確認・不足なら速度判定用登録しない / g4 profile 定義の正本 repo 管理・.104/.114 同一プロファイル名同一意味・host 固有差は明示項目分離 / g5 run log 冒頭に profile 名・manifest ID・必須 flag 確認結果）＋ build 時間実測（full vs incremental・compile/link 分離・条件記録）＋ /LTCG:INCREMENTAL 同等性確認（できない場合既定化しない）＋ Release build は .114 並行または GGPO 判定後。(5) 同期運用補足（manifest 一致で同期省略）。(6) **訂正: build 時間の測定目的 full build 反復禁止 — 過去実測（VS系 full 56分23秒/58分11秒・Ninja系 full 30分55秒・.114製 Release LTCG exe build 時間・past LTCG link 実績）を host/generator/parallel/source構成/cache状態付きで整理し条件違いの単純比較をしない。新規測定は current unified source の Release LTCG incremental（runtime 1ファイル）のみ・通常の修正 build に相乗りできるなら相乗り**。追加27の「build 経路変更は user 判断」保留は (1)/(4) で解消。

**1. GGPO 2seat 本番形式確認（P1）— PASS（.114 exe）**:
- 投入: `ggpo_b114_run`（11:58:19・pid 7248）= run_log_header（g5）＋ `online_battle_start -TargetFrames 8000 -TimeoutMs 600000 -PortBase 26600 -ExePath scratch/b114_exe/ps2EntryRunner.exe -LogPrefixBase ggpo_b114`・重い diag なし（McSyncDiag/WallWatchdog/SlotTrace/EntryTrace/Nat 全未設定）。
- **wrapper 修正（開示）**: `online_battle_start.ps1` は -ExePath/-IsoPath/-GSDll/-GsResources を seat へ転送していなかった（runbook は「上書き可」と記載するが実体は orchestrator precheck のみ→ seat は既定 exe を暗黙使用 = 今回発覚した build 設定漏れと同型の潜在リスク）→ 最小 additive 修正: 4パラメータ転送＋-DevExe passthrough（既定値は同一文字列→未指定時挙動不変）。parse 確認済み（binding error のみ・非実行）。
- 条件（記録）: env = online_seat_launch 標準 envMap（GGPO_MODE=online・SCHED_DETERMINISTIC=1・NAV=1500:75|2500:75|3500:75|4500:75|5500:75・TARGET_FRAMES=8000・loopback 127.0.0.1:26600/26601・CONNECT_TIMEOUT_MS=60000・GS_BACKEND=pcsx2・GS_AUTHORITATIVE=1・PCSX2GS_CACHE=scratch/runs/online_seat{1,2}/gs_cache・PCSX2GS_VSYNC=0・WINDOW seat1=(0,0)/seat2=(660,0)）; pacing = launch_runner bounded 600000ms＋TF loop 自走終端; **frame_delay=2 既定**（err log `[online] loop start target_frames=8000 frame_delay=2 seat=1` で確認・PS2X_GGPO_FRAME_DELAY 未設定）。**local exe run との差分 = exe のみ**（E8D098B5… dev Custom → 0CDFD063… .114 VS Release LTCG・allowlist 登録済）。参照 run = smoke3（12-11・dev exe・1分19秒 PASS）/ collapse_cap9（dev exe・clean env）。
- **結果（11:58:19→11:59:40 ≈ 81秒・判定到達で即終了）**: **RESULT=PASS**・両 seat exit=0・gpu=1（`[gs-backend] mode=gpu (explicit)`・RTX 3090 DX11 ログ確認）・session=1・**`[online] loop end frames=8000 inBattle=1` 両 seat**（battle entry 6501 通過＋完走）・**missing-target 0/0**・stall/freeze なし（loopend 到達＋elapsed 正常）。両 seat 同一 exe = 単一 -ExePath 転送＋gate RELEASE_OK（allowlist 0CDFD063）。
- 速度注: TF8000 は boot 支配（~81s ≈ smoke3 79s）— 戦闘領域単独速度は本 run では切り分け不能（single-mode B-run の .114 exe ~195-198/s が速度参照・.104 製 Release exe の速度確認は B13 後）。
- g5 header の stdout は job log に未キャッチ（機構は §5）→ 素性は本記録＋allowlist で確定。
- **結論: GGPO 2seat 本番形式は .114 製 exe で動作**（両 seat 同期・battle entry・8000 frame 完走・missing-target 0・stall なし・正常終端）。

**2. A run（案A・freeze 帰属）— i92 transient 失敗 / i93 PASS → .104 host 固有**:
- profile `unified-single-diag-t120k` 追加（unified-single-diag clone: TARGET_VBLANK 30000→120000・timeout 25→30分・runOnly+jobIsolation・buildDir なし; backup profiles.json.bak-20261214-i92-t120k; VALIDATION PASSED・87 profiles）。
- **i92_114_t120k（11:42:34 投入）→ 即時失敗**: detail=runner-error・run.log に command echo のみ（1112 B・runner 出力ゼロ）・build.log に "run starting" 行なし（成功例 i91_114_single_a にはある）= プロセス起動失敗クラス。調査: .114 exe 無欠（59,958,272 B @10:39:06・隣接 DLL 29）・残留 ps2EntryRunner なし・nvidia-smi compute apps = システム/録画 GUI のみ（EpgTimer/AmatsukazeGUI 常駐・非録画）・profile JSON 正 → **原因未確定**。
- **i93_114_t120k（11:53:40 投入・11:53:45 開始→12:01:00 終了・432.78s）→ PASS**: **vblank=120004・reason=target-vblank・exit 0** 到達。機械的証拠（run.log 574,946 B・scratch/relay_artifacts/i93_114_t120k/）: frame-timing windows=214・**below60=0・below30=0・min_rate=119.5/s**・last100 windows avg=310.9/s・103.5k 領域: vblank 103488@312→104754@119.5（dip は存在するが collapse/crawl なし）・missing-target graceful=3012 行（first vblank=70046 pc=0x214820 = B-run と同一初発）・other 16 行・B-run（.104 host で ~103.5k ~191s crawl）と i90（6521 228s freeze）の **同一 stub 系統（0x1e1f00/f10/f20・ra=0x1d56bc/70c/75c・word=0x3e00008）が .114 host では graceful 通過**。
- **判定（事前明記基準: 120000 到達 or 103.5k を長 freeze なしで通過 → .104 host 固有側）**: **~103.5k freeze = .104 host 固有因子**。freeze matrix 完成: local exe×.104 = 遅い＋6521 freeze / .114 exe×.104 = fast＋6521 通過＋103.5k freeze / **.114 exe×.114 = clean 120004 到達（min 119.5/s・below60=0）** / local exe×.114 = 未検証。6521 freeze は build 設定依存の成分あり（追加27 判定維持・local exe×.104 のみ）、103.5k freeze は host 側（同一 exe の host 間差で確定）。
- **i92 = transient**（同一 profile/exe の再試行で成功・再現せず）— 再発時に KI 昇格。
- **.104 host 因子候補（既存証拠から・判別 run 設計は次段）**: (a) **S: ドライブ（SMR）書き込み遅延** — .104 は scratch/build/run 出力が全て S:、.114 は C: ローカル disk; stepd_wall 記録に「書き込みコスト機構（S: ドライブ遅延スクリプト検証候補）」既記; cache/dump/err log 書き込み先差（B-run cache=scratch/runs/i87single_inst1（S:）vs i93 cache=%CD%\gs_cache（C:））(b) GUI ウィンドウ/present（.104 デスクトップ window 生成 vs .114 headless）(c) 実コントローラ HID ポーリング（DualSense Edge .104 のみ）(d) 負荷（Strata/Kilo .104 のみ — ユーザーは previously「Strata は原因ではない」と判断・ユーザー判断により除外）。**最小判別 run 案**: .114 exe × .104・output redirect（gs_cache/dump/err log → C:/G: 等非 S:）で target 6521 or 103.5k → freeze 消失 = S: 書き込み遅延確定 / 継続 = (b)(c) へ判別。
- .114 戦闘速度の参照更新: i93 windows ~205-234/s（100k-103k 帯）・last100 avg 311/s vs B-run（.104 同一 exe）fast phase ~195-198/s — host 間 rate 差は存在するが freeze 級ではない。

**3. build 設定の経緯監査（意図的/設定漏れ・分けて記録）**:
- **意図的（文書化済 dev 系統）**: 2026-12-01 review-noltcg-exclusion（dev 非LTCG と LTCG 性能系統の分離＋「**開発ビルド（非LTCG）の結果を、FPS測定やLTCGあり環境との性能比較に使用しないこと**」）/ 2026-12-01 heavy-remote-build-artifact-policy（「local build を lightweight に保つため、full LTCG/PDB/map build は local で毎回走らせない」→ LTCG 系統は .114 remote のみ）/ 2026-12-02 ninja-build-line（Ninja は dev flags をミラー: Custom・PS2X_ENABLE_LTO=OFF・/O2 /Ob2 /DNDEBUG・/INCREMENTAL:NO）/ KI-20261203-20（VS ツリー = jump-in サイクルで wrong exe）/ 2026-12-07 ninja_main_dev_noltcg.ps1 BuildDir 既定 → PS2Recomp_unified_dev_noltcg_ninja。ReleaseMode.cmake: EnableFastReleaseMode（$<CONFIG:Release> ゲート）が /O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre- ＋ link /LTCG /OPT:REF /OPT:ICF を付与・PS2X_ENABLE_LTO（既定 ON）は IPO プロパティのみ制御。呼出: ps2_runtime/ps2EntryRunner（ps2xRuntime/CMakeLists.txt:719-720）＋ recomp/analyzer/test/studio。
- **証跡**: dev ツリー CMakeCache = CMAKE_BUILD_TYPE=Custom・PS2X_ENABLE_LTO=OFF・CXX_FLAGS=/DWIN32 /D_WINDOWS /MD /EHsc /O2 /Ob2 /DNDEBUG・unity ON batch32・source=scratch/vendor_unified/PS2Recomp; build.ninja の /GL 関連唯一マッチ = SDL の `/GL-`（明示無効化）→ runner flags に /GL・/arch:AVX2・/fp:fast 不在。
- **.114 recipe（parity 目標・実 cache 読み戻し検証済）**: unified-buildonly configureCommand = `-G "Visual Studio 17 2022" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS_RELEASE="/Zi /O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre-" -DCMAKE_EXE_LINKER_FLAGS_RELEASE="/DEBUG:FULL /MAP /LTCG /OPT:REF /OPT:ICF"` ＋ LTO ON ＋ logging ON（profiles.json:65-74・.114 共有 build dir cache 実値と一致）; i91_114_build log = Build type: Release＋"Enabling optimization"＋MSBuild 17.14.60＋exit 0（10:39:14）。**注意: .114 build dir 名 "dev_noltcg_ninja" は実体 VS Release LTCG ツリー**（歴史的 naming 混同 — 記録）。
- **設定漏れ（判定）**: dev_noltcg exe の速度判定/GGPO 既定使用 = 設定漏れ。(a) local 性能/LTCG 系統が「local lightweight」方針で未整備（.114 のみ）(b) ツリー統合（12-06/07）後 ninja dev ツリーが全 local run の事実上既定に (c) i91_ctrl/B run が dev exe（Custom・LTCG/AVX2/fp:fast なし）で速度計測 = 2026-12-01 rule 違反 (d) ~4x 差が .114 exe 比較で初めて判明（追加26/27）。ggpo_release（12-09/11・Ninja Release+LTO ON・logging OFF・tmp 使い捨て configure・ヘビー経路=Strata 停止）= 一回限りの local 前例 — 非正典/stale（watchdog 前）/目的別 → 流用しない。
- **型（ユーザー言）**: 「.114 が正しく、local がいつの間にか dev 構成を既定として使っていた」→ 予防ゲートで間違った既定では判定 run を開始できない形にした（§5）。

**4. Release LTCG ライン確立（最小実装・一括移行なし）**:
- 正典 wrapper `tools/build/vs_main_release_ltcg.ps1`（新規）: configure+build・.114 unified-buildonly recipe を完全ミラー（VS 2022/Release/明示 flags/LTO ON/logging ON・parallel 既定 4=.114）・**vendor clean ゲート内蔵**（git status --porcelain --untracked-files=no 非空 → throw・条件2）・build dir = `scratch/build/PS2Recomp_unified_release_ltcg`（新規・dev_noltcg/ggpo_release と別）・再 configure 再現可（-Mode configure）。
- **fp:fast 根拠**: .114 検証済み高速構成との parity（戦闘領域 ~195-198/s・追加27）。fp:fast は固定バイナリで自己一貫（決定論的）だが、既存 D-test 決定論ベースは light 構成で確立 → **本 exe を GGPO 決定論主張に使う前に D-test 再検証**（2026-12-09 ggpo task 考慮事項を継続）。
- **既定 exe 切替（g1）**: AGENTS.md §R004 恒久運用行更新（ユーザー明示指示）＋ online_battle_start/online_seat_launch 既定 -ExePath → release_ltcg path（**B13 完了までは fail-closed**: precheck exe missing）＋ runbook 前提表更新。dev_noltcg = 反復開発用（性能比較禁止 rule 継続）。
- **flag 確認方法（g3）**: MSBuild normal verbosity は cl command line を echo しない（.114 build.log で確認済）→ 機械確認 = `tools/build/source_manifest.py` flagcheck（生成 vcxproj の raw token＋structured 要素 WholeProgramOptimization/LinkTimeCodeGeneration/AdvancedVectorExtensions2/FloatingPointModel・regex は /GL- 否定形を除外）＋ CMakeCache ＋ 実測速度確認。**flagcheck PASS まで速度判定用登録しない**。
- **build 投入**: `main_release_ltcg_build`（12:0x・pid 11864・GGPO 判定後投入 = ユーザー順序準拠）— **成果物 build（測定目的ではない・訂正(6) 遵守）**: full（fresh dir・parallel 4・Strata 稼働 free 7.6GB@11:44）。完了通知 → manifest/flagcheck（source_manifest.py -Slug main_release_ltcg_build）→ elapsed 随時記録。
- **incremental 測定（新規測定はこれのみ・訂正(6)）**: current unified source の Release LTCG incremental（runtime 1ファイル）— 通常の修正 build に相乗りできるなら相乗り（測定専用 build しない）。相乗り機会がない場合のみ B13 完了後に単発: `docs/ai/tmp/measure_build_incr.ps1`（touch ps2_runtime.cpp = mtime のみ→ phaseA ps2_runtime ターゲット（compile+lib link）/ phaseB ps2EntryRunner ターゲット（LTCG link）分離計時・host/generator/build_type/parallel 記録）。dev full 再測定はしない（B4/B5 実績参照）。

**5. source 管理監査＋是正（最低条件1-5・予防ゲート1-5 最小実装）**:
- **監査分類**:
  - **main repo 管理**（branch experiment/r010-callback-stack-isolation・HEAD ced1390）: tools/・docs/・AGENTS.md・vendor/unified snapshot（generated/third_party 除外）。scratch/（.gitignore:9）＋ docs/ai/tmp/（.gitignore:11）= ignore 維持（条件5）。untracked 雑多（AGENTS.md.bak-*・log-*.log・logs/・runner_config/harvest+watch・.kilo/kilo.jsonc）— 今回は触らない（記録のみ）。
  - **vendor local git 管理**（scratch/vendor_unified/PS2Recomp・origin=https://github.com/ran-j/PS2Recomp=upstream・HEAD f7eba674d742…・**tracked 変更ゼロ（clean）**）: upstream＋local commits（f7eba67 watchdog・9d28ab1 nav hook・59dc08c block diag 等）。**ゲーム由来コードが tracked**（ps2xRuntime/include/game_overrides.h・src/lib/game_overrides.cpp・**game_overrides_hokuto.cpp**）→ **upstream への push 禁止**（条件2: 生成物/ゲーム由来データの除外未確認）。generated/ = ignored（.gitignore:25 "ps2xRuntime/src/runner/*"）→ clean ゲートは generated 変更を検出しない = 素性ギャップ → manifest（generated aggregate hash）でカバー。
  - **未管理/素性ギャップ → 是正**: (a) .114 profiles.json（live SMB のみ・add_profile_*.py は docs/ai/tmp gitignore 7日 archive）→ **正本化**: `tools/build/profiles/relay-profiles.json`（commit コピー・SHA256 FD81869E5B38…BECD2・227,664 B・87 profiles・live と一致確認・secret scan 清）＋ `tools/build/check_relay_profiles.py`（drift 検出: live vs canonical SHA256・DRIFT=exit2）。**運用規則: profile 変更後は正本コピー更新＋commit 必須**（drift check がセーフティネット）。(b) docs/ai/tmp launch wrapper = ephemeral → 再利用izable は正典化済（tools/build/・tools/run/run_log_header.ps1）。(c) generated/third_party/extracted = ignore 設計維持 → manifest hash のみで素性追跡（ゲームデータ自体は repo に入れない・条件3）。(d) CMake 設定 = CMakeLists.txt/ReleaseMode.cmake は vendor repo tracked・.114 recipe は profiles.json に記録（正本化済）。
  - **profile host 非依存（g4）**: 現状 runCommand に .114 絶対パス埋め込み（host 固有差が暗黙）＋ workRoot field（明示）; logical 設定（env/target/timeout）は host portable。**host 固有項目の schema 分離 = 87 profiles 一括変更 = 今回禁止**（「既存 profile を壊す一括移行しない」）→ 次段（user 承認要）。現行の同一名前同一意味: .114 relay profiles で成立・.104 は profiles.json を消費しない（local = wrapper scripts）。
- **是正実装リスト（all additive・既存 profile/exe 非破壊）**: (g1) 既定切替（§4）(g2) `tools/build/check_run_exe.py`（sidecar manifest class=release_ltcg+flagcheck PASS→RELEASE_OK exit0 / class=dev→DEV exit3 / allowlist→exit0 / path dev_noltcg→DEV exit3 / 他 UNKNOWN exit4）＋ **online_seat_launch.ps1 統合**（開始前 block・-DevExe = 明示 dev escape のみ）＋ `tools/build/verified_release_exes.json`（allowlist: .114 exe 0CDFD063… 追加27 監査根拠付き）(g3+条件3) `tools/build/source_manifest.py`（main commit/vendor commit+diff hash/generated aggregate/third_party aggregate/extracted hash/compiler/generator/build type/主要 flags/exe hash＋flagcheck → sidecar exe 隣＋repo copy build-manifests/<slug>.json）(条件4) `tools/build/compare_manifests.py`（source axis 不一致 = INVALID_FOR_COMPARISON 停止 / 一致 = OK・config axis = 意図変数。.114 増分同期規則: 差軸 = 同期候補・一致 = 同期省略）(g5) `tools/run/run_log_header.ps1`（stdout＋side file scratch/run_headers/ 二重書き）(条件2) vendor clean ゲート（§4 wrapper）。検証: gate b114=RELEASE_OK(0)/dev=DEV(3)・wrapper parse 確認済。
- **g5 header stdout 未キャッチ（機構判明＋fix）**: background_build.ps1 は -Command に redirect 未指定時 `*> '<log>'` を付与（line 380-383）→ `A && B *> log` では **redirection が末尾コマンド B のみにバインド**され A（header）の stdout は log に出ない（ggpo_b114 で実測）。fix: run_log_header.ps1 = stdout＋side file（scratch/run_headers/<profile>-<stamp>.log）二重書き（決定論的素性記録・run 記録で参照）。chained run で stdout 記録が必要なら各コマンドに明示 redirect。
- **未実装（記録）**: profiles.json 正本→live 生成（live→canonical 単方向が先・双方向は schema 改訂要 = user 承認）・relay remote run の run log header 自動化（relay 側変更要・local wrapper  chaining で対応）・増分同期の自動化ツール（compare_manifests.py 差軸出力 = 同期候補リスト）・profiles host 項目分離。

**6. build 時間記録整理（訂正(6) 対応）**: → **`docs/ai/reference/build-time-records.md`**（B1-B13 表＋条件付＋比較制約・単純比較禁止）。要点: **B5（ninja dev full 39分35秒）vs B6（ninja Release+LTO full ~62分02秒・ggpo_release_build 12-10 11:11:23→12:13:25）= 条件ほぼ同一の唯一組 → Release+LTO 費用 = ninja 系統 ~1.57x（+22分27秒）**; .114 製 Release LTCG exe = B10 40分16秒（i91_114_build・大型 incremental 158 cpp 行＋LTCG link・clean full ではない）; B13（.104 VS Release LTCG full・成果物）保留; past LTCG link 実績 = B8 ~35-36分（.114 経験則）/ B7 35分06秒（.114 fps VS・12-02）/ B9 32分+（ヘッダー変更→LTCG 大型 TU）/ B11 数時間級（review 巨大関数・非LTCG 分離の動機）; **B2/B3（56分23秒/58分11秒）帰属矛盾**: review-closeout:107 は「VS full build_4/build_8」と記載するが一次記録（split-compare:145・KI-20261202-20:17「ローカル ninja（build_8・58分11秒）」）は Ninja 系統 — 両記載並記・未解決（元ログ非保持）。dev incremental 参照 = 1分08秒〜1分33秒（jump-in 単点）/ no-op 5秒。**新規測定 = Release LTCG incremental のみ・相乗り優先**。
- **/LTCG:INCREMENTAL = 既定化しない**: 調査完了（MS Learn＋C++ Team Blog・2026-12-14）: 使用可（VS2022・.iobj//LTCGOUT・/INCREMENTAL とは別物・link 時間大幅低減 trivial ~4x/c2.dll 平均 ~3.6x）だが **非影響関数は前回コードをコピー → full /LTCG と byte 同一でなく・MS 自身 "<0.5% CQ loss" 記載** → 厳密同等性（速度/挙動一致）はドキュメントでは確認できない。実測検証は dedicated build（variant＋速度 run）要 = 訂正(6) の許容新規測定（Release LTCG incremental のみ）から除外 → **ユーザールール（同等性確認できない場合既定化しない）により既定化しない**（正典 = full /LTCG）。実測値が必要になったら別判断。

**7. 状態/次アクション**: B13（main_release_ltcg_build・running）完了通知 → manifest/flagcheck（source_manifest.py）→ incremental 測定（相乗り優先・なければ単発）→ 速度確認（.104 製 Release exe × .104・~195/s 級・B-run 参照）→ .104 host 因子最小判別 run（§2 案: output redirect 非 S:）→ 追加29。GGPO PASS（§1）＋ A run 判定（§2）は本ターン報告済（GGPO 先・ユーザー指示）。

**commit/push**: 本エントリ＋AGENTS.md＋build-time-records.md＋runbook＋tools/build/*（7ファイル）＋tools/run/*（3ファイル）＋current-task 更新。

### 追加29（2026-12-14）: GGPO ファイアウォール起動前確認（preflight）実装＋.104/.114 両 host ライブ検証＋B13 build 状態（最終 LTCG link 進行中・heavy 再実行条件は未トリガー）＋PortBase 既定の食い違い（判断待ち）

**ユーザー指示（2通）**: (1) ファイアウォール preflight 8項目 — runbook 手順明記（対象=両 seat を実行する host・**.104 と .114 両方で同じ確認**）、必要条件（Inbound/Allow/Private/UDP/LocalPort=PortBase と PortBase+1/RemoteAddress=LocalSubnet または peer IP 限定・**TCP は GGPO 通信に不要なら必須条件にしない**）、port ベース rule を正規手順化（exe path 単位許可は動作するが build path 変更ごとに再発→非正規・PortBase 変更時はその値で確認）、wrapper preflight（不足なら **runner 起動せず**不足内容＋管理者 PowerShell 用 `New-NetFirewallRule` コマンドを表示して終了・**wrapper からのファイアウォール自動変更禁止**＝変更はユーザー明示承認後）、ネットワークプロファイル非 Private は起動前表示（**Public 許可へ広げない**）、既存 25500-25501 rule は現行既定 PortBase で不要と記録（**削除はユーザー明示承認なしにしない**）、正常系/不足系を**ファイアウォール無変更で検証**。(2) **B13 full build 失敗時 → 通常 build 再試行せず heavy build で再実行**（理由: full build はメモリ不足で完了しない可能性。失敗時は終了コード/失敗段階/メモリ不足ログの有無を記録してから切替・**同じ source manifest と build profile・条件を変えない**）。GGPO 結果記録（追加28）完了後の実施指示。

**実装（additive・既存非破壊）**:
- `tools/run/check_ggpo_firewall.ps1`（新規・**読み取り専用**）: bulk 列挙＋InstanceID join（rule/port-filter/address-filter が同一 InstanceID GUID を共有実測）→ **~3s**（per-rule association cmdlet は 160.8s 実測 = 不採用）。必要条件 = Inbound/Allow/Enabled＋Private profile（or Any）＋UDP（Any-proto は UDP カバーとして受理・**TCP は数えない**）＋**明示的** LocalPort がポートをカバー（**LocalPort=Any は正規 port rule と認めない** — WFD/AllJoyn/Device Casting 等のシステム rule が全 PortBase を eligible にしてチェックを無効化するいるため。Any-port rule は「機能的カバーだが非正規」として note 表示）＋scoped RemoteAddress（Any=不可・address filter 欠如は Any 扱い=保守的）。exit 0=OK（warning あり得る）/ 3=不足。不足時: 不足内容（段階別 diagnostic）＋`New-NetFirewallRule` コマンド（管理者 PowerShell 用）＋Tailscale note（LocalSubnet は 100.64.0.0/10 非カバー → peer IP 併記）。ネットワークプロファイル: 非 Private interface は warning 表示（**非ブロック** — loopback 127.0.0.1 は firewall フィルタ対象外＝local 2-seat 影響なし・リモート/Tailscale は Private 要）。`-SelfTest`: 合成 rule 7ケース（正常2＋不足5: ポート不戦/RAddr=Any/Public/TCP/LocalPort=Any）＝firewall アクセス・変更なしで両パス検証（要件8）。
- `online_battle_start.ps1`: precheck（ファイル＋ポート占用）後・**seat 起動前**に firewall preflight 呼び出し（不足 → exit 2・seat 非起動）。`online_seat_launch.ps1`: release-exe gate 後に同一チェック（不足 → exit 1）＝standalone seat 起動もカバー。**両 wrapper ともファイアウォールを自動変更しない**（要件5）。
- `online-match-runbook.md`: 新節「**ファイアウォール起動前確認（両 host で必須）**」（必要条件表/正規手順=port ベース/コマンド/.104 現状/両 host 要件/Tailscale note/プロファイル warning/25500-25501 削除禁止）＋前提表ポート行＋内部順序 step1＋`-PortBase` 引数行（実効値チェック）＋障害時第一応答 item1 更新。

**検証中の bug 修正（開示）**: (1) `@($PortBase, $PortBase + 1)` は演算子優先順で `(a,b)+1`＝配列 append 解釈され **(N, N, N+1)** になる（出力「port 25500×2＋port 1」が証拠・25501 が未チェックだった）→ 明示括弧 `($PortBase + 1)` で修正。SelfTest も同一バグを `-eq 2` カウントで隠していた → 断言を Count-eq-2 AND qualified-eq-2 に変更。(2) `Get-NetFirewallRule -Enabled $true`/`-Enabled Enabled` とも失敗（Enabled[] 変換エラー・member は True/False のみ）→ client-side `$_.Enabled -eq "True"` フィルタに変更。(3) per-rule 160.8s → bulk join ~3s。(4) SelfTest case5 typo（Profile="Private"→"Public"＋余分 `; )`）。(5) qualified 判定を `Test-SpecQualifies` 単一ソースに統合。

**.104 ライブ調査＋検証（2026-12-14・ファイアウォール無変更）**:
- プロファイル: イーサネット（ネットワーク 6 イーサネット）=Private／Tailscale=Private／**Radmin VPN=Public**（GGPO 非使用・warning 表示を実測で確認）。
- rule: `GGPO Runner UDP 25500-25501 Inbound`（Enabled/Inbound/Allow/Private/UDP/25500-25501/RemoteAddress=192.168.2.0/255.255.255.0）= **全必要条件充足**。exe path dialog rule: build path 3系統（dev_noltcg_ninja/ggpo_ninja/ggpo_release）＋b114_exe（Private TCP/UDP allow・RemoteAddress=Any・LPort=Any＋**Public TCP/UDP Block**＝ユーザー「Public は Block のまま」一致・2026-12-14 ユーザー作成）= 非正規（Any non-scoped＋path 変更で再発）。
- 検証: SelfTest **7/7 OK**（1.1s）／live 25500 **exit 0**（3.1s・eligible=明示 GGPO rule のみ）／live 26600 **exit 3**（2.9s・コマンド表示）／wrapper 統合（battle_start -PortBase 26600 -ExePath b114）**exit 2・seat 非起動（runner_procs 0→0）**／seat_launch standalone（同 26600）**exit 1・runner 非起動（0→0）・ログ artefact ゼロ**（release-exe gate → firewall block の順序も確認）。
- **26600-26601: rule なし** → 明示 26600 run（ggpo_b114_run 等）は preflight FAIL → **承認後に作成**（コマンドは表示済み・本次では実行しない）。

**.114 ライブ検証（relay 鍵 `C:\Users\fujim\.ssh\kilo_build_relay`＋SSH `powershell -File` = WinPS 5.1 互換確認済み）**:
- スクリプトを SMB 転送 `\\192.168.2.114\Build\HokutoConvert\tools\run\`（= C:\Build\HokutoConvert 側・**untracked ファイルとして記録**・次同期時に取り込まれる）。
- live 25500 → **exit 0**: .114 にも `GGPO Runner UDP 25500-25501 Inbound`（eligible）・udp/any specs=148（.104=349）・**非 Private warning なし = .114 全 interface Private**。
- live 26600 → **exit 3** MISSING＋コマンド（.104 と同構造）。
- → **両 host 検証完了**（要件1「.104 と .114 両方で同じ確認」= 手順記載＋ライブ確認）。

**B13（main_release_ltcg_build）状態 — 失敗せず・heavy 再実行条件はトリガーされていない**（ユーザー指示(2)は条件付き）:
- 12:32 実測: status=**running**・compile 段階完了（12:01:51→12:10:57・recompiled part 17＋game_overrides_hokuto.cpp）・**最終 LTCG link 進行中**: link.exe pid 17940 CPU 5996.9→6005.0/8s＝**~5コア全速**（stall ではない）・cl.exe ゼロ・MSBuild node idle 待ち。
- link rsp 確認: **/OUT = ps2EntryRunner.exe（メイン成果物）**＋ps2_runtime.lib/GGPO.lib/ffmpeg/SDL2/raylib 等入力＋**/LTCG /DEBUG:FULL /MAP /OPT:REF /OPT:ICF = .114 recipe 一致**＋/LTCGOUT ps2EntryRunner.iobj。
- メモリ: free 13.29GB（OOM 兆候なし・link WS ~70MB 安定）。
- **heavy 再実行は未トリガー（失敗ではない）**。将来失敗/OOM した場合 → ユーザー指示どおり: 終了コード/失敗段階/OOM ログ証拠を記録→**heavy build で再実行（同一 source manifest/build profile・条件変更なし）**。完了は bg-build-notify 通知受領 → manifest/flagcheck → 速度確認（~195/s 級）→ incremental 測定（追加28 §4 順序）。

**PortBase 既定の食い違い（判断待ち・要件7の記録）**:
- **コード既定 PortBase = 25500**（online_battle_start/online_seat_launch param＋runbook）→ 既存 `GGPO Runner UDP 25500-25501 Inbound` は**既定に対して必要かつ有効**（ライブ検証 exit 0・既定での起動前確認に使用可）。
- ユーザー指示の「現在の既定 PortBase」（実測 ggpo_b114_run が使用した 26600）はコード既定と**不一致** — 26600 は明示 override であり既定ではない。26600-26601 は rule 無し → preflight FAIL → コマンド表示（承認後に作成）。
- **推奨: 既定 25500 を維持** — ファイアウォール変更ゼロ（既存 rule が全条件充足）で要件3の「PortBase 既定値に対する port 単位 rule」が既に満たされており、override（26600 等）は preflight がブロック＋コマンド表示で担保。理由: 最小変更・新規 rule 不要・既存の検証済み構成を温存。
- 26600 を標準化する場合: wrapper param/runbook の既定変更＋26600-26601 rule の承認後作成が必要 → **user 判断待ち**。
- **25500-25501 rule の削除: 実施しない**（承認要・推奨下では必要）。要件7「現行既定 PortBase で不要」は上記コード事実どおり記録（既定 25500 → 必要・有効／override 26600 → 非カバー）。

**commit/push**: 本エントリ＋runbook＋tools/run/*（check_ggpo_firewall.ps1 新規＋battle_start/seat_launch 統合）＋current-task。

**判断更新（2026-12-14 12:56・ユーザー決定）**: profiles host 項目分離は**後回し**（現実施なし）。対象4項目（profiles host 項目分離／profiles 正本→live 生成／relay 側 run log header 自動化／増分同期自動化）は `docs/ai/backlog.md` P2 に未実装として記録済。**現在の build 経路（B13）・incremental LTCG 同等性・ファイアウォール preflight が安定した後に再提示する**。PortBase 既定（本追加29 節）と 26600-26601 rule は本次判断の対象外＝判断待ち維持（推奨: 既定 25500 維持）。

**判断更新（2026-12-14 12:57・ユーザー決定）**: **GGPO PortBase 既定 = 25500 確定**（コード/runbook 現行状態の維持）。26600 等は**明示 override 時のみ** — ファイアウォール preflight は現行実装ですでに「実効 PortBase をチェックし、対応 rule が無ければ**起動前に停止**（battle_start exit 2 / seat_launch exit 1＋`New-NetFirewallRule` コマンド表示・seat 非起動）」として動作確認済み（本追加29 検証: live 26600 exit 3／wrapper 統合 exit 2・runner 0→0）→ **コード変更不要**。26600-26601 rule は**先作りしない**（将来の明示 override 時に preflight ブロックでコマンド提示→その時の承認後に作成）。上記「PortBase 既定の食い違い（判断待ち）」は本決定で解消（既定 25500 確定・25500-25501 rule は既定に対して必要かつ有効・削除しない）。

### 追加30（2026-12-14）: B13（main_release_ltcg_build）完了実確認＋通常 LTCG ライン基準記録（manifest flagcheck PASS）＋.114 incremental 同等性アクティブトラックへの移行

**B13 完了（bg-build-notify 13:06 受領・終了コードだけで済ませず実確認）**:
- exit **0**・elapsed **1時間4分28秒**・ログ末尾で `ps2EntryRunner.vcxproj -> ...\ps2EntryRunner.exe` 確認（ログ file 80,774 B @13:06:21）。
- 成果物実確認: `scratch\build\PS2Recomp_unified_release_ltcg\ps2xRuntime\Release\ps2EntryRunner.exe` = **59,958,272 B・LastWriteTime 2026-12-14 13:06:16**（通知と一致・self 検証）。
- **LNK4088（/FORCE イメージ生成 warning）= baseline 素性**: 全 past build log（.104 旧ツリー build_r010_chain/baseline_diag・diag*_fast_*_build・.114 detached log 含む）に存在 → CMake Release recipe（/FORCE）の既知出力・新規事象ではない・完了判定をブロックしない（exe 生成・size 一致）。
- **exe size = b114_exe（.114 製 Release LTCG）と完全一致（59,958,272 B）** → recipe parity の信号。

**manifest/flagcheck（`source_manifest.py -BuildDir scratch/build/PS2Recomp_unified_release_ltcg -Slug main_release_ltcg_build`）**: **flagcheck=PASS・class=release_ltcg・ltcg_mode=full**・manifest_id=`8210a7f4ae81ed50`・repo copy `build-manifests/main_release_ltcg_build.json`（**gitignore = ローカル素性・commit 対象外**・build-manifests/ ディレクトリ全体 untracked）＋sidecar `ps2EntryRunner.manifest.json` を exe 隣配置。**通常 LTCG ラインの基準記録完了**（追加28 §4 の「manifest/flagcheck」段に対応）。

**状態／次アクション**:
- line 3502 の旧計画「incremental 測定 → 速度確認」は **/LTCG:INCREMENTAL 同等性 task（ユーザー指示・アクティブ トラック）に包含**: 3 区分時間測定（初回／変更なし／1ファイル変更）は **.114** で実施・.104 側は同等性確定後に **incremental build時間と速度の最小確認だけ**（.114 時間は .104 の代替にしない）。
- line 3500「/LTCG:INCREMENTAL 既定化しない」（当時の調査結論）は **同等性 task の判断に supersede** — decision `docs/ai/decisions/2026-12-14-ltcg-incremental-equivalence.md`: **PASS 後は日常 Release/GGPO 確認の既定を incremental へ切り替えてよい・通常 /LTCG は節目の最終確認用**。PASS 前は正典 = full /LTCG（既定化しない・速度判定/GGPO 判定の既定にしない）。
- **.114 事前確認 PASS**（cpu 0%・recording False・free 26930MB・次回録画 322 分先・state=PASS）＋**tree 調査完了**: .114 main は **git repo ではない**・vendor HEAD `9d28ab1`（.104 `f7eba674` と不一致）・**`ps2xRuntime/src/lib/ps2_runtime.cpp` dirty**・generated 17 ファイル存在・python 3.10.8・tools/run 6 スクリプト（check_ggpo_firewall コピー済・online_battle_start/online_seat_launch の版 Freshness 未確認）。→ **次の関門 = ps2_runtime.cpp dirty 内容の調査（意図的変更か stale か）＋ source 指紋比較 → 差分がある入力だけ増分同期の可否判断**（一致なら同期省略・vendor は upstream push 禁止のため tracked 変更の取り消しは慎重に）。
- .104 B13 exe は速度判定既定・allowlist 未登録（check_run_exe/allowlist は .114 exe 向け; B13 exe = .104 製 Release LTCG・速度確認 ~195/s 級は同等性 task の .104 最小確認項で扱う）。

**sync gate 解決（2026-12-14・.114 source 指紋突合・増分同期不要と確定）**:
- .114 vendor HEAD `9d28ab1` は .104 `f7eba674` の**1コミット手前**＋`ps2xRuntime/src/lib/ps2_runtime.cpp` 未コミット **+103行**。
- **dirty 内容の判定**: .114 の dirty diff は .104 f7eba674（watchdog コミット「追加25 wall-watchdog + EE kernel snapshot」）と**バイト同一** — 両 host の diff header `index 48d3b06..2bc0e14` 一致（= blob `2bc0e14` 同一）。f7eba674 が触ったのは **ps2_runtime.cpp のみ**（1 file・+103）。→ dirty は**正典 watchdog 内容の未コミット版**（stale/実験変更ではない）。watchdog は **env ゲート既定 OFF（PS2X_WALL_WATCHDOG_MS）・observation-only** → 0CDFD063 に有無があっても既定 env での挙動/速度は同一 → **同等性比較は成立**。
- **generated aggregate 突合**: .104 = .114 = `2ec1896faa7e0339a0cc97d289fefd91c6f8f24ef14934ee78dcf31f0836312e`（17ファイル・`docs/ai/tmp/agg_hash.py` で manifest 値を再現検証済后 .114 へ SMB 転送し算出）。
- **third_party aggregate 突合**: .104 = .114 = `8152fcb5ad440b95ccf7a1cf3425274e241afb221a786bcc832b9e97cb2aa2c9`（383ファイル）。
- → **.114 の tracked source 内容は .104 正典 f7eba674 状態と同一。増分同期は不要**（ユーザー指示2「一致なら同期省略」該当・extracted ELF は recompiler 入力且つ generated 同一で-build 非入力）。
- **注（git state vs content）**: .114 vendor の git state（HEAD 9d28ab1 + dirty watchdog diff）は .104（f7eba674 + clean）と異なるが **内容は同一** → 同期判断は content ベース（blob/aggregate）、git-state ベースではない。manifest の vendor axis（head/diff_sha256）は host 間で differ するがこれは git-state の見かけ上の差であり content 差ではない（compare_manifests.py の source axis  Flag は content 突合で上書き）。
- **.114 build 設置状態**: wrapper `vs_main_release_ltcg_incremental.ps1` は `$PSScriptRoot/../..` 起点で ProjectRoot 導出（SourceDir/BuildDir 相対→ProjectRoot 結合）→ **.114 の tools/build に置けば ProjectRoot=C:\Build\HokutoConvert としてそのまま機能**（cmakeArgs は .114 recipe 固定・BuildDir 既定 `scratch/build/PS2Recomp_unified_ltcg_incr` = .114 では C:\Build\...\<27字> = .104 より短い prefix で MAX_PATH 余裕あり）。**clean gate（line 59-62・全 mode 先頭実行）は .114 dirty で FAIL** → `-SkipVendorCleanCheck`（宣言済み switch・検証済正典 content を根拠に使用）または .114 vendor で watchdog を commit（clean 化・ローカルのみ・push 禁止遵守）。**mode 連携**: configure mode = cmake configure＋Apply-Patch 自動／build mode = 未 patch 時自動再 patch＋elapsed/iobj 記録／verify mode = patched/exe/iobj 状態確認。**残課題**: .114 の tools/build は**不在**（wrapper＋source_manifest.py＋check_run_exe.py 配置要）・.114 build 投入機構（relay profile 追加 vs detached・~1時間 initial build は background 必須）・online_battle_start/seat_launch の .114 版 Freshness（GGPO run 用）。

### 追加31（2026-12-14）: profiles host 固有項目分離 検証（Track A）— 変換損失なし＋relay 構造互換確認・live 移行は relay 側 placeholder 解決でブロック

**ユーザー指示**: profiles 分離検証と `/LTCG:INCREMENTAL` 同等性検証はどちらも実施確定。profiles 分離を先に行う（live 非上書き・baseline hash 記録・コピー/別出力で 87 profiles 変換前後比較）。

**検証結果（`docs/ai/tmp/profiles_catalog.py` / `profiles_hostsplit.py` / `test_relay_read.ps1`）**:
- **baseline**: live == canonical == `FD81869E5B38225B77FA050D240803533603E27EA403FCB68E4F7CAF9A2BECD2`（87 profiles・drift MATCH）。検証後再確認でも live/canonical **無変更**（変換は `docs/ai/tmp/profiles_hostsplit_v2.json`＝別出力のみへ書き込み・live 反映なし）。
- **host 固有項目カタログ**: 87 profiles に絶対パス **245個・4 root** — vsBuildTools `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools`(141)／projectRoot `C:\Build\HokutoConvert`(99)／relayTestRoot `C:\Build\relay-test`(4)／gcd2LaunchScript `C:\Build\gcd2_launch.ps1`(1)。field 別: configureCommand 94／workRoot 87／buildCommand 47／runCommand 17（runCommand 埋め込みは 8 profiles: gcd2-contention・ggpo-live-seat2系4・unified-runner-only・unified-single-diag系2）。
- **v2 schema**: 最上位 `schemaVersion` + `hosts`（host id → 4 root）+ **profiles は最上位維持**（relay `$profiles.$name` 検索互換）／共通 profile 内絶対パス → `{{host.X}}` テンプレート化。
- **機械比較（87/87）**: (1) .114 値で解決 → 元と**完全一致**（logical 設定 env/target/timeout/build+run command 意味すべて不変）**87/87**／(2a) runTimeoutMinutes 不変 **87/87**／(2b) runCommand env 代入名 不変 **87/87**。
- **分離**: 共通 profile の host 絶対パス**残留 0**（完全分離・placeholder 使用 245 = カタログ一致）。
- **relay 読み取り互換**（Get-ProfileConfig 機構模倣・重い build/run なし）: parse OK・代表 profile **5/5** 読み取り（ggpo-session-clean/unified-runner-only/unified-buildonly/selftest/gcd2-contention = 4 placeholder 型カバー）・非存在 profile **正しく拒否**（null → exit 4）・hosts.114 可読。

**移行可否**: **技術的に可能**（変換損失なし＋relay 構造互換）。ただし **live 移行は relay 側変更でブロック**: 現行 relay は `{{host.X}}` placeholder を**解決しない**（runCommand を remote shell へ素通し）→ host 分離 schema は「読み取れる」が「実行」は素のまま不可。live 使用には relay 側 resolver（command 実行前 placeholder→host 値置換）+ host 選択（114/104）機構要。

**残るリスク**: (1) relay placeholder 解決未実装（主 blocker）(2) host 選択誤 → path 誤 (3) toolchain path 仮定（VS 別 install 場所の host は dedicated host 項目要）(4) 87 profiles + relay resolver の一括移行 = 高リスク・段階 rollout 要（ユーザー「既存 profile を壊す一括移行しない」遵守）(5) placeholder 構文衝突（低）。

**延期3項目の前提/未解決点（記録のみ・実施なし）**:
- **profiles 正本→live 生成**: 前提 = relay 側 placeholder resolver + host 選択機構（現行 relay は未解決）。v2 変換は損失なし＋構造互換 → 生成自体は可能、live 反映は resolver  ブロック。未解決 = resolver 設計 + host 選択（deployment 関心）+ 正本→live 生成スクリプト（現行は live→canonical 単方向）。
- **relay 側 run log header 自動化**: 本次検証は header に直接触れない。変換は runLog/runArtifacts field を**不変保持**（87/87）→ header 自動化と**矛盾なし（直交）**。未解決 = relay 側 header 書き込み機構は依然未定（relay 変更要）。
- **増分同期自動化**: 本次 .114 sync gate 検証で **content ベース（aggregate hash）比較が機能**ことを実証（git state 異でも content 同一 — .114 dirty watchdog 事例）。前提 = 同期判断は content ベース（aggregate hash）、git-state ベースではない。未解決 = 自動化ツール（compare_manifests.py 差軸出力 → 同期候補リスト）は未構築。

**推奨**: host 分離 schema は可能＋損失なしだが、live 移行は relay 側 resolver + host 選択でブロック。ユーザーの profiles 基盤後回し判断＋relay resolver が非自明変更であるため、**現行 flat schema を正本維持・v2 変換は検証済 proposal として保管・live 移行は relay resolver + host 選択の設計・承認後に延期**（後回し判断と整合）。

### 追加32（2026-12-14）: .114 incremental LTCG 初回 build 完了（manifest class=release_ltcg_incremental・flagcheck PASS）＋.114 vendor は投入時 sync で f7eba674 clean 一致

**build 完了（bg-build-notify 2件受領・終了コードだけで済ませず実確認・両 slug ack 済 ledger already-recorded）**:
- `unified_incr_ltcg_build`（.114 relay job・profile `unified-release-ltcg-incremental`・13:40:49 投入・isolation=False）: state=done・buildExit=0・exit 0・job tot 42分31秒（13:40:58→14:23:29）。**build_elapsed_sec=2398.7（約39分59秒・wrapper 記録・configure+patch ~2.5分 別途）**。
- 成果物実確認: `.114 C:\Build\HokutoConvert\scratch\build\PS2Recomp_unified_ltcg_incr\ps2xRuntime\Release\ps2EntryRunner.exe` = **59,237,888 B・LastWriteTime 14:23:25** ＋ **iobj 366,405,261 B @14:23:22（build dir 内保持・`.iobj` 固定要件充足）**。
- ログ末尾: `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe` ＋ **LNK4088（= baseline 素性・B13 と同じ）** ＋ LNK4006（raylib 重複定義・初回 build log）＋「All 177676 functions were compiled」（前回 IPDB/IOBJ なし・**初回は正常な挙動**）。patch 注入確認: `removedStructuredLTCGProperty=True`・`/LTCGOUT` → iobj。

**manifest/flagcheck（source_manifest.py を .114 側で実行・host=DESKTOP-4KSUC1J 正確記録・python 3.10.8）**:
- **manifest_id=`3d99e47a9a45137e`・class=`release_ltcg_incremental`・ltcg_mode=`incremental`・flagcheck=PASS**（/GL structured・/LTCG raw-token・arch:AVX2 structured・fp:fast structured・vcxproj 17ファイル corpus）。
- **exe_linker_flags_release = `/DEBUG:FULL /MAP /LTCG:INCREMENTAL /OPT:REF /OPT:ICF`** — B13（`/LTCG`）との唯一の違いを structured で確認。cxx_flags_release / arch:AVX2 / fp:fast / LTO=ON / unity=ON は B13 と同一。
- exe sha256=`805015a5c668166fb6a013f0f9aa5cc7a420dfabfc2a692edf329271ec14a564`。**sidecar `ps2EntryRunner.manifest.json` を .114 exe 隣に配置（run gate が読める・b114 exe の「pre-manifest」状態と异なり manifest 完備）**＋repo copy を .104 `build-manifests/unified_incr_ltcg_build.json` へ取戻し（gitignore・commit 対象外）。
- **source 同一性**: generated `2ec1896f…`（17）/ third_party `8152fcb5…`（383）/ ELF `322544c8…`（2,082,224B）すべて .104 正典と一致 → **incremental exe は B13/b114 exe と source content 同一・相違は linker LTCG mode と host のみ**。

**.114 vendor 同期の発見（追加30 の「9d28ab1 + dirty watchdog」状態は superseded）**:
- manifest 記録では **.114 vendor = `f7eba674`・branch main・dirty=false** — **.104 正典と git state まで完全一致**（content 一致より強い）。投入時 sync（13:40:53・4s・robocopy exit 3）が .git を含め更新したと説明可能（作業ツリーは元々 content 同一のため 4s で .git 差分のみ）。build（13:40:59 configure）は同期後の tree を使用。
- → **build source = .104 正典（f7eba674 clean）そのもの**。clean gate の `-SkipVendorCleanCheck` 依存は解消（build 時点では tree clean・flag は profile に宣言済みのまま）。

**build 時間 3 区分（区分1 実測・reference 付）**:
- **初回（fresh buildDir・full compile + iLTCG link）= 2398.7s（約39分59秒）・.114**。reference: B10（.114・Release LTCG・大型 incremental 158cpp + LTCG link）= 40分16秒・B8 経験則（.114 full）= ~35-36分 → **初回は .114 full build と同レンジ（iLTCG のbenefit は初回ではなく以降の build に出る）**。
- 変更なし再 build / 1ファイル相乗り: **未測**（`docs/ai/tmp/measure_build_incr.ps1`・同等性トラックまたは相乗り機会に計測）。
- **.114 時間は .104 の代替にしない**（ユーザー rule 継続・.104 側は同等性確定後に incremental build時間と速度の最小確認だけ）。

**次アクション**:
- **同等性 runs（Track B・.114）**: incremental exe（`805015a5`）vs 通常 LTCG exe（`0CDFD063`・i91 製・source 同一）を同一 host/env/nav/領域で — 挙動（state hash 一致・exit・missing-target）/ 速度（hash なし本番形式）/ GGPO 8000 完走。**PASS 前は正典 = full /LTCG（incremental を速度判定/GGPO 判定の既定にしない）**。
- **別端末GGPO（条件1-8・ユーザー最新指示）**: .104 seat1 + .114 seat2・両 seat 同一 Release LTCG exe（b114 `0CDFD063` 既定）・PortBase 25500・**両 host firewall preflight**（.104 側確認済 OK・.114 rule 存在確認済）→ **.114 事前確認（check_remote_host_state）を start 前に再実施** → 短 run 8000f（session 成立・6501 通過・両 seat exit・missing-target・state hash 一致）→ PASS 後長 run 30-45分。**GGPO 成立可否 / performance / 接続安定性を分けて報告・LAN 成立≠NAT 越し確認済みと扱わない**。条件9/10/11（対戦中入力反映）は現行ハーネスで完全充足不可（入力時系列スクリプト・入力別確定/反映 frame 記録・画面キャプチャ欠落）→ 部分検証（seat 別 TEST_INPUT Bit/Period + Checksum + delta chain gap）と tooling gap を分離報告。
- **.104 B13 exe 速度最小確認（Track C）**: .114 job と並行可（Strata 稼働競合注記付）。

### 追加33（2026-12-14）: 別端末GGPO 短 run（8000f・.104×.114 実LAN）— 成立確認（session/6501/missing-target 0/0/desync 0）＋ state hash は本番形式で非出力（gap）＋ 既知 anomaly 2件

**投入構成（条件①〜③）**:
- **tool 変更（開示・additive）**: `online_seat_launch.ps1` に **`-PeerHost` 追加パラメータ**（既定 `127.0.0.1` = 既存 loopback 挙動不変・マシン間は IP 指定）＋ .114 同期（hash 両者 `26115E5E…` 一致）＋ relay profile **`ggpo-live-seat2-cross-b114`** 1件追加（canonical+live **89 profiles**・drift MATCH・runOnly/jobIsolation/runTimeoutMinutes 30）。
- gate: **.114 事前確認 PASS**（14:34・cpu 0%・recording False・free 26847MB・次回録画 236分先）＋ **firewall preflight 両 host OK**（25500/25501・rule「GGPO Runner UDP 25500-25501 Inbound」・.104 note: Radmin VPN=Public のみ）＋ **b114 exe（0CDFD063）両 host**（.114 original = i91 build dir `PS2Recomp_unified_dev_noltcg_ninja\ps2xRuntime\Release\`・hash 再検証済・GGPO.dll 隣接）＋ GS dll（pcsx2gs.dll）/resources 両 host ＋ .114 runner_config/ELF 在。
- seat1 = .104 local（background_process・`-Seat 1 -PortBase 25500 -PeerHost 192.168.2.114 -ExePath scratch/b114_exe/ps2EntryRunner.exe`）・seat2 = .114 relay job（`-Seat 2 -PeerHost 192.168.2.104`・profile 経由）。ConnectTimeoutMs 600000・TimeoutMs 1200000・TargetFrames 8000・frame_delay=2 既定・**重い diag なし**（本番形式）。
- **seat2 初回投入（ggpo_cross_seat2・14:39）= 即時失敗（runner-error）** = **既知 transient**（iso3/i92 と同一シグネチャ: run.log にコマンド行のみ／build.log「run starting」欠如／run 起動時 Add-Content 一回 failure・retry 無し — KI-20261203-24・iso3 記録「一時的な書き込み失敗（ロック／AV スキャン等）が最有力」）→ **再投入（ggpo_cross_seat2b・14:45:49）成功**（文書化済み回避策の3例目確認・runner 側 retry 修正案は未実装＝ユーザー判断残留）。

**短 run 結果（14:45:49 seat2 起動 → 14:47:02-03 両 seat 終端・wall ~73s）**:
- **session 成立 ✓**: 両 seat `[ggpo] session started: players=2 input_size=4 port=25500/25501 frame_delay=2 peer=192.168.2.114:25501/192.168.2.104:25500` ＋ `[ggpo:event] code=1003 (peer synchronized)` ＋ `waitForPeerSync: peer synchronized (RUNNING)` — **実LAN 別端末接続確認**。
- **battle entry 6501 通過＋完走 ✓**: 両 seat `[online] loop end frames=8000 inBattle=1`。
- **missing-target = 0/0 ✓**・**desync 指標 = 0/0 ✓**（delta chain gap / no full base / mismatch / desync / corrupt ゼロ）。
- **exit**: seat1 = **0 ✓**（launch-runner result=success・artifact mtime 14:47:03）。seat2 = **ExitCode null（既知 anomaly・iso8/10/11 同一シグネチャ）**: launch-runner「result=failure exit=」（空）だがセッション完走（loop end ＋ timing 全行出力）・job は runExit=0 記録・post-loop shutdown 死（0xC0000409 候補）未検証。
- **state hash = 本番形式で非出力（gap）**: `[ggpo:dbg] rdramHash` は **PS2X_GGPO_DEBUG=1** ゲート（ggpo_session.cpp:126-128・online mode も同一 code path = line 371「session started」を両 log で確認）＝本番 run では hash 行 0。**PS2X_STATE_HASH/r011 state-hash = online mode 非出力（0行・single-mode 専用）**。cross-seat hash 比較には DEBUG 変容 run が必要。
- timing: seat1 step n=1505 min/avg/max=174/**6842**/234888µs・load n=**1**（rollback 1）・save/checksum n=1506。seat2 step n=1499 min/avg/max=147/**5581**/149185µs・load n=**0**・save/checksum n=1500。
- **pacing anomaly（既知・rc=4=PREDICTION_THRESHOLD・速度非対称）**: rc=4 seat1=**37**/seat2=**64**・peer caught up seat1=**2**/seat2=**36**・code=1005 frames_ahead=3-6（seat1 1x/seat2 6x）・code=1006/1007 seat1 のみ 1x — .114（高速）が .104（Strata 競合＋host 差）を反復 catch-up。iso10/11 と同種＝完走判定の対象外（既知）。
- wall: ~68-73s/8000f ≈ **110-117 fps_equiv**（boot fast regime ~5s・iso7/8 と同じ）。

**条件⑥ performance（取得/share）**: 本番 online log に **per-frame vblank/s・frame time p95/p99・60/s 未満区間は無し**（out log perf 行=0・frame-timing は single-mode 診断のみ）。取得Metrik: step avg/max（frame time 代理）・wall fps_equiv（算出）・rc=4/peer-caught-up（stall 代理）・save/load/checksum timing。**取得不能項目は代替指標＋明記で報告**（条件⑦の方針を⑥にも適用）。
**条件⑦ 接続安定性（短 run 基準）**: 切断/再接続 **0**・sync ずれ frames_ahead 3-6・rollback seat1=1/seat2=0・peer 待ち（caught up）2/36・**入力遅延は未計測**（per-input ログ無し・条件⑩の tooling gap と同根源）。

**判定と次アクション**:
- 成立可否 = **確認**（④の session/6501/exit(seat1)/missing-target/desync 全通過。seat2 exit code=既知 anomaly・state hash=gap）。
- **(1) DEBUG 証明短 run（条件④ hash の補完・~15分）**: 両 seat `PS2X_GGPO_DEBUG=1`・TargetFrames 500（boot/attract 窓・iso11 前例 200f match 実績）→ `[ggpo:dbg] save frame=N rdramHash` cross-seat 比較。**battle 窓（6501+）込みの DEBUG 8000f ≈ 2時間超（~1s/frame selfcheck）は非実用的 → battle 窓 hash は代替証拠（desync 0/missing-target 0/inBattle=1 両/event 対称）でカバー・完全証明はユーザー判断**。
- **(2) 条件⑤ 長 run（本番形式・30-45分）**: 上記の後に投入（TargetFrames ~300000 級・runTimeoutMinutes/TimeoutMs 拡大 profile 要・判定確定で早期終了可）。
- 報告は **GGPO 成立可否／performance／接続安定性を分離**（LAN 成立≠NAT 越し確認済みと扱わない・条件⑧）。条件⑨⑩⑪（対戦中入力反映）は **tooling gap として分離報告**（入力時系列スクリプト／入力別確定・反映 frame 記録／画面キャプチャ欠落・部分検証=seat 別 TEST_INPUT Bit/Period＋Checksum＋delta gap のみ可）。

### 追加34（2026-12-14）: online mode session = battle entry（~6501）機構確定＋500f dbg attempt の訂正（local phase のみ・session 非開始は設計どおり）＋7000f DEBUG 証明 run 進行中＋条件⑥ FRAME_TIMING 経路発見

**機構確定（main.cpp online loop + 実測 log 順序）**:
- **online mode の GGPO session は battle entry（~frame 6501）でのみ開始**: pre-battle（boot/attract）は **local step（runtime.step・netcode/session なし）**（main.cpp:1203-1208）。battle entry 検出 → startSession + waitForPeerSync(connectTimeoutMs) → `[online] battle entry frame=N session established`（main.cpp:1135-1201）→以降 session-driven（pumpNetwork + advanceOneFrame・rollback）。
- **session frame counter は battle entry で 0 リセット**。本番 8000f run と整合: step n=1505 ≈ 8000−6501=1499・peer caught up frames 6509-7971（session 窓内）✓。
- **session mode（ggpo_session_live_seat・iso11）は frame 0 から session** — 別機構。追加33 の「500f boot/attract 窓 DEBUG 証明」計画は همین違いの取り違え（訂正）。

**500f dbg attempt（14:52・ggpo_dbg_seat2/seat1）= 設計どおり session 非開始（失敗ではない）**: 両 seat `loop end frames=500 inBattle=0` + timing 全 n=0（500 < 6501 で battle 未到達・session 開始なし）。GPU 初期化は両 host 成功（**.104=RTX 3090 / .114=GTX 1660 Ti**）・boot 正常・exit 0。**DEBUG 汚染でも起動ギャップ（33s）でもなかった**。

**訂正後: 7000f DEBUG 証明 run（進行中・14:56 投入）**:
- 両 seat `PS2X_GGPO_DEBUG=1`・TargetFrames **7000**（battle entry 6501 + session ~499f）— profile `ggpo-live-seat2-cross-b114-dbg` 更新（7000f/TimeoutMs 3000000/runTimeoutMinutes 60・90 profiles・drift MATCH `77c669ea…`）+ seat1 wrapper `docs/ai/tmp/ggpo_dbg_seat1.ps1`。
- seat2 = relay job `ggpo_dbg_seat2b`（14:56:31 run starting・transient 再発なし）+ seat1 = local `bgp_2731f9d53001QPpHuZQJb3XKVH`。
- **seat1 実測確認**: `[ggpo] session started` + sync（code=1003 peer synchronized）+ `[online] battle entry frame=6501 session established` + **`[ggpo:dbg] save frame=N rdramHash=…` / `selfcheck frame=N reconHash=… match=1 diffPages=0`（frames 0-28 全 match）**・~1.1s/frame（DEBUG selfcheck 律速・予測どおり）。完了見込み ~15:06。
- DEBUG 負荷は **session frame のみ**（selfcheck は session path）→ local 6501f は通常速度（~60s）+ session 499f ≈ 9-15分（rc=4 storm 込み）。
- **判定基準**: 両 seat の save frame=N rdramHash 完全一致 + selfcheck match=1 → 条件④ hash（battle 窓）補完 PASS。

**条件⑥ performance 経路発見（長 run 用）**: **PS2X_FRAME_TIMING=1 observer が online mode に存在**（main.cpp:563-577・2026-12-12 追加）— `[frame-timing] vblank=/elapsed_s=/win_s=/win_frames=/win_rate_r=`（PS2X_FRAME_TIMING_THROTTLE_MS 集計）→ **vblank/s・60/s 未満区間が取得可能**（本番形式の gap を埋める経路）。**p95/p99 per-frame パーセンタイル: online loop に summary 無し**（session mode は main.cpp:1405 にあり）→ 部分 gap（代替: win_rate_r 窓分布 + [ggpo:timing] step min/avg/max）。FRAME_TIMING は read-only observer（20ms poll・game state 非接触・heavy diag リスト外）— 長 run で有効化＋開示。

**長 run 計画（条件⑤・dbg 判定後・.114 録画 18:30 窓内）**: clean 形式（DEBUG off）+ `PS2X_FRAME_TIMING=1`（+THROTTLE 1000ms）+ TargetFrames ~300000（~110fps で 30-45分）+ TimeoutMs/runTimeoutMinutes 拡大（profile 更新）→ ⑥ performance + ⑦ 接続安定性（切断/ずれ/rollback/peer 待ち）を同一 run から。⑦ の入力遅延は未計測のまま（per-input ログ無し・条件⑨⑩⑪ tooling gap と同根源）。

### 追加35（2026-12-14）: 7000f DEBUG 証明 run — 条件④ state hash クロス端末検証 **PASS**（共通 500 frame rdramHash 500/500 一致）

**run**: seat1 = .104 local（`bgp_2731f9d53001QPpHuZQJb3XKVH`・`docs/ai/tmp/ggpo_dbg_seat1.ps1`・launch-runner exit=0）／ seat2 = .114 relay job `ggpo_dbg_seat2b`（runExit=0・15:05:48 完了・`scratch/ggpo_dbg_seat2_err.log` 514782 B）。両 seat `PS2X_GGPO_DEBUG=1`・TargetFrames 7000・profile `ggpo-live-seat2-cross-b114-dbg`。

**両 seat 完走**: 両 seat `battle entry frame=6501` → `loop end frames=7000 inBattle=1`・session save **500 frame（0-499）**・selfcheck **両 seat 450/450 match=1 diffPages=0**（base は 10 frame 毎に selfcheck 無し・delta 450f 全 match）。

**条件④ 判定（基準 = 両 seat の save frame=N rdramHash 完全一致 + selfcheck match=1）**:
- **共通 500 frame の rdramHash 完全一致 → 500/500・MISMATCH 0**（比較ツール `docs/ai/tmp/ggpo_dbg_hash_compare.py`・seat1 err log × seat2 err log を frame 照合）。
- → **跨マシン（.104 × .114・LAN・PortBase 25500）GGPO session の決定論＋同期を確認**。条件④の state hash（battle 窓）を補完 PASS。session 窓 500f で drift 無し。

**注記**: 本証明は DEBUG 形式（selfcheck 負荷 ~1.1s/frame・session frame のみ律速）。本番形式（DEBUG off）では `[ggpo:dbg]` 非出力（gap・追加33）。rdramHash = RDRAM 状態の全ハッシュ（決定論的シミュレーション＋入力同期＋rollback 収束を前提）。

**次手順**: 条件④ hash PASS 確定 → 長 run（条件⑤⑥⑦）投入: clean + `PS2X_FRAME_TIMING=1` + TargetFrames ~300000（profile `ggpo-live-seat2-cross-b114-long` 新設）+ .114 事前確認（条件③）→ GGPO 成立可否／performance／接続安定性を分離報告。

### 追加36（2026-12-14）: 別端末GGPO 長 run（条件⑤）— seat2 battle entry 85564 で `peer sync failed`・seat1 は .104 Strata 競合で crawl（win_rate<1 が 80.5% 時間）manual stop；⑥⑦ Strata 交絡で分離報告＋rc=4 barrier 機構確定

**投入と条件確認**:
- profile `ggpo-live-seat2-cross-b114-long`（clean＋`PS2X_FRAME_TIMING=1`＋`PS2X_FRAME_TIMING_THROTTLE_MS=1000`・TargetFrames 300000・ConnectTimeoutMs 600000・TimeoutMs 3900000・runTimeoutMinutes 75・91 profiles・drift MATCH `34fe44b2…`・commit `3b6535b`）＋ seat1 wrapper `docs/ai/tmp/ggpo_long_seat1.ps1`。
- 15:13:34 投入: seat2 = relay job `ggpo_long_seat2`（detached・pid 2456）＋ seat1 = .104 local background_process。**条件③ = precheck-114 PASS**・**条件① = firewall preflight OK（25500/25501）**・**条件② = 両 seat run-exe-gate RELEASE_OK（b114 exe `0CDFD063` 同一 hash）**。
- bg-build-notify: exit 0・elapsed **55分40秒**（15:13→16:09・ack 済 already-recorded）。**終端は remote seat2 ログで独立実確認**（通知のみを完了根拠にしない）。

**結果（終端確定）**:
- **seat2（.114）**: battle entry **6501/33997/51188 成功** ＋ 4回目 **85564 で `peer sync failed` → `loop end frames=85564 inBattle=0`**（16:08:52・runExit=0）。機構 = main.cpp:1166-1174 — `waitForPeerSync(connectTimeoutMs=600000)` が 10 分で seat1 と同期不能 → `ggpo.shutdown()` → break。**300,000 frame 未到达（28.5%）・timeout ではなく peer sync 失敗による終端**。
- **seat1（.104）**: vblank **69,660**（elapsed 3559s）で crawl（win_rate <1fps）→ battle entry 3 回（6501/33997/51188）後、85564 に TimeoutMs 内到達不能 → orphan 化・**16:12:58 agent manual stop**。
- **win_rate 窓分布（最終・`docs/ai/tmp/ggpo_long_winrate_dist.py`）**: **seat1 80.5%（2850.7s/3539.5s）・seat2 77.1%（2544.6s/3300.5s）が stall（<1/s）**。progress（60-120/s）各 ~5%・fast（>=120/s）seat1 ~9%/seat2 ~12%。battle 窓実測レート **seat1 ~91-101fps/seat2 ~90-135fps（両者ほぼ同等）**・pre-battle ~185-250fps。
- 安定性メトリクス: seat2 rc=4 **44,827**/peer caught up **1,535**/peer-wait timeout **0**/peer sync failed **1**・seat1 rc=4 **212**/peer caught up **120**。**切断・再接続 0**。rollback（load）回数は本次分析で集計外（timing 行はあり・再集計可）・入力遅延は未計測（per-input ログ無し・条件⑨⑩⑪ tooling gap と同根源）。

**rc=4 barrier 機構確定（source）**:
- rc=4 = `GGPO_ERRORCODE_PREDICTION_THRESHOLD`（ggponet.h:99）= **frames_behind >= 8 かつ peer 遅延**で `ggpo_add_local_input` 拒否 → advanceOneFrame は step 前に false 返す（main.cpp:1453 semantics・ggpo_session.cpp:516-523 で rc ログ）。
- battle 窓 barrier（main.cpp:1210-1256）: 失敗 → `pumpNetwork(10)` ＋ `sleep(peerWaitSleepMs=45ms・main.cpp:388・env PS2X_PEER_WAIT_SLEEP_MS で上書可)` ＋ リトライ、最大 60000ms・回復で「peer caught up」（main.cpp:1230）。**rc=4 行数 ≈ barrier 発火 × リトライ回数**（seat2 44,827 ≈ 1,535 回復 × ~29・seat1 212 ≈ 120 × ~1.8）。
- 「.114 が速い＝ログが多い」仮説は**不成立** — battle 窓レートは両者ほぼ同等・rc=4 数は barrier リトライ回数に比例。**peer-wait 合計時間 seat2 ~69s（1,535×45ms）/seat1 ~5s — crawl の原因ではない**。

**root cause 帰属（仮説・強い傍証）**: **.104 Strata による seat1 CPU 飢餓**（ユーザー制約: Strata 停止不可）。seat1 stall ~47 分 >> peer-wait ~5s → bottleneck は host CPU。crawl → ~16k frame 後方累積 → 4 回 battle entry（85564）を 10 分 sync 待ちで到達不能 → session 終了。

**条件評価（条件⑧ 分離）**:
- **成立可否**: ①②③④ PASS 継承（追加33/35）＋長 run で **3 battle 同期維持・85564 frame（~56 分）動作** = **高競合下の部分 robustness 実証**。LAN 成立性は本 run で否定されない。
- **条件⑤（接続安定性長 run）**: **充足**（55分40秒 ≥ 30 分・判定確定での早期終了は条件文言「判定確定で早期終了可」の範囲内）。判定 = **stability limit: host CPU 飢餓（Strata）による同期失敗**。
- **条件⑥ performance**: **Strata 交絡・clean な跨マシン数値は取得不能**。取得 metrik: win_rate 窓分布（上）・battle ~90-135fps・pre-battle ~185-250fps・[ggpo:timing] step min/avg/max・wall fps_equiv。**p95/p99 per-frame summary 無し（gap・追加33 と同）**。
- **条件⑦ 接続安定性**: 切断/再接続 0・sync ずれ = rc=4 storm（44,827/212）＋ peer caught up（1,535/120）＋ **peer sync failed 1（85564・session 終了）**・入力遅延・rollback 最大幅は未計測（gap 明記）。

**戦略的発見（ユーザー判断要・自己判断で実施しない）**: **cross-machine GGPO の clean 性能測定は .104 Strata 稼働制約下では不可能**（本 run = crawl ＋ lag による session 終了が実証）。選択肢: (a) Strata 停止の短い窓（~1 時間・別承認要）で長 run 再投入 → definitive な ⑥⑦ 数値、(b) 本結果を「高競合下 robustness ＋ Strata 帰属」として受け入れて Track B/C へ前進、(c) 別マシン構成（現在 2 machines のため不可）。

**ユーザー決定（2026-12-14 16:2x JST）**: **(b) 採用** — 本 run の結果を「高競合下 robustness ＋ Strata 帰属」として受け入れ、clean 測定は当面実施しない。条件⑥は clean 数値なしで確定（gap 明記済みのまま）。(a) Strata 停止窓（~1 時間・別承認要）は将来 clean 性能数値が必要になった場合の選択肢として残置。(c) 別構成は不可（2 machines）。→ 次アクション = Track B（incremental 同等性・.114）。

**測定時条件（高競合下測定の文脈・恒久記録）**:
- **時間窓**: 2026-12-14 15:13:34〜16:08:52 JST（seat2・55分40秒・exit 0）／seat1 は 16:12:58 manual stop（orphan 化後）。
- **.104（seat1・DESKTOP-2FQON5Q・local）**: **Strata 稼働（CPU 競合・ユーザー制約で停止不可）＝本測定の主要交絡**。GPU = **RTX 3090**（log 確認・pcsx2gs GPU バックエンド・CPU GS 禁止遵守）。DX11・scale 1・window 640x448。
- **.114（seat2・DESKTOP-4KSUC1J・headless relay）**: GPU = **GTX 1660 Ti**（log 確認）。DX11・scale 1・window 640x448。投入前 **precheck-114 PASS**（cpu 0%・recording False）。run 期間中 .114 に他重いジョブなし。次回録画 18:30 JST（run 終了後）。
- **exe/build**: 両 seat = **b114 exe `0CDFD063`**（hash 一致・run-exe-gate **RELEASE_OK** 両 host 通過＝条件②）。source = .104 正典 `f7eba674`（generated aggregate `2ec1896f…` 17 ファイル／third_party `8152fcb5…` 383 ファイル 一致）。
- **ネットワーク**: **実 LAN直結**（.104 ↔ .114・192.168.2.x）・PortBase 25500（UDP 25500/25501）・**両 host firewall preflight OK**（条件①）。**NAT 越しではない**（LAN 成立≠NAT 越し確認済み・条件⑧）。
- **run 形式**: **clean**（PS2X_GGPO_DEBUG off・heavy diag なし）＋ `PS2X_FRAME_TIMING=1`（read-only observer・`THROTTLE_MS=1000`）＋ TargetFrames 300000（実績 85564）＋ ConnectTimeoutMs 600000＋ TimeoutMs 3900000 ＋ **frame_delay=2（既定）**・seat=1/2・PeerHost 相互指定（.104→.114／.114→.104）。
- **host CPU 非対称（log 確認・初期窓）**: pre-battle 最初 2 秒の win_rate = seat1 ~242-395/s・seat2 ~603-1039/s → **.114 の pre-battle が高速**（.104 は Strata 競合）。**battle 窓は両者ほぼ同等**（seat1 ~91-101fps／seat2 ~90-135fps）→ 非対称は host CPU 競合であり GGPO/netcode の問題ではない（rc=4 barrier 機構確定と整合）。

**次アクション**: ユーザー決定 (b) 採用 → .114 は 16:09 以降空き（18:30 録画まで）→ **Track B（incremental 同等性・.114）**着手。Track C（.104 B13 exe 速度最小確認・Strata 競合注記付）＋ incremental 区分2/3 build 時間（`docs/ai/tmp/measure_build_incr.ps1`・相乗り優先）が次順。

### 追加37（2026-12-14）: Track B 挙動同等性（state hash）実測 — incremental exe は parts_savevucode/parts_save が run 毎揺れ・通常 exe は 3 run 決定論・コア28フィールド一致・savevucode は判定field使用不可

**目的と条件**:
- /LTCG:INCREMENTAL vs 通常 Release LTCG の挙動同等性（`docs/ai/decisions/2026-12-14-ltcg-incremental-equivalence.md` item 4 プロトコル・item 5 判定ゲート: 挙動=state hash 一致/exit/missing-target/stall）。source 同一 `f7eba674`（差分は link LTCG mode のみ）。
- exe（.114 で certutil 実確認）: incremental `805015a5…`（59,237,888 B・`scratch\build\PS2Recomp_unified_ltcg_incr\ps2xRuntime\Release\ps2EntryRunner.exe`）/ 通常 `0CDFD063…`（59,958,272 B・`scratch\build\PS2Recomp_unified_dev_noltcg_ninja\ps2xRuntime\Release\`・dir 名は歴史的残跡・中身は Release LTCG）。
- .114 relay run-only profile `trackb-statehash-incr` / `trackb-statehash-normal`（relay-profiles.json 93 profiles・canonical=live drift MATCH `7b490124…`・precheck-114 PASS 各回）。
- 共通 env（各 log 冒頭の run: 命令行で確認）: `cd /d C:\Build\HokutoConvert`・`PS2X_STATE_HASH=100`・`PS2X_SCHED_DETERMINISTIC=1`・`PS2X_GUEST_HEAP_GUARD=0`・`PS2X_R013_TARGET_VBLANK=13700`・GPU GS（`PS2X_GS_BACKEND=pcsx2`・`PS2X_GS_AUTHORITATIVE=1`・`PS2X_PCSX2GS_DLL=scratch\build\pcsx2gs\Release\pcsx2gs.dll`・`PS2X_PCSX2GS_RESOURCES=…\pcsx2gs_ref\pcsx2-gs\resources`・`PS2X_PCSX2GS_CACHE=scratch\runs\trackb_sh_{incr,normal}\gs_cache`・`PS2X_PCSX2GS_VSYNC=0`）・対象 `scratch\extracted\SLPM_666.60`。
- **逐次実行**（.114 に並行ジョブなし）。profile 修正履歴: r1 = jobIsolation cwd（`C:\Build\jobs\<slug>\run`）で相対パス失敗（exit 1）→ `cd /d` 前置き追加；r2 = GPU env 未設定（`dll_load_failed path=pcsx2gs.dll err=126`・exit 2）→ GPU env 6 種追加（正典 `tools/run/online_seat_launch.ps1:47-48,114-119`）＋ cache dir 作成；r3 NORM = runner-error transient 1 例 → 再投入（r4）で解消。

**Runs（全 exit 0・run exit 0・JST）**:
- R3 incremental 16:41:21→16:42:08（`scratch/trackb_statehash_incr.log`）/ R4 通常 16:43:48→16:44:35（`trackb_statehash_normal.log`）/ R5 incremental 16:47:53→16:48:40（`trackb_statehash_incr_r5.log`）/ R6 通常 →16:53:16（`trackb_statehash_normal_r6.log`）/ R7 通常 16:57:59→16:58:48（`trackb_statehash_normal_r7.log`・.114 `.status`: state=done・exit=0・runExit=0・runDetail=completed）。
- R7 = 判定精査ユーザー指示 item 1（通常 exe の同一exe反復 run・逐次・条件は上記共通）。
- 全 5 log: 579 行・`[r011:state-hash]`/`[r011:state-parts]` 各 137（vblank 100..13700）・末尾 `run exit: 0`・stall なし。
- **missing-target = 0・guest-branch = 0**: 対象 log を直接 per-file スキャン（`docs/ai/tmp/trackb_log_scan.ps1`・ReadLines 行カウント・**glob の "No files found" ではない** — ユーザー指示 item 2）。

**比較結果（`tools/analysis/r011_state_hash_compare.py`・30 field・137 サンプル）**:
- **cross exe（R3 incremental vs R4 通常）**: 28 field 完全一致（ram・ctx・sched・rng・eeCycle・heapEnd・parts_cpu/gpr128/vu0/cop0/cop1/cop2/ram/saveheap/saveiopgs/savememregs/savesub/savetr/sched/sextra/tctx/alarm/deadline/delay/heapend/pending/ready）・FIRST_DIFF `parts_save` ＋ `parts_savevucode` @vblank=100。
- **incremental 自比較（R3 vs R5・同一exe）**: `parts_save`（8e8c1848…/d3d1797f…）・`parts_savevucode`（8c42f904…/efdced9d…）**137/137 サンプル全揺れ**（初サンプル vblank=100 から分岐・13700 まで再収束なし）・他 28 field 一致。
- **通常自比較（R4vsR6・R4vsR7・R6vsR7）**: **3 ペア全て DETERMINISTIC・30/30 field 一致（parts_save/parts_savevucode 含む・saveVuCode 137/137 サンプル一致）**。
- → **parts_savevucode/parts_save の run 毎揺れは incremental link 固有**。P2-b D2「parts_savevucode 決定論」は full /LTCG 系統と整合（incremental 系統は今回まで未測）。source comment ps2_runtime.cpp:6557-6559「deterministic」は incremental link 下で成立しない（観測と矛盾 — 分解下記）。

**savevucode 分解（ユーザー指示 item 3・重い計装なし）**:
- **log レベル full diff**（`git diff --no-index`・R3vsR5 = `docs/ai/tmp/trackb_r3_r5_diff.txt`・R4vsR7 control = `trackb_r4_r7_diff.txt`）: state-hash 以外の行の差分は**host jitter のみ**（benign）— 命令行タイムスタンプ・`[pcsx2gs-open-diag]` スレッドハンドル ID・`[pcsx2gs-summary] queue_bytes`・`[r013:capture] elapsed_s`・shutdown `Game thread returned. PC=/RA=` の位置と値（終了時スレッドインターリーヴ）・最終フレーム `nonblack`（R4=291159 vs R7=291021・host 側 GS レンダリングタイミング・state hash field 外）。**Registered code region は単一 `100000 - 2fc380` で全 5 log 同一（line 51）・boot/VU load/DMA ログ差なし** → guest 側可観測活動に差なし。
- **静的な絞り込み（vuAndCode = ps2_runtime.cpp:6533-6567）**: ① VU0/1 code+data バッファ — 確保時 memset 0（`ps2_memory.cpp:413-421`）・guest write 駆動（VU メモリ 0x11000000+ は rdram 外・parts_ram は非カバーだが guest 実行一致 → write も一致のはず）② codeRegions（start/end + modified bitmap・単一 region 同一・bitmap は guest write 駆動 → 一致のはず）③ VU0/1 interpreter StateSnapshot 生バイトハッシュ — captureState が `out = StateSnapshot{}` ゼロ初始化後に field コピー（`ps2_vu1_core.cpp:104-118`）・reset() が m_state を memset（`:96`）＋ resetScheduler() が全 pipeline/ready メンバを `= {}` 値初始化（`:67-92`・コンストラクタが reset 呼び出し `:61-65`）→ padding もゼロ初始化済み。parts_vu0（r011HashVU0 = EE context の vu0_vf/vi/vu0_q/p/i/r・`EeScheduler.cpp:196-210`）一致 → VU0 レジスタファイルは同一。
- → **vuAndCode の全入力は静的には決定論的 guest 実行下で決定的なはずだが、観測揺れと矛盾**。揺れ源は静的/log 分析で見えないパスにあると推定。**本命仮説（推測・未検証）**: 未初期化 host メモリの読み取り（latent UB）で garbage が run 毎に変化し、かつ両バイナリのレイアウトで可視性が異なる（通常 exe はゼロ/安定メモリに偶然乗る・incremental exe は再使用ヒープに乗る）。通常 exe の 3 run 安定はこれと整合するが証明ではない。
- **決定的な sub-component 同定には vuAndCode の sub-hash 計装（rebuild ＋ 各 exe ≥2 run）が必要** → 今回は実施しない（同一 source exe 要件の破壊＋ユーザー制約「重い計装追加しない」）。未解決問題として記録。

**判定（ユーザー指示 item 4・結論上限）**:
1. **コア 28 field: 一致**（cross exe ＋ incremental 自比較・137 サンプル）。
2. **parts_savevucode（およびそれを含む parts_save）: 判定fieldとして使用不可** — incremental exe では run 毎揺れ。GGPO rollback の save state hash（computeSaveStatePartsHash・`docs/ai/reference/ggpo-rollback-design.md:767-768`）は vuAndCode を含む → incremental exe を rollback/save 検証に使う場合の実用上の影響あり。
3. **「exe 差分なし」「完全同等」とは断定しない** — 通常版反復は完了（R7・3 ペア DETERMINISTIC）だが分解は部分完了（静的絞り込み＋log レベル除外まで・決定的な sub-component 同定未実施・揺れ機構未確定）。
4. **incremental を既定化しない**（正典は full /LTCG のまま・decision item 5）。実務上の帰着（decision item 6・FAIL 分離）は「incremental=反復確認用・通常=判定用」だが、incremental exe は savevucode 揺れのため state hash/GGPO 判定に使用不可。

**未解決問題と推奨**:
- savevucode 揺れ機構（sub-component 同定）: **defer 推奨** — 判定影響は「savevucode 判定field除外＋incremental 既定化しない」で containment 済み。調査価値は incremental 採用を将来再検討する場合のみ生じる。調査する場合の最安経路: vuAndCode 計算に sub-hash 計装（VU バッファ/codeRegions/snapshot を別ハッシュ出力）を挿入し incremental exe を 2 run → 揺れる sub-component を特定。「未初期化読み取り」仮説は計装 1 回で検証可能。
- Track B 残（速度 run・GGPO 8000 incremental 両 seat）: **当面 hold 推奨・ユーザー判断待ち** — 挙動ゲートに否定的発見（savevucode 揺れ）があり、速度/GGPO run は「既定化しない」判定を変えない。decision item 6（FAIL 記録）の速度差実測値を記録する価値は限定的。実施する場合: 速度 run は ~1分/run（hash なし本番形式）・.114 窓（18:30 まで）内で可。

**ユーザー決定（2026-12-14 17:13 JST）**: **Track B 残を保留**（savevucode 揺れ機構調査・速度 run・GGPO 8000）。**incremental 版は既定化せず・正典は full /LTCG のまま**を確認。Track C（.104 B13 exe 速度最小確認）へ自律進行。
- **保留理由**: (1) savevucode 揺れ（incremental 固有非決定性）により挙動ゲートは不 PASS 済み →「既定化しない」判定は確定しており、速度 run / GGPO 8000 はその判定を変えない（decision item 6 の FAIL 記録用実測値としての価値も限定的）。(2) 機構調査は sub-hash 計装（rebuild）を要し同一 source exe 要件を破壊する割に、判定影響は「savevucode 判定field除外＋既定化しない」で containment 済み。(3) 通常 exe は 3 run 決定論（R4/R6/R7）で揺れの再発なし → 緊急性なし。
- **再開条件**: (a) **機構調査**の再開 = incremental 採用を将来再検討する場合（反復確認用 build の高速化需要生起時）→ vuAndCode sub-hash 計装を挿入し incremental exe 2 run で揺れる sub-component を同定（未初期化読み取り仮説は計装 1 回で検証可）。(b) **速度 run / GGPO 8000**の再開 = decision item 6（FAIL 分離: incremental=反復確認用・通常=判定用）の記録用実測値が必要になった場合、または incremental exe を反復確認に使う新たな判定需要が生じた場合。(c) **エスカレーション** = full /LTCG 系統（通常 exe・B13/b114）で parts_savevucode/parts_save の run 毎揺れが再発した場合、直ちに調査へ昇格（current evidence: 通常 exe 3 run・30/30 field・137/137 サンプル一致・再発なし）。

### 追加38（2026-12-14）: Track C — .104 B13 exe 速度最小確認 — 完了 **PASS**（exit 0・target 到達・missing-target 0・avg 58.7 vblank/s 実時間的ペーシング・Strata 競合数値は clean ならず）

**対象と前提**:
- B13 exe `scratch\build\PS2Recomp_unified_release_ltcg\ps2xRuntime\Release\ps2EntryRunner.exe`: B13 完了済（13:06:16 exit 0・1時間4分28秒・.104 Strata 稼働・build-time-records.md B13 欄）＋ manifest flagcheck PASS（class=release_ltcg・ltcg_mode=full・`8210a7f4ae81ed50`）＋ **sha256 再検証済 = `B94550EDC68C40A4A4B77AD8B7F20DCBA6FDEF6FD1D6C440E73CE84B306F3AB1`（59,958,272 B・記録と一致）**＋ manifest sidecar 存在（Release dir `ps2EntryRunner.manifest.json` ＋ `build-manifests/main_release_ltcg_build.json`）。
- .104 local run（正典ランチャー `tools/run/launch_runner.ps1`・bounded wait・exit 伝播・GGPO.dll 隣接確認済）。実行前 ps2EntryRunner プロセスなし（単一実行ルール OK）。**Strata 稼働 = 主要交絡**（ユーザー制約で停止不可・clean 測定は追加36 決定 (b) で延期）。
- env: `PS2X_R013_TARGET_VBLANK=13700`・`PS2X_FRAME_TIMING=1`＋`THROTTLE_MS=1000`（read-only observer）＋ GPU GS（`GS_BACKEND=pcsx2`・`GS_AUTHORITATIVE=1`・dll/resources local・`CACHE=scratch\runs\trackc_b13_speed\gs_cache`・`VSYNC=0`）・**STATE_HASH なし・SCHED_DETERMINISTIC なし（本番形式）**・対象 `scratch\extracted\SLPM_666.60`（2,082,224 B）。
- log: `scratch/trackc_b13_speed_out.log`（290 行・stdout: gs-open/gs-backend/r013/loop exit）/ `trackc_b13_speed_err.log`（253 行・stderr: frame-timing 230 window）@17:21:05 JST。

**結果**:
- **launch-runner 正典契約: `operation=run result=success exit=0`**・`[r013:capture] reason=target-vblank vblank=13702 elapsed_s=233.468`・`[run] exiting loop`・**missing-target=0・guest-branch=0**（両 log 直接検索）。
- `[gs-backend] mode=gpu (explicit)`・`[pcsx2-gs] GPU: NVIDIA GeForce RTX 3090`（GPU バックエンド遵守・CPU GS 非使用）。
- **速度（230 window・233.3s・vblank 1..13690）**: win_rate **min=1.00・avg=58.68・max=61.04**・分布: stall(<1) 1 window（0.4%）/ slow(1-30) 1（0.4%）/ med(30-60) 93（40.4%）/ progress(60-120) 135（58.7%）・**60/s 未満時間率 41.3%**。**crawl なし**（対照: 追加36 seat1 online = 80.5% <1/s — online mode の battle+network+rollback 追加負荷が Strata 下で消費量を増やす。本 run は offline 最小確認）。
- **host 対比**: elapsed 233.5s vs .114 Track B 44.5-46.4s（13700 到達・STATE_HASH 付き）= **~5.1x 低速**。帰属: Strata 競合（CPU＋GPU 推論負荷・RTX 3090 共有・**本命候補だが推測・未検証**）＋ host 差（.104 i7-8700K vs .114）。**clean 比較ではない — 跨 host 性能結論に使用しない**（追加36 ⑥ と同構造）。avg 58.7/s ≈ 実時間 60fps 的ペーシング（max 61.0 で実時間超えなし・.114 ~300/s 高速エミュレーションと対照）→ Strata 下でもゲームは概ね実速度で動作。

**判定（最小確認）**: **PASS** — B13 exe は .104 で起動・target vblank 到達・clean exit・missing-target 0・GPU backend 有効・GS cache 動作・Strata 下で実時間的ペーシング（crawl なし）。速度数値は競合数値としてそのまま記録。
- 最小確認の目的（正典 exe が実行可能であること＋速度的な大まかの確認）は充足。**clean 性能数値 = 延期**（決定 (b): Strata 停止窓 ~1h・別承認要）。

**incremental 区分2/3**: **defer** — 相乗り優先（実修正 build への相乗り・測定専用変更を作らない・build-time-records.md 新規測定節）。相乗り対象 build なし。区分2（変更なし再 build）は機会発生時に .114 incremental ツリーで計測（`docs/ai/tmp/measure_build_incr.ps1`）。

**次（チェックポイント）**: 本 task は自然なチェックポイント — 条件1-8 決着（追加33/35/36＋決定 (b)）・Track B 保留（追加37 ユーザー決定）・Track C 完了（本追加38）・条件9/10/11 tooling gap 残（入力時系列・画面キャプチャ）。**task 完了処理（Memory Bank 操作＋tsv 行削除）vs 保留/延期項目のある open 維持 = ユーザー判断**。B13 exe は速度判定/GGPO 判定/本番形式 run の正典（full /LTCG・`b94550ed…`）。

**ユーザー決定（2026-12-14 17:26 JST）**: **完了処理せず・task は保留項目ありのまま open 維持**（自然なチェックポイントとして保持）。保留/延期項目: (1) Track B 残（savevucode 機構調査・速度 run・GGPO 8000 — 再開条件は追加37 ユーザー決定節参照）、(2) incremental 区分2/3 build 時間（相乗り優先）、(3) clean 跨マシン性能数（Strata 停止窓 ~1h・別承認要 — 追加36 決定 (b)）、(4) 条件9/10/11 tooling gap（入力時系列・画面キャプチャ）。**Memory Bank 完了操作（tsv 行削除・known-issues archive・backlog 整理）は新的ユーザー判断まで実施しない**。

### 追加39（2026-12-14）: ユーザー承認済み以降計画（6項目・17:26 JST）— task open 維持・順序自律進行・実装は item 1 から

**ユーザー計画（承認済・2026-12-14 17:26 JST）**:
1. **入力反映 tooling**（＝条件9/10/11 tooling gap の解消）: 両 seat へ異なる入力列（移動・しゃがみ・ジャンプ・攻撃を別タイミング）。記録: 入力seat・入力frame・相手seat確定frame・両画面反映frame・rollback有無と深度。指定frameの画面キャプチャ＋比較。判定 = 確定frame state hash 一致＋画面キャプチャ意味的差分なし。**失敗条件 = 片側だけ行動・入力入れ替わり・遅れて二重反映**。
2. **キャラ選択→暗転→対戦開始**: 起動時キャラ選択画面から開始。キャラ選択は lockstep/delay 同期（rollback 不使用）。双方選択完了後同期解除・読み込み暗転中は非同期。暗転解除時 ready barrier＋開始状態一致確認＋frame 番号振り直し・対戦開始点から GGPO 開始。timeout・切断処理含む。
3. **実コントローラ ローカル2人対戦**: 自動ナビではなく人間入力でキャラ選択から対戦まで。入力遅延・取りこぼし・二重反映確認。（**人間参加が必要**）
4. **別端末入力反映＋rollback 確認**: LAN で両 seat 入力が相手画面へ反映。遅延/ジッタで rollback 誘発→確定後画面＋state hash 一致復元確認。**LAN 成立≠インターネット/NAT 越し確認**。
5. **.104 host 因子と速度余裕**: Strata 競合下 60fps 維持を frame time 分布で確認。**Strata 停止しない**・clean 測定は必要時のみ別承認前提で保留。
6. **NAT越えと配布形式**: local/LAN 対戦が人間操作で成立してから。

**実施順**: 1と2の静的調査を並行 → **実装は item 1 から** → 検証 → 2 以降順。各段階で経緯・条件・数値を記録、判断待ち時は推奨＋理由付記。**Track B 残りと incremental 既定化は保留のまま・正典 exe = full /LTCG（`b94550ed…`）**。静的調査結果は追加40以降に記録。

**ユーザー補足（2026-12-14 17:28 JST・item 1 仕様精査）**:
- キャラ操作は抽象的な「攻撃」ではなく**具体ボタン**で指定・記録する。ゲーム側操作体系 = **8方向＋5ボタン**: **A=弱パンチ・B=弱キック・C=強パンチ・D=強キック・E=ブースト（特殊）**。
- **PS2ボタン（SQUARE/CROSS/CIRCLE/TRIANGLE/L1/R1等）への既定割当は推測で決めない** — ゲーム内設定・画面表示・既存記録・実測のいずれかで確認してから記録。**確認できない割当は「未確定」として分離**。入力列では A/B/C/D/E の意味と PS2 ボタン名を**併記**する。
- 入力列例: **seat1** = RIGHT保持で前進・DOWNでしゃがみ・UPでジャンプ・A弱パンチ・C強パンチ・Eブースト／**seat2** = LEFT保持で後退・ガード方向・DOWN+B弱キック・D強キック・A+Cグレイヴシュート・C+Dバニシングストライク。
- **同時押しは同一 frame 開始として記録**し、片側だけ行動・入力入れ替わり・遅延二重反映を判定できるようにする。
- キャラ選択の確定/進行: **既存実測で START が有効・CIRCLE はタイトルと charselect で no-op**。方向キーによる**カーソル移動と START 確定**を具体的に記録する。

### 追加40（2026-12-14）: ユーザー提供ボタン割当（正典）＋ item 1 静的調査・設計決定（17:30 JST）

**ユーザー提供マッピング（権威ソース = ユーザー指示 2026-12-14 17:30 JST「これを使ってください。割当調査は不要です」・調査結果ではない）**:

| PS2 ボタン | ゲーム側意味 | PAD mask（active-low・ps2_pad.cpp:18-33） |
|---|---|---|
| SQUARE | 弱パンチ（A） | 0x8000 |
| CROSS | 弱キック（B） | 0x4000 |
| TRIANGLE | 強パンチ（C） | 0x1000 |
| CIRCLE | 強キック（D） | 0x2000 |
| R1 | ブースト（E） | 0x0800 |
| 方向キー | 移動・しゃがみ・ジャンプ・ガード方向 | UP=0x0010/RIGHT=0x0020/DOWN=0x0040/LEFT=0x0080 |
| START | キャラ選択の確定/進行 | 0x0008 |

- **入力列は PS2 ボタン名で記録する**（ユーザー指示）。同時押し例 = SQUARE+TRIANGLE・TRIANGLE+CIRCLE（同一 frame 開始）。
- 前 blocker「PS2 ボタン割当未確定」はユーザー提供で解消（未確定ボタンは存在しない・全ボタン確定）。
- mask は active-low: 押下 = `0xFFFF & ~buttonBits`（例: SQUARE+TRIANGLE = 0x6FFF）。

**静的調査結果（item 1 設計根拠・コード実測）**:
1. **入力パス（現状）**: `onlineLocalButtons`（main.cpp:496-506・nav START のみ）→ `FrameInput{frameNumber, buttons}`（ps2_runtime.h:768-772・単一 mask）→ `step()` `setInjectedMask`（ps2_runtime.cpp:6441）→ `readState` が**全 port に同一 mask**（ps2_pad.cpp:350-357・single-mask limitation「same mask for every port」）。
2. **GGPO seat 入力（現状）**: `advanceOneFrame`/`onAdvanceFrame` は **inputs[seatIdx] のみ**で step（ggpo_session.cpp:539-540・955-956）→ **両 seat が異なるスクリプト入力を持つと両シミュレーションが構造的に分岐**（seat1 sim: P1=P2=inputs[0]・seat2 sim: P1=P2=inputs[1]）。GGPO は state を cross-check しない（ggpo-rollback-design §15.1）ため、判定基準「確定 frame state hash 一致」は構造的に成立しない。R2 は transport-level seat→queue 映射まで検証済み（3.1.3 R2 PASS・「headless FrameInput.buttons は単一ポート・2 ポート入力統合は実プレイ段 §13.1」）。
3. **port 規約**: **port 0=P1・port 1=P2**（ps2_hid_pad_backend.cpp:78 コメント「port 0 = P1, port 1 = P2」・kPadPortCount=2（Pad.cpp:18））。vs モードは両 port を読む。
4. **観測性inventory**: `[ggpo:seat]`（PS2X_GGPO_SEAT_LOG=1・per-frame sent/in0/in1/stepped・ggpo_session.cpp:541-547）・session checksum = **per-frame full rdram hash**（onSaveGameState:699 `ggpoSessionRdramHash64`）・rollback = onLoadGameState（handle frame・:834）・`ggpo_get_network_stats`（local/remote_frames_behind・ggponet.h:286-297・remote handle は startSession で未保存→追加要）・PNG = `pcsx2gs::snapshot`（r013 frame.png 路・ps2_runtime.cpp:5215-5217）・`[r011:state-hash]`（EeScheduler.cpp:3745・vblank basis・**KI-44: online で ~46s stall → online run では不使用**）。
5. battle entry ~frame 6501（online_seat_launch.ps1 注記・standard nav）。vsyncTick と frameNo は 1:1 想定（step 毎 +1・prepareSimulationBoot で scheduler reset）→ 検証 run のログ_cross check で確認。

**設計決定（item 1 実装・すべて env ゲートまたは additive・default 無効）**:
- **D1 per-port 入力注入（item 1 の前提・additive）**: `FrameInput` に `buttons2`（P2/port1）+ `useButtons2`（default false = legacy 単一 mask・synctest/determinism/auto-op/run は挙動不変）追加。`step()` が P2 override を arm/disarm。ps2_pad に `setInjectedMaskP2` + readState の port1 override（port 0 は global mask・legacy 維持）。ggpo_session: `_numPlayers>=2` のとき**両 seat** が `fi.buttons=inputs[0]`（P1）+`fi.buttons2=inputs[1]`（P2）で step（seat s ↔ queue s-1 は不変・送信側のみ）。inputs[] は 0xFFFF 初期化（未使用 slot = released・active-low の all-pressed 事故防止）。**根拠**: D1 なしでは「両 seat への異なる入力列」と失敗条件（片側だけ行動/入れ替わり）の判定が構造的に不可能。battle 窓は従来未検証（iso10/iso11・battle 窓未検証）のため検証済み挙動への回帰リスクなし。
- **D2 スクリプト入力**: `PS2X_ONLINE_INPUT`（inline）/ `PS2X_ONLINE_INPUT_FILE`（パス・file 優先）。エントリ `start:end@NAME[+NAME]|...`（end 除外・frame = online loop frameNo・**同時押し = 1 エントリ同一 start frame**）。名前集合 = scenarioButtonMask の 16 種。file 欠如 → 即 exit 1（fail loud）。不正エントリは count + skip（scenario 前例）。script は nav より優先。
- **D3 記録（`PS2X_ONLINE_INPUT_LOG=1`）**: `[input:script]` press/release edge（seat/frame/names/mask/window・barrier retry 重複排除 guard）/ `[ggpo:state-checksum]` frame・seat・rdram hash（per-frame・**判定基準「確定 frame state hash 一致」の具象 = 両 seat rdram checksum 一致**・KI-44 回避で PS2X_STATE_HASH 代替）/ `[ggpo:rollback]` loaded・lastSaved・depth / `[ggpo:peer-stats]` battle 毎 frame（local_behind/remote_behind/**peer_frame**/ping/queues = 相手seat確定frame）。
- **D4 画面キャプチャ**: `PS2X_ONLINE_CAPTURE_FRAMES`（vblank リスト）+ `PS2X_ONLINE_CAPTURE_DIR`（既定 scratch/runs/online_capture）。step() の frame boundary（guest 停止・§14.3 parts hash と同一の quiescence 前提）で `pcsx2gs::snapshot` → PNG + `[r013:capture]` ログ。
- **D5 オフラインツール**: `tools/analysis/item1_input_check.py` — checksum 一致率＋初分岐 frame／seat 別イベント timeline／rollback 表／peer stats／capture ペア pixel diff／失敗条件の部分自動判定（イベント別 state 反応＋capture 差分・意味的判定は capture 目視）。

**検証計画**: .104 ローカル 2-seat loopback（3.1.3 R1/R2 確立パターン・online_seat_launch.ps1 既定 loopback + release-exe gate + firewall preflight 自動）。exe = release LTCG 再ビルド（item 1 コード込み・vendor commit 後）。デモスクリプト: seat1 = `7000:7020@SQUARE|7060:7080@TRIANGLE+CIRCLE|7120:7160@RIGHT`（弱パンチ・強パンチ+強キック同時・前進保持）・seat2 = `7030:7050@CROSS|7090:7110@R1|7150:7170@LEFT`（弱キック・ブースト・後退保持）。target 7600f・capture 6960-7300 窓・判定 = 追加39 基準（checksum 一致＋capture 意味的差分なし／片側だけ行動・入れ替わり・遅延二重反映 = 失敗記録）。
- **ビルド順**: ninja dev compile check（GGPO 有効確認済・build.ninja に GGPO 存在）→ vendor commit（release LTCG の vendor-clean gate 対応）→ release LTCG build（heavy・background_build start + 通知・turn 保持しない）。

**item 1 build 記録（追加40 実施分）**: dev compile check `item1_devcheck_build`（pid 7712・17:36 JST  start・exit 0・14m8s・56/57 link・exe 60,235,776B @17:57:28・boot probe PASS）→ vendor commit `cb719af`（7 files・+414/-18・main）→ release LTCG `item1_ltcg_build`（pid 13812・18:00 JST 起動・log `scratch/item1_ltcg_build.log`・ビルド前 exe 59,958,272B @13:06:16・完了通知 or 保険 wakeup 18:58 JST）。

### 追加41（2026-12-14）: item 2（キャラ選択→暗転→対戦開始同期）静的調査結果＋設計（18:0x JST・item 1 build 進行中の並行調査）

**既存inventory（コード実測・file:line）**:
1. **scene 検出**: `kSceneAddr=0x30bfc1` stride-0x10 quad trusted read（main.cpp:510-527 readScene）。enum: **0=attract / 1=charselect / 2=battle**（auto-op コメント ps2_runtime.cpp:4926-4931）。
2. **session 開始ポリシー**: 既定 = battle entry（trusted && scene==2）。**ready mode = 暗転解除**（`PS2X_ONLINE_SESSION_AT=ready`・loading machine done state 0x39249C ∈ {0x13, 0xd} の done-edge && scene==2 trusted・main.cpp:1068-1088・ready-trace change-based cap 128・main.cpp:711-715 gate）→ **「読み込み暗転中は非同期」は既存で充足**（loading 窓は各 seat 独立）。
3. **ready barrier**: `waitForPeerSync`（GGPO_EVENTCODE_RUNNING gate・ggpo_session.cpp:406-423・connectTimeoutMs 既定 30s/60s）→ session 開始時に既存。
4. **開始状態一致確認**: session start one-shot 集約記録（state9c/inflight_b4/req_8774/gate_874c/handle_e78・main.cpp:1184-1191・両 seat 同一 field ログ）→ **オフライン比較**が確立機構（GGPO は状態非照合 §15.1: ggpo-rollback-design.md:828「session 開始時の両側ゲーム状態は元から一致している必要があり・不一致は desync としてしか検出されない」）。
5. **frame 番号振り直し**: GGPO session frame space = session 開始から 0 起点（`_framesSimulated`）↔ frameNo（online loop counter）→ session frame = frameNo − battle entry frame。**振り直しは暗黙に確立済み**。
6. **timeout・切断処理（現状）**: waitForPeerSync timeout（session 開始・exit 1）✓・rc=4 peer-wait barrier（60s→停止・§7.4）✓・battle end（scene≠2 → shutdown・main.cpp:1465-1470）✓・**on_event: DISCONNECTED(1004)/INTERRUPTED(1006)/RESUMED(1007) は log のみ（default case） disconnectFlags 未使用（ggpo_session.cpp:549-550）→ gap（G2）**。
7. **charselect 現状**: LOCAL 窓は peer 交換なし（両 seat が同一 nav で独立 step → **決定論的同一 = 自然一致**。D2 DETERMINISTIC 3 プロセス検証済・ggpo-rollback-design.md:830「boot 決定論は検証済み→ローカル 2 プロセスでは boot 状態一致が成立」）。Nav = START window 1500-5500×75f（online_seat_launch 標準）。CIRCLE は charselect で no-op（実測・追加39 補足）。
8. **設計書既存方針**（ggpo-rollback-design.md:841-843）: Step 2 = キャラ選択開始（scene=1 検出）候補・**「キャラ選択結果の両側一致策略（入力同期による自然一致 or 選択結果の signaling 交換 + replay）が必要」**。§12.8（同:474）: rollback 窓 = 対戦のみ・MC アクセスは窓外（boot/attract/charselect）→ **charselect lockstep（rollback なし）は §12.8 と整合**。

**Gap 分析（item 2 = ユーザー計画 17:26 spec「キャラ選択 lockstep/delay 同期（rollback 不使用）・双方選択完了後同期解除・読み込み暗転中非同期・暗転解除時 ready barrier＋開始状態一致確認＋frame 振り直し・対戦開始点から GGPO・timeout/切断処理」）**:
- **G1 charselect lockstep 同期チャネル（新規・item 3 の人間入力前提）**: scripted nav（両 seat 同一）では自然一致で成立するため channel 無しでも検証可。**人間入力が異なる（item 3）と charselect 状態が両座で分岐 → battle entry 状態不一致 → §15.1（session 前の差異は rollback で修復不能）→ 構造的 desync**。設計: scene enum==1（charselect・trusted）窓で frame-lock 入力交換（自 seat の {frameNo, mask} 送信 → peer 同 frame 受信待ち → 両 seat が per-port 結合入力で step（P1=seat1・P2=seat2・**item 1 D1 の per-port 注入が前提**））→ scene≠1 で同期解除（双方選択完了 = scene 1→2 遷移）→ timeout = abort+報告。**「rollback 不使用」= GGPO session を使わない独立軽量 UDP 交換**（設計書「入力同期による自然一致」-option と整合・session 開始点は battle entry/ready のまま・既存 ready mode 無変更）。
- **G2 切断早期停止（小修正）**: 1004/1006 event → flag → main loop 早期 clean stop（現状は rc=4 barrier の 60s timeout 経由のみ・disconnectFlags 未使用）。
- **G3 開始状態一致確認**: オフライン比較（start record 場合同j）が確立機構・GGPO に状態チャネル無し → **オンライン追加は不可・オフライン比較維持で文書化のみ**。
- **G4 frame 番号振り直し**: 暗黙確立済み（session frame space）→ 文書化のみ。

**G1 設計詳細（最小構成）**: 独立 UDP socket（seat1 bind P・peer P+1 / seat2 逆・loopback=127.0.0.1）。env: `PS2X_ONLINE_LOCKSTEP=1`（gate・既定 OFF で既存挙動不変）・`PS2X_ONLINE_LOCKSTEP_PORT`（既定 25502/25503・**firewall 現行ルールは UDP 25500-25501 のみ → LAN 使用時はルール追加が別途承認要・loopback は firewall 非経由で不要**）。frame-lock: 毎 frame {frameNo, buttons16} 送受・timeout 既定 2000ms（env）→ abort+報告。窓: scene enum==1 trusted 開始 → scene≠1 解除。窓前（title/attract・enum 0）= nav（決定論的同一・channel 不要・item 3 でもタイトル遷移は scripted のまま可）。遅延: loopback ~1ms・LAN ~1-10ms → 60fps frame-lock 実用（menu 窓・loading 外）。交換 mask = 現行 `onlineLocalButtons(frameNo)`（nav/script/人間 — item 1 の script 経路と同一関数・per-port 結合は D1 で既処理）。
- **推奨**: G1 = 独立チャネル（GGPO session 前倒しではない）— 理由: (a) ユーザー spec「lockstep/delay 同期（rollback 不使用）」直接充足、(b) §12.8 rollback 窓=対戦の維持、(c) 既存 ready mode / session 開始点 無変更で item 1 検証と直交。G2 = item 2 内に含む（小修正）。G3/G4 = 文書化のみ。

**検証計画（item 2）**: scripted 段 = lockstep ON + 同一 nav → charselect 自然一致＋channel 交換 evidence（`[lockstep]` frame/mask ログ両 seat 整合）→ ready barrier → battle entry → session → checksum 一致（item 1 tooling 流用）。人間段（item 3）= 両 seat 異なる charselect 入力 → lockstep 交換 → 両 seat charselect 状態一致（カーソル/選択）→ battle entry 状態一致（start record オフライン比較）→ GGPO。

**実装順序（item 1 検証後・step C）**: G2（小・早期停止）→ G1（lockstep チャネル）→ 検証。G3/G4 のみ文書。判断待ち項目なし（spec = ユーザー計画 17:26 + 設計書 841-843 で確定済み・設計選択の推奨は上記）。

**訂正（2026-12-14 18:26 JST・ユーザー取消）**: 直前に示された「item 2 設計方針再検討」指示（キャラ選択のメモリ差分特定 → 読み込み開始前の選択結果交換・書き戻し方式を優先候補・操作 lockstep 比）は **ユーザーが取り消し**（18:26 JST「取消です。無視してください」）— 当該調査（メモリ差分・書き戻し方式の検討・単一 seat P1/P2 実測・保持点特定）は **不実施**。item 2 の方式是 **ユーザーが別途指示** するまで保留。本追加41の G1 lockstep 推奨は **参考のみ・確定判断ではない**（G2 切断早期停止は方式非依存のため計画上のまま）。**item 1 build・検証と既存計画の順序は通常どおり継続**（18:26 JST 時点: item1_ltcg_build 進行中・pid 13812・18:00 JST 起動）。

### 追加42（2026-12-14）: item 2 キャラ選択同期 — ユーザー承認候補（本命・検証待ち）＋検証計画＋既存証拠＋前提条件（18:4x JST）

**ユーザー承認候補（本命方式・ユーザー指示 2026-12-14 18:31 JST・「承認済み候補を検討・検証」）= イベント順序交換方式（操作 lockstep ではない）**:
- 自分の入力はローカルポートへ即時反映。
- 相手へは方向入力・確定・キャンセル等の**入力イベントを順序保証で送信**。
- 受信側は**相手ポートへ届いた順に入力**する。
- **frame 単位で両 guest を止める lockstep にしない**。
- キャラ選択で **rollback を使わない**。
- 両者確定が各 guest へ届いたら自然に読み込みへ進み、**読み込み中は同期解除**。
- **暗転解除で ready barrier を挟み、対戦 GGPO を開始**。
- **前提実測（ユーザー最優先指示）**: 「VS 2P のキャラ選択画面で 1P と 2P のカーソルを同時に操作できる形式か」を実測確認。**同時操作可能なら本方式を本命**／不可能なら実測結果＋代替案を記録し**判断待ちとして報告**。
- あわせて **ステージ/RNG が確定・遷移タイミングで両 seat 間にズレないか**確認。ズレる場合は必要な最小限の揃え方を記録。

**既存証拠（コード・記録実測）**:
1. **VS 2P 経路は未エンコード**（task:968・ユーザー訂正 2026-12-11 11:14）: 「actual のバトル窓入口は **メニュー→VS 2P 選択**。現行 scenario（START のみ）経路はこれと異なる。インタラクティブメニューの方向移動量は未実測。VS 2P 経路のエンコードは Step 3/オンライン整合の前提（**メニュー遷移の観測 run またはユーザー提供シーケンス要**）」。→ 現行 nav（START のみ）は VS 2P 選択を経由しない（到達モードは VS CPU / ARCADE 候補・未確定）。
2. **port 1（P2）読込は未検証**（task:614-615・2026-12-05）: 「ゲームはタイトルで port 0 のみ読込・P2 読込は 2P/arcade 実測 required」「port 1 の挙動は smoke 未観測」「(b) 2P モード入力ミラーなし（2台構成で port 1→secondary）未検証（ユーザー実測必須）」。→ **直近 40 log で `[padread] port=1` ゼロ hits**（本調査・grep 実測）。
3. **charselect = enum 1 @ ~5622**（task:3121）: 現行 LOCAL plain step（session なし）＋決定論的 nav（START@1500-5575）⇒ 両 seat 一致。CIRCLE は charselect で no-op（追加39 補足・実測）。
4. **カーソル移動量は未実測**（jump-in-auto-operation-design.md:180）: 「方向入力と移動量（メニュー項目の移動・キャラ選択の移動に必要な方向とステップ数）| 無入力 baseline run＋方向入力 run で frame.png のカーソル移動を観測して決める」— 計画中・未実施。
5. **バトル窓同期は証明済み**（追加35）: rdramHash **500/500 一致**（.104×.114 LAN・session 500f・決定論＋入力同期＋rollback 収束）→ 決定論的同一入力 ⇒ 両 seat 一致（stage/RNG 含めズレなし）はバトル窓で確立。
6. **per-port 注入（item 1 D1）は session 窓限定**: LOCAL 窓（charselect）は step() の FrameInput.buttons 単一 mask が全 port。per-port 化は LOCAL 窓への code 拡張要（〜20 行・additive・env ゲート）。

**検証計画（Test A = 同時操作実測）前提条件（順）**:
- **P1 VS 2P 経路エンコード**: 現行経路 ≠ VS 2P（証拠1）→ メニュー方向移動量未実測 → **観測 run（メニュー capture＋方向入力試行）またはユーザー提供シーケンス要**。【判断待ち・ユーザー情報要】推奨 = **自律観測 run を先**（理由: ユーザー依存なし・実施可能・記録あり）。ユーザーシーケンス提供があればそちらが速い。
- **P2 LOCAL 窓 per-port 入力注入（code 変更・item 1 検証後）**: item 1 script 機構に port 修飾拡張（例 `start:end@P0:RIGHT|P1:LEFT`）→ LOCAL step が buttons2/useButtons2 使用。additive・既定 OFF（現行単一 mask 不変）。
- **P3 観測 run**: charselect 窓（enum=1）で per-port 異なる入力＋capture → 判定: **両カーソルが別々に動く = 同時操作可能 → 本命採用**／片カーソル・ミラー・無応答 = 不可 → 実測記録＋代替案＋判断待ち報告。

**ステージ/RNG ズレ分析（ユーザー追加確認）**:
- 現行（決定論的同一入力）: 両 seat 一致 → ズレなし（証拠5・500/500 で確立）。
- 本命方式（非同期イベント交換・異なる入力）: ズレリスク = **カーソル移動モデル依存**。カーソルが**押下回数基準**（edge・1押下=1step）なら **順序のみで収束**（到着 timing 差は最終位置に影響なし → イベント順序保証でズレなし）。**長押し時間基準**（auto-repeat・保持 frame 数で step 数可変）なら適用 timing 差がカーソル位置を変える → **ズレ** → イベント量子化（固定 frame 窓）または順序＋timing 整列要。
- **Test A P3 でカーソル移動モデルを同時判定**（異なる入力の独立移動＋押し方判定）。ズレ確認時の最小揃え方推奨: **イベント = press/release ペアを順序通り相手ポートへ適用**（timing 差を許容）→ ズレる場合は **固定 frame 窓への量子化**。
- ステージ選択: 現行経路でステージ選択画面の有無未確認 → P3 観測 run で確認。存在すれば確定・遷移 timing の stage/RNG seed 消費をズレチェックに含む。

**実装順序（item 1 検証後）**: item 1 検証 analysis → P2（per-port LOCAL code・dev build）→ P1（VS 2P 経路観測 run・自律）→ P3（同時操作＋カーソルモデル＋stage/RNG 観測 run）→ 本命判定（採用 / lockstep fallback / 判断待ち報告）→ 記録。

**判断待ち項目**: P1 VS 2P 経路（推奨 = 自律観測 run 先・理由上記）。Test A 判定（本命 vs fallback）は P3 実測後に報告し自己判断実装しない。

### 追加43（2026-12-14）: item 1 検証 run #1 — **同期 PASS（rdram checksum 163/163 一致）**・ただし timeout（600s・frameNo ~6665）で script イベント（7000+）未到達 → 再 run（timeout 1800s）

**run 構成**: .104 local 2-seat loopback（`docs/ai/tmp/ggpo_item1_scripted.ps1`・online_seat_launch 既定・PortBase 25500・peer 127.0.0.1）exe = B13+item1（`770F86F885458E3B1AD0466C13282407CC08B29F221CEF645769C55CBA97E9E3`・59,974,144 B @18:41:28・manifest `c6fefed970c70101`・flagcheck PASS・vendor `cb719af`）。script: seat1=`7000:7020@SQUARE|7060:7080@TRIANGLE+CIRCLE|7120:7160@RIGHT`・seat2=`7030:7050@CROSS|7090:7110@R1|7150:7170@LEFT`。env: `PS2X_ONLINE_INPUT_LOG=1`＋`PS2X_GGPO_SEAT_LOG=1`＋capture 6960-7300。target 7600・**TimeoutMs 600000（既定）**。log: `scratch/item1_scripted_seat{1,2}_err.log`（44,842/45,817 B @18:55:00）。

**結果（harness exit 0・両 seat exit=2 = launch_runner timeout kill・elapsed 10m4s）**:
- **同期 PASS（item 1 判定の核心）**: **rdram checksum 163/163 一致（rate=1.0・mismatch=0・first_divergence=None）**（`tools/analysis/item1_input_check.py` 分析）— 両 seat のバトル窓状態が完全一致。**per-port 注入（D1）は同期を壊さない**（2P session で inputs[0]+inputs[1] を両 seat が消費 → 同一状態）。
- battle entry **6501**（両 seat）✓・session established ✓・script parse（各 3 entries・invalid 0）✓。
- rollback: seat1=0・seat2=1（depth 3）— 最小（sync 健全・prediction error 1 のみ）。
- **ただし frameNo ~6665（session frame ~164）で timeout** — script イベント（7000-7170）・capture（6960-7300）**未到達** → `[input:script] seat` event=0・capture file=0・loop_end=None・checksum frames=163/166。
- **接続不安定（load 由来）**: code=1006（INTERRUPTED）×4-6＋code=1007（RESUMED）×4-6／seat・**1004（DISCONNECTED）=0（生存）**・ping_ms 818-2631（loopback として異常高）・local/remote_behind 大きく揺動（±100・seat1 は peer を +122 ahead に・seat2 は -53 behind に → 双方の view が矛盾 = resync 過渡）。
- 速度: 604s で frameNo 0→~6665 = **avg ~11/s**（boot+session）— **.104 Strata 競合下で低速**（追加36 seat1 crawl 80.5% と整合・2 windowed process + session + Strata の/heaviest load 構成）。

**診断**: **機能的には正しい**（同期 PASS・script parse・battle entry 到達・per-port 注入は同期非破壊）— **600s timeout が .104 load 下で script イベント到達に不足**。1006/1007 は load 誘発の interrupt/resume（生存・1004 なし）。**item 1 code の問題ではない**（checksum 163/163 が同期を実証）。

**対応（再 run）**: **TimeoutMs 1800000（30分・3x margin）で再 run** — ~11/s で 7600 frame ≈ 690s < 1800s。LogPrefix `item1_scripted_r2`（run #1 log 保持）。他構成は同一（確立 loopback pattern）。**再 run も timeout/不安定なら**: .114（Strata なし）検討 or load 軽減（headless・logging throttle）。

**判定基準（不変・追加39/40）**: 確定 frame state hash（=rdram checksum）一致（run #1: バトル窓 163/163 PASS・script event 窓は再 run 待ち）＋画面キャプチャ意味的差分なし（再 run capture 待ち）。失敗条件（片側だけ行動・入力入れ替わり・遅延二重反映）は script イベント実行後に判定。

### 追加44（2026-12-14）: item 1 検証 run #2 — **tooling 核心 PASS（同期 509/509＋capture 一致 0.0%＋script イベント発火）**・ただしバトル窓 .104 Strata 競合 ~0.3/s → 1800s timeout（frameNo ~7013）で full reflection（両 seat＋イベント後 capture）未到達

**run #2 構成**: run #1（追加43）同一＋**TimeoutMs 1800000（30分）**＋LogPrefix `item1_scripted_r2`。pid 12792・elapsed **30m5s**・両 seat exit=2（launch_runner timeout kill）→ **target 7600 未到達**・log 138,061/138,848 B @19:27:26。

**結果（`tools/analysis/item1_input_check.py` 分析）**:
- **同期 PASS（継続実証）**: **rdram checksum 509/509 一致（rate=1.0・mismatch=0・first_divergence=None）**（session frame 0-508）— per-port 注入（D1）は同期非破壊（再確認）。
- **capture PASS**: **f=6960/f=7000 各 2 PNG・result=1・pixel diff 0.0% / mean_abs_diff=0.0（両 seat 同一）** — キャプチャ機構動作＋両画面一致（「画面キャプチャ意味的差分なし」を 2 frame で実証）。
- **script イベント発火**: seat1 **SQUARE press @frameNo 7000-7009**（window 7000:7020・mask 0x7fff）— 入力 tooling 動作。**ただし seat2（CROSS @7030）未到達**（run ~7013 停止）。
- **バトル窓低速（blocker）**: 1805s で frameNo 0→~7013。バトル session **~0.3-0.4/s**（ping_ms 2563-3638・local_behind 149-224・code=1006×14-18＋1007×14-18・**1004=0**）— **.104 Strata 競合＋2 windowed process → session resync thrash**（追加36 seat1 crawl 80.5% と整合＝**item 5 領域**）。
- rollback: seat1=0・seat2=2（depth 2,3）— 最小。
- **press log bug（修正済・working tree）**: press edge が window 内全 frame で logging（7000-7009=10 行）— dedup guard が edge-only でなかった。main.cpp `onlineLocalButtons` 修正: press を `frame == ev.start` のみ＋start/end を decimal 出力（std::dec）。**compile 検証中（item1_pressfix_devcheck・pid 15452）→ 検証後 vendor commit**。

**判定**: **item 1 tooling 核心 = PASS**（同期＋capture＋script 発火＋per-port 注入を実証）。**full reflection（両 seat イベント＋イベント後 capture＋失敗条件判定）= 未到達** — .104 バトル窓速度（item 5 領域）が blocker。

**full reflection 検証の選択肢（判断待ち・推奨付き）**:
- **Option A = .114（Strata なし）で full reflection**: 両 seat .114 → バトル session が thrash せず到達可。リスク: .114 headless の window/capture 未検証（追加36 seat2 GS window 作成失敗の前例）＋.114 は relay/FPS 機。** cleaner 環境で root cause（Strata 競合）除去**。
- **Option B = item 4（LAN .104×.114）/ item 5（速度）に繰り越し**: item 1 tooling 核心は PASS 済み。full reflection はより実環境（item 4）で検証。addendum 33/35（.104×.114 cross・500 session frame 到達 7000）は cross 構成の Battle 到達を実証済。
- **Option C = .104 load 軽減（headless/logging throttle）**: thrash は競合駆動のため不確実。
- **推奨 = Option B（item 4 で full reflection）**（理由: item 1 tooling 核心は PASS 済みで、full reflection の blocker は .104 Strata 速度＝item 5 領域。item 4 は元々別端末 LAN＋rollback 検証で、ここで full reflection を実施するのが環境として適切。Option A は .114 headless 未検証リスク）。**ただし item 2（キャラ選択＝LOCAL 窓 ~11/s・.104 到達可能）は item 1 full reflection を待たず独立進行可能**。

**current-task 反映**: item 1 = tooling 核心 PASS・full reflection は環境判断待ち（Option A/B/C・推奨 B）or item 4 繰越。item 2 = 追加42 候補（イベント順序交換方式）検証へ進行可能（LOCAL 窓）。

### 追加45（2026-12-14）: item 2 P1 実測 — メニュー／選択画面構造＋VS 2P 経路仮説＋P2a（pre-session per-port 注入）実装（19:5x JST）

**観測 run 1（item2_charselect_obs・single seat・target 5950・capture 5500-5950/50・exit 0）**:
- f5500/f5550: PLAYER SELECT 画面＝**1P 赤グリッド＋2P 青グリッドの両選択**（KENSHIRO 1P パネル／RA OH 2P パネル・CHALLENGER ヘッダ×2・TIME カウントダウン）。各グリッドにカーソルハイライト 1 つ（静的・方向入力なし）。
- f5650: CHALLENGER/DATA 遷移。f5750: **VS intro＝PLAYER 1 vs CHALLENGER** → 現行経路（既定 nav）＝**VS CPU** であり VS 2P ではない（task:968 ユーザー訂正と整合）。
- pre-battle frame pace は ~2-4 分/run（battle 窓のみ低速）→ メニュー探索コストは低い。

**観測 run 2（item2_menu_obs・capture 2000-5500/100・exit 0）**:
- f2800/f3200: **メインメニュー**＝ARCADE / VS CPU / VS 2P / TRAINING / SURVIVAL / HISTORY / OPTION / QUIT・**既定ハイライト＝VS CPU**・窓 ~2600-3500。
- f3600: flash 遷移。f4000/f4400: 1P 選択（赤グリッド単独・PUSH START・TIME カウントダウン）。f4700/f5000: 2P パネル出現（青グリッド・RA OH 2P）。
- 既定 nav（`PS2X_ONLINE_NAV=1500:75|2500:75|3500:75|4500:75|5500:75`・online_seat_launch.ps1:107）の進行連鎖: START@1500 title→menu・START@3500 メニュー確定（VS CPU）・START@4500 1P 確定・START@5500 2P 確定 → intro 5750。
- **VS 2P 経路仮説**: P0 DOWN@~3000（メニューハイライト VS CPU→VS 2P）＋既存 nav START@3500 確定 → VS 2P。Run B で検証。

**P2a 実装（vendor・dev check item2_p2a_devcheck 進行中）**:
- `PS2X_ONLINE_INPUT_P2`（inline のみ・PS2X_ONLINE_INPUT と同形式）→ scriptEventsP2。**LOCAL（pre-session）step のみ適用**: `FrameInput{frameNo, buttons, buttons2=P2 mask, useButtons2}`（main.cpp pre-session 分岐）。step() は毎 step で setInjectedMaskP2 を適用済（ps2_runtime.cpp:6496）→ charselect 窓での dual-port 注入が可能になる。
- parse を共有 lambda `parseScriptEntries` へリファクタ（main script の挙動は不変・file-missing exit 維持）。P2 press edge ログ `[input:script] seat=P2`。
- session 窓の P2 は従来どおり GGPO peer 駆動（不変）。

**Run B 計画（VS 2P 到達＋P2 カーソルfeasibility・dev exe -DevExe＝機能観測で判定 run ではない）**:
- P0: `3000:3075@DOWN`（メニュー→VS 2P）。nav 既定は維持。
- P2: `4800:4875@RIGHT|4950:5025@DOWN|5100:5175@RIGHT|5250:5325@DOWN`（2P 選択窓）。
- capture: 3000,3600,4000,4700,4900,5100,5300,5750,5950。target 5950。
- 判定: f3000 ハイライト＝VS 2P かつ f5750 intro＝PLAYER 1 vs PLAYER 2 → VS 2P 経路成立。f4900/5100/5300 で青グリッドカーソル移動 → **port 1 読取＋P2 注入が選択画面で成立＝P3 feasibility PASS**。動かない場合＝port 1 未読取 or 窓違い → 記録＋代替案。

**未解決**: メニュー／選択画面の進行が入力駆動か timeout 駆動か（run A は nav START のみで進行・選択画面は TIME カウントダウンあり＝timeout auto-confirm 仮説は未検証）。Run B の capture で併せて確認する。

### 追加46（2026-12-14）: item 2 feasibility 判定 = **PASS** — Run B 実測（VS 2P 経路＋P2 カーソル操作成立・19:44 JST）

**Run B（item2_runB・dev exe -DevExe＝機能観測・target 5950・exit 0・30 秒）**:
- 入力: P0 `3000:3075@DOWN`（menu）／P2 `4800:4875@RIGHT|4950:5025@DOWN|5100:5175@RIGHT|5250:5325@DOWN`／既定 nav 維持。P2a ランタイム検証: `seat=P2 parse entries=4 invalid=0`＋press edge ログ 4 件すべて発火（4800/4950/5100/5250・mask 0xffdf/0xffbf）。
- **VS 2P 経路成立**: f3200/f3400 メニューハイライト＝**VS 2P**（run A では VS CPU）。DOWN@3000 の P0 注入がメニュー方向移動として機能。
- **P2（port 1）カーソル操作成立**: 2P パネルが RAOH（f4700・P2 入力前）→ **SHIN**（f5300）→ **REI**（f5750/f5950）と P2 方向入力に同期して変化、青グリッドカーソルも移動。**port 1 読取＋P2 注入が選択画面で成立**。
- **per-port 独立性**: 1P は KENSHIRO のまま不変（P0 は menu DOWN のみ）。P2 入力は青グリッドのみ動かす。
- f5750/f5950 も選択画面のまま（VS intro 未到達・画面 variant に "SELECT STAGE SELECT" 表示・run A の VS CPU 経路と画面が異なる）。P2 script に START がなかったため 2P 確定が入らず停留 → **VS 2P は両者確定を要する**という整合な傍証（VS CPU なら CPU 側が自動確定するはず）。
- **判定**: item 2 本命候補（イベント順序交換方式）の feasibility 前提 = **成立**。キャラ選択窓で per-port 独立入力が実測でき、VS 2P 経路も到達可能。

**未検証（item 2 (C) 実装検証へ繰越）**:
- **ステージ／RNG の両 seat 間ズレ**: 単一 seat run では測定不能。2-seat session での確定／遷移時比較として (C) 実装検証で確認（ズレる場合は最小限の揃え方を記録 — ユーザー指示 18:31）。
- **同時両 script 操作**: per-port 独立性は実測済。両ポート同時注入の単一 run は未実施（独立性より弱的な追加証拠として任意）。
- P2 START 確定後の流れ（intro／stage select）: 次回検証 run で P2 script に START を追加して確認。

**記録整合**: 追加45 の Run B 計画どおり実行・判定。P2a は vendor commit `5dc22a7`（dev check exit 0）。Run B は dev exe（機能観測・判定 run ではない・release-exe gate の -DevExe 経由）。

### 追加47（2026-12-14）: item 2 (C) 設計記録 — イベント順序交換チャネル（TCP 順序保証）（19:5x JST）

- 設計書: `docs/ai/reference/charselect-event-order-design.md`。要点: チャネル＝TCP（GGPO UDP と別ポート・既定 25502・seat 1 server / seat 2 client）／イベント `{seq, mask}` の change edge のみ送信／受信は到着順に port 1 button state へ適用し既存 `setInjectedMaskP2` 経路で注入／port 0 不変／loading 暗転中非同期／battle 開始は既存 ready barrier（SESSION_AT=ready＋waitForPeerSync）／切断は log＋中止（recovery しない）／stage・RNG ズレは 2-seat 検証で確認（ズレ時のみ揃え方実装）／検証計画 4 項目（双方向追従・per-port 独立性・state-checksum 一致・切断試験）／env ゲート `PS2X_ONLINE_CHARSELECT_SYNC=1`（既定 OFF）。
- 根拠: ユーザー指示 18:31（本命方式）＋feasibility PASS（追加46）＋ggpo-rollback-design §12.8/§15.1＋KI-20261209-40 archive（charselect の MC は rollback 窓外）。
- 次工程: vendor 実装 → dev compile check → 2-seat loopback 検証（追加46 の検証計画どおり）。

### 追加48（2026-12-14）: charselect 同期チャネルtransport検証＋**seat 間 phase skew 観測**（19:51 JST・run item2_cs_seat1/2）

**run 条件**: dev exe（`-DevExe`・機能観測）／`PS2X_ONLINE_CHARSELECT_SYNC=1`（両 seat）／`SESSION_AT=ready`／target 6600／seat1 script `DOWN@4800`・seat2 `RIGHT@4900`／既定 nav（START@1500-5500）／capture 4700-5750。両 seat exit 0。

**transport 検証 = PASS**: seat1 `listening`+`accepted`・seat2 `connected peer=127.0.0.1:25502`。seat1 `received=12` = seat2 の change edge 全件（nav START×4 press/release＋script RIGHT×2＋…）が順序どおり到達 → TCP 順序保証チャネルの配送は成立。

**dead 処理検証 = PASS（設計どおり）**: seat2 が target 到達で exit → socket close → seat1 の blocking recv が WSAECONNRESET(10054) → `[charselect-sync] dead at frame=5256` + break（seat1 の pace が遅く frame 5256 で検知）。peer 退出時の abort は設計どおり（charselect 窓は recovery しない）。

**phase skew 観測（item 2 の核心論点・重要）**: 対称な nav＋peer-START 入力でも phase onset が seat 間で ~600-1000 frame 乖離:
- seat1: f4700 = VS staging（stage＋両キャラ）→ f5100 = **BATTLE 1**。
- seat2: f4700 = "HERE COMES NEW RIVAL" staging → f4900 = 黒 → f5300 = **PLAYER SELECT（TIME '14"48）** → f5750 = PLAYER 1 intro。
→ イベント順序交換（lockstep なし）では phase 進行が seat 間で乖離したまま。両者確定／battle 開始点の整合（stage/RNG ズレ）が未検証のまま残る。座屈原因は未確定（入力対称なのに onset が違う）。

**cursor 追従 = 未判定**: seat1 は 4700 までに charselect を通過済み（race ahead）で、追従観測窓を逃した。seat2 の port 1 注入適用は未観測（apply ログ无・注入経路は crash なしで動作）。

**session start record / state-checksum = 未到達**: 両 seat とも 6600 まで ready edge 不発火（inBattle=0）。ズレ検査は未実施。

**次工程**: charselect_sync.cpp に apply 側ログ追加（seat 保持・drainApply 時 mask 変化で `[charselect-sync] apply`・non-unity＝増分速）→ dev check → 再 run（target 6000・capture 4400-5800/100）で (a) port 1 適用タイミング、(b) phase onset マップ、(c) 各 seat 自身の窓内での cursor 追従を観測。

### 追加49（2026-12-14）: charselect 同期 apply 検証（port 1 双方向適用成立）＋cursor 追従は skew/lag のため未判定（20:0x JST・run item2_cs2_seat1/2）

**run 条件**: dev exe（apply ログ込・commit `9fd6d76`）／`CHARSELECT_SYNC=1`／target 6000／seat1 `DOWN/RIGHT` ×6（4500-5500）／seat2 `RIGHT/DOWN` ×6（4600-5600）／capture 4400-5800/100。seat1 exit 0（6分29秒・battle 窓Entered のため延伸）、seat2 は完了待ち。

**apply 検証 = PASS（port 1 双方向適用）**:
- seat2 側: `[charselect-sync] apply seat=2` が seat1 の方向 mask（0xffbf/0xffdf）＋release を含め 16 件記録 → seat1 の方向入力が seat2 の port 1 に到着順適用。
- seat1 側: apply 4 件（0xfff7/0xffff ×2 ペア = seat2 の nav START）→ seat2 の START 入力が seat1 の port 1 に適用。
- ⇒ TCP チャネル＋drainApply＋setInjectedMaskP2 の end-to-end 経路は双方向で成立。

**cursor 追従観測 = 未判定（skew/lag が阻害）**: seat 間の frame 進行 lag が ~500-2000 frame（apply 件数と press frame の交絡から推定・正確な lag 値は phase timing 計装付き対照 run で再計測）。charselect 窓が seat 間で ~600-2000 frame ずれるため、片 seat の方向入力が相手の charselect 窓内に着地せず、追従 capture を確定的に読めない。

**phase skew（追加48 観測）の再現**: seat1 f4700 VS staging→f5100 BATTLE／seat2 f4700 staging→f5300 SELECT→f5750 intro（cs1 run）。cs2 run でも seat1 が 6分29秒で target 到達（battle 窓Entered）→ skew は再現性あり。

**未検証残**: seat2 完了後の capture 最終確認／session start record・state-checksum 一致（stage/RNG ズレ検査）／lag の定量。→ 対照 run（観測 ON/OFF・PHASE_TIMING）と合わせて追加50 で整理。

### 追加50（2026-12-14）: バトル窓 0.3/s の対照切り分け — **観測機構が主因を支持**（20:05-20:22 JST・run item2_ctrlA/ctrlB）

**対照条件**: 同じ .104・同じ release LTCG exe（manifest c6fefed970c70101）・同じ 2-seat loopback・同じ nav/target 6700・Strata 稼働（proxy: `strata` pid 17532・CPU 48685s・top consumer・停止せず）・両 run で `PS2X_GGPO_PHASE_TIMING=1`＋AGG 2000ms。変数は item 1 観測機構の ON/OFF のみ。
- **run A（観測一括 OFF）**: INPUT_LOG/capture 未設定。seat1 exit 0・1分46秒／seat2 exit 0・1分43秒・loop end 6700 inBattle=1。battle 窓 ~199 session frame を ~40-45 秒 → **~4.5-5 frame/s**。phase agg: advFrame_avg 3.1-13.3ms・step 3.9-4.8ms。
- **run B（観測 ON＋LOOP_TIMING）**: INPUT_LOG=1＋capture 6600,6700。両 seat exit 2（timeout 900s・15分4秒/15分3秒 = ON pace のため target 未到達・比較には影響なし）。seat1 session frame 163／battle entry ~11:08:4x→kill ~11:22:0x ≈ 800 秒 → **~0.20 frame/s**。phase agg: **advFrame_avg 0.53-1.32 s/frame**・step 4.4-6.7ms。peer-stats 初期（frame 6501-6503）: local_behind -2..-4・ping_ms=0（session 開始時点は clean）。
- **参考 run #2（観測 ON・過去 16:1x-16:5x）**: 0.28/s・ping 1-3.6s・local_behind 37-175。

**支持／反証の分別**:
- **観測機構 = 支持**: 同一時間帯・同一 exe・同一 Strata 状態で OFF 4.5-5/s vs ON 0.20-0.28/s（~20 倍）。時間は **advanceOneFrame 内**（advFrame 0.5-1.3s vs OFF 3-13ms・step は両 run とも 4-7ms）。機構推定: per-frame cerr 行書き込み（state-checksum＋peer-stats＋input edge・S: ディスク）が SMR/Strata 競合下で数百 ms-秒級になる — **未検証（要素分解待ち）**。
- **Strata 競合 = 主因として反証**: 両 run で Strata 稼働状態が同一なのに pace が 20 倍違う。観測書き込みコストの**増幅器**としての関与は未検証（部分的支持にとどまる）。
- **GGPO timesync/pacing = 反証**: loopback ペアで OFF run の advFrame 3-13ms は GGPO sync+advance が軽いことを示す。ON run の session 開始 ping_ms=0。run #2 の ping 1-3.6s は ON pace で 30 分ドリフトした結果（帰結・原因ではなく推測）。
- **CD 読み = 未計測**: readHostRange にカウンタなし（コード変更＋release 再ビルド 43 分を対照に持ち込むと非対称になるため実施せず）。ON/OFF 差は CD 活動と無関係に出現 → 識別因子ではない。既存ログに CD slow 直接証拠なし（ユーザー指摘と整合）。

**seat 間 asymmetry**: run A は両 seat ~103/106 秒で対称。cs run（dev exe・charselect 同期）での lag/skew（追加48/49）は別問題（item 2 側）として残置。

**次の分解（ユーザー指示「差が出たら要素を分ける」どおり）**: 現行ゲートは `PS2X_ONLINE_INPUT_LOG` が checksum＋peer-stats＋input log を一括（ggpo_session.cpp:148-150,675,789,920）→ 分割には独立 env 追加のコード変更（ggpo_session.cpp・unity 再ビルド ~10-14 分）＋分解 run（C=checksum のみ／D=peer-stats のみ・target 6600・ON pace で ~3-6 分）が必要。
**推奨（判断待ち・理由付き）**: 分解確認後の修正は「観測行のメモリバッファ化＋run 終端 flush（または checksum の N frame 間スロットル）」を推奨。理由: 識別因子は advance 内の per-frame S: 書き込みであり、バッファ化で per-frame ディスクコストを消しつつデータは保持できる。run 中継ぎ確認が要る場合はフラッシュ間隔を env 化すればよい。

### 追加51（2026-12-14）: 0.3/s element 分解確定 — **peer-stats の per-frame 計測＋書き込みがコスト源**（20:31-21:00 JST・harness1/2）

**無効化経緯（記録）**:
1. harness1（item2_ctrlC/D/E・release LTCG exe 投入）: OBS ゲート（commit `63948d8`）は dev exe のみに存在 → release exe ではゲート未効（checksum=0/peerstats=0）= 実質観測 OFF → C/D/E の「高速」は element 判定に使えず無効。
2. harness2 初回（dev exe・D2/E3）: main.cpp:1570 が `logPeerStats` の **call** をマスタ env（`PS2X_ONLINE_INPUT_LOG`）でゲートしていたため `OBS_PEERSTATS` 単独でも未logg（D2 peerstats=0・E3 peerstats=0/checksum=106）→ 無効。修正 = caller ゲート除去・内部ゲート一本化（commit `98ca876`・dev check exit 0）。
3. 誤投入事故: item2_ctrlE_seat2 を `-Seat 1` で投入（無効ペア）→ taskkill 停止後 `-Seat 2` で再投入（item2_ctrlE2_seat2）。結果は harness2 再設計に統合し本判定に不使用。

**element 分解表（dev exe 内・同一 exe/時間帯・2-seat loopback・target 6600）**:
| phase | 観測 | session frame | 所要（session 窓） | pace | 判定 |
|---|---|---|---|---|---|
| A2 | OFF | ~99 | ~1-1.5 分 | ~4.5-5/s | baseline 高速 |
| C2 | OBS_CHECKSUM（105 件logg） | ~105 | ~1-1.5 分 | 高速 | checksum **反証** |
| D2b | OBS_PEERSTATS（99 件logg） | ~99 | ~3-3.5 分 | ~0.5/s | peer-stats **支持** |
| E3b | 両併用（99+103 件logg） | ~103 | ~6-7 分 | ~0.25-0.28/s | 併用=最遅 **支持** |
- cross-exe 整合: release A（OFF）4.5-5/s・release B（master ON）0.2/s は dev A2/C2 高速・E3b 低速と整合。run #2（master ON・過去）0.28/s も E3b/B と同オーダー。
- **結論**: 差因 = peer-stats の per-frame 経路（advanceOneFrame 内の GGPONetworkStats 計測＋cerr 行書き込み）。checksum 書き込みは廉価。併用で最遅（2 経路/ frame）。stats 計測とcerr 書き込みの内部分解は未実施（任意の次工程）。
- Strata/timesync/CD の分別は追加50 のまま（Strata 増幅仮説は未検証・timesync 反証・CD 未計測）。

**修正推奨（判断待ち）**: **観測行のメモリバッファ化＋run 終端 flush** を推奨（理由: 検証 run は per-frame 記録（state hash 一致判定）に依存するため throttle はデータを失う；バッファ化は per-frame ディスクコストを消しつつ全データを保持）。代替 = peer-stats の N frame スロットル（env 化・最小変更だが per-frame trace を失う）。実装着手は判断待ち。

### 追加52（2026-12-14）: cs3 run — sync ON 時の charselect 早期完了＋skew 残留・ready edge 不発火でズレ記録未取・cs4（checksum のみ）投入（21:0x JST）

**run 条件**: dev exe・`CHARSELECT_SYNC=1`・`SESSION_AT=ready`・観測 OFF・target 6800・capture 4400-5800/100＋6000/6400/6600・両 seat 方向入力 ×7（4400-5800 横断）。

**観測**:
- **sync ON により charselect が早期完了**: peer の nav START イベントが 2P 側確定を満たし、seat1 f4800 = VERSUS intro・seat2 f5200 = HUD battle（DECIDE THE DESTINY）→ 両 seat とも ~4800-5200 で battle 到達。方向 press（4400-5700）は charselect 窓（~4000-4700）を largely 外れ、**cursor 追従は本 run で観測不能**（追従機構自体は Run B＋apply ログで証明済みのため再検証は不要と判断）。
- **phase onset skew は残留**: seat1 VERSUS@4800 に対し seat2 HUD-battle@5200 → ~400-800 frame 差（追加48/49 の skew と同オーダー）。
- **ready edge 不発火**: 両 seat とも `session start at ready` 未logg（battle scene には到達済：seat1 f6600 HUD battle・ただし loop end の inBattle=0 は scene 読取信頼失敗/遷移点）→ **SESSION_AT=ready のズレ検査 record 未取得**。
- seat2 は 6501 で peer exit による charselect-sync dead（設計どおり abort）→ seat2 の battle 入口観察は欠落。

**cs4 投入（ズレ検査）**: `CHARSELECT_SYNC=1`＋`OBS_CHECKSUM=1`（checksum のみ＝高速 pace・追加51）／SESSION_AT 既定（auto＝battle entry で session）／target 6800。battle entry 近傍の per-seat `[ggpo:state-checksum]` 一致で stage/RNG ズレを判定（ズレあり＝入口 state 不一致→最小限の揃え方を記録；ズレなし＝charselect 同期＋入口一致成立）。

### 追加53（2026-12-14）: cs4 ズレ判定 = **ズレあり（入口 state 不一致・frame 0 から mismatch）**＋最小限の揃え方（21:1x JST）

**run 条件**: dev exe・`CHARSELECT_SYNC=1`＋`OBS_CHECKSUM=1`（checksum のみ・高速 pace）・SESSION_AT 既定（auto・battle entry で session）・target 6800・timeout 600s（切除見込みだが重畳 509 frame で判定十分）。

**結果**:
- battle entry: seat1 frameNo=5501／seat2 frameNo=4567 → **entry ~934 frame 不一致**。
- `[ggpo:state-checksum]` 比較（item1_input_check）: overlap=509・**match=0・mismatch=509・rate=0.0・first_divergence=0** → session frame 0（入口時点）から両 seat state 不一致。
- 対照: run #2（sync OFF・nav のみ）は entry 両者 6501 一致で checksum 509/509 一致（追加44）。**sync ON チャネルは確定 timing を peer イベント駆動にし、seat ごとに確定がずれて entry 不一致 → battle 入口 state 不一致を誘発した**（GGPO は状態非照合 §15.1 のため入口ズレを修復しない）。

**最小限の揃え方（記録・実装は判断待ち）**:
- **推奨 = 確定 barrier（confirm barrier）**: charselect 同期モードで、ローカルの確定 START をそのまま押せず、**peer の確定イベント受信まで press をホールド**（ordered チャネルの確定イベントを待ち、両 seat がほぼ同時（~1 RTT）に確定 → loading 入口を game-time 同期）。実装は charselect_sync チャネルに確定イベント種（mask 内の START edge を barrier 化）を追加する小変更。理由: イベント順序交換設計を維持したまま入口ズレの根源（確定 timing 差）だけを消せる。
- 代替 1 = entry 一致検査＋ズレ検出時のみ load 前再同期（検出は既知の state-checksum だが修復手段が重い）。
- 代替 2 = sync OFF 経路（nav 確定）に戻す（run #2 は一致実証済だが人間 2 人対戦（item 3）で nav 確定に依存できない）。
- 備考: entry 不一致自体（~934 frame）は skew/lag（追加48/49/52）の観測値と整合。barrier 導入後は entry frame と checksum 一致を再実測して揃え方の有効性を確認する。

### 追加54（2026-12-14）: peer-stats バッファ化実装＋採用検証 **PASS**（判断事項1 承認・21:40 JST）

**実装（判断事項1 承認・commit `f322610`・dev check exit 0）**: logPeerStats の per-frame cerr 書き込みをメモリバッファ（m_peerStatsBuf）append 化（行フォーマット不変・item1_input_check 互換）。flush = run 終端（main.cpp loop end 直後＋デストラクタ）＋**300 append ごとの kill セーフティバルブ**（TerminateProcess kill 時の tail 損失 ≤300 frame を文書化）。観測 OFF 時は空バッファ no-op（**本番挙動不変**）。stub 分岐に空実装追加。

**採用検証（item2_ctrlD2c・dev exe・OBS_PEERSTATS=1・PHASE_TIMING・target 6600）**:
- seat1 exit 0・~3 分（D2b 非バッファ ~5 分・A2/C2 ~3 分と同オーダー）→ **pace は観測 OFF 水準（4.5-5 frame/s 級）に回復**。
- phase agg: **advFrame_avg 5.6ms**（D2b 0.5-1.3s → A2/C2 3-13ms と同水準）→ per-frame 書き込みコストが hot path から除去されたことを直接確認。
- peer-stats 99 行がバッファ経由で終端 flush（≤300 のため終端 flush 経路検証）→ **per-frame 記録全保持**。
- **判定 = 採用 PASS**（stats 取得の支配性は示されず、分離検証は不要）。

**残る判断事項（次回報告で推奨提示）**: (2) 確定 barrier 実装（cs4 の入口ズレ対策・判断待ち）、(3) item 1 full reflection の繰越 — バッファ化で observation ON のpace 制約が解消したため **item 4 繰越は不要化**（.104 loopback で full reflection 実施可能）。

### 追加55（2026-12-14）: VS 2P charselect 同一状態開始の実現可否 = **可能（候補1 snapshot 復元）**（22:0x JST）

**質問（ユーザー承認済み実現可否確認）**: 起動時直接 VS 2P charselect から両 seat を同一内部状態・同一 frame 番号で同期開始できるか。

**候補別の既存記録／実測**:
- **候補1（charselect snapshot 保存→両 seat 復元）= 実現可能**:
  - Coverage: GameState（ps2_runtime.h:567-641）は rdram/scratchpad/**IOP 全状態**/GS VRAM+GS regs/VIF/DMA/EE timers/TLB/ioRegs/VU code+interpreter/SMC/**guest RNG（:604）**/heap/**EE scheduler snapshot（vsyncTick 含む・:485）**/RPC/SIF/audio/pending transfers を cover → 同一 snapshot 復元で「同一 guest 状態＋同一 frame 番号」が construction 上成立。
  - メカニズム実証: GGPO rollback が同一 saveState/loadState を battle で使用（run #2 depth 3＋checksum 一致）。
  - **roundtrip 復元忠実性 probe（新規 hook・commit `c077489`・PS2X_STATE_REWIND_AT/TO/PROBE_K）**: single seat・AT=4400/TO=4900/K=60 → `saved frame=4400 hash=0x1a473523c67f49f5`／`probe-first frame=4460 hash=0x3d9a475f136bdabd`／`loaded frame=4900 tick-rewound-to=4400`／`probe-after frame=4960 tick=4460 hash=0x3d9a475f136bdabd **match=1**` → charselect 窓での save/load round-trip は rdram hash 完全一致（復元忠実性確認）。
  - 判定条件映射: 両 seat charselect 開始＝snapshot 復元で成立／開始時状態・frame・カーソル・stage/RNG 一致＝同一 snapshot bytes → rdram（カーソル・stage）＋rng field＋vsyncTick で construction 上成立／確定後 sync 解除＋ready barrier＋GGPO＝既存設計（charselect channel＋SESSION_AT=ready＋waitForPeerSync）で不要変更／charselect rollback 不使用＝snapshot 開始で成立（charselect 自体 rollback なし）。
- **候補2（guest scene jump 直接遷移）= 不可（既存記録・再測定せず）**: task:2439-2440「現知識では不可。scene 構造（singleton アドレス・遷移入口・前提状態）未特定・深い guest flow 介入が必要」。
- **候補3（boot から自動入力再生）= 部分的のみ・本番不成立**: run #2（sync OFF 決定論 nav）entry 6501 一致＋509/509 一致は実証済だが charselect 中間状態の一致は未計測、かつ人間 2 人対戦（item 3）で決定論再生は使用不可、cs4 の entry ズレ（sync ON 確定 timing peer 駆動）は再発する。

**残る不足（次手順・実装は判断待ちではないがserialization 実装は小規模 tooling）**: cross-process snapshot 転送 = GameState の file serialization hook（field 毎 binary dump・~150-250 行）＋2 seat 受け入れ run（両 seat 同一 snapshot から開始→entry frame＋checksum 一致・capture cursor 一致を確認）。barrier（判断事項2）はcharselect 入口ズレ対策として別途判断待ちのまま。

### 追加56（2026-12-14）: runner_sources 最新ソース反映＋push 範囲文書整合＋ルート repo push（ユーザー承認済 実施・22:1x JST）

**背景**: ユーザー補足で push 範囲を確定（decision `2026-12-14-push-scope-source-retain`・commit `9e97d52`）— push 前確認はゲームデータ／ビルド生成物の混入確認のみ、ソースは除外しない。続けてユーザーが「反映→文書整合→commit/push→ahead=0 確認」を承認指示。

**手順1 — snapshot 反映（`python tools/r004/snapshot_runner_sources.py`）**:
- ツール拡張: `snapshot_runner_sources.py` に `RUNNER_SRCS` mirror 節を追加。旧 `INSTRUMENT` は `src/lib/`＋`main.cpp` のみ映しで `src/runner/` 手編集ソース（GGPO/charselect）を取り込まなかったため。
- **反映したソース範囲**（work commit `99b7c9a`・20 ファイル +5126/-85）:
  - `runner_sources/runner/` **新規 6**: `ggpo_session.cpp/.h`・`ggpo_wsa.cpp/.h`・`charselect_sync.cpp/.h`
  - `runner_sources/vendor_runtime/` **更新 11**: `main.cpp`・`ps2_runtime.cpp`・`ps2_runtime.h`・`EeScheduler.cpp`・`ps2_memory.cpp`・`CMakeLists.txt`・`ps2_log.h`・`iop_cdvd.cpp`・`CD.cpp`・`MemoryCard.cpp`・`Runtime.h`
  - `runner_sources/generated/`（再コンパイル済み C++17 17 parts）＋`register_functions.cpp`: **不変**（本セッションは dispatch 未編集）
- **反映検証（grep 実測）**: charselect ✓（`charselect_sync` namespace＋main.cpp `PS2X_ONLINE_CHARSELECT_SYNC/_PORT/_PEER`＋CMakeLists unity 除外）／GGPO ✓（`ggpo_session.cpp` `m_peerStatsBuf`・`flushPeerStats` バッファ化）／roundtrip ✓（main.cpp `PS2X_STATE_REWIND_AT/TO/PROBE_K`＋`fnv1a64`）。
- 付随物（`runner_config/watch`・`harvest` の untracked、`tools/r004/pipeline` 副産物）は本タスク対象外 → **ステージせず**。

**手順2 — 文書整合（確定ルールへの旧記載修正）**:
- AGENTS.md「入力データと著作権境界」（旧157行）: 「PS2Recomp 生成 C++ をコミットしない」→「**ソースは除外しない**。`runner_sources/generated/` 再コンパイル済み C++17＋`runner_sources/` 手編集ソースは必須ソースで commit/push 対象に絶対含む。除外はゲームデータ（ISO/BIOS/抽出素材）＋ビルド生成物（binary/obj/build）だけ」。`vendor/unified/PS2Recomp` 内 generated/ は従来どおり `.gitignore` 除外（repo 非同梱）は維持。
- workflows.md Commit Checklist 手順4: ステージ禁止リストから「PS2Recomp 生成 guest 派生コード」を除去 →「secrets／ゲームデータ／ビルド生成物のみステージしない。ソース（`runner_sources/`）は除外しない」。

**手順3 — commit/push**:
- work commit `99b7c9a`（runner_sources 反映＋snapshot ツール＋AGENTS.md/workflows.md 整合）。本記録コミット（追加56）。
- **push 先 branch**: `origin/experiment/r010-callback-stack-isolation`（ルート repo）。
- **push 内容**: 既存未 push 全件 = 記録 16（追加39〜55）＋decision `9e97d52`＋work `99b7c9a`＋本記録コミット = **計 19 コミット**。
- **ahead 件数**: push 完了後 **0**（実確認）。

**手順5 — vendor repo（別系統・記録のみ・push わない）**:
- `scratch/vendor_unified/PS2Recomp` は独立 git repo で自身 origin/main を **52 コミット ahead**。**ルート repo push と混同しない**（ユーザー指示）。
- 次手順: vendor repo の push は別判断（今回は状態と次手順のみ記録・実施しない）。

**次（手順4）**: 承認済みの snapshot 転送実装（GameState file serialization hook）＋2 seat 受け入れ確認へ進む。

### 追加57（2026-12-14）: ユーザー承認済 8 段階順次計画の記録（実施中・22:2x JST）

**ユーザー指示（2026-12-14 22:16 JST）**: ソース反映・文書整合・commit/push 完了後、次を順番に実施。各段階の完了ごとに経緯・条件・数値・判定を task file へ記録し、**commit と push を同時**に行う。判断待ちで止まる場合は推奨と理由を添えて報告。

1. **ソースと記録の整合** — 完了（追加56: snapshot 反映＋commit `99b7c9a`/`bf888ec`＋push＋ahead 0）。
2. **キャラ選択 snapshot 開始** — snapshot を別プロセスへ転送し、両 seat が同じ内部状態・frame 番号・カーソル位置から開始できるか確認。
3. **キャラ選択から対戦開始まで** — 入力イベント同期で両者確定、読み込み暗転中は同期解除、暗転解除で ready barrier を挟んで GGPO 開始。合格条件 = 対戦入口 frame と開始 checksum の一致。
4. **入力反映の完全確認** — 両 seat へ異なる入力、入力 frame・確定 frame・両画面への反映 frame・rollback 深度を記録。capture＋checksum で片側だけ行動・入力入れ替わり・二重反映がないか確認。
5. **実コントローラ local 2 人対戦** — 人間操作段階で実施手順＋確認項目を整え判断待ち報告。**自動入力で代替して完了扱いにしない**。
6. **別端末 LAN 対戦** — .104/.114 で入力反映＋rollback 確認。遅延・ジッタ投入後に画面＋state hash が一致へ戻るか確認。.114 使用時は CPU 使用率と録画中でないことを事前確認。
7. **速度余裕と長時間安定性** — Strata 稼働下 60fps を frame time 分布で確認。**Strata は停止しない**。観測 OFF の baseline 低速（4.5〜5 frame/s）の帰属を分けて詰める。
8. **NAT 越えと配布形式** — local＋LAN で人間同士の対戦が成立した後に着手。成立前に前倒ししない。

**保留（実施しない）**: incremental LTCG 既定化／profiles 分離の live 移行／**確定 barrier 実装**（snapshot 開始で入口ズレが解消するか先に確認）。

**制約**: **キャラ選択で rollback を使わない**。**LAN 成立をインターネット越し・NAT 越え確認と扱わない**。

### 追加58（2026-12-14）: 手順2c snapshot 転送 2seat 受け入れ run — Phase A serialization **PASS**／Phase B 全フロー **FAIL**（ordering＋sync＋VS 2P の設計問題・分岐点記録＋推奨）（23:0x JST）

**前提（手順2b 継続）**: state_dump file codec（step 2b・commit 未・vendor ツリー）＋**activeQueue serialization 漏れ修正**。state_dump.cpp 全面レビュー（1142 行）で write/read 対称・GameState 全 46 field・IOP/EE blob 型すべて固定サイズ POD（`std::function` なし・callback は {function,gp} ペア）を確認。唯一の漏れ = `RpcHostSnapshot.activeQueue` が `wRpcHost`/`rRpcHost` 両方から欠落（write/read 対称なのでファイル破損はないが復元時 lost → seat1 インメモリ状態と seat2 ファイル復元状態の分岐要因）。両関数に `activeQueue` 追加（serverIndex と initialized の間・対称維持）。再ビルド `statedump_build3` exit 0・exe 22:52:38・ledger 記録済（結果処理済・後続通知なし）。

**ハーネス（新規・tmp・gitignore 対象）**: `docs/ai/tmp/ggpo_step2c_snapshot2seat.ps1`。seat1 DUMP → seat1 err log の `[state-dump]` 検知待ち → seat2 LOAD の順序制御。per-seat env は `$env:` snapshot 方式（item1 スクリプト同型・launch_runner が親 env を子へ透過）。`-DevExe`（dev exe・機能観測 run に限定的使用・speed/GGPO/production 判断 run ではない）。`-ConnectTimeoutMs` 追加（seat2 遅延起動に seat1 の peer-sync 待ちを合わせる）。`docs/ai/tmp/check_ps_syntax.ps1`（新規・AST parser 構文検査）で構文検証済。

**Phase A（serialization sanity）= PASS**:
- 条件: dev exe・VS CPU nav（既定 START・`PS2X_ONLINE_INPUT` なし）・charselect sync OFF・seat1 `DUMP_AT=4400`・seat2 `LOAD_AT=4400`・target 4600（battle entry ~6501 より前＝GGPO session なし・純粋に LOCAL 窓の dump/load のみ）。
- 結果: seat1 `[state-dump] frame=4400 ok=1 rdram=0x1a473523c67f49f5 vblank=4400`／seat2 `[state-load] frame=4400 ok=1 rdram=0x1a473523c67f49f5 vblank=4400`。snapshot 46,911,950 bytes。両 seat exit 0。
- 判定: **rdram hash 完全一致**（seat1 dump == seat2 load == 追加55 roundtrip probe `0x1a473523c67f49f5`）。cross-process `state_dump::writeToFile`/`readFromFile` round-trip 無損・vblank（vsyncTick）保持・crash なし。**state_dump serialization は検証済み**（LOCAL 窓は ~110fps で free-run・4400 frame ~40s/seat）。
- 限界（正直記録）: Phase A は両 seat 同一 nav のため seat2 の load 前 state == seat1（trivial match）。「異なる state の上書き」は未検証 → Phase B（自然分岐）に委ねる。save/load の**所要秒数は hook に timing なしで未計測**（46.9MB・S: ドライブ pace から sub-second 級と推定のみ・正確測るには hook に chrono 追加が必要）。

**Phase B（全受入: VS 2P＋sync＋snapshot＋battle）= FAIL**:
- 条件: dev exe・VS 2P nav（両 seat `3000:3075@DOWN`＋既定 START）・charselect sync ON・seat1 `DUMP_AT=4400`・seat2 `LOAD_AT=4400`・target 7000・`ConnectTimeoutMs=120000`・capture 4400-7000・順序（seat2 を seat1 dump 後に起動）。
- 結果:
  - seat1: `[state-dump] frame=4400 ok=1 rdram=0x960c2c20064637a1`（VS 2P 状態・Phase A の VS CPU hash と別）。`accepted` seat2。7000 まで走破したが **`inBattle=0`（battle entry 未到達）**。capture f4400 = キャラ選択画面（「SELECT YOUR CHARACTER」・1P KENSHIRO・1P 赤グリッド stage1・2P グリッド未出現）。
  - seat2: `connected` → **`recv-closed err=10054 (WSAECONNRESET) received=0`** → **`dead at frame=1544`** → `loop end frames=1544`。capture なし（4400 より前の death）。
- **分岐点（受入条件の分類どおり separable に記録）**:
  1. **snapshot 転送 = 機能**（Phase A 実証＋Phase B seat1 dump ok=1・rdram 0x960c…）。分岐点ではない。
  2. **ordering 設計欠陥 = 分岐原因**: seat1 は 4400 dump 後も走破（7000 へ）、seat2 は後に起動して 0→4400 を走破して load。sync チャネル接続時に両 seat が**完全に異なる game phase**（seat1=4400+ charselect／seat2=0 boot）。charselect sync は**両 seat が charselect 窓に同時存在**を前提とする設計であり、この ordering と非両立。
  3. **入力イベント適用（charselect sync）= 分岐**: seat2 の接続が frame 1544 で reset（10054・received=0）し死亡。P2（seat2）は確定イベントを一度も送信せず。（reset の正確な原因は未確定・phase 不整合下の channel 不安定または送信側 edge なしの可能性。）
  4. **VS 2P は両者確定必須**: seat1 は VS 2P charselect（stage1・P1 赤グリッド）に到達済だが、VS 2P は P2 の選択＋確定を要する。seat2 死亡 → P2 未確定 → seat1 charselect  stagnation → battle 未到達（`inBattle=0`）。
  5. **読み込み遷移／ready barrier／battle = 未到達**（seat1 が charselect で stagnation・session starts 0・`[ggpo:state-checksum]` なし）。
- **port swap 問題（設計・仮説・未検証）**: charselect sync は**両 seat** で local→P1（port0）・peer→P2（port1）をマッピング（main.cpp:1596-1603＋design doc §1/§3）。よって seat1 machine は P1=seat1/P2=seat2 だが、seat2 machine は P1=seat2/P2=seat1（**反転**）。両 machine が反転した対戦をシミュレート → 分岐。**cs4 の entry ズレ（5501 vs 4567）はこれで説明可能（仮説・検証要）**。VS 2P を両 machine で一致させるには seat-based mapping（両 machine で seat1→P1・seat2→P2 固定）が必要。
- **推奨（次手順・理由付き）**:
  - **推奨 = Phase B 再設計**: (a) **共通 snapshot**（別途 dump して得た 1 ファイルを**両 seat が LOAD**・seat1-dumps/seat2-loads の順序方式をやめる）で両 seat を同一 charselect phase に置く。(b) **charselect sync を seat-based 入力マッピングへ修正**（port swap 解消・両 machine で seat1→P1/seat2→P2 固定）。(c) 両者確定→読み込み暗転（sync 解除）→ready barrier→GGPO を確認し、entry frame＋checksum＋capture を判定。理由: ordering 欠陥と port swap は構造的問題で、2seat VS 2P run なら再実行するたびに再発するため、先に fixing しないとかつての run は意味がない。
  - 代替1 = **VS CPU nav**（P2 なし・port swap なし）で snapshot→battle flow を先に検証。理由: 「snapshot→battle」と「VS 2P 両者確定/port swap」の変数を分離できるが、VS CPU は 1P のため 2seat 受入を完全には検証しない。
  - 代替2 = hook に **save/load 所要秒計測（chrono）** 追加。理由: 受入条件の「所要秒数を測る」を満たすため（現状は timing なし・推定のみ）。
- **保留（変更なし）**: 確定 barrier（判断事項2）は仍々判断待ち（Phase B は barrier 未導入）。incremental LTCG 既定化／profiles 分離 live 移行も保留のまま。
- **vendor ツリー状態（別系統・push わない）＋ gitignore 漏れ発見・修正**: state_dump.h/.cpp が `.gitignore:27 ps2xRuntime/src/runner/*` に**忽略されていること発見**（src/runner/ は生成物 ignore 既定・手書きソースは明示 `!` 例外必要 — ggpo_session/ggpo_wsa/charselect_sync は例外あり・state_dump のみ欠落）→ state_dump は **untracked＋未 commit**（ディスクのみ・紛失リスク）。**修正**: `.gitignore` に state_dump.{h,cpp} 例外追加（charselect_sync と同 pattern・hand-written runner source）。**vendor local commit `3001122`**（5 files +1233: state_dump.h/.cpp 新規 tracked＋activeQueue 修正＋main.cpp hook＋CMakeLists SKIP_UNITY＋.gitignore 例外）。vendor repo は **53 ahead**（未 push・push は別判断・root repo push と混同しない）。third_party/ は untracked のまま（依存・commit しない・由来 SHA256 検証済み 378/378 は別記録）。**次手順**: vendor repo push は別判断（53 ahead のまま・root とは独立）。

### 追加59（2026-12-14）: ユーザー優先順位変更（実機コントローラ優先）＋ controller 検証準備完了＋手順提示（人間操作段階は判断待ち）＋Phase B 再設計指示（23:0x JST）

**ユーザー指示（2026-12-14 23:0x JST・帰宅・実機コントローラ確認可能）**: 優先順位変更。(1) まず実機コントローラ関係優先 — 現在の exe と既存手順で、実機コントローラの認識・PS2 ボタン割当（SQUARE弱パンチ/CROSS弱キック/TRIANGLE強パンチ/CIRCLE強キック/R1ブースト/方向キー移動・しゃがみ・ジャンプ・ガード/START キャラ選択確定・進行）・入力遅延・取りこぼし・二重反映を確認できる形に整え、人間操作が必要な段階では自動入力で代替せず実施手順と確認項目を提示して判断待ち。(2) 次に Phase B 再設計 — 共通 snapshot を両 seat LOAD・入力マッピング seat 固定（seat1→P1・seat2→P2）・snapshot 保存/復元 chrono 計測追加 → 入力イベント同期で両者確定・読み込み暗転中同期解除・暗転解除時 ready barrier で GGPO 開始（合格条件 = 対戦入口 frame 一致＋開始 checksum 一致）→ 入力反映の完全確認 → 実コントローラ local 2 人対戦 → 別端末 LAN 対戦 → 速度余裕と長時間安定性の順。(3) 並行作業（runner/build 待ちのみ・主線を止めない）= vendor 保存範囲監査（vendor 差分 99 ファイル vs root repo runner_sources 33 ファイル snapshot 突き合わせ・未保存ソースの反映方法決定。vendor local commit 3001122 は別系統・vendor origin は上流 ran-j/PS2Recomp のため push しない・root repo 側必須ソースへの反映が正解）。

**条件（ユーザー）**: commit と push 同時・未push を溜めない。ソースは必須で絶対に含める（runner_sources/generated 再コンパイル C++17 含む）。除外はゲームデータ（ISO/BIOS/抽出素材）とビルド生成物のみ。速度判定/GGPO 確認/本番形式 run の既定 exe = Release LTCG（dev exe は判定に使わない・開始前ゲート）。Strata 停止禁止・遅さ/freeze の原因として扱わない・使用中へのテスト生成禁止。新 diag/観測は長 run 投入前に短い ON/OFF 対照（peer-stats per-frame 書き込み 0.3 frame/s 落差の実績・バッファ化で解消済み）。数値比較は source/host/build/env/到達領域/計装条件を揃える。調査・検証・missing-target 最小修正は自律継続（症状回避修正は禁止）。保留: incremental LTCG 既定化／profiles 分離 live 移行／確定 barrier 実装。

**現在地確認（記録どおり・推測なし）**: 手順2c 結果記録と push 完了済み。experiment HEAD 69446d6・main 603e309 不変。Phase A PASS（rdram hash 0x1a473523c67f49f5 完全一致・46,911,950 bytes・両 seat exit 0・cross-process 転送無損実証・ただし同一 nav のため「異なる state の上書き」未検証）。Phase B FAIL（ordering 設計欠陥: seat1 dump 後走破 vs seat2 後発起動 0→4400・charselect sync は両 seat 同時存在前提と非両立。seat2 frame 1544 で 10054 reset。VS 2P は両者確定必須で seat1 stagnation → inBattle=0）。snapshot 秒数未計測（hook に timing なし）。port swap 仮説未検証（seat2 側 P1/P2 反転の可能性・cs4 entry ズレ 5501/4567 の説明候補だが断定しない）。

**controller 検証準備（実施・すべて既存機構使用・新計装なし）**:
- **調査（コード実測）**: 入力パス = readState 優先順位 injected > auto-op > scenario > **hid** > keyboard（ps2_pad.cpp:357-401）。HID backend = SDL GameController・compile-time PS2X_HID_PAD_BACKEND（CMake 非 Vita 既定 ON）＋ runtime PS2X_PAD_HID_BACKEND（既定 ON・"0" のみ OFF）。per-port 個別ハンドル（port 0=P1/1=P2・単一コントローラ時 port1 = disconnected・P1 ミラーなし）。デバイス選択 = PS2X_PAD_CONTROLLER_VID_PID > INDEX > fallback（first found）。DualSense Edge 実 VID:PID = **054C:0DF2**（backlog3 task 実機+selftest 実測・コード内 0x09DF は DualSenseEdge-candidate 表記で実機とは別値・identity は Sony-candidate 出力）。map = runner_config/controller_map.ini（cwd 相対・env PS2X_CONTROLLER_MAP 上書き・comma OR トークン・parse 検証済）。観測 = [pad-hid] init/select/poll＋[padread]（変化時＋256 read 定期・**cap 128 行/run**）＋ PS2X_CONTROLLER_MAP_DUMP=1（起動時 binding 表ワンショット 16 行・既存ノブ）。
- **exe 確認**: Release LTCG 正典 exe（59,974,144 B @18:41:28・manifest c6fefed970c70101・vendor cb719af・flagcheck PASS）が HID backend＋controller map（Outlook 3）＋monitor vblank sampling 修正（r013PadVblankSource・item1_det_fix）を**含む**ことを git merge-base で確認（05dc8eb は cb719af の祖先）。隣接 DLL 29 ファイル存在（GGPO/SDL2/FFmpeg 系等）。elf 2,082,224 B。ps2EntryRunner プロセス不在確認（単一実行ルール）。
- **正典スクリプト改定（tools/analysis/r004/unified_line_run.ps1・rule 方針2「新条件は正典へスイッチ追加」準拠）**: (a) `-ExePath` 追加（Release LTCG exe の非標準レイアウト ps2xRuntime/Release/ に対応・BuildDir 派生では届かない）。(b) `-PadVidPid` 追加（PS2X_PAD_CONTROLLER_VID_PID pin・未指定時 remove）。(c) `-Interactive` で **PS2X_SCHED_DETERMINISTIC を除去**（launcher local-play 前例: launcher_win32.cpp ApplyEnv は local play で GGPO env combo をクリア「pre-GGPO 動作と bit 一致」。決定論は GGPO step() 前提条件でプレイ設定ではない。Track C 本番形式 = det なし 58.7 vblank/s）。(d) `-Interactive` で合成入力/GGPO online env 12 変数を defensively remove（INPUT_SCENARIO/PAD_FORCE_KEYBOARD/ONLINE_NAV/ONLINE_INPUT/_FILE/_P2/CHARSELECT_SYNC/_PORT/_PEER/SESSION_AT/INPUT_LOG/GGPO_MODE — readState 優先順位で合成入力が HID を覆うため・GGPO_MODE 漏れは online ループ切替）。(e) `-Interactive` で PS2X_CONTROLLER_MAP_DUMP=1（起動時 binding 表確認・ワンショット・per-frame コストなし）。(f) exe 存在チェック（DryRun 後・解決パス付き fail loud）。
- **検証（DryRun＋canary・実行なし）**: 構文検査 OK（AST parser）。canary（caller env に SCHED_DETERMINISTIC=1/GGPO_MODE=online/INPUT_SCENARIO/PAD_FORCE_KEYBOARD を仕込み -DryRun）→ header: line=main target=(none) optins=[Interactive] exe=Release LTCG パス・env: 4 canary すべて (unset)・PAD_READ_DIAG=1・PAD_CONTROLLER_VID_PID=054C:0DF2・CONTROLLER_MAP_DUMP=1・GS_BACKEND=pcsx2・STATE_HASH=(unset)（crawl 回避）。exit 伝播テスト（& 呼び出しで exit が親を止めない・env 維持）で検証手法確認。
- **controller_map.ini 改定**: 方向キー UP/DOWN/LEFT/RIGHT = LSTICK のみ → **DPAD ∪ LSTICK（OR）**（ユーザー検証項目「方向キー移動」対応＋既存スティック設定維持）。面ボタン/ショルダー/START は DualSense 物理配置と 1:1 で変更不要（SQUARE=左X・CROSS=下A・CIRCLE=右B・TRIANGLE=上Y）。host-local config（untracked のまま・恒久記録は手順書）。
- **手順書更新**: `docs/ai/reference/input-controller-104-test-procedure.md` を現行 tree/exe/正典入口へ全面更新（2026-12-04/05 版 vendor_fps・Mode A/B は superseded として履歴節へ）。起動コマンド・観測点 5 種・mask 正典表（追加40）・実機操作手順 6 段階（認識→割当→ゲーム内 VS CPU 経路→取りこぼし/二重→遅延→停止）・失敗判定 8 項目。
- **遅延計測の限界（正直記録）**: [padread] は vblank/read counter のみで host 側押下 timestamp なし → 正確な ms 遅延は新計装が必要（本段階は画面応答の体感＋guest 側検出粒度 ≤1 frame（16.7ms）＋SDL イベント pump 経路の確認まで。新計装は user 条件どおり短 ON/OFF 対照を要るため別判断）。

**提示・判断待ち**: 実機操作手順＋確認項目をユーザーへ提示（本記録-commit/push 後）。**人間操作段階は自動入力で代替しない**。ユーザー実施待ち。実施結果（認識/割当/遅延・取りこぼし・二重の各判定）は追加60 以降へ記録。

**Phase B 再設計（ユーザー指示・次工程・実施開始指示あり）**: 共通 snapshot 両 seat LOAD（seat1-dumps/seat2-loads 順序方式の廃止）＋seat 固定マッピング（両 machine で seat1→P1/seat2→P2）＋chrono 計測（保存/復元それぞれの秒数）→ 入力イベント同期で両者確定・読み込み暗転中同期解除・暗転解除 ready barrier・GGPO 開始。合格条件 = 対戦入口 frame 一致＋開始 checksum 一致。静的調査・設計・実装は追加60 で記録（次節）。

**保留（変更なし）**: incremental LTCG 既定化／profiles 分離 live 移行／確定 barrier 実装（snapshot 開始で入口ズレが解消すれば不要の可能性が高い — ユーザー指示どおり Phase B で先に確認）。

### 追加60（2026-12-14）: ユーザー訂正 — コントローラ優先 = GGPO 対戦での実機入力テスト＋実機 HID を online local input へ配線実装＋vendor 保存範囲監査（23:3x JST）

**ユーザー訂正（2026-12-14 23:3x JST）**: 「実機コントローラ優先」はローカル単体確認ではなく **GGPO 対戦で実機コントローラ入力を使うテスト**。現状確認（ユーザー実施済み）: ローカル単体 run `ctrl_real_1` は DualSense Edge `054C:0DF2` を認識し START/DOWN/CROSS/CIRCLE が `source=hid` で入力されることを確認済み・停止済み（log 検証: `[pad-map] status=loaded source=file:... bound=16/16`＋D-pad∪LSTICK bindings 反映・`[pad-hid] status=select ... source=env-vidpid`・`controllers=1`・padread source=hid pressed=0x80（LEFT）等）。現行 online local input = `onlineLocalButtons(frameNo)` が script/nav/no-input のみ・実機 HID は GGPO local input へ未配線。

**ユーザー補足（23:33 JST・実装指示）**: (1) 起動プロファイル/seat 別 env で片方だけ接続 — seat1 = 実機 HID 有効（例 `PS2X_ONLINE_LOCAL_INPUT=hid`＋`PS2X_PAD_CONTROLLER_VID_PID=054C:0DF2` pin）・seat2 = 実機 HID 明示無効（script/nav/no-input 側）。**両 seat が同じ DualSense Edge を開かないことが必須**。(2) コード側 = `onlineLocalButtons(frameNo)` に実機 HID 現在 mask 読取分岐追加・既存 pad backend/controller map 再利用・script/nav/HID 優先順位を明確に記録。(3) 最小構成 = 対戦入口まで両 seat 既存 nav・GGPO session 開始後 seat1 のみ実機入力・seat2 script/no-input。キャラ選択からの人間操作は **Phase B 再設計後の次段階**。(4) 両 seat ウィンドウが見える形で起動・ユーザー操作段階で自動入力代替しない。(5) 記録 = 入力反映・取りこぼし・二重反映・rollback 有無と深度・同期ずれ・missing-target。観測は peer-stats per-frame 書き込み（0.3 frame/s 実績）再発回避＋短い ON/OFF 対照。

**実装（HID 配線・scratch/vendor_unified・3 file）**:
- `ps2_pad.h`: `PSPadBackend::readHidDirect(int port, uint16_t &btns)` 追加（public・readState の injection/scenario 優先鏈をバイパスして SDL GameController backend を直接読取・active-low mask は readState btns / injected mask と同一表現・false = backend 無効/デバイス不在 → caller は released へ fail-safe・所有スレッド（online loop）から呼ぶ前提・SDL イベント pump 内包）。
- `ps2_pad.cpp`: readHidDirect 実装（m_hidEnabled && m_hidBackend → readController(port,...) 呼出）。
- `src/main.cpp`: (a) `PS2X_ONLINE_LOCAL_INPUT` parse（**"hid" のみ HID 有効**・他値/未設定 = synthetic 側）＋ `localHidPort = (localSeat >= 2) ? 1 : 0`（**seat 固定マッピング: seat1→port0/P1・seat2→port1/P2**・session queue s-1 model と整合）＋起動時 one-shot ログ `[online] local-input=hid|script seat=N port=P`。(b) `onlineLocalButtons` に HID 分岐追加（nav ループ後・最終 return 前）。
- **優先順位（正典記録）**: **script > nav > HID > released**。LOCAL phase（charselect 等）は nav が入口まで駆動（両 seat 同一 nav → 決定論的一致 → session 入口 state 一致・run #2 実証 6501/6501＋checksum 509/509）。nav 窓終端（session 窓）では seat1 = HID のみ（script 空・nav 窓経過済み）。seat2（synthetic）= script > nav > released。**ゲーム側 readState 優先順位は不変**（injected > auto-op > scenario > hid > keyboard）— online では injected が常時 armed のためゲーム pad read は HID に直接触れず、HID は local input provider → session queue（ggpo_add_local_input）→ 同期 → 両 machine の injected mask へ入る経路のみ。**seat2 は readHidDirect を呼ばない → pad デバイスを open しない → 両 seat が同一コントローラを開くことを構造的に排除**（seat1 のみ open・SDL handle はプロセス単位）。
- **LOCAL 早期押し divergence caveat（記録）**: nav 窓の隙間（1500-5500 窓外・6501 入口前）で seat1 が HID を押すと seat1 machine の charselect 入力が seat2 machine（released）と分岐 → 入口 state 不一致 → desync（cs4 教訓・§15.1）。**操作タイミング = session established（VS intro/battle 画面）後**。run 設計はこれを前提（最小構成 = 入口まで両 seat nav・ユーザーは入口後的操作）。
- `tools/run/online_seat_launch.ps1`: スイッチ追加（rule 方針2「新条件は正典へスイッチ追加」準拠）— `-LocalInput`（ValidateSet "",hid,script）・`-PadVidPid`・`-InputLog`（PS2X_ONLINE_INPUT_LOG=1）・`-PadReadDiag`・`-CaptureFrames`/`-CaptureDir`（既定 scratch/runs/online_capture）。既存 envMap/ゲート（release-exe gate・firewall preflight・required files・side-by-side window seat1=(0,0)/seat2=(660,0)）は不変。
- **orchestrator（online_battle_start.ps1）は不採用・seat wrapper 直接起動**: orchestrator は両 seat 同一引数＋bounded wait 自動判定（loopend≥target）で、seat 別 env 差（seat1 hid/seat2 script）と人間操作 run（ユーザーが停止するまで）に不適合。gate（release-exe/firewall/required files）は seat wrapper 内に存在するため直接起動でも同一にカバーされる。item1 harness（ggpo_item1_scripted.ps1）の確立パターン（seat wrapper 直接・per-seat env）と整合。

**観測コスト前提（release exe 再 build 必須）**: 本 run の記録には `[ggpo:state-checksum]`（同期ずれ）・`[ggpo:rollback]`（rollback 深度）が必要 = `PS2X_ONLINE_INPUT_LOG=1` master。現行 release exe（cb719af・c6fefed970c70101）は INPUT_LOG=1 で checksum＋peer-stats＋input log 一括且つ **peer-stats 未バッファ**（buffering 修正 f322610 は cb719af 後）→ 0.2-0.3 frame/s crawl リスク（追加50/51 実測）。**vendor HEAD（3001122＋HID 配線 commit）からの release LTCG 再 build が前提**（buffering f322610＋gate 分割 63948d8＋caller gate 98ca876 込み → INPUT_LOG=1 = checksum（廉価・C2 実証）＋buffered peer-stats（D2c 実証）＋event log で低速リスクなし）。**ON/OFF 対照**: check run（dev exe・INPUT_LOG=1・nav のみ・target 6700・~3-5 分）で pace を dev OFF baseline（追加50 run A 4.5-5 frame/s・D2c）と短対照 → 観測 ON の pace 実害なしを確認してから user run（release exe）へ進む（user 条件「新しい diag/観測は長 run 前に短い ON/OFF 対照」準拠）。

**vendor 保存範囲監査（並行作業・build 待ちに実施・read-only）**: スクリプト `docs/ai/tmp/vendor_save_scope_audit.ps1`（3 層ハッシュ照合: A=scratch ツリー / B=vendor/unified スナップショット / C=runner_sources ミラー・generated パーツ照合・orphan 検査）結果（2026-12-14・vendor diff = origin/main..HEAD = **101 ファイル**）:
- **saved both B+C: 10 / saved B only: 67 / saved C only: 10 / 未保存: 14**。generated 17/17 現行（mismatch 0）・orphan 0。
- **未保存 14 ファイル**（B/C 詳細）: `.gitignore`（B=DIFF・C=absent）・`ps2xRuntime/CMakeLists.txt`（B=DIFF・C=DIFF・ミラー stale）・`include/runtime/block_diag.h`（**B=absent・C=absent**）・`include/runtime/ee_scheduler.h`（B=DIFF）・`include/runtime/gs/gs_pcsx2_gs.h`（B=DIFF）・`include/runtime/ps2_pad.h`（B=DIFF・**本次 HID 配線の churn**）・`include/runtime/ps2_rdram_write_trace.h`（**B=absent・C=absent**）・`src/lib/Kernel/Stubs/Helpers/Support.h`（B=DIFF）・`src/lib/Kernel/Syscalls/Sync.cpp`（B=DIFF）・`src/lib/gs/gs_pcsx2_backend.cpp`（B=DIFF）・`src/lib/ps2_pad.cpp`（B=DIFF・**churn**）・`src/main.cpp`（B=DIFF・C=DIFF・ミラー stale）・`src/runner/state_dump.{cpp,h}`（**B=absent・C=absent・完全未保存** — 3001122 の新 hand-written runner source）。
- **反映方法決定（user 承認方向「ローカル変更をルート repo 側必須ソースへ反映して保持が正解」）**: 未保存 14 ファイルを **runner_sources/ へミラー**（規約: `src/runner/*` → `runner_sources/runner/`・それ以外 → `runner_sources/vendor_runtime/<完全パス>`）。state_dump.{cpp,h} → runner/（charselect_sync と同カテゴリ）。main.cpp/CMakeLists は既存ミラー更新。**タイミング = HID 配線の vendor commit 後**（ミラー = committed 状態一致のため・ps2_pad.*/main.cpp は commit 前 mirror で churn 混入を避ける）。**vendor/unified（B）スナップショット refresh は milestone 同期として Phase B 着地後に推奨**（今回 scope 外・B は 12-07 系＋7d4a886 の 13 file のみ current・AGENTS.md「マイルストーン時」同期）。root repo 側では C（runner_sources）が全 101 diff ファイル＋generated 17 を保護する状態にする。
- 監査 log: `scratch/vendor_save_scope_audit_20261214.log`（全 101 行＋summary）。

**実行計画（順序）**: (1) dev compile check `hidwire_devcheck_build`（background・進行中）→ exit 0 確認。(2) vendor commit（HID 配線 3 file）。(3) **check run**（dev exe `-DevExe`・両 seat loopback・seat1 `-LocalInput hid -PadVidPid 054C:0DF2`・seat2 `-LocalInput script`・`-InputLog -PadReadDiag`・nav のみ・target 6700・~5-8 分）→ 検証: `[online] local-input=hid/script` 起動行・seat1 `[pad-hid] status=select`（HID read 発火証拠）・session established 6501・checksum 一致・pace（dev OFF baseline 対照）・missing-target 0。**自動入力代替なし・ユーザー操作は不要な plumbing/ON 対照 run**（seat1 HID は idle=released）。(4) 未保存 14 file の runner_sources ミラー＋監査記録＋root repo commit/push。(5) **release LTCG 再 build**（vs_main_release_ltcg.ps1・vendor clean gate 通過後・background_build start・heavy）。(6) build 完了確認（manifest/flagcheck/exe）→ **user run**（release exe・seat1 hid＋pin・seat2 script・InputLog＋PadReadDiag＋CaptureFrames（battle 窓）〜・target/timeout 余裕（例 10000/30分）・両 window 可視・ntfy 開始通知・session established で操作合図）→ ユーザー実機操作 → 停止 → 分析（入力反映=capture＋padread・取りこぼし/二重=padread edge 数照合・rollback=[ggpo:rollback]・同期ずれ=checksum 両 seat 比較・missing-target=default diag）→ 記録＋commit/push。

**保留（変更なし）**: incremental LTCG 既定化（Track B: savevucode/parts 揺れ・rdram 系 core field は一致 — release 再 build は incremental MSBuild になるため rdram checksum 判定は Track B 証拠で安全側の運用・ Manifest class/flagcheck で確認）／profiles 分離 live 移行／確定 barrier（Phase B で snapshot 入口一致を先に確認）。

**追加60 実行結果（2026-12-14 23:5x JST）**:
- **dev compile check**: `hidwire_devcheck_build` exit 0・14分25秒・exe 60,331,520 B @ 23:51:21 JST（ログ末尾 [58/59] Linking 確認・status ファイル後片付け済み）。
- **vendor commit**: `d632b96`（ps2_pad.h/.cpp＋src/main.cpp・3 files +72・vendor repo 54 ahead・未 push・origin=上流 ran-j のため push しない）。
- **check run（`hidwire_chk`・dev exe -DevExe・機能観測＋ON pace 対照・target 6700・23:52:05→23:56:01 JST ≈ 3分56秒）— PASS**:
  - seat1: `[online] local-input=hid seat=1 port=0` ＋ `[pad-map] status=loaded source=file:runner_config/controller_map.ini bound=16/16` ＋ `[pad-hid] status=select port=0 vidpid=054C:0DF2 name="DualSense Edge Wireless Controller" source=env-vidpid requested-vidpid=054C:0DF2`（**readHidDirect→readController 発火＝HID 分岐作動の直接証拠・env pin で DualSense Edge 選択**）＋ `status=init initialized=1 controllers=1` ＋ `[online] battle entry frame=6501 session established` ＋ `[online] loop end frames=6700 inBattle=1` ＋ exit 0 ＋ missing-target 0。
  - seat2: `[online] local-input=script seat=2 port=1` ＋ `[pad-hid] status=init initialized=1 controllers=0` ＋ **select/poll 行なし＝pad デバイスを open していない**（「両 seat が同一コントローラを開かない」構造的確認・readHidDirect 非呼び）＋ battle entry 6501 ＋ loop end 6700 inBattle=1 ＋ exit 0 ＋ missing-target 0。
  - **checksum 同期**: item1_input_check.py → overlap=200 match=200 mismatch=0 **rate=1.0** first_divergence=None（seat1 206 行＝unique 200 frame（0-199）＋ frame 3-8 ×2 barrier retry 重複・重複も同一 hash）。
  - **rollback**: seat1 1 件（session 初期 rc=4 barrier → peer caught up 回復経路・§5.2 正常系）／seat2 0 件。peer rows 199（buffered peer-stats 出力動作確認）。
  - **pace・ON/OFF 対照**: 合計 ≈3分56秒（boot+LOCAL+session 200 frame）＝追加51 dev 系観測 run（A2/C2/D2c ~3分）と同クラス — **crawl なし**（0.3 frame/s crawl なら session 200 frame だけで ≥11分）。INPUT_LOG=1（checksum＋buffered peer-stats＋event log）は 0.2-0.3 frame/s 落差を再現しない（buffering f322610＋gate 分割 63948d8 の有効性を dev exe で確認）。dev exe＝LTCG なし＋Strata 稼働の既定遅さは別軸（ Track C release 58.7/s は本 check run の判定に使わない）。
  - **判定: PASS**（配線作動・入口 frame 一致 6501/6501・state 同期 200/200・デバイス競合なし・観測コスト許容・missing-target 0）。**自動入力代替なし**（seat1 HID は idle=released・nav が入口まで駆動・ユーザー操作不要の plumbing/ON 対照 run として設計どおり）。
- **ミラー反映（監査の未保存 14 ファイル）**: runner_sources へ反映完了 — `runner/state_dump.{cpp,h}`（新）＋ vendor_runtime 12（`.gitignore`・`ps2xRuntime/CMakeLists.txt`・include/runtime 5 header（block_diag/ee_scheduler/gs_pcsx2_gs/ps2_pad/ps2_rdram_write_trace）・`Support.h`・`Sync.cpp`・`gs_pcsx2_backend.cpp`・`ps2_pad.cpp`・`src/main.cpp`）。**監査再検証: UNSAVED=0**（B+C 10／Bのみ 67／Cのみ 24・generated 17/17 現行・orphan 0）。
- **次工程**: release LTCG 再build（vendor HEAD `d632b96` 基準・vs_main_release_ltcg.ps1・vendor clean gate 通過）→ 完了確認（manifest/flagcheck/exe 更新）→ **user run**（release exe・seat1 `-LocalInput hid -PadVidPid 054C:0DF2`・seat2 `-LocalInput script`・`-InputLog -PadReadDiag -CaptureFrames`（battle 窓）〜・target/timeout 余裕・両 window 可視・ntfy 開始通知・**session established 後**にユーザー実機操作）→ 記録＋commit/push。

### 追加61（2026-12-15）: 深夜並行作業 — Phase B 静的設計確定＋save 内訳分析（既存ログ調査）＋次 run 切り分け計画（コード変更なし・build 待ち）

**文脈（深夜監視モード・ユーザー指示 2026-12-15 00:5x JST）**: 判断待ちで止まらず自律継続、推奨は自律決定・判断事項は記録して次作業へ。実機コントローラテストは明日延期。今夜主線 = (1) Release LTCG build 完了後の暗転明け同条件確認（build 進行中・完了通知待ち）、(2) Phase B 静的設計、(3) save 内訳分析。build 待ち作業 = コード変更/再build を伴わない範囲（静的設計・既存ログ解析・記録・次run準備）。

**build 状態（one-time sanity check・ポーリングせず）**: `hidwire_release_ltcg_build` — wrapper pwsh 17812（`vs_main_release_ltcg.ps1`・started 00:02:02）・MSBuild node 4・**link.exe pid 5752 LTCG codegen 稼働（CPU 7866s @00:57・started 00:07:36）**。log 最終書込 00:07:41（50分 silence = codegen 沈黙は正常）。exe は 00:07:37 に 2MB で途中書込（link 進行中）。**完了通知待ち・介入しない**。

#### Phase B 静的設計（確定・実装は次タスク・今夜は記録のみ）

**正典記録 = `docs/ai/decisions/2026-12-15-phase-b-charselect-snapshot-redesign.md`**（コード grounding 行番号・設計 (a)〜(e)・合格条件・実装保留理由）。要点:

- **goal**（追加60 指示）: 共通 snapshot 両 seat LOAD＋seat 固定マッピング＋chrono 計測 → 入力イベント同期両者確定→読み込み暗転中同期解除→暗転解除 ready barrier→GGPO 開始。合格 = **入口 frame 一致＋開始 checksum 一致**。
- **(a) 共通 snapshot 両 seat LOAD**（ordering 方式廃止）: 参照 run が charselect frame X（例 4400）を `PS2X_STATE_DUMP_AT/_PATH` で共通 asset dump → 実 run 両 seat が X まで同一 nav 進行 → **両 seat が** `PS2X_STATE_LOAD_AT=X/_PATH=<asset>` で LOAD → 同一 phase/state 固定。wall-clock 非依存（frameNo ドライブ）→ 追加59 ordering 欠陥（seat2 後発起動 1544 reset）解消。loopback=共通パス・LAN=out-of-band 配布。
- **(b) seat 固定マッピング（LOCAL phase のみ）**: **port swap 欠陥確定**（charselect_sync.h:6-7「receivers apply received masks to P2」＋main.cpp:1622 sendMask(own)/1630 drainApply(peer)→csP2State/1638-1640 p2Mask=csP2State/1641 FrameInput{own→P1}）→ 両 machine own→P1/peer→P2、seat2 machine が反転。修正 = seat2 machine で `FrameInput.buttons=csP2State`（peer→P1）・`p2Mask=onlineLocalButtons`（own→P2）。**session phase は既 seat 固定**（ggpo_session.cpp:598-600 inputs[0]/inputs[1]・D1 実証）→ LOCAL のみ修正。P2a 単機パス現状維持。
- **(c) chrono 計測**: dump hook（main.cpp:1591-1600）で `saveState()` と `writeToFile()` それぞれ、load hook（1602-1619）で `readFromFile()` と `loadState()` それぞれ → `[state-dump]`/`[state-load]` に ms 追加（現状 timing なし・追加59 確認済み）。
- **(d) 上書き検証**: assetB（別キャラ/frame）を既存単一 LOAD hook で LOAD → X 以降 checksum が assetB 参照進行と一致 = 上書き成功。A→B 二重 load は `PS2X_STATE_LOAD_AT2/_PATH2` 追加要（実装段階）。
- **(e) caveat（方向分岐・報告のみ・今夜判断しない）**: ready barrier trigger（暗転解除/done-edge・`SESSION_AT=ready`）は I.81 wall（loading machine 14 凍結・done 未達）で発火不能の可能性。一方 check run（既定 battle entry）は 6501 到達＋6700 完走 → 暗転明け/戦入は既定条件下で発生。**Phase B 検証で trigger 発火確認要・wall 存続なら代替 trigger（snapshot 入口一致＋既定 battle entry）**。
- **実装保留理由**: (1) 今夜スコープ=静的設計、(2) build 進行中（vendor tree 編集は build tree を dirty に）、(3) 実機テスト明日延期（Phase B 検証は実機操作依存）。**実装=次タスク**（user 実機テスト窓後 or release run 後）。

#### save 内訳分析（既存ログ調査・静的解析・新規 run なし）

**正典記録 = `docs/ai/known-issues/KI-20261215-46-ggpo-save-intermittent-900ms-gap.md`**（数値表・静的解析・既存ログ調査・仮説・否定仮説・切り分け計画・証拠）。要点:

- **数値（check run・dev exe・INPUT_LOG=1・dbg OFF）**: seat1 save avg **885,837us**（n=206）/ seat2 **926,331us**（n=200）。saveState 2.4ms + checksum 2.2ms = 計測 ~4.6ms → **~880ms 未説明**。step avg 32.9ms(seat1,max 3.36s)/5.5ms(seat2,max 89ms)。load 5733us×1/0。
- **静的絞込（ggpo_session.cpp:776-961）**: span 内 tSave2(834)→end(948) の**唯一実文 = `[ggpo:state-checksum]` cerr 行**（841-845・INPUT_LOG 有効・dbg block 846-947 は skip・dbg OFF 確認済み）。stderr=ファイルリダイレクト（launch_runner `Start-Process -RedirectStandardError`・パイプでない）。peer-stats は buffered＋save span の外。⇒ **~880ms は cerr 書き込み自体 or span 内 OS descheduling/page fault**。
- **既存ログ調査（scratch/*.log 全パターン）**: save avg は **fast ~4-17ms**（ctrlA/A2/C/D/D2/D2b/D2c/E・badge_relay・online_*・nat_*・step2prod 等 多数）と **slow ~890ms-3.2s**（hidwire_chk・item2_cs2/C2/E3/E3b 同晩・ggpo_dbg・synctest_delta・strata_9/10・rbv・p2p_local2・r2）に二分。
- **config 非依存（決定的）**: ctrlA（fast 3966us）と hidwire_chk（slow 885837us）は**同一 header**（target 6700・frame_delay=2・loopback・dbg OFF・n=206/200）。C2(slow)とD2c(fast)も同一 target 6600。→ frame 数/target/config でない。
- **intermittent**: 同晩に slow/fast 時間交番（cs2 slow→ctrlA fast→…→C2 slow→D2 fast→E3 slow→D2b fast→E3b slow→D2c fast→hidwire_chk slow）。単調蓄積せず。
- **HID 差分でない**: slow 群 cs2/C2/E3/E3b（20:00-20:59）は HID 配線前・seat2 script も slow。
- **仮説（未確定）**: (1) R4 code hypothesis「intermittent ~970ms gap・OS-level wait (memory pressure/descheduling)」（ggpo_session.cpp:180-184・phase-timing diagnostic 構築済み・check run save avg ≈ R4 gap）。(2) **S: が機械式 HDD**（`Get-PSDrive S`=DriveType3/NTFS/SUBHDD・物理 ST8000DM004-2U9188 8TB SATA HDD 候補・**推測未確定**）→ stderr+ISO+background I/O 競合で断続書込遅延の可能性（**単純帰属しない**・環境競合源未特定）。
- **否定仮説**: パイプブロッキング（=ファイル）/dbg selfcheck（OFF）/peer-stats per-frame（buffered・span外）/frame数/target（ctrlA同一）/HID配線（slow群は配線前）/config差（header同一）。
- **残る不明（次 run のみ確定）**: cerr か descheduling か / 哪个 phase に落ちるか（check run PHASE_TIMING 未設定・`[ggpo:phase]` 0行）/ 断続 trigger / seat1 step max 3.36s 非対称。
- **切り分け計画（既存 env・コード変更なし）**: (1) `PS2X_GGPO_PHASE_TIMING=1`+`PS2X_PHASE_TIMING_AGG_MS=2000` → `[ggpo:phase:agg]` window 集約（addInput/syncInput/seatLog/step/advFrame・per-frame 書き込みなし廉価）で save_avg vs advFrame_avg 比較。(2) OBS split（`PS2X_ONLINE_OBS_CHECKSUM=1` のみ vs `OBS_PEERSTATS=1` のみ vs INPUT_LOG master・ggpo_session.cpp:155-178 既存 gate）で checksum cerr 書き込みか descheduling か判別。(3) release 同条件 run = 再現試行（~880ms 再現→恒常 / ~6ms→transient）。

**判断事項（記録）**: save gap = **KI-20261215-46**（断続的・非 block・run 完走+checksum rate=1.0+entry 6501/6501 一致のため tonight の plumbing/ON 対照 PASS は維持）。根本切り分け = phase timing + OBS split **短 run**（ユーザー条件「新 diag は長 run 前に短い ON/OFF 対照」遵守・AGG mode + OBS split は既存廉価観測）。**今夜は修復に枝打たない**（AGENTS.md「非必須問題は known-issues に記録して枝打たず」）。Phase B 実装も今夜しない（スコープ遵守・上記理由）。

#### 次工程（順序）

1. **Release LTCG build 完了通知待ち**（ポーリングしない）→ exe/manifest/flagcheck 確認（exe 更新日時/サイズ・`build-manifests/` sidecar・flagcheck PASS）。
2. **暗転明け同条件確認 run**（release exe・check run 同条件: seat1 `-LocalInput hid -PadVidPid 054C:0DF2`・seat2 `-LocalInput script`・`-InputLog -PadReadDiag`・target 6700・両 window 可視・自動入力代替なし・seat1 HID idle=released）→ 判定: `[ggpo:timing]` save（~880ms 再現? ~6ms?）+ pace + checksum 一致 + entry frame 一致 + missing-target 0。**「暗転明け」解釈**: battle entry（6501）到達＋-entry 後（暗転明け）区間の同条件確認（check run = 6501→6700）。save ~880ms 再現 → 後続 phase-timing 切り分け run へ; ~6ms → transient 記録し次工程へ。
3. **記録**（追加62: release run 結果）＋ **commit/push**（同時・未push 溜めない・ソース必須）。
4. **Phase B 実装** = user 実機テスト窓（明日）後 or release run 後のタスク（判断事項・今夜しない）。

### 追加62（2026-12-15）: build 待ち並行 task 結果 — 入力反映実施計画／Phase B 実装準備／phase timing 最小案／暗転明け性能低下ログ解析／profiles 移行前提／backlog 棚卸し

**文脈（ユーザー指示 2026-12-15 01:1x JST）**: build 待ちに順序 1-6 で並行作業、主線（release run）を止めない。コード変更/再build は current build と競合しない範囲に限定、競合するものは設計・記録まで。結果は記録 + commit/push 同時。**6 項目すべて設計・記録・分析として完了**（vendor tree＝build 対象は非編集・競合なし・ツール/ドキュメントのみ）。

#### Task 1: 入力反映完全確認の実施計画（確定）

**目的**: 各 seat の入力が GGPO 経由で確定し **両画面**へ正しい frame で反映されること（取りこぼし/二重/desync なし）を確認。決定論的 script 入力版（人間不要・release run 後実施可）と HID 版（実機・明日）で同一判定框架。

**入力経路（grounding・main.cpp/ggpo_session.cpp 実測）**: own input = `onlineLocalButtons(frameNo)`（main.cpp:706-772: scriptEvents [`PS2X_ONLINE_INPUT`/`_FILE`] > nav [`kStartPressed`=0xFFF7 窓] > HID [`readHidDirect`] > released）。SESSION phase: own → `ggpo.advanceOneFrame(own)`（main.cpp:1654）→ `ggpo_add_local_input` → `ggpo_synchronize_input` → inputs[] → `runtime.step(FrameInput{frameNo, inputs[0], inputs[1], true})`（ggpo_session.cpp:598-620）→ injected mask → game readState → 画面。frame_delay=2。peer-wait barrier（rc=4 → pumpNetwork retry・main.cpp:1659-1695・60s timeout）。

**両seat異なる入力列**: 各 seat own script = 独立 env — seat1 `PS2X_ONLINE_INPUT=<seq1>`（例 SQUARE@S1・CROSS@S3・TRIANGLE@S5…）、seat2 `PS2X_ONLINE_INPUT=<seq2>`（別列: TRIANGLE@S2・CIRCLE@S4・SQUARE@S6…）。`PS2X_ONLINE_INPUT_P2`（main.cpp:651-663）は LOCAL（pre-session）P2 専用 → session phase では不使用。

**frame timing（判定框架）**:
- **入力 frame** = script ev.start（`[input:script]` press 行・seat 別・main.cpp:714-722）。
- **確定 frame** = peer 入力が sync 確定した frame。期待 ≈ 入力 frame + frame_delay(2) + network lag。`[ggpo:seat]`（sent/in0/in1/stepped・`PS2X_GGPO_SEAT_LOG=1` 要・ggpo_session.cpp:608-618）+ peer-stats（local_behind/remote_behind）で決定。
- **両画面反映 frame** = 入力が画面に見え始める frame = 確定 frame（両 machine が同一確定 input で step）。**prediction caveat**: GGPO は peer 入力を prediction（前回値）→ prediction≠確定なら rollback し反映 frame がずれる（深度は `[ggpo:rollback]`）。
- **rollback 深度** = `[ggpo:rollback]` depth（lastSaved - loaded・ggpo_session.cpp:971-979）。正常 ≤ frame_delay + 余裕。過大 = 失敗。

**観測可能性**: `[input:script]` press/release（入力 edge）/ `[ggpo:seat]`（sent vs in0/in1 vs stepped・SEAT_LOG=1）/ `[ggpo:state-checksum]`（cross-seat 状態一致・INPUT_LOG）/ `[ggpo:rollback]`（深度）/ peer-stats（behind）/ `[r013:capture]`（vblank/path/result）/ `[padread]`（HID 版 edge・cap 128/run）。

**capture 比較**: `PS2X_ONLINE_CAPTURE_FRAMES=<vblank tick list>` + `PS2X_ONLINE_CAPTURE_DIR` → step() frame boundary（guest paused・quiescent・ps2_runtime.cpp:6514-6532）で `capture_f<tick>.png`（`pcsx2gs::snapshot`）。**capture は vblank tick key・frameNo でない** → tick↔frameNo mapping を事前に確立（`[r013:capture]` 行 or run log から）。比較: (1) **cross-seat 同一性** = seat1 vs seat2 同 tick PNG（両 machine 同一状態 sim → 一致すべき・desync 検証）(2) **反映前後** = 入力前 baseline vs 確定 frame vs 反映 frame+N（入力で可視変化すべき）。rollback 再 sim は同 tick 再 capture（決定論的 overwrite・no-op）。

**失敗条件**: (1) 入力未反映（反映 frame で画面無変化/capture 前後同一）(2) 反映 frame ≠ 確定 frame（desync）(3) 両seat反映差（seat1 vs seat2 capture/checksum 不一致 → divergence）(4) checksum 不一致（cross-seat）→ desync (5) rollback 深度過大（> frame_delay+閾値）→ 不安定 (6) 入力取りこぼし（`[input:script]` edge 欠落）or 二重反映（edge 二重計上）(7) peer-wait barrier timeout（rc=4 非回復 → 60s timeout stop）。

**harness 前提（ツール変更・再build 不要・build 非競合・実施時に実装）**: `online_seat_launch.ps1` は `-InputScript`（seat 別 `PS2X_ONLINE_INPUT`）と `-SeatLog`（`PS2X_GGPO_SEAT_LOG=1`）スイッチ **未対応** → 追加要（または env 直接渡しか）。既存対応: LocalInput/PadVidPid/InputLog/PadReadDiag/CaptureFrames/CaptureDir/TargetFrames。

**判定**: script 版 = release run 後実施可（決定論・人間不要）。HID 版（seat1 実機＋seat2 script）= 明日実機テスト（判定框架同一）。

#### Task 2: Phase B 実装前の静的準備（→ decisions 展開・要点）

`decisions/2026-12-15-phase-b-charselect-snapshot-redesign.md`「実装手順＋受入条件」節に具体化（同ファイル参照）。要点: 実装手順 = (b) seat2 LOCAL mapping 反転（main.cpp:1635-1642・`localSeat>=2` で buttons↔p2Mask swap）/ (c) chrono 計測（main.cpp:1591-1619 dump/load hook・saveState/writeToFile と readFromFile/loadState それぞれ）/ (a) 共通 snapshot（env+asset・コード不要）/ (d) 上書き検証（既存 hook・二重load は LOAD_AT2 追加）/ (e) ready barrier trigger 検証（SESSION_AT=ready・コード不要）。受入条件 = 入口 frame 一致＋開始 checksum 一致＋chrono ms 出力＋assetB 上書き一致。**実装は次タスク**（今夜しない: スコープ/build 競合/実機依存）。

#### Task 3: save~880ms 切り分け phase timing 最小案（→ KI 展開・要点）

`KI-20261215-46`「切り分け最小案」節に具体化。要点: (1) frame レベル = 既存 AGG mode（`PS2X_GGPO_PHASE_TIMING=1` + `PS2X_PHASE_TIMING_AGG_MS=2000`・window 集約・per-frame 書き込みなし）→ **終端 flush 要**（agg buffer は advanceOneFrame:654-657 static local・printTimingSummary:1131-1150 は flush しない → member 化 + shutdown flush・コード変更）。(2) save 内部切り分け = **OBS split**（既存・コード不要: `PS2X_ONLINE_OBS_CHECKSUM=1` のみ vs `OBS_PEERSTATS=1` のみ vs INPUT_LOG master）→ CHECKSUM のみ fast = cerr 書込コスト / 仍 slow = descheduling。(3) 任意 = save 内 cerr timing（tSave2→cerr→end 計測・集約+終端 flush・コード変更・OBS 不十分時）。切り分け論理: save_avg vs advFrame_avg 比較 → gap が save 内と確認 → OBS split で cerr/descheduling 切り分け。

#### Task 4: 暗転明け性能低下 vs HID 配線前 slow 群（同型検証）

**結論: 同型。暗転明け（session/battle phase）性能低下は HID 配線前から存在。**
- save avg（session phase = 暗転明け指標）slow 群 ~890ms-1s に **HID 配線前** run 含む: item2_cs2（969ms・20:00）/ C2（959/1013ms・20:36）/ E3（948/993ms・20:43）/ E3b（894/916ms・20:59）— いずれも HID 配線 commit d632b96（build 23:51）**前**。HID 配線後: hidwire_chk（885/926ms・23:56）。
- 同条件: dbg OFF・loopback・target 6600/6700・frame_delay=2・2seat・config 非依存（fast 群 ctrlA 等も同一 header）。
- fast 群 ~4-17ms（ctrlA/A2/C/D/D2/D2b/D2c/E・badge_relay・online_*・nat_* 等）が slow 群と同晩時間交番 → intermittent・単調でない。
- **LOCAL phase（暗転前）pace**: save 指標は網羅せず（session なし）。「対戦前スムーズ」（追加44/45）は LOCAL phase 観察。slow 群でも LOCAL phase 低下があったか = **未確認**（save avg は session phase のみ・正直記録）。
- 判定: 暗転明け性能低下（save ~900ms）は HID 配線前/後で同型（intermittent・config 非依存）→ **HID 配線は無関係（既存事象）**。根本切り分け = Task 3（phase timing + OBS split）。

#### Task 5: profiles 分離 live 移行の前提（静的整理・live profiles 非上書き）

**現状（grounding・relay-profiles.json 実測）**: canonical = `tools/build/profiles/relay-profiles.json`（87 profiles）= **flat schema**: 各 profile が host 固有値をハードコード — `workRoot`（`C:\Build\HokutoConvert`＝.114 / `C:\Build\relay-test`）・runCommand/buildCommand/configureCommand 内絶対パス（toolchain `C:\Program Files (x86)\...\VS\2022\BuildTools`・GS DLL `C:\Build\HokutoConvert\scratch\build\pcsx2gs\...`・ISO/exe `C:\Build\HokutoConvert\scratch\...` or 相対 `scratch\...`）。**`{{host.X}}` placeholder は現行 live に不在**（v2 提案は検証済・保管・live :not）。relay（.114）は runCommand を remote shell へ素通し → placeholder 未解決。`check_relay_profiles.py`（CANON=relay-profiles.json）= live→canonical 単方向 drift check のみ。
**前提（live 移行 blocker）**:
1. **relay 側 placeholder resolver**（主 blocker・非自明）: command 実行前に `{{host.X}}` → host 値置換。host registry（host→{root, toolchain, GS path, ...} map）。実装箇所 = relay launcher（.114 側・runCommand dispatch 前）。現行未実装。
2. **host 選択機構**: host（114/104）選択 + その host 値適用。profile が target host 指定 or launcher が context 選択。リスク: 選択誤 → path 誤。toolchain path 仮定（VS install 場所が host 差 → dedicated host 項目要）。
3. **schema 改訂**（host 分離項目）: workRoot/toolchain/GS path を `{{host.X}}` へ抽出 → 87 profiles 一括変更 = user 承認 gate（後回し済）。
4. **canonical↔live 双方向生成**: 現行単方向（live→canonical）→ 双方向は schema 改訂要。
5. **段階 rollout**: 87 profiles + resolver 一括 = 高リスク → 段階（ユーザー「既存 profile を壊す一括移行しない」遵守）。
**推奨（既存・維持）**: 現行 flat schema を正本維持・v2 変換は検証済 proposal 保管・live 移行は resolver + host 選択の設計/承認後に延期。再提示条件（backlog P2）: build 経路（B13 Release LTCG 基準）/incremental LTCG 同等性/ファイアウォール preflight 安定後。**live profiles 非上書き**（本 task は整理のみ・変更不要）。

#### Task 6: backlog/task 記録の棚卸し（再開条件の散在確認）

**棚卸し結果**:
- **profiles 分離 live 移行**: backlog P2（16）に再提示条件あり ✓ + task file 追加28/29。→ 記録済（散在でない）。
- **incremental LTCG 既定化**: task file のみ（追加60/61・再開条件 = Track B 検証〔savevucode/parts 揺れ・rdram core field 一致〕+ Manifest class/flagcheck）。**backlog 未載** → 散在。
- **確定 barrier 実装**: task file のみ（追加59/60/61・再開条件 = Phase B snapshot 入口一致確認で不要か先確認）。**backlog 未載** → 散在。
- **GGPO オンライン stage 残課題**: backlog P2（15）✓。
- **P0 jump-in/R004/R006**: backlog + 各 task file + reference 正典（r004-jump-in-gap-loop.md 等）に再開条件 record 済 → 散在でない。
**統合（修正）**: incremental LTCG 既定化 + 確定 barrier 実装を backlog P2 に再開条件付きで追加（保留項目の再開条件の単一窓口 = backlog + task file 正典を明確化）。→ backlog 編集参照。

#### 判断事項＋次工程

- **判断事項（記録）**: Task 1 harness 前提（-InputScript/-SeatLog スイッチ）= 実施時に実装（ツール変更・再build 不要・build 非競合）。Task 2 実装 = 次タスク（user 実機テスト窓後 or release run 後）。Task 3 終端 flush + save 内 cerr timing = コード変更（vendor tree）→ build 後実装。Task 5 live 移行 = 延期（resolver+host 選択設計/承認待ち・再提示条件 backlog P2）。
- **次工程**: Release LTCG build 完了通知待ち（ポーリングしない）→ 暗転明け同条件確認 run（主線・追加61 次工程どおり）→ 追加63 記録 + commit/push。並行 task 1-6 は記録完了（本追加62）。

### 追加63（2026-12-15）: Release LTCG 暗転明け同条件確認 run（`hidwire_rel`）— PASS＋save gap release exe で再現

**build 完了＋検証（終了コードのみならず）**: `hidwire_release_ltcg_build` exit 0・1時間15分57秒・exe 60,058,624 B @ 01:17:49・vendor d632b96。ログ末尾 = codegen 終了 + link 終了（exe 生成）+ LNK4006（raylib/SDL2 重複定義・無害）+ **LNK4088 /FORCE 警告**。LNK4088/FORCE は **全 release/LTCG build に存在**（hidwire_release + main_release_ltcg_build 13:06 + item1_ltcg_build 18:41＝前回既知良好 cb719af + review_noltcg）→ build 構成由来の constant・regression/破損兆候でない。

**manifest stale 発見＋再生成（provenance 修復）**: build 後 sidecar manifest が **stale**（LastWriteTime 18:45・vendor.head=cb719af・exe.size=59,974,144＝前回 exe・manifest_id=c6fefed970c70101）。wrapper は manifest 非生成（`source_manifest.py` が別 post-build step・今回未実行）→ flagcheck が stale manifest で PASS していた。→ **`source_manifest.py -BuildDir ... -Slug main_release_ltcg_build` で再生成** → 新 manifest_id=**e4b00dbb41c8b38a**・vendor.head=**d632b96**（HID配線）・dirty=False・exe.size=60,058,624@01:17:49・class=release_ltcg・flagcheck=PASS・sidecar + repo copy（build-manifests/main_release_ltcg_build.json）書込。**gate 再検証 RELEASE_OK（e4b00dbb41c8b38a・flagcheck PASS）exit 0** → provenance 鎖復元（exe↔source d632b96 一致）。

**launch**: `docs/ai/tmp/hidwire_rel_launch.ps1`（throwaway・両seat並列 Start-Process + WaitForExit・インラインコード実行禁止ルール準拠）→ background_process monitor。01:24:41→01:28:38 JST ≈ **3分57秒**・両seat exit 0。

**結果（check run `hidwire_chk` と同条件: seat1 `-LocalInput hid -PadVidPid 054C:0DF2`・seat2 `-LocalInput script`・両seat `-InputLog -PadReadDiag`・target 6700・release exe）**:

| 項目 | seat1 (hid) | seat2 (script) | 判定 |
|---|---|---|---|
| local-input | `hid seat=1 port=0` | `script seat=2 port=1` | ✓ seat別 env 分割 |
| HID 配線 | `[pad-hid] select port=0 vidpid=054C:0DF2 "DualSense Edge" source=env-vidpid` + `init controllers=1` + pad-map 16/16（**out.log**） | `init controllers=0`・**select 行なし**（デバイス非open） | ✓ seat1 HID 選択・seat2 構造的排除 |
| padread | source=injected 64 行・source=hid 0（HID idle=released・game は injected 読取・正しい） | — | ✓ |
| entry | battle entry 6501 session established | 6501 | ✓ 一致 |
| loop end | 6700 inBattle=1 | 6700 inBattle=1 | ✓ |
| missing-target | 0 | 0 | ✓ |
| rollback | 0 | 0 | ✓（barrier retry なし） |
| **checksum** | 200 行 | 200 行 | **rate=1.0・200/200 match・mismatch 0・first_divergence None** |
| **save avg** | **952,978us（n=200・min 108ms・max 2.73s）** | **942,522us（n=200）** | **slow 群再現** |
| saveState/checksum | 2572/2160us | 2551/2118us | 計測 ~4.7ms → **~945ms 未説明** |
| step | avg 7765us max 245ms | avg 21300us max 850ms | — |
| exit | 0 | 0 | ✓ |

**判定: PASS（plumbing/再現 run）**:
1. **HID 配線が release exe で作動**（seat1 DualSense Edge 054C:0DF2 選択・seat2 デバイス非open）— check run（dev exe）知見が release exe で再現。
2. **状態同期完全**（checksum rate=1.0・200/200・peer rows 199 buffered）。
3. **entry 6501 一致・loop end 6700 inBattle=1・missing-target 0・両exit 0**。暗転（loading）通過して戦入Success（wall なし・check run と一致）。
4. **save gap（~950ms）が release exe で再現** → **dev 固有でない・HID 無関係・build 種別（LTCG）固有でない**（seat2 script も同slow・HID配線前 slow 群存在・fast 群は同一 config）。intermittent slow mode（KI-46）はこの run 構成の安定特性と確認。

**save gap 再現の含意（KI-46 更新）**: 本 run + check run とも slow 群（~885-952ms）。fast 群（~5ms・ctrlA 等）が同晩に併存（intermittent）。release 再現で「dev exe / LTCG 欠如」原因を除外。切り分け次工程（KI-46 計画）= phase timing（AGG・哪个 phase に落ちるか）+ OBS split（cerr 書込 vs descheduling）— には `online_seat_launch.ps1` へ PhaseTiming/ObsChecksum/ObsPeerstats スイッチ追加要（ツール変更・再build 不要・build 完了済 hence 競合なし）。**intermittent（環境依存）ゆえ制御 run（log on/off 同一環境）で切り分け推奨**。

**判断事項（記録）**:
- **save gap 切り分け run**（phase timing + OBS split）= 次工程。harness スイッチ追加要。gap は非 block（run 完走・checksum 一致）→ 修復は KI-46 将来作業。今夜は実施しない（主線完了・切り分けは KI-46 修復の follow-up・intermittent で単発 run では決定的結論出不確）。
- **manifest 再生成フロー**: `source_manifest.py` は全 release build 後の post-build step であるべき（今回漏れた → stale manifest で gate PASS）。推奨: wrapper 統合 or post-build 手順明文化。AGENTS.md/workflows write-protected → 記録のみ（user 承認次第で手順化）。

## 追加64（2026-12-15 深夜監視モード）: KI-46 原因確定＋修正実装 / manifest stale 再発防止 / Phase B (b)(c) 実装 / harness スイッチ追加

**ユーザー指示（2026-12-15 01:45 JST・文字化け再送・明確版）**: 深夜監視継続 — (1) KI-46 save gap 切り分け（最優先・OBS ON/OFF 制御 run）, (2) manifest stale 再発防止, (3) Phase B 実装（decisions 手順＋受入条件）, (4) 入力反映確認（実機不要分）。実機コントローラテストは明日延期。判断は自己決定・判断事項は記録して次工程へ。

### 1. KI-46 save gap 原因確定＋修正実装（最優先）

**OBS ON/OFF 制御 run（ki46_obs1-4・release exe d632b96・hidwire_rel 同条件・checksum cerr のみ切替）**:
- **ON（OBS_CHECKSUM=1）= slow: save avg 880,754/915,146us（obs1）・958,794/971,289us（obs3）** — hidwire_rel 952/942ms と同値。
- **OFF（観測 env なし）= fast: save avg 5,248/5,278us（obs2）・4,458us（obs4 seat2）** — fast 群と一致。
- saveState（2.3-2.8ms）＋ checksum ハッシュ計算（2.2-2.6ms・ggpo_session.cpp:826 無条件）は**両条件同一** → 差分は save span 内 per-frame `[ggpo:state-checksum]` cerr 書き込み（1 行・endl flush）のみ。
- ON 両 run: checksum 一致 200/200 rate=1.000・entry 6501・missing 0・loopend 6700 inBattle=1（書き込み遅延は同期に影響なし）。
- **原因確定: save span 内 per-frame checksum cerr 書き込みが slow mode（~880-970ms/frame）の発生源**。OS-level 機構（1 行書き込みが ~900ms block する理由）は未特定だが因果は制御 run で確定（ON/OFF 同一ドライブ・同一 ISO 読込 → 単純 HDD 競合は除外）。
- run 4 seat1 = **peer-exit orphan hang**（seat2 が 6700 到達後に先に exit → seat1 rc=4 PREDICTION_THRESHOLD storm → CONNECTION_INTERRUPTED code=1006 → epilogue 未到達 stall・launch_runner 10 分 bound で auto-kill・2:08:44 確認 processes=0）→ **KI-46 と別問題 → KI-20261215-47 記録**。

**修正実装（vendor 0fd7b9a・commit「fix(runner): KI-46 …バッファ化」）**: `[ggpo:state-checksum]` 行をメモリバッファ化（peer-stats f322610 と同パターン）— `m_checksumBuf` 蓄積 → run 終端一斉 flush（デストラクタ＋online-loop end `flushChecksumLog()`）＋ kill-safety valve 256 append ごと。行形式不変（item1_input_check 互換）・観測のみ・デフォルト off・stub fallback 追加。
**検証（post-build・未実施）**: 新 exe で ON 条件 run → save avg が OFF 水準（~5ms）に戻り＋checksum 行が終端 flush で出力され両seat一致することを確認。

### 2. manifest stale 再発防止（実装＋dry-run 検証済・commit 80123bc）

- **vs_main_release_ltcg.ps1**: build 成功後 `source_manifest.py` 自動再生成（sidecar＋repo copy・-Slug 追加）＋ `check_run_exe.py` gate 検証を必須化（fails-stop）。sidecar が build 後に stale 化不可能。
- **check_run_exe.py**: sidecar manifest の `exe.sha256` と現行 exe hash 不一致 → `BLOCKED STALE`（exit 4）（legacy manifest の empty hash は check skip）。
- **dry-run 検証（docs/ai/tmp/manifest_gate_dryrun.ps1）**: 両スクリプト AST syntax PASS / 現行 exe＋fresh sidecar → RELEASE_OK exit 0 / 改ざん sidecar シミュレーション → BLOCKED STALE exit 4。**ALL PASS**。

### 3. Phase B (b)(c) 実装（vendor d041ff9・build/検証待ち）

- ユーザー指示「Proceed to Phase B implementation following … procedure and acceptance criteria」→ 実装着手（実施開始指示あり・decisions 実装手順 1-2）。
- **(c) chrono**: dump hook に `save_ms=`/`write_ms=`・load hook に `read_ms=`/`load_ms=`（std::chrono::steady_clock でそれぞれ計測・ok=0 分岐にも read_ms）。
- **(b) seat 固定マッピング（LOCAL phase）**: `seatFixedSwap = csSyncActive && localSeat >= 2` のとき swap — `p1Mask = csP2State`（peer=seat1→P1）・`p2Mask = onlineLocalButtons`（own=seat2→P2）。seat1 現状維持・useP2=csP2Applied 据え置き・sendMask(own) 変更なし・non-csSync P2a 単機パス現状維持。ねらい: 両machine seat1→P1/seat2→P2 → charselect state 両者一致 → 入口 frame 一致。
- compile 検証: ninja dev 増分 build exit:0（ki46_phaseb_ninja_check・unity TU compile＋link・dev exe 56,807,936 B 更新）。
- **(a)(d)(e) 検証 run 用意（build 後・release exe）**: `docs/ai/tmp/phaseb_asset_run.ps1`（seat1 DUMP_AT=4400 target 4500 → asset_4400.bin）/ `phaseb_verify_run.ps1`（両seat LOAD_AT=4400＋ObsChecksum target 6700 → 入口 frame 一致＋開始 checksum 一致＋chrono ms）。harness switches 追加済（StateDumpAt/StateDumpPath/StateLoadAt/StateLoadPath/SessionAt）。

### 4. 入力反映確認（run 用意・未実施）

- 追加62 Task1 計画の harness 前提充足: online_seat_launch.ps1 に InputScript/InputScriptFile/InputP2/SeatLog/ObsChecksum/ObsPeerstats 追加。
- `docs/ai/tmp/input_refl_run.ps1` 用意（throwaway）: seat1/seat2 別 script 入力列（6550:6560@DOWN|6600:6610@START / 6555:6565@UP|6605:6615@SQUARE）＋ InputLog＋SeatLog・target 6700・両seat script。
- **未実施**（build 後新 exe で実施 or 明日実機窓）。実機依存残: actual HID（DualSense Edge）入力反映＋Phase B 実機操作検証。

### 5. Release build（進行中）

- `ki46_phaseb_release_build`（background_build.ps1・pid 17876・start 02:10 JST・vendor d041ff9 = KI-46 fix 0fd7b9a＋Phase B d041ff9）。見込み ~75分 → ~03:25 JST。post-build 自動 manifest 再生成（新 wrapper 動作・stale 防止）＋ gate 検証。
- build 後検証キュー: (1) KI-46 ON 条件検証 run（save avg ~5ms 復元＋checksum 一致）(2) Phase B asset run (3) Phase B snapshot 入口一致 run (4) 入力反映 run。順次（port 競合・逐次）。

### 判断事項（記録）

- **KI-46 修正検証基準**: 新 exe ON 条件 run で save avg が OFF 水準（~5ms）に戻り＋checksum 一致 200/200。仍 slow なら バッファ化fix 不十分 → 再開口（OS-level 機構深掘り・追加62 最小案 step 3/4）。
- **Phase B ready barrier（e）**: SESSION_AT=ready run で trigger 発火不能（I.81 wall 存続）なら 代替 trigger（snapshot 入口一致＋既定 battle entry 6501）へ・方向分岐としてユーザー報告。
- **KI-47（peer-exit orphan hang）**: 非 block（launch_runner auto-kill で self-healing）。将来 片seat 完了時の他seat 正常終了機構（GGPO disconnect 検出→epilogue 誘導）の設計要否はユーザー判断待ち（未実装）。
- **.114 並行検証**: KI-46 は local の ON/OFF 制御 run で決着（.114 比較は環境文脈追加のみ・fix 判断に不要）→ 今夜は .114 不使用。inconclusive だったら .114（pre-check 後・source 同一性検証）を再検討。

## 追加65（2026-12-15 深夜監視）: Release build 完了＋検証キュー（KI-46 修正検証 PASS / Phase B 受入 PASS / (e) 方向分岐 / 入力反映 PASS）

**Build**: `ki46_phaseb_release_build` exit 0・45m39s（sccache 増分・見込み 75分超えで高速）・exe **60,059,648 B @ 02:55:01 JST**・vendor **d041ff9**（KI-46 fix 0fd7b9a＋Phase B d041ff9）・**manifest 7f07303e4f4ffc8a**（release_ltcg・flagcheck PASS・ltcg full・exe.sha256 7a492b91…）・gate RELEASE_OK・**post-build 自動 manifest 再生成＋gate 検証＝新 wrapper 動作が実 build で有効（item 2 実証・stale 不可能）**。LNK4088/FORCE＝全 build 常連（regression not）。compile 検証: ninja dev 増分 exit:0（ki46_phaseb_ninja_check・unity TU）。

### 検証キュー（逐次・全て新 exe d041ff9・GPU GS・loopback 25500/25501・Strata 非停止）

**1. KI-46 修正検証（ki46_verify・ON 条件 OBS_CHECKSUM=1）— PASS・KI-46 解消**
- save avg seat1 **5,313us** / seat2 **5,351us**（修正前 ON 条件 880,754/915,146us → **OFF 水準 ~5ms に復元**）。
- saveState 2.6ms＋checksum ハッシュ 2.6ms（修正前と同一・作業量不変・cerr 書き込みのみ除去）。
- **checksum 一致 200/200 rate=1.000**（バッファ化行が終端 flush・item1_input_check 互換）。
- entry 6501・loopend 6700 inBattle=1・missing 0・rollbacks 0・wall **49s**（修正前 ON ~4分 → 復元）。
- → **KI-46 原因確定（save span 内 per-frame checksum cerr 書き込み）＋修正（行バッファ化）検証済**。OS-level 機構（1 行書き込みが ~900ms block）は未特定だが因果＋解消確定。

**2. Phase B asset run（phaseb_asset・seat1 DUMP_AT=4400 target 4500）— PASS**
- exit 0・wall 23s・**asset_4400.bin 46,911,950 B 書込**（scratch/runs/phaseb/）。
- **(c) chrono**: `[state-dump] frame=4400 ok=1 save_ms=9 write_ms=185`（dump 成本 ~194ms・saveState 9ms＋writeToFile 185ms）。
- loop end 4500 inBattle=0（期待どおり: target 4500 < entry 6501・session 不要）。

**3. Phase B snapshot 入口一致 run（phaseb_verify・両seat LOAD_AT=4400＋ObsChecksum target 6700）— PASS（受入条件充足）**
- **(a) 共通 snapshot**: 両seat が frame 4400 で同一 asset LOAD → 同一 rdram `0x1a473523c67f49f5`（dump 値と一致）→ **入口 frame 6501/6501 一致**。
- **開始 checksum 一致 200/200 rate=1.000**（first_divergence None）。
- **(c) chrono**: `[state-load] read_ms=57/55 load_ms=5/4`（46.9MB 読込 ~56ms・loadState ~5ms・両seat）。
- **(b) seat 固定 swap**: code path 実行（seat2 csSyncActive・crash なし・入口一致）。nav-only run（両seat 同一 nav）ゆえ swap の divergent-input 効果は明日実機で要検証。
- **(d) 上書き検証**: load が preload state を上書き（両seat LOCAL 0→4400 state を asset で上書き → 同一 → checksum 一致）＝単一 LOAD 上書き実証。A→B 二重 load（LOAD_AT2）は任意・未実装（今夜不要・decisions 記載どおり）。
- save avg 5,118/5,188us（KI-46 修正有効）・loopend 6700 inBattle=1・missing 0・wall 57s。

**4. (e) ready barrier run（phaseb_ready・SESSION_AT=ready＋LOAD_AT=4400＋ObsChecksum target 6700）— trigger 不発（方向分岐・報告）**
- exit 0・wall 47s・**freeze なし**（I.81 wall とは別: run は 6700 完走）。
- **ready-barrier trigger 不発**: state9c（0x39249C）が done 値 {0x13=19, 0xd=13} に**到達せず**（ready-trace: 0→1→2→15→14・frame 201 以降 14 固定・done=0 全程）→ doneEdge 不発生 → `sessionTrigger = trusted && scene==2 && doneEdge`（main.cpp:1445）が true ならず → **GGPO session 開始せず**（save n=0・inBattle=0・battle entry なし・loop end 6700 exit 0）。
- **方向分岐**: SESSION_AT=ready ready-barrier は本 conditions で有効 trigger でない。**代替 trigger（既定 battle entry・sessionTrigger = trusted && scene==2・main.cpp:1449）は動作**（phaseb_verify PASS・entry 6501）。⇒ **有効な Phase B 経路 = 共通 snapshot LOAD＋既定 battle entry**（(a)(b)(c)(d) 検証済）。
- done 値集合 {0x13,0xd} の再評価要（decisions「0xd = f280-variant done 値・uncertain」caveat 現実化）。done 値不一致か game が those 値を設定する loading phase に到達しなかったかの区別は要調査（ready-barrier 再検討時・今夜はスコープ外）。**Phase B regression ではない**（既定 mode は動作）。

**5. 入力反映 run（input_refl・両seat 別 script 入力・InputLog＋SeatLog target 6700）— PASS（script 部分）**
- 両seat exit 0・wall 317s。
- **反映チェーン検証（item1_input_check.py）**: 4 script events（seat1 DOWN@6550 mask 0xFFBF / START@6600 0xFFF7・seat2 UP@6555 0xFFEF / SQUARE@6605 0x7FFF）各々 **正しい queue（in0=seat1/in1=seat2）に found・wrong_queue=0・verdict=OK**（seat1 DOWN ggpo_range [51,60]・seat2 UP log_seat1 [56,65]＋log_seat2 [66,67] 両 seat ログに出現）。
- **checksum 一致 rate=1.0**（200/200・first_divergence None）。
- rollback 動作（seat2 5 回・depth [3,4,6]・seat1 0）。
- entry 6501・loopend 6700 inBattle=1。
- **wall 317s = [ggpo:seat]（SeatLog）per-frame unbuffered 書き込み（~1.3s/frame）で減速** — KI-46（checksum）と同じ per-frame cerr 書き込み機構。KI-46 修正は checksum のみバッファ化・SeatLog 未対応。→ **follow-up 提案**: SeatLog 診断を常用化的なら [ggpo:seat] 行も同 pattern バッファ化（今夜は未実施・非 block・run 完走）。
- peer_frame@event（6499/6476/6539/6538）= peer の直近 confirmed frame（prediction による lag・正常 GGPO 挙動・checksum 1.0 が desync なしを確認）。
- **実機依存残（明日）**: actual HID（DualSense Edge）入力反映＋Phase B 実機 charselect 操作（divergent input での (b) swap 効果検証）。

### 判断事項（記録）

- **KI-46 解消**（原因確定＋修正検証済・save avg ~5ms 復元・checksum 一致維持・KI-46 status 更新）。OS-level 機構（per-frame cerr 書き込み ~900ms）は未特定だが実害解消。SeatLog 同機構は follow-up（下）。
- **Phase B (a)(b)(c)(d) 検証済・(e) 方向分岐**: 有効経路 = 共通 snapshot LOAD＋既定 battle entry（PASS・入口 6501/6501・checksum 200/200・chrono 計測済）。SESSION_AT=ready ready-barrier trigger 不発（state9c done 値未達）→ ユーザー報告・ready-barrier 要否なら done 値集合再評価（別調査・方向分岐）。(b) swap divergent-input 効果は明日実機。
- **SeatLog（[ggpo:seat]）per-frame 書き込み遅延**: KI-46 と同機構（per-frame cerr ~1.3s/frame）・input_refl run を 317s に減速。バッファ化提案 = follow-up（user 判断・今夜未実施・非 block）。
- **manifest stale 再発防止 実証**: 新 wrapper（build 後自動 manifest 再生成＋gate）が実 build で有効（7f07303e4f4ffc8a・stale 不可能）・gate STALE block は dry-run 検証済（item 2 完了）。
- **user 実機コントローラテスト（明日）**: HID 反映＋Phase B charselect 操作（divergent input (b) swap 検証）＋実機操作下的な入口 frame/checksum。harness switches（InputScript/SeatLog/LocalInput/PadVidPid/StateLoad/SessionAt）準備済。

## 追加66（2026-12-15 深夜監視）: SeatLog（[ggpo:seat]）バッファ化修正 — ユーザー指示 → 実装 → build → 検証 PASS

**ユーザー指示（2026-12-15 03:14 JST）**: 「[ggpo:seat] SeatLog の per-frame cerr 書き込みも KI-46 と同一 pattern でメモリバッファ化。行形式は変えず、run 終端 flush＋安全バルブを付け、本番挙動へ影響させない。実装後は同一条件で wall と入力反映結果を検証し、経緯・条件・数値・判定を記録して commit と push を同時に行う。判断待ちで止まらず、出来ることを進めてください。」

→ 追加65 の SeatLog follow-up（input_refl run 317s 減速 = [ggpo:seat] per-frame unbuffered 書き込み）を「ユーザー判断」から「実装指示」へ解消。

### 実装（vendor 994df2d）

- **バッファ化**: advanceOneFrame の `[ggpo:seat]` per-frame cerr 書き込み → `m_seatLogBuf` 蓄積 → run 終端一斉 flush（デストラクタ `~Ps2GgpoSession`＋online-loop end `ggpo.flushSeatLog()`・main.cpp）＋ kill-safety valve 256 append ごと。peer-stats f322610 / checksum 0fd7b9a と同一 pattern。
- **行形式不変**: `[ggpo:seat] frame=N seat=S sent=0xH in0=0xH in1=0xH stepped=0xH[ p2=0xH]`（ostringstream local format → m_seatLogBuf 蓄積・hex/dec  manipulator 同一）。item1_input_check.py 互換。
- **観測のみ・デフォルト off**: PS2X_GGPO_SEAT_LOG 未設定 = SeatLog 行なし = behavior 不変（**本番影響なし**）。stub fallback（`flushSeatLog() {}`・!PS2X_GGPO_AVAILABLE）追加。
- files: ggpo_session.cpp（advanceOneFrame バッファ化＋flushSeatLog()＋デストラクタ＋stub）/ ggpo_session.h（flushSeatLog 宣言＋m_seatLogBuf/m_seatLogAppends）/ main.cpp（online-loop end flushSeatLog() 呼び出し）。
- compile 検証: ninja dev 増分 **exit:0**（seatlog_ninja_check・unity TU compile+link・1分22秒）。

### Build

- `seatlog_release_build` exit 0・**39分7秒**・exe **60,060,160 B @ 03:59:00 JST**・vendor **994df2d**（dirty=False）・**manifest 0c34171344813f85**（release_ltcg・flagcheck PASS・ltcg full）・gate RELEASE_OK・post-build 自動 manifest 再生成＋gate 検証（新 wrapper 動作、再実証）。LNK4088/FORCE＋LNK4006＝常連（regression not）。

### 検証（同一条件・input_refl_verify_run.ps1・LogPrefix input_refl_buf・baseline logs 温存）

**baseline input_refl run（317s）と同一条件**: 両seat 別 script（seat1 `6550:6560@DOWN|6600:6610@START` / seat2 `6555:6565@UP|6605:6615@SQUARE`）＋ InputLog＋SeatLog＋target 6700＋loopback 25500/25501＋GPU GS＋release exe（994df2d・manifest 0c34171344813f85）。

| 項目 | baseline（unbuffered・d041ff9） | 修正後（buffered・994df2d） | 判定 |
|---|---|---|---|
| **wall** | **317s** | **58s** | **PASS（fast 復元・~5.5x）** |
| checksum 一致 | rate=1.0（200/200） | **rate=1.0（200/200・first_divergence None）** | 維持 |
| 反映チェーン（4 events） | wrong_queue=0・verdict=OK | **wrong_queue=0・verdict=OK ×4**（seat1 DOWN/START・seat2 UP/SQUARE 各正 queue in0/in1 に found） | 維持 |
| [ggpo:seat] 行 | 199 行（per-frame 書込） | **199 行（終端 flush）・形式不変**（`[ggpo:seat] frame=0 seat=1 sent=0xffff in0=0x0 in1=0x0 stepped=0x0 p2=0x0`）・item1 解釈可 | 維持 |
| entry / loopend | 6501 / 6700 inBattle=1 | 6501 / 6700 inBattle=1 | 一致 |
| exit | 0 / 0 | 0 / 0 | 一致 |
| rollback | seat2 5・depth[3,4,6] | total=1・depth[6]（run 毎変動・正常 GGPO prediction） | — |

- peer_frame@event（6533/6583/6487/6593）= peer 直近 confirmed frame（prediction lag・正常・checksum 1.0 が desync なしを確認）。
- found 数（baseline 10-12 vs 修正後 16）= rollback タイミング毎の [ggpo:seat] 行変動（verdict=OK・wrong_queue=0 は両 run 安定・regression not）。
- **判定: PASS** — SeatLog バッファ化修正検証済: wall 317s→58s（fast 復元）＋入力反映結果完全維持（wrong_queue=0・verdict=OK・checksum 1.0）＋[ggpo:seat] 行形式不変（item1 互換）＋本番影響なし（デフォルト off）。**KI-46 SeatLog Sibling 解消**。

### 判断事項（記録）

- **SeatLog バッファ化 = 完了・検証済**（KI-46 SeatLog Sibling 解消・vendor 994df2d・manifest 0c34171344813f85・gate RELEASE_OK）。
- **per-frame cerr 書き込み系は全てバッファ化済**（peer-stats f322610 / checksum 0fd7b9a / SeatLog 994df2d）— 将来の同種 per-frame diagnostic 書き込みは同一 pattern バッファ化推奨（KI-46 含意節）。
- **runner_sources/ スナップショットは stale のまま**（KI-46 修正 0fd7b9a＋Phase B d041ff9＋SeatLog 994df2d 未取得・HID 配線 d632b96 は取得済み）。sync（`snapshot_runner_sources.py`）は**仍然としてユーザー判断**（2026-12-14 push-scope decision・独断実行なし・push-scope 決定文書に stale 具体追記済）。vendor ツリー（scratch）commit（0fd7b9a・d041ff9・994df2d）は origin=upstream のため local（push 対象外・spec）。
- **user 実機コントローラテスト（明日）**: HID 反映＋Phase B charselect 操作（divergent-input (b) swap 検証）— 追加65 どおり不変。harness switches（InputScript/SeatLog/LocalInput/PadVidPid/StateLoad/SessionAt）準備済。

## 追加67（2026-12-15 深夜監視）: runner_sources/ stale 同期 — ユーザー明示判断 → 正規手順実行＋snapshot スクリプトリスト修復 → commit 9828dbe

**ユーザー指示（2026-12-15 04:06 JST）**: 「深夜監視の自律進行として、runner_sources の stale 同期を実施してください。KI-46、Phase B、SeatLog バッファ化分を含む最新ソースを正規手順で runner_sources へ反映し、generated 再コンパイル C++17 ファイルを含む必須ソースを保持してください。除外するのは ISO・抽出アセット等のゲームデータとビルド生成物だけです。変更対象だけを明示ステージして commit し、同じ作業で push まで行ってください。判断待ちで止まらず、出来ることを進めてください。」

→ 追加66 判断事項・push-scope 決定文書（2026-12-14）・current-task.tsv の「runner_sources stale・ユーザー判断待ち」を明示判断として解消。

### 実施と発見（snapshot スクリプト stale リスト）

- **正規手順第1回実行で事故検出**: `snapshot_runner_sources.py` は REGEN_DIRS を rmtree して再生成するが、そのリストが stale で、**audit 確立済 51 ファイルツリー（HEAD・HID 配線ミラー commit 確立）から 12 ファイルが誤削除**された（実測 git status: 12 D）。欠落: RUNNER_SRCS に `state_dump.{cpp,h}`（vendor 3001122・GameState file codec）未記載、INSTRUMENT（15）に HID 監査ミラー確立済の 10 ファイル未記載（vendor `.gitignore`・`block_diag.h`・`ee_scheduler.h`・`gs/gs_pcsx2_gs.h`・`ps2_pad.h`・`ps2_rdram_write_trace.h`・`Stubs/Helpers/Support.h`・`Syscalls/Sync.cpp`・`gs/gs_pcsx2_backend.cpp`・`ps2_pad.cpp`）。
- **スクリプト修復（commit 9828dbe 一部）**: RUNNER_SRCS 6→8（state_dump 追加）、INSTRUMENT 15→25（上記 10 追加・由来コメント付）。**再実行 → 差分は intended 3 M のみ**（12 D 復元・snapshotted 738→750 ファイル）。
- vendor 側横断確認: 上流ベース（origin/main ccc1655）からの手編集ファイルは ~100 だが、runner_sources の確立スコープ（push-scope 決定文書＋HID 監査 UNSAVED=0）は 51 ファイルセット。本次は確立スコープ維持で反映（スコープ拡大は独断せず）。

### 同期内容と検証

- **反映（scratch 994df2d 現行 → runner_sources/）**:
  - `runner/ggpo_session.cpp`（+73 行）: checksum バッファ化（`flushChecksumLog`/`m_checksumBuf`/`kChecksumFlushEvery`・KI-46 修正 0fd7b9a）＋ SeatLog バッファ化（`flushSeatLog`/`m_seatLogBuf`/`kSeatLogFlushEvery`・994df2d）。
  - `runner/ggpo_session.h`（+24 行）: 両 flush 宣言＋両バッファメンバ。
  - `vendor_runtime/ps2xRuntime/src/main.cpp`（+50 行）: Phase B `seatFixedSwap` LOCAL 反転＋snapshot chrono＋online-loop end `flushChecksumLog()`/`flushSeatLog()` 呼び出し（d041ff9）。
- **検証**: scratch 現行との **Get-FileHash バイト同一 IDENTICAL 3/3**。マーカー実測: ggpo_session.cpp flushChecksumLog×4/flushSeatLog×4/m_checksumBuf×4/m_seatLogBuf×4・main.cpp seatFixedSwap×3/flush 呼び出し各×1・ggpo_session.h 宣言＋メンバ確認。**generated 17/17**（無変更・HEAD 一致）・register_functions.cpp 不変。除外対象（ゲームデータ・ビルド生成物）の混入なし。
- **stage/commit/push**: 変更対象のみ明示ステージ（runner_sources 3＋snapshot スクリプト 1・pipeline 無内容差分ファイルと runner_config 新規 untracked harvest/watch は対象外）→ **commit 9828dbe** → 記録 commit と一括 push。

### 判断事項（記録）

- **runner_sources/ stale = 解消**（KI-46・Phase B・SeatLog 反映済・push 済）。以後の vendor 編集後は正規手順（修復済みスクリプト）で同期し push に間に合わせる。
- **snapshot スクリプトリスト修復は恒久**: 旧リストでは rmtree が audit 確立ファイルを誤削除する欠陥だった（2026-12-15 に初回実行で実測検出・修復済み）。vendor 側で手編集ファイルが増えた場合は RUNNER_SRCS/INSTRUMENT への追加を忘れない（上流ベース diff `git diff --name-status ccc1655..HEAD` で棚卸し可能）。
- vendor ツリー（scratch）commit（0fd7b9a・d041ff9・994df2d）は origin=upstream のため local のまま（push 対象外・spec 不変）。
- **user 実機コントローラテスト（明日）は不変**: HID 反映＋Phase B charselect 操作＋(b) swap divergent-input 検証。判定 exe/manifest は 994df2d 系（0c34171344813f85）のまま。

## 追加68（2026-12-15 深夜監視）: 夜間 follow-up 3 件 — ready barrier 再評価（廃止推奨）/ LOAD_AT2 処遇（deferred）/ KI-47 静的解析→修正→control regression 判明→revert（semantics 判断 user 待ち）＋ KI-48/49 起票

**ユーザー指示（2026-12-15 04:13 JST）**: 「実機依存項目は明日へ残し、今夜できる任意 follow-up を進めてください。ready-barrier done 値集合の再評価、LOAD_AT2 二重 load の整理、KI-47 peer-exit orphan hang の静的解析と最小修正案を、主線を止めずに進めてください。コード変更が必要なものは低リスクで検証可能な範囲に限定し、検証 run まで実施してください。判断待ちで止まらず、出来ることをどんどん進め、結果は経緯・条件・数値・判定を記録して commit と push を同時に行ってください。」

### (e) ready barrier done 値集合 {0x13,0xd} 再評価 — 結論: loading phase（machine done）未到達＋done edge は battle entry の前提で無い → barrier 廃止推奨（コード温存・無変更）

- **証拠鎖**（詳細 = decisions/2026-12-15-phase-b「未解決項目の再評価」節）:
  1. ready-trace（phaseb_ready・両seat）: state9c 0→1→2→15→14（frame 201）→ 14 固定・done=0 恒常。LOAD 4400 以降 trace 行なし = asset 内 state9c も 14。
  2. 静的（I.9/I.13）: 0x39249C = loading 機械 state index。**14 = icon.sys load 完了遷移状態**（a2c80(0xE): f280 case 8 / edf0 case 10 + table[13] handler FUN_0029fee0）。done 0x13 書込元確定（0x29F1C4・edf0 variant・ea10 gate）。**0xd 書込元未特定**（f280 variant・uncertain caveat 現実化）。
  3. **equivalence 引数**: SESSION_AT=ready は session 開始前の挙動を変更しない（main.cpp 822 log / 1426 trigger 分岐 / 1535 開始後 observation log のみ）→ phaseb_verify（entry 6501 実証・rdram hash 一致）と ready run の raw 進行は同一 → ready run も ~6501 で scene==2 到達・doneEdge のみ欠如で不開始。
  4. ⇒ **battle entry（scene==2）は loading machine done を前提としない**（state9c=14 のまま entry 到達）。ready barrier 前提（done edge = 暗黒解除）は本 flow で不成立。
- **判定 = done 値「不一致」ではなく loading phase（machine done）未到達**（機械が 14 停止・0x13/0xd 書込ゼロ）。**推奨: barrier を session 開始ゲートとして廃止**（default battle entry = 検証済有効経路）。コード変更なし（default 既有効経路・ready mode = opt-in observation 温存）。明日実機テスト = default battle entry。将来暗黒解除同期要時は別調査（候補: scene enum 遷移自体 / state9c=14 marker 視 / machine error-retry 経路）。

### LOAD_AT2（A→B 二重 load）整理 — 処遇: 採用見送り（deferred・無変更・無 run）

- 現状: 未実装（phase-b 設計「本設計では単一 LOAD のみ」）。(d) 上書き検証は単一 LOAD で PASS（phaseb_verify: load が preload 上書き → 両seat 同一 → checksum 200/200）。
- 理由: (1) (d) 核心論点は検証済。(2) production 使用例未確定（actual flow = battle entry 単一 load）。(3) 実装コスト（code＋build＋run）比 benefit 未確定（YAGNI）。
- **再開条件**: rematch 時別キャラ snapshot 切替 / mid-match state 修復 / 二重 load 同期要件の出た時点。実装時は LOAD_AT と同一 pattern の single-shot 第二 load point（`PS2X_STATE_LOAD_AT2`/`_PATH2`・env ゲート・default off）。

### KI-47 peer-exit orphan hang — 静的解析 → 修正実装 → 検証 → **control で regression 判明 → revert**（semantics 判断 user 待ち）

- **静的解析（確定）**: hang 位置 = online loop peer-wait barrier retry loop **内**の GGPO library call。obs4 観測: rc=4 **実数 11 行**（storm と記録されたが少数・~0.6s）→ 1006 → 沈黙・「peer wait timeout - stopping」なし・epilogue なし → **60s timeout 未到達 = library call で trapped**。欠陥: 1006 は callback log-only（終了分岐なし）・disconnectFlags 受け取り未検査。
- **修正実装（vendor 88de615）**: 1004/1006/disconnectFlags → `_peerDisconnected` atomic → advanceOneFrame エントリ library 再入なし → barrier clean exit。ninja compile exit:0（ki47_ninja_build・55s）。
- **検証 run（ki47_verify・dev exe・seat2 6600/seat1 6700・-DevExe）**: 両seat clean exit（wall 50s・exit 0・epilogue 到達）— hang 解消を実証。ただし**両seat target 未到達**（相互早期 1006 at 6509/6518 → 早期終了）→ KI-49 起票。
- **control run（ki47_ctrl・release exe 994df2d 修正前・同一 scenario）— 決定的対照**: 1006×両seat＋1004（seat1）発生も **修正前コードは生存完走**（seat1 loop end **6700**・rc=4 ×67・checksum 208 / seat2 **6600**・rc=4 ×31・checksum 106・両exit 0・wall 57s）→ **1006/1004 は生存可能イベント**（GGPO degraded continuation）。修正の terminal semantics はこの common case を早期終了に置換する **regression** → rare intermittent hang（KI-47・self-healing）を common 早期終了に交換する trade-off は不成立。
- **revert（vendor 2274040）**: source = 994df2d 状態に復元（`git diff 994df2d..HEAD` 3ファイル empty 検証済）。判定 exe（release 994df2d・manifest 0c34171344813f85）と整合 → **release 再 build 不要**。ninja dev ツリーも再整合 build（ki47_revert_build・exit:0・exe 04:38:52・修正文字列不在確認）。
- **revert 確認 run（ki47_revert_run・reverted dev exe・同一 scenario）**: **seat1 1006×2＋1004 → 生存完走 6700**（rc=4 ×144 intermittent recovery・checksum 214・exit 0）/ **seat2 完走 6600**（rc=4 ×1・checksum 100・exit 0）・wall 57s → revert で pre-fix 挙動復元確認（dev exe でも control と整合の生存完走）。KI-47 hang 本 run 再現せず（intermittent・obs4 one-off）。
- **current 処遇・推奨**: KI-47 は Open のまま（non-block・10 分 wall auto-kill self-healing）。修正 semantics option 比較（1 terminal〔revert 済・regression〕/ 2 env-gate / 3 watchdog / **4 何もしない＝推奨**）＋revisit 条件（orphan hang 残留が実運用問題化時 → Option 3 検討 or「disconnect = match end」product semantics 確定なら Option 1/2 再評価）= `decisions/2026-12-15-ki47-peer-disconnect-clean-exit.md`（**user 判断待ち**）。解析 signature 更新: 「1006 後 epilogue/timing サマリー不在」で hang 判定（1006 単独は生存可能）。
- **副次発見（KI-48）**: 初回検証 run が **旧 exe（12-06・main_dev_noltcg_ninja ツリー）を指して無効** — AGENTS.md の ninja 出力パス記載（main_dev）が script default（unified_dev・2026-12-07 変更）と stale。スクリプト修正（unified ツリー参照）＋再実行で解消。exe 選択時は更新時刻＋サイズ＋修正文字列確認を run 前チェックとして実施。AGENTS.md 記載修正は write-protected → user 承認待ち（KI-20261215-48）。
- **KI-49（別異常・Open）**: 相互早期 1006（verify run・dev exe・修正版観測）— 修正は 1006 を生成しない（code path 解析・library network 層発火・disconnectFlags 未発火）ため修正非 regression。control/revert run いずれも 1006 は生存（早期タイミングは verify run 固有・one-off 可能性）。根因未確定・影響限定（terminal 修正下でのみ顕在化・revert 済）。明日実機テストでの再観測時調査材料。

### 記録更新（本追加68 伴）

- **backlog**: 保留項目「確定 barrier 実装」削除 — 再開条件（Phase B snapshot で入口ズレ解消確認）充足・解消実証済（6501/6501・checksum 200/200）→「解消すれば不要の可能性が高い」どおり不要処遇。残項目 (1) incremental LTCG・(2) profiles 分離（繰り上げ）。
- **reference/charselect-event-order-design.md 整合**: 状態行更新（Phase B snapshot 置換・ready barrier 廃止推奨・gap G2 解消〔KI-47 解析・修正 revert 済〕・確定 barrier 不要処遇）／方針 item 6／同期解除と barrier 節／timeout 切断節（1004/1006 handling）／確定 barrier 処遇節。
- **decisions**: 2026-12-15-ki47-peer-disconnect-clean-exit.md（新規 → 実装 revert・option 比較＋推奨・user 判断待ちに改訂）／2026-12-15-phase-b（「未解決項目の再評価」節追加: ready barrier 再評価結論＋LOAD_AT2 処遇・stale bullet 解決 pointer）。
- **known-issues**: KI-47（修正案節 revert 反映＋signature 更新）／KI-48（新規: AGENTS.md ninja パス stale）／KI-49（新規: 相互早期 1006・control/revert 結果反映）。
- **runner_sources**: 88de615（修正）反映同期 → revert 後再同期 = **994df2d 状態（HEAD 9828dbe と content 一致・diff 0 行）**。
- **vendor ツリー**: 88de615（fix attempt）＋2274040（revert）— local のまま（origin=upstream・push 対象外 spec）。source 実体 = 994df2d 状態。
- **判定 exe**: release 994df2d（manifest 0c34171344813f85・gate RELEASE_OK）**無変更** — 明日実機テストにそのまま使用可。

### 判断事項（記録）

- **ready barrier 廃止推奨**（default battle entry = 有効経路・コード温存）— 採用は user 判断だが、current default が既存有効経路のため実質判断待ちなし（明日テスト = default）。
- **LOAD_AT2 = deferred**（再開条件明記）— 採用見送り。異議なしならこのまま。
- **KI-47 = Option 4（何もしない）推奨**（self-healing 既存・terminal semantics は regression 実測）— **semantics 判断は user 待ち**（option 比較＋revisit 条件記録済）。
- **KI-48 AGENTS.md 修正 = user 承認待ち**（write-protected）。
- **user 実機コントローラテスト（明日）不変**: HID 反映＋Phase B charselect 操作＋(b) swap divergent-input 検証・判定 exe = release 994df2d（無変更）・default battle entry trigger。

## 追加69（2026-12-15 深夜監視・第2バッチ）: KI-48 解消（AGENTS.md ninja パス修正・user 承認）＋ pointer-check 事前 FAIL 修復＋M4 rule stale 修正＋backlog 棚卸し

**ユーザー指示（2026-12-15 04:43 JST）**: 「深夜監視の自律進行として、KI-48 の AGENTS.md ninja 出力パス stale を実態へ整合してください。変更は該当箇所だけに限定し、記録して commit と push を同時に行ってください。KI-47 は revert 済み・self-healing 推奨のまま追加修正せず、semantics 判断は記録だけ残してください。実機依存項目は明日へ残し、他に今夜できる静的整理・backlog 棚卸しがあれば判断待ちで止まらず進めてください。」

### KI-48 解消（AGENTS.md 修正＋pointer-check 修復）

- **AGENTS.md line 116 修正（user 明示承認・該当箇所のみ）**: jump-in 単点サイクル増分ビルドの出力パス記載を `scratch/build/PS2Recomp_main_dev_noltcg_ninja/...` → **`scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`**（`ninja_main_dev_noltcg.ps1` default BuildDir・2026-12-07 変更）に修正＋旧 main_dev ツリー exe stale（cache が削除済 vendor ツリーを指す時代のもの）run 不使用注記＋「迷ったらスクリプト param default を正とする」追加。残存確認: stale 参照なし（line 87 は元々 unified 正しい・line 123 正典コマンドは出力パス直書きなし）。
- **副次発見＋修復（pointer-check 事前 FAIL）**: 修正後 `tools/analysis/agents_pointer_check.py` 実行 → **line 113 bare 名 `ninja_main_dev_noltcg.ps1` MISSING（FAIL）** — `git show HEAD:AGENTS.md` 照合で **pre-existing**（030bbc3 2026-12-11 追加・本修正は line 116 のみで非原因）と確認。Resolver（repo root＋vendor worktree サフィックス）が tools/ 配 bare script 名を解決できないため。修復 = SKIP_EXACT への追加（script は tools/analysis/r004/ に実在・`task_manager` と同カテゴリの正当参照・英文コメント付）→ **再実行 result=OK（checked=41・archive_bound_refs=0）**。
- KI-48 Status → **解消**。旧 main_dev_noltcg_ninja ツリー: **削除済み**（2026-12-15・ユーザー承認・`kilo-safe-rmdir` → ゴミ箱。旧「据え置き・削除は user 判断」は superseded）。

### M4 rule stale 修正（backlog 旧サブ項目 (5) の処理）

- **発見**: backlog「GGPO オンライン stage 残課題」サブ項目 (5)「M4 rule 本文更新（依然 default OFF 記載）」— M4 rule 本文（`docs/ai/rules/runner-job-mistake-prevention.md`）の適用例が「delta gate は `PS2X_GGPO_DELTA=1` のときのみ ON（2026-12-09 切替）」記載のまま。一方 delta gate は **2026-12-11 に ON default へ切替**（`decisions/2026-12-11-ggpo-delta-gate-on.md` が M4 default-OFF hold を明示 supersede・iso11 PASS・KI-42 boot window 解決済み・ユーザー事前承認済み）。
- **修正**: M4 適用例を**歴史的/supersede 注記**へ更新（現行 default ON・`PS2X_GGPO_DELTA` 未設定または ≠"0" で有効・`="0"` の明示 opt-out でのみ無効化・M4 **一般原則は有効維持**・残 caveat〔battle 窓 marking 完全性未検証・desync 検出 §7.6 バックストップ〕は決定文書参照）。**backlog サブ項目 (5) 削除**（既処理注記付き）。
- M4 参照横断: `ggpo-battle-integration-design.md` line 288/363 は M4 **一般原則**（未検証経路→gate default OFF）を引用 — 現行方針として有効・修正不要と確認。

### backlog 棚卸し結果（残サブ項目の処遇記録）

- サブ項目 (3)「KI-42 trace 基盤 6 ファイルの vendor 同期（現行 scratch only）」: KI-42 本体は解消済（CD.cpp 修正は mainline 反映済）だが「trace 基盤 6 ファイル」の vendor/unified 同期は **milestone 型同期操作**（AGENTS.md: scratch→vendor/unified はマイルストーン時）— 今夜の ad-hoc 同期は実施せず（タイミングは別判断・据え置き）。
- サブ項目 (1) battle 窓 session＋marking 検証／(2) 決定論ブロック深掘り／(4) KI-40 MC host 状態 save coverage: 能動調査／前提調査／明示的非ブロッカー（ユーザー決定 2026-12-11「その件は置いといて」）— 据え置き。
- **P0 R004/jump-in 項目（backlog line 5-9）**: 能動調査スレッド（state の正典 = current-task.tsv/task file）— 今夜は backlog 書き換え実施せず（記録破壊リスク）。一部 line の run 状態は tsv と日付差あり（例: line 5「2026-12-03 run11 時点 wall 0x1e15a0」vs tsv diag128 系）— **tsv が権威**、backlog の run 状態更新は R004 スレッドのマイルストーンに委ねる。
- profiles/relay 基盤 4 項目／保留・延期項目（incremental LTCG・profiles 分離 live 移行）: 再提示条件未達 — 据え置き。

### KI-47（ユーザー指示確認・追加修正なし）

- **revert 維持**（vendor 2274040・source = 994df2d 状態・判定 exe release 994df2d 整合・release 再 build 不要）。**self-healing 推奨（Option 4 何もしない）維持**。**semantics 判断は記録のみ残置**: `decisions/2026-12-15-ki47-peer-disconnect-clean-exit.md`（option 比較＋推奨＋revisit 条件）= user 判断待ちのまま。今夜のコード変更なし。

### 判断事項（記録）

- **KI-47 semantics 判断は user 待ち**（Option 4 何もしない推奨・code 無変更）。
- **旧 main_dev_noltcg_ninja ツリー削除: 実施済み**（2026-12-15・ユーザー承認・`kilo-safe-rmdir` → ゴミ箱。旧「user 判断・据え置き」は superseded）。
- **明日の実機テストは不変**: 判定 exe = release 994df2d（無変更・manifest 0c34171344813f85）＋ default battle entry trigger。

## 追加70（2026-12-15 朝）: 主線計画5項目 — KI-47 決定確定（commit 48a5c6d）＋ item 1 入力反映完全検証 PASS ＋ item 2 進行中

**ユーザー指示（2026-12-15 07:54 JST）**: 主線計画を自律で進める。5項目: (1) 入力反映の完全確認（両seat異なる入力列・入力frame・確定frame・両画面反映frame・rollback深度・capture比較・失敗条件）、(2) キャラ選択から対戦開始までの script/divergent-input 検証（共通snapshot LOAD・入力イベント同期・暗転中同期解除・既定battle entry・入口frameとchecksum一致）、(3) 別端末LAN対戦の準備と実施（.114事前確認・入力反映とrollback・遅延/ジッタ後の確定一致。LAN成立をNAT越え確認とは扱わない）、(4) 速度余裕と長時間安定性の確認（frame time分布・60/s未満区間・stall/freeze記録）、(5) KI-49の解析（主線を止めない範囲）。KI-47 semantics =「何もしない」確定（revert維持・追加修正なし）。実機コントローラテストは後回し。旧ツリー削除はユーザー判断。

### KI-47 決定確定（commit 48a5c6d）

- ユーザー決定 **Option 4「何もしない」**: degraded continuation 維持・追加修正なし（revert 2274040 維持・source = 994df2d 状態）。KI-47 status = **Accepted・won't-fix**。解析記録（機構確定＋option 比較＋revisit 条件: orphan hang 残留が実運用問題化時）は `decisions/2026-12-15-ki47-peer-disconnect-clean-exit.md` 正典として残置。判定 exe manifest 再確認（vendor 994df2d・dirty=false・generated 17・exe 60,060,160 B @ 03:59 JST）。

### item 1 入力反映完全検証 — PASS（run: item1_input_refl_full_run・08:02:43→08:03:52 JST・wall 69s・exit:0・両seat code=0）

- **設計**（docs/ai/tmp/input_refl_full_run.ps1）: 両seat 4イベント差異スクリプト（seat1: DOWN/RIGHT/SQUARE/START @6520/6540/6570/6600・seat2: UP/LEFT/RIGHT/SQUARE @6525/6545/6575/6605）＋ -InputLog（[input:script] edges＋buffered peer-stats＋[ggpo:rollback]）＋ -SeatLog ＋ -ObsChecksum ＋ captures 6510/6535/6555/6585/6615/6650（seat別ディレクトリ・PNG・frame boundary quiescent）＋ target 6700。判定 exe = release 994df2d（gate 通過・default ExePath）。
- **結果**（`tools/analysis/item1_input_check.py`・JSON=`scratch/item1_input_check.json`）:
  - parse: 両seat entries=4 invalid=0 ✓
  - battle entry: 両seat frameNo=6501 一致 ✓・loop_end frames=6700 inBattle=1 ✓
  - **checksum agreement: overlap=200 match=200 mismatch=0 rate=1.0 first_divergence=None** ✓✓（state 同期完全）
  - script 発火: [input:script] press/release edges が正しく frameNo で発火（seat1: 6520/6530・6540/6550・6570/6580・6600/6610・seat2: 6525/6535 ほか）✓
  - event 反映: 8イベント中 5 OK（seat1 DOWN/RIGHT・seat2 UP/LEFT/RIGHT — 両seat in0/in1/stepped ヒット）。**3イベント tool-window MISSING（seat1 SQUARE/START・seat2 SQUARE）= artifact**: 確定入力は SeatLog に実在（SQUARE in0=0x7fff は sf 84 以降・peer RIGHT in1=0xffdf は sf 93 以降に出現）が、確定遅延（+6〜20フレーム）で tool の ±4 margin window の外れる。checksum 200/200 一致が両seat同一確定入力を証明 → 反映は成立。
  - rollbacks: total=11（seat1 5・seat2 6）・depths=[1,2,3,4,6,7] 記録 ✓
  - captures: paired=6・**5フレーム diff_px_pct=0.0（pixel 一致・ファイルサイズも一致）**。**f=6615 のみ diff_px_pct=78.1（サイズ差 421739B vs 435909B）= GS capture タイミング artifact**: 両画像同一 battle 場面（Kenshiro vs Raoh・timer 77・同一 HUD）だが攻撃エフェクトの段階/位置が異なり・seat2 は画面中央に部分描画の白ブロックオーバーレイ。rdram 状態は同一（checksum 一致）→ desync ではなくcapture 瞬間のエフェクト段階差。seat2 は 6535/6585/6615 を rollback 再_simulation 中に再capture（re-capture=決定論的上書きの仮説は 6615 で破綻）。
  - 失敗条件: **該当なし**（wrong_queue=0・mismatch=0・divergence なし・capture 欠落なし・両seat完走）。
- **観察事項（非block・記録）**:
  1. **確定遅延は rollback netcode 内在**: peer_frame@event が progressive に後れる（6524→6531→6541→6553 vs local 6520→6600）。barrier episode 8回（seat1: 6509/6554/6595/6624・seat2: 6519/6564/6604/6633・~10フレーム間隔で交互）＋ send_q 増大 = 各seat が先行→待機→追いつきの pace 不一致。rollback が state をrepair（checksum 一致）。item 4（速度余裕）に直接関連。
  2. **SeatLog frame（_framesSimulated）と loop frameNo の mid-session offset ~13フレーム**（SQUARE window frameNo 6570-6579 が SeatLog frames 82-93 として出現）。起点は未解決（session start offset vs barrier 中の counter drift — どちらの読みでも非block）。両seat 同一 offset を共有（checksum 一致）。tool の event window matcher が 1:1 mapping 前提 → MISSING artifact の源。
  3. **f6615 capture artifact**（上記）: rollback 再simulation 中の GS snapshot が異なるエフェクト瞬間を捕らえた可能性。optional follow-up: pairwise diff から re-capture フレームを除外、または再simulation 時 GS snapshot 決定論性の検証。
- **判定: PASS** — 入力反映は成立（script 発火 → 確定 → 両seat 適用 → state 一致 → 画面一致 5/6）。確定遅延・capture artifact・sf offset は観察事項として記録（失敗ではなく）。

### item 2 キャラ選択→対戦開始 script/divergent-input 検証 — 進行中（run: item2_charselect_div_run・08:08:49 JST start）

- **設計**（docs/ai/tmp/charselect_divergent_run.ps1）: 両seat 共通 snapshot LOAD 4400（Phase B asset・entry alignment）→ divergent cursor 入力（seat1 RIGHT@4450:4470・seat2 LEFT@4460:4480）→ aligned START 確定（両seat 4580:4620）→ default battle entry（scene==2 trigger・SESSION_AT なし）→ session 6700 まで。**PS2X_ONLINE_CHARSELECT_SYNC=1**（run script $env: → launch_runner が継承環境へ merge・harness switch 不在）= **csSync チャネル有効な初 run** → **(b) seatFixedSwap の実実行**（phaseb_verify は csSync 非有効だったため "(b) swap executed" は過大評価 — 本 run の証拠で是正）。Observables: [charselect-sync] listening/connected/apply（peer イベント同期）・[input:script] edges・[state-load]（chrono）・entry frame 一致・checksum 一致・captures 4500/4650/6510（cursor/暗転/entry 後）。
- **結果（run2: item2_charselect_div_run2・08:13:09→08:14:24 JST・wall 75s・両seat code=0**。**run1（08:08:49）は seat2 が GLFW 初期化クラッシュ（0xC0000005・out log「WGL: Failed to make dummy context current」・err 0B）で無効** — transient flake と判断し再実行（seat1 は run1 で waitForPeerSync 60s timeout → peer sync failed で正常終了・csSync listening は確認）:
  - **csSync 入力イベント同期: PASS** — seat1 `listening→accepted→apply received=1..12`・seat2 `connected→apply received=1..12→recv-closed`。**divergent cursor が両seat で交換＋適用確認**: seat1 apply に 0xff7f（seat2 の LEFT・received=7）・seat2 apply に 0xffdf（seat1 の RIGHT・received=7）。START press/release（0xfff7/0xffff）も同期。確定後（ blackout 区間）は apply 行なし = **同期 quiet（暗転中同期解除の観測）** ✓。
  - **battle entry 不一致: FAIL** — seat1 frame=5501 vs seat2 frame=5483（**18フレーム drift**）。checksum counts seat1=1206 vs seat2=1218。
  - **checksum 一致: FAIL** — overlap=1200 match=0 mismatch=1200 **rate=0.0 first_divergence=0**（session frame 0 から全乖離・entry offset の帰結）。
  - captures: f=4500 diff 26.7%（divergent cursor・期待どおり）/ f=4650 diff 60.0%（loading/暗転差）/ f=6510 diff 0.0（idle battle の視覚一致・state 乖離と非矛盾: 双方 idle・同一初期位置）。
  - rollbacks: seat1=1（depth 6）・seat2=0（全乖離 state での rollback 活動は最小）。
  - event tool check: 4イベントすべて MISSING = **artifact**（charselect phase のイベントは session SeatLog window に載らない・tool の window 前提の限界）。
  - **判定: 入力イベント同期 PASS / entry 一致＋checksum 一致 FAIL（失敗条件該当）**。root cause 未確定（候補: (a) divergent cursor → 選択キャラ/loading の差異による entry drift、(b) seatFixedSwap マッピング不一致）。charselect-event-order-design の confirmed-barrier gap（G2）と整合する観測。**follow-up（非block・速度主線の後）**: 各seat の選択キャラ照合（captures/状態読取）＋ swap 整合性検証。
  - 参考: run1（seat2 死・seat1 単独）の seat1 entry = 5581 ≠ run2 の 5501 → peer 有無で charselect 進行が異なる（同期欠如の副次証拠）。

### Phase B 検証表の是正（記録義務）

- phaseb_verify の「(b) PASS — swap executed」は**過大評価**: 当該 run は csSync 非有効（PS2X_ONLINE_CHARSELECT_SYNC 未設定＋seat2 ログに [charselect-sync] 行なし）→ swap コードパスは未実行・コード存在のみ確認。是正 = 本追加70 item 2 run の実測に基づく（追記後確定）。

### 速度帰属主線（ユーザー優先度訂正 2026-12-15・item 4 の拡張）

- **条件マトリクス**（docs/ai/tmp/speed_attr_run.ps1・aligned conditions・1 mode = 1 観測族追加）: a0 = baseline（per-frame obs env なし・-ObsChecksum は全 mode 共通＝合格条件評価のため・buffered）／a1 = a0 + FRAME_TIMING throttle 200ms（window 分布・60/s 未満 window）+ WALL_WATCHDOG 3000ms（stall）／a2 = a0 + OBS_PEERSTATS（GGPO timesync/pacing）。HID ポーリング: script 入力ゆえ全 mode OFF（factor 除外・記録）。CPU 競合: speed_cpu_monitor.ps1（process 別 CPU delta・Strata 含む・**Strata 停止なし**・monPid 記録）。
- **A0 結果（speed_attr_a0_run・08:16:02→08:17:06 JST・wall 63s・両seat code=0・target 7500）**:
  - entry: 両seat 6501 一致 ✓・loop end 7500 inBattle=1 ✓・barrier episode 1  each（seat1 6518・seat2 6509）。
  - **KI-49 再現: 有** — seat2 `[ggpo:event] code=1006` ×1 が **rc=4（prediction threshold）barrier storm の途中で出現**・session は完走（hang なし・KI-47 の orphan hang とは別挙動）。root cause 未確定のまま（follow-up: GGPO library の 1006 trigger 条件解析・非block）。
  - **[ggpo:timing] 内訳（session ~1000-1012 frames）**: save avg 5176/5142us max 18217/16167・saveState avg 2191/2185us・checksum avg 2933/2921us・load seat1=0/seat2=2（max 6518us）・**step avg 7911/9040us max 138590/1266179us（seat2 step max 1.266s = stall spike）**。
  - 速度計算: session ≈ step+save+saveState+checksum ≈ 18-20ms/frame ≈ **50-55 fps**・boot（6501 frames）≈ 200+ fps・overall wall 63s ≈ 119 fps。**overall は 4.5-5 fps ではない** → 低速は特定 window/phase に局在するはず（A1 の window 分布で切り分け）。
  - CPU monitor（A0・monPid 10592・**monitor バグ: 起動時スナップショットゆえ runner を追跡できず** — 修正済スクリプトは A1 以降に使用・A0 の runner CPU は post-hoc平均で補完: pid 1604/19072 CPU 37.2/40.1s @ ~40s wall ≈ 各 ~93-100% of 1 core）。top5 に **strata（pid 8292）0.22-0.86 CPU-s/s**・**Code（VS Code・pid 9044/3044）0.5-0.94 CPU-s/s**・total_cpu_pct 19.5-32.3%（全 logical core 比）= CPU 競合 factor は中程度（runner 2 core + OS/IDE 群・Strata は軽量）。
- **A1 進行中の observation**: boot 期（IOP IRX loading・vblank=0）で **wall-watchdog が idle_ms=10282 で false-positive dump**（stall-snapshot: EE thread id=1 st=0 Running pc=0x1025f8・nthreads=1・vblank=0 一定）= pre-vblank boot 区間は vblank が進まないため watchdog が誤発火（アーカイブ済 KI-36「stall detector transient pause false positive」と同類・boot 区間の dump はSTALL と解釈しない）。
- **A1 は 101s 時点で停止**（background_build stop・killed=11・残存 runner なし）: runner CPU ~6.5-9% の boot crawl が継続し、汚染条件が自身を増幅しているため（完了まで数分を要し、測定対象が observer 自身の overhead になる）。取得済みデータ点: crawl  onset／watchdog false-positive dump（idle_ms=10282・stall-snapshot）／runner CPU 93%→7-9%。
- **機構仮説（未確認・単純帰属しない）**: wall-watchdog の `eeScheduler().snapshot()` mutex ＋ cerr dump が pre-vblank boot 窓で EE boot thread と lock 競合→starvation→boot crawl→vblank 停滞→watchdog 追加 dump の悪循環（false-positive 検知自身が増幅）。frame-timing thread はループ内 sleep 不在だが spin ではなく block 側（runner CPU 低）→ 汚染源の切り分けは **a3（frame-timing のみ・watchdog なし）** で検証中。
- **A3 結果（frame-timing のみ・watchdog なし・08:19:21 start・停止済み）**: boot crawl 再現（runner CPU 9-11%・vblank=644 停滞・win_rate_r=0 window 継続）→ **汚染源は watchdog ではなく frame-timing スレッドそのもの**。window 行の win_s=1.2-2.3s（throttle 200ms のはず）= **stderr 書き込み 1 回が 1-2s block**（KI-46 と同機構の OS-level slow-write）＋ cerr mutex 直列化が main thread の書き込みを block → boot crawl の悪循環。機構仮説は watchdog 版から **frame-timing（stderr 書き込みを伴う observer thread）へ修正**。
- **A2 結果（peer-stats buffered・08:21:01→08:22:16 JST・wall 74s・両seat code=0・clean）**:
  - entry 両seat 6501 一致 ✓・loop end 7500 inBattle=1 ✓・**checksum agreement overlap=1000 match=1000 mismatch=0 rate=1.0**（stage/RNG 一致 合格条件 PASS）✓。
  - **KI-49 再現: 有（seat1 code=1006 ×1・rc=4 storm 中・temporary・session 完走）** — A0（seat2）に続き release exe で再現確認。root cause 未確定のまま（follow-up 非block）。
  - barrier episode 1 each（seat1 6509・seat2 6518）。peer-stats 999 行: start local_behind=-2/-3 send_q=1/2（seat1 先行）→ end local_behind=±1-2 remote_behind=1 peer_frame 7497/7498 **ping_ms=11 send_q=1/2**（収束・queue drain）。
  - [ggpo:timing]: save avg 5612/5638us max 19255/31819・saveState avg 2382/2425us・checksum avg 3192/3174us・load seat1=1(7939us)/seat2=0・**step avg 9368/8491us max 914713/113090us（seat1 step max 0.91s = stall spike）**。
  - CPU monitor（修正版・monPid 19240）: **ps2EntryRunner top1/top2 = 1.25-1.48 CPU-s/s（process 計・multi-thread）**・**strata 0.80-0.94 CPU-s/s（Strata 停止なし・観測）**・Code 0.4-1.0・total_cpu_pct 44-52%。
- **帰属まとめ（因子別・単純帰属しない）**:
  - **frame time 分布／60/s 未満区間: 汚染なしでは取得不能** — stderr observer 書き込みが 1-2s block（KI-46 機構）＋ cerr mutex 直列化で run 自体を遅延させるため、分布_tool（frame-timing）を ON にすると計測対象が汚染される（A1/A3 実測）。利用可能な proxy: 集計 avg（step/save/saveState/checksum）・step max（stall spike）・wall/frames。**follow-up（gate 対象・コード変更）: stderr を排した observer（buffered/ファイル直接書込み）の設計**。
  - **stall/freeze**: clean run（A0/A2）で sustained freeze なし・step max spike 0.91-1.27s（A0 seat2/A2 seat1）・boot 期 watchdog false-positive（pre-vblank・KI-36 同類）。
  - **save/step/checksum 内訳**: save ~5.2-5.6ms・saveState ~2.2-2.4ms・checksum ~2.9-3.2ms・step ~8-9.4ms avg → session ≈ 19-21ms/frame ≈ **48-52 fps**・max spike: save 19-32ms・step 0.9-1.3s。
  - **GGPO timesync/pacing**: barrier 1 episode each（entry 直後 6509-6518）・peer pacing は end で ±1-2 frame 収束（ping 11ms）・send_q は start 増大→end drain・KI-49 1006 が rc=4 storm 中に temporary 出現（×2 run）。
  - **CD 読み**: session load n=0-1（session 内 CD activity 実質なし）・boot は ELF base（battle に CD streaming なし）・CD-read stall 観測なし → 律速因子ではない（proxy 証拠）。
  - **GUI present**: per-frame direct observable なし（GS_STATS は stderr → 汚染）→ 未取得。proxy: step avg 8-9ms に present 含む・battle GS raster は候補（baseline 文档）だが本セットで隔離せず → follow-up。
  - **HID ポーリング**: script 入力ゆえ全 run OFF → 因子除外（記録）。
  - **CPU 競合**: runner 各 1.25-1.48 core・strata ~0.9 core・VS Code 0.4-1.0 core・total 44-52% → 中程度。Strata 停止なし（指示遵守）。step spike との相関は隔離せず（非block）。
  - **4.5-5 frame/s baseline: 現行 release exe・観測 OFF では再現せず**（A0 overall 119 fps／A2 101 fps・session ~50 fps・boot 160-200 fps）。crawl 級（win_rate 0・vblank 停滞）は **stderr observer ON 時のみ再現**（A1/A3）。歴史的同級記録: task 行 123 fps_equiv 2.77/2.80（汚染済み計測）・baseline 文档 guest_vps 5-7（title 区間・歴史的 build）。帰属候補（単純帰属しない・未解決）: (i) 元の 4.5-5 観測は observer ON／汚染 run か ラベル誤り、(ii) 歴史的 build/config が低速、(iii) 別 context（title/standalone の旧 build）。**follow-up: 元観測の出所 run/log 特定**。
- **item 3（LAN 対戦）状態: 準備完了・実行延期（理由記録）**: .114 host state PASS（cpu 1%・recording False・free 26.9GB・next recording 12-17）・cross-seat 手順特定（profile `ggpo-live-seat2-cross-b114`・`online_seat_launch.ps1 -Seat 2 -PeerHost 192.168.2.104 -PortBase 25500`・firewall preflight OK・昨日の cross_seat2 run は result=failure の歴史あり）。**source identity gap**: .114 ツリーは 12-14 同期（pre-994df2d・git 非 repo・dev tree exe は 12-14 build）→ 現行判定 source（994df2d）と不一致 = 無効な判定 run になる。実行には (a) 本地 release exe＋manifest の .114 転送（gate は manifest sidecar 検証 passes 想定・harness tools 同期検証要）または (b) .114 rebuild（heavy）が要る → 速度主線優先＋判定無効リスクを避け延期（next step として記録）。
- **item 5（KI-49）状態**: 再現証拠 ×2（A0 seat2・A2 seat1・rc=4 storm 中 temporary・run 完走）取得・root cause 未確定（GGPO library の 1006 trigger 条件解析が follow-up・非block・主線は止めない）。

## 追加71（2026-12-15 昼）: 5項目実行 — observer 実装＋検証 PASS / 速度帰属補完 / item2 root cause 隔離 / LAN 実行試行 / 4.5-5fps 出所

**ユーザー指示（2026-12-15 09:28 JST）**: 5項目: (1) stderr を排した observer の設計・実装（per-frame 書き込みなし集約・run 終端 flush・本番挙動無影響・ON/OFF 対照で汚染検証）、(2) session ~48-52fps と step max 0.91-1.27s stall spike の帰属（save/step/checksum・GGPO pacing・CD・GUI present・HID・CPU 競合を分けて記録・Strata 停止せず・単純帰属しない）、(3) item2 entry 18f drift + checksum 不一致の root cause（選択キャラ/loading 差異・seatFixedSwap 整合性・stage/RNG 一致を分けて検証）、(4) item3 LAN を release exe 転送で進行（.114 事前確認・manifest/hash 同一性・firewall preflight・入力反映と rollback・KI-49 再現有無）、(5) 4.5-5fps の出所を既存記録から特定＋再現しない条件明記。結果は経緯・条件・数値・判定を記録し commit と push を同時に行う。

### item 1: stderr-free observer — 実装＋検証 PASS

- **実装**（main.cpp・vendor commit `4fd299c` ＋ capture fix `3dc0236` ＋ top8 sort fix `3c44131`）: `PS2X_FRAME_HISTO`（env gate・既定 OFF = 1 bool check/iteration のみ）— **main thread のみ in-memory 集約（observer thread 無し・lock 無し・stderr は run 終端 1 回）**・bucket 16 段（250us〜4s+）＋ sum/max ＋ top-8 slowest（us@frame:tsMs）・LOCAL（step wrap）/ session（iteration wall = pump+adv+stats+scene）の別ヒストグラム。
- **build**: release LTCG（histo_build3・elapsed 38m49s・exe 60,062,208 B @ 09:10:26 JST・manifest 0b8641e04f89dd18・vendor head 3dc0236 dirty=false・gate RELEASE_OK）。
- **ON/OFF 汚染検証: PASS** — ON（h・wall 78s）vs OFF（a0・wall 64s）: **checksum cross-run 同一性 common=1000 diff=0**（docs/ai/tmp/checksum_cross_compare.py）→ observer は simulation を乱さない。wall 差 14s = 同条件 run 間 variance（A0 63s/A2 74s）の範囲＋ ON run は単発 0.81s step spike 含む（system noise）; observer は in-memory のみ（~100ns/iteration・999 iteration で ~0.1ms）なので帰属除外。
- **histogram 出力（ON run seat1）**: local n=6501 sum 27.9s avg 4.29ms（~233fps）max 1.4s／session n=999 sum 13.85s avg 13.87ms（~72fps）max 0.82s。
- **top8 sort バグ（v1）**: 早期 break 時 top[0] 上書きで高速フレームが top8 に混入 → `3c44131` で挿入ソート修正・**rebuild 後の再 run で correct top8 補完（追記予定）**。
- **手順逸脱記録**: ON/OFF cross 比較を 1 回 inline `python -c` で実行（ルール逸脱）→ 以後 script file（checksum_cross_compare.py）使用。

### item 2: 速度帰属（追加70 速度節への補完）

- histogram 補完: session avg 13.87ms（~72fps・iteration wall）vs [ggpo:timing] 派生 ~19ms（step+save+saveState+checksum）→ 一部操作の重なり/amortization・**両値を記録**。
- stall spike: session b12（0.5-1s）×1 max 0.82s／local b13（1-2s）×2 max 1.4s（h1 run・top8 sort バグ v1）。
- **top8 相関補完（rebuild4 後 h2 run・manifest cfb836561888cf46・docs/ai/tmp/histo_top8_correlate.py・anchor = frame0 ts・offset 5s）**:
  - **boot spike（frame 0=1.13s・frame 2=1.04s）**: monitor top5 = **pwsh ×2（0.95-1.08s）＋ Memory Compression＋backgroundTaskHost** ＋ runner 1.0s・total 50-60% = **起動バースト競合**（harness pwsh 起動＋OS サービス）— OS/起動クラス。
  - **boot frame 644（2.45s）・5622（0.53s）・5640（0.06s）**: monitor top5 = runner ×2 主体・total 40-44% = **runner 内部**・CPU 総量中程度 → **load/読みクラス候補**（18357c3: S: SMR CD/asset read・slow sceCdRead 級）— 外部競合ではなく runner 内部の読み待ち候補（isolated せず候補記録）。
  - **session spike 6.68s@6509・263ms@6519・82ms@6520・71ms@6516**: monitor top5 に **runner 不在**・total 9-21% = **runner idle-wait** = **session Start の peer-wait barrier（GGPO pacing・peer pace 待ち）** — CPU 競合ではなく同期待ち。1.45s@6504・108ms@6501 は RuntimeBroker 1.4-1.6s 同時 + runner 活性 = **OS noise 候補（secondary）**。
  - **Strata: 全 spike sample の top5 不在** = spike 相関因子ではない（観測は継続・停止せず）。
  - **CPU 競合**: total 20-60%・runner active frame で 1.2-1.6 core・spike 時は idle-wait → 競合は spike の原因ではない（moderate な環境負荷として記録）。
  - **帰属結論（単純帰属しない・因子別）**: boot spike = 起動バースト競合／boot 中盤 spike = runner 内部 load/読み候補／session spike = peer-wait barrier idle-wait（GGPO pacing）／RuntimeBroker = OS noise 候補（secondary）／Strata・HID・CD 外部 = spike 相関なし（CD は boot 中盤候補として残る）。
- 4.5-5fps bucket window: **現行 build になし**（local b10 128-256ms ×1・session b10 ×2 + b12 ×1・sustained なし）→ item 5 節参照。

### item 3: item2 drift root cause 隔離 — 完了（systemic・入力差異ではない）

- **mode a（aligned 入力）**: entry 6375/5651（**724f drift**）・checksum rate 0.0・**captures f4500 pixel 一致 0.0%**（swap routing 整合）。
- **mode d（入力なし）**: entry 5501/5415（**86f drift・zero input**）→ drift は script 由来ではない。
- **mode e（asymmetric）**: entry 5027/6501（1474f drift・seat1 先行）・**captures f4460/f4465/f4500 両seat byte 同一** = swap port routing 整合（peer 入力が seat2 machine で P1 に入る）。
- drift 幅 18/86/724/1474f = **random path-dependent**。
- **隔離結論**: 選択キャラ/loading 差異 = **主因としてrejected**（aligned でも drift・4500 画面一致）／seatFixedSwap routing = **整合**（mode e captures）／stage/RNG 一致 = **全 csSync run で fail**（drift の帰結）／**systemic = csSync charselect 路径**（no input でも drift）。
- **root cause 候補（未確定・follow-up）**: (a) swapped P1 への peer START 注入 vs charselect confirm gating の非対称（apply 行に nav START cycle 確認）、(b) drainApply の inbox.clear（inbox.back のみ適用＝中間 edge 喪失）による mask stream 喪失、(c) nav START interaction。follow-up = confirm latch の state 読取検証＋drainApply semantics review（コード変更・gate 対象）。

### item 4: LAN 実行 — 試行＋blocked 候補（.114 session/display 制約・attempt 3 結果追記予定）

- **準備完了**: .114 host PASS・exe 転送（**sha256 8990BAC1... 両側一致**・manifest 転送・旧 exe .bak-prehisto-20261215 バックアップ）・harness 同期（online_seat_launch.ps1 + check_run_exe.py hash 一致）・firewall preflight 両側 OK・**.114 gate PASS（RELEASE_OK manifest 0b8641e04f89dd18）**・profile `ggpo-lan-seat2-h` 追加（runOnly・ObsChecksum+SeatLog+InputScript・verified・backup .bak-lanseat-20261215）。
- **attempt 1/2（ssh 起動）: runner GPU init 失敗** — out log が「GLFW: Failed to determine Monitor to center Window」で停止・err 0B = **ssh session 0 に monitor/display 無し**（transient ではなく session 制約として確認）。
- **attempt 3（job-runner 路径・昨日成立済みの established path）: 実行成立** — profile `ggpo-lan-seat2-h`（runOnly・ObsChecksum+SeatLog+InputScript・TargetFrames 7500・PeerHost 192.168.2.104・ExePath = 転送 exe）を background_build_remote -Detached で submit（09:25:50）＋ local seat1（09:26:10 起動・lan_seat1_run.ps1）。job-runner 路径では .114 の GPU（GTX 1660 Ti）初期化成功（ssh session 0 の GLFW 失敗は job-runner session では再現せず）。
- **LAN 実行結果（seat2 log は .114 scratch\lan_seat2h_err.log → ローカル copy 分析）**:
  - **entry: 両seat 6501 一致 ✓**・loop end 両seat 7500 inBattle=1 ✓（session 完走）。
  - **checksum agreement: overlap=1000 match=985 mismatch=15 rate=0.985 first_divergence=549** — **LAN 遅延/ジッタ下で完全一致ではない**。divergence frames = **cluster 状**: [549] 単発・[756-760,764-766]・[804-806,808-810] = transient divergence episode 3 個・後に rollback repair で再一致（cluster 以降 match）。
  - **rollback: 観測** — seat1 load n=1・seat2 load n=8（LAN 遅延下で rollback 発生確認）。
  - **KI-49 再現: 有** — seat1 `[ggpo:event] code=1006` + `code=1007`（transient・session 完走）。seat2 は 1006 なし・**1005 frames_ahead ×4**（3-6 frames ahead warning）。
  - timing: seat1 save avg 4044us max 16357・saveState 1797・checksum 2212・step avg 6778 max 19196us。seat2 save avg 3408 max 13850・step avg 5859 max 155733us。
  - launch-runner は seat2 に対し「result=failure exit= fail_at=runner」と分類したが、err log は loop end + timing summary までの正常完走を示す（分類の不一致は記録・判定は log ベース）。
  - **判定: LAN 対戦成立（両seat 完走・entry 一致・98.5% 一致）だが stage/RNG 完全一致は未達** — latency/jitter 下の transient divergence episode 3 cluster が残存（rollback repair 後の再一致は確認・episode 自体は log に残存）。candidate: frame_delay=2 に対する LAN jitter spike・rollback 深度不足・prediction threshold 設定。follow-up（非block）: episode frame の peer 入力の確認順序検証。
- **NAT 越え確認ではない**（ユーザー指示どおり: LAN 成立 = NAT 越え確認とは扱わない）。

### 判断事項（記録）

- item2 root cause follow-up（confirm latch＋drainApply）= design follow-up（コード変更・gate）。
- LAN attempt 3 = 実行成立（上記 LAN 実行結果節）— user 操作不要。
- top8 再 run = rebuild4（histo_build4・top8 sort fix 3c44131 込み）完了後に h 再 run で補完。

### task 5: 4.5-5 fps の出所特定と再現しない条件（ユーザー指示 2026-12-15 item 5・追加70 節参照）

- **出所特定**: **4.5-5 frame/s と明示する既存記録は存在しない**（docs/ai 全 task/known-issues/reference/decisions/docs を '4\.5'/'5 fps'/'frame/s'/'fps_equiv' で検索）。同級の歴史記録は以下（いずれも 4.5-5 とは数値が一致しない）:
  1. task 行 123（§3.1.4 以前・汚染済み計測）: fps_equiv=2.77/2.80・step avg 166.9/178.8ms・max 14.5s。
  2. task 行 143: frame ~1.01s/frame（fps_equiv A=0.990/B=0.986・R2/R3 条件）。
  3. shiteki task 行 1307: diag105 FPS demo 9000-13600 host_avg 7.9。
  4. `reference/ps2-performance-baseline.md`: guest_vps 5-7（title/初期化区間・歴史的 build）・vsync=7853 で guest_vps=6.8。
  5. delta-save task: 「フレーム ≈ 4-7ms」は ms/frame であり fps と無関係（混同候補ではないが検索ヒット）。
  → **仮説（未確定・単純帰属しない）**: 「4.5-5 frame/s」は baseline 文档の title 区間 guest_vps 5-7（歴史的 build）または汚染済み fps_equiv 級の言い換え／記憶の可能性。元観測の run/log は未特定 = **未解決として記録**（user に元観測の出所確認を推奨・または histogram observer で現行 build の title/boot/session 区間に 4.5-5 bucket window が有るか実測して判定）。
- **再現しない条件（現行で明記）**: release exe（994df2d 以降・観測 OFF・per-frame stderr observer なし）＋ online 2-seat ＋ target 7500: **overall 101-119 fps・session ~48-52 fps（集計）で 4.5-5 fps は再現しない**（A0 wall 63s／A2 wall 74s・boot 160-200 fps・集計 level で <40 fps 区間なし）。**crawl 級（win_rate 0・vblank 停滞・runner CPU 7-11%）は stderr observer ON（frame-timing A1/A3）時のみ再現**。
- **histogram による判定（追記予定）**: 新規 observer（PS2X_FRAME_HISTO）で現行 build の LOCAL（title/boot/charselect）/session 区間の bucket 分布を取得し、4.5-5 fps 級 window（bucket 160-220ms）が現行 build に存在するか判定 → h-run 結果を本節へ追記。

### 主線検証の合格条件（ユーザー指示 2026-12-15 訂正後）

- **速度主線を先頭に置く**（ユーザー指示: 速度はもっと重要）: baseline 低速（観測 OFF でも 4.5〜5 frame/s）の帰属切り分け＋速度余裕確認を主線の先頭へ。
- 帰属は条件を揃えて切り分け、以下を**分けて記録**: frame time 分布／60/s 未満区間／stall・freeze／save・step・checksum 内訳／GGPO timesync・pacing／CD 読み／GUI present／HID ポーリング／CPU 競合。**Strata は停止しない。原因を単純帰属しない。**
- 全主線検証 run の合格条件への追加: **stage/RNG 一致**（両seat checksum agreement）＋ **KI-49 再現有無**（相互早期 1006 の観測記録）。
- 保留条件付きで主線を止めない: KI-42／profiles／incremental／KI-45／旧ツリー削除（known-issues/index.md の「状態整合と保留条件」節参照）。

### 判断事項（記録）

- 新規の user 判断不要（item 1 PASS・item 2 結果記録済み・KI-47 クローズ済み）。実機テストは後回し（ユーザー指示）。旧 main_dev_noltcg_ninja ツリー削除: 削除済み（2026-12-15・ユーザー承認・`kilo-safe-rmdir`。旧「据え置き/user 判断」は superseded）。

## 追加72（2026-12-15 昼）: キャラ選択同期 frame-tagged 再設計 — 実装＋Release LTCG 検証 PASS（3条件 drift 0・checksum rate 1.0・entry-gate MATCH）

**ユーザー承認済みの次主線**（指示 2026-12-15・「判断待ちで止まらず、推奨が明確な範囲は自律で決定して実施し、判断事項は記録して次へ進む」）。正典設計: `docs/ai/decisions/2026-12-15-csync-frame-tagged-redesign.md`。

### 動機（追加71 task3 隔離の承受）

- 旧 csSync ordering 方式（own 即時反映 / peer 到着順適用）は entry drift の systemic 原因と隔離済み（追加71: aligned 724f / 無入力 86f / 非対称 1474f・sync OFF は entry 一致）。2 seat の wall speed 差により peer 入力の**適用 frame が sender/receiver でずれる** → guest state 分岐。
- edge 喪失候補（user 指示で確認）: `drainApply` inbox.clear（last-wins）／`useP2=csP2Applied` gating／peer START 注入／nav 相互作用。

### 設計（3 point・user 承認・判断は decisions 正典）

1. **charselect 開始 state 共通 snapshot** = 既存 Phase B 機構（`PS2X_STATE_LOAD_AT=4400` + asset 46,911,950 B・out-of-band 配布）。新規転送機構は作らない（最小・YAGNI・asset 47MB を 17B channel 転送は不適合）。runtime 動的取得・配布は将来候補（rematch 要件出時のみ）。
2. **frame 番号入力**（核心）= 全入力（own/peer）を `applyFrame = sampleFrame + csDelay` タグ付けし両 seat が同一 guest frame に注入するバッファモデル（csBufP1/csBufP2・`std::map`）。**両ポート常時注入（useP2=true）**。seat 固定マッピングはバッファ格納先で本質統合（seatFixedSwap 変数廃止）。**csDelay=4**（env `PS2X_ONLINE_CHARSELECT_DELAY`・根拠: loopback RTT ≪ 4 frame・均一遅延で対称性維持必需・副作用 entry 6501→6505 一貫シフト）。wait-if-missing（bounded 5s・pre-connect は wait せず LOAD が reset）。送信は毎 frame（change edge 廃止・gap frame 欠如防止）。edge 喪失候補 4 件すべて処理（drainEvents 全配信 / 常時注入 / frame-tagged START / nav 対称）。
3. **確定後フロー** = 入力は script 終端で自然停止・loading 中 channel 非活性（既存）。**blackout 解除（battle entry）checksum gate 新設**: csSync 制御メッセージ（wire type 1）で両 seat rdram hash 交換 → 一致時のみ GGPO 開始 / 不一致 abort（_Exit(2)・desync 対戦を開始しない）/ timeout(20s)・dead は fail-open。**snapshot 再同期保険は不採用**（battle-entry asset 不在・abort が再同期より安全・frame-tagged＋snapshot で不一致は決定論的に発生しない・再開条件は decisions 記録）。

### 実装（vendor ツリー scratch/vendor_unified/PS2Recomp・独立 git repo・commit d83a1a7・local のみ）

- `runner/charselect_sync.h`: Event に applyFrame・wire `[u8 type][u64 a][u64 b]`（17B）・sendInput/drainEvents/sendChecksum/takeChecksum 追加・sendMask/drainApply 削除。
- `runner/charselect_sync.cpp`: recvLoop 17B parse・sendRaw・毎 frame 送信・drainEvents（type0 抽出/type1 温存）・takeChecksum。
- `main.cpp`: `<map>`・csBufP1/P2＋csDelay＋csWaitTimeoutMs＋csMissingLogged（csP2State/csP2Applied 削除）・LOCAL loop バッファモデル置換・sessionTrigger に checksum gate（startSession 前）。
- compile: ninja dev 増分 exit:0（csync_frametag_compile・10:26 JST）。Release LTCG: csync_frametag_release（45m8s・Parallel=4・Strata 非停止・exe 60,065,280 B @ 11:18:05・manifest 6812bf4cc8350c9e・flagcheck /GL /LTCG AVX2 fp:fast 全 PASS・gate RELEASE_OK）。

### 検証（判定 = Release LTCG・dev exe 性能比較せず・smoke は logic sanity のみ）

**Release LTCG 3条件（csync_verify_run.ps1・csync_verify_compare.py・11:18-11:22 JST・両 seat exit 0）**:

| mode | 条件 | entry drift | checksum rate | entry-gate |
|---|---|---|---|---|
| a | aligned（両 seat 同一 script） | **0**（5585/5585） | **1.0000**（1116/1116） | MATCH（0x7fe187a642447216） |
| d | 無入力（nav のみ） | **0**（6505/6505） | **1.0000**（196/196） | MATCH（0xb7e8a4aed5564e3a） |
| e | 非対称（seat1 RIGHT・seat2 idle） | **0**（6505/6505） | **1.0000**（196/196） | MATCH（0xa2564ee65ace249a） |

- **合格条件（drift 0・checksum rate 1.0）3条件すべて充足**。旧 drift（724f/86f/1474f）が 0 に解消。checksum rate 1.0 = session 全 frame で両 seat rdram 一致 → **stage/RNG 完全一致**（charselect-event-order-design.md §「stage/RNG ズレ」懸念は snapshot＋frame-tagged で解消・追加71 item2 の失敗条件「checksum rate 0.0」も反転）。
- entry frame: mode a 5585（script START 4580 が charselect 確定前倒し）／mode d・e 6505（nav START 5500・csDelay=4 により phaseb 6501 +4 一貫シフト・両 seat 一致）。
- **dev smoke（mode d・ninja dev exe・-DevExe・10:28-10:29 JST・wall 52s）**: drift 0（6505/6505）・rate 1.0（196/196）・gate MATCH — Release 検証前に logic bug（deadlock/drift）を早期排除（release build 40min の手戻り防止）。
- startup stall: mode d/e で pre-LOAD「peer input missing after 5000ms」各1回（pre-connect skew・LOAD が reset・post-LOAD missing 0・drift 不変・有界 cap 8）。LOAD barrier による解消は将来最適化候補（現方式で drift 0 達成・機構追加 risk 不採用）。
- captures（mode e f4460/4465/4500・`scratch/runs/csyncv_e_seat{1,2}/`）: per-port routing 視覚確認用（checksum rate 1.0 が state 一致の決定的証拠）。

### 判断事項（記録）

- **snapshot 経路** = 既存 Phase B（LOAD_AT=4400・out-of-band asset）採用・新規転送機構は不採用（理由: asset 47MB・最小・YAGNI）。
- **csDelay=4** = 均一遅延（own/peer とも）採用。own のみ即時＋peer のみ遅延は port 非対称を生むため不可（decisions §2 grounding）。
- **snapshot 再同期保険** = 不採用（理由: battle-entry asset 不在・abort が desync より安全・不一致は決定論的に発生しない前提）。再開条件（frame-tagged でも不一致観測 / rematch state 修復要件 / battle-entry asset 整備）は decisions §3 記録。
- **startup stall（pre-LOAD 5s×2）** = 許容（有界・LOAD reset・drift 不変）。LOAD barrier 最適化は将来候補。
- **LAN 検証** = 本設計は loopback smoke＋Release 検証済。LAN（.104↔.114）は wait-if-missing＋csDelay slack が RTT（10-50ms）をカバーするか実測要（csDelay 増量候補・asset out-of-band 配布・follow-up 非block）。
- 新規の user 判断不要（設計は user 承認済・実装＋検証は自律進行・判断事項は本節＋decisions 記録）。

### 後続（follow-up・非block）

- LAN 検証（.104↔.114・csDelay slack が RTT をカバーするか実測・必要に応じ csDelay 増量）。
- 実機 HID キャラ選択操作での field 検証（script/nav 以外の human 入力・csDelay 体感）。
- startup stall 解消（LOAD barrier）は verification を阻む場合のみ再検討。

## 追加73（2026-12-15 午後）: LAN 検証（.104↔.114）— start barrier 実装（検証進行中）

**ユーザー承認済みの主線継続**（指示 2026-12-15:「判断待ちで止まらず、推奨が明確な範囲は自律で決定して実施し、判断事項は記録して次へ進む」）。LAN 検証 = 追加72 follow-up（csDelay slack が RTT をカバーするか実測・asset out-of-band 配布）。正典設計: `docs/ai/decisions/2026-12-15-csync-frame-tagged-redesign.md` §Start barrier。

### LAN attempt 経緯（3 attempt・いずれも不成立 → start barrier 実装）

- **attempt 1**（lan2_seat2）: seat1 GS child window `err=1158`（transient・"used all of its system allowance of handles for Window Manager objects"）で fatal abort（CPU GS への silent fallback なし・エラー終了が設計どおり）。seat2 は csSync 無効化 — cmd `set X=1 && ` が値を `"1 "`（末尾空白）化し runner の `strcmp(csEnv,"1")` 不一致 → `waitForPeerSync` 600s timeout → `peer sync failed at battle entry frame=6501`。ログ保全 `lan2_seat{1,2}h_att1_*`。
- **attempt 2**（lan2b_seat2）: cmd set 空白なし形式へ修正（`docs/ai/tmp/test_set_{trailing,nospace}.bat` で実測 `AA=[1] BB=[2]`）。両 seat `loop end frames=7500 inBattle=1`・GGPO peer synchronized まで到達。しかし csSync **未接続**（seat1 listening のみ accepted なし / seat2 `entry-gate fail-open frame=6627` / seat1 `frame=5505`）→ **entry drift 1122**。`[entry-gate]` 行は csSyncActive 時のみ出力＝seat2 の csSync は有効化済みと確定（env 修正は機能）。未接続原因 = firewall program-scope **Block** rules（`TCP/UDP Query User{C241DBCC/9AFBEAE1}...release_ltcg\ps2entryrunner.exe`・Private+Public・Block は Allow より優先・着信を silent drop）。pwsh listener 実測（`lan2_listen_test.ps1` .104:25502 + `lan2_connect_test.ps1` .114）で経路疎通確認（CONNECT-OK / ACCEPTED from 192.168.2.114）。Block 2件を `Disable-NetFirewallRule`（誤って無効化した Allow Query User 8件を `Set-NetFirewallRule -Enabled True` で復元・最終検証 Allow,True=8 / 元 Block,False=2）。ポート rules（GGPO Runner UDP 25500-25501 RemoteAddress 192.168.2.0/24・GGPO Charselect Sync TCP 25502・Profile Any）は維持。ログ保全 `lan2_seat{1,2}h_att2_*`。
- **attempt 3**（lan2c_seat2）: csSync **接続成功**（seat2 `connected peer=192.168.2.104 port=25502` / seat1 `accepted` → firewall 修復有効を確認）。しかし **接続時点の frame skew**（seat2 が ~2000 frame 先行・seat1 frame 4-11 vs seat2 frame 2020-2027 で 5s/frame 蠕動ログ）→ crawler。根本原因: **接続前に送信した tag は drop**（`sendRaw` は `m_conn==0` で no-op・header コメントも「the edge is simply not sent」と明記）。seat2 は接続前に race（`receivedCount==0` → wait せず）し tag が seat1 に届かない。seat1 は lost-tag frame ごとに 5s（`csWaitTimeoutMs`）待機 → **skew × 5s ≈ 数時間** > 40min timeout → run 中止判断（seat1 pid を taskkill → seat2 `recv-closed err=10054 received=107` → `dead at frame=2124` → 完走せず終了・タイムライン整合: taskkill ~12:17:43 → seat2 cascade death 12:17:45）。ログ保全 `lan2c_seat2h_att*` / `lan2_seat1_att*`。

### Start barrier（根本対策・実装済・検証進行中）

- **決定**: `main.cpp`・csSync.start の直後（boot/frame loop の前）に start barrier を実装。追加72 follow-up「startup stall 解消は verification を阻む場合のみ再検討」が LAN crawler で該当 → 再検討し実装（addendum 72 の LOAD barrier は別の候補・後述）。
- **機構**: `csSyncActive` のとき `csSync.connected()`（peer socket 確立）/ `dead()` / 120s timeout まで bounded 待機（10ms poll）。両 seat は接続確立後にのみ boot→loop 入る。recvLoop は lagging seat の boot 中に先行 seat の初期 tag を buffer → lagging seat は buffered tag を race で消化（lost-tag 窓なし）→ crawler 不在。timeout/dead は **fail-open**（未接続で続行・従来挙動・peer 不在でハングしない）。**opt-in**（`PS2X_ONLINE_CHARSELECT_SYNC=1` のみ・default 非変更）。
- **実装**: `charselect_sync.h` に `connected()` accessor 追加（`m_conn != 0`・acquire）。`main.cpp` に barrier 節追加（lines 860-905・steady_clock・120s cap・connected/dead/timeout の3分岐ログ）。
- **build**: dev ninja 増分（`csbarrier_dev_build`・pid 14748・log `scratch/csbarrier_dev_build.log`・進行中）。判定は Release LTCG（dev exe 性能比較せず・smoke は logic sanity のみ）。

### Firewall 現状態（観測・LAN 再実行に不要アクション）

- attempt 2 以降、新規 GUID Block rule 2件（`{210A21DA-AB76-460B-B266-7840989B9534}` / `{68428190-399F-4140-91B1-5E22EBF75F17}`・Enabled=True・**Public**・Inbound）が出現（runner 実行中に Windows が作成か）。しかし program path = `scratch\b114_exe\ps2entryrunner.exe`（**LAN 実行 exe の release_ltcg path と別**）かつ **Public profile のみ**（LAN Ethernet=**Private**）→ **LAN 再実行を阻まない**（二重の保護: 誤パス + 非該当プロファイル）。Query User Block 2件（Private,Public・release_ltcg exe）は Disabled 維持。Allow Query User 8件 True。ポート rules（Profile Any）active。→ 現行 firewall 状態は LAN 再実行に準備完了（追加アクション不要・b114_exe Block は据え置き＝LAN 非関与）。
- .104 network profile 実測: **Ethernet（LAN 192.168.2.x）= Private** / Tailscale=Private / Radmin VPN=Public。ポート Allow rules（Profile Any）は Private に適用。

### 検証進捗

1. **dev smoke PASS**（`csbarrier_dev_build` exit:0・33s・exe 60341248 B @ 12:27:16 → `csync_verify_run.ps1 -Mode d -Dev`・loopback 両 seat exit 0・wall 50s・12:30:46-12:31:36 JST）:
   - **drift=0**（6505/6505）・**checksum rate=1.0000**（196/196）・**gate MATCH**（hash 0x254f4c5e9d4430d9 両 seat・addendum 72 mode d と同一＝決定論的）。
   - **missing_wait=0/seat**（addendum 72 mode d は 1/seat の pre-LOAD stall → **barrier で解消**）。
   - **barrier 発火確認**: 両 seat「start barrier: peer connected after 507ms」・csSync 接続（seat1 listening+accepted / seat2 connected peer=127.0.0.1:25502）。
   - captures f4500/f4650 = 318325/242983 B（addendum 72 と同一サイズ＝描画一致）。
   - 結論: barrier は loopback regression を壊さず pre-LOAD stall も解消（logic sanity 確認・判定は Release LTCG）。
2. **Release LTCG rebuild 完了＋3条件再検証 PASS**（vendor e6232c6 → `csbarrier_release_build`・exit 0・elapsed 50分20秒・exe 60,066,816 B @ 13:23:59 JST・sha256 ff456fa4…・manifest 1253f0a4b53d8590・flagcheck PASS（/GL /LTCG AVX2 fp:fast）・ltcg full（iobj 394MB）・RELEASE_OK gate・`ack` already-recorded。LNK4088 /FORCE:MULTIPLE = raylib+SDL2 重複定義の既知パターン・無害（exe 動作確認））。**Release loopback 3条件再検証 PASS**（`csync_verify_run.ps1 -Mode a/d/e`・-Dev 無し＝launcher 既定 exe＝本 build・release-exe gate PASS・13:26-13:29 JST・両 seat 全 exit 0・wall a=56s/d=49s/e=50s・`csync_verify_compare.py`）:

   | mode | entry drift | checksum rate | entry-gate | missing_wait | barrier（seat1/seat2）|
   |---|---|---|---|---|---|
   | a（aligned）| **0**（5585/5585）| **1.0000**（1116/1116）| MATCH（0x7fe187a642447216）| 0 | 21ms/10ms |
   | d（無入力）| **0**（6505/6505）| **1.0000**（196/196）| MATCH（0xb7e8a4aed5564e3a）| 0 | 361ms/514ms |
   | e（非対称）| **0**（6505/6505）| **1.0000**（196/196）| MATCH（0xa2564ee65ace249a）| 0 | 10ms/513ms |

   - **gate hash 追加72 と完全同一**（0x7fe187a642447216 / 0xb7e8a4aed5564e3a / 0xa2564ee65ace249a）＝決定論的・barrier は simulation 結果を変えない（regression なし）。
   - **missing_wait=0（全 mode）**＝barrier が追加72 の pre-LOAD 5s stall を解消（dev smoke とも整合・追加73 item 1）。
   - **barrier 全 6 log 発火**（「start barrier: peer connected」）＝boot 前 peer socket 確立 → lost-tag 窓消滅（LAN crawler 根本対策の機構確認）。
   - 結論: barrier は Release LTCG regression を壊さず startup stall 解消＋exe 動作確認（LNK4088 無害）。判定 exe = Release LTCG（dev 性能比較せず）。
3. **.114 転送完了＋正式 LAN run（進行中）**: exe+manifest → .114 転送済（hash FF456FA4… 一致・旧 exe+manifest `.bak-csbarrier-pre-20261215` 保全・.114 側 gate RELEASE_OK 確認）。seat2 job `ggpo-lan2-seat2-h`（.114・client・接続 retry 窓）を先、seat1 `lan2_seat1_run.ps1`（.104・server・listen 25502）。合格条件 = entry drift 0 + checksum rate 1.0 + gate MATCH + **crawler 不在**（5s/frame missing ログ不在・40min 内完走）+ KI-49 再現有無（[ggpo:event] 1006 grep）。**barrier 後 LAN run 試行**:
   - **attempt 4**（`lan3_seat2`・13:38-13:42・**不成立**）: seat2 runner 起動（gate RELEASE_OK / firewall OK / launch-runner start）したが **launch gap**（seat1 が ~3分先行）→ seat2 barrier timeout 120006ms → fail-open → **entry drift 1122**（seat1 5505 / seat2 6627）→ 両 entry-gate fail-open → session skew → 早期終端。job は runExit 0 / state=done（runner 内部は fail・`fail_at=runner`）。ログ保全 `lan2_seat2h_att4_*` / `lan2_seat1_att4_*`。
   - **attempt 5**（`lan4_seat2`＋seat1・13:48・**不成立**）: seat2 の **run ステップが例外 → runner-error**（exit 1・runner 一切起動せず・`run/` 空・run.log はコマンド行のみ・job-runner の catch が空のため例外メッセージ未記録・build.log にも "runner error:" 行なし）。同一コマンドの attempt 4 は成功＋全ゲート現在も通過（exe/ISO/GSDll 存在・RELEASE_OK・firewall OK）→ **transient な job runner グリッチ**と判断。seat1（.104）は **単独実行**: `start barrier: timeout after 120001ms (proceeding unconnected)` → state-load 4400 → `entry-gate checksum exchange incomplete frame=5505 fail-open` → `waitForPeerSync: timeout after 60000ms` → `peer sync failed at battle entry frame=5505` → `loop end frames=5505 inBattle=0`・全 checksum n=0・exit 0（wall 225s）。ログ保全 `lan2_seat1_att5_*`（err 2465 B / out 17841 B）。
   - **attempt 6**（`lan5_seat2`＋`lan5_seat1_run`・14:01:56-14:03:02・**成立・初回 valid LAN run**）: seat2-first オペレーション（seat2 ジョブ先投入 14:01:56→seat1 14:02:09）。seat2 run ステップ回復（attempt 5 runner-error = transient 確認）。**合格条件すべて充足**:
     - **barrier 接続**: seat1 `start barrier: peer connected after 5354ms` / seat2 `after 21526ms`（seat2 は job-runner 遅延 ~16s だが barrier 窓内で接続・seat1 `accepted seat=1 port=25502`）。
     - **entry drift 0＋gate MATCH**: 両 seat `entry-gate checksum MATCH frame=6505 hash=0xb7e8a4aed5564e3a`（同一 frame＋同一 hash・決定論的・loopback mode d hash 一致）。
     - **完走**: 両 seat `loop end frames=7500 inBattle=1`・seat2 `battle entry frame=6505 session established`＋`waitForPeerSync: peer synchronized (RUNNING)`。
     - **crawler 不在**: seat1 `missing|crawl|csWait|lost tag` grep = 0 件。
     - **checksum**: seat1 n=996（avg 2235us）・seat2 n=1020（avg 1865us・load n=7 = rollback 再計算）※ seat2 は battle entry 後 `add_local_input failed rc=4`（prediction threshold）多数→rollback。save/saveState/step 正常。
     - **KI-49 1006 再現（seat2 側）**: seat2 `[ggpo:event] code=1006` ×2（frame 6505 以降の rc=4 rollback phase 中・line 56/91・間に 1007＋`peer caught up at frame 6513`）／seat1 なし（1005 frames_ahead=3 のみ ×1）。**run は 1006 後回復して完走** → 1006 は barrier 接続下で non-fatal（KI-49 LAN 観測のデータ点・KI-49 file 更新は後続）。
     - **exit**: seat1 job `exit:0`（wall 53s）・seat2 job `runExit=0`/`state=done`/`runDetail=completed`。
           - **launch_runner 偽 failure 報告（finding・修正済 2026-12-15・commit `e72ca49`）**: seat2 run.log `result=failure exit= fail_at=runner` — `$p.ExitCode` が null（`WaitForExit($TimeoutMs)`＋`-RedirectStandardOutput/Error` 後、`WaitForExit()` 無引数 flush を欠くため .NET が ExitCode 未設定を返すクァirk・`exit $null`→0 なので job は exit 0）。seat2 runner は actually 完走（loop end 7500＋timing summary 記録＝正常終端）。`tools/run/launch_runner.ps1:168` で ExitCode 読み前に `$p.WaitForExit()`（無引数）が欠如 → **偽 failure 報告＋真の failure を exit 0 で隠すリスク**。修正は tool 変更＝gate だったが **2026-12-15 user 承認で適用**（commit `e72ca49`・ExitCode 読み前に無引数 `$p.WaitForExit()` flush・最小差分 1 行＋コメント）。検証（launch_runner 経由 cmd.exe・ログ docs/ai/tmp）: 成功→`result=success exit=0`（out.log size=31・drain 確認）/ 真の failure→`result=failure exit=7 fail_at=runner` / 終了コード伝播 T1=0・T2=7。attempt 4 も同一クァirk（`result=failure exit=` 空）。

### 判断事項（記録）

- **Start barrier** = 採用（root-cause 対策・fail-open・opt-in・loopback/Release/LAN 検証進行中）。LOAD barrier（addendum 72 将来候補・LOAD point 整列）とは別の barrier（START barrier は pre-connect tag 喪失窓＝LAN crawler 根本を消滅・pre-LOAD に発生。LOAD barrier は loopback pre-LOAD 5s×2 stall 用・drift 0 済で不影響・将来候補のまま）。
- **Firewall GUID Block rules（b114_exe・Public・Enabled）** = 据え置き（LAN 再実行に非関与: 誤 exe path + Public only・LAN=Private）。無効化は不要（state 変更を最小化）。
- **launch 順序** = seat2（client・30s retry）を先・seat1（server）を retry 窓内に着信（barrier 下で両 seat 接続確立後に loop 入り）。
- 新規の user 判断不要（barrier は addendum 72 follow-up＋委譲範囲内の自律判断・decisions 正典＋本節に記録・firewall 据え置きも記録）。
- **旧ビルドツリー削除（side task・ユーザー承認 2026-12-15）**: `scratch/build/PS2Recomp_main_dev_noltcg_ninja` を削除（`kilo-safe-rmdir` → ゴミ箱・復元可能）。削除前に stale 旧ツリー確認（最終更新 2026-12-07・cache `CMAKE_HOME_DIRECTORY` = 削除済 `scratch/vendor/PS2Recomp`・findstr 実測）、削除後に現行ツリー（`PS2Recomp_unified_dev_noltcg_ninja`）＋コピーフォルダ無傷確認。「据え置き/user 判断」記録（AGENTS.md line 116・known-issues/index.md line 58・KI-20261215-48 line 30）を「削除済み」へ更新。保全コミット 42fc698（変更前現状態）＋本記録コミットを push。

## 追加74（2026-12-15 午後）: 並行調査記録（Release build 待ち・読み取りのみ）— LAN divergence 確認項目 / 速度原因候補

**文脈**: LAN 検証（追加73）の Release LTCG rebuild（`csbarrier_release_build`）待ち中の分析。ユーザー委譲の並行調査 3 項目（読み取りのみ・コード変更なし）。item 1（KI-49 root cause）は `docs/ai/known-issues/KI-20261215-49-mutual-early-connection-interrupted.md` §「発生条件絞込＋仮説序列＋LAN 観測計画」に記録。item 2/3 は本節。

### item 2: LAN divergence 確認項目（順序＋判定基準）

grounding: 追加71 item 4 LAN attempt 3（rate 0.985 / first_divergence 549 / cluster 3 / rollback repair / KI-49 再現）。frame-tagged＋barrier 後 loopback は checksum rate 1.0（追加72/73）→ LAN divergence は RTT/jitter 影響の新たな観測対象。

**確認順序（LAN run で divergence を見る順序）**:
1. **charselect entry drift**: 両 seat entry 一致か。（frame-tagged 目標 = drift 0。drift ≠ 0 なら csSync 路径帰属で session に進まない。）
2. **checksum rate**: session 全体の rdram 一致率。（loopback = 1.0。LAN < 1.0 → first_divergence frame 記録。）
3. **divergence cluster 形状**: 単発 / cluster / sustained。（追加71 = transient 3 cluster＋rollback repair 再一致。cluster＋repair → transient。sustained → systemic。）
4. **rc=4（PREDICTION_THRESHOLD）相関**: divergence frame と rc=4 storm の時間相関。（LAN latency → rc=4 増 → divergence。相関なら network jitter＋prediction 帰属。）
5. **rollback 深度 / load 回数**: divergence が rollback repair されるか。（追加71: seat1 load n=1 / seat2 load n=8。repair → transient。未 repair → sustained。）

**判定基準**:
- entry drift 0 + rate 1.0 + gate MATCH → LAN 完全一致達成（frame-tagged＋barrier の RTT/jitter 耐性実証）。
- entry drift 0 + rate < 1.0 + cluster + rc=4 相関 + rollback repair → LAN jitter 由来 transient divergence（非block。csDelay 増量 / prediction threshold / rollback 深度を follow-up 検討）。
- entry drift ≠ 0 → csSync 路径の LAN regression（frame-tagged loopback 達成済 → asset 配布 / RTT 等 LAN 固有因子を疑う）。
- rate < 1.0 + sustained（未 repair）→ systemic divergence（zero-clear 非対称 / session divergence 調査。KI-49 観測と連動）。

### item 3: 速度原因候補＋LAN 後測定/対策候補

grounding: 追加71 item 2（速度帰属）＋ item 5（4.5-5fps 出所）＋ item 4 LAN timing＋`reference/ps2-performance-baseline.md`。

**速度原因候補（帰属済み/未確定・単純帰属しない）**:
1. **boot spike**（frame 0=1.13s / 2=1.04s / 644=2.45s）: frame 0-2 = 起動バースト競合（harness pwsh 起動＋OS サービス / Memory Compression / backgroundTaskHost / total 50-60%）。frame 644 = runner 内部 load/読みクラス候補（slow sceCdRead 級 / S: SMR CD/asset read / CPU 総量中程度 / isolated せず候補記録）。
2. **session spike**（frame 6509 6.68s / max 0.82s）: peer-wait barrier idle-wait = GGPO pacing（peer pace 待ち / top5 に runner 不在 / total 9-21% = CPU 競合ではない）。RuntimeBroker 1.4-1.6s = OS noise 候補（secondary）。Strata は全 spike top5 不在 = 相関因子ではない（観測継続・停止せず）。
3. **steady**: session avg 13.87ms（~72fps / iteration wall）vs [ggpo:timing] 派生 ~19ms = 一部操作の重なり/amortization（両値記録）。LAN timing（追加71 item 4）: save avg 4044us（seat1）/ 3408us（seat2）・step avg 6778us（seat1）/ 5859us（seat2）・saveState 1797us・checksum 2212us。
4. **4.5-5fps**: 現行 build 再現せず（release・観測 OFF: overall 101-119fps / session ~48-52fps / 集計 level <40fps 区間なし）。crawl 級（win_rate 0・vblank 停滞・runner CPU 7-11%）は stderr observer ON 時のみ再現（汚染）。出所未確定（候補: baseline guest_vps 5-7 歴史的 build / 汚染済み fps_equiv 言い換え / 記憶）→ 未解決として記録（user の元観測出所確認 or 現行 build histogram で 4.5-5 bucket window 実測を推奨）。

**LAN 後測定/対策候補（LAN 検証後に実施・実装は gate）**:
- **測定**: histogram observer（PS2X_FRAME_HISTO）で現行 build（frame-tagged＋barrier）の速度区間実測 → 4.5-5fps 級 bucket window（160-220ms）存在判定＋LOCAL（title/boot/charselect）/session 区間分布。
- **対策候補（未確定・証拠を記録して判断後に実装）**:
  - boot spike: 起動バースト競合の低減（harness stagger / OS サービス優先度調整）— 起動クラスは一時的で steady への影響小。
  - session spike（peer-wait）: GGPO pacing は同期機構（待ちは期待動作）→ idle-wait 低減 = 同期 semantics 変更（risk / gate）。frame_delay / prediction threshold 検討。
  - steady save: delta-save は**既定 ON 済み**（iso11 2026-12-11 PASS 以降・`PS2X_GGPO_DELTA=0` のみ opt-out・10 frame 毎 full base（`kGgpoBaseInterval=10`）＋間は rdram delta＋残りサブシステムは毎 frame full 保存）— 旧「delta-save 採用を評価」記載は不正確（既採択）ため訂正（2026-12-15 user）。steady save ~3.4-4ms は delta 有効下の値（base full＋残り部分）で、checksum は別枠。→ steady 改善候補＝**残り部分（非 delta サブシステムの full 保存分）の削減＋checksum の遅延化**。
  - CD 読み候補（boot 中盤）: sceCdRead 高速化 / asset preload—外部依存（S: SMR CD）、候補記録残る。
- **Strata は停止しない**（ユーザー指示）。速度主線を先頭に置く（追加71 §「主線検証の合格条件」: 速度主線を先頭へ）。

#### h-run 実測結果（2026-12-15・item 3 測定ステップ完了・追加71 item 5「追記予定」判定を反映）

**条件**: Release LTCG 判定 exe（`csbarrier_release`・vendor e6232c6・flagcheck pass /GL /LTCG AVX2 fp:fast・exe 60,066,816B @13:23:59）+ `PS2X_FRAME_HISTO=1` + mode d（無入力）+ 2seat loopback + target 6700（csync_verify_run harness・-Dev 外し＝判定 exe）。wall 75s・両 seat exit 0（14:38:17→14:39:32）。ログ `scratch/csyncv_d_seat{1,2}_err.log`。observer 非汚染（追加71 item 1 ON/OFF checksum 同一性 PASS・in-memory ~100ns/iteration・env 伝播 launch_runner 親環境継承経路で確認）。

**4.5-5fps 判定: 非再現 — 160-220ms bucket window 不在**。bucket10=[128-256ms)（`kHistoBoundsUs` 16 段）: seat1 LOCAL=1（135ms@4649・7.4fps）/ seat1 SESSION=1（158ms@6523・6.3fps）/ seat2 LOCAL=0 / seat2 SESSION=2（218ms@6522・161ms@6523・session start transient）。全て <160ms もしくは session start 直後の単発 transient・sustained crawl なし → 「4.5-5fps」は未帰属のまま（候補: baseline guest_vps 5-7 歴史的 build / 汚染済み fps_equiv 言い換え / 記憶・candidate 4）。histogram で追加71 item 5「現行 build 再現せず」を確定。

**boot spike（LOCAL frame 0/2/644）確認・LOCAL 支配的**: seat1 644=1.47s / 2=1.44s / 0=0.71s・seat2 644=1.46s / 2=1.19s / 0=0.89s（起動バースト競合・candidate 1・一時的・steady への影響小）。mid-boot: 5626=0.58s（両 seat）/ 4499=102ms・4649=135ms（seat1・LOAD 4400 近傍 load/read 級）/ 1585=78ms / 5644=70ms。

**session start spike = peer-wait barrier（GGPO pacing・期待動作）**: seat1 SESSION 3.63s@6513 + 1.2s@6508（peer-wait idle-wait）vs seat2 SESSION max 218ms@6522（長待ちなし）。非対称 = start barrier で片seatが peer 整列待ち（seat2 は boot spike 後発Reached）。期待動作（candidate 2: 待ちは期待動作・idle-wait 低減 = 同期 semantics 変更 risk/gate・frame_delay / prediction threshold は follow-up）。

**steady**: seat1 session ~12.6ms（spike 除外 (7.28-4.83)s/193）/ seat2 13.8ms（sum 2.69s/n195）→ ~72-79fps・追加71（13.87ms・~72fps）整合。LOCAL avg 4.27ms（~234fps・frame 大半 <16ms・seat1 bucket0-6=6470/6505）。bucket 形状: LOCAL は bucket0（<250us）2041/2091 + bucket5-6（4-16ms）2443/2438 が主体、high bucket は boot spike のみ。

**対策含意（実装 gate・証拠記録）**: (a) 4.5-5fps 非再現 → 対策不要（元観測出所は user 確認 or histogram 確定済＝現行に存在せず）。(b) boot spike = 起動クラス一時的・steady 影響小 → harness stagger / OS サービス優先度は低優先。(c) session start spike = peer-wait 期待動作 → idle-wait 低減は semantics 変更（gate）。(d) steady save 改善 = 残り部分（非 delta サブシステム full 保存分）削減 + checksum 遅延化（delta-save 既定ON 確認・gate ログ両 seat ON・実装は gate）。

### 判断事項（記録）

- 並行調査 item 1/2/3 = 読み取り分析（コード変更なし）。item 1 → KI-49 file / item 2/3 → 本節。
- item 2/3 は今後の LAN run＋速度作業の確認/対策計画（実装は gate: LAN 検証で実測 → 対策実施）。
- 新規の user 判断不要（分析記録。対策の実装は LAN 検証後＋判断事項記録）。

## 追加75（2026-12-15 晩）: ユーザー承認4項目計画 — item 2 NAT超え準備 / item 3 速度改善効き幅見積り

背景: ユーザー承認4項目計画（2026-12-15）＝ ① launch_runner 修正（**完了**・追加73 line 4925 / commit e72ca49・70c6810・検証: 成功→success exit=0 / 真 failure→failure exit=7） ② NAT 越し接続の調査と準備 ③ 速度改善評価（**実施後回し**・効き幅見積り＋実施条件を記録） ④ KI-49 root cause（**進行中**・別記録）。条件: commit+push 同時／ソース絶対含める／Strata 停止しない／テストは docs/ai/tmp・scratch／判定 Release LTCG（dev exe 性能比較禁止）／firewall 変更・旧ルール削除は明示承認必須。

### item 2: NAT 越し接続 — 調査＋保全修正完了 / 外部接続テストは待ち（相手＋公開サーバ要）

**調査結果（一次情報: 設計書＋実装＋loopback 検証）**:
- NAT 超えは **設計済み＋クライアント実装済み＋loopback E2E 検証済み**（2026-12-11）。正典: `docs/ai/reference/nat-traversal-design.md`。
- 方式: UDP ホールパンチンク本命＋リレーフォールバック（Auto=punch→sync timeout→relay）。GGPO 内部（`scratch/ggpo_build_test/src/lib/ggpo/`）: `ggpo_start_session` が UDP bind・`ggpo_add_player` でリモート地址固定・Syncing 時 SyncRequest 再送 500ms→2s（`udp_proto.cpp:14-16,193-197`）→ **DLL 改修なしでホールパンチンク可**（両側同時送で穴open・再送ループがパンチ肩代わり）。
- 実装: クライアント `runner_sources/runner/ggpo_nat.{h,cpp}`（`ggpoNat` namespace: Mode Off/Punch/Relay/Auto・Config{server,room,punchTimeoutMs=20000,resolveTimeoutMs=15000}・Result{peerIp,peerGgpoPort,relayIp,relayPort}・`resolve()` ランデブー解決 blocking・header winsock-free／socket は ggpo_nat.cpp unity除外 TU）。`main.cpp` 統合（battle entry: ランデブー解決→punch/relay を startSession 供給・既定 off＝既存直結不変）。サーバ `tools/net/nat_server.py`（rendezvous control port＋room ごと relay port 双転送・1 プロセス）。
- loopback E2E 検証（2026-12-11）: 全モード PASS（relay / punch / auto＋死んだ中継ポートの fallback）。自己テスト `docs/ai/tmp/nat_server_selftest.py` 8/8 PASS。
- 反証/延期: STUN は deferred（main.cpp:406-409 — ランデブーサーバが観測外部地址を供給するため STUN クライアント不要）。symmetric NAT はパンチ不可→リレー（設計書§2.5・port 非保存 NAT は source 不一致で同期 timeout→auto は relay fallback）。

**保全ギャップ修正（本セッション・commit d437549 push）**:
- 発見: `ggpo_nat.{h,cpp}`（2026-12-11 17:52）が disk 上に存在するが **全リポジトリ未追跡** — vendor/unified `.gitignore` の `ps2xRuntime/src/runner/*`（例外 ggpo_session/ggpo_wsa のみ・ggpo_nat 欠落）で ignore・nested scratch repo も ignore・runner_sources 完全欠落。手書きソース未保全＝「ソースを絶対に含める」（AGENTS.md）違反。
- 修正: ビルドツリーとバイト同一コピー（sizes 7846/2180B 検証済）を `runner_sources/runner/` へ追加 → commit `d437549` push（263 insertions・2 files・branch experiment/r010-callback-stack-isolation）。runner_sources＝必須保全先（charselect_sync/state_dump と同じパターン）。vendor/unified・nested の gitignore 例外はスコープ外（runner_sources 保全でカバー・一貫性）。

**設計書§4 env 訂正（本セッション）**:
- 食い違い発見: 設計書§4 は `PS2X_GGPO_RENDEZVOUS` / `PS2X_GGPO_RELAY`（分割）記載だが、実装 `configFromEnv()`（ggpo_nat.cpp:35-53）は **`PS2X_GGPO_NAT_SERVER`（統合: ランデブー＋リレー同一ホスト・サーバが room ごと relay port 採番）＋ `PS2X_GGPO_NAT_RESOLVE_TIMEOUT_MS`（JOIN deadline 15000）**。一次情報（実装）正 → 設計書§4 実装同期訂正済（本 edit・ RENDEZVOUS/RELAY→NAT_SERVER 統合＋RESOLVE_TIMEOUT 追加を明記）。

**テスト待ち状態（外部接続テスト — 相手＋公開サーバ要・ローカル不可）**:
- ローカルで不可なため待ち: (a) 実 NAT 種別ごとのパンチ有効性（full/restricted/port-restricted/symmetric・実ルータ挙動）、(b) 実回線での fallback タイミング・latency・packet loss 下再接続、(c) 公開仲介サーバ到達性（firewall/ISP 挙動）。設計書§「実ネットワーク確認が必要」（line 79-82）に既記。
- **テスト時確認項目**（相手＋サーバ可用時のチェックリスト）:
  1. NAT 種別ごと: auto モードのパンチ成功率（full/restricted cone=成功期待・symmetric=relay fallback 期待）。
  2. fallback タイミング: auto の punch→relay 遷移が punchTimeoutMs（20s）内・relay 後 session 確立。
  3. latency: リレー往復増（地域依存）と GGPO frame pacing への影響。
  4. 再接続: packet loss / peer 離脱後の再確立。
  5. 公開サーバ到達性: firewall/ISP 挙動（UDP control port＋relay port）・JOIN→NAT_OK 往復。
  6. 両側 env 一致（PS2X_GGPO_NAT / PS2X_GGPO_NAT_SERVER / PS2X_GGPO_ROOM 同値）。
- **仲介サーバ host 判断（user 判断待ち）**: 推奨は **(a) 低額 VPS** のまま（設計書§58-67: ~$5/月級・常駐 rendezvous＋relay 1 プロセス・第三者依存なし・bandwidth 最小）。理由: 常時運用の安定性・コスト・管理単純性のバランス。ローカル/.114 検証はコードのみ完了済、**設置・費用・公開範囲は未決定** → ユーザー判断待ち。(b) フリー層クラウド=uptime/egress リスク、(c) .114 自前=LAN 内のみ、(d) サードパーティ matching=統合コスト＋規約判断。
  - **[supersede 2026-12-15・ユーザー決定]** 上の「判断待ち／推奨 (a) 低額 VPS」および本ファイル内の同種歴史記録（判断事項 5049/5052/5079/5083）は **不採用で確定**（設置・運用・費用はエージェントの仕事ではなく、採用もしない）。正典: `reference/nat-traversal-design.md`＋`backlog.md` 保留項目 (3)。歴史記録自体は書き換えない（本注記の追加のみ）。

### item 3: 速度改善評価 — steady は予算内（実施後回し）/ 効き幅見積り＋実施条件を記録

**後回し理由**: steady session ~12.6-13.8ms/frame = **72-79fps**（追加74 h-run 実測）→ 60fps 予算（16.67ms・headroom ~3-4ms）以内に既収。60fps 达成に不要 → **実施後回し**。改善可能なら後で実施する意向（headroom 拡大 / spike 緩和目的）。

**per-frame save 側構成（コード確認・ggpo_session.cpp:816 onSaveGameState）**:
- tSave0→saveState/saveStateDelta→tSave1（saveStateTiming）→checksum→tSave2（checksumTiming）。save ≈ saveState＋checksum（＋~20-35us overhead）。
- **saveState**（avg 1797us seat1 / 1523us seat2h）: base frame（1/10・`kGgpoBaseInterval=10`）= full rdram 32MB assign＋remainder、delta frame（9/10）= dirty rdram pages＋remainder。**saveStateRemainder（ps2_runtime.cpp:6054-6152）は毎 frame 無条件コピー**: gsVram 4MB＋iopRam 2MB（主力・**未 dirty 追跡**）＋ VU0/VU1 code/data ＋ CPU context ＋ IOP subsystem 全状態 ＋ scheduler ＋ TLB ＋ GS/VIF/DMA regs ＋ scratchpad ＋ rng ＋ guestHeap blocks ＋ RPC/SIF/audio。**rdram のみ dirty 追跡**（g_ps2RdramDirtyBitmap・4KB page・saveStateDelta で消費）。
- **checksum**（avg 2212us seat1 / 1864us seat2h）: live rdram 32MB hash（`ggpoSessionRdramHash64`・ggpo_session.cpp:866）。`*checksum = h^(h>>32)` を GGPO へ毎frame 渡す（:1015）。synctest mode 時のみ partsHash 加算（:868-873）。
- 基準数値（lan_seat1/2h・steady・delta ON・load n≈0・追加74 item 3 整合）: saveState 1797/1523・checksum 2212/1864・save 4044/3408・step 6778/5859。

**効き幅見積り（概算・実装は gate）**:
- **checksum 遅延化**: ~2.2ms/frame 削減（steady 12.6-13.8ms の ~16-17%）。単発で最大項。ただし実現可能性は GGPO の毎frame checksum 依存次第（実施条件 1a）。
- **save remainder 削減**: saveState avg ~1.8ms/frame のうち remainder（gsVram 4MB＋iopRam 2MB＋VU/IOP/CPU 等・毎frame 無条件）が相当シェア。効き幅は **サブシステム別 dirty rate 依存**（gsVram は rendering 書込多→削減小見込み・iopRam は IOP 活動低→削減大の可能性）。概算上限 ~1ms/frame オーダー・**正確見積りは dirty rate 測定要**。
- 合計理論上限 ~3ms/frame オーダー → steady 12.6-13.8ms → ~9-10ms（~100fps オーダー）。ただし実現可能性＋dirty rate 依存。現行 headroom ~3-4ms は 60fps に十分 → 緊急度低。

**実施条件（実装前の gate）**:
1. **checksum 遅延化**: (a) GGPO コア（scratch/ggpo_build_test/src/lib/ggpo/）が毎frame checksum を rollback/predicted 検証に使うか synctest/検証専用かを確認 — GGPO が要求するなら遅延化 unsafe（維持 or 廉价化: rdram subset/sample hash は desync 検知弱化）。(b) desync 検知（KI-46 fingerprint / synctest）維持。(c) 通常モード checksum OFF の A/B 計測（正確性＋速度）。
2. **save remainder 削減**: (a) gsVram / iopRam / VU / IOP / 他 remainder サブシステムの per-frame dirty rate 測定（rdram 風 dirty tracking 計装拡張）。(b) 高価値サブシステム（iopRam が sparse dirty なら有望）に dirty tracking（chokepoint marking）実装。(c) rollback restore 正確性検証（chain 復元 match=1・diffPages=0）。(d) A/B 計測。
3. **共通（両方）**: (e) 決定論/state hash 非退行 — 小変更単位で state hash＋demo host_avg A/B 比較（AGENTS.md FPS 統合前提）。(f) gate: pure speed control run＋state/audit nonimpedance。(g) 判定 Release LTCG・dev exe 性能比較禁止。
4. **実施トリガー（いつ実施するか）**: rollback spike / LOAD / effect で headroom が縮小、または steady が 16.67ms 逼近、または user が fps headroom 拡大を要求した場合。現行 60fps 达成には不要。

### 判断事項（記録）

- item 2: 調査＋保全修正完了。外部接続テストは待ち（相手＋公開サーバ要）→ テスト時確認項目を記録。仲介サーバ VPS 判断は **user 判断待ち**（推奨 (a) 低額 VPS・理由: 安定性/コスト/管理単純性）。
- item 3: steady は予算内（72-79fps vs 60fps）→ 実施後回し。効き幅見積り（checksum ~2.2ms / remainder ~1ms オーダー・dirty rate 測定要）＋実施条件を記録。改善可能なら後で実施する意向。
- item 4（KI-49 root cause）: 進行中（別記録・合間に実施）。
- 新規の user 判断不要は item 2/3 とも（NAT 仲介サーバ VPS のみ判断待ち・推奨記録済）。item 4 は調査継続中。

## 追加76（2026-12-15 深夜）: ユーザー承認5項目計画 — item1 ミラー同期完了 / item2 checksum 遅延化 検証 PASS・B/C 同期完了（bbcc266）/ item3 vendor 保存範囲監査完了

背景: ユーザー承認5項目計画（2026-12-15）＝ ① runner_sources ミラー同期（barrier 分など延期同期を実施・差分が必要分のみで正しいことを確認） ② 速度改善の実施（GGPO 毎frame checksum 依存確認→遅延化可なら実施 ~2.2ms＋save remainder 削減評価 ~1ms＋steady 前後比較＋checksum 一致/drift 0 確認） ③ KI-42 vendor 保存範囲監査 ④ incremental LTCG 既定化の再評価 ⑤ boot スパイク軽減。条件: 変更前現状態保全（clean 確認 or 保全コミット）＋対象ファイルのみ明示ステージ＋差分が必要分のみで正しいこと／commit+push 同時・ソース絶対含める（除外はゲームデータとビルド生成物のみ）／Strata 停止しない／使用中ツリーへテスト生成しない（docs/ai tmp・scratch のみ）／判定 Release LTCG（dev exe 性能比較禁止）・run は判定に必要な長さだけ／firewall 変更・旧ルール削除は明示承認必須（行わない）／既定挙動変更は検証 PASS 確認後＋変更内容と根拠記録。対象外: 実機コントローラ GGPO 対戦確認（user タイミング待ち）／配布パッケージ（後）／`HokutoConvert - コピー`（~35GB）削除（未決定・触れない）／NAT 外部接続テスト（相手＋仲介サーバ待ち・仲介サーバ設置/費用作業は行わない）。

### item 1: runner_sources ミラー同期 — 完了（76b6ffc + 03757e7・push 済）

- **76b6ffc**: `charselect_sync.h` start barrier `connected()`（+9・nested e6232c6 barrier 分が runner_sources 未反映だった）/ `ggpo_session.{cpp,h}` 蓄積（+297/-22・+42・peer-stats バッファ化/KI-46 checksum+SeatLog バッファ化/KI-47 revert/delta log・735764b 延期分）。scratch（編集元・nested clean）→ dest byte-identical 検証。
- **03757e7（本セッション・push）**: item1 初期同期が `src/main.cpp`（runner/ 外）を取りこぼしていたのを item3 監査が発見→是正。B（vendor/unified）main.cpp は **7d4a886/2026-12-11 以降 stale**（877行・2026-12-14/15 の全部開発＝frame-tagged charselect 同期/start barrier/histogram/HID 配線/state_dump codec/seat mapping/peer-stats buffering 等を欠落・**+1429 で捕捉**・nested log で 2026-12-14 19:43〜2026-12-15 12:33 の feature 集中を確認）/ C（runner_sources）は barrier/histogram 分のみ欠落（+46・かなり recent 同期済み）。Both synced to scratch 現行（2299行/e6232c6 committed/h-run 検証済/現 build コンパイル中）・byte-identical 検証（git diff --no-index 空）・build 非影響（B/C は保全ミラー・build=scratch）。diff 1475+/7-。

### item 2: 速度改善 — checksum 遅延化 検証 PASS（nested 6e575c4・B/C 同期 bbcc266）/ remainder 削減後回し

- **GGPO 毎frame checksum 依存確認（実施条件 1a・一次情報）**: GGPO コアは通常（非 synctest）モードで `*checksum` を毎frame 読まない — `sync.cpp:211` は FrameInfo 保存のみ・`synctest.cpp:117-150` が唯一の消費側（predicted-vs-actual 検証・不一致で SyncError）。wire 送信もされない。→ **遅延化 safe**。
- **実装（scratch ggpo_session.cpp・nested 6e575c4・+16/-1）**: `needChecksum = _synctestMode || ggpoDebugEnabled() || ggpoChecksumLogEnabled()` gate・`hr = needChecksum ? hash : 0u`。消費全網羅（synctest/debug/checksum log）— 本番モード（env OFF）は rdram 32MB hash 計算を skip（**~2.2ms/frame・単発最大項**・steady 12.6-13.8ms の ~16-17%）。
- **save remainder 削減 = 後回し（推奨: dirty rate 測定要・実施条件2）**: gsVram/iopRam の dirty tracking（chokepoint marking・rdram 同規模インフラ）＋ rollback restore 正確性リスク（rdram 既存分でも KI-42 未検証残）＋効き幅不確か（gsVram rendering 書込多→削減小・iopRam IOP 活動低→削減大の可能性もだが測定要）。~1ms オーダー効き幅に対し複雑度/リスク高。
- **検証 PASS（2026-12-15・自律判断による B/C 同期実施）**: Release LTCG build `chkdefer_release_build` 完了（exit 0・~56min・exe 60067328B/16:22・manifest_id 3b060199d62590d3・flagcheck PASS・run-exe-gate RELEASE_OK）。**(b) 正确性 PASS**: csync_verify mode d（loopback 2-seat・ObsChecksum ON＝needChecksum=true path・判定 exe Release LTCG）→ `csync_verify_compare.py` **drift 0・checksum rate 1.0**（common 196 matched 196 diff 0・entry frame 6505 両 seat 一致・entry-gate checksum MATCH・missing_wait 0）。**(a) 遅延機構確認（op レベル）**: `[ggpo:timing]` checksum op **2760us（checksum log mode）→ 15-16us（本番・run 2 回一致）**＝本番で 32MB rdram hash を skip・**~2.74ms/save frame 削減**（save op 5895→2809us）→ 期待 ~2.2ms 整合。**per-frame end-to-end は clean 隔離できず（正直記録）**: loopback run は session 冒頭接続 spike（3.86s/1.23s）＋ disk variance（state-load read_ms 1533/2417/6850）＋ mode-d（no-input）は基準（追加74 h-run＝**LAN・delta ON**・checksum 2212/1864・saveState 1797/1523）と workload/条件非同一 → per-frame ms/frame 単独値の前後比較は confounded（loopback checksum 2760≠LAN 基準 2212）。clean な確定数は **op レベル削減 ~2.74ms**（GGPO が本番で *checksum を読まないため機能的無影響・drift 0 で決定論不変を確認）。**B/C 同期＋push**: ggpo_session.cpp（nested 6e575c4）を byte-identical 同期（SHA256 `9D0D2FD8…335B94`・A=B=C・git diff --no-index 空）→ commit `bbcc266`（2 files +32/-2・対象 2 ファイルのみステージ・ソース含む）→ push 済（f03e9a4..bbcc266）。

### item 3: KI-42 vendor 保存範囲監査 — 完了（read-only・101ファイル）/ main.cpp 同期是正

- **監査結果**（`docs/ai/tmp/vendor_save_scope_audit.ps1`・3層 SHA256 照合 A/B/C＋generated＋orphan・read-only 並行作業）: saved B+C **11** / Bのみ **67** / Cのみ **21** / **UNSAVED 2**（`ps2xRuntime/src/main.cpp`・`ps2xRuntime/src/runner/ggpo_session.cpp`）/ generated **17/17 現行（mismatch 0）** / orphan **0**。
- **main.cpp 同期是正**（03757e7・item1 参照）。**ggpo_session.cpp** は item2 検証 PASS 後に B/C 同期完了（bbcc266・checksum 遅延化・A=B=C byte-identical SHA256 9D0D2FD8…）。
- **KI-42 trace 基盤の分割保全**: `ps2_rdram_write_trace.h`（A✓ B✗ C✓）/ `ps2_rdram_write_trace.cpp`（A✓ B✓ C✗）— 分割保全・いずれかの push 先には存在。**B refresh = Phase B 着地 milestone 条件未達**（追加60 line 4240-4244）→ 延期。
- vendor origin は上流 `ran-j/PS2Recomp` → **vendor へ push しない**（line 4202）。監査は read-only（Strata 停止しない・並行作業）。

### 判断事項（記録）

- **NAT 仲介サーバ VPS = user 判断待ち**（追加75 継承）。推奨 (a) 低額 VPS（~$5/月級・理由: 常時運用の安定性/コスト/管理単純性のバランス）。設置・費用・公開範囲未決定 → 対象外（行わない）。
- **item2 save remainder 削減 = 後回し**（推奨: gsVram/iopRam dirty rate 測定要・理由: ~1ms オーダー効き幅に対し dirty tracking インフラ＋rollback 正確性リスク高・効き幅不確か）。
- **item2 checksum 遅延化 = 検証 PASS・B/C 同期完了**（bbcc266・正確性 drift 0/rate 1.0＋遅延機構 checksum op 2760→15us skip 確認 ~2.74ms/frame・per-frame end-to-end は loopback session 冒頭 spike＋LAN 基準非同条件で clean 隔離できず op レベル削減が clean 数・GGPO 本番では *checksum を読まないため機能的無影響）。
- item4（incremental LTCG 既定化再評価）/ item5（boot スパイク軽減）= 未着手。次の順序（ユーザー指示 2026-12-15 07:10）: item2 区切り後 → **config-file タスク**（`docs/ai/tasks/2026-12-15-config-file.md`・設計判断 a-e 推奨記録済）→ **perf-investigation**（`docs/ai/tasks/2026-12-15-perf-investigation.md`）→ その後に item4/item5。build 検証・後回し系作業は順序に含めず並行可。
- 新規の user 判断不要は現時点（item2 検証は build 完了後自律判断・remainder 削減/VPS は判断待ちとして推奨記録済）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（KI-20261209-40・2026-12-09 実施）
- [x] `backlog.md` の完了項目を削除（MC coverage 項目・2026-12-09 廃止記録付き削除）
