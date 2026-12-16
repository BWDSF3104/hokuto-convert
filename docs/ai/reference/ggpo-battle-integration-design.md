# GGPO バトル統合設計（バトルフロー × ロールバックネットコード）

状態: **設計のみ・未実装**。実装は設計精査＋ユーザー承認＋明示的な実装開始指示の後に着手する（PROJECT_SPEC §11/§16・実装開始ゲート）。
作成: 2026-12-10（ユーザー指示「live オンライン検証が終わったので、次の段階としてバトル統合の設計を行う。設計のみ」）。
正本関係: 本書は `docs/ai/reference/ggpo-rollback-design.md`（以下「設計書」）の **第三步「バトル開始（scene=2 検出）・最終目標」**（設計書 §15.3）の具象設計。設計書 §4/§7/§12/§13/§14/§15 を前提とし、重複は参照で代替する。

---

## 0.Positioning・前提（確定事項）

### 0.1 本設計が乗る確定済決定

| 項目 | 決定 | 出典 |
|---|---|---|
| ロールバック窓 | **対戦開始〜終了のみ**（battle scene `0x30bfc1` enum=2・最初のフレームからシーン離脱まで・rematch は新規 session）。対戦外はロールバックなしの単純待機 | 設計書 §12.8・ユーザー指示 2026-12-10 |
| MC（メモリカード）回避 | MC ホスト状態は GameState 対象外（KI-20261209-40）だが、窓内 rollback は MC 操作を跨がない（対戦窓は MC アクセスなし・9 run 実測）ため乖離しない。**MC save coverage 拡張はオンライン前提条件ではない** | 設計書 §12.8/§13.7 |
| delta gate | **OFF 維持**（pooled full save 継続）。iso9 で delta は LOSSY（heap/gp/runtime 領域の決定論的 marking gap・条件 3 未達）→ gate ON は block。**marking gap 修正は delta ON へのクリティカルパスだが実装ゲート開放まで延期** | iso9 結果（task file）・ユーザー決定 2026-12-10 |
| セッション開始点の段階 | 第一步=boot（headless・検証済み）→ 第二步=キャラ選択候補 → **第三步=バトル開始（本書の対象・最終目標）** | 設計書 §15.3 |
| GGPO は状態非照合 | session 開始時の両側ゲーム状態は元から一致している必要があり、不一致は desync としてしか検出されない。開始前の差異は rollback で修復不能 | 設計書 §15.1 |
| headless session mode は scene に到達しない | 現行 session mode は `prepareSimulationBoot` + step ループ（CD boot／attract／charselect なし・testInput 定数）→ enum=2 到達不能。**バトル統合にはフルゲームモード統合が別途必要** | 設計書 §15.1・task 3.1.3 調査結論 2 |
| 方向性 | 最終的には delta save ON を目指す。条件は DELTA 完全性・D1/D2/D4 決定論・セッション整合性の 3 のみ。**60fps は条件ではない** | ユーザー決定 2026-12-10 |

### 0.2 スコープ外（本設計では扱わない・別項目）

- 実装（コード変更）。本書は設計・根拠・トレードオフ・分岐点の記録。
- signaling の自動交換（MQTT・STUN・hole punching）— 第一步は手動交換（`PS2X_GGPO_PEER`）。インターネット対戦段で再検討（設計書 §15.2）。
- presentation 層の実装詳細 — 設計書 §13.1（simulation/presentation 分離）を参照。本書では「前提依存」として位置づけるのみ。
- delta gate の切替・marking gap 修正（実装ゲート項目・延期）。

---

## 1. ゴールと非ゴール

### ゴール

1. **フルゲームモード**（CD boot → attract → キャラ選択 → バトル → 結果）で対戦し、**バトル窓中のみ** GGPO ロールバック netcode で同期する。
2. バトル開始（scene enum=2）で session 確立・バトル終了（enum≠2）で session 終了。
3. 対戦外（boot/attract/キャラ選択/結果画面）は**ロールバックなしの単純実行**（MC 問題を構造的に回避）。
4. **シングルモードへの影響を最小化**（env ゲート・分離パス）。
5. **60fps での決定論**を担保（決定論的スケジューラ・フレームバジェット・desync 検出）。

### 非ゴール

- 対戦窗外のロールバック（boot/キャラ選択の巻き戻し）— やらない（MC 問題・§12.8）。
- delta save ON — gate OFF（full save）で設計する。delta ON は marking gap 修正後（延期）。
-観測者（spectator）・3-4 人対戦 — 2 プレイヤー（seat 1/2）で設計。GGPO は 4 人まで対応だが対象外。
- インターネット越え（NAT 越え・STUN）— LAN/ループバック検証まで。

---

## 2. 現状と grounding（既存の事実）

### 2.1 現行の 2 経路（runner エントリ）

`src/main.cpp` は 3 系統で駆動する:

| 経路 | 駆動 | 入力 | 描画 | scene 到達 | 用途 |
|---|---|---|---|---|---|
| **通常** `runtime.run()`（main.cpp:609） | `run()` 内部の host ループ＋gameThread（`EeScheduler::run()`・host clock pacing） | pad/SIO2 リアルタイム（HID/keyboard/scenario/auto-op） | あり（GS backend・`run()` 3984-4020 で設定・host ループ 5078 `BeginDrawing`） | あり（入力次第で attract→charselect→battle） | シングルプレイ／実プレイ |
| **決定論テスト** `runDeterminismTest`（main.cpp:342） | `reset()`+`run()` を targetVblank まで | scenario/auto-op 注入 | なし（headless） | DELTA では未到達（§10 リスク 3） | D1-D4/DELTA/STEP 検証 |
| **GGPO session**（main.cpp:360-607・`PS2X_GGPO_MODE=synctest\|session`） | `prepareSimulationBoot()` + step ループ（headless 固定ステップ） | **testInput 定数**（0xFFFF・bit toggle のみ） | なし（headless・GS backend 未設定） | **なし**（scene 遷移入力がない） | P2P 接続・rollback・入力同期の機構検証（iso7/8/9 で検証済み） |

**決定的な差分**: 現行 session mode は「boot 状態から testInput 定数で固定フレーム数 step する headless ループ」にすぎず、**ゲームを起動して scene を進行させない**。一方バトル統合には「フルゲームを起動し scene を進行させ、battle 入りに session を張る」が必要。これが本書の核心ギャップ（設計書 §15.1「headless session mode は scene に到達しない」）。

### 2.2 再利用済みの primitives（実装済み・検証済み）

- **step API**（`PS2Runtime::step(FrameInput)`・ps2_runtime.cpp:5696）: 決定論モード必須（`deterministicEnabled` 不然 return false・:5702）→ `setInjectedMask`（:5709）→ `setTargetVSyncTick(vsyncTick+1)` → `run()` → `clearStopRequest()` → 1 frame 進行。STEP 検証 PASS（step≡run・§14.4）。
- **save/load**（full・`saveState`/`loadState`・§14.1/§14.4）: pooled full save ≈3.0ms（warm）。delta save は **iso11（2026-12-11）以降既定 ON**（`PS2X_GGPO_DELTA=0` のみ opt-out・旧「gate OFF（iso9）」記載は stale）。
- **GGPO session bridge**（`ggpo_session.h/.cpp`）: `startSession`（seat/peer 割当）／`waitForPeerSync`（RUNNING ゲート）／`advanceOneFrame`（add_local_input → synchronize_input → step → advance_frame）／`pumpNetwork`（ggpo_idle）／`onSaveGameState`（ring slot）／`onLoadGameState`／`shutdown`。**state ring slot 数は base 間隔から導出**（`ggpoStateRingSlotsFor`: N≤30→64・N>30→2N+8・candidate #1・2026-12-16）／rolling base 間隔 **env `PS2X_GGPO_BASE_INTERVAL`**（既定 10・clamp [1,240]・delta 用・gate OFF 時は full・旧 `kGgpoBaseInterval` 定数は 2026-12-16 に env 引数化）。
- **決定論的スケジューラ**（`PS2X_SCHED_DETERMINISTIC=1`・EeScheduler.cpp:3190）: deadline を cycle のみで処理（host wall-clock 待ちなし）→ step は wall-clock 非依存（§14.2 要件1）。
- **scene 検出**（auto-op・ps2_runtime.cpp:4795-4888）: `0x30bfc1` stride-0x10 quad（0=attract/1=charselect/2=battle・4 entry 同値で trusted）を R013 vblank サンプル点で読取り。**ただし gated**: `(r013StallDump || r013FastForwardQuiet)`（:4778）かつ auto-op は `PS2X_AUTO_OP`（:4220）。
- **入力注入**（`PSPadBackend`・ps2_pad.cpp:314 `readState`）: 優先順位 **injected ＞ auto-op ＞ scenario ＞ hid ＞ keyboard**。`setInjectedMask`（:146・step が使用）／`setAutoOpMask`（:138）。HID は `readController(port, ...)`（per-port・:391）。
- **rollack 範囲の MC 安全性**（§12.8/§13.7・9 run 実測）: MC アクティブは boot single burst（vblank ~1000）のみ。対戦窓・キャラ選択窓は `[MC]` 行ゼロ。

### 2.3 検証済みの"netcode 機構"（iso7/8/9）

step-driven session mode の機構は iso7/8/9 で検証済み: session 確立（peer sync・RUNNING）／frame ループ完走／save/load（ring）／prediction barrier（rc=4）／peer-wait ハードル／seat→queue 映射。**未検証的是「scene への到達」と「実入力（HID）」「presentation」「battle 窓の開始／終了」**。本書はこれらを統合する。

---

## 3. 総合アーキテクチャ（推奨）

### 3.1 推奨: 単一フレーム駆動オンラインループ（step 基盤）＋バトル窓 session

オンラインモード（env ゲート・§8）は **boot から結果画面まで単一の step-driven ループ**で駆動し、scene 状態に応じて入力源と session を切り替える:

```
online loop（毎フレーム・60fps pacing）:
  scene = readSceneEnum()            # 0x30bfc1 quad（§4.1）
  switch (phase):
    LOCAL（boot/attract/charselect/結果）:
      localButtons = sampleHidPad()  # §5.1
      runtime.step({frame, localButtons})   # GGPO なし・単純実行（ロールバックなし）
      pace60()
    BATTLE（session 窓）:
      ggpo.pumpNetwork(0)            # ggpo_idle: パケット転送 + rollback
      localButtons = sampleHidPad()  # §5.1
      ok = ggpo.advanceOneFrame(localButtons)  # add_local_input → sync → step(synced) → advance_frame
      if (!ok) → peer-wait ハードル（現行 main.cpp:540-576 踏襲）
      pace60()
      if (scene != BATTLE) → END（§7: session 終了 → LOCAL へ）
  # scene 遷移検出:
  LOCAL→BATTLE: scene==2 かつ state 一致確認済み → session 開始（§4.4）→ phase=BATTLE
  BATTLE→LOCAL: scene!=2 → session 終了（§7.2）→ phase=LOCAL
```

**根拠・トレードオフ**:

- **採用理由**: (1) スレッドハンドオフなし（run() の gameThread と step() のメインスレッドの切り替え回避・§10 リスク 4）。(2) スケジューラが単一スレッドで連続（run() 再起動時の `EeScheduler::reset()` による状態消失を回避・§10 リスク 4）。(3) 検証済み session mode（step ループ）の延長線で新規性が小さい。(4) 設計書 §13.1（simulation/presentation 分離）と整合 — simulation は step、presentation は別層。
- **代价**: boot〜charselect も step-driven になるため、**presentation 層（§13.1・GS backend 設定）が前提依存**（§10 リスク 2）。現行 session mode は headless（GS backend 未設定）なので、描画を有効化する作業が要る。
- ** pacing**: step-driven は wall-clock pacing を持たない（決定論モードは cycle のみ）。60fps 実プレイには **ループ側で 60fps pacing（16.67ms/フレーム sleep）** が要る（§9.1）。これは GGPO の予測ウィンドウと整合（simulation を実時間より先行させない）。

### 3.2 代替: run()＋step() ハンドオフ（不推奨）

`run()` で boot〜charselect（realtime・HID・描画あり）→ battle 入りに `requestStop()` で gameThread 停止 → step-driven session ループへハンドオフ → battle 終了後さらに step で結果画面。
**不推奨理由**: (1) run() 再起動不可（gameThread 先頭の `EeScheduler::reset()` が進行状態を消失・ps2_runtime.cpp:4032）→ 結果画面を run() で戻せない。(2) gameThread→step() のスレッド引き継ぎでスケジューラ状態の整合リスク。(3) ハンドオフ点（battle 開始 frame）の両側同期が追加の難所。単一ループ（§3.1）がこれらを全て回避。

### 3.3 状態機械

```
[BOOT] --(ELF load・決定論初期化)--> [LOCAL:attract]
[LOCAL:attract] --(scene=1 検出)--> [LOCAL:charselect]
[LOCAL:charselect] --(scene=2 検出 + state 一致)--> [session 確立] --> [BATTLE]
[BATTLE] --(scene!=2 検出)--> [session 終了] --> [LOCAL:result]
[LOCAL:result] --(rematch 入力)--> [新規 session] --> [BATTLE]   # §12.8「rematch は新規 session」
```

---

## 4. セッション開始（バトル開始）設計

### 4.1 scene 検出（battle 入りの判定）

- **機構**: `0x30bfc1` stride-0x10 quad（0x30bfc1/d1/e1/f1・4 entry 同値で trusted）を毎フレーム読取り（`m_memory.getRDRAM() + 0x30bfc1`・ps2_runtime.cpp:4799-4803 踏襲）。enum=2 で battle。
- **現行との差分（重要）**: 現行 scene 検出は auto-op 内に埋め込まれ `(r013StallDump || r013FastForwardQuiet)` サンプル点でのみ実行（:4778）＋ `PS2X_AUTO_OP` ゲート。**オンラインモードはこれに依存しない独立した scene 検出フック要る**（毎フレーム・R013/auto-op 無関係に実行）。単一ループ（§3.1）の各 iteration で enum を読む。
- **trusted 判定**: 4 entry 不一致（scene 遷移過渡点）は「untrusted」として現 phase 維持（:4810-4818 踏襲）。遷移は trusted 検出でのみ確定。
- ** both 側一致の必要性**: session 開始は GGPO が状態を照合しない（§15.1）ため、**両側が同じ game frame・同じ state で enum=2 を検出している必要がある**。scene enum の検出 frame は両側で自然に一致する（決定論＋同一入力列なら）が、キャラ選択が異なれば state が不一致（§4.3）。

### 4.2 フルゲーム boot／シーン遷移との接続（現行 headless session mode との違い）

| 観点 | 現行 headless session mode | バトル統合（本書） |
|---|---|---|
| boot | `prepareSimulationBoot`（stub reset＋EE kernel init＋scheduler reset）のみ | **フル boot**（CD boot・IOP・attract 遷移まで・run() と同等の初期化） |
| scene 進行 | なし（testInput 定数・固定フレーム） | **あり**（HID/scenario 入力で attract→charselect→battle） |
| 入力 | testInput（0xFFFF・bit toggle） | **HID リアルタイム**（§5）＋ battle 中は GGPO synced |
| session 開始点 | boot（frame 0） | **battle 入り（scene=2 検出時）** |
| 描画 | headless（GS backend なし） | **あり**（§13.1 presentation・GS backend 設定前提） |
| pacing | なし（headless・最速） | **60fps pacing**（§9.1） |
| 終了 | 固定フレーム数 | **battle 終了（enum≠2）／rematch** |

**接続点**: フルゲーム boot は `run()` の初期化と共通（`initializeEeKernelState`・`resetIop`・`EeScheduler::reset`・ps2_runtime.cpp:3960-3972/4032）。単一ループは `prepareSimulationBoot` 相当の初期化後、step を回しつつ scene を検出する。**CD boot・attract・charselect の scene 遷移は入力依存**（attract→VS はメニュー選択、charselect→battle は START）ため、HID 入力（実プレイ）または scenario 注入（検証）で進行させる。

**既知の制約（要検証・§10 リスク 3）**: 決定論モード（`PS2X_SCHED_DETERMINISTIC=1`）での scene 進行は未検証。DELTA テストは attract 止まりだが、これは (a) pacing なし（最速実行）と (b) auto-op は attract→charselect メニュー遷移を行わない（charselect でのみ START 押下・:4863-4868）ため交絡しており、「決定論モードが scene 進行を block する」とは確定していない。**検証 run 要**: 決定論モード＋60fps pacing＋HID/scenario メニュー遷移で enum=2 到達＋battle 内部進行を確認（§11）。

### 4.3 前提: 両側 state 一致（キャラ選択の匹配）— 分岐点

GGPO は状態非照合（§15.1）のため、**session 開始（battle 入り）時点で両側の game state が一致している必要がある**。charselect でキャラ／ステージが異なれば state が不一致 → desync（rollback で修復不能・開始前差異は窓外）。匹配策略の分岐:

| 案 | 機構 | 長所 | 短所 | 推奨 |
|---|---|---|---|---|
| **(a) 事前設定／同一スクリプト入力** | 両側が同一の設定（キャラ・ステージ）or 同一のスクリプト入力列で charselect を進行 → 決定論的に同一 state に収束 | 実装最小・signaling 不要・現行手動交換（`PS2X_GGPO_PEER`）と整合 | 動的な自由選択不可（事前契約） | **第一段階で推奨** |
| **(b) 選択結果交換＋replay** | charselect 到達後、選択結果を signaling 交換 → 両側が同一の選択入力列を replay（または games 側 VS 設定 mechanism で強制）→ 同一 battle 初期状態へ | 自由選択可能・スケーラブル | signaling 交換＋replay の実現要・charselect フロー解析要・複雑 | **目標（第二段階以降）** |
| **(c) charselect から session** | session を charselect（scene=1）から開始し入力同期 → 自然一致 | 匹配が自動（入力同期で収束） | **ロールバック窓が charselect になる** → §12.8「窓=battle」決定と矛盾・MC アクセス（charselect は未検証含）が窓内に入る → ユーザー指示（対戦外は単純待機）に反する | **不採用**（ユーザー指示＋§12.8） |

**推奨**: 第一段階は **(a)**（事前設定／同一スクリプト入力）。理由: signaling 基盤が未整備（第一步は手動交換・§15.2）、(a) は現行検証経路（ローカル 2 プロセス・手動 peer 交換）に最小の変更で載る。(b) は signaling＋replay の実現が要るため目標に留める。**(c) はユーザー指示（対戦外ロールバックなし＝MC 回避）と §12.8 に反するため不採用**。charselect の MC  cleanliness（9 run で `[MC]` ゼロ実測）は (c) を viable に見せるが、ユーザー指示が窓=battle を明確化しているため従う。

**未検証の別経路**: ゲーム側 VS 設定 mechanism（外部からキャラ選択を強制できる games 側機構）の有無は未検証（task 3.1.3 論点1）。存在すれば (b) の replay 代替として利用可能。調査候補として記録。

### 4.4 session 開始シーケンス

```
1. scene==2（battle・trusted）検出（LOCAL phase・§4.1）
2. [state 一致確認] 両側が同一 charselect 結果で同一 state に収束済みを確認（§4.3・案 a は決定論で自然一致）
3. ggpo.startSession(numPlayers=2, localPort, frameDelay=2, localSeat, peerIp, peerPort)
     # 現行 startSession（ggpo_session.cpp:231）・seat/peer 割当は §15.4 踏襲
     # frameDelay=2（§12.4・初回 synchronize_input の前に ggpo_set_frame_delay）
4. ggpo.waitForPeerSync(connectTimeoutMs)   # RUNNING ゲート（§15.4・GGPO_EVENTCODE_RUNNING）
     # 失敗時: タイムアウト処理（§10 リスク 5・ローカル復帰 or 終了）
5. phase=BATTLE へ遷移（以降 §5/§6 の synced ループ）
```

- **接続ゲート**: `waitForPeerSync` は現行実装（:377）を再利用。timeout は `PS2X_GGPO_CONNECT_TIMEOUT_MS`（既定 30000・iso8/9 は 180000 使用）。
- **seat model**: 両側で player_num 割当を一致（A=local seat1+remote seat2、B=local seat2+remote seat1・queue s-1=seat s・§15.4）。`advanceOneFrame` は `inputs[localSeat-1]`（自シート・ggpo_session.cpp:534-535）。
- **両側同時開始の問題**: scene=2 検出は両側で別 wall-clock 時刻に起きるが、**game frame は一致するはず**（決定論＋同一入力列なら charselect→battle の遷移 frame も一致）。一致しない場合（遷移 frame のズレ）は desync の元 → §4.3 の state 一致確認＋§9.3 desync 検出で捕捉。**session 開始 frame の両側一致は検証項目**（§11）。

---

## 5. 入力処理設計

### 5.1 ローカル入力収集（HID → 論理入力）

- **ソース**: `PSPadBackend` の HID 経路（`readController(port, btns, rx, ry, lx, ly, ...)`・ps2_pad.cpp:391）。オンラインでは各マシン 1 プレイヤー（port 0 または seat 映射・§5.3）。実機コントローラ（.104 DualSense Edge）または keyboard。
- **論理入力**: 物理 → `hokuto_input::ControllerMap`（`ps2_controller_map.cpp`・物理→論理ボタン映射・ユーザー変更可能）→ **固定長決定論的ビット列**（uint16 mask・§12.6/§7.1）。方向＝方向ビット、ボタン＝弱P/強P/弱K/強K/ブースト/START 等。
- **フレーム紐付け**: 毎フレーム 1 回サンプリングし、そのフレームの `FrameInput{frameNumber, buttons}` に割り当ててから simulation へ渡す（§7.2・OS イベント／ポーリング時刻をフレームへ直接混入させない）。60fps pacing ループ（§9.1）でフレーム境界ごとに sampling。
- **対戦外（LOCAL phase）**: 同じ HID 経路で `step({frame, localButtons})` に注入（injected 優先・§2.2）。GGPO なし。

### 5.2 GGPO への受け渡し（battle 中）

現行 `advanceOneFrame`（ggpo_session.cpp:501）のフローを再利用:

```
advanceOneFrame(localButtons):
  ggpo_add_local_input(session, localPlayerHandle, &localButtons, 4)   # :511
  ggpo_synchronize_input(session, inputs[], 16, &disconnectFlags)      # :522（rollback を内部でトリガ）
  fi.frameNumber = _framesSimulated++                                  # :531
  fi.buttons = inputs[localSeat-1]                                     # :534-535（自シート・used inputs）
  runtime.step(fi)                                                     # :544（injected 注入→1 frame）
  ggpo_advance_frame(session)                                          # :552
```

- **used inputs で必ず step**（ローカル生値ではない・§7.2）。`inputs[seatIdx]` は GGPO が予測込みで確定した使用入力。
- **リモート入力**: GGPO ネットワーク（UDP）経由で到着。runner 側は直接扱わない（GGPO が queue 管理・seat→queue 映射 §15.4）。
- **prediction barrier／rc=4**: `advanceOneFrame` が false を返す場合（prediction threshold・peer 切断）は**推測入力で進行せず停止報告**（§7.4/TEST_STRATEGY R4）。現行 peer-wait ハードル（main.cpp:540-576: pumpNetwork 維持＋45ms retry＋60s timeout）を踏襲。

### 5.3 frame delay と seat 映射

- **frame delay=2**（§12.4・ユーザー決定 2026-12-09・断裂優先）。`ggpo_set_frame_delay(session, player, 2)` を**初回 `ggpo_synchronize_input` の前に**（ggponet.h:420-427）。launcher 変数として公開（§13.6・ハードコードしない）。
- **seat→queue**: seat s ↔ queue s-1。ローカル seat は `PS2X_GGPO_SEAT`（1/2）。`advanceOneFrame`/`onAdvanceFrame` は自シート入力使用（rollback 再実行も自シート・ggpo_session.cpp:534・task 3.1.3 実装記録）。
- **2 プレイヤー入力統合**: 現行は local 1 入力（testInput）。オンラインでは local HID 入力を `advanceOneFrame(localButtons)` に接続（§5.1-5.2）。ローカル 2 ポート（same-machine 2P）は対象外（オンラインはマシン別 1P）。

### 5.4 rollback 中の入力

- rollback 再実行（`onAdvanceFrame`・ggpo_session.cpp:866）も**自シート入力**で step（現行実装踏襲）。GGPO が保持する入力列を再供給（§7.2・rollback 時同じ入力列）。
- 入力自体は save/load 対象外（logical input は GGPO 側が管理・GameState は guest 状態のみ）。

---

## 6. 状態管理とロールバック設計

### 6.1 save/restore 経路（delta 既定 ON・rolling base・2026-12-16 更新）

- **save**（`onSaveGameState`・ggpo_session.cpp）: `useDelta = ggpoDeltaSaveEnabled()`（`PS2X_GGPO_DELTA`・**既定 ON**・iso11 2026-12-11 以降・decisions/2026-12-11-ggpo-delta-gate-on.md・`="0"` のみ opt-out＝全フレーム full `saveState`（bisect 診断用））→ base frame（`frame % PS2X_GGPO_BASE_INTERVAL == 0`・既定 10・2026-12-16 に定数 `kGgpoBaseInterval` を env 引数化・候補#1）は full `saveState` ＋ `resetRdramDirtyTracking()`、それ以外は `saveStateDelta`（dirty ページ rdram・bitmap 消費・state.rdram 空＋remainder 常に full）。
- **load**（`onLoadGameState`）: delta エントリは base＋delta chain で復元（target から下向きに最初の非 delta base まで walk → `loadState(base)` → `loadStateDelta` を base+1..target で順適用・chain 上限 N-1・loadStateDelta 契約「current rdram == the delta's base」は chain 上で frame-by-frame 成立）。full save なら素直な `loadState`。chain gap / base 不在 → 安全エラー（return false・corruption なし）。
- **checksum**: per-save rdram hash（`ggpoSessionRdramHash64`・〜3ms・**LIVE rdram を hash**（snapshot ではない）→ delta 時の空ハッシュ問題なし・base 間隔にも非依存）。
- **根拠**: delta gate ON は確定事項（iso11 PASS・KI-42 boot window marking gap 解決済み）。battle 窓 marking 完全性は 2026-12 の決定論 gate run（vs2p battle 窓・cross-run 完全一致＋drift 0・C1 adoption ゲート群）で実測検証済。full save は lossless。60fps バジェットは §9.2。旧「delta gate OFF（iso9・LOSSY 判明・延期）」記載は stale（2026-12-16 に更新）。

### 6.2 ロールバック範囲（battle 窓）と MC 回避

- **範囲の強制**: session は battle 窓中のみ存在（§4 開始・§7 終了）。GGPO の rollback は session 窓内の ring フレームのみを巻き戻す（§14.1-E）→ **rollback は構造的に battle 窓内に限定**される。窓外（boot/charselect/結果）は session 不在 → rollback なし（単純実行）。
- **MC 回避**: 対戦窓は MC アクセスなし（§12.8/§13.7・9 run 実測・boot burst のみ）。窓内 rollback は MC 操作を跨がない → MC ホスト状態（`g_mcCommandPending` 等・GameState 対象外・KI-20261209-40）の乖離が生じない。**MC save coverage 拡張は不要**（オンライン前提条件ではない）。
- **対戦外の MC**: boot burst・charselect の MC アクセスは session 外（単純実行・one-shot）→ rollback されない → MC 問題なし。
- **残留**: 未観測コンテンツ（未踏キャラ／ステージ／イベント）で対戦中 MC アクセスが確認された場合のみ MC coverage 拡張へ戻りユーザー判断（§12.8）。desync 検出（§9.3）がバックストップ。

### 6.3 state ring とメモリ

- **ring slot 数**（`_ringSlots`・`ggpoStateRingSlotsFor` が `PS2X_GGPO_BASE_INTERVAL` から導出・2026-12-16 candidate #1）: slot = frame % _ringSlots。**N≤30→64・N>30→2N+8**（N=60→128）。retention 安全＝rollback depth budget **slots-N+2**（worst case T-B=N-1・target T の full base B の slot が frame B+slots で上書きされるため）: 64 slot は N≤30 で budget ≥36（GGPO 窓 ~[cur-10,cur] → margin ≥23）。**N=60 を ring 64 のままだと budget ≥6 → 窓 13 が超過し load 失敗（~13% の target で unsafe）→ 2N+8 導出の根拠**。各 slot の rdram バッファは永続（warm re-copy・cold 32MB 確保回避）。findState は slot->frame を検証（stale→nullptr・安全エラー）。
- **メモリ**（delta 既定 ON・iso11 以降）: full base エントリ 〜35MB（rdram 32MB＋remainder）・delta エントリ 〜7.5MB（dirty ページ平均 0.75MB＋remainder 支配）。N=10・ring 64: full 〜6＋delta 〜58 ≒ **〜0.6GB/instance**。N=60・ring 128: full 〜2＋delta 〜126 ≒ **〜1.0GB/instance（+〜0.4GB）** → candidate #1 既定化時は pkg 配布側（ユーザー機メモリ）への影響として記録要（task 2026-12-16-perf-shortfall-candidates）。旧「delta gate OFF・full エントリ ring 全域 2.2GB」記載は stale（delta ON 前提に更新・2026-12-16）。
- **eviction**: `free_buffer` は ring wrap でreuse・GGPO 側ハンドルのみ解放（eviction しない・ggpo_session.h）。

---

## 7. バトル終了処理設計

### 7.1 バトル終了検出

- **機構**: 単一ループ（§3.1）で毎フレーム `readSceneEnum()`。BATTLE phase 中に **enum≠2（trusted）検出**でバトル終了（結果画面へ遷移）。
- **trusted 判定**: 遷移過渡点（4 entry 不一致）は untrusted として現 phase 維持（§4.1）。trusted で enum≠2 の場合のみ終了確定。
- **ポーズメニュー**: ポーズメニューは `0x30bfc1=2`（battle）のまま表示される（auto-op 設計 v1 §3.3・1 点観測・overlay が値を変えない可能性）。**ポーズ中は enum=2 のまま** → session 維持（ロールバック継続）。ポーズ脱出で enum 変化なしなら続行。ポーズの独立 enum 映射は未確認（要検証・§10 リスク 7）。

### 7.2 session 終了と状態整理

```
BATTLE 中 enum!=2（trusted）検出:
  1. 現フレームを完了（frame 境界で終了・mid-frame 切断しない）
  2. ggpo.shutdown()          # ring 解放・side table クリア（ggpo_session.cpp:479・free_buffer 経由）
  3. phase=LOCAL へ遷移（結果画面は step-driven 継続・HID 入力・GGPO なし）
  4. 状態整理: _framesSimulated リセット or 継続（結果画面は frame 進行のみ・session 履歴不要）
```

- **shutdown の安全性**: `shutdown()` は no-session 時安全（ggpo_session.h:72-75）。ring 解放で side-table エントリが `free_buffer` 経由解放。
- **両側一致**: バトル終了は決定論的（同一 state → 同一 frame で enum 遷移）→ 両側が同時に終了検出 → 両側 shutdown。片側のみ終了（ズレ）は desync → §9.3 検出。
- **切断時**: peer 切断（1004）で `advanceOneFrame` が false（disconnectFlags）→ peer-wait ハードル（§5.2）→ timeout で終了 handling（§10 リスク 5）。

### 7.3 rematch

- **rematch は新規 session**（§12.8「rematch は新規 session」）。結果画面から rematch 入力（START 等）で enum=2 再検出 → §4.4 の開始シーケンスを再実行（新規 startSession・前 session の ring/state は解放済み）。
- **state の連続性**: rematch 間（結果画面）は LOCAL phase（単純実行・rollback なし）。キャラ選択の再変更があれば §4.3 の匹配を再実行。

---

## 8. シングルモードへの影響（最小化）

- **env ゲート**: オンラインモードは新 env（例 `PS2X_ONLINE_VS=1` または `PS2X_GGPO_MODE=session` の拡張）でゲート。**未設定なら従来動作不変**（通常 `run()` シングルプレイ・決定論テスト・現行 headless session mode とも無干渉）。
- **分離パス**: 単一ループ（§3.1）は main.cpp の `#ifdef PS2X_GGPO_AVAILABLE` GGPO ブロック（:360-607）内に分離新設（または新 mode 値）。通常 `run()` パス（:609）は変更しない。
- **scene 検出フック**: オンラインモード用の独立 scene 検出（§4.1・毎フレーム・R013/auto-op 無関係）は、auto-op の scene 検出（:4795-4888）を**一般化した別フック**として追加（auto-op 経路は変更しない・シングルモード無影響）。
- **入力**: HID 経路（§5.1）は既存 `PSPadBackend` を再利用（injected/auto-op/scenario/hid/keyboard 優先順位は不変・シングルモードの入力動作は無影響）。
- **GS backend／presentation**: オンラインモードでのみ GS backend 設定＋presentation 有効化（§10 リスク 2）。シングルモードの `run()` 描画経路は不変。
- **M4 ルール遵守**: 未検証経路（scene 到達・state 一致）は gate default OFF で commit（`docs/ai/rules/runner-job-mistake-prevention.md`）。オンラインモード env は明示設定でのみ有効。

---

## 9. 60fps での決定論担保設計

### 9.1 決定論的スケジューラと pacing

- **決定論モード必須**: `PS2X_SCHED_DETERMINISTIC=1`（step precondition・ps2_runtime.cpp:5702）。deadline を cycle のみで処理（EeScheduler.cpp:3190・host wall-clock 待ちなし）→ wall-clock 非依存の再現可能実行。
- **60fps pacing**: step-driven は wall-clock pacing を持たない（決定論モードは cycle のみ・最速実行）ため、**単一ループ側で 60fps pacing（フレーム末尾 16.67ms sleep・`pace60()`）** を入れる。これにより: (1) simulation が実時間より先行しない（GGPO 予測ウィンドウ整合・rc=4 回避）、(2) 実プレイ 60fps。pacing は presentation 側（§13.1「simulation は待たない」）ではなくループ側に置く — オンライン対戦では simulation を実時間に同期させるため（先行させると prediction threshold 超過）。**設計書 §13.1（headless 検証は non-paced）とオンライン（paced）の棲み分け**: 検証 run は non-paced（fps_equiv 計測）、実プレイは paced。
- **wall-clock 混入の遮断**: guest 可視 wall-clock 経路（IOP CDVD 時刻・CDVD stub・MC 更新時刻・syscall helper・VFS mtime・§6.3）は virtual clock 基準（`PS2X_GUEST_VIRTUAL_CLOCK` 拡張）。battle 窓は MC アクセスなし（§6.2）だが、boot 時刻等が state に混入しないよう遮断（決定論の前提・D1/D2/D4 検証済み経路）。

### 9.2 フレームバジェット（60fps 可否）

設計書 §14.5 の component 解析を踏襲（gate OFF・full save 基準）:

| 成分 | コスト | 出典 |
|---|---|---|
| step（guest 1 frame） | 〜2.9ms | §14.5・実測 |
| save（full・pooled warm） | 〜3.0ms（iso9 full save 基準） | §14.4/§14.5・iso9 |
| checksum（rdram hash） | 〜3ms（同期時） | §14.1/ggpo_session.cpp:55 |
| **合計（同期 save+hash）** | **〜4-7ms < 16.7ms** | §14.5 |

- **60fps 達成可**（フレーム平均）。ただし: (1) checksum は遅延／non-sync 化で critical path 外へ（§14.1-D・optional）、(2) GS raster が律速になる場合あり（低 FPS 制約・`docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`・GS 実処理無効化は不採用）。
- **delta gate ON 時**（将来・marking gap 修正後）: save 〜1.0ms（delta_avg 1036µs・§14.5）→ 合計 〜4-7ms → 10% rule（save ≤1.67ms）も充足。現状は full save で 10% rule 超過だが 60fps 自体は達成（§14.5「full save 3.0ms は 10% rule 超過・60fps は達成可能」）。

### 9.3 desync 検出

- **毎フレーム状態ハッシュ**（§7.6）: 両側の rdram/state hash を log・比較。不一致で desync 検出（入力列・状態保存を再現可能保存・`tests/rollback/` 回帰素材）。
- **GGPO checksum**: per-save checksum（full save・§6.1）で save/load 整合を担保。
- **state hash 完全性**: `computeSaveStatePartsHash`（§14.3・X-macro 単一網羅源・37 field）で保存対象≡ハッシュ対象の構造的一致。battle 窓の desync（marking gap・MC・未観測コンテンツ）を成分単位で特定。
- **rollback 発火の検証**: iso9 は prediction error による rollback（load n>0）を未検証（locally delay 窓 non-viable・§15.5）。本統合でも locally の rollback 検証は難（実遅延環境要）→ **D3（rollback 正しさ・drift=0・§14.4 P2-b）を現行検証水準と認め**、live rollback は本物のオンライン環境で検証（§15.5 踏襲）。desync 検出がバックストップ。

### 9.4 決定論検証の前提

- **D1-D5・SyncTest**: 決定論ゲート（G3・§6.1）は本統合の前提（いずれか未合格でオンライン本実装に進まない・§6.1）。現状 D1/D2/D4 PASS（drift=0・DETERMINISTIC）・D3 PASS（P2-b・§14.4）・STEP PASS。**SyncTest は boot から実行し scene に到達しない**（KI-20261209-40・synctest の rollback 窓が boot MC を跨ぐ artifact）→ battle 窓の決定論は SyncTest では直接検証不可 → **session peer 付き実測（desync 不在確認）＋ state hash 比較**で検証（KI-42 検証経路・task 3.1.3）。
- **battle 窓決定論の検証経路**: 両側 session run で per-frame state hash 一致（desync 0）を確認。DELTA 完全性（marking）は gate OFF（full save）のため save 起因 desync なし → 決定論は scheduler/入力/code 由来のみ（D1/D2/D4 で担保済み経路）。

---

## 10. 重要リスク・分岐点（ まとめ＋推奨）

| # | リスク／分岐 | 状態 | 推奨／対処 |
|---|---|---|---|
| 1 | **ループアーキテクチャ**（単一 step ループ vs run() ハンドオフ） | 分岐 | **単一 step ループ（§3.1）推奨**。run() ハンドオフ（§3.2）はスケジューラ reset・スレッド引き継ぎリスクで不推奨 |
| 2 | **presentation 層が前提依存** | blocker（実装時） | 単一 step ループは headless（GS backend なし）→ 描画には §13.1 presentation 層＋GS backend 設定要。**presentation は本統合の前提依存**（別 major 作業・§13.1 設計済み・実装未）。headless 検証（fps_equiv・desync）は presentation なしで可能 → 段階化推奨（§11） |
| 3 | **決定論モードでの scene 進行** | 未検証（交絡エビデンス） | DELTA attract 止まりは pacing なし＋auto-op メニュー遷移なしの交絡で「決定論 block」と確定せず。**検証 run 要**（§11）: 決定論＋60fps pacing＋HID/scenario メニュー遷移で enum=2 到達＋battle 内部進行。block なら方式再検討（realtime 到達→決定論切替 or 決定論 block 修正） |
| 4 | **run()/step() ハンドオフ**（§3.2 採用時のみ） | 回避済み | 単一ループ（§3.1）でハンドオフなし。run() 再起動 reset（:4032）・gameThread→step スレッド引き継ぎリスクを回避 |
| 5 | **session 確立失敗／切断時の扱い** | 分岐 | timeout（既定 30s・`PS2X_GGPO_CONNECT_TIMEOUT_MS`）失敗時: ローカル復帰 or 終了（未確定・§4.4）。peer 切断（1004）: peer-wait ハードル（§5.2）→ timeout 終了。**推奨**: 失敗時はエラー終了（検証時）or ローカル復帰通知（実プレイ時・ユーザー判断） |
| 6 | **state ring メモリ**（旧: full save 64 slot ≒2.2GB） | 解消（2026-12-16 更新） | delta 既定 ON（iso11）で full base は ring の 1/N → ring 64 ≒ 〜0.6GB/instance（§6.3）。候補#1（N=60）は ring を 2N+8=128 に拡張 → 〜1.0GB/instance（+〜0.4GB）・既定化時に記録要 |
| 7 | **ポーズメニューの enum** | 未確認 | ポーズは enum=2 のまま（session 維持・§7.1）。独立 enum 映射未確認 → 検証候補（ポーズ中 desync なしなら問題なし） |
| 8 | **キャラ選択匹配**（§4.3） | 分岐 | 第一段階=(a) 事前設定／同一スクリプト、目標=(b) 交換＋replay、(c) charselect session は不採用（ユーザー指示＋§12.8）。games 側 VS 設定 mechanism は未検証（調査候補） |
| 9 | **session 開始 frame の両側一致** | 未検証 | scene=2 検出 frame の両側一致は決定論＋同一入力列で期待されるが未検証 → §11 検証項目 |

---

## 11. 実装前の前提検証（実装開始前に実施すべき run）

実装は設計精査＋ユーザー承認後だが、**以下の前提検証が未達なら方式を再検討する必要がある**（実装着手ブロッカー）:

1. **決定論モードでの scene 到達**（リスク 3・最重要）: `PS2X_SCHED_DETERMINISTIC=1`＋60fps pacing＋HID/scenario メニュー遷移で、attract→charselect→battle（enum=2）到達＋**battle 内部の進行**（frame が進む・タイマー/fight ロジック動作）を確認。→ block 判明時: realtime 到達→決定論切替のハイブリッド or 決定論 block の原因修正を再設計。
2. **both 側 state 一致＋session 開始 frame 一致**（§4.3/§10-9）: 同一 charselect 結果（案 a）で両側が同一 battle 初期 state に収束し、enum=2 検出 frame が一致し session が確立することを確認（ローカル 2 プロセス）。
3. **battle 窓の desync 0**（§9.3）: 両側 session run で per-frame state hash 一致（desync 0）を確認。
4. **state ring メモリ**（§6.3/リスク 6）: delta 既定 ON（iso11）で解消済（ring 64 ≒ 〜0.6GB/instance・§6.3）。base 間隔延長（候補#1）で ring 拡張する場合のみメモリと 60fps 維持を再確認。
5. **session 終了の両側整合**（§7.2）: enum≠2 検出で両側が同時に shutdown し、結果画面へ遷移することを確認。

**段階化推奨**: 検証 1-3 は **headless（presentation なし）**で可能（fps_equiv・desync・state hash は headless で計測済み経路・iso7/8/9 踏襲）。presentation（リスク 2・§13.1）は別 major 作業として後段。よって実装順序は「headless で netcode 統合検証（1-5）→ presentation 層構築 → 実プレイ 60fps」の段階化が安全。

---

## 12. 既存設計・記録との関係（参照）

- **設計書**（`docs/ai/reference/ggpo-rollback-design.md`）: §4.2（sim/presentation 分離）／§7（入力）／§12.4（frame delay=2）／§12.6（入力仕様）／§12.7（advance_frame 規約）／§12.8（ロールバック窓=対戦・MC）／§13.1（sim/presentation 分離設計）／§13.7（MC 実測）／§14.1-14.5（save 最適化・step API・hash・GGPO 統合判定）／§15.1-15.5（P2P 接続・session 開始点段階・接続ゲート）。
- **task**: `docs/ai/tasks/2026-12-09-ggpo-online-stage.md`（3.1.3 案 A/B・state 匹配策略・iso9 結果・ユーザー決定）。
- **known-issues**: KI-20261209-40（synctest boot MC artifact）／KI-20261209-41（solo session 永遠 synchronizing）／KI-20261209-42（delta marking gap・boot window・iso9 で heap/gp/runtime へ拡張判明）。
- **rules**: `docs/ai/rules/runner-job-mistake-prevention.md`（M4: gate default OFF）／`docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`（低 FPS 制約・GS 無効化不採用）。
- **决定**: `docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md`（方式 B・ゲート）。
- **GGPO API**: `github.com/pond3r/ggpo`（ggponet.h・DeveloperGuide・MIT）。ソース参照: `scratch/ggpo_build_test`（clone・参照用）。

---

## 変更履歴

- 2026-12-10: 初版作成（ユーザー指示「バトル統合の設計・設計のみ」）。§0 前提（ロールバック窓=対戦・delta gate OFF・方向性）／§3 単一フレーム駆動推奨／§4 セッション開始（scene 検出・state 匹配分岐）／§5 入力／§6 状態・ロールバック／§7 バトル終了／§8 シングルモード影響最小化／§9 60fps 決定論／§10 リスク・分岐点／§11 前提検証。実装は未着手（設計精査＋ユーザー承認待ち）。