# scratch 棚卸し（2026-12-31・削除なし・分類のみ）

**Date**: 2026-12-31

## 計測（`scratch/scratch_inventory_20261231.txt`）

- 最大: `build/` 45,906 MB（319,929 files）、`runs/` 24,171 MB、`dist/` 8,370 MB、`relay_artifacts/` 4,369 MB、`hist_20261218_*_parallel` 各 2,445 MB、`debug_artifacts/` 1,246 MB、`extracted/` 1,169 MB。
- top-level ファイル: 10,548 件・3,418 MB（主に `*.log` / `*.status` / `*.ntfy`）。

## 分類

| 分類 | 対象 | 根拠 |
|---|---|---|
| 再生成可能 | `build/*`（全 build dir）、`dist/`、`relay_artifacts/`、`genproof_*`、`regen_*`、`ps2recomp_out_*`、`bisect_*`、`r0xx_*` dump、`r013_*`〜`r086_*` dump（各約 34 MB） | ソースから再ビルド／再実行で復元可能 |
| 証跡として保持 | `hist_20261218_*_parallel`（evidence）、`evidence/`、`scratch/build/checkpoint_ea776c29`（checkpoint exe）、`extracted/`（boot ELF）、`vendor_unified/`（build tree ソース）、`backup*`（変更前バックアップ） | 判定・再現の証跡。削除しない |
| 判断要 | `debug_artifacts/`（1,246 MB）、`detached/`（670 MB）、`runs/`（24,171 MB）、`b114_exe/`、`pgo_profile/`、`live_parts/` | 内容の証跡性が個別確認が必要。削除判断はユーザー |

## 結論

- 削除は行わない。表示復旧確認済みで棚卸し条件は満たしているが、削除候補の最終確定は上表の「判断要」分類の確認後とする。
- `build/` と `runs/` が容量の大半。再生成可能分類の整理はビルド・run の停止条件を確認してから実施する。
