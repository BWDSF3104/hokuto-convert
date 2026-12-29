# チェックポイント固定の検証（2026-12-29）

**Date**: 2026-12-29

## 検証結果

- exe: `scratch/build/checkpoint_ea776c29/ps2EntryRunner.exe`（58,866,688 bytes・2026-12-28 05:52:37 JST）SHA256 `703AD9AB073B3C8E5451E1202E78F9DC9CEDB109077B1D5804F0D8A7A975A0B5`（実測一致）。
- sidecar manifest（`ps2EntryRunner.manifest.json`・2,797 bytes）＋ DLL 一式が同ディレクトリに固定されている。
- 表示正常: gate PASS（タグ `gate-pass-20261229-vs2p-depth7`・commit `2e005ded`・r15 evidence）。
- 生成物ハッシュ: manifest の vendor head `ea776c29bf3bca6e3882d825bcbb4b0261838843`・flagcheck PASS・generated `2ec1896faa7e0339`。

## 不足

- なし。表示正常コミット・生成物ハッシュ・キャプチャのセットは固定されている。
- 補う手順: 必要時は `tools/run/checkpoint_fix.ps1` で再登録・検証・昇格を行う（既存経路）。
