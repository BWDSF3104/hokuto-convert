# KI-20261126-14: 移植側 heap 上限 `0x1F00000` がゲームの要求終端 `0x1FB1100` より小さい

**Status**: Resolved for R010 heap blocker（移植側 heap end `0x2000000` / async callback stack floor `0x1F00000` で初期 24 MB 確保と record manager 生成は通過。ゲスト dlmalloc スタブ化 KI-20261127-15 は技術的残存問題として維持）

## 現象

`ps2EntryRunner` の boot 中に `SetupHeap` が「RAM 末尾まで」を意味する `size = 0xFFFFFFFF` で呼ばれるが、移植側は上限を `0x01F00000` に固定する。ゲームの heap 要求総量はこの上限を超す。

## 実測（run30〜run33）

```text
[SetupHeap] base=0x39b100 alignedBase=0x39b100 size=0xffffffff runtimeBase=0x39b100 runtimeEnd=0x39b100
[r010:arena]  source=0x28ff44 align=0x20 size=0x530000   mallocCtl=0x2c7ed8
[r010:arena]  source=0x28ff44 align=0x20 size=0x1700000  mallocCtl=0x2c7ed8
[r010:heap-init] source=0x11f620 want=0x1700000 heapBase=0x0 heapSize=0x0
```

- guest `sbrk`（`sub_00102E60`）の cursor 初期値 `[0x2C4B0C] = 0x39B100`（ELF 静的値）。
- 要求総量 `0x530000 + 0x1700000 = 0x1C30000` → 要求終端 `0x39B100 + 0x1C30000 = 0x1FB1100`。
- 移植側の上限 `0x1F00000` との差 = **`0xB1100`（725,504 bytes 不足）**。
- `runtimeEnd=0x39b100` = base と同一 → 移植側が把握している heap 領域のサイズは **0**。

## 移植側の該当コード

- `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/Kernel/Syscalls/System.cpp:575-587`
  - `static constexpr uint32_t kDefaultGuestHeapEnd = 0x01F00000u;`
  - `if (heapSize != 0u && heapSize != 0xFFFFFFFFu)` の条件で **`0xFFFFFFFF`（残りの RAM 全て）が size 計算から除外される**。
  - `heapLimit` は `kDefaultGuestHeapEnd` に固定。
- `System.cpp:611 EndOfHeap` は `runtime->guestHeapLimit()` を返す（= `0x1F00000`）。
- `ps2_runtime.cpp:2060-2062` / `configureGuestHeap`（`:2200`）は `m_guestHeapEnd = base` で設定し、`guestHeapEnd()`（`:2366`）は実際に確保が進むまで base のまま。

## PS2 本来との対応

- ゲームは syscall `0x3D SetupHeap(base = ELF segment end `0x39B100`, size = `0xFFFFFFFF`)` で「イメージ末尾から RAM 末尾まで」を宣言している（`sub_00100008@0x1001e4`）。
- 32 MB 環境なら heap 終端は `0x2000000` 相当で、要求終端 `0x1FB1100` は収まる。
- guest `sbrk`（`sub_00102E60`）は `EndOfHeap()` を上限に bump するため、移植側の `EndOfHeap` 返り値が直接の上限になる。

## 未確定（直接トリガーではない可能性）

- 今回の実行では `sbrk`（`func_102E60`）・`func_11C270`・`sys_alloc`（`func_119A60`）は **0 件**。guest dlmalloc（`func_119CB8`、`nb = 0x1700040`）は morecore へ到達せずに 0 を返している。
- したがって「上限不足」は同一経路上の 2 番目の欠陥であり、**先に効いているのは dlmalloc 内部の失敗分岐**の可能性が残る。
- `nb = 0x530040`（0x530000 要求）では memalign 側 `0x1199dc` まで到達しており、失敗はサイズ依存。この要求の返り値が実際に非 0 だったかは未観測。

## 次に必要な観測

- `[0x2C81E0]`（dlmalloc top）と `[0x2C81DC]`（top size）の実行時値。住所は `docs/ai/reference/guest-heap-allocator-layout.md` §3。
- `func_11A7C0`（dlmalloc の lock/初期化 call）到達確認。
- `[0x2C85F0] = 0xFFFFFFFF` の意味（mmap 上限か max_n_mmaps か）。

## 修正判断

- 最小案と影響範囲・回帰リスク・検証方法は `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md` §5〜§8。
- **修正は未実施**。実施には別途判断が必要（heap 容量を根拠なく増やさない、という指示を維持）。
- 隔離検証 run36 / run40 では、移植側 heap 上限を `0x2000000` にし、async callback stack floor を `0x1F00000` へ分離した場合に初期 24 MB 確保が成功した。実測終端は `0x1FCB180` で、callback top `0x1FDC000` より下。詳細は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §10 / §14。

## 静的 helper 追記（2026-11-27）

- `func_102E60` の heap expand 候補は、interrupt disable 中に global `0x2C4B0C` を読み、`func_102740` で heap top を進め、必要なら `func_1188A8` で error block を作り、`0x2C4B0C` を更新する。
- `func_102740` は syscall `$v1=0x3E` / `$v1=0x3F` を呼ぶ wrapper group 候補。
- `func_1188A8` は `gp-0x7E38` の file system state から callback list を walk し、`gp-0x7E38+0x3C` callback を呼ぶ error/callback helper 候補。
- `func_11C270` は `0x39B09C` を経由して `func_102E60` を呼ぶ heap/file request helper 候補。
- `func_11A7C0` / `func_11A818` は `gp-0x79D0`, `gp-0x79CC` を使い `func_103230`, `func_10C9A0`, `func_10C9F0` を呼ぶ lock/heap helper 候補。
- `func_11ECD0` は `gp-0x7714` free list を walk して隣接 free block を結合する heap coalescing helper 候補。
- `func_11EE50` は `gp-0x7CF0` を decrement し、size に応じて `func_11F630` で free list から block を外す free helper 候補。

## run57 / run58 での heap 状態（2026-11-27）

- `scratch\r004_gen_diag15_run57_summary.txt` と `scratch\r004_gen_diag16_run58_summary.txt` で `alloc_fails=0`, `heap_guards=0`, `mgr_create=1` を確認。
- run57 / run58 では `[r010:mgr-create]` 後に `[r010:rec-init]` が non-zero manager で実行され、record manager NULL 循環は再現していない。
- これは caseB heap 条件（guest heap end `0x2000000`, callback floor `0x1F00000`）が初期 heap 確保を通過させている強い証拠。ただし file open/read や DMA で追加確保が発生した場合の上限不足が再発するかは未確認。次は asset read / DMA 完了後の heap 使用量と `alloc-fail` / `heap-guard` を継続監視する。

## 関連

- `docs/ai/known-issues/archive/KI-20261126-13-ps2entryrunner-chain-walk-hang.md`
- `docs/ai/reference/guest-heap-allocator-layout.md`
- `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md`
- `docs/ai/tasks/archive/2026-11-26-r010-architecture-decision.md`
