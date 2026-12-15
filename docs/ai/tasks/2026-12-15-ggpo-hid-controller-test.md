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

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除 — **未実施**（判断待ち2件残・タスクは完全クローズではない。フォローのユーザー判断後に削除）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv` — 該当なし（本検証で新規 known-issue 追加なし）
- [ ] `backlog.md` の完了項目を削除 — 該当なし
