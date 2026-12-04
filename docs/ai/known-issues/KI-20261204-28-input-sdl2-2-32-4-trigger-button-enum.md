# KI-20261204-28: 入力線 remote build が SDL2 2.32.4 の trigger button enum で失敗した

**Status**: Open
**Date**: 2026-12-04
**Related task**: `docs/ai/tasks/2026-12-04-input-line-controller-114.md`

## 症状

- `fps_input_stage0_baseline_1` / `fps_input_stage0_scenario_1` が remote build 失敗した。
- remote `.status` は両方 `state=failed`, `exit=1`, `detail=build-failed`。
- local mirror log は terminal 1 行のみ:
  - `remote_run_terminal ... state=failed buildExit=1 runExit=1 exit=1`

## 原因

- `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_hid_pad_backend.cpp` が SDL2 の controller button として次を使っていた:
  - `SDL_CONTROLLER_BUTTON_LEFTTRIGGER`
  - `SDL_CONTROLLER_BUTTON_RIGHTTRIGGER`
- `.114` remote build log の SDL2 configure 情報では SDL2 は `release-2.32.4`。
- その SDL2 build では `SDL_joystick.c` 該当箇所が C2065:
  - `'SDL_CONTROLLER_BUTTON_LEFTTRIGGER': 定義されていない識別子です。`
  - `'SDL_CONTROLLER_BUTTON_RIGHTTRIGGER': 定義されていない識別子です。`
- SDL2 standard game controller mapping では L2 / R2 は button enum ではなく axis enum として扱う:
  - `SDL_CONTROLLER_AXIS_TRIGGERLEFT`
  - `SDL_CONTROLLER_AXIS_TRIGGERRIGHT`

## 対処

- `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_hid_pad_backend.cpp` の L2 / R2 変換を axis enum 基準へ修正した。
- 初回修正 `fps_input_stage0_baseline_2` では axis enum を既存の button 用 `press()` lambda へ渡したため C2664 になった。
- 追加で `pressAxis()` lambda を作り、`SDL_CONTROLLER_AXIS_TRIGGERLEFT` / `SDL_CONTROLLER_AXIS_TRIGGERRIGHT` を 8000 超で press 扱いに修正した。
- 修正後の remote 再投入は `fps_input_stage0_baseline_3`。
- main 線 `scratch/vendor/PS2Recomp` には触れていない。

## Open point

- `fps_input_stage0_baseline_3` の remote build 成功は未確認。
- Stage0 synthetic input consumer 確認は未完了。
