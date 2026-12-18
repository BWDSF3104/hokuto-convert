# PS2 ハードウェア動作と PS2Recomp 移植実装の性能基線

**Date**: 2026-11-28  
**Purpose**: タイトル表示後の低 FPS を解析するための PS2 本来動作、現行移植実装、実測ログ、性能改善候補の対応を整理する。ここではコード変更は行わない。

## 1. 情報源と信頼性

| 情報源 | 版・取得日 | 扱い | 信頼性 |
|---|---|---|---|
| SCE Confidential `GS User's Manual` Version 6.0 (April 2002) | GitHub archival copy, accessed 2026-11-28: https://raw.githubusercontent.com/ninjadynamics/PS2Docs/main/GS_Users_Manual.pdf | GS の仕様一次情報 | 公式技術資料のアーカイブ。SCE 開発者向け機密資料の再配布だが、内容レベルは公式一次資料として扱う |
| SCE Confidential `EE User's Manual` Version 6.0 (April 2002) | GitHub archival copy, accessed 2026-11-28: https://raw.githubusercontent.com/ninjadynamics/PS2Docs/main/EE_Users_Manual.pdf | EE / DMAC / GIF / VIF / SIF 仕様一次情報 | 同上 |
| ps2dev `common/include/gif_tags.h` | GitHub master, accessed 2026-11-28: https://github.com/ps2dev/ps2sdk/blob/master/common/include/gif_tags.h | GIF tag と FLG 定数 | PS2SDK 公式ヘッダ。API・レジスタ定数の確認に使用 |
| ps2dev `common/include/gs_gp.h` | GitHub master, accessed 2026-11-28: https://github.com/ps2dev/ps2sdk/blob/master/common/include/gs_gp.h | FRAME / ZBUF / TEST / TEX0 / ALPHA 等のレジスタマクロ | PS2SDK 公式ヘッダ |
| PCSX2 `General Information` | https://pcsx2.net/docs/configuration/general, accessed 2026-11-28 | renderer backend と性能比較の参考実装 | PS2 仕様そのものではなく PCSX2 の実装判断。参考として扱う |
| PCSX2 `Performance Issues` OSD metrics | https://pcsx2.net/docs/troubleshooting/performance/, accessed 2026-11-28 | GS 性能診断メトリクスの参考 | 仕様ではなく診断指標。PRIM / DRW / RB / TU / TC / Mpps 等の優先順位づけに使用 |
| PCSX2 GitHub source | https://github.com/PCSX2/pcsx2, accessed 2026-11-28 | `GSRendererHW`, `GSRendererSW`, GS register handling の参考 | 参考実装。PS2 仕様と混同しない |
| 本プロジェクト scratch 実装 | `scratch/vendor/PS2Recomp` origin: https://github.com/ran-j/PS2Recomp, scratch git HEAD `ccc1655f4fe015b1615eb1a5d63e15acf6d69561`, local scratch 差分あり | 現行移植実装 | 実測・コード根拠として最も直接的 |

## 2. PS2 ハードウェア動作概要

### 2.1 GS

公式 GS User's Manual Version 6.0 によると、GS は以下を持つ。

- ローカルメモリ: 4MB DRAM。フレームバッファ、Z バッファ、テクスチャ、CLUT が同一メモリ空間に置かれる。
- 2 port 構成: frame/Z 用 port と texture 用 port が独立し、各 8KB page buffer を持ち並行アクセスできる。
- bandwidth:
  - frame buffer: 38.4 GB/s
  - texture: 9.6 GB/s
  - host/local/local/host/local/local transfer maximum: 1.2 GB/s
- pixel pipeline: 最大 16 pixels 並列処理。
- 性能目安:
  - texture mapping なし: 2.4 Gpixel/s
  - texture mapping あり: 1.2 Gpixel/s
  - どちらも 32-bit pixel, Z-buffer ON, Alpha-Blending ON 前提。
- local addressing: FBP/ZBP は 2K words 境界、TBP/CBP は 64 words 境界。buffer width は 64 pixel 単位。
- primitive: point, line, line strip, triangle, triangle strip, triangle fan, sprite。
- local transfer: BITBLTBUF/TRXPOS/TRXREG/TRXDIR/HWREG を用いた host<->local, local<->local 転送がある。
- pixel test: ALPHA, DEST ALPHA, DEPTH 各 test と failure 時 write 制御がある。公式 docs では DEPTH test を省略する場合は ZTE=1, ZTST=ALWAYS, ZBUF.ZMSK=1 として Z buffer を read/write しない、という扱いが説明されている。

PS2 の GS は「GPU が直接ローカル VRAM へ描画し、EE は GIF/DMA でコマンドとデータを流す」ことを前提にしたハードウェアである。現行実装の CPU raster backend は GS の local VRAM を C++ バッファで表現し、描画命令を CPU で pixel 変換している。このため実性能は PC CPU・memory bandwidth・backend parallelism に強く依存する。

### 2.2 GIF / DMA

公式 EE User's Manual と PS2SDK によると:

- GIF は EE から GS への interface であり、GS packet を構成する。
- GS packet は 1 つ以上の GS primitive で構成される。primitive は GIFtag + data。
- GIF PATH:
  - PATH1: VU1 `XGKICK` 由来。優先度最高。
  - PATH2: VIF1 `DIRECT` / `DIRECTHL` 由来。優先度中。
  - PATH3: DMAC GIF channel (ch2) 由来。優先度低。
  - 通常 PATH は同時進行しない。PATH3 中断・mask・intermittent mode が存在する。
- GIFtag:
  - NLOOP, EOP, PRE, PRIM, FLG, NREG, REGS。
  - PS2SDK 公式ヘッダでは FLG 0=PACKED, 1=REGLIST, 2=IMAGE。現行 runtime では FLG=3 も IMAGE と同じ挙動として扱っている。
- DMAC:
  - qword 単位 transfer。main RAM と scratchpad RAM、周辺装置間を transfer list / tag で動かす。
  - Channel: VIF0, VIF1, GIF, fromIPU, toIPU, SIF0, SIF1, SIF2, fromSPR, toSPR など。
  - Source Chain / Destination Chain / Interleave / stall / MFIFO / address stack などの制御機能がある。
  - D_STAT, D_CHCR, D_MADR, D_QWC, D_TADR, D_ASR0/1, D_SADR がレジスタモデルとして存在する。

重要な実装含意: PS2 の GIF/DMA は「EE が即座に全データを描画装置へ届ける」のではなく、PATH priority、FIFO、stall、tag chain、interrupt で同期を取る。移植実装が同期を粗くすると正確性リスクがあり、細かくしすぎると CPU 側に過剰な待ち・copy・queue を生む。

### 2.3 EE

公式 EE User's Manual によると:

- EE Core は MIPS III 準拠の 64-bit core で、内部 bus/register は 128-bit。
- I-Cache 16KB, D-Cache 8KB, D-Scratchpad 16KB。
- 32MB RDRAM が main memory。
- DMAC が主要な data movement を担い、INTC/TIMER と組み合わせる。
- VPU0/COP2、VPU1、GIF、VIF0/VIF1、SIF を内蔵する。

本移植では EE を native recompiled code で走らせており、MIPS cycle-level pipeline cache/MMU/superscalar を完全に再現してはいない。EE 処理の正確性と速度は、scheduler、function dispatch、checkpoint period、syscall/stub 実装、logging overhead に大きく依存する。

### 2.4 VU / VIF

公式 docs と本 runtime constants:

- VU0: EE に結合した vector unit。runtime は VU microprogram 用に code/data 4KB 領域を用意している。
- VU1: 独立 vector unit。runtime は code/data 16KB 領域を用意している。
- VIF0/VIF1: VU data decompression unit。VIFcode で VU registers/memory へ unpack する。
- VU1 `XGKICK` は PATH1 で GIF へ GS packet を送る主要経路。

現行タイトル初期ログでは `vif=0` であり、このタイトル初期化では VIF/VU1 描画流が主経路になっていない可能性がある。ただしタイトル安定後や戦闘・シーン移行で有効になる可能性があるため、未調査領域として残す。

### 2.5 IOP / SIF

公式 docs と PS2SDK:

- IOP は R3000A 系 CPU と I/O devices、IOP RAM を持つサブシステム。
- EE は SIF DMA / SIF CMD / SIF RPC を通じて IOP 側のモジュールを呼ぶ。
- IOP モジュールは IRX としてロードされ、FILEIO、CDVDMAN、MCMAN、SIFCMD などを提供する。
- SIF RPC は client/server model で、EE 側 `sceSifBindRpc` / `sceSifCallRpc` が IOP 側 RPC server thread を叩く。

本移植は `ps2xIOP` が original IRX を interpreter で動かし、一部 RPC を HLE/RPC bridge で処理する。IOP は別プロセス・別スレッドではなく、EE cycle batching で駆動される箇所がある。この同期設計は正確性には有用だが、EE thread を止める可能性がある。

## 3. 現行移植実装の対応表

### 3.1 GS frontend

| 項目 | PS2 本来 | 現行実装 | 状態 | 性能影響 |
|---|---|---|---|---|
| GS register model | PRIM/TEXTURE/FRAME/ZBUF/TEST/ALPHA 等 | `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_frontend.cpp` | 実装済み。context1/2 あり | register write 自体は軽い |
| GIF packet processing | GIFtag FLG, NLOOP, NREG, EOP, PATH priority | `GS::processGIFPacket`, `GS::processNativePackedGIFPacket`, `ps2_gif_arbiter.cpp` | PACKED/REGLIST/IMAGE を解釈。PATH priority/mask あり | 十分。ただし packet 毎に vector copy がある |
| local memory | 4MB VRAM, PSMCT32/24/16, Z, T formats, swizzle pages | `ps2_gs_memory.cpp`, backend vram | 4MB local memory と page/table あり | CPU raster で heavy |
| drawing pipeline | 16 pixel pipeline, local VRAM write/read overlap | `gs_cpu_backend.cpp::QueuePrimitive`, `DrawPrimitive` | CPU software rasterizer。batches、parallel bands、texture page cache、undo logs あり | 現行最大候補 |
| GS host presentation | CRTC が local memory を読み video out | `GS::latchHostPresentationFrame`, `copyLatchedHostPresentationFrame`, `GS::Present` | local VRAM -> host RGBA frame -> raylib texture upload | 60Hz で全 frame 変換・upload あり。実測では main bottleneck ではない可能性 |
| GPU backend hook | PS2 の GS 描画を PC GPU で疑似化 | `GSRasterBackend` abstract interface, `GS::setRasterBackend` | CPU backend 実装あり。現行 runner では raylib/GS CPU を使用。本番 GPU backend 未実装 | 差し替え余地大 |

### 3.2 GS CPU backend の実挙動

`scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\gs\gs_cpu_backend.cpp` では:

- `QueuePrimitive()` は primitive を pending batch へ入れる前に hazard を調べる。
- hazard の代表的条件:
  - `spansOverlap(frame, depth)` が true なら `FlushPendingUnlocked(FlushReason::DrawAlone)` としてその場で primitive を draw する。
  - texture page が pending frame/depth pages と重なる場合も `DrawAlone` になりうる。
  - `zbuf.zmask` を queue hazard では参照せず、depth pages を常に pending write pages に mark している。一方 actual pixel write 側では `ctx.zbuf.zmask` を参照する。
- `FlushPendingAsyncUnlocked()` は batch が一定 pixel 数以上で parallel workers を起動するが、hazard が続くと batch が短くなる。
- stats では `tracked`, `untracked`, `serialBatch`, `alone` に分類される。`alone` は batch に入れず直接 draw した primitive 数。

これは「PS2 GS の厳密な pipeline 再現」というより、正しく order を保つための conservative CPU rasterizer である。最適化余地がある反面、hazard 判断を甘くすると描画破損・readback bug を招く。

### 3.3 GIF / DMA 実装

| 項目 | PS2 本来 | 現行実装 | 状態 | 性能影響 |
|---|---|---|---|---|
| DMAC 10 channel | VIF/GIF/IPU/SIF/SPR | `dma_regs[10]`, `writeIORegister`, `processPendingTransfers` | register model と主要経路あり | 十分 |
| GIF CH2 | main/scratchpad -> GIF packet | `GIF_CHANNEL = 0x1000A000`, pending transfer drain | 実装済み | 即時 drain。cycle timing は粗い |
| PATH priority/mask | PATH1 highest, PATH2 medium, PATH3 low | `GifArbiter`, `m_path3Masked`, `m_path3MaskedFifo` | あり | 妥当。ただし vector copy 負荷あり |
| DMA chain tags | source chain / destination chain / call / ret / cnt | `processPendingTransfers` chain parser | あり | 妥当 |
| stall / MFIFO | GIF/VIF stall, MFIFO | `dmaStallBlocks`, `m_stalledDrainChannel`, pending lists | 部分的 | cycle accurate bus timing ではない。game の待ち方に影響しうる |
| D_STAT interrupt | DMA interrupt status | `raiseDStatChannel`, `queueCompletedDmacCause` | あり | 妥当 |

現状 `dma=5893`, `gif=5893`, `gsw=0`, `vif=0`。つまり現タイトル初期化では GIF packet が多いが VIF/GS privileged write 計数は別集計に見える。GIF -> GS draw pipeline が主経路である。

### 3.4 EE / scheduler

`scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\EeScheduler.cpp` では:

- `kEeClockHz = 294912000` を使う。
- `kVBlankPeriod = 16667us`, `kVBlankDuration = 500us` で NTSC 相当 VBlank pacing をしている。
- `kGuestDispatchCycles = 8u` で generated dispatch branch が scheduler checkpoint を要求する。
- IOP は `kIopBatchEeCycles = 2048` の EE cycle 単位で batch 実行する。
- `hostDeadline` を real time clock で置き、guest cycle が deadline を超えると VBlank interrupt を発火する。
- `dispatchGuestBranch` は function table にない target を missing target として dormant にする。

これは「リアルタイムに寄せるスケジューラ」であって cycle-accurate EE pipeline 再現ではない。性能上は host wall time と GS async thread のバランスが重要。

### 3.5 IOP / SIF

`scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_runtime.cpp` と `ps2xIOP`:

- `PS2IopHostAdapter` / `ps2x::iop::IopSubsystem` が IOP modules, RPC, SIF transfers を扱う。
- `runEeCycles(eeCycles)` は EE scheduler 内 batch で呼ばれる。
- original IRX を interpreter で走らせる。FILEIO/CDVD/MC/audio 系 RPC が一部 HLE になる。
- `sceSifSetDma` は transfers を即時 apply する。`sceSifDmaStat` は完了扱い。

性能観点: IOP は別 CPU thread ではなく EE thread で駆動されるため、IOP RPC が多い箇所では EE thread が延びる可能性がある。ただし現ログでは title load 初期の `[r010:walk]` / request loop が見えるだけで、IOP 実行が main bottleneck と断定できる evidence はない。

## 4. 現行 run71 / run71_gsstats 実測

### 4.1 run71 基本

Files:
- `scratch\r004_gen_diag29_run71.log`
- `scratch\r004_gen_diag29_run71_summary.txt`

Results:
- `max_tick=9600`
- `scheduler_missing_targets=0`
- `alloc_fails=0`, `heap_guards=0`
- user visual confirmation: タイトル画面へ到達。
- `[perf]` 初期:
  - `vsync=1025 guest_vps=53.0 host_fps=53.3 black_frames=183 audio_rate=42443`
  - `vsync=2662 guest_vps=17.0 host_fps=17.5 black_frames=0 audio_rate=13620`
  - `vsync=7853 guest_vps=6.8 host_fps=8.7 black_frames=0 audio_rate=5487`
- 低 FPS 区間では audio rate が PS2 48kHz 相当から大幅低下。

### 4.2 run71_gsstats 追加実測

Files:
- `scratch\r004_gen_diag29_run71_gsstats.log`
- `scratch\r004_gen_diag29_run71_gsstats_summary.txt`

実行条件:
- `PS2X_CALLBACK_STACK_DIAG=1`
- `PS2X_PERF_LOG=1`
- `PS2X_GS_STATS=1`

Results:
- 初期 load では 28-36 VPS, 28-36 host fps。
- 後の安定区間では:
  - `vsync=69163 guest_vps=60.0 host_fps=59.8 black_frames=0 audio_rate=47969 audio_underruns=+0`
  - `[run:tick] tick=72000 pc=0x286a90 ra=0x28190c activeThreads=4 dma=5893 gif=5893 gsw=0 vif=0`
- scheduler missing target:
  - `thread=1 entry=0x100008 pc=0x286a90 branch_pc=0x2818bc ra=0x28190c`
  - `0x286a90` は `sub_00286A80_0x286a80` 内 block 入口。dynamic entry 候補 slot は `400034`。

GS stats:
- load 中:
  - `prims/s point=0 line=0 tri=0 tristrip=890 trifan=0 sprite=25 textured=889 alone=889`
  - `batches tracked/s=0.0 untracked/s=25.0 serial/s=0.0`
  - `Mpx/s box=11.18 inside=10.97 written=10.97 texsamples=2.38`
  - `gs-thread time tracked=0.0% untracked=3.3% serialBatch=0.0% alone=25.5% transfer=13.1% upload=3.0% idle=53.5%`
- title load 後低 FPS 区間:
  - `Mpx/s box=14.20-18.28`
  - `alone=74-82%`, `untracked=2-3%`, `upload=9-10%`, `idle=0%`
- 安定 60fps 直前:
  - `prims/s tri=2364 tristrip? trifan=5872 sprite=4 textured=2364 alone=2364`
  - `batches untracked/s=7.8 prims/batch=781.1 boxpx/batch=162920`
  - `Mpx/s box=9.18 inside=8.59 written=8.59 texsamples=7.37`
  - `gs-thread time alone=90.2% untracked=0.6% serialBatch=0.0% upload=6.3% idle=0.0%`

Interpretation:
- 低 FPS は永続ではない。初期化・asset/request completion 区間で発生し、その後は 60VPS/60host まで回復した。
- GS thread は `alone` 比率が高く、parallel batch がほとんど効いていない。ただし 60fps 安定時には `alone` が高くても破綻していない。
- 低 FPS 区間では `Mpx/s` が上昇し `idle=0`, `upload=9-10%`。GS raster 自体が重い可能性と EE/request processing が重い可能性が混在している。
- 現行 scratch build は `PS2X_ENABLE_AGRESSIVE_LOGS=ON` が既定で、`dispatch:watch-call` 等の diagnostic logging が多数出る。logging overhead を分離していない。

## 4A. run91 / run92 実測（2026-11-29・diag53 / diag54・AGRESSIVE_LOGS ON）

同じ exe 系（R004 candidate 登録直後）の連続 run。env は `PS2X_CALLBACK_STACK_DIAG=1`・`PS2X_PERF_LOG=1`・`PS2X_GS_STATS=1`・`PS2X_R004_DIAG_STOP=1`。

| run | build | 終了 | tick | vsync | guest_vps min / max | `[perf]` sample 数 | black_frames max | black_frames=0 の sample |
|---|---|---|---|---|---|---|---|---|
| `r004_gen_diag53_run91_batch` | diag53（exit:0・28分32秒） | `exit:0` / 17分11秒 | 13200 | 12606 | 5.3 / 53.0 | 195 | 176 | 189 |
| `r004_gen_diag54_run92_batch` | diag54（exit:0・3分30秒） | `exit:0` / 16分8秒（progress 13200・4:08:43→4:24:44） | 13200 | 12680 | 5.2 / 53.1 | 188 | 178 | 182 |

- 両 run とも `[r004:diag] missing-stop-limit=1` の停止 policy で終わる（tick 13200 で一致）。
- 低 FPS 区間は guest_vps 5-7 まで落ちる。同一 build 系でも run ごとに 5-53 VPS の幅があり、`[gsstats] gs-thread time` の `alone` 比率は 73-91 %。
- `black_frames` は両 run で断続的に発生（最大 176-178）。sample 数の割には 0 の割合が高い（189/195・182/188）。run 間で黒枠区間の位置が違うが総量は同程度。frame buffer 起因か scene 遷移起因かは未解析。
- heap / callback stack の watermark は両 run で同一（`maxAllocEnd=0x1fcb180`・`minCallbackTop=0x1fd8000`・`minGap=0x10e80`・`worstGap=0xce80`・`allocFailCount=0`）。値の正典は `docs/ai/reference/guest-heap-allocator-layout.md` §7。
- run93 以降は `PS2X_STATE_HASH=100` を追加し `[r011:state-hash]` による决定論性比較を予定（§7 の未実施候補）。

## 5. 性能上問題の候補と根拠

### 5.1 GS CPU backend の hazard 過度保守化

Root evidence:
- `gs_cpu_backend.cpp::QueuePrimitive()` は frame/depth page overlap だけで `DrawAlone` を選ぶ。
- queue hazard では `ctx.zbuf.zmask` を考慮しない。公式 docs では ZTE=ALWAYS + ZMSK=1 で Z buffer を read/write しない設定が説明されている。
- stats では `tracked/s=0`, `alone/s` が全 textured prims に一致または近い。parallel batch は主に `untracked/s` での発生。

Possible optimization:
- Z buffer write/read が disabled (`ZMSK`, `ZTST`) のときに depth pages を hazard 対象から外す。
- texture page aliasing を top-byte only / format-specific でより精密に判定する。
- `DrawAlone` 理由を counters で分類し、`frame/depth overlap`, `texture read`, `selfAlias` のどれで起きているか測る。

Expected effect:
- batching が増え、worker parallelism が有効化される可能性がある。
- ただし描画正確性検証が必要。readback/framebuffer sampling があるゲームでは危険。

Classification:
- 既存 backend 最適化で対応できる可能性が高い候補。ただし「安全に削る範囲」を PS2 docs と game trace で切り分けが必要。

### 5.2 Host GPU GS renderer への置換

Evidence:
- `GSRasterBackend` interface が存在し、`GS::setRasterBackend(std::unique_ptr<GSRasterBackend>)` で差し替え可能。
- プロジェクト暫定 architecture B は GS 描画層を Windows 自作に置換する前提。
- PCSX2 docs は hardware renderer を fastest、software renderer を maximum accuracy / strong CPU 要求として区別する。
- 現行 CPU backend は official GS fill rate の数% 程度の Mpx/s に留まり、load 時に GS thread idle=0 となる。

Possible optimization:
- `GSRasterBackend` の GPU 版を作り、GS primitive batch を host GPU draw calls へ変換する。
- PCSX2 の hardware renderer は単純な triangle raster ではなく、targets、swizzle/unswizzle, texture copies, barriers, readbacks を管理する。置換は backend 設計から必要。

Expected effect:
- fill rate・pixel pipeline で大幅改善候補。
- 最も効果は大きいが、実装範囲も最も大きい。

Classification:
- 置き換えが有効な候補。既存 CPU backend の micro-optimization より本質。ただし Phase 判定・GPU 競合・正確性ゲートが必要。

### 5.3 request completion / pad wrapper bypass

Evidence:
- `sub_002988D0` が `0x29A570`, `0x29A3C8`, `0x29A4A0` を呼ぶ。
- 現行 scratch generated では `0x29A3C8` -> `scePad2Read`, `0x29A4A0` -> `scePad2GetButtonProfile`, `0x29A570` -> `scePad2GetState` へ stub 置換されている。
- skip 版 `sub_0029A3C8` は table lookup / helper call を含む本来 code であり、pad2 API 直接呼び出しではない。
- run71 logs に `[scePad2CreateSocket]` 相当の痕跡はなく、`[padread]` は `scePadRead` 側にしか存在しない。
- 低 FPS 区間では `[r010:walk]`, `[dispatch:watch-call]` が多く、request object polling が重い可能性がある。

Expected effect:
- input polling だけでなく request completion bypass が asset load loop を長引かせている可能性あり。
- FPS への直接効果は未確定だが、初期化 FPS と入力反応の両方に影響しうる。

Classification:
- 置き換え候補。ただし dynamic entry breakthrough と原因を混ぜない実験が必要。

### 5.4 Diagnostic logging overhead

Evidence:
- CMake option `PS2X_ENABLE_AGRESSIVE_LOGS` default ON and scratch build uses aggressive logs.
- `run71_gsstats` に `[dispatch:watch-call]` 36423 行、`[r010:walk]` 603 行、`[perf]` 多数。
- `std::cerr` output は EE/GS thread 内で synchronous output になりうる。

Expected effect:
- logging 自体が低 FPS 原因の一部または増幅要因になりうる。
- 性能測定前に対象を区別する必要がある。

Classification:
- 最適化候補ではなく、まず診断変数。次段階で aggressive logs OFF、watch call OFF の control run を作るべき。

### 5.5 EE scheduler / IOP batch synchronization

Evidence:
- scheduler checkpoint every 8 guest cycles.
- IOP advances from EE thread in 2048 EE cycle batches.
- SIF DMA transfers are immediate.

Possible effect:
- IOP RPC/request polling が多いとき、EE thread に IOP 実行が混ざり latency を生む可能性がある。
- 実測では GS stats が先に heavy を示すため、EE/IOP が主因かは未確定。

Classification:
- 追加診断が必要。既存最適化で対応できるかは RPC 実負荷を測らないと判断不可。

### 5.6 VU/VIF path unused in title initialization

Evidence:
- run71_gsstats last tick has `vif=0`.
- `ps2_vu1_core.cpp` PATH1 XGKICK submit exists but title initialization does not show VIF writes.

Possible effect:
- 現タイトル初期化 FPS 問題の main path ではない可能性が高い。
- 今後戦闘やシーン描画で VU/VIF が heavy になる可能性がある。

Classification:
- 優先度は低。タイトル FPS 突破より、後続 scene 性能で再評価。

## 6. 改善候補の優先順位提案

提案は「実装開始」ではなく「次の判断材料」としての順位。

1. `0x286a90` dynamic entry 追加実験  
   根拠: 現行 scheduler missing target が `0x286a90`。dynamic entry chain を進めると初期化経路がさらに進む可能性が高い。FPS 診断よりも先に実行停止点を進める方がタイトル突破に直結。

2. diagnostic-off control run  
   根拠: logging が重い可能性。`PS2X_ENABLE_AGRESSIVE_LOGS=OFF` または watch-call を減らした control build/run により、GS 実処理と診断 overhead を切り分ける。ただし scratch build を変えるので隔離実験として行う。

3. GS hazard reason counters  
   根拠: `alone` の原因が frame/depth overlap なのか texture alias なのか不明。reason-specific counters を追加し、Z mask / TEST / ZBUF state を低頻度で log する。実装は backend 最適化の前に診断精度を上げる。

4. asset/request wrapper replacement experiment  
   根拠: input/request completion bypass 候補が強い。ただし dynamic entry 変更と混ぜると原因切り分けが崩れるため、単一原因 run として実施する。

5. GPU `GSRasterBackend` 置換設計  
   根拠: 長期性能に最も効く可能性がある。ただし PCSX2 hardware renderer が扱う readback/copy/barrier/target aliasing を再現する設計が必要。本格的には別 Phase として扱う。

6. EE/IOP cycle accounting 改善  
   根拠: IOP RPC/request 処理が EE thread を止める可能性がある。ただし現状 evidence は GS backend に比べ弱い。優先度は 5.4/5.3 次。

## 7. 追加調査が必要事項

- `sub_00286A80` 内で `0x286a90` 以降の block 経路と dynamic entry 候補を順に追う。
- `ZBUF_1/2` の実際の packet value と `ZMSK` を確認する。現在の debug log は ZBUF を capture していない。
- `QueuePrimitive()` の `DrawAlone` reason を分類する counters を追加する。
- `ps2EntryRunner` で aggressive logs OFF build と ON build の FPS/GS stats を比較する。
- raylib OpenGL host presentation が host vsync で待っているか、raylib window loop の CPU/GPU 負荷を測る。
- `scePad2CreateSocket`, `scePad2Read`, `scePad2GetState` 呼び出しと戻り値を低頻度 log する。
- title load 時の `[dispatch:watch-call]` 対象を絞り、request completion loop が EE thread 占有かを測る。

## 8. 現在の結論

- タイトル画面表示後の低 FPS は「永続的低性能」と断定できない。run71_gsstats では初期化時に 17-28 VPS へ落ちたが、後の title 安定区間で 60.0 guest_vps / 59.8 host_fps / audio ~48k まで回復した。
- 現行実装の GS は CPU software raster backend であり、公式 GS が想定する local VRAM・16 pipeline・texture/frame 並列 port ではなく、hazard 保守的な CPU batch/draw になっている。
- 実測上、GS thread の `alone` 描画比率が高い。ただし 60fps 安定時に idle=0 であり、低 FPS の direct cause を `alone` 単体と断定はできない。
- 最も有望な性能改善軸は 2 つ:
  1. GS hazard 判断の最適化による既存 CPU backend の batching 改善。
  2. `GSRasterBackend` を host GPU backend に置き換える長期設計。
- 短期的には、低 FPS 解析より先に `0x286a90` dynamic entry 実験で初期化/タイトル進行を止めている guest path を進めるべきである。低 FPS 診断は diagnostic-off run と GS reason counters で分離する。

## 9. 2026-11-30 diag82 実測と外部調査から得た改善候補

### 9.1 diag82 低 FPS 区間の実測

`scratch/diag82_fast_1ffd70_run.log` の対戦デモ付近では、`[perf]` が `vsync=10035` 前後で `guest_vps=5.7-9.2`, `host_fps=4.3-6.2`, `audio_rate=4484-7355` を示した。同時に `[gsstats]` は:

- `tracked=0.0%`, `serialBatch=0.0%`
- `untracked=0.4-0.6%`
- `alone=89.9-90.9%`
- `upload=5.7-6.6%`
- `transfer=1.7-1.8%`
- `idle=0.0%`
- `Mpx/s=6.92-9.43`
- `[frame:upload]` は `size=640x478` の frame upload を多数繰り返す

初期化・load 区間の一部では `batches untracked/s=17-36`, `prims/batch=1`, `boxpx/batch=307200`, `Mpx/s=13-18` となり、単発の fullscreen 相当 primitive や upload/transfer が重い可能性が強い。

### 9.2 外部調査から得た方針

PCSX2 の software renderer は CPU scanline raster、worker sync、texture swizzle/unswizzle、Mpps/s を指標として管理している。PCSX2 の hardware renderer 関連 PR では、draw batching、overlap 判定、copy/barrier 削減、dirty/readback 最適化、texture cache loop の cache locality 改善が主要な性能向上手段として扱われている。

PS2Recomp 系の別フォークでは、GS hardware backend、render submission worker、lazy texture upload、texture binding cache、upload/CLUT を primitive batch の前へ hoist する方式が有効と記録されている。PS2 Web GPU 実装では、upload/CLUT ごとに dispatch を分割せず、batch 前へ移動し、同一 upload をキャッシュすることで dispatch 数を大幅削減した例がある。

### 9.3 提案 rank

1. **diagnostic-off control run**: `PS2X_ENABLE_AGRESSIVE_LOGS` OFF または watch-call を減らした control build/run で、logging overhead と GS/EE 実処理を分離する。
2. **GS hazard reason counters**: `DrawAlone` の reason を frame/depth overlap、texture read、CLUT read、upload、Z disabled などで分類する。現行 `alone=90%` がなぜ batch 化できないかを見る。
3. **upload/CLUT hoist**: upload や CLUT load が primitive batch を分割しているなら、dependency hazard が無い範囲で batch 前に寄せる。PCSX2 / PS2Recomp フォークの実績に一致。
4. **full-screen primitive strip 化**: `boxpx/batch=307200` 相当の fullscreen primitive が多く `Mpx/s` が高いなら、GS page/cache locality を考慮した strip 化 or bbox split を検討する。ゲーム出力を変えない実験が必須。
5. **texture/CLUT cache locality**: swizzle page access pattern と CLUT lookup cache を最適化する。PCSX2 の block offset loop 最適化が参考になる。
6. **render submission worker 分離**: GS front end / upload / CLUT / draw submit を game thread から切り離す。gta-vcs-recomp 系では driving/perf 改善実績が大きい。
7. **host GPU backend**: 長期案。現行 CPU GS backend を OpenGL/Vulkan/D3D11 相当へ置き換える。ただし hazard、targets、readback、swizzle/unswizzle の正確性設計が必要で、低 FPS 解消には最も効果的だがリスクも最大。

### 9.4 実施上の注意

低 FPS を上げるために GS 実処理、DMA/GIF/VIF、frame buffer 診断を無効化して見かけの FPS を稼ぐ方針は取らない。まず control build と counters で、logging overhead、EE scheduler、IOP batch、GS upload/CLUT、GS raster、host presentation の内どれが dominant かを測る。

## 10. 2026-11-30 ユーザー指示: perf 実験は許可制、クラッシュ調査優先

ユーザー指示により、ビルド時間増幅は禁止事項ではない。ただし、有力な修正候補や代替手段がある場合は、その旨を提示してユーザーの許可を求める。許可が必要な Phase に入った場合、ユーザーの判断を受け取るまではクラッシュ candidate loop を優先する。

この指示下での取り決め:

- `diag83_fast_batch4_run` 完了までは現行 crash candidate loop を止めない。
- FPS 調査はログ観測・既存 build での env 比較など、既存 runner/build を壊さない範囲で準備できる。
- 新規 perf vendor 複製、新規 CMake target、GS backend/hazard/upload/thread 変更、permanent script 追加などで build 時間や source 影響が増える実験は、実施前に候補とコスト・リスクを提示して許可を求める。
- 許可前に行える範囲: 既存 log 解析、既存 env variant 比較、提案 rank 整理、diag82/83 の窓別 FPS 集計。
- 許可を要る範囲: source patch で GS raster / scheduler / IOP batch / upload / CLUT / host presentation の挙動を変える実験、別ビルドツリー構築、長尺 full rebuild。

現行段階では、perf 改善候補 1〜7 のうち「有力修正候補として即実行すべき単独案」は未確定である。diag83 crash 進行結果を待ってから、クラッシュ進捗と FPS 候補の優先順位を判断する。

## 11. 2026-11-30 diag82 / diag83 窓別低コスト集計

既存 log 解析だけで実施した低コスト集計:

```text
python tools/analysis/ps2_perf_window_report.py --log scratch/diag82_fast_1ffd70_run.log --out scratch/ps2_perf_window_diag82_v2.txt --window 1000 --range demo:9000-13500
python tools/analysis/ps2_perf_window_report.py --log scratch/diag83_fast_batch4_run.log --out scratch/ps2_perf_window_diag83.txt --window 1000 --range demo:9000-13500
```

diag82 `demo:9000-13500`: perf_samples `102` / guest_avg `8.6` / host_avg `7.2` / host_min `2.7` / host_max `24.4` / high `0` / low `99` / mpx `10.0` / alone `87.6` / upload `7.2` / transfer `2.2` / idle `0.7` / tracked `4.79` / untracked `9.58` / boxpx `75343.6`。

diag83 `demo:9000-13500`: perf_samples `119` / guest_avg `7.3` / host_avg `6.6` / host_min `3.4` / host_max `16.9` / high `0` / low `115` / mpx `8.5` / alone `87.8` / upload `7.0` / transfer `2.3` / idle `0.5` / tracked `4.09` / untracked `8.17` / boxpx `74223.8`。

解釈: diag83 は進行距離が増えたが窓別 FPS は diag82 と同程度で、`alone` 高率・`idle` ほぼ 0 が続く。upload 単独より `alone` raster が支配的に見える。diagnostic-off control build や GS hazard reason counters のような source/build 実験に進む前に、既存 log の窓別集計と candidate loop 進行を優先する。

## 12. 2026-11-30 ユーザー指示: ランナー待機中は FPS 調査準備を進める

ユーザー指示により、毎ランナー待機中はクラッシュ candidate loop を止めないまま FPS 改善調査側の準備を進める。記録: `docs/ai/decisions/2026-11-30-runner-wait-perf-prep.md`。

待機中に実施する準備は低コスト解析に限る:
- 既存 log の `[perf]`, `[gsstats]`, `[frame:upload]` 集計
- `tools/analysis/ps2_perf_window_report.py` による窓別比較
- high FPS 復帰区間と low FPS 区間の特定
- diagnostic ログ件数と perf/gsstats 件数の分離
- 既存 exe で env 変更可な診断 flag の列挙

source patch や新規 build tree が必要な GS hazard / upload / CLUT / scheduler / thread 実験は従来どおり許可制。

diag84 partial 集計:
- 実行中に `python tools/analysis/ps2_perf_window_report.py --log scratch/diag84_fast_batch3_run.log --out scratch/ps2_perf_window_diag84_partial.txt --window 1000 --range demo:9000-13500` で生成。
- `demo:9000-13500`: perf_samples `4` / guest_avg `6.2` / host_avg `5.0` / low `4` / high `0` / mpx `7.9` / alone `90.7` / upload `5.8` / transfer `1.7` / idle `0.0` / boxpx `54272.1`。
- diag83 の同窓では perf_samples `119` / host_avg `6.6` / alone `87.8` / upload `7.0` / idle `0.5`。partial のため sample 数は小さいが、同系統の低 FPS pattern が初期観測されている。

diag83 診断ログ件数:
- `[perf]`: `204`
- `[gsstats]`: `1656`
- `[frame:upload]`: `132`
- `r010:walk`: `603`
- `r004:diag`: `2`
- `dispatch:watch-call`: `0`

示唆: 現行 runner 診断では `watch-call` ではなく perf/gsstats と r010 walk が主たるログ負荷。logging overhead の完全分離には aggressive logs OFF control build が必要だが、それは source/build 実験なので許可前に実施しない。現段階では低コスト窓別集計を蓄積し、クラッシュ側候補の runtime 確認を優先する。

## 13. 既存 exe で試せる低コスト env variant 候補

source/build 実験の前に、現行 scratch build だけで試せる診断 env 候補を列挙する。実施する場合は現行 runner/build を止めてから、同一 exe・同一 candidate track で `PS2X_STATE_HASH=100` state compare 付きの単一 run として行う。

| env | 現在 | 候補 | 目的 | リスク |
|---|---|---|---|---|
| `PS2X_GS_THREADS` | 未指定。実装上 `hardware_concurrency` から `cores-2` を `1..8` に clamp。このマシンは logical processors `12` なので既定は `8` 相当。`scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_cpu_backend.cpp:871` | `1` / `4` / `8` | raster worker 数が FPS と batch 効率へ与える影響を測る | scheduler timing・決定論性・worker sync 負荷。改善ではなく診断 |
| `PS2X_GS_ASYNC` | 既定 async。`0` で game thread 同期描画。`scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp:3251` | `0` / `1` | GS async thread が本当に EE を助けているか測る | FPS 悪化可能性。低 FPS 改善手段とは断定しない |
| `PS2X_WATCH_CALL_DIAG` | 未指定で off。`scratch/vendor/PS2Recomp/ps2xRuntime/include/ps2_log.h:133` | off のまま比較 | watch-call 負荷が今の perf/gsstats に対し無視可能か確認 | 不要ログ増加。診断のみ |
| `PS2X_GUEST_HEAP_GUARD` | `0`。`scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp:2191` | `0` 維持 | heap guard が FPS 要因でないことを確認 | 変更しない |
| `PS2X_SCHED_DETERMINISTIC` | `1`。`scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp:45` | `0` / `1` 反復 | scheduler host-clock 固定が FPS/決定論へ与える影響を分離 | 决定論性監査用。FPS 改善候補とは別軸 |

次アクション:
- diag84 完了後はクラッシュ候補 harvest/state compare を先に処理する。
- その後の空 run で、同一 candidate track・同一 exe 上の `PS2X_GS_THREADS=1/4/8` と `PS2X_GS_ASYNC=0/1` のうち最小 1 系統だけを low-cost A/B できるか評価する。
- 候補が有力で source patch へ進む場合は、ビルドコストと正確性リスクを提示して許可を求める。

## 14. perf window report 拡張と GS 内訳の追加分離

`tools/analysis/ps2_perf_window_report.py` を拡張し、`gs-thread time` の `clut`, `capture`, `clear`, `submitOther`, `other` と、batch の `prims/batch` を窓別集計へ追加した。既存 perf/gsstats log だけで実行できる低コスト解析であり、source/build 実験は不要。

diag83 demo `9000-13500`:
- host_avg `6.6` / low `115` / mpx `8.5` / alone `87.8` / upload `7.0` / transfer `2.3` / idle `0.5` / clut `0.3` / capture `0.2` / submit_other `0.4` / untracked/s `8.17` / prims/batch `189.2` / boxpx `74223.8`。

diag84 full demo `9000-13500`:
- perf_samples `116` / guest_avg `7.6` / host_avg `6.3` / low `116` / mpx `8.8` / alone `88.3` / upload `7.0` / transfer `2.2` / idle `0.1` / clut `0.2` / capture `0.2` / submit_other `0.4` / untracked/s `8.44` / prims/batch `195.6` / boxpx `73862.4` / flush_transfer `14.0` / flush_capture `3.6` / flush_clut `2.9` / flush_idle `0.0`。
- diag84 full diagnostic log counts: `[perf]` `197` / `[gsstats]` `1592` / `[frame:upload]` `130` / `r010:walk` `603` / `r004:diag` `2` / `dispatch:watch-call` `0`。
- 現行 `[gsstats] flushes/s` 行には `transfer`, `capture`, `clut`, `idle` は出るが `drawAlone`, `targetOverlap`, `readsPendingWrites`, `writesPendingReads`, `trackMismatch` は出ていない。flush reason 解析は現行 log では transfer/capture/clut/idle に限定される。

diag85 full demo `9000-13500`:
- perf_samples `80` / guest_avg `10.9` / host_avg `8.5` / low `80` / high `0` / mpx `12.7` / alone `87.5` / upload `7.7` / transfer `2.3` / idle `0.1` / clut `0.3` / capture `0.2` / submit_other `0.4` / untracked/s `12.14` / prims/batch `193.7` / boxpx `74275.8` / flush_transfer `20.0` / flush_capture `5.3` / flush_clut `3.6` / flush_idle `0.0`。
- diag85 full diagnostic log counts: `[perf]` `156` / `[gsstats]` `1256` / `[frame:upload]` `130` / `r010:walk` `603` / `r004:diag` `2` / `dispatch:watch-call` `0`。
- diag85 は diag84 同一 demo 窓より host_avg `6.3` -> `8.5`、guest_avg `7.6` -> `10.9`、untracked/s `8.44` -> `12.14` へ改善したが、`high=0` は変わらず、log 上の 60fps 復帰区間は依然特定できない。

diag87 full demo `9000-13500`:
- perf_samples `82` / guest_avg `10.7` / host_avg `8.7` / low `81` / high `0` / mpx `12.5` / alone `88.0` / upload `7.2` / transfer `2.3` / idle `0.2` / clut `0.2` / capture `0.2` / submit_other `0.4` / untracked/s `11.95` / prims/batch `195.2` / boxpx `74174.3` / flush_transfer `19.1` / flush_capture `4.9` / flush_clut `3.2` / flush_idle `0.0`。
- diag87 full diagnostic log counts: `[perf]` `155` / `[gsstats]` `1240` / `[frame:upload]` `130` / `r010:walk` `603` / `r004:diag` `2` / `dispatch:watch-call` `0`。
- diag87 は diag85 同一 demo 窓とほぼ同じ低 FPS pattern を保つ。host_avg `8.5` -> `8.7` と微小に上がっても `high=0` は同じで、visual 側の 60fps 復帰を perf log が拾えていない可能性が残る。

diag90 full demo `9000-13500`:
- report: `scratch/ps2_perf_window_diag90_full_v5.txt`
- perf_samples `85` / guest_avg `10.4` / host_avg `8.6` / host_min `4.3` / host_max `14.8` / low `85` / high `0` / mpx `12.1` / alone `87.8` / upload `7.1` / transfer `2.2` / idle `0.4` / clut `0.2` / capture `0.2` / submit_other `0.4` / untracked/s `11.53` / prims/batch `195.0` / boxpx `73213.7` / flush_transfer `19.2` / flush_capture `4.8` / flush_clut `3.2` / flush_idle `0.0`。
- diag90 full diagnostic log counts: `[perf]` `170` / `[gsstats]` `1368` / `[frame:upload]` `132` / `r010:walk` `603` / `r004:diag` `2` / `dispatch:watch-call` `0`。
- diag87 vs diag90 の demo 窓では host_avg `8.7` -> `8.6`、guest_avg `10.7` -> `10.4`、untracked/s `11.95` -> `11.53` とほぼ横ばい。candidate `0x1fdd70` -> `0x1fdd00` -> `0x1fdcf0` -> `0x1fdcb0` の dispatch 進行は FPS 窓の 60fps 復帰を顕著に変えていない。

初期解釈:
- demo 低 FPS 区間では `capture`・`clut`・`submitOther` は小さく、host presentation や CLUT/submit が GS thread 内で主因に見える証拠は弱い。
- 低 FPS 区間は `alone` 高率、`untracked/s` 低、`prims/batch` 高、`boxpx` 低め。単純な fill-rate 不足というより、primitive が batch されず alone 描画される割合が高い状態として観測される。
- 高 guest_vps 区間では `untracked/s` が高く `prims/batch` が低い。batch 化されている場面では raster が並列で回っている可能性が見える。
- ただし host_fps は `SetTargetFPS(60)` の host loop 側でも低く、`UploadFrame` / raylib `EndDrawing` 側の待機・texture update 候補は source/build 実験なしには確定できない。

次の低コスト準備:
- `[gsstats] flushes/s` の `drawAlone`, `targetOverlap`, `readsPendingWrites`, `writesPendingReads`, `trackMismatch`, `transfer`, `clut` 件数を窓別解析できるか評価する。
- `PS2X_GS_THREADS=1/4/8` の env 反復が、現行 candidate track で state divergence なく batch/hazard pattern を変えるかを観測できるか準備する。
- host loop 側の upload/present 負荷を確定するには、既存 log では `[frame:upload]` 件数と perf/gsstats 内訳までしか使えない。source/build 実験になるため、候補として提示してから許可を求める。

## 15. remote interactive run baseline と diag98 窓比較

remote job:
- slug: `relay_run_fps_2`
- remote status: `exit=0` / `runExit=0` / `buildExit=0` / `runDetail=completed`
- remote final: `last_pc=0x1f8570`, `RA=0x280e00`
- local artifact: `scratch/relay_artifacts/relay_run_fps_2/run.log` `1,041,589` bytes @ `15:19:15`
- perf report: `scratch/ps2_perf_window_relay_run_fps2_v5.txt`
- overall: perf_samples `134`, guest_avg `19.8`, host_avg `9.7`, host_min `2.7`, host_max `18.9`, high `0`, low `122`
- demo `9000-13500`: perf_samples `74`, guest_avg `12.0`, host_avg `9.2`, low `70`, high `0`, alone `87.5`, upload `7.4`, transfer `2.3`, idle `0.0`, untracked/s `13.38`, prims/batch `195.7`, boxpx `74603.7`

local diag98:
- log: `scratch/diag98_fast_1ffc10_run.log` `1,075,863` bytes @ `16:28:07`
- perf report: `scratch/ps2_perf_window_diag98_fast_1ffc10_v5.txt`
- demo `9000-13600`: perf_samples `83`, guest_avg `10.8`, host_avg `8.7`, low `82`, high `0`, alone `87.8`, upload `7.3`, transfer `2.3`, untracked/s `12.47`, prims/batch `189.8`, boxpx `73356.4`

比較解釈:
- remote interactive run は成功したが、FPS pattern は local とほぼ同じ。demo 窓で remote `host_avg=9.2` / local `host_avg=8.7` と remote がわずかに高いが、build profile (`fps-pdb`) と同期時点 candidate が異なるため単変数比較ではない。
- `relay_run_fps_2` は remote blocker `0x1f8570` 時点の古い scratch 状態。現行 local は `0x1ffbc0` まで進んでいる。
- 新 remote job `relay_run_fps_diag99` は `0x1ffc10`, `0x1ffbc0`, `0x239440` block static batch を含む現行 scratch を remote build する。完了後に `relay_run_fps_2` と demo 窓を比較し、candidate 進行と FPS 窓の関係を見る。

remote 側へ次に投げる実験候補:
- 同一 remote profile / 同一 candidate track で `PS2X_GS_THREADS=1/4/8` の env A/B。
- 同一条件で `PS2X_GS_ASYNC=0/1` の env A/B。
- ただし `relay_run_fps_diag99` の baseline を先に取得し、remote 側の interactive run / build config 差を固定してから行う。

## 16. diag99 local FPS window

- log: `scratch/diag99_fast_1ffbc0_run.log` `1,096,761` bytes @ `16:51:05`
- perf report: `scratch/ps2_perf_window_diag99_fast_1ffbc0_v5.txt`
- demo `9000-13600`: perf_samples `108`, guest_avg `8.3`, host_avg `6.6`, low `108`, high `0`, mpx `9.6`, alone `87.9`, upload `7.3`, transfer `2.3`, untracked/s `9.34`, prims/batch `187.1`, boxpx `75565.8`
- 比較:
  - diag90 demo `9000-13500`: host_avg `8.6`
  - diag98 demo `9000-13600`: host_avg `8.7`
  - diag99 demo `9000-13600`: host_avg `6.6`
- 解釈: `0x1ffc10` / `0x1ffbc0` / `0x239440` block static batch 適用後の dispatch 進行は、FPS 窓の改善をもたらしていない。scheduler 到達 PC は進んだが demo FPS はむしろ低下。machine load 変動を完全には排除できないため、remote 側同一 profile で `relay_run_fps_diag99` を取り、再現を確認する。

## 17. diag100 local FPS window

- log: `scratch/diag100_fast_1ffb70_run.log` `1,095,856` bytes @ `17:12:28`
- perf report: `scratch/ps2_perf_window_diag100_fast_1ffb70_v5.txt`
- final scheduler blocker: `last_pc=0x246870`, `RA=0x1b3158`, `branch_pc=0x1b3150`
- demo `9000-13600`: perf_samples `91`, guest_avg `9.9`, host_avg `8.3`, low `89`, high `0`, mpx `11.6`, alone `87.9`, upload `7.1`, transfer `2.2`, untracked/s `11.47`, prims/batch `199.4`, boxpx `72030.8`
- 比較:
  - diag98 demo: host_avg `8.7`
  - diag99 demo: host_avg `6.6`
  - diag100 demo: host_avg `8.3`
- 解釈: diag99 の極端な低さから回復したが、candidate 進行と FPS の単調改善は成立していない。low count は diag98 `82` -> diag100 `89` で demo 低 FPS 区間は増えている。remote diag99 / diag101 で再現を見る。

## 18. diag101 local FPS window

- log: `scratch/diag101_fast_246870_run.log` `1,104,497` bytes @ `17:34:22`
- perf report: `scratch/ps2_perf_window_diag101_fast_246870_v5.txt`
- final scheduler blocker: `last_pc=0x1ff9a0`, `RA=0x28112c`, `branch_pc=0x281124`
- demo `9000-13600`: perf_samples `109`, guest_avg `8.2`, host_avg `7.1`, low `107`, high `0`, mpx `9.6`, alone `87.1`, upload `7.8`, transfer `2.3`, untracked/s `9.40`, prims/batch `189.8`, boxpx `74295.8`
- 比較:
  - diag98 demo: host_avg `8.7`
  - diag99 demo: host_avg `6.6`
  - diag100 demo: host_avg `8.3`
  - diag101 demo: host_avg `7.1`
- 解釈: scheduler blocker は `0x246870` から `0x1ff9a0` へ進んだが、demo FPS は diag100 から低下。dispatch 進行と FPS の相関は依然弱い。local fast chain の machine/load 変動は排除できないため、remote diag101 の同一 profile 内比較を待つ。

## 19. remote diag99 FPS window と local non-determinism

- remote job: `relay_run_fps_diag99` / profile `fps-pdb`
- status: `exit=0`, `runExit=0`, `buildExit=0`, `runDetail=completed`
- remote run.log copied: `scratch/relay_artifacts/relay_run_fps_diag99/run.log` `1,043,297` bytes @ `17:33:05`
- perf report: `scratch/ps2_perf_window_relay_run_fps_diag99_v5.txt`
- final scheduler blocker: `last_pc=0x1ffb70`, `RA=0x280e00`
- demo `9000-13500`: perf_samples `74`, guest_avg `12.0`, host_avg `9.1`, low `71`, high `0`, alone `87.4`, upload `7.4`, transfer `2.3`, idle `0.0`, untracked/s `13.39`, prims/batch `197.1`, boxpx `74477.5`
- state compare:
  - `relay_run_fps_2` vs `relay_run_fps_diag99`: `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`。
  - local diag98 vs remote diag99: `NON_DETERMINISTIC`, first diff `parts_sched` / `sched` @ `100`, `ram` @ `200`, CPU/delay/gpr128 @ `2400`。
- 解釈: remote profile 内では再実行の再現性が見えるが、local fast build/profileとは scheduler 初期段階から分岐している。従って remote FPS と local FPS を同一 run seriesとして直接比較できず、remote内 track と local内 track を分離して扱う。
- remote `relay_run_fps_diag101` を `0x1ff9a0` 適用後の current scratch で送信済み。次 remote run は remote profile内の candidate反映効果のみを見るために使う。

## 20. diag98〜diag101 local candidate反映とFPS窓の分離

- local state compare:
  - diag98 vs diag101: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`
  - diag99 vs diag101: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`
  - diag100 vs diag101: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`
- local demo host_avg:
  - diag98 `8.7`
  - diag99 `6.6`
  - diag100 `8.3`
  - diag101 `7.1`
- 解釈: diag98以降の candidate apply は、terminal scheduler missing target を進める効果はあるが、state-hash が sampled する `vblank 100..13600` の guest 状態には変化を与えていない。したがって diag98〜diag101 の demo FPS 差は candidate 反映後の guest 状態変化ではなく、local host load / logging / build variant の変動として扱う必要がある。
- 次の判定に必要なもの: candidate反映が FPS窓へ実際に効くのは、blockerが sampled window 内で実行される、または missing target 解消により scheduler が 13600 以降の状態を通常実行できるようになった場合のみ。`diag102` / remote `diag101` 完走後の `vblank` 進行と perf窓で区別する。

## 21. local fast build と remote fps-pdb profile の非一致

- local fast build cache:
  - `scratch/build/PS2Recomp/CMakeCache.txt`
  - `CMAKE_CXX_FLAGS_RELEASE=/O2 /Ob2 /DNDEBUG`
  - `CMAKE_EXE_LINKER_FLAGS_RELEASE=/INCREMENTAL:NO`
- remote `fps-pdb` profile:
  - `\\192.168.2.114\Build\relay\profiles.json`
  - `CMAKE_CXX_FLAGS_RELEASE=/Zi /O2 /Ob2 /Oi /GL /Gy /Gw /GF /Zc:inline /fp:fast /DNDEBUG /arch:AVX2 /GS- /Qspectre-`
  - `CMAKE_EXE_LINKER_FLAGS_RELEASE=/DEBUG:FULL /MAP /LTCG /OPT:REF /OPT:ICF`
- 観測:
  - remote `relay_run_fps_2` vs remote `relay_run_fps_diag99`: `DETERMINISTIC`
  - local fast diag98/diag99 vs remote `relay_run_fps_diag99`: `NON_DETERMINISTIC`, first divergence scheduler `vblank100`, RAM `vblank200`, CPU/delay/gpr128 `vblank2400`
- 暫定解釈: remote profile内は再現性がある。local fast と remote fps-pdb は compiler/linker flags が異なるため、同一 candidate状態でも guest状態が初期段階から分岐しうる。特に `/fp:fast` は COP1 分岐、`GL/LTO` は scheduler timing/codegen分岐の原因候補。断定は未確認。
- 運用方針: remote FPSは remote profile内 track、local FPSは local fast trackで評価する。cross-host直接比較には local release_pdb run または同一 profile remote run が必要。

## 22. remote diag101 FPS window

- remote job: `relay_run_fps_diag101` / profile `fps-pdb`
- local notify: `exit:0` @ `18:28:58`
- copied run.log: `1,046,297` bytes @ `18:28:40`
- final scheduler blocker: `last_pc=0x1ff990`, `RA=0x280dd4`
- perf report: `scratch/ps2_perf_window_relay_run_fps_diag101_v5.txt`
- demo `9000-13500`: perf_samples `75`, guest_avg `11.8`, host_avg `9.1`, low `72`, high `0`, alone `87.5`, upload `7.4`, transfer `2.3`, idle `0.0`, untracked/s `13.22`, prims/batch `192.4`, boxpx `74577.9`
- 比較:
  - remote `relay_run_fps_2`: demo host_avg `9.2`
  - remote diag99: demo host_avg `9.1`
  - remote diag101: demo host_avg `9.1`
- 解釈: remote profile内では candidate反映により terminal blockerが進んだが、demo FPS窓は変わらない。remote state compareは relay2/diag99/diag101間で `DETERMINISTIC`。local diag102とremote diag101は scheduler vblank100から非一致であり、remote/local FPSは分離して扱う。

## 23. diag102〜diag106 local chain

| run | terminal blocker | state compare | demo `9000-13600` | 解釈 |
|---|---:|---|---:|---|
| `diag102_fast_1ff9a0_run` | `0x1ff990` | diag101 vs diag102 deterministic common `100..13600` | host_avg `7.5` / perf_samples `96` / low `96` | terminal blocker進行、FPS窓はlocal variation |
| `diag103_fast_1ff990_run` | `0x1ff950` | diag102 vs diag103 deterministic common `100..13600` | host_avg `8.7` / perf_samples `82` / low `79` | candidate反映効果は未確認 |
| `diag104_fast_1ff950_run` | `0x1ff5a0` | diag103 vs diag104 deterministic common `100..13600` | host_avg `8.8` / perf_samples `83` / low `82` | dispatch進行は進むがFPS窓不変 |
| `diag105_fast_1ff5a0_run` | `0x1ff4a0` | diag104 vs diag105 deterministic common `100..13600` | host_avg `7.9` / perf_samples `95` / low `95` | dispatch進行は進むがFPS窓不変 |
| `diag106_fast_1ff4a0_run` | `0x1ff3e0` | diag105 vs diag106 deterministic common `100..13600` | host_avg `7.6` / perf_samples `94` / low `93` | dispatch進行は進むがFPS窓不変 |

- local candidate chainのsampled stateはdiag98以降 `vblank100..13600`で同じ。terminal blockerだけが進む。
- local demo FPS差: diag102 `7.5`, diag103 `8.7`, diag104 `8.8`, diag105 `7.9`, diag106 `7.6` は、同一sampled state上ではhost load variationとして扱う。candidate反映がFPS窓へ効いたとはまだ言わない。
- `diag106` で `0x1ff3e0` runtime confirmed / apply済み。`diag107` は `0x1ff3e0` 反映後の terminal blockerとFPS窓を回収予定。候補 `0x1ff3d0`, `0x1fb000`, `0x1fa030` 等はruntime evidence待ち。

## 24. remote diag102 送信

- remote job: `relay_run_fps_diag102` / profile `fps-pdb`
- accepted: `2026-11-30T18:33:49+09:00`
- status: `building`, remote pid `2940`
- sync source: candidates `0x1ff9a0`, `0x1ff990`, `0x1ff950` apply済み scratch
- 目的: remote profile内 terminal blocker進行とdemo FPS窓が候補反映で動くかを確認する。local diag104のterminal `0x1ff5a0` は送信前に適用済みだが、remote diag102 jobのbuild開始時点はlocal diag104完了前であり、remote側で同じ進行になるかはrun logで確認する。
- 2026-11-30 19:10 時点: remote statusは `building`、`build.log` は `18:34:03` の `コード生成しています` まで、run.log と成果物は未確認。remote profileビルドは local fast build より長い可能性があり、現段階では異常断定しない。完了通知を待つ。
- 2026-11-30 19:24 時点: remote build完了 `buildExit=0` @ `19:16:00`。status `state=running`, `detail=run`, pid `3564`。remote run.logは `985,250` bytes @ `19:24:27` まで、vblank `10100` 付近まで進行。まだ未完了。

## 25. remote diag102 完了と remote candidate進行

- remote job: `relay_run_fps_diag102` / profile `fps-pdb`
- local notify: `exit:0` @ `19:28:32`
- remote status: `done`, `runDetail=completed`, `runExit=0`, `buildExit=0`
- copied run.log: `1,053,110` bytes @ `19:28:23`
- artifacts: exe `56,169,472` bytes @ `19:15:55`, pdb `172,265,472` bytes, map `34,883,388` bytes
- final: `last_pc=0x1ff5a0`, `RA=0x28112c`, `branch_pc=0x281124`
- heap summary: `allocFailCount=0`
- scheduler handle probe: primary object handler table `+0x68` に `0x1ff5a0`, `0x1ff4a0`, `0x1ff3e0`, `0x1ff3d0` Read OK。remote runでも同一候補順が見える。

remote state compare:
- remote diag101 vs remote diag102: `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`
- remote diag99 vs remote diag102: `DETERMINISTIC`, common `100..13600`, `fields_first_diff={}`

remote FPS:
- perf report: `scratch/ps2_perf_window_relay_run_fps_diag102_v5.txt`
- demo `9000-13500`: perf_samples `79`, guest_avg `11.2`, host_avg `8.8`, low `77`, high `0`, alone `87.5`, upload `7.4`, transfer `2.3`, untracked/s `12.52`, prims/batch `194.1`, boxpx `74483.0`
- 比較: remote relay2 `9.2`, remote diag99 `9.1`, remote diag101 `9.1`, remote diag102 `8.8`

判定:
- remote terminal blockerは `0x1ffb70` -> `0x1ff990` -> `0x1ff5a0` へ進行。
- remote profile内 state compareは deterministicだが、demo host_avgは candidate反映で改善していない。diag102の `8.8` は remote host variationの範囲として扱う。
- local diag104 terminal `0x1ff5a0` と remote diag102 terminal `0x1ff5a0` が一致。local fast chainとremote fps-pdb chainの terminal blockerはここで同じに揃ったが、sampled state比較は profile non-determinismのため別 track のまま扱う。
- remote harvestの `0x1ff5a0` は local現行 registerで `ALREADY_REGISTERED`。remote build時点では未登録候補として到達し、localが先行apply済みであることを意味する。

## 26. remote diag104 送信

- remote job: `relay_run_fps_diag104` / profile `fps-pdb`
- local poller: pid `13564` / log `scratch/relay_run_fps_diag104.log`
- current scratch sync対象: candidates `0x1ff5a0`, `0x1ff4a0`, `0x1ff3e0` apply済み
- 目的: remote profile内で local diag106 terminal `0x1ff3e0` 以降へ blockerが進行するか、demo FPS窓が変化するかを測る。remote/local direct compareではなく remote track内変化として評価する。
- 2026-11-30 19:40 時点: remote statusは `state=queued`, `blockedBy=encoder`, `detail=waiting-gate`。`.114` 側の待ち行列 gateで保持されている。job自体は `19:39:21` に `build.log` を開始している。異常処置はしない。
- 2026-11-30 19:51 時点: remote statusは `state=queued`, `blockedBy=encoder`, `detail=waiting-gate` を保持。`remote job-runner.ps1` の gateは `Test-EncoderActive` として `.114` 上の `AmatsukazeCLI` / `x264*` / `x265*` プロセスを検出し、その間 remote build/runを開始しない。local `diag107_fast_1ff3e0_run` 実行中であり、remote jobは追加送信しない。

## 27. diag107完了とlocal terminal blocker進行

- `diag107_fast_1ff3e0_run` 完了: notify `exit:0` @ `19:57:28` / elapsed `14分51秒` / log `1,094,228` bytes @ `19:57:27` / final `last_pc=0x239300`, `RA=0x13581c`, `branch_pc=0x135814`。
- heap summary: `heapBase=0x39b100`, `heapEnd=0x1fcb180`, `heapLimit=0x2000000`, `maxAllocEnd=0x1fcb180`, `callbackFloor=0x1f00000`, `callbackTop=0x1fd8000`, `minGap=0x10e80`, `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`, `guard=off`。
- diag106 vs diag107 state compare: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。terminal blockerは `0x1ff3e0` -> `0x239300` へ進行。
- candidate `0x239300` evidence: `classification=A`, `runtime_confirmed=True`, `static_present=True`; apply PASS; register `g_ps2RecompiledFunctionTable[320702] = sub_00239290_0x239290; // 0x239300`; direct call targets `0x1f3860`, `0x20d090` はregister済み。
- FPS report `scratch/ps2_perf_window_diag107_fast_1ff3e0_v5.txt`: demo `9000-13655` host_avg `7.1`, perf_samples `105`, low `105`, high `0`, alone `87.0%`, upload `7.8%`, transfer `2.5%`。
- Judgment: local candidate反映はterminal blocker進行を作るが、FPS窓改善は未確認。次は remote diag104完了待ちと `diag108_fast_239300` local runによる次terminal blocker/FPS窓確認。

## 28. external review `hokuto-convert-fps-fix-gs-cpu-backend-v3.md` 精査

- 対象: `I:\マイドライブ\kilo\external_review\hokuto-convert-fps-fix-gs-cpu-backend-v3.md`
- 結論: Step 1の診断カウンタ追加は低リスクで実施価値が高い。Step 2の `QueuePrimitive` 置換は本命候補だが、視覚崩れ・VRAM alias・batching決定論のリスクがあるため、Step 1実測と隔離A/B比較を経てから実装すべき。
- 現行ログとの整合: `diag107` / `diag108` のGS timeは `alone` が `87.0%` / `91.1%` で支配的。demo FPS窓は `host_avg 7.1` / high 0 / low 105。dispatch candidate反映だけではFPS窓は改善していない。
- 現行コードの直接原因候補は確認済み:
  - `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_cpu_backend.cpp:1061` は `QueuePrimitive()` で `frame` / `depth` の `PageSpan` を `scissor.x1` / `scissor.y1` の全域で計算している。
  - `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_cpu_backend.cpp:1086` の `spansOverlap(frame, depth)` と `readsChanged(...)` は、プリミティブ実描画範囲ではなくシザー全域のpage overlapで `DrawAlone` を選んでいる。
  - `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_cpu_backend.cpp:1070` は `ctx.clamp` bit1が立つとtexture extentを `1024` へ広げる。
  - `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_cpu_backend.cpp:1276` は `m_pendingPixels >= kMinParallelPixels && RasterParticipants() > 1u` で初めてworkersを使う。`DrawAlone` は `DrawPrimitive(batch)` を同期単独実行するため、alone比率が高いとworker parallel rasterが無効になる。
  - `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_cpu_backend.cpp:2936` の `MakePixelPipeline()` は `ZTST` の2bitのみを読み、`ZTE` bit16を参照していない。したがって `ZTE=0` を「Z無効」としてbatching最適化へ流すのは危険で、v3の保守的除外は妥当。
- 実装推奨順:
  1. Step 1のみをscratch vendorへ追加し、`alone_reasons` と `z_modes` を実測する。診断カウンタの追加は挙動を変えない。
  2. `aloneFrameDepthOverlap` が支配的なら、Step 2のprimitive boundsベースpage span分離が主因除去候補。
  3. Step 2は同一binary内のA/B gate、または同一profile隔離buildでの比較が望ましい。remote `fps-pdb` 内Before/Afterと local fast isolationの両方で、`demo 9000-13655` FPS、`black_frames`、state hash、VRAM hash、目視表示を確認する。
  4. `PS2X_GS_STATS` / `PS2X_PERF_LOG` は `getenv(...) != nullptr` 判定のため `=0` では無効化できない。純速度比較では環境変数をunsetにし、`PS2X_ENABLE_AGRESSIVE_LOGS=OFF` はCMakeビルドオプションで分離する。
- 懸念点:
  - Step 2はempty bounds primitiveを `return` する。現状は空boundsもpendingにpushする。描画副作用がないなら妥当だが、palette/clutやdisplay latch境界への影響をstate hash/screenshotで確認する必要がある。
  - Step 2はdepth read用のspanとdepth write用のspanを分離する。Z読みだけの場合、texture samplingがdepth bufferを共有していてもwriteしないため安全側だが、既存 `spanKey` / `canTrack` 条件でflushが増える可能性がある。FPS改善とflush増加を分けて評価する必要がある。
  - Step 2はvisual correctnessを伴う。`alone` を減らしても表示崩れが出た場合は非採用とし、D3D11 raster backendへ進むか、より狭い例外条件（spriteのみ / ZTE=1 write-only のみ）で段階適用する。

## 29. FPS改善用分離ソースでStep2実装

- 分離先: `scratch/vendor_fps/PS2Recomp`（dispatch/candidate側 `scratch/vendor/PS2Recomp` とは分離）。
- 適用内容:
  - Step1: `GSStatCounters` へ `alone_reasons` と `z_modes` を追加。
  - Step2: `GSCpuBackend::QueuePrimitive` を bounds-based page span版へ置換。
  - Step2では `depthAccess` / `depthWritten` / `depthTop` を分離し、`ZTE=0` は `depthReads=true` として保守的に扱う。
  - 既存の dispatch candidate `0x24d210` は copy前に反映済みなので、FPS variantは `diag108` 終了時点の状態を含む。
- build: `scratch/build/PS2Recomp_fps` へ `diag_fps_step2_configure` を開始。local runnerは `diag108` 完了後のため待機解除済み。
- 次検証:
  1. FPS variant build/runを `diag108` と同じenv系で実行し、`demo 9000-13600` の host_avg、alone、alone_reasons、z_modes、flush理由を確認する。
  2. `PS2X_STATE_HASH=100` の `diag108` vs `diag_fps_step2` 比較は、GS backend変更がguest stateに意図しない影響を与えたかを見る補助として扱う。GS raster ordering変更に伴うRAM/VRAM state差分が出たら、FPS改善とvisual correctnessを分離して判断する。
  3. FPS variantが良好なら remote `fps-pdb` へ `relay_run_fps_diag104` 完了後に同一分離方針で送り、remote profile内 Before/Afterを測る。
- Judgment: 計測だけ止め、本命改修は `scratch/vendor_fps` 側で実施する。main dispatch treeにはvisual/determinism確認完了までGS Step2を入れない。
- 分離徹底: 一時的に main dispatch tree `scratch/vendor/PS2Recomp/.../gs_cpu_backend.cpp` へ Step1診断カウンタを入れていたが、FPS分離方針に反するため `scratch/gs_backend_diag109_step1_before.cpp` から元へ戻した。main dispatch treeは dispatch candidate apply のみ。GS診断/本命変更は `scratch/vendor_fps` に限定する。
- 恒久方針: `docs/ai/decisions/2026-11-30-fps-source-separation-external-review-v3.md`。FPS改善は external review v3 の Step1・Step2・Step3を分離 `scratch/vendor_fps` で実施し、クラッシュ調査側 `scratch/vendor` へ混入させない。
- Step3反映: 初回 `diag_fps_step2_fast_build` は aggressive logs ONのまま進めかけたが停止し、`diag_fps_step2_reconfigure_off` で `PS2X_ENABLE_AGRESSIVE_LOGS=OFF` へ再設定開始。
- `diag_fps_step2_reconfigure_off` 完了: notify `exit:0` @ `20:41:04` / log `14,589` bytes @ `20:41:04` / `scratch/build/PS2Recomp_fps/CMakeCache.txt` の `PS2X_ENABLE_AGRESSIVE_LOGS:BOOL=OFF` を実測確認。`diag_fps_step2_off_build` pid `696` 開始。

## 30. remote diag104完了とremote blocker進行

- remote job: `relay_run_fps_diag104` / profile `fps-pdb`。
- remote status: `done`, `exit=0`, `buildExit=0`, `runExit=0`。
- remote artifacts: exe `56,169,472` bytes @ `21:02:44`, PDB `172,265,472` bytes, map `34,883,369` bytes。
- copied run log: `scratch/relay_artifacts/relay_run_fps_diag104/run.log` `1,045,125` bytes @ `21:14:26`。
- final remote blocker: `last_pc=0x239300`, `RA=0x13581c`。remote `relay_run_fps_diag102` terminal `0x1ff5a0` から `0x239300` へ進行。
- remote candidate harvest: `0x239300` registered locally `ALREADY_REGISTERED`, `classification=A`, `runtime_confirmed=True`, `current_register_line=g_ps2RecompiledFunctionTable[320702] = sub_00239290_0x239290; // 0x239300`。
- remote state compare:
  - remote diag102 vs remote diag104: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。
  - remote diag99 vs remote diag104: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。
- remote FPS: `demo 9000-13500` host_avg `9.0`, perf_samples `74`, low `71`, high `0`, alone `87.4%`, upload `7.4%`, transfer `2.3%`。
- Interpretation: remote profile内では candidate反映により terminal blockerが `0x1ff5a0` -> `0x239300` へ進み、stateもremote内では deterministic。しかし remote FPS窓は diag102 `host_avg 8.8` から `9.0` の微小差で、本命改善とは判定しない。GS `alone` 支配は remoteでも維持されている。
- 114/localマッピング: 114 remoteはビルドに時間のかかるFPS調査側、localはクラッシュ調査側として使う。恒久: `docs/ai/decisions/2026-11-30-remote-114-fps-local-crash-parallel-mapping.md`。
- `relay_run_fps_diag105` は current scratch/vendor candidate chainを反映しているが、remote側の主用途はFPS baselineとして扱う。dispatch candidate primary進行は local `diag109_fast_24d210_build` / `diag109_fast_24d210_run` で行う。

## 31. local diag109 runとdispatch進行

- `diag109_fast_24d210_run`: `exit:0` / elapsed `16分5秒` / log `1,107,164` bytes @ `00:01:37`。
- final blocker: `last_pc=0x1fc4c0`, `RA=0x280dd4`, `branch_pc=0x280dcc`。
- heap summary stable: `heapBase=0x39b100`, `heapEnd=0x1fcb180`, `heapLimit=0x2000000`, `callbackTop=0x1fd8000`, `allocFailCount=0`, `guardHits=0`。
- state compare: diag108 vs diag109 `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。terminal blockerは `0x24d210` -> `0x1fc4c0`。
- candidate `0x1fc4c0`: harvest `1`件 / evidence `classification=A`, `runtime_confirmed=True`, `static_present=True` / apply `2 generated edits, 1 register lines` / audit `PASS`。register: `g_ps2RecompiledFunctionTable[258350] = sub_001FAFF0_0x1faff0; // 0x1fc4c0`。
- FPS demo `9000-13668`: host_avg `7.5`, perf_samples `96`, low `94`, high `0`, alone `87.3%`。dispatch candidate進行だけではFPS窓改善なし。
- 並行状態: dispatch側は `diag110_fast_1fc4c0_build` 完了後、`diag110_fast_1fc4c0_run` を実行中。
- `diag_fps_step2_off_build` 完了: notify `exit:0` @ `00:23:07` / elapsed `59分29秒` / log `5,587` bytes / FPS variant exe `55,732,224` bytes @ `00:22:33`。
- FPS成果判断: local FPS variant run未実施のため、Step2 bounds-based batchingの効果測定はまだ。local runner同時起動禁止により `diag110_fast_1fc4c0_run` 完了後に `diag_fps_step2_off_run` を開始する。remote `vendor_fps` 分離評価は remote FPS baseline `relay_run_fps_diag105` 完了後。

## 32. local diag110 runとFPS run開始

- `diag110_fast_1fc4c0_run`: `exit:0` / elapsed `15分13秒` / log `1,099,691` bytes @ `00:24:08`。
- final blocker: `last_pc=0x1ff3d0`, `RA=0x280f38`。terminal blockerは `0x1fc4c0` -> `0x1ff3d0`。
- diag109 vs diag110 state compare: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。
- candidate `0x1ff3d0`: harvest `1`件 / evidence `classification=A`, `runtime_confirmed=True`, `static_present=True` / apply `2 generated edits, 1 register lines` / audit `PASS`。
- FPS demo `9000-13668`: host_avg `7.1`, perf_samples `108`, low `108`, high `0`, alone `86.6%`。dispatch candidate進行だけではFPS窓改善なし。
- `diag_fps_step2_off_run` 開始: pid `5652`。これで FPS variant runの `alone`, `alone_reasons`, `z_modes`, demo FPS, state compare, black_framesを測定する。

## 33. FPS Step2 local variant初回実測

- run: `diag_fps_step2_off_run` / `exit:0` / elapsed `9分3秒` / log `965,524` bytes @ `00:35:17`。
- final blocker: `last_pc=0x1fc4c0`, `RA=0x280dd4`。heap summary stable。
- perf demo `9000-13600`: host_avg `12.7`, perf_samples `50`, low `34`, high `0`, black_max `1`, alone `0.0%`, upload `13.6%`, transfer `4.4%`。
- baseline comparison:
  - local diag109 demo `9000-13668`: host_avg `7.5`, alone `87.3%`。
  - local diag110 demo `9000-13668`: host_avg `7.1`, alone `86.6%`。
  - FPS Step2 variantでは `alone` は 0% になったが、demo host_avg `12.7` へ改善。
- GS diagnostic:
  - `alone_reasons`: `frame_depth=0 reads_frame=0 reads_depth=0 self_alias=0`。
  - `z_modes`: `zte0=0 no_access` 支配、`read_only/write_only/read_write=0`。
  - gs-thread time 例: `serialBatch=54.3%`〜`71.7%`、`alone=0.0%`。
- Negative signal:
  - `flush_transfer` が demo window で `2428.2/s` 相当と非常に多い。
  - diag109 vs FPS Step2 variant state compare は `NON_DETERMINISTIC`。first diff: `parts_sched/sched` @ `100`, `parts_ram/ram` @ `200`, `ctx/eeCycle/cpu/delay/gpr128` @ `2400`, `parts_cop1` @ `13100`。
- Interpretation: Step2 bounds-based batching は FPS改善の手応えを出す一方で、guest scheduler / RAM / COP1 の分岐を早期から起こしている。visual correctness未確認のため main dispatch treeへ反映不可。次のFPS workは「visual + VRAM/state safety gate」を優先し、safeな batch flush条件または pure speed control runを vendor_fps側で分離して行う。

## 34. 緊急FPS優先度とfast candidate runner

- ユーザー指示: 速度比較より早急なFPS向上が急務。FPSが上がらないとクラッシュ調査ランナーが1回15分以上かかり、candidate loop効率が低下する。
- 恒久方針: `docs/ai/decisions/2026-11-30-candidate-runner-fast-env-and-fps-priority.md`。
- 即時反映: local dispatch runnerの既定envから `PS2X_PERF_LOG` と `PS2X_GS_STATS` を外す。candidate harvest/state compareに必須な `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1` だけを使う。
- 解析用 full diagnostic run: `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1` は必要なFPS/GS/heap原因解析時だけ個別実行する。
- 期待効果: 診断log/GS統計負荷を削るだけで wall timeが短縮される可能性がある。純速度比較は vendor_fps側で `PERF_LOG` / `GS_STATS` unset の control runを行う。
- 禁止: GS raster、DMA/GIF/VIF、frame buffer更新自体を無効化して見かけの wall timeだけ短縮する方針は取らない。

## 35. diag112 / diag113 fast runner wall time

- `diag112_fast_1ff1a0_run`: `exit:0` / elapsed `17分22秒` / log `907,558` bytes @ `01:26:41` / terminal blocker `0x1ff100` / `RA=0x280dd4` / heap `allocFailCount=0` `guardHits=0`。
- `diag113_fast_1ff100_run`: `exit:0` / elapsed `15分3秒` / log `940,361` bytes @ `01:55:03` / terminal blocker `0x1fefe0` / `RA=0x280f38` / heap `allocFailCount=0` `guardHits=0`。
- 両 run の既定envは heap diagnostic を保持し、`PS2X_PERF_LOG` と `PS2X_GS_STATS` を外している。
- 1 runだけの差だが、fast envで wall timeは `17分22秒` -> `15分3秒` へ短縮した。candidate loop効率の改善として有効だが、FPS窓自体の改善は未測定。
- `diag112` vs `diag113`: state compare `DETERMINISTIC`, common vblank `100..13700`, first diff none。

## 36. remote vendor_fps 分離評価開始

- remote profilesに `fps-pdb-vendor-fps` を追加済み。build sourceは remote共有上の `scratch/vendor_fps/PS2Recomp`、build dirは `scratch/build/PS2Recomp_fps_pdb`。
- `background_build_remote.ps1` に `-SyncVendorFps` を追加し、このフラグを渡した remote job だけ `scratch\vendor_fps` を remote共有へ同期する。
- 送信済み remote job: `relay_run_fps_diag106_vendor_fps`。profile: `fps-pdb-vendor-fps`。run envは full diagnostic: `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`。
- 目的: localで出た Step2 bounds-based batchingの手応えを、main dispatch treeへ混入させずに remote側で FPS窓・state・visual safetyの切り分けに使う。完了まで main vendor へ GS成果は入れない。

## 37. remote diag106 vendor_fps 実測

- remote job: `relay_run_fps_diag106_vendor_fps` / profile `fps-pdb-vendor-fps` / `-SyncVendorFps`。
- build milestone: `relay_run_fps_diag106_vendor_fps_build` completed, remote state `running`, elapsed `42分34秒`。
- final: `exit:0`, elapsed `52分9秒`, copied run log `scratch/relay_artifacts/relay_run_fps_diag106_vendor_fps/run.log` `1,028,475` bytes @ `02:50:50`。
- copied artifacts: exe `56,174,592` bytes @ `02:42:14`, PDB `163,188,736` bytes @ `02:42:14`, map `34,884,347` bytes @ `02:42:14`。
- final remote blocker: `last_pc=0x1fc4c0`, `RA=0x280dd4`, `branch_pc=0x1fc4c0`。heap summary: `heapEnd=0x1fcb180`, `callbackTop=0x1fd8000`, `minGap=0x10e80`, `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`。
- state compare `relay_diag105_remote_run.log` vs `relay_run_fps_diag106_vendor_fps/run.log`: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。
- perf report: `scratch/ps2_perf_window_relay_diag106_vendor_fps.txt`。
  - overall: host_avg `13.4`, low `72`, high `0`, audio_avg `21480.2`, underruns `2288`, black_max `15`, alone `0.0`, upload `11.2`, transfer `5.4`, flush_transfer `2465.5`。
  - demo `9000-13500`: host_avg `13.7`, perf_samples `50`, low `35`, high `0`, black_max `4`, alone `0.0`, upload `12.7`, transfer `4.0`, flush_transfer `2393.0`。
- Comparison vs remote baseline `relay_run_fps_diag105`: demo host_avg `9.0` -> `13.7`, alone `87.4%` -> `0.0%`, state deterministic vs baseline。
- Judgment: remote vendor_fps Step2 side shows a real FPS/GS-alone improvement in remote track and state compare passes. `fps_visual_replay_diag106` の visual confirmation で、ユーザー観測では画面崩れは無く、見た目の動作はクラッシュ調査側と同じ。visual correctness gate は部分解除。ただし FPS 改善は不足で、pure speed control run と state/audit nonimpedance gate 確認は未了。main dispatch treeへはvisual/safety gate完了まで反映しない。
- `fps_visual_replay_diag106` direct SSH replay: remote `fps-pdb-vendor-fps`, accepted `queued`, final `exit:0`, `buildExit:0`, `runExit:0`, `runDetail=completed`, remote pid `13996`。copied run log: `scratch/fps_visual_replay_diag106_run.log` `1,028,865` bytes @ `08:33:19`。perf report: `scratch/ps2_perf_window_fps_visual_replay_diag106.txt`。final result: overall host_avg `13.4`, perf_samples `101`, demo `9000-13600` host_avg `13.9`, perf_samples `51`, high `0`, low `35`, alone `0.0`, flush_transfer `2412.3`, black_max `1`。terminal `last_pc=0x1fc4c0` / `RA=0x280dd4` / heap `allocFailCount=0` / `guardHits=0` / `callbackTop=0x1fd8000` / `worstGap=0xce80`。
- state compare: `relay_diag105_remote_run.log` vs `fps_visual_replay_diag106_run.log` = `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。`relay_artifacts/relay_run_fps_diag106_vendor_fps/run.log` vs `fps_visual_replay_diag106_run.log` = `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。visual observation: no obvious screen corruption, appearance matches crash side. Review-side FPS improvement is reproducible in the remote vendor_fps track but remains insufficient for target FPS.

## Remote vendor_fps minimal control run 2026-12-01

- slug: `fps_vendor_fps_minimal_1`。profile: `fps-pdb-vendor-fps-minimal-test`。
- 目的: `PS2X_GS_STATS` を unset し、`PS2X_PERF_LOG` と既存 heap/sched/state diag だけの minimal control で FPS 窓を比較する。
- remote final: `state=done`, `exit:0`, `buildExit:0`, `runExit:0`, `runDetail=completed`, remote pid `13780`, updated `2026-12-01T09:05:02.745+09:00`。
- copied run log: `scratch/fps_vendor_fps_minimal_1_run.log` `937,345` bytes @ `2026/12/01 09:05:02`。
- perf report: `scratch/ps2_perf_window_fps_vendor_fps_minimal_1.txt`。
  - overall: perf_samples `100`, guest_avg `26.9`, host_avg `13.3`, high `0`, low `75`, audio_avg `21558.2`, underruns `2303`, black_max `13`, alone/upload/transfer/tracked/untracked/prims/boxpx `0.0`。
  - demo `9000-13600`: perf_samples `50`, guest_avg `17.8`, host_avg `13.9`, host_p50 `11.8`, host_p95 `23.8`, high `0`, low `35`, audio_avg `14275.1`, underruns `1076`, black_max `1`。
- terminal / heap: `last_pc=0x1fc4c0`, `RA=0x280dd4`, `callbackTop=0x1fd8000`, `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`。
- state compare vs `scratch/fps_visual_replay_diag106_run.log`: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`。
- Comparison vs full-diag visual replay: demo host_avg `13.9` -> `13.9`, perf_samples `51` -> `50`, low `35` -> `35`, high `0` -> `0`, terminal/heap identical。
- Judgment: `PS2X_GS_STATS` removal alone does not explain the low FPS gap. The next FPS investigation should compare pure unset diagnostic control, host presentation/VSync pacing, and GS raster/flush path overhead separately.

## Remote FPS gate series 2026-12-01

- `fps_remote_gate_full_diag_1` / profile `fps-pdb-vendor-fps`
  - run: `exit:0`, run log `1,028,530` bytes @ `12:20:55`
  - perf report: `scratch/ps2_perf_window_fps_remote_gate_full_diag_1.txt`
  - demo `9000-13600`: perf_samples `50`, host_avg `13.8`, low `35`, high `0`, black_max `1`, alone `0.0`, flush_transfer `2400.9`
  - state compare vs `fps_visual_replay_diag106_run.log`: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`
  - terminal: `last_pc=0x1fc4c0`, `RA=0x280dd4`, `branch_pc=0x280dcc`, heap `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`
- `fps_remote_gate_minimal_off_1` / profile `fps-pdb-vendor-fps-minimal-off`
  - run: `exit:0`, run log `838,460` bytes @ `13:31:10`
  - perf report: `scratch/ps2_perf_window_fps_remote_gate_minimal_off_1.txt`
  - perf_samples `0` because `PS2X_PERF_LOG` unset in profile
  - state compare vs `fps_visual_replay_diag106_run.log`: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`
  - terminal: `last_pc=0x1fc4c0`, `RA=0x280dd4`, `branch_pc=0x280dcc`, heap `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`
- `fps_remote_gate_pure_unset_off_1` / profile `fps-pdb-vendor-fps-pure-unset-off`
  - build `exit:0`, run `exit:1`, run log only `175` bytes @ `13:33:19`
  - state/terminal/perf data not produced
  - unresolved状态: `docs/ai/known-issues/KI-20261201-18-fps-remote-pure-unset-runner-exit-1.md`
- `fps_remote_gate_minimal_test_1` / profile `fps-pdb-vendor-fps-minimal-test`
  - run: `exit:0`, run log `937,513` bytes @ `14:02:15`
  - perf report: `scratch/ps2_perf_window_fps_remote_gate_minimal_test_1.txt`
  - demo `9000-13600`: perf_samples `50`, host_avg `13.9`, low `35`, high `0`, black_max `1`, `PS2X_GS_STATS` was enabled in this profile
  - state compare vs `fps_visual_replay_diag106_run.log`: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`
  - state compare vs `fps_remote_gate_minimal_off_1`: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`
  - terminal: `last_pc=0x1fc4c0`, `RA=0x280dd4`, `branch_pc=0x280dcc`, heap `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`
  - visual: user confirmed part of screen with no problem
- Judgment:
  - vendor_fps Step2 remote track has a significant FPS/GS effect versus old remote main-vendor profile: demo host_avg `9.0` -> `13.7-13.9`, `alone` `87.4%` -> `0.0%`.
  - reached frames/state in the sampled window remain unchanged versus `fps_visual_replay_diag106`: vblank `100..13600`, terminal `0x1fc4c0`, heap summary unchanged.
  - `PS2X_PERF_LOG`-only minimal-test and full-diag demo host_avg are effectively the same (`13.9` vs `13.8`); GS stats/log load alone is not the remaining FPS blocker.
  - Not yet isolated: host presentation/VSync pacing, `flush_transfer` overhead, and pure-unset runner abnormality.

## 2026-12-01 14:20 JST remote gate / pure-unset triage

- `fps_remote_gate_diag_stop_only_off_2` / profile `fps-pdb-vendor-fps-diagstop-only-off`
  - run: `exit=0`, `buildExit=0`, `runExit=0`, `runDetail=completed`
  - run log: `scratch/relay_artifacts/fps_remote_gate_diag_stop_only_off_2/run.log`, `691,361` bytes, `5324` lines @ `14:18:50`
  - `PS2X_PERF_LOG` unset, so no perf report and no average frame rate for this control.
  - `PS2X_STATE_HASH` unset, so no vblank state compare.
  - terminal diagnostic: `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x1fe6d0`
  - preceding missing target: `source=0x281124 target=0x1fe6d0`, followed by self-jump `source=0x1fe6d0 target=0x1fe6d0`
  - raylib cleanup lines appear before `run exit: 0`
- Interpretation:
  - `PS2X_R004_DIAG_STOP=1` alone is enough to avoid the immediate `exit 1` observed in pure-unset, but it does not reproduce the full `0x1fc4c0` visual/progression path and does not provide FPS average data.
  - pure-unset failure is therefore at least partly dependent on missing diagnostic-stop behavior; scheduler-only behavior still needs separate confirmation.
- Next remote gate:
  - `fps_remote_gate_sched_only_off_2` / profile `fps-pdb-vendor-fps-sched-only-off` started at `2026-12-01 14:30` JST with `PS2X_SCHED_DETERMINISTIC=1` only.
  - This gate tests whether deterministic scheduling alone is sufficient to avoid the pure-unset `exit 1`.

## 2026-12-01 15:00 JST remote gate state update

- `fps_remote_gate_sched_only_off_2`
  - stopped manually at `2026-12-01 14:59:51` JST after evidence was sufficient.
  - reason: remote status remained `running`, but `run.log` stopped at `689,586` bytes / `5325` lines @ `14:41:03`.
  - log tail reached known terminal target `0x1fc4c0`:
    - `source=0x280dcc target=0x1fc4c0`
    - then `source=0x1fc4c0 target=0x1fc4c0`
  - no `run exit`, no scheduler-collect-complete, no perf/state-hash lines.
  - conclusion: `PS2X_SCHED_DETERMINISTIC=1` alone avoids the immediate pure-unset `exit 1`, but does not complete a normal FPS control run. For FPS measurement, `PS2X_R004_DIAG_STOP=1` plus scheduler determinism remains necessary.
- `main_gs_diag_1_run`
  - local main-crash validation run with imported FPS-side GS Step1 diagnostics.
  - partial state compare vs `diag127_fast_1fb770_run.log`: `DETERMINISTIC` through `vblank 100..10100`, `fields_first_diff={}`.
  - latest observed state-hash at `14:52:40`: `vblank=12400`, log `1,137,863` bytes.
- Next FPS-improvement gate:
  - `fps_remote_gate_debug_ui_off_1` / new profile `fps-pdb-vendor-fps-debug-ui-off`
  - accepted at `2026-12-01 15:01:37` JST; status at `15:03` JST is `building`, not yet a runner execution.
  - build phase is configuring a new remote build directory `scratch\build\PS2Recomp_fps_pdb_off_ui` with `vendor_fps` source and `PS2X_ENABLE_DEBUG_UI=OFF`.
  - run env will include `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`, `PS2X_STATE_HASH=100`, `PS2X_R004_DIAG_STOP=1`, `PS2X_SCHED_DETERMINISTIC=1`.
  - Purpose: test whether the host debug UI path is a remaining FPS overhead, without changing the crash vendor tree.
  - Current 114 job state at `2026-12-01 15:06` JST: `state=building`, `detail=build`, remote build pid `11028`, last local poller delta shows `MemoryCard.cpp`. No `run.log` runner output exists yet.
  - This means the FPS side is currently progressing toward a FPS-overhead measurement, but the FPS runner itself has not started yet.

## 2026-12-01 15:13 JST main GS Step1 diagnostics nonimpedance result

- `main_gs_diag_1_run` completed:
  - `exit:0`, elapsed `38分48秒`
  - log `1,455,075` bytes @ `15:13:20`
  - terminal: `scheduler-collect-complete reports=1 last_pc=0x1fb5f0`, `Game thread returned. PC=0x1fb5f0 RA=0x280f38`
  - heap: `heapEnd=0x1fcb180`, `callbackTop=0x1fd4000`, `minGap=0x10e80`, `worstGap=0x8e80`, `allocFailCount=0`, `guardHits=0`
- State compare vs `diag127_fast_1fb770_run.log`:
  - `DETERMINISTIC`
  - common vblank `100..30700`
  - `fields_first_diff={}`
- Interpretation:
  - GS Step1 diagnostics imported into main crash vendor did not change guest state, terminal position, or heap failure behavior.
  - Candidate harvest still returns only known unapplied candidate `0x1fb5f0`.
  - main crash-side GS stats show `alone_reasons` concentrated in `reads_depth` and `z_modes` concentrated in `no_access`, supporting the view that main vendor currently lacks the batching behavior tested only in `vendor_fps`.

## 2026-12-01 15:49 JST FPS debug-UI-off remote gate result

- `fps_remote_gate_debug_ui_off_1` completed:
  - profile: `fps-pdb-vendor-fps-debug-ui-off`
  - remote status: `done`, `exit=0`, `buildExit=0`, `runExit=0`
  - artifact: remote `scratch\build\PS2Recomp_fps_pdb_off_ui\ps2xRuntime\Release\ps2EntryRunner.exe`, `54,825,984` bytes @ `15:40:51`
  - run log: `946,630` bytes / `7433` lines @ `15:49:24`
  - local copy: `scratch/relay_artifacts/fps_remote_gate_debug_ui_off_1/run.log`
  - perf report: `scratch/ps2recomp_fps_remote_gate_debug_ui_off_1_perf.md`
- Terminal and heap:
  - terminal: `scheduler-collect-complete reports=1 last_pc=0x1fc4c0`
  - heap: `heapEnd=0x1fcb180`, `callbackTop=0x1fd8000`, `minGap=0x10e80`, `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`
- State compare:
  - `fps_remote_gate_minimal_test_1` vs `fps_remote_gate_debug_ui_off_1`
  - verdict: `DETERMINISTIC`
  - common vblank: `100..13600`
  - `fields_first_diff={}`
- Perf compare using aligned 100-vblank buckets from common range `300..13600`:
  - `fps_remote_gate_minimal_test_1`: `host_avg=13.4`, n=`86`, p50=`11.9`
  - `fps_remote_gate_debug_ui_off_1`: `host_avg=12.9`, n=`87`, p50=`11.3`
- Interpretation:
  - debug UI OFF preserves deterministic guest behavior and completes normally, but does not provide meaningful host FPS improvement against the current minimal control.
  - The next FPS overhead gate should target host pacing / VSync / `flush_transfer` isolation rather than host debug UI.
- Next gate started: `fps_remote_gate_gs_async_off_1` / profile `fps-pdb-vendor-fps-gs-async-off`.
  - Reuses the completed `PS2Recomp_fps_pdb_off_ui` build and adds `PS2X_GS_ASYNC=0` to run the GS raster path on the game thread instead of async GS backend.
  - Purpose: separate async GS thread/queue overhead from host pacing and raster cost.
  - Insurance wakeup `wku_23068c66d001Cb2AhUMNdUl3mr` @ `2026-12-01T07:13:42.630Z`.

## 2026-12-01 16:10 JST FPS GS async-off remote gate result

- `fps_remote_gate_gs_async_off_1` completed:
  - profile: `fps-pdb-vendor-fps-gs-async-off`
  - remote status: `done`, `exit=0`, `buildExit=0`, `runExit=0`
  - run log: `856,405` bytes / `6428` lines @ `16:10:30`
  - local copy: `scratch/relay_artifacts/fps_remote_gate_gs_async_off_1/run.log`
  - perf report: `scratch/ps2recomp_fps_remote_gate_gs_async_off_1_perf.md`
- Terminal and heap:
  - terminal: `scheduler-collect-complete reports=1 last_pc=0x1fc4c0`
  - heap: `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`
- State compare:
  - `fps_remote_gate_debug_ui_off_1` vs `fps_remote_gate_gs_async_off_1`: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`
  - `fps_remote_gate_minimal_test_1` vs `fps_remote_gate_gs_async_off_1`: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`
- Aligned 100-vblank perf compare:
  - `fps_remote_gate_minimal_test_1`: `host_avg=13.5`, n=`73`, p50=`11.9`
  - `fps_remote_gate_debug_ui_off_1`: `host_avg=12.9`, n=`74`, p50=`11.2`
  - `fps_remote_gate_gs_async_off_1`: `host_avg=14.0`, n=`77`, p50=`10.3`
- Caveat:
  - `PS2X_GS_ASYNC=0` moves rasterization to the game thread, and the run log has no `[gsstats]` lines.
  - overall perf report shows `host_avg=15.8`, but `black_max=31` in the early window.
- Interpretation:
  - async GS thread/queue overhead is not negligible: disabling async increases aligned host average slightly and removes GS-thread queue samples.
  - However, this is not a clean FPS win because black-frame behavior worsens and GS visibility diagnostics disappear.
- Next gate started: `fps_remote_gate_gs_threads_4_1` / profile `fps-pdb-vendor-fps-gs-threads-4` with `PS2X_GS_THREADS=4`, preserving async GS and stats. Insurance wakeup `wku_23076258f001ud4x0Dt7dkVtoo` @ `2026-12-01T07:28:18.950Z`.

## 2026-12-01 16:24 JST FPS GS-threads=4 remote gate result

- `fps_remote_gate_gs_threads_4_1` completed:
  - profile: `fps-pdb-vendor-fps-gs-threads-4`
  - remote status: `done`, `exit=0`, `buildExit=0`, `runExit=0`
  - run log: `945,746` bytes / `7423` lines @ `16:24:41`
  - local copy: `scratch/relay_artifacts/fps_remote_gate_gs_threads_4_1/run.log`
  - perf report: `scratch/ps2recomp_fps_remote_gate_gs_threads_4_1_perf.md`
- Terminal and heap:
  - terminal: `scheduler-collect-complete reports=1 last_pc=0x1fc4c0`
  - heap: `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`
- State compare:
  - `fps_remote_gate_minimal_test_1` vs `fps_remote_gate_gs_threads_4_1`
  - verdict: `DETERMINISTIC`
  - common vblank: `100..13600`
  - `fields_first_diff={}`
- Aligned 100-vblank perf compare:
  - `fps_remote_gate_minimal_test_1`: `host_avg=13.5`, n=`71`
  - `fps_remote_gate_debug_ui_off_1`: `host_avg=12.9`, n=`72`
  - `fps_remote_gate_gs_async_off_1`: `host_avg=13.8`, n=`75`
  - `fps_remote_gate_gs_threads_4_1`: `host_avg=13.0`, n=`72`
- GS-thread behavior:
  - GS stats are present, unlike `gs_async_off`.
  - overall perf report: `host_avg=13.0`, `black_max=13`, `flush_transfer=2467.2`, `serialBatch` prominent in late windows.
- Interpretation:
  - Reducing raster worker count to 4 does not improve host FPS against the minimal/debug UI controls.
  - Next gate tests the upper end: `fps_remote_gate_gs_threads_8_1` / profile `fps-pdb-vendor-fps-gs-threads-8` with `PS2X_GS_THREADS=8`.

## 2026-12-01 16:38 JST FPS GS-threads=8 remote gate result

- `fps_remote_gate_gs_threads_8_1` completed:
  - profile: `fps-pdb-vendor-fps-gs-threads-8`
  - remote status: `done`, `exit=0`, `buildExit=0`, `runExit=0`
  - run log: `941,519` bytes / `7379` lines @ `16:38:05`
  - local copy: `scratch/relay_artifacts/fps_remote_gate_gs_threads_8_1/run.log`
  - perf report: `scratch/ps2recomp_fps_remote_gate_gs_threads_8_1_perf.md`
- State compare:
  - `fps_remote_gate_minimal_test_1` vs `fps_remote_gate_gs_threads_8_1`
  - verdict: `DETERMINISTIC`
  - common vblank: `100..13600`
  - `fields_first_diff={}`
- Aligned 100-vblank perf compare:
  - `fps_remote_gate_minimal_test_1`: `host_avg=13.6`, n=`69`
  - `fps_remote_gate_debug_ui_off_1`: `host_avg=12.9`, n=`70`
  - `fps_remote_gate_gs_async_off_1`: `host_avg=13.6`, n=`73`
  - `fps_remote_gate_gs_threads_4_1`: `host_avg=13.0`, n=`70`
  - `fps_remote_gate_gs_threads_8_1`: `host_avg=12.7`, n=`67`
- Interpretation:
  - `PS2X_GS_THREADS=8` does not improve host FPS against minimal/debug controls.
  - Thread-count tuning is no longer the leading FPS improvement candidate.

## 2026-12-01 16:44 JST host pacing gate started

- Source change limited to FPS scratch vendor:
  - `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp`
  - `SetTargetFPS(60)` now reads `PS2X_HOST_TARGET_FPS` when present.
- Remote gate:
  - slug: `fps_remote_gate_host_fps_1000_1`
  - profile: `fps-pdb-vendor-fps-host-fps-1000-off-ui`
  - env: `PS2X_HOST_TARGET_FPS=1000`
  - purpose: test whether host raylib target FPS / pacing caps host FPS below the guest raster limit.
  - insurance wakeup `wku_230904a970016daFvbgsilLQf0` @ `2026-12-01T07:56:52.370Z`.

## 2026-12-01 18:32 JST host pacing clean gate result

- `fps_remote_gate_host_fps_1000_clean_2` / profile `fps-pdb-vendor-fps-host-fps-1000-off-ui-clean` completed:
  - accepted `17:52:16`, build exit `18:24:11`, run exit `18:32:43`.
  - remote status: `done`, `exit=0`, `buildExit=0`, `runExit=0`, `runDetail=completed`.
  - run log: `scratch/relay_artifacts/fps_remote_gate_host_fps_1000_clean_2/run.log`, `946,846` bytes / `7434` lines.
  - perf report: `scratch/ps2recomp_fps_remote_gate_host_fps_1000_clean_2_perf.md`.
- Terminal and heap unchanged:
  - `last_pc=0x1fc4c0`
  - heap summary: `heapEnd=0x1fcb180`, `callbackTop=0x1fd8000`, `minGap=0x10e80`, `worstGap=0xce80`, `allocFailCount=0`, `guardHits=0`, `guard=off`.
- Perf:
  - overall: `perf_samples=101`, `guest_avg=26.8`, `host_avg=52.9`, `host_min=22.5`, `host_max=120.6`, `host_p50=49.3`, `high=27`, `low=0`, `black_max=33`, `flush_transfer=2460.2`.
- State compare:
  - `fps_remote_gate_minimal_test_1` vs `fps_remote_gate_host_fps_1000_clean_2`: `DETERMINISTIC`, common vblank `100..13600`, `fields_first_diff={}`.
- Aligned 100-vblank bucket compare, common range `300..13600`, `common_bucket_count=58`:
  - `fps_remote_gate_minimal_test_1`: `host_avg=13.6`, n=`69`
  - `fps_remote_gate_debug_ui_off_1`: `host_avg=12.9`, n=`70`
  - `fps_remote_gate_gs_async_off_1`: `host_avg=13.6`, n=`73`
  - `fps_remote_gate_gs_threads_4_1`: `host_avg=13.0`, n=`70`
  - `fps_remote_gate_gs_threads_8_1`: `host_avg=12.7`, n=`67`
  - `fps_remote_gate_host_fps_1000_clean_2`: `host_avg=55.7`, n=`70`
- Interpretation:
  - `PS2X_HOST_TARGET_FPS=1000` produced a large host-loop FPS effect versus debug-UI, async-off, and GS-thread-count gates.
  - However, terminal, heap summary, and vblank state hashes are unchanged from the known control track. This proves host pacing / raylib cap removal, not proof that guest game frame progression reached a new scene or visual 60fps stability.
  - Next FPS gate should separate host presentation pacing from guest frame cadence, for example visual frame timing, display latch cadence, and black/underrun windows, while keeping state compare unchanged.

## 2026-12-01 23:07 JST host-fps-1000 gate廃止決定

- `PS2X_HOST_TARGET_FPS=1000` は 2026-12-01 時点で廃止した。
- `.114` で待機していた `fps_remote_gate_host_fps_1000_clean_3` は、前提 gate が無効になったため今後の FPS gate として扱わない。
- `fps-pdb-vendor-fps-host-fps-1000*` 系プロファイルは当面今後の FPS gate に投入しない。
- `scratch/vendor_fps` 側の `PS2X_HOST_TARGET_FPS` 読み取り除去と関連プロファイルの後片付けは、後で Kilo 側でまとめて実施する。
- 上記 `fps_remote_gate_host_fps_1000_clean_2` の実測は過去の実験結果として保持するが、今後の gate 設計では標準前提にしない。参照: `docs/ai/decisions/2026-12-01-host-fps-1000-abolition.md`。

## 2026-12-03 Ninja 系統 gate 実測（remote `fps_ninja_gate_1`・profile `fps-dev-noltcg-ninja`・batch 16）

- ビルド時間（before = VS 系統の実測）: configure **36 秒**（VS 4分10秒）/ build **14分01秒**（VS 35分06秒・143 unity ステップ・`--parallel 4`）/ run **8分53秒**（VS 8分31秒）。configure+build は 39分16秒 → **14分37秒（約 2.7 倍速）**。
- 実行速度（同一 run.log の `[perf]`）: `vsync=13614 guest_vps=21.6 host_fps=16.6 black_frames=0 audio_rate=17298 audio_underruns=+34 audio_dropped_frames=+0`。tick 側は `tick=6000 pc=0x1cd0a0 dma=7414 gif=7414`。`host_fps=1000` 等の前提なしの標準 profile での値として記録。
- 低 FPS は未解消: 21.6 guest_vps は目標 60 の約 36 %。 past 計測の回復例（run71_gsstats の 60.0 guest_vps / 59.8 host_fps）とは区間で一致しない。状態記録: `docs/ai/known-issues/KI-20261128-17-r004-title-low-fps-input-unconfirmed.md`。
- vendor_fps ツリーの停止点（rebase 未実施の証拠）: `run.log` 終端が `[guest-branch:missing-target] kind=IndirectCall op=JALR source=0x280dcc target=0x1fc4c0`・`Game thread returned. PC=0x1fc4c0`。main 側で登録済みの同 site 止点で止まっており、jump-in 成果未反映であることを確認。
- rebase の状態: 2026-12-03 承認済み・**未実行**（手順の正典 `docs/ai/decisions/2026-12-03-jumpin-batch-answer-fps-rebase.md`）。local では run しない（FPS 調査は `.114` remote job 限定）。
- 2026-12-03 09:02 JST 時点の remote 状態: `C:\Build\jobs` の最新は `fps_ninja_gate_1`（done・03:25:08）。新規 job の投入なし・待機 queue なし（`dispatch.log` 末尾は status/照会行のみ）。

## 2026-12-03 vendor_fps rebase 実行と直後の gate 実測（remote `fps_rebase_gate_1`・profile `fps-dev-noltcg-ninja`）

- rebase 内容: `scratch/vendor_fps/PS2Recomp` へ jump-in 成果 **23 件**を反映（単点 7 件 `0x1fb510 0x1fb290 0x1fb180 0x1fd3f0 0x1fcee0 0x1fe7f0 0x1fd820` ＋ return stub バッチ 16 件）。`r004_apply_dispatch_entries_v2.py --gen-dir/--register/--decl-header` を vendor_fps 側へ向けて適用（単点は 1 件ずつ、バッチは 1 ファイルで一括）。反映確認: register 側 `registered_hits=23 / 23`・`r004_audit_register_symbols.py` `total_problems=0 / verdict=PASS`。vendor_fps は git repo（HEAD `27333a1`・適用前の既存変更は FPS 側 GS 作業）。
- 投入: `pwsh -NoProfile -File S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1 -Slug fps_rebase_gate_1 -Profile fps-dev-noltcg-ninja -SyncVendorFps`。到達確認: `C:\Build\jobs\fps_rebase_gate_1\` に `.status / build.log / job.json / run.log`、`.status` `state=running / buildExit=0 / detail=run`（09:08:01）。
- 注意（ビルド時間の混用禁止）: この job の build は **46 秒**（09:07:15 → 09:08:01）。remote の ninja build tree が既存 object を再利用した増分ビルドで、full build 計測（`fps_ninja_gate_1` の 14分01秒）とは条件が違う。速度比較には使わない。
- **壁は解消していない（09:16 done の確定観測で訂正）**: `run.log` 終端は `Game thread returned. PC=0x1fc4c0`・`missing-target` は **3 行**（`IndirectCall op=JALR source=0x280dcc target=0x1fc4c0` / `EeScheduler:missing-target thread=1 entry=0x100008 pc=0x1fc4c0 branch_pc=0x280dcc` / `DirectJump source=0x1fc4c0`）。進行区間（`vsync=9667..13634`）で GS は実動作したが、終端 vsync は rebase 前の `fps_ninja_gate_1`（13614）とほぼ同じ 13634 = **同じ壁で停止**。実行中に見た GS 動作と perf 進行は壁の手前側の区間であり、「旧止点を越えた」という初期解釈は誤り。
- 原因（実測）: `tools/analysis/r004/register_table_diff_main_to_fps.py` の差分で **main 登録 72915 件 / vendor_fps 登録 72149 件 / main のみに 766 件**（vendor_fps のみの登録 0 件・766 件はすべて vendor_fps の生成 code 上に命令コメントあり＝適用可能）。FPS 壁の `0x1fc4c0` はこの 766 件に含まれており、return stub バッチ 16 件だけでは埋まらない。
- 対処（単点・承認範囲内）: `0x1fc4c0` を vendor_fps へ単点適用（`scratch/r004_candidates_jumpin_fps_1fc4c0.txt` → `APPLIED: 2 generated edits, 1 register lines` → audit PASS。vendor_fps 側 L68785 は `addiu $sp,$sp,-0x20` で main と同じ block 先頭）。再 gate を `fps_rebase_gate_2`（profile `fps-dev-noltcg-ninja`・`-SyncVendorFps`）で投入済み（09:29 頃・到達確認は job フォルダ/.status で行う）。
- 判断事項として残る: **766 件をまとめて反映する full rebase は現在の許可（return stub 型このバッチ限り）の範囲外**。一括反映を承認するか、壁が指す住所だけ単点で順次反映するか（現状は後方で運用中）。
- 進行中の速度（09:13 時点・`run.log` 953,396 bytes）: `[perf]` = `vsync=392 guest_vps=77.6 host_fps=18.2 black_frames=13 audio_rate=62010 audio_underruns=+48 audio_dropped_frames=+83434`（起動直後の Catch-up 域）、`vsync=1040 guest_vps=94.2 host_fps=11.4 audio_dropped_frames=+35585`、その後は `vsync=9667..9819 guest_vps=14.9..15.4 host_fps=8.5..9.2 black_frames=0 audio_rate=11.9k..12.3k audio_underruns=+18..+20`。
- GS 側は実動作（同一 run の `[gsstats]`）: `Mpx/s box=18.14 inside=16.96 written=16.96 texsamples=14.59 bigbox=3.70`、`gs-thread time tracked=0.0% untracked=18.8% serialBatch=66.4% alone=0.0% clut=0.3% transfer=2.6% upload=10.0% capture=0.2% submitOther=1.0% idle=0.0%`。→ 対戦域の低 FPS（guest_vps ~15・host_fps ~9）は GS raster が実際に走る区間の律速であり、`alone` 型ではなく `serialBatch` 型であることが見えた。診断を無効化して FPS を稼ぐ方針は取っていない（禁止条）。
- gate_1 の終端状態（後続観測で確定）: remote `.status` は後で `done / exit:0 / runExit:0 / buildExit=0` を確認したが、`scratch/relay_artifacts/fps_rebase_gate_1` の artifact 取得は未了。区間解析は remote `run.log` の `findstr` 抜き出しで行った。

## 2026-12-03 fps_rebase_gate_2 実測と 0x1ff3d0 単点反映

- remote job: `fps_rebase_gate_2` / profile `fps-dev-noltcg-ninja` / `-SyncVendorFps`。build milestone `fps_rebase_gate_2_build` は local 側 log に `remote_build_completed_and_run_started` を観測（09:32:02 検知）。remote job folder 到達確認済み。
- remote 完了: `.status` `state=done`, `exit=0`, `runExit=0`, `buildExit=0`, `updated=2026-12-03T09:40:23.294+09:00`, artifact `scratch\build\PS2Recomp_fps_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe`。missing-target 行数は **3**。
- 壁前進: `fps_rebase_gate_1` まで保持していた `0x1fc4c0` から `0x1ff3d0` へ移動。終端観測:
  - `[guest-branch:missing-target] kind=IndirectCall op=JALR source=0x280f30 target=0x1ff3d0`
  - `[EeScheduler:missing-target] thread=1 entry=0x100008 pc=0x1ff3d0 branch_pc=0x280f30`
  - `[guest-branch:missing-target] kind=DirectJump op=EE scheduler source=0x1ff3d0 target=0x1ff3d0`
  - `Game thread returned. PC=0x1ff3d0 RA=0x280f38`
- `0x1ff3d0` は main 側では登録済み（`g_ps2RecompiledFunctionTable[261362] = sub_001FAFF0_0x1faff0; // 0x1ff3d0`）、vendor_fps 側では未登録。生成 code 上の形状は `nop` 3 語（`0x1ff3c4` / `0x1ff3c8` / `0x1ff3cc`）の末尾の `jr $ra`。
- 候補生成の注意: `jumpin_return_stub_candidates.py` を `--lo 0x1ff3d0 --hi 0x1ff3d1` のような 1 住所範囲で実行すると、直前 nop が範囲外と判定され `batch_shape_ok_nop_run=0` になる。今回は runtime 証拠で `scratch/r004_candidates_jumpin_fps_1ff3d0.txt` を単点 candidate として作成し、audit FAIL → apply `APPLIED: 2 generated edits, 1 register lines` → audit PASS を確認。恒久 candidate 写し: `tools/analysis/r004/candidates/r004_candidates_jumpin_fps_1ff3d0.txt`。
- 再 gate: `fps_rebase_gate_3` を `background_build_remote.ps1 -Slug fps_rebase_gate_3 -Profile fps-dev-noltcg-ninja -SyncVendorFps` で投入済み。remote job folder 到達確認済み（09:45 時点）: `.status` `state=running`・`detail=run`・`buildExit=0`・pid `236`・run.log 956,179 bytes。完了と終端壁は未確認。
- gate_2 直前の速度観測（同一 remote run の抜粋）: `[perf] vsync=13659 guest_vps=21.0 host_fps=16.2 black_frames=0 audio_rate=16787 audio_underruns=+33 audio_dropped_frames=+0`。GS 側 `[gsstats] Mpx/s box=27.62 inside=26.24 written=26.24 texsamples=19.86 bigbox=0.16 biginside=0.16`、`gs-thread time tracked=0.0% untracked=29.3% serialBatch=38.3% upload=21.0% transfer=8.9%`。壁前進後も guest_vps は目標 60 に届かず、`serialBatch` 型律速は残る。

## 2026-12-03 fps_rebase_gate_3 実測と full register rebase

- remote job `fps_rebase_gate_3` / profile `fps-dev-noltcg-ninja` / `-SyncVendorFps`: done。`.status` `state=done`, `exit=0`, `runExit=0`, `buildExit=0`, updated `2026-12-03T09:53:53.624+09:00`。
- 壁前進: `fps_rebase_gate_2` の `0x1ff3d0` から `0x1ff1a0` へ移動。終端観測:
  - `[guest-branch:missing-target] kind=IndirectCall op=JALR source=0x281124 target=0x1ff1a0`
  - `[EeScheduler:missing-target] thread=1 entry=0x100008 pc=0x1ff1a0 branch_pc=0x281124`
  - `[guest-branch:missing-target] kind=DirectJump op=EE scheduler source=0x1ff1a0 target=0x1ff1a0`
  - `Game thread returned. PC=0x1ff1a0 RA=0x28112c`
- ユーザー判断（その2）により main-only register line の full rebase を承認。正典: `docs/ai/decisions/2026-12-03-full-766-register-rebase-approval.md`。承認範囲は vendor_fps への複写のみで、main 側一括変更は対象外。
- 現行差分再生成: `tools/analysis/r004/register_table_diff_main_to_fps.py` 実測 `main_registered=72915 / fps_registered=72151 / only_in_main=764 / only_in_fps=0 / applicable_in_fps_code=764`。`0x1fc4c0` と `0x1ff3d0` の単点反映後は 764 件。
- 全件事前監査: `tools/analysis/r004/register_diff_main_to_fps_preflight_audit.py` を新規追加し、全 764 件を `eligible_count=764 / excluded_count=0` と判定。除外内訳なし。出力: `scratch/r004_candidates_register_diff_to_fps_preflight.txt`、`scratch/register_diff_main_to_fps_excluded.txt`（`excluded_count=0`）、`scratch/register_diff_main_to_fps_preflight_summary.txt`。恒久 candidate 写し: `tools/analysis/r004/candidates/r004_candidates_register_diff_main_to_fps_full.txt`。
- 一括適用前 backup: `scratch/vendor_fps_before_full_rebase_generated` と `scratch/vendor_fps_before_full_rebase_register_functions.cpp`。退行時の二分探索/取消しに使う。
- 一括適用実測: `python tools/r004/pipeline/r004_apply_dispatch_entries_v2.py scratch/r004_candidates_register_diff_to_fps_preflight.txt --apply ...` → `candidates_applied=764`・`APPLIED: 1406 generated edits, 764 register lines, 0 prototypes`。audit `total_problems=0 / verdict=PASS`。適用後差分 `main_registered=72915 / fps_registered=72915 / only_in_main=0 / only_in_fps=0`。
- full rebase 検証 gate: `fps_full_rebase_gate_1`（profile `fps-dev-noltcg-ninja`・`-SyncVendorFps`）投入済み。remote job folder 到達確認済み（09:58 時点 `state=building`・pid `13652`）。build milestone は `fps_full_rebase_gate_1_build` 8分9秒・exit:0、run 開始後の remote `.status` は `state=running` / `buildExit=0` / pid `6012`。

## 2026-12-03 fps_full_rebase_gate_1 早期打ち切りと full rebase 前進判定

- 打ち切り方針（その3）を適用: FPS gate は stall まで待たず、壁通過証跡と perf 区間サンプルがそろった時点で stop してよい。正典: `docs/ai/decisions/2026-12-03-fps-gate-early-stop.md`。
- remote job 状態: stop 実行後 `.status` `state=stopped`, updated `2026-12-03T10:22:04+09:00`, `buildExit=0`。run log を `scratch/relay_artifacts/fps_full_rebase_gate_1/run.log`（1,180,081 bytes @10:22:00）へ取得。
- 壁通過証跡: `fps_rebase_gate_3` の旧壁 `0x1ff1a0` は `fps_full_rebase_gate_1` の run.log 中に **出現なし**。`missing-target`, `Game thread returned`, `run exit` も停止時点で **0 件**。最終 perf は `vsync=25282` まで到達しており、旧壁付近（13600 級）より後方まで進行している。full rebase による退行は観測されず、二分探索不要。
- perf 区間サンプル: `[perf] vsync=9xxx` 13 件、`vsync=10xxx` 14 件、`vsync=11xxx` 11 件、`vsync=12xxx` 9 件、`vsync=13xxx` 11 件。対戦区間目安 9000..13600 相当で少なくとも 48 件あり、早期打ち切り条件 30 件以上を満たす。
- 対戦区間付近の perf 抜粋: `vsync=13041 guest_vps=17.8 host_fps=17.6`, `vsync=13442 guest_vps=26.0 host_fps=15.0`, `vsync=13639 guest_vps=21.4 host_fps=16.2`。後方では `vsync=25282 guest_vps=15.3 host_fps=8.1` まで低下するが、黒画面は `black_frames=0`、audio underrun は継続。
- GS 抜粋（同一 gate）: `vsync=13531` 付近で `Mpx/s box=25.10 inside=23.74 written=23.74 texsamples=18.42`、`gs-thread time untracked=24.5% serialBatch=47.4% upload=18.8% transfer=7.2%`。`vsync=13639` 付近で `Mpx/s box=28.38 inside=27.00 written=27.00 texsamples=20.32`、`untracked=31.6% serialBatch=34.6% upload=22.1% transfer=9.1%`。`alone` は 0.0% で、旧 main 系統のような `alone` 型ではなく `untracked/upload/serialBatch` 混在型。
- 結論: full register rebase は壁解消・進行区間拡張に成功。FPS は target interval で旧 gate 同程度～やや改善（host_fps 15-19 級）だが目標 60 には未達。次は「壁取り除き後の速度計測」として、後方区間の perf/gsstats を解析し、必要なら追加 gate で perf 窓を絞った比較を行う。
- perf window report: `python tools/analysis/ps2_perf_window_report.py --log scratch/relay_artifacts/fps_full_rebase_gate_1/run.log --out scratch/ps2_perf_window_fps_full_rebase_gate_1.md --range demo:9000-13700 --range battle:13000-25300 --range late:22000-25300` → `demo: perf_samples=52 guest_avg=17.7 host_avg=11.3 host_min=7.8 host_max=19.2 low=37 untracked=432.63 tracked=216.32 upload=13.0 transfer=4.1`; `battle: perf_samples=84 guest_avg=29.0 host_avg=12.0 host_min=6.5 host_max=18.9 low=72 untracked=326.06 tracked=163.03 upload=11.3 transfer=6.4`; `late: perf_samples=19 guest_avg=36.4 host_avg=13.0 host_min=8.1 host_max=15.3 low=18 untracked=232.52 tracked=116.26 upload=11.2 transfer=6.6`。full overall は `host_avg=11.5`、`low=155`。壁取り除き後も host FPS は 8-19 級で、`untracked` batch が `tracked` より多く律速候補は残る。

## 2026-12-03 DriveReview v3 検証列: full rebase gate_2 と pure speed control 開始

- 残項目（本指示で確定）:
  1. pure speed control run: `PS2X_GS_STATS` / `PS2X_PERF_LOG` unset の純速度比較。
  2. state / audit nonimpedance gate 確認。
- 0x2275d0 の FPS 側反映: `register_table_diff_main_to_fps.py` 差分 `only_in_main=1` → `scratch/r004_candidates_register_diff_to_fps_2275d0.txt` → vendor_fps apply `APPLIED: 2 generated edits, 1 register lines` → 適用後 `only_in_main=0 / only_in_fps=0`。
- `fps_full_rebase_gate_2` / profile `fps-dev-noltcg-ninja` / `-SyncVendorFps`:
  - build milestone `fps_full_rebase_gate_2_build` `exit:0・1分3秒`。
  - remote run 11:32 時点で `run.log 1,129,592 bytes`、`[guest-branch:missing-target]` 0 件。
  - 早期打ち切り条件充足（旧壁消失、`demo:9000-13700` perf samples 53）で remote `stop`。
  - remote `.status`: `state=stopped`, updated `2026-12-03T11:33:25+09:00`。
  - local log: `scratch/relay_artifacts/fps_full_rebase_gate_2/run.log` `1,151,944 bytes` @ 停止後取得。
  - perf report: `scratch/ps2_perf_window_fps_full_rebase_gate_2.md`。
- perf 実測:
  - overall: `perf_samples=168 guest_avg=27.3 host_avg=11.4 high=0 low=145 untracked=311.49 upload=10.8 transfer=5.7 flush_transfer=2383.0`。
  - `demo:9000-13700`: `perf_samples=53 guest_avg=17.4 host_avg=11.3 host_min=7.6 host_max=18.8 low=38 untracked=423.04 upload=12.8 transfer=4.0 flush_transfer=2353.7`。
  - `battle:13000-25300`: `perf_samples=73 guest_avg=27.8 host_avg=11.8 host_min=7.3 host_max=18.2 low=63 untracked=344.87 upload=11.1 transfer=6.2 flush_transfer=2403.3`。
  - `late:22000-25300`: `perf_samples=7 guest_avg=39.4 host_avg=13.7 host_min=12.8 host_max=14.8 low=7 untracked=301.04 upload=10.7 transfer=6.1 flush_transfer=3032.1`。
- state compare:
  - `fps_rebase_gate_3` vs `fps_full_rebase_gate_2`: `DETERMINISTIC`, common vblank `100..23300`, `fields_first_diff={}`。
  - `fps_full_rebase_gate_1` vs `fps_full_rebase_gate_2`: `DETERMINISTIC`, common vblank `100..23300`, `fields_first_diff={}`。
  - main local `main_capture_fullenv_10_run.log` vs `fps_full_rebase_gate_2/run.log`: `DETERMINISTIC`, common vblank `100..23300`, `fields_first_diff={}`。これは Step2・full rebase・0x2275d0 を含む vendor_fps が main dispatch tree の guest state をこの共通区間で変えていない証拠として使える。
- audit:
  - `scratch/r004_candidates_register_diff_to_fps_after_2275d0.txt` で差分 0 件、`audit_register_symbols.py` `total_problems=0 verdict=PASS`。
  - main 側 `0x2275d0` candidate audit PASS。
- pure speed control run 投入:
  - slug: `fps_v3_pure_speed_control_1`
  - profile: `fps-pdb-vendor-fps-minimal-off`
  - `-SyncVendorFps`: 現行 `scratch/vendor_fps` を remote へ同期。
  - run env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1` を保持し、`PS2X_PERF_LOG` / `PS2X_GS_STATS` は unset。
  - 目的: 診断 log なしの wall time と state compare を得て、Step2 bounds-based batching の pure speed での効果を確認する。

## 2026-12-03 DriveReview v3 LTO/GS_STATS 分離 control 完了

- `fps_v3_minimal_test_1` / profile `fps-pdb-vendor-fps-minimal-test` は remote runner 側 `run.log` file lock で terminal `failed` になったが、remote build.log は `build exit:0 @13:26:28`、run timeout 30 分後の `13:56:28 runner error: run.log access denied` を確認した。guest crash / missing-target ではなくジョブ終端処理側の失敗。remote `run.log` `1,170,891 bytes @13:56:24` は回収済み。一意名 `scratch/fps_v3_minimal_test_1.log` での state compare では pure speed 側と `vblank3800` の `ram` / `parts_ram` が `0xc1ff094b7a35bf71` に一致し、gate2 / main 側 `0x66e5357820a13936` と分岐。
- `fps_v3_lto_gsstats_control_1` / profile `fps-pdb-vendor-fps`（logs-on / LTO ON / `PS2X_GS_STATS=1`）は remote `state=stopped @15:02:50`。agent が FPS 例外方針で remote stop した。remote `run.log` `1,481,811 bytes @15:02:48` を `scratch/fps_v3_lto_gsstats_control_1_full.log` へ回収済み。local terminal mirror `scratch/fps_v3_lto_gsstats_control_1_run.log` は `state=stopped exit=1`。
- state compare:
  - `fps_v3_lto_gsstats_control_1_full` / `fps_v3_minimal_test_1` / `fps_v3_pure_speed_control_1` だけ: `DETERMINISTIC`。
  - gate2 / main を混ぜた比較: first diff `vblank3800` の `ram` / `parts_ram`。control / minimal / pure 側 `0xc1ff094b7a35bf71`、gate2 / main 側 `0x66e5357820a13936`。
- perf report `scratch/fps_v3_lto_gsstats_control_1_perf.txt`: `demo:9000-13700 host_avg=13.9`。gate2 の `demo:9000-13700 host_avg=11.3` より速いが、guest RAM 分岐のため main integration admission gate には通さない。
- 現時点の解釈: `PS2X_GS_STATS` 有無や logs-on/off より、LTO ON / PDB build tree 候補が強い。next は vendor_fps の GS Step2 / bounds batching / host pacing を小単位へ分解し、LTO OFF deterministic control（gate2）と比較して main 統合可否を判断する。
- `fps_v3_minimal_test_2` clean re-run: agent remote `stop` で `state=stopped @15:38:51`。remote run.log `1,014,248 bytes` を `scratch/fps_v3_minimal_test_2_full.log` へ回収。minimal2 / minimal1 / pure / control だけ state compare は `DETERMINISTIC`、gate/main 混在では first diff `vblank3800` の `ram` / `parts_ram`。perf 窓 `demo:9000-13700 host_avg=13.6`。`fps_v3_minimal_test_1` の file lock は content ではなくジョブ終端処理構成の問題として確定。

- `fps_v3_minimal_ltoff_1` / profile `fps-dev-noltcg-ninja-minimal-test`（LTO OFF / ninja / logs-on / `PS2X_PERF_LOG=1` / `PS2X_GS_STATS` 未設定）は agent remote `stop` で `state=stopped @16:00:49`。remote run.log `1,025,459 bytes @16:00` を `scratch/fps_v3_minimal_ltoff_1_full.log` へ回収。criteria 充足は `max_state_vblank=26400` / `demo_perf_samples=52`。state compare では LTO OFF は gate2 / main 側 `0x66e5357820a13936` と deterministic 側に残り、minimal2 / minimal1 / pure / control 側 `0xc1ff094b7a35bf71` とは初分岐 `vblank3800` の `ram` / `parts_ram` で分岐。perf 窓 `demo:9000-13700 host_avg=11.3`、gate2 と同水準。

## Step2 小変更候補（remote A/B 用静的分解）

- source diff 保存: `scratch/gs_backend_vendor_to_fps_step2.diff`（`scratch/vendor/.../gs_cpu_backend.cpp` -> `scratch/vendor_fps/.../gs_cpu_backend.cpp`、60 insertions / 35 deletions）。
- main 統合可否は LTO ON / PDB 高速 run ではなく、`fps-dev-noltcg-ninja` LTO OFF deterministic control を基準にして判断する。gate2 は vendor_fps 現行 Step2 相当で main と `vblank100..23300` deterministic を維持しているが、demo host_avg は `11.3` で FPS 改善は出ていない。
- 小変更単位候補:
  1. `QueuePrimitive()` 冒頭で `primitiveBounds()` を求め、empty bounds なら early return する変更。完全に scissor 外 primitive の pending 行・pixel 計上をやめる。
  2. `frame` / `depth` span を `depthAccess`（read/write 可能性）と `depthWritten`（実際に書く span）へ分離し、overlap・pending page 判定を read/write span 基準へ寄せる変更。
  3. texture extent を clamp/wrap から計算する変更。旧実装は clamp bit 2 のとき 1024 固定に近いが、新実装は `CLAMPMAX` 相当を見て texture page span を詰める。
  4. pending へ積む `RowRange` / row weights / pixel 数を bounds 前提へ寄せる変更。
- A/B 計画: 各単位を個別 remote job で main-side vendor_fps baseline へ乗せ、LTO OFF profile `fps-dev-noltcg-ninja` 基準で `r011_state_hash_compare.py` の first diff と `demo:9000-13700 host_avg` を比較する。同一 build tree・同一 source 単位だけを動かす。

## DriveReview v3 最終判定（その18）

- ユーザー判断（2026-12-03）: Step2 は LTO OFF deterministic control 基準で速度が変わらない。現状 main へ統合しない。小変更単位の A/B は統合判断工程として終了し、現状では remote ジョブを割いてまで実施しない。
- 最終判定根拠: `fps_v3_minimal_ltoff_1` の `demo:9000-13700 host_avg=11.3` は `fps_full_rebase_gate_2` と同水準で、LTO ON / PDB 系の速さ（13.6-13.9）は deterministic 側の RAM 分岐を伴う。main integration admission gate 通過条件を満たさない。
- 残す調査課題: LTO ON / PDB build tree 系と LTO OFF / ninja build tree 系の guest RAM 分岐が、ゲーム進行・描画に実影響を持つ host 側分岐か、host 最適化で顕在化する未初期化 RAM / timing 依存ノイズかを特定する。RAM 分岐調査に必要な remote 診断のみ例外として実施する。

## sceDmaSend ペイロード profiling 設計（準備・2026-12-19・設計のみ・実装なし・判断待ち）

**実物構造（候補C 実物照合 1138e2b の後続）**: sceDmaSend（0x1014e8 stub）→ submitDmaSend（Support.h:1416: resolveDmaChannelBase・IO 書込 ×4・processPendingTransfers・consumeCompletedDmacCauses・mutex・cap log）→ processPendingTransfers（ps2_memory.cpp:2204: GIF chain → submitGifPacket Path3 chunk loop・VIF0 → processVIF0Data chunk loop）＋VIF1 drain/IRQ。inclusive ≈1.6ms/call（0x1014e8 6.38% ＋ 0x293ba0 ネスト）はペイロード処理。

**意味上必須 vs 削減可能分の切り分け（設計）**:
- 意味上必須: ペイロード memcpy ＋ GS/VIF submit（GS 受信は省略不可＝ゲーム描画・VIF 転送の意味そのもの）。
- 削減候補（意味不変・検証要）: bookkeeping（mutex・cap log 判定・resolveDmaChannelBase の rdram プローブ・IO 書込の関数経由）・chunk loop の再 bounds check・translateAddress 二重計算。

**profiling 設計（実装承認後）**: env ゲート PS2X_DMA_PROF（既定 OFF・cached bool・起動時確定・hot path 再 getenv なし）で 4 区間タイマ（bookkeeping excl. process／process excl. submit 内部／submitGifPacket 内部／processVIF0Data 内部）・channelBase 別累積・run end ダンプ（[dma-prof] 行・KI-46 buffered pattern 同型）。「削減可能分」の判定基準: bookkeeping＋loop 冗長が inclusive の ≥30% を占めれば削減 probe に値下げ・payload（GS submit）支配なら GS バックエンド線（別線・既定 GPU バックエンド）として候補線外へ報告。

**決定論/切り戻し**: observation-only（nowNs のみ・per-PC probe と同型・nonimpedance は mismatch=0 で実証済 pattern）。切り戻し＝env OFF でタイマ不実行・コードパス現行同一。

**位置づけ**: 候補B/C のいずれもこの節をカバーしない（0x1014e8/C＝native DMA 作業）。 pursuit する場合のみ個別タスク化（判断待ち・未実施）。

**DMA profiling 実装記録（2026-12-19・env 既定 OFF・計測は build 通知後の区切り）**:
- **実装**: ps2xRuntime（nested 18ecd51・main 同期 b42618・push 済）。env PS2X_DMA_PROF（既定 OFF・cached bool・起動時確定）。counter: submit（Support.h submitDmaSend RAII guard）／process・gif section・vif section（ps2_memory.cpp processPendingTransfers 区間）／calls。dump = [dma-prof] 行（ggpo_session run end・bookkeeping_us = submit−process・loop_other_us = process−gif−vif）。
- **意味/挙動不変**: observation-only（clock read＋plain counter のみ・guest 状態書き込みなし）。OFF = clock read 無し・counter 不変。
- **切り戻し**: env unset で即復元。
- **compile check**: dev 増分 compile-only PASS。
- **計測**: dev exe（-DevExe）で docs/ai/tmp/dma_prof_run.ps1・判定基準（bookkeeping ≥30% なら削減 probe 妥当）は run 後に記録。
