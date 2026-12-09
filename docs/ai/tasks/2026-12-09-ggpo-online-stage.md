# GGPO オンライン stage — ロールバック範囲決定・base chain 統合・P2P 接続・60fps 実測

**Status**: 進行中（3.1.1〜3.1.3 第一步完了・R1 PASS・R2 部分 PASS・R3 FAIL・R4 完走・live rollback 延期（§15.5・D3）〜~970ms/frame overhead 原因特定: per-frame cerr ログ書き込み（seatLog ~1s/回・R5 フェーズ計測＋R6 ログオフで 90x 高速化確認）・GGPO/ゲームコードでないテスト環境 artifact・判断待ち: 計測コード戻す/残す・logging 修正・3.1.4）
**Date**: 2026-12-09
**Next Action**: ~970ms/frame overhead 原因特定済み（per-frame cerr ログ書き込み・R5 フェーズ計測＋R6 ログオフ確認）・ユーザー判断待ち: (1) 計測コード（PS2X_GGPO_PHASE_TIMING env ゲート・scratch のみ・default OFF）戻す/残す、(2) logging 修正方針（timing run は per-frame logging 無効化/バッファ化）、(3) 3.1.4 進行。live rollback 延期済み（§15.5・D3）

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
   - **計測コード（保留・判断待ち）**: env ゲート（PS2X_GGPO_PHASE_TIMING=1・default OFF・挙動不変）・**scratch/vendor_unified のみ（gitignore・未追跡）・vendor/unified 未同期**。ggpo_session.cpp（ggpoPhaseTimingEnabled＋advanceOneFrame フェーズ計測）＋ main.cpp（pump/adv/total）。戻す/残すはユーザー判断待ち。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（KI-20261209-40・2026-12-09 実施）
- [x] `backlog.md` の完了項目を削除（MC coverage 項目・2026-12-09 廃止記録付き削除）
