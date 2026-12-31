# scratch 削除可否の判断材料（2026-12-31・削除実行しない）

**Date**: 2026-12-31

## 分類内訳（`scratch/scratch_inventory_20261231.txt` 集計）

| 分類 | ファイル数 | 容量 |
|---|---|---|
| 再生成可能 | 330,772 | 67,841.7 MB（約 66.3 GB） |
| 証跡として保持 | 27,159 | 6,383.4 MB（約 6.2 GB） |
| 判断要 | 7,334 | 26,413.3 MB（約 25.8 GB） |
| その他（小ログ・ダンプ） | 28,976 | 3,404.7 MB（約 3.3 GB） |
| top-level ファイル | 10,548 | 3,418.2 MB |

## 再生成可能分の内訳

- `build/` 45,906 MB（319,929 files）: 全 build dir。`checkpoint_ea776c29`（checkpoint exe）は build/ 内にあるため削除対象から除外する。
- `dist/` 8,370 MB: 配布パッケージ。再パッケージで復元可能。
- `relay_artifacts/` 4,369 MB: .114 ジョブ成果物の回収物。ジョブ再実行で復元可能。
- `bisect_*` 各 134.6 MB（4 件）: 切り分け用ビルド。`ninja_main_dev_noltcg` 再実行で復元可能。
- `genproof_*` / `regen_*` / `ps2recomp_out_*`: generator 出力。**全量 regen は stage 0 で `rc=-1073741819`・`generated_equiv_gate` FAIL のため再生成できない可能性がある**（約 3.5 GB）。削除前に個別確認が必要。

## 再生成コスト

- `build/` の Release LTCG フルビルド: .114 で約 20 分超（`release-ltcg-nat-114b` は configure+build）。dev ninja 増分（単一 part）: コンパイル約 57s・リンク推定約 7s（`2026-12-31-build-time-breakdown-measure.md`）。
- `dist/`・`relay_artifacts/`: 対象ジョブの再実行が必要（時間はジョブ種別依存）。
- `genproof_*` / `regen_*`: generator 正常化が前提（現状不可）。

## 削除実行時の手順と誤削除防止

1. 削除前に `scratch_inventory` を再取得し、対象一覧を固定する。
2. `build/` 削除時は `checkpoint_ea776c29` を除外する（checkpoint exe は証跡）。
3. `genproof_*` / `regen_*` は再生成不可の可能性があるため削除対象から外す。
4. 削除は正典 `kilo-safe-rmdir`（Windows ゴミ箱）で実行し、復元可能性を残す。
5. 削除後、checkpoint exe の hash・`vendor_unified` の clean gate・`evidence/` の存在を再確認する。
6. `runs/`（24,171 MB）は判断要分類のため削除しない（run ログ・capture の証跡性が個別確認が必要）。

## 結論

- 再生成可能な約 66 GB のうち、checkpoint exe と generator 出力（再生成不可の可能性）を除く約 63 GB は削除候補。実行自体はまだ行わない。
