# 114 remoteはFPS調査用、localはクラッシュ調査用の並行マッピング

**Date**: 2026-11-30
**Status**: Accepted
**Refines**: `docs/ai/decisions/2026-11-30-parallel-crash-fps-relay.md` and `docs/ai/decisions/2026-11-30-fps-source-separation-external-review-v3.md`
**Supersedes**: `docs/ai/decisions/2026-11-30-crash-and-fps-parallel-operation.md`

## Decision
ユーザー確認: `192.168.2.114` remote側はビルドに時間のかかるFPS調査用、ローカル側はクラッシュ調査用の並行実行に使う。

## Execution Mapping
- local side:
  - 目的: crash / R004 dispatch candidate loop。
  - source: `scratch/vendor/PS2Recomp`。GS診断/本命GS変更は入れない。
  - build: fast local build。
  - runner: local `ps2EntryRunner.exe` はクラッシュ調査 runnerとして起動する。
  - 例: `diag109_fast_24d210_build` / `diag109_fast_24d210_run`。
- remote 114 side:
  - 目的: FPS investigation。長時間 release/PDB buildを remoteで進める。
  - baseline: 現在の dispatch candidate chainを反映した `scratch/vendor` buildでも、remote側の主用途はFPS baselineとして扱う。
  - GS Step2 remote評価: local FPS variantのvisual/state確認後、`scratch/vendor_fps` を remoteへ分離同期して比較する。
  - remote job evidenceは remote profile内 Before/After のみで、local fast buildと直接比較しない。

## Correction For Current Work
- `diag109_fast_24d210_run` は localクラッシュ調査 runnerである。
- `relay_run_fps_diag105` は remote側でビルド中だが、remoteの主用途はFPS baselineとして扱う。dispatch candidateの primary進行は local `diag109` 側で行う。
- remote FPS Step2評価は `scratch/vendor_fps` を remoteへ送って行う。現行 remote `fps-pdb` profileは `scratch/vendor` を送るため、GS Step2 remote評価には新しい remote sync target / profile追加または既存profile分離が必要。
