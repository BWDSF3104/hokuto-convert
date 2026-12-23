# battle 経路の再選定調査（2026-12-23・新主線 2・ゲート判定不能の原因究明）

長窓再測（target 20,000）でも `samples_battle=20`・候補 2 件 0 件だったため、原因をサンプリング機構／窓定義／取得方法の切り分けと、観測 PC の所属関数特定・再選定可能性の評価を行った。

## 1. samples_battle=20 固定の原因: 取得方法（サンプリング経路の欠落）

- サンプリングには上限はない。`dispatchGuestBranch`（`ps2_runtime.cpp:1951`）と direct call（`control_flow_emitter.cpp:276`）が `++idx % 61 == 0` で 1-of-61 サンプリングするだけであり、窓長に対する上限・打ち切りはない。
- しかし `samples_total` が短窓（target 8,500）でも長窓（target 20,000）でも **57,479／57,478 と同一**（seat 1／2 とも）。11,500 フレーム増えてもサンプル数が 1 件も増えていない。これはサンプリング対象イベント（`dispatchGuestBranch`／`emitDirectFunctionCallIfAvailable`）が battle entry 以降ほぼ発生しないことを示す。
- 原因: ゲスト関数は scheduler の `function(m_rdram, &context, &m_runtime)`（`EeScheduler.cpp:1663`）からも直接呼ばれ、この経路にはサンプリングが一切ない。関数内部の分岐は native `goto label_*` で、サンプリング対象外である。battle 中の実行は scheduler-entered な関数 1 つ＋内部 goto のループに吸い込まれ、battle 窓で観測されるのは entry 遷移の数件（19〜20 件）のみである。
- 結論: **窓定義でも上限でもなく、取得方法の問題**。この計測系では scheduler-entered 関数の exclusive time を測れない。窓を伸ばしても改善しない。

## 2. 観測 PC の所属関数

`docs/ai/tmp/pc_to_function.py` で生成コードの Address 範囲から特定した（`hot-cluster-remeasure-result-2026-12-23.md` の観測 PC 一覧）:

| PC | 関数 | blocks | direct calls | reads/writes（trial） | dispatch 安全 |
|---|---|---:|---:|---|---|
| 0x143300 | `sub_001430B0` | 189 | 18 | 281/153 | いいえ（STRICT 外に dispatch） |
| 0x143860 | `sub_00143830` | 15 | 10 | 73/51 | はい |
| 0x143a00 | `sub_00143930` | 31 | 15 | 227/140 | はい |
| 0x143c60 | `sub_00143C40` | 15 | 10 | 84/57 | はい |
| 0x1433a0 系 | `sub_00143D70` | 41 | — | 258/169 | はい |
| 0x103a18 | `sub_00103A18` | 1 | 1 | — | はい |
| 0x10e630 | `sub_0010E630` | 24 | 0 | — | いいえ |
| 0x281610 | `sub_002815C0` | 84 | 1 | — | いいえ |
| 0x270140／0x2701c0 | `sub_00270140`／`sub_002701C0` | 0 | 0 | — | はい |
| 0x23cbb0 | `sub_0023C8A0` | 123 | 57 | — | いいえ（stage 2 採用済み） |

観測されるのは EE kernel glue のチェーン（`0x1430b0 → 0x1433a0 → 0x143830 → 0x143930 → 0x143c40 → 0x143d70`）と小さいスタブのみで、battle のゲームロジック本体はこの計測系では見えていない。callee 群（`sub_001B1C50` blocks 13・`sub_001B2550` blocks 6・`sub_00147660` blocks 4 等）も小さい。

## 3. 再選定の結果: 適格候補なし（pilot はゲート前提未達で停止）

- pilot 判定基準（blocks ≥ 100・direct call ≥ 50 件・spill 比率 < 10%・dispatch 安全・exclusive share 上位圏）は、観測可能な battle 経路の関数群では **1 件も満たさない**。`sub_001430B0`（blocks 189）は dispatch 安全を満たさず reads も 281 と小さい。
- 既存の stage 2 候補群（`sub_0023C8A0` 等）の share は §6.134 世代の同種計測系由来であり、この欠落を抱えたままの数値であるため再選定の根拠にできない。
- したがって **pilot 対象は再選定できず、exclusive share ゲート（合計 400µs 未満で停止・50% 仮定で 800〜1,000µs）は判定不能のまま**。静的ランキング（scalar アクセス数）の候補 2 件は battle 実行経路外の可能性が高く、ゲートの前提条件（実測 exclusive share）も満たさないため、静的 proxy で判定して pilot に進むことはしない。

## 4. 代替案（推奨順）

1. **計測器の修正を先に実装する（推奨）**: `EeScheduler::run()` の関数エントリ（`EeScheduler.cpp:1663`）にも同じ 1-of-61 サンプリング＋exclusive 計算を入れる env ゲート付き probe を追加する。judge → 長窓再測で全関数の exclusive share が測れるようになり、ゲート判定が可能になる。probe のみで生成コードは不変。
2. cluster 単位の shadow: `0x14xxxx` チェーン＋直下 callee 群を 1 つの cluster として影化する案。ただし各関数は小さいため累積効果は未証明で、ゲートの exclusive 実測なしには判断できない。
3. 対象を広げる: 静的ランキング上位の関数（`sub_0015DB10` 等）への pilot。spill 比率 12.8% で相殺リスクが高く、battle 経路での実行も未確認のため非推奨。

次手は 1（計測器修正）の実装着手可否の判断。
