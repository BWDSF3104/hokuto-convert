# `PS2X_HOST_TARGET_FPS=1000` FPS gate の廃止と後片付け延期

**Date**: 2026-12-01
**Status**: 採用
**Supersedes**: `PS2X_HOST_TARGET_FPS=1000` を今後の FPS gate 前提として使う扱い

## 決定

- `PS2X_HOST_TARGET_FPS=1000` は 2026-12-01 時点で廃止した。
- `.114` で待機していた `fps_remote_gate_host_fps_1000_clean_3` は、前提となる `PS2X_HOST_TARGET_FPS=1000` gate が無効になったため、今後の FPS gate として扱わない。
- `fps-pdb-vendor-fps-host-fps-1000*` 系プロファイルは当面今後の FPS gate に投入しない。
- `scratch/vendor_fps` 側の `PS2X_HOST_TARGET_FPS` 読み取り除去、および関連プロファイルの後片付けは、この場で個別に即実施しない。後で Kilo 側でまとめて実施する。

## 記録の扱い

- `docs/ai/reference/ps2-performance-baseline.md` にある host pacing 実測値は、過去の実験結果として保持する。
- ただし今後の gate 設計・待機ジョブ判断では `PS2X_HOST_TARGET_FPS=1000` を標準前提にしない。
- host pacing 効果の参考値として `fps_remote_gate_host_fps_1000_clean_2` の測定結果を使うことはあるが、再投入や追加 gate には使わない。
