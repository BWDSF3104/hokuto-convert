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

## 未解明

- **writer 未特定**: extent 0x8d2000-0x91c000（74 pages・~296KB 連続）と 0x39c000-0x3c1000+（synctest run・structured/pointer data）の both が「変化したのに unmarked」。既査の host 書き込み path（Ps2FastWrite*・writeN/storeScalar・libc stubs・rpcCopy/ZeroToRdram・writeGuest/zeroGuest・scratchpad DMA・serviceIpuDma・scheduler writeGuestU32/vsyncTick・guestCalloc/Realloc・fioRead・CD zero-fill・kernel-state mirror）は全て marking 済みまたは boot 前（baseline 内）。guest fast path も marking 済み。**guard-page VEH capture 未実施**（writer 同定の下一步）。
- **race 假説は限定的**: 非同期 thread の rdram 書き込みは全査した範囲で marking 済み path のみ（GS/audio thread は rdram 非参照）。

## 影響とスコープ判断

- **GGPO session（対戦開始〜終了・§12.8）**: session base は対戦開始時 capture。boot window の gap は session 外。**battle 窓（vblank ~3000-6000+）の marking 完全性は DELTA TARGET=6000 で検証中**（`scratch/delta_battle_window.log`・job `delta_battle_window`）。PASS なら session chain は sound として delta ON を維持。FAIL なら delta を default OFF（full save 経路・60fps は component 解析で達成可能）へ切替。
- **synctest-from-boot**: chain 検証は ~frame 2 以降 block（KI として記録）。chain の end-to-end 検証は battle 開始後の session/DELTA 系で代替。

## Notes

- 検証 script/log: `scratch/bisect_delta_{gap,gap2,gap3,gap4,early,boot}.log`・`scratch/bisect_dbg{,2,3,4}.log`・`scratch/bisect_delta_{off,on}.log`。
- 診断コード: `ggpo_session.cpp` の `PS2X_GGPO_DEBUG=1`（save-time self-check・post-base-load hash・missed page list）と `PS2X_GGPO_DELTA=0`（full save bisect gate）は恒久残置（env ゲート・本番影響なし）。