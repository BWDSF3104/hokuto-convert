# KI-20261205-29: 入力 Stage0 profile が guest ELF argv を渡さず runner run が失敗した

**Status**: Open
**Date**: 2026-12-05
**Related task**: `docs/ai/tasks/2026-12-04-input-line-controller-114.md`

## 症状

- `fps_input_stage0_baseline_3` は remote build 成功後、run が `runExit=1` で終了した。
- remote `.114` run log 末尾:
  - `Unable to determine executable path. Pass the guest ELF as argv[1] or define PS2X_DEFAULT_BOOT_ELF.`

## 原因

- remote profiles `fps-dev-noltcg-ninja-input-stage0-baseline` / `fps-dev-noltcg-ninja-input-stage0-scenario` の `runCommand` が `ps2EntryRunner.exe` を argv 付きで起動していなかった。
- main FPS run profile では `... ps2EntryRunner.exe scratch\extracted\SLPM_666.60` の形式を使っているが、新規入力 Stage0 profile では guest ELF 引数が抜けていた。

## 対処

- remote profile backup: `\\192.168.2.114\Build\relay\profiles.json.bak-20261205-input-stage0-run-elf`
- 両 input Stage0 profile の `runCommand` 末尾を次へ修正:
  - `"scratch\build\PS2Recomp_fps_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe" "scratch\extracted\SLPM_666.60"`
- scenario profile の broken `set PS2X_R013_DUMP_DIR=set PS2X_INPUT_SCENARIO=...` も正しい scenario env / dump dir 列へ置き換えた。

## Open point

- `fps_input_stage0_baseline_4` の run 完了と Stage0 log / dump 取得は未確認。
- `[padread]` と `[input-diag:pad2_read]` による guest consumer 確認は未完了。
