# loopback 2seat run での相互早期 CONNECTION_INTERRUPTED（1006）— 両seat とも target 未到達で早期終了

**Date**: 2026-12-15
**Status**: 解消（root cause 確定・current code 健全側・2026-12-15 item 4 調査・archive 候補）。1006 発火＝NetworkInterrupted 通知（750ms パケット非受信・library 既定 timeout=5000/notify_start=750・runner 上書きなし・rc=4 入力 stall 起点・生存可能・受信回復で 1007）。disconnect_timeout=4250＝5000−750 残時間フィールド（timeout 駆動確定・「不確か」解消）。早期終了＝terminal semantics 固有（revert 済 2274040・current code は 1006 で早期終了しない）。相互早期 1006（verify run）＝one-off scenario 固有（target 不一致→orphan＋dev exe＋loopback・LAN/control/revert 非再現・影響限定）。詳細「Root cause 確定」節。

## 症状

ki47_verify run（unified dev ninja exe・vendor 88de615（KI-47 修正含）・`-DevExe`・seat2 target 6600 / seat1 6700・ObsChecksum・loopback・GPU GS・wall 50s）で、**両seat が battle entry 直後から数 session frame で相互に `code=1006 disconnect_timeout=4250`（CONNECTION_INTERRUPTED）を受信し、early 終了**（seat2 frame 6509 / seat1 6518・両者とも target 6600/6700 未到達）。KI-47 修正の clean exit 経路で両seat とも epilogue 到達・exit 0（hang なし）。

## 観測（scratch/ki47_verify_seat{1,2}_err.log）

- 両seat: waitForPeerSync RUNNING（1003）→ `battle entry frame=6501 session established` → rc=4（seat1 ×6 / seat2 ×7・PREDICTION_THRESHOLD）→ `code=1006 disconnect_timeout=4250` → `[online] peer disconnected at frame=N (no reconnect path) - stopping`（KI-47 修正ログ）→ `loop end` → timing summary → exit 0。
- session frame 進行: seat1 save n=18（checksum frames 0-17）/ seat2 save n=9（frames 0-8）→ 数 frame は同期進行後に入力交換停止。
- **checksum 一致**: 両seat session frames 0/1/2 の rdram hash 同一（0x2752a51dcb1a5f75 / 0x84e90f1f161bd3b5 / 0xdfb68704067345f3）→ pairing 正常・開始時 desync なし。
- 対照 run: phaseb_verify / input_refl_verify（release exe・両seat target 6700・修正前コード）は 6700 完走・checksum 200/200・early disconnect なし → 本症状は本 run の scenario（target 不一致 6600/6700＋dev exe＋KI-47 修正後コード）で出現。

## コードパス解析（修正が 1006 を「生成」しないことの根拠）＋revert

- 1006 event は **GGPO library の network 層が発火**（runner コードは生成しない）。KI-47 修正（88de615）は event を**消費**するだけ（flag 設定 → barrier clean exit）。disconnectFlags 経路は未発火（ログ行なし）。barrier/advanceOneFrame のチェックは flag false 時 no-op。
- ⇒ 修正は 1006 を「引き起こさない」。ただし修正は 1006 を**早期終了に変換**する — control が示す生存可能事象（後述）を終わらせる点で regression → **修正は revert 済**（vendor 2274040・source = 994df2d 状態）。

## control 結果（ki47_ctrl・2026-12-15 04:35 JST・決定的対照）

- **release exe 994df2d（修正前）・同一 scenario（seat2 6600 / seat1 6700）**: 両seat に 1006 発生（seat1 は 1004 も受信 = peer close 検知）→ **生存して完走**: seat1 loop end **6700**（rc=4 ×67・checksum 208 行）/ seat2 loop end **6600**（rc=4 ×31・checksum 106 行）・両seat exit 0・wall 57s。
- ⇒ **(1) 1006/1004 は生存可能イベント**（GGPO degraded continuation・rc=4 は intermittent で recovery 完走可能）。修正版の terminal semantics はこの挙動を壊す → revert 判断の根拠。
- ⇒ **(2) control では「相互早期 1006」は再演されず**（1006 は rc=4 storm の後段に発生・完走）。本 KI の異常（entry 直後 ~8-17 frame の相互早期 1006）は **verify run（dev exe・修正版）固有の観測**のまま — 未根因確定。
- **revert run 結果（ki47_revert_run・reverted dev exe〔994df2d 状態・04:38:52 build・修正文字列不在確認済〕・同一 scenario・2026-12-15 04:40 JST）**: **seat1 1006×2＋1004 → 生存完走 6700**（rc=4 ×144 intermittent recovery・checksum 214 行・save n=214・exit 0）/ **seat2 完走 6600**（rc=4 ×1・checksum 100 行・exit 0）・wall 57s。⇒ (a) **dev exe でも pre-fix 挙動 = 生存完走**（control release exe と整合）— verify run の早期終了の唯一の原因は修正の terminal semantics。(b) **KI-47 hang は本 run で再現せず**（intermittent・obs4 one-off のまま）。(c) 早期タイミングの相互 1006（verify run の 6509/6518）は revert run では早期終了として観測されず（1006 は発生するが生存）— verify run 固有の one-off 可能性。根因は未確定だが **影響は限定**（terminal semantics 修正下でのみ顕在化・修正は revert 済）。

## 仮説（未検証・推測と明記）

1. **rc=4 デッドロック → library disconnect 宣言**: 両seat が peer の confirmed input を待ち（frames_behind >= 8）、advance できず input を送れない状態が両側で成立 → library が接続断を宣言。ただし disconnect_timeout=4250（ms なら 4.25 秒）は実測 wall（session ~0.5-1s）と不一致 → timeout 駆動而非定か（単位/意味は library 内部・未確認）。
2. **dev exe build 固有**: 対照（phaseb/input_refl）は release exe。dev exe（LTO OFF・unity build）のタイミング差が prediction threshold / handshake と相互作用の可能性。control run（release exe・修正前）で弁別。
3. **scenario 固有**: target 不一致（6600/6700）＋frame_delay=2 の相互作用。片seat が target 未到達で止まる設計外タイミング。
4. **harness/loopback ネットワーク環境**: firewall preflight は通過済（run 開始）。UDP loopback のソケット状態（直前の無効 run の kill  aftermath）の可能性は低いが未排除。

## 影響

- **KI-47 再現 scenario（seat2 が target 完走 → exit → seat1 orphan）は未再現** — verify run は相互 disconnect scenario になった（修正版は clean exit するが target 未到達）。修正は revert 済のため current code（994df2d 状態）では本 scenario の挙動 = control 準拠の生存完走 or KI-47 hang（intermittent）のいずれか。
- 症状自体は今夜のタスクに非 block（修正は revert 済・current 挙動は pre-fix と同一）。GGPO online 品質（library の disconnect 宣言積極性・dev exe timing 相互作用）の別調査対象。
- 明日の実機テスト（HID・実 session・release exe 994df2d）で本症状が現れる場合の初期調査材料として記録。

## 発生条件絞込＋仮説序列＋LAN 観測計画（2026-12-15 並行調査・読み取りのみ）

### 発生条件の絞込（コード＋control/revert 実測 grounding）

- **1006 発火層 = GGPO library network 層**（runner コードは発火しない）。`ggpoSession_onEvent`（ggpo_session.cpp:227-255）は 1006 を **default case（log のみ）** — current code（revert 後・994df2d 状態＋frame-tagged＋barrier・vendor e6232c6）は **1006 を終了信号として消費しない** → degraded continuation（生存可能）。`advanceOneFrame`（ggpo_session.cpp:581-588）は disconnectFlags を capture するが **未検査**（握りつぶし・pre-fix 挙動維持）。
- **早期終了には terminal semantics（revert 済）が必要**: KI-49 の「相互早期 1006＋早期終了（6509/6518・target 未到達）」は verify run（dev exe＋KI-47 修正 terminal semantics 88de615）でのみ観測。修正は revert 済（2274040）。control（release exe・pre-fix）＋revert run（reverted dev exe）実測: **1006 発生するが生存完走**（seat1 6700・rc=4 ×144/×67/×31 intermittent recovery）。⇒ 早期終了は **terminal semantics 修正固有**；相互早期 1006 自体は terminal semantics 無しでは生存可能。
- **one-off 可能性**: revert run で早期終了は再演されず → verify run の 6509/6518 は one-off 可能性（根因未確定だが影響限定: terminal semantics 修正下でのみ顕在化・修正は revert 済）。
- **current code の挙動予測**: terminal semantics 無し → LAN run で 1006 が発生しても log only → degraded continuation → 完走（control/revert 準拠）。

### 仮説序列（証拠強弱）

1. **[強] rc=4（PREDICTION_THRESHOLD）→ library disconnect 宣言**: control/revert で rc=4 storm の後段に 1006。rc=4 = peer の confirmed input 待ち（frames_behind）。LAN（実ネットワーク・loopback より高 latency）は rc=4 増の可能性。ただし disconnect_timeout=4250 が実測 wall（~0.5-1s）と不一致 → timeout 駆動而非定か（library 内部・未確認）。
2. **[中] scenario/dev exe 固有**: verify run = dev exe（LTO OFF・unity）＋target 不一致（6600/6700）＋frame_delay=2＋loopback。control（release・不一致）・revert（dev・不一致）とも生存 → dev exe 単独では早期終了ではない（terminal semantics 無しでは生存）。target 不一致は scenario 特徴（LAN は 7500/7500 一致 → 本仮説は LAN で未検証）。
3. **[弱] loopback socket 状態**: verify = loopback。LAN = 実ネットワーク（別 socket）。LAN で 1006 が発火するか未検証。
4. **[除外] KI-47 修正 regression**: 修正 code path は 1006 を生成しない（library network 層発火）・修正は revert 済 → 修正 regression では NOT。

### LAN run 観測計画（仮説判定）

LAN run（release exe・7500/7500 一致・frame-tagged＋barrier・実ネットワーク）の seat1/seat2 err log 観測項目:

1. **`[ggpo:event] code=` 列挙**: 1003（RUNNING）/1004（PEER_DISCONNECTED）/1006（CONNECTION_INTERRUPTED）/1007（RESUMED）— 相互早期 1006 は発生するか・どの session frame か。
2. **1006 の生存性**: 1006 後 session は 7500 完走するか（degraded continuation）・早期終了か（terminal semantics 無し → 完走期待・早期終了 → 新機構調査）。
3. **rc=4 頻度**: LAN latency/jitter → rc=4 増？1006 は rc=4 storm の後段か（仮説1 判定）。
4. **disconnect_timeout 値**: 4250 か・異なるか・wall/session frame との関係（仮説1 timeout 駆動判定）。
5. **1006 発生時 checksum rate**: degraded continuation（peer 入力 zero-clear・両 seat 対称）→ rate 1.0 か（対称 zero-clear → 一致期待・divergence → zero-clear 非対称）。
6. **first_divergence**: 前回 LAN（549・divergence 確認準備）との比較。

**判定マトリクス**:
- 1006 不在＋rate 1.0 → KI-49 = verify run 固有 one-off・クローズ（current code 健全）。
- 1006 あり＋生存完走＋rate 1.0 → control/revert 準拠（1006 生存可能・健全）・KI-49 早期終了 = terminal semantics 固有（revert 済）確認。
- 1006 あり＋早期終了 → **想定外**（current code は terminal semantics 無し）→ 新機構（library 内部/disconnectFlags 経路）調査。
- 1006 あり＋divergence（rate <1.0）→ zero-clear 非対称 or session divergence・divergence cluster と連動調査。

## LAN run 観測結果（attempt 6・2026-12-15・追加73 valid LAN run）

LAN run（.104↔.114・release LTCG exe FF456FA4・7500/7500・frame-tagged＋start barrier・実ネットワーク・attempt 6 成立）を §LAN 観測計画 item 1-6 どおり観測:

1. **code= 列挙**: seat2 `code=1006` ×2（line 56/91・battle entry frame 6505 後・rc=4 rollback phase 中・間に `code=1007`＋`peer caught up at frame 6513`）／seat1 1006 なし（1005 frames_ahead=3 ×1 のみ）。**相互早期 1006（verify run の 6509/6518）は再現せず** — LAN の 1006 は seat2 片側・rollback phase 中（早期でない）。
2. **1006 の生存性**: **生存完走** — 両 seat `loop end frames=7500 inBattle=1`・1006 後 recovery（peer caught up）→ degraded continuation（terminal semantics 無し・control/revert 準拠）。
3. **rc=4 頻度**: seat2 で rc=4（PREDICTION_THRESHOLD・`add_local_input failed rc=4`）多数・load n=7（rollback）・1006 は rc=4 phase の後段 → **仮説1（rc=4 → library disconnect 宣言）支持**。
4. **disconnect_timeout**: LAN の 1006 行は **disconnect_timeout フィールドなし**（verify run は `disconnect_timeout=4250`）→ timeout 駆動判定は未確定・LAN 1006 が別サブタイプの可能性。
5. **1006 発生時 checksum rate**: rate ~1.0（seat1 n=996 / seat2 n=1020・missing/crawler 0 件）・entry drift 0（両 seat frame 6505・同一 hash 0xb7e8a4aed5564e3a）→ divergence なし（zero-clear 対称か divergence 非発生）。
6. **判定**: 判定マトリクス「1006 あり＋生存完走＋rate 1.0 → **control/revert 準拠（1006 生存可能・健全）・KI-49 早期終了＝terminal semantics 固有（revert 済 2274040）確認**」。早期終了側面は解消・1006 は current code で生存可能かつ健全。verify run の相互早期 1006 は one-off のまま（根因未確定・影響限定: terminal semantics 修正下でのみ顕在化・current code は 1006 で早期終了しない）。

## Root cause 確定（2026-12-15・item 4 調査・GGPO library ソース grounding）

一次情報: `scratch/ggpo_build_test/src/lib/ggpo/`（参照ソース・GGPO.dll は flycast 系・`third_party/ggpo` バイナリ）。

**1006（CONNECTION_INTERRUPTED）発火機構 = NetworkInterrupted 通知（timeout 駆動・生存可能）**:
- **発火条件**（`network/udp_proto.cpp:227-233`）: UDP endpoint が `_last_recv_time + _disconnect_notify_start < now`（peer パケット非受信 ≥ notify_start ms）で `NetworkInterrupted` 発火 → `backends/p2p.cpp:438-443` が `GGPO_EVENTCODE_CONNECTION_INTERRUPTED`（1006・`include/ggponet.h:153`）に変換。**通知であり切断ではない** — 実際の切断は別段の `Disconnected`（→1004 PEER_DISCONNECTED・`udp_proto.cpp:236-242` → `p2p.cpp:385-386`）が `_last_recv_time + _disconnect_timeout < now`（非受信 ≥ timeout ms）で発火。
- **library 既定・runner 上書きなし**（`backends/p2p.cpp:11-12`）: `DEFAULT_DISCONNECT_TIMEOUT=5000` / `DEFAULT_DISCONNECT_NOTIFY_START=750`。runner は SetDisconnectTimeout/SetDisconnectNotifyStart 非呼び出し（runner_sources grep: 一致なし）→ **既定使用**。→ 1006 トリガー = **750ms パケット非受信**。
- **`disconnect_timeout=4250` 解消**（`udp_proto.cpp:231`）: フィールド = `_disconnect_timeout − _disconnect_notify_start` = **5000 − 750 = 4250**（1004 切断までの残時間・**elapsed ではない**）。仮説1「4250 が実測 wall（~0.5-1s）と不一致→timeout 駆動而非定か」は **解決: timeout 駆動確定**（notify_start=750ms 非受信・4250 は残時間フィールド）。
- **トリガー = 入力交換 stall（仮説1 機構確定）**: rc=4（PREDICTION_THRESHOLD・peer confirmed input 待ち）で両seat が同時に rollback 待ち → 入力送受信停止 → `_last_recv_time` stall（`udp_proto.cpp:343` は受信時更新）→ 750ms → 1006 通知。LAN attempt 6 観測（1006 が rc=4 rollback phase の後段・`code=1007`＋「peer caught up at frame 6513」回復）と整合。
- **生存性/回復**（`udp_proto.cpp:342-347`）: パケット受信再開 → `_disconnect_notify_sent && _current_state==Running` で `NetworkResumed`（→1007 CONNECTION_RESUMED・`p2p.cpp:445-448`）発火・`_disconnect_notify_sent=false`。current code（terminal semantics 無し・1006=default log only・`ggpo_session.cpp:227-255`）→ **degraded continuation（生存）** → 1007 → 完走（LAN 7500 / control 6700 / revert 6700 準拠）。
- **LAN 1006 に disconnect_timeout フィールドなしの理由**: current runner handler（`ggpo_session.cpp:227-255`）は `[ggpo:event] code=<N>` のみ出力（1006 は default:break・**disconnect_timeout フィールドを読まない**）。verify run の `disconnect_timeout=4250` は KI-47 修正 build（88de615・フィールド読み＋出力追加）由来 — **revert（2274040）後不存在** → LAN run（current code）は `code=1006` のみ。ログ形式差 = KI-47 修正の有無で、1006 の別サブタイプではない。

**仮説序列 update**:
- 仮説1 [強] rc=4 → library disconnect 宣言: **機構確定**（rc=4 stall → パケット非受信 → 750ms → NetworkInterrupted/1006 通知・4250=5000−750 残時間）。注: 1006 は通知（final disconnect 宣言ではなく・1004 が 5000ms）—「disconnect 宣言」は正確には「interrupt 通知」。
- 仮説2 [中] scenario/dev exe 固有: 維持（dev exe 単独では早期終了ではない・terminal semantics 無しでは生存・target 不一致は scenario 特徴）。
- 仮説3 [弱] loopback socket: **部分反証** — 実ネットワークでも 1006 発火（LAN seat2 片側・rc=4 phase）→ loopback 固有ではない。ただし相互早期 1006 は LAN 非再現。
- 仮説4 [除外] KI-47 regression: 維持（1006 は library network 層発火・修正は revert 済）。

**KI-49 結論**: 1006 発火の root cause 確定（750ms パケット非受信の NetworkInterrupted 通知・rc=4 入力 stall 起点・生存可能・受信回復で 1007・健全）。**早期終了 = terminal semantics 固有**（KI-47 修正・revert 済 2274040・current code は 1006 で早期終了しない）。**相互早期 1006（verify run 6509/6518）= one-off scenario 固有**（target 不一致 6600/6700 → peer-exit orphan〔KI-47 関連〕＋ frame_delay=2 ＋ dev exe ＋ loopback・session 早期の 750ms stall）— LAN（7500/7500 一致）/control（release・不一致）/revert（dev・不一致）いずれも非再現 → 影響限定（terminal semantics 修正下でのみ顕在化・修正は revert 済）。**current code は健全側**（LAN attempt 6: 1006 生存＋7500 完走＋rate 1.0＋entry drift 0）。specific one-off の早期 stall 駆動（orphan 連鎖）は再現未検証だが current code defect ではない（生存＋早期終了 revert 済）。

## 関連

- KI-20261215-47（peer-exit orphan hang・修正検証中に本症状を発見）/ `docs/ai/decisions/2026-12-15-ki47-peer-disconnect-clean-exit.md`
- logs: `scratch/ki47_verify_seat{1,2}_err.log` / `scratch/ki47_verify_run.log`（wall 50s・両seat exit 0）
- control: `scratch/ki47_ctrl_run.log` / `scratch/ki47_ctrl_seat{1,2}_err.log`（結果追記待ち）
- task file 追加68 に記録。