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

**load（rollback loadState）の caveat**: ユーザー定義のバーストは「load ＋ depth 再実行 ＋ 新規 frame」で **load を含む**が、rollback loadState は個別未計測。state は **MB 級**（delta entry ~7.06MB・ring N=10 ~0.44GB・一般 rollback 格ゲー 10-50KB の ~100-700倍・approach-native-rethink:16）→ loadState は無視できず、**D=1 の余裕 1.26ms は load で消費され得る** → **D=1 が実際に予算内かは load 実測依存**（確立モデル (D+1)×(step+save) は load を per-frame コストに包含 or 省略・ユーザー観測「depth 1 がやっと」で検証済だが、load 実測で再確認が必要）。**rollback loadState 計測は未実施**（follow-up）。【**訂正 2026-12-19 17:48 照合**: load は**計装済**（`ggpo_session.cpp:1344→1456 _loadTiming`・full/delta chain 両経路）。「未計測」は seat1（rollback 0 event・n=0）による誤読 — **rollback occurred seat では計測される**。**実測値: j2off1 seat2 `load n=1 us=5517`（depth-6・loaded=2 lastSaved=8）= 5.517ms**。n=1 のみ（分布不明・more samples 要）。】

## 訂正（2026-12-19 17:48/17:49 JST ユーザー指摘「GGPO なし/あり 速度差の照合」に基づく算定前提の更新）

**照合記録**: task `2026-12-18-dispatch-optimization-investigation.md`「GGPO なし／あり 速度差の照合＋バースト算定前提の訂正」節（解析＋既存データ・新規 run なし）。**前提訂正（ユーザー 17:49）**: デモはバトル扱い — シングル uncapped のデモ区間（heavy 面 121-200fps=5-8.3ms）をバトル性能として参照可（「実バトル未到達」の旧留保は誤り・perf-investigation item1 注記済）。

本照合により **本 decisions のバースト算定（(D+1)×(step+save)≤16.67ms・step 6.548/save 1.155）の前提 2 点が更新される**:

1. **step 6.548ms は「2seat 同一 PC（guest インスタンス 2 個・CPU/GPU 競合）」の値であり、実対戦（別 PC・各 PC 1 seat・1 instance）の per-PC 値ではない**。
   - step 計測境界はクリーン（`_runtime.step()` のみ・**sync 待ち混入なし**・save/checksum/load 境界外・ggpo_session.cpp:824-828/1510/1140/1276/1456）→ 6.548ms は guest 実行そのもの。
   - だが **2seat 同一 PC は 2 instance 競合**（step 6.548 ÷ シングル全体 3.41ms=1.92≈2倍・概ね整合）。**実対戦（別 PC）の step はこれより低い**（1 instance・競合なし）。
   - ⇒ **本算定の step=6.548ms は 2seat 同一 PC 構成では妥当だが、実対戦には過大（pessimistic）**。実対戦見積りには per-PC（1 instance）step を使うべき（正確値は 1-instance GGPO step 計測基盤要＝現行不可・synctest 二重実行/session peer 必須）。
2. **load（5.517ms・n=1・depth-6）がバースト算定に欠落** — 確立モデル (D+1)×(step+save) は load を包含しない。**load を加えると depth 1 ですら予算超過**（load 5.517 + 2×7.703 = **20.9ms > 16.67ms**）。
   - ⇒ **バースト = load ＋ (D+1)×(step+save) と_LOAD_ を明示包含して再算定すべき**。load は MB 級 state restore で支配的（n=1・more samples 要）。
   - checksum（2.481ms・obs-checksum `PS2X_ONLINE_OBS_CHECKSUM=1`）は**計測 artifact・step 外・本算定は既に除外（save=saveBlend≈saveState）** → 本番（obs OFF）見積りには正しい除外。

**実対戦（別 PC・1 seat/PC）の見込み値（条件明記・推測包含）**:
- **step**: 1 instance・競合なし → 6.548ms（2seat 同一 PC）より**低い**（正確値未計測・1-instance step 基盤要・**推測**）。dirty tracking（step 内・既定 ON・single/online 共通）は含む。
- **save**: ≈1.155ms（saveBlend≈saveState・checksum 除外）— 2seat/1seat 共通（state save は instance 数に依らない）。
- **load**: ≈5.5ms（n=1・depth-6 chain・**dominant**・more samples 要）— MB 級 state restore。
- **checksum**: ~0（obs-checksum OFF 本番）。
- **sync**: network（別 PC・loopback ではない・peer 往復）。
- **バースト** = load(≈5.5) + (D+1)×(step+save) → **load が支配的**で depth 予算を圧迫。step が 1 instance で下がっても load 5.5ms は残る。

**「GGPO なし 3 倍」期待の再解釈**: 293fps は**全体平均（menu/boot 500+/s 膨張・無入力デモ）**でありバトル速度ではない。**バトルレベルではオンライン step 6.548ms（153fps）はシングル heavy 面（121-200fps=5-8.3ms）範囲内** → バトルで 3 倍差ではない。「3 倍」は avg（menu 膨張）vs オンライン step（バトル・2instance・guest実行のみ）の**条件非対称比較**に由来。**差の主来源は 2seat 同一 PC 競合（step）＋ load（5.5ms・バースト律速級）であり、GGPO の guest 実行そのものが 3 倍遅いわけではない**。

**再判断の条件（訂正）**: 上記 1・2 を反映し — (i) **1-instance（別 PC 相当）の per-PC step 計測**（基盤変更要・実装判断）または (ii) **load 分布の more samples**（rollback 増 run・INPUT_LOG 計装済コード変更不要）で step/load を確定した上でバースト算定を見直す。**現行算定（step 6.548・load 除外）は 2seat 同一 PC の conservative な上限試算としてのみ有効**（実対戦には過大・load 過少）。

## SPU2 既定 ON 後の照合値反映（2026-12-20 01:36 JST ユーザー決定・task 2026-12-19-native-first-audit-replan §6.5）

- **決定**: SPU2 RAM save skip を**既定 ON**（A/B PASS・決定論ゲート 3/3・step+save 12.062→11.441ms・-5.2%）。切り戻し `PS2X_SPU2_RAM_SAVE_SKIP=0`。
- **照合値更新（spu2skip A/B・judge exe・2seat 同一 PC・seat1）**: step **7.527ms**（旧照合 6.548 と run 間ばらつきあり・同オーダー）／save **3.914ms**（旧 1.155 は saveBlend 基準・[ggpo:timing] save 基準では 3.9ms が現行）／**step+save = 11.441ms**／load 3.932ms（n=1・旧 5.517 n=1 と同オーダー・分布未確定）。
- **バースト算出（load 包含）**: D=0: 3.932+11.441 = **15.37ms ≤ 16.67 ✓**／D=1: 3.932+2×11.441 = **26.81ms ✗**。**SPU2 単独では D=1 を閉じない**（save 削減 -0.621ms/F は必要条件・不十分）。次対象は候補 #1 `PS2X_GGPO_BASE_INTERVAL`（N=10→60・現行 exe 2 サンプル平均 +0.080ms/F で shortfall 0.12 未達・load variance 大・決定論ゲート PASS・現行スタックでの再検証＋推奨記録後・`reference/perf-candidates-beyond-c1.md` §候補#1）。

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