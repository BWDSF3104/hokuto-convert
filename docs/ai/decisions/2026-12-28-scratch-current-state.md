# scratch 現況（2026-12-28・棚卸し・削除しない）

**Date**: 2026-12-28
**Decision**: `scratch/` の現況を記録する。棚卸し・削除は実施しない（gitignore 対象の作業ツリー・証拠・バックアップを含む）。

## 集計（トップレベル・10,214 エントリ）

- `.log` 4,135・`.notify-done` 2,306・`.txt` 1,194・`.ntfy` 1,141・`.json` 624・ディレクトリ 250・`.status` 127・`.meta` 121・`.pid` 107・`.diff` 94・`.csv` 28・`.cpp` 17。
- 主要ディレクトリ: `build/`（ビルド生成物）・`vendor_unified/`（現行作業ツリー・生成物 live 置き換え済み）・`extracted/`（入力素材）・`runs/`（state asset）・`bisect_20261220_*`（bisect staging tree 4 件）・`evidence/`・`build_archive/`・`backup*`（バックアップ 6 件）・`dist/`・`detached/`／`detached_measure/`。

## 注意

- `scratch/` は gitignore 対象で、削除は `kilo-safe-remove`／`kilo-safe-rmdir` 経由のみ。本記録時点では削除・整理は行っていない。
- 現行 exe のビルド元は `scratch/vendor_unified/PS2Recomp`（生成物 live 出自 diffs=0 確認済み）。`.114` 側も同期済み。
