# GPU GS導入可否調査とCPU/GPU切替設計（2026-12-03）

**Status**: 有効（調査設計案。実装は行わない）
**Date**: 2026-12-03
**Scope**: GS/GIF接続面、VRAM readback、決定論境界、方式比較、Strata併用評価。コード変更・vendor実装は対象外。

## 結論（先に）

- 現行CPU GSの帳簿最適化は速度中立。本プロジェクトのFPS突破候補はGPU GSへ置き換える方向が本命。
- ただし決定論検証の正典はCPU GSで回し続ける。GPU GSは `vendor_fps` 系統で導入し、env/buildでCPU/GPU backendを切り替える設計を基本にする。
- 方式の第一候補はFixer型（PCSX2 hardware GSを `pcsx2gs.dll` としてraw GIF streamで feeding）。土台のPS2Recompバージョン差はあるが、接続面の参考として最も直接的。
- paraLLEl-GS型（Vulkan）は第二候補。性能・正確性は高いが、PS2Recomp runtimeへの統合とWindows側の運用実績がFixer型より重い。
- CPU GS継続は決定論側の基準としては必須。ただし目標60fps突破の本命にはしない。
- .104 でのStrata併用は「GPU GSが速いか」よりも「net cycleが速いか」で判断する。実測でStrata応答低下が上回るなら .104 ではCPU GSを既定にし、FPS系統やStrata停止時はGPU GSを使う。最終形のStrata併用は評価対象外。

## 前提

- DriveReview v3: Step2 bounds batchingはLTO OFF deterministic controlで `demo host_avg=11.3`、gate2と同水準。速度改善は出ない。
- 参考PS2Recomp系はGPU GS/VU native化で速度を出している。CPU寄りGSのDrakengardは約13fpsの実例としてCPU経路の天井を示す。
- 本タスクは設計のみ。主線のjump-in cycleは止めない。

## 1. 現行ランタイムのGS/GIF接続面

### 1.1 guest からGSまでの主経路

現行実装の経路は次。

1. 再コンパイル済みguest codeまたはgeneric IO storeが `PS2Runtime::Store32` / `Store64` 経由で `PS2Memory::writeIORegister` を叩く。
2. DMAC channel (`GIF` channel `0x1000A000`) のCHCR/TR/STR系がpending transferを作る。
   - evidence: `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_memory.cpp` の DMAC write path。
3. `PS2Memory::processPendingTransfers()` がDMAC tag chainをwalkし、payloadを `submitGifPacket()` で `GifArbiter` へ渡す。
4. `GifArbiter::drain()` がPATH1/2/3 priorityとPATH3 image/DIRECTHL制約で並べ替え、`GS::processGIFPacket()` を呼ぶ。
   - evidence: `ps2_gif_arbiter.cpp`。
5. `GS::processGIFPacket()` がGIF tag/packetを解釈し、register write、vertex kick、image transferを backendへ渡す。
   - evidence: `gs_frontend.cpp`。

known GIF kickは `runtime->kickGifDmaChainFromMMIO(rdram, ctx, ...)` を生成コードが呼ぶ。現行runtimeはその中で native fast pathを試し、generic DMAC drainへフォールバックする。

- `tryProcessNativeGifImageUploadChain()` 成功時: `GS::uploadImageNative()` を呼び、DMAC statusを処理済み扱いで完了する。
- `tryProcessNativeGifPackedChain()` 成功時: `GS::processNativePackedGIFPacket()` を呼び、DMAC statusを処理済み扱いで完了する。
- それ以外: `writeIORegister(GIF_CHCR)` -> `processPendingTransfers()`。

### 1.2 backend差し替え面と問題点

現行backend interfaceは `GSRasterBackend`。

- evidence: `vendor/fps/PS2Recomp/ps2xRuntime/include/runtime/gs/gs_backend.h`。
- `GS::setRasterBackend(std::unique_ptr<GSRasterBackend>)` で差し替え可能。
- ただし backendが受け取る主なデータは decoded `GSPrimitiveBatch`, `GSTransferCommand`, `UploadImage` data, presentation request。

これはCPU software rasterizer向けの低レベル「primitive submit」であり、Fixer型の `pcsx2gs.dll` が求めるraw GIF qword streamとは違う。Fixer PCSX2 GS APIは次を期待する。

- `gif(const uint8_t *data, uint32_t qwc)`: all paths merged stream order, whole qwords, tag may continue next call.
- `vsync(const Pcsx2GsPrivRegs *regs)`: field endでprivileged registersをGS register blockへコピーしpresent。
- `reset()` / `read_fifo()` / `read_local()` / `load_vram()` / `save_vram()`: GS local memory転送・状態復元用。

したがって接続継ぎ目は「decoded backend」より「GIF packet stream tap」が本命。

### 1.3 推奨継ぎ目

設計案A（推奨）: `GifArbiter` / `GS` のpacket入力側へGPU GS adapterを置く。

- `GS::processGIFPacket()` 内でraw packetをGPU backendへ `gif(data, qwc)` として渡す。
- 同じraw packetを `PS2X_GS_AUTHORITATIVE=cpu` では現行CPU backendへも通し、`gpu` ではCPU rasterを抑制する。
- schedulerのVBlankStartで `GSRegisters` をPCSX2 APIの `Pcsx2GsPrivRegs` 相当へ変換して `vsync()` 相当を呼ぶ。
- CSR.RESET、DMAC reset、GS soft resetでGPU `reset()` を呼ぶ。
- local-to-host transferが実際に起きた場合だけ `read_fifo()` 相当でGPU local memoryからqwordsを読み、guest RAMへ戻す。読み戻しが無いパスではGPU完了をguestに伝播しない。

設計案B: `GSRasterBackend` をraw GIF対応に拡張し、CPU backendとGPU backendを同一front-endから使い分ける。ただし現行backendが `Submit(batch)` を前提にしているため、intermediateとして意味が薄い。Fixer型を使うならAが自然。

設計案C: PCSX2 GSではなく自作D3D11/Vulkan backendで `GSPrimitiveBatch` をGPU draw callへ変換。接続は小さいが、readback/barrier/target aliasing/swizzle/texture copyを自作再現するため実装負担が大きい。

## 2. VRAM読み戻しの実態

### 2.1 runtime側の読み戻し能力

runtimeにはGS local memory readback機構がある。

- `GSCpuBackend::ReadVram()` / `ReadVramUnlocked()`: texture sampling、framebuffer/depth read、pixel pipelineのread。
- `GSCpuBackend::ConsumeLocalToHostBytes()`: BITBLT local-to-host pending bufferをEE側へ返す。
- `ps2_stubs::sceGsExecStoreImage()`: local-to-host image storeをHLEで処理し、`consumeLocalToHostBytes()` を呼ぶ。
- `GSRasterBackend::SnapshotVram()`, `GSTransferSnapshot()`: 診断/状態確認用。

これらは「読み戻し能力がある」証拠であり、現タイトルが実際に使う証拠ではない。

### 2.2 本タイトルでの読み戻し使用実績（現時点の証拠）

現行証拠では、本タイトルの到達区間でGS->RDRAM readbackは観測していない。

- ELF解析で `PsIIlibgraph3100` 参照あり。`docs/RESEARCH_RESULTS.md` §R003。
- 現行generated function callsで確認できたGS系は:
  - `sceGsResetGraph`
  - `sceGsResetPath`
  - `sceGsSetDefDispEnv`
  - `sceGsPutDispEnv`
  - `sceGszbufaddr`
  - `sceGsSetDefDrawEnv`
  - `sceGsSyncV`
  - `sceGsSyncPath`
  - `sceGsSyncVCallback`
- 同じgenerated function callsで `sceGsExecStoreImage`, LoadImage系, StoreImage系, SwapDBuff系は見つからない。
- run14採取 `gs_registers.txt`:
  - `extbuf=0x0`, `extdata=0x0`, `extwrite=0x0`。
  - `siglblid=0x0`, CSRはVSync FIELD bit相当 `0x2000`。
- FPS logsの `[gsstats] transfer=` があるが、これはBITBLT transfer処理全体の時間カウンタであり、local-to-host readbackとは限らない。
- `sceGsSyncPath` はDMAC/VIF/GIF/IPU statusをpollするが、GSのGPU完了をguestへ待たせる機構には使っていない。

### 2.3 結論の型

現段階の結論: 「本タイトルの既到達区間では、GSは出力側で閉じている可能性が高い」。

ただし「全シーンで読み戻しゼロ」は未確定。次で確認する。

- local-to-host direction=1 transferの発生。
- `sceGsExecStoreImage` 呼び出し。
- `extbuf` / `extdata` / `extwrite` の非ゼロ使用。
- CSR / siglblid readとwrite-one-clear ack。
- texture/frame bufferを再解釈するrender-to-texture系トリック。

読み戻しが検出された場合、GPU GSは「決定論側が生成したGIF packet列を消費するだけの出力装置」として閉じない可能性がある。その場合は読み戻し要求単位でのCPU authoritative fallbackまたはGPU `read_local()` のhost-side copyで隔離する。

## 3. 決定論境界の設計案

### 3.1 決定論側で保持すべきGS意味論

guestが見るGS意味論のうち、以下はCPU scheduler/EE側で保持する。

- VSync tickとcallback。
  - `EeScheduler::VBlankStart` が `vsyncTick`, `gs().vsyncTick`, vsync flag/tick address, CSR field bitを管理する。
- GIF/DMA完了のguest可視性。
  - DMAC status (`D_STAT`, CHCR, TADR, ASR) とIRQ causeはEE/GIF drain側で決める。GPU rendererが後から完了したことでguest状態を変えない。
- CSR / siglblid。
  - SIGNAL / FINISH / LABEL packetの処理はpacket stream orderでCSR/siglblidを更新する。
  - CSR read/write-one-clearはatomic CSR authoritativeで保持する。
- GS privileged registers。
  - DISPFB/DISPLAY/PMODE/SMODE/BGCOLOR等はruntime側 `GSRegisters` が正典。GPUへ渡す前にguest側reg writeを確定する。

### 3.2 GPU完了をguestへ伝播させない供給方式

GPU GSを速く使うための設計方針:

1. guest threadはGIF packetをGPUへ渡す。
2. EE threadはpacket stream orderでguest可視状態だけ更新する。
3. GPU rendererは表示処理を進めるが、guest threadはGPU完了を待たない。
4. `sceGsSyncV` / VBlank callback / `sceGsSyncPath` はGPU完了ではなくscheduler cycle/EE statusで完了する。
5. GPUがguestに到達する唯一のguest可視状態は、読み戻しが必要と証明されたGS->RDRAM dataに限る。

重要: 現行CPU backendは `FINISH` でbackend `Flush/Sync` を呼ぶ。GPU authoritativeモードではこのsyncをGPU present完了に置き換えてはいけない。置き換えるとhost GPU timingがguestへ漏れる。GPU側では「FINISH packetをストリームに投入した地点でCSR bitを立てる」ことを基準にし、GPU draw完了はguest stateへ影響させない。

### 3.3 canonical state compareゲート設計

GPU導入の評価では次を必須ゲートにする。

A. CPU GS baseline run:
- main dispatch treeまたはvendor_fps CPU backend。
- 正典env:
  - `PS2X_CALLBACK_STACK_DIAG=1`
  - `PS2X_R004_DIAG_STOP=1`
  - `PS2X_STATE_HASH=100`
  - `PS2X_GUEST_HEAP_GUARD=0`
  - `PS2X_SCHED_DETERMINISTIC=1`
  - FPS診断が必要なら個別に `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1`

B. GPU authoritative FPS run:
- 同じcandidate chain、同じdispatch table、同じenv。
- 追加env例（設計段階）:
  - `PS2X_GS_BACKEND=pcsx2`
  - `PS2X_GS_AUTHORITATIVE=gpu`
  - `PS2X_GS_OUTPUT=display`
  - `PS2X_GS_SCALE=1`
  - `PS2X_GS_AA=off`
- 比較:
  - `tools/analysis/r011_state_hash_compare.py`
  - first diff expected: none,またはreadback未発生ならVRAM-only diff。現行hashはRDRAM/ctx/schedなので、RDRAM diffが0なら決定論側は非干渉として扱える。
  - terminal blocker / dma / gif / vblank到達点をCPU baselineと比較。
  - `frame.png` / GS snapshotでvisual diff確認。

C. Visual gate:
- 画面崩れ、黒枠異常、timer/character位置の退行がCPU baseline同等以下。
- 読み戻し検出時はGPU snapshotだけでなくCPU authoritative shadow比較も追加。

D. Speed gate:
- 主線jump-in cycleではwall time。`elapsed_s` / next blocker到達時刻で評価。
- FPS系統では `.114` remote jobで `host_avg`, guest_vps, black_frames, audio underruns, flush reasons。

### 3.4 scheduler host pacingとの分離

`PS2X_SCHED_DETERMINISTIC=1` ではdeadline event selectionが `deadlineCycle` 基準になり、host wall clock遅延がguest event選択へ直接混ざらない。GPU導入の利点をguest状態を壊さずに測るなら、このモードで比較する。

## 4. 方式比較と推奨

### 4.1 比較表

| 方式 | 接続 | 性能期待 | 実装重さ | 決定論リスク | 備考 |
|---|---|---|---|---|---|
| Fixer型 PCSX2 GS | raw GIF stream + vsync regs + DLL | 高い。成熟済みhardware GS。upscaling/FXAA/SSAA/texture replacement | 中〜大。DLL依存、raw GIF feed、version port、window/resource管理 | 制御可能。CPU schedulerをauthoritativeに保てる | 本プロジェクトのPS2Recomp系と最も近い。参考資料として直接的 |
| paraLLEl-GS Vulkan | raw GS packet/GIF相当 | 高い。HW GS再現が強い。DW5XLで実証 | 大。PS2Recomp runtimeへの統合、thread model、Windows perf差 | 同様にauthoritative分離可 | DW5XLではWindows battle perf lower。移植実績は強いが現行vendor_fps統合は重い |
| CPU GS継続 | 現行 | 低〜中。Step2でも目標未達 | 0（現状維持） | 最小 | 決定論baseline。本命改善にはしない |
| 自作GPU backend (D3D/Vulkan) | decoded batchまたはraw packet | 高い可能性 | 大。readback/barrier/swizzle/alias自作再現が必要 | 設計で制御可 | 接続は小さく見えるが正確性コストが最大 |
| native mesh / VU bypass | game-specific renderer | 最高有望 | 極大 | 高い。guest semanticsと乖離 | Drakengard/Ace Combat的方向。現段階では本調査範囲外 |

### 4.2 PS2Recomp version差

- 本プロジェクトのvendor base: `ccc1655f4fe015b1615eb1a5d63e15acf6d69561`（2026-11-24）。`docs/ai/reference/ps2recomp-scratch-environment.md`。
- Fixer base: ran-j `eb8688b2fd191129f103a39543002c005b33409c`（2026-10-14）。
- Fixer baseは本vendor baseより古い。Fixerの `pcsx2gs.dll` APIとpatchesをそのまま移植するより、raw GIF feedの境界だけ取り出して現行runtimeへ寄せる方が安全。
- Fixerの改善点として有用な接続概念:
  - PCSX2 GSは専用スレッドで供給。
  - GIF dataはstream orderでwhole qwords供給、tag continuation可。
  - vsyncでprivileged registersをGS register blockへコピー。
  - local->hostは `read_fifo` でGS側から読み取る。
  - game-specific `gs_options`（blending/half pixel/native scaling/bilinear upscale等）は明示profile。

### 4.3 工数の見立て

これは実装前設計であり、実測に基づく見積ではない。

- Fixer型 adapter最小（`vendor_fps` でGPU display動作）: 設計が破綻していなければ2〜4週間。
- 決定論ゲート・visual gate・wall time gateを通す安定版: さらに4〜8週間。
- paraLLEl型: PCSX2 adapterより統合調査が長く、Windows perf差対策を含めると同以上。
- CPU/GPU switch維持はどの方式でも必須。切り替え機構がないとmainline decision runsがGPUtimingに汚染される。

## 5. Strata併用とVRAM見立て

### 5.1 .104 実測（2026-12-03 17:46 JST付近）

- GPU: NVIDIA GeForce RTX 3090。
- nvidia-smi memory: total `24576 MiB`, used `22827 MiB`, free estimate `1749 MiB`。
- GPU compute/process側に `strata` と `ps2EntryRunner` が存在。`strata` process working setは43GB級で、GPU memoryも大部分を占有している可能性が高い。
- したがってGPU GS導入時にnative 1xなら空き1.7GBに収まる可能性はあるが、headroomは小さく、Strata応答低下またはVRAM pressureのリスクが高い。

### 5.2 VRAM見立て

- PS2 GS native local memoryは4MBだが、hardware rendererはGPU-side targets/textures/aliasingで実使用は増える。
- native 1x（current frame `640x512`）: 実使用は数百MB〜1GB級の可能性。空き1.7GBなら「収まる可能性があるが余裕は小さい」。
- 2x: 1〜2GB級でStrata併用では危険域。
- 4x / AA / texture replacement: 2GB超でStrata併用では不可に近い。
- Strata停止時または `.114` では2x/4x評価も可。ただし決定論FPS評価の既定はnative 1xにしてvisual/VRAM変数を増やさない。

### 5.3 net cycle評価の測定項目

- candidate loop wall time:
  - 開始: current blocker apply済み。
  - 終了: next missing-target blocker採取可能なterminal。
  - 指標: wall minutes, `elapsed_s`, next blocker PC, state compare。
- Strata応答:
  - turn latency、job queue time、GPU wait time、model inference latency（取得可能なもの）。
- .104 CPU GS vs GPU GS paired run:
  - 同一candidate、同一env、Strata active。
  - GPU GS wall time短縮 > Strata応答低下によるagent cycle劣化、ならGPU GS採用。
  - 劣化が上回るなら `.104` 既定はCPU GS。GPU GSはStrata停止時または `.114` FPS gateへ回す。

## 6. 推奨方針

### 6.1 採用条件

次を満たせばFPS系統としてGPU GSを採用する。

1. `.114` またはStrata-less環境で、CPU GS対比wall time/demo host_avgが有意に改善する。
2. canonical state compareでRDRAM/ctx/schedのfirst diffがゼロ。または差が読み戻し未発生のGPU-only区間と証明できる。
3. visual gateで表示崩れ・黒枠悪化・進行退行がない。
4. CPU/GPU backend switchがあり、mainline jump-in cycleはCPU GSで回せる。

### 6.2 .104での推奨

- 主線jump-in cycle既定: CPU GS。
- FPS gate / candidate loop加速実験: Strata-less .114でGPU GS。
- Strata active .104:
  - GPU GSは実験的に1x native・AA offでだけ測る。
  - net cycleが改善するなら `.104` でもGPU GSを任意選択として使う。
  - 改善しないなら実装見送りではなく、`.104` の既定CPU GS・Strata停止時のみGPU GSという運用形態で採用する。

### 6.3 実装範囲（将来の承認後）

- `vendor_fps` 系統だけへ導入。main dispatch treeへvisual/state gate完了まで入れない。
- backend env例:
  - `PS2X_GS_BACKEND=cpu|pcsx2|parllel`
  - `PS2X_GS_AUTHORITATIVE=cpu|gpu`
  - `PS2X_GS_OUTPUT=host_display|gpu_display|none_for_walltime`
  - `PS2X_GS_SCALE=1|2|4`
  - `PS2X_GS_READBACK_MODE=detect|cpu_fallback|gpu_read_local`
- 決定論runでは `AUTHORITATIVE=cpu` を既定。GPU displayを足してもguest stateへ影響を出さない確認用。
- pure FPS runでは `AUTHORITATIVE=gpu` を許可するが、readback検出時fallbackを必須にする。

## 7. 次調査アクション（設計完了後）

1. remote `vendor_fps` でPCSX2GS adapter skeletonの代替として、まずraw GIF packetを二重feedする診断設計を文書で固める。コードはまだ書かない。
2. readback dynamic detectorの設計:
   - direction=1 local-to-host bytes >0をlog。
   - `sceGsExecStoreImage` call log。
   - `extbuf/extdata/extwrite != 0` 検出。
   - CSR/siglblid read guest access検出。
3. `.114` GPU upper-bound gateの条件をprofile化する:
   - CPU GS baselineと同じcandidate chain。
   - native 1x、logs minimal、state compare必須。
4. .104 net cycle experimentの測定表を作る（実行しない）:
   - CPU wall time / GPU wall time / Strata turn latency / VRAM free before-after。

## その22 測定の決め方（2026-12-03）

DriveReview v3 の検証では、比較にビルド構成の差が混ざったこと、alone 率のような代理指標の改善とフレーム時間の改善が一致しなかったこと、効果の判定基準を事前に置かなかったことで、結果の解釈が曖昧になった。GPU GS 調査では同じ形を避ける。

1. 最初の成果物は「GS がフレーム時間に占める割合」とする。固定 control（LTO OFF deterministic control、gate2 と同一のビルド構成と perf 窓 `demo:9000-13700`）の上で測る。この割合が GPU GS 化で得られる効果の上限になる。
2. 以後の FPS 系の比較は、この control と同一のビルド構成・同一の perf 窓に統一する。ビルド構成の異なる数字は比較に混ぜない。混ざる場合はその旨を明示し、結論の根拠に使わない。
3. 判定は本指標（フレーム時間／host_avg）で行う。代理指標は診断用に留め、代理指標の改善だけをもって「効果あり」とは報告しない。
4. 効果判定の閾値を測る前に置く。GPU GS の実装へ進むかの目安（GS 占有率の水準など）は測定方法とセットで提案し、報告では閾値に対してどうだったかを明示する。差が測定のばらつきの範囲内なら「効果は確認できない」とはっきり書く。
5. 測定は複数回取り、ばらつきの幅を数字と一緒に報告する。1回の測定値だけで判定しない。

### 測定計画への反映

- その19の最初の成果物は「GS占有率」の算出方法と固定controlの定義にする。
- `.114` remote jobを使う場合も、profileはLTO OFF deterministic control、perf窓 `demo:9000-13700`、同一candidate chain、同一dispatch table、同一ビルド系統に寄せる。
- GPU GS導入後は「CPU GS対GPU GS」を比較するが、ビルド構成差が混ざる run は補助観察としてのみ扱い、主指標の判定には使わない。
- 報告は以下を必ずセットで書く:
  - 測定したperf窓
  - ビルド構成
  - host_avgまたはフレーム時間
  - GS占有率
  - 使用した閾値
  - 複数回のばらつき幅
  - 代理指標と本指標が一致したか不一致だったか

## その21 Fixer clone 精読で確定した設計寄与（2026-12-03）

- `S:\Documents\Kilo_Commons\reference\PS2Recomp-Fixer` clone 照合の結果、Fixer 側 raw GIF feed は「`GS::processGIFPacket` 付近」ではなく `PS2Memory::submitGifPacket` 直前の path-tagged supply に最も近い。合成 IMAGE continuation は `SuppressRaw` で built-in parser だけに見せ、GPU 側には生 GIF を渡す。
- PCSX2 GS active 時でも built-in GS は SIGNAL / FINISH / LABEL / TRXDIR(XDIR=1) などの guest が read back する制御封包だけを見るとよい。upload / CLUT / draw を built-in が全解析する意義は薄い。
- local-to-host readback は `readFifo()` 相当で GPU 側から qwords を戻す形が Fixer にある。本件の readback dynamic detector は、未観測でもこの API 境界を設計から外さないほうが安全。
- VIF1/GIF reset 状態は GPU 採用の前提リスクになる。Fixer は空の `sceGsResetPath` / `sceVpu0Reset` が VIF1 CYCLE を壊し、初期 VIFcode FIFO write と GIF_CTRL.RST で解決している。現行 main vendor の該当 stub は簡素なため、GPU gate 前に静的な差分候補として保持する。
- 項目7 入力問題では、Fixer の IOP SIO2 + DualShock2 + DBCMAN/SIF original completion が最も直接的な参考。ただし入力/IOP 系統の変更は jump-in cycle 許可範囲外なので、本タスクでは候補記録までとし、実装判断は別途。

## 参考

- PS2Recomp-Fixer: PCSX2 hardware GS `pcsx2gs.dll`, raw GIF feed, vsync regs, read_fifo/read_local API。 https://github.com/w1284603830/PS2Recomp-Fixer
- Ace Combat 5: Vulkan GS + native VU/mesh path。 https://github.com/sal063/ace-combat-5-static-recompilation
- Tobiichi-Port / God of War: OpenGL renderer, GPU render targets, internal resolution 1〜4x。 https://github.com/YYOzcan/Tobiichi-Port
- ZOE-Recompiled: OpenGL renderer + compiled VU programs。 https://github.com/Yaz-Myst/ZOE-Recompiled
- DW5XL Recomp: paraLLEl-GS Vulkan。 https://github.com/TheSlackbringer/dw5xl-recomp
- ps2-web-recomp GT4: GS VRAM on GPU/WebGPU compute, render-to-texture handling。 https://sinapti.ca/post/en/ps2-web-recomp-turns-gran-turismo-4-into-a-webassembly-page--96hbqyoq
- Drakengard: CPU寄りGSの約13fps実例。 https://thebozos.github.io/RecompWatcher/p/drakengard/
- ran-j/PS2Recomp limitations: VU/GS performance poor upstream。 https://github.com/ran-j/PS2Recomp
