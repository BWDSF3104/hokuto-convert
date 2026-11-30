# R010 heap 確保失敗の dlmalloc / Ghidra 解析

**Status**: 進行中（R010 heap blockerはrun91/diag100で解消。案B相当0x2000000採用、残は最終margin記録と正式採用判断）
**Next Action**: diag100以降のheap-callback-summary最終marginを恒久観測表へ転記し、正式採用判断をdocsへ反映。
**Date**: 2026-11-27

## 意図 / 背景

導入済みの Ghidra 12.2 + Emotion Engine: Reloaded v2.1.39 を使い、R010 の record manager 生成失敗（heap 確保失敗）の直接原因を特定する。原因解析と修正案提示までとし、原因確定前に実装変更は行わない。

## 調査結果 / 変更内容

### 直接原因（確定）

ゲスト ELF の dlmalloc `malloc`（0x119CB8）と `sys_alloc`（0x119A60）は、ビルド済み生成物では**再コンパイルされた命令列ではなく PS2Recomp のホスト側スタブ**に差し替えられている。

- `scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/ps2_recompiled_functions.cpp:101350`
  ```cpp
  void sub_00119CB8_0x119cb8(...) { ctx->pc = getRegU32(ctx, 31); ps2_stubs::malloc_r(...); }
  ```
  直前には `ps2_stubs::malloc_extend_top`（0x119A60 相当）も同じ形。隣接する `mbtowc_r` / `memchr` / `memcmp` / `memcpy` / `memmove` もスタブ。
- `ps2_stubs::malloc_r` は `runtime->guestMalloc(size)` を呼ぶだけ（`Kernel/Stubs/Compatibility.cpp:58-63`）。`malloc_extend_top` は常に 0 を返す（同 65-69）。
- `PS2Runtime::allocateGuestBlockLocked`（`ps2_runtime.cpp:2187`）は `m_guestHeapBlocks` の空きブロックからしか確保しない。上限は `kGuestHeapHardLimit = 0x01F00000`（`ps2_runtime.cpp:97`）で `clampGuestHeapLimit` が clamp する。
- 実測 `[SetupHeap] base=0x39b100 alignedBase=0x39b100 size=0xffffffff runtimeBase=0x39b100 runtimeEnd=0x39b100`（run34:50）。初回 `guestMalloc` 時に `ensureGuestHeapInitializedLocked` → `clampGuestHeapLimit(0)` = 0x1F00000 で単一ブロック `0x39B100..0x1F00000` = **0x1B64F00** になる。
- ゲームの確保要求合計 `0x530040 + 0x1700040 = 0x1C30080` > 0x1B64F00。5.3 MB 確保後の最大空き 0x1634EC0 は 24 MB 要求 0x1700040 に **0xCB180 不足** → `allocateGuestBlockLocked` が 0 を返す。値の導出と前提は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §9。

### 実行時証拠（run34 / run35）

- `[r010:dlmalloc] nb=0x530040 top=0x2c81d8 topSize=0x0 binMap=0x0 w2C85F0=0xffffffff sbrkCur=0x39b100`
- `[r010:dlmalloc] nb=0x1700040`（同一状態）→ `[r010:dl-return] source=0x119a04 v0=0x0`（memalign func_1196E0 が 0 を返す）
- dlmalloc の状態は失敗前後で**一切変化しない**（top / top size / binmap / sbrk cursor すべて初期値）
- `[r010:sys-alloc]`（0x119A60）/ `[r010:hbrk]`（0x11C270）/ `[r010:sbrk]`（0x102E60）は 0 件。移植側に追加した `[r010:EndOfHeap]` ログも 0 件 → **ゲストの `sbrk` / `EndOfHeap` syscall は一度も実行されていない**
- `[r010:dl-trace]`（malloc のアドレス範囲 0x119CB8..0x11A3A0 内から dispatch された全分岐）が **0 件** → ゲスト malloc 本体は実行されていない（スタブ化の直接証拠）
- memalign の unlock（0x1199dc）は 5.3 MB 要求でのみ発火 → スタブ `malloc_r` は 5.3 MB に成功し 24 MB に失敗した

### Ghidra で確定した静的構造（スタブ化以前の実物）

- dlmalloc 状態: state base `0x2C7ED8`、`array` 自己参照 `[0x2C81C8] = 0x2C7ED8`、**top = `[0x2C81E0]`**、top size = `[top+4] = [0x2C81DC]`、binmap = `[0x2C81DC]`（top size と同一語）、bins base = `0x2C81D8`（`bin_at(i) = 0x2C81D8 + 8*i`、fd = +8、bk = +0xC、空判定 `bk == bin_at(i)`）。ELF 上は全 bin 自己連結・binmap 0・top size 0（未拡張の初期状態）。
- `malloc` の要求 0x1700050 に対する静的経路: `0x119cf8 → 0x11a298`（bin index 計算）→ `0x11a348/0x11a358/0x11a368/0x11a37c/0x11a390` の比較列（delay slot `_li t0,0x7e` で **t0 = 0x7E**）→ `0x11a2b4`（`t5 = 0x2C85C8`）→ bin 空 → `0x119d74`（unsorted bin 空）→ `0x119e6c`（binmap 検索、binmap=0）→ `0x119ffc`（top 参照、top size 0 < nb）→ `0x11a03c bne → 0x11a050 jal func_119A60`（sys_alloc）。
- `sys_alloc`（0x119A60）: `[0x2C85F0] == -1` のため `0x119ad0 beq → 0x119af4 jal func_11C270`（hbrk）。`hbrk`（0x11C270）: `jal func_102E60`（sbrk）。`sbrk`（0x102E60）: `0x102eb0 jal func_102740`（syscall 0x3E EndOfHeap）で上限を取得し、`cursor + want > end` なら errno 12 で -1。
- 生成コード（`ps2recomp_out` 側）では `jal` は `dispatchGuestBranch(... DirectCall, "JAL")` 経由。したがって sys_alloc / hbrk / sbrk の観測は可能であり、0 件という結果は有効。
- Ghidra と PS2Recomp の関数境界差: Ghidra は `0x11f570..0x11f620` を `FUN_0011f620` に含める。境界ではなく命令アドレスで照合した。

### 背景要因（直接原因とは別に存在する欠陥）

移植側は `SetupHeap` で `kDefaultGuestHeapEnd = 0x01F00000` を使い、`kGuestHeapHardLimit` も 0x1F00000。PS2 実機の heap 終端（32 MB = 0x2000000）より 0x100000 小さい。ゲームの要求終端（memalign オーバーヘッド込み）`0x1FCB180` を収容できない。ただし今回の実行ではゲストの `sbrk` / `EndOfHeap` が一度も呼ばれていないため、この上限は**スタブ経由の確保経路上の 2 番目の欠陥**であり、直接トリガーはスタブ化＋ブロック不足。

### 修正案（隔離検証実施済み・mainline統合は判断待ち）

1. `ps2_stubs::malloc_r` 経由の確保をやめ、ゲスト dlmalloc 本体（0x119CB8 / 0x119A60 / 0x11C270 / 0x102E60）を実際に再コンパイルされた命令列で実行させる（スタブ対応表から該当アドレスを除外）。ゲスト自身の `sbrk` → `EndOfHeap` 経路が復旧する。
2. 移植側上限を PS2 実機値へ引き上げる: `kGuestHeapHardLimit` と `SetupHeap` / `EndOfHeap` の `kDefaultGuestHeapEnd` を 0x2000000 に。要求終端 0x1FCB180 が 0x34E80 の余裕で収まる（§9 検証値）。
3. 1 と 2 は独立。隔離検証の結果、1 のみでは `sbrk` 上限 `0x1F00000` で失敗、2 のみでは確保成功、1+2 単純併用ではゲスト `sbrk` 終端 `0x2010000` が RAM 上限 `0x2000000` を超過して失敗。現時点の採用候補は 2 単独（heap limit 0x2000000 / callback floor 0x1F00000 分離）。1 の併用には sbrk オーバーヘッド原因の追加解決が必要。

副作用リスク: 32 MB 前提のゲストコードは RDRAM 残りの使用可能領域を減らす。`guestFree` / `guestMalloc` のブロック分割と既存の `0x182327C` target-candidate 監視、Phase06 / GGPO 側の確保順序への影響を確認する必要がある。

## Verification

- `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner`（診断追加 2 回）
  - `scratch\build_r010_dlstate.log` → 成果物 56,300,544 B（2026-11-27 1:37:20）。警告は既存の `LNK4006`（raylib/user32）と `LNK4088`（/FORCE）のみ。
  - `scratch\build_r010_dltrace.log` → 成果物 56,301,056 B（2026-11-27 1:49:48）。error 0 件。
- run34 `scratch\ps2EntryRunner_run34_dlstate.txt`（5,342,721 B）: `[r010:dlmalloc]` 2 件・`[r010:dl-return]` 1 件・`[r010:sys-alloc]`/`[r010:hbrk]`/`[r010:sbrk]`/`[r010:EndOfHeap]` 0 件。
- run35 `scratch\ps2EntryRunner_run35_dltrace.txt`（2,128,248 B）: `[r010:dl-trace]` **0 件**（malloc 範囲内からの dispatch が存在しない）。
- Ghidra headless（`-noanalysis`・DumpRange.java）: `scratch\ghidra_dump_119cb8.txt`、`scratch\ghidra_dump_119a60.txt`、`scratch\ghidra_dump_11c270.txt`、`scratch\ghidra_dump_102e60.txt`。
- `python tools\analysis\r010_elf_malloc_state.py`（0x2C8180..0x2C8700 の静的値）: bins 全自己連結・binmap 0・top = 0x2C81D8。
- 案 B 単独隔離検証 run36: `scratch\ps2EntryRunner_run36_case_b.txt`。合格: `[r010:dl-return] v0=0x8cb140`、`[guestMalloc:target-candidate] heapEnd=0x1fcb180`、`[r010:mgr-create]`、`[r010:alloc-fail]` 0 件、`[r010:heap-guard]` 0 件、tick 15960 到達。失敗点: `Return target=0x0` と `gsw=0` / `vif=0` は残る。詳細は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §10。
- 案 A 単独隔離検証 run37: `scratch\r010_case_a_run37b.log`。合格: `[r010:dl-trace]`、`[r010:sys-alloc]`、`[r010:hbrk]`、`[r010:sbrk]`、`[r010:EndOfHeap]` を観測し、ゲスト dlmalloc 経路が復旧。失敗点: 24 MB 要求で `heapNew=0x2010000` が `runtimeLimit=0x1f00000` に阻止され、`[r010:dl-return] v0=0x0` と `[r010:alloc-fail]` 8 件。詳細は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §11。
- 案 B + 案 A 組み合わせ隔離検証 run38: `scratch\r010_combo_run38.log`。合格: `EndOfHeap ret=0x2000000`、ゲスト dlmalloc / sbrk 経路復旧、`heap-guard` 0 件。失敗点: 24 MB 要求で `heapNew=0x2010000` が `0x2000000` を `0x10000` 超過し、`dl-return v0=0x0` と `alloc-fail` 8 件。詳細は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §12。
- 案 B 副作用レビュー: run36 / run38 / run40 の既存ログと scratch ソースから、heap/callback 重複は条件付き、callback floor 分離は必須、guestMalloc/guestFree 分割結合は限定的に問題なし、target-candidate 監視は影響なし、Phase06/GGPO 確保量と guard 挙動は未確認と分類。詳細は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §13。
- case B + task queue watch run40: `scratch\r004_caseb_watch_run40.log`。合格: `dl-return v0=0x8cb140`、`mgr-create`、`alloc-fail` 0 件、`heap-guard` 0 件、callback floor `0x1f00000` 維持、tick 9120 到達。失敗点: `0x2FC3AC` / `0x2FC3B0` への non-zero write 未観測、`gsw=0` / `vif=0` 継続。詳細は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §14 と `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md` の run40 節。
- 未確認点: 案 B 正式採用時の heap limit / callback floor 分離の最小実装副作用レビュー、案 A 併用に必要な sbrk オーバーヘッド原因、`0xB100` 要求（`sub_001CEC50` 側）の確保先と R010 への寄与。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
