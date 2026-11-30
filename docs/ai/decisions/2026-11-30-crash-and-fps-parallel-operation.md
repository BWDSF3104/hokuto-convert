# クラッシュ調査とFPS調査の並行運用

**Date**: 2026-11-30
**Status**: Superseded
**Superseded by**: `docs/ai/decisions/2026-11-30-parallel-crash-fps-relay.md` and refined by `docs/ai/decisions/2026-11-30-remote-114-fps-local-crash-parallel-mapping.md`

## Decision
クラッシュ調査(R004 dispatch candidate loop)と FPS調査(GS raster/`gs_cpu_backend`)は、常に並行で進める。片方の完了待ちだけで他方を停止しない。

## Boundary
- crash side: `scratch/vendor/PS2Recomp` の dispatch candidate applyのみ。GS診断/本命GS変更は混入させない。
- FPS side: `scratch/vendor_fps/PS2Recomp` の GS診断・本命GS変更のみ。dispatch candidate applyは同一chainを反映してよいが、GS変更を crash sideへ戻さない。
- local runnerは同時に1つまで。local buildは runner実行中だけ禁止。FPS buildとdispatch buildの並行は許可する。
- local runner実行中は local buildを開始しない。local FPS runとlocal dispatch runは同時起動しない。
- remote build/runは local build/runと独立に継続できる。remote dispatch trackがrunningなら、remote syncで local worktreeを上書きしない。

## Operating Rule
- FPS build/run中に crash sideの local dispatch buildまたは remote dispatch jobを進める。
- dispatch build/run中に FPS sideの build、evidence解析、visual correctness検査、remote FPS分離準備を進める。
- evidence解析(harvest/evidence/state compare/perf report)は local runner実行中にも行える。
- runner起動が必要なら、FPS runとdispatch runは逐次起動し、待機中はbuild・解析・docs更新を並行で進める。
