# 入力線：.114 でコントローラ対応に着手

**Status**: 進行中（Stage0 remote queued、main側解析は初期静的解析までcommit済み）
**Date**: 2026-12-04
**Next Action**: wku_240c5fbfa001KUXIw42qQPKk0U 2026-12-04T12:17:26.642Z で fps_input_stage0_baseline_1 / fps_input_stage0_scenario_1 の encoder gate解除と完了を確認。実機HIDテストは .104 側手順をStage0 synthetic受領後に判断。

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

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
