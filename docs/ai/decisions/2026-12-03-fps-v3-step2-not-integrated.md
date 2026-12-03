# FPS DriveReview v3 Step2 統合不採用判断（2026-12-03）

**Status**: 有効（DriveReview v3 最終判定）
**Date**: 2026-12-03

## 判断

- Step2 は LTO OFF deterministic control 基準で速度が変わらない。
- 現状は main へ統合しない。
- 小変更単位の A/B は統合判断のための工程だったため、現状では remote ジョブを割いてまで実施しない。
- ただし、ビルド flavor 間の RAM 分岐調査に必要な remote 診断は本判断の例外として許可する。

## 根拠

- `fps_v3_minimal_ltoff_1`（LTO OFF / ninja / deterministic）は `demo:9000-13700 host_avg=11.3` で、`fps_full_rebase_gate_2` と同水準。Step2 由来の FPS 改善は deterministic 基準で確認されていない。
- LTO ON / PDB family（`fps_v3_pure_speed_control_1` / `fps_v3_minimal_test_1` / `fps_v3_minimal_test_2` / `fps_v3_lto_gsstats_control_1`）は速いが、main / gate2 / LTO OFF 側と vblank3800 の `ram` / `parts_ram` で分岐する。main integration admission gate を通さない。
- `fps_v3_minimal_ltoff_1` は gate2 / main 側 deterministic hash `0x66e5357820a13936` に残り、LTO ON / PDB family の `0xc1ff094b7a35bf71` とは初分岐 vblank3800 の RAM だけ。logs-on / `PS2X_GS_STATS` 未設定ではなく build flavor 側の RAM 分岐が強い候補。

## 影響

- DriveReview v3 の最終報告には「Step2 統合不採用」と「flavor 分岐調査」を分離して記載する。
- Step2 小変更の追加 A/B は行わない。ただし RAM 分岐の領域特定・描画影響判定のための remote 診断は実施してよい。
- main dispatch tree への統合判断は保留。原因がゲスト進行に実影響のない host timing / 未初期化 RAM 領域と確定するまで main 統合の材料にしない。

## Supersede 範囲

- 既存の `docs/ai/decisions/2026-12-03-jumpin-batch-answer-fps-rebase.md` の FPS rebase 方針を置き換えるものではなく、DriveReview v3 の最終判断として追記する。
- Step2 技術候補自体の廃棄判断ではない。統合採用しないという運用判断のみ。
