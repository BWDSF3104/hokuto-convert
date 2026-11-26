# R010 record manager 確保失敗の根本原因と修正案（2026-11-26）

**Status**: 原因特定（上流 3 層は確定、dlmalloc 内部の最終分岐は未確定）。修正は未実施。

## 1. 根本原因と証拠

### 確定した連鎖（上から下へ）

```text
sub_001CEC50 (record manager 生成)
  └ func_11F530(0x3E0) = func_11F210(0x3E0, 0x20)  → 0 を返す
       └ 失敗条件: free list head [0x3088EC] == 0
            └ free list が空なのは arena base [0x3088D0] == 0
                 └ func_11F570 の arena 要求 0x1700000 が 0 を返した
                      └ func_28FF40 → func_119830(align 0x20, size 0x1700000)
                           └ func_119858 (memalign) → func_119CB8 (dlmalloc malloc, nb=0x1700040) → 0
                                └ sys_alloc / hbrk / guest sbrk に到達していない
```

### 証拠（run30 / run31 / run32 / run33 診断ログ）

```text
[SetupHeap] base=0x39b100 alignedBase=0x39b100 size=0xffffffff runtimeBase=0x39b100 runtimeEnd=0x39b100
[r010:arena]      source=0x28ff44 align=0x20 size=0x530000  mallocCtl=0x2c7ed8
[r010:dlmalloc]   source=0x1198d8 nb=0x530040 top=0x0 mmapLim=0xffffffff
[r010:dl-unlock]  source=0x1199dc s1=0x20 v0=0x0
[r010:heap-init]  source=0x11f620 want=0x1700000 mallocCtl=0x2c7ed8 heapBase=0x0 heapSize=0x0
[r010:arena]      source=0x28ff44 align=0x20 size=0x1700000 mallocCtl=0x2c7ed8
[r010:dlmalloc]   source=0x1198d8 nb=0x1700040 top=0x0 mmapLim=0xffffffff
[r010:alloc-fail] want=0x20     heapBase=0x0 heapEnd=0x1700000 heapSize=0x1700000 used=0x0 freeHead=0x0 freeCount=1 usedCount=0
[r010:alloc-fail] want=0x364000 heapBase=0x0 ... freeHead=0x0 freeCount=1 usedCount=0
[r010:alloc-fail] want=0x100000 heapBase=0x0 ... freeHead=0x0 freeCount=1 usedCount=0
[r010:mgr-create] source=0x1231d4 mgrBefore=0x0
[r010:rec-init]   a0=0x0 mgr=0x0
[r010:detach]     rec=0x380 pool=0x0 key=0x39 parent=0x0 child=0x3e next=0x0 flags=0x8
```

実行 trace（run33）: `0x11f620 -> 0x11f570 -> 0x11eb30 -> 0x11a700 -> 0x28ff40 -> 0x119830 -> 0x119cb8 -> 0x11f5ac`。`func_119CB8` は `sys_alloc`（`func_119A60`）・`func_11C270`・guest `sbrk`（`func_102E60`）を経由せず caller へ戻っている。

### 静的確定

- `func_11F210` の確保アルゴリズム（`0x11f210-0x11f530`）:
  - `lw $s1, -0x7714($v0)`（`0x3088EC`）で free list head を読み、**0 なら即失敗**（`0x11f278` の `beqz $s1, → 0x11f498`）。
  - そうでなければ free list を辿り、`needed = align_pad(size) + pad + 0x20` がブロックサイズより小さいものだけ採用。
  - 失敗時は `0x11f498` で `$s0 == 0` → `func_11EB00`（`[0x3088D8] - [0x3088DC]` = 残容量）→ `func_105448`（書式 `0x2EFBF0`）→ `func_27EE10(0,1)` の OOM 報告経路へ落ち、0 を返す。
- heap 制御 block（`0x3088D0` 開始、`func_11EB30(0x3088D0, 0x4C)` でクリア）:
  - `0x3088D0` = arena base、`0x3088D4` = arena end、`0x3088D8` = arena size、`0x3088DC` = 確保済み合計
  - `0x3088E8/EC/F0` = free list `{tail, head, count}`、`0x3088F4/F8/FC` = 確保済みブロック list
  - `gp-0x7CE8`（`0x2C2188`）= アラインめま counter、`gp-0x7CF0`（`0x2C2180`）= 呼び出し counter
- `func_11F570`（heap init、`0x11f570-0x11f620`）: `func_11EB30(0x3088D0, 0x4C)` → `[0x3088D8] = size` → `func_28FF40(size)` → `[0x3088D0] = 返り値`、`[0x3088D4] = 返り値 + size` → free/used list 初期化 → **返り値 0 のまま** `0x8($s1)` / `0xC($s1)` を書き、`func_11F6A0(0x3088E8, 0)` で「アドレス 0 のブロック」を free list に登録する。**NULL 検査が無い**。
- 呼び出し経路は原本どおり: `sub_00123020` は `0x123020-0x1231e4` が直線列で、`0x1230b4` の `jal func_120210`（heap init）を飛ばす分岐は存在しない。`func_1CEC50` は `0x1231d4`。
- guest `sbrk`（`sub_00102E60`）: cursor `[0x2C4B0C]`（ELF 初期値 `0x39B100`）に要求量を足した値が `func_102740` = **syscall 0x3E `EndOfHeap`** の返り値を超えると `-1`（MORECORE_FAILURE）を返す。
- dlmalloc の静的状態（ELF `.data` @ `0x2C7ED8`）: `[0x2C81C8] = 0x2C7ED8`（self 参照）、bins 自己リンク @ `0x2C81D8`、`[0x2C81E0] = 0x2C81D8`、`[0x2C81DC] = 0`、`[0x2C85F0] = 0xFFFFFFFF`。

## 2. PS2 本来の動作

- ゲームは起動時に syscall `0x3D SetupHeap(base = ELF segment end `0x39B100`, size = `0xFFFFFFFF`)` を呼び、**「イメージ末尾から RAM 末尾まで」を heap として宣言**する（`sub_00100008@0x1001e4`）。
- その後の確保は guest 側の dlmalloc（state @ `0x2C7ED8`）が管理し、不足時は `sys_alloc` → `func_11C270` → `func_102E60`（`relative_hbrk`）が syscall `0x3E EndOfHeap` を上限に bump する。
- 32 MB 環境では heap 領域は `0x39B100 .. 0x2000000`（約 26.4 MB）。ゲームの heap 要求総量は `0x530000 + 0x1700000 = 0x1C30000`、cursor 終端 `0x39B100 + 0x1C30000 = 0x1FB1100` で、**0x2000000 に収まる**。

## 3. 現在の移植側の動作

- `Kernel/Syscalls/System.cpp:567 SetupHeap` は `size == 0xFFFFFFFF` を特別扱いせず、上限を **`kDefaultGuestHeapEnd = 0x01F00000`（31 MB）に固定**する（`System.cpp:575-587`）。
- `configureGuestHeap(base, limit)` は `m_guestHeapEnd = base`（`ps2_runtime.cpp:2060-2062`）とし、`guestHeapEnd()` は実際に確保が進むまで base のまま（= **サイズ 0**）。`EndOfHeap` は `guestHeapLimit()` を返すので上限自体は 0x1F00000。
- その結果、移植側が認める heap 終端は `0x1F00000` で、ゲームの要求終端 `0x1FB1100` より **0xB1100（725,504 B）小さい**。

## 4. 不一致が生じている箇所

| 項目 | PS2 本来 | 移植側 | 影響 |
|---|---|---|---|
| `SetupHeap(size = -1)` の意味 | RAM 末尾まで | `0x01F00000` 固定 | heap 終端が本来より 1 MB 小さい |
| heap 終端 | `0x2000000` 相当 | `0x1F00000` | `0x1FB1100` の要求を収容できない |
| `guestHeapEnd()` | （相当概念なし） | base と同一（サイズ 0） | 専用 API 経由でない確保と整合しない |
| dlmalloc の top | morecore 後に実 chunk | bins sentinel（サイズ 0）のまま | morecore 経路が起動していない |

**注意**: 今回の実行では `sbrk` 自体が呼ばれていない。したがって「上限 0x1F00000 では収容不足」は **同じ経路上の 2 番目の欠陥** であり、今回観測した失敗の直接トリガーは dlmalloc が `sys_alloc` へ到達する前に 0 を返している点である。この 2 つのどちらが先に効いているかは未確定。

## 5. 最小限の修正案（未実施）

1. `SetupHeap` の `size == 0xFFFFFFFF` を「RAM 末尾まで」として扱う。`kDefaultGuestHeapEnd` を `std::min<uint32_t>(PS2_RAM_SIZE, ...)` 基準に変更し、`heapLimit = PS2_RAM_SIZE`（0x2000000）相当にする。変更箇所は `System.cpp:575-587` の定数と分岐 1 箇所のみ。
2. `EndOfHeap` の返り値を `guestHeapLimit()` のまま維持し、`guestHeapEnd()` を heap 上限と混同している呼び出しがないか `ps2_runtime.cpp` 側を確認する（`configureGuestHeap` の `m_guestHeapEnd = base` は「現在位置」の意味なので変更しない）。
3. 上記 1 だけで `func_11F530(0x3E0)` が成功するかを実測で確認する。成功しない場合は dlmalloc の top 初期化（`init_av` 相当）が実行されているかを追加観測で確定してから次の修正案をたてる。

## 6. 影響範囲

- 変更対象は移植側 `Kernel/Syscalls/System.cpp` の `SetupHeap` / `EndOfHeap` の 2 関数（guest 生成物・ELF・IRX・スケジューラは変更しない）。
- guest 側の全 heap 確保量に影響する（`func_11F210` 系 117 sites、dlmalloc 経由の確保すべて）。
- `0x1F00000 .. 0x2000000` の 1 MB が guest heap に開放される。EE stack は `0x1FDBFF0 .. 0x1FDFFF0` 付近で観測されており、`0x1F00000` 超えの heap 使用と重ならないかを `EndOfHeap` 上限と stack 下限の実測で確認する必要がある。

## 7. 回帰リスク

- heap 上限拡大により、本来は確保失敗して分岐していたコードが確保成功側へ進む。ゲーム側の OOM 分岐（`func_105448` / `func_27EE10`）に依存していた挙動が変わる。
- `0x1F00000` 超の RAM 使用が VU micro / IOP DMA 領域と衝突する可能性がある（未確認）。
- `SetupHeap` は起動時に 1 回だけ呼ばれており、他の呼び出し元（`sub_00103538@0x103760`）は未実行。影響は単発。

## 8. 修正後の検証方法

1. `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner` で増分再ビルド。
2. 既存診断（`[r010:heap-init]` / `[r010:arena]` / `[r010:dlmalloc]` / `[r010:alloc-fail]` / `[r010:mgr-create]` / `[r010:rec-init]` / `[r010:detach]`）をそのまま使って実行。
3. 合格条件:
   - `[r010:heap-init]` の後の arena 返り値が非 0（`[0x3088D0] != 0`）
   - `[r010:alloc-fail]` が 0 件
   - `[r010:mgr-create] mgrBefore` と `[r010:rec-init] mgr` が非 0
   - `[r010:detach] pool` が非 0、`sub_001CDD40` の循環が消える
4. 失敗条件が残る場合は `[0x2C81E0]`（dlmalloc top）と `[0x2C81DC]`（top size）、`func_11A7C0` 到達を診断追加して dlmalloc 内部を確定する。

## 9. 未確定事項（次に必要な最小調査）

- `func_119CB8` が `nb = 0x1700040` で `sys_alloc`（`0x11a050`）へ進む前に 0 を返す分岐。`nb = 0x530040` では memalign 側 `0x1199dc` まで到達しており、失敗はサイズ依存。
- `nb = 0x530040`（0x530000 要求）の返り値が実際に非 0 だったか。
- dlmalloc の top（`[0x2C81E0]`）と top size（`[0x2C81DC]`）の実行時値。
- `[0x2C85F0] = 0xFFFFFFFF` の意味（mmap 上限か max_n_mmaps か）。

## 関連

- `docs/ai/known-issues/KI-20261126-13-ps2entryrunner-chain-walk-hang.md`
- `docs/ai/tasks/2026-11-26-r010-architecture-decision.md`
- 診断ログ: `scratch\ps2EntryRunner_run30_heap.txt` / `run31_sbrk.txt` / `run32_chain.txt` / `run33_unlock.txt`
- 診断コード: `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_runtime.cpp`（`dispatchGuestBranch` 内の観測専用ブロック、git 管理外）
