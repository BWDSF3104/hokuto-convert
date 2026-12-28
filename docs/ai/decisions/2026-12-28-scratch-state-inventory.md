# 未コミット scratch 状態の棚卸し（2026-12-28）

**Date**: 2026-12-28
**状態**: 棚卸しのみ。統合自体は実施しない。

nested repo `scratch/vendor_unified/PS2Recomp` は現在クリーン（HEAD `4d4b2b9`）。未コミット状態は解消済み。

| 変更 | ファイル | コミット | 統合要否 |
|---|---|---|---|
| rbLoad 修正（`!rbDelta` shortcut 除去） | `ps2xRuntime/src/main.cpp` | `4d4b2b9` | 統合する（両モード確認済み） |
| Snapshot 診断計装（`PS2X_GS_SNAPSHOT_DIAG` 既定 OFF） | `ps2xRuntime/src/lib/gs/gs_pcsx2_backend.cpp` | `4d4b2b9` | 診断用で捨てる候補（判定済み・維持不要） |
| remote-input hold 注入（既定 0） | `ps2xRuntime/src/runner/ggpo_session.cpp` | `0fd68b3` | 未定（r10 で検証中） |
| rb-harness 診断（`PS2X_RB_HARNESS_DIAG` 既定 OFF） | `ps2xRuntime/src/main.cpp` | `e86cc0d` | 診断用で捨てる候補 |
| input delay | `ps2xRuntime/src/main.cpp` | main repo `d55bd458` | 統合済み（main repo） |
| LOAD_DELTA_PAGES | `ps2xRuntime/src/lib/ps2_runtime.cpp` | nested `6d76415` | 未定（既定化しない判定） |

## 備考

- main repo の `git status --porcelain -- scratch/vendor_unified` は空（scratch は gitignore 対象）。
- r10 完了後に hold の統合要否を確定する。
