# 必須住所（ゲスト側必須 address 表）

**由来**: 2026-12-18 に `AGENTS.md` §「必須住所」から移設（AGENTS.md 分量縮減: 恒久的事実データは置き場の原則どおり reference 側へ集約・AGENTS.md にはポインタのみ残す）。表の内容は移設前と同一で、正典値は変わらない。
**関連**: guest heap / allocator の技術的根拠・診断観測: `guest-heap-allocator-layout.md`。G1 heap 定数の単一算出元: `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md`。

## 表

| 項目 | 値 |
|---|---|
| gp | `0x304070` |
| ELF segment | `0x100000 .. 0x39B100`（filesz `0x1FC380`・memsz `0x29B100`） |
| game allocator 制御 block | `0x3088D0` base / `0x3088D4` end / `0x3088D8` size / `0x3088DC` used / `0x3088E8,EC,F0` free list `{tail,head,count}` / `0x3088F4,F8,FC` used list |
| game allocator 関数 | `func_11F210`（確保）/ `func_11F530`（= `func_11F210(size, 0x20)`）/ `func_11F570`（初期化・要求 `0x1700000`）/ `func_11F540`（破棄）/ `func_11EB00`（残容量） |
| dlmalloc state | `0x2C7ED8`。bins base `0x2C81D8`。**top = `[0x2C81E0]`**・top size = `[top+4] & ~3`。self 参照 `[0x2C81C8] = 0x2C7ED8`。`0x2C81CC` は top ではない |
| dlmalloc 関数 | malloc `func_119CB8`（0x119CB8..0x11A3A0）/ memalign `func_1196E0`（0x1196E0..0x119A08。`0x119830` / `0x119858` はその内部 PC）/ sys_alloc `func_119A60` / lock `func_11A7C0` / unlock `func_11A818` / hbrk `func_11C270` / sbrk `func_102E60`。**malloc と sys_alloc は実ビルドではスタブ化されている** |
| sbrk cursor | `[0x2C4B0C]` = `0x39B100`（ELF 静的値） |
| syscall wrapper | `0x3D SetupHeap` = `func_1026E0@0x102734`（起動時は `sub_00100008@0x1001e4`）/ `0x3E EndOfHeap` = `func_102740@0x102744` |
| record manager | slot `gp-0x7BB0` = `0x2FC4C0`。record 236 bytes。`sub_001CE6D0(idx) = pool + idx*236`。link `+0x5E` parent / `+0x60` first child / `+0x62` next sibling |
| 移植側 heap 上限 | `kDefaultGuestHeapEnd = 0x02000000`（`scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/Kernel/Syscalls/System.cpp:575,615`）かつ `kGuestHeapHardLimit = 0x02000000`（`ps2_runtime.cpp:95`）。async callback stack floor は `kAsyncCallbackStackFloorLimit = 0x01F00000`（`ps2_runtime.cpp:96`）。`EndOfHeap` は `guestHeapLimit()` を返す。`configureGuestHeap` は end を base と同じ値に初期化し、実際の単一ブロックは初回 `guestMalloc` の `ensureGuestHeapInitializedLocked` で作られる |
| 初期化順序（変更禁止） | `sub_00123020`: `0x1230b4` heap init → `0x1230ec` request init → `0x123120` retry loop → `0x1231d4` record manager |