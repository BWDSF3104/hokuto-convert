# GGPO save callback 断続的 ~900ms gap（save span 内未説明時間）

**Date**: 2026-12-15
**Status**: **解消（原因確定・checksum 修正検証済・SeatLog sibling 修正検証済・2026-12-15 04:00 JST）** — save span 内 per-frame `[ggpo:state-checksum]` cerr 書き込みが slow mode（~880-970ms/frame）の原因と ON/OFF 制御 run で確定。修正 = 行のメモリバッファ化（vendor 0fd7b9a・peer-stats バッファ化 f322610 と同パターン）。**checksum 修正検証 PASS（ki46_verify・exe d041ff9・ON 条件）: save avg 5,313/5,351us に復元（修正前 ON 880,754/915,146us）・checksum 一致 200/200 rate=1.000・wall 49s（修正前 ~4分）**。OS-level 機構（1 行書き込みが ~900ms block）は未特定だが因果＋解消確定。SeatLog sibling: `[ggpo:seat]` per-frame 書き込みも同機構で遅延（input_refl run 317s）→ **バッファ化修正＋検証済（vendor 994df2d・manifest 0c34171344813f85・wall 317s→58s・下記「 SeatLog Sibling」・task file 追加66）**。per-frame cerr 書き込み系 diagnostic は全てバッファ化済（peer-stats / checksum / SeatLog）。

## 経緯

- check run `hidwire_chk`（2026-12-14 23:52-23:56 JST・dev exe・INPUT_LOG=1・dbg OFF・2seat online loopback・target 6700）で `[ggpo:timing] save` avg = **seat1 885,837us / seat2 926,331us**（n=206/200）。一方 saveState avg 2.4ms + checksum avg 2.2ms = 計測済み作業 ~4.6ms → **~880ms が save span 内で未説明**。
- 既存ログ全調査（scratch/*.log）で save avg は **fast cluster ~4-17ms**（多数）と **slow cluster ~890ms-3.2s** に二分。check run は slow cluster。
- R4 code comment（ggpo_session.cpp:180-184）が既に「intermittent ~970ms/frame gap … OS-level wait (memory pressure / descheduling)」を記録し、phase-timing diagnostic（`PS2X_GGPO_PHASE_TIMING` + `PS2X_PHASE_TIMING_AGG_MS`）を構築済み。check run の save avg 885/926ms ≈ R4 gap ~970ms → 同一現象の候補。

## 数値（check run・条件: dev exe・INPUT_LOG=1・dbg OFF・frame_delay=2・loopback・target 6700）

| seat | save avg | saveState avg | checksum avg | step avg | step max | load |
|---|---|---|---|---|---|---|
| seat1 (n=206) | 885,837us | 2,394us | 2,157us | 32,860us | 3,360,340us | 5,733us ×1 |
| seat2 (n=200) | 926,331us | 2,425us | 2,173us | 5,466us | 89,189us | 0 |

save span = tSave0(ggpo_session.cpp:784)→span end(:948)。min 10.6/11.4ms、max 1.36s/2.23s。両 seat 対称的 → run 内では系統的。

## 静的解析（ggpo_session.cpp:776-961 実測）

- save callback 内: tSave0→tSave1(:820) = saveState 分岐（base: full saveState + resetRdramDirtyTracking / delta: saveStateDelta）= 計測 2.4ms。tSave1→tSave2(:834) = `ggpoSessionRdramHash64`（live rdram 32MB）= 計測 2.2ms。
- **tSave2(:834)→span end(:948) の唯一の実文** = `[ggpo:state-checksum]` cerr 行（:841-845・INPUT_LOG=1 で有効・endl flush）。dbg ブロック（:846-947）= **skip**（dbg OFF 確認: `[ggpo:dbg]` 0 行・`PS2X_GGPO_DEBUG` 未設定）。
- ⇒ **~880ms は (i) cerr 書き込み自体、または (ii) span 内の OS descheduling/page fault** のいずれか。
- 呼び出し経路: `cb.save_game_state = &ggpoSession_saveState`（:260）= GGPO C core callback（main thread・GGPO 呼び出し内・span は callback 本体のみ）。
- stderr 収集: `online_seat_launch.ps1:188` → `launch_runner.ps1` `Start-Process -RedirectStandardError $errLog` = **OS ファイルリダイレクト**（パイプドレインではない）。
- peer-stats: `logPeerStats`（:700-744）= 毎フレーム `ggpo_get_network_stats` 計測 + ostringstream 構築・cerr は **buffered**（300 ごと/exit flush・f322610）→ main.cpp:1689 ループから呼ばれ **save span の外**。

## 既存ログ調査（save avg 全パターン・config 非依存が決定的）

- **fast cluster ~4-17ms**: badge_relay 4.2 / ggpo_b114 5.5 / cross 3.9 / nat_* 4.5 / online_* 3.8-8.3 / step2prod・stepc 3.9-4.0 / speedprof_i 4.0 / i83a40* 4.7-5.8 / **item2_ctrlA 3.97・A2 4.65・C 4.74・D 4.45・D2 5.39・D2b 4.56・D2c 6.24・E 4.85** / strata_7・8 6.3（ms）。
- **slow cluster ~890ms-3.2s**: **hidwire_chk 885/926** / **item2_cs2 969・C2 959/1013・E3 948/993・E3b 894/916**（同晩 20:00-20:59）/ ggpo_dbg 1.07s（dbg ON・selfcheck）/ synctest_delta 3.2s / strata_9 2.76s・strata_10 1.0s / rbv_a/b 1.05s / p2p_local2 165-169ms / r2 72-74ms。
- **config 非依存**: ctrlA（fast 3966us）と hidwire_chk（slow 885837us）は **同一 header**（target_frames=6700・frame_delay=2・players=2・loopback 25500/25501・dbg OFF）。C2（slow・target 6600）と D2c（fast・target 6600）も同一。ctrlA n=206/200 = hidwire_chk n=206/200 → **frame 数/target も差分でない**。
- **時間交番（intermittent）**: 同晩に slow/fast 交替 — cs2(20:00 slow)→ctrlA(20:06 fast)→C/D/E/A2(20:26-20:30 fast)→C2(20:36 slow)→D2(20:37 fast)→E3(20:43 slow)→D2b(20:52 fast)→E3b(20:59 slow)→D2c(21:40 fast)→hidwire_chk(23:56 slow)。⇒ **単調蓄積せず断続発生**。
- **HID 配線は差分でない**: slow 群 cs2/C2/E3/E3b（20:00-20:59）は HID 配線**前**（23:51 build 前・`PS2X_ONLINE_LOCAL_INPUT` 未設定）で slow。hidwire_chk seat2（script・readHidDirect 非呼び）も slow → HID 経路は原因でない。

## 仮説（記録・未確定）

1. **OS-level wait / descheduling（R4 code hypothesis）**: 断続的 ~970ms gap = memory pressure / descheduling。phase-timing diagnostic で哪个 phase に落ちるか特定可能（未実行）。
2. **S: ドライブ I/O 競合（候補・未確定）**: `Get-PSDrive S` = DriveType 3（ローカル）・NTFS・ボリューム SUBHDD・free 5.3TB/used 2.6TB。物理ドライブに ST8000DM004-2U9188（Seagate 8TB・SATA/IDE = **機械式 HDD**）→ S: は機械式 HDD と**推測**（未確定）。stderr 書き込み + ゲーム ISO 読込 + background I/O が同一 HDD で競合すると断続的な書き込み遅延が可能。**単純帰属しない**（user 条件「Strata 競合へ単純帰属しない」遵守・環境競合源は未特定）。

## 否定された仮説

- パイプブロッキング（stderr = ファイルリダイレクト）。
- dbg selfcheck（dbg OFF・`[ggpo:dbg]` 0 行）。
- peer-stats per-frame 書き込み（buffered・save span の外）。
- frame 数/target（ctrlA が hidwire_chk と同一 n・同一 target で fast）。
- HID 配線（slow 群は配線前・seat2 script も slow）。
- config 差（header 同一）。

## 残る不明（次 run でのみ確定可能）

1. ~880ms は cerr 書き込み自体か、span 内 OS descheduling/page fault か — phase timing + OBS split で判別可能（未実行）。
2. gap が哪个 phase（addInput/syncInput/seatLog/step/advFrame）に落ちるか — check run は PHASE_TIMING 未設定（`[ggpo:phase]` 0 行）→ phase 内訳未知。
3. 断続発生の trigger（環境競合源）— 既存ログで特定不能。
4. seat1 step max 3.36s / seat2 89ms の非対称 — 未説明（readHidDirect は step span の外）。

## 切り分け計画（既存 env のみ・コード変更なし）

- **Phase timing**: `PS2X_GGPO_PHASE_TIMING=1` + `PS2X_PHASE_TIMING_AGG_MS=2000` → `[ggpo:phase:agg]` が 2 秒 window ごとに addInput_avg/syncInput_avg/seatLog_avg/step_avg/step_max/advFrame_avg/advFrame_max を出力（ggpo_session.cpp:630-688・window 集約 = per-frame 書き込みなし・廉価）。save_avg と advFrame_avg を比較: advFrame≈900ms かつ save≈880ms → save ⊂ advFrame・gap は GGPO core/descheduling。他 phase 優位 → 別原因。
- **OBS split A/B**（ggpo_session.cpp:155-178・既存 gate）: `PS2X_ONLINE_OBS_CHECKSUM=1` のみ（checksum cerr per-frame・peerstats/event log なし）vs `PS2X_ONLINE_OBS_PEERSTATS=1` のみ vs INPUT_LOG master。**OBS_CHECKSUM のみで fast（~6ms）→ checksum 書き込み（cerr）が原因。仍 slow → descheduling**。
- **同条件再現**: release LTCG 同条件 run（target 6700・check run 同 env）= 再現試行。save ~880ms 再現 → release exe で恒常。~6ms → check-run 固有 transient。

## phase timing 最小案（Task 3 具体化・2026-12-15）

**要件（ユーザー）**: per-frame 書き込みで対象を変えず（非侵入）、集約して終端 flush。

**既存機構の評価**:
- **AGG mode（既存・`PS2X_GGPO_PHASE_TIMING=1` + `PS2X_PHASE_TIMING_AGG_MS=<window>`）**: `[ggpo:phase:agg]` を window ごと 1 行（addInput_avg/syncInput_avg/seatLog_avg/step_avg/step_max/advFrame_avg/advFrame_max・ggpo_session.cpp:630-688）。**per-frame 書き込みなし＝要件充足（集約・非侵入）**。
- **ギャップ（終端 flush 欠落）**: agg buffer は `advanceOneFrame` 内 **static local**（:654-657 aggAdd/aggSync/…/aggStart）。`printTimingSummary()`（:1131-1150）は save/saveState/checksum/load/step のみ出力し **agg buffer を flush しない** → run 終端時の未完了 window（< kPhaseAggMs）のデータは **loss**。static local は printTimingSummary から scope 外 → 終端 flush は **member 化 + shutdown/printTimingSummary での flush** が必要（コード変更）。

**最小案（段階・競合を避けて build 後実装）**:
1. **frame レベル（既存・コード不要・即実施可）**: `PS2X_GGPO_PHASE_TIMING=1` + `PS2X_PHASE_TIMING_AGG_MS=2000` で run → window ごとに phase 内訳。終端 flush 未実装でも window ≪ run 時間なら loss は末尾 1 window のみ（許容）。**save_avg（既存 `_saveTiming`）と advFrame_avg（AGG）を比較**: advFrame≈900ms かつ save≈880ms → gap は advFrame 内＝save callback 内と確定。
2. **save 内部切り分け（既存 OBS split・コード不要・即実施可）**: `PS2X_ONLINE_OBS_CHECKSUM=1` のみ（checksum cerr per-frame・peerstats/event log なし）vs `PS2X_ONLINE_OBS_PEERSTATS=1` のみ vs INPUT_LOG master。**OBS_CHECKSUM のみで fast（~6ms）→ checksum cerr 書き込み（S: HDD 競合候補）が原因。仍 slow → OS descheduling**（cerr でない）。
3. **終端 flush（コード変更・build 後・任意）**: agg buffer を member 化（`m_aggAdd` 等）+ `shutdown()`/`printTimingSummary()` で未完了 window を flush → 末尾データ loss 解消。per-frame 書き込みは追加しない（AGG 形式維持）。
4. **save 内 cerr timing（コード変更・build 後・OBS 不十分時のみ）**: `onSaveGameState` で tSave2(834)→cerr 書き込み(841-845)→span end(948) を **別 OpTiming（`_cerrTiming`）で計測**・集約（AGG と同じ window 形式 or printTimingSummary 集計）→ cerr 書き込みコストを直接定量化。**per-frame cerr 書き込みは追加しない**（集約のみ・対象を変えない）。

**切り分け論理（意思決定）**:
- step 1（AGG）で gap が advFrame/save 内と確認 → step 2（OBS split）で cerr か descheduling か切り分け。
- OBS split が決定的なら step 3/4（コード変更）は **不要**（既存 env で十分）。
- OBS split が決定的でない（両方 slow or 両方 fast）なら step 4（save 内 cerr timing）で cerr コストを直接計測。
- **ユーザー条件遵守**: 新 diag/観測は長 run 前に短い ON/OFF 対照 → step 1/2 は既存廉価観測（AGG=window 集約・OBS=gate 分割）で短 run（~3-5 分・target 6700） sufficient。step 3/4 はコード変更（build 後・短 run で検証）。

**対象を変えない原則**: per-frame cerr 書き込みは peer-stats の 0.3 frame/s 落差の実績（f322610 バッファ化で解消）→ **phase timing / cerr timing は集約（window or summary）のみ・per-frame 書き込み禁止**。これにより計測自体が gap を誘発しない（対象を汚さない）。

## 証拠

- check run logs: `scratch/hidwire_chk_seat1_err.log` / `scratch/hidwire_chk_seat2_err.log`（`[ggpo:timing]` サマリー・checksum 行・rollback・peer-stats）。
- 比較 logs: `scratch/item2_ctrlA_seat1_err.log`（fast・同一 target/n）/ `scratch/item2_ctrlD2c_seat1_err.log`（fast 6.2ms）/ `scratch/item2_ctrlC2_seat1_err.log`・`item2_ctrlE3_seat1_err.log`・`item2_ctrlE3b_seat1_err.log`・`item2_cs2_seat1_err.log`（slow・同晩）。
- コード: `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/ggpo_session.cpp:776-961`（onSaveGameState）・`:155-190`（OBS gates）・`:180-184`（R4 hypothesis comment）・`:630-688`（phase timing agg）・`:260`（callback 登録）。`tools/run/online_seat_launch.ps1:188` + `tools/run/launch_runner.ps1`（stderr ファイルリダイレクト）。
- ドライブ: `Get-PSDrive S`（DriveType 3・NTFS・SUBHDD）+ `Get-CimInstance Win32_DiskDrive`（ST8000DM004-2U9188 SATA HDD 候補）。

## 更新（2026-12-15・hidwire_rel release exe 再現）

- **release LTCG exe で再現**: 暗転明け同条件確認 run `hidwire_rel`（release exe・vendor d632b96・manifest e4b00dbb41c8b38a・check run 同条件・target 6700・01:24-01:28 JST）で save avg **seat1 952,978us / seat2 942,522us**（n=200・min 108/103ms・max 2.73/2.62s）= slow 群再現。saveState 2.6ms + checksum 2.2ms → **~945ms 未説明**（check run と同型）。checksum rate=1.0・entry 6501・missing-target 0・exit 0。
- **原因除外の確定**: release 再現により **dev exe 固有 / LTCG 欠如 / HID 配線 / build 種別** を除外（seat2 script も同 slow・HID 配線前 slow 群存在・fast 群は同一 config）。intermittent slow mode は run 構成の安定特性。
- **切り分けは制御 run 推奨**: intermittent（環境依存・fast 群が同晩併存）ゆえ、単発 run では決定的結論出不確。**log on/off 同一環境の制御 run**（INPUT_LOG=1 vs OFF・他同一）で cerr 書込 vs descheduling を切り分けるのが最も明快。phase timing（AGG）は哪个 phase への落地を加える。harness 前提: `online_seat_launch.ps1` へ PhaseTiming/ObsChecksum/ObsPeerstats スイッチ追加（ツール変更・再build 不要）。
- **task 記録**: 追加63（`docs/ai/tasks/2026-12-09-ggpo-online-stage.md`）。

## 確定（2026-12-15・OBS ON/OFF 制御 run ki46_obs1-4）＋修正実装

**原因確定: save span 内の per-frame `[ggpo:state-checksum]` cerr 書き込み（1 行・endl flush）が slow mode の発生源。**

### 制御 run 設計
- 同一 release exe（d632b96・manifest e4b00dbb41c8b38a）＋ hidwire_rel 同条件を維持し、checksum cerr の ON/OFF のみ切替。
- **ON** = `PS2X_ONLINE_OBS_CHECKSUM=1`（save span 内 per-frame checksum cerr・save span 内の唯一の per-frame cerr）。**OFF** = 観測 env なし（checksum ハッシュ計算は同一・cerr 書き込みのみ off）。
- 一定（切替変数でない）: seat1 hid 054C:0DF2 / seat2 script / -PadReadDiag / target 6700 / loopback 25500-25501 / GPU GS / release exe。
- 順列 ON/OFF/ON/OFF（intermittent 特性対策）。harness 新 switches（online_seat_launch.ps1: ObsChecksum/ObsPeerstats/SeatLog/PhaseTiming/PhaseAggMs・commit 80123bc）。
- launcher: `docs/ai/tmp/ki46_obs_control.ps1`（throwaway・4 run 逐次・両seat並列）。解析: `docs/ai/tmp/ki46_control_analyze.py`。

### 結果（ON=slow 2/2・OFF=fast 完走 2/2・4/4 整合）
| run | 条件 | seat1 save avg | seat2 save avg | checksum 一致 | entry | missing | loopend |
|---|---|---|---|---|---|---|---|
| ki46_obs1_on | ON | **880,754us** | **915,146us** | 200/200 rate=1.000 | 6501 | 0 | 6700 inBattle=1 |
| ki46_obs2_off | OFF | **5,248us** | **5,278us** | n/a（行なし・設計どおり） | 6501 | 0 | 6700 inBattle=1 |
| ki46_obs3_on | ON | **958,794us** | **971,289us** | 200/200 rate=1.000 | 6501 | 0 | 6700 inBattle=1 |
| ki46_obs4_off | OFF | （hang・下記） | **4,458us** | n/a | 6501 | 0 | seat2 6700 inBattle=1 / seat1 異常終了 |

- **ON = 880-971ms/save（slow 群・hidwire_rel 952,978/942,522us と同値）。OFF = 4.5-5.3ms/save（fast 群）。**
- saveState（2.3-2.8ms）＋ checksum ハッシュ計算（2.2-2.6ms・ggpo_session.cpp:826 は無条件計算）は**両条件で同一** → 差分は per-frame cerr 書き込みのみ。
- ON 両 run で checksum 一致 200/200 rate=1.000 → 書き込み遅延は同期に影響しない（観測の遅延のみ）。
- **run 4 seat1 hang** = peer 終了 orphan: seat2 が 6700 到達後に先に exit → seat1 は rc=4（GGPO_ERRORCODE_PREDICTION_THRESHOLD）storm → `code=1006`（CONNECTION_INTERRUPTED）→ epilogue 到達せず stall（CPU ~8%・ログ 1:58:53 以降なし・launch_runner 10 分 bound で auto-kill）。**KI-46 とは別問題** → KI-20261215-47 として記録。OFF（fast）run で seat がわずかに前后して発生（run 2 OFF は mild rc=4 で完走・run 4 は severe で orphan）。slow（ON）run（obs1/obs3）は両seat同期で完走。

### 修正（実装済・vendor 0fd7b9a・検証待ち）
- `[ggpo:state-checksum]` 行をメモリバッファ化（peer-stats バッファ化 f322610 と同パターン）: `m_checksumBuf` に蓄積 → run 終端一斉 flush（デストラクタ `~Ps2GgpoSession` ＋ online-loop end `ggpo.flushChecksumLog()`・main.cpp）＋ kill-safety valve（256 append ごと）。
- 行形式不変 → item1_input_check.py 互換。観測のみ・デフォルト off（OBS_CHECKSUM/INPUT_LOG 未設定時 checksum 行なし・behavior 不変）。
- stub fallback（!PS2X_GGPO_AVAILABLE）に `flushChecksumLog() {}` 追加。
- **検証（post-build・未実施）**: 新 exe で ON 条件 run → save avg が OFF 水準（~5ms）に戻り＋checksum 行が終端 flush で出力され両seat一致することを確認。

### 機構の補足（ causally 確定・OS-level 機構は未特定）
- 制御 run は「この 1 行書き込み = slow mode」を因果確定する。ただし**なぜ 1 行（~60 bytes）の write が ~900ms block するのかの OS-level 機構は未特定**（候補: 競合 HDD 上での write syscall blocking / AV リアルタイムスキャン / ファイルシステム mini-filter）。S: ドライブ（机械式 HDD 候補・KI-46 仮説 2）は ON/OFF で同一のため「単純な HDD 競合」では説明不能 → 書き込み経路固有。バッファ化は underlying 機構によらず save span から per-frame 書き込み除去因此 effective。機構の深掘りは任意（fix で実害は解消）。

## SeatLog Sibling（[ggpo:seat] per-frame 書き込み・同機構・follow-up）

- **観測（input_refl run・2026-12-15 02:59-03:05 JST・新 exe d041ff9）**: `-SeatLog`（PS2X_GGPO_SEAT_LOG=1）有効の 2seat online run で wall **317s**（save/step は fast・save avg 4.4ms）。遅延原因 = `[ggpo:seat]` 行の **per-frame unbuffered cerr 書き込み（~1.3s/frame・seat2 199 行）**。
- **機構 = KI-46 と同一**: per-frame cerr 書き込み（redirected log file・endl flush）が ~900ms-1.3s block。KI-46 修正（0fd7b9a）は `[ggpo:state-checksum]` のみバッファ化・`[ggpo:seat]`（ggpo_session.cpp:608-618・advanceOneFrame 内・save span 外）は未対応。
- **含意**: per-frame cerr 書き込み遅延は save span 固有ではなく**一般的な per-frame 書き込み問題**（[ggpo:seat] は advanceOneFrame 内＝save span 外でも ~1.3s/frame）。→ per-frame cerr 書き込み系 diagnostic はすべてバッファ化すべき（peer-stats f322610 / checksum 0fd7b9a と同 pattern）。
- **修正（実装＋検証済・vendor 994df2d・manifest 0c34171344813f85・ユーザー指示 2026-12-15 03:14 JST）**: `[ggpo:seat]` 行を `m_seatLogBuf` 蓄積＋run 終端一斉 flush（デストラクタ＋online-loop end `flushSeatLog()`・main.cpp）＋ kill-safety valve 256 append ごと（checksum 修正 0fd7b9a と同一 pattern・ggpo_session.cpp advanceOneFrame＋ggpo_session.h＋stub）。行形式不変（item1_input_check 互換）・観測のみ・デフォルト off（SeatLog 未設定時 behavior 不変・本番影響なし）。
- **検証 PASS（input_refl_verify・2026-12-15 04:00 JST・release exe 994df2d・baseline 317s と同一条件: 両seat script＋InputLog＋SeatLog・target 6700）**: **wall 317s → 58s（fast 復元・~5.5x）**＋入力反映結果完全維持（**wrong_queue=0・verdict=OK ×4**・checksum **rate=1.0 200/200**・[ggpo:seat] **199 行 形式不変** item1 解釈可）・entry 6501/loopend 6700/exit 0・rollback total=1（run 毎変動・正常）。→ **KI-46 SeatLog Sibling 解消**。詳細 task file 追加66。

## 備考

- task 記録: `docs/ai/tasks/2026-12-09-ggpo-online-stage.md` 追加61（save 内訳分析節）。
- 非 block: run は完走し checksum 一致（rate=1.0）・entry frame 一致（6501/6501）→  tonight の plumbing/ON 対照検証は PASS のまま。slow cluster は性能問題として別追跡。