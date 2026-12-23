# exclusive share ゲート不通過時の代替案（2026-12-23・判定前・実装しない）

`gate_judgment.py` の exclusive share ゲート（適格関数上位 2 件の exclusive time 合計）が
STOP（400µs 未満）／MARGINAL（400〜800µs 未満）になった場合の代替案と、採用前に
必要な exclusive 実測値。**ゲート通過時の pilot 対象確定とは独立に、判定後に根拠付きで
報告する材料**。本ファイルは設計記録であり実装指示ではない。

## 前提

- ゲートの意味: 上位 2 件の合計が 400µs 未満なら、削減可能性が 100% でも 400µs
  削減は理論上不可能。800〜1,000µs が 50% 仮定での PASS 帯。
- 適格条件: `dispatch_safe`・blocks ≥ 100・direct call edge ≥ 50・spill 比率 < 10%。
  不適格関数はゲートの対象外（代替案でも適格条件の緩和はしない）。
- 既存の上限実証（`depth-residual-outlook-after-inline-noeffect.md`）: pc-shadow 全体
  −300µs・stage 2 残 −10µs・scheduler delta −15µs・vuInterpreter −115µs（不確実）の
  合計 −325〜−440µs に対し depth 4 モデル (a) 残差は −1,043µs。単関数の常駐化だけでは
  届かない見積もりであり、代替案は「複数関数の合算」か「構造変更」を前提にする。

## 代替案 A: cluster 単位の常駐化

- 内容: 単関数ではなく、direct call で強く結びついた関数群（SCC／call graph の
  密結合クラスタ）を 1 ユニットとして常駐化し、クラスタ内 call で materialize しない。
- 必要な exclusive 実測値:
  - クラスタ内各関数の exclusive time と、クラスタ境界を跨ぐ direct call の
    exclusive time（edge 単位）―― `pc_excl_top` だけでは取れないため、
    `direct_call_edge_us` の実測（edge 単位の sampling）が必要。
  - クラスタ内の合計 exclusive time と、境界 materialize 頻度（呼び出し回数 ×
    境界コスト見積り）。
- 採用条件: クラスタ合計 ≥ 800µs（50% 仮定）かつ境界コストが削減分の 1/3 未満。
  SCC 解析で単一 SCC に収まること（`pilot-scc-analysis.md` の方法）。

## 代替案 B: 対象の拡大（適格関数を 2 件から複数件へ）

- 内容: 上位 2 件の合計が不足する場合、上位 3〜5 件の適格関数を同時に常駐化し、
  合算の削減可能性で判定する。ゲートの「上位 2 件」基準は pilot の最小構成の
  ためのものであり、複数件構成の場合は合算で評価し直す。
- 必要な exclusive 実測値:
  - 上位 5 件までの exclusive time（harness perfc の同一 run から取得可能）。
  - 各関数の spill 比率と max live GPR（`gate_judgment.py` の `--top 10` で取得）。
  - 関数間の direct call 関係（クラスタ化の要否判定）。
- 採用条件: 合算 ≥ 800µs（50% 仮定）かつ各関数の spill 比率 < 10%。
  合算でも 800µs 未満なら案 C へ。

## 代替案 C: 生成器の全面移行（常駐化を既定に）

- 内容: 対象関数集合の仕組み（段 0）を経て、生成器の既定発行を常駐化に切替える。
  段 0 の空集合不変性が前提（`generator-pilot-stage0-pseudo-diff.md`）。
- 必要な exclusive 実測値:
  - 全関数の exclusive time 分布（上位 10 件で全体の何 % を占めるか）。
  - 常駐化の spill 影響（全関数 trial 変換の spill 比率分布）。
  - 決定論ゲート（harness delta/full・2-seat verify）の全量再生成での一致。
- 採用条件: pilot（単関数／複数件）で step p50 改善 ≥ 400µs または ≥ 10% が
  1 回でも実測されたこと、かつ p95／burst が悪化しないこと。pilot で改善が
  < 100µs の場合は全面移行しない（`generator-level-pilot-verdict-branch.md` の停止条件）。

## 判定不能の場合

- `pc_excl_top` が harness run.log に出ない／`samples_battle` が 0 の場合は
  ゲート判定ではなく計測器の欠陥として扱い、次工程は「ダンプ経路の修正」。
  2026-12-23 時点で harness 経路は `dumpPerfPcTime()` 未呼び出しが原因で
  nested `3cca0f8` で修正済み（既定 OFF）。judge 後に Frames 1200 perfc で
  ダンプが出ることを確認してから判定する。
