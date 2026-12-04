# 入力線: DS4 / DualSense / DualSense Edge host backend 実装方針（.114 vendor_fps）

**Date**: 2026-12-04  
**Status**: remote build 失敗原因を scratch 側で修正済み・再投入待機  
**Scope**: `scratch/vendor_fps/PS2Recomp` のみ。main 線 `scratch/vendor/PS2Recomp` へは反映しない。

## 選定

- host 入力 backend は `SDL GameController` を採用する。
- 理由:
  - DS4 / DualSense / DualSense Edge のような Sony HID controller を `standard` mapping へ正規化する実績がある。
  - raylib 側の gamepad 抽象は DInput / XInput 経由で機種差を吸収するが、button / axis の意味づけが間接的になりやすい。
  - SDL の `SDL_GameControllerGetButton()` / `SDL_GameControllerGetAxis()` で PS2 側ボタンへ直接変換でき、vendor / product id と controller name をログに残せる。
  - hidapi を直接使う場合、機種別の report parsing 実装が増える。SDL は 3 機種を 1 経路で扱う目的に合う。

## 追加経路

- 継ぎ目: `PSPadBackend::readState()`。
- 既存 `PSPadBackend::readState()` は `Pad.cpp` の `readPadPortData()` から呼ばれ、`scePadRead` / `scePad2Read` の pad state を構成する。
- 優先順位:
  1. `PS2X_INPUT_SCENARIO` 有効時は vblank 固定合成入力を返す。
  2. host controller backend が有効で HID controller が見つかった場合は SDL GameController 状態を返す。
  3. それ以外は raylib keyboard fallback。
- `PS2X_PAD_FORCE_KEYBOARD=1` は HID controller より keyboard を優先する。

## 追加 env

- `PS2X_PAD_HID_BACKEND`: 既定有効。`0` で無効化。
- `PS2X_PAD_FORCE_KEYBOARD`: 既定無効。
- `PS2X_PAD_READ_DIAG`: 既定無効。`[padread]` を low-volume 出力。
- `PS2X_INPUT_SCENARIO`: 合成入力 scenario pattern。例: `3000:START:20|5000:START:20|7000:START:20`
- `PS2X_INPUT_SCENARIO_TIMING`: 当面 `vblank` のみ。
- `PS2X_INPUT_DIAG`: 既存の input observable env。`[input-diag:pad2_read]` を追加した。

## 追加ログ

- `[input-scenario] status=parse ...`
- `[input-scenario] status=change vblank=... old_mask=... new_mask=... buttons=...`
- `[pad-hid] status=init initialized=... controllers=...`
- `[padread] vblank=... source=scenario|hid|keyboard btns=... pressed=... read=... controllers=...`
- `[input-diag:pad2_read] index=... dataAddr=... size=...`

## Remote profiles

- backup: `\\192.168.2.114\Build\relay\profiles.json.bak-20261204-input-stage0`
- new profiles:
  - `fps-dev-noltcg-ninja-input-stage0-baseline`
  - `fps-dev-noltcg-ninja-input-stage0-scenario`
- scenario pattern: `3000:START:20|5000:START:20|7000:START:20`
- Windows cmd の `set PS2X_INPUT_SCENARIO="..."` で env へ付く surrounding quote は parse 時に除去する。
- resync: `fps_input_stage0_resync_1 -SyncOnly -SyncVendorFps` で fixed parser を remote へ反映済み。`scratch\vendor_fps` robocopy exit1 / 3 files copied。
- target vblank: `8000`
- build/run: `.114` relay、`fps-dev-noltcg-ninja` build tree、`-SyncVendorFps`、detached submit。

## Stage 0 合成 run 設計

- no-input baseline と scenario run を remote で取り、`r011_state_hash_compare.py` で比較する。
- 合格には次が必要:
  - scenario run だけで `[padread] source=scenario` が増える。
  - `pressed` bit に START が現れる。
  - no-input と scenario の state hash first diff が入力窓付近に出る。
  - `[input-diag:pad2_read]` または `scePadRead` 系ログが consumer を示す。

## 実機テスト境界

- 実コントローラは `.104` にのみ接続されている。今回の remote `.114` では HID backend の実機 read 確認は行わない。
- `.104` 実機テスト手順は本決定ファイルと task file に記録する。

## 2026-12-04 21:03 JST 時点の状態

- main 側は `通信処理本体の完了条件解析` 方向の初期静的解析を完了し、`0x123790` は RPC 完了待ちではなく cleanup / free 側として docs へ記録済み。
- remote 入力 Stage 0 job は両方 `queued` / `blockedBy=encoder`。失敗ではない。
  - `fps_input_stage0_baseline_1`: `waiting-gate`
  - `fps_input_stage0_scenario_1`: `waiting-gate`
- insurance wakeup: `wku_240c5fbfa001KUXIw42qQPKk0U`, due `2026-12-04T12:17:26.642Z`。
- `.104` 実機コントローラテストは技術的には `.104` 手順で実施可能だが、現段階では recommended ではない。理由は SDL HID backend remote build による `source=hid` / `controllers` 確認、および合成 Stage0 の input consumer 確認が未完了のため。

## 2026-12-04 21:45 JST 時点

- `fps_input_stage0_baseline_1` / `fps_input_stage0_scenario_1` は remote build 失敗で終了した。
  - remote `.status`: `state=failed`, `exit=1`, `detail=build-failed`
  - local terminal mirror: `buildExit=1`, `runExit=1`, `exit=1`
- remote `build.log` の失敗点は `ps2_hid_pad_backend.cpp` の C2065。
  - `SDL_CONTROLLER_BUTTON_LEFTTRIGGER`
  - `SDL_CONTROLLER_BUTTON_RIGHTTRIGGER`
- remote build で FetchContent された SDL2 は `release-2.32.4`。SDL2 の standard game controller mapping では L2 / R2 は axis `SDL_CONTROLLER_AXIS_TRIGGERLEFT` / `SDL_CONTROLLER_AXIS_TRIGGERRIGHT` として扱うため、backend 側を axis 参照へ修正した。
- 修正箇所: `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_hid_pad_backend.cpp` のみ。main 線 `scratch/vendor/PS2Recomp` には触れていない。
- 初回修正を投入した `fps_input_stage0_baseline_2` は axis enum を button 用 `press()` lambda へ渡したため C2664 で build 失敗した。
- `pressAxis()` を追加し、trigger axis を 8000 超で press 扱いに再修正した。再投入は `fps_input_stage0_baseline_3`。
- `fps_input_stage0_baseline_3` の build 成功確認後、`fps_input_stage0_scenario_2` で合成入力 consumer を確認する予定だった。
- 2026-12-05 01:10 JST: `fps_input_stage0_baseline_3` は build 成功したが run は guest ELF argv 欠落で失敗。remote profile の `runCommand` を runner + `scratch\extracted\SLPM_666.60` 形式に修正し、`fps_input_stage0_baseline_4` を投入した。
- remote profile backup: `\\192.168.2.114\Build\relay\profiles.json.bak-20261205-input-stage0-run-elf`。
- 次の判断: baseline_4 の run 完了後に `[padread] source` と `[input-diag:pad2_read]` を確認し、成功なら `fps_input_stage0_scenario_4` を投入する。
- 2026-12-05 01:16 JST: baseline_4 は run exit 0 で完了したが、`[padread]` / `[pad-hid]` / `[input-diag:pad2_read]` / `scePad` / `Pad2` / `libpad` は 0 件。target-vblank 8000 では pad API consumer 痕跡が確認できなかった。scenario_4 を投入して scenario provider による state 変化を確認する。consumer 痕跡が scenario でも出ない場合、target-vblank を main wall 側の 12430 へ延長するか、pad2 socket open 経路を追うかを単点変更案として提示する。

## 2026-12-05 01:31 JST 時点

- `fps_input_stage0_scenario_4` は remote build / run 完了。
  - terminal: `state=done`, `buildExit=0`, `runExit=0`, `exit=0`
  - build elapsed: 2分14秒
  - run log artifact: `scratch\relay_artifacts\fps_input_stage0_scenario_4\run.log` (941428 bytes)
  - local detached stdout: `scratch\detached\fps_input_stage0_scenario_4.20261205T012413.stdout.log`
- scenario run 側 env は修正後 profile で `PS2X_INPUT_SCENARIO=1`, `PS2X_INPUT_SCENARIO_TIMING=vblank`, `PS2X_INPUT_SCENARIO="3000:START:20|5000:START:20|7000:START:20"` を受け取っている。
- scenario run log scan:
  - `[padread]`: 0
  - `[pad-hid]`: 0
  - `[input-diag:pad2_read]`: 0
  - `[input-scenario]`: 0
  - `scePad`: 0
  - `Pad2`: 0
  - `libpad`: 0
  - `[input-diag:sio2_ctrl_start]`: 32
  - `Game thread returned. PC=0x297d98 RA=0x293bd8`
  - `[r013:capture] reason=target-vblank vblank=8000`
- state compare:
  - 生ログ比較では baseline の `[r011:state-parts] vblank=8000` 行が `ram=0x907cc4[r013:dump-phase] rdram_done` と混線し、`parts_ram` の artifact-first-diff が出た。
  - 混線を除去した sanitized copy での比較結果:
    - `run=...baseline4_relay_run.sanitized.log hashes=80 vblank_range=100..8000`
    - `run=...scenario4_relay_run.sanitized.log hashes=80 vblank_range=100..8000`
    - `identical_fields=['ctx', 'eeCycle', 'heapEnd', 'parts_alarm', 'parts_cop0', 'parts_cop1', 'parts_cop2', 'parts_cpu', 'parts_deadline', 'parts_delay', 'parts_gpr128', 'parts_heapend', 'parts_pending', 'parts_ram', 'parts_ready', 'parts_sched', 'parts_vu0', 'ram', 'sched']`
    - `verdict=DETERMINISTIC fields_first_diff={}`
- 判断:
  - Stage0 target-vblank 8000 では baseline と scenario の guest state が区別できない。
  - scenario provider が host backend へ到達していないか、あるいは libpad / pad2 consumer がこの時点で呼ばれていない。
  - 次の単点変更案は 2 系統:
    1. pad2 socket open / libpad 初期化経路を追う。`scePad2Init` / `scePad2Open` 相当の痕跡が無い状態で `readState()` だけを増やしても consumer に到達しない可能性がある。
    2. target-vblank を main wall 側の 12430 へ延長し、pad API が呼ばれるまで consumer 観測窓を広げる。
  - remote profile env の `PS2X_INPUT_SCENARIO=1` と `PS2X_INPUT_SCENARIO="3000..."` の二重指定は Windows `set` の後勝ちで scenario pattern 側が有効だが、future profile 整形時は意味の重複を削るのがよい。

