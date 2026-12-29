# 高速化次候補の判定準備（2026-12-30・設計のみ・実装開始しない）

**Date**: 2026-12-30

## 前提

- 支配項は saveStateDelta の dirty コピー（基準: dirty 約 136µs、remainder 約 102µs、dirtyPages_avg 216 ページ・4KB = 約 864KB）。
- 候補 B（1KB 粒度）は閉止済み。shift10 の数値は計装混入のため証跡に使わない。
- 判定基準は saveState p50/p95 の 100µs 改善（同一シナリオ・同一 exe 系・決定論ゲート）。

## 候補 A: コピー量削減（部分チャンク）

- 変更範囲: saveStateDelta の dirty ページ全体コピー → 変化した 16B/64B チャンク単位コピー。load 側の再構成形式も変更が必要。
- 見込み効果の根拠: dirty ページは 1 回の書き込みで 4KB 全コピーされる。ページ内変化範囲が狭い場合にコピー量が減る。ただし dirty ページ内変化率の実測が未取得のため効果は未確定。
- リスク: 差分形式変更による load 不整合。既定 OFF で検証する。
- 戻し方: 差分形式切り替えの単一箇所で復旧可能。

## 候補 C: 並列化（dirty コピーの多スレッド化）

- 変更範囲: dirty ページコピーループの並列化。
- 見込み効果の根拠: 864KB / 136µs は約 6.35 GB/s でメモリ帯域に近い可能性があり、並列化の効果は未確定。現行は `rdramDirtyData` への逐次 insert で、append が直列化する構造のため単純並列化は効果が限定的な可能性が高い。
- リスク: スレッド競合と決定論への影響。既定 OFF で検証する。
- 戻し方: 並列化フラグの無効化で復旧可能。

## 計装混入のない測定手順

- 対象: 候補フラグ ON の Release LTCG prof ビルドと、同一ビルド系列の OFF 対照。shift10 ビルドの数値は使わない。
- 経路: VS2P 標準形（`asset_vs2p_charselect_p2.bin`、StateLoadAt 4200）、FrameDelay 8、loopback 2 seat、TargetFrames 14000。
- 環境: `PS2X_SAVE_PROFILE=1` のみ。`PS2X_DIRTY_REDUNDANT_PROF`・`PS2X_IOP_RESTORE_PROF` は OFF（per-save cerr が dirty 計測区間に混入するため）。
- 正常参照: OFF 対照の saveDelta dirty_avg_us・remainder_avg_us・saveState p50/p95。
- 成立条件: saveState p50/p95 が両 seat で 100µs 改善し、load n>0 で rollback 復元が成立し、rb-harness full/delta 両モード PASS。
- 停止条件: load 不一致、saveFull 悪化、p50/p95 改善が 100µs 未満のいずれかで候補を閉止する。

## 閉止維持

- generator 必須の候補（レジスタ保持拡張等）は簡単な候補として閉じた扱いを維持し、再開しない。
