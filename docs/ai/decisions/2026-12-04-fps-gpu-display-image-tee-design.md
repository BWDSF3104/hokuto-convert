# その26FPS 候補 B `image path display-only tee` 実装・remote gate 設計

**Date**: 2026-12-04  
**Status**: 実装中  
**Related**:
- `docs/ai/decisions/2026-12-04-its26-approved-next-work-order.md`
- `docs/ai/decisions/2026-12-03-gpu-gs-feasibility-and-backend-switch.md` §その27 §その28
- `docs/ai/tasks/2026-12-03-gpu-gs-feasibility-investigation.md`

## 目的

判断表その28の候補 B を remote gate で検証する。候補 B は「CPU frontend の authority を維持したまま、`IMAGE` path を display-only consumer へ tee する」最小実験である。

候補 B が採用となるのは、固定 control に対し以下を同時に満たしたときだけ:
- `[r011:state-hash]` が DETERMINISTIC
- visual gate 通過
- fixed control 比 `host_avg +25%` 以上

`host_avg +10%` 未満なら候補 A（CPU authoritative 維持）へ戻し、GS 派生案は打ち切る。

## 実装範囲（scratch FPS 線のみ）

変更先は `scratch/vendor_fps` のみ。main scratch `scratch/vendor` には入れない。

env:
- `PS2X_GPU_DISPLAY_IMAGE_TEE=1`: candidate B tee backend を有効化。既定 off。
- `PS2X_GPU_DISPLAY_IMAGE_TEE_LIMIT=<n>`: tee 処理上限（診断安全用。既定 unlimited）。

実装方針（安全側ゲート）:
1. 権威 backend は現行 `GSCpuBackend` のまま。
2. wrapper backend を `GS` に導入し、権威 backend へほぼ全命令を透過する。
3. `UploadImage()` だけ権威 backend と tee backend の両方へ送る。
4. tee backend は host display 用途の consumer として image bytes を消費する。この安全側ゲートでは `Present()` は権威 backend を使い、visual を control と同じに保つ。
5. readback / local-to-host が非 0 になった場合は authority を tee へ移さない。CSR / SIGLBLID / EXT read、`StoreImage`、local-to-host consumed/produced の非 0 が出たら candidate B は不採用候補として記録する。

この安全側ゲートの目的:
- state compare を壊さないこと。
- visual を control から変えないこと。
- image tee が host_avg に与える負荷を測ること。
- tee consumer が byte 量・packet 数を安全に追跡できることを確認すること。

## Remote gate 計画

Remote host: `.114`  
Build tree: `scratch/build/PS2Recomp_fps_dev_noltcg_ninja`（LTO OFF / ninja）  
Sync: `-SyncVendorFps`

Control:
- slug: `fps_gpu_display_image_tee_5_control`
- profile: `fps-dev-noltcg-ninja-display-tee-control`
- env: 正典 FPS env + `PS2X_R013_TARGET_VBLANK=13700` + dump dir
- purpose: 固定 control host_avg, state, frame

Candidate:
- slug: `fps_gpu_display_image_tee_5_candidate`
- profile: `fps-dev-noltcg-ninja-display-tee-1`
- env: control env + `PS2X_GPU_DISPLAY_IMAGE_TEE=1`
- purpose: state / visual / host_avg / tee consumed bytes 測定

Perf 窓:
- `demo:9000-13700`
- `common:100-23300`
- 可能なら full `100-13700`

必須ログ:
- `[gpu-display-tee-summary] consumedBytes= consumedPackets= skippedLimit= limitExceeded=`
- existing `[gpu-raw-tap-summary]`, `[gpu-authority-summary]`, `[gpu-local-to-host-summary]`
- `[r011:state-hash]`
- `[perf]` host_avg windows
- R013 target dump: `meta.txt`, `frame.png`, `rdram.bin`, `gs_registers.txt`, `scheduler.txt`, `tick_ring.txt`

## 判定

1. state compare:
   - control candidate common `100..13700` DETERMINISTIC 必須。
2. visual:
   - target vblank `13700` の `frame.png` を control/candidate で比較。重大な破損・意図しない黒転落なら不採用。
3. speed:
   - candidate host_avg が control 比 `+25%` 以上なら候補 B の次段階（display consumer 拡大）へ進む。
   - `+10%` 未満なら候補 A へ戻し、GS 派生案を打ち切る。
   - `+10%` 以上 `+25%` 未満は「tee 自体は中立/小改善」のみ記録し、拡大判断は保留。
4. readback:
   - local-to-host produced/consumed、CSR/SIGLBLID/EXT read、StoreImage が非 0 なら readback adapter または CPU fallback が必須。候補 B 単独採用は保留。
