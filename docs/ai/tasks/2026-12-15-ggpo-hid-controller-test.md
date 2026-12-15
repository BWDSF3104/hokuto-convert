# 実機コントローラ GGPO 対戦テスト（実機 HID × 2seat online loopback）

**Status**: 検証完了（判断待ち2件）
**Date**: 2026-12-15
**Next Action**: 判断待ち: (1) 決定論19フレーム過渡乖離（frames 8229-8247・8248再収束）の帰属—rollback/barrier recovery artifact or real gap（深計測要） (2) 「試合終了後自動停止CPU戦」観察—online runner は scene/match/CPU 遷移を日志しない・logs から確認不能。フォロー調査はユーザー判断。

## 意図 / 背景

ユーザー依頼（2026-12-15・ユーザー承認済み）: 実機コントローラ（DualSense Edge）入力の GGPO オンライン対戦での検証。ローカル単体ボタン確認ではなく **2seat 対戦での実機 HID 入力が本命**。確認項目: (1) 実機入力が対戦へ正しく反映 (2) 入力遅延・取りこぼしなし (3) 決定論（checksum 一致・drift 0）維持 (4) キャラ選択→battle entry 到達。ユーザーは実機操作（ウィンドウ看到了起動・操作タイミング指示）。

2026-12-14 追加の実機コントローラ入力経路（`PS2X_ONLINE_LOCAL_INPUT=hid`・`online_seat_launch.ps1` `-LocalInput hid` / `-PadVidPid`）の検証。

## 調査結果 / 変更内容

### 構成（2026-12-15 21:18 JST 起動）

- **トポロジ**: .104 ローカル loopback 2seat（127.0.0.1・seat1↔seat2 peer）。両 seat 同一機＝速度非対称なし（rc=4 速度起因 risk 低）。
- **seat1 = 実機 HID**: `-LocalInput hid -PadVidPid 054C:0DF2`（DualSense Edge）。`PS2X_ONLINE_LOCAL_INPUT=hid` → `onlineLocalButtons` 実機 HID 分岐（優先順位 script > nav > HID > released・seat1→port0/P1・main.cpp:713-779）。`-PadReadDiag`（`[padread]` 変化行 cap128/run）。
- **seat2 = script**: `-LocalInput script`（synthetic 側・pad デバイスを open しない・P2 受動）。
- **観測**: `-ObsChecksum` 両 seat（`PS2X_ONLINE_OBS_CHECKSUM=1` → per-frame `[ggpo:state-checksum]` rdram ハッシュ・決定論比較用。production では skip 15us → 診断時 ~3ms 汚染は既知・ timing 判定は本 run で行わない）。
- **Target**: TargetFrames=15000（battle entry ~6501・session 窓 6501-15000 = 8499 frame）。
- **実行ファイル**: 判定 exe bbcc266（`scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe`・60,067,328 B @ 2026-12-15 16:22・checksum 遅延化 build）。release-exe gate PASS。
- **ランチャ**: `tools/run/online_seat_launch.ps1` 直接起動（per-seat env 差が必要＝orchestrator ではなく seat wrapper 直接・runbook 正則）。firewall preflight OK（25500/25501・`GGPO Runner UDP 25500-25501 Inbound`）。
- **投入**: `background_process start` ×2（seat1 bgp_279a3cc5… pid 16848 / seat2 bgp_279a3cf0… pid 9716）。ウィンドウ表示確認（raylib・seat1=(0,0) seat2=(660,0)・MainWindowTitle "PS2-Recomp | SLPM_666.60"・Get-Process 実測）。

### 確認項目 結果

**(1) 実機入力反映: PASS**
- ユーザー確認: 「コントローラ操作自体は反映されていた」。
- ログ証拠（seat1 out）: `[pad-hid] status=select port=0 vidpid=054C:0DF2 name="DualSense Edge Wireless Controller" source=env-vidpid` ＋ `[pad-hid] status=init initialized=1 controllers=1` → 実機選択・読み取り。
- `[padread]` port=0 btns 変化（nav START 以外）: `pressed=0x20`(btns=0xffdf・~13 フレーム継続) / `pressed=0x80`(btns=0xff7f・~16 フレーム継続) / `pressed=0x30`(btns=0xffcf) → ユーザー HID 押下が game へ注入（source=injected）。

**(2) 入力遅延・取りこぼし: 取りこぼし証拠なし・遅延は単独未計測**
- padread が継続押下を表示（0x20/0x80 複数フレーム維持）→ 取りこぼしなし（押下が登録された）。
- 遅延は単独未計測（GGPO 固有 frame_delay=2 ~2 フレーム遅延・本 run で別途計測なし）。
- 終端の同期攪乱（step stall 1.69-1.85s・rc=4 barrier・peer caught up 回復）は入力取りこぼしではなく同期イベント（(3) 参照）。

**(3) 決定論: 一致 99.78%（8481/8500）・19 フレーム過渡乖離・再収束 — clean drift 0 ではない**
- 比較（`docs/ai/tmp/item2_checksum_compare.py`・seat1 vs seat2 `[ggpo:state-checksum]`）: common=8500・MATCH=8481・MISMATCH=19・rate=0.9978。
- 乖離は frames 8229-8247（session 相対・global 14730-14748）に集中。**frame 8248 で再収束**（0x986a26e1… seat1==seat2）・frames 8248-8499（252 フレーム）全一致。
- seat2 は frame 8229 に 2 エントリ（0x28db0730… → 0x9800f76b…・rollback 再実行痕）・seat1 は 1 エントリ（0xae00eddb…）。
- 終端同期イベントと時期的一致（seat1 err）: `code=1005 frames_ahead=3`(TIMESYNC・line 8242) → `add_local_input failed rc=4`(prediction barrier・8243) → `peer caught up at frame 14762`(recovery・8244)。
- Timing: seat1 **load n=0**（rollback ゼロ）/ seat2 **load n=17**（rollback 17 回）。step max seat1 1.69s / seat2 1.85s（stall outlier）。
- **解釈**: 終端の rollback/barrier recovery 中の過渡乖離窓。実機（予測不能）入力 → seat2(script) が seat1 入力の prediction error → rollback（17 回）。per-frame ObsChecksum が乖離窓の一時的非収束 state を捕捉。8248 再収束（252 フレーム clean）＝ state 整合回復 — **恒久 desync ではない**（run 完走・inBattle=1）。
- **caveat**: frame レベルの正確な機構（rollback 再実行のログ順序 vs 解決窓中の frame counter 整合）は ObsChecksum のみログ（per-frame rollback 詳細なし）では完全確定不能。
- **判定**: 決定論は収束状態の意味では維持（恒久 desync なし・run 完走・再収束）。ただし clean「drift 0」ではない（19 フレーム過渡窓）。v2（対称 released 入力・rollback なし・clean drift 0）との差は実機入力→rollback の存在。

**(4) キャラ選択→battle entry: PASS**
- 両 seat `[online] battle entry frame=6501 session established` ＋ `waitForPeerSync: peer synchronized (RUNNING)`。
- 標準 nav（`PS2X_ONLINE_NAV=1500:75|2500:75|3500:75|4500:75|5500:75` START 連打）→ charselect → battle entry 6501 到達確認。
- 注: キャラ選択は auto-nav 駆動（人間操作は session 開始後・runbook 最小構成）。キャラ選択そのものの人間操作は「Phase B 再設計後の次段階」（未実装）。

### Run 完走 ＋「自動停止」観察

- **完走**: 両 seat `[online] loop end frames=15000 inBattle=1` ＋ complete timing summary（save/saveState/checksum/load/step）・crash/DebugBreak なし。exe exit 0 は正常終端パス（`_Exit(0)`）から推定・wrapper stdout は untracked（background process 終了済み）で wrapper 報告 exit code は取得不能。
- **Timing summary**: seat1 save n=8500 avg 5126us / saveState avg 2102us / checksum avg 2971us（ObsChecksum 強制）・load n=0 / step n=8499 avg 7790us max 1.69s。seat2 save n=8517 / load n=17 / step max 1.85s。
- **「試合終了後の自動停止 CPU 戦」（ユーザー観察）**:
  - 「自動停止」= **target frame 到達（15000）の正常終端**（loop end）。予期しない crash/hang ではない。
  - 「CPU 戦」= **logs から確認不能**。online runner は scene/match/KO/result/rematch/CPU 遷移を日志しない（grep 証拠: battle entry ＋ loop end inBattle のみ）。inBattle=1 at loop end（runner 追跡では scene=battle 維持）。
  - 可能性: (a) 試合が画面上で KO 終了したが scene は battle のまま（結果画面が scene=2 内） (b) 受動 P2（script・ほぼ動かない）を「CPU 戦」と観察 (c) 試合後遷移が未ログ。**判定不可**（ログ不足）。
  - 試合後挙動の明確化が必要なら: scene/match/CPU 遷移ログ追加の別調査（ユーザー判断）。

### 同期イベント概要（seat1 err・healthy）

- ハンドシェイク: `code=1000`(CONNECTED) → `1001 progress=1/5..4/5`(SYNCHRONIZING) → `1002`(SYNCHRONIZED) → `1003`(RUNNING・peer synchronized) — 正常。
- 過渡: `code=1006`(INTERRUPTED) → `1007`(RESUMED) 初期（lines 36-37・session 直後・回復）。
- `code=1005 frames_ahead=3`(TIMESYNC) ×3（lines 294/551/8242・prediction advance 指標・bounded）。
- 終端: `rc=4`(barrier・8243) → `peer caught up at frame 14762`(recovery・8244) — 回復（break ではない）。
- `code=1004`(DISCONNECTED) 不在 → 恒久切断なし。

### 変更内容

- **なし（計測のみ）**。ソースコード変更なし。既存 exe ＋ tools（`online_seat_launch.ps1`・`item2_checksum_compare.py`）使用。
- 新規タスクファイル（本 file）＋ current-task.tsv 行（task_manager add）。

## Verification

- **ログ**: `scratch/ggpo_hid_seat1_{out,err}.log` / `scratch/ggpo_hid_seat2_{out,err}.log`（seat1 err 8558 行）。
- **決定論比較**: `python docs/ai/tmp/item2_checksum_compare.py scratch/ggpo_hid_seat1_err.log scratch/ggpo_hid_seat2_err.log` → seats [1,2]・frame counts {1:8500, 2:8500}・common=8500・MATCH=8481 MISMATCH=19 rate=0.9978・mismatch frames 8229-8247（8248 再収束）。
- **HID 証拠**: seat1 out `[pad-hid] status=select vidpid=054C:0DF2` ＋ `[padread]` pressed=0x20/0x80/0x30（port=0）。
- **完走証拠**: 両 seat `[online] loop end frames=15000 inBattle=1` ＋ timing summary。
- **ドキュメント整合チェック**: `python tools/analysis/agents_pointer_check.py` → **checked=42・archive_bound_refs=0・result=OK**（PASS）。
- **変更前現状態保全**: HEAD 7bb9c78（tracked clean・untracked artifacts のみ）。本 commit ＝ 新規タスクファイル＋current-task.tsv（対象ファイル明示ステージ・ソース変更なし）。

## 判断待ち（フォロー・ユーザー判断）

1. **決定論 19 フレーム過渡乖離の帰属**: rollback/barrier recovery artifact（期待どおり・再収束）か real gap（深計測要）。**推奨: rollback recovery の過渡窓として許容**（理由: 8248 再収束・252 フレーム clean・run 完走・恒久 desync なし・実機入力→rollback と整合）。clean drift-0 を実機入力でハード要件とするなら、終端 step stall（1.7-1.85s）を root trigger として調査（深計測要・ObsChecksum のみログでは限界）。
2. **「試合終了後自動停止 CPU 戦」のフォロー**: 「自動停止」は正常終端（15000 到達）。「CPU 戦」は logs から確認不能（online runner は scene/match/CPU 非ログ）。**推奨: 機能的問題がなければフォロー不要**（理由: run は clean 完走・自動停止は target 到達）。試合後挙動の明確化が必要なら scene/match ログ追加の別調査（ユーザー判断）。

## フォロー調査（2026-12-16・ユーザー item2: 原因と外部接続時の影響・周期 checksum 要否）

### 原因分析（ログ証拠・コード読解）

**(a) 決定論 19 フレーム過渡乖離（frames 8229-8247・8248 再収束）= 終端 rollback/barrier recovery 窓（artifact 帰属・推奨）**

証拠チェーン（scratch/ggpo_hid_seat{1,2}_{out,err}.log・コード照合）:
- seat2 `load n=17`（rollback 17 回・load avg 12.3ms）・frame 8229 に checksum エントリ 2 件（0x28db0730→0x9800f76b＝再実行痕）。seat1 `load n=0`。
- 乖離窓と同時期の同期イベント: seat1 `code=1005 frames_ahead=3`(TIMESYNC・ggponet.h:152) → `add_local_input failed rc=4`(=GGPO_ERRORCODE_PREDICTION_THRESHOLD・ggponet.h:99・peer lag 超過で入力拒否) → `[online] peer caught up at frame 14762`（barrier 回復・main.cpp:1959-1991 peer-wait ループ）。seat2 は `code=1006`(CONNECTION_INTERRUPTED)→rc=4×2→`code=1007`(RESUMED)→`peer caught up at frame 14752`。
- 機構: seat1=実機 HID（予測不能入力）→ seat2(script) が prediction error → rollback 再実行 → 再実行窓の predicted state が ObsChecksum に捕捉 → 実入力が確定し 8248 で再収束（252 フレーム clean・inBattle=1 完走）。**恒久 desync ではない**（GGPO の設計どおりの予測誤り→rollback 経路）。
- 乖離窓と重複する別観察: 両 seat で vblank 14738-14742 に `missing-target` graceful-return（target=0x214820・IndirectCall JALR source=0x280df8・ra=0x280e00・各 5 vblank・両 seat 同一 vblank）。**0x214820 の先頭語 = 0x03e00008（`jr $ra` return stub）**＝graceful-return（EeScheduler.cpp:732-750・ra!=pc で ra 返回）は `jr $ra` と実行結果同一（non-fatal・登録不要系統＝jumpin-autoop-resume の graceful stub 12 種と同形状・**新規住所**・候補状態表未登録）。両 seat で同一 vblank・同一動作＝決定論的・乖離の cause ではないが、**試合終了/結果演出系のコードパス到達**を示唆（(c) の観察と整合）。
- 限界: frame レベルの厳密な順序（rollback 再実行ログ vs barrier 窓の frame counter 整合）は ObsChecksum のみでは完全確定不能（従来どおり）。**real gap を完全に排除するには深計測（per-frame rollback 詳細ログ・調査用 build）が必要** — 現証拠は artifact 帰属を支持（再収束・完走・座組が prediction error と整合）。

**(b) step stall（seat1 max 1.69s / seat2 1.85s・単一 step 呼び出し）= 未確定（候補特定済み・切り分け未実施）**

- 候補: (i) barrier 窓時の再実行バースト（load avg 12.3ms×17＝合計 209ms のみ＝単独では 1.7s 説明不能）(ii) guest 側スピン/待機（missing-target graceful 窓 14738-14742 と重複か）(iii) host 側スケジューリング（2 runner 並行・ObsChecksum バッファ flush・GS DLL）(iv) rc=4 barrier の peer-wait は step 外（advanceOneFrame が add_local_input で false を返すため step 計測に入らない・main.cpp:572/ggpo_session.cpp）＝barrier 待ちは step max の cause ではない。
- **判定不能**（per-frame step タイムスタンプ日志なし・ObsChecksum run では timing 判定不适用）。深計測（調査用 build・per-frame step window ログ）が必要。実害は終端 1 回の stall（run 完走・inBattle 維持）＝外部接続時の頻度増リスクの記録のみ（(d) 参照）。

**(c) 試合終了後の自動停止 = 正常終端（target 15000 到達）、「CPU 戦」は logs から確認不能**

- `[online] loop end frames=15000 inBattle=1`（両 seat）＝予期しない crash/hang ではない。
- scene 追跡: `readScene` で battle(end scene!=2) 検出がある（main.cpp:2026-2029 `[online] battle end` 行）が**未出力** → run 全体で scene=2(battle) 維持。試合終了（KO/結果画面）が scene=2 内で起きたか、match/KO 状態自体を runner が日志していないため区別不能。
- (a) の missing-target 窓（14738-14742）は試合終了系コードパスの到達を示唆するが、scene/match 遷移の証拠はログ不在。**「CPU 戦」観察の原因は特定不能**（試合後遷移が scene 内に収まるか、passive P2(script) が見た存在か、結果画面内での自動 battle 再開か）。明確化には scene/match/KO 遷移ログ追加の別調査要（ユーザー判断・item2 スコープ外）。

**(d) 外部接続時の影響**

- **(a) 過渡乖離窓**: RTT 増（LAN ~1-5ms → 外部 ~30-100ms）で prediction error/rollback/barrier イベント増加 → 同種窓の**頻度増**は想定内（GGPO 設計動作）。リスクは「恒久 desync（save/restore 欠陥・非決定論）が過渡窓に紛れて検出されない」点 — **本番モードは desync 検出ゼロ**（A1・rollback-req task: checksum consumer=synctest のみ・production は hash skip）。→ 周期 checksum（後述）が唯一の backstop 候補。
- **(b) step stall**: 外部回線では barrier（rc=4 peer-wait・45ms sleep・60s timeout）の頻度/長さが増える（runbook 既知挙動「rc=4 は wall time と drift に比例して増える」）。step stall 単独の root cause 未確定のため、A3（rollback depth×step バースト測定）＋ノートPC 2x 割り引きでの平滑性評価が必須（perf-investigation item4 と接続）。
- **(c) 自動停止**: 影響なし（正常終端）。

### 周期 checksum 照合 N=10 の要否（推奨あり・実装はユーザー判断）

**結論: 要（外部接続テストの backstop として）— ただし実装時期は性能改善（P1/P2）の検証後・コストは高速 hash または間隔調整でHeadroom 保護を推奨。実装と既定挙動変更は測定結果を見てから（A1 既存条件・ユーザー判断）。**

理由:
1. **検出能力の欠如が実害化しうる**: 本番 production は desync 検出ゼロ（A1 証拠: ggpo_session.cpp:877-881 needChecksum=synctest/debug/OBS・GGPO コアは normal mode で checksum 読取らない・sync.cpp:211 保存のみ）。過渡乖離が恒久 desync に転じた/run 中に変化したことを検出する手段が一切ない（画面ズレ/stall としてのみ顕在化・observation 頼み）。外部接続（RTT 増・rollback 増・NAT 越え）では窓の頻度が増し、検出手段の欠如リスクが最大になる。
2. **N=10 のコストは性能目標と競合する**: FNV-1a 32MB hash ~2.7ms ÷10 = 平均 0.27ms/frame ≈ steady 9.6ms の 2.8%。ノートPC 60fps には .104 CPU 側 ~1.3ms（14%）削減が必要で、0.27ms は削減予算の ~20% を食う。**代替**: (i) hash を SIMD/CRC ベースに高速化（~5-10x → N=10 で平均 0.03-0.05ms/frame・推奨）または (ii) N=20-30（0.09-0.14ms・検出遅延 333-500ms・GGPO_MAX_PREDICTION_FRAMES=8 を大きく超過するが伝播限定には有効）または (iii) Layer 1 のみ（in-process rollback 収束検証・wire 不要・クロスシート検出は log 比較）。
3. **Layer 設計は A1 既存**: Layer 1（rollback 収束・in-process）+ Layer 2（cross-seat・wire 拡張 or buffered log 比較）。wire 送信はプロトコル拡張（§8.2 未実装）→ 当面は **buffered fingerprint log の周期版（OBS_CHECKSUM-style・KI-46 バッファ化パターン）でオフライン比較**が最小実装。
4. **順序**: 性能改善（P1/P2）の検証 PASS が先（ユーザー順序・online 性能最優先）。周期 checksum は P1/P2 検証後に実装判断（コスト測定結果＝A/B: checksum OFF vs N=5/10/20/30/60・A1 測定計画参照を踏まえて）。**外部接続テスト自体は周期 checksum なしでも実施可能**（runbook 証拠行＋ObsChecksum 診断 run で事后面白可能）— 要否の判断は「テスト時」ではなく「本番運用時の恒久 backstop」として行う。

### item2 完了条件への反映

- 原因分析: (a) artifact 帰属（証拠 chaining・完了）(b) 未確定（候補特定・深計測条件付き）(c) 正常終端確認＋「CPU 戦」/logs 不在（判定不能・別調査条件付き）— **確認できた範囲は記録済み・未確定点は明確化済み**。
- 外部接続時の影響: 記録済み（上 (d)）。
- 周期 checksum N=10 要否: **推奨「要（性能検証後・高速 hash 併用）」** を記録（上）。実装はユーザー判断待ち。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除 — **未実施**（判断待ち2件残・タスクは完全クローズではない。フォローのユーザー判断後に削除）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv` — 該当なし（本検証で新規 known-issue 追加なし）
- [ ] `backlog.md` の完了項目を削除 — 該当なし
