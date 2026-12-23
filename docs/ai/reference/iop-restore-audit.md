# P2 IOP restore 内訳監査（2026-12-24・コード実査・未実装）

対象: `IopEmulator::restoreState`（`ps2xIOP/src/emulator/iop_emulator.cpp:1090`）。
`restoreStateExceptRdram`（`ps2_runtime.cpp:7308`）から呼ばれる。

## 何をどれだけ復元しているか

`IopEmulator::restoreState(in, skipOwned)` の構成:

| 項目 | 内容 | 見積もり |
|---|---|---|
| `impl.memory.restoreState(in.memory, skipOwned)` | IOP RAM（2MB・`PS2Runtime` 側の `iopRam` memcpy と重なる可能性あり・要確認）＋ owned／scratch／hardware／allocations／interrupt／dmaStarts／sio2／spu2（全て絶対代入・§6.13 記録） | 支配項の候補。区間計測未実施 |
| kernel／cdvd／rpc／intrman／timrman／ioman／imports | 各サブシステムの状態代入。`deltaSkipMask` の各ビットで個別スキップ可能（kernel 1・rpc 2・intrman 4・timrman 8／ioman 16・imports 32） | 小さい見込み（構造体代入中心） |
| modules | `impl.modules` の clear＋全件再構築（`emplace` ループ） | 件数依存・数 µs 以下の見込み |
| pendingDmaInterrupts／pendingGuestCallbacks | ベクタ clear＋全件再構築 | 件数依存・数 µs 以下の見込み |
| スカラー群 | `nextModuleId`／`totalCycles`／`spu2Cycle` 等の直接代入 | < 1µs |

- `restoreIopRamOnly`（`iop_emulator.cpp:1083`）は memory の RAM のみを逐次適用する
  経路（`PS2X_LOAD_CHAIN_IOP_FINAL` 中間 delta 用）。最終 delta で全復元する前提。
- `skipOwned`（`remDeltaMask` bit0）は IOP delta 既定 ON の save 側で owned が
  省略された場合の継承フラグ。

## iopRam 二重コピー疑いの確定監査（2026-12-24・コード実査）

- `PS2Runtime::restoreStateExceptRdram`（`ps2_runtime.cpp:7321`）の `in.iopRam`
  memcpy は **実効的にデッド**。save 側 `saveStateRemainder`（`ps2_runtime.cpp:6939`）
  は `out.iopRam.clear()` しており、復元側のサイズチェック
  （`in.iopRam.size() == kIopRamSize`）に当たらない。`PS2Memory::iop_ram` は
  「no emulation write path」の死蔵バッファで、実 IOP RAM は `IopMemory::m_ram`
  （`iop_memory.cpp`）が所有する。
- したがって二重コピーは存在しない。実 IOP RAM の復元は
  `IopMemory::restoreState`（`iop_memory.cpp:195`）の 1 回のみ:
  page-diff delta キャプチャなら dirty ページだけ（`ramDirtyPages`・既定 ON）、
  full キャプチャなら `std::copy` 全量（2MB）＋ owned 全量（2MB・`skipOwned` 時は
  スキップ）＋ scratch／hardware／allocations／dmaStarts の再構築。
- gsVram も GPU モードでは save 側 `out.gsVram.clear()`（`ps2_runtime.cpp:6947`）で
  復元側 memcpy がスキップされる。`remainder avg_us` の主因は IOP restore と
  判定できる（`load-decomp-verdict-criteria.md` 訂正済み）。
- 片方省略は不要（デッドコード側は既に無効）。削減余地は `IopMemory::restoreState`
  の page-diff 適用率と owned スキップ率にある。検証は区間計測追加（診断のみ）
  → harness delta/full → 2-seat verify の固定順。

## 省略・遅延・差分化の余地

1. **逐次適用の前提の維持**: IOP RAM は page-diff（`PS2X_PAGE_DIFF_BASE` 既定 OFF）
   では dirty ページの逐次適用でしか target に収束しない（§6.12 記録）。
   `restoreIopRamOnly` の逐次経路は維持が前提で、最終 delta でのみ全復元する
   設計（`PS2X_LOAD_CHAIN_IOP_FINAL`）が現行の最適化。
2. **deltaSkipMask の活用**: 中間 delta で絶対部分は最終 delta が上書きするため
   省略可能。§6.13 の記録では非 IOP remainder の中間 delta 省略は ~0µs/delta で
   あった（delta コストは IOP 逐次復元が支配）ため、IOP 側の省略余地は
   逐次 RAM 適用そのものに限る。
3. **差分化**: kernel／rpc 等の小構造体は絶対代入が安価で、差分化の利得は
   数 µs 以下。modules／pending ベクタの再構築は件数が多い場合のみ対象。
4. **iopRam の二重コピー疑い**: `PS2Runtime::restoreStateExceptRdram` が
   `in.iopRam`（2MB）を memcpy し、直後に `IopEmulator::restoreState` →
   `impl.memory.restoreState` が RAM を復元する。`impl.memory.restoreState` が
   RAM を再コピーしているかは未確認（`restoreRamOnly` は逐次適用のみ）。
   二重コピーであれば 1 回の削除で最大 ~178µs の削減余地があるが、
   削除は決定論ゲート要・実査未完了のため候補として記録のみ。

## 測定方法

- `PS2X_LOAD_DECOMP` の `remainder avg_us` で全体を確認した後、IOP restore の
  区間に分ける追加計装（診断のみ・既定 OFF）を入れて `memory`／サブシステム／
  ベクタ再構築の内訳を実測する。区間計測が無いまま省略・差分化を実装しない。
- 検証は harness delta/full（必須ゲート）＋ 2-seat verify（checksum mismatch=0／
  3,002 frames）。決定論不一致は即時 OFF 復帰。

## 優先順位の位置づけ

`load-other-components-enumeration.md` の P2。P1（`remainder` 全体の内訳実測）
の結果が IOP restore が支配的であることを示した場合のみ着手する。
depth 2 残差 -361µs を単独で埋めるには IOP restore 全体が 361µs 以上であること
が必要で、実測が出るまでは寄与を主張しない。
