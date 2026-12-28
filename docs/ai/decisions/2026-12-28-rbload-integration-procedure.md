# rbLoad 修正の統合手順（2026-12-28）

**Date**: 2026-12-28
**状態**: 手順のみ。統合自体は実施しない。

## 対象

- nested repo `scratch/vendor_unified/PS2Recomp` の commit `4d4b2b9`（`ps2xRuntime/src/main.cpp` の `rbLoad` 条件 1 行）。
- 同 commit に含まれる Snapshot 診断（`gs_pcsx2_backend.cpp`）は統合対象外（診断用で捨てる候補）。`main.cpp` の差分だけを切り出す。

## 手順

1. `git -C scratch/vendor_unified/PS2Recomp show 4d4b2b9 -- ps2xRuntime/src/main.cpp` で差分を確認する。
2. mainline（`vendor/new-ggpo`）の `main.cpp` に対応する `rbLoad` 箇所が存在するか確認する（harness が vendor 側に無い場合は、harness 専用ツリーへの適用を検討する）。
3. 適用後、決定論ゲート（delta/full 両モード harness PASS）と表示確認（Release・同一シナリオ参照比較）を行う。
4. 性能影響は分離して測定する（load p50 の変化）。既定 ON 判定とは分離する。

## 備考

- scratch の未コミット改変を直接 mainline へコピーしない。nested repo の commit から差分を切り出して適用する。
