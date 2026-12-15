# キャラ選択同期 frame-tagged 再設計（主線・ユーザー承認 2026-12-15）

**Date**: 2026-12-15
**Status**: **実装完了・Release LTCG 検証 PASS（3条件すべて drift 0・checksum rate 1.0・entry-gate MATCH）— 2026-12-15 11:22 JST**
**Supersedes/Updates**: `docs/ai/reference/charselect-event-order-design.md` の ordering 方式（own 即時 / peer 到着順）を frame-tagged 方式へ置換。Phase B（共通 snapshot 両 seat LOAD・decisions/2026-12-15-phase-b）は snapshot 経路として継続使用。

## 背景（動機）

- csSync ON 時 entry drift が input 差異ではなく **systemic**（task3 隔離実測・追加71）: aligned 724f / 無入力 86f / 非対称 1474f。sync OFF（nav・snapshot LOAD）は entry 6501 一致。
- 原因（コード grounding）: 旧方式是「**自分の入力は即時反映（sample frame F）、相手の入力は到着順に現在 frame へ適用**」の非対称。2 seat は wall speed が異なるため、peer の frame F 入力が到着する頃には receiver は frame F を過ぎ（或いは手前）で、**適用 frame が sender と receiver でずれる** → guest state 分岐 → entry drift。無入力でも nav START（frame window）が同様に到着順適用されずれる（86f）。
- 既知の edge 喪失候補（user 指示で確認・修正）: `drainApply` の `m_inbox.clear()`（last-wins・中間 edge 喪失）／`useP2 = csP2Applied` gating（初回 peer event まで P2 非注入＝非対称）／peer START 注入／nav 相互作用。

## 設計（user 承認・3 point）

### 1. charselect 開始状態の共通 snapshot 揃え

- **経路 = 既存 Phase B 機構をそのまま使用**（最小・検証済）: 参照 run が `PS2X_STATE_DUMP_AT=4400` で共通 asset（`scratch/runs/phaseb/asset_4400.bin`・46,911,950 B）を dump → 実 run の両 seat が `PS2X_STATE_LOAD_AT=4400` + 同一 asset で LOAD。phaseb_verify PASS（入口 6501/6501・checksum 200/200・rdram 0x1a473523c67f49f5 両 seat 一致）。
- **具体的な取得・配布・LOAD 経路の決定**: asset は 47MB（GameState 全量）で csSync チャネル（17B イベント）を runtime 転送には不适合 → **配布は out-of-band**（loopback = 共通パス／LAN = asset を両 seat へ copy）。取得・LOAD は既存 env hook（dumpAt/loadAt・chrono 計測済 save_ms/write_ms/read_ms/load_ms）。**新規転送機構は作らない（最小・YAGNI）**。
- snapshot は charselect 確定前 point（4400・nav window 4500 の直前）→ 確定後のキャラ選択は同期入力で行う。device 読み込み速度差は guest frame ドライブのため guest 進行に影響しない（LOAD が両 seat を同一 state/frame に固定）。
- 実現 cannot 情况下の代替: 該当なし（既存機構で成立）。runtime 動的 dump→配布→LOAD（seat1 が実行時 dump・seat2 へ転送）は将来候補（別 channel・asset 転送の重量 due に不採用・条件: rematch 動的開始要件が出た時点）。

### 2. 選択中入力の frame 番号適用（核心修正）

- **frame-tagged バッファモデル**: 全入力（own・peer）を `applyFrame = sampleFrame + csDelay` としてタグ付けし、両 seat が **同一 guest frame に注入**。own 入力は own-seat バッファへ・peer 入力は peer-seat バッファへ applyFrame キーで格納し、frameNo F で `P1 = csBufP1[F]`／`P2 = csBufP2[F]` を **両ポート常時注入（useP2=true）**。
- **seat 固定マッピングは本質的に統合**: own → own-seat バッファ（seat1 machine: own→P1・seat2 machine: own→P2）、peer → peer-seat バッファ。旧 `seatFixedSwap` 変数は不要（バッファ格納先で seat 対応を表現）。
- **固定入力遅延 csDelay=4 frame**（env `PS2X_ONLINE_CHARSELECT_DELAY`・既定 4）。根拠: (i) peer イベント到着 slack — loopback RTT <1ms ≪ 4 frame（LOCAL step ~4ms）／LAN は wait-if-missing が補完。(ii) 均一遅延は own・peer とも等量 → 対称性を壊さない（own のみ即時＋peer のみ遅延は port 非対称を生むため不可）。(iii) 副作用: 入力適用が ~4 frame 遅れ → battle entry が 6501→6505 へ一貫シフト（両 seat 一致・drift 不変）。charselect 窓は synthetic 入力（script/nav）主体で体感影響なし。
- **wait-if-missing（bounded）**: peer 入力が現 frame で欠如すれば bounded wait（`csWaitTimeoutMs=5000`・1ms poll・drain しながら待ち）→ timeout 時は released default（0xFFFF）適用＋log（cap 8）。peer が僅かに遅れていても wait で再整列（fast seat が slow seat を待って frameNo 差を csDelay 内に保つ）。**pre-connect（receivedCount==0）は wait しない**（peer 未起動・default 適用・snapshot LOAD が pre-connect skew を reset）。
- **edge 喪失候補の処理**:
  - `drainApply` inbox.clear（last-wins）→ **`drainEvents` 全イベント配信**に置換（type 0 のみ抽出・全 applyFrame 配信・checksum 制御メッセージは inbox 温存）。中間 edge 喪失なし。
  - `useP2 = csP2Applied` gating → **両ポート常時注入（useP2=true）**に置換。初回 peer event まで P2 非注入の非対称を除去（欠如 frame は default 0xFFFF・両 seat 同一）。
  - peer START 注入 → frame-tagged 化（sender の applyFrame で両 seat 同一 frame 注入）。
  - nav 相互作用 → nav START（frame window）も own 入力として同様に frame-tagged・両 seat 対称適用。
- **送信は毎 frame**（change edge 廃止）。根拠: バッファは applyFrame per-frame を参照するため、edge のみ送ると gap frame が未格納→default となり実際の mask（unchanged）と不一致。17B × ~6500 frame = ~110KB（TCP・charselect 窓のみ）で無視可能。

### 3. 確定後フロー（blackout 解除 gate）

- **確定後・loading 中**: 入力は script 終端で自然停止（両 seat とも default）。loading 暗転中も csSync は毎 frame default 送信するが意味入力なし（同期解除＝charselect 入力の終了）。GGPO session は battle entry まで開始しない（既存）。
- **blackout 解除（battle entry・scene==2）checksum gate（新設）**: 各 seat が entry 時 rdram hash（fnv1a64）を **csSync 制御メッセージ（wire type 1）で交換** → 一致時のみ GGPO 開始（`[entry-gate] checksum MATCH ... -> starting GGPO`）。**不一致は abort**（`std::_Exit(2)`・desync した対戦を始めない）。**timeout（20s）/ channel-dead は fail-open**（log・gate  Without proceeding）→ channel 健全性が対戦をブロックしない。
  - gate は NAT 解決・startSession の **前**（「一致したら対戦 GGPO を開始」に忠実）。両 seat が entry に到達し相互 checksum を交換する（片方が loading 中で待機的情况は 20s bounded・相手は loading 完走後に到達）。
- **snapshot 再同期保険（評価・不採用）**: 不一致時の再同期（battle-entry 共通 snapshot 再 LOAD）は **不採用**。理由: (i) battle-entry asset 不在（charselect 4400 asset のみ・battle 入口 state の asset 未生成）。(ii) frame-tagged 入力＋共通 snapshot により不一致は決定論的に発生しない前提（smoke 検証: drift 0・rate 1.0）。(iii) abort（desync 対戦を開始しない）が再同期より安全（再同期は state 修復の重機構＋asset 生成必要）。**再開条件**（将来候補として記録）: (a) frame-tagged でも実測で不一致が観測された場合、(b) rematch 中に state 修復要件が出た場合、(c) battle-entry asset 生成機構が整備された場合 → その時点 LOAD hook（loadAt・chrono 済）を battle entry 向けに再使用（単一 LOAD・LOAD_AT2 は deferred のまま）。

## 実装（vendor ツリー scratch/vendor_unified/PS2Recomp・独立 git repo）

- `ps2xRuntime/src/runner/charselect_sync.h`: Event に applyFrame 追加。wire 形式 `[u8 type][u64 a][u64 b]`（17B・type 0=input a=applyFrame/b=mask・type 1=checksum b=hash）。`sendInput(applyFrame,mask)`／`drainEvents(vector<Event>&)`（全 type0 配信・type1 温存）／`sendChecksum(hash)`／`takeChecksum(hash)&` 追加。`sendMask`/`drainApply` 削除。
- `ps2xRuntime/src/runner/charselect_sync.cpp`: recvLoop 17B parse・sendRaw・sendInput（毎 frame 送信・change edge 廃止）・drainEvents（inbox から type0 抽出・type1 保持）・takeChecksum・sendChecksum 実装。server/client 確立・retry・shutdown は既存維持。
- `ps2xRuntime/src/main.cpp`: (i) `<map>` include。(ii) csBufP1/csBufP2（`std::map<uint64,uint16>`）＋csDelay（env・既定 4）＋csWaitTimeoutMs（5000）＋csMissingLogged 宣言（csP2State/csP2Applied 削除）。(iii) LOCAL loop の csSync ブロックをバッファモデルへ置換（own 格納＋送信・peer drain 格納・bounded wait・両ポート常時注入）。非 csSync パスは不変。(iv) sessionTrigger（battle entry）に checksum gate 追加（startSession 前・match→proceed／mismatch→_Exit(2)／timeout-dead→fail-open）。
- compile 検証: ninja dev ツリー増分 build exit:0（charselect_sync.cpp + unity_0_cxx.cxx + link・csync_frametag_compile・2026-12-15 10:26 JST）。

## 検証（dev smoke・logic sanity・判定は Release LTCG）

- **dev smoke（mode d・無入力・ninja dev exe・-DevExe・2026-12-15 10:28-10:29 JST・wall 52s）**:
  - csSync 接続（seat1 accepted／seat2 connected）。snapshot LOAD 4400 両 seat rdram=0x1a473523c67f49f5 一致・vblank=4400。
  - **entry 6505/6505 一致（drift 0）**。**entry-gate checksum MATCH 両 seat（hash=0x254f4c5e9d4430d9）→ starting GGPO**。checksum **rate=1.0000（196/196 match・common=196）**。
  - captures f4500/f4650 両 seat バイト同一サイズ（318325/242983）→ 描画一致。
  - startup stall: 「peer input missing at frame=4（seat1）/frame=9（seat2）after 5000ms」各1回 = **pre-LOAD のみ・post-LOAD missing 0**。pre-connect skew は LOAD が reset → drift 不変。stall は有界（cap 8・各 5s）で許容（LOAD barrier は将来最適化候補・不採用理由: 現方式で drift 0 達成・機構追加は risk）。
  - entry 6505（phaseb 6501 +4）= csDelay=4 の一貫シフト（両 seat 一致・drift 0）。
- **判定基準（user）**: aligned／無入力／非対称の3条件で entry frame 一致＋checksum 一致（drift 0・rate 1.0）。未達時は残差数値＋次候補を記録。**判定 exe = Release LTCG**（dev exe 性能比較しない・smoke は logic sanity のみ）。
- 検証 run: `docs/ai/tmp/csync_verify_run.ps1`（modes a/d/e・csSync ON + LOAD 4400 + ObsChecksum・-Dev で dev smoke）。比較: `docs/ai/tmp/csync_verify_compare.py`（entry drift + checksum rate + gate）。

## 検証結果（Release LTCG・判定 exe・2026-12-15 11:18-11:22 JST）

判定 exe: release LTCG（manifest 6812bf4cc8350c9e・class release_ltcg・ltcg_mode full・flagcheck /GL /LTCG arch:AVX2 fp:fast 全 PASS・exe 60,065,280 B @ 11:18:05・run-exe-gate RELEASE_OK・vendor d83a1a7）。build: csync_frametag_release（elapsed 45m8s・Parallel=4・Strata 非停止）。

| mode | 条件 | entry drift | checksum rate | entry-gate | missing_wait |
|---|---|---|---|---|---|
| a | aligned（両 seat 同一 script RIGHT+START） | **0**（5585/5585） | **1.0000**（1116/1116） | MATCH 両 seat（hash 0x7fe187a642447216） | 0 |
| d | 無入力（nav のみ・channel idle） | **0**（6505/6505） | **1.0000**（196/196） | MATCH 両 seat（hash 0xb7e8a4aed5564e3a） | 1/seat（pre-LOAD startup） |
| e | 非対称（seat1 RIGHT・seat2 idle） | **0**（6505/6505） | **1.0000**（196/196） | MATCH 両 seat（hash 0xa2564ee65ace249a） | 1/seat（pre-LOAD startup） |

- **合格条件（user 設計: drift 0・checksum rate 1.0）3条件すべて充足**。旧 csSync ordering 方式の drift（aligned 724f / 無入力 86f / 非対称 1474f・task3 隔離）が **frame-tagged 方式で 0 に解消**。
- entry frame: mode a 5585（script START 4580 が charselect 確定を前倒し→battle 入口前倒し・loading ~1000 frame）／mode d・e 6505（nav START 5500 起点・csDelay=4 により phaseb 6501 +4 一貫シフト）。いずれも両 seat 一致（drift 0）。
- checksum: session 全 frame で両 seat rdram hash 一致（rate 1.0）→ stage/RNG 含む state 完全一致（GGPO 入口の stage/RNG ズレなし・charselect-event-order-design.md §「stage/RNG ズレ」の懸念は snapshot＋frame-tagged で解消）。
- entry-gate: 3条件とも blackout 解除（battle entry）で両 seat hash 交換→MATCH→GGPO 開始（gate 動作実証・mismatch/abort 経路は不発＝一致前提を確認）。
- startup stall: mode d/e で pre-LOAD「peer input missing after 5000ms」各1回（pre-connect skew・LOAD が reset・post-LOAD missing 0・drift 不変）。mode a は missing 0。
- captures: mode e f4460/4465/4500 取得（per-port routing 視覚確認用・checksum rate 1.0 が state 一致の決定的証拠）。

## Start barrier（LAN 追加73・2026-12-15）

**Status**: 実装済（dev build 進行・`csbarrier_dev_build`）— loopback smoke＋Release LTCG＋LAN 検証待ち。

### 動機（LAN attempt 3 の crawler）

LAN（.104↔.114）attempt 3: csSync 接続は成功（firewall program-scope Block rule 無効化で確認）したが、**接続時点の frame skew**（seat2 が ~2000 frame 先行）で crawler。根本原因: **接続前に送信した tag は drop される**（`sendRaw` は `m_conn==0` で no-op）。seat2 は接続前に race（`receivedCount==0` → wait せず）し、その tag は seat1 に届かない。seat1 は lost-tag frame ごとに 5s（`csWaitTimeoutMs`）待機 → **skew × 5s ≈ 数時間** > 40min timeout → run 中止（seat2 は seat1 kill 後 recv-closed → dead at frame=2124）。

### 設計（start barrier）

- **位置**: `main.cpp`・csSync.start の直後・boot/frame loop の前（csSync setup block クロード後）。
- **挙動**: `csSyncActive` のとき `csSync.connected()`（peer socket 確立）または `csSync.dead()` または 120s timeout まで待機（bounded・10ms poll）。
- **効果**: 両 seat は接続確立後にのみ boot→loop 入る。recvLoop は lagging seat の boot 中に先行 seat の初期 tag を buffer する → lagging seat は buffered tag を race で消化（lost-tag 窓なし）→ crawler 不在。
- **Fail-open**: timeout/dead 時は未接続で続行（従来挙動）— peer 不在で run がハングしない。
- **Opt-in**: `PS2X_ONLINE_CHARSELECT_SYNC=1` のみ。default（csSync なし）は不変。
- **connected() accessor**: `charselect_sync.h` 追加（`m_conn != 0`・acquire）。

### LOAD barrier との関係

§未解決・将来候補の「LOAD barrier（loadAt で両 seat 待機）」は別の barrier（LOAD point 整列）。本 START barrier は **pre-connect tag 喪失窓**（LAN crawler の根本・pre-LOAD に発生）を消滅させる。LOAD barrier（pre-LOAD 5s×2 stall 解消）は将来候補のまま（loopback は drift 0 済・不影響）。addendum 72 follow-up「startup stall 解消は verification を阻む場合のみ再検討」が LAN crawler で該当 → 再検討し START barrier を実装。

### 検証計画

1. dev ninja 増分 build（`csbarrier_dev_build`）→ loopback smoke（`csync_verify_run.ps1` mode d: drift 0 / rate 1.0 / gate MATCH 維持＋「start barrier: peer connected after Nms」ログ確認・pre-LOAD missing 減少確認）。
2. Release LTCG rebuild → run-exe-gate → .114 転送 → 正式 LAN run（.104↔.114・`lan2_seat1_run.ps1` + profile `ggpo-lan2-seat2-h`）: entry drift 0 + checksum rate 1.0 + gate MATCH + **crawler 不在**（5s/frame missing ログ不在・run が 40min 内に完走）。

## 未解決・将来候補

- **startup stall（pre-LOAD 5s×2）**: LOAD barrier（loadAt で両 seat 待機）で解消可能だが現方式で drift 0 達成のため不採用（risk 対 benefit）。stall が verification を阻む場合に再検討。
- **runtime 動的 snapshot 取得・配布**: seat1 実行時 dump→seat2 転送→両 LOAD。asset 47MB 転送 channel 必要・rematch 動的開始要件出時のみ（現状 out-of-band asset 配布で十分）。
- **snapshot 再同期保険**: 上記 §3（不採用・再開条件記録）。
- **LAN 検証**: 本設計は loopback smoke 済。LAN（.104↔.114）は wait-if-missing + csDelay の slack が RTT（10-50ms）をカバーするか実測要（csDelay 増量候補・LAN は asset out-of-band 配布）。