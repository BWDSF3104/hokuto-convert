# scratch 削除実行結果（2026-12-31・ユーザー決定 09:36 JST）

**Date**: 2026-12-31

## 実行

- 対象: 計画どおり 164 ディレクトリ（`scratch_delete_plan_20261231.txt`）。
- 実行: 正典 `kilo-safe-rmdir`（Windows ゴミ箱）で全件削除。`ok=164 fail=0`（`scratch_delete_execute_20261231.txt`）。
- 削除量: 計画どおり 62,676.2 MB（約 61.2 GB）。

## 除外対象の残存確認（実測）

- `build/checkpoint_ea776c29/ps2EntryRunner.exe`: 残存。
- `genproof_out` / `regen_head_out`: 残存。
- `runs/` / `evidence/` / `vendor_unified/`: 残存。
- `dist/` / `relay_artifacts/`: 削除済み（対象）。

## 空き容量

- S ドライブ空き: 5,067,361,505,280 bytes（約 4.71 TiB）。
