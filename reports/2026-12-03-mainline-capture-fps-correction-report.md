# 2026-12-02-review-closeout-mainline-capture 8件目訂正 報告（2026-12-03）

- 完了した件数／総数: **2 / 2**
- すべて完了したかどうか: **はい**
- ブランチ: `experiment/r010-callback-stack-isolation`

## 対象

- 訂正タスク: `docs/ai/tasks/2026-12-03-mainline-capture-fps-correction.md`
- 本体タスク: `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md` 項目8（フレームレート改善）

## 事項1: FPS 系統のビルド時間改善

### Before（.114 relay・VS/MSBuild 系統）

- job: `fps_remote_gate_debug_ui_off_1`
- profile: `fps-pdb-vendor-fps-debug-ui-off`
- configure: **4分10秒**
- build: **35分06秒**
- run: **8分31秒**
- 根拠: `docs/ai/known-issues/KI-20261202-20-remote-ninja-c1002-unity-batch32.md`、`docs/ai/reference/ps2-performance-baseline.md`

### After（.114 relay・Ninja 系統）

- job: `fps_ninja_gate_1`
- profile: `fps-dev-noltcg-ninja`
- configure: **36秒**
- build: **14分01秒**
- run: **8分53秒**
- configure + build: **39分16秒 → 14分37秒（約 2.7 倍速）**

### 増分ビルド実測

- `fps_rebase_gate_1`: build **46秒**。remote ninja tree が object を再利用した増分。full build 計測とは条件が違うため速度比較には使わない。
- `fps_full_rebase_gate_2_build`: **1分3秒**。
- 以後の FPS gate は原則 remote relay 側で増分 ninja を利用できている。

### 判定

- FPS 系統のビルド時間は Ninja 系統へ展開済み。
- full build と増分 build は混用しない。
- 事項1は完了。後続 DriveReview v3 FPS 検証へ吸収済み。

## 事項2: 8件目のビルドと run の実施場所

- 8件目ビルド・run は `.114` relay 経由で実施済み。
- remote profile `fps-dev-noltcg-ninja` を追加済み。
  - source: `scratch/vendor_fps/PS2Recomp`
  - build dir: `scratch/build/PS2Recomp_fps_dev_noltcg_ninja`
  - unity batch: 16
  - parallel: 4
  - runner script / receiver 自体は未変更
- local runner は FPS 調査に使わず、`.114` remote job だけで実施した。
- 到達確認は remote job folder / `.status` で実施済み。
- 初期 SMB 認証失敗（KI-20261202-21）は archive 済み。その後は `fps_ninja_gate_1`、`fps_rebase_gate_1..3`、`fps_full_rebase_gate_1/2`、`fps_v3_pure_speed_control_1`、`fps_v3_minimal_test_1`、`fps_v3_lto_gsstats_control_1` を remote で運用。
- 事項2は完了。

## 後の運用訂正

- `fps_v3_minimal_test_1` は build exit:0 だが run phase 終端で remote runner が `run.log` file lock に失敗した。run log 自体は回収済み。
- その15 で remote build.log を直接確認し、test content ではなくジョブ終端処理側の失敗と確定した。
- 再検証として `fps_v3_minimal_test_2` を remote 投入し、planned frame 到達時に agent が remote stop する運用へ寄せた。
