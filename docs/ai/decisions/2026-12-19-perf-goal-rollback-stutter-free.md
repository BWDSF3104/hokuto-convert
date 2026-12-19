# 性能目標の表現是正 — 目標＝「ロールバック実行してもカクつかない速度」（ユーザー決定 2026-12-17 指摘・2026-12-19 再確認）

**Date**: 2026-12-19　**Status**: ユーザー決定確定（現行の目的・評価基準の正典）

## 決定（現行の目的表現）

**目標は「ロールバック実行してもカクつかない速度まで改善する」こと。** 「ノートPC級60fps維持」は**古い目的表現**であり、**定常60fps維持は必要条件・参考換算に過ぎず十分条件ではない**（superseded）。

## 評価基準（現行・正典）

online step/save の ms/frame に加え、以下を評価基準とする：

1. **ロールバック再実行バーストが 16.67ms 予算に収まるか** — バースト＝**load ＋ depth 分の再実行 ＋ 新規 frame**。確立済モデル（`reference/approach-native-rethink-design.md:17`・ユーザー観測「depth 1 がやっと予算内・depth 3〜7 でカクつく」と一致）: **(D+1)×(step+save) ≤ 16.67ms**。
2. **depth 分布**（ロールバック深度の観測分布）。
3. **p95/p99・予算超過率**（per-frame サンプル前提・現行判定armでは未取得＝別run案待ち）。

**定常60fps維持（step+save ≤ ~8.3ms 等）は必要条件・参考換算**（バースト予算 16.67ms = 60fps 名目の換算）。十分条件ではない — 定常60fpsでもロールバック深度 2〜6 でバーストが予算超過 → カクつく（後述の実測）。

## 現行実測での算出（judge2 exe・OFF arm＝既定・candidate B 非既定・battle 窓 W=16496）

**実測値（[ggpo:timing]/save-prof shutdown aggregate・min/avg/max・battle 窓）**:
- step（OFF arm 平均）: OFF'1 6.406/6.439・OFF'2 6.686/6.662 → **平均 6.548 ms/frame**。
- save（saveBlend・OFF arm 平均）: OFF'1 1.135/1.137・OFF'2 1.175/1.173 → **平均 1.155 ms/frame**。
- **step+save = 7.703 ms/frame**。

**バースト算出（(D+1)×(step+save) ≤ 16.67ms）**:
- **D=1: 2×7.703 = 15.41ms ≤ 16.67 ✓（余裕 1.26ms・7.6% headroom・ぎり）**。
- **D=2: 3×7.703 = 23.11ms > 16.67 ✗（超過 6.44ms・1.39倍）**。
- ⇒ **予算内最大 depth = 1**（D=1 ぎり・D=2 超過）。
- **save=0 でも D≤1.54→D=1**（(D+1)×6.548 ≤16.67）→ **step 側が硬い律速**（approach-native-rethink:18 と整合）。

**depth 別・予算内ための必要 step（save 1.155 前提）**: D=1: step≤7.19（現行 6.55 ✓）／D=2: step≤4.41（**-33%**）／D=3: step≤3.01（**-54%**）／D=6: step≤1.23（**-81%**）。

**観測 depth 分布（4arm ロールバック event・小サンプル n=4）**: depth 2 ×1（ON'2 s2）・depth 6 ×3（OFF'1 s2・ON'2 s2・OFF'2 s1）。
- **depth 2: 23.11ms（1.39倍・カクつく）／depth 6: 7×7.703=53.92ms（3.24倍・大幅カクつく）**。
- ⇒ **観測 depth（2〜6・主として 6）はすべて予算超過 → ロールバックはカクつく**（目標「ロールバックしてもカクつかない」は**観測 depth で未達**）。observed depth 6 でカクつかなくするには step ≤1.23ms（-81%）必要 — 現状到達不能。

**p95/p99・予算超過率**: **算出不可** — per-frame サンプル不存在（判定armは PHASE_TIMING OFF・min/avg/max shutdown aggregate のみ）。percentile 別run案（案A バッファ化 judge3／案B 集約モード）待ち。depth 分布は観測 {2,6}（n=4・小サンプル）。予算超過率（観測 depth 基準）= **100%**（観測全ロールバック depth 2〜6 が予算超過）。

**条件（明記）**: judge2 exe（release_ltcg）／OFF arm（既定・candidate B 非既定）／**battle 窓 W=16496**（frame 0..16495・全体run値ではない）／shutdown aggregate（min/avg/max・per-frame でない）／step/save は [ggpo:timing]・save-prof／**ロールバック loadState は個別未計測**（[ggpo:timing] load n=0..2）。

**load（rollback loadState）の caveat**: ユーザー定義のバーストは「load ＋ depth 再実行 ＋ 新規 frame」で **load を含む**が、rollback loadState は個別未計測。state は **MB 級**（delta entry ~7.06MB・ring N=10 ~0.44GB・一般 rollback 格ゲー 10-50KB の ~100-700倍・approach-native-rethink:16）→ loadState は無視できず、**D=1 の余裕 1.26ms は load で消費され得る** → **D=1 が実際に予算内かは load 実測依存**（確立モデル (D+1)×(step+save) は load を per-frame コストに包含 or 省略・ユーザー観測「depth 1 がやっと」で検証済だが、load 実測で再確認が必要）。**rollback loadState 計測は未実施**（follow-up）。

## 候補① bookkeeping 静的解析（20261219-173623）の本評価基準での評価

**結論: 本評価基準（ロールバックカクつかない）では意味なし（benefit ない）**:
- 候補①（submitDmaSend bookkeeping 削減・host 側 0.685ms/frame 上限・現実的除去可能は ~µs オーダー）は bookkeeping ⊂ submit ⊂ **step** に属し、step を削減する。
- **現実的除去量（host infra ~µs オーダー・静的見積り）は step 6.548ms に対して無視できる** → step 変化ほぼなし → **fitting depth は D=1 のまま不変**・観測 depth（2〜6）のカクつきに寄与しない。
- **.bookkeeping 上限 0.685ms を全除去しても**（現実的でないが上限試算）: step 6.548→5.863・step+save 7.018 → D=1: 14.04ms（ぎり）／D=2: 21.05ms（**依然 ✗**）→ **fitting depth 不変（D=1）**。
- 観測 depth 6 でカクつかなくするには step ≤1.23ms（-81%）必要 — bookkeeping（host 側 ~µs・上限 0.685）では到底不足。**律速は step（guest 実行 6.548ms）**であり、bookkeeping の host 側除去分はその一部にすぎない（大半は guest 観測可能/必須・dispatchIrq guest ハンダ）。
- ⇒ **候補①は本評価基準では意味なし**。実装は未承認のまま（従来どおり非推奨・本基準でも benefit 不在で非推奨確認）。**【クローズ: ユーザー決定 2026-12-19 17:41 JST — GS/DMA 削減は追わない・候補①bookkeeping 閉じる・per-operation profiling 開始しない（`2026-12-19-gs-dma-reduction-not-pursued.md`・判断待ちから除外）】**

## 正典整合（現行基準が分かる形・過去経緯は書き換えない）

- **本 decisions エントリ＝現行の目的・評価基準の正典**（Single source of truth）。
- **整合済（現行基準記述）**: `reference/semantic-evidence-probe-runbook.md` §2.0a 評価基準（「ノートPC級 60fps 維持」→ 本基準参照・ロールバックバースト基準追加）／進行中 task `2026-12-18-dispatch-optimization-investigation.md`（是正＋評価基準＋算出＋候補①評価を記録）。
- **過去経緯記録は書き換えない（現行基準は本エントリ＋task が権威）**: `reference/approach-native-rethink-design.md:19`「ノートPC級目標（既往）」（既に「既往」マーク・burst モデル :17 は現行評価モデルとして有効）／`tasks/2026-12-15-perf-investigation.md:103`「実質目標（ユーザー確定 2026-12-15）」（当該 task の履歴記録）／`reference/ggpo-battle-integration-design.md` §1 goal#5・§9.2「60fps 達成可」（旧 step 2.9ms ベースの設計記録・§0 21行目「60fps は条件ではない」は整合済）／`tasks/2026-12-09-ggpo-online-stage.md:13/1758/3796`（:1758 は本基準に接近済「60fps pacing 下で frame budget 16.67ms 内に収まり peer wait・ロールバック込みでカクつかないか」）／`reference/ac-style-perf-candidates-investigation.md:131`（調査記録・「未確認」マーク済）／`reference/nat-external-test-prep.md:42`（テスト準備前提）／`tasks/2026-12-09-launcher-ggpo-mode.md:12`（task 記録）。
- **AGENTS.md / backlog / current-task.tsv / todo**: 古い目的表現（「60fps維持」「ノートPC級」を現行基準として）の記述なし（grep 確認済・AGENTS.md は「低 FPS 制約」「FPS 線は決着済み（歴史的方針）」のみで目的表現なし）→ 変更不要。current-task.tsv は task_manager 経由で現行基準を反映。

## 再判断の条件（記録）

- step/save の削減（guest 実行律速の解消・semantic state 抽出等）で step+save ≤ 16.67/(D+1) を満たす depth D が実現した場合、または rollback loadState 実測で load が無視できることが確認された場合に評価基準の見直しを行う。
- percentile 別run案（案A/案B）実施で p95/p99・予算超過率が算出可能になる。