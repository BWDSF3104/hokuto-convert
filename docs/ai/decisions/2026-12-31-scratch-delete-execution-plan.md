# scratch 削除実行計画（2026-12-31・ユーザー決定 09:36 JST）

**Date**: 2026-12-31

## 対象（再生成可能分類のみ・`scratch/scratch_delete_plan_20261231.txt`）

- 対象: 164 ディレクトリ、合計 62,676.2 MB（約 61.2 GB）。
- 内訳: `build/*`（`checkpoint_ea776c29` 除外）、`dist/`、`relay_artifacts/`、`bisect_*`、`ps2recomp_out_*`、`r0xx` ダンプ（`snapshot`/`backup` 名は除外）。

## 除外（必ず守る）

- `genproof_*` / `regen_*`（約 3.5 GB、generator stage 0 破損で再生成できない可能性）。
- `build/checkpoint_ea776c29`（checkpoint exe）。
- 証跡として保持分類（約 6.2 GB）: `hist_20261218_*`、`evidence/`、`extracted/`、`vendor_unified/`、`backup*`。
- 判断要分類（約 25.8 GB）: `debug_artifacts/`、`detached/`、`runs/`、`b114_exe/`、`pgo_profile/`、`live_parts/`。
- その他分類（小ログ・ダンプ）。

## 機械確認

- 対象と除外の重複チェック: PASS（対象が除外ディレクトリ内にない・除外名と一致しない）。
- 削除は正典 `kilo-safe-rmdir`（Windows ゴミ箱）で実行する。
- 削除後、除外対象（checkpoint exe・`genproof_*`/`regen_*`・証跡・`runs/`）が残っていることと空いた容量を実測して報告する。
