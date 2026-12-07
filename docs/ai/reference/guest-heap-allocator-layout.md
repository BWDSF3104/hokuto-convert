# guest heap / allocator 層の住所・構造（正典・2026-11-26）

R010 G1 blocker の heap 確保失敗を扱うための住所・構造の正典 1 本。プロジェクト内に他のメモコピーを作らない。
原因判断と修正案は `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md`。旧 heap blocker の状態記録（archive 済み）は `docs/ai/known-issues/archive/KI-20261126-13-ps2entryrunner-chain-walk-hang.md` と `docs/ai/known-issues/archive/KI-20261126-14-port-heap-limit-0x1f00000-below-game-demand.md`。技術的根拠はこの reference と decisions 側にある。

## 0. 層の対応表

```text
Layer 3  record manager        sub_001CEC50 / gp-0x7BB0 (0x2FC4C0)
            ↓ 確保
Layer 2  game arena allocator  func_11F210 / func_11F530 / 制御 block 0x3088D0
            ↓ arena 確保
Layer 1  dlmalloc (guest)      func_119CB8 / state 0x2C7ED8
            ↓ 不足時
Layer 0  morecore / sbrk       func_119A60 → func_11C270 → func_102E60 → syscall 0x3E EndOfHeap
```

## 1. ELF 基本値（`scratch/extracted/SLPM_666.60`・読み取り専用）

| 項目 | 値 |
|---|---|
| ELF type / machine / entry | 2 (EXEC) / 8 (R5900) / `0x00100008` |
| program header 0 | vaddr `0x00100000` filesz `0x1FC380` **memsz `0x29B100`** flags 7 → 領域 `0x100000 .. 0x39B100` |
| program header 1 | vaddr `0x0039B100` filesz 0 memsz 0 |
| gp | `0x304070` |
| heap cursor 初期値 `[0x2C4B0C]` | **`0x39B100`**（ELF segment end） |
| dlmalloc state self 参照 `[0x2C81C8]` | `0x2C7ED8` |

## 2. Layer 2: game arena allocator（`func_11F210`）

- `func_11F530(size)` = `func_11F210(size, 0x20)` の tail call（`0x11f530`）。
- `sub_0011F210`（`0x11f210-0x11f530`）:
  - `alignment = max($a1, 0x20)`。サイズを 0x20 単位へ丸め、めま量を `gp-0x7CE8`（`0x2C2188`）へ、呼び出し回数を `gp-0x7CF0`（`0x2C2180`）へ加算。
  - **`[0x3088EC]`（free list head）が 0 なら即失敗**（`0x11f278` の `beqz $s1, → 0x11f498`）。
  - free list は `block+0x4`（next）で辿る。`needed = align_pad(size) + pad + 0x20`。
  - 分割 path `0x11f2c8`（残り >= 0x21）/ 非分割 path `0x11f38c`（残り < 0x21）/ 完全一致 path `0x11f420`。
  - 失敗 exit `0x11f498`（`$s0 == 0`）→ `func_11EB00`（残容量 = `[0x3088D8] - [0x3088DC]`）→ `func_105448`（書式 `0x2EFBF0` / `0x2EFBD8`）→ `func_27EE10(0, 1)`。
- ブロックヘッダ（0x20 bytes）: `+0x00` prev、`+0x04` next、`+0x08` size、`+0x0C` ブロック領域 base。返り値は `header + 0x20`。
- list ヘッダ（`func_11F6A0` 挿入 / `func_11F630` 削除 / `func_11F6F0` 初期化）: `+0x00` tail、`+0x04` head、`+0x08` count。

### 制御 block（`0x3088D0 .. 0x30891B`・`func_11EB30(0x3088D0, 0x4C)` でクリア）

| 住所 | 意味 |
|---|---|
| `0x3088D0` | arena base（`func_119830` の返り値） |
| `0x3088D4` | arena end（base + size） |
| `0x3088D8` | arena size |
| `0x3088DC` | 確保済み合計バイト |
| `0x3088E8 / EC / F0` | free list `{tail, head, count}` |
| `0x3088F4 / F8 / FC` | 確保済みブロック list `{tail, head, count}` |

- 初期化: `sub_0011F570`（`0x11f570-0x11f620`）。`func_11EB30(0x3088D0, 0x4C)` → `[0x3088D8] = size` → `func_28FF40(size)` → `[0x3088D0] = 返り値` / `[0x3088D4] = 返り値 + size` → `func_11F6F0(0x3088E8)` / `func_11F6F0(0x3088F4)` → 初期ブロック登録。
- **返り値の NULL 検査は無い**。返り値 0 のまま `0x8($s1)` / `0xC($s1)` を書き、`func_11F6A0(0x3088E8, 0)` で「アドレス 0 のブロック」を free list に登録する → head 読み取り時に空リストと区別できない。
- 破棄: `sub_0011F540`（`0x11f540-0x11f56c`）。`[0x3088D0] != 0` のとき `func_28FF50(base)`。
- 要求サイズは `sub_0011F620`（`0x11f620`）の tail call 引数 `lui $a0, 0x170` = **`0x1700000`（24 MB）**。

## 3. Layer 1: guest dlmalloc

| 項目 | 住所 / 関数 |
|---|---|
| state 基底 | `0x2C7ED8`（self 参照 `[0x2C81C8] = 0x2C7ED8`） |
| bins base | `0x2C81D8`（`lui 0x2D` / `-0x7E28`）。空 bin の自己リンクが `0x2C81E0` / `0x2C81E4` → `0x2C81D8` |
| **top ポインタ** | **`[0x2C81E0]`**（`func_119CB8@0x119FF8`、`func_119A60@0x119AA4` で `lw 0x8($bins_base)` として読む） |
| top サイズ | `[top + 4] & ~3` |
| mmap 系 field | `[0x2C85E8]`（64-bit）、`[0x2C85F0]`（静的値 `0xFFFFFFFF`。意味未確定） |
| malloc | `sub_00119CB8`（`0x119cb8-0x11a3a0`）。`nb = size + 0x13`、bin index は msb 表（`0x11a348-0x11a39c`） |
| sys_alloc（morecore 側） | `sub_00119A60`（`0x119a60-0x119cb8`）。`func_11C270` を呼ぶ |
| memalign | `sub_00119858`（`sub_001196E0` 内）。`func_119CB8(nb + align)` → 失敗時 `$v0 = 0`（`0x1198e4` の delay slot） |
| 外側 wrapper | `sub_00119830`（`0x119830`）。`$a0 = [0x2C81C8]`（state）を読み `func_119858(state, align, size)` へ tail call |
| 呼び出し元 | `sub_0028FF40(size)` = `func_119830(0x20, size)`。caller は `sub_0011F540@0x11f5a4` と `sub_00297E70@0x297e7c` |
| lock / unlock | `func_11A7C0`（`0x119cec` で呼ぶ）/ `func_11A818`（`0x119d44`、`0x11a0a4`、memalign `0x1199dc`） |

### ELF 静的値（dlmalloc 初期状態）

```text
0x2C81C8 = 0x002C7ED8   (self 参照)
0x2C81CC = 0x00000000
0x2C81D0 = 0x00000001
0x2C81D4 = 0x00000000
0x2C81D8 = 0x00000000   bins[0]
0x2C81DC = 0x00000000   bins[0]+4
0x2C81E0 = 0x002C81D8   top → bins base
0x2C81E4 = 0x002C81D8
0x2C81E8 = 0x002C81E0   空 bin 自己リンク
0x2C81EC = 0x002C81E0
```

→ **静的 top = `0x2C81D8`、top size = `[0x2C81DC] = 0`**。

**注意**: 診断ログ `[r010:dlmalloc] top=0x0` は `0x2C81CC` を読んでいた誤読。正しい top field は **`0x2C81E0`**、top size は `[0x2C81E0 + 4] & ~3`。次回の診断ではこの住所を使うこと。

## 4. Layer 0: morecore / sbrk / syscall

- `sub_0011C270`（`0x11c270`）→ `func_102E60`（`0x11c28c` から）。
- `sub_00102E60`（`0x102e60-0x102f10`）= `relative_hbrk`:
  - cursor `[0x2C4B0C]`（初期値 `0x39B100`）。`$s0 = cursor + 要求`。
  - `func_102740` = **syscall `0x3E EndOfHeap`** を呼び、`EndOfHeap() < $s0` なら `$v0 = -1`（MORECORE_FAILURE）で return。
  - 収まる場合は `[0x2C4B0C] = $s0` へ更新（`0x102eec` delay slot）。
- syscall wrapper（`sub_00102810` 表経由。`handleSyscall` は生成コードで code `0x0000` 出力）:
  - `0x3D SetupHeap` = `sub_001026E0@0x102734`、および起動時 `sub_00100008@0x1001e4`
  - `0x3E EndOfHeap` = `sub_00102740@0x102744`（caller は `sub_00102E60@0x102eb0` のみ）
  - `0x3F` / `0x40` / `0x41` = `sub_00102740@0x102754` / `sub_00102760` / `sub_00102770`
- 移植側実装: `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/Kernel/Syscalls/System.cpp:567 SetupHeap` / `:611 EndOfHeap`。`ps2_runtime.cpp:2200 configureGuestHeap`、`:2360 guestHeapBase` / `:2366 guestHeapEnd` / `:2372 guestHeapLimit`。詳細は KI-20261126-14。

## 5. Layer 3: record manager

- `sub_001CEC50`（`0x1231d4` から呼ばれる）: `func_11F530(0x3E0)` で manager、`func_11F530(0xB100)` で pool を確保し、**manager を無検査で `gp-0x7BB0`（`0x2FC4C0`）へ保存**。
- record 1 件 236 bytes。`sub_001CE6D0(idx)` = `pool + idx*236`。
- link field: `+0x5E` parent key、`+0x60` first child key、`+0x62` next sibling key。
- `sub_001CDD40` の predecessor search に `-1` 終端検査が無い（追加側 `sub_001CE1B0` にはある）。pool NULL で `idx=0` 循環。
- `func_1CE770`（dirty flush）は `sub_00122F10`（caller `sub_001234D0@0x123528`）から呼ばれ、NULL manager の `+0xDC` / `+0xE0` を読む。

## 6. 初期化順序（原本どおりと確定）

`sub_00123020`（`0x123020-0x123410`）は `0x123020 → 0x1231e4` が直線列で、heap init を飛ばす分岐は無い。

| 住所 | 呼び出し |
|---|---|
| `0x1230b4` | `func_120210`（→ `func_11F620` → `func_11F570` heap init） |
| `0x1230ec` | `func_27F9B0`（request system init → `func_29B640` pump thread 生成） |
| `0x123120` | `func_27F8E0`（retry loop） |
| `0x1231d4` | `func_1CEC50`（record manager 生成） |

## 7. 診断観測の正典（`dispatchGuestBranch` の観測専用ブロック）

置き場所: `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp`（**git 管理外・scratch 内のみ**）。機能コードは変更しない。

| タグ | 対象住所 | 観測内容 |
|---|---|---|
| `[r010:heap-init]` | `0x11F570` | 要求サイズ、`[0x2C81C8]`、`[0x3088D0]`、`[0x3088D8]` |
| `[r010:heap-free]` | `0x11F540` | arena base / size / used / free count |
| `[r010:arena]` | `0x119830` | align、size、state |
| `[r010:dlmalloc]` | `0x119CB8` | nb（**top は `0x2C81CC` 誤読に注意**） |
| `[r010:sys-alloc]` | `0x119A60` | nb |
| `[r010:hbrk]` | `0x11C270` | size、`[0x2C4B0C]`、`guestHeapLimit()` |
| `[r010:sbrk]` | `0x102E60` | 要求、cursor、runtime base / end / limit |
| `[r010:dl-unlock]` | `0x11A818` | source pc |
| `[r010:alloc-fail]` | `0x11EB00` かつ source `0x11F4A0` | 要求、arena base/end/size/used、free head/count、used count |
| `[r010:mgr-create]` / `[r010:mgr-destroy]` / `[r010:rec-init]` | `0x1CEC50` / `0x1CEBF0` / `0x1CFE30` | `gp-0x7BB0` の値 |
| `[r010:detach]` / `[r010:walk]` | `0x1CDD40` / `0x1CE6D0` | rec / pool / idx / link |
| `[r010:reqinit]` / `[r010:register]` / `[r010:pump-entry]` / `[r010:pump-body]` | `0x29B640` / `0x29C340` / `0x29D7B0` / `0x29D7D0` | produce / consume / sema / flag |

### 観測の追加手順（scratch を作り直した場合に再実装できる手順）

1. 追加箇所は `PS2Runtime::dispatchGuestBranch(uint8_t* rdram, R5900Context* ctx, uint32_t targetPc, uint32_t sourcePc, GuestBranchKind kind, const char* debugName)` の中。`targetPc` で観測対象を選び、`sourcePc` で呼び出し元を絞る（例: `[r010:alloc-fail]` は `targetPc == 0x11EB00u && sourcePc == 0x11F4A0u`）。
2. 対象住所が関数テーブルに登録済みか確認する。未登録住所は `reportMissingFunction` 経由で guest を停止させる。
   `rg -n "// 0x11f570|// 0x119cb8" scratch/ps2recomp_out_skip/register_functions.cpp`
3. 同一関数内部の分岐（decompiler の label）は `dispatchGuestBranch` を通らない。内部の失敗 path を見たい場合は、その path から呼ばれる `jal` 先（例 `func_11EB00`、`func_11A818`）を target にし `sourcePc` で経路を特定する。
4. 各ブロックは `static uint32_t` カウンタ + `constexpr uint32_t` cap（4〜24）で上限を付ける。出力は `std::cerr << "[tag] key=0x" << std::hex << value << std::dec << std::endl;` 形式。
5. レジスタ読みは `_mm_extract_epi32(ctx->r[N], 0)`。`$v0=2`、`$a0=4`、`$a1=5`、`$s1=17`、`$gp=28`。
6. メモリ読みは境界検査付き `std::memcpy`（`addr > PS2_RAM_SIZE - 4` を弾く）。gp 相対は `gp - 0x7BB0` のように gp 値から計算する。
7. 再ビルドは `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner`。ビルドログに `ps2_runtime.cpp` の再コンパイル行が出ること、exe のサイズと更新日時が変わることを確認する（存在だけでは成功としない）。

### 停止（hang）の signature

- heap 経路の失敗: `[r010:alloc-fail]` が出る。`heapBase=0x0` / `freeHead=0x0` / `freeCount=1` なら arena 確保失敗。
- dlmalloc が morecore 前に失敗している証拠: `[r010:sys-alloc]`・`[r010:hbrk]`・`[r010:sbrk]` が **0 件**で `[r010:dlmalloc]` だけ出る。
- record manager 未生成: `[r010:mgr-create] mgrBefore=0x0`、`[r010:rec-init] mgr=0x0`、`[r010:detach] pool=0x0`、`[r010:walk] idx=0` の反復。
-  presentation 停止: `run:tick` が増加するが `gsw=0` / `vif=0` のまま。
- 別系統の残存問題: `[guest-branch:missing-target] kind=Return op=JR $ra target=0x0`（heap 経路とは無関係。状態記録は `docs/ai/known-issues/archive/KI-20261126-08-ps2entryrunner-return-target-zero.md`）。

観測上限（件数 cap）はすべて 4〜24。ビルド・実行手順は `docs/ai/reference/ps2recomp-scratch-environment.md` と `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`。

### heap / callback stack watermark 観測（2026-11-28 追加・run91 で実測）

置き場所: `ps2_runtime.cpp` の `allocateGuestBlockLocked`（検出専用）・`reserveAsyncCallbackStack`・`logHeapCallbackMarginSummary`。有効化は `PS2X_CALLBACK_STACK_DIAG=1`。抑止はしない（抑止 flag `PS2X_GUEST_HEAP_GUARD=1` は実験用・既定 off）。

| タグ | 内容 |
|---|---|
| `[r010:heap-watermark]` | 確保時の `addr` / `size` / `allocEnd` / `callbackTop` / `gap`（`callbackTop - allocEnd`） |
| `[r010:stack-watermark]` | callback stack 予約時の `callbackTop` / `maxAllocEnd` / `floor` / `gap` |
| `[r010:heap-guard]` | `allocEnd > callbackTop` の検出（`reason=callbackTop`）。guard off ではログのみ |
| `[callback-stack:invocation-reserve]` / `[callback-stack:invocation-reuse]` |  invocation stack 予約（`kInvocationStackSize = 0x4000`）と再利用 |
| `[r010:heap-callback-summary]` | 終了時の集計。`minGap` は**確保チェック時に同時観測した最小 gap**。`worstGap` は `minCallbackTop - maxAllocEnd`（独立極値の組合せで、同時に観測されていない可能性のある保守的下限） |

run91 実測（`scratch/r004_gen_diag53_run91_batch.log` 末尾・2026-11-29 03:46 終了）:

```text
[r010:heap-callback-summary] heapBase=0x39b100 heapEnd=0x1fcb180 heapLimit=0x2000000 maxAllocEnd=0x1fcb180 callbackFloor=0x1f00000 callbackTop=0x1fd8000 minCallbackTop=0x1fd8000 minGap=0x10e80 worstGap=0xce80 blocks=3 allocCount=3 allocFailCount=0 guardHits=0 guardSkips=0 guard=off
```

確定した読み取り:

- 確保終端の最大 `maxAllocEnd = 0x1FCB180`。`0x1F00000`（callback floor）を `0xCB180` 越える位置で、`docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` の検証値（要求終端 `0x1FCB180` / 不足量 `0xCB180` / 上限 `0x2000000` での余裕 `0x34E80`）と**同一**。`0x2000000 - 0x1FCB180 = 0x34E80` も実測で一致。
- heap と callback stack の重なりなし（`worstGap = 0xCE80 > 0`。同時最小は `minGap = 0x10E80`）。`allocFailCount=0`・`guardHits=0`（guard off）。
- record manager pool は `0xAC88E0` で生成され `[r010:walk]` の successor walk が進んだ（`vsync=12606` まで。run91 は `missing-stop-limit=1` の停止 policy で正常終了）。

## 8. 補助スクリプト（恒久は `tools/analysis/`・git 追跡対象）

- `tools/analysis/r010_elf_heap_base.py` — ELF program header / section と `0x2C81C8` 等の値
- `tools/analysis/r010_elf_malloc_state.py` — dlmalloc state `0x2C7ED8..0x2C8200` の word dump と `[0x2C4B0C]`
- `tools/analysis/r006_dump_func_disasm.py` — 生成コードからの関数 disasm 抽出（`sub_00XXXXXX` 名で指定）
- `tools/analysis/r006_callers.py` — `func_XXXXXX` の caller 逆引き
- `tools/analysis/r010_gp_slot_refs.py` — gp 相対 slot 参照の検索（PowerShell では single quotes 必須）
- `tools/analysis/r010_syscall_wrappers.py` — syscall 番号別 wrapper 一覧（出力は `scratch/r010_syscall_wrappers.txt`）
- `tools/analysis/agents_pointer_check.py` — AGENTS.md の参照実在と archive 対象引用の検査

使い捨てスクリプト（`docs/ai/tmp/`・7 日以上更新なしで削除・正典引用禁止）: `r010_callback_invoke_scan.py`、`r010_callback_ptr_scan.py` など。恒久再利用が必要になったものは `tools/analysis/` へ移して本節に追加する。規則は `docs/ai/rules/canonical-pointer-rule.md`。

## 9. 関連

- `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md`（原因分類・修正案・検証方法）
- `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md`（直接原因としてのスタブ化と上限不足）
- `docs/ai/known-issues/archive/KI-20261126-13-ps2entryrunner-chain-walk-hang.md`（hang の連鎖と実行ログの状態記録）
- `docs/ai/known-issues/archive/KI-20261126-14-port-heap-limit-0x1f00000-below-game-demand.md`（移植側 heap 上限の不一致の状態記録）
- `docs/ai/known-issues/KI-20261127-15-guest-dlmalloc-replaced-by-host-stubs.md`（Layer 1 スタブ化）
- `docs/ai/tasks/archive/2026-11-26-r010-architecture-decision.md`（R010 タスク）
- 診断ログ: `scratch/ps2EntryRunner_run30_heap.txt` / `run31_sbrk.txt` / `run32_chain.txt` / `run33_unlock.txt` / `run34_dlstate.txt` / `run35_dltrace.txt`

## 10. 実ビルドでは Layer 1 がスタブ化されている（2026-11-27 確定）

§3 と §4 の命令列はゲスト ELF の実物であり、Ghidra では §2.1 のとおりに解決できる。しかし**ビルド済み生成物では Layer 1 の本体が実行されない**。

| 住所 | ゲスト実物 | 実ビルドでの姿 |
|---|---|---|
| `0x119CB8` | dlmalloc `malloc`（0x119CB8..0x11A3A0） | `sub_00119CB8_0x119cb8` → `ctx->pc = $ra; ps2_stubs::malloc_r(...)`（`src/runner/ps2_recompiled_functions.cpp:101350`） |
| `0x119A60` | `malloc_extend_top` / sys_alloc | `ps2_stubs::malloc_extend_top`（常に 0 を返す） |
| `0x11A3A0` 以降 | dlmalloc 系 | `mbtowc_r` / `memchr` / `memcmp` / `memcpy` / `memmove` スタブ |

- `ps2_stubs::malloc_r` → `PS2Runtime::guestMalloc(size)` → `allocateGuestBlockLocked`（`ps2_runtime.cpp:2187`）。`m_guestHeapBlocks` の既存空きから分割するだけで、拡張も `sbrk` も行わない。
- 移植側 heap 領域は初回確保時に `0x39B100..0x1F00000` = 0x1B64F00（`kGuestHeapHardLimit = 0x01F00000`、`ps2_runtime.cpp:97`）。ゲームの確保要求合計 0x530040 + 0x1700040 = 0x1C30080 で 0xCB180 不足（値の導出と検証は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §9）。
- 実測（run34 / run35）: `[r010:dl-trace]` 0 件、`[r010:sys-alloc]` / `[r010:hbrk]` / `[r010:sbrk]` / 移植側 `[r010:EndOfHeap]` 0 件、dlmalloc 状態（top / top size / binmap / sbrk cursor）は失敗前後で不変。
- 診断の注意点: `dispatchGuestBranch` は生成コードが dispatch として emit した分岐のみ観測できる。不在を根拠にする前に、その呼び出しが dispatch 経由であることを生成コードで確認すること（0x1198d8 / 0x119cec / 0x119d44 / 0x11a050 / 0x11a0a4 は dispatch 経由と確認済み）。

## 11. 案 B 単独成功・案 A 単独失敗・B+A 失敗の技術整理（2026-11-27）

隔離検証結果は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §10〜§12。ここでは移植設計に使う形に要約する。

### 案 B 単独の有効性

- `kGuestHeapHardLimit` と `SetupHeap` / `EndOfHeap` の `kDefaultGuestHeapEnd` を `0x2000000` にすると、移植側 `allocateGuestBlockLocked` は `0x530040` と `0x1700040` を `0x39B100..0x1F00000` ではなく `0x39B100..0x2000000` に配置できる。
- 実測終端は `0x1FCB180` で、`0x2000000` に対して `0x34E80` の余裕がある。
- ただし `kGuestHeapHardLimit` を単純に `0x2000000` にすると async callback stack floor も `0x2000000` になり、callback stack exclusion が無効化される。正式実装では heap limit と callback floor を分離する必要がある。
- 実験で有効だった分離値:
  - heap hard limit: `0x2000000`
  - async callback stack floor: `0x1F00000`
  - SetupThread exclusion 適用後: callback top `0x1FE0000`、callback reserve 後 top `0x1FDC000`
  - heap 要求終端 `0x1FCB180` は callback stack 領域 `0x1FDC000..0x1FE0000` より下。

### 案 A 単独の失敗理由

- `_malloc_r` / `malloc_extend_top` を non-stub にするとゲスト dlmalloc の `sys_alloc -> hbrk -> sbrk -> EndOfHeap` 経路が復旧する。
- しかし移植側 `EndOfHeap` が `0x1F00000` のままでは、24 MB 要求の `sbrk` 終端 `0x2010000` が上限を超えて失敗する。

### 案 B + 案 A 単純併用が失敗する理由

`sys_alloc`（`0x119A60`）は `sbrk` 要求を page 単位に丸める。Ghidra dump `scratch/ghidra_dump_119a60.txt` では:

- `a1 = nb + [0x2C85E8] + 0x10`
- `s2 = (a1 + 0xFFF) & ~0xFFF`

24 MB 要求 `nb=0x1700050` に対して `[0x2C85E8]` が 0 なら `sbrk` 要求は `0x1701000` になる。run38 実測では `heapCursor=0x90F000` なので終端は `0x2010000` となり、`0x2000000` を `0x10000` 超過する。

cursor `0x90F000` は、案 A 併用時にゲスト dlmalloc が先に確保した page 丸め済み領域の合計で進む:

- `0x39B100 + 0x42020 + 0xEE0 + 0x531000 = 0x90F000`

移植側スタブ経路（案 B 単独）では同じ要求が `0x530040` / `0x1700040` として管理されるため終端 `0x1FCB180` に収まる。ゲスト dlmalloc 経路（案 A 併用）では page 丸めと dlmalloc top / morecore の overhead が加算され、同じ 32 MB 境界に収まらない。

### 設計上の結論

- 移植初期の heap blocker 解消候補としては **案 B 単独** が最も単純で実証済み。
- 案 A は PS2 相当のゲスト allocator 経路を復旧させる価値があるが、併用には次を追加解決する必要がある:
  - `sbrk` page 丸め overhead の静的追跡
  - guest dlmalloc top / morecore 状態の初期化再現
  - heap base / cursor 配置の調整
  - `EndOfHeap` 上限と RAM 上限の分離（ただし RAM 終端 `0x2000000` を超える領域は使えない）
- 正式採用判断は未実施。次は案 B 最小実装の副作用レビュー、または案 A 併用に必要な overhead 原因の追加解析。
