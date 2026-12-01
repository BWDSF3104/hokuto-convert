# 2026-12-01 DriveReview / GhidraRebuild 呼称分離

## 背景
「Review」が次の2つの意味で混同していた。

1. Google Drive の外部レビュー依頼。
2. ローカル scratch の `scratch/vendor_review` 系統。

ユーザーの言う `Review` は Google Drive 側の `external_review` を指す。

## 今後の呼称
- `DriveReview`
  - Google Drive の `I:\マイドライブ\kilo\external_review\*` 由来の指示・計画・レビュー。
  - 代表例: `r004-batch-dispatch-and-ghidra-recomp-plan.md`。
- `GhidraRebuild`
  - DriveReview の Stage3 相当としてローカル scratch で作った再生成系統。
  - 旧称: `Review side`, `Review vendor`, `Review build`, `Review giant`。
  - 実パスは当面 `scratch/vendor_review` のまま。active build 中に物理名は変更しない。
- `FPSRemote`
  - `.114` remote で走らせる FPS gate 系統。
  - 旧称: `FPS side`。

## 記述規則
- 「Review」とだけ書かず、Drive側なら `DriveReview`、ローカル scratch 側なら `GhidraRebuild` と書く。
- slug は既存 `review_ghidra_map_runner_build_1` / `review_giant_stub_build_1` を変更しない。新規 slug は `ghidra_rebuild_*` または `drive_review_stage3_*` を優先する。
