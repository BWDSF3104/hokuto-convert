# 生成器レベル pilot 判定分岐（2026-12-23・新主線 3・未実施）

主戦略の切り替え（`decisions/2026-12-23-strategy-pivot-localized-state.md`）の 3 番目。対象は hot cluster 再測定（`hot-cluster-remeasure-plan.md`）で確定した 1 つのホット呼び出し領域。設計は `generator-inventory-design.md`・`generator-permanentization-design.md`。

## 3 構成

| 構成 | 内容 |
|---|---|
| A | 現行（ctx 型実行モデル・後段変換なしの生成器発行） |
| B | GPR 常駐＋PC ローカル（`shadow[32]`・`pc_local`・同期点でのみ materialize） |
| C | B＋ホット direct call 連結（対象領域内の direct call をインライン展開・境界では materialize） |

## materialize 境界（一覧）

境界では必ず ctx へ書き戻し（materialize）し、ローカル保持を解除する:

- 外部 call（生成関数の direct call・`runtime->*` 呼び出し（純クエリ `eeCheckpointDue`／`isStopRequested` を除く））
- dispatch（`dispatchGuestBranch`・`emitExternalJumpDispatch`／`emitExternalRegisterCallDispatch`）
- interrupt／再入（entry `switch (ctx->pc)`・re-entry case）
- save/load（`saveState`／`loadState` の境界で ctx が正本）
- 停止（`runtime->isStopRequested()`・`ctx->pc == 0` の unwind）

## 等価性ゲートの通し方

1. 全量再生成の差分検査: `generated_equiv_gate.py` のハードゲート（関数集合・stub 集合・re-entry case・noinline 数）＋ count drift の明示理由で差分を記録し、後段変換と生成器発行の差分が発行順序・空白・コメントの差に限られることを確認する。
2. 対象関数集合は 1 件ずつ追加し、各追加で `generated_equiv_gate`（現行 live 基準）→ smoke compile → dev precheck → judge → harness delta/full → 2-seat verify を通す（後段変換と同じ固定順序）。
3. liveness 計算の単体検証: 生成器側の後方伝播が `audit_shadow_spill.py` と同一の live-out マスクを出すことを、既存の試験変換との差分比較で確認する。

## 合格基準（測定契約: `measurement-contract.md`）

- **exclusive share ゲート**: hot cluster 再測定で対象 2 関数の合計 exclusive time が 400µs 未満なら pilot を止める（400µs 削減は理論上成立しない）。削減可能割合 50% の仮定では合計 800〜1,000µs が必要。
- step p50 で **400〜500µs 以上削減**（または **10% 以上**）。
- p95 悪化なし。
- depth 4／8 の burst でも同方向（改善）。
- 再測で再現すること。
- 比較は A／B／C を同一 judge レシピ・同一 harness レシピ・同一 verify レシピで測る。dev exe での性能比較は禁止。
- **測定分離**: B 構成は 2 関数を個別に測定してから合成する（1 件ずつ投入・判定し、両方の効果を確認してから C 構成へ進む）。A／B は同条件で交互測定し、p50 差のばらつきも評価する。
- **judge 枠の見積もり**: 通常 7〜8 回＋予備 1〜2 回（段 0 差分確認・B 投入・B 判定・再測・C 投入・C 判定・復旧予備）。

## direct-call 連結の SCC 条件

- 連結対象の呼び出しグラフで SCC（強連結成分）を調べ、循環を含む連結は対象外とする（再帰・相互再帰は連結しない）。
- save/load の canonical state 保証は呼び出しグラフで証明する（stop・interrupt・error 経路を含む）。連結した領域内でも境界（外部 call・dispatch・interrupt・再入・save/load・停止）では必ず materialize する。

## 中止基準

- 100µs 未満の改善。
- p95／burst の悪化。
- spill 相殺（shadow の利得が spill/reload で相殺される）。
- harness/verify FAIL・決定論 mismatch・`generated_equiv_gate` のハードゲート違反。

中止時は対象関数集合から除外し、後段変換への切り戻しで復旧する。複数領域展開で depth 4 残差 1,043µs を埋める見通しが立たなければ全面移行しない。

## 記録先

- 判定結果は task ファイルに §6.17x として記録し commit+push する。
- A/B/C の実測値を `measurement-contract.md` の形式（p50／p95／burst 分離・save full/delta 分離）で記録する。
