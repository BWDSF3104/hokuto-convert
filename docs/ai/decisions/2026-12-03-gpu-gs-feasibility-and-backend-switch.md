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

## その22 GS占有率実測（2026-12-03）

- 測定器: `docs/ai/tmp/r024_gs_share_from_log.py` は既存 remote log の `[perf]` と `[gsstats] gs-thread time` を `demo:9000-13700` 窓で集計する。出力は GS thread wall time のカテゴリ割合、`busy = 100 - idle`、host_avg、guest_avg、black_max。
- 固定 control 候補（LTO OFF deterministic / gate rebase 系統）で同一 perf 窓の実測:
  - `fps_full_rebase_gate_2`: `host_avg=11.25`, `host_min=7.60`, `host_max=18.80`, `guest_avg=17.40`, `busy=99.4%`, `idle=0.0%`, `serialBatch=58.7%`, `upload=12.5%`, `transfer=3.9%`, `untracked=22.7%`, `capture=0.3%`, `clut=0.4%`, `submitOther=0.9%`
  - `fps_rebase_gate_2`: `host_avg=11.34`, `busy=99.5%`, `idle=0.0%`, `serialBatch=58.5%`, `upload=12.8%`, `transfer=4.0%`, `untracked=22.6%`
  - `fps_full_rebase_gate_1`: `host_avg=11.32`, `busy=99.5%`, `idle=0.0%`, `serialBatch=58.3%`, `upload=12.8%`, `transfer=4.0%`, `untracked=22.7%`
  - `fps_rebase_gate_3`: `host_avg=11.32`, `busy=99.5%`, `idle=0.0%`, `serialBatch=58.7%`, `upload=12.6%`, `transfer=3.9%`, `untracked=22.7%`
- ばらつき: 固定 control 4 本で `host_avg` 11.25〜11.34、GS busy 99.4〜99.5%、idle 0.0%。host_min / host_max は窓内で大きく動くため、判定には `host_avg` と複数 run の範囲を併用する。
- 解釈の限界: `gs-thread time` は GS thread の wall time 占有率であり、EE / scheduler / presentation / host wait の待機時間を直接測っていない。GS thread がほぼ 100% 混んでいるため、この control では GS raster 経路が host frame interval 相当の時間をほぼ埋めている可能性が高い。ただし `PS2X_GS_STATS` 診断負荷自体が host_avg を下げる可能性があるため、最終判定には診断なし logs-on control や candidate control との比較が必要。
- 補助観察として `fps_v3_minimal_test_2` は logs-on / `PS2X_GS_STATS` 未設定で `demo host_avg=13.62` だが、GS占有率は測定できない。`fps_v3_lto_gsstats_control_1` は `demo host_avg=13.89` だが LTO / RAM 分岐候補が混じるため主指標には使わない。
- 実装調査へ進むかの閾値（測定前に置く提案）:
  - GS thread busy が固定 control で 50%以上、かつ raster-ish カテゴリ（`serialBatch` + `untracked` + `transfer` + `upload`）が 70%以上なら、GPU GS 候補のプロトタイプ調査を進める。
  - 逆に GS busy が 30%未満なら、GPU GS 候補の実装調査を見送る。
  - 実測は busy 99.4〜99.5%、raster-ish 97.7〜97.8%なので、この段階では「GPU GS 候補のプロトタイプ調査を進めてよい」と判定する。
- GPU GS candidate の採用閾値（将来の candidate run で使う提案）:
  - 同一 LTO OFF deterministic control、同一 perf 窓で、`host_avg` が gate2 control の 11.3 に対して +25% 以上（目安 14.1 fps 以上）なら FPS 系統候補として採用評価する。
  - 改善が +10%〜+25%（目安 12.4〜14.1 fps）なら、補助効果は確認できるが mainline FPS 突破の本命としては弱いとして扱い、visual / state / readback gate の成否で次判断する。
  - 改善が +10%未満なら「GPU GS の net cycle 効果は確認できない」と報告する。
  - どの段階でも canonical state compare first diff ゼロ、visual gate（黒枠悪化・表示崩れ・進行退行なし）、CPU scheduler authoritative / readback fallback 条件を満たすことが必須。
- 次アクション: 主線 run16 の待ち時間に、入力項目7のユーザー判断表と GPU readback dynamic detector 設計を継続する。GPU GS 実装はユーザー判断前には行わない。

## GPU readback dynamic detector 設計（2026-12-03）

目的は、GPU GS を authoritative にした場合に壊れうる「guest が GS 側の状態・像素・signal を読み戻す経路」を、実装前に既存 log と診断 counter で可視化すること。readback 検出そのものは低リスク診断だが、実装するなら `vendor_fps` / 実験系統限定で、既定 off・低頻度 log・hot path 軽量化を条件とする。

### 検出対象

- `PS2Memory::readIORegister()` 経由の CSR / BUSDIR / SIGLBLID / EXT* レジスタ read。
- GIF / GS frontend の `SIGLBLID` write ではなく、guest 側の CSR/SIGLBLID read 完了確認。
- `sceGsExecStoreImage` / `sceGsSetDefStoreImage` 呼び出しと `consumeLocalToHostBytes()` の消費 byte 数。
- `GS::consumeLocalToHostBytes()` / `GSCpuBackend::ConsumeLocalToHostBytesNow()` の返り値。
- `PerformLocalToHostTransfer()` で生成される `m_localToHostBuffer.size()` / `localToHostPendingBytes`。
- `extbuf` / `extdata` / `extwrite` が非 0 になった回数と値。
- debug snapshot / `GSSyncReason::DebugReadback` の呼び出し。これは診断経路だが、実ゲーム経路との区別が必要。

### 診断 counter

既定 env: `PS2X_GS_READBACK_DETECT=1`。未設定時は no-op。

- `store_image_calls`
- `def_store_image_calls`
- `l2h_produced_bytes`
- `l2h_consumed_bytes`
- `csr_guest_reads`
- `siglblid_guest_reads`
- `ext_write_nonzero`
- `ext_data_nonzero`
- `debug_readback_syncs`
- `first_nonzero_tick`
- `first_nonzero_pc`
- `first_nonzero_ra`

### log 形式

低頻度 summary を 256 vblank または counter 初回非 0 時に 1 行:

```text
[gs-readback-detect] tick=<vblank> storeImage=<n> defStore=<n> l2hProduced=<bytes> l2hConsumed=<bytes> csrReads=<n> siglblidReads=<n> extWrite=<n> extData=<n> pending=<bytes> first=<kind>pc=0x<hex>ra=0x<hex>
```

初回非 0 は immediate log:

```text
[gs-readback-detect:first] kind=<storeImage|l2hConsumed|csrRead|siglblidRead|extWrite|extData|debugReadback> tick=<vblank> pc=0x<hex> ra=0x<hex> bytes=<n> value=0x<hex>
```

### 判定基準

- full title / demo 窓で全 counter が 0 なら、readback 経路は未使用として扱い、GPU authoritative の risk lower bound を上げてよい。
- `storeImage` / `l2hConsumed` / `extWrite` / `extData` のいずれかが非 0 なら、GPU authoritative では `readFifo()` 相当の readback adapter または CPU fallback が必須。
- CSR / SIGLBLID read が非 0 なら、GPU signal completion を CPU scheduler authoritative 側に残す必要がある。GPU 完了だけを信じてはいけない。
- debug snapshot だけが非 0 なら、実ゲーム readback と区別するため `DebugReadback` 呼びの pc / caller を確認する。

### 実装境界（将来の承認後）

- 対象 file は `ps2_memory.cpp`, `gs_frontend.cpp`, `gs_cpu_backend.cpp`, `Kernel/Stubs/GS.cpp` を候補にする。
- atomic counter と env gate を先に置き、string formatting は summary 時だけ行う。
- `storeImage` / `consumeLocalToHostBytes` の hot path で lock を増やさない。既存 mutex の中で counter を更新するか、既存 `GSTransferSnapshot` の延長で取る。
- main dispatch tree へ混入させず、まず `vendor_fps` 系統または分離 worktree で診断 run する。
- main run 中は投入しない。remote FPS gate で diagnostic control として使い、state compare / perf 窓に混入しないよう env 既定 off を維持する。

## その21 Fixer clone 精読で確定した設計寄与（2026-12-03）

- `S:\Documents\Kilo_Commons\reference\PS2Recomp-Fixer` clone 照合の結果、Fixer 側 raw GIF feed は「`GS::processGIFPacket` 付近」ではなく `PS2Memory::submitGifPacket` 直前の path-tagged supply に最も近い。合成 IMAGE continuation は `SuppressRaw` で built-in parser だけに見せ、GPU 側には生 GIF を渡す。
- PCSX2 GS active 時でも built-in GS は SIGNAL / FINISH / LABEL / TRXDIR(XDIR=1) などの guest が read back する制御封包だけを見るとよい。upload / CLUT / draw を built-in が全解析する意義は薄い。
- local-to-host readback は `readFifo()` 相当で GPU 側から qwords を戻す形が Fixer にある。本件の readback dynamic detector は、未観測でもこの API 境界を設計から外さないほうが安全。
- VIF1/GIF reset 状態は GPU 採用の前提リスクになる。Fixer は空の `sceGsResetPath` / `sceVpu0Reset` が VIF1 CYCLE を壊し、初期 VIFcode FIFO write と GIF_CTRL.RST で解決している。現行 main vendor の該当 stub は簡素なため、GPU gate 前に静的な差分候補として保持する。
- 項目7 入力問題では、Fixer の IOP SIO2 + DualShock2 + DBCMAN/SIF original completion が最も直接的な参考。ただし入力/IOP 系統の変更は jump-in cycle 許可範囲外なので、本タスクでは候補記録までとし、実装判断は別途。

## その23 readback / raw tap diagnostic skeleton 実装（2026-12-03）

ユーザー承認後、GPU authoritative switch 自体は行わず、`scratch/vendor_fps` 実験系統のみで readback detector と raw GIF feed skeleton の前段を入れた。

追加した env は `PS2X_GPU_READBACK_DIAG=1` で、既定 off。low-volume 計測:
- `gs_frontend.cpp`: `processGIFPacket()` 入口で path-independent raw GIF tap 診断。PACKED / REGLIST / IMAGE / DISABLED tag 数を atomic counter に積み、先頭 32 tag だけ `[gpu-raw-tap]` log する。GS authoritative のまま SIGNAL / FINISH / LABEL / TRXDIR を `[gpu-authority]` log する。
- `ps2_memory.cpp`: guest 側の CSR / SIGLBLID / EXT_DATA / EXT_WRITE read を `[gpu-readback]` log する。先頭 32 read のみ。

設計上の接続方針はこの実装で固定した:
- 将来 GPU 実験系統を作る場合も、guest が read back する SIGNAL / FINISH / LABEL / TRXDIR は CPU frontend に残す。
- raw GIF tap は packet supply の観測用であり、upload / CLUT / draw を built-in GS にフル解析させる目的ではない。
- CSR / SIGLBLID read が観測された場合は、GPU 完了だけを信じて authoritative を GPU へ移さない。readback adapter または CPU fallback が必須。
- local-to-host byte counter はまだ hot path に追加していない。まず CSR / SIGLBLID / EXT read と raw tag 分布で readback risk の下限を見る。

未実施: remote FPS GPU diagnostic run は `fps_input_diag_gate_1` 終了後に profile を追加して submit 予定。GPU authoritative backend はまだ許可・実装していない。

## その24 GPU diagnostic build fix と retry（2026-12-03）

`fps_gpu_readback_diag_gate_1` は remote build 時点で失敗した。原因は GPU diagnostic skeleton の log 生成:

```text
gs_frontend.cpp(1481): error C2440: 'static_cast': 'GSBitBltBuf' を 'unsigned __int64' に変換できない
```

修正:
- `[gpu-authority] kind=trxdir` log で `GSBitBltBuf` を整数 cast せず、`sbp` / `sbw` / `spsm` / `dbp` / `dbw` / `dpsm` と `ssax` / `ssay` / `dsax` / `dsay` / `dir` / `rrw` / `rrh` を個別に log する形へ変更。
- SIO2 observability log の `%u` / `size_t` 不一致 warning を `%zu` へ修正。

再投入:
- slug: `fps_gpu_readback_diag_gate_2`
- profile: `fps-dev-noltcg-ninja-gpu-readback-diag`
- remote status 2026-12-03 21:52 時点: `state=running`, `buildExit=0`, `detail=run`
- build log evidence 2026-12-03 21:54 時点: `[1/6]`〜`[5/6]` linking 後 `build exit: 0`, `run starting`。remote artifact `scratch/build/PS2Recomp_fps_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe` は 56753664 bytes / 2026-12-03 21:52:09。remote run.log は 979682 bytes / 2026-12-03 21:58:19 に成長中。
- run terminal: old runner の file lock で remote status は `state=failed` / `detail=runner-error` だが run.log は 1,493,453 bytes @22:22:09 保全済み。local copy `scratch\relay_artifacts\fps_gpu_readback_diag_gate_2\run.log`。解析は `[gpu-raw-tap]=32`、`[gpu-authority]=32`（`trxdir`）、`[gpu-readback]=0`、state-hash `vblank=100..45100`。この範囲では readback risk は低い側。ただし diagnostic log cap の可能性があるため、分布の総量確定には次 run で cumulative counter dump が必要。

## その25 cumulative readback diagnostic remote 投入（2026-12-03）

`scratch/vendor_fps` 側にのみ cumulative summary を追加した。main dispatch tree へは入れない。

追加ログ:
- `[gpu-raw-tap-summary] total=... packed=... reglist=... image=... disabled=...`
- `[gpu-authority-summary] total=... trxdir=... signal=... finish=... label=...`
- `[gpu-readback-summary] total=... csr=... siglblid=... extdata=... extwrite=...`

Remote 投入:
- slug: `fps_gpu_readback_cumulative_gate_3`
- profile: `fps-dev-noltcg-ninja-gpu-readback-diag`
- submit: `background_build_remote.ps1 -Slug fps_gpu_readback_cumulative_gate_3 -Profile fps-dev-noltcg-ninja-gpu-readback-diag -SyncVendorFps -Detached`
- detached stdout evidence: vendor_fps sync 後 remote `building` → `running`, `build exit: 0 @23:43:57`, `run starting`。
- remote `.status` @23:43:57: `state=running`, `slug=fps_gpu_readback_cumulative_gate_3`, `profile=fps-dev-noltcg-ninja-gpu-readback-diag`, `detail=run`, `buildExit=0`, `pid=7564`。

GPU authoritative backend はまだ未実装のまま、raw tap / CSR read / authority packet 分布だけを観測する。

## その26 `fps_gpu_readback_cumulative_gate_3` 集計と readback risk 評価（2026-12-04）

- remote terminal: `runExit=124`、`run timeout after 30 minutes`。remote `run.log` 35,754,292 bytes @ `2026-12-04 00:13:58` を `scratch/fps_gpu_readback_cumulative_gate_3.remote.run.log` へ回収した。
- state compare: gate2 control と common vblank `100..23300` で `DETERMINISTIC`、first diff なし。`fps_v3_minimal_ltoff_1_full.log` と common vblank `100..26800` でも `DETERMINISTIC`。cumulative diagnostic env はこの区間の RAM/ctx/sched/state hash を壊していない。
- summary 行数: `[gpu-raw-tap-summary]` 125,421 行、`[gpu-authority-summary]` 282,575 行、`[gpu-readback-summary]` 0 行。
- raw GIF tap 総量: `total=32,118,528`、内訳 `packed=20,754,707` (`64.62%`)、`reglist=2,341,496` (`7.29%`)、`image=9,022,325` (`28.09%`)、`disabled=0`。
- authority 総量: 最終 tail `total=9,046,016`。最後の完全 summary は `total=9,045,984 trxdir=9,045,984 signal=0 finish=0 label=0` で、全 summary で `signal=finish=label=0`。つまり観測区間 vblank `100..45100` では guest 側の SIGNAL / FINISH / LABEL register write は未観測。
- readback: `[gpu-readback]` / `[gpu-readback-summary]` は 0 行。`csr=0`、`siglblid=0`、`extdata=0`、`extwrite=0`。log 内に `StoreImage` / `LoadImage` / `localToHost` / `l2h` も 0 件。
- state boundary 窓分布（summary と state-hash の到達順に基づく近似値）:

| 窓 | raw packed | raw reglist | raw image | authority trxdir | perf host_avg |
|---|---:|---:|---:|---:|---:|
| intro `100..3000` | 559,345 | 2,410 | 274,085 | 275,744 | 11.06 |
| demo `9000..13700` | 3,277,849 | 544,635 | 1,336,940 | 1,339,776 | 11.70 |
| battle `13000..25300` | 4,927,494 | 390,180 | 2,211,286 | 2,217,984 | 11.99 |
| gate2 common `100..23300` | 9,739,089 | 1,025,183 | 4,272,400 | 4,285,024 | 11.60 |
| full final `..45100` | 20,754,707 | 2,341,496 | 9,022,325 | 9,046,016 | 11.27 |

- +25% 判定: fixed control の demo 窓は `fps_full_rebase_gate_2` 11.35 / `fps_v3_minimal_ltoff_1` 11.38。gate3 の demo 窓 11.70 はそれぞれ `+3.08%` / `+2.81%`。common `100..23300` でも control 11.38 / 11.43 に対して gate3 11.60 で `+1.93%` / `+1.48%`。採用目安 `+25%` には遠い。
- readback risk 評価: 設計時の判定では `storeImage` / `l2hConsumed` / `extWrite` / `extData` のいずれか非 0 なら GPU authoritative で readFifo 相当 adapter または CPU fallback 必須。今回観測した CSR / SIGLBLID / EXT read は 0、SIGNAL / FINISH / LABEL write も 0。したがって観測区間 vblank `100..45100` では readback risk は低い側に移動する。ただし local-to-host byte 総量 counter と `sceGsExecStoreImage` call counter は gate3 に直接埋め込んでいないため、risk 完全クローズではない。次の実測は readback detector 単体の追加ではなく、raw feed の byte 分布と local-to-host 発生量を同時に測る診断に進む。
- 次の candidate 設計: GPU authoritative backend へ進む前の次実験は `display-only GPU consumer candidate` とする。CPU frontend は現行 authoritative を維持し、raw GIF packet を GPU consumer へ tee して host_avg と visual frame のみを測る。診断 counter は次を必須とする:
  - `rawBytesByFlg` (`packed` / `reglist` / `image` / `disabled`)
  - `gifPacketTagBuckets` (`nloop` / `nreg` / `payloadBytes` bucket)
  - `localToHostProducedConsumedBytes` と `storeImageCalls`
  - `trxdirValueBuckets` (`value=0|1|2` と `rrw*rrh` bucket)
  - remote gate profile: `fps-dev-noltcg-ninja-gpu-readback-diag` を拡張し、state compare / host_avg / readback non-zero gate を同一窓 `demo:9000-13700` と `common:100-23300` で取る。
- 判断点: GPU authoritative backend の本実装へ進むか止めるかは、上の display-only consumer candidate が state compare DETERMINISTIC・visual gate・+25% のいずれかで結果が出た時点で判断表を出す。

## その27 `fps_gpu_readback_counter_gate_4` local-to-host / TRXDIR counter 集計（2026-12-04）

- remote slug: `fps_gpu_readback_counter_gate_4`。local build watcher は `remote_build_completed_and_run_started` / `exit:0`。remote copied run log 末尾は `2026-12-04 01:32:42` の `run timeout after 30 minutes` 付近で、remote status は `state=stopped @2026-12-04 01:33:03`。local run watcher の後続 terminal 通知は `exit:1 elapsed0 @2026-12-04 02:23:48`、`state=stopped buildExit=1 runExit=1`。集計は copied log `scratch/fps_gpu_readback_counter_gate_4.full.log` の最終 counter を使う。
- state compare: gate2 control と common vblank `100..23300` で `DETERMINISTIC`、`fps_v3_minimal_ltoff_1_full.log` と common vblank `100..26800` でも `DETERMINISTIC`。
- perf: overall host_avg `10.97`、demo `11.18`、battle `11.76`、common `11.26`。+25% 採用条件には届かず、速度は neutral/negative 側に留まった。
- raw tap: `total=31,968,000`、`packed=20,658,373`、`reglist=2,328,236`、`image=8,981,391`、`disabled=0`。byte 総量: `packedBytes=1,735,956,704`、`reglistBytes=294,771,200`、`imageBytes=22,440,373,952`。
- authority packet: `total=9,005,280`、TRXDIR value bucket `t0=8,981,058`、`t1=0`、`t2=24,222`、`tother=0`。全完全 summary で `signal=finish=label=0`。
- readback / local-to-host: `[gpu-readback]`、`[gpu-readback-summary]`、`[gpu-local-to-host-summary]`、`StoreImage`、`localToHost`、`l2h` はいずれも 0 行。観測区間では CSR/SIGLBLID/EXTDATA/EXTWRITE read も local-to-host transfer produced/consumed も出なかった。
- 評価: gate3 で残した local-to-host byte 総量と TRXDIR value 分布が 0 で確認でき、display-only consumer candidate の readback risk 観測は gate4 でクローズ方向に進んだ。ただし authoritative backend 採用は host_avg +25% に遠く、次段階は速度 gain を出す candidate 設計を別途要求する。
- gate4 窓分布 (`docs/ai/tmp/gpu_counter_gate4_window_summary.txt`):

| 窓 | raw packed | raw reglist | raw image | packedBytes | reglistBytes | imageBytes | auth trxdir | auth t0/t2 | read/l2h | host_avg |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| intro `100..3000` | 559,345 | 2,410 | 274,085 | 51,318,528 | 156,928 | 624,718,144 | 275,744 | 274,090 / 1,654 | 0 | 11.28 |
| demo `9000..13700` | 3,351,029 | 554,392 | 1,368,179 | 268,363,056 | 54,017,120 | 4,220,283,424 | 1,371,072 | 1,368,194 / 2,878 | 0 | 11.88 |
| battle `13000..25300` | 5,013,208 | 390,180 | 2,253,828 | 435,994,928 | 58,052,032 | 5,481,430,144 | 2,260,608 | 2,253,827 / 6,781 | 0 | 10.92 |
| common `100..23300` | 9,739,089 | 1,025,183 | 4,272,400 | 823,549,616 | 124,645,856 | 10,754,127,520 | 4,285,024 | 4,272,450 / 12,574 | 0 | 11.28 |
| full `100..45000` | 20,634,214 | 2,325,075 | 8,971,079 | 1,733,954,928 | 294,265,312 | 22,415,174,592 | 8,995,328 | 8,971,122 / 24,206 | 0 | 11.03 |

- 次 candidate 範囲: authoritative backend 判断表では、まず `image` byte 総量と `t2` TRXDIR 非0 packet だけを対象にした display-only consumer tee を考える。`reglist` と `packed` は byte 量より packet 数が多いため、初期 candidate では `image` path の GPU 化、`reglist/packed` path は CPU authority 維持を候補として分離する。read/l2h が 0 なので readback adapter より先に packet class 別 GPU consumer の速度 gate が必要。

## その28 GPU authoritative backend 判断表（2026-12-04）

根拠区間: gate3/gate4 の vblank `100..45100` / `100..45000`。採用目安は同一 control に対し `host_avg +25%`。

| 候補 | 実測根拠 | 利点 | リスク | 判定 |
|---|---|---|---|---|
| A. CPU authoritative 維持（control） | gate2/3/4 で state compare `DETERMINISTIC`、host_avg は control 帯 `11.25..11.43` 前後 | 状態再現と安全側 | FPS 改善根拠なし | 次 candidate の control として維持 |
| B. `image` path だけの display-only tee | full raw byte: `imageBytes=22,440,373,952` に対し `packedBytes=1,735,956,704` / `reglistBytes=294,771,200`。authority `trxdir=9,005,280`、`t2=24,222`、signal/finish/label=0、read/l2h=0 | raster/upload byte 総量に対する GPU 化可能性を最小範囲で測れる | tee 負荷、visual mismatch、image packet 意味の誤解釈 | **次の candidate として推奨**。CPU frontend authority は維持し、image packet を display-only consumer へ tee して host_avg / visual / state を測る |
| C. `packed` / `reglist` path の tee | packet 数では packed 20,658,373・reglist 2,328,236 だが byte 総量は image より大幅に小さい | 制御封包の一部 GPU 化余地 | reglist/packed は状態・描画命令解釈の影響が大きい。速度効果の期待値は byte 分布から低い | B 後の比較対象。当面は単独 candidate 不採用 |
| D. TRXDIR authority 側を GPU 化する | `t2=24,222` のみ TRXDIR value 2、t1=0。signal/finish/label 未観測 | transfer 制御の GPU 化可能性を示す | authority 制御意味を CPU から奪うため regression 範囲が広い | B が通るまで保留。readback / signal / finish 非0 が出たら再評価 |
| E. readback adapter 先行実装 | gate3/gate4 で CSR/SIGLBLID/EXTDATA/EXTWRITE read 0、local-to-host produced/consumed 0 | 将来の readback 必要時に有用 | 観測区間では必要性が低い。不要な同期 readFifo 相当経路を増やす | 当面不採用。read/l2h 非0 の remote gate が出た時点で投入 |
| F. full GPU authoritative GS backend | GS busy/raster-ish gate は通過したが、gate3/4 の host_avg は control と同帯 | 大規模速化の可能性 | 状態再現・VIF/GS 整合・local-to-host・visual gate を一度に広げる | B（image tee）で `+25%` と visual/state gate を超えるまで不採用 |

次 candidate 設計（判断表から出る最小実験）:
- 名前案: `fps_gpu_display_image_tee_5`
- 実装範囲: `scratch/vendor_fps` の CPU GS frontend は authoritative のまま、`IMAGE` packet を display-only consumer へ tee する。`reglist` / `packed` / authority 制御は CPU 側を維持する。
- 必須観測: `state compare DETERMINISTIC`、demo/common host_avg、`+25%`、visual frame、tee consumed bytes、read/l2h non-zero 検知。
- 採用判断: `state DETERMINISTIC` と visual gate を満たし、demo/common の host_avg が control 比 `+25%` 以上で初めて GPU display consumer 拡大を判断する。満たさなければ full GPU authoritative backend へ進まない。
- **2026-12-04 ユーザー判断確定**: 候補 B を承認し、remote gate 設計確定と実装開始へ進む。詳細は `docs/ai/decisions/2026-12-04-its26-approved-next-work-order.md`。`+10%` 未満なら候補 A へ戻し、GS 派生案は打ち切る。

## 参考

- PS2Recomp-Fixer: PCSX2 hardware GS `pcsx2gs.dll`, raw GIF feed, vsync regs, read_fifo/read_local API。 https://github.com/w1284603830/PS2Recomp-Fixer
- Ace Combat 5: Vulkan GS + native VU/mesh path。 https://github.com/sal063/ace-combat-5-static-recompilation
- Tobiichi-Port / God of War: OpenGL renderer, GPU render targets, internal resolution 1〜4x。 https://github.com/YYOzcan/Tobiichi-Port
- ZOE-Recompiled: OpenGL renderer + compiled VU programs。 https://github.com/Yaz-Myst/ZOE-Recompiled
- DW5XL Recomp: paraLLEl-GS Vulkan。 https://github.com/TheSlackbringer/dw5xl-recomp
- ps2-web-recomp GT4: GS VRAM on GPU/WebGPU compute, render-to-texture handling。 https://sinapti.ca/post/en/ps2-web-recomp-turns-gran-turismo-4-into-a-webassembly-page--96hbqyoq
- Drakengard: CPU寄りGSの約13fps実例。 https://thebozos.github.io/RecompWatcher/p/drakengard/
- ran-j/PS2Recomp limitations: VU/GS performance poor upstream。 https://github.com/ran-j/PS2Recomp
