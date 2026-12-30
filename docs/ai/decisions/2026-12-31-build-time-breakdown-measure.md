# ビルド時間内訳の測定（2026-12-31・dev ninja 増分）

**Date**: 2026-12-31

## 測定方法

- 対象: dev ninja 増分ビルド（`scratch/build/PS2Recomp_unified_dev_noltcg_ninja`、parallel 8）。
- 手順: 生成 part_000 を touch して全ビルド（コンパイル＋リンク）を計測し、続けて同一 part の単一オブジェクトコンパイルのみを計測した。リンク時間は差分として推定（`docs/ai/tmp/build_time_breakdown.ps1`、`scratch/build_time_breakdown.txt`）。
- 測定値（2026-12-31 02:27 JST）: full-incremental-part000 = 64.35s（exit 0）、compile-only-part000 = 57.17s（exit 0）。リンク推定 = 7.18s。

## 解釈

- 増分ビルドの支配項はコンパイル（約 89%）で、リンクは約 11%。単一 generated part のコンパイルが 57s と重い。
- 「速くなった」と主張する改善策は、測定なしに書かない（棚卸し更新の共通条件どおり）。
- Release LTCG フルビルドの内訳は別測定（`release-ltcg-nat-114b` 完了後に build log で確認）。
