# 入力コントローラ .104 実機テスト手順

**Date**: 2026-12-04  
**対象**: DS4 / DualSense / DualSense Edge を `.104` に接続して host HID backend を確認する。  
**境界**: 実機が接続されている `.104` で実施する。`.114` remote 線の実装を `.104` main 線へ反映しない。

## 前提

- `scratch/vendor_fps/PS2Recomp` 側に SDL GameController backend が実装済みであること。
- 実コントローラは `.104` に接続済みであること。
- `PS2X_INPUT_SCENARIO` は使わない。実機 HID read を確認するため合成入力は off にする。

## build

`scratch/build/PS2Recomp_fps_dev_noltcg_ninja` が無い場合:

```text
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul && cmake -S scratch\vendor_fps\PS2Recomp -B scratch\build\PS2Recomp_fps_dev_noltcg_ninja -G Ninja -DCMAKE_MAKE_PROGRAM="C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe" -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl -DCMAKE_BUILD_TYPE=Custom -DCMAKE_C_FLAGS="/DWIN32 /D_WINDOWS /MD /O2 /Ob2 /DNDEBUG" -DCMAKE_CXX_FLAGS="/DWIN32 /D_WINDOWS /MD /EHsc /O2 /Ob2 /DNDEBUG" -DCMAKE_EXE_LINKER_FLAGS="/machine:x64 /INCREMENTAL:NO" -DPS2X_BUILD_ANALYZER=OFF -DPS2X_BUILD_RECOMP=OFF -DPS2X_BUILD_RUNTIME=ON -DPS2X_BUILD_STUDIO=OFF -DPS2X_BUILD_TEST=OFF -DPS2X_ENABLE_AGRESSIVE_LOGS=ON -DPS2X_ENABLE_DEBUG_UI=ON -DPS2X_ENABLE_FFMPEG=ON -DPS2X_ENABLE_IOP_RPC_TRACE=ON -DPS2X_ENABLE_LTO=OFF -DPS2X_ENABLE_RUNNER_PCH=ON -DPS2X_ENABLE_RUNNER_UNITY_BUILD=ON -DPS2X_ENABLE_RUNTIME_LOGS=ON -DPS2X_ENABLE_SCCACHE=ON -DPS2X_IOP_BUILD_TESTS=OFF -DPS2X_RUNNER_UNITY_BUILD_BATCH_SIZE=16 -DPS2X_SHOW_WINDOWS_CONSOLE=ON -DPS2X_STRICT_RETURN_DIAGNOSTICS=OFF
```

既存 buildDir の場合:

```text
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul && cmake --build scratch\build\PS2Recomp_fps_dev_noltcg_ninja --target ps2EntryRunner --parallel 4
```

## run

`.104` 実行用 logs:

```text
set PS2X_CALLBACK_STACK_DIAG=1&& set PS2X_INPUT_DIAG=1&& set PS2X_PAD_READ_DIAG=1&& set PS2X_PAD_HID_BACKEND=1&& set PS2X_PERF_LOG=1&& set PS2X_GS_STATS=1&& set PS2X_R004_DIAG_STOP=1&& set PS2X_STATE_HASH=100&& set PS2X_GUEST_HEAP_GUARD=0&& set PS2X_SCHED_DETERMINISTIC=1&& set PS2X_R013_TARGET_VBLANK=8000&& set PS2X_R013_STALL_SAMPLE_TICKS=1&& set PS2X_R013_DUMP_DIR=scratch\r029_input_104_hid_baseline_8000&& scratch\build\PS2Recomp_fps_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe scratch\extracted\SLPM_666.60
```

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
