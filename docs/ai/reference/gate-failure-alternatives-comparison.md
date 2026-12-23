# ゲート不通過代替案の比較分析（2026-12-23・並行作業・実装しない）

ゲート STOP（適格合計 97.1µs/frame・task §6.184）を受け、3 案を実測値で比較する。
対象データ: `harness_perfc1200_114` の `pc_excl_top`（top 48 PCs・34 関数）から
`tools/analysis/gate_judgment.py` で生成した照合表
（`docs/ai/tmp/hot_cluster_crosscheck_filled.csv`）。
depth 4 残差は正典モデル (a) `(D+1) × (step + save) ≤ 16,670µs` で **−1,043µs**
（step 上限 3,140µs・現行 4,183µs）。model (b)（load 包含）では −1,823µs。
harness burst は `load + D × (step + save)` を計測するため、モデルとの接続は
`(step + save)` 1 回分の差を明示する。400〜500µs 削減は pilot 成功基準であって
目標達成ではない（目標達成は depth 4・8 の実測 burst が 16.67ms に収まること）。
Net Benefit は `exclusive × 削減可能割合 − materialize 回数 × 単価 − call 回数 × 単価 − spill コスト`。

## 評価順序（cluster 候補・2026-12-23・2 回目のレビュー反映）

SCC 抽出 → edge 動的 call 回数 → exclusive → materialize 回数推定 → Net Benefit。
単関数のゲートは STOP を維持し、cluster 調査と上位 5 件調査は進める。全面移行は禁止。

## 1. cluster 単位（kernel glue 系）

対象: `sub_001234D0`（376.0µs）・`sub_00122F10`（327.2µs）・`sub_0012DB10`（200.5µs）・
`sub_00297D80`（110.0µs）・`sub_00296820`（104.1µs）。

| 項目 | 値 |
|---|---|
| exclusive 合計 | **1,117.8µs/frame** |
| 境界数（direct call edge 合計） | 19+22+8+9+6 = **64 件** |
| クラスタ内 edge | 4 件のみ（`sub_001234D0` → `sub_00122F10` 等） |
| クラスタ外 edge | **60 件**（各関数の大半がクラスタ外を呼ぶ） |
| spill 比率 | 40.4%／28.2%／3.25%／8.82%／0.56% |
| blocks | 23／24／18／12／56（いずれも 100 未満） |

Net Benefit 見積もり（50% 仮定・gross）: 1,117.8 × 0.5 = **558.9µs**。
materialize コスト: 入口ロード＋戻り全 spill は関数あたり数十〜数百 ns のオーダーで、
呼び出し頻度（サンプリング 47〜77 回／1,200 フレーム ≒ 2.4〜3.8 回/frame）では
数 µs/frame に収まる。**コストの主因は materialize ではなく小関数化の回帰リスク**。
実測の先例 `sub_001F6290`（blocks 11・小関数）は影化で step が 4,183→10,340µs
（+6,157µs）に悪化した。本クラスタも blocks 12〜56 の小関数群であり、同型の
回帰が起きれば depth 4 残差 −1,043µs は悪化する方向に動く。

**見通し**: gross 558.9µs < 残差 1,043µs。**depth 4 残差を埋められない**（単独では）。
クラスタ内連結で境界を減らしてもクラスタ外 edge 60 件の materialize は残る。

## 2. 対象拡大（適格条件の緩和）

`docs/ai/tmp/relaxation_analysis.py` で照合表（34 関数）から算出。

| 条件 | 候補数 | 上位 2 件合計 (µs/frame) |
|---|---:|---:|
| 厳格（現行 4 条件） | 2 | 97.1 |
| blocks ≥ 10 に緩和 | 2 | 97.1 |
| edges ≥ 10 に緩和 | 2 | 97.1 |
| spill < 25% に緩和 | 4 | 164.4 |
| blocks ≥ 10 ＋ edges ≥ 10 | 8 | 255.8 |
| blocks ≥ 10 ＋ edges ≥ 10 ＋ spill < 25% | 10 | 255.8 |
| dispatch_safe を落とす | 2 | 97.1 |
| 条件なし（全 34 関数） | 34 | 703.2 |

条件ごとの寄与: blocks／edges の緩和は候補数を増やすが上位 2 件の合計は
255.8µs にしか上がらない（上位は `sub_0026A350` 161.9µs）。spill 緩和は
`sub_00286290`／`sub_00281D10` を加えるが合計 164.4µs。**どの緩和でも
400µs 未満**。条件なしでも上位 2 件 703.2µs（50% 仮定で 351.6µs）。
上位 5 件合計は 1,175µs・上位 10 件合計は 1,635µs だが、50% 仮定では
588µs／818µs でいずれも残差 1,043µs に届かない。

**見通し**: 対象拡大は **depth 4 残差を埋められない**。緩和は適格条件の
根拠（小関数は回帰する実測・spill 相殺）を壊すため、緩和してでも pilot する
根拠はない。

## 3. 全面移行（生成器全体のローカル正本化）

- 変更範囲: `ps2xRecomp` の Translator／Helper 12 ファイル＋`codegen_helpers.h`
  集約＋`function_emitter.cpp`（2 パス化）＋`control_flow_emitter.cpp`（境界
  materialize）＋`code_generator`／`ps2_recompiler`（段 0 の対象集合仕組み）。
  段 0 の疑似 diff は実ソース照合済み（`generator-pilot-stage0-pseudo-diff.md`）。
- judge 枠: 最小 4 回（段 0 差分確認・段 2・段 3・再測）・C 構成まで 6 回
  （`generator-pilot-workplan.md`）。各 judge は増分 ~40 分・強制再コンパイル ~74 分。
- リスク: 常駐化の spill 影響が全関数に及ぶ（小関数の回帰が全体に広がる）、
  決定論ゲート（harness delta/full・2-seat verify）の全量再生成での一致が
  必須、段 1 の発行ヘルパー集約が要否の判断点。
- 戻し方: 対象集合を空に戻す再生成＋judge（+1 回）。段 0 の空集合不変性
  （差分 0・連続 2 回再現）で担保する。

**見通し**: 全面移行でも、exclusive 上位 10 件の合計 1,635µs の 50% は
818µs で残差 1,043µs に届かない。**単独では depth 4 残差を埋められない**。
pilot で 400〜500µs の改善が実測されること（段 4 の合格条件）が前提であり、
現時点でその根拠はない。

## 結論

3 案はいずれも depth 4 残差 −1,043µs を単独では埋められない。
最も有望なのは案 2 の「上位 5〜10 件の合算」でも 50% 仮定で 588〜818µs であり、
削減可能割合が 50% を超える実測根拠がない限り採用しない。pilot は停止したまま
維持し、次は load 帰属分析（`load-attribution-prep.md`）と depth 2 残差（−361µs）
の小さい目標への集中を優先する。
