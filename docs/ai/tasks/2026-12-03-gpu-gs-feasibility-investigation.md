# GPU GS導入可否調査（設計のみ）

**Status**: 進行中（候補B image display-only tee 承認済み。remote gate 設計確定・実装開始）
**Date**: 2026-12-03
**Next Action**: CPU authority 維持・IMAGE packet display-only tee の remote gate 設計と実装を .114 側で進める

## 意図 / 背景

DriveReview v3 で CPU GS の帳簿最適化 Step2 は速度中立と確定した。PS2Recomp 系の成功例は GS を GPU 実装へ置き換えているため、本プロジェクトでも GPU GS を本命候補として調査する。ただし本プロジェクトの前提は決定論（state hash 軌跡による比較・検証）であり、GPU GS は「決定論側が生成した GIF パケット列を消費する出力装置」と位置付けられるかが鍵。

ユーザー前提:
- .104 での主用途は Strata を稼働させたまま主線調査 run を高速化すること。遊ぶ用途は評価外。
- 両立評価軸は正味のサイクル時間: run wall time 短縮と Strata 応答低下を差し引きして全体が速いか。
- GPU GS が速くなるなら FPS 系統として採用する。Strata 競合で速くならないことを実装見送りの理由にしない。最終形は Strata と併用しない。
- Strata 併用で速くならない場合は CPU/GPU backend 切替を基本とする。主線決定論 run は CPU GS、FPS 系統や Strata 停止時は GPU GS。調査結果は .104 運用形態を決める材料。

本タスクは設計と調査のみ。コード変更や vendor 実装は対象外。主線 jump-in cycle は止めない。

## 調査結果 / 変更内容

- decision 文書: `docs/ai/decisions/2026-12-03-gpu-gs-feasibility-and-backend-switch.md`。
- 現行接続面: generated code は `kickGifDmaChainFromMMIO`、generic IO store は `writeIORegister` -> DMAC chain -> `GifArbiter::drain` -> `GS::processGIFPacket` -> `GSRasterBackend::Submit/UploadImage` で CPU backendへ接続する。既存 backend hook はdecoded primitive batch向けで、Fixer型 PCSX2 GSが期待する raw GIF streamとは階層が違う。
- 推奨継ぎ目: `GS::processGIFPacket` / `GifArbiter` 側でraw GIF packetをGPU backendへ `gif(data, qwc)` として供給し、VBlankStartで `GSRegisters` を `vsync(regs)` 相当へ渡す設計。CPU schedulerはguest可視CSR/DMA/VSyncを更新し、GPU完了をguestへ伝播しない。
- VRAM readback: runtimeにはlocal-to-host能力があるが、本タイトルの既到達区間では `sceGsExecStoreImage` / LoadImage / StoreImage / SwapDBuff call、非ゼロ `extbuf/extdata/extwrite`、localToHost readback logは見つからない。結論は「出力のみで閉じている可能性が高い」。ただし全シーンは未確認で、dynamic detectorで確認する必要がある。
- Strata VRAM: 現 .104 の nvidia-smi 実測は total 24576 MiB / used 22827 MiB / free estimate 1749 MiB。Strata と ps2EntryRunner がGPU側に存在。native 1x GPU GSは収まる可能性があるがheadroomが小さく、2x/4x/AAはStrata併用では危険。`.104` 既定はCPU GS、FPS gateはStrata-less `.114`、net cycleでGPU運用可否を判断する方針。

## その21 PS2Recomp-Fixer クローン照合（2026-12-03）

- clone 場所: `S:\Documents\Kilo_Commons\reference\PS2Recomp-Fixer`
  - read-only reference。プロジェクト vendor / `scratch/vendor_fps` / `.114` sync 対象には混ぜない。
  - HEAD: `4d99aa8 Merge pull request #18: capped IOP lead (opt-in) and the lazy VIF1 chain memo`
  - 対応 base: `eb8688b2fd191129f103a39543002c005b33409c`。本プロジェクト base は `ccc1655f4fe015b1615eb1a5d63e15acf6d69561`。コード行は base 差を読んだ上で候補扱いにする。
- 読了範囲:
  - `IMPROVEMENTS.md` 上部一覧、`README.md` 入力/GPU 概要、`docs/DoD_RUNTIME_PATCHES.md` の GS/GIF/DMA/VIF/VU/SIO2/入力関連行、`third_party/src/PS2Recomp/ps2xRuntime/src/lib/gs/dod_pcsx2_gs.cpp`, `gs_frontend.cpp`, `ps2_memory.cpp`, `ps2_vif1_interpreter.cpp`, `Kernel/EeScheduler.cpp` の raw GIF 経路、`ps2xIOP/src/emulator/core/iop_sio2.cpp`, `ps2_pad.cpp`, `Kernel/Stubs/GS.cpp` の reset 系。
  - 未読完了範囲: `IMPROVEMENTS.md` 全行の精読、`patches/PS2Recomp_vs_upstream_eb8688b.diff` の GS/GIF/DMA/VIF/VU/SIO2 該当 hunk の全文対照。次 move で追加する。

### GPU GS への照合結果

| 論点 | Fixer 側の実装/教訓 | 現行 Hokuto 側への示唆 |
|---|---|---|
| raw GIF seam | `dod_pcsx2_gs.cpp` は PCSX2 GS を「raw GIF consumer」として使い、`submitGifPacket` / `ps2_vif1_interpreter.cpp` / VU XGKICK の送付点ごとに `dodpcsx2::gif(path, data, size)` する。合成 IMAGE continuation tag は `SuppressRaw` で runtime parser だけに見せ、PCSX2 へ二重送しない。 | 推奨継ぎ目 `GS::processGifPacket` / `GifArbiter` ではなく、より素朴な `PS2Memory::submitGifPacket` 直前で path-tagged raw tap を置く形が Fixer と一致する。合成 tag を GPU へ渡さない処理が必須候補。 |
| VBlank / 特権レジスタ | `EeScheduler.cpp` の presentation atStart/atEnd で `dodpcsx2::vsync(m_runtime.memory().gs())` を呼ぶ。GS 完了を guest へ伝播せず CPU scheduler が CSR/VSync 側を維持する。 | 本設計の「CPU scheduler authoritative / GPU renderer consumer」方針と一致。GPU adapter は scheduler VBlank 起点で `GSRegisters` を渡す形が妥当。 |
| CPU 側 GS の残存役割 | `ps2_gif_arbiter.cpp` 系で PCSX2 GS 使用時も SIGNAL / FINISH / LABEL / TRXDIR など guest 可視な制御封包だけ内蔵 GS へ通す方針がある。 | 全 GIF を GPU へ逃がすだけでは guest interrupt / readback を壊す可能性。GPU 化でも SIGNAL/FINISH/LABEL/TRXDIR は CPU 帳簿で拾う分離が必要。 |
| local-to-host / readback | `gs_frontend.cpp` の `consumeLocalToHostBytes` / `dodpcsx2::readFifo` で PCSX2 出力から readback を供給する。`ps2_memory.cpp` の native GIF shortcut は PCSX2 active 時に無効化して raw supply 経路へ寄せる。 | 本プロジェクトで readback 痕跡は未確認だが、GPU 採用時は dynamic detector だけでなく `readFifo`/TRXDIR/LoadImage/StoreImage の adapter 要否を Fixer の形を参考にする。native GIF shortcut を残すと GPU supply が飛ぶ。 |
| 実行時リスク | `DoD_RUNTIME_PATCHES.md` に unaligned VIF1 direct crash、PCSX2 `Transfer` loop bounds、巨大 texture target、GS thread queue、GIF_CTRL reset 時の PATH3 pending image 状態残存、VIF1 garbage commands による PCSX2 target 爆発の教訓が並ぶ。 | 移植可否判断では「raw tap だけ」では不足。GIF path state reset、VIF invalid-code guard、GS thread queue、alignment copy、huge target guard を GPU feasibility gate の候補として残す。 |

### 入力 SIO2 / DMA / VIF / request wrapper への照合結果

| 未解決項目 | Fixer 側の関連変更 | Hokuto 側への候補 |
|---|---|---|
| KI-20261128-17: 入力受領未確認。`sio2man` / `dbcman` / `sio2d` load 済みだが `padman` / `xpadman` 未観測、`scePad2*` / `[padread]` 未観測。 | `DoD_RUNTIME_PATCHES.md` #32: IOP SIO2 (0x1F808200-0x1F808284) を PCSX2 Sio2/PadDualShock2 に準拠して実装し、command queue/FIFO/IRQ17/ch11/ch12 dmacman 対応、`g_dodPadStateProvider` で host pad 状態を IOP へ供給。#127: SDL2 gamepad / rumble。ゲーム独自の pad stack を emulated IOP 上で走らせる。 | 現行 Hokuto 側の「EE 側 libpad/scePad2 stub を補強する」方針より、Fixer 側は IOP 側 SIO2MAN/DBCMAN/DS2O_D 相当を本来動かす方向。項目7 設計案として「IOP SIO2 完整化 + 原 pad stack 経路」が候補に上がる。ただし入力系統変更なので jump-in サイクル外・ユーザー判断事項。 |
| KI-20261126-12: `sub_0029A1C0` 以降の request/table wrapper が `scePad2*` stub へ誤分類されている疑い。 | #32 と codex103/104 の IOP sifman `sceSifSetDmaIntr`、原版 completion、iSignalSema 呼びを保持する実装が「鍵盤→SIO2→原版 DMA→EE 按鍵邊缘」の実証として書かれている。 | 本件では stub 化を進めるより、request/table completion 経路を原版 DMA/SIF callback として復元する実験が重要。Fixer はその実装例を提供する。ただし本プロジェクトでは jump-in candidate 以外の入力/request 機構変更は単点変更案として提示する。 |
| GPU GS 採用時に VIF1 状態が壊れるリスク。 | #102: `sceGsResetPath` と `sceVpu0Reset` が空 stub だと VIF1/VIF0 CYCLE が 0 のまま残り、ゲームの UNPACK が VIFcode を食って DIRECT/MPG/MSCAL 誤読、黒画面や巨大 GS target を招く。Fixer は原版相当に FBRST.RST、ERR.ME0、初期 VIFcode FIFO write、GIF_CTRL.RST まで行う。 | 現行 `scratch/vendor/.../Kernel/Stubs/GS.cpp:874` の `sceGsResetPath` は `setReturnS32(0)` のみ。GPU GS 評価では、この空 stub が GIF/VIF 状態を崩す候補として明示すべき。実装自体は its19 範囲外。 |
| VIF1_FBRST.RST の扱い差。 | Fixer は PCSX2 `vif1FBRST` に合わせ、RST では STAT/ERR/進行中 command だけ扱い、CYCLE/MODE/MASK/ROW/COL/BASE 等を丸ごと消さない。 | 現行 `scratch/vendor/.../ps2_memory.cpp:1269` は `std::memset(&vif1_regs, 0, ...)` で全消し。GPU 採用以前に DMA/VIF correctness の既存隔差として記録。 |
| libvifpk / packet builder QWC 二重加算。 | #113: 上流の replace 関数と原版 close の混在で CNT が倍になり DMA overlap、invalid VIFcode、崩壊を招いた。修正は原版 close で一度だけ加算。 | 本プロジェクトは request/display packet builder 候補を追跡中。Fixer の教訓は「原版 libvifpk の close 意味と HLE 置換の混在」を静的に確かめる価値を示す。 |

### その21 時点の結論

- GPU GS 設計の本命継ぎ目は Fixer と同じ `submitGifPacket` 直前の raw GIF tap + VBlank `vsync(registers)` + `SuppressRaw` で合成 tag 分離、が最も一致する。
- ただし本プロジェクトでの採用可否は、Fixer の「PCSX2 GS 実装済み」をそのまま信用するのではなく、現行 runtime の CPU scheduler / SIGNAL-FINISH / TRXDIR / readback / VIF reset の各条件を単点で検証してから判断する。
- 項目7 入力問題への Fixer 側の関連性は強い: IOP SIO2 + DualShock2 + DBCMAN/SIF original completion。ただし入力/IOP 側変更は jump-in cycle 許可範囲外なので、次は its19 の調査材料として候補表に留め、実装にはユーザー判断を要る。

## その22 測定の決め方（2026-12-03）

背景: DriveReview v3 の検証では、比較にビルド構成の差が混ざったこと、alone 率のような代理指標の改善とフレーム時間の改善が一致しなかったこと、効果の判定基準を事前に置かなかったことで、結果の解釈が曖昧になった。その19では同じ形を避ける。

1. 最初の成果物は「GS がフレーム時間に占める割合」とする。固定 control（LTO OFF deterministic control、gate2 と同一のビルド構成と perf 窓 `demo:9000-13700`）の上で測る。この割合が GPU GS 化で得られる効果の上限になる。
2. 以後の FPS 系の比較は、この control と同一のビルド構成・同一の perf 窓に統一する。ビルド構成の異なる数字は比較に混ぜない。混ざる場合はその旨を明示し、結論の根拠に使わない。
3. 判定は本指標（フレーム時間／host_avg）で行う。代理指標は診断用に留め、代理指標の改善だけをもって「効果あり」とは報告しない。
4. 効果判定の閾値を測る前に置く。GPU GS の実装へ進むかの目安（GS 占有率の水準など）は測定方法とセットで提案し、報告では閾値に対してどうだったかを明示する。差が測定のばらつきの範囲内なら「効果は確認できない」とはっきり書く。
5. 測定は複数回取り、ばらつきの幅を数字と一緒に報告する。1回の測定値だけで判定しない。

進め方はその19と同じ。主線 jump-in cycle は止めず、成果物は decision 文書と報告に置く。

## その22 GS占有率実測（2026-12-03）

- 正典判定: `docs/ai/decisions/2026-12-03-gpu-gs-feasibility-and-backend-switch.md` §その22 GS占有率実測。
- 固定 control 4 本 (`fps_full_rebase_gate_2`, `fps_rebase_gate_2`, `fps_full_rebase_gate_1`, `fps_rebase_gate_3`) の `demo:9000-13700` 窓で `host_avg=11.25..11.34`, `guest_avg≈17.4`, GS thread busy `99.4..99.5%`, idle `0.0%`。
- raster-ish GS カテゴリは `serialBatch≈58.5%`, `untracked≈22.7%`, `upload≈12.7%`, `transfer≈4.0%`。GS thread wall time 上では raster / upload / transfer 系がほぼ全域を占める。
- 判定: 「GS busy 50%以上 / raster-ish 70%以上」のプロトタイプ調査ゲートは通過。GPU GS 実装そのものはユーザー判断待ち。candidate run では同一 control に対し `host_avg +25%`（目安 14.1fps）を FPS 系統採用評価の目安にする。
- 限界: 既存 log は GS thread wall time だけを測り、EE/scheduler/host wait の待機時間は測っていない。`PS2X_GS_STATS` 自体の診断負荷も host_avg に混入しうる。

## その23 計画反映（2026-12-03・ユーザー承認済み）

- 正典: `docs/ai/decisions/2026-12-03-its23-approved-execution-plan.md`。
- その19は測定の決め方を追加しただけで完了ではなく、次は固定 control での GS フレーム時間占有率実測へ進む。
- Fixer patch 精読と readback detector 設計は実測と並行するが、実測結果と閾値判定が出るまでは GPU GS 実装へ進まない。
- 入力項目7では、Fixer SIO2 / DualShock 2 スタック採用の可否と従来の単一原因実験案を比較したユーザー判断用提案を、主線待ち時間に用意する。

## 入力項目7 判断表（2026-12-03）

- `docs/ai/decisions/2026-12-03-input7-user-judgment-table.md` に、Fixer SIO2 / DualShock 2 スタック採用案と従来の単一原因実験案の比較表を作成した。
- 推奨は full 実装の前に IOP SIO2 observability gate を承認すること。実装・実験はユーザー判断後。
- 関連記録: `docs/ai/known-issues/KI-20261128-17-r004-title-low-fps-input-unconfirmed.md` §その23 項目7 判断表。

## GPU readback detector 設計（2026-12-03）

- 設計正典: `docs/ai/decisions/2026-12-03-gpu-gs-feasibility-and-backend-switch.md` §GPU readback dynamic detector 設計。
- 検出対象は `sceGsExecStoreImage` / `sceGsSetDefStoreImage`, local-to-host buffer produced/consumed bytes, CSR/SIGLBLID guest reads, EXT* non-zero, debug snapshot sync。
- 診断 env 想定: `PS2X_GS_READBACK_DETECT=1`、既定 off、低頻度 log、atomic counter。
- 判定: 全 counter 0 なら GPU authoritative の readback risk は低い。storeImage / l2hConsumed / EXT* non-zero が出たら `readFifo` 相当 adapter または CPU fallback 必須。

## Verification

- その21 クローン照合は read-only。実装・vendor 変更は行っていない。
- `fps_gpu_readback_diag_gate_2` build terminal 確認: remote build log は `[1/6]`〜`[5/6]` linking 後 `build exit: 0`、`run starting`。local build log は `remote_build_completed_and_run_started` 1 行のみ、180 bytes。remote `.status` は `state=running`, `detail=run`, `buildExit=0`, `pid=7872`。remote artifact `scratch/build/PS2Recomp_fps_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe` は 56753664 bytes / 2026-12-03 21:52:09。remote run.log は 21:58 時点で 979682 bytes / 21:58:19 に成長中。
- `fps_gpu_readback_diag_gate_2` run terminal 確認: remote 終端は old runner の file lock で `state=failed` / `detail=runner-error` になったが、run.log は 1,493,453 bytes @ 22:22:09 で保全済み。local copy: `scratch\relay_artifacts\fps_gpu_readback_diag_gate_2\run.log`。解析結果は `[gpu-raw-tap]=32`、`[gpu-authority]=32`（authority kind は `trxdir`）、`[gpu-readback]=0`、state-hash は `vblank=100..45100`。この観測範囲では guest GS readback は未见。runner-error 自体はその27修正で次 job 以降解消済み。
- `fps_gpu_readback_diag_gate_2` state compare: `python tools/analysis/r011_state_hash_compare.py scratch/relay_artifacts/fps_gpu_readback_diag_gate_2/run.log scratch/fps_full_rebase_gate_2.log scratch/fps_v3_minimal_ltoff_1_full.log` 実測は `DETERMINISTIC`、common vblank `100..23300`、first diff なし。GPU readback diagnostic env 自体はこの範囲では RAM/ctx/sched 分岐を作っていない。次 GPU design では readback total/cumulative counter と raw tap 区間分布を取って、診断 log cap で readback 0 が本当に 0 かどうかを分離する。
- cumulative diagnostic remote 投入: `scratch/vendor_fps` 側だけに low-volume summary を追加した。追加ログは `[gpu-raw-tap-summary]`（raw GIF tap total / packed / reglist / image / disabled）、`[gpu-authority-summary]`（trxdir / signal / finish / label）、`[gpu-readback-summary]`（csr / siglblid / extdata / extwrite）。remote job `fps_gpu_readback_cumulative_gate_3`、profile `fps-dev-noltcg-ninja-gpu-readback-diag`。detached submit stdout は sync 完了後に remote state building→running、build exit0 @ `23:43:57`、run starting profile `fps-dev-noltcg-ninja-gpu-readback-diag` timeout30分。remote `.status`: `state=running`, `slug=fps_gpu_readback_cumulative_gate_3`, `profile=fps-dev-noltcg-ninja-gpu-readback-diag`, `updated=2026-12-03T23:43:57.8371976+09:00`, `detail=run`, `buildExit=0`, `pid=7564`。local build milestone `fps_gpu_readback_cumulative_gate_3_build` は log 192 bytes @ `23:46:55`、末尾は `remote_build_completed_and_run_started`。remote run.log は `23:52:44` 時点で 11,146,440 bytes、`[gpu-raw-tap-summary]` / `[gpu-authority-summary]` 累積が観測開始済み。これは診断実測投入であり、GPU backend 採用判断ではない。
- cumulative terminal 解析（2026-12-04）: remote terminal は `runExit=124`、remote log 末尾は `run timeout after 30 minutes`。remote `run.log` 35,754,292 bytes @ 00:13:58 を `scratch/fps_gpu_readback_cumulative_gate_3.remote.run.log` へコピーして解析。perf samples 355 件、host_avg 11.27、last state vblank 45100。`[gpu-raw-tap-summary]` 125,421 行、最終 `total=32118528 packed=20754707 reglist=2341496 image=9022325 disabled=0`。`[gpu-authority-summary]` 282,575 行、最終 `total=9046016 trxdir=9046016 signal=0 finish=0 label=0`。`[gpu-readback-summary]` は 0 行。
- cumulative state compare: `python tools/analysis/r011_state_hash_compare.py scratch/fps_full_rebase_gate_2.log scratch/fps_gpu_readback_cumulative_gate_3.remote.run.log` は `DETERMINISTIC`、common vblank `100..23300`、first diff なし。`python tools/analysis/r011_state_hash_compare.py scratch/fps_v3_minimal_ltoff_1_full.log scratch/fps_gpu_readback_cumulative_gate_3.remote.run.log` も `DETERMINISTIC`、common vblank `100..26800`、first diff なし。
- cumulative FPS 判定: host_avg 11.27 は control `fps_full_rebase_gate_2` 11.38 / `fps_v3_minimal_ltoff_1` 11.25 と同等で、採用目安 `+25%` には到達しない。cumulative diagnostic は診断負荷として state を壊さず 45100 まで進行したが、速度改善はない。したがって readback detector 実装の追加効果ではなく、raw tap packet 種別分布と authority 制御封包 0 の解釈を次の判断材料にする。
- gate3 分布確定値: raw tap final `total=32,118,528`、`packed=20,754,707` (`64.62%`) / `reglist=2,341,496` (`7.29%`) / `image=9,022,325` (`28.09%`) / `disabled=0`。authority final tail `total=9,046,016`、全 complete summary で `signal=finish=label=0`。readback summary 0、CSR/SIGLBLID/EXTDATA/EXTWRITE read 0、`StoreImage` / `localToHost` / `l2h` log 0 件。
- gate3 窓比較: demo `9000..13700` は control `fps_full_rebase_gate_2` 11.35 / `fps_v3_minimal_ltoff_1` 11.38 に対し gate3 11.70 で `+3.08%` / `+2.81%`。common `100..23300` は control 11.38 / 11.43 に対し gate3 11.60。全窓で `+25%` 未達。
- 次設計: readback detector 単体の追加は不要。`docs/ai/decisions/2026-12-03-gpu-gs-feasibility-and-backend-switch.md` §その26 に従い、display-only GPU consumer candidate の診断として `rawBytesByFlg`、tag bucket、`storeImageCalls`、`localToHostProducedConsumedBytes`、TRXDIR value bucket を取る remote gate 設計へ進む。
- gate4 投入: `scratch/vendor_fps` 側のみ診断 counter を拡張。`[gpu-raw-tap-summary]` に `packedBytes` / `reglistBytes` / `imageBytes` / `disabledBytes`、`[gpu-authority-summary]` に `t0` / `t1` / `t2` / `tother` を追加。`gs_cpu_backend.cpp` に `[gpu-local-to-host-summary] produced= consumed= transfers= consumes=` を追加。remote slug `fps_gpu_readback_counter_gate_4`、profile `fps-dev-noltcg-ninja-gpu-readback-diag`、detached submit @ `2026-12-04 01:02`。remote `.status` は `buildExit=0`・`state=running`・pid `5620`。remote build.log は `[1/5] gs_frontend.cpp` / `[2/5] gs_cpu_backend.cpp` / `[3/5] ps2_runtime.lib` / `[4/5] ps2EntryRunner.exe` link 後 `build exit: 0 @01:02:41`、run starting。local build milestone `fps_gpu_readback_counter_gate_4_build` は `exit:0`・elapsed `3分51秒`・ack済み。
- gate4 途中観測 @ `2026-12-04 01:04`: remote log 4,462,464 bytes、`last_state_vblank=6000`、perf25、`host_avg=12.34` (まだ intro/common 前半のみ)。authority `total=663904`、`t0=660712` / `t1=0` / `t2=3159` / `tother=0`、signal/finish/label 0。raw bytes `packedBytes=122,865,792`、`reglistBytes=419,040`、`imageBytes=1,432,383,232`、`disabledBytes=0`。local-to-host summary はまだ 0 行、`t1=0` のため direction=1 local-to-host transfer は未観測。判定は demo/common 窓到達後に行う。
- gate4 terminal 完了: demo/common/perf samples 充足として agent remote `stop` 実行。後続 remote copied log 末尾は `run timeout after 30 minutes @01:32:42`、remote `.status` は `state=stopped @01:33:03`。local run watcher の後続 terminal 通知は `exit:1 elapsed0 @02:23:48`、`state=stopped buildExit=1 runExit=1`。これは agent stop 後の watcher 終端表示で、数値集計は copied log の最終 counter を使う。final log を `scratch/fps_gpu_readback_counter_gate_4.full.log` へ回収し、`last_state_vblank=45000`、state hashes450、perf354、overall host_avg10.97。
- gate4 final counter: raw tap `total=31,968,000`、`packed=20,658,373`、`reglist=2,328,236`、`image=8,981,391`、`disabled=0`。bytes `packed=1,735,956,704`、`reglist=294,771,200`、`image=22,440,373,952`。authority `total=9,005,280`、`t0=8,981,058`、`t1=0`、`t2=24,222`、`signal=finish=label=0`。readback summary 0、local-to-host summary 0。
- gate4 state compare: `fps_full_rebase_gate_2` と common `100..23300` で `DETERMINISTIC`、first diff なし。`fps_v3_minimal_ltoff_1` と common `100..26800` でも `DETERMINISTIC`。
- gate4 perf 判定: demo `9000..13700` host_avg11.18、battle `13000..25300` 11.76、common `100..23300` 11.26。fixed control に対して速化ではなく、診断 counter は state 中立だが速度中立。readback/local-to-host risk はこの区間でさらに低い側。
- gate4 窓分布 summary: `docs/ai/tmp/gpu_counter_gate4_window_summary.txt` を生成。raw byte 総量は full で `packed=1,733,954,928`、`reglist=294,265,312`、`image=22,415,174,592`。authority `trxdir=8,995,328`、`t0=8,971,122`、`t2=24,206`、read/l2h 0。次 candidate 範囲は `image` byte 総量中心の display-only tee、`reglist/packed` は CPU authority 維持分離として decision §その27 に追記。
- GPU authoritative backend 判断表: decision §その28 に A CPU control / B image path display-only tee / C packed-reglist tee / D TRXDIR authority / E readback adapter / F full GPU backend の表を作成。次 candidate 推奨は `image` path だけ display-only tee し state・visual・host_avg +25% を測る最小実験。
- その26 ユーザー判断確定: 候補 B を承認。CPU authority 維持・`IMAGE` packet display-only tee の remote gate 設計を固定し、実装を `.114` FPS 線で主線単点サイクルと並行して進める。採用ラインは fixed control 比 host_avg `+25%`、visual / state DETERMINISTIC 必須。`+10%` 未満なら候補 A へ戻し GS 派生案は打ち切る。詳細: `docs/ai/decisions/2026-12-04-its26-approved-next-work-order.md`。
- 候補 B 実装開始（scratch FPS 線のみ）: `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` に `PS2X_GPU_DISPLAY_IMAGE_TEE` wrapper を追加。authority backend へ透過しつつ `UploadImage` を tee consumer へ複製し、`[gpu-display-tee-summary]` を log。既定の tee limit は env 未指定時 `100000000` bytes。設計: `docs/ai/decisions/2026-12-04-fps-gpu-display-image-tee-design.md`。
- remote profiles backup 作成: `\\192.168.2.114\Build\relay\profiles.json.bak-20261204-gpu-display-tee`。新 profile `fps-dev-noltcg-ninja-display-tee-control` / `fps-dev-noltcg-ninja-display-tee-1` を追加し、JSON validate 済み。control remote `fps_gpu_display_image_tee_5_control` は remote build で `WriteVram` override 型不一致（base は `uint32_t value`）により `buildExit=1` で即失敗。候補B wrapper の `WriteVram` を base 型へ修正後、control2 `fps_gpu_display_image_tee_5_control2` を detached submit。build milestone `fps_gpu_display_image_tee_5_control2_build` `exit:0`、run started。control2 terminal `exit:0`: remote run.log local copy `scratch/relay_artifacts/fps_gpu_display_image_tee_5_control2/run.log` `1,016,699` bytes @ `08:32:14`、`reason=target-vblank vblank=13700 elapsed_s=517.502`、terminal `PC=0x297d98`、heap `allocFailCount=0`、`frame.png` 保存済み。candidate remote `fps_gpu_display_image_tee_5_candidate` を detached submit 済み（detached pid `16756`）。candidate insurance wakeup 30分。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
