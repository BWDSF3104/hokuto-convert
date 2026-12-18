# dispatch 最適化調査（性能主線・online step 支配項 5.095ms/F の削減）

**Status**: 進行中
**Date**: 2026-12-18
**Next Action**: 一次分解完了（周波数ベース・hot 小ユーティリティ同定・candidate 方向提示）。次工程: per-PC timing 計装で時間分解を精确化（build 判断要・heavy なら明示指示）→削減候補の効果推定。オンライン最優先・single-only 案は保留候補。実装は env ゲート既定 OFF＋決定論ゲート＋ソース管理条件。

## 意図 / 背景

ユーザー決定 2026-12-18（decision `2026-12-18-probe-verdict-dispatch-mainline`）に従い、性能 probe の支配項である **dispatch（5.095 ms/F・step 6.485 の 79%）** の内訳を分解し、削減候補を効果推定・リスク・決定論影響とともに提示する。オンライン時パフォーマンスが最優先（シングルにしか効果のない案は主候補にせず保留候補へ）。調査・測定・検証は自律進行、実装の既定化・方針・優先順位の変更はユーザー判断。候補実装は env ゲート既定 OFF＋決定論ゲート＋ソース管理条件、heavy build は明示指示。

probe の実測（task 2026-12-17-post-c1-step-prof-probe・seat 平均 ms/frame）: step 6.485／dispatch 5.095／idle 0.230／transfer+GS 0.709／iopFlush 0.369／RPC 0.019。phase 合計 6.422 は実測 step と残差 −0.063 で整合（分解完備）。

## 調査結果 / 変更内容

### 一次分解（2026-12-18・周波数ベース・read-only）

**dispatch の構造**: perf_phase dispatch（`EeScheduler.cpp:1645-1703`・1/61 サンプリング）は EeScheduler executor の guest 関数ディスパッチ（`function(rdram, ctx, runtime)` 呼出）を計測。whole-run cumulative（battle reset 無し）→ whole-run frames（22000）で除算。seat1: dispatch 総額 ≈107.4s ÷ 22000 = 4.88 ms/F、seat2 5.31、平均 5.095。scheduler invocations ≈98/frame・invocation あたり ≈49.7 us。

**guest ブランチ事件**: `dispatchGuestBranch`（`ps2_runtime.cpp:1926`・全 guest ブランチの chokepoint・gDispatchCalls＋per-block histogram）は battle 窓 141.5M 回 ≈8550 event/frame。scheduler invocation（2.16M）に対して invocation あたり ≈87 guest ブランチ。

**hot 対象（disp_top＝gDispatchCalls ベース・battle 窓シェア・seat1）**: semantic-state-mapping Step 3 の静的解析と整合。
- 0x2920a0＝sub_002920A0 **13.1%** — 順序付け／選択ユーティリティ（float 主比較＋int 副比較→−1/0/1・per-frame 並べ替え／優先選択・推測）
- 0x292d10＝sub_00292D10 **8.0%** — バンプポインタ／スタック push ユーティリティ（16byte slot 積・小関数・推測）
- 0x293d10＝sub_00293D10 **6.6%** — float 座標→14bit 固定小数点変換（clamp 0..16383・位置系状態の有力候補・推測）
- 0x25bc20＝sub_0025BC20 **2.9%** — 単一 global getter stub（`jr $ra`＋delay slot lw）
- 0x297c60＝sub_00297C60 **2.5%** — stride 0x20 float 配列スキャン（負値 count／閾比較・per-object record スキャン・推測）
- 0x290f30＝sub_00290F30 **2.5%** — stride 0x40・uint16@+0 テーブル accessor（index<3000・技／フレーム／ステータス列の有力候補・推測）
- 上位 3 件 ≈27.7%・上位 10 件 ≈44%・**分布は分散**（単一 hotspot ではない）。

**解釈**: hot 対象はすべて小ユーティリティ（比較・push・変換・getter・accessor・スキャン）で、フレームあたり数百〜千余回の頻出呼出。dispatch cost は関数本体の重さではなく **呼出の集積＋branch/call 機構** に支配される可能性が高い（推測・per-PC timing 未計測のため未確定）。

### 削減候補（方向提示・効果推定は per-PC timing 待ち）

| 候補 | 内容 | 効果推定 | リスク | 決定論影響 | online 適否 |
|---|---|---|---|---|---|
| **A. per-PC timing 計装**（次工程・削減ではなく測定） | dispatch 経路に per-target 時間計装（env ゲート・sampling）追加 | 時間分解を精确化→的を絞った削減が可能に | 低（env ゲート・read-only・overhead は計装自体） | なし（観測のみ） | 両モード共通 |
| **B. dispatch/call 機構のオーバーヘッド削減** | dispatchGuestBranch＋EeScheduler invocation の per-call 機構（分岐解決・context・event）軽量化 | invocation あたり 49.7us の機構分占比次第（未計測・小〜中と推測） | 中（hot path・scheduling 影響可能性） | 要検証（nonimpedance ゲート） | 両モード共通 |
| **C. hot ユーティリティの codegen/native 化** | sub_002920A0 等上位関数の再コンパイル出力最適化 or native 置換 | 上位 3 件 27.7% 上限・native 化の速度差次第 | 高（game ロジック・codegen 変更） | 要検証（state hash・rollback test） | 両モード共通（battle ユーティリティ） |
| **D. 呼出頻度削減**（algorithmic） | guest 側の呼出回数を減らす（batch 化・キャッシュ） | game ロジック変更になるため限定的 | Very high（game 挙動変更） | 要検証（状態進化の変更） | 両モード共通だが実装困難 |

**主候補**: A（測定・次工程）→ B/C（A の結果で選定）。**D は保留**（game ロジック変更・決定論リスク過大）。**single-only の案は無し**（dispatch は guest 実行でオンライン／シングル共通）。

### 限界と次工程

- **限界**: 現計装は周波数ベース（disp_top＝count・時間なし）。per-PC の時間分解は未計測のため、候補の効果推定は上位シェアによる概算的上限のみ。invocation 49.7us の内訳（関数本体 vs 機構）も未分割。
- **次工程（build 判断要）**: per-PC timing 計装（候補 A）。dispatch 経路の変更＋build が必要。Release LTCG build は heavy の可能性があるため **投入前に明示指示を仰ぐ**（dev build は性能比較禁止・相対 hotspot 同定には dev 可否も判断材料）。
- **検証条件**: 候補実装は env ゲート既定 OFF・決定論ゲート（state hash ON==OFF・rollback test）・ソース管理条件（パッチ追跡・差分・commit+push 同時）を通す。

### 完了件数／総数（本ターン）

- 決定 3 件: **3/3 記録**（decision `2026-12-18-probe-verdict-dispatch-mainline`）。
- 性能 probe 解析: **完了**（ON/OFF run・glue・judge・判定 FAIL/RE-RUN・handling 決定）。
- dispatch 一次分解: **完了**（周波数ベース・hot 関数同定・候補 4 方向提示）。
- dispatch 時間分解（per-PC timing）: **未完了**（build 判断待ち・次工程）。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
