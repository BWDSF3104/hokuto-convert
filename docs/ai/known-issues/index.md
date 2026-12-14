# known-issues 索引と運用ルール

最終更新: 2026-12-14

## 運用ルール

- 未解決の既知問題は `docs/ai/known-issues/` にのみ置く。`AGENTS.md` へ個別 KI 索引を追記しない。
- KI の新規作成・状態変更・解決は `AGENTS.md` の編集理由にしない。KI が増減しても `AGENTS.md` を触らない。
- KI を Resolved にするときは、同じ作業で `docs/ai/known-issues/archive/` へ移動する。
- KI の技術的根拠は `docs/ai/reference/` と `docs/ai/decisions/` に置く。KI ファイルは状態記録として扱う。
- 新規採番時は当日分の既存番号と重複しないことを確認する。既存 KI を統合する場合は残すファイルに観測記録を統合し、削除側は git 履歴へ残す。

## 現役 KI（34 件）

- `KI-20261126-02-ps2recomp-determinism-gaps.md`
- `KI-20261126-04-hokuto-asset-filenames-missing.md`
- `KI-20261126-06-ps2recomp-output-worker-queue-error.md`
- `KI-20261126-09-missing-function-report-cap-hides-callback-sentinel-volume.md`
- `KI-20261126-10-syscall-v1-unresolved-values.md`
- `KI-20261126-11-osdsrc-payload-copy-base-j-target.md`
- `KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md`
- `KI-20261127-15-guest-dlmalloc-replaced-by-host-stubs.md`
- `KI-20261127-16-r004-run65-stack-overflow.md`
- `KI-20261128-17-r004-title-low-fps-input-unconfirmed.md`
- `KI-20261201-18-fps-remote-pure-unset-runner-exit-1.md`
- `KI-20261202-19-background-build-heavy-exit0-misreport.md`
- `KI-20261202-20-remote-ninja-c1002-unity-batch32.md`
- `KI-20261203-19-runner-start-before-link-completion-crash.md`
- `KI-20261203-22-fps-pure-speed-off-log-ram-divergence.md`
- `KI-20261203-23-background-process-start-detached-launch.md`
- `KI-20261203-24-remote-run-log-file-lock.md`
- `KI-20261203-remote-runner-runlog-file-lock.md`
- `KI-20261204-25-jumpin-1e1a70-regression.md`
- `KI-20261204-27-main-lowlog-diag-env-presence.md`
- `KI-20261204-28-input-sdl2-2-32-4-trigger-button-enum.md`
- `KI-20261205-29-input-stage0-profile-missing-elf-arg.md`
- `KI-20261205-30-r011-state-parts-log-truncated-by-dump-phase.md`
- `KI-20261205-31-gpu-dump-target-black-while-cpu-frame-nonblack.md`
- `KI-20261205-32-rpc-fixed-pools-overlap-game-arena.md`
- `KI-20261206-33-background-build-status-file-missing.md`
- `KI-20261207-34-agents-pointer-check-false-positive-artifact-mentions.md`
- `KI-20261207-35-launcher-window-title-truncated-to-first-char.md`
- `KI-20261208-38-gs-backpressure-targeted-freeze-artificial-queue-limit.md`
- `KI-20261209-41-ggpo-session-solo-rc6-not-synchronized.md`
- `KI-20261209-42-delta-marking-gap-boot-window.md`
- `KI-20261211-43-runner-boot-user-object-burst-1158.md`
- `KI-20261212-44-state-hash-instrumentation-boot-crawl.md`
- `KI-20261214-45-ee-scheduler-equal-priority-timeslice-441.md`

## アーカイブ済み（16 件）

- `archive/KI-20261126-01-spec-reference-urls-unusable.md`
- `archive/KI-20261126-03-release-date-source-conflict.md`
- `archive/KI-20261126-05-ps2recomp-tests-msvc-build-failure.md`
- `archive/KI-20261126-07-ps2entryrunner-boot-reaches-tick-130.md`
- `archive/KI-20261126-08-ps2entryrunner-return-target-zero.md`
- `archive/KI-20261126-13-ps2entryrunner-chain-walk-hang.md`
- `archive/KI-20261126-14-port-heap-limit-0x1f00000-below-game-demand.md`
- `archive/KI-20261202-21-114-smb-credential-broken-submit-stall.md`
- `archive/KI-20261203-20-vs-tree-build-wrong-exe-in-jumpin-cycle.md`
- `archive/KI-20261203-21-r011-compare-basename-collision.md`
- `archive/KI-20261204-26-gpu-candidate-stage2-remote-runner-error.md`
- `archive/KI-20261204-28-main-rpc-target-diag-cap-saturation.md`
- `archive/KI-20261208-36-r013-stall-detector-transient-pause-false-positive.md`
- `archive/KI-20261208-37-stall-dump-gs-read-hang-deadlk-exception.md`
- `archive/KI-20261209-39-snapshot-script-deletes-git-preserved-pipeline-scripts.md`
- `archive/KI-20261209-40-ggpo-synctest-frame-198-desync-mc-host-state-unsaved.md`

## 統合・降格の記録

- `KI-20261203-19-run-start-accessviolation-after-1fb510-apply.md` と `KI-20261203-19-runner-start-before-link-completion-crash.md` は同一事象のため前者を削除し、後者へ統合した。
- `KI-20261203-21-r011-compare-basename-collision.md` は独立 KI をやめ、注意書きを `tools/analysis/r011_state_hash_compare.py` の docstring へ移してアーカイブした。
- `KI-20261126-01`, `KI-20261126-03`, `KI-20261202-21` は実態確認後に Resolved としてアーカイブした。
- 2026-12-14: index の stale 部分を修復 — `KI-20261208-36` と `KI-20261209-40` は既に `archive/` 配下だったのに現役欄へ残っていたためアーカイブ欄へ移動。`KI-20261209-42` / `KI-20261211-43` / `KI-20261212-44` が現役欄へ欠落していたため補記。`KI-20261214-45` を新設（EE 正確性の別件: upstream #441 / PR #473・user 決定 2026-12-14 で mainline stall 調査から除外）。