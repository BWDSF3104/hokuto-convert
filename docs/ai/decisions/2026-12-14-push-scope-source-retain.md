# push 範囲: ソース（runner_sources/generated/ 含む）は除外対象にしない

## 背景

- 2026-12-14 ユーザー補足（確定事項への補足）。commit・push 同時ルールにおける「push 前確認」の範囲を明確化。

## 決定事項

- **push 前確認の範囲**: **ゲームデータ（ISO・BIOS・PS2 BIOS・抽出素材）およびビルド生成物**が混入していないかの確認のみを行う。
- **ソースコード自体は除外対象にしない**。特に **`runner_sources/generated/` の再コンパイル済み C++17 ファイル（`ps2_recompiled_functions_part_*.cpp`）は push 対象として保持する**。
- `runner_sources/` 一式は git 追跡済みであり push に含める。内訳（2026-12-14 実測 `git ls-files runner_sources` = 33 ファイル）:
  - `generated/ps2_recompiled_functions_part_000.cpp` 〜 `_016.cpp`（17）
  - `runner/register_functions.cpp`（1）
  - `vendor_runtime/`（15: iop_cdvd.cpp・ps2xRuntime CMakeLists.txt・ps2_log.h・ps2_runtime.h・EeScheduler.cpp・CD.cpp・MemoryCard.cpp・Runtime.h・System.cpp・gs_cpu_backend.cpp・ps2_gs_memory.cpp・ps2_memory.cpp・ps2_runtime.cpp・ps2_vfs.cpp・main.cpp）

## 既存文書との関係（矛盾と処理）

- AGENTS.md「入力データと著作権境界」は「PS2Recomp が生成する C++（原作実行コードの派生物）もリポジトリへコミットしない」と記載。workflows.md Commit Checklist 手順4 も「PS2Recomp が生成した guest 派生コードをステージしない」と記載。
- 一方 `runner_sources/generated/` は実際に git 追跡されており、本ユーザー指示により **push 対象であることが確定**した。
- **本指示が優先する**（ユーザーが権威）。AGENTS.md / workflows.md は write-protected のため更新には明示承認を要する。**推奨**: 両文書の記述を「`vendor/unified/PS2Recomp` 内の generated/ は .gitignore 除外（repo 非同梱）とするが、`runner_sources/generated/` の main 側スナップショットは push 対象の例外」と整合するよう改訂する（ユーザー承認次第）。

## 検証記録（2026-12-14）

- `git ls-files runner_sources` = 33 ファイル（上記内訳）。`.gitignore` に `runner_sources` の除外記述なし → 追跡済み・push 対象。
- ルート repo `experiment/r010-callback-stack-isolation` は origin を 16 コミット ahead。変更ファイルは `docs/ai/current-task.tsv`・`docs/ai/reference/charselect-event-order-design.md`・`docs/ai/tasks/2026-12-09-ggpo-online-stage.md`・`tools/analysis/item1_input_check.py` のみ。ゲームデータ／ビルド生成物なし → **push 前確認 PASS**。
- `runner_sources` 最終コミット = `8a05fab`（GGPO ギャップ解消 3 件実装）。本セッションの charselect 同期チャネル・ggpo_session バッファ化・roundtrip probe などの編集は未取得 → **スナップショット stale**。push 時にスナップショットを現状ソースへ一致させる場合は `python tools/r004/snapshot_runner_sources.py` を先行実行（push 範囲とは別の工程・要判断）。
- vendor ツリー `scratch/vendor_unified/PS2Recomp` は独立 git repo（自身 origin/main を 52 コミット ahead）。ルート repo の push とは別系統。

## 未解決・推奨

- **AGENTS.md / workflows.md の著作権記述と `runner_sources/generated/` 追跡の矛盾**: 推奨は上記どおり両文書を改訂（例外明記）。write-protected のためユーザー承認待ち。
- **runner_sources スナップショットの stale 状態**: 現状ソース（charselect/ggpo/roundtrip 編集）を反映するには snapshot 再実行が必要。push に先立って行うか、 Milestone 同期（scratch → vendor/unified）に合わせて行うかはユーザー判断。