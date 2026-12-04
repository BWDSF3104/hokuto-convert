# 再起動後の状況整理と作業再開

**Status**: 進行中
**Date**: 2026-12-05
**Next Action**: 再起動後の記録を作成し、current-task.tsv の next_action 通りに input Stage0 build-failed 原因特定と再投入後の確認を継続する。

## 意図 / 背景

- VS Code / Kilo 再起動を挟んだため、再起動前の作業状態を docs に残し、`current-task.tsv` の `next_action` と実行中の remote job 実態を突き合わせる。
- 本 task 自体は実装タスクではなく、再起動後の状態確認と resume 用の記録 task として扱う。
- 記録後、入力線では `.114` Stage 0 の remote build-failed 原因特定と再投入後の完了確認、main 線では通信処理本体の完了条件解析を継続する。

## 調査結果 / 変更内容

### 再起動前の main 線

- `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md` は `進行中（通信処理本体の完了条件解析）`。
- 完了済み:
  - main RPC target / semaphore 診断結果を docs へ記録。
  - 初期静的解析で `sub_00123790_0x123790` が RPC 完了待ちではなく cleanup / memory-table lock teardown 側と判断。
  - request table base `0x364A70`, stride `0x7C`, pump `sub_0029D7D0_0x29d7d0`, handler 例 `sub_0027F5D0_0x27f5d0`, thread2 wait 復帰後の `sub_00298890_0x298890` / `sub_002988D0_0x2988d0` 系統を次の解析対象として特定。
  - commits `22ce7d9` / push 済み。
- 未完了:
  - request table status `0x11` から pump 側の完了 status 遷移への解析。
  - `sub_002988D0_0x2988d0` の反復 RPC target が final wall 原因か、完了条件を充たす機構かは未確定。
  - run / diag 変更は単点変更案としてユーザー判断待ち。

### 再起動前の .114 入力 Stage 0

- 実装済み:
  - `scratch/vendor_fps/PS2Recomp` 限定で SDL GameController host backend、scenario provider、`[padread]`、`[input-diag:pad2_read]` を追加。
  - remote profiles `fps-dev-noltcg-ninja-input-stage0-baseline` / `fps-dev-noltcg-ninja-input-stage0-scenario` 追加。
  - `.104` 実機コントローラテスト手順作成。
  - commit `c9df251` / push 済み。
- remote Stage 0 初期 2 件:
  - `fps_input_stage0_baseline_1`: `state=failed`, `exit=1`, `detail=build-failed`, `buildExit=1`, `runExit=1`。
  - `fps_input_stage0_scenario_1`: `state=failed`, `exit=1`, `detail=build-failed`, `buildExit=1`, `runExit=1`。
  - 失敗原因の見立て: `ps2_hid_pad_backend.cpp` が SDL2 2.32.4 の controller button enum として存在しない `SDL_CONTROLLER_BUTTON_LEFTTRIGGER` / `SDL_CONTROLLER_BUTTON_RIGHTTRIGGER` を使っていた。SDL2 standard mapping では L2 / R2 は `SDL_CONTROLLER_AXIS_TRIGGERLEFT` / `SDL_CONTROLLER_AXIS_TRIGGERRIGHT`。
  - known issue: `docs/ai/known-issues/KI-20261204-28-input-sdl2-2-32-4-trigger-button-enum.md`。
- 初回修正後の追試:
  - `fps_input_stage0_baseline_2` は axis enum を既存の button 用 `press()` lambda へ渡したため C2664 で build 失敗。
  - `pressAxis()` を追加し、trigger axis を 8000 超で press 扱いに再修正。
  - `fps_input_stage0_baseline_3` を remote 投入済み。
  - 2026-12-05 01:03 JST 時点 remote status: `state=building`, `detail=build`, `pid=3140`。`ps2_hid_pad_backend.cpp.obj` はエラーなく進行し、`SDL2-static.lib` / `ps2_runtime.lib` link 以降へ到達済み。build 成功と run 完了は未確認。

### current-task.tsv の突き合わせ

- 再起動前の指示時点では input task の Next Action が `fps_input_stage0_baseline_1` / `fps_input_stage0_scenario_1` の encoder gate 解除と完了確認を指していたが、実態は両方 build-failed で終了していた。
- canonical `task_manager update` で input task の Status / Next Action を `fps_input_stage0_baseline_3` 確認基準へ更新済み。
- 現在の実態に合わせた主な行:
  - `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md`: main 通信処理本体解析継続。
  - `docs/ai/tasks/2026-12-04-input-line-controller-114.md`: `fps_input_stage0_baseline_3` の remote build/run 確認。
  - `docs/ai/tasks/2026-12-05-status-after-restart.md`: 本 task。再起動後の状態整理と resume。
- pending insurance wakeup: `wku_241ca36db001CS9UOxqRuRl0W1` due `2026-12-04T17:31:41Z`。

### 01:15 JST 追記: Stage0 build-failed 原因特定後の進行

- `fps_input_stage0_baseline_3` は remote build 成功 (`buildExit=0`)、run 失敗 (`runExit=1`) した。
  - run.log 原因: `Unable to determine executable path. Pass the guest ELF as argv[1] or define PS2X_DEFAULT_BOOT_ELF.`
  - これは input Stage0 profile の `runCommand` が runner だけを実行し、guest ELF `scratch\extracted\SLPM_666.60` を argv に渡していなかったため。
- remote profile 修正:
  - backup: `\\192.168.2.114\Build\relay\profiles.json.bak-20261205-input-stage0-run-elf`
  - `fps-dev-noltcg-ninja-input-stage0-baseline` / `fps-dev-noltcg-ninja-input-stage0-scenario` の `runCommand` に `"scratch\build\...\ps2EntryRunner.exe" "scratch\extracted\SLPM_666.60"` を追加。
  - scenario profile の broken `set PS2X_R013_DUMP_DIR=set PS2X_INPUT_SCENARIO=...` も正しい scenario env / dump dir 列へ置き換え。
- `fps_input_stage0_baseline_4` 投入済み。remote build は `ninja: no work to do.` で `buildExit=0`、run は `running` へ遷移済み。
- insurance wakeup は `wku_241d79bce001OzRwIBiTizjfvE` due `2026-12-04T16:46:18Z` に更新。

## Verification

- `task_manager` で status-after-restart task を作成し、`docs/ai/current-task.tsv` に resume 用行を追加済み。
- `docs/ai/known-issues/KI-20261204-28-input-sdl2-2-32-4-trigger-button-enum.md` により `.114` Stage0 build-failed 原因は単独 KI として記録済み。
- remote `.114` job status read:
  - `fps_input_stage0_baseline_1` / `fps_input_stage0_scenario_1`: `detail=build-failed`。
  - `fps_input_stage0_baseline_2`: local milestone mirror: `state=failed`, `buildExit=1`, `runExit=1`, `exit=1`。
  - `fps_input_stage0_baseline_3`: `state=building`。local mirror log/status はまだ未生成。
- main 線 task 状態と初期静的解析は `docs/ai/decisions/2026-12-04-main-rpc-target-semaphore-diag-result.md` に記録済み。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
