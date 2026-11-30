# FPS調査成果をクラッシュ調査側へ反映する際の非支障ゲート

**Date**: 2026-11-30
**Instruction source**: ユーザー指示「fps調査側の成果をクラッシュ調査側に反映する場合、クラッシュ調査の解析に支障が出るものはまだ実施しないでください。その場合は保留バックログとして記録だけ」
**Status**: Accepted
**Supersedes in part**: `docs/ai/decisions/2026-11-30-candidate-runner-fast-env-and-fps-priority.md`

## Decision
FPS調査側で出た速度改善候補を、クラッシュ調査側へ直接反映しない。クラッシュ調査の解析に支障が出る可能性があるものは実施せず、保留バックログとして記録だけ行う。

## Gate
クラッシュ側へ反映してよいのは、次の条件を満たすものだけ:
- dispatch candidate harvestに必要なログを壊さない。
- scheduler missing targetの特定を妨げない。
- heap / record manager / callback stack の異常検知を維持する。
- state compareやcandidate auditの解釈を混濁させない。
- GS/VRAM/visual correctnessの未検証リスクをクラッシュ側へ持ち込まない。

## Current Application
- `GS Step2 bounds-based batching` は FPS側で速度改善が出たが、local state compareで `NON_DETERMINISTIC` を検出済み。visual/VRAM/state safety gate未確認のため main dispatch treeへ反映しない。保留バックログへ記録する。
- `PS2X_PERF_LOG` / `PS2X_GS_STATS` を外す fast candidate runnerは、クラッシュ解析に必要な scheduler targetとheap診断を保持する限り反映可。heap診断を外す変更は保留。
