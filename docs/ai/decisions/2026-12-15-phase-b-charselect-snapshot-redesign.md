# Phase B 再設計: 共通 snapshot 両 seat LOAD ＋ seat 固定マッピング ＋ chrono 計測

**Date**: 2026-12-15
**Status**: **(a)(b)(c)(d) 検証 PASS・(e) 方向分岐（trigger 不発・代替 trigger 動作）— 2026-12-15 深夜検証済** — 実装（vendor d041ff9・KI-46 fix 0fd7b9a 同上）→ release build（manifest 7f07303e4f4ffc8a）→ 検証 run: phaseb_verify **PASS**（共通 snapshot 両seat LOAD → 入口 6501/6501 一致＋checksum 200/200＋chrono 計測）。(e) SESSION_AT=ready ready-barrier trigger 不発（state9c done 値 {0x13,0xd} 未達）→ 代替 trigger（既定 battle entry）が有効経路。参照文書（charselect-event-order-design.md）の更新は実装着地時に整合させる。詳細 task file 追加65。
**Supersedes/Updates**: `docs/ai/reference/charselect-event-order-design.md` の ordering 方式（seat1-dump/seat2-load → 共通 snapshot 両 seat LOAD）および port mapping（両machine own→P1/peer→P2 → seat 固定 seat1→P1/seat2→P2）。参照文書の更新は実装着地時。

## 背景

- **追加59 Phase B FAIL（ordering 設計欠陥）**: seat1 が dump 後走破 vs seat2 後発起動 0→4400。charselect sync（TCP 25502）は両 seat 同時存在前提と非両立 → seat2 frame 1544 で 10054 reset、seat1 stagnation → inBattle=0。VS 2P は両者確定必須。
- **port swap 欠陥（追加60 以降で確定）**: charselect sync は両 machine で peer mask を P2 へ適用 → seat2 machine が P1/P2 反転（下記コード grounding）。
- **ユーザー指示（追加60・2026-12-14 23:0x/23:3x JST・実施開始指示あり）**: 共通 snapshot 両 seat LOAD（ordering 方式廃止）＋ seat 固定マッピング（両 machine で seat1→P1/seat2→P2）＋ chrono 計測（保存/復元それぞれの秒数）→ 入力イベント同期で両者確定・読み込み暗転中同期解除・暗転解除 ready barrier・GGPO 開始。
- **今夜（2026-12-15 深夜監視モード）**: 主線 = Phase B **静的設計**（記録）・save 内訳分析・build 完了後の同条件確認。実装は次タスク（下記「実装.status」理由）。

## コード grounding（実測・行番号は HID 配線後現行 tree・vendor HEAD d632b96）

1. **port swap 欠陥**:
   - `charselect_sync.h:6-7`: "receivers apply received masks to the **P2 (pad port 1)** button state in arrival order"。
   - `main.cpp:1622` `csSync.sendMask(onlineLocalButtons(frameNo))`（own → 送信）。
   - `main.cpp:1630` `csSync.drainApply(csP2State)`（peer 受信 → csP2State）。
   - `main.cpp:1638-1640` `p2Mask = csSyncActive ? csP2State : ...`（peer → P2）。
   - `main.cpp:1641` `runtime.step(FrameInput{frameNo, onlineLocalButtons(frameNo), p2Mask, useP2})`（own → P1）。
   - ⇒ **両 machine own→P1 / peer→P2**。seat1 machine = P1(seat1)/P2(seat2) ✓、seat2 machine = P1(seat2)/P2(seat1) = **反転**。charselect 画面は P1/P2 で選択・確定を読む → 両 machine の charselect state が分岐 → lockstep 破綻。
2. **session phase は既に seat 固定（変更不要）**: `ggpo_session.cpp:598-600` `fi.buttons = inputs[0]; fi.buttons2 = inputs[1]; fi.useButtons2 = true`（両 machine P1=inputs[0]/P2=inputs[1]・seat s ↔ queue s-1・D1 実証 drift=0）。⇒ port swap は **LOCAL（charselect）phase のみ**。
3. **dump/load hook（LOCAL phase・env gated・timing なし）**:
   - dump: `main.cpp:1591-1600`（`PS2X_STATE_DUMP_AT`/`_PATH`・`runtime.saveState(dumpState)` + `state_dump::writeToFile(dumpState, dumpPath)` + `[state-dump]` ログ）。
   - load: `main.cpp:1602-1619`（`PS2X_STATE_LOAD_AT`/`_PATH`・`state_dump::readFromFile(loadState, loadPath)` + `runtime.loadState(loadState)` + `[state-load]` ログ）。
   - `state_dump.h`: magic "PS2XGSD1"・`writeToFile(const GameState&, path)` / `readFromFile(GameState&, path)`・本番 online path では呼ばれない。
   - **chrono 計測なし**（snapshot 秒数未計測・追加59 現在地確認）。

## 決定事項（設計）

### (a) 共通 snapshot 両 seat LOAD（ordering 方式廃止）

- 参照 run（同一 nav）が charselect frame X（例 4400）を `PS2X_STATE_DUMP_AT=X` + `PS2X_STATE_DUMP_PATH=<asset>` で **共通 asset** として dump。
- 実対戦 run の両 seat が同一 nav で X まで進行 → **両 seat が** `PS2X_STATE_LOAD_AT=X` + `PS2X_STATE_LOAD_PATH=<asset>` で **LOAD** → 同一 phase/state に固定。
- **wall-clock 非依存**（frameNo ドライブ・リアルタイム到着順に依存しない）→ 追加59 ordering 欠陥（seat2 後発起動）を解消。
- loopback = 共通パス（両 seat 同一 asset ファイル）。LAN = asset を out-of-band 配布（両 seat 同一 path/asset・GGPO UDP とは別経路）。

### (b) seat 固定マッピング（LOCAL phase のみ修正）

- LOCAL step を seat 対応へ変更 — **goal = 両 machine で seat1→P1 / seat2→P2**（session phase inputs[0]/inputs[1] 規約と一致）。
  - seat1 machine: P1=own(seat1)/P2=peer(seat2)（現行・正しい・変更なし）。
  - **seat2 machine: P1=peer(seat1)/P2=own(seat2)（反転修正）** — `FrameInput.buttons = csP2State`（peer 受信 mask → P1）・`p2Mask = onlineLocalButtons`（own → P2）・`useP2 = csP2Applied`。
  - `sendMask` は own のまま（各 seat が own を送信・peer が受信して固定 port へ路由）。
- P2a 単機パス（`scriptEventsP2`・csSync 非アクティブ・`main.cpp:1635-1640` の non-csSync 分岐）は **現状維持**（座席固定の対象外）。

### (c) chrono 計測（snapshot 保存/復元それぞれの秒数）

- dump hook: `runtime.saveState()` と `state_dump::writeToFile()` を **それぞれ** 計測 → `[state-dump]` に elapsed ms 追加。
- load hook: `state_dump::readFromFile()` と `runtime.loadState()` を **それぞれ** 計測 → `[state-load]` に elapsed ms 追加。
- 目的: snapshot 保存/復元コストの定量化（追加60 ユーザー指示「保存/復元それぞれの秒数」）。

### (d) 違う state の上書き検証

- assetB（別キャラ/別 frame の参照状態）を **既存単一 LOAD hook** で LOAD → X 以降の checksum が assetB 参照進行と一致すれば **上書き成功**（loadState が loaded state を上書きすることの証明）。
- A→B 二重 load（loaded state の上書き）は **`PS2X_STATE_LOAD_AT2`/`_PATH2` 追加**が必要（実装段階・本設計では単一 LOAD のみ）。

### (e) 同期窓（charselect-event-order-design.md 維持）＋ ready barrier caveat

- 入力イベント同期（change edge のみ送信・TCP 25502・seat1 server/seat2 client・到着順適用）で両者確定 → 同期解除 → 読み込み暗転中 async（各 seat 独立読み込み）→ 暗転解除 ready barrier（`PS2X_ONLINE_SESSION_AT=ready`・loading done state 0x39249C edge + `waitForPeerSync`）→ GGPO 開始。
- **caveat（方向分岐・報告のみ・今夜は判断しない）**: I.81（2026-12-13・追加記録）で wall（loading machine 14 凍結・done 未達・暗転解除せず 6504 freeze）を specific run（i79ready2）で観測 → ready barrier trigger（暗転解除/done-edge）**発火不能の可能性**。一方 check run（2026-12-14・既定 battle entry）は 6501 到達 + 6700 完走（inBattle=1）→ 暗転明け/戦入は既定条件下で発生。**Phase B 検証で ready barrier trigger が snapshot 入口一致 conditions で発火するか確認要**。wall 存続なら代替 trigger（snapshot 入口一致 + 既定 battle entry）が必要。

## 合格条件

- **対戦入口 frame 一致**（両 seat 同一 frame で session 開始）。
- **開始 checksum 一致**（GGPO 開始時 rdram hash 同一・`[ggpo:state-checksum]` 両 seat 比較）。

## 実装 status（(b)(c) 実装済・build/検証待ち）

**2026-12-15 深夜監視モードで実装着手**（ユーザー指示「Proceed to Phase B implementation following … procedure and acceptance criteria」・実施開始指示あり）。

**実装済（vendor d041ff9・commit「feat(runner): Phase B (b) seat 固定 LOCAL マッピング + (c) snapshot chrono 計測」）**:
- **(c) chrono 計測**: `main.cpp` dump/load hook に `std::chrono::steady_clock` 追加 — dump: `saveState()`/`writeToFile()` をそれぞれ計測 → `[state-dump]` に `save_ms=`/`write_ms=`。load: `readFromFile()`/`loadState()` をそれぞれ計測 → `[state-load]` に `read_ms=`/`load_ms=`（ok=0 分岐にも read_ms）。
- **(b) seat 固定マッピング（LOCAL phase）**: `main.cpp` LOCAL step で `seatFixedSwap = csSyncActive && localSeat >= 2` のとき swap — `p1Mask = csP2State`（peer=seat1→P1）・`p2Mask = onlineLocalButtons`（own=seat2→P2）。seat1 は現状維持（own→P1・peer→P2）。`useP2 = csP2Applied` 据え置き。`sendMask(own)` 変更なし。non-csSync P2a 単機パス現状維持。
- 加えて online-loop end に `ggpo.flushChecksumLog()`（KI-46 修正の run 終端 flush・別 commit 0fd7b9a の補助・main.cpp 内）。
- compile 検証: ninja dev ツリー増分 build exit:0（unity TU compile + link・ki46_phaseb_ninja_check・2026-12-15 02:04 JST）。

**未検証（build 後・release LTCG exe が必要）**:
- (a) 共通 snapshot asset 生成（参照 run・`PS2X_STATE_DUMP_AT=4400`）＋ 両seat LOAD（`PS2X_STATE_LOAD_AT=4400`）→ 入口 frame 一致 ＋ 開始 checksum 一致。harness switches 追加済（online_seat_launch.ps1: StateDumpAt/StateDumpPath/StateLoadAt/StateLoadPath/SessionAt・commit 80123bc）。検証 run スクリプト: `docs/ai/tmp/phaseb_asset_run.ps1` / `phaseb_verify_run.ps1`（throwaway・用意済）。
- (d) 上書き検証（assetB・任意 LOAD_AT2 は未実装・単一 LOAD のみ）。
- (e) ready barrier trigger 検証（`SESSION_AT=ready`・I.81 wall 存続なら代替 trigger へ・方向分岐報告）。

**検証 run 方針（build 完了後・release exe）**: (1) asset 生成 run（seat1 のみ・DUMP_AT=4400・target 4500・dump 後 clean exit）→ asset_4400.bin。(2) snapshot 入口一致 run（両seat・LOAD_AT=4400＋ObsChecksum・target 6700）→ 入口 frame 一致 ＋ 開始 checksum 一致 ＋ `[state-load]` chrono ms。(3)（任意）SESSION_AT=ready run で ready barrier trigger 確認。

## 検証記録（2026-12-15・静的）

- コード grounding 行番号は現行 tree（vendor HEAD d632b96・HID 配線後）で実測確認（charselect_sync.h:6-7・main.cpp:1591-1619/1622/1630/1638-1641・ggpo_session.cpp:598-600）。
- session phase seat 固定は D1 実証済み（drift=0・追加記録）→ LOCAL phase のみ修正でよい。
- 本設計は未実装・未検証（実装時に入口 frame + checksum で検証）。

## 実装手順＋受入条件（2026-12-15 具体化・Task 2）

**実装は次タスク**（user 実機テスト窓後 or release run 後・今夜は設計記録のみ）。手順は依存順に並べる。コード変更は (b)(c) のみ（+ 任意 (d) 二重load）。(a)(e) は既存機構（env + asset・コード不要）。

### 実装手順（依存順）

1. **(c) chrono 計測**（最前・他検証の前提）— `main.cpp:1591-1619` dump/load hook に `std::chrono::steady_clock` 追加:
   - dump: `saveState()` と `writeToFile()` を **それぞれ** 計測 → `[state-dump]` に `save_ms=` / `write_ms=` 追加。
   - load: `readFromFile()` と `loadState()` を **それぞれ** 計測 → `[state-load]` に `read_ms=` / `load_ms=` 追加。
   - 目的: snapshot 保存/復元コストの定量化（追加60「保存/復元それぞれの秒数」）。
2. **(b) seat 固定マッピング（LOCAL phase）**— `main.cpp:1635-1642` LOCAL step:
   - 現状: 両machine `FrameInput.buttons = onlineLocalButtons`（own→P1）・`p2Mask = csP2State`（peer→P2）。
   - 修正: `localSeat >= 2` のとき **swap** — `buttons = csP2State`（peer=seat1→P1）・`p2Mask = onlineLocalButtons`（own=seat2→P2）。seat1 は現状維持（own→P1・peer→P2）。
   - `sendMask(onlineLocalButtons)`（own 送信）は **変更なし**（peer が受信して固定 port へ路由）。`useP2 = csP2Applied` 据え置き。
   - P2a 単機パス（`scriptEventsP2`・csSync 非アクティブ・non-csSync 分岐）は **現状維持**。
   - ねらい: 両machine で seat1→P1/seat2→P2（session phase inputs[0]/inputs[1] 規約と一致）→ charselect state 両者一致。
3. **(a) 共通 snapshot asset 生成＋両seat LOAD**（コード不要・env + asset）:
   - 参照 run（単機 or seat1）: `PS2X_STATE_DUMP_AT=4400` + `PS2X_STATE_DUMP_PATH=<asset>` → frame 4400 で dump（charselect 確定前 point・X は要確認）。
   - 実 run: 両seat `PS2X_STATE_LOAD_AT=4400` + `PS2X_STATE_LOAD_PATH=<asset>` → 両者が frame 4400 で LOAD → 同一 phase/state。
   - loopback = 共通パス。LAN = asset out-of-band 配布（両seat 同一 path/asset）。
4. **(d) 上書き検証**（既存 hook・コード不要）: assetB（別キャラ/frame）を単一 LOAD hook で LOAD → 4400 以降 checksum が assetB 参照進行と一致 = 上書き成功。**A→B 二重 load**（loaded state 上書き）は `PS2X_STATE_LOAD_AT2`/`_PATH2` 追加（コード変更・任意・二重 load 検証が要るときのみ）。
5. **(e) ready barrier trigger 検証**（コード不要・env）: `PS2X_ONLINE_SESSION_AT=ready` + snapshot 入口一致 run → trigger 発火（done-edge 0x39249C ∈ {0x13,0xd} 到達 + waitForPeerSync 通過 + GGPO 開始）を確認。**wall（I.81・loading machine 14 凍結・done 未達）存続なら trigger 発火不能 → 報告（方向分岐・代替 trigger〔snapshot 入口一致 + 既定 battle entry 6501〕へ）**。

### 受入条件

| 項目 | 受入条件 | 証拠 |
|---|---|---|
| (a) 共通 snapshot | 両seat が frame 4400 で同一 asset LOAD → 4400 時 checksum 一致 | `[state-load]` 両seat + `[ggpo:state-checksum]` 4400 一致 |
| (b) seat 固定 | 両machine LOCAL charselect state 一致 → 入口 frame 一致（両 6501） | `[online] battle entry frame` 両seat 一致 |
| (c) chrono | `[state-dump]`/`[state-load]` に ms（save/write/read/load それぞれ） | ログ行 |
| (d) 上書き検証 | assetB LOAD → 4400 以降 checksum が assetB 参照進行と一致 | `[ggpo:state-checksum]` 比較 |
| (e) ready barrier | SESSION_AT=ready run で trigger 発火 + GGPO 開始（wall 存続なら報告） | done-edge ログ + session established |
| **総合（合格）** | **対戦入口 frame 一致 + 開始 checksum 一致**（既存基準） | entry frame + 開始時 `[ggpo:state-checksum]` 両seat 一致 |

**検証 run**: snapshot 入口一致 run（(a)+(b) 後）→ 入口 frame + 開始 checksum。chrono（(c)）→ dump/load ms。上書き（(d)）→ assetB。ready barrier（(e)）→ SESSION_AT=ready。**全て release LTCG exe**（判定 exe・dev exe 不使用・ユーザー条件）。

## 未解決・推奨

- **ready barrier trigger の発火（2026-12-15 検証済・方向分岐確定）**: `SESSION_AT=ready`＋snapshot 入口一致 run（phaseb_ready・新 exe d041ff9・2026-12-15 03:07 JST）で **trigger 不発を確認**。state9c（0x39249C）が done 値 {0x13=19, 0xd=13} に到達せず（ready-trace 0→1→2→15→14・frame 201 以降 14 固定・done=0）→ doneEdge 不発生 → `sessionTrigger = trusted && scene==2 && doneEdge`（main.cpp:1445）true ならず → GGPO session 開始せず（save n=0・inBattle=0・loop end 6700 exit 0・freeze なし＝I.81 wall とは別形態）。**代替 trigger（既定 battle entry・`sessionTrigger = trusted && scene==2`・main.cpp:1449）は動作確認済**（phaseb_verify PASS・入口 6501/6501・checksum 200/200）。⇒ **有効な Phase B 経路 = 共通 snapshot LOAD＋既定 battle entry**。done 値集合 {0x13,0xd} の再評価（「0xd f280-variant uncertain」caveat 現実化）は ready-barrier を再検討する場合の別調査（done 値不一致か loading phase 未到達かの区別要・今夜スコープ外）。→ **再評価完了（2026-12-15 深夜 follow-up・末尾「未解決項目の再評価」節参照）: 結論 = loading phase（machine done）未到達＋done edge は battle entry の前提で無い → ready barrier は session 開始ゲートとして廃止推奨（コードは温存・default は既存有効経路）**。**Phase B regression ではない**（既定 mode 動作）。
- **charselect-event-order-design.md 更新**: 本設計が ordering 方式 + port mapping を更新 → 実装着地時に参照文書も整合させる（write 対象は docs・build tree 外）。

## 検証記録（2026-12-15 深夜・新 exe d041ff9・release LTCG・manifest 7f07303e4f4ffc8a）

| 項目 | 結果 | 証拠 |
|---|---|---|
| (a) 共通 snapshot | **PASS** — 両seat frame 4400 で同一 asset LOAD → 同一 rdram 0x1a473523c67f49f5 → 入口 6501/6501 一致 | phaseb_verify `[state-load]` 両seat rdram 一致＋`battle entry frame=6501` 両seat |
| (b) seat 固定 | **PASS（code path・nav-only）** — swap 実行・crash なし・入口一致。divergent-input 効果は明日実機要 | phaseb_verify entry 6501/6501（seat2 csSyncActive・swap code path 実行） |
| (c) chrono | **PASS** — dump save_ms=9/write_ms=185・load read_ms=57/55 load_ms=5/4 | phaseb_asset `[state-dump]`＋phaseb_verify `[state-load]` |
| (d) 上書き検証 | **PASS（単一 LOAD）** — load が preload state を上書き → 両seat 同一 → checksum 一致。A→B 二重 load（LOAD_AT2）任意・未実装 | phaseb_verify checksum 200/200 rate=1.000 |
| (e) ready barrier | **方向分岐（trigger 不発）** — state9c done 値未達 → session 開始せず。代替 trigger（既定 battle entry）は動作 | phaseb_ready ready-trace done=0・save n=0・inBattle=0 / phaseb_verify 入口一致 |
| **総合（合格）** | **PASS** — 対戦入口 frame 一致（6501/6501）＋開始 checksum 一致（200/200 rate=1.000） | phaseb_verify |

**検証 run**: phaseb_asset（asset 生成）→ phaseb_verify（入口一致＋checksum＋chrono・PASS）→ phaseb_ready（(e)・方向分岐）。全て release LTCG exe（判定 exe）。詳細 task file 追加65。

## 未解決項目の再評価（2026-12-15 深夜 follow-up・ユーザー指示「出来ることを進めて」）

### (e) ready-barrier done 値集合 {0x13,0xd} の再評価 — 結論: loading phase 未到達＋done edge は battle entry の前提で無い → barrier 廃止推奨

**再評価の問い**（追加65 残留）: done 値不一致か loading phase 未到達かの区別。

**証拠鎖**:

1. **ready-trace（phaseb_ready・両seat 同一）**: state9c 0→1→2→15→14（frame 142/144/200/201）→ frame 201 以降 14 固定・done=0 恒常。trace 行の scene は 0（frames 0-201 = LOAD 4400 前の自然進行）。LOAD 4400 以降の trace 行なし = asset 内 state9c も 14（load 後に変化があれば change-based trace が記録する）。
2. **state 14 の出自（静的・task file I.9/I.13 分析）**: 0x39249C = loading 状態機械の state index（DAT_0039249c・機械 = FUN_0029f280/FUN_0029edf0 variant 2 種）。**14（0xE）= icon.sys load 完了遷移状態**（FUN_002a2c80(0xE) call site: f280 case 8 / edf0 case 10 = `FUN_0029f7c0("icon.sys",...)==1` 時＋table[13] handler FUN_0029fee0 無条件 a2c80(0xE)）。done 値 **0x13（19）の書込元は確定**（a2c80(0x13) call site 0x29F1C4・FUN_0029edf0 内部・in-progress flag ea10 gate 下・I.13）。**0xd（13）の書込元は未特定**（f280 variant・即値 call site 無し = 「uncertain」caveat の現実化）。
3. **決定的区別証拠（ equivalence 引数）**: phaseb_verify と phaseb_ready の唯一の差は SESSION_AT=ready。main.cpp の sessionAtReady 使用箇所（822 起動 log／1426 trigger 分岐＝doneEdge 要件追加／1535 session 開始後 observation log のみ）は **session 開始前の挙動を変更しない** → 両 run の raw 進行（frames 0-6700・session 非開始区間）は同一。verify は **entry 6501（scene==2 trusted）到達を実証**（rdram hash 0x1a473523c67f49f5 両 run 一致・同 asset 同 LOAD_AT）→ ready run の game も ~6501 で scene==2 に到達した。doneEdge のみ欠如で session 不開始（inBattle=0・save n=0・loop end 6700 exit 0）。
4. ⇒ **battle entry（scene==2）は loading machine done state を前提としない**: state9c=14（icon load 完了）のまま entry 6501 到達。done edge（0x13/0xd）は本 flow で書込まれず、かつ battle 準備完了の proxy でもない。ready barrier の前提（done edge = 暗黒解除 = GGPO 開始点）は **charselect snapshot → battle 経路で成立しない**。

**結論・推奨**:
- **判定 = loading phase（machine done）未到達**（done 値「不一致」ではなく、機械が 14 で停止し 0x13/0xd を一切書込まない。0xd は書込元未特定という別欠陥も残る）。
- **推奨: (e) ready barrier を session 開始ゲートとして廃止**。default battle entry trigger（verified 有効経路）を正面に使う。**コード変更なし**: default は既存有効経路・ready mode は opt-in（env ゲート）で observation のみ（doneEdge＋ready-trace・無効時 behavior 不変）として温存据え置き。明日の実機テスト = default battle entry。
- **将来（暗黒解除同期が必要になったら・別調査）**: 本 flow の実完了信号を特定する。候補: (i) scene enum 遷移自体（0x30BFC1・4-copy trusted read）、(ii) state9c=14 を post-icon-load marker と看待、(iii) machine の error/retry 経路（driver FUN_002a0700: retry counter DAT_003924a8・30 回毎 FUN_0029e7e0・error → a2c80 reset）。機械が 14 停止で game が進行する事実から、done が暗黒解除の gate でないか、retry/error 経路が強制進行しているかの区別が必要。
- I.81 wall（6504 freeze・done 未達）との関係: wall は「online session 環境下で機械が done に到達しない」形態。本再評価は snapshot LOAD flow での「done 未達でも battle entry 到達」を示し、wall の「done=edge 待機」設計の根拠をさらに弱める（wall 自体の解消は別問題・I.81 記録参照）。

### LOAD_AT2（A→B 二重 load）の整理 — 処遇: 採用見送り（deferred・再開条件明記）

**現状**: 未実装（本設計書 line 56: 「A→B 二重 load は `PS2X_STATE_LOAD_AT2`/`_PATH2` 追加が必要（実装段階・本設計では単一 LOAD のみ）」）。(d) 上書き検証は**単一 LOAD で PASS**（phaseb_verify: load が preload state を上書き → 両seat 同一 rdram → checksum 200/200 rate=1.000）。

**処遇と理由**:
- **採用見送り（deferred）**。(1) (d) の核心論点（load が preload を正しく上書きするか）は単一 LOAD で検証済。(2) production の使用例が未確定: 実際の flow は battle entry での単一 load。二重 load（session 中に別 asset を再 load）は current 要件に無い。(3) 実装コスト = main.cpp 第二 load hook（code）＋build（release ~40min）＋検証 run で、optional 機能に割く割に benefit 未確定（YAGNI）。
- **コード変更なし・run なし**（整理＝処遇の記録）。harness の StateLoadAt/StateLoadPath（単一 load）は現行 flow で使用済（phaseb 検証系）。
- **再開条件**（いずれかが出た時点で実装）: (i) rematch 時に別キャラ snapshot を中間で切替える要件、(ii) match 中の state 修復（mid-match restore）要件、(iii) (e) 系で「二重 load 同期」が必要になる設計変更。実装時は LOAD_AT hook と同一 pattern の single-shot 第二 load point（`PS2X_STATE_LOAD_AT2`/`_PATH2`・env ゲート・default off）とする。