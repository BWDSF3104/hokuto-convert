# FPS改善調査は EXTERNAL_REVIEW v3 と分離ソースで実施

**作成日**: 2026-11-30
**Instruction source**: ユーザー指示「fps側はEXTERNAL_REVIEW側と合わせて実施」「また確実にソース分離してクラッシュ調査側に影響のないようにすること」
**Supersedes**: 一時的に main dispatch tree 側 `scratch/vendor/PS2Recomp` へ GS診断/本命GS変更を入れる可能性を含む `docs/ai/reference/ps2-performance-baseline.md` §28 の記述

## 方針

- FPS改善調査は external review `I:\マイドライブ\kilo\external_review\hokuto-convert-fps-fix-gs-cpu-backend-v3.md` の Step1・Step2・Step3 をまとめて `scratch/vendor_fps/PS2Recomp` 側で実施する。
- クラッシュ調査・R004 dispatch candidate loop 側は `scratch/vendor/PS2Recomp` を使い、GS CPU backend の診断カウンタや本命GS変更を混入させない。
- main dispatch tree の GS 変更禁止:
  - `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_cpu_backend.cpp` は dispatch candidate apply のために変更して良い GS 実装ではない。
  - GS Step1/Step2 は `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/gs/gs_cpu_backend.cpp` だけへ入れる。
- remote `fps-pdb` にも later で分離を反映する。反映前に remote job が `scratch/vendor` snapshot で実行中の場合は、remote source を同期・上書きしない。

## FPS variant 実装内容

1. Step1: `alone_reasons` と `z_modes` counters を FPS variant のみへ追加。
2. Step2: `GSCpuBackend::QueuePrimitive` を primitive bounds / ZTE・ZTST・ZMSK 状態に基づく page span 分離へ置換。
3. Step3: FPS variant build は external review の logging control 方針に従い、`PS2X_ENABLE_AGRESSIVE_LOGS=OFF` で configure/build する。
   - `PS2X_GS_STATS` / `PS2X_PERF_LOG` は実行時に未設定か `=1` を明示分離する。
   - 本命GS変更の効果を見る初期 run では `PS2X_GS_STATS=1` と `PS2X_PERF_LOG=1` を使い、pure speed 比較では unset を行う。

## 分離 build/run

- FPS source: `scratch/vendor_fps/PS2Recomp`
- FPS build dir: `scratch/build/PS2Recomp_fps`
- dispatch source: `scratch/vendor/PS2Recomp`
- dispatch build dir: `scratch/build/PS2Recomp`

## 検証順序

1. `diag_fps_step2_off_build` で aggressive logs OFF かつ Step2適用の local FPS variant を作る。
2. 同一 env の `diag108` と比較し、`demo 9000-13600` の host_avg、alone、alone_reasons、z_modes、flush理由、state hash、black_framesを測る。
3. 表示崩れ・VRAM alias・決定論への悪影響がなければ、remote側へ `scratch/vendor_fps` を同期する separate profile を作成し、remote `fps-pdb` 系統とは別に remote FPS variantを走らせる。
4. 悪影響があれば FPS variant に留め、main dispatch treeへ反映しない。
