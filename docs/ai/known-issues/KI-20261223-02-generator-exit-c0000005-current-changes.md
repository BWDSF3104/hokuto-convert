# KI-20261223-02: 生成器がレポート区切り直後に exit -1073741819（現行変更起因・決定論的）

**Status**: Resolved（2026-12-24・原因はソースでなく `PS2Recomp_genproof_ninja_vs` ビルドディレクトリの陳腐化。陳腐化ディレクトリはゴミ箱へ送付済み）
**Date**: 2026-12-23
**Related**: `docs/ai/tasks/2026-12-19-native-first-audit-replan-step-reduction.md` §6.185（段 1-3・reporter 集計化）、nested `3cca0f8`（ベースライン）／`a1f9ceb`（段 3 時点）／`3c67a8f`（現行 HEAD）

## 症状

空集合 genproof 生成（`docs/ai/tmp/genproof_stage1_empty.toml`・単一ファイル出力）で、生成物一式は書き出されるがレポート区切り記号（`======================================`）の直後で `rc=-1073741819`（0xC0000005）となり `Recompilation completed successfully` に到達しない。生成物はバイト同一（SHA256 `F2C65921…`）のため、異常終了を合格扱いしてはならない。

## 帰属（同一条件の比較・2026-12-23）

- ベースライン `3cca0f8`（worktree＋同一レシピでビルド）: 空集合生成 **4/4 回 exit:0**。
- 現行 HEAD `3c67a8f`: 空集合生成 **4/4 回 exit:-1073741819**。
- したがってクラッシュは現行変更（段 1-3 と reporter 集計化のいずれか）起因で決定論的。以前の「ベースラインでも再現する非決定的」との判定は取り消し（当時のベースラインは同一レシピで再現していなかった）。

## 結論（2026-12-24・fresh ビルドで確定）

- 同一ソース（`3c67a8f`／HEAD `c8bfb94`・reporter ファイルは両者同一）で、
  fresh ビルドは **4/4 exit:0・バイト同一**、陳腐化した
  `scratch/build/PS2Recomp_genproof_ninja_vs` の増分ビルドは **0/4 exit:-1073741819**。
  したがってクラッシュはソースバグではなく増分ビルド成果物の陳腐化。
- 陳腐化ディレクトリは `kilo-safe-rmdir` でゴミ箱へ送付済み。今後の genproof
  検証は fresh ビルドディレクトリで行う（増分再利用はしない）。
- 防御修正パッチは不要と判明（revert 済み・未コミット）。reporter 集計化
  （`916a942`／`3c67a8f`）は問題なし。

## 二分探索結果（2026-12-24・.104 復帰後）

- 段 3 時点 `a1f9ceb`（reporter 未変更・worktree `docs/ai/tmp/stage3_3cca0f8_a1f9ceb`＋
  `scratch/build/PS2Recomp_stage3_genproof`）の空集合生成: **exit:0・生成物 SHA256
  `F2C65921…` バイト同一**（`stage3_bisect_gen`・01:54 JST）。
  → 段 1-3 は犯人ではない。犯人は reporter 集計化（`916a942`／`3c67a8f`）に絞られる。
- **防御修正は無効**: `reporter_valuecopy_defensive_fix.patch`（集計グループの生ポインタを
  値コピー化）を適用して genproof ビルド（exe 01:56:07 更新）し空集合生成を実行したところ、
  run 1 で依然 exit:-1073741819。`reporter_fix_verify4_r2` 失敗を確認し、パッチは
  revert 済み（nested ツリーはクリーン）。**クラッシュを合格扱いしない** —
  生成物がバイト同一でも異常終了は未解決バグとして残す。
- 個別二分探索: `916a942`（集計化本体）と `3c67a8f`（住所リスト長正規化）を
  worktree＋個別ビルドで切り分け中（`build_genproof_at.ps1`）。

## 修正候補と根拠（未定・実装は二分探索後）

1. **reporter 集計化（`recompiler_reporter.cpp`・推奨度: 最有力）** — 空集合では段 1-3 の発行は全て `m_shadowMode`/`m_shadowTarget` ガード下の no-op であり生成物はバイト同一なのに対し、reporter の `printSummary` 集計は無条件の変更。クラッシュは `printSummary` の最終行（区切り記号）直後＝`printReport()` 返却後〜`PS2Recompiler` デストラクタの範囲で発生する。`std::map` に `m_events` への生ポインタを保持する集計ループが疑わしい（現行コードではロック下・ベクタは不変のため静的には安全に見えるが、実測で確定する）。
2. **段 1-3 の発行内部（次点）** — 出力バイト同一性は発行結果のみを示し、生成器内部のヒープ破壊を除外しない。`a1f9ceb` でクラッシュすれば段 1-3、`a1f9ceb` で正常なら reporter と切り分けられる。
3. **修正方針**: 二分探索で犯人を確定してから最小修正＋現行 4 回連続 exit:0 とバイト同一を再実証する。盲目修正はしない（生成物バイト同一性が崩れるリスク）。
4. **防御修正（無効と実証・revert 済み）**: 上記「二分探索結果」参照。生ポインタの
   lifetime が原因ではなかった（printSummary 中はベクタ不変）。

## 影響

- 生成物は書出済みのためテキスト検証・バイト同一性判定は成立するが、生成器の異常終了は未解決バグとして残る。既定化・mainline 統合の判断材料に含める。
