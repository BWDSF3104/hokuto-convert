# 生成ファイル分割（表示回復後の作業・設計のみ）

**Date**: 2026-12-27
**Decision**: 表示回復（GGPO battle routeで最終・対戦定常点が正常）まで生成ファイル分割を実施しない。ここでは設計と影響範囲だけ記録する。

## 現状

- 生成物は `ps2_recompiled_functions_part_000..016.cpp`（17 part）＋ `ps2_recompiled_functions.cpp` ＋ `register_functions.cpp` ＋生成ヘッダ。
- `tools/analysis/split_parts.py` は combined `ps2_recompiled_functions.cpp` をtemplate partsの関数名範囲で分割し、preambleを各partへ付与する。入力は読み取り専用、出力は指定ディレクトリへ書く。
- 18日import（`76b0c804`）と20日regen（`regen_d09ce14_*`）は17 partsで同一構成。

## 設計（回復後の検討事項）

1. 分割単位は現行17 partsを維持し、関数名範囲のtemplateを正典として固定する。part数・範囲の変更はgenerator側の変更と分離して記録する。
2. 分割結果は `build-manifests` のgenerated_parts hashと照合し、hash不一致時は投入しない（prelaunch同等性チェックの対象）。
3. 分割は `scratch/` の隔離ツリーでのみ試行し、mainline・generator・transformへ混ぜない。分割後のexeはRelease LTCGで再ビルドし、GGPO battle evidenceで表示確認するまで既定化しない。

## 影響範囲

- generator（`ps2xRecomp`）・register生成・CMake unity build設定に触れる変更は本設計の対象外。
- 分割変更は性能主張・既定ONの根拠に使わない。表示回復の検証（両レバーOFF→単独レバー）が先行する。
