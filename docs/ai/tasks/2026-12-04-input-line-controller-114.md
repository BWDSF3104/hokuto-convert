# 入力線：.114 でコントローラ対応に着手

**Status**: 進行中（GPU authoritative 切替検証済み: 初回 run が CPU と共通範囲 DETERMINISTIC・GPU 維持）
**Date**: 2026-12-04
**Next Action**: 入力線は GPU authoritative env で運用。残は実機コントローラ実機テスト（.104 帰宅後）と host HID backend の実機検証。ユーザー指示待ち。

## 意図 / 背景

- `.114` が FPS 線として空いたため、実コントローラ実機テストを `.104` 帰宅後に置いて、まず `.114 / scratch/vendor_fps` 線だけで進められる入力経路を進める。
- ゲスト側 Stage 0 は合成入力 scenario provider を host `PSPadBackend::readState()` 継ぎ目へ流し、`scePadRead` / `scePad2Read` 経路で入力 bit が消費されるかを確認する。
- ホスト側は DS4 / DualSense / DualSense Edge を HID として 1 経路で読む実装を作る。選択候補は SDL GameController。理由は 3 機種を standard mapping へ正規化でき、既存プロジェクトにも SDL 利用実績があり、raylib の gamepad 抽象より Sony 系 controller の mapping 検証が明示的なため。
- main 線（`scratch/vendor`, semaphore 診断, local runner）には触れない。実機コントローラが無くても Stage 0 合成 run、backend 実装、ビルド、手順準備までを完了する。

## 調査結果 / 変更内容

- 変更範囲は `scratch/vendor_fps/PS2Recomp` と docs のみ。main 線 `scratch/vendor` には触れていない。
- backup: `scratch\backup_before_input_114_hid`
  - `ps2_pad.cpp`, `ps2_pad.h`, `Pad.cpp`, `CMakeLists.txt`
- host backend: `SDL GameController` を採用。
  - `scratch/vendor_fps/PS2Recomp/ps2xRuntime/include/runtime/ps2_hid_pad_backend.h`
  - `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_hid_pad_backend.cpp`
  - CMake で `PS2X_ENABLE_HID_PAD_BACKEND` を既定 ON、SDL2 static を FetchContent で取得し `ps2_runtime` へ link。
- Stage 0 合成入力 provider を `PSPadBackend::readState()` 内へ追加。`PS2X_INPUT_SCENARIO=vblank` 形式で `btns` を合成し、`source=scenario` として `[padread]` を出す。
- `Pad.cpp` の `scePad2Read` 成功時に `[input-diag:pad2_read]` を low-volume 追加。libpad2 consumer の痕跡を確認する。
- `ps2_runtime.cpp` の R013 sample で `m_padBackend.setCurrentVblank(curVblank)` を更新し、scenario が vblank 基準で動くようにした。
- remote profiles backup: `\\192.168.2.114\Build\relay\profiles.json.bak-20261204-input-stage0`
- new profiles:
  - `fps-dev-noltcg-ninja-input-stage0-baseline`
  - `fps-dev-noltcg-ninja-input-stage0-scenario`
- ntfy: `.114 input stage0 baseline remote build/run submit開始` Priority3 送信済み。
- remote submit:
  - `fps_input_stage0_baseline_1` / profile `fps-dev-noltcg-ninja-input-stage0-baseline` / `-SyncVendorFps -Detached`
  - `fps_input_stage0_scenario_1` / profile `fps-dev-noltcg-ninja-input-stage0-scenario` / `-SyncVendorFps -Detached`
- 2026-12-04 20:16 時点 remote status:
  - `fps_input_stage0_baseline_1`: `state=queued`, `blockedBy=encoder`, `detail=waiting-gate`。失敗ではない。
  - `fps_input_stage0_scenario_1`: submit 済み、status 確認待ち。
- insurance wakeup: 60 分後。remote gate queue を待って完了確認する。
- 2026-12-04 21:33 JST: `fps_input_stage0_baseline_1` / `fps_input_stage0_scenario_1` は remote build 失敗で終了した。
  - remote `.status`: `state=failed`, `exit=1`, `detail=build-failed`。
  - local mirror: `state=failed`, `buildExit=1`, `runExit=1`, `exit=1`。
  - remote `build.log`: SDL2 `release-2.32.4` の `ps2_hid_pad_backend.cpp` で `SDL_CONTROLLER_BUTTON_LEFTTRIGGER` / `SDL_CONTROLLER_BUTTON_RIGHTTRIGGER` が C2065。
  - 原因: SDL2 standard controller mapping で L2 / R2 は button enum ではなく `SDL_CONTROLLER_AXIS_TRIGGERLEFT` / `SDL_CONTROLLER_AXIS_TRIGGERRIGHT` として扱う。
- 修正: `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_hid_pad_backend.cpp` の L2 / R2 取得を axis enum 基準へ変更。main 線 `scratch/vendor/PS2Recomp` は未変更。
- known-issue: `docs/ai/known-issues/KI-20261204-28-input-sdl2-2-32-4-trigger-button-enum.md`。
- 2026-12-05 00:55 JST: 初回修正後の `fps_input_stage0_baseline_2` は remote build 失敗。エラーは C2664。axis enum を button 用 `press()` へ渡していた。
- 2026-12-05 00:57 JST: `pressAxis()` を追加し、trigger axis を 8000 超で press 扱いに再修正。remote 再投入は `fps_input_stage0_baseline_3`。
- 2026-12-05 01:10 JST: `fps_input_stage0_baseline_3` は remote build 成功 (`buildExit=0`) したが run 失敗 (`runExit=1`)。原因は guest ELF argv 欠落。
- remote profile 修正: `fps-dev-noltcg-ninja-input-stage0-baseline` / `fps-dev-noltcg-ninja-input-stage0-scenario` の `runCommand` 末尾に `"ps2EntryRunner.exe" "scratch\extracted\SLPM_666.60"` を追加。scenario の broken dump dir 列も修正。backup: `\\192.168.2.114\Build\relay\profiles.json.bak-20261205-input-stage0-run-elf`。
- `fps_input_stage0_baseline_4` 投入済み。remote は build `ninja: no work to do.` 後 `running`。known-issue: `docs/ai/known-issues/KI-20261205-29-input-stage0-profile-missing-elf-arg.md`。
- 2026-12-05 01:16 JST: `fps_input_stage0_baseline_4` は `buildExit=0`, `runExit=0`, `exit=0` で完了。target-vblank 8000 到達、dump log は remote run log / local relay artifact に保存。成果物 exe は local mirror 更新、pdb は remote 側に不在で copy warning。
- baseline run log scan: `[padread]`, `[pad-hid]`, `[input-diag:pad2_read]`, `scePad`, `Pad2`, `libpad` は 0 件。`[input-diag:sio2_ctrl_start]` は 32 件。つまり run 自体は成功したが、この Stage0 target 8000 時点では pad API consumer の痕跡は未確認。
- 2026-12-05 01:24 JST: `fps_input_stage0_scenario_4` 投入済み。scenario env / dump dir 修正後の状態確認と baseline scenario state compare を行う。
- 2026-12-05 01:31 JST: `fps_input_stage0_scenario_4` は remote build / run 完了。`buildExit=0`, `runExit=0`, `exit=0`。remote run log copy: `scratch\relay_artifacts\fps_input_stage0_scenario_4\run.log`。
- scenario run log scan: `[padread]`, `[pad-hid]`, `[input-diag:pad2_read]`, `[input-scenario]`, `scePad`, `Pad2`, `libpad` は 0 件。`[input-diag:sio2_ctrl_start]` は 32 件、`Game thread returned. PC=0x297d98 RA=0x293bd8`、target-vblank 8000 capture あり。
- baseline / scenario state compare:
  - 生ログ比較では baseline の `[r011:state-parts] vblank=8000` 混線 artifact で `parts_ram` first diff が出た。known-issue: `docs/ai/known-issues/KI-20261205-30-r011-state-parts-log-truncated-by-dump-phase.md`。
  - sanitized copy 比較では `vblank=100..8000` の 80 sample で全 field 一致、`verdict=DETERMINISTIC`。
- 判断: Stage0 target-vblank 8000 では baseline / scenario の guest state 差も pad/scenario consumer 痕跡も出ない。次の単点変更案は pad2 socket open / libpad 初期化追跡または target-vblank 12430 延長。実装判断待ち。
- 2026-12-05 11:52 JST: リモートタスク `docs/ai/tasks/2026-12-05-hokuto-comm-analysis-handover.md` 実施内容4（ユーザー判断済み単点案）として pad2 socket open / libpad 初期化追跡を実施。
  - 観測点追加: `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs/Pad.cpp` の `scePadInit` / `scePadInit2` に `[input-diag:pad_init]` / `[input-diag:pad_init2]`（slot counter `g_padInitLogRemaining=8`、`PS2X_INPUT_DIAG` ゲート・既存 `pad_port_open`/`pad2_socket_open` 観測点と同じ style）。既存観測点（`pad_port_open` Pad.cpp:658 / `pad2_socket_open` :900 / `pad2_read` :977 / IOP `padman`/`xpadman` module load iop_module_manager.cpp:24）は Stage 0 時点から存在し、前回のスキャン用語（`Pad2` 大文字等）で取りこぼしていたため、今回すべて再スキャンした。
  - remote 投入: `fps_input_stage0_padinit_1` / profile `fps-dev-noltcg-ninja-input-stage0-baseline` / `-SyncVendorFps -Detached`。build `exit:0`・2分15秒・ログ先頭側で `[1/4] Building CXX object ... Pad.cpp.obj` を確認（観測点変更がビルドに反映済み）。run `exit:0`・`reason=target-vblank vblank=8000 elapsed_s=181.857`・`Game thread returned. PC=0x297d98 RA=0x293bd8`・dump dir `scratch\r029_input_stage0_baseline_8000`（remote）。ntfy `.114 input stage0 pad_init run 開始` Priority3 送信済み。
  - 結果集計（`scratch/relay_artifacts/fps_input_stage0_padinit_1/run.log` 941,113 bytes @ 11:55:38）: `pad_init` / `pad_init2` / `pad_port_open` / `pad2_socket_open` / `pad2_read` / `input-diag:module` / `padman` / `xpadman` = **すべて 0 件**。sio2 内訳 = `ctrl_start` 32 / `command_start` 64 / `process` 64 / `cmd_write` 32 / `irq_queue` 32（baseline_4 と同一内訳）。`PS2X_INPUT_DIAG=1` は sio2 観測点の発火で確認（run env にもあり）。
  - 非干与確認: vblank=8000 の state-hash `ram=0x907cc4b09490ad21` が baseline_4 / scenario_4 と一致。観測点追加は guest state を変えていない。
  - **結論**: target-vblank 8000 時点で libpad/padman 初期化は**未開始**（IOP module 未ロード、`scePadInit` 未呼び出し、port open / socket open / read とも 0）。パッド関連の唯一の_activity は SIO2 ハードレベルのコマンドポーリング（command 0x42・port 0/1・descriptor 0x140540/0x140541・ctrl 0x3bd）で、padman 経由ではない。Stage 0 では pad consumer 経路は未実行のまま。
  - 後続: target-vblank 延長（pad 初期化の開始点探索）は本リモートタスクの範囲外（「target-vblank の延長は本タスクの範囲に含まない」）。ユーザー判断待ち。
- 2026-12-05 12:28 JST: ユーザー指示により残件「target-vblank 12430 延長」を実施（Stage 0 観測を 8000 → 12430 へ延長・.114 リモート・baseline・detached・ターン非保持・前回と同一観測点/同一 profile 系）。
  - profile 新設: `fps-dev-noltcg-ninja-input-stage0-baseline-12430`（baseline 由来・`PS2X_R013_TARGET_VBLANK=12430`・dump dir `scratch\r029_input_stage0_baseline_12430`・timeout 15分）。旧 baseline 8000 profile は不変。profiles.json バックアップ: `\\192.168.2.114\Build\relay\profiles.json.bak-20261205-input-12430`。追加スクリプト: `docs/ai/tmp/add_profile_input_12430.py`。ソース変更なし（観測点は前回追加済み・ビルドは即時完了）。
  - remote 投入: `fps_input_stage0_baseline_12430_1` / `-SyncVendorFps -Detached`。build `exit:0`・2分15秒。run `exit:0`・`reason=target-vblank vblank=12430 elapsed_s=449.078`・`Game thread returned. PC=0x297d98 RA=0x293bd8`（8000 run と同一終端 PC）・dump dir `scratch\r029_input_stage0_baseline_12430`（remote）。ntfy `.114 input stage0 12430 run 開始` Priority 3 送信済み。
  - 結果集計（`scratch/relay_artifacts/fps_input_stage0_baseline_12430_1/run.log` 1,021,224 bytes @ 12:35:56）: `pad_init` / `pad_init2` / `pad_port_open` / `pad2_socket_open` / `pad2_read` / `input-diag:module` / `padman` / `xpadman` = **すべて 0 件**。sio2 内訳 = ctrl_start 32 / command_start 64 / process 64 / cmd_write 32 / irq_queue 32 / dma 0（8000 run と同一。観測点は slot 上限で 8000 手前に枯れており、12430 でも内訳不变）。
  - 整合確認: vblank=8000 state-hash `ram=0x907cc4b09490ad21`（ctx/sched も含む）が padinit run と完全一致 → 決定論的・観測点は guest state を変えていない。vblank=12400 は `ram=0x4d2b7a0dddabf00b`（新規記録・比較先行なし）。heap-callback-summary も前回と同一（heapEnd=0x1fcb180・allocFailCount=0・guard=off）。
  - **確定事項**: target-vblank 12430 時点でも libpad/padman 初期化は未開始（module 未ロード・scePadInit 未呼び出し・port/socket/read とも 0）。指示どおりここまでを確定事項として記録し、**さらなる target-vblank 延長は行わない**。
  - 残: 実機コントローラ実機テスト（`.104` 帰宅後）と host HID backend の実機検証は本タスクの元意図の残項目として維持。ユーザー指示待ち。
- 2026-12-05 12:40 JST: ユーザー指示により入力線 run を **GPU authoritative へ切替**（次回以降）。
  - profile 切替: `fps-dev-noltcg-ninja-input-stage0-baseline` / `-scenario` / `-baseline-12430` の runCommand env に既存 GPU profile の確立パターン（同一 build tree `PS2Recomp_fps_dev_noltcg_ninja`）として `PS2X_GPU_READBACK_DIAG=1`・`PS2X_GS_BACKEND=pcsx2`・`PS2X_GS_AUTHORITATIVE=1`・`PS2X_PCSX2GS_DLL=scratch\build\pcsx2gs\Release\pcsx2gs.dll`・`PS2X_PCSX2GS_RESOURCES=scratch\vendor_fps\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources`・`PS2X_PCSX2GS_CACHE=scratch\pcsx2gs_cache`・`PS2X_PCSX2GS_SCALE=1`・`PS2X_PCSX2GS_VSYNC=0` を追加。バックアップ: `profiles.json.bak-20261205-input-gpu-switch`。スクリプト: `docs/ai/tmp/switch_input_profiles_gpu.py`。
  - 前提確認: vendor_fps に pcsx2gs backend 対応あり（`gs_pcsx2_backend.cpp` 等）・DLL は .114 に存在・resources は local に存在・GPU profile と同一 buildDir/configureCommand（exe 共通）。
  - `baseline_12430_1`（CPU）は切替時点で既に完了済み（12:35:56・exit 0）→ 指示「実行中 run には適用しない」は自然充足（影響なし・CPU 完了 run として記録済み）。
  - 切替後最初の run: `fps_input_stage0_gpu_12430_1`（profile `-baseline-12430`・target 12430・dump dir は CPU run と同一 `scratch\r029_input_stage0_baseline_12430`・CPU run.log は local 回収済み）を 12:40:04 に detached 投入。GPU backend 稼働確認済み（run log に `gpu-authority-summary` / `gpu-raw-tap-summary` 行）。
  - **比較プロトコル（ユーザー指示）**: 切替後最初の run は従来の CPU run（`fps_input_stage0_baseline_12430_1`）との state-hash 共通範囲（vblank 100..12400）比較を必ず実施し、結果を本ファイルへ記録する。不一致の場合は CPU へ戻しその旨を記録する。先行例: main_f_integration の CPU vs GPU 12430 は vblank100..12400 `DETERMINISTIC`（GPU 41.5s vs CPU 833s）。
  - 投入方式の訂正（ユーザー指示・違反確認）: `-Detached` ランチャーを bash 直呼びすると親プロセス残留でターンが最大120秒ブロックされる（本セッションで2回発生）。今後は bash 呼び出しが即座に返る方式（Start-Process ラッパー / background_process start）で投入し、回収は .status / milestone / bg-build-notify / wakeup のみで行う。巨大な増加中ログ（detached stdout）の blocking 読み取りも禁止。
  - GPU run 結果（`fps_input_stage0_gpu_12430_1`・12:40:15 開始 / 12:40:45 完了・`scratch/relay_artifacts/fps_input_stage0_gpu_12430_1/run.log` 13,854,953 bytes）:
    - `reason=target-vblank vblank=12430 elapsed_s=29.544`・`Game thread returned. PC=0x1ce35c RA=0x272f1c`・run exit: 0。**CPU baseline_12430_1（449.078s）に対し wall clock 15.2 倍高速**。
    - GPU 初期化確認: `[pcsx2gs-open-diag] initialize_start` / `load_library_start` / `load_library_done`（run.log 53-55 行）・env に `PS2X_GS_BACKEND=pcsx2` / `PS2X_GS_AUTHORITATIVE=1` / DLL / RESOURCES / CACHE / SCALE / VSYNC / `PS2X_GPU_READBACK_DIAG=1` 反映（run.log 1 行目）。ログが 13.8MB と大きいのは readback 診断（`gpu-authority-summary` / `gpu-raw-tap-summary`）出力負荷。
    - **state 比較（プロトコルゲート・結果）**: `python tools/analysis/r011_state_hash_compare.py scratch/relay_artifacts/fps_input_stage0_baseline_12430_1/run.log scratch/relay_artifacts/fps_input_stage0_gpu_12430_1/run.log` → `hashes=124 common_vblanks=124`（vblank 100..12400）**`verdict=DETERMINISTIC fields_first_diff={}`** — ram / ctx / sched / cpu / gpr128 / cop0 / cop1 / cop2 / vu0 / delay / ready / pending / alarm / deadline / heapEnd / eeCycle 全 field 一致。spot check: vblank=8000 `ram=0x907cc4b09490ad21`、vblank=12400 `ram=0x4d2b7a0dddabf00b` が CPU run と完全一致。
    - pad 観測点: GPU run でも **全 0 件**（pad_init / pad_init2 / pad_port_open / pad2_socket_open / pad2_read / module / padman / xpadman）。sio2 内訳 = 32 / 64 / 64 / 32 / 32（CPU run と同一）→ 「libpad/padman 初期化未開始」の結論は GPU/CPU で整合。
    - heap-callback-summary: CPU run と同一（heapEnd=0x1fcb180・heapLimit=0x2000000・callbackFloor=0x1f00000・callbackTop=0x1fd8000・minGap=0x10e80・worstGap=0xce80・allocFailCount=0・guard=off）。
    - 観察（プロトコル範囲外・不調べる）: 終端 PC が CPU run と異なる（GPU `PC=0x1ce35c RA=0x272f1c` vs CPU `PC=0x297d98 RA=0x293bd8`）。最終 state サンプルは 12400 であり (12400, 12430] はサンプルなし — host 側の stop 注入タイミング差か 12400 以降の分岐かは未切り分け。プロトコルゲート（共通範囲 state-hash 一致）は通過のため GPU 維持の判断には用いない。将来 reference: 必要時はより細かい state-hash 間隔で切り分け可能。
    - **判定**: 共通範囲 state 一致により **GPU authoritative 切替を維持**（CPU へは戻さない）。プロトコル（ユーザー指示 2026-12-05 12:37 JST）充足。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
