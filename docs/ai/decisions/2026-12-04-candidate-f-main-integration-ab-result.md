# 候補 F main 統合 A/B 結果記録（2026-12-04）

**Date**: 2026-12-04
**Status**: 結果記録済み・採否判断待ち（main 本体統合・commit は未実施）

**Related**:
- `docs/ai/decisions/2026-12-04-candidate-f-main-integration-ab-plan.md`
- `docs/ai/tasks/2026-12-04-gpu-gs-authoritative-backend-candidate-f.md`

## 比較対象

- control: `fps-main-f-integration-control-run-only-12430`, artifact `scratch\build\PS2Recomp_main_f_cpu\ps2xRuntime\ps2EntryRunner.exe`
- candidate: `fps-main-f-integration-candidate-run-only-12430`, artifact `scratch\build\PS2Recomp_main_f_gpu\ps2xRuntime\ps2EntryRunner.exe`
- 両者は同一 main dispatch tree 実験コピー `scratch\vendor_main_f\PS2Recomp` から backend env だけで切り替えた。

## Remote job / artifact

- control run: `fps_main_f_integration_control_run_1`, remote `.status` `state=done`, `runExit=0`, `exit=0`, `buildExit=0`, updated `2026-12-04T17:04:38.4141885+09:00`
- candidate run: `fps_main_f_integration_candidate_run_1`, remote `.status` `state=done`, `runExit=0`, `exit=0`, `buildExit=0`, updated `2026-12-04T17:05:54.1959291+09:00`
- remote dumps:
  - `\\192.168.2.114\Build\HokutoConvert\scratch\r026_main_f_integration_control_12430`
  - `\\192.168.2.114\Build\HokutoConvert\scratch\r026_main_f_integration_candidate_12430`
- local copied logs:
  - `scratch\fps_main_f_integration_control_run_1.log`
  - `scratch\fps_main_f_integration_candidate_run_1.log`

## State compare

- command:
  - `python tools/analysis/r011_state_hash_compare.py scratch\fps_main_f_integration_control_run_1.log scratch\fps_main_f_integration_candidate_run_1.log`
- saved output: `scratch\ab_main_f_integration_state_compare.txt`
- result: `verdict=DETERMINISTIC`, `common_vblanks=124`, vblank range `100..12400`, `fields_first_diff={}`
- identical fields: `ctx`, `eeCycle`, `heapEnd`, `parts_alarm`, `parts_cop0`, `parts_cop1`, `parts_cop2`, `parts_cpu`, `parts_deadline`, `parts_delay`, `parts_gpr128`, `parts_heapend`, `parts_pending`, `parts_ram`, `parts_ready`, `parts_sched`, `parts_vu0`, `ram`, `sched`

## Terminal meta

| 項目 | control | candidate |
|---|---:|---:|
| reason | `target-vblank` | `target-vblank` |
| vblank | `12430` | `12430` |
| host_tick | `4859` | `1779` |
| loop_tick | `4860` | `1780` |
| elapsed_s | `608.757` | `29.6368` |
| pc / ra | `0x28a1b4` / `0x28a1b4` | `0x29d7e8` / `0x29d7e8` |
| dma / gif | `6324` / `6324` | `6324` / `6324` |
| gs_write / vif_write | `0` / `0` | `0` / `0` |
| frame | `1`, `640x512` | `0`, `0x0` |
| frame.png bytes | `329790` | `2328` |

## 速度

- candidate host_tick/sec: `1779 / 29.6368 = 60.026724`
- control host_tick/sec: `4859 / 608.757 = 7.981838`
- candidate / control host_tick/sec ratio: `7.520413`
- elapsed speedup: `608.757 / 29.6368 = 20.540578`

## Visual / readback evidence

- control `frame.png` は `329790` bytes で CPU host frame snapshot が生成され、visual evidence あり。
- candidate `frame.png` は `2328` bytes で黒扱い。candidate meta は `frame=0` で、CPU host frame snapshot は出ていない。
- candidate の `[r013:pcsx2-snapshot] ok=1 path=scratch\r026_main_f_integration_candidate_12430\frame.png` は観測済みだが、生成画像が黒扱いである。
- 両 log に `[gpu-readback-summary]` / `[gpu-local-to-host-summary]` は 0 件。
- `[gpu-authority-summary]` の signal/finish/label/tother は両 run で `0`。
  - control 直近: `total=2197952`, `t0=2191627`, `t2=6325`
  - candidate 直近: `total=2197504`, `t0=2191181`, `t2=6323`
- candidate final logs で PCSX2 adapter close は `adapter_shutdown_join_done` / `close_caller_done` / `pcsx2gs_namespace_shutdown_done` まで完了し、`run exit: 0`。

## 判断材料

- 合格寄り: state compare `DETERMINISTIC`, clean exit, candidate host_tick/sec 約 `60.03`, control 比で約 `7.52` 倍。
- 不合格寄り / 保留: candidate final visual frame が黒扱い・meta `frame=0`。main gate 要求の visual 維持が確認できていない。
- readback risk の直接証拠は `[gpu-readback-summary]` / `[gpu-local-to-host-summary]` 未出力で非検出。authority の signal/finish/label/tother も `0`。
- したがって候補 F main 統合は clean pass として採用しない。ユーザー判断待ちの材料として記録する。

## 次の行動

- 採用するなら、visual 維持を別の確認で担保する必要がある。
- 不採用なら backend hook 単位で revert 候補を列挙するが、main 本体へはまだ反映しない。
- 診断コード・run 投入を追加するなら、ユーザー判断後に単点案として実施する。
