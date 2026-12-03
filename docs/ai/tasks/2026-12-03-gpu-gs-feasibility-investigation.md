# GPU GS導入可否調査（設計のみ）

**Status**: 進行中
**Date**: 2026-12-03
**Next Action**: GPU GS設計案をdecisionへ記録済み。次はreadback dynamic detector設計と.104/.114 net cycle測定表を詰める（実装はしない）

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

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
