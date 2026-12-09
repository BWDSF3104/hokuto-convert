# KI-20261209-42: delta dirty-marking coverage gap（boot window vblank ~50-100）— writer 未特定

**Status**: 未解決・non-blocker（GGPO session 窓＝battle 開始以降には影響しないことを DELTA battle-window 検証で確認できれば限定）
**発見**: 2026-12-09・§14.1-E base chain 統合（task `docs/ai/tasks/2026-12-09-ggpo-online-stage.md` 3.1.2）の synctest 検証中
**重大度**: medium（delta save を boot window を跨いで使う経路で rollback 破損。GGPO session は対戦開始開始のため実運用影響なし（battle 窓クリーンなら）。synctest-from-boot のチェーン検証を block）

## 症状

- **DELTA 完全性（plain run・GGPO 非関与）**: `PS2X_DETERMINISM_TEST=DELTA TARGET_VBLANK=100`（B=50→N=100・iter 10）で **verdict=FAIL・divergent_pages=74・extent 0x8d2000-0x91c000・complete=0**（`scratch/bisect_delta_gap3.log`）。一方 target=40（B=20・dirty=0）/ 50（B=25・dirty=0）/ 150（B=75・9 dirty）/ 300（B=150・344 dirty・first_incomplete=200 だが repair 済み）/ 600（B=300・370 dirty）は **PASS** → gap は **vblank ~50-100 に限定**（boot 初期化 window）。
- **GGPO synctest（chain 検証）**: `onSaveGameState` の save-time self-check（base copy ⊕ delta pages ≟ live rdram hash）が **frame 1 で match=0**（recon 0x91f2… ≠ live 0x3607…・missed pages 924-961+ @0x39c000-0x3c1000+・`scratch/bisect_dbg4.log`）。chain load（base + delta）も recon≠saved → synctest は frame 2 で乖離（checksum mismatch → DebugBreak）。**marking gap が原因**（GGPO 側コードのバグではない：DELTA driver の完全性 check も同 window で fail）。

## 試した修正（candidate・未解決）

1. **CD.cpp:313**（CD unresolved-read zero-fill の rdram memset・unmarked だった）に `ps2MarkRdramDirty` 追加 → **50-100 の divergent extent は解消せず**（`scratch/bisect_delta_gap4.log`・同 74 pages）。修正自体は正当（host 直接書き込みの marking 欠落）として残置。
2. **initializeEeKernelState**（ps2_runtime.cpp:3922/3927-3928/3941・syscall mirror / probe の rdram 直接書き・unmarked）に marking 追加 → mirror 領域（<0x80000・page 17/18 相当）はカバー。50-100 の extent には寄与せず。
3. **SIF.cpp `writeEeRange`**（SIF IOP-to-EE DMA の rdram 直接バイト書き・`ps2TraceGuestRangeWrite` はあるが marking 欠落）に `ps2MarkRdramDirty` 追加（`getMemPtr` で rdram offset 解決＋room クランプ・2026-12-09・job `ki42_sif_fix_delta`・`docs/ai/tmp/ki42_sif_fix_delta_test.ps1`）→ **50-100 の divergent extent は解消せず**（divergent_pages=74 @ 0x8d2000-0x91c000・complete=0・修正前と同一・`scratch/ki42_sif_fix_delta.log`）。SIF DMA は boot window でこの extent に書き込まない（または未発火）→ boot window gap の加害者ではない。修正自体は正当（host 直接書き込みの marking 欠落・CD.cpp:313 と同じく残置）。writer は未特定のまま・下一步は guard-page VEH capture。

## 未解明

- **writer 未特定**: extent 0x8d2000-0x91c000（74 pages・~296KB 連続）と 0x39c000-0x3c1000+（synctest run・structured/pointer data）の both が「変化したのに unmarked」。既査の host 書き込み path（Ps2FastWrite*・writeN/storeScalar・libc stubs・rpcCopy/ZeroToRdram・writeGuest/zeroGuest・scratchpad DMA・serviceIpuDma・scheduler writeGuestU32/vsyncTick・guestCalloc/Realloc・fioRead・CD zero-fill・kernel-state mirror）は全て marking 済みまたは boot 前（baseline 内）。guest fast path も marking 済み。**guard-page VEH capture 未実施**（writer 同定の下一步）。
- **race 假説は限定的**: 非同期 thread の rdram 書き込みは全査した範囲で marking 済み path のみ（GS/audio thread は rdram 非参照）。

## 影響とスコープ判断

- **GGPO session（対戦開始〜終了・§12.8）**: session base は対戦開始時 capture。boot window の gap は session 外。**battle 窓の marking 完全性は未検証・かつ DELTA 検証は block**（訂正 2026-12-09: autoop2 の 3000-6000 window は attract phase のみ — auto-op の enum サンプリングは r013StallDump/r013FastForwardQuiet 有効時のみ実行（ps2_runtime.cpp:4777）で autoop2 では auto-op 不活性だった。更新 2026-12-09 20:13 JST: auto-op 有効（`PS2X_R013_STALL_DUMP=1`）での再実行 `delta_battle_autoop3` も scene enum=0,0,0,0（attract のみ）→ 切り分け run `delta_realtime_scenario`（新規 exe・realtime・同一 scenario 入力・r013 target 6000・exit:0）は **enum=2,2,2,2（battle 到達）** で完走 → **DELTA mode（PS2X_DETERMINISM_TEST=DELTA＋PS2X_SCHED_DETERMINISTIC=1）での scene 非進行は deterministic 経路固有の制限と確定（新規 exe の回帰ではない）** → DELTA run では battle 窓に到達せず marking 完全性を DELTA 経路では検証不能）。検証経路は **3.1.4 session peer 付き実測**（desync 不在確認・desync 検出 §7.6 がバックストップ）へ変更。autoop2/autoop3 は attract window として PASS（divergent=0・delta_avg 1154.73µs ≤ 1667・`scratch/delta_battle_autoop2_run.log`）。delta gate は default OFF 維持（M4 ルール `docs/ai/rules/runner-job-mistake-prevention.md`）。残留 caveat: 対戦後半（vblank 6000 以降）は未検証。
- **synctest-from-boot**: chain 検証は ~frame 2 以降 block（KI として記録）。chain の end-to-end 検証は battle 開始後の session/DELTA 系で代替（battle 窓 PASS で充足）。

## Notes

- 検証 script/log: `scratch/bisect_delta_{gap,gap2,gap3,gap4,early,boot}.log`・`scratch/bisect_dbg{,2,3,4}.log`・`scratch/bisect_delta_{off,on}.log`。
- 診断コード: `ggpo_session.cpp` の `PS2X_GGPO_DEBUG=1`（save-time self-check・post-base-load hash・missed page list）と `PS2X_GGPO_DELTA=0`（full save bisect gate）は恒久残置（env ゲート・本番影響なし）。
- **3.1.4 session peer 付き検証実施（2026-12-09 23:5x JST・job `ggpo_delta_verify_run`・`docs/ai/tmp/ggpo_delta_verify.ps1`）— gap 顕在化確認・delta gate ON 条件未達**: boot 状態 session（loopback 2 プロセス・3.1.4 構成踏襲・TARGET_FRAMES=200）＋ `PS2X_GGPO_DELTA=1` ＋ `PS2X_GGPO_DEBUG=1`（整合性自己診断）を実行。保存時 self-check（base ⊕ delta 再構築 ≟ live rdram hash）は **match=0 両側各 6 件・match=1 0 件**、**missed page A=308／B=325 件**（0x344000〜0x3db000 広範囲）→ **KI-42 marking gap が GGPO session の delta 経路で顕在化**（DELTA 決定論テストに限られない）。delta gate ON 条件「3.1.4 session peer 付き実測での desync 不在確認」は **未達** → gate は default OFF 維持。限界: boot/attract 状態のみ（headless は battle 到達不能・battle 窓 marking 完全性は仍未検証）。200f 完走せず（debug オーバーヘッド＋boot・スクリプト 5 分 timeout・log「timeout A-exited=False B-exited=True」・elapsed 5分46秒・exit:2・停止＋孤児プロセスなし）。詳細は task `docs/ai/tasks/2026-12-09-ggpo-online-stage.md`（delta save ON session 整合性検証節）。