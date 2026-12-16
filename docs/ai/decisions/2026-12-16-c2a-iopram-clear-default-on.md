# C2a adoption: iopRam dead buffer clear を既定化 — 2026-12-16 ユーザー決定

## Decision

ユーザー決定 2026-12-16（18:31 JST・判断3項目）: **候補#2a（iopRam dead buffer clear）を既定化（adopted）。**
- 変更: saveStateRemainder 内 `out.iopRam.assign(...)` → `out.iopRam.clear()`（2行変更・vendor commit 8d2feaa）。
- vendor mainline 統合済み（fast-forward・2026-12-16）: main @8d2feaa（= C1 adoption 0ab0a64 + #1 ec82f18 + #2a 8d2feaa）。
- #2a に env スイッチなし（変更自体が決定論的に中立）。#1（PS2X_GGPO_BASE_INTERVAL）は既定 N=10 のまま（HOLD 維持 — 既定化は r3 結果報告後のユーザー再判断）。

## Evidence basis（詳細: task 2026-12-16-perf-shortfall-candidates.md）

- **dead buffer 確定**: GameState.iopRam は「never written by emulation」「always zero」（ps2_runtime.h:579-582）・書き込み経路ゼロ（ps2_memory.cpp:391-394 は初期化時 alloc + memset のみ）。実 IOP RAM は iopState が担う。
- **restore 側**: `in.iopRam.size() == kIopRamSize` の size-check skip（ps2_runtime.cpp:6228）＝ P1a gsVram clear と同パターン → clear は restore 側 no-op。hash は memory 直接読取（snapshot 非依存）。
- **効果**: -234us/save × ~1.0 save/frame = **-0.234ms/F 見積り**。実測: .114 で c1b1 exe の iopRam section 282-298us/save に対し judge exe（#2a）は **0us/save**（c114_gate_flipir Part G・save-prof）。
- **決定論ゲート**（c114_gate_flipir Part G・judge exe = #2a ブランチ build・N=10×2・.114・2026-12-16）: entry hash 0x15adf9999b186a51 基準一致・cross-run 1.0000（16496/16496・diff 0）・drift 0・iopRam 0us。

## Conditions attached to this decision

1. **pkg 再作成は別名**: 更新版 pkg は `hokuto_online_20261216_flip_c2a` として作成。今夜の flip pkg（`hokuto_online_20261216_flip`・manifest 81c6e23a）は上書き・破壊しない。今夜どちらを使うかは最終報告で明示する。
2. **決定論ゲート再確認を pkg 更新前に実施**: 新 exe（c2a_itr_release_build）を .114 で N=10×2 run し、cross-run 完全一致・gate hash 基準一致・drift 0 を再確認してから pkg を組立（ユーザー指示 2026-12-16）。
3. **今夜の外部接続準備への影響なし**: flip pkg は fallback として保持。実際の外部接続は行わない（ユーザーのタイミング）。

## Status

- vendor main 統合済み（8d2feaa）＋ INPUT_TRACE 計装が同ツリーに落地（23884a6・env 既定 OFF＝挙動ゼロ変更・乖離機構 (i)/(ii)/(iii) 弁別用・設計は task ファイル並行作業3）。
- c2a_itr_release_build（.104 canonical release ツリー・incremental・pid 5600・2026-12-16 18:44 投入）で新 exe を build 中 → 新 exe が pkg ＋ ゲート再検証 ＋ INPUT_TRACE 弁別 run ＋ r3 の媒体。
- pkg 組立・ゲート再検証・INPUT_TRACE run・r3 は task 2026-12-16-perf-shortfall-candidates.md で追跡。
- 保全: build 前 canonical exe（baseint #1・manifest 6a4cb92b・sha 8582644b…）は scratch/build_archive/ に保存。