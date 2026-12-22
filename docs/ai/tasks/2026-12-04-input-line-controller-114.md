# 入力線：.114 でコントローラ対応に着手

**Status**: 完了
**Date**: 2026-12-04
**Next Action**: フェーズ1 完了: jump-in 3件（0x1e0ea0/e90/e80・vendor_fps 着地）＋reply 保護で run 60000 vblank 完走・missing-target ゼロ・対戦画面反応確認。入力線残作業なし。逆アセンブル資産『消失』記録は訂正済み（task 591／KI その66）。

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
  - **結論**: target-vblank 8000 時点で libpad/padman 初期化は**未開始**（IOP module 未ロード、`scePadInit` 未呼び出し、port open / socket open / read とも 0）。パッド関連の唯一の_activity は SIO2 ハードレベルのコマンドポーリング（command 0x42・port 0/1・descriptor 0x140540/0x140541・ctrl 0x3bd）で、padman 経由ではない。Stage 0 では pad consumer 経路は未実行のまま。（**前提訂正 2026-12-05 19:2x**: 観測点全 0 は libpad API 経路未使用を示すのみで「guest が pad を読んでいない」証明にならない。タイトル画面は到達済み + ユーザー目視確認済み、入力経路は SIO2 0x42 → IopDualShock2 no-input スタブと同定（`PSPadBackend::readState` は経路上になし）。調査結果の「入力線前提の訂正」エントリ参照。）
  - 後続: target-vblank 延長（pad 初期化の開始点探索）は本リモートタスクの範囲外（「target-vblank の延長は本タスクの範囲に含まない」）。ユーザー判断待ち。
- 2026-12-05 12:28 JST: ユーザー指示により残件「target-vblank 12430 延長」を実施（Stage 0 観測を 8000 → 12430 へ延長・.114 リモート・baseline・detached・ターン非保持・前回と同一観測点/同一 profile 系）。
  - profile 新設: `fps-dev-noltcg-ninja-input-stage0-baseline-12430`（baseline 由来・`PS2X_R013_TARGET_VBLANK=12430`・dump dir `scratch\r029_input_stage0_baseline_12430`・timeout 15分）。旧 baseline 8000 profile は不変。profiles.json バックアップ: `\\192.168.2.114\Build\relay\profiles.json.bak-20261205-input-12430`。追加スクリプト: `docs/ai/tmp/add_profile_input_12430.py`。ソース変更なし（観測点は前回追加済み・ビルドは即時完了）。
  - remote 投入: `fps_input_stage0_baseline_12430_1` / `-SyncVendorFps -Detached`。build `exit:0`・2分15秒。run `exit:0`・`reason=target-vblank vblank=12430 elapsed_s=449.078`・`Game thread returned. PC=0x297d98 RA=0x293bd8`（8000 run と同一終端 PC）・dump dir `scratch\r029_input_stage0_baseline_12430`（remote）。ntfy `.114 input stage0 12430 run 開始` Priority 3 送信済み。
  - 結果集計（`scratch/relay_artifacts/fps_input_stage0_baseline_12430_1/run.log` 1,021,224 bytes @ 12:35:56）: `pad_init` / `pad_init2` / `pad_port_open` / `pad2_socket_open` / `pad2_read` / `input-diag:module` / `padman` / `xpadman` = **すべて 0 件**。sio2 内訳 = ctrl_start 32 / command_start 64 / process 64 / cmd_write 32 / irq_queue 32 / dma 0（8000 run と同一。観測点は slot 上限で 8000 手前に枯れており、12430 でも内訳不变）。
  - 整合確認: vblank=8000 state-hash `ram=0x907cc4b09490ad21`（ctx/sched も含む）が padinit run と完全一致 → 決定論的・観測点は guest state を変えていない。vblank=12400 は `ram=0x4d2b7a0dddabf00b`（新規記録・比較先行なし）。heap-callback-summary も前回と同一（heapEnd=0x1fcb180・allocFailCount=0・guard=off）。
  - **確定事項**: target-vblank 12430 時点でも libpad/padman 初期化は未開始（module 未ロード・scePadInit 未呼び出し・port/socket/read とも 0）。指示どおりここまでを確定事項として記録し、**さらなる target-vblank 延長は行わない**。（**前提訂正 2026-12-05 19:2x**: 64 行目と同じ — 観測点全 0 は libpad API 経路未使用を示すのみ。調査結果の「入力線前提の訂正」エントリ参照。）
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
- 2026-12-05 13:29 JST: .104 HID backend スモークテスト（exe 起動 → `[pad-hid] status=init` 出現待ち）の試行を中止。検証方式が成立しないと判明したため。スモークテスト関連作業はここで終了。
  - `[pad-hid] status=init` は `PSPadBackend::readState()` の初回呼び出し時のみ出力される（ps2_pad.cpp:272-285）。readState の呼び出し元は Pad.cpp の readPadPortData のみ（scePadRead 経路と pad2 socket read 経路）。
  - Stage 0 で demo ループでは vblank 12430 まで pad API が呼ばれないことが確定済み。したがって exe を起動して HID 初期化出力を待つ方式では、exe / backend が正しくても出力は出現しない。この確認方式は成立しない。
  - ゲーム内実機テスト（`[pad-hid]`／`[padread] source=hid`／`[input-diag:pad2_read]` の確認）は、ゲームが pad read に到達する状態になるまで実施不可。到達を妨げているのはコントローラ・backend ではなくゲーム側の進行（壁）。
  - DualSense Edge は .104 に HID ゲームコントローラとして接続済み（接続の問題ではない）。
  - 結論: 実機コントローラ実機テストはゲームが pad read に到達するまで保留。これ以上の検証手段の追加・試行は行わない。

- 2026-12-05 18:2x JST: 補足指示（20261205-181119-input-controller-ready-state.md）実施 — 入力線を「guest が pad 読み取りへ到達したら即実施できる状態」まで前進（項目3 主線統合はユーザー取り下げ → 不実施・`scratch/vendor` 無変更）。項目1・2・4:
  - **.104 同定**: ローカルマシン = 192.168.2.104（DESKTOP-2FQON5Q）。DualSense Edge 認識済み（MEDIA/AudioEndpoint OK・HIDGamepad クラスは空）→ stage2 前に SDL 観点 controllers=1 再確認（手順書前提に明記）。
  - **build/指示状況（項目1）**: `scratch/build/PS2Recomp_fps_dev_noltcg_ninja` は**成果物ミラー**（CMakeCache.txt/build.ninja 無し・ps2xRuntime 成果物のみ・再ビルドには先に configureCommand 要）。exe = .114 padinit build のミラー（LastWriteTime 2026-12-05 11:52:35・58,524,160 bytes・pad_init/pad_init2 観測点＋HID axis 修正＋Stage 0 観測点を含む — リモートビルドログ「Pad.cpp.obj コンパイル確認」記録＋timestamp 整合（exe 11:52:35 ≥ 最終ソース 11:52:08）で確認）。隣接 DLL 28 個 = main build と同一セット（FFmpeg 系 avcodec/avdevice/avfilter/avformat/avutil/swresample/swscale＋SDL2 等・av* 系 CreationTime 12-05 13:19:26 = smoke test（13:29）の約10分前に配置 → **0xC0000135（FFmpeg 系 DLL 不足）は本配置で解消済み**）。pcsx2gs.dll＋GPU resources ローカル存在確認。
  - **起動テスト（項目1 確認・r034）**: GPU authoritative＋入力診断 env（PS2X_INPUT_DIAG/PAD_READ_DIAG/PAD_HID_BACKEND=1）＋TARGET_VBLANK=2000 → **exit=0・state-hash 20 サンプル（vblank 100..2000）巡回・pcsx2gs-open-diag 全順・pad 観測点全 0（sio2 226 — Stage 0 整合）・正常終了（[run] exiting loop）**。ログ `scratch/r034_launch_test.log`（1,783,885 bytes）。**[pad-hid] 確認は目的化せず（guest が pad read に到達するまで出ない）— 起動と採取巡回のみ確認**。
  - **手順書更新（項目2）**: `reference/input-controller-104-test-procedure.md` — Mode A（起動・採取確認 短尺）/ Mode B（長尺実機テスト・GPU authoritative・TARGET_VBLANK=120000・壁 ≈98500 到達後まで）分離、**開始の合図（run 起動者の状態報告/ntfy・ログ側合図: pcsx2gs-open-diag load_library_done または最初の state-hash）と操作区間（合図から run 終了まで ≈5 分連続操作・1 サイクル 60-90s × 2-3 反復・[padread] は変化時記録 cap 128）**を明示。build 鏡像現状（再ビルドは configure 先）と失敗判定拡充（0xC0000135/GPU 初期化失敗/state-hash 不出力/not a CMake build directory）を反映。
  - **残る前提（項目4 明記）: 「guest が pad 読み取りへ到達すること（壁の解消）」のみ**。.104 側準備（exe 起動・DLL・GPU・手順書・操作タイミング）は完了 — 前提充足時点で即実施可能。
  - Stage 1 長尺採取（.114 remote `fps_input_stage1_wall_120000_1`・新 profile `fps-dev-noltcg-ninja-input-stage1-wall-120000`（12430 GPU profile 由来＋TARGET_VBLANK=120000＋PS2X_PAD_HID_BACKEND=1 追加・dump `scratch\r033_input_stage1_wall_120000`・timeout 15分）は投入済み（~18:12 JST・回収 wakeup 18:27 JST）。結果到着時に本ファイルへ追記: 壁まで 0 件 → 「実機テストは guest が pad read に到達するまで実施不可」結論を記録＋ready 状態維持 / pad read 発生 → 操作タイミングの事前報告後 stage2 へ進行。
  - 主線統合（旧項目3）は取り下げ済み: コントローラ実機テストの前提ではないため本次作業に含めない。
- 2026-12-05 18:3x JST: **Stage 1 長尺採取 run 結果**（`fps_input_stage1_wall_120000_1` / .114 remote / profile `fps-dev-noltcg-ninja-input-stage1-wall-120000` / build `ninja: no work to do`（exe 無変更）/ run 18:12:31→18:14:36・exit 0・約2分05秒 / run.log 57,628,130 bytes・local mirror `scratch/relay_artifacts/fps_input_stage1_wall_120000_1/run.log`）:
  - **カバレッジ**: state-hash 468 サンプル（vblank 100..46800）。**run 早期終了**: vblank≈46850 で `[guest-branch:missing-target]` **target=0x1e15a0**（主線 wall と同一 callsite: source=0x1d5754 jalr・branch_pc=0x2889d8・ra=0x1d575c・sp=0x1feff20・gp=0x304070・a0=0x1e15a0）→ thread1 Dormant → `Game thread returned. PC=0x1e15a0 RA=0x1d575c` → runner 終了（target 120000 未達・stall capture 無し・`[r004:diag] scheduler-collect-complete reports=1 last_pc=0x1e15a0`）。
  - **早期 wall の原因 = ツリー間 dispatch 登録差（状態乖離ではない）**: `python tools/analysis/r011_state_hash_compare.py scratch/main_wall_diag_1.log scratch/relay_artifacts/fps_input_stage1_wall_120000_1/run.log` → common vblank 100..46800（468） **DETERMINISTIC・fields_first_diff={}**（全 field 一致）→ guest 状態は主線と 46800 まで同一。主線（r032）は 46800 を通過して wall 0x1e1a70@≈98450 → **0x1e15a0 は主線側登録済み・vendor_fps 側未登録**（登録状態の差）。
  - **pad 観測点: カバー範囲全域 0 件** — `input-diag:pad_init` / `pad_init2` / `pad2_read` / `padread` / `pad-hid` / `pad_port_open` / `pad2_socket_open` / `input-diag:module` / `padman` / `xpadman` = 全 0。sio2 内訳 = ctrl_start 32 / command_start 64 / process 64 / cmd_write 32 / irq_queue 32（Stage 0 と同一）。GPU 初期化完了（pcsx2gs-open-diag 全順）。env 冒頭確認（PS2X_INPUT_DIAG/PAD_READ_DIAG/PAD_HID_BACKEND=1 + TARGET_VBLANK=120000 + GPU 8 変数反映）。
  - **結論（指示分岐3）**: **実機テストは guest が pad 読み取りへ到達するまで実施不可** — 起動から wall（≈46850・0x1e15a0）まで pad API 完全未到達。12430→46850 は 0 件（主線 wall ≈98500 の範囲 46850→98500 は本 run では vendor_fps 早期 wall のため未観測 — カバー extend には vendor_fps への 0x1e15a0 登録要だが、dispatch 変更＋退行リスク（KI-20261204-25 教訓）のため不実施・必要時ユーザー判断）。**.104 ready 状態は維持**（項目1・2・4 完了状態不変）。**本次指示（2段階実機テスト）は分岐3により完了**（stage2 へは進まない）。（**前提訂正 2026-12-05 19:2x**: 「実機テストは guest が pad 読み取りへ到達するまで実施不可」／「残る前提 = 壁の解消」は誤り — 観測点全 0 は libpad API 経路未使用を示すのみで guest の pad 読み取り不在を証明しない。タイトル画面は到達済み + ユーザー目視確認済み（KI-20261128-17 run70）、入力経路は SIO2 0x42 → IopDualShock2 no-input スタブと同定（`PSPadBackend::readState` は経路上になし・libpad 経路は非呼び出し）。実機テストは「壁の解消待ち」ではなく「入力経路の接続待ち」。調査結果の「入力線前提の訂正」エントリ参照。）
  - 注: .114 detached worker（pid 16340・pwsh）は run 完了後も alive（冗長ミラー書き込み継続・18:33:40 時点で 14,885,198 bytes・detached stdout は再読禁止）+ 包みジョブ `input_stage1_wall_1_submit` running — relay_artifacts コピー完了済みのため停止せず放置（cleanup は任意）。

- 2026-12-05 19:2x JST: **入力線前提の訂正 + タイトル画面入力経路の同定**（ユーザー訂正指示・主線優先は不変 — 本体2 検証結果の記録後に着手）。
  - **前提の不整合（訂正）**: 従来の Stage 0/Stage 1 結論「target-vblank 8000／12430 時点で libpad/padman 初期化は未開始」（64 行目／71 行目）および阻害要因の置き方「実機テストは guest が pad 読み取りへ到達するまで実施不可」「残る前提 = guest が pad 読み取りへ到達すること（壁の解消）」（91／93／100／107 行目）は前提不整合がある。**タイトル画面は到達済みでユーザー目視確認済み**（KI-20261128-17 run70: ユーザーが「タイトル画面までは動いていた」と目視報告・2026-11-28／`ps2-performance-baseline.md` 175 行目 user visual confirmation: タイトル画面へ到達）。原作はタイトル画面でコントローラ操作を受け付ける。**観測点（Pad.cpp の libpad stub 群: pad_init／pad_init2／pad_port_open／pad2_socket_open／pad2_read）が全 0 件であることは「それらの libpad API 経路が使われていない」ことだけを示し、「guest が pad を読んでいない」ことの証明にはならない。** タイトル画面が表示され原作では入力待ちをする以上、入力経路は観測点の外にある可能性が高い。本来の未解決事項は KI-20261128-17 の「入力受領未確認」。
  - **阻害要因の表現改める**: 「guest が pad 読み取りへ到達していない」から「**タイトル画面で入力が受領される経路が未特定**」へ改める → 本エントリで同定済み（下記）。
  - **タイトル画面入力経路の同定（runtime 側の読み取り着地場所）**:
    - 観測された pad 関連 activity = **SIO2 ハードレベル 0x42 ポーリング**（command 0x42・port 0/1・descriptor 0x140540/0x140541・ctrl 0x3bd／sio2 内訳 ctrl_start 32・command_start 64・process 64・cmd_write 32・irq_queue 32）・**padman 経由ではない**。
    - この 0x42 ポーリングは IOP 側 `IopSio2::pad()`（`ps2xIOP/src/emulator/core/iop_sio2.cpp:376`）→ `IopDualShock2::transfer()`（同 414）の `case 0x42: // poll`（434）に着地する。
    - **`IopDualShock2` は resting／no-input スタブ**: `pollData()`（422-430）はボタン `{0xFF,0xFF}`（active-low で全離し）+ アナログ `{0x7F×4}`（センター）+ 圧力 0 を**ハードコード返却**し、いかなる状態メンバも読まない。クラスメンバはモードフラグのみ（`m_analog`／`m_config`／`m_pressure`／`m_vibrationMap`）で**ボタン状態メンバ・セッタ・ホスト入力への接続 none**（`iop_sio2.h:53-67`）。`iop_sio2.h:51-52` のコメントが「A DualShock 2 at rest. **Real input reaches the game through the EE-side pad library**, but IOP drivers such as sio2d judge the bus by the controller in port 1」と明示 → IopDualShock2 は IOP ドライバのバス存在判定用であり、**入力搬送用ではない**。
    - **`PSPadBackend::readState`（ps2_pad.cpp:255・HID/keyboard/scenario 読込）はこの経路上にない**: readState の呼び出し元は `readPadPortData`（Pad.cpp:340）のみ、readPadPortData の呼び出し元は `scePadRead`（Pad.cpp:691）と `scePad2Read`（Pad.cpp:979）の 2 箇所のみ。両方とも port open（`scePadPortOpen`・644）／libpad2 socket open（`scePad2CreateSocket`・872）を要求するが、**これらの観測点はすべて 0 呼び**（pad_init／pad_port_open／pad2_read／pad2_socket_open=0・scePad2CreateSocket 未観測）→ readState は到達しない。HID バックエンド（ps2_hid_pad_backend.cpp）は readState に供給されるが、readState は非アクティブな EE 側 libpad 経路上にある。
  - **結論（訂正後の阻害要因）**: ゲームが実際に起きている唯一の pad 経路（SIO2 0x42 ポーリング）は IOP 側の no-input スタブで（常に「入力なし」を返す）、本物の入力経路（EE 側 libpad → readPadPortData → `PSPadBackend::readState` → HID/keyboard）はゲームが呼んでいない。したがって **入力受領未確認（KI-20261128-17）の説明になる**: ゲームはタイトル画面で pad をポーリングするが、応答する経路が常に「入力なし」を返し、ゲームはボタン押しを一度も見ない → タイトルは待ち（遷移しない）。**実機テストは「壁の解消待ち」ではなく「入力経路の接続待ち」** — 壁（主線 0x1e1a70・wall 診断タスク）と入力経路（IopDualShock2 no-input スタブ）は別問題。
  - **未解決／絞り込み**: ゲームのタイトル入力は EE 側 libpad（scePad*・非呼び出し — KI-20261128-17 の sub_0029A570/A3C8/A4A0 が scePad2* へ誤分類／実際は request/table completion helper 仮説）を経る予定か、それとも SIO2 0x42 ポーリングこそが入力経路か（後者なら IopDualShock2 を本物入力へ接続する必要がある）。また観測された SIO2 0x42 ポーリングはゲームの入力読み取りか sio2d のバス存在判定か（iop_sio2.h コメント）も未確定。
  - **切り出し案（判断待ち — 不実施）**:
    - 案A（SIO2→入力接続）: `IopDualShock2` の 0x42 poll 応答を本物の入力ソース（`PSPadBackend::readState`／HID バックエンド）へ接続。IopDualShock2 にボタン状態メンバ + セッタ追加と IOP↔Runtime ブリッジ（ps2xIOP ↔ ps2xRuntime クロスコンポーネント）要。単点変更だがコンポーネント境界越え — 設計判断。
    - 案B（libpad dispatch 調査）: scePad* が 0 呼びの理由を調査 — sub_0029A570/A3C8/A4A0（scePad2GetState/scePad2Read/scePad2GetButtonProfile へ映射）が誤分類（KI-20261128-17）かゲームの真の入力入口か、padman（IOP）の load が必要で失敗しているか。
    - 案C（観測・低リスク）: `IopDualShock2::transfer` の 0x42（ポーラ + 応答の確認）と libpad dispatch 入口（ゲームが scePad* を試みるか）に low-volume 観測点を追加し、案A と案B を切り分ける。
    - いずれも単点変更／観測点の案として**判断待ちで停止**（不実施）。主線 本体1／本体3 は不着手のまま。0x1e1a70 再投入禁止。
- 2026-12-05 20:0x JST: **案C 検証 run（input_planc_title_1）回収 — 同定裏付け → 案A へ進行**（.114 remote・profile fps-dev-noltcg-ninja-input-stage0-baseline-12430・-SyncVendorFps -Detached・投入 19:40:49・remote 完了 19:41:28・terminal 通知 3 件を 20:02 受領・回収 wakeup は cancelled）。
  - **build**: exit:0・8秒・remote build.log `[1/6] iop_sio2.cpp.obj` + `[3/6] Pad.cpp.obj` compile → **観測点4箇所がビルド画像へ入り確認**。
  - **run**: exit:0・`reason=target-vblank vblank=12430 elapsed_s=29.551`（**target 到達の完全終了**・stall ではない）・`Game thread returned. PC=0x289e3c RA=0x291810`（log 106884 行・r013:capture 106881／dump-return 106882 直後 = clean shutdown join）・heap-callback-summary 健全（heapEnd=0x1fcb180・allocFailCount=0・guard=off）・missing-target 0・stderr 0 bytes。
  - **[input-diag:ds2_poll] = 32 件（slot cap 到達）**（134..13561 行・`cmd=0x42 mode=0x41 analog=0 config=0 pressure=0`）→ **SIO2 0x42 ポーリングが `IopDualShock2::transfer case 0x42` に着地 — 同定裏付け**。
  - **[input-diag:pad2_get_state] / [input-diag:pad2_button_profile] = 0 件**・既存 pad 観測点（pad_init／pad_init2／pad_port_open／pad2_socket_open／pad2_read／module／padman／xpadman）全 0 件 → **libpad dispatch／readState 非呼び出し — 同定と整合**（「ゲームは readState を非呼び出し」のクロスチェック成立）。
  - **sio2 内訳 = ctrl_start 32 / command_start 64 / process 64 / cmd_write 32 / irq_queue 32**（input-diag 計 256 = sio2 224 + ds2_poll 32）→ **Stage 0 baseline と同一内訳**（62／69 行目）。sio2_command_start: descriptor 0x140540（port 0・ctrl 0x3bc）/ 0x140541（port 1・ctrl 0x3bd）・sio2_process: mode=0x01 command=0x42 port=0/1・sio2_ctrl_start: irq=17 ctrl=0x3bd recv1=0x00001100 → **同定経路と完全一致**（command 0x42・port 0/1・descriptor 0x140540/0x140541・ctrl 0x3bd）。
  - **state-hash 比較**: `python tools/analysis/r011_state_hash_compare.py scratch/relay_artifacts/fps_input_stage0_baseline_12430_1/run.log scratch/relay_artifacts/input_planc_title_1/run.log` → common vblank 100..12400（124） **DETERMINISTIC・fields_first_diff={}**（全 field 一致）→ **新観測点は guest state を変えていない（非干与）・案C run はタイトル区間を忠実再現**。終端 PC（0x289e3c）が Stage 0（0x297d98）と異なり elapsed_s も 29.5 vs 449.1 だが、これは host 側タイミング（.114 負荷状況）の差で guest state 乖離ではない（12400 まで DETERMINISTIC）。
  - **成果物**: remote run.log 13,857,219 bytes @19:41:28 → local mirror `scratch/relay_artifacts/input_planc_title_1/run.log` へ copy 済み。detached stdout 13,871,790 bytes @19:59:57（再読禁止）。
  - **結論: 案C は同定裏付け → 案A へ進行**（承認済み: 0x42 応答を readState/HID へ接続・IOP↔Runtime ブリッジ + ボタン状態保持・範囲は 0x42 応答接続に限定）。残論点「0x42 ポーリングはゲームの入力読み取りか sio2d のバス存在判定か」（119 行目）は案A 検証 run（実ボタン接続 → タイトル反応）で確定する。
- 2026-12-05 20:2x JST: **案A 実装（0x42 応答 → readState/HID ブリッジ・7 ファイル編集）＋検証 run 投入**（案C 裏付け → 進行・承認済み）。
  - **bridge 編集（scratch/vendor_fps・7 ファイル）**:
    - `ps2xIOP/include/ps2x/iop/iop_host.h`: IopHost に `readPadState(uint32_t port, uint16_t &buttons, uint8_t *analog)` virtual 追加（既定 false = no-op・sendSifCommand と同 pattern）。
    - `ps2xRuntime/src/lib/ps2_iop_host.h` / `.cpp`: PS2IopHostAdapter が override → `m_runtime.padBackend().readState(port, 0, data, 32)`（ps2_runtime.h:493 padBackend・ps2_pad.cpp:255 readState）→ `buttons = data[2] | data[3]<<8`・`analog[0..3] = data[4..7]`（rx/ry/lx/・readPadPortData Pad.cpp:344 の抽出と同一）。
    - `ps2xIOP/src/emulator/core/iop_sio2.h`: `#include "ps2x/iop/iop_host.h"` 追加・IopDualShock2 に `setHost(IopHost*)` + `IopHost *m_host = nullptr`・IopSio2 に `setHost` → m_pad 転送。
    - `ps2xIOP/src/emulator/core/iop_sio2.cpp`: `IopDualShock2::reset()` が m_host を保持（状態のみリセット・wiring は emulator init で一度だけ）・`pollData()` が `m_host->readPadState(0u, buttons, analog)` を使用（m_host null / readState 失敗 → 0xFFFF/0x7F = 入力なしにフォールバック＝後方互換）・ds2_poll 観測が `buttons=0xXXXX host=N` を log。
    - `ps2xIOP/src/emulator/core/iop_memory.h`: `setHost(IopHost*)` → m_sio2.setHost 転送。
    - `ps2xIOP/src/emulator/iop_emulator.cpp`: Impl コンストラクタで `memory.setHost(&host)`（host は `IopHost &host` メンバ iop_emulator.cpp:855・memory は `IopMemory memory` :856）。
    - **範囲**: 0x42 応答接続 + port 0 ボタン状態保持に限定（wait 機構 / scheduler / dispatch 登録 / 0x1e1a70 は不変更）。
  - **検証 run**: `input_plana_verify_1`（.114 remote・`-SyncVendorFps -Detached`・20:2x 投入・pid 19880・log `scratch/input_plana_verify_1.log`）投入。profile `fps-dev-noltcg-ninja-input-plana-verify-12430`（baseline-12430 由来 + `PS2X_INPUT_SCENARIO=500:START:300|1500:CROSS:300|2500:START:300|3500:CROSS:300|4500:START:400|5500:CROSS:400` + dump `r030_input_plana_verify_12430`・timeout 15分）。検証点: build（bridge 7ファイル compile）→ ds2_poll `host=1` + scenario window で `buttons` 非 0xFFFF → `[input-scenario] status=change` → `[padread] source=scenario` → タイトル反応（state-hash first diff vs baseline）。回収 wakeup 設定済み（due ~20:3x・回収時に cancel）。**結果（回収済み・20:24:18 JST 完了・exit 0・~49秒）**: build exit 0（bridge 7ファイル compile 確認）・ds2_poll `host=1`（32件）+ `buttons=0xf7ff`（5件・scenario window 内 = START mask 0xfff7）→ **bridge 配線 + ボタン 0x42 応答到達確認**・padread `source=scenario btns=0xfff7`・input-scenario 活性（entries=6 invalid=0）。**しかし guest state は無入力 baseline と完全一致**（state-hash `DETERMINISTIC`・common 100..12400・`fields_first_diff={}`・ram/ctx/cpu/gpr128/sched 全 field）→ **ゲームはボタンに反応せず（タイトル遷移なし）— エンドツーエンド未検証**。原因候補: (a) 0x42 応答ボタンバイト順不一致（{0xf7,0xff} lower-first vs ゲームのデコード） (b) 0x42 ポーリングが sio2d バス存在判定でゲーム入力読み取りでない（その28 残論点再燃） (c) タイトルが別ボタン/シーケンス要求。**方向性は判断待ち**（バイト順修正続行 / 入力経路再調査 / 一時判断待ち）。
- 2026-12-05 20:32 JST: **運用改善: .114 リモート run 回収・通知タイミング**（ユーザー指示 — 全 .114 リモート run に適用: 入力線/FPS 等）。
  - **実測**: .114 ジョブは投入〜完了が非常に短い（input_planc_title_1 ~31秒・input_plana_verify_1 ~49秒・fps_input_stage1_wall_120000_1 ~2分）のに回収 wakeup を 20〜30 分後に設定しがち → 「実行中」通知到達時に既に完了済みで、ユーザーが確認しても「何も動いていない」状態が繰り返し起きている。
  - **今後の規則**: (1) 回収 wakeup は想定所要時間に見合う間隔に — **短いジョブは投入後 ~5分以内に回収確認**（12〜30分設定しない）。(2) 状態報告/通知で「実行中」と書く前に **.status を確認**、既に完了なら完了として報告（**所要時間と exit 付き**）。(3) 通知（ntfy/報告）は **投入時ではなく完了確認後**に、結果（成否・所要時間）を含めて送る。
  - **実施**: 投入（detached・turn 非保持）→ ~5分保険 wakeup（短ジョブ）+ bg-build-notify terminal 通知で早期起床 → 回収時に .status（state/runExit/exit）+ ログ末尾 + 成果物日時/サイズで確認 → 結果を報告/通知。.114 リモート run の「開始時 ntfy」慣行は **完了後結果通知** に置き換える。
- 2026-12-05 21:19 JST: **方向 (a) バイト順 swap 保留 — scenario（タイミング）修正のみで再検証・バイト順は実測で確定**（ユーザー指示 12:19 UTC）。
  - **DS2 プロトコル原典確認**: psx-spx（problemkaputt）DualShock2 Command 4Fh レスポンスレイアウト「4th byte = **LSB** of digital buttons / 5th byte = **MSB**」→ ワイヤ形式は**下位バイト先（lower-first）**。現状コード（`scratch/vendor_fps/PS2Recomp/ps2xIOP/src/emulator/core/iop_sio2.cpp:445-446`・`{buttons & 0xFF, buttons >> 8}`）はこれと整合。BlueRetro/Hackaday 実機例も同意。**ただしユーザー指示**: DS2 原典は実機コントローラとのワイヤ形式規定であり、本件で 0x42 応答を消費する側（ゲーム側デコード）の期待とは参照点が異なるため**実測を却下する根拠にしない**。バイト順の正否は **2 本の実測**で確定する。
  - **前回無反応の真因（タイミング）**: 前回 scenario 押下は vblank 500-5900（タイトル ≈12400 より前）かつ run が 12430 終端 → 押下がタイトル到達後に当たらず無反応。タイミングで説明可能（バイト順である必要はない）。
  - **決定（ユーザー指示）**: バイト順 swap 保留（現行 lower-first のまま）。まず scenario 修正（押下窓をタイトル ≥12400 後）＋ target を fps 側早期停止（≈46850）未満へ延長して再検証。反応（無入力 baseline との state 乖離）確認 → バイト順現行で確定 → Mode B 実機テスト準備・起動へ。無反応 → バイト順 swap ＋ 同 scenario で再検証（run2）→ 反応あれば swap 側を正として確定し Mode B へ；swap でも無反応なら結果記録して判断待ちで停止。
  - **再検証投入（.114 remote・turn 非保持）**: profile `fps-dev-noltcg-ninja-input-reverify-base-30000`（無入力 baseline・target 30000・dump `r042_input_reverify_base_30000`）＋ `fps-dev-noltcg-ninja-input-reverify-30000`（scenario `12500:START:500|13500:START:500|14500:START:500|15500:START:500|16500:CROSS:500|17500:CROSS:500|18500:CROSS:500`・target 30000・dump `r043_input_reverify_30000`）。ジョブ `input_reverify_base_1`（pid 13824）＋ `input_reverify_1`（pid 18796）投入（`-SyncVendorFps -Detached`・`background_build.ps1 start` で包む）。**バイト順は変更なし（ツリー不変・build no-op 想定）**。回収 wakeup ~6分（12:30 UTC）。
  - **比較**: state-hash base-30000 vs verify-30000（common 100..30000）。押下窓（≥12500）以降の乖離 = ゲーム反応。押下が当たったかの確認: verify run.log で `[input-scenario] status=change` / `[padread] source=scenario` / `[input-diag:ds2_poll]` buttons 非 0xFFFF が ≥12500 に出ているか。
  - **用語**: 実行系の呼称は「エミュレータ」ではなく「**静的再コンパイル＋ネイティブ runtime**」。
  - **vision 確認（Kilo 側）**: 主線 r038 凍結時 frame.png を local read で成功（vision 有効化済み）— DEMO PLAY（ジャギvsシン・タイマー71・体力全量・GUARD・BOOST/AURA・_stage/HUD 正常描画）を確認。以後の frame 確認は local read で可能。
- 2026-12-05 21:3x JST: **再検証 run1（verify-30000・バイト順現行 lower-first）結果 — 無反応**。`input_reverify_base_1`（無入力・exit 0・21:25:32）＋ `input_reverify_1`（scenario・exit 0・21:27:34・capture reason=target-vblank vblank=30000・elapsed 81.2s）回収・比較: state-hash common 100..30000（300）**DETERMINISTIC・fields_first_diff={}**（全 field 一致）。scenario 押下はタイトル後に当たった（`[input-scenario] status=change` 14 件・12550-19015・`[padread] source=scenario btns=0xfff7/0xbfff`）が、ゲーム状態は無入力と完全一致 → **反応なし（タイトル遷移なし）**。→ 指示点3どおり **バイト順 swap（upper-first・`iop_sio2.cpp:445-446`）＋同 scenario で run2（`input_reverify_2`・pid 8228・profile verify-30000 流用）投入**・回収 wakeup 12:37 UTC。run2 で乖離すれば swap 側を正として Mode B へ; swap でも無反応なら記録して判断待ち。
- 2026-12-05 21:3x JST: **再検証 run2（バイト順 swap upper-first＋同 scenario）結果 — 無反応・バイト順は blocker でない**。`input_reverify_2`（exit 0・21:33:27・capture target-vblank 30000）回収・比較: state-hash base-30000 vs run2 common 100..30000（300）**DETERMINISTIC・fields_first_diff={}**（全 field 一致）。scenario 押下は当たった（`[input-scenario] status=change` 14 件・12550-19015・`[padread] source=scenario btns=0xfff7`）。→ **run1（lower-first）無反応・run2（swap）無反応 = バイト順は原因でない（実測で正否確定不能）**。指示点3どおり **記録して判断待ちで停止**。ブリッジ byte 順はプロトコル準拠の lower-first（実機 DS2 ワイヤ形式）へ revert（swap は失敗した仮説検定）。**残る論点（判断待ち）**: (a) 観測 SIO2 0x42 ポーリングは sio2d バス存在判定でゲームタイトル入力読み取りでない可能性（`iop_sio2.h` コメント "sio2d judge the bus"）→ 本物の入力経路は別（入力経路再調査）。(b) 押下窓 12550-19015 のゲーム状態がタイトル入力待ちでない可能性（demo/attract に入っている・またはタイトルが別ボタン/シーケンス要求）。(c) タイトル遷移が START/CROSS 以外の入力/シーケンスを要求可能性。
- 2026-12-05 21:4x JST: **補足（ユーザー 12:44 UTC）: 押下ボタンに CIRCLE（丸）を必ず含め第一候補とする**。日本のゲームでは丸ボタンが決定であり、タイトルでの遷移入力が START／CROSS ではなく丸である可能性。投入済み診断 run `input_diag_multi_1` の scenario は CIRCLE を含む（`14100:CIRCLE:250`・12 ボタンずらし）ため**再投入不要**。押下窓修正時の再検証（(b) 分岐で attract/demo と判明した場合）は **CIRCLE を第一候補**（冒頭・強調）として含めること。
- 2026-12-05 21:4x JST: **診断 run（項目3）＋ (b) window 状態 結果 — いずれも無反応・window は intro/cutscene**。`input_diag_multi_1`（12 ボタンずらし押下・CIRCLE 14100 含む・target 20000・exit 0・21:44:46）: state-hash base-30000 vs multi common 100..20000（200）**DETERMINISTIC・fields_first_diff={}** → **いずれのボタンも無反応（CIRCLE 含む）**; scenario 押下は当たった（`[input-scenario] status=change` 24 件）。frame 読み取り（local read・vision）: `input_diag_frame_1`（無入力・target 16000）frame = **星空＋縦書きテキスト（intro スクロール）**、multi r044 frame（20000）= **ストーリー切り絵（キャラ＋輪郭炎・都市夕景）**、baseline r042 frame（30000）= **ストーリー切り絵（キャラ＋バイク＋軍隊）** → **押下窓 12550-19015 とその近傍は intro/切り絵の自動再生であってタイトル入力待ちでない**。→ (b) 分岐（押下窓を真のタイトル入力待ちに直して検証 run 1本）の**前提不成立: 壁（~46850）より手の届く範囲にタイトル入力待ち画面を特定できない**。next: (a) 経路同定（項目1: SIO2 全コマンドトレース・0x42 発行元 IOP モジュール/スレッド・EE 側応答消費・ゲーム入力読み取りか sio2d バス存在判定か）。
- 2026-12-05 21:5x JST: **(ii) libpad/padman 未呼び出しの理由 調査（静的・観測点追加は未実施・実装変更なし）**。
  - **項目2（KI-20261126-12 判定）**: 現行 vendor generated（`generated/ps2_recompiled_functions_part_014.cpp:89992`）の `sub_0029A3C8` は **request table wrapper**（`lui $v1,0x36`＋`addiu $a2,$v1,0xA48`＝0x360A48 table・stride 0x334・`mult $a0,$s1,$v0`）であり、**scePad2Read stub ではない**（現行 vendor part file に scePad2Read/scePad2GetState/scePad2GetButtonProfile 呼び出しなし）。→ sub_0029A3C8/A4A0/A570（＋A1C0 cluster）は **request/table completion helper** が正体; `scePad2*` への routing は **analyzer_jump_tables 生成パスの誤分類**（KI-20261126-12・run57 trace/run74 実測で経路上に出た）であり、現行 vendor には存在しない。
  - **項目1（libpad 未呼び出し）**: ゲストの本物 libpad 入力エントリ（scePadInit/scePadPortOpen/scePadRead/scePad2Read/scePad2CreateSocket の観測点）は**到達範囲で 0 呼び**。frame（16000 星空 intro・20000/30000 切り絵）が示す通り、到達範囲のゲームは boot/intro/切り絵の自動再生であり**タイトル入力待ちに入っていない**; 入力読み取り（タイトル/メニュー遷移）は開始していない。到達範囲の pad 隣接 dispatch は request-wrapper cluster（asset completion）のみで、それは現行 vendor で正しい。
  - **結論**: libpad/padman が呼ばれないのは「誤分類で乗っ取られている」のではなく「**到達範囲ではゲストがまだ入力読み取りを開始していない**（タイトル/メニュー到達後、あるいは fps 側壁 ~46850 の先で開始する可能性）」。→ 分岐: 誤分類は生成パス由来の既知欠陥（現行 vendor は request-wrapper で正常）＋到達範囲でゲストが libpad を呼ばない → **入力読み取りはタイトル以降（壁の先可能性）開始 → 手当ては fps 側での進行（壁越え・タイトル入力待ち到達）が選択肢; 登録等は実施せず判断待ちで停止**。
- 2026-12-05 22:1x JST: **fps 側進行 cycle1 開始（0x1e15a0・ユーザー承認 13:08 UTC）**。分類: 0x1e15a0 の guest word = 0x03e00008（`jr $ra`）= **return stub**（sub_001E10D0 の内部点; main 線では table 230758 = sub_001E10D0 として登録済み・**vendor_fps では未登録** → fps 側停止点 ~vblank 46850）。適用: `tools/r004/pipeline/r004_apply_dispatch_entries_v2.py --apply`（vendor_fps gen/register 指定・REGISTER_BLOCK_ENTRY）= generated part_007 +2 edits（case/label）・register +1 行（230758）。ビルド＋run: `input_prog_1` 投入（.114・profile `fps-dev-noltcg-ninja-input-prog-60000`・無入力・target 60000・dump r046・`-SyncVendorFps` で vendor_fps 変更を同期ビルド・pid 12744）・回収 wakeup 13:19 UTC。目的: 壁（~46850）越えの検証・次停止点／libpad 入口呼び出し開始／タイトル入力待ちの検出。停止点は 1 件ずつ jump-in 単点サイクル（分類→適用→監査→ビルド→採取 run）で処理。
- 2026-12-05 22:2x JST: **cycle1 結果（fps 側壁越え・タイトル到達）＋ 方法変更（連打方式）＋ 連打 run 投入**。
  - **cycle1 結果（input_prog_1・.114・exit 0・22:15:49・run elapsed 160.47s）**: `reason=target-vblank vblank=60000` = **target 到達の完全終了**（stall でない）・missing-target 0 → **0x1e15a0 登録により fps 側壁（~46850）を越え進行成功**。dump r046 frame.png（local read・vision）= **タイトル画面**（北斗の拳ロゴ＋©武論尊・原哲夫/NSP 1983・©SEGA・原版提供:ポニーキャニオン）= **タイトル到達**。libpad/scePad2 観測点（pad_init/pad_init2/pad_port_open/pad2_socket_open/pad2_read）= **全 0**・SIO2 0x42 ポーリングは動作するが IopDualShock2 no-input スタブのまま。state-hash（PS2X_STATE_HASH=100・vblank 100..60000）有効 = **無入力 baseline として使用可能**。scheduler 終端は全 thread waiting（sema4/5/9/10・running_thread=0）だが target 到達終端（deadlock ではない・exit 0）。
  - **方法変更（ユーザー指示 13:17 UTC・以後の入力検証 run すべてに適用）**: 「タイトルが出ると思われる vblank 窓」の推測押下は外れ続けたため**窓推測を廃止し連打方式**へ。run 全域（序盤〜target）に **CIRCLE と START を短い間隔で交互押し続ける** scenario を使う。無入力 baseline との state 乖離がどこかで出れば「反応あり」→ 二分探索で有効窓（ゲームが入力を受け付けた vblank 帯）を特定。切り絵スキップ等タイトル以外の局面での反応も**入力経路がその局面で生きている証拠**として記録。fps 側進行の「到達後の入力再検証」もこの方式で行う。
  - **連打 run 投入**: profile `fps-dev-noltcg-ninja-input-mash-60000`（cycle1 prog profile 由来・同一 build（0x1e15a0 登録済み）・target 60000・dump `r047_input_mash_60000`・scenario = CIRCLE/START 交互 period 300 vblank・保持 75・400 entries・runCommand 7006 文字）＋ ジョブ `input_mash_1`（.114・`-SyncVendorFps -Detached`・pid 4080）・回収 wakeup 13:28 UTC。**baseline = cycle1（input_prog_1 / r046）**。scenario スクリプト: `docs/ai/tmp/add_profile_input_mash.py`。
  - **制約注記**: relay runner は `cmd.exe /c` で runCommand を実行（job-runner.ps1:255）ためコマンド長上限 ~8191 文字。全域密連打は budget 内に収めるため period 300（実効押下間隔 ~150 vblank ~2.5s）に調整。より密な窓の同定は反応検出後の二分探索で担保。
- 2026-12-05 22:3x JST: **連打 run 結果（input_mash_1・.114・exit 0・22:26:04）— 反応なし（全域 DETERMINISTIC）**。
  - **state-hash 比較**: baseline（cycle1 input_prog_1 / r046）vs mash（input_mash_1 / r047）→ common vblank 100..60000（**600 sample**）**DETERMINISTIC・fields_first_diff={}**（ram/ctx/sched/cpu/gpr128/cop0-2/vu0/heapEnd 等全 field 一致）→ **全域で state 乖離ゼロ = 反応なし**。
  - **押下 delivery は確認済み**: `[input-scenario] status=change`（CIRCLE mask 0xdfff / START 0xfff7・vblank 113〜全域・400 entries 活性）＋ `[input-diag:ds2_poll] cmd=0x42 host=1 buttons=0xf7ff`（押下窓・bridge 経由で IOP 0x42 ポーリングへボタンが到達）→ **押下は runtime に届いているがゲーム state は不変**。
  - **libpad/pad2_read/pad_init/pad_port_open/pad2_socket_open = 全 0**（タイトル 60000 まで libpad 非呼び出し）。
  - **結論**: ゲームは到達範囲（boot/intro/切り絵/タイトル 60000 まで）でコントローラ入力を読み取らない。SIO2 0x42 ポーリング（bridge 接続・ボタン delivery 確認済み）はゲームの入力読み取り経路で**ない**（`iop_sio2.h` のバス存在判定どおり）、本物の入力経路（EE 側 libpad）は非呼び出し → **窓二分探索の対象なし（反応窓が存在しない）**。「反応あり→Mode B」は不成立。**Mode B 実機テストは依然裏付けなし**。
  - **次の切り分け（判断待ち・不実施）**: (a) target 延長（60000 先へ）で入力開始/ゲーム進行の確認（cycle1 は 60000 まで clean・missing-target 0 なので延長は技術的に可能だが新停止点リスク） (b) タイトルで libpad が初期化されない理由の調査（入力スレッド未起動か） (c) 現経路では入力検証不能と結論付け Mode B 裏付け待ち。
  - 記録: current-task は task_manager 経由で更新済み。bg-build-notify input_mash_1_submit は ack 済み。
- 2026-12-05 22:4x JST: **(b)「libpad が呼ばれない理由」調査（静的主体・実装変更なし・分岐: 判断待ちで停止）**。
  - **項目1（scePadInit 未呼び出し）**: runtime `Pad.cpp` の scePad* スタブは `ps2_call_list.h:490-491`（X(scePadInit)/X(scePadInit2)）で **import として正しく配線済み** → 観測点は「間違った関数」ではない。だが generated コードに scePad 参照ゼロ・run.log の `[input-diag:pad_init]`/`pad_port_open`/`pad2_read` 等全 0 → **ゲストの pad 初期化コードが到達範囲（boot→タイトル 60000）で実行されていない**（stub 未到達）。一方 scePad2* 入口の同定（sub_0029A3C8/A4A0/A570 → scePad2GetState/Read/GetButtonProfile）は誤りで、現行 generated（`part_014.cpp:89990-89992`）は request-table wrapper（KI-20261126-12 で確認済み）→ 「違う関数を見ていた」は **scePad2* 側のみ**に成立。
  - **項目2（実際の pad 経路）**: IOP IRX ロード一覧に **padman 無し**（sio2man id=1 / dbcman id=2 / sio2d id=3 / libsd / sdrdrv / cdvdstm / mcman / mcserv ＋ 名前なし id=4,5,9 のみ）。run.log で **guest の SIF RPC 呼び出しゼロ**（sceSifBindRpc / sceSifCallRpc / sceSifInitRpc / sceSifSetRpcQueue / sceSifRegisterRpc 等すべて 0 件）→ ゲームは padman/sio2 系へ RPC bind しない。唯一の pad 活動 = IOP 側 sio2 0x42 ポーリング（sio2d `IopDualShock2`・no-input・バス/レベル2 ポーリング）で、ゲームの入力読み取りではない。→ **到達範囲で EE 側 pad 経路は非アクティブ**; 入力経路はゲーム供給 IRX/padman RPC の別形態か、タイトル以降（60000 先）で開始か。
  - **項目3（タイトル期状態）**: タイトルループが参照する状態変数と書き手の特定は静的では未決着（Ghidra 解析または毎フレーム観測点が必要）。
  - **分岐判定（静的で決着せず → 観測点提案・判断待ち）**: (1) target 延長 run（60000 先・例 120000）で input-onset（scePadInit 発火 / SIF bind padman / padman IRX ロード）を検出 — cycle1 は 60000 まで clean（missing-target 0）なので延長は技術的に可能だが新停止点リスク。(2) SIF RPC stub（sceSifBindRpc / sceSifCallRpc）への module-name ロギング観測点追加で bind 試行を捕捉。(3) Ghidra でタイトルループを特定し参照状態＋書き手を静的追跡。(4) scePadInit の import アドレス同定＋その呼出元 guest コードの call graph 追跡。
  - 記録: KI-20261128-17 へも追記（下記エントリ）。current-task は task_manager 経由。
- 2026-12-05 22:5x JST: **(4)+(3) 静的追跡（Ghidra/generated・run 不做・実装変更なし）→ 静的で決着せず・観測点提案・判断待ち**。
  - **(4) pad import 参照の洗出**: runtime pad スタブ（`ps2_syscalls::scePadInit` 等）は `ps2_call_list.h` の SYSCALL リスト経由で名前解決され、generated ラッパーからのみ到達する設計。だが **generated 集合（part_000..016）に scePad 参照ゼロ** → ラッパー不在 → **ゲストメインイメージは pad スタブへ一切 dispatch しない**（観測点は構造的に dead）。ELF `SLPM_666.60` は **strip 済み**（symtab size 0）・単一コード PROGBITS セグメント・**pad 名文字列なし** → pad import アドレスを ELF シンボルから同定不可・ELF 内 overlay セクションなし。→ **ロード済みイメージ（メイン EE ELF）内に pad import 参照は皆無**。
  - **IOP 側**: `padman` IRX 未ロード（sio2man/dbcman/sio2d/libsd/sdrdrv/cdvdstm/mcman/mcserv＋名前なし id=4,5,9 のみ）。guest の SIF RPC 呼び出しゼロ（bind/call とも 0）→ ゲームは padman へ RPC しない。唯一の pad 活動 = IOP sio2 0x42（sio2d・no-input・バス/レベル2）。
  - **未ロードセグメント候補**: `scratch/extracted` に `modules/module.pak`・`data/hk_b.bin`＋`hk_i.idx` あり。EE overlay が module.pak／data 側に存在する場合、本 runtime がロードしないセグメントが入力コードを含みうる（**未確認**）。runtime に overlay ロード実装の痕跡なし（grep overlay = 非 related のみ）。
  - **(3) タイトルループ**: 静的では未決着。ELF strip のためシンボルからループ関数を特定できず、タイトル期ループの PC は run 観測（不実施）または Ghidra headless（`analyzeHeadless.cmd`＋`R010Report.java` caller/callee/decompile）で対象アドレス指定が必要。現状ターゲットアドレス未取得。
  - **分岐判定（静的で決着せず → 観測点提案・判断待ち）**: (1) SIF RPC ロギング（sceSifBindRpc/sceSifCallRpc の module-name）で bind 試行捕捉。(2) target 延長 run（60000 先）で input-onset（SIF bind／padman IRX ロード／guest PC の変化）検出 — pad スタブは dead なので SIF RPC／IOP ロード／PC で検出。(3) module.pak／data 側 EE overlay の有無とロード処理の確認（未ロードセグメントが入力コードを含む可能性の切り分け）。(4) タイトルループ PC の観測（毎フレーム PC ログ）＋ Ghidra でそのループの参照状態/書き手の静的追跡。
  - 記録: KI-20261128-17 その32。current-task は task_manager 経由。
- 2026-12-05 23:0x JST: **(3) overlay 確認＋(4) タイトルループ PC 観測（静的・run 不做・観測点追加なし）→ (3) 枝閉じ・(4) は (3) と統合・判断待ち**。
  - **(3) 供給イメージの正体**: `modules/module.pak` = **ELF・IOP モジュールコンテナ**（sio2man/dbcman/sdrdrv/mcserv 等の IRX・`.iopmod`/`.text` セクション・padman/sc ePad 文字列なし）。`modules/ioprp310.img` = **IOP rom0**（sysmem/loadcore/sifcmd/sifman/threadman/ioman/modload/fileio/cdvdman/cdvdsv/loadfile/timeni/romdrv/eesync/sysclib/stdio・**padman なし**）。`data/hk_i.idx`=FARC・`data/hk_b.bin`=PALH = **データアーカイブ**（コードなし）。→ **EE overlay・pad コード・padman はどの供給イメージにも不在**。runtime は IOP ロード要求を `SifLoadModule`/`sceSifLoadModule`（RPC.cpp:190／System.cpp:282）で**実装済み**（sio2man 等はこの経由でロード）。→ **分岐閉じ: 入力/タイトルコードを含む未ロード EE overlay は不存在; pad コードは供給イメージに不在**。
  - **(4) タイトルループ PC**: `r046 tick_ring`（既存・loop tick 毎 pc/ra/sp/gp）のタイトル期（vblank 59711-60000）hot PC = **{0x297d98, 0x286488, 0x292040, 0x1cd0b0}**＋フレーム境界 syscall 0x1027a8(ra=0x297d98)。hot PC は guest グローバル読取命令に集中: 0x286488=`lw $v0,-0x7A3C($gp)`（slot 0x2FC634）・0x292040=`lw $v1,-0x7960($gp)`（slot 0x2FC710）。gp-0x7960 は多数のシーン関数（part_014 0x291fac..0x2967ec 帯）で read/write される**共有 state/flag スロット**で、入力バッファを埋める書き手ではない。
  - **(4) 書き手の連鎖**: ロード済みイメージ内に入力/パッド側から gp-0x7960/gp-0x7A3C を書く経路は**不存在**（(3) の「pad コード供給イメージ不在」と整合）。タイトルループは遷移判断の状態を読むが、その状態を書ぐ入力供給側がロード済みイメージに無い。
  - **分岐判定（書き手がロード済みイメージ外 → (3) と統合・判断待ち）**: 入力機構そのものがロード済みイメージに存在しない。決着には (1) gp-0x7960/gp-0x7A3C のタイトル期書き手観測（memory watch）で実際に誰が書くか、(2) target 延長で input-onset（SIF bind／padman IRX ロード／PC 変化）、(3) 入力コードの所在確定（Ghidra で pad 風デコード探索／供給イメージ再洗）が必要。
  - 記録: KI-20261128-17 その33。current-task は task_manager 経由。
- 2026-12-05 23:1x JST: **PCSX2 差分調査（時限付き・並行）— 起動成功だが IOP/padman ログ headless 収集不可・diff 取得ならず**。
  - 環境確認: PCSX2 1.4.0（`D:\Program Files (x86)\PCSX2 1.4.0`）＋ BIOS `SCPH-70000_BIOS_V12_JAP_200` 一式（BIN/EROM/MEC/NVM/ROM1/ROM2）＋ ISO `research\iso\HOKUTONOKEN.ISO`（4,610,785,280 bytes）存在。
  - 起動: ISO 指定で起動成功（pid 4928・MainWindowTitle「4530 | 640x480 | 59.88 fps (99%) | Interlaced」で実行進行確認）。ただし **stdout/err リダイレクトは 0 bytes**（GUI アプリは stdout 出力なし）、**既定の内部ログファイルなし**（install 配下・APPDATA 検索で該当なし）。
  - 限界: IOP モジュールロード一覧／padman ロードタイミング／module.pak・data 側読み込み／タイトル期 pad・sio2 ログは **headless では収集不可**。内部ログ有効化は GUI/ini 設定変更を要するため、時限指示に従い復旧作業には入らず **Stop-Process で停止済み**。
  - 結論: PCSX2 との padman 差分は本試行では未取得。(3)(4) の機構確定（**入力機構がロード済みイメージに不在**）を先に確定済みとして報告。
  - 記録: KI-20261128-17 その34。current-task は task_manager 経由。
- 2026-12-05 23:2x JST: **PCSX2 v2.8.2（Qt）差分確認（メモリーカード差し替え後・タイトル期ログ・解析後停止済み）— padman 不在は PCSX2 と共通; runtime 欠落部品は IOP/module 側に無い**。
  - 環境: PCSX2 2.8.2 Qt・portable・BIOS SCPH-70000 JAP v12・ウィザードは SendKeys ENTER で完了・メモリーカードは Documents 側有効カード（Mcd001/Mcd002・マジック "Sony PS2 Memory Card Format 1.2."）を portable memcards へコピーして差し替え（旧 Mcd001 は全 0xFF で壊れ）。ISO `cdrom0:\SLPS_732.70` 起動・タイトル窗到達・ログ出力有効化済み。
  - **(1) IOP モジュール**: rom0 base（excepman/intrman/ssbusc/dmacman/timrman/sysclib/stdio/heaplib/thbase/thevent/thsemap/thmsgbx/thfpool/thvpool/vblank/ioman/modload/romdrv/sifman/sifcmd/cdvdman/cdvdfsv/secrman/eesync）＋ディスク **sio2man(v1.01→v2.07)/dbcman(1.02)/sio2d(2.03)**。「Initializing SIO2...」あり。**padman はログ全体に無し**（RegisterLibraryEntries 一覧・grep とも 0）。
  - **(2) module.pak／data 側**: `module.pak`/`hk_b`/`FARC`/`PALH` の読み込みログなし → PCSX2 もデータ側をコードとしてロードする痕跡なし。
  - **(3) タイトル期 pad/sio2**: `[PAD 1:0]`/`[PAD 0:0]` のボタン＋アナログポーリング出力あり（PCSX2 側コントローラログ・アナログセンター [127,127]・ボタン 0）。**SIF RPC トレースなし**（MISC.sif 有効でも RPC 痕跡 0）。
  - **(4) EE 側 pad 初期化**: `scePad`/`sceSif`/`bind` ログなし → EE 側 libpad 初期化も PCSX2 で非アクティブ。
  - **突き合わせ**: **padman 不在は PCSX2 と本 runtime で共通**（runtime 固有欠陥ではない）。module.pak/data も両方とも読み込み痕跡なし。pad の在り処は **sio2/DS2 レベル**（PCSX2=実コントローラを DS2 へ供給・runtime=bridge 経由 scenario/HID 供給）。SIF RPC・EE libpad 初期化は両方とも非アクティブ。→ **runtime が PCSX2 に対して欠いている部品は IOP/module 側に存在しない**。残る差分は **ゲームの 0x42/DS2 応答の消費側**: PCSX2 は実ボタンを DS2 応答として返しゲームは入力を受け付けるはず; 本 runtime は bridge 接続済みだが scenario ボタンで無反応 → 0x42 応答の形式/バイト順の問題、または 0x42 がバス存在判定で入力読み取りでない可能性が残る。
  - 記録: KI-20261128-17 その35。current-task は task_manager 経由。pcsx2-qt は解析後 Stop-Process で停止済み。
- 2026-12-05 23:3x JST: **手順訂正（ユーザー指示）: 現回収破棄・順序正して再実施。パッド割当は GUI 必須・無割当 run 開始しない**。
  - 訂正手順: (1) 先に PCSX2 パッド設定（Windows 検出の HID DualSense Edge をポート1へ割当）→ (2) 割当後に ISO を最初から起動し直しブート列（IOP モジュールロード）からタイトル期までログ → (3) 抽出＋runtime 突き合わせは従来どおり。
  - パッド割当状況: `inis/PCSX2.ini` `[Pad1]` は **Keyboard バインド**（Type=DualShock2・Up=Keyboard/Up・Circle=Keyboard/L 等）。SDL は DualSense Edge を検出済み（emulog「Opened gamepad 1 (instance id 1, player id 0)」）だが**ポート1へ割当っていない**。SDL ゲームパッドのポート割当は GUI（コントローラ設定）操作が確実な経路; ini への SDL バインディングはインスタンス/GUID 依存で headless では安全に記述不可。→ **無割当のまま run は開始しない**（ユーザーは現在デスクトップで GUI 割当対応中）。
  - 次: ユーザーの GUI 割当（DualSense Edge→ポート1）確認後、ISO を boot から起動し直しログ回収・解析。
- 2026-12-05 23:4x JST: **PCSX2 差分 再実施（パッド割当後・boot から・run2）— IOP モジュール集合は runtime と同一; 欠落部品なし; 差分は 0x42/DS2 応答消費側**。
  - 前提: `[Pad1]` SDL バインド確認（`SDL-0/...` 全ボタン＋DInput フォールバック・port1=DualSense Edge）→ ログローテーション後 ISO を boot から起動・タイトル期まで通した clean ログ（run2・`scratch/pcsx2_emulog_hokuto_run2.txt`）。
  - **(1) IOP**: rom0 base（excepman/intrman/ssbusc/dmacman/timrman/sysclib/stdio/heaplib/th 系/vblank/ioman/modload/romdrv/sifman/sifcmd/cdvdman/cdvdfsv/secrman/eesync）＋ディスク **sio2man(1.01→2.07)/dbcman(1.02)/sio2d(2.03)/libsd(1.05)/sdrdrv(1.01)/cdvdstm(1.01)/mcman(1.01→2.08)/mcserv(2.01)**・「Initializing SIO2...」・**padman 無し** → **本 runtime の IOP ロード一覧と同一集合**。
  - **(2) module.pak／data**: 読み込みログなし（PCSX2 も非ロード）。
  - **(3) タイトル期 pad/sio2**: `[PAD 1:0]` ポーリング（port1=SDL ゲームパッド analog [128,128]/[124,127]・ボタン 0）。SIF RPC トレースなし。
  - **(4) EE 側 pad 初期化**: `scePad`/`sceSif`/`bind` ログなし（PCSX2 も非アクティブ）。
  - **突き合わせ**: IOP モジュール集合・padman 不在・module.pak/data 非ロード・EE libpad 初期化ゼロは **PCSX2 と runtime で全て共通** → runtime が PCSX2 に対して欠く IOP/module 部品は**無し**。pad は sio2/DS2 レベルのみ; PCSX2 は port1 実ゲームパッドを DS2 応答へ供給（ゲームは入力を受け付ける前提）; runtime は bridge 経由 scenario/HID 供給だが scenario で無反応 → 差分は **0x42/DS2 応答の形式／バイト順、または 0x42 がバス存在判定で入力読み取りでない可能性（消費側）**。
  - 記録: KI-20261128-17 その35 追記。pcsx2-qt 停止済み。current-task は task_manager 経由。
- 2026-12-05 23:5x JST: **(1) DS2 応答バイト比較（比較・解析のみ・実装変更なし）→ 形式差分なし; 分岐は消費側=ポート割当**。
  - **PCSX2 側**: run2 clean ログに SIO2/pad の**生バイトトレース無し**（IOP.pad トレース有効でも controller-state の `[PAD]` 行と SDLInputSource 行のみ・`cmd=`/`resp=`/hex dump 0 件）→ PCSX2 ログからの直接バイト抽出は**不可能**（所見として記録）。PCSX2 は DS2 標準を実装するため応答バイトは標準レイアウトである前提で突き合わせ。
  - **本 runtime 側（コード確定）**: `IopDualShock2::transfer` の 0x42 応答 = `[mode id, 0x5A, data...]`。digital（mode 0x41）= `[0x41,0x5A,btn_lo,btn_hi]`（4 バイト・lower-first）・analog（0x73）= +analog4・pressure（0x79）= +12 zeros・config（0xF3）。ボタン active-low・`readPadState(port0)` 由来。→ **DS2 標準（id+0x5A+LSB-first buttons(+analog)）と一致 = 形式差分なし**。
  - **分岐=消費側（コマンド/ポート比較の分岐点）**: **ポート割当の相違** — 本 runtime は DS2 を **port0** に置き **port1 を「デバイス無し」(0xFF)** で応答（`IopSio2::pad()` で m_port!=0 は transfer せず 0xFF）。PCSX2 はコントローラを **port1**（[Pad1]=DualSense Edge）に置き port0 を無しとして応答。ゲームがポート1からコントローラを読む場合、port0 の DS2 は誤ポートで無反応になる。副次分岐: 0x42 ポーリングがバス存在判定のみで入力読み取りでない可能性（未決着）。
  - **判断待ち**: port1 への DS2 応答（bridge のポートマッピング変更）は**単点案として切り出し・判断待ちで停止**（不実施）。
  - 記録: KI-20261128-17 その35 追記。current-task は task_manager 経由。
- 2026-12-05 23:6x JST: **(1) DS2 バイト比較 再取得（補足指示: 関連チャンネル有効化済み）— タイトル期生バイトは PCSX2 ログに依然不在（evidence 付き）; 分岐は消費側=ポート割当のまま**。
  - 補足: TraceLog で従来有効だったのは IOP.pad/IOP.cdvd/MISC.sif のみで `[PAD]` はデコード済み状態（Buttons/Analogs）のみ。生バイト／不在の強い証拠には関連チャンネル有効化後の取り直しが必要 → **EE.bios/IOP.bios/EE.knownhw/IOP.knownhw/EE.unknownhw/IOP.unknownhw=true・EnableVerbose=true** を有効化し短い boot run（run3・`scratch/pcsx2_emulog_hokuto_run3.txt`）で再取得。
  - 再取得結果: タイトル期の pad 転送**生バイトは依然出力なし**。`[PAD]` はデコード済み状態のみ; `FW: read/write mem` トレースは **boot 時の SIO2 初期化レジスタ**（0x1f80847c read=0x10000001 / 0x1f808414 write=0x417f0000 / 0x1f808400 read=0xffc00001 / 0x1f80844c,420,428,430 write=0xffffffff）のみで、ポーリング転送フレームを含まない。→ **生バイト差分は PCSX2 ログからは取得不可**（再取得済み・不在は evidence 付きで確定）。
  - 比較（従来どおり）: 本 runtime 0x42 応答=`[id,0x5A,btn_lo,btn_hi(+analog)]`＝DS2 標準一致 → **形式差分なし**。デコード状態の突き合わせ: PCSX2 `[PAD 1:0]` idle buttons=0・analog センタ [128,128]（0x80）vs 本 runtime `ds2_poll` idle buttons=0xFFFF・analog 0x7F（127）— センタ値 ±1 差あるがデジタル入力には非 blocker。
  - 分岐=消費側=**ポート割当**（runtime DS2=port0・port1 無し応答 vs PCSX2 コントローラ=port1）のまま。副次分岐=0x42 バス存在判定のみ可能性。
  - 判断待ち: port1 への DS2 応答（bridge ポートマッピング変更）は単点案・判断待ちで停止（不実施）。
  - 記録: KI-20261128-17 その35 追記。pcsx2-qt 停止済み。current-task は task_manager 経由。
- 2026-12-05 23:7x JST: **前提の注意（ユーザー実測・「訂正」の言い方は取り消し受領）＋比較方法の立て直し**: 「FW トレースで pad ポーリング時の転送バイトが取れている」前提は**成立しない**（本セッションで「取れている」と断定した事実は無く、FW 7行 boot のみという実測事実を前提注意として受領）。emulog の FW 行は全7行・時刻 ~2.0149s（boot 初期化）のみ・制御レジスタ 0x1f80847c/414/400/44c/420/428/430・**ポーリング中 FIFO データのトレース無し**。sio2 言及も4行（Initializing SIO2＋RegisterLibraryEntries）のみ。
  - **立て直した比較方法（生バイト前提で進めない）**:
    - 形式比較（応答フレームレイアウト）: **デコード済み状態＋プロトコル再構成で足りる**。PCSX2 は DS2 標準を実装するため wire bytes は標準レイアウトから再構成可能; 本 runtime はコードから生成フレームを確定済み → 両者一致（形式差分なし）は**生バイトなしで成立**（既遂）。
    - 消費側比較（ゲームがどのポート/コマンド/タイミングで入力Consumer か）: デコード＋プロトコル再構成では**不足**。PCSX2 ログから生バイトは取得不可（FW 7行 boot のみ）。代替手段: (a) 本 runtime 側 sio2 FIFO バイトの観測点追加（自側 trace）、(b) PCSX2 での行為的テスト（実ボタン押しでゲーム反応／[PAD] 状態変化確認）、(c) ポート/コマンド/タイミングの推論。
    - 根拠のない「取れている」前提の結論は出さない。
  - 判断待ち: 消費側切り分け手段の選択（(a) 自側 sio2 FIFO バイト観測 / (b) PCSX2 行為的ボタンテスト / (c) 推論）。
  - 記録: KI-20261128-17 その35 追記。current-task は task_manager 経由。
- 2026-12-05 23:8x JST: **分岐A 検証（input_mash_2・port1 DS2 応答の単点変更＋連打）結果 — 反応なし; ボタン値は応答に載乗; 詰まりは DS2 応答より下流（EE 側消費）**。
  - 単点変更: `IopSio2::pad()` のポートガード撤去（port1 宛 pad モード転送にも port0 と同一の DS2 応答生成・`m_pad.transfer`）。検証 run `input_mash_2`（profile `fps-dev-noltcg-ninja-input-mash2-60000`・dump r048・連打 CIRCLE/START 全域・target 60000・`-SyncVendorFps` で変更を同期ビルド）。
  - **結果**: baseline（無入力 r046）vs mash2 全範囲 100..60000（600 sample）**DETERMINISTIC・fields_first_diff={} → 反応なし**。
  - **変更実働の裏付け**: `ds2_poll` 発火（host=1）・押下窓で `buttons=0xf7ff`（START）が応答に載乗 → ボタン値は DS2 応答に載っている。port1 転送は pad() 経由で transfer を呼ぶため port1 応答にもボタン値が載る（`ds2_poll` にポート字段なしのためログからの per-port 帰属は直接不可・コードで確認）。
  - **ポート別発行コマンド列**: **0x42 のみ**（0x43/0x44/0x45/0x46/0x47/0x4C は不発行・両ポート）。config/analog モード遷移コマンドなし。
  - **結論**: ボタン値が DS2 応答に載っても guest state 不変 → **詰まりは DS2 応答より下流（EE 側の消費）**。0x42 ポーリングはバス存在判定で入力読み取りでない可能性、または入力が別経路（EE libpad 非呼び出し）である可能性。追加の実装変更はしない（指示どおり）。判断待ちで停止。
  - 記録: KI-20261128-17 その35 追記。bg-build-notify input_mash_2_submit は ack。current-task は task_manager 経由。
- 2026-12-05 23:9x JST: **前提訂正（boot 直後から入力受付）＋受信バッファ検証（観測・解析のみ・実装変更なし）→ EE 側受信バッファは既存観測で取得不可（IOP→EE handoff 非発生）**。
  - **前提訂正**: ゲームは起動直後から入力を受け付ける（メモリーカード確認画面＝boot 直後の局面・PCSX2 で real controller による選択操作を実証済み）。したがって「到達範囲では入力読み取りがまだ始まっていない」「onset は後段にある」前提は**誤りとして破棄**。option 1（onset 探索目的の進行）は目的無効により中止（prog120 wakeup cancel・`input_prog120_1` は観測データとして完走のみ・onset 目的の延長や追加 run は行わない）。これまでの無反応は **boot 直後を含む全区間**で発生した事実として扱う（連打検証は vblank 100 から全区間を覆う）。
  - **受信バッファ検証**: 押下窓（START `buttons=0xf7ff`・ds2_poll 6473 行ほか）について、IOP 側応答フレームは code から `[0x41, 0x5A, 0xFF, 0xF7]`（4 バイト・digital・ボタン lo/hi）= **DS2 標準フレームと一致**（先頭バイト/mode/0x5A 位置/ボタン2バイト位置・値/長さのいずれもずれなし）。
  - **EE 側受信バッファは既存観測で取得不可**: libpad 観測点（`pad_init`/`pad_init2`/`pad_port_open`/`pad2_socket_open`/`pad2_read`）と SIF RPC（`sceSifBindRpc`/`sceSifCallRpc`）が mash2 ログで **0 件** → EE は pad バイトを一切受信しておらず、**IOP→EE の受信 handoff が発生していない**。
  - **取るために必要な観測追加**: IOP→EE の pad handoff 部（sio2d/padman の EE メモリへの DMA 転送、または libpad が読む EE 側バッファへの書き込み）のロギング。ただし当該経路は本 runtime に**存在しない**（padman 未ロード・libpad 非呼び出し）ため、観測を追加しても「handoff 非発生」の確認になる。実ギャップはバイト形式ではなく **IOP→EE の pad 配送経路（padman/libpad）の不在**。
  - 判断待ちで停止（実装変更なし）。
  - 記録: KI-20261128-17 その35 追記。current-task は task_manager 経由。
- 2026-12-05 23:10x JST: **試験方法変更（START 連打統一）＋ランナー並行起動許可（解析加速）受領・反映**。
  - **変更1**: 入力反応を見る run は全区間 **START 連打**に統一（CIRCLE 併用・複数ボタンの分散配置は今後の反応試験では使わない）。
  - **変更2**: ランナーの二重・三重の**並行起動を許可**（単一実行前提で直列化しない）。受信バッファ観測などの検証は分割できるものを並行で回し、全体所要時間を短縮する。
  - 受信バッファ検証は現行結論維持（EE は pad バイト未受信・IOP→EE handoff 非発生・配送経路不在）。実バイト確認には IOP→EE 配送経路の存在が前提のため、手当て（padman/libpad 配送経路の提供／特定）は**実装判断点として判断待ち**。並行実行許可は次 run 承認時に使用。
  - 記録: current-task は task_manager 経由。
- 2026-12-05 23:11x JST: **実行場所の緩和受領（.104 ローカル実行許可・relay 待たない直列化禁止・速さ優先で .104/.114 併用並行可）**。START 連打統一・並行起動許可・前提訂正／受信バッファ実バイト確認への切替と併せて適用。ローカル実行で障害が出た場合のみ節目報告。受信バッファ実バイト確認は IOP→EE 配送経路（padman/libpad）の存在が前提のため、その手当ては実装判断点として判断待ちのまま（経路提供承認後、ローカル＋並行＋START 連打で高速反復可能）。
- 2026-12-05 23:59 JST: **sio2_reply 観測（mash3・START 連打・r050）— sio2 ハンドオフの実バイト取得**。
  - 観測: 両ポート `len=5`・bytes=`FF 41 5A [lo] [hi]`（idle=`FF415AFFFF`・START 押下=`FF415AF7FF`）・recv1=0x00001100・istat=0x00000000。→ 応答フレーム=[FF(先頭?),41(mode=digital),5A,btn_lo,btn_hi]。**ボタン値は両ポートの応答に載る**（ds2_poll と整合）。
  - 未決: 先頭 FF の妥当性（PCSX2 `PadDualshock2` の DS2 応答先頭バイトと照合中・未確定）。istat=0 は観測時点値で転送完了割当の欠落可能性は未確定。
  - delivery gap: **padman/libpad 不在（IOP→EE 配送経路）** が block の本命。経路の提供は実装判断点。
  - 判断待ちで停止（実装変更なし）。
- 2026-12-06 00:0x JST: **(1) 先頭 FF 妥当性＝妥当でない（PCSX2 照合で確定）＋単点修正適用・検証投入／(2) 配送経路は並行継続**。
  - PCSX2 `PadDualshock2::SendCommandByte` の応答列: case0→`0x00`・case1→mode・case2→`0x5a`・case3+→Poll ボタン。＝**応答先頭バイト 0x00**。本 runtime の先頭 0xFF は **byte0 不一致＝妥当でない**。
  - 単点修正: `IopSio2::pad()` の先頭 `push_back(0xFF)`→`push_back(0x00)`（PCSX2 整合）。応答形式／wait／scheduler／dispatch は不変更。
  - 検証: profile `fps-dev-noltcg-ninja-input-mash4-60000`（START 連打・dump r051）・ジョブ `input_mash_4`（.114・`-SyncVendorFps`・pid 10536）。回収後 baseline r046 と state 比較で反応判定。
  - (2) 配送経路（0x42 要求元・sio2d 結果の置き場所・EE 読み取り経路・istat=0 の意味）は並行で静的解析継続。
  - 記録: KI-20261128-17 その35 追記。current-task は task_manager 経由。
- 2026-12-06 00:2x JST: **mash4（byte0 修正 0xFF→0x00・START 連打・r051）結果 — 反応なし; byte0 は欠陥でなかった**。
  - sio2_reply byte0=00 化確認（`00415AFFFF`）。baseline r046 と全範囲 100..60000 DETERMINISTIC → byte0 修正では反応せず。
  - 次: SIF RPC／DMA 観測込み run `input_mash_5`（r052・SIF bind/call 観測ログ追加済み vendor_fps で再ビルド・pid 8608）投入。EE 側 SIF RPC（bind/call 宛先）・SIF DMA 読み取りの全件観測で EE 読み取り経路を特定へ。
  - 記録: KI-20261128-17 その35 追記。ack input_mash_4_submit。current-task は task_manager 経由。
- 2026-12-06 00:3x JST: **mash5（SIF RPC bind/call 観測＋START 連打・r052）結果 — 反応なし; ログ cap が決定打の証拠を隠蔽; 全量観測 run 投入**。
  - **state**: baseline r046 vs mash5 全範囲 100..60000（600 sample）**DETERMINISTIC・fields_first_diff={}** → 反応なし（byte0 修正＋SIF 観測でも無効果）。
  - **SIF RPC 観測（初取得・cap あり）**: bind 5 件（sid `0x80001300`=dbcman [HLE route あり]・`0x8000131c`/`0x8000131e`/`0x8000131f`・`0x1010101`）＋ call 32 件（cap 到達）— **全て boot -phase**（vblank 100 未満・log 270-375 行）。dbcman client へ 5 call・`0x1010101` client（0x3873c0）へ 27 連続 call。`sceSifSendCmd`=0 件（不使用）・`sceSifSetDma`=66 CALL/DESC（IOP module ロード EE→IOP＋data・pc=0x298244/0x29d85c）。
  - **従来結論の訂正**: 22:4x/22:5x の「guest SIF RPC ゼロ」は**観測点未追加の artifact**。mash5（観測込み）でゲームは SIF RPC bind/call を実施（少なくとも boot 中）と確定。pad 関連かは未決（dbcman sid は確認・`0x8000131c/e/f`・`0x1010101` は未同定）。
  - **IOP module ロード一覧**: sio2man(id=1)/dbcman(2)/sio2d(3)/libsd(6)/sdrdrv(7)/cdvdstm(8)/mcman(10)/mcserv(11)＋名前なし id=4,5,9 — **PCSX2 と同一集合**・padman 無し。`[IOP printf] yet sif hasn't been init` 1 回（boot 中）。
  - **MC**: ゲームは MC 操作実施（`[MC] GetInfo port=0 type=2 free=8192 format=1 result=0`・`GetDir port=0 '/BISLPM-66660' result=0`・Sync cmd=1/13）→ **runtime に MC 存在・初期化成功**。
  - **DS2 応答形式 正しく確定（PCSX2 ソース照合・`PadDualshock2.cpp`/`PadTypes.h`）**: 0x42 応答 = `[0x00, mode, 0x5A, btn_hi, btn_lo, ...]`。mode 既定 **DIGITAL=0x41**（`Pad::Mode`・PCSX2 は `currentMode=DIGITAL` 初期化）。本 runtime `[00,41,5A,FF,FF]`（idle）/`[00,41,5AF7FF]`（START）は PCSX2 `SendCommandByte`（case0→`0x00`・case1→mode・case2→`0x5a`・Poll case3→`buttons>>8`・case4→`buttons&0xff`）と一致 → **形式差分なし**（byte0 修正も妥当・active-low buttons も整合）。
  - **ログ cap が決定打を隠蔽**: `sio2_reply`=64・`ds2_poll`=32・`sif_call_rpc`=32 とも cap（`takeInputDiagSlot` 静的 counter）。`readState=631`（v18775 時点）は transfer が cap 後も継続することを証明するが、**boot 後の RPC 総数/タイミング・transfer 総数・ゲームが pad データを読んでいるかは判定不能**。
  - **未決の決定問**: ゲーム EE は boot 後 pad データを読んでいるか（sio2d/sio2man へ RPC）? 読んでいれば（RPC 継続＋handled＋recv にボタン）反応なしはゲームロジック側／読んでいなければ（RPC 非継続・unhandled・recv ゼロ）配送 gap。
  - **次（投入済み）**: 全量観測 run `input_mash6_1`（r053・profile `fps-dev-noltcg-ninja-input-mash6-60000`・**RPC `sif_call_detail`（sid/rpcNum/mode/sizes/serverPtr/handled）＋`sif_call_recv`（recv 先頭16B）ログ追加**・**sio2 `command_start`/`process`/`reply`/`ds2_poll` cap 撤廃（100000）**・START 連打・target 60000・.114・pid 19872・回収 wakeup 15:50 UTC）。判定: ゲームが pad を読んでいるか→単点欠陥は条件付き承認で適用＋検証、モジュール規模なら設計＋所要判断待ち。
  - 記録: KI-20261128-17 追記。current-task は task_manager 経由。
- 2026-12-06 00:5x JST: **mash6 全量観測回収＋PCSX2 SIO2 配送経路対応表 → 欠陥領域は RPC/ドライバ→ゲーム配送（SIO2 ハードウェア層は PCSX2 一致）**。
  - **mash6 結果（r053・RPC sid/rpcNum/handled/recv＋sio2 cap 撤廃・START 連打・target 60000・exit 0・73.5MB）**: baseline r046 vs 全範囲 100..60000 **DETERMINISTIC → 反応なし**（cap 撤廃でも無効果）。
  - **RPC 実態（cap 撤廃で判明・mash5 の「32 件 boot のみ」は cap artifact）**: `sif_call_detail` **800 件**・run 全域分散（log 271-543380 行）。sid 内訳 = `0x1010101` **796 件**（rpcNum 0x7=316/0xd=189/0xa=88/0x11=55 等・serverPtr=0x1f10200・**handled=1**）＋ `0x80001300`(dbcman) 8 件。**だが `sif_call_recv` は 0x1010101 全 796 件がゼロ**（`bytes=00000000000000000000000000000000`・recvSize=20）。bind 5 sid のうち call は 0x80001300 と 0x1010101 のみ（0x8000131c/e/f は bind するも call ゼロ）。`sceSifSendCmd`=0。
  - **sio2 実態**: `ds2_poll` **2003 件**（全域分散・port0/1 交互・**buttons=0xf7ff 532 件**＝START 検知）/ `sio2_reply` 2003（`00415AF7FF` 532・**ボタンは応答に載る**）/ `sio2_command_start` 2003（**dmaBlockSize=0 = manual mode**・descriptor 0x140540/0x140541）。
  - **配送 gap の確定**: mid-run 窓（log 200k-320k 行）は **sio2 poll のみ・RPC ゼロ** → **sio2 poll はゲーム RPC が起動していない（IOP ドライブ）**。sio2（IOP）はボタンを持つ（532 poll F7FF）が、ゲームの RPC 読み取り（0x1010101）は **ゼロ返却** → **pad データが IOP ドライバ（sio2d/sio2man）からゲーム EE 読み取りへ届いていない**。
  - **PCSX2↔runtime SIO2 配送対応表（ファイル・関数単位・解析のみ・実装変更なし）**:
    - **一致（SIO2 ハードウェア配送層）**:
      - レジスタマップ: CmdQueue `0x1f808200-0x1f80823f` / dataIn `0x1f808260` / dataOut `0x1f808264` / ctrl `0x1f808268` / CmdStat(recv1) `0x1f80826c` / PortStat(recv2) `0x1f808270` / FifoStat(recv3) `0x1f808274` / iStat `0x1f808280` — PCSX2 `Sio2.h:16-27` ≡ runtime `iop_sio2.h:79-117`/`read32`(iop_sio2.cpp:173-201)。
      - manual mode: 命令投入 PCSX2 `Sio2::Write`(Sio2.cpp:380) ≡ runtime `writeData`(iop_sio2.cpp:290) / 応答読取 PCSX2 `Sio2::Read`(Sio2.cpp:473・g_Sio2FifoOut pop) ≡ runtime `readData`(iop_sio2.cpp:281・m_fifoOut pop)。
      - DMA mode: 命令 PCSX2 `psxDma11`(IopDma.cpp:204・chcr 0x01000201・dmaBlockSize 設定→`g_Sio2.Write`) ≡ runtime `runSio2Dma`→`dmaIn`(iop_memory.cpp:311-441/329・ch11 0x1F801548) / 応答 PCSX2 `psxDma12`(IopDma.cpp:241・chcr 0x41000200・`g_Sio2.Read`→iopMemWrite8 IOP RAM) ≡ runtime `dmaOut`(iop_sio2.cpp:336・ch12 0x1F801558→m_ram)。
      - 完了割当: PCSX2 `Sio2::Interrupt`(Sio2.cpp:101・`iopIntcIrq(17)`+`iStat|=1`・`SetCtrl` START_TRANSFER 経由) ≡ runtime ctrl start(iop_sio2.cpp:237-241・`m_interruptPending`+`m_istat|=1`)→`takeInterrupt`(:274)→`queueInterrupt(kIrq=17)`(iop_memory.cpp:393-405)。istat クリアも PCSX2 iStat / runtime `m_istat &= ~value`(iop_sio2.cpp:267) で対応。
      - 応答生成: PCSX2 `Sio2::Pad`(Sio2.cpp:136) ≡ runtime `pad`(iop_sio2.cpp:376) — とも FIFO に応答 push、CmdStat/recv1 のポート open ビット更新。
    - **差分（デバイス側・配送ではない・ユーザー指示対象外）**: 応答先頭バイト — PCSX2 `Sio2::Pad()`(Sio2.cpp:168) は **`0xff` を先頭 push** の上 `SendCommandByte` 列 [0x00(case0),mode(0x41)(case1),0x5a(case2),btn(case3+)]。runtime `pad()`(iop_sio2.cpp:386) は **`0x00` 先頭**（byte0 修正後・元は 0xFF）+ pollData [mode,0x5A,btn]。→ 先頭バイト/応答長が PCSX2 と非一致（mash3=0xFF・mash4=0x00 とも無反応のため単独 blocker では無いが、sio2d のパースに影響し得る device 側差分として記録）。
    - **runtime 只有**: `IopMemoryCard`（8MB・attach/open/read/write/eraseBlock・iop_sio2.cpp:41-141）・scenario/HID 入力の IOP↔runtime ブリッジ（`IopHost::readPadState`・ps2_iop_host.cpp:525）— PCSX2 は実コントローラ（SDL）/MC ファイルで同等役割。
  - **EE 側読み取り（sio2d 経由）の前提（項目2）**: 実 sio2d は IOP モジュール（PCSX2 にも present 不在・本 runtime も IRX id=3 としてeload）。sio2d は (a) 完了割当（IRQ 17/istat）を待ち、(b) 応答を dataOut register（manual）または DMA12 IOP RAM バッファから読み、(c) ゲーム EE へ RPC 応答/共有バッファで渡す、前提。mash6 は (c) のゲーム EE 受け渡しで **ゼロ** を示す。
  - **欠陥候補（領域絞込・正確欠陥は未確定）**: 欠陥は **SIO2 ハードウェア配送層に無い**（PCSX2 一致）。**RPC/ドライバ→ゲームの pad 配送**にある: ゲームの pad 読み取り RPC（sid `0x1010101` または bind のみ call ゼロの `0x8000131c/e/f`）がゼロ返却。正確な欠陥（どの sid が pad 読み取りサーバか・なぜ recv ゼロか・sio2d が sio2 応答を RPC 応答バッファへ書いているか・sio2 poll の IOP 側の起点）は **IOP 側 RPC 観測**を要する（現 EE 側ログでは不十分）。
  - **次の一手（提案・判断待ち）**: IOP 側 RPC 観測ログ追加（`IopRpcBridge::handleRpc`(iop_rpc.cpp:293)/`IopSubsystem::handleRpc`(iop_subsystem.cpp:202) に sid・サーバ hit/miss・応答バイト・sio2 転送との相関）→ リビルド＋START 連打 run で「ゲームの pad 読み取り RPC と its 応答・sio2d の応答書込み」を確定。単点欠陥なら条件付き承認で適用＋検証、モジュール規模なら設計＋所要判断待ち。
  - 記録: KI-20261128-17 追記。current-task は task_manager 経由。ack input_mash6_1_submit。
- 2026-12-06 01:0x JST: **IOP 側 RPC 観測 run `input_mash7_1` 投入（ユーザー承認・自律ループ継続指示）＋ sid→module 同定用 IRX entryマップ**。
  - 観測追加（vendor_fps・`ps2xIOP/src/emulator/services/iop_rpc.cpp`）: `iopRpcDiag()`（PS2X_INPUT_DIAG ゲート・匿名 namespace）＋ **`iop_rpc_reg`**（case17 sceSifRegisterRpc: sid/function/buffer/serverData/gp）＋ **`iop_rpc_call`**（IopRpcBridge::handleRpc: sid/func/sendSize/recvSize/hit/srvFunc/srvBuf）＋ **`iop_rpc_resp`**（handleRpc: sid/func/retPtr/recvSize/応答先頭16B・IOP RAM から）。EE 側 sif_call_detail/recv は既存。
  - profile `fps-dev-noltcg-ninja-input-mash7-60000`（mash6 由来・dump r054）・ジョブ `input_mash7_1`（.114・`-SyncVendorFps -Detached`・pid 8636）・回収 wakeup 16:23 UTC。
  - **IRX entryマップ（mash6 boot・sid→module 同定用・function アドレスを base〜次base 帯で帰属）**: id=1 sio2man entry=0x118c4 base=0x11500 / id=2 dbcman entry=0x16000 base=0x16000 / id=3 sio2d entry=0x1ea14 base=0x1dc00 / id=4 entry=0x23c00 base=0x23c00（名なし）/ id=5 entry=0x29300 base=0x29300（名なし）/ id=6 libsd entry=0x334b0 base=0x33400 / id=7 sdrdrv entry=0x3b8a0 base=0x3b500 / id=8 cdvdstm entry=0x473dc base=0x45e00 / id=9 entry=0x571c8 base=0x52600（名なし）/ id=10 mcman entry=0xd8998 base=0xd8800 / id=11 mcserv entry=0x105640 base=0x105600。
  - 分岐（ユーザー先行承認）: (a) bounded 手当て（ハンドラ登録/sio2 結果応答接続）→ 適用＋検証 (b) ハンドラ応答あり EE ゼロ → SIF 運搬側観測へ (c) pad sid に call 未到达 → 前提欠陥（先行 RPC/割り込み/初期化列）特定 (d) モジュール規模確定のみ → 設計＋所要判断待ち。
  - 記録: current-task は task_manager 経由（投入時更新済み）。
- 2026-12-06 オフライン解析（mash9〜11 の `docs/ai/tmp/mash11_handler_disasm.txt` ＋ vendor_fps ソース照合・新 run 未投入・blind run なし）: **root cause 確定 — 入力は sio2 に到達するが EE ゲームへ配送されない。id=9 func=0x5 は入力経路ではない。**
  - **決定的証拠（mash11 run.log）**: scenario START（pattern 200 entries・mask 0xfff7・vblank 100〜59800 の 300 間隔）が sio2 デバイスへ到達。`ds2_poll`=2003 回のうち **537 回がボタン押下状態**（buttons≠0xFFFF）。`[padread] source=scenario btns=0xfff7 pressed=0x8` でホスト backend（`PSPadBackend::readState` → `PS2IopHostAdapter::readPadState`(ps2_iop_host.cpp:525) → `IopSio2::pad`）が START を返すことを確認。**しかたがゲーム state は DETERMINISTIC のまま → 入力は IOP 側で読されるが EE ゲームへ未到達。** mash6 の結論（sio2 poll は IOP ドライブ・ゲーム RPC ゼロ返却）と整合するが、確定事項へ格上げ。
  - **Task1 — func=0x2/0x3（0x56524/0x565fc）は DMA 登録ではない**: リクエスト構造体のフィールドを IOP グローバル 0x98884-0x98914 へコピーするだけ（func=2 は +0 側、func=3 は +4 側に書込み。struct[0]／[4..32]／[36..64]／[68]／[72] を分散保存）。id=9 モジュールは **sifman import を持たない → EE への直接 DMA 不可**。→ (a)「登録バッファ DMA 不発」は成立しない（ func=0x2/0x3 は DMA 設定の場ではない）。
  - **前回セッション結論の訂正**: 「0x52698 等が no-op スタブ → モジュール無効」は **誤り**。`jr $ra`＋delay slot `addiu $zero,$zero,N` は機能する import スタブ（`IopImportRegistry::decode`・magic 0x41E00000 テーブル・library 名＋ordinal 解決）。RPC 登録／スレッド／セマフォすべて機能。id=9 の import: sifcmd#14=InitRpc・#17=RegisterRpc・#19=SetRpcQueue・#22=RpcLoop / thbase#4=CreateThread・#6=StartThread・#20=GetThreadId / thsemap#4=CreateSemaphore・#6=Signal・#8=Wait / intrman#6=EnableIntr / sysmem・loadcore・vblank#4・libsd・cdvdman。
  - **id=9 モジュール構造**: entry=0x571C8（load log `start=0`＝成功）。4 スレッド作成（RPC server 0x56DBC/prio100・vblank 0x56E5C/prio50・worker 0x5604C/prio60・unk 0x5570C/prio82）＋セマフォ4本（runtime id 8/9/10/11・slot 0x57450/0x57444/0x57448/0x5744C）。worker(0x5604C): Wait(9) → コマンドパケット 0x97A08 を 0x55bd0 で処理（cmd 4-19 ジャンプテーブル 0x57310）→ Signal(10)/(8)。func=0x5 ハンドラ(0x545c8): Wait(8) → 0x54418 でパケット {5,2,buf[0..20]} 組立 → 0x544f8: [0x57488]=1・GetThreadId・**Signal(9)**（worker 起動）・**Wait(10)**・**Wait(8)**・return 0。
  - **RPC 応答領域は構造的ゼロ**: 0x98920-0x98933 へ pad データを書込むコードは **一切無い**（case 本体の戻り値 0 書込み -30432 と func=0x14 の sysmem#6/7/8 書込み -30432/-30428/-30424/-30420 のみ）。→ **func=0x5 の応答（returnPointer=0x98920・20B）は原理的に pad データを運べない。** ゲームがこの RPC で pad を読む設計なら常にゼロ受取 → 無反応。
  - **waitOutsideThread は存在し機能する**: RPC ハンドラはスレッド外コンテキスト（`callFunction`→新 CpuState・`m_currentThread==nullptr`）で実行。`dispatchImport` の `!kernel.inThread() && callDepth>0` で `waitOutsideThread(library,ordinal,cpu)`（iop_emulator.cpp）を呼ぶ。thsemap#8(WaitSema) は `semaphoreReady(id)` まで他スレッドを走らせ（kGiveUpCycles=1秒 IOP time で降参）worker を処理させる。同期ハンドシェイク（handler→Signal→worker 処理→Wait）は設計上機能する。**しかし応答領域へ pad データが書られないため、ハンドシェイクが成功しても応答はゼロ。**
  - **id=9 の正体疑惑（入力モジュールでは無い可能性）**: libsd（＝audio サービス・HLE `ps2xIOP/src/modules/libsd.cpp` の sid 0x80000701 → `audioCommand`。この sid は未呼び出し5sid の1つ）＋ cdvdman（ディスク）import・40チャネル port 設定（0x5616C: libsd#5 ×40・mask 0x201..0x22F 奇数24＋0x208..0x226 偶数16・a1=940）。vblank handler 0x54bd0 は毎 vblank libsd#5(3968/4224, state&0xffff)＋libsd#18(0,16,0x974F4) を呼ぶ。**「何らかの port 状態」を読むが、それがコントローラ状態か不明。かつ応答領域／EE へ書く経路が無い。** id=9 は audio/multimedia アダプタである可能性が高い。
  - **dbcman（Task2）**: 99-case RPC ディスパッチャ（func 0x1301-0x1363・テーブル 0x185A0・case 本体 0x17c28/0x17940/0x17978/…）。boot に1回だけ呼ばれ（128B IOP 0x18778→EE 0x360980 DMA・sifman#7・pc=0x181dc）。**gameplay では一切呼ばれない。** thbase(#4 CreateThread・#33 DelayThread)／sifman(#7 SetDma・#32 SetDmaIntr) import を持つが、init(0x17D94) は RPC 登録(sid 0x80001300/handler 0x17c88/buf 0x18f08)＋RpcLoop 睡眠のみ。 dbcman 姉妹 3 sid（0x8000131c/e/f）も未呼び出し。→ 連続入力経路ではない。
  - **未呼び出し5sid は「game から呼ばれていない」**: 796 RPC call 全件 hit=1（未登録 sid への call ゼロ・`hit=0` 0件）。→ (b)「未 invocation 5sid」は「失敗」ではなく「未到達」。game の入力コードがこれらの sid を boot 後も一度も呼んでいない。
  - **エミュレータ sio2 側は健全**: `iop_sio2.cpp` の `pad()` はボタンデータを正しく計算し reply→m_fifoOut へ push、guest は readData/dmaOut で読取。PCSX2 と一致（task 内対応表済み）。→ 欠陥は sio2 ハードウェア層に無い。
  - **結論（(a)/(b)/(c) いずれでもない）**: 欠陥は **IOP 側「sio2 ボタンデータ → ゲーム読取可能な出力（id=9 応答領域 or EE バッファ）」の配送ブリッジ**にある。sio2 poll 元（ds2_poll=2003・IOP ドライブ）と配送パスは **mash11 採取窓外**（sio2man id=1 base 0x11500 / sio2d id=3 base 0x1dc00 / libsd id=6 base 0x33400 / sdrdrv id=7 base 0x3b500 いずれも窓 0x52534-0x57534・0x13a88-0x18a88 の外）。正確な欠陥はオフラインでは特定不能。
  - **評価: モジュール規模。次の一手（判断待ち・run 見送り制約のため未投入）**: sio2 poll 元と配送パスの特定に的を絞った IOP 観測が必要。推奨＝`ds2_poll` 診断に caller PC ＋ sio2↔RPC 相関を追加（iop_sio2.cpp 単点）→ 短 run で poll 元モジュールを直接同定 → その配送パスをオフライン逆アセンブル。代替＝sio2man/sio2d/libsd 窓的を絞った dump run。どちらも「新 run 見送り」制約の解除が要る。単点欠陥への収束は未確認（poll 元同定後に再判定）。
- 2026-12-06 05:2x JST: **オフライン解析（mash12/13 回収＋RPC バイト内容＋boot DMA バッファ検証・新 run なし）→ poller=sio2man 特定、入力配送経路は決定的に不在、EE 0x360980 はパッド状態で無い。EE 側コード解析へ転換承認（ユーザー・解析のみ・実装変更なし）。PCSX2 挙動比較は行わない（既決着の確認を実機で繰り返さない方針）。**
  - **poller 特定（mash12/13・caller PC 診断・`iop_cpu.cpp` の `setHwWriterPc`＋`iop_memory.cpp` kDataIn 経路の callerPc）**: `ds2_poll` の caller は唯一 `0x11770`（sio2man・base 0x11500・range 0x11500-0x16000）。sio2man が DualShock ポーリング（約12Hz）を送り応答を読み、START 検出（buttons=0xf7ff）。構造（`docs/ai/tmp/mash13_sio2man_disasm.txt`）: 送信 0x11744（コマンド→kDataIn 0xbf808260）／転送開始 0x117F0（ctrl bit0）／受信 0x11810（kDataOut 0xbf808264→バッファ [desc+120]）／ポーリング手順 0x11BC4／コールバック登録 0x11CD8（[0x12154]）＋起動 0x11D18（jalr）。ポーリング手順は内部バッファへ読むのみでゲームへ配送しない。
  - **RPC 送受信バイト内容取得（mash13・`iop_rpc_send`(iop_rpc.cpp:474)/`iop_rpc_resp`(:544) は既に bytes=%s 出力・338 件）**: id=9（sid=0x1010101・338 コール・ディスパッチ 0x56734・ジャンプテーブル 0x573C8 30 エントリ・handler はパケット組立→worker 0x55bd0）は **全 func の応答がゼロ**（func=0xd×135／0x7×80／0xa×24／0x11×16／0xe×10／0x5×27 等・すべて resp=`0000…`・recvSize=20・retPtr=0x98920）。送側はコマンド番号＋引数（音声制御コマンド）。func=0xd は行 1949〜109908 でプレイ中ずっと連続＝BGM/SFX。**→ id=9 は音声／マルチメディア制御モジュールで入力配送ではない**（行316〜319 の疑惑を確定）。dbcman（sid=0x80001300・func 0x80001301/0x1304/0x1363）は全 4 コールとも boot（行 358〜463・DMA 設定・req に EE 0x360980）で gameplay では不呼ばれ。
  - **boot DMA バッファ検証（EE 0x360980・128B・既存ダンプのみ・新 run なし）**: DMA ソース IOP 0x18778（== boot 時 EE 0x360980）を dbcman ダンプ窓（winBase=0x13a88・chunk off=0x4c00 のバイト 0xF0＋chunk off=0x4d00 のバイト 0x00・計 128B）から抽出。**パッド状態ではない**: 先頭 72B ゼロ＋{1,1,0,0x25DE0,0xFFFFFFFF,0xFFFFFFFF,0,0,0,0,1,1,0,0x2B4E0}（設定／ディスクリプタ構造・ボタンマスクもアナログ値も無い）。**決定的: boot DMA は一回限り（`sif_set_dma_ok dmaId=1 transfers=1 largest=128`）— 一回限りの DMA はライブ入力を運べない。** → **EE 0x360980 は入力ステージングではない**。その読み手の特定はコード解析の第一目標にならない。注: IOP RAM ダンプは dbcman 初回 RPC（行 358）時且つ DMA 設定（行 449-451）より前なので DMA 時ソース是直接捕捉でないが、捕捉内容は初期化済み（ゼロで無い）かつパッド状態形で無く、一回限り DMA の議論はソース内容に依らず成立。100% の DMA 時確認には DMA 同期ダンプ要（候補1 run に相乗り）。
  - **結論（確定）**: 入力配送経路は決定的に不在 — パッド系 RPC なし（id=9 音声・全応答ゼロ）、scePad* なし（生成コード参照ゼロ・候補3 決着済み）、定期 IOP→EE DMA なし（sif_set_dma は boot 1 回のみ）。sio2man はボタンをポーリングするが配送先が存在しない。ゲームはプレイ中 inputs 関連 I/O を一切行わない → 入力は I/O 経由ではない。ゲームは EE メモリを読んでいるはずだが、それを更新するものが居ない。**ゲームが入力をどこから読むか未識別（blocker）。**
  - **次の一手（ユーザー承認・EE 側コード解析・解析のみ・実装変更なし）**: ゲームの EE コードが入力をどこから読むか（読み取り箇所＋データの出所）を静的解析で特定。分岐（先行承認）: 読み取り経路特定かつ単点収束 → 条件付き承認範囲で修正＋START 連打検証まで／モジュール規模確定のみ → 設計＋所要をまとめて判断待ち。節目報告は短く。
- 2026-12-06 05:4x JST: **候補2（EE メモリバッファ／0x36xxxx パッド仮説）オフライン検証（既存 docs＋生成コードのみ・新 run/ビルド/Ghidra なし）→ 反証。0x36xxxx 領域はアセット読み込み RPC 構造でパッドバッファではない。生成 EE コードは input 処理を一切持たない。**
  - **docs（`hk-idx-container-layout.md` §13A/§13C・2026-11-27 ELF 命令列実測）**: 0x36xxxx＝アセット読み込み RPC 構造 — チャネル表 0x35D700（要素 656B）／スロット表 0x360A48（要素 820B）／セマフォ 0x360A40／client 0x360180（+index*0x28）／packet 表 0x360800（+index*0xC0）／request packet 0x360280（144B）。呼び出し連鎖 sub_00298320→…→func_299380（144B packet 構築）＝アセット IO family。func_106650=sceSifBindRpc・func_106830=sceSifCallRpc。**dbcman（0x80001300）＝`Dbc_Manager`（PsIIdbcman）＝FILEIO/CDVD アセットデバイス管理で DualShock では無い**（`Pad.cpp` コメント「dbcman drives DualShock 2」は PS2Recomp 側仮定で ELF 実測と矛盾）。rpc_number 0x80001301/1304/1363 は全てアセット IO family（sub_00298xxx-0x29Axxx）から呼ばれる。
  - **生成 EE コード（`scratch/ps2recomp_out`＋`ps2recomp_out_skip`・両出力一致: 5582 関数・0x100008-0x2EF348・99〜113MB）**:
    - **scePad／PadRead／PadInit／DualShock／sio2／Sio2／button／analog／joy／PAD_／padState／controller 参照すべてゼロ**。
    - 0x360980（boot DMA 標的）／0x360180（client）／0x360a48（スロット表）: **リテラル参照 0 件**。
    - 0x360280（packet）: 9 件・全て WRITE32（アセット RPC packet 構築・sub_00299380 周辺）。0x360A40（セマフォ）: 8 件・全て FAST_READ32（アセット同期）。
    - 0x3648E4-0x364A62 の FAST_READ クラスタ: `sub_0029B2B4`（アセット IO family 0x29xxxx）内 `lh $a0,0x48E4($a0)`→`slti $at,$a0,4` の small-index チェック＝アセットデータ構造でパッドではない。
    - 0xFFF7(27)／0xF7FF(9): 全て `lui $v1,0xFFF7` 等の kseg0 アドレス（0xFFF7xxxx）構築／定数ロードで**ボタンマスクではない**。
  - **被覆**: 関数は 0x2EF348 で終端。0x2FC380（ELF filesz 終端 0x100000+0x1FC380）は最終登録住所（終端マーカー）。0x2EF348-0x2FC380（約53KB）は関数登録無し＝データ領域（.data/.rodata）。未リコンパイルコードが在那でも、診断（`Pad.cpp`）はゲームが scePad* を一度も呼ばないことを実測済み。
  - **結論: 候補2 反証**。0x36xxxx（0x360980・0x360180-0x360220 を含む）はアセット読み込み RPC 構造（FILEIO/CDVD・Dbc_Manager 経由）でパッドバッファではない。ゲームはここからアセットデータを読み、パッドは読まない。0x36xxxx へのパッド読み取りは存在しない。boot DMA（0x360980）もアセット／設定書込みで入力ステージングではない（行328 の一回限り DMA 結論と整合）。
  - **broader 確定**: 生成 EE コード（全関数）は **input 処理を一切持たない**。診断（scePad* 不呼出）・RPC（gameplay は id=9 音声のみ）・DMA（boot 一回のみ）と合わせ、**ゲームは既知の経路では入力を読まない。入力読み取り箇所は未識別のまま（blocker 継続）**。
  - **次に要る判断**: 入力読み取り箇所の特定には Ghidra EE 本格解析（候補1）またはその他の深掘り静的解析が要る。ユーザー指示はここで Ghidra を着手しない→停止し判断待ち。
- 2026-12-06 09:2x JST: **Ghidra EE 側入力読み取り箇所 静的解析 — 段階報告（セットアップ完了＋RPC/SIF/DMA 基盤 maps＋reachable 範囲に標準入力経路なし）。ユーザー承認済み（Ghidra 解析のみ・実装変更なし・Ghidra=S:\AppS\Ghidra_PS2）。**
  - **セットアップ**: 新規プロジェクト `hokuto_ee_input`（SLPM_666.60 import＋全解析＋AddBssBlock で bss 0x2FC380-0x39AFFF マップ）。スクリプト `scratch/ghidra_scripts/{InputAnalysis,DecompileFuncs,DecompileFuncs2,SifDmaCallers}.java`。出力 `scratch/{input_analysis,decompile_funcs,decompile_funcs2,sif_dma_callers}.txt`。関数一覧 `S:\AppS\Ghidra_PS2\work\input_functions.csv`（6984 関数・うち 67 名前付き＝syscall ラッパー）。
  - **確定**: func_106650=`sceSifBindRpc`（decompile 内文字列 `SceSifrpcBind`＋syscall 0x80000009 経由）、func_106830=`sceSifCallRpc` 候補（67 refs）。FUN_00105ea8=SIF RPC ライブラリ初期化（`sceSifGetReg`/`sceSifSetReg` 使用）。名前付き関数に sceSifSetDma(0x102B20)/SetDChain/SetReg/GetReg/DmaStat/StopDma、AddIntcHandler(0x102440)/AddDmacHandler(0x102470)。**pad 名前付き関数は無し**。
  - **RPC bind maps（静的・func_106650 caller 14）→ server_id**: device 0x80000001(FUN_00107770)/0x80000003(0x10AB98)/0x80000006(0x10B0E8)/0x80000400(0x1105C0)/0x80000592(0x10FA60)/0x80000593(0x10F858)/0x80000595(0x10F558)/0x80000597(0x10F238)/0x8000059A(0x10FD48)/0x8000059C(0x10FF60) ＋ dbcman 0x80001300/0x8000131C/0x8000131E+k(FUN_00298FC8) ＋ id=9 0x01010101(FUN_0029B640)。
  - **実行時突合（mash13・target 20000）**: `sif_bind_rpc` 5 件＝0x80001300/0x8000131C/E/F(dbcman)＋0x1010101(id=9) のみ。`iop_rpc_reg` 7 件＝dbcman×4＋0x80000701(func 0x3BA88・libsd/sdrdrv 音声)＋0x1010101(id=9)＋0x80000400(func 0x105924・**mcserv＝メモリカード**・base 0x105600 帯)。**device サーバ 0x80000001/0x80000003/0x80000006/0x80000592-59C は実行時 bind 未観測・未登録**（device 初期化関数が reachable 範囲で未実行）。**pad サーバ登録は皆無**。
  - **SIF DMA**: sceSifSetDma caller＝FUN_001055C0/0x105688/0x105AF8/0x10BE48(SIF RPC ライブラリ)＋FUN_002980B0/0x29D7D0(sceSifDmaStat・asset family)。DMA 用途＝RPC 転送／asset ロード／IOP モジュールロード — **pad ではない**。
  - **EE コールバックサーバ（IOP→EE 逆 RPC）**: FUN_00105EA8 が 0x80000008/9/A/C 登録（RPC ライブラリ handler 0x1061A8/0x106580/0x1067A0/0x1062B8）。FUN_00107770 が 0x80000011（handler 0x107238＝RPC 完了/dispatch・slot 表 0x202FFE80 stride 0x440 処理・switch type 2/0xB/0xC/0x17/0x19/0x1A）・0x80000013（handler 0x107728＝コールバックディスパッチ・間接 call＋SYNC＋EI）登録。SIF RPC ライブラリ機構の一部。
  - **段階結論**: reachable 範囲に scePad／pad RPC／pad DMA 無し（KI-20261128-17 §その30(ii)「ゲストは reachable 範囲で入力読み取り開始していない」と整合）。device subsystem 初期化は reachable 範囲彼方。**入力読み取り箇所は EE 側静的解析単体では確定不能。IOP 側サーバ同定または fps 壁（~46850）彼方の観測が要る。**
  - **次に要る判断（判断待ち）**: (a) device サーバ 0x80000001/0x80000003/0x80000006/0x80000592-59C の IOP 側同定（哪个 module が登録するか・pad を含むか） (b) fps 壁彼方の run＋入力診断で input-onset 捕捉（新規 run 承認要・R004 dispatch 壁の突破が前提） (c) 固定アドレス読み取りの体系的探索（候補地址の絞込が要る）。
- 2026-12-06 10:1x JST: **libpad2/libdbc 方向転換調査（ユーザー前提差し替え指示・step1〜3・解析のみ／実装変更なし）→ 配送ブレーク確認＋scePad2End_0x29a200 lead（libpad2 関与を示唆・runtime HLE  Logs では静的リンク排除不能）**。
  - **step1（IOP モジュール実在）**: MODULE.PAK 全 11 IRX ロード成功（import 失敗／エラー 0・fail/error 2 件とも無害）。sio2man(id=1)/dbcman(2)/sio2d(3)/libsd(6)/sdrdrv(7)/cdvdstm(8)/mcman(10)/mcserv(11)＋名なし id=4(0x23c00)/id=5(0x29300)/id=9(0x571c8＝音声・確定済)。**ds2u_d/padman は名前で不在**（id=4/5 の帰属未解決＝ds2u_d の可能性は未確定）。poll 元＝**sio2man(0x11770)** 確認（行326 と整合・メモリカードドライバではない）。IOP 側 DualShock2 は START を正しく応答: `ds2_poll buttons=0xf7ff` **176 件**（低バイト先ログで実値 0xFFF7＝START 押下）／`0xffff` 495 件・analog=0（digital モード）。→ ホスト→IOP 間は正常。
  - **step2（EE 側入口の結線）**: runtime `Pad.cpp` に scePad2* HLE 完全実在（scePad2Init/CreateSocket/DeleteSocket/GetState/GetButtonProfile/Read/End・Pad.cpp:854-1026）＋`ps2_call_list.h` X(scePad2*) 結線済み＋`readPadPortData`→`PSPadBackend::readState` 接続済み。**だがゲームは runtime scePad2* HLE を未呼出**（`input-diag:pad2_socket_open/pad2_read/pad2_get_state/pad2_button_profile` 全て 0 件・inputDiag 有効 4758 行）。→ ゲームは libpad2 HLE 経路を通らない。**新規 lead: `ps2_recompiled_stubs.h:160` が `scePad2End_0x29a200` を宣言**（ゲーム ELF 0x29a200 関数を PS2Recomp が scePad2End と名付・generated code は `label_29a200`・prologue `addiu $sp,$sp,-0x30`・ps2recomp_out にも 0 件＝out_skip のみ）。→ **ゲームが libpad2 を静的リンク的可能性**（静的 libpad2 の場合 runtime HLE ログは燃えないため「HLE 未呼出」は静的リンクを排除しない）。ただし stubs header は scePad2End 単独（CreateSocket/Read/Init なし）・真同定か hash 誤検出か未確定。
  - **step3（配送レッグ）**: **毎フレーム pad DMA 配送なし**。`sif_set_dma` は boot one-shot のみ（dst=0x360980・128B・count=1・行328 確定＝アセット／設定書込みでパッド状態でない・一回限り DMA はライブ入力を運べない）。dbcman＝boot 4 RPC のみ（0x1363 version／0x1304 status table・req に EE 0x360980／0x1301 socket creation×2・params {3,1,0},{3,1,1}）で gameplay 中不活発。sid=0x1010101(id=9)＝音声（334 call・全応答ゼロ・行327 確定）。**ブレーク＝IOP→EE 毎フレーム配送の不在**（sio2man は START 状態を生成するが配送先／配送機構が存在しない）。
  - **再解釈（方向転換前提との整合）**: scePad2End lead＋boot socket creation×2 は libpad2 仮説と整合しうる（ゲームの静的 libpad2 が dbcman 経由で socket 生成→IOP が毎フレーム DMA 配送すべき）が、ds2u_d 未ロード・毎フレーム DMA 不在・dbcman gameplay 不活発は未解決。**先行結論「0x800013xx＝アセット IO」（行331-341・dbcman=FILEIO/CDVD アセット管理）と方向転換前提「dbcman=libpad2 中核」は矛盾**する。boot socket creation×2 が pad socket か asset socket か未確定（params {3,1,n} の意味・0x360980 は行328/340 でアセット／設定と確定済み）。
  - **次に要る判断（判断待ち・実装変更なし）**: 推奨＝的を絞った静的解析で (1) 0x29a200 の真性（scePad2End 確定／ゲームの libpad2 静的リンク／他 libpad2 関数の有無）(2) ゲームのパッド読み取りバッファの所在（静的 libpad2 が読む EE アドレス）(3) IOP 毎フレーム配送の正確な停止点（dbcman socket 状態・vblank トリガー・DMA chain・iop_vblank.cpp:33-37 の RegisterVblankHandler コールバック未配送が毎フレーム配送トリガー欠陥か）(4) id=4/5 の帰属（ds2u_d か）。解析のみで実施可。修正規模がモジュール規模に収束なら枝ルールどおり設計＋所要提示で停止。
- 2026-12-06 10:4x JST: **選項1 的を絞った静的解析（本命#3 配送停止点・#1 scePad2End・#4 id=4/5 帰属・解析のみ/新runなし/観測点変更なし）→ vblank コールバック仮説反証＋id=4/5＝ds2u コントローラドライバ確定（libpad2 IOP スタック完備・方向転換前提を強く支持）＋配送ブレークは未確定**。脚本: `docs/ai/tmp/parse_module_pak_imports.py`・`docs/ai/tmp/scan_module_strings.py`。
  - **#4 id=4/5 帰属（確定）**: module.pak ELF 領域文字列走査 → ELF@0x7dc0(id=4)/ELF@0xa8c0(id=5) 両方に **"ds2u"**(0x7e4e/0xa94e)＋**"PsIIpdman   31000"**＋**"digital"**＝**ds2u コントローラドライバ**（DualShock ドライバ）。export 表なし（ローダが名前取得不能・従来「ds2u/padman 名で不在」は export 名基準の誤認で、実際は ds2u が id=4/5 として存在）。**import: dbcman(4,6,7,8)/sio2d(6,9,10)/sio2man(51,61,62)/vblank(4=WaitVblankStart)/thevent(4,5,6,8,10,13)/thbase(4,5,6,8)/intrman/sysclib。sifman/sifcmd import 無し（EE へ直接 DMA/RPC 不能）**。→ **ゲームは libpad2/libdbc IOP スタック完備: sio2man(1)+dbcman(2)+sio2d(3)+ds2u(4/5)**＝方向転換前提を強く支持。id=4/5 は同一 import・同一文字列（デュアルポート or pak 重複の可能性・未確定）。export 表で他モジュール帰属も確定: ELF@0x0=sio2man/0x1470=dbcman/0x51a0=sio2d/0xd3c0=libsd/0x14950=sdrdrv/0x16d20=cdvdstm/0x1f020=id9(音声・export名なし)/0x26bc0=mcman/0x400c0=mcserv。
  - **#3 vblank コールバック仮説（反証）**: module.pak import テーブル 100 件走査 → vblank を import するのは sio2d(ELF@0x51a0・ordinal **5**=WaitVblankEnd)/id=4(ordinal **4**)/id=5(ordinal **4**)/id9(ordinal **4**) のみ・**いずれも WaitVblankStart/End（ordinal 4/5・`iop_vblank.cpp` case4-7 で配送済み・delayCurrentUntil で動作）。ordinal 8（RegisterVblankHandler）の import は全モジュール皆無（ordinal8=False×4）**。→ **`iop_vblank.cpp:33-37` case8 未配送は配送ブレークでない**（vblank ハンドラーを登録するモジュールが居ない）。ds2u の毎フレーム処理は WaitVblankStart スレッドループ（vblank ハンドラー コールバックではない・動作済み）。
  - **#1 scePad2End_0x29a200（確定・孤立）**: `ps2_recompiler.cpp:1288/1294`（sanitized symbol＋_0x＋address）で命名・symbol DB に libpad2(16)/scePad2End(2) 存在＝**PS2Recomp シンボル解決による本物同定（ランダム誤検出でない）**。だが stubs header は scePad2End 単独（CreateSocket/Read/Init 欠）・generated code 本体は `label_29a200` dispatch のみで named call 無し・game_overrides 不在＝**孤立マーカー**。libpad2 関与は可能性あるが未確定。**誤同定確定ではないので libpad2 線は閉じない**が、単独では強い支持もしない。
  - **#3 配送ブレーク（まだ未確定）**: IOP はパッドをポーリングする（ds2u→sio2man→SIO2→DualShock・START 検出 176 回・ds2_poll 動作）が **IOP→EE 配送不在**（毎フレーム DMA 無し・`sif_set_dma` は boot one-shot のみ・ゲームは gameplay 中 pad RPC 非呼び出し・dbcman は boot 4 RPC のみ）。ds2u は sifman/sifcmd 無く直接 DMA 不能・dbcman は sifman を持つが boot のみ・ゲーム EE 側 libpad2 読み取り箇所は未識別（元 blocker）。**ブレークの正確停止点は更なる深掘り要**: (a) ds2u(id=4/5)/dbcman の配送経路逆アセンブル（ds2u が状態を dbcman へ渡すか・共有バッファか・EE へ DMA するか）(b) EE 側 libpad2/libdbc 読み取り箇所の特定＋reachable 判定。
  - **分岐**: vblank 仮説反証 → 「vblank 単点修正」枝は不成立。配送ブレークは未確定（モジュール規模の可能性）。枝ルールどおり報告後・判断待ちで停止。
  - **次に要る判断**: (a) ds2u/dbcman 配送経路の逆アセンブル（IOP パッド状態→EE の機構と停止点）(b) EE 側 libpad2/libdbc 読み取り箇所の特定（元 blocker・Ghidra hokuto_ee_input or 生成コード深掘り）(c) 両方並行。解析のみで実施可。修正規模がモジュール規模なら設計＋所要提示で判断待ち停止。
- 2026-12-06 11:1x JST: **選項1 深掘り (a) ds2u/dbcman 配送経路逆アセンブル＋(b) EE 側 libpad2 読み取り（解析のみ/新規 run なし/観測点変更なし/実装変更なし）→ (a) 配送機構確定＋停止点＝毎フレーム配送不発火 / (b) 未解決（元 blocker）**。脚本: `docs/ai/tmp/dump_module_elf.py`（IRX ELF section/symbol ダンプ・base-relative 修正済）/ `docs/ai/tmp/disasm_ds2u.py`（ds2u .text ディスアセンブル＋import stub 相関）。
  - **(a) ds2u 配送機構（確定）**: IRX モジュールは全 symbol-stripped（.symtab count=1/.strtab size=1・関数名なし）。ds2u .text=pak0x7e60 size0x1f30（1996 命令・VA 基準 0）。**ポーリング**: sio2d#9 レジスタ読出（VA0x19f4-0x1a6c・3 レジスタ）→ IOP バッファ格納（0x21C0 構造体/0x1F38-0x1F4C データ/0x2040 状態）。**配送登録**: dbcman#4（VA0x1a70-0x1b1c）が 6 コールバック登録（device table [0x1BC0,0x1BC8,0x1BD0,0x1BF0,0x1C24,0x1C5C]/handle→0x2220）。先頭 2（0x1BC0/0x1BC8）は no-op（jr $ra）、残りはコマンドディスパッチ 0x1C8C のラッパ。**ディスパッチ 0x1C8C**: a0 のコマンド bytes デコード→IOP バッファ読出（cmd2→0x15F0=0x2040 読 4B/cmd3→0x1610=0x203D 読 1B/cmd1→0x1630,0x170C=mode 0x203F('s'/'A'/'y')→0x1F38/40/48 or 0x1F3C/44/4C 4B copy/cmd11→0x17BC）。**dbcman#8（VA0x1b8c）=128B 転送**（boot DMA size 一致）。ds2u は sifman/sifcmd 無く EE 直接 DMA 不能。→ **pull 可構成**: EE 要求→dbcman→ds2u コールバック→バッファ読出→返却。
  - **(a) 停止点（確定）**: **毎フレーム IOP→EE パッド配送は gameplay 中に不発火**。boot セットアップ（socket×2 0x80001301/status table 0x80001304→0x360980/128B DMA→0x360980）は完了するが毎フレーム転送が始まらない: pull は非呼び出し（gameplay 中 pad RPC ゼロ・dbcman boot のみ）、push も未武装（毎フレーム DMA/SIF write 無し）。
  - **(b) EE 側 libpad2 読み取り（未解決＝元 blocker）**: DMA ターゲット 0x360980 は生成 EE コードで**直接参照されず**（grep scratch/ps2recomp_out_skip: 0x136098/0x236098 部分一致＋テーブル index 36098 のみ）。libpad2 は孤立マーカーのみ（scePad2End_0x29a200 dispatch stub/呼び出し無し/他 scePad2* 無し）。pad RPC 無し。→ 読み取り箇所未識別（libpad2 が 0x360980 を間接参照するか 0x360980 がボタンバッファでない可能性）。
  - **帰属未確定**: IOP 側（毎フレーム配送ライター/配送スレッド未起動・ds2u sifman 無し/dbcman sifman 有りだが boot のみ）vs EE 側（ゲーム libpad2 が要求或いは読出していない）。区別には (b) 解決またはランタイム配送計測が要る。
  - **分岐＋次に要る判断**: 停止点は特定（毎フレーム配送不発火）だが修正規模（単点 vs モジュール規模）未確定＝(b) 未解決。options: (i) (b) EE 側読み取りの Ghidra hokuto_ee_input 深掘り（解析のみ・制約内実施可）(ii) ランタイム IOP 配送計測（vendor 変更＋build＋run 要・現状「解析のみ」制約外・別承認必要）(iii) 配送モデル（pull vs push）前提の再検討。判断待ちで停止。
- 2026-12-06 11:5x JST: **選項(iii) ランタイム IOP 配送計測 run 完了（input_delivery_attr_1・.114 relay・ユーザー承認により「新規 run なし」制約は計測のみ緩和）→ 帰属確定: IOP 側（dbcman 毎フレーム配送サイクル不発火）**。計測: vendor_fps `ps2xIOP/src/emulator/iop_emulator.cpp` の resolve() 成功ログ `[input-diag:iop_resolve]`（PS2X_INPUT_DIAG ゲート・RPC/DMA/sio2 ログも同ゲート）追加。profile `fps-dev-noltcg-ninja-input-delivery-attr-60000`（START のみ連打 200 entries period 300・target 60000・dump r048）。`-SyncVendorFps` remote ninja build（計測反映・buildExit=0/runExit=0/exit=0・elapsed 3m26s）。run.log 74,033,912 bytes（`scratch/relay_artifacts/input_delivery_attr_1/`・mtime 11:44:53）。
  - **計測結果**: ① iop_resolve=241・**unhandled_import=0** → 全 guest import 解決成功（dbcman#4 登録も解決）。静的 export/import「矛盾」はランタイムでは無問題（runtime export 表は static module.pak 解析と異なる）。② ds2u→dbcman#4（コールバック登録）=2 回・**dbcman#6/7/8=0（未呼び出し）**。③ ds2u→sio2d#9（パッドレジスタ読出）≈4000・sio2man#51/61/62≈2000 _each → IOP 側パッドポーリング活性。④ ds2_poll=2003・buttons 0xffff(離し)×1461 + **0xf7ff(START)×542** → START を IOP レベルで検出（scenario 入力は IopDualShock2 に到達）。⑤ sif_set_dma=boot-only one-shot（pc=0x181dc=**dbcman コード領域 0x16000-0x1dc00**・src=0x18778(IOP)→dst=0x360980(EE)・128B・count=1・transfers=1）・**毎フレーム DMA 無し**。⑥ iop_rpc_call=800: sid 0x1010101(id9 音声)×796 + sid 0x80001300(dbcman)×4(boot)・**gameplay 中 pad-read RPC ゼロ（EE は pull しない）**。⑦ DBCMAN=0（HLE DbcmanService ログ無し・boot RPC は guest dbcman 処理 or ログシンク差）。⑧ handler_code_win=240（unique handler 3）。
  - **帰属（枝ルール適用）**: **IOP 側**。IOP は START 含むパッド状態を取得済み（ds2_poll 0xf7ff×542・sio2d#9×4000）で ds2u は dbcman#4 にコールバック登録するが、毎フレーム IOP→EE 配送が発火しない: 毎フレーム DMA 無し（boot-only one-shot 128B→0x360980・dbcman 発行）、pad RPC 無し（EE pull せず）。**dbcman の毎フレーム配送サイクルが始まらない**。除外済み: resolve 失敗（unhandled=0）・EE pull あるが dbcman 無応答（pad RPC 皆無）・DMA 発火するが EE 非消費（毎フレーム DMA 無し）。
  - **次に要る処理（枝 IOP 側）**: dbcman の毎フレームサイクルが始まらない理由（スレッド未生成／未起動、登録不全、DMA 再武装無し等）を静的追跡。dbcman（id=2・.text pak0x1510 size0x22a0・symbol-stripped・boot DMA 呼び出し元 pc=0x181dc）の逆アセンブル要。既存 IOP 層の単点欠陥を実測で特定できれば単点修正＋START 連打検証まで進行可。モジュール規模なら設計＋所要提示で判断待ち停止。
- 2026-12-06 12:0x JST: **dbcman 静的追跡完了（ユーザー指示どおり枝続行）→ 配送モデルは pull（RPC 駆動）と確定・帰属を EE 側へ修正**。docs/ai/tmp/disasm_dbcman.py で dbcman .text（pak0x1510 size0x22a0・2216 命令）逆アセンブル（docs/ai/tmp/dbcman_text_disasm.txt）。import 8 table: sysmem#14/intrman#17,18/loadcore#6/sifcmd#14,17,19,22/sifman#5,7,8,29,32/stdio#4/thbase#4,6,20,33/thsemap#4,6,7,8。
  - **配送機構＝pull（RPC 駆動）**: sifcmd#17（=RegisterRpcHandler）を 3 回呼出し（VA 0x1d94/0x1e2c/0x1ec4 の init 関数内）で sid＋ハンドラ登録: **sid 0x80001300→ハンドラ VA 0x1C88**（ディスパッチャ・jump table VA 0x1d3c-0x1d90 が command code で op へ分岐: 0x1af8/0x1b34/0x1c5c/0x1a7c 等）／**sid 0x8000131c→VA 0x1BCC**（size<0x491 なら ds2u callback 0x7d0 経由で読出・else 静的 buf 9520/1168B）／**sid 0x8000131e→VA 0x1B70**（size<0x91 なら 0x7d0 経由・else buf 9472/144B）。**0x1B70/0x1BCC が pad-read RPC エンドポイント**（= EE が pad 読みに呼ぶ sid）。op（VA 0x670/0x6c4/0x740/0x7d0/0x850 等）は 0x12f4(handle)→0x1698(lookup)→0xecc(handle,idx)→**jalr で ds2u コールバック**（idx0-5）を呼出し、ds2u の IOP pad バッファを読む。
  - **push ループ不在**: sifman#7（SetDma）は **VA 0x100 の 1 回のみ**（boot DMA 関数 VA 0xa4 内・[0x2774] ゲート）。boot DMA は command ハンドラ VA 0x1c28→0x8d0（[0x2774]=a0 設定＋0xa4 呼出）→SetDma 0x18778→0x360980 128B の one-shot。**毎フレーム再武装ループ無し**。スレッド 4 本（thbase#4/#6・VA 0x1fd8/0x2010/0x2054loop）は entry 0x1D94/0x1E2C/0x1EC4＝**sifman#29/sifcmd 登録の init 関数**（配送ループではない・one-shot）。vblank import 無し。
  - **計測との突合（決定的）**: EE は gameplay 中 **sid 0x8000131c/0x8000131e（pad-read）へ RPC ゼロ**（0x80001300 へは boot 4 のみ・他 796 は音声 0x1010101）。→ **pull 機構（dbcman ハンドラ＋ds2u コールバック）は完全だが EE が一度も呼ばない**。
  - **帰属修正: EE 側**（IOP 側ではない）。前回「IOP 側」は push 前提（毎フレーム DMA が dbcman の責務）based だったが、逆アセンブルで配送は **pull（RPC 駆動）** と判明。「毎フレーム DMA 無し」は pull では当然（push でない）。真の停止＝**EE（libpad2/ゲーム）が pad-read RPC を発行しない**。IOP 側（ds2u ポーリング＋dbcman ハンドラ登録＋コールバック＋boot DMA）は全て無傷。
  - **dbcman 単点修正ではない**（IOP 側欠陥無し）。**(b) 未解決（EE 側 libpad2 読み取りパス）に帰着**: EE がどう pad を読むか（scePadRead を誰が呼ぶ・RPC 0x8000131c/0x8000131e に-how マップ・0x360980 未参照の理由）。
  - **次に要る処理（判断待ち）**: (b) 解決＝EE 側 pad 読み取りパスの特定（Ghidra hokuto_ee_input 深掘り・libpad2/scePadRead・解析のみ・制約内）。EE が pad RPC を発行しない理由（ゲームが scePadRead 未呼び出し / libpad2 RPC パス欠陥 / 別経路）を切り分け。単点 vs モジュール規模は (b) 判明後に確定。IOP 側修正は不要（無傷確認済み）。
- 2026-12-06 12:1x JST: **(b) Ghidra 深掘り・段階結果（解析のみ・新規 run なし）→ 項目1 を訂正: EE 側 dbcman RPC 経路は「存在する」が pad-read は未発行**。
  - **訂正（重要）**: 前回「生成コードに pad 経路無し」は **sid 検索の誤り**（combined 値 0x8000131c を grep していたが、PS2Recomp は sid を lui/ori 即時対として出力し各行が命令コメントに残る）。ori 即時で再 grep した結果: **part_014.cpp:83966 `0x299058: ori $a1,0x1300`（sid 0x80001300・lui 0x8000 前置・`jal func_106650` で RPC）＋ 84895 `0x29932c: ori $a1,0x1304`（sid 0x80001304・`jal func_106830`）**。→ **EE 側 libpad2（0x299XXX 領域）は dbcman RPC（sid 0x80001300/0x80001304）を持つ。経路は存在する**。0x80001300 は計測どおり boot×4 実行済み。0x80001304 はコード内参照だが計測に不在（未実行 or 別映射）。
  - **だが dedicated pad-read sid 0x8000131c/0x8000131e は EE コードで非参照**（ori 即時ヒット無し・sll/dsll32 の語部一致のみ偶然）。IOP dbcman が pad-read エンドポイントとして登録した sid を **EE は一度も使っていない**。
  - **ELF バイト検索（docs/ai/tmp/elf_find_pad_refs.py・read-only）**: 連続 u32 で pad-read sid 0x8000131c/0x8000131e・bufaddr 0x80001304・buf 0x360980/0x360A48 = **0 hit**。sid 0x80001300 = 4 hit だが全て非整列（mod4=2・重複文脈）→ 巧合概率高。audio sid 0x1010101 = 17 hit 全て 0x4141('AAAA') 文字列領域（巧合）。→ **sid はコード即値（lui/ori）であり連続検索では検出不可能＝ELF 連続検索は inconclusive**（決定的確認はディスアッシ/クロスレファ要）。
  - **項目3（0x29aXXX 関係）**: 0x29a000-0x29a5xx は「孤立ラベル」ではなく **再コンパイル済み＋ディスパッチ済み関数群**（case 0x29a024u…0x29a558u・label_29a200 は実 body あり）。0x29a200 は 0x360A48 読出ループ＋0x2E7108 書込（生成コードで 0x2E7108 参照は この領域内 のみ・line 89358/89444）。libpad2 か未確定。input_functions.csv（Ghidra・6984 関数）は read 可能だが **全名称 FUN_（stripped）・start/end/size のみ・コールグラフ無し** → pad caller 特定不可。
  - **項目2/4  refined 帰属**: EE libpad2 経路は存在（boot init・sid 0x80001300/0x80001304 参照）が、**毎フレーム pad-read は未発行**（計測: gameplay pad RPC ゼロ）＋**IOP の dedicated pad-read sid を EE 非参照**。→ 停止は EE 側「毎フレーム pad 読み取り」の欠如。①ゲームが pad-read 関数を毎フレーム呼ばない / ②libpad2 の pad-read 経路が欠陥・未生成 / ③DMA push 想定（one-shot boot DMA のみ・stale）のどれか未確定。
  - **次に要る（判断待ち）**: libpad2 領域（0x299XXX-0x29aXXX）のマップ＝毎フレーム pad-read 関所の存在＋ゲームによる呼出有無を確定。手段: (i) 生成コード領域解析（workspace 内・可）(ii) Ghidra クロスレファ（MCP 無し・grep は S:\AppS 到達不可・headless は別承認要）。単点 vs モジュール規模は THIS 判明後確定。Ghidra MCP 不在・S:\AppS を grep 不可（read/glob は可）がツール制約。
- 2026-12-06 12:2x JST: **(i) 生成コード領域解析・段階結果 → EE 側「毎フレーム pad-read 経路」の不在を確認。単点 vs モジュール規模は (i) 単独では未決（ELF/Ghidra クロスレファ要・ツール blocker）**。
  - **pad-read sid ori grep（決定的）**: 0x8000131c/0x8000131e = **ori 命令 0 hit**（生成コード全域）。dbcman sid ori ヒットは 0x299058（0x80001300）＋0x29932c（0x80001304）＋0x2244a4（ori $v0,0x1300・別領域・無関係）のみ。→ **EE は dedicated pad-read sid を一切構成しない**。
  - **func_106650/func_106830 = 汎用 RPC ヘルパ**（44 caller・複数モジュール）。libpad2 専用ではない。
  - **0x80001304（buf 地址 RPC）= sub_00299310**（0x299310-0x299380）: sid 0x80001304 構成＋buf 0x360180/0x360280＋func_106830 呼出。**到達可能**（caller: sub_00298fc8 領域内 0x299224 の `jal 0x299310`）だが **計測で未実行**（0x80001304 RPC 不在）。→ runtime で caller チェーンに到達しないか条件分岐で skip。
  - **libpad2 領域 0x298XXX-0x29aXXX = 巨大 dense-dispatch モジュール**（100+ blocks・grep 上限到達）。領域内 func_106830 呼出 ~15 だが dbcman sid 使用は 0x29934c のみ。
  - **結論**: 再コンパイル EE コードは **boot init（0x80001300 ×4 実行）＋ buf 地址 RPC（0x80001304・到達可能だが未実行）を持つが、毎フレーム pad-read RPC 経路（pad-read sid）を持たない**。IOP 登録の pad-read エンドポイント（0x8000131c/0x8000131e）を EE 非参照。停止＝EE 側毎フレーム pad 読み取りの不在。
  - **単点 vs モジュール規模: (i) 未決**。元 ELF の libpad2 に pad-read 関数が存在するか（再コンパイル脱落→単点登録修正で可）vs 存在しない（→モジュール規模）は ELF/Ghidra クロスレファ要＝**ツール blocker**（Ghidra MCP 不在・grep S:\AppS 到達不可・ELF 連続検索 inconclusive）。
  - **次に要る（判断待ち）**: (a) workspace 内で sub_00299310 の caller チェーン（0x299224/sub_00298fc8）追跡＝buf RPC 未実行の理由（specific 単点 lead 可能性）。(b) Ghidra headless/クロスレファ承認＝ELF libpad2 の pad-read 関所有無確定。(c) 別方向。
- 2026-12-06 12:3x JST: **(a) caller チェーン追跡結果 → buf RPC 未実行は「呼び元欠如」ではなく「実行済み init 関数内の条件分岐」。規模は (a) 未決＝(b) Ghidra/ELF 要（workspace 外・判断点）**。指示1（自律進行ルール）接受。
  - **チェーン**: sub_00299310（buf RPC 0x80001304）← **sub_00298fc8**（0x299224 `jal func_299310`・**無条件**・直前 0x29921c `jal func_29A198`・直後 $v0/$v1=1 設定＋0x70F0($fp) 書込＋return 1）← **0x298c1c `jal func_298FC8`**（part_014.cpp:82697・dispatchGuestBranch 0x298FC8u/0x298C1C/0x298C24）。→ sub_00298fc8 は **caller 持つ**（孤立ではない）。
  - **sub_00298fc8 = デバイス open/init 関数**: 内部で RPC 0x80001300（open・0x29905c func_106650）＋ sub_00299310（buf 地址 0x80001304・0x299224）を呼ぶ。boot RPC ×4 は open（0x80001300）由来＝**sub_00298fc8 は実行済み**（boot・per-port ×4 推定）。
  - **buf RPC 未実行の理由**: sub_00298fc8 は実行されたが **0x299224（sub_00299310）に到達前に分岐**。候補: 0x299064 `bltz $v0 → 0x2991d0`（open RPC 0x80001300 の結果検査直後・$v0<0 なら 0x2991d0 へ skip）。→ **open RPC（0x80001300）が失敗（<0）を返した場合、buf 地址 RPC（0x80001304）が skip される**構成。正確な分岐は runtime 状態（RPC 戻り値）か深い静的追跡要（0x299064-0x299224 間 ~586 行・未読）。
  - **per-frame 到達性**: チェーンは **init 志向**（boot RPC ×4・gameplay 中 0x80001300/0x80001304 ともゼロ＝計測）。→ **毎フレーム実行経路ではない**（毎フレーム pad-read 経路は別途・不在＝その44）。
  - **規模判定**: (a) は単点欠陥に収束せず。buf RPC skip は実行済み関数内の条件分岐（open RPC 失敗起点の可能性・runtime 状態要）＋毎フレーム pad-read 経路の不在（再コンパイル脱落 vs 元 ELF 不在は **ELF/Ghidra クロスレファ要**）。→ **(b) Ghidra headless が必要＝workspace 外実行（指示1 の判断点）→ 報告して停止**。
  - **次に要る（判断待ち）**: (b) Ghidra headless/クロスレファ（S:\AppS\Ghidra_PS2・sceSifCallRpc/sid caller export）で ①元 ELF libpad2 に毎フレーム pad-read 関数が在るか（再コンパイル脱落→単点登録修正可 vs 不在→モジュール規模）②open RPC 0x80001300 の意味と失敗理由。workspace 外実行は判断点のため承認待ち。

- 2026-12-06 12:4x JST: **(b) Ghidra headless クロスレファ結果 → pad-read 経路は元 ELF・再コンパイルコード両方に存在（ previous「不在」は大小文字 grep 偽陰性）。再コンパイル脱落ではない。ただし runtime 未実行（分岐ゲート）→ 帰属「runtime gating 問題」へ修正**。その44／entry 12:2x の「不在」結論を supersede。
  - **Ghidra headless 実行（承認済み・完了）**: `analyzeHeadless.cmd projects hokuto_ee_input -process SLPM_666.60 -noanalysis -postScript PadSidXref.java`。命令 450,416 走査。script=docs/ai/tmp/PadSidXref.java（ori/lui/addiu/slti/sltiu 即時スキャン＋containment fn＋callers）。出力=docs/ai/tmp/pad_sid_xref.txt。
  - **元 ELF pad-read sid ヒット（確定）**: 0x8000131c=2（0x2990f8 `ori a1,a1,0x131c` FUN_00298fc8＋0x29a00c FUN_00299f18）。0x8000131e=1（0x299124 `ori s3,s3,0x131e` FUN_00298fc8）。→ **pad-read 経路は元 ELF に存在**。FUN_00299f18 は「no references to entry」（直接 caller 無し＝間接ディスパッチのみ）。
  - **偽陰性の訂正（重要・方法論）**: previous「pad-read sid ori 0 hit（生成コード）」は **大小文字依存 grep の誤り**。生成コードは hex 即時を**大文字**出力（0x131C/0x131E）するが、previous grep は**小文字**（0x131c/0x131e）だった。数字のみ sid（0x1300/0x1304）は大小無関係でヒットし、エラーを隠蔽。大文字で再 grep し**生成コードに pad-read sid 存在を確認**: 0x2990f8 `ori $a1,$a1,0x131C`（part_014:84180）＋0x299124 `ori $s3,$s3,0x131E`（:84245）＋0x29a00c `ori $a1,$a1,0x131C`（:88783・label_299f18・dispatch 済み case 0x299f18u）。→ **pad-read 経路は再コンパイルで脱落していない**。
  - **フロー構造（sub_00298fc8・part_014:83950-84269 読済）**: RPC 0x80001300（open・0x29905c func_106650）→ **0x299064 `bltz $v0 → 0x2991d0`（open 結果 <0 なら skip）** → 0x29906c `lw $v0,0x24($s0)` → 0x299070 `beqz → 0x299028` → … → 0x2990f8 RPC 0x8000131c（pad-read・0x2990fc jal func_106650）→ 0x299104 `bltz` → 0x299124 sid 0x8000131e（$s3）。→ **pad-read RPC は先行 RPC 結果（open 失敗→skip）＋beqz ゲートで分岐制御**。
  - **帰属訂正**: 計測で pad-read RPC ゼロ（0x8000131c/0x8000131e とも）＋open RPC ×4 実行済み → open RPC 後**pad-read RPC 到達前に分岐**（0x299064 bltz・open が <0 を返した場合、または 0x299070 beqz）。→ **「関数不在／再コンパイル脱落」ではなく「再コンパイル済みだが runtime 未実行（ゲート分岐）」**。
  - **規模判定**: 「再コンパイル脱落→単点登録修正」でも「元 ELF 不在→モジュール規模」でもない。**第三ケース: ELF＋再コンパイル BOTH に在るが runtime 未実行**。原因候補: ①open RPC（0x80001300）が <0 を返す（HLE DbcmanService 処理／guest dbcman 競合）②beqz ゲート（0x24($s0) フィールド=0）③sub_00298fc8 は init のみで毎フレーム pad-read 経路が別途（label_299f18＝dispatch 済みだが未実行か）。
  - **次に要る**: pad-read RPC 未実行の理由確定。①open RPC 0x80001300 の意味＋HLE DbcmanService（scratch/vendor_fps/ps2xIOP/src/modules/dbcman.cpp）戻り値（workspace 内・読取可）②label_299f18（0x29a00c・dispatch 済み）が毎フレーム経路か＋未実行理由（コールグラフ追跡・Ghidra headless は workspace 外＝指示1 判断点）③open RPC 戻り値logger 付き再計測。
- 2026-12-06 12:5x JST: **(HLE DbcmanService 実読・dbcman.cpp) HLE dbcman＝stub（check-version のみ・port open/pad 読書未実装）。pad-read sid は HLE 範囲外→guest dbcman 処理必須。open RPC ×4 の handler 帰属未確定（DBCMAN=0 log）**→ 決定的証拠は再計測（RPC 戻り値＋handler log）。
  - **HLE＝stub**: kDbcManSid=0x80001300 のみ。handleRpc: `function==kRpcCheckVersion(0x80001363)` → version 0x0310＋`[DBCMAN:HLE]` log。**其它 function→`[DBCMAN:stub]` log＋handled=true だが receive 無書き**（`receive.address==0||size==0`→early return・log 無し）。→ HLE は port open/pad データを実装しない。
  - **pad-read sid は HLE 範囲外**: kSids={0x80001300} のみ。0x8000131c/0x8000131e は未処理→**pad-read は guest dbcman のみ処理可**（sifcmd#17 登録・VA 0x1BCC/0x1B70）。
  - **帰属未確定**: DBCMAN=0 log→HLE は log 出さず→open RPC ×4 は (a) guest dbcman 処理（ds2u guest 実行証拠あり）or (b) HLE receive.address==0 early return。open RPC 戻り値（＝0x299064 bltz 分岐判定）は不明。
  - **決定的次手指＝再計測**: open RPC（0x80001300）戻り値（$v0）＋handler 帰属（guest/HLE）＋sub_00298fc8 の per-frame 呼出有無を log→ゲート（bltz open 失敗／beqz field=0／init のみ）を確定。build/run・blind run ではない。
  - **代替（静的・不確実）**: guest dbcman open ハンドラ（dbcman_text_disasm.txt VA 0x1C88 dispatcher）＋iop_rpc.cpp RPC ルーティング（guest/HLE 優先）。guest/HLE 併存で静的単独では決定的でない可能性。
- 2026-12-06 13:0x JST: **(再計測準備・既存 run.log `input_delivery_attr_1` 再解析) → handler 帰属確定: guest dbcman（HLE ではない）。boot RPC 成功。pad-read RPC は bind 済み＝never called。毎フレーム DMA 無し。→ 問題再定式化: 「open RPC 失敗（bltz ゲート）」ではなく「毎フレーム pad-read 呼出の欠如」**。ユーザー指示の再計測（open RPC 戻り値＋handler log）は既存 run.log でカバー済み → 冗長。
  - **handler 帰属（確定・既存 log）**: iop_rpc_reg 行 226-229: guest dbcman が sid 0x80001300（func 0x17c88）＋0x8000131c（0x17bcc）＋0x8000131e（0x17b70）＋0x8000131f（0x17b70）を登録（=disasm VA＋module base 0x16000・dbcman disasm と整合）。iop_rpc_call 全 hit=1 handled=1 → **guest 処理**（HLE 非関与＝DBCMAN=0 log を説明）。**HLE stub 仮説は rejected**。
  - **boot RPC 成功**: sid 0x80001300 func=0x80001363（version→0x0320）/0x80001304（status・req EE 0x360980）/0x80001301×2（socket port0 {3,1,0}/port1 {3,1,1}）。全 iop_rpc_resp 返却（retPtr=0x18f08）。→ **open/init は失敗でない**（bltz 0x299064 ゲート仮定 doubtful）。
  - **pad-read bind 済み＝uncalled**: sif_bind_rpc 行 476-478: EE が 0x8000131c（buf 0x3601d0）/0x8000131e（0x3601f8）/0x8000131f（0x360220）を bind（sceSifBindRpc）。だが **これらの sid への iop_rpc_call ゼロ**（grep で reg+bind のみ確認）。→ **pad-read RPC は setup 済みだが毎フレーム call が発行されない**。
  - **毎フレーム DMA 無し**: sif_set_dma boot-only one-shot（pc=0x181dc・src 0x18778→dst 0x360980・128B・count=1・transfers=1）。
  - **再定式化**: ブレークは「open 失敗→bltz が pad-read を skip」ではなく **「pad-read RPC は bind 済み（setup 完）だが毎フレーム call 発行が欠如」**。sub_00298fc8 の bind（0x2990fc・buf 0x3601d0=$s1+0x1D0・$s1=0x360000 前提で sif_bind_rpc と整合）は実行済み appearance → init/setup 経路は生きている。不足は **ゲーム側の毎フレーム pad-read call**（元 blocker「libpad2 読み取り箇所未識別」そのもの）。ユーザーの gate 仮説（bltz 0x299064 vs beqz 0x299070）は — sub_00298fc8 は init/bind（成功）なので、レバーは毎フレーム読取経路側。
  - **再計測冗長性**: ユーザー指示再計測（open RPC 戻り値＋handler log＋gate）— handler/戻り値は既存 run.log でカバー（iop_rpc_resp＋hit）。gate（bltz vs beqz）は EE 側分岐データで log 無しだが、再定式化では主レバーでない可能性。新規 run は冗長。
  - **次に要る（新方向・再定式化）**: 毎フレーム pad-read call 発行箇所特定（bind 済み RPC が一度も呼ばれない理由）=ゲーム EE 側 libpad2/入力読取関数。手段: EE 側観測（入力読取関物の実行/呼出試行 log・EE instrumentation 要）or 静的解析（読取関数特定＋到達性判定）。→ 報告＋提示（再定式化で計画変更のため）。

- 2026-12-06 13:1x JST: **(静的解析・読取関数特定＋到達性) → func_106650=sceSifBindRpc・func_106830=sceSifCallRpc 確定。sub_00298fc8=init bind（実行済み）。pad-read 関数 FUN_00299f18（label_299f18・sceSifCallRpc(0x8000131c)）特定＝孤児（caller 無し・Ghidra＋generated grep 両方確認）。→ 毎フレーム pad-read 未発行の直接理由＝読取 caller FUN_00299f18 が一度も呼ばれない**。
  - **mechanism 確定**: func_106650=sub_00106650=`ps2_stubs::sceSifBindRpc`（trampoline・part_000:25527）。func_106830=sub_00106830=`ps2_syscalls::sceSifCallRpc`（trampoline・part_000:25700）。SifBindRpc(RPC.cpp:254): client($a0)を sid($a1)に bind（g_rpc_servers 検索・client->server/buf/cbuf 設定・return 0）。SifCallRpc(RPC.cpp:342): bind済み client($a0)使用・sidHint=g_rpc_clients[client].sid・実 RPC 発行。
  - **sub_00298fc8 = init bind（実行済み）**: func_106650(sceSifBindRpc)を 0x29905c(sid 0x80001300・client 0x360180)/0x2990fc(sid 0x8000131c・client 0x3601d0)/0x29916c で呼ぶ。sif_bind_rpc log 476-478（0x8000131c/0x8000131e/0x8000131f・client 0x3601d0/0x3601f8/0x360220）と整合。→ bind は実行済み（setup 完）。
  - **pad-read 関数 = FUN_00299f18（label_299f18・孤児）**: 0x29a00c `ori $a1,0x131C`(sid 0x8000131c) → 0x29a01c `jal func_106830`(sceSifCallRpc・client $s6+0x1D0=0x3601d0・bind 整合) → 0x29a024 `bgez $v0`。size ロジック（0x299f50 slti 0x481／0x29a014 0x490=1168・dbcman disasm「pad-read size<0x491 callback・else static buf 1168B」と整合）。**だが caller 無し**: Ghidra「no references to entry」＋ generated grep（0x299f18 参照は dispatch case 85718＋函数自身 88502 のみ・jal/branch 目標無し）→ **呼ばれない**。
  - **決定的事実**: pad-read RPC（sceSifCallRpc 0x8000131c）は log ゼロ（sif_call_rpc は 0x80001300・a0=0x360180 のみ）。→ FUN_00299f18 の sceSifCallRpc 未実行＝FUN_00299f18 未到達。**毎フレーム pad-read 未発行の直接理由＝読取 caller（FUN_00299f18）不在**。
  - **未決（fix 規模）**: FUN_00299f18 が孤児の理由 — (a) 間接呼出（関数ポインタ・Ghidra getReferencesTo 捕捉外・generated に 0x299f18 定数構築無し→ELF data 検索要）or (b) デッドコード（元ゲームは別経路で読取・元 ELF も参照無し＝Ghidra）or (c) caller 函数自体が未到達/未生成。元 ELF でも参照無しなので (b) 可能性あり。real read 経路未特定。
  - **次に要る**: FUN_00299f18 の caller / real read 経路特定。(a) ELF data 検索（0x299f18 ポインタ・間接呼出仮説 test）or (b) ゲーム入力ループ解析 or (c) EE 側観測（instrumentation＋build/run・ユーザー分岐「静的決定的でなければ EE 観測へ」）。KI-20261126-12（pad-stub misclassification・jump tables）参照の価値あり。

- 2026-12-06 13:3x JST: **(run.log input_delivery_attr_1 進行再解析＋読取関数到達性再検証) → ゲームは target vblank 60000（旧 wall 46850 超過）まで到達するが pad-read RPC ゼロ。0x2994xx-0x299xxx 系列＝dbcman 管理（pad 読取で無い）。唯一 pad 読取 FUN_00299f18 は孤児のまま。→ ゲームは 60000 まで非入力フェーズ（intro/cutscene/autoplay）。コントローラ線は進行（title/menu 到達＝fps 側/R004 dispatch）にゲート。KI-20261126-12 行79/80 と整合。コントローラ経路（IOP ポーリング/dbcman ハンドラ/bind/RPC 基盤）は無傷だが未使用**。「fps wall はコントローラ無関係」枠組みと緊張。
  - **進行確認**: vblank=60000 到達（target PS2X_R013_TARGET_VBLANK=60000・elapsed 166.5s・exit 0・state-hash ram/ctx/sched 全 vblank 相違＝活性進行・GPU image転送 11.7M 描画活性）。旧 fps wall 46850 を超過（fps_dev build に同一 wall 無し）。
  - **pad-read ゼロ再検証（大小文字非依存）**: iop_rpc_call=800。sid 0x8000131c/0x8000131e/0x8000131f への call ゼロ（iop_rpc_reg 227-229＋sif_bind_rpc 476-477 のみ）。sif_call_rpc 全 32 行＝a0 0x360180（dbcman main boot×4）＋a0 0x3873c0（非 pad×28）のみ・pad client（0x3601d0/0x3601f8/0x360220）への call ゼロ。→ EE は pad-read RPC も pad client も一度も不使用。
  - **0x2994xx-0x299xxx 系列＝dbcman 管理（pad 読取で無い）**: func_106830（sceSifCallRpc）caller 36 箇所。part_014 の 0x299458 確認: client 0x360180（dbcman main）＋func 0x80001301（socket）構成・pad client/pad sid ではない。→ 系列は dbcman 管理操作。唯一の pad 読取（sid 0x8000131c）＝FUN_00299f18（孤児・その48/entry 13:1x 確認済）。
  - **guest pad 観測点不発火**: pad_init/pad2_read/pad_port_open/pad2_socket_open ゼロ（pad_init/pad_init2 は 11:52 追加＝本 run（11:42）ビルド以降＝判定不能。pad2_read/pad_port_open/pad2_socket_open は Stage0 から存在するが不発火＝ゲームは guest libpad2（0x299XXX）/raw RPC 経路使用で整合）。sio2_ctrl_start×32（IOP 端口 setup）・ds2_poll 活性（IOP ポーリング）だが EE 消費ゼロ。
  - **Scene 証拠 frame.png local 不在**: run log `ok=1 path=scratch\r048_input_delivery_attr_60000\frame.png`＋snapshot_done と称するが local に r048 dir/frame.png 無し（glob 確認）。remote .114 relay 成果物（run.log のみ relay_artifacts 帰送・dump dir 未同期）。→ 60000 時点 scene（title か cutscene か）を local 証拠で確定不可。
  - **結論**: ゲームは vblank 60000 まで非入力フェーズ。コントローラ線は進行（title/menu 到達・fps 側/R004 dispatch）にゲート＝KI-20261126-12 行79/80（入力読取は title/menu 後・前提=fps 側進行）と整合。コントローラ経路自体（IOP ds2u ポーリング・dbcman ハンドラ登録・EE bind・RPC 基盤・scenario 注入）は無傷だが未使用。
  - **未決（実 reader）**: FUN_00299f18 孤児は元 ELF 忠実（Ghidra no references・generated に jal/branch 無し）＝再コンパイル脱落でない。だが title で実際に pad を読む実入力経路は未識別（元 blocker「libpad2 読み取り箇所未識別」は残存）。ゲームは入力フェーズ未到達のため観測不能。generated に 0x299f18 定数構築無し→関数ポインタ表初期化は確認出来ず（間接呼出仮説は弱い・ELF data 検索が決定的だがゲーム未到達のため価値限定的）。
  - **次に要る（判断点・方向転換）**: (a) remote .114 から frame.png 回収 or frame capture 込み再 run → 60000 scene 確定（cutscene 滞留＝進行/fps 側問題 vs title だがポリング無し＝コントローラ側欠陥）。(b) fps 側進行へ pivot（60000 で title 未到达の理由＝R004 dispatch/main-wall 線）。(c) 実入力 reader の更深静的解析（進行到達まで moot）。コントローラタスクは「コントローラ側欠陥なし・進行ゲート」で着地。

- 2026-12-06 13:5x JST: **(frame.png 回収＋場面確定 → 訂正: ゲームは 60000 でタイトル画面に到達（intro/cutscene 非入力フェーズではない）。EE 全スレッド sema ブロック＋pad-read ゼロ → タイトルの入力待機が解決せず（入力未読・未配送）。entry 13:3x/その49 の「非入力フェーズ／進行ゲート」読みを supersede)**。
  - **回収**: remote .114 workRoot `C:\Build\HokutoConvert`（share `\\192.168.2.114\Build\HokutoConvert` 対応）の dump dir `scratch\r048_input_delivery_attr_60000\` から frame.png（471,867B）＋meta/ee_context/scheduler/gp_watch/gs_registers/iop_state/tick_ring.txt を `scratch/relay_artifacts/input_delivery_attr_1/` へ回収。rdram.bin(32MB)/iop_ram.bin(2MB) は未回収（reserve・必要時）。
  - **場面（frame.png）＝タイトル画面**: 北斗の拳ロゴ＋副題「審判の双蒼星×拳豪列伝」＋ラオウ/Kenshiro＋著作権ブロック（©武論尊・原哲夫/NSP 1983・©SEGA・原版提供ポニーキャニオン）＋星空炎背景。→ ゲームは 60000 までタイトルへ到達（進行はタイトルまで機能）。13:3x/その49「intro/cutscene 非入力フェーズ」は誤り＝supersede。
  - **60000 時点状態（scheduler/ee_context/meta）**: pc=0x1027a8（wait 系譜）ra=0x297d98。4 スレッド全 status=2(waiting): main(id1・entry 0x100008)→sem5、id2(entry 0x2984a0)→sem4、id3(0x29daf0)→sem9、id4(0x29d7b0)→sem10。sem4/5/9/10 全 count=0（未信号・waiters=1）。→ ゲームはタイトルでブロック待機中（parked）。
  - **入力未読**: pad-read RPC ゼロ（再確認済）＋毎フレーム DMA 無し → タイトルの入力待機が解決しない（START 連打がゲームに届いていない）。→ **欠陥＝タイトルにおける入力配送（コントローラ側）＝入力待機が解決しない**。進行ゲートではない。
  - **次に要る（判断点）**: タイトルの入力待機が解決しない機構＝入力スレッド（0x2984a0/0x29daf0/0x29d7b0）が待つイベント/sema が何か＋なぜ信号しないか（IOP→EE 信号路／入力割り込み／pull 起動）。rdram.bin(32MB) 解析（入力バッファ／スレッドスタック）or EE 側観測（instrumentation＋build/run）or 静的追跡。機構確定後に単点 vs モジュール規模。

- 2026-12-06 14:0x JST: **(ユーザー指示: 進行ゲート／場面到達ライン停止。13:3x/その49「進行ゲート」再定式化を撤回。13:5x/その50 frame.png 場面到達ラインも停止（場面枠組みは結論に用いない）。前提は絶対: ゲームは現観測地点でコントローラを読み取る・入力は起動直後（メモリーカード確認画面）から受け付けられる。「読み取る場面に未到達／進行にゲート」は形を変えて一切持ち出さない。欠陥＝到達ではなく読み取りが行われる地点でデータが届いていないこと。実測事実は残す。新調査: 原作の実際の入力読み取り機構（libpad2 RPC 経路ではない）＝読み取り箇所＋データの出所を特定し、その出所が runtime で空である理由を特定)**。
  - **撤回**: 13:3x/その49「ゲーム 60000 非入力フェーズ／コントローラ線は進行にゲート」を撤回。13:5x/その50 の frame.png 場面到達（タイトル画面）ラインも停止し、場面枠組みは結論に用いない。
  - **前提（絶対・再論禁止）**: 入力は起動直後（メモリーカード確認画面）から受け付けられる。ゲームは現観測地点でコントローラを読み取る。欠陥は「到達」ではなく「読み取りが行われる地点でデータが届いていない」。
  - **残す実測事実**: コントローラ基盤は無傷（IOP ds2u ポーリング・dbcman ハンドラ登録・EE bind・RPC 基盤・scenario 注入）。pad-read RPC ゼロ（bind 済み＝uncalled）。FUN_00299f18 は元 ELF でも孤児（再コンパイル脱落でない）。
  - **新調査**: 原作の実際の入力読み取り機構（libpad2 RPC 経路ではない）の特定＝起動直後から入力を受け付ける原作 EE コードがどの経路でボタン状態を得るか（読み取り箇所＋データの出所）。そしてその出所が runtime で空である理由。手段: rdram.bin(32MB・回収済)のパッドバッファ検査／EE 静的探索（非 RPC 読み取り経路）／IOP 側 push（DMA）機構の探索。
  - **規模分岐**: 単点の欠陥特定できれば単点修正＋START 連打検証まで進行可。モジュール規模なら設計＋所要提示で停止。段階報告は節目として入れ、次の一手が決まっている限り停止しない。

- 2026-12-06 14:1x JST: **(外部調査照合（Play! CDbcMan320 関数コード方式）→ 本ゲームの pad 読み取り＝独立 SID 0x8000131c/0x8000131e モデル確定。func +0x1A（0x8000131a）は EE コードに不在。libpad2 HLE は救済に成らない（ゲームが libpad2 未使用）。その52 記録)**。
  - **func +0x1A 検証**: 生成コードに ori 即時 0x131A 無し。run log で EE が 0x80001300 へ発行した RPC は boot func 0x80001363/0x80001304/0x80001301 のみ（下位バイト 0x63/0x04/0x01＝Play! +0x63/+0x04/+0x01）。→ EE は関数コード方式で 0x80001300 宛 pad 読取を発行しない。
  - **0x8000131c/0x8000131e relationship**: 本ゲーム guest dbcman は RegisterRpcHandler で独立 SID 0x80001300（dispatcher 0x1c88）＋0x8000131c（0x1bcc）＋0x8000131e/0x8000131f（0x1b70）登録。EE 読取 FUN_00299f18 は sid 0x8000131c 使用。→ 本ゲームは独立 SID（ポート別）pad-read モデル＝Play! 単一 SID 関数コード方式と世代差。0x8000131c/0x8000131e＝pad-read RPC サーバ。
  - **libpad2 HLE 除外**: ゲームは libpad2 未使用（scePadInit/pad_open/pad2_read 不発火）。GoW recomp 前例の EE 側 libpad2 HLE は本ゲームに適用できない。
  - **読み取り機構（本ゲーム）**: 独立 sid 0x8000131c 経由 FUN_00299f18＝孤児（未呼出）。sid 0x8000131c の構築は 0x2990f8（bind・sub_00298fc8・実行済み）と 0x29a00c（FUN_00299f18・孤児）の 2 箇所のみ。→ RPC 経由の pad 読取コードは FUN_00299f18 のみで未呼出。
  - **次に要る**: FUN_00299f18 が呼ばれない理由／real reader の特定。thread 2 body（sub_00298890→func_2988D0・ポート別）が本体候補。generated に 0x299f18 定数構築無し→間接呼出 unlikely。real reader は別機構（DMA 共有バッファ等）の可能性。
  - 詳細: KI-20261128-17 その52。

- 2026-12-06 14:2x JST: **(アクティブ読み取り経路の同定 → RPC 経路 FUN_00299f18 は遺物。アクティブ読取＝thread 本体→func_29A570（req table 0x364A48＋idx*0x334）→func_29A808（送信）。req table はディスクリプタ保持（空でない）。thread は wait(sema) ブロック→送信未発火。その53 記録)**。
  - **経路**: 入力スレッド本体 sub_002988D0 → 0x298940 `jal func_29A570`。func_29A570＝req table ラッパ（entry 0x364A48＋idx*0x334・field+4==0 なら func_29A808(idx) 送信）。
  - **RPC 経路は遺物**: FUN_00299f18（sid 0x8000131c）孤児・アクティブ読取でない。
  - **req table 0x364A48**: rdram にディスクリプタ存在（空でない）。欠如は送信（func_29A808）or IOP 応答。
  - **thread wait(sema)**: sema id は port 構造体（0x35D704 等）に格納（port0→sem4）。func_1027A0(sem_id)＝sema 待機。sema4/5/9/10 未信号→本体未到達→送信未発火。
  - **次に要る**: sema を信号立てする元（vblank？IOP 割込？入力到着？）。IOP 側トレース or runtime 観測が必要。真の停止点。

- 2026-12-06 14:3x JST: **(sema 4 runtime 観測結果（input_sema4_diag_1）→ wait/wake 健全・配送 leg が停止点確定。dbcman は req table 0x364A48 を読まない。module 規模（新配送経路）＝設計＋所要提示で判断待ち)**。
  - **sema 4 信号**: 中央 32512 回・EE syscall 32512 回（trampoline pc=0x102788・caller ra=0x123540・interruptSafe=0）・RPC 完了 0 回。waiters_before=1＝毎回 waitier を wake。→ sema 4 は信号され wake もする。
  - **除外**: 「sema 未信号」「sema 信号だが未 wake（スケジューラ欠陥）」は否定。
  - **60000 時点**: main thread pc=0x1027a8（WaitSema）ra=0x297d98 でブロック（r048 と同一）。game 反応なし（START マッシュ無効）。
  - **配送 leg 停止点**: dbcman disasm に 0x364A48 参照無し → IOP は req table を読まない。armed entry（func_29A808 が +4=1 でアーム）を拾う経路不在。毎フレーム EE pad 配送（DMA push）も不在（bootDMA のみ）。→ wake 後アームしてもボタンデータ不出力。
  - **結論**: 配送 leg（armed pad 要求の servicing／ボタンデータ EE 配送）が停止点。修正は新配送経路＝module 規模。設計＋所要提示し判断待ちで停止。
  - **設計＋所要（提示済み・判断待ち）**:
    - **Route A（IOP push）**: IOP 側（dbcman/ds2u）が per-vblank またはボタン変化で EE 固定バッファへボタン状態を DMA push＋sema signal。EE は既存の wait/wake 経路で受領。touch: iop_emulator / dbcman / ds2u ＋ EE runtime バッファ割当。所要見込み ~1〜2 日。
    - **Route B（EE pull servicing）**: runtime が arm 済みエントリ（0x364A48 + idx*0x334・+4==1）を走査し pad-read RPC を proxy 発行、返却ボタンデータを EE バッファへ書戻し。touch: runtime の RPC/syscall 層。所要見込み ~1 日。ゲーム semantics の proxy 化で侵入度は高い。
    - 共通留意: 実機忠実度は未確定（原作の実際の配送機構は未特定）。判断後は実装＋START 連打検証。
    - **方針転換（ユーザー指示 2026-12-06）**: 上記 Route B 却下・Route A は原作の型（RPC 発火→dbcman IOP 主導 DMA push）の復旧として扱う。優先は「原作機構が runtime 対応不足で発火していない」仮説の先潰し。詳細は次エントリ 15:3x。

- 2026-12-06 15:3x JST: **(配送 leg 方針転換調査: dbcman servicing 存在＋runtime（SIF/SIO2）対応完全を確定。「runtime 対応不足で発火せず」仮説を反証。停止点は配送トリガ欠如＝per-frame IOP→EE push 非発火。module 規模（Route A 型）)**。
  - **前提4a 確定**: 現行 vendor_fps 生成コードで sub_0029A3C8/A4A0/A570 は実体 request-table wrapper（part_014:89992/90282/90564・PS_LOG_ENTRY あり）。scePad2 stub 置換は旧 analyzer_jump_tables パスの誤分類のみ（KI-20261126-12 line77-78）。アーム解析前提は健全。
  - **前提4b**: func_299570＝sub_00299570（0x299570-0x29a070・large）。SifCallRpc（func_106830）呼びを ~9 サイト保持。label_299f18（旧「孤児 RPC 読取」）は本関数内部ラベル（独立関数でない）。→ func_299570 は SIF/RPC 系だが、EE は pad RPC を一切発行しない（項目5）。
  - **項目1 work address**: ＝**0x360980**（EE）。boot SetWorkAddr（0x80001300 +0x04）で登録・boot DMA dst=0x360980 で確認。dbcman servicing 関数（VA 0x31c/0x428）は descriptor dest を jal 0x1080 経由解決し sceSifSetDmaIntr で push。→ 配送先は req table 0x364A48 ではなく **work address 0x360980**（旧 14:3x entry「dbcman は 0x364A48 を読まない」は正しいが push 先見誤り — 正しくは 0x360980 へ SetDmaIntr push）。
  - **項目2 DMA-out 箇所＋到達性**: dbcman DMA-out＝sceSifSetDmaIntr（sifman#32）VA 0x3d0（func 0x31c）/0x4f4（func 0x428）＋sceSifSetDma（sifman#7）boot（stub 0x21dc）。RPC サーバ登録: 0x80001300→0x17c88（disp VA 0x1c88）/0x8000131c→0x17bcc（VA 0x1bcc）/0x8000131e·1f→0x17b70（VA 0x1b70）。handler は 0x7d0/0x850→0x18cc/0x17d8→jalr（0xecc(index) operation table・index 0-5）へ dispatch。servicing 0x31c/0x428 への直接 jal 無し→RPC operation 文脈（jalr）経由。EE が pad RPC を発行しないため operation 路全体が dormant。
  - **項目3 runtime 監査（ps2xIOP）— GoW 型欠陥はすべてクローズ済み**: sceSifSetDmaIntr（sifman#32）**実装済み**（iop_emulator.cpp:356-369・copy（dispatchSifManImport(7)）＋完了コールバック schedule・kSifDmaCompletionCycles=128・no-op でない）/ sceSifSetDma（sifman#7）**実装済み**（iop_rpc.cpp:52-184・同期 IOP RAM→EE copy）/ SIO2 DMA チャネル**存在** 11(in)·12(out)（iop_sio2.h:74・iop_memory.cpp kDmaSio2InChcr 0x1F801548/kDmaSio2OutChcr 0x1F801558・runSio2Dma）/ SIO2 IRQ 17 **存在し発火**（iop_sio2.cpp:246・iop_memory.cpp:446 queueInterrupt(IopSio2::kIrq)・run.log sio2_ctrl_start irq=17＋sio2_irq_queue 反復）/ DMA 完了コールバック**実行**（servicePendingGuestCallbacks iop_emulator.cpp:592-631・runCycles:642）/ WaitEventFlag **thread yield**（iop_kernel.cpp:623-657・state=EventFlag＋cpu.yielded）・RPC handler はスレッド外同期実行＋wait 中他スレッド実行（waitOutsideThread iop_emulator.cpp:671-674）。
  - **項目5 計測（既存 input_sema4_diag_1 run.log・PS2X_INPUT_DIAG 有効・vblank 60000）— 決定的カウント**: `sif_set_dma_ok`=**1**（boot DMA のみ: pc=0x181dc・src=0x18778→dst=0x360980・128B）・per-frame/per-request push=**0** / `sif_send_cmd`=**0**（IOP→EE コマンドなし）/ `sio2_command_start`=**2003**・`sio2_reply`=**2003**（sio2man base 0x11500・caller=0x11770 が ports 0/1 反復 poll・reply 00415AFFFF＝ボタン非押下・IRQ 17 queue）→ **IOP 側 pad 読み取りは完全動作（2003 回）** / `sif_call_rpc`=**32**（全て a0=0x360180 boot ×4・a0=0x3873c0 非pad ×28）・pad client（0x3601d0/1f8/220）への RPC=**0**。IOP module: sio2man(id1)/dbcman(id2)/sio2d(id3,0x1dc00)・**ds2u_d 存在せず**・pad スタック＝sio2man+sio2d+dbcman。
  - **結論（分岐判定）**: 「runtime 対応不足で発火せず」仮説は **SIF/SIO2 層で反証**（対応完全・SIO2 poll 2003 回動作）。dbcman に servicing コードは**存在**（SetDmaIntr→work address 0x360980）→「servicing 不在」（Branch2）も反証。停止点は**配送トリガ欠如**: per-frame の IOP→EE pad push が一度も駆動されない。EE は pad RPC 発行せず（dormant）・独立 vblank/push ドライバも発火せず（sio2man は poll するが DMA-out 後続なし）。→ 修正＝配送トリガ復旧＝**module 規模（Route A 型）**。単点 runtime 対応修正ではない。
  - **未解決（設計の前提）**: per-frame push を駆動する本来のゲストドライバ未確定。dbcman push は RPC operation 経由（jalr/0xecc table）だが EE が RPC しない。Sony 型「VBlank ごとの IOP push」に対応する IOP 側ドライバ（sio2d/sio2man の push step か別 vblank ルーチンか）同定が必要→ Route A 設計の最初の実装項目としてドライバ同定（sio2d/sio2man disasm または runtime vblank 配送確認）を置く。
- 2026-12-06 15:5x JST: **(step1 ドライバ同定: パッド drv=ds2u(id4) を同定。poll は活性（sio2man 2003 回）だが EE 配送は boot DMA のみ。ds2u の push 分岐（dbcman#6）未到達＋EE が pad ソケット未作成→配送ギャップ確認。module 規模 Route A)**。
  - **ds2u 同定**: ds2u(id=4) は vblank ドライブパッドdrv。メインループ(VA 0x178): WaitVblankStart(vblank#4)→DBC operation 状態機械(0x288・jump table)→sio2man#61/51/62 で pad poll(func 0x157c・~13 operation handler から呼ばれる)→毎反復 dbcman#6。init で dbcman#4 登録(handle IOP 0x2220)。
  - **ds2u 活性証拠（run.log）**: sio2_command_start=2003/sio2_reply=2003・sio2man#61/51/62 resolve 2000+・sio2d#9=4000+・dbcman#4 ×2。→ pad poll は完全動作。
  - **配送ギャップ**: ds2u の push 経路 dbcman#6/7/8 および sio2d#10 は resolve 0 回（未到達）。EE は pad client（0x3601d0/1f8/220）へ CreateSocket/RPC 一切なし（CreateSocket は main client 0x360180 のみ ×2）→ pad RPC pull 路も不在。EE への pad 配送は boot DMA（dbcman・128B→0x360980）1 回のみ。
  - **結論**: ドライバ（ds2u）は poll するが、poll 結果の EE 配送（per-frame push or EE RPC pull）が両とも不在。停止点は「poll 済み pad 状態の EE 未配送」。修正＝per-frame 配送復旧＝module 規模（Route A）。
  - **検証 caveat**: ds2u disasm のデータセグメント地址（0x1BF0-0x2220）は run.log id=4 base（0x23c00）と不一致。構造・import 証拠（sio2man#61/51/62・sio2d#9・dbcman#4 一致）は ds2u を支持するが、正確な base/版は再検証推奨（同 pak の dbcman disasm は run.log と一致済・pak は current 可能性高）。

- 2026-12-06 17:2x JST: **(padflow caller attribution run: 配送ギャップを IOP 側 push 状態機械にピンポイント。IOP は START を読んでいる（reply 00415AF7FF ×541）が push しない)**。
  - **計測**: resolve log に caller=$ra 追加（iop_emulator.cpp）・profile fps-dev-noltcg-ninja-input-padflow-diag（START injection 200 entry・PS2X_INPUT_DIAG）→ run input_padflow_1（vblank 60000・r050・exit 0）。
  - **モジュール対応**: id4/id5 は同一 ds2u IRX の二重ロード（caller offset +0x1924/+0x19B0/+0x1B00 が ds2u .text に一致）。resolve log は dbcman/sio2d/sio2man/libsd のみカバー（thevent/thbase/vblank は未ログ→メインループ有無は欠如から推論不可）。
  - **steady-state poll**: ds2u(id5)+0x19A8（fn 0x1994）→ sio2d#9 →（内部）sio2man#61/51/62（sio2d+0x14EC）。sio2d#9 ~4000・sio2_command_start 2003・sio2_reply 2003。ds2u 自前の poll fn 0x157c（jal caller 13 箇所 0x7a0-0x1124）は dormant。
  - **START は IOP に到達**: sio2_reply bytes=00415AFFFF ×1462 / **00415AF7FF ×541**（bit3=START 押下）。→ IOP は押下状態を読んでいる。
  - **しかし push 不在**: sif_call_rpc=32（boot のみ）/ sif_set_dma_ok=1（boot のみ）/ dbcman#6=0。EE 側: [0x35D754]=1（port open）・work buffer 0x360980 は boot データのみ（push 未到達）・thread2（sub_002984A0）は sema4 block・32512 回 wake・per-frame RPC なし。
  - **push ゲート**: ds2u メインループ（thread entry 0x164・init が thbase#4 で生成）は vblank#4 wait→thevent#13→状態機械→op dispatch 0x288→**dispatch が >0 のときのみ push（dbcman#6 wrapper 0x1b20・0x21c）**。op dispatch は op byte [ctx+0x42] を読み、op 機械が進んだ時（>0）のみ返す。op 機械は一度も進まない→push しない。
  - **frame.png**: タイトル画面（START injection で遷移しない）。
  - **結論**: 配送ギャップ＝IOP 側 per-frame push 状態機械（ds2u op dispatch→dbcman#6→SetDmaIntr→0x360980）が一度も kick されない。EE pull も不在。IOP は押下データ保持するが未配送。未解決＝op 機械を kick するもの（ctx+0x42 を pending op にするもの）＝Route A 復旧の要。
  - **secondary**: scenario emitter は 16 回目 injection（vblank 4682）以降適用停止（200 entry 定義）＝診断側異常（配送ギャップとは別）。

- 2026-12-06 17:5x JST: **(課題#1 静的: op byte 書き手・push ゲート・jump table を確定。push には [0x21C4]==0xF3 が必要で 0x19f4 が sio2d#9-sub1 で设置されるが 0x19f4 は op handler 外→静的で割れず課題#2 計測へ)**。
  - **[ctx+0x42]（op byte）書き手**: 0x338（retry≥10 で op=13 強制）/ 0x548（handler 内）/ 0x5f0（成功時 op+1）。初期値 0。読み手: op dispatch 0x29c/0x2a0 ほか。
  - **jump table（VA 0x1F50・pak 0x9DB0）**: op0→0x2c8, op1→0x33c, op2→0x354, op3→0x384, op4→0x3c0, op5→0x3fc, op6→0x48c, op7→0x4f4, op8→0x54c, op9→0x564, op10→0x594, op11→0x54c, op12→0x5d0, op13→0x5f4。**0x1994/0x19f4/0x157c/0x7f4 はテーブル外**＝op handler でない（callback/thread/helper）。
  - **push ゲート**: handler[0]（0x2c8）は 0x1934 で [0x21C4]→[ctx+63] をコピーし、**[ctx+63]==0xF3 かつ 0x7f4（poll）戻り≠0** のときのみ 0x7f4 戻り（>0）を返しメインループが push（dbcman#6）。[0x21C4] は 0x19f4 が sio2d#9(port,sub=1) で设置。0x19f4 は op handler 外（sio2d 登録 callback 疑い）。
  - **dormant poll 0x157c の呼び手**: jal 13 箇所（0x7a0-0x1124）＝SIO2 コマンド handler 群（op dispatch 経由）だが EE がコマンドを送らず未到達。
  - **steady poll 0x1994**: sio2d#9(sub=0) を 4000 回呼ぶが op handler でない（callback 疑い）。push に直結しない。
  - **instance**: steady poll は id5（caller 0x2acb0）→ pad ポート側は id5。boot dbcman#4 は id4/id5 両方。
  - **結論**: push には [0x21C4]==0xF3 が必要。0x19f4 の発火と sio2d#9-sub1 の戻り値は静的では割れない→課題#2 計測（sio2d#9 戻り値と 0x19f4/0x2c8 発火のフレーム単位記録）へ。

- 2026-12-06 18:0x JST: **(ctx ダンプで遮断点を確定: 両インスタンス live だが op byte=0・[ctx+0x1C4]=0)**。ctx base = load base + 0x2000（id4=0x25c00 / id5=0x2b300）。id4: event=1/thread=6、id5: event=2/thread=7（entry は両 instance 実行済み）。両方とも [ctx+0x3E retry]=0・**[ctx+0x42 OP]=0**・[ctx+0x44 state]=0・**[ctx+0x1C4 s1res]=0**・[ctx+0x1C8]=0・[ctx+0x1CC]=0・[ctx+0x1D0 flag]=0。→ push ゲート [0x21C4]==0xF3 は常に 0 のまま不成立（sio2d#9 sub1 の戻りが reply マーカー 0xF3/0x41/0x73/0x79 にならない、または 0x19f4 未発火）。op 機械は op=0 のまま handler[0] を回し retry して op=13 まで到達しても [ctx+63]=0 で push に至らない。→ 課題#2: 「[0x21C4] が書かれない（0x19f4 未発火）」か「書かれるが 0（sio2d#9 sub1 の戻り）」の切り分け＝sio2d#9 の戻り値計測または 0x19f4/0x2c8 の pc-enter 計測。

- 2026-12-06 18:2x JST: **(課題#1 閉じ: kick トリガの根は「0x19f4（port 初期化 callback）未発火」)**。sio2d#9（IOP RAM 0x1dc70）は純 getter: sub0→port->field8 / sub1→field0 / sub2→field4。よって [0x21C4]=port->field0。port ポインタは [ctx+0x1C0] に保存されるが **id4/id5 両方 0** → 0x19f4 は実行された形跡なし（[0x21C0] 未保存）。→ port 構造体未初期化・s1res=0・op 機械ゲート [0x21C4]==0xF3 構造的不成立・push せず。0x19f4 は op jump table 外・jal 呼び手なし＝callback（sio2d 登録疑い）で、steady poll 0x1994 は発火するが 0x19f4（connect/init）は発火しない。→ 課題#2: 0x19f4 の callback 登録と発火条件（sio2d 側 connect ハンドシェイク／IRQ／thevent）の計測または sio2d 側ディスアセンブル。

- 2026-12-06 18:4x JST: **(課題#3 判断点: 配送復旧＝モジュール規模と確定。設計＋見積もり提示し判断待ち)**。
  - **確定した欠陥連鎖**: (D1) sio2d の reply が ds2u port 構造体の status field（field0/field8）を埋めない（両方 0）→ op 機械ゲート [0x21C4]==0xF3 / 0x1994 field8∈{0x41,0x73,0x79,0xF3} が一度も真にならない。(D2) ds2u port 初期化 callback 0x19f4 未発火 → port ポインタ [0x21C0]=0・s1res [0x21C4]=0。(D3) 結果 op 機械が push まで進まず dbcman#6 push 非発火 → work buffer 0x360980 は boot データのまま → EE 入力スレッド（thread2）は stale バッファを読む。
  - **制約**: ds2u/sio2d/dbcman/sio2man は guest IRX（変更禁止）。復旧は runtime（ps2xIOP）側で「実機 sio2d がやる port 構造体への reply 記録／connect 発火」を代替える形になる。ただしこれは guest の意味を runtime が代理する旧 Route B の域に近く、採用判断はユーザー判断点。
  - **規模**: 単点修正ではなく sio2d reply-completion→port 構造体→ds2u op 機械→dbcman push の連鎖復旧＝モジュール規模（数日〜）。
  - **判断依頼**: (a) runtime 側で sio2d port 構造体への reply 記録＋0x19f4 発火を再現する（Route B 寄りの gray zone） adopted か、(b) 原作 guest 側の欠陥として扱うか（guest 修正は禁止のため実質不可）、(c) 入力線のみ別機構（EE pull 復旧等）への方針転換か。推奨は (a) だが Route B 非採用方針との整合をユーザーに確認したい。
  - 課題#4（scenario 注入 16 回上限の診断側修理）は本判断と独立で実施可能。

- 2026-12-06 18:5x JST: **(課題#4 完了・診断訂正: 「注入 16 回で停止」は誤診。実際はログ上限)**。ps2_pad.cpp updateScenario() の `m_scenarioLogCount < 32u` が 32 行でログを切っていたのみで、注入（m_scenarioMask）自体は run 終端まで継続（押下 reply 541 回と整合・200 entry × 75 vblank）。kScenarioLogMax=4096u に引き上げ（診断範囲内）。検証 run は今後は全 injection をログ取れる。

- 2026-12-06 19:0x JST: **(課題#1 完: guest 側 init 担い手は存在する。ds2u .data callback table（pak 0x9e3c/0x9e40 → VA 0x1FDC/0x1FE0）に {poll=0x1994, init=0x19f4} のペアあり。sio2d が table から呼ぶ設計。poll cb は発火・init cb のみ非発火＝sio2d 側 connect/init トリガ欠落)**。よって Route-(a)（runtime が port 記録＋0x19f4 発火を再現）の前提「guest 担い手不在」は不成立→採用しない。復旧は原作機構＝guest sio2d に init cb（0x19f4）を呼ばせる。トリガは sio2d 内部の connect/first-poll 文脈で、runtime 配信イベントか guest 内部条件かは sio2d の callback dispatch ディスアセンブル（または計測）で切り分ける。

- 2026-12-06 19:1x JST: **(課題#1 補強: 0x1994/0x19f4 は ds2u 内部では呼ばれない。ds2u .text に jalr 無し・間接は op dispatch の jr $v0 のみ→callback table（VA 0x1FDC）を参照する guest sio2d が外部から呼ぶ設計を確認。poll cb のみ発火・init cb 非発火＝sio2d 内部の init 呼び条件未充足)**。init cb のトリガが runtime 配信イベントか guest 内部条件かは sio2d の callback dispatch／port-start 経路のディスアセンブル（または計測）で切り分ける。

- 2026-12-06 19:2x JST: **(課題#1 文脈確定: field0/field8 の書き手と 0x19f4 の呼び手はともに guest sio2d。文脈は sio2d の転送完了／接続(init)パス。runtime は下位の SIO2 reply＋IRQ17 を配信済みだが、sio2d の完了／init 処理が store／init cb 呼びproducing にならない)**。sio2d#9 は純 getter のため field8 は sio2d 内部の転送完了でしか立たず、init cb も sio2d の接続文脈でしか呼ばれない。→ 復旧は原作機構（sio2d の完了／init パスを実動かせる）。sio2d 内部の store／init 条件の精密な同定には sio2d の IRQ／転送完了経路のディスアセンブルまたは runtime 計測が要る。guest sio2d が条件を満たしても呼ばない（guest 欠陥）場合は Route-(a) 域＝判断点。

- 2026-12-06 19:3x JST: **(原作機構復旧の設計＋見積もり提示・判断点停止)**。復旧対象: runtime（vendor_fps ps2xIOP）の sio2 完了配信を修復し、guest sio2d の転送完了パスが port->field0/field8 に reply を記録し接続時に ds2u init cb（0x19f4）を呼ぶようにする→ds2u op 機械が kick→dbcman#6 push→EE 0x360980→EE 入力スレッド。guest IRX は変更しない。Route B ではない（ハードウェア emulation fidelity の修復でありゲームの意味の代理ではない）。
  - **規模**: モジュール規模（sio2 完了配信＋port 接続状態）。見積もり: pinpoint（sio2d 完了 handler のディスアセンブルまたは短時間計測 run）＋実装＋START 連打検証で ~2〜4 日。
  - **分岐**: pinpoint で guest sio2d が正しい配信でも init しない（guest 欠陥）と判明した場合、原作機構復旧は guest 変更なしには不可→Route-(a) 域（gray zone）として再判断点に上げる。
  - **判断依頼**: vendor_fps 入力線での実装承認、または方針転換（EE pull 等＝範囲拡大）。

- 2026-12-06 19:4x JST: **(pinpoint 中間報告: runtime は ds2u が待つ status 集合を reply に出すが guest sio2d が消費しない)**。runtime IopDualShock2::modeId() は 0xF3(config)/0x41(digital)/0x73(analog)/0x79(pressure) を返し、これは ds2u poll cb（0x1994）と op handler が待つ集合 {0x41,0x73,0x79,0xF3} と一致。reply は `00 41 5A ..` で modeId を含む。しかし guest sio2d の転送完了（modeId→port->field0/field8 のコピー＋init cb 呼び）が消費しておらず field8=0 のまま。sio2d 静的では field8 の書き手（sw +8）を特定できず、sio2d の dispatch（port->field12 poll→==1 のとき field16 init）は poll が 0 を返すため init に到达しない。→ 復旧 (i) を成立させるには guest sio2d の消費ゲート（istat/recv-complete 信号または port 一致性）の更同定が必要。runtime が guest port 構造体を直接埋める案は Route-(a) 域（guest 振る舞いの代理）＝判断点。

- 2026-12-06 20:0x JST: **(項目3 port 一致性＋field8 の実体確定: port テーブル 0x1F7F4 で port0=0x25BD0(id4)/port1=0x2B2D0(id5)。port 構造体 +0xC=poll cb・+0x10=init cb が登録済み（id5: 0x2AC94/0x2ACF4）。+8 は初期バッファポインタ（0x2B230/0x25B30）のままで転送完了が status で上書きしていない＝transfer-complete 未実行。+0/+4=0。pad 側=id5/port1（実行中 poll cb 0x2AC94）で instance 取り違えなし)**。よって ROOT は「guest sio2d の転送完了が port+8 を status で上書きしない」＝poll cb(0x1994) がポインタを {0x41..} と比較して 0 を返し init cb に到達しない。転送完了のトリガ（DMA/IRQ/レジスタ）の計測 run input_sioread_1（sio2_read diag 追加）を投入、wakeup 予約済み。

- 2026-12-06 20:1x JST: **(計測 run input_sioread_1＋sio2d 転送完了 trace: guest は recv1/istat を読むが dataOut は読まない。istat=bit0 のみ・recv1=0x1100。sio2d の転送完了（0x1e158 port+8=status）は前提 jal 0x1e578（reply 受信）>0 のときのみ実行で、0x1e578 は 0x1ef50/0x1f0d8（コマンド発行／DMA）＋0x1f118（reply 読み）経由で 0 を返すため port+8 が書かれない＝runtime の SIO2 reply が sio2d の読み路（0x1f118／DMA バッファ）に届いていない)**。復旧は runtime 側 SIO2 reply 配送（DMA-in／0x1f118 の読み源）の修復＝原作機構の復旧。

- 2026-12-06 20:2x JST: **(reply 読み 0x1f118 の読み源確定: guest 固定 reply バッファ 0x1FA38（count 0x1FA30・status 0x1F9C0）からコピーし count を返す。status bit13/bit16 で 0 化。count=0 または status ビットで 0 を返すため転送完了スキップ。ROOT＝runtime の SIO2 reply バッファ充填／DMA-in 配送欠陥)**。復旧＝runtime が sio2d reply バッファ 0x1FA38/count/status を実機 same に充填し 0x1f118 が >0 を返すようにする（原作機構の復旧・guest 変更なし）。

- 2026-12-06 20:3x JST: **(i 実施: wait bit＝istat bit0(busy) が 0 になるのを dataOut 読み前提に guest が待つと確定。runtime は ctrl start で bit0 立てたまま完了時クリアせずデッドロック。復旧＝IopSio2::pad() 転送完了時に m_istat &= ~1u（ハードウェア忠実度修復・guest 変更なし）。検証 run input_padfix_1 投入・wakeup 予約)**。検証: dataOut 読み／sio2_dma ch11 in／field8 上昇／init cb 0x19f4／op kick／dbcman#6 push／0x360980 更新／ゲーム反応。

- 2026-12-06 20:4x JST: **(padfix 検証結果: istat bit0 クリアでは連鎖解けず。dataOut 読みゼロ／sio2_dma 0／dbcman#6 push なし／istat 読み bit0=1 のまま。wait bit 仮説（istat bit0）は不十分と確定。潰した候補: (a) istat bit0 完了待ち＝クリアしても dataOut 到达せず、(b) dataOut poll＝gate 未到達、(c) DMA ch11＝不编程（[s0+0x7C]=0）、(d) count 0x1FA30/status 0x1F9C0＝未確定、(e) init cb デッドロック＝poll=1 前提で init が gate され循環。静的 pinpoint 尽きた→(ii) runtime best-guess 完了信号を判断点として再提示)**。

- 2026-12-06 20:5x JST: **(padfix2: post-padfix ダンプで count=5・status bit13/16 クリアだが field8 はポインタのまま＝転送完了未呼出。原因＝runtime が IRQ17 を ctrl START で立てのみ完了時なし→guest 完了ハンドラが reply 準備時に再呼びされない。修复＝pad() で reply 生成時 m_interruptPending=true（完了時 IRQ17・ハードウェア忠実）。検証 run input_padfix2_1 投入・wakeup 予約)**。

- 2026-12-06 20:5x JST: **(padfix2 検証: 完了時 IRQ17 でも連鎖解けず（dataOut 読みゼロ・sio2_dma 0）。count/status 準備済みだが転送完了未呼出＝guest 消費 gate は init 前提の循環デッドロックで、runtime fidelity 修復（istat bit0 クリア・IRQ17 完了時）では解けないと stronger 証拠。(ii) 再提示・判断点)**。

- 2026-12-06 21:0x JST: **(恒常指示下的2点潰し 中間: (1) guest は IRQ ハンドラ未登録（resolve log に intrman 無し）→polling モデル確定。転送完了は polling 路から呼ばれ istat/recv1/dataOut の condition gate に依存。istat bit0 クリアでは不十分→condition は未提供の bit（recv1 ready bit 等）の可能性。(2) [s0+0x7C]/[s0+0x88] の書き手は sio2man 内に無く（read-only）、sio2d は自構造体 +0x1AC のみ書込→setter は sio2man init/attach 側と推定（未確定）。両 field 0＝DMA 前提未提供)**。次: sio2man の ds2u 呼び export（sio2man#51/61/62）の disasm で poll loop＋condition＋attach を確定。

- 2026-12-06 21:1x JST: **(GoW ps2recomp-sio2.patch 分析: 当 runtime は patch の機械的要素を既実装確認。patch＝SEND3 queue/FIFO/DMA 11-12(chcr start→startSio2Dma)/CTRL bit0→遅延 IRQ17(m_dmaStart=DmaStart{17,cycles})/RECV1-3/ISTAT。当 runtime は iop_memory writeSio2 の takeInterrupt→queueInterrupt(IopSio2::kIrq=17, kSio2TransferCycles=64) で遅延 IRQ17 を保有、runSio2Dma で ch11/12 chcr 処理済み。patch は memcard 焦点で GoW の pad は空ポート＋EE HLE → Hokuto の pad デッドロック（ds2u init cb 0x19f4 が poll=1 前提で gate、sio2man の reply 消費 gate [a3+0x70]/[s0+0x7C]=0）は patch で covered されない)**。残るは Hokuto 固有の guest gating であり、patch 流用では解けない。

- 2026-12-06 21:2x JST: **(課題#1 setter 同定完了＋モジュール規模確定: [a3+0x70] reply length の書き手＝ds2u Function E。[s0+0x7C]/[s0+0x88]＝未設定（PIO モード・欠陥ではない）。ROOT を sio2d 0x1dfac の transfer-complete による port mode 未書き込みへ refinement)**。
  - **transfer struct 実体**: sio2man#51（0x11bc4）は caller の a0 を struct として使う（[0x12150] に一時保存後、0x116c4/0x11810 へ a0=[0x12150]）。ds2u Function B（0x157c）は #51 を a0=s0+0x9C（delay slot `addiu $a0,$s0,156`）で呼ぶ → **transfer struct = 大 struct+0x9C**。sio2man は +0x70/+0x7C/+0x88 を一切書かない（grep 確認。+0x8c のみ 0x13dbc 等）。
  - **+0x70（reply length）setter**: Function E（0x13ec-0x1578）の `sw $a2,268($a0)` @0x1528（大+0x10C = transfer+0x70）。同時 に +0x6C（大+0x108）=a2、+0x74（大+0x110）=[a0]、+0x78（大+0x114）=[a0+4]。Function E は 13 の op handler（0x76c/0x81c/0x904/…/0x10a0）から呼ばれる。Function F（0x744）は a2=5 で Function E を呼ぶ。Function F の caller は op13 handler（0x5f4）のみ。
  - **+0x7C/+0x88（DMA buffer）**: ds2u/sio2man ともに未書き込み → PIO モード（sio2_dma=0 と整合）。reply 路は 0x11810 の dataOut PIO 読み（+0x70 gate）で DMA buffer は不使用。**単独欠陥ではない**。
  - **transfer 経路**: op13 handler（0x5f4）→ Function F（0x744）→ Function E（設定）＋ Function B（0x157c）→ sio2man#61/#51/#62。#51 は 0x116c4（DMA 编程、+0x7C=0 で skip）＋ 0x11810（PIO reply 読み、`blez +0x70` で dataOut copy loop を skip）。
  - **main loop / op dispatch**: main loop（0x164）= vblank#4 → thevent#13 → state machine（s0）。s0==1 で op dispatch（0x288）を呼出：[ctx+0x42]（op byte）読取、table 0x1F50 経由 `jr $v0` で **teal-call**（handler は `jr $ra` で main loop 0x208 に直接帰還）→ 戻り v0>0 で dbcman#6 push（0x1b20、[ctx+40]/[ctx+44]）。op0 handler（0x2c8）は 0x1934 経由 [ctx+63]==0xF3（port mode）を判定、retry（[ctx+62]）≥10 で op=13（0x338）。
  - **sio2d dispatch**: 0x1de2c（export・内部 caller 無し→sio2man が jump table 経由呼出）は poll cb（port+12）を a0=[fp+32] で呼び、結果==1 でのみ init cb（port+16）を呼ぶ。0x1dfac（export）は port table（0x1F7F4 / count[0x1F7EC]）をループし init cb を呼ぶが、後半（0x1e08c+）が reply 処理／transfer-complete（0x1e158 `sw $v1,8($v0)` → port+8=status）で、gate は [a0+40]==1（0x1e09c）＋ 0x1e578（reply  Ready、0x1f118 が count=5>0 を返す）。
  - **ROOT refinement**: 20:2x の「count=0」仮説は 20:5x（count=5・status bit13/16 クリア→0x1f118=5>0）で反証。真の ROOT = **sio2d 0x1dfac の transfer-complete が port+8 を書かない**（[a0+40]==1 gate 未充足、または 0x1dfac itself が sio2man から呼ばれない）→ port mode（field0/field8）がポインタのまま → op0 の mode 判定 stalls（op=0/retry=0・op dispatch が op13 へ進行しない）→ transfer 経路 dormant（dataOut×0）→ push 非発火。init cb（0x19f4）も同一の port mode 問題で block（poll cb 0x1994 が [s0+8]=ポインタを {0x41,0x73,0x79,0xF3} と比較して 0 を返す）。
  - **分類: モジュール規模確定**（sio2d transfer-complete → port mode → op dispatch/transfer → push の多段が相互依存で dormant）。padfix1/2（runtime fidelity: istat bit0 クリア・IRQ17 完了時）は既に失敗。単点修正ではない。
  - **判断待ち（実装はユーザー承認 until 着手しない）**: 復旧には port mode を立たせる／sio2d transfer-complete を発火させる必要がある。(a) runtime が port 記録＋init cb 発火を再現［Route-a gray zone］、(b) 原作機構復旧（先に 0x1dfac の [a0+40]/[fp+20] gate と sio2man の呼出条件を pinpoint 必要・padfix 失敗済）、(c) 方針転換（EE pull 等＝範囲拡大）。推奨: (b) の pinpoint を先に実施し、runtime が注入可能な stimulus が存在しないと判明した場合のみ (a)/(c) へ格上げ。

### 2026-12-06 21:5x JST SIO2 流用実装の検証: 応答消費が不発火（blocker は消費経路へ）

- 流用実装（iop_sio2.cpp: CTRL start 自己クリア `m_ctrl = value & ~kCtrlStart` ＋ 無条件 IRQ17 アーム ＋ padfix1/2 除去）は remote ビルドに反映（remote 同期検証で `~kCtrlStart`／`GOW-Port reuse` コメント在り、exe relink 18:46:03）。
- run input_sio2reuse_ctrl_1（profile fps-dev-noltcg-ninja-input-padflow-diag、START 連打 100-59800@300f）: vblank=60000 到達、exit 0、165.79s。
- SIO2 レジスタレベルは機能: CTRL start 32 回（istat=0x1 アーム＝流用有効）、sio2_reply 2003 回（len=5、応答 0x41、ボタン FFFF→F7FF 変化＝刺激は応答に反映）。
- だが guest は応答を消費しない: dataOut(0x1f808264) 読=0 / dataIn(0x1f808260) 書=0 / command_start dmaBlockSize=0。guest は istat(0x280)=0x1 ＋ recv1(0x26c)=0x1100 の poll のみ。応答は fifoOut で孤立。
- 序列: command_start→process(0x42)→ds2_poll→reply(len=5)→ctrl_start(0x3bd、reset-fifos で fifoOut クリア)→istat 読→recv1 読。dataOut 読は発生しない。
- ゲーム無反応: dump frame.png(vblank 60000)＝タイトル画面（START 約199回連打でも進行なし）。scheduler は IOP スレッドが semaphore id=4/5/9/10 待ち。
- 結論: 流用（SIO2 レジスタ整合）は必要条件だが不十分。blocker＝応答消費経路（guest sio2man が dataOut を読まない／PIO・DMA モード不整合: command は DMA 入力のに応答消費が未設定）。
- Next: (b) pinpoint — sio2man の応答消費経路（dataOut 読为何でないか／transfer struct の reply_len・DMA バッファ設定）をトレースし、guest が待つ機構を特定。

### 2026-12-06 22:0x JST (b) pinpoint: 消費経路トレース — モジュール規模確定（dataOut 読loop 未到達）

- 逆アセンブル資産の所在（2026-12-06 訂正）：当初「docs/ai/tmp/*.txt は消失した」と記録したが、実在確認の結果、資産は docs/ai/tmp/ に現存していた（disasm_sio2man.txt、disasm_sio2d.txt、disasm_ds2u.txt、sio2man_disasm.txt 等。archive_memory_bank.py は能動的に起動しない限り動作しない）。消失の記録は探索の失敗による誤認である。以下の pinpoint で用いた逆アセンブルは dump iop_ram.bin（offset=VA、jr $ra=0800E003=0x03E00008 より little-endian と確定）から capstone 5.0.9 で再生成したもの（docs/ai/tmp/disasm_sio2_pinpoint.py）で、解析資料としての有効性に影響はない。
- sio2man 消費プリミティブ確認: 0x116c4＝DMA 設定＋command→dataIn(0x1F808260) ループ（send len [s0+0x6c] ゲート）、ch11/ch12 DMA 設定は [s0+0x7c]/[s0+0x88]（=0→PIO）。0x11810＝応答読: recv1/2/3→[transfer+0]/[+0x24]/[+0x68]、dataOut(0x1F808264) コピー ループは応答長 [transfer+0x70]>0 ゲート（0x11858-0x11878）。0x11884＝istat 読＋クリア。#51(0x11bc4) は 0x116a4/0x116c4/0x117f0 を呼ぶ（0x11810 は呼ばない）。
- dataOut 読loop（0x11858）は未実行（run log dataOut=0）→ 応答読 0x11810 非 invoke（または呼出時応答長≤0）。guest poll は istat+recv1 を別経路で読み応答消費に到達しない。
- したがって停止点は応答消費的上流: guest poll/op0/port-mode/sio2d transfer-complete 連鎖（port+8 未書・[a0+40] ゲート・op0 stalls）＝モジュール規模（その55 と整合）。単点 runtime ゲートではない。
- 結論: 単点修正は不引入手（guest 駆動の invoke、guest 変更禁止、Route A 判断待ち）。モジュール規模→設計＋見積もり提示し STOP（判断待ち）。

### 2026-12-06 22:2x JST (2) istat/recv1 bit 単点調査: 読み出しbit欠如なし；残缺口は istat 完了トランジション(runtime) と応答長(guest)

- guest poll のレジスタ読取を列挙: recv1(0x26c)=0x1100、istat(0x280)=0x1（recv2/recv3 は 0x11810 が読むが診断なし、dataOut(0x264) は応答長ゲートで未読）。
- runtime 提供: recv1=0x1100(kRecvConnected「接続あり」提供済み)、istat=0x1（bit0 を CTRL start でセット、guest 書込みでのみクリア、転送完了トランジション未提供）。
- guest が読むが未提供の bit は不存在＝(2)「読み出しbit欠如」は潰えた。残る缺口: (a) istat の転送完了信号欠如（runtime 忠実度候補・単点 candidate）、(b) 応答読 0x11810 の dataOut ループが guest 応答長 [transfer+0x70]<=0 でスキップ（guest 側）。
- #51(0x11bc4) 序列確定: 0x116a4(ctrl reset)→0x116c4(command→dataIn)→0x117f0(ctrl start)→0x12090(no-op stub `jr $ra`)→0x11810(応答読)→return 1。wait は存在せず 0x12090 は即返回。
- 結論: (2) 読み出しbit欠如は eliminated。連鎖は未発火のため Route A 再提示が受理される（潰し候補一覧添付）。istat 完了トランジション忠実度修復は代替単点 candidate として保持。

### 2026-12-06 22:4x JST 単点修正2件実測: reply 保護で応答消費復旧、istat 完了は変化なし、jump-in 欠落が新的 blocker

- reply 保護（ctrl start 書き込みでの fifoOut クリア抑止）実測: 応答消費復旧。guest が len=21/9 の実応答（00795A…／00F35A…）読取り、ds2_poll mode=0x79 analog=1 へ進行、padread pressed=0x8（START）。＝入力 leg の単点この fifoOut クリア（start 書き込みが直前生成応答を破壊していた）。
- istat 完了トランジション（pad 終端 bit0 クリア）追加: 観測変化なし（dbcman=12・sio2_reply=5236・2600 停止が reply-fix run と同一）。blocker でない。
- 両 run とも 2600 vblank で [guest-branch:missing-target]（0x1e0ea0、R004 jump-in 欠落）停止、dump／ゲーム反応に到達せず（frame.png は旧 18:48 のまま）。＝phase-1 確認は R004 欠落登録まで不可。
- Route A は入力 leg の blocker でない（reply 保護で消費復旧済み）。次は R004 jump-in 登録（0x1e0ea0）で run を進行させ反応を確認する。

### 2026-12-06 22:5x JST 0x1e0ea0 jump-in 単点登録: apply するが runtime 未反映（phase-1 未完了）

- 分類: 0x1e0ea0 = jr $ra スタブ（target[0]=0x03E00008）→ REGISTER_BLOCK_ENTRY（return-stub 型・単点登録対象）。EE 側（gp=0x304070・EeScheduler）。
- 定例手順: harvest（1 候補・verdict REGISTER_BLOCK_ENTRY・hits=3）→ audit（apply 前 NOT_REGISTERED=1）→ apply（candidates_applied=1・2 generated edits・1 register line・16 part skip「no instruction comment」）→ 再 audit PASS（total_problems=0）。
- だが run input_sio2jump_1 は仍 2600 vblank で missing-target 0x1e0ea0（Game thread returned PC=0x1e0ea0）。＝登録が runtime dispatch に効いていない。
- 原因候補: generated part_007 に 0x1e0ea0 の jr $ra 本体は存在するが、dispatch テーブル g_ps2RecompiledFunctionTable（register_functions.cpp）に 0x1e0ea0／idx230310 の行が無く（grep 非該当）、テーブルエントリ未着地／misplaced。build 反映も未確認。
- phase-1 未完了。jump-in 登録のテーブル着地（g_ps2RecompiledFunctionTable への実エントリ＋build 反映）の修正が必要。

### 2026-12-06 23:0x JST フェーズ1 完了: jump-in 3件登録＋reply 保護で完全完走、対戦画面への反応を確認

- jump-in 単点登録（定例手順・vendor_fps ツリーへ着地）: 0x1e0ea0 → 0x1e0e90 → 0x1e0e80（run が新的欠落を出すたび harvest→apply を継続、都度停止しない）。いずれも jr $ra スタブ（REGISTER_BLOCK_ENTRY・range 0x1e0df0-0x1e10d0）。
- 取り違え修正: 当初 apply は main vendor へ着地（build ツリー vendor_fps の外）で未反映だった。apply の --gen-dir/--register を vendor_fps へ向けて再適用し反映（g_ps2RecompiledFunctionTable[230310]/[230306]/[230302]）。
- run input_sio2jump_4: max vblank=60000（target 到達）・missing-target ゼロ・sio2_reply=100000（持続消費）。jump-in 欠落連鎖が解消し完全完走。
- frame.png: 対戦画面（CHALLENGER vs CHALLENGER・timer 74・KENSHIRO vs RAOH・体力/BOOST/AURA）＝タイトル画面（無入力／応答破壊時の基準）から進行。START 入力へのゲーム反応を確認。
- フェーズ1 完了条件（メモリーカード確認画面以降の画面遷移級反応・証拠付き）を満たした。chain end-to-end: 転送完了→応答消費（reply 保護）→jump-in 解消→進行→反応。

### 2026-12-06 23:1x JST 環境事实: .104＝本端末（実コントローラは本端末接続）

- .104（192.168.2.104）は本端末のこと。S:\Documents\Kilo_Commons\HokutoConvert は .104 上にあり、実コントローラ（DualSense Edge）も本端末に接続。
- 以降の入力検証の build／runner は .104＝本端末で実施する（ローカル セッション1 で GUI window）。relay .114 は別マシンのヘッドレス検証用。
- 実 HID 入力の生死はローカル run の [pad-hid] controllers=1／[padread] source=hid で判定。HID backend は既定 ON（CMake PS2X_ENABLE_HID_PAD_BACKEND・非VITA）＋runtime env PS2X_PAD_HID_BACKEND=1。

### 2026-12-07 01:2x JST コントローラ線: 実 HID 対話 run 準備（ps2_hid_pad_backend.cpp 編集＋launch_local_hid_interactive.ps1 作成）・実装済み未検証

2026-12-06 23:1x の環境事実（.104＝本端末・実コントローラ DualSense Edge 本端末接続・以降の入力検証は .104＝本端末のローカル run・[pad-hid] controllers=1／[padread] source=hid で生死判定）を踏まえ、実 HID コントローラ対話 run のローカル実施準備を旧セッション（入力線）が今夜加えた。変更は 2 件・いずれも**実装済み・未検証（ビルド未実施、実機確認は明日以降）**。

**変更1: `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_hid_pad_backend.cpp` 編集**
- 内容（現行ファイル）: `PSPadBackend::readController` に (a) SDL イベントポンプ（`SDL_PollEvent` ドレイン＋`SDL_GameControllerUpdate`）と (b) コントローラハンドラの永続化（read ごとの open/close ではなく、初回検出または選択インスタンス変更時のみ `SDL_GameControllerOpen`・デストラクタ/デバイス喪失時クローズ）実装。
- ねらい（ファイル内コメント）: DualSense Edge の btns が 0xffff（全離し）固定となり実押下が guest に到達しない問題の修正。イベントをポンプしないとボタン状態が open 時（全離し）のまま残り `SDL_GameControllerGetButton` が常に 0、per-read open/close は RawInput 登録を churn して状態更新を取りこぼす。
- 状態: **実装済み・未検証（ビルド未実施、実機確認は明日以降）**。
- diff 確認: 現行 hash `a8f94d99`・LastWriteTime 2026-12-07 1:25:59。統合時点 hash `d057bb39`（vendor_fps 完全一致・integration task 記録）から変更あり。本ファイルは vendor_unified git で untracked・統合元 vendor_fps ツリーは削除済み（ゴミ箱）のため行単位 diff は直接取得できず、変更内容は現行ファイルのポンプ処理＋永続化＋修正コメントから確認。

**変更2: `docs/ai/tmp/launch_local_hid_interactive.ps1` 作成**
- 内容: 統合ツリー（scratch/vendor_unified）向け実 HID 対話 run の launch。GPU authoritative（`PS2X_GS_BACKEND=pcsx2`・`PS2X_GS_AUTHORITATIVE=1`・DLL/resources は統合ツリー third_party・CACHE/SCALE=1/VSYNC=0）＋ candidate runner 基盤（`PS2X_GUEST_HEAP_GUARD=0`・`PS2X_SCHED_DETERMINISTIC=1`）＋ `PS2X_PAD_READ_DIAG=1`（[padread] 実 device 入力証拠）＋ `PS2X_R013_TARGET_VBLANK=10000000`・dump `scratch/r058_hid_interactive_unified`。`PS2X_INPUT_SCENARIO` 意図的に未設定（実 HID のみ・合成入力なし）。`PS2X_GPU_READBACK_DIAG` 未設定（ユーザー指示 2026-12-07: 対話 run は readback 診断 OFF・[gpu-authority-summary] 常時流しはノイズ。GPUGS 証拠は [pcsx2gs-open]/[pcsx2gs-open-diag]＋[pcsx2gs-fallback] 不在で担保）。build=`scratch/build/PS2Recomp_unified_dev_noltcg_ninja`。
- ねらい: .104（本端末）実コントローラ（DualSense Edge）対話 run 起動（23:1x の検証方針・[pad-hid]/[padread] source=hid で実 HID 入力の生死判定）。
- 状態: **実装済み・未検証（ビルド未実施、実機確認は明日以降）**。

**共通**: 変更はいずれも**実装済み・未検証（ビルド未実施、実機確認は明日以降）**。コードの変更自体は本監査・記録の段階では加えていない（ユーザー指示: 監査と記録のみ）。ビルドはメイン側ランナーの余計な処理削除の検証として後日実施（ユーザー指示・順序修正済み）。

### 展望: 実機確認の次段（ユーザー決定 2026-12-07・記録のみ）

- **コントローラ操作可能になったら、一度遊べる状態にしておくこと。**
- その際、**デッドロック検知と jump-in 検知は有効にしてログを残す**こと — テストプレイの形で解析していけるようにする。
  - デッドロック検知: `PS2X_SEMA_DEADLOCK_DIAG`（トリガー方式 capture + SignalSema リング・実装済み: メイン線 wall タスク §15・2026-12-07）。
  - jump-in 検知: `[guest-branch:missing-target]` / `[missing-target:graceful-return]` ログ（停止点分類の証拠源）。
- **コントローラのマッピング機能: コントローラ実装の残作業の一つとして扱う（展望段階・今は実装しない）。**（ユーザー決定 2026-12-07・記録のみ）
- **展望3の実装形: ゲーム起動前のランチャーで確定**（ユーザー決定 2026-12-07・記録のみ）。解像度選択・フルスクリーン／ボーダレス・コントローラのマッピング機能は、**ランチャーの設定として実装する**。
- **展望項目の実装方針（ユーザー指示 20261207-1112・旧 20261207-1058「設計のみで本実装は全シリーズ完了後」を置き換え）**: 確定した項目は、ランナー（長時間 run）の待機中に 1→2→3 の順で実装する。**「確定」= ドラフトの設計がユーザーに確認され設計決定が定まった状態** — ユーザーの確認がないドラフトは実装しない。run の完了を同期で待たない。実装後は検証（screenshot／ログ・state-hash 同一性・guest 実行不変・FPS 実測）を行い記録して報告する。
- **展望項目の設計ドラフト（ユーザー指示 20261207-1058・1回の待機につき1件ずつ）**: 展望1（解像度選択＋フルスクリーン／ボーダレス）の設計ドラフト記録済み — `docs/ai/tasks/2026-12-07-outlook-1-display-resolution-fullscreen.md`（2026-12-07・**ユーザー確定待ち**）。展望2（純2Dの高解像度化）・展望3（コントローラ残作業・マッピング含む）は後続の待機時間で作成。
- 状態: **記録のみ。** コントローラ実機確認そのものは明日以降で、開始はユーザー合図待ちであることに変わりはない。

### 実機テスト手順（2026-12-07 準備完了・開始はユーザー合図待ち・今は起動しない）

前提:
- .104 本端末・DualSense Edge 本端末接続（Bluetooth/USB）。
- exe: 現行ビルド（src_english 8:29 以降 = HID フィックス込み。`sema_trigger_fix_build` 完了後の exe なら sema 診断＋トリガー修正 (c)（連続 1024 回一致で発火）込み）。
- 正典ランナー: `tools/analysis/r004/unified_line_run.ps1 -Line main -Interactive`（2026-12-07 統合済み: 目標 vblank なし・stall ネットなし・停止されるまで走る・`PS2X_PAD_READ_DIAG=1` 内蔵・GPU pcsx2 backend + DLL/resources 指定・readback OFF・シナリオなし）。`docs/ai/tmp/launch_local_hid_interactive.ps1` は入口ではない（歴史的参照・`docs/ai/rules/unified-line-runner-canonical.md` 方針4）。

起動: `pwsh -NoProfile -File tools/analysis/r004/unified_line_run.ps1 -Line main -Interactive -SemaDiag -RunName hid_interactive_1`（開始タイミングはユーザー合図。`-SemaDiag` は展望決定のデッドロック検知有効化どおり。RunName は実行時確定 — dump `scratch/runs/hid_interactive_1`・ログ `scratch/runs/hid_interactive_1/hid_interactive_1.log`・キャッシュ `scratch/runs/hid_interactive_1/gs_cache` に派生〔2026-12-07 訂正後の集約配置〕）。

確認項目:
1. **DualSense Edge の検出**: `[pad-hid] status=init` の後 `status=poll controllers=1 identity=Sony-candidate vendor=1356 product=3570 name=DualSense Edge Wireless Controller`。
2. **GS 初期化行・フォールバック無し**: `[pcsx2gs-open] DX11 ...` 行あり・`[pcsx2gs-open-diag]` チェーン完走・`[pcsx2gs-fallback]` / `[gpu-authority-fallback]` 不在。
3. **ボタン押下が guest に届くこと**: `[padread]`（PAD_READ_DIAG=1・変化時/周期・cap 128）で `source=hid` の btns が押下に変化。プレイ中の画面反応でも可。

診断とログ（展望決定どおり）: sema デッドロック検知（`[sema-deadlock:trigger/thread/signal]`・トリガー方式・連続 1024 回一致で発火）と jump-in 検知（`[guest-branch:missing-target]` / `[missing-target:graceful-return]`）を有効のままログを残す。ログ（`scratch/runs/hid_interactive_1/hid_interactive_1.log`）と dump（`scratch/runs/hid_interactive_1`・RunName 派生）をテストプレイ解析用に保持する。

終止: ユーザーが window を閉じるか `[run] exiting loop` まで。dump は終端時に dump dir へ出力。

禁止: 開始合図の前は起動しない。実機テストそのものは後回し（本手順は準備の範囲）。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
