# 生成器全体のローカル化設計（2026-12-23・設計のみ・未着手）

単関数・cluster pilot は不可（task §6.184・`cluster-investigation-verdict.md`）。
全面移行は一括実施ではなく、段 0 から段階追加できる設計とする。

## 前提

- 現状 step p50 4,183µs。depth 4 不足 1,043〜1,823µs（model (a)/(b)・
  `depth-budget-table.md`）、depth 8 不足 2,525〜2,958µs。
- コストは特定関数ではなく ctx 往復全体に分散している。
- ctx は境界インターフェース、実行中正本はローカル値・SSA 値化
  （物理レジスタ保持ではない）。

## 1. 段 0: 対象集合の段階追加仕組み

- 対象関数集合は設定ファイル（`config.toml` の `shadowTargets`）で管理する。
  既定は空集合。設定は fail-closed: 存在しない関数 ID・重複・読み込み失敗は
  エラー終了し、現行発行のまま継続しない。
- 空対象時は旧発行経路を完全維持する。段 0 の合格条件は、空対象時に
  clean regeneration（連続 2 回）で差分 0・count drift 0
  （`generated_equiv_gate.py` のハードゲートで一致）。
- 段 0 の作業分解は `generator-pilot-stage0-workplan.md` に従う。
  疑似 diff は `generator-pilot-stage0-pseudo-diff.md`（実ソース照合済み）。

## 2. 境界意味論・state inventory・boundary matrix・不変条件

- 境界意味論は A/B/C 分類に従う（`boundary-semantics-classification.md`・
  `judge-criteria-redesign-2026-12-23.md` §1.2）:
  A: materialize 不要／B: 実行時分岐で materialize／C: 常に materialize。
- state inventory: GPR 全 128bit（32 レジスタ × 4bit の live 集合）を含む
  完全状態比較で検証する。
- boundary matrix: 境界（return／dispatch／stop／interrupt／direct call／
  外部 call）× 分類（A/B/C）× 検証層（静的検査・境界単体・統合）の表を
  作成し、各セルに検証方法を記録する。
- 正本状態の不変条件: ctx は境界でのみ正本。実行中はローカル値（SSA 値化）が
  正本であり、境界で materialize した後の ctx が次境界までの観測者
  （例外・debug・state hash・host callback・save/load）に一致すること。

## 3. 段階追加の順序と各段の judge 基準

| 段 | 内容 | judge 基準（新 judge 設計に従う） |
|---:|---|---|
| 0 | 対象集合の仕組み | 空対象で clean regeneration 差分 0（連続 2 回）・設定 fail-closed |
| 1 | Translator／Helper の発行先切り替え（`GPR_*` → `SHADOW_*`・`pc_local` 化） | 対象関数のみ `SHADOW_*` 発行・他関数は現行発行と同一 |
| 2 | `function_emitter.cpp` 2 パス化＋宣言・ガード発行 | liveness 単体検証 PASS・smoke compile PASS |
| 3 | `control_flow_emitter.cpp` 境界 materialize | 差分が対象関数に限られる・harness delta/full PASS・2-seat verify mismatch=0 |
| 4 | 段階追加の評価 | exclusive share ゲート・Net Benefit（spill・コードサイズ・命令キャッシュ・境界頻度を含む）・p50/p95・depth 4/8 burst・再測再現 |
| 5+ | 対象関数の段階追加 | 段 4 と同一基準。1 件ずつ追加し、各追加で judge を通す |

- 400〜500µs 削減は pilot 成功基準であって目標達成ではない。
  pilot 継続／pilot 成功／目標達成（depth 4・8 実測 burst が 16.67ms）／
  既定化を分離する。

## 4. spill・コードサイズ・命令キャッシュの評価方法

- spill: `audit_shadow_spill.py` の spill 監査 PASS だけでは採用しない。
  生成コードの ctx アクセス削減と新規 spill を実測で確認する。
- コードサイズ: 生成物のバイト数変化を `generated_equiv_gate.py` の
  count drift 検査で記録し、対象関数ごとに差分を明示する。
- 命令キャッシュ: 生成コードのサイズ増加が命令キャッシュに与える影響は
  step p95／burst の実測で間接評価する（p95 悪化は不合格条件）。

## 5. load 削減との並行関係

- load 削減（`load-reduction-design.md`）は step 削減と独立に進められる。
  model (b) の load 削減は depth 2 の残差解消に寄与する。
- 生成器ローカライズと load 削減は互いの判定を待たず並行して進めてよいが、
  既定化は別途ユーザー判断とする。

## 6. 戻し方・既定化条件・目標達成条件の分離

- 戻し方: 対象集合を空に戻す再生成＋judge（段 0 の空集合不変性で担保）。
  段階追加の各段は対象集合から除外することで切り戻せる。
- 既定化条件: pilot 成功（400〜500µs 削減・p95 悪化なし・depth 4/8 burst
  同方向・再測再現）＋全量再生成での決定論ゲート合格。既定化は別途ユーザー判断。
- 目標達成条件: depth 4・8 の実測 burst が 16.67ms に収まること。
  pilot 成功と目標達成は別物であり、pilot 成功だけでは目標達成と呼ばない。

**実装着手は判断点として報告する**（本設計文書の作成をもって実装に入らない）。
