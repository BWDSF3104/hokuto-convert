# 並列化は実装せず閉じる（ユーザー決定・2026-12-31 01:59 JST）

**Date**: 2026-12-31

## 決定

- 並列化（dirty コピーの多スレッド化）は実装せず、設計比較（`2026-12-31-parallelization-design-comparison-final.md`）で閉じる。
- 再開条件: dirty 占有率の増加、または計装による余地の定量化が出たとき。
- それまで再提案・実装しないこと。

## 継続中の判断不要範囲

- Release LTCG exe の .114 ビルド＋ `check_run_exe` 確認。
- E5 dump の read-only 拡張（nested commit `ad41053`）。
- ビルド時間内訳の測定。
