# P2-b Stage 3: IOP state snapshot の設計（2026-12-09）

## 背景

D3（mid-run save→restore→re-run）は Stage 1（RPC/SIF/audio）+ Stage 2（VU interpreter）+ driver 修正（scheduler 復元 + invocationStackTops キャッシュ）後、**ram のみ乖離**（20 bytes・ctx/sched は A と完全一致）。rdram byte-diff 診断の結果:

- BSS 領域 6 bytes: A=0x76-0x78 vs B=0xb2-0xb4 — **全バイト B = A + 0x3C（=60 = K フレーム）**。フレームロック host カウンタが B で +60 進行（B は 600→660 を 2 回実行: IOP は 720 frame 分消費 vs A 660）。
- callback stack 領域 14 bytes: 同一データが A では 0x1fdbf21、B では 0x1fd7f21 — **正確に 0x4000（kInvocationStackSize）シフト**。IOP 駆動イベントのタイミング差 → invocation 予約順の差。
- mpeg は非活動（ログに FMV なし）→ 除外。pad は静止値（D1/D4 PASS）。

**根本原因**: IOP エミュレータ状態（IopEmulator::Impl + IopSubsystem::Impl）が save/restore 対象に無い。IOP は EE cycle にロックされ進行するため（advanceIopEeCycles）、B の再実行では IOP が +60 frame 先行 → IOP 駆動の SIF DMA / RPC 応答 / DMA 割込み / guest callback のデータ・タイミングが乖離 → guest は IOP 由来値を読み BSS/callback stack に保存（ctx は再収束するが rdram は残る）。

## 決定

**IOP フル状態スナップショットを実装する**（ps2xIOP 内部に public な `IopStateSnapshot`、IopSubsystem API 経由で PS2Runtime に組み込み）。

### 調査で確定した状態インベントリ

**状態あり（snapshot 対象）**:
- `IopMemory`: m_ram（2MB・**実体の IOP RAM**）、m_owned（2MB bitmap）、m_scratch（0x400）、m_hardware（map）、m_allocations（IOP heap・modules と共有 arena）、m_interruptStatus/Mask/Control、m_dmaStarts（deque）、m_sio2、m_spu2
- `IopSio2`: レジスタ群（send3[16]/send1[4]/send2[4]/ctrl/recv1-3/istat 等）、FIFO（deque）、queue 状態、2×IopMemoryCard（path/image 8MB/sector/terminator）、IopDualShock2（analog/config/pressure/vibrationMap）
- `IopSpu2`: cores[2]（24 voices×{volume/pitch/adsr/envelope/phase/addresses/samples[28]/history}、regs[0x200]、adma、inputLeft/Right[256]）、globals[0x50]、irqInfo、admaFrame、events、m_ram（2MB サウンド RAM ワークバッファ）
- `IopKernel`: threads（map<int,IopThread>・各 IopCpuState 含む）、semaphores、eventFlags、next IDs、maybeDeadThreads
- `IopTimrman`: Timer[6]（全フィールド + 2 Callback）、holdMode、servicing
- `IopIntrman`: handlers/enabled map
- `IopRpcBridge`: servers（map）、nextDmaId、sifInitialized
- `IopCdvd::Impl`: callback/initialized/mediaMode/currentLsn/lastError/streamFlag/lastReadTimeout/interruptEventFlagId/virtualIso flags/completionCallback/nodes（ISO ツリー）/metadataSectors/imageHandle
- `IopImportRegistry`: m_libraries（ExportLibrary: tableAddress/version/name/functions）
- `IopIoman`: devices（address/gp/name）
- `IopModuleManager`: records/hleIdsByKey/loadedKeyReferences/nextHleId（builtin/service keys は構築時設定で不変 → 保存不要）
- `IopEmulator::Impl` scalars: totalCycles/spu2Cycle/totalInstructions/eeCycleCarry/nextModuleId/earliestDmaInterrupt/callDepth/servicing flags、pendingDmaInterrupts、pendingGuestCallbacks、modules
- mcserv service: カードファイル table 状態

**状態なし（snapshot 不要）**: IopDmacman（IOP RAM 経由）・IopVblank・IopSysmem・IopSysclib・IopStdio・IopHeaplib・IopLoadcore・IopCpuCore（stateless・CPU state は threads 内）・libsd/dbcman services（dbcman のカウンタは診断のみ）

**保存しない（導出/診断/ホストリソース）**: routes（moduleManager から再構築）・m_decodedStubs（`forgetDecodedStubs()` で無効化・pure cache）・activeCpu（currentThread から導出）・lastError/loadOutcomes/loggedLoadPaths/spu2Output（診断/出力）・secrMc handlers/checkKelfPathCallback（std::function・guard 済み呼び出し）・PS2Memory::iop_ram（**デッドバッファ** — emul 書き込み経路ゼロ・save/load/hash のみ。実体は IopMemory::m_ram）

### アーキテクチャ

1. `ps2xIOP/include/ps2x/iop/iop_state.h`（新規・public）: `namespace ps2x::iop` に POD ミラー構造体群 + `IopStateSnapshot`（detail 型への参照なし・自己完結）。
2. `IopEmulator`: public `captureState(IopEmulatorSnapshot&)/restoreState(...)`（Impl 内で各サブコンポーネントへ転記）。restore 時: m_decodedStubs 無効化・activeCpu 再導出・診断状態クリア。
3. `IopSubsystem`: public `captureState(IopStateSnapshot&)/restoreState(...)`（emulator + moduleManager + mcserv を転記・routes は restore 後 rebuildRoutes()）。
4. PS2Runtime: GameState に `ps2x::iop::IopStateSnapshot iopState{}` + X-macro `X(iopState)` + saveStateRemainder/restoreStateExceptRdram フック + computeSaveStatePartsHash への fold（`subsystem` 成分に追加 or 新成分）。
5. 検証: D3（drift=0 期待）→ D1/D2/D4/DELTA 退行確認 → 新ベースライン。

### リスク・留意

- スナップショットサイズ: ~6-8MB 典型（ram 2MB + owned 2MB + spu2 ram 2MB + カード 0-16MB）。save 時間 +~0.1ms（budget 1.67ms 内・現状 0.57-0.66ms）。
- カード image（8MB×2）は未使用時 empty（lazy open）→ 典型的コストゼロ。ゲームがカード書き込みする場合のみ出現。
- CDVD nodes/handle: host handle table（openHostFile）は IOP 状態外で存続 → 保存した handle 値は有効。ISO ツリーは保存（決定論的だが再構築コスト回避）。
- m_owned bitmap: ownsRamRange の検証に使用 → 保存（再構築不可）。
- GGPO rollback 整合性: 全 guest 可視 host 状態の巻き戻しに必須（RPC 応答/SIF DMA/pad/audio/CD が IOP 経由）。部分スナップショットは窗口ごとに再乖離するリスク → フル採用。