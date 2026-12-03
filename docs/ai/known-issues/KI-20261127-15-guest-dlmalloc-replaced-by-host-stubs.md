# ゲスト dlmalloc malloc / sys_alloc がホスト側スタブに置換され移植側確保になる

**ID**: KI-20261127-15
**Date**: 2026-11-27
**Status**: 未解決（原因特定済み・修正未着手）
**Related**: `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md`, `docs/ai/known-issues/archive/KI-20261126-14-port-heap-limit-0x1f00000-below-game-demand.md`, `docs/ai/reference/guest-heap-allocator-layout.md`

## 現象

R010 の record manager 生成で `func_11F210(0x3E0, 0x20)` が失敗する。arena 要求 0x1700000（24 MB）に対して `memalign`（func_1196E0）が 0 を返し、`func_11F570` が返り値 0 を free list に登録するため `freeHead = 0` / `freeCount = 1` になる。

## 原因

ビルド済み生成物ではゲスト ELF の dlmalloc 本体が再コンパイルされず、PS2Recomp のホスト側スタブへ差し替えられている。

- `scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/ps2_recompiled_functions.cpp:101350`
  `sub_00119CB8_0x119cb8` → `ctx->pc = $ra; ps2_stubs::malloc_r(...)`
- 直前: `ps2_stubs::malloc_extend_top`（0x119A60 相当、常に 0 を返す）
- 隣接する `mbtowc_r` / `memchr` / `memcmp` / `memcpy` / `memmove` もスタブ
- `ps2_stubs::malloc_r` は `PS2Runtime::guestMalloc(size)` を呼ぶだけ（`Kernel/Stubs/Compatibility.cpp:58-63`）
- `allocateGuestBlockLocked`（`ps2_runtime.cpp:2187`）は `m_guestHeapBlocks` の既存空きから分割するだけで拡張しない。上限は `kGuestHeapHardLimit = 0x01F00000`（`ps2_runtime.cpp:97`）
- 移植側 heap 領域は `0x39B100..0x1F00000` = 0x1B64F00。ゲームの確保要求合計 0x530040 + 0x1700040 = 0x1C30080 で **0xCB180 不足**（導出は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §9）

## 証拠

- `[r010:dl-trace]`（0x119CB8..0x11A3A0 内から dispatch された全分岐）が 0 件（run35）。ゲスト malloc 本体の最初の内部呼び出し `0x119cec jal func_11A7C0` は dispatch 経由なので、本体実行なら必ず出る。
- `[r010:sys-alloc]` / `[r010:hbrk]` / `[r010:sbrk]` / 移植側 `[r010:EndOfHeap]` がすべて 0 件 → ゲストの `sys_alloc → hbrk → sbrk → syscall 0x3E EndOfHeap` 経路が一度も実行されていない。
- dlmalloc 状態が失敗前後で不変: `top=0x2c81d8 topSize=0x0 binMap=0x0 sbrkCur=0x39b100`。
- 5.3 MB 要求では memalign の unlock（0x1199dc）が発火 → スタブ確保は 5.3 MB に成功し 24 MB に失敗した。

## 影響

- ゲスト同梱 dlmalloc の bin / top / sbrk cursor は完全に未使用。ゲストの heap 拡張（`sbrk`）と `EndOfHeap` 参照が移植経路から消えている。
- 移植側上限（KI-20261126-14）が直接確保の上限として効く。実機 32 MB 前提の確保要求は移植側で成立しない。
- 観測手法の制約: `dispatchGuestBranch` 経由でない直接呼び出しは診断ログに出ない。不在を根拠にする場合は生成コードで dispatch 経由であることを先に確認する必要がある。

## 静的 helper 追記（2026-11-27）

- ゲスト `sbrk` 候補 `func_102E60` は global `0x2C4B0C` を読み、`func_102740` 経由で syscall `$v1=0x3E` / `$v1=0x3F` を呼ぶ。
- `func_11C270` は `0x39B09C` を経由して `func_102E60` を呼ぶ heap/file request helper 候補。
- `func_11A7C0` / `func_11A818` は `gp-0x79D0`, `gp-0x79CC` を使い `func_103230`, `func_10C9A0`, `func_10C9F0` を呼ぶ lock/heap helper 候補。dlmalloc の lock 経路を追う場合はこの group から見る。

## 未確定

- 上限だけを 0x2000000 に上げた場合の成否（案 B 単独検証）: 隔離検証 run36 で解消を確認。詳細は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §10。正式採用は未決定。
- スタブ解除単独での成否（案 A 単独検証）: 隔離検証 run37 で `sbrk` 経路は復旧するが `0x1F00000` 上限で 24 MB 要求が失敗。詳細は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §11。
- 案 B + 案 A 組み合わせ: 隔離検証 run38 では `EndOfHeap=0x2000000` でもゲスト `sbrk` 終端 `0x2010000` が RAM 上限を超えて失敗。詳細は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §12。
- 案 B + task queue watch run40: `dl-return v0=0x8cb140`、`mgr-create`、`alloc-fail` 0 件、`heap-guard` 0 件を再現。スタブ化自体は残っているが、移植側 heap 上限 0x2000000 / callback floor 0x1F00000 分離により初期 24 MB 確保は解消する。詳細は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §14。
- スタブ対応表のどの設定（analyzer の libc 名照合か、runtime 側の登録か）で 0x119CB8 / 0x119A60 が置換されているかの特定: analyzer TOML の `stubs` 名と `ps2_runtime_calls::isStubName()` の両方が関与する候補。実験では `isStubFunction()` で address を強制 non-stub にして解除できた。
