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
- **2026-12-15 深夜更新（stale 拡大・specific）**: runner_sources/ スナップショットは **KI-46 修正＋Phase B を未取得**（git status clean = 旧コミット版と一致・tonight の vendor 編集は未反映）。実機 HID 配線（d632b96）は**取得済み**（runner_sources/vendor_runtime main.cpp に `localHidEnabled`/`readHidDirect`/`PS2X_ONLINE_LOCAL_INPUT` 分岐あり・23:36 版）。stale 具体:
  - **KI-46 checksum バッファ化修正（vendor 0fd7b9a）未取得**: ggpo_session.cpp/h の `flushChecksumLog`/`m_checksumBuf`/`kChecksumFlushEvery`＋main.cpp online-loop end の `flushChecksumLog()` 呼び出し。runner_sources/runner/ggpo_session.cpp（49,305 B）は修正前（scratch 現行 50,374 B・差 1,069 B）・ggpo_session.h 同未反映。
  - **Phase B seat 固定 LOCAL マッピング＋chrono（vendor d041ff9）未取得**: main.cpp の `seatFixedSwap`＋`[state-dump] save_ms`/`[state-load] read_ms` chrono。runner_sources/main.cpp に `seatFixedSwap` なし。
  - **KI-46 SeatLog sibling 修正（vendor 994df2d・ユーザー指示 2026-12-15）未取得**: ggpo_session.cpp/h の `flushSeatLog`/`m_seatLogBuf`/`kSeatLogFlushEvery`（[ggpo:seat] per-frame 書き込みバッファ化）＋main.cpp online-loop end の `flushSeatLog()` 呼び出し。runner_sources/runner/ggpo_session.cpp は SeatLog 修正前。
  - 同期ツール: `python tools/r004/snapshot_runner_sources.py`（scratch vendor ツリー → runner_sources/ ミラー）。**仍然としてユーザー判断**（push 前 vs Milestone 同期-aligned・上記どおり・独断実行なし）。tonight の main repo commit（80123bc tools / 84ed95d・f15bdc0 docs / SeatLog 記録 commit）は tools/・docs/ のみで runner_sources/ は unchanged（stale 状態維持・独断同期なし）。vendor ツリー（scratch）の commit（0fd7b9a・d041ff9・994df2d）は origin=upstream のため local のまま（push 対象外・spec）。

## 解決（2026-12-15 04:0x JST・ユーザー明示判断）

- **ユーザー指示（2026-12-15 04:06 JST）**: 「runner_sources の stale 同期を実施…KI-46、Phase B、SeatLog バッファ化分を含む最新ソースを正規手順で反映…変更対象だけを明示ステージして commit し、同じ作業で push まで」→ 上記 stale 項目は**解消**。
- **実施**: 正規手順 `snapshot_runner_sources.py` で同期（commit **9828dbe**・push 済）。反映 = ggpo_session.{cpp,h}（checksum 0fd7b9a＋SeatLog 994df2d バッファ化）＋main.cpp（Phase B seatFixedSwap＋chrono＋flush 呼び出し・d041ff9）。検証 = scratch 現行と Get-FileHash バイト同一 3/3・マーカー実測・generated 17/17（無変更）・除外対象混入なし。詳細は task file 追加67。
- **副次発見と修復（恒久）**: snapshot スクリプトのリストが stale で、初回実行は rmtree が audit 確立済 51 ファイルツリーから 12 ファイルを誤削除した（state_dump.{cpp,h}・vendor .gitignore・diag/GS/pad ヘッダ 5・Support.h・Sync.cpp・gs_pcsx2_backend.cpp・ps2_pad.cpp）。**スクリプトを修復**（RUNNER_SRCS 6→8・INSTRUMENT 15→25・由来コメント付）して再実行 → 差分は intended 3 M のみ。以後、vendor 側手編集ファイルの増加は同リストへの追加が必要（棚卸し: 上流ベース `git diff --name-status ccc1655..HEAD`）。