# remote Ninja ビルドで C1002（unity batch 32・.114）

作成日: 2026-12-02
状態: Open（緩和済み: FPS 新プロファイルは batch 16。review 側 remote job は閉鎖済みで再実行しない）

## 現象

remote job `review_dev_noltcg_ninja_remote_1`（profile `review-dev-noltcg-ninja`、2026-12-02 16:00:46 開始 → 17:40:10 終了）が ninja 7165 ステップ進行後に失敗。

- `FAILED: ps2xRuntime/CMakeFiles/ps2EntryRunner.dir/src/runner/generated/FUN_00260de0_0x260de0.cpp.obj`
- `FAILED: .../FUN_00260dc0_0x260dc0.cpp.obj`
- 両者 `fatal error C1002: 手順 2 の実行中に、コンパイラの内部領域を使い果たしました`（pass 2 でのコンパイラ領域枯渇）
- `ninja: build stopped: subcommand failed.` / status: `state=failed exit=1 detail=build-failed`

## 分析

- 確定: 失敗 TU は `scratch\vendor_review\...\generated\FUN_00260de0_0x260de0.cpp` 系統（巨大関数隣接領域）。同じ tree・同じ batch 32 のローカル ninja（build_8・58分11秒・exit 0）では成功している。
- 推測: .114 側のメモリ/マシン差。ninja プロファイルは `-DPS2X_RUNNER_UNITY_BUILD_BATCH_SIZE=32` を明示し、fps 系 VS プロファイルは batch 未指定（CMake 既定 16）。batch 32 で巨大 body が unity TU に束ねられたときに C1002 になりやすい線が有力。
- 対照（before 実測・.114・VS）: `fps_remote_gate_debug_ui_off_1`（新 buildDir）configure 15:01:37→15:05:47（4分10秒）/ build 15:05:47→15:40:53（35分06秒）/ run 15:40:53→15:49:24（8分31秒）。増分例: `fps_remote_gate_full_diag_1` build 5秒。

## 緩和

- remote profiles.json へ `fps-dev-noltcg-ninja` を追加（vendor_fps 由来・`PS2X_RUNNER_UNITY_BUILD_BATCH_SIZE=16`・parallel 4・VC BuildTools 同梱 ninja）。バックアップ: remote `C:\Build\relay\profiles.json.bak-20261202-fps-ninja`。
- 検証 job: `fps_ninja_gate_1`（2026-12-02 23:4x 送信）。

## 関連

- `docs/ai/tasks/2026-12-03-mainline-capture-fps-correction.md`（訂正 1 件目の実測対象）
- remote `C:\Build\jobs\review_dev_noltcg_ninja_remote_1\build.log` / `.status`
