# クラッシュ調査側とFPS改善調査側の自律並行進行方針

**Date**: 2026-11-30
**Status**: 有効
**Instruction source**: ユーザー指示「クラッシュ調査側とfps改善調査側でそのまま自律的に並行で進めてください。」

## 決定

クラッシュ調査側と FPS 改善調査側は、以下の分離で自律並行して進める。

- クラッシュ調査側:
  - local fast candidate loop を主軸にする。
  - 1 サイクルは `run -> harvest -> state compare -> candidate apply -> audit -> fast build -> boot probes -> next run`。
  - runner は 1 本だけ local で動かす。
  - PDB / WinDbg / MAP 系のクラッシュ解析は remote PDB build 完成後に行う。
  - local で runner 実行中に full PDB build や runner 増殖は行わない。

- FPS 改善調査側:
  - remote `.114` 側の `fps-pdb` 長時間ビルドを主軸にする。
  - local 側は同期、status poll、remote `build.log` 追跡、成果物 metadata 確認だけを行う。
  - remote build 完了後は artifact を local `scratch/build/PS2Recomp_release_pdb` へ戻し、低コスト perf/GS 窓解析または PDB crash 解析へ使う。
  - GS backend / DMA / VIF / scheduler / thread 変更などの重い source/build 実験は、この方針で remote build と隔離 run まで許可する。本流への恒久統合は別ゲートで判断する。

## 並行運用の安全境界

- local:
  - `ps2EntryRunner` は同時 1 本。
  - candidate fast build は runner 実行中ではなく、runner 完了後または runner 起動前に実行する。
  - local full PDB build は runner 実行中は避ける。
- remote:
  - `.114` 側 job-runner は gate で直列化するため、remote build を複数同時走らせない。
  - local CPU の軽い解析・remote 監視は runner と同時に行える。
  - remote build は local CPU をほぼ消費しない。

## 現段階での実行経路

1. local candidate loop を diag91 以降へ進める。
2. `relay_e2e_fps` 完了後に remote `ps2EntryRunner.exe` を local へ戻し、artifact metadata と remote exit を確認する。
3. remote PDB artifact が戻ったら、必要なら local で boot probe / state hash / WinDbg 準備へ使う。
4. 最新の candidate を反映した次の remote PDB build は、前回の remote build 完了後に queue する。
