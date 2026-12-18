# R010 heap 確保失敗: ゲスト dlmalloc のスタブ化と移植側 heap 上限

**Date**: 2026-11-27
**Status**: 案B 正式採用済み（2026-12-05・§17）。原因確定・実装済み（mainline 定数は §17 正典）
**Related**: `docs/ai/tasks/2026-11-27-r010-heap-dlmalloc-ghidra.md`, `docs/ai/known-issues/KI-20261126-14-port-heap-limit-0x1f00000-below-game-demand.md`, `docs/ai/known-issues/KI-20261127-15-guest-dlmalloc-replaced-by-host-stubs.md`, `docs/ai/reference/guest-heap-allocator-layout.md`

## 1. ヒープ初期化から失敗までの確保経路

```
sub_00123020:0x1231d4 → sub_001CEC50
  → func_11F530(0x3E0) = func_11F210(0x3E0, 0x20)
      失敗条件: free list head [0x3088EC] == 0（0x11f278 beqz → 0x11f498）
    → free list 空の理由: arena base [0x3088D0] == 0
      → func_11F570 が arena 0x1700000 を要求
        → func_28FF40 → func_1196E0（memalign, 0x1196e0..0x119a08）
          → 0x1198d8 jal func_119CB8（dlmalloc malloc）
            → 生成物では ps2_stubs::malloc_r → PS2Runtime::guestMalloc
              → allocateGuestBlockLocked が空きブロック不足で 0 を返す
          → memalign は 0x1199e8 経路（unlock 0x1199dc を飛ばす）で 0x119a04 から 0 を返す
        → func_11F570 は返り値 0 を NULL 検査せず func_11F6A0(0x3088E8, 0) で登録
          → freeCount=1 かつ freeHead=0（実測と一致）
    → func_11F210 失敗 → func_1CEC50 が確保結果を NULL 検査せず保存
      → NULL manager 参照で無限ループ（KI-20261126-13）
```

## 2. dlmalloc の内部状態と失敗条件

静的（ELF `.data`）:

| 項目 | 住所 | 値 |
|---|---|---|
| state base | `0x2C7ED8` | `array` 自己参照 `[0x2C81C8] = 0x2C7ED8` |
| top | `[0x2C81E0]` | `0x2C81D8` |
| top size | `[top+4]` = `[0x2C81DC]` | `0` |
| binmap | `[0x2C81DC]` | `0`（top size と同一語） |
| bins | `bin_at(i) = 0x2C81D8 + 8*i`、fd = +8、bk = +0xC | 全 bin 自己連結（空） |
| misc | `[0x2C85F0]` | `0xFFFFFFFF`（sys_alloc で -1 比較。-1 のとき sbrk 量を丸めずに hbrk へ） |

実行時（run34、失敗前後で変化なし）: `top=0x2c81d8 topSize=0x0 binMap=0x0 w2C85F0=0xffffffff sbrkCur=0x39b100`。

ゲスト `malloc` の実物（Ghidra 解決値）は要求 0x1700050 に対して
`0x119cf8 → 0x11a298 → 0x11a348 → 0x11a358 → 0x11a368 → 0x11a37c → 0x11a390`（delay slot `_li t0,0x7e` で **t0 = 0x7E**）→ `0x11a2b4`（`t5 = 0x2C85C8`、bin 空）→ `0x119d74`（unsorted bin 空）→ `0x119e6c`（binmap 検索、binmap = 0）→ `0x119ffc`（top size 0 < nb）→ `0x11a03c bne → 0x11a050 jal func_119A60`（sys_alloc）へ進む。
`sys_alloc` は `0x119af4 jal func_11C270`（hbrk）、`hbrk` は `0x11c28c jal func_102E60`（sbrk）、`sbrk` は `0x102eb0 jal func_102740`（syscall 0x3E EndOfHeap）で上限を取り、`cursor + want > end` なら errno 12 で -1 を返す。

**この連鎖は実行時に一度も起動していない**（下記 6. の観測）。

## 3. 2 回目の確保 `0xB100` の影響

`sub_001CEC50` の disasm に `0xB100` は存在しない（`scratch\r010_dump_cec50.txt` に一致 0 件）。失敗観測で `func_11F210` に到達する要求サイズは `0x20`（arena 0x1700000 失敗後の初回要求）であり、`0xB100` は今回の失敗連鎖の上流ではない。確保先・用途は未特定のまま、R010 失敗への寄与は「なし（現段階の証拠では）」として扱う。

## 4. PS2 側と移植側の差異

| 項目 | PS2 実機 / ゲスト | 移植側（現状態） |
|---|---|---|
| `malloc` 0x119CB8 | ゲスト同梱 dlmalloc 本体（0x119CB8..0x11A3A0） | `ps2_stubs::malloc_r` へ置換（`src/runner/ps2_recompiled_functions.cpp:101350`） |
| `sys_alloc` 0x119A60 | dlmalloc `malloc_extend_top` → hbrk → sbrk | `ps2_stubs::malloc_extend_top`（常に 0 を返す、同 101344 付近） |
| heap 終端 | `SetupHeap` 後 `EndOfHeap` が返す実機値（32 MB = 0x2000000） | `kDefaultGuestHeapEnd = 0x01F00000`（`Kernel/Syscalls/System.cpp:575,615`）かつ `kGuestHeapHardLimit = 0x01F00000`（`ps2_runtime.cpp:97`） |
| 確保主体 | ゲスト dlmalloc が `sbrk` で拡張 | 移植側 `allocateGuestBlockLocked` が `m_guestHeapBlocks` の既存空きから分割 |
| 初回 heap 領域 | ゲーム要求 0x39B100 + 0x530000 + 0x1700000 = 終端 0x1FCB100（memalign オーバーヘッド込みで 0x1FCB180） | `0x39B100..0x1F00000` = 0x1B64F00（要求合計 0x1C30080 に **0xCB180 不足**。§9） |

`[SetupHeap] base=0x39b100 alignedBase=0x39b100 size=0xffffffff runtimeBase=0x39b100 runtimeEnd=0x39b100`（run34:50）。`configureGuestHeap` は end を base と同じ値に初期化し、実際の単一ブロックは初回 `guestMalloc` の `ensureGuestHeapInitializedLocked` → `clampGuestHeapLimit(0)` = 0x1F00000 で作られる。

## 5. 直接原因と背景要因の区別

- **直接原因**: ゲスト dlmalloc `malloc` / `sys_alloc` がホスト側スタブに置換されており、ゲームの 24 MB（0x1700040）要求が移植側 `allocateGuestBlockLocked` の空きブロック（0x1B64F00 から 5.3 MB 消費後）で満たせず 0 を返す。ゲスト自身の `sbrk` 拡張経路は存在しないのと同じ状態。
- **背景要因 1**: 移植側 heap 上限 0x1F00000 が PS2 実機 0x2000000 より 0x100000 小さく、ゲームの要求終端 0x1FCB180 を最初から収容できない（KI-20261126-14）。
- **背景要因 2**: `func_11F570` が arena 返り値の NULL 検査をせず、返り値 0 を「アドレス 0 のブロック」として free list に登録する（実測 `freeCount=1` / `freeHead=0`）。これが失敗を「free list 空」ではなく「head = 0 の幽霊ブロック 1 件」に変え、後続の NULL 参照無限ループに接続する。
- **切り分け**: 上限だけを 0x2000000 に上げても、確保主体がスタブのままだと要求合計 0x1C30080 は 0x39B100..0x2000000 = 0x1C64F00 に収まるため成功する可能性がある。逆にスタブ解除だけでは `sbrk` の上限チェックが 0x1F00000 のままなら同じ要求で失敗する。どちらが必須かは追加検証で確定する（未確定）。

## 6. 根拠となる命令アドレス・メモリ値・ログ

- `[r010:dl-trace]`（malloc のアドレス範囲 0x119CB8..0x11A3A0 から dispatch された全分岐）が **0 件**（run35、2,128,248 B 中）。ゲスト malloc 本体の最初の内部呼び出し `0x119cec jal func_11A7C0` は生成コードで `dispatchGuestBranch(... DirectCall, "JAL")` として emit されているため、本体が実行されていれば必ず 1 件以上出る。0 件はスタブ化の直接証拠。
- `[r010:sys-alloc]`（0x119A60）/ `[r010:hbrk]`（0x11C270）/ `[r010:sbrk]`（0x102E60）: 0 件。移植側 `EndOfHeap` ハンドラに追加した `[r010:EndOfHeap]` ログも 0 件 → ゲスト `sbrk` と syscall 0x3E は一度も実行されていない。
- `[r010:dlmalloc] nb=0x530040` → `[r010:dl-unlock] source=0x1199dc`（memalign の unlock、5.3 MB は成功）
- `[r010:dlmalloc] nb=0x1700040` → `[r010:dl-return] source=0x119a04 v0=0x0`（memalign が 0 を返す。unlock 0x1199dc は不発 = memalign の失敗 exit `0x1199e8` 経路）
- `[r010:alloc-fail] want=0x20 heapBase=0x0 heapEnd=0x1700000 heapSize=0x1700000 used=0x0 freeHead=0x0 freeCount=1 usedCount=0`
- dlmalloc 状態の失敗前後の同一値: `top=0x2c81d8 topSize=0x0 binMap=0x0 sbrkCur=0x39b100`
- 生成コードのスタブ化: `src/runner/ps2_recompiled_functions.cpp:101350`（`sub_00119CB8_0x119cb8` → `ps2_stubs::malloc_r`）、`Compatibility.cpp:58-69`（`malloc_r` / `malloc_extend_top`）、`ps2_runtime.cpp:2187-2198`（`allocateGuestBlockLocked` の size 0 / 空き不足で 0）、`ps2_runtime.cpp:97`（`kGuestHeapHardLimit = 0x01F00000`）
- 観測方法の注意（前回までの結論を修正する事実）: `dispatchGuestBranch` は生成コードが `dispatchGuestBranch(...)` として emit した分岐のみ観測する。`j`/`jal` が直接 C++ 呼び出しへ最適化された箇所は観測できない。ただし 0x1198d8 / 0x119cec / 0x119d44 / 0x11a050 / 0x11a0a4 は dispatch 経由であることを生成コードで確認済みなので、sys_alloc / hbrk / sbrk の 0 件は有効な証拠。

## 7. 最小限の修正案と副作用・互換性リスク

案 A（確保主体を戻す）: スタブ対応表から 0x119CB8 / 0x119A60（および 0x11C270 / 0x102E60 がスタブ化されている場合それら）を外し、ゲスト dlmalloc 本体を実行させる。`sbrk` → `EndOfHeap` 経路が復旧し、PS2 と同じ「ゲスト自身の heap 拡張」になる。
- リスク: ゲスト dlmalloc が確保する領域は移植側の `m_guestHeapBlocks` 管理外になり、`guestFree` / `guestMalloc` のブロック管理と二重管理になる。RDRAM 上の領域衝突（既存の `0x182327C` target-candidate 監視対象、Phase06 / GGPO 側の確保）を確認する必要がある。

案 B（上限を実機値へ）: `kGuestHeapHardLimit` と `SetupHeap` / `EndOfHeap` の `kDefaultGuestHeapEnd` を 0x2000000 に引き上げる。要求終端 0x1FCB180 が 0x34E80 の余裕で収まる（§9）。
- リスク: 32 MB 前提で RDRAM 上位領域の使用可能量が減る。スタック（`0x1FEFF80` 付近）や DMA / VU / GS バッファの配置との距離、`PS2_RAM_SIZE` 境界、`guestCalloc` の memset 範囲に影響しないか確認が必要。

案 C（失敗の伝播を止める）: `func_11F570` の返り値 0 を検出して arena 初期化を失敗として扱う。ただしこれはゲストコード変更であり、原因解決ではなく症状の局所化。現行の禁止事項（生成済み guest コード変更）に反するため採用しない。

推奨: **案 B を先に単独検証**（変更 2 定数・移植側のみ・ゲストコード不変）、成否を確認後に案 A の要否を判断する。

## 8. 未確定事項と追加検証方法

1. 案 B 単独で 24 MB 要求が成功するか。検証: `kGuestHeapHardLimit` / `kDefaultGuestHeapEnd` を 0x2000000 にした scratch ビルドで run36 を実行し、`[r010:dl-return] v0`、`[r010:alloc-fail]`、`[r010:mgr-create]`、hang signature の有無を確認する。
2. 案 A 単独で `sbrk` が 0x1F00000 上限で -1 を返すか。検証: 案 B を行わずスタブ対応表から 0x119CB8 / 0x119A60 を外して run37 を実行し、`[r010:sbrk]` / `[r010:EndOfHeap]` / `[r010:sys-alloc]` の発火と返り値を確認する。
3. `0xB100` 要求の確保先・用途（`sub_001CEC50` 以外の呼び出し元を含む逆引き）。検証: `tools/analysis/r006_callers.py` と Ghidra `R010Xrefs.java` で 0xB100 を即値に持つ命令を逆引きする。
4. `[0x2C85F0] = 0xFFFFFFFF` の意味（`max_n_mmaps` 相当か）。検証: Ghidra で 0x2C85E8 / 0x2C85F0 / 0x2C85F8 / 0x2C8600 を読む命令列を列挙する（sys_alloc の 0x119aa8 / 0x119ac8 / 0x119b54 / 0x119b5c）。
5. memalign（func_1196E0）の失敗 exit `0x1199e8` が unlock を飛ばすことの命令レベル確認（リーク有無の判断）。検証: Ghidra `DumpRange.java 1196e0 119a08`。

## 9. 数値の独立再検証（2026-11-27・コード変更なし）

移植側アロケータの実際の処理（`ps2_runtime.cpp`）を基準に再計算した。単純合計ではなく、アラインメントとブロック分割を反映している。

### アロケータの実際の挙動（コードで確認）

- `allocateGuestBlockLocked`（`ps2_runtime.cpp:2187-2259`）: `allocSize = alignGuestHeapValue(size, kGuestHeapDefaultAlignment)`。**ヘッダ・管理領域・予約領域は追加しない**。空きブロック内で `prefixSize`（アラインメント隙間）と `suffixSize`（残り）を free ブロックとして分割し、`{alignedAddr, allocSize, false}` を occupied にする。
- `kGuestHeapDefaultAlignment = 16`（`ps2_runtime.cpp:95`）。`normalizeGuestHeapAlignment` は `max(alignment, 16)`。`ps2_stubs::malloc_r` は `guestMalloc(size)` を既定 alignment で呼ぶ（`Compatibility.cpp:61`）→ 実効 alignment 16。
- `kGuestHeapHardLimit = 0x01F00000`（`ps2_runtime.cpp:97`）、`clampGuestHeapLimit(0)` は hardLimit を返す（`ps2_runtime.cpp:2118-2126`）。

### 要求サイズの実測値（ログ）

| 要求 | ゲーム側の arena 要求 | memalign が malloc へ渡すサイズ（`nb`） | オーバーヘッド |
|---|---|---|---|
| 1 | `0x530000` | `0x530040` | `+0x40` |
| 2 | `0x1700000` | `0x1700040` | `+0x40` |

`nb` は `[r010:dlmalloc]` の `$a1` 実測。`+0x40` は alignment `0x20`（`[r010:arena] align=0x20`）＋ dlmalloc memalign の最小チャンク余裕と整合するが、memalign 内部の式は未読（§8 5.）。**確保要求として扱うべき値は `nb` の方**であり、`0x530000` / `0x1700000` ではない。

### 再計算（`nb` と 16-byte アラインメント基準）

- 移植側 heap 領域: base `0x39B100`（16 倍数。`alignGuestHeapValue` で変化しない）、limit `0x1F00000` → 領域サイズ `0x1F00000 - 0x39B100 = 0x1B64F00`（28,724,992 B）。
- 要求 1: `align(0x530040, 16) = 0x530040`。`0x39B100` は 16 倍数なので `prefixSize = 0`、`allocEnd = 0x8CB140`、`suffixSize = 0x1B64F00 - 0x530040 = 0x1634EC0`。
- 要求 2: `align(0x1700040, 16) = 0x1700040`。`0x1700040 > 0x1634EC0` → `allocEnd > blockEnd` で continue → 空きなし → **返り値 0**。不足量 `0x1700040 - 0x1634EC0 = 0xCB180`（831,872 B）。
- 終端基準でも同一: 要求終端 `0x39B100 + 0x530040 + 0x1700040 = 0x1FCB180`、上限 `0x1F00000` との差 `0x1FCB180 - 0x1F00000 = 0xCB180`。
- 上限を `0x2000000` にした場合: 領域 `0x1C64F00`。要求 1 後 `suffix = 0x1734EC0 ≥ 0x1700040` → 成立。余裕 `0x1734EC0 - 0x1700040 = 0x34E80`（216,704 B）。終端基準 `0x2000000 - 0x1FCB180 = 0x34E80` で一致。

### 既存資料の数値の訂正

| 旧記載 | 訂正値 | 理由 |
|---|---|---|
| 領域サイズ `0x1B64EF0` | `0x1B64F00` | `0x1F00000 - 0x39B100` の計算誤り |
| 不足 `0xCB190` | `0xCB180` | 上記の差 16。ブロック分割計算と終端計算の両方で `0xCB180` に一致 |
| 要求終端 `0x1FB1100` | `0x1FCB100`（ゲーム要求のみ）/ `0x1FCB180`（`nb` 基準） | 加算誤り。かつ `nb` を使わない計算は memalign の `+0x40` を落としている |
| 案 B の余裕 `0x4EF00` | `0x34E80` | `0x2000000 - 0x1FB1100` の計算で、要求終端の誤りと `nb` 無視が重なっていた |

### 前提と未確認点（数値の信頼範囲）

- 前提 1: 要求 1 が `0x39B100` に `prefixSize = 0` で配置された。base が 16 倍数であることからコード上成立するが、移植側のブロック配置ログは未取得。
- 前提 2: 要求 2 の時点で要求 1 のブロックが occupied。失敗した事実から逆算すれば成立する（free になって coalesce していれば 0x1B64F00 が戻り 24 MB は収まる）。
- 未確認: 要求 1 / 2 以外の `guestMalloc` 呼び出し（`calloc` 系スタブや他の確保）が同一プールから先に領域を消費していた可能性。その場合不足量は `0xCB180` より大きい。**`0xCB180` は下限**。
- 未確認: memalign の `+0x40` が常に一定か（alignment 依存）。`[r010:arena]` の align が 0x20 以外の経路があれば `nb` が増える。
- したがって「0x2000000 で収まる」も上記の未確認点が同じ方向にずれた場合は成立しない。案 B の検証では移植側のブロック状態（`m_guestHeapBlocks` の内容と `allocEnd`）を実測して `0xCB180` / `0x34E80` を実測値へ置き換える必要がある。

## 10. 隔離検証 run36（案 B 単独・2026-11-27）

**実験状態**: scratch 内 PS2Recomp だけを一時的に変更し、実行後に baseline へ復元した。本流の git 追跡ファイルは変更していない。

### 基準状態

- baseline executable: `scratch\r010_baseline_ps2EntryRunner.exe`、56,301,056 bytes、2026-11-27 1:49:48。
- baseline vendor diff: `scratch\r010_baseline_heap_constants.diff`。
- baseline 定数: `kGuestHeapHardLimit = 0x01F00000`、`SetupHeap` / `EndOfHeap` の `kDefaultGuestHeapEnd = 0x01F00000`。
- callback stack 隔離 patch は baseline で適用済み。

### 実験変更

- `ps2_runtime.cpp`: `kGuestHeapHardLimit` を `0x02000000` に変更。
- `ps2_runtime.cpp`: async callback stack floor を heap hard limit から分離し、`kAsyncCallbackStackFloorLimit = 0x01F00000` を使用。これがないと `kGuestHeapHardLimit = 0x02000000` が callback floor にも波及し、`excludeAsyncCallbackStackRange` が無効化される。
- `ps2_runtime.cpp`: `allocateGuestBlockLocked` に `allocEnd > m_asyncCallbackStackTop` を skip する診断 guard を追加。
- `System.cpp`: `SetupHeap` / `EndOfHeap` の `kDefaultGuestHeapEnd` を `0x02000000` に変更。
- 実験 diff: `scratch\r010_case_b_vendor.diff`。

### ビルド

- build log: `scratch\build_r010_case_b.log`。
- 成果物: `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe`、56,301,568 bytes、2026-11-27 10:58:29。
- error 0 件。既存の `LNK4006` と `LNK4088` のみ。

### 実行結果

- run log: `scratch\ps2EntryRunner_run36_case_b.txt`。
- `PS2X_CALLBACK_STACK_DIAG=1` で実行。
- `[callback-stack:init]` は `callbackFloorLimit=0x1f00000 floor=0x1f00000 top=0x2000000`。
- `[callback-stack:exclude-applied]` は `base=0x1fe0000 end=0x1ff0000 newTop=0x1fe0000 floor=0x1f00000`。
- `[callback-stack:reserve]` は `oldTop=0x1fe0000 newTop=0x1fdc000 returnedSp=0x1fdfff0` を維持。
- `[SetupHeap] base=0x39b100 alignedBase=0x39b100 size=0xffffffff runtimeBase=0x39b100 runtimeEnd=0x39b100`。
- `[r010:arena]` は `size=0x530000` と `size=0x1700000` の両方を観測。
- `[r010:dlmalloc]` は `nb=0x530040` と `nb=0x1700040` を観測。
- `[guestMalloc:target-candidate] addr=0x8cb140 size=0x1700040 heapEnd=0x1fcb180` を観測。
- `[r010:dl-return] source=0x119a04 v0=0x8cb140` を観測。
- `[r010:alloc-fail]` は 0 件。
- `[r010:heap-guard]` は 0 件。
- `[r010:mgr-create] source=0x1231d4 mgrBefore=0x0` を観測。
- `[run:tick]` は tick 15960 まで継続。
- `EeScheduler:missing-target` は 1 件。`guest-branch:missing-target` は `Return target=0x0` 系として残る。
- `gsw=0` / `vif=0` は継続し、描画・IO の完全進行には至っていない。

### 判定

- 案 B 単独は、R010 の 24 MB arena 確保失敗を解消する技術的候補として有効。実測で `0x1700040` 要求が `0x8cb140` を返し、`func_11F210` 失敗を示す `[r010:alloc-fail]` が消え、`[r010:mgr-create]` に到達した。
- ただし案 B 単独でゲーム boot 完了や対戦到達は確認できていない。R010 の heap 確保失敗は解消したが、次の blocker は callback return target / GS・VU 進行側に残る。
- `kGuestHeapHardLimit` を単純に `0x2000000` へ上げるだけでは callback stack isolation を壊す。正式採用するなら heap limit と callback floor を分離する必要がある。
- 実験終了後に scratch vendor の該当変更を baseline へ復元し、baseline executable を `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` へ戻した。
- この結果は案 B の採用決定ではなく、案 B 単独検証の成功証拠として扱う。

## 11. 隔離検証 run37（案 A 単独・2026-11-27）

**実験状態**: scratch 内 PS2Recomp の recomp 側だけで `_malloc_r` / `malloc_extend_top` のスタブ化を解除し、生成コードを再生成して runner をビルドした。実行後に baseline へ復元した。

### 実験変更

- `ps2xRecomp/src/lib/ps2_recompiler.cpp` の `isStubFunction()` で `0x119CB8` と `0x119A60` を強制的に non-stub へ戻した。
- `scratch\ps2recomp_analyzer_jump_tables2_case_a.toml` で出力先を `scratch/ps2recomp_out_r010_case_a` に変更し、`ps2_recomp.exe` を再実行した。
- 生成物を `ps2xRuntime/src/runner/` と `ps2xRuntime/include/` に一時配置した。
- heap 上限は baseline の `0x01F00000` のまま。

### 生成結果

- log: `scratch\ps2recomp_stdout_r010_case_a.txt`。
- `Functions processed: 5613`, `recompiled: 5448`, `stubs: 157`, `skipped: 8`, `decode failures: 0`, `Unhandled instructions: 0`, `Warnings: 186`, `Errors: 0`。
- baseline analyzer 版の stubs `159` に対し `157` へ減少し、`_malloc_r` / `malloc_extend_top` のスタブ解除を確認。

### 実行結果

- run log: `scratch\r010_case_a_run37b.log`。
- `[r010:dl-trace]` が複数観測され、ゲスト dlmalloc 本体が実際に実行されている。
- `[r010:sys-alloc]`, `[r010:hbrk]`, `[r010:sbrk]`, `[r010:EndOfHeap]` が観測された。
- 24 MB 要求では `[r010:sbrk] want=0x1701000 heapCursor=0x90f000 heapNew=0x2010000 runtimeLimit=0x1f00000` となり、`[r010:EndOfHeap] ret=0x1f00000` で上限に阻止された。
- `[r010:dl-return] source=0x119a04 v0=0x0` を観測。
- `[r010:alloc-fail]` は 8 件。
- `[r010:mgr-create]` と `run:tick` は観測されるが、`gsw=0` / `vif=0` は継続。

### 判定

- 案 A 単独では、ゲスト dlmalloc / sys_alloc / hbrk / sbrk 経路は復旧するが、移植側 `EndOfHeap` 上限 `0x01F00000` が 24 MB 要求を阻止するため R010 の heap 確保失敗は解消しない。
- 案 B 単独は確保に成功し、案 A 単独は失敗した。したがって現段階では案 B が必須側、案 A は PS2 相当のゲスト sbrk 経路を復旧させる候補として位置づけられる。
- 案 A と案 B の組み合わせが最適かは未検証。次は案 B + 案 A の隔離検証、または案 B 採用時の最小実装候補を比較する。
- 実験終了後に `ps2_recompiler.cpp` の変更を revert し、baseline 生成物と baseline executable を復元した。

## 12. 隔離検証 run38（案 B + 案 A 組み合わせ・2026-11-27）

**実験状態**: 案 B の heap limit / callback floor 分離と、案 A の `_malloc_r` / `malloc_extend_top` non-stub 生成物を同時に適用した。実行後に baseline へ復元した。

### 実行結果

- run log: `scratch\r010_combo_run38.log`。
- `[r010:EndOfHeap] ret=0x2000000` を観測し、移植側上限は 0x2000000 になっている。
- ゲスト dlmalloc 経路は復旧し、`[r010:dl-trace]`, `[r010:sys-alloc]`, `[r010:hbrk]`, `[r010:sbrk]` を観測。
- 24 MB 要求では `[r010:sbrk] want=0x1701000 heapCursor=0x90f000 heapNew=0x2010000 runtimeLimit=0x2000000` となり、`0x10000` 超過で失敗。
- `[r010:dl-return] source=0x119a04 v0=0x0` と `[r010:alloc-fail]` 8 件を観測。
- `[r010:heap-guard]` は 0 件。

### 判定

- 案 B + 案 A の単純組み合わせでは、ゲスト dlmalloc の `sbrk` 要求終端 `0x2010000` が PS2 RAM 上限 `0x2000000` を超えるため失敗した。
- 案 B 単独は移植側 `allocateGuestBlockLocked` が `0x1700040` を `0x8cb140` に配置し、終端 `0x1FCB180` で成功した。案 A を併用するとゲスト dlmalloc 側の top / sbrk オーバーヘッドが増え、同じ 32 MB 境界に収まらない。
- したがって現段階の技術候補は「案 B 単独（heap limit 0x2000000、callback floor は 0x1F00000 へ分離）」が最も単純で有効。案 A は PS2 相当のゲスト allocator 経路を復旧させる別候補だが、併用には sbrk 要求の丸め・top 状態・heap base 配置の追加調整が必要。
- 正式採用は未決定。次は案 B 最小実装の副作用レビュー、または案 A 併用に必要な sbrk オーバーヘッド原因の静的解析。

## 13. 案 B 最小実装候補の副作用レビュー（run36 / run38 / run40 基準・2026-11-27）

**レビュー状態**: 既存ログと scratch 内ソースのみ。新規ビルド・新規実行・mainline 変更は行っていない。正式採用判断ではなく、採用候補の副作用分類。

### 最小変更候補

採用候補として分離すべき変更:

- `ps2_runtime.cpp`:
  - `kGuestHeapHardLimit` を `0x02000000` にする。
  - `kAsyncCallbackStackFloorLimit = 0x01F00000` を追加し、callback stack floor を heap hard limit から分離する。
  - constructor と `loadELF()` の callback floor 初期化で `kAsyncCallbackStackFloorLimit` を使う。
- `Kernel/Syscalls/System.cpp`:
  - `SetupHeap` / `EndOfHeap` の `kDefaultGuestHeapEnd` を `0x02000000` にする。

分離すべき診断・安全装置:

- `allocateGuestBlockLocked()` の `allocEnd > m_asyncCallbackStackTop` skip は、run36 / run40 では 0 件だが、heap と callback stack の重複を防ぐ安全装置として意味がある。正式採用時は「診断専用」か「常時 guard」かを明示する必要がある。

変更してはいけない候補:

- guest 生成コード、`ps2_recompiler.cpp` の stub 解除、scheduler 制御フロー、mainline vendor、Phase 06 / GGPO 側の前提。案 A 併用は `sbrk` 終端 `0x2010000` が RAM 上限を超えるため、現段階では最小実装から除外する。

### 副作用分類

| 項目 | 分類 | 根拠 | 残る条件 |
|---|---|---|---|
| heap 領域と callback stack 領域の重複 | 条件付き | run36 / run40 で heap 要求終端 `0x1FCB180`、callback top は exclude 後 `0x1FE0000`、初回 reserve 後 `0x1FDC000`、2 回目 reserve 後 `0x1FD8000`。`[r010:heap-guard]` 0 件。初回 reserve 後の heap 終端から callback top までの余裕は `0x1FDC000 - 0x1FCB180 = 0x10E80`。 | 後続 callback reserve で top がさらに下がり、future heap allocation が guard で失敗する可能性がある。`[callback-stack:reserve]` の `newTop` と `[r010:heap-guard]` を実測する。 |
| callback stack の floor / top / 予約処理 | 問題なし（case B 併用時） | run36 / run40 で `callbackFloorLimit=0x1f00000`、`exclude-applied newTop=0x1fe0000`、`reserve newTop=0x1fdc000` / `0x1fd8000`、`returnedSp=0x1fdfff0` / `0x1fdbff0`。 | `kGuestHeapHardLimit` だけ `0x2000000` に上げると callback floor も `0x2000000` になり exclusion が成立しない。floor 分離は必須。 |
| `guestMalloc` / `guestFree` のブロック分割・結合 | 問題なし（限定的） | `allocateGuestBlockLocked()` は header を追加せず prefix / suffix を free block として分割し、`freeGuestBlockLocked()` は adjacent free を coalesce する。case B は初期 free block 領域を `0x39B100..0x2000000` に広げるだけ。run36 / run40 で `alloc-fail` 0 件。 | 他の `guestMalloc` / `guestRealloc` が先に領域を消費した場合の不足量は未実測。ブロック状態ログがないため、将来の確保要求総量は未確認。 |
| `0x182327C` target-candidate 監視と heap guard | 問題なし | `guestMalloc()` の target-candidate 検査は `addr <= 0x182327C < addr + size` で独立。run40 で `addr=0x8cb140 size=0x1700040 heapEnd=0x1fcb180` を観測し、`0x182327C` を含む。heap guard は `allocEnd > callbackTop` の場合のみ skip。run36 / run40 で guard 0 件。 | guard を常時有効にする場合、callback top 付近の確保が失敗する可能性がある。失敗時の guest 側挙動を別途確認する。 |
| Phase 06 以降の GGPO / 状態保存 / 復元での確保領域不足 | 未確認 | 現段階の実測 heap 終端は `0x1FCB180`。hard limit `0x2000000` までの余裕は `0x34E80`、初回 callback reserve 後の callback top までの余裕は `0x10E80`。GGPO / 状態保存の追加確保量は未観測。 | 長時間 run、保存 / 復元相当操作、`[r010:alloc-fail]` / `[r010:heap-guard]` / `[callback-stack:reserve]` の同時観測が必要。 |
| 32 MB 境界に近い確保要求と失敗時挙動 | 条件付き | 案 B 単独では `0x1700040` 要求が `0x8cb140` で成功。案 A 併用では guest `sbrk` 終端 `0x2010000` が `0x2000000` を `0x10000` 超過して失敗。guard 導入時は callback top 超過確保が 0 返りになり得る。 | 正式採用時は「移植側 heap 上限 0x2000000」「callback floor 0x1F00000」「guard の挙動」を分離して決める。案 A 併用は sbrk page rounding 解決なしには採用しない。 |

### 最小実装に必要な変更箇所と保留箇所

必要:

- heap hard limit と syscall 側 default heap end を `0x2000000` に統一する。
- callback stack floor を `0x1F00000` に固定し、heap hard limit と共有しない。
- callback exclusion / reserve の logs を維持し、top が heap 終端を下回らないことを確認できる状態にする。

保留:

- `allocateGuestBlockLocked()` の guard を常時有効にするかは未決定。run36 / run40 では不要だったが、将来の確保要求増加に対する安全装置としては意味がある。
- 案 A の stub 解除は最小実装に含めない。併用する場合は `sys_alloc` の page rounding と guest dlmalloc top / sbrk 状態の追加解決が必要。
- Phase 06 / GGPO / 状態保存の確保量は未確認。正式採用判断には追加 runtime 観測が必要。

## 14. 隔離検証 run40（case B + task queue watch・2026-11-27）

**実験状態**: case B の heap constants / callback floor 分離と、R004 task queue watch を scratch 内 PS2Recomp に一時適用した。実行後に scratch 実験変更を revert し、baseline executable を復元する。

### 実行結果

- build: `r004_caseb_watch_build`、`state=exit:0`、成果物 55,473,152 bytes、2026/11/27 12:40:58。
- run: `r004_caseb_watch_run40`、tick 9120 到達後に停止。
- `[guestMalloc:target-candidate] addr=0x8cb140 size=0x1700040 heapEnd=0x1fcb180` を観測。
- `[r010:dl-return] source=0x119a04 v0=0x8cb140` を観測。
- `[r010:mgr-create] source=0x1231d4 mgrBefore=0x0` を観測。
- `[r010:alloc-fail]` 0 件、`[r010:heap-guard]` 0 件。
- callback stack は `floor=0x1f00000`、reserve 後 top `0x1fdc000` / `0x1fd8000` を維持。
- task queue watch は初期 zero write と clear zero write のみ。tick 9120 まで non-zero head/tail write は未観測。
- `gsw=0` / `vif=0` は継続。

### 判定

- run40 は run36 の case B heap 成功を task queue watch 付きビルドで再現した。
- 案 B の heap / callback stack 分離は、少なくとも boot 初期の 24 MB arena 確保では副作用なく成立している。
- R004 の task queue enqueue 元は、case B heap 成功後も tick 9120 までの観測窓では特定できていない。次の観測対象は task queue 単体ではなく、object callback field / task record link を含む watch に拡張する必要がある。
- この結果も案 B の正式採用決定ではない。正式採用には §13 の残る条件、特に Phase 06 / GGPO / 状態保存の確保量と guard 挙動の追加確認が必要。

## 15. Phase 06 / GGPO 確保量と guard 挙動の追加観測条件（2026-11-27）

**目的**: 案 B の正式採用判断に必要な、boot 初期以降の heap 需要・allocator 状態・callback stack 領域衝突・状態保存への影響を、隔離実験で測定できるようにする。

### 観測対象

1. 移植側 heap 使用量
   - `m_guestHeapBase` / `m_guestHeapEnd` / `m_guestHeapLimit`
   - `m_guestHeapBlocks` の occupied / free 数、総 free size、最大 free block size
   - `guestMalloc` 要求サイズと返り値の系列
   - `guestFree` による coalesce 後の空き再利用率

2. callback stack 領域
   - `m_asyncCallbackStackFloor`
   - `m_asyncCallbackStackTop`
   - `[callback-stack:reserve]` の `oldTop` / `newTop` / `returnedSp`
   - `[r010:heap-guard]` の `allocEnd` / `callbackTop`

3. GGPO / 状態保存候補
   - guest RDRAM 32 MB 領域
   - CPU context（GPR / PC / HI-LO / COP0 / COP1 / VU0 系）
   - 移植側 allocator metadata（heap blocks、heap end、heap limit、callback stack top/floor）
   - guest dlmalloc state（`0x2C7ED8` 付近の top / bins / sbrk cursor）が保存・復元対象になるか

### 合格条件

- boot 初期以降も `[r010:alloc-fail]` が 0 件。
- `[r010:heap-guard]` が出た場合、`allocEnd` と `callbackTop` の差、要求サイズ、直前の callback reserve 履歴から「heap 需要不足」か「callback stack 予約との競合」かを区別できる。
- heap 使用終端が `0x1F00000` を超える場合、超え量が `0x1F00000..0x2000000` のうち callback stack 予約領域と重ならないことを実測で確認できる。
- 長時間 run で最大 heap 使用量と fragmentation が記録され、`0x2000000` 上限の余裕が数値で示せる。
- 状態保存実験では、heap blocks / heap end / callback stack top/floor / guest dlmalloc state を保存・復元し、同一入力列で確保失敗パターンが再現されるか確認できる。

### 隔離実験で追加すべき診断

- `guestMalloc` / `guestFree` の有限回ログ: 要求サイズ、返り値、block 数、free 総量、最大 free block。
  - 追加ログ案: `[r010:heap-state] event=malloc|free size=0x... addr=0x... heapBase=0x... heapEnd=0x... heapLimit=0x... blocks=N freeBlocks=N freeTotal=0x... maxFree=0x...`。上限は 256 件。
- `allocateGuestBlockLocked` の guard ログ: 既存 `[r010:heap-guard]` に加え、skip 理由（blockEnd 超過か callbackTop 超過か）を分離。
  - 現行 `allocateGuestBlockLocked()` は free block の `blockEnd` 超過で continue する。callback top guard を追加する場合は `allocEnd > callbackTop` を別ログにし、`reason=blockEnd` / `reason=callbackTop` を区別する。
- `reserveAsyncCallbackStack` の top 変化ログ: 既存 `[callback-stack:reserve]` を維持し、heap 確保失敗との相関を取れるようにする。
  - 合格条件: `[callback-stack:reserve]` の `newTop` 最小値と `[r010:heap-state]` の `heapEnd` 最大値を同一 run で比較し、`newTop - heapEnd` が正であることを確認する。run42 基準では `0x1fd8000 - 0x1fcb180 = 0xce80`。
- 状態保存用の診断: heap allocator metadata と guest dlmalloc state の hash または word dump。保存前後で一致するかを確認する。
  - metadata 案: `m_guestHeapBase` / `m_guestHeapEnd` / `m_guestHeapLimit` / `m_guestHeapBlocks` の `(addr,size,free)` 列 / `m_asyncCallbackStackFloor` / `m_asyncCallbackStackTop` / guest dlmalloc `0x2C7ED8..0x2C85FF` の 16-byte hash。

### 現時点の分類

- boot 初期 24 MB 確保: 案 B 単独で成功（run36 / run40 / run42）。
- boot 初期以降の heap 需要: 未確認。
- Phase 06 / GGPO 用の追加確保: 未確認。
- 状態保存・復元時の allocator metadata 必要性: 原理的には必要。実装・検証は未実施。
- guard の正式採用可否: 未決定。診断専用か常時安全装置にするかは、追加観測で失敗パターンを分類してから判断する。

## 16. 隔離検証 run42（caseB heap + object field 診断・2026-11-27）

- run42 は case B heap constants + object field 診断で boot 初期 heap 成功を再現した。
- 観測: `[guestMalloc:target-candidate] addr=0x8cb140 size=0x1700040 heapEnd=0x1fcb180`、`[r010:dl-return] source=0x119a04 v0=0x8cb140`、`[r010:mgr-create] source=0x1231d4 mgrBefore=0x0`、`[r010:alloc-fail]` 0 件、`[r010:heap-guard]` 0 件、callback floor `0x1f00000`、reserve 後 top `0x1fdc000` / `0x1fd8000`。
- ただし R004 object field 診断対象は `dispatchGuestBranch` 経由で 0 件。case B heap 成功だけでは object callback / task dispatch 経路が観測窓に入ることを意味しない。
- 案 B の boot 初期 heap 安全性は run36 / run40 / run42 で再現。Phase 06 / GGPO 確保量と guard 挙動は未確認のまま。

### run42 / run40 heap margin 実測

- 集計スクリプト: `docs\ai\tmp\r010_heap_log_summary.py`。出力: `scratch\r010_run42_heap_summary.txt`。
- run42: `max_tick=33240`、`target_candidates=1`、`dl_returns=1`、`callback_reserves=2`、`alloc_fails=0`、`heap_guards=0`。
- run40: `max_tick=9240`、`target_candidates=1`、`dl_returns=1`、`callback_reserves=2`、`alloc_fails=0`、`heap_guards=0`。
- 両 run で heap 終端最大は `0x1fcb180`、callback reserve 後の top 最小は `0x1fd8000`。callback top から見た heap 終端までの余裕は `0x1fd8000 - 0x1fcb180 = 0xce80`。hard limit `0x2000000` から見た heap 終端までの余裕は `0x2000000 - 0x1fcb180 = 0x34e80`。
- したがって Phase 06 / GGPO 用の追加確保を boot 初期窓だけで判断するなら、最低限 `0xce80` 以上の追加確保が callback top と競合するか、`0x34e80` 以内で hard limit に収まるかを観測する必要がある。追加 callback reserve が発生する場合は callback top がさらに下がるため、`[callback-stack:reserve]` の `newTop` 最小値を同時に記録する。

## 17. 案B の正式採用（2026-12-05）

**決定**: リモートタスク `docs/ai/tasks/2026-12-05-hokuto-comm-analysis-handover.md` 実施内容5（ユーザー判断済み）により、**ヒープ案B を正式採用**として確定する。

### 採用内容（G1 恒久定数・数値は変更しない）

正典の単一算出元は本ファイルであり、AGENTS.md §「必須住所と G1 定数」（旧「G1 恒久定数」節・2026-12-18 統合名称変更）が指す値は以下（変更禁止）:

| 定数 | 値 | 位置 |
|---|---|---|
| `kGuestHeapHardLimit` | `0x02000000` | `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp:95` |
| `kAsyncCallbackStackFloorLimit` | `0x01F00000` | `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp:96` |
| `kDefaultGuestHeapEnd` | `0x02000000` | `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/Kernel/Syscalls/System.cpp:575,615` |

旧値 `0x01F00000` の heap 終端記述（§4 の移植側現状態行など）は superseded 済み。技術根拠は `docs/ai/reference/guest-heap-allocator-layout.md`。

### 採用範囲

- **案B 単独**: heap 上限 `0x2000000` + callback stack floor `0x1F00000` 分離（`kAsyncCallbackStackFloorLimit`）。heap limit と callback floor の分離は必須（§10 判定・§13: limit だけ上げると exclusion が無効化される）。
- **案A（guest dlmalloc スタブ解除）は不採用**: run37 単独は `EndOfHeap` 上限 `0x1F00000` で阻止され失敗、run38 併用は guest `sbrk` 終端 `0x2010000` が RAM 上限 `0x2000000` を超過して失敗（§11・§12）。PS2 相当のゲスト allocator 経路復旧が必要になった時点で別途検証。
- **案C（guest コード側での失敗伝播遮断）は不採用**: 生成済み guest コード変更であり現行禁止事項に反する（§7）。
- `allocateGuestBlockLocked` の callback top guard は環境変数制御（現行恒久 env は `PS2X_GUEST_HEAP_GUARD=0` = guard off・run log `guard=off` で確認）。「診断専用か常時安全装置か」の明示（§13 保留項）は本決定では解決せず未決のまま。

### 根拠（実測）

- 案B 単独の成功: run36 / run40 / run42（§10・§14・§16）— `0x1700040` 要求が `0x8cb140` を返し、`[r010:alloc-fail]` 0 件、`[r010:heap-guard]` 0 件、`[r010:mgr-create]` 到達。heap 終端 `0x1fcb180`・hard limit までの余裕 `0x34e80`・callback reserve 後 top `0x1fd8000` までの余裕 `0xce80`。
- mainline 定数はすでに採用値（`0x02000000` / `0x01F00000` / `0x02000000`）で稼働済み（AGENTS.md 必須住所表）。本決定は「採用候補」を「正式採用」へ格上げする記録であり、コード変更を伴わない。
- 最新の heap-callback-summary 実測（2026-12-05・`fps_input_stage0_padinit_1` run・target-vblank 8000・`scratch/relay_artifacts/fps_input_stage0_padinit_1/run.log` 末尾）: `heapBase=0x39b100 heapEnd=0x1fcb180 heapLimit=0x2000000 maxAllocEnd=0x1fcb180 callbackFloor=0x1f00000 callbackTop=0x1fd8000 minCallbackTop=0x1fd8000 minGap=0x10e80 worstGap=0xce80 blocks=3 allocCount=3 allocFailCount=0 guardHits=0 guard=off` — run36/40/42 と同一の余裕値を維持。

### 残課題（本決定のスコープ外）

- diag104 以降の heap-callback-summary 最終 margin の恒久観測表への転記は `docs/ai/tasks/2026-11-27-r010-heap-dlmalloc-ghidra.md` の残項目として維持。
- Phase 06 / GGPO / 状態保存の追加確保量と guard の常時有効化判断（§13・§15）は未確認のまま。
