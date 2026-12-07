# 入力コントローラ .104 実機テスト手順

**Date**: 2026-12-04（2026-12-05 更新: Mode A/B 分離・Mode B 長尺 run（壁到達後まで）・開始合図と操作区間・build 鏡像現状・失敗判定拡充）  
**対象**: DS4 / DualSense / DualSense Edge を `.104` に接続して host HID backend を確認する。  
**境界**: 実機が接続されている `.104` で実施する。`.114` remote 線の実装を `.104` main 線へ反映しない。

## 前提

- `scratch/vendor_fps/PS2Recomp` 側に SDL GameController backend が実装済みであること。
- 実コントローラは `.104` に接続済みであること。
- `PS2X_INPUT_SCENARIO` は使わない。実機 HID read を確認するため合成入力は off にする。
- `[pad-hid]` / `source=hid` は `PS2X_PAD_HID_BACKEND=1` 時のみ出力する（Mode A/B ともに run command に含む）。
- コントローラ事前確認（2026-12-05 時点）: DualSense Edge は `.104` で認識済み（MEDIA/AudioEndpoint OK・HIDGamepad クラスは空）→ テスト前に SDL 観点 `controllers=1` を再確認（run 開始後の `[pad-hid] status=init ... controllers=1` で確認）。

## build

`scratch/build/PS2Recomp_fps_dev_noltcg_ninja` が無い場合:

```text
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul && cmake -S scratch\vendor_fps\PS2Recomp -B scratch\build\PS2Recomp_fps_dev_noltcg_ninja -G Ninja -DCMAKE_MAKE_PROGRAM="C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe" -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl -DCMAKE_BUILD_TYPE=Custom -DCMAKE_C_FLAGS="/DWIN32 /D_WINDOWS /MD /O2 /Ob2 /DNDEBUG" -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /MD /EHsc /O2 /Ob2 /DNDEBUG" -DCMAKE_EXE_LINKER_FLAGS="/machine:x64 /INCREMENTAL:NO" -DPS2X_BUILD_ANALYZER=OFF -DPS2X_BUILD_RECOMP=OFF -DPS2X_BUILD_RUNTIME=ON -DPS2X_BUILD_STUDIO=OFF -DPS2X_BUILD_TEST=OFF -DPS2X_ENABLE_AGRESSIVE_LOGS=ON -DPS2X_ENABLE_DEBUG_UI=ON -DPS2X_ENABLE_FFMPEG=ON -DPS2X_ENABLE_IOP_RPC_TRACE=ON -DPS2X_ENABLE_LTO=OFF -DPS2X_ENABLE_RUNNER_PCH=ON -DPS2X_ENABLE_RUNNER_UNITY_BUILD=ON -DPS2X_ENABLE_RUNTIME_LOGS=ON -DPS2X_ENABLE_SCCACHE=ON -DPS2X_IOP_BUILD_TESTS=OFF -DPS2X_RUNNER_UNITY_BUILD_BATCH_SIZE=16 -DPS2X_SHOW_WINDOWS_CONSOLE=ON -DPS2X_STRICT_RETURN_DIAGNOSTICS=OFF
```

既存 buildDir の場合:

```text
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul && cmake --build scratch\build\PS2Recomp_fps_dev_noltcg_ninja --target ps2EntryRunner --parallel 4
```

**現状（2026-12-05 確認）**: `scratch/build/PS2Recomp_fps_dev_noltcg_ninja` は**成果物ミラー**（.114 relay の exe ミラー＋隣接 DLL 配置）であり `CMakeCache.txt`/`build.ninja` を持たない → 上の「既存 buildDir」コマンドは `Error: not a CMake build directory` になる。**再ビルドには先に configureCommand**（ツリー再作成・フルビルド）が必要。起動用 exe は relay ミラー経由で現状ソースと揃っている（2026-12-05 起動テスト確認・`scratch/r034_launch_test.log`）。

## run

### Mode A: 起動・採取確認（短尺）

run が正常に起動し採取が回ることまでを確認する。`[pad-hid]` 初期化表示の確認は目的としない — guest が pad read に到達するまで出力されない（壁解消前には出ない）。`.104` 実行用 logs:

```text
set PS2X_CALLBACK_STACK_DIAG=1&& set PS2X_INPUT_DIAG=1&& set PS2X_PAD_READ_DIAG=1&& set PS2X_PAD_HID_BACKEND=1&& set PS2X_PERF_LOG=1&& set PS2X_GS_STATS=1&& set PS2X_R004_DIAG_STOP=1&& set PS2X_STATE_HASH=100&& set PS2X_GUEST_HEAP_GUARD=0&& set PS2X_SCHED_DETERMINISTIC=1&& set PS2X_R013_TARGET_VBLANK=8000&& set PS2X_R013_STALL_SAMPLE_TICKS=1&& set PS2X_R013_DUMP_DIR=scratch\r029_input_104_hid_baseline_8000&& scratch\build\PS2Recomp_fps_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe scratch\extracted\SLPM_666.60
```

GPU mode での短尺確認（2026-12-05 実施済み）: 下記 Mode B command の `PS2X_R013_TARGET_VBLANK=2000` → exit=0・state-hash 20 sample（vblank 100..2000）・pad 観測点全 0（Stage 0 整合）・正常終了。

### Mode B: 長尺実機テスト run（GPU authoritative・壁到達後まで）

主線 wall ≈ vblank 98500（main thread が 0x1e1a70 で Dormant・EE 凍結）。長尺 run は GPU authoritative で wall 領域を覆う（CPU 120000 ≈ 73 分 → GPU ≈ 5 分）:

```text
set PS2X_CALLBACK_STACK_DIAG=1&& set PS2X_INPUT_DIAG=1&& set PS2X_PAD_READ_DIAG=1&& set PS2X_PAD_HID_BACKEND=1&& set PS2X_PERF_LOG=1&& set PS2X_GS_STATS=1&& set PS2X_R004_DIAG_STOP=1&& set PS2X_STATE_HASH=100&& set PS2X_GUEST_HEAP_GUARD=0&& set PS2X_SCHED_DETERMINISTIC=1&& set PS2X_GPU_READBACK_DIAG=1&& set PS2X_GS_BACKEND=pcsx2&& set PS2X_GS_AUTHORITATIVE=1&& set PS2X_PCSX2GS_DLL=scratch\build\pcsx2gs\Release\pcsx2gs.dll&& set PS2X_PCSX2GS_RESOURCES=scratch\vendor_fps\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources&& set PS2X_PCSX2GS_CACHE=scratch\pcsx2gs_cache&& set PS2X_PCSX2GS_SCALE=1&& set PS2X_PCSX2GS_VSYNC=0&& set PS2X_R013_TARGET_VBLANK=120000&& set PS2X_R013_STALL_SAMPLE_TICKS=1&& set PS2X_R013_DUMP_DIR=scratch\r035_input_104_hid_long_120000&& scratch\build\PS2Recomp_fps_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe scratch\extracted\SLPM_666.60
```

- 壁未解消（guest が pad read に未到達）なら操作しても `[padread]` は出ない → テスト無効。**実機テストの残る前提は壁の解消のみ**。
- 壁（≈98500）後にも余裕を持つため target 120000。run は target 到達（または stall）で終了。

## 操作タイミング（開始の合図と操作区間）

- **開始の合図**: run 起動者（agent）が状態報告（または ntfy「ランナー開始」）で「実機 run 開始」を報告するのを合図とする。ログ側合図: run log に `[pcsx2gs-open-diag] load_library_done` または最初の `[r011:state-hash]` 出現（guest が回り始めた）。
- **操作区間**: 合図から run 終了（`[run] exiting loop` / dump 書き込み完了）まで ≈ 5 分（Mode B・GPU）。区間内で**連続して操作**: Start → 面ボタン → D-pad → L1/R1/L2/R2 → Select/L3/R3 → スティック倒し（「実機で確認する操作」参照）を 1 サイクル ≈ 60-90 秒、区間内で 2-3 サイクル反復。
- 理由: `[padread]` はボタン状態変化時に記録される（`PS2X_PAD_READ_DIAG` 有効・cap 128 行）→ 連続変化操作で観測可能イベントを最大化。
- **無効条件**: guest が pad read に未到達（壁未解消）なら、操作の有無にかかわらず `[padread]`/`[input-diag:pad2_read]` は出ない。

## 実機で確認する操作

1. Start だけ短押し。
2. Cross / Circle / Square / Triangle を個別に短押し。
3. D-pad 方向を個別に短押し。
4. L1 / R1 / L2 / R2 を個別に短押し。
5. Select / L3 / R3 を個別に短押し。
6. 可能なら左スティック・右スティックを倒す。

## 受領を証明するログ行

### HID backend 初期化

```text
[pad-hid] status=init initialized=1 controllers=1
```

### 入力 bit 変化

Start 短押し中は次が見えるはず:

```text
[padread] vblank=... source=hid ... btns=0xfffb pressed=0x0008 read=... controllers=1
```

Cross:

```text
[padread] vblank=... source=hid ... btns=0xbfff pressed=0x4000 read=... controllers=1
```

Circle:

```text
[padread] vblank=... source=hid ... btns=0xdfff pressed=0x2000 read=... controllers=1
```

Square:

```text
[padread] vblank=... source=hid ... btns=0x7fff pressed=0x8000 read=... controllers=1
```

Triangle:

```text
[padread] vblank=... source=hid ... btns=0xefff pressed=0x1000 read=... controllers=1
```

### libpad2 側 consumer 確認

```text
[input-diag:pad2_read] index=... dataAddr=... size=18
```

`[padread] source=hid` と `[input-diag:pad2_read]` が同一 run 内で観測されれば、host HID 読みが pad API 消費経路へ入っている証拠になる。ただし本来の IOP padman / SIO2 経路の完全再現ではない。

## 失敗判定

- `[pad-hid] status=init initialized=0` → SDL GameController subsystem 失敗。SDL build/link 問題。
- `controllers=0` → 実機が HID GameController として開けない。接続 / mapping / SDL backend 問題。
- `[padread] source=keyboard` ばかりで `source=hid` が見えない → keyboard fallback に落ちている。`PS2X_PAD_FORCE_KEYBOARD=0` と controller 接続を確認する。
- `source=hid` は出るが `[input-diag:pad2_read]` がない → host backend は読めているが libpad2 consumer 経路が止まっている。
- `0xC0000135`（起動時 DLL 不足）→ 隣接 DLL 欠落。main build（`scratch/build/PS2Recomp_main_dev_noltcg_ninja/ps2xRuntime`）の DLL 28 個セット（FFmpeg 系 avcodec/avdevice/avfilter/avformat/avutil/swresample/swscale＋SDL2 等）と対比して不足を配置する。2026-12-05 は FFmpeg 系不足の経緯あり（13:19 配置で解消済み・確認済み）。
- `[pcsx2gs-open-diag]` が完了しない（GPU 初期化失敗）→ `PS2X_PCSX2GS_DLL` / `PS2X_PCSX2GS_RESOURCES` のパス確認。
- `[r011:state-hash]` が一切出ない → 採取が回っていない。exe / ELF パスと env を確認。
- build で `not a CMake build directory` → local ディレクトリが成果物ミラー。先に configureCommand を実行（build 節の現状注記参照）。
