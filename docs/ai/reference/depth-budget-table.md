# depth 予算表（現行値・2026-12-22・unify fixed judge 数値待ち）

モデル（§6.81）: (a) `(D+1) × (step + save) ≤ 16,670µs`（load 除外）／(b) `load + (D+1) × (step + save) ≤ 16,670µs`（load 包含）。算出: `python docs/ai/tmp/depth_recalc.py`。

## 現行値

| 項目 | 値 | 出典 |
|------|----|------|
| step p50 | 4,020µs（4,028/4,019） | stage 1 judge・`stage1_verify`（2026-12-22） |
| save | 320µs（delta 223／full 3,327・加重 anchor 32） | §6.114・`PS2X_SAVE_PROFILE` |
| load p50 | 4,800µs（4,766/4,843） | rollback probe（depth 1–8） |

## depth 到達に必要な step 上限（µs・save 320／load 4,800）

| D | model (a) step ≤ | model (b) step ≤ | 現行 step 4,020 からの削減量 (a) | 削減量 (b) |
|---:|---:|---:|---:|---:|
| 1 | 8,015 | 5,615 | —（現行で収まる） | — |
| 2 | 5,237 | 3,637 | — | −383 |
| 3 | 3,848 | 2,648 | −172 | −1,372 |
| 4 | 3,014 | 2,054 | −1,006 | −1,966 |
| 5 | 2,458 | 1,658 | −1,562 | −2,362 |
| 6 | 2,061 | 1,376 | −1,959 | −2,644 |
| 7 | 1,764 | 1,164 | −2,256 | −2,856 |
| 8 | 1,532 | 999 | −2,488 | −3,021 |

- depth 1–3 は model (a) で現行収まる（model (b) では depth 2 から load 削減が必要）。
- 支配項は step ~4.0ms と load ~4.8ms。save は checksum 除外で支配的でなくなった。
- page-diff の load 削減（~500µs 期待・未証明）は model (b) のみ効く。depth 7 の model (b) 要件は load 削減と step 削減の両方が要る。

## depth 1/2/4/8 到達表（現行値・step 4,020／save 320／load 4,800）

| D | model (a) 合計µs | (a) 余裕µs | model (b) 合計µs | (b) 余裕µs |
|---:|---:|---:|---:|---:|
| 1 | 8,680 | +7,990 | 13,480 | +3,190 |
| 2 | 13,020 | +3,650 | 17,820 | −1,150 |
| 4 | 21,700 | −5,030 | 26,500 | −9,830 |
| 8 | 39,060 | −22,390 | 43,860 | −27,190 |

- model (a) では depth 1–2 が現行で到達、depth 4 から不足。model (b)（load 包含）では depth 1 のみ到達。
- 余裕は `16,670 − 合計`。負値が削減必要量（step 削減換算は上表の step 上限を参照）。

## depth 1/2/4/8 到達表（fixed2 検証値・step 4,183／save 327 実測／load 3,900 Off 実測）

| D | step p50 | save | load p50 | model (a) 合計µs | (a) 余裕µs | model (b) 合計µs | (b) 余裕µs |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 4,183 | 327 | 3,900 | 9,020 | +7,650 | 12,920 | +3,750 |
| 2 | 4,183 | 327 | 3,900 | 13,530 | +3,140 | 17,430 | −760 |
| 4 | 4,183 | 327 | 3,900 | 22,550 | −5,880 | 26,450 | −9,780 |
| 8 | 4,183 | 327 | 3,900 | 40,590 | −23,920 | 44,490 | −27,820 |

- step は `unify-fixed-verify-114`（p50 4,183・p95 4,837）。load は page-diff 再測 Off（`unify_fixed2_pagediff_off3`・p50 3,923/3,894）の実測値。On の load が判明したら model (b) を再算定する。

## depth 4／7 までの残差（fixed2 step 4,183・save 320・load 4,800 仮置き）

| 目標 | model (a) step 上限 | 残差削減量 | model (b) step 上限 | 残差削減量 |
|---:|---:|---:|---:|---:|
| depth 4 | 3,014µs | −1,169µs | 2,054µs | −2,129µs |
| depth 7 | 1,764µs | −2,419µs | 1,164µs | −3,019µs |

- depth 4 の model (a) 達成には step 約 28% 削減、depth 7 の model (b) 達成には step 約 72% 削減が必要。stage 2 変換は step 削減の主経路（1 関数あたり数 %）で、depth 7 は stage 2 単独では届かない見込みのため、load 削減（page-diff）と組み合わせる前提とする。

## depth 4 残差の再算定（現行実測: step 4,183・save 327・load 3,900 Off・2026-12-23 更新）

現行 live は `8f37a60d…`（fixed2 + stage2 `sub_0021D6F0` 変換）。`sub_0021D6F0` は harness 両モード PASS・battle・決定論 PASS だが verify step は menu フレーム支配で inconclusive・harness burst は fixed2 と等価（§6.168）のため、step ベースラインは fixed2 の 4,183µs のまま。load は page-diff 再測 Off の実測 3,900µs（§6.155・On は決定論崩壊で既定 OFF）。

| モデル | 式 | 必要 step 上限 | 残差削減量 |
|---|---|---:|---:|
| (a) load 除外 | 5×(step+save) ≤ 16,670 | 3,007µs | −1,176µs（−28.1%） |
| (b) load 包含 | 3,900 + 5×(step+save) ≤ 16,670 | 2,227µs | −956µs（−22.9%） |
| (b) load −2.7ms 後（旧 page-diff 期待・未実現） | 1,200 + 5×(step+save) ≤ 16,670 | 2,767µs | −416µs |

save 1µs の削減は depth 4 の合計で 5µs 相当（step 1µs と等価）。model (b) の残差は load 実測値の採用により −2,136µs（4,800 仮置き時）から −956µs へ縮小した。残差の主因は step で、stage 2 変換の積み上げ（次点 4 候補とも preconvert PASS・実測待ち）と save 削減（iop delta 投入中・`vuInterpreter` 設計済み）の組み合わせで取りに行く。load 削減は page-diff 不採用後の診断 probe（`PS2X_LOAD_BASE_DIFF_PROBE`）で相違率を実測してから再判定する。

**save の再実測（iop delta ON・§6.171・2026-12-23）**: saveDelta 210.5→96.0µs・remainder 117.0→83.0µs・`iopSubsystem` 53→37.5µs/save・saveFull 3,881.5→3,233µs。加重 save は ≈327→≈194µs（dirty_avg の低下分は run 間変動の可能性があり帰属しない）。save 194µs を使った depth 4 残差は model (a) −1,043µs・model (b) −823µs となる（step 上限 3,140/2,360µs）。iop delta は全ゲート PASS・保持（既定 OFF のまま）。

## 候補ごとの寄与見積もり（depth 4）

| 候補 | 対象指標 | 効果見積もり | depth 4 合計への寄与 | 検証手段 |
|---|---|---|---|---|
| stage 2 変換（`sub_001F6290` 等） | step | 関数別 exclusive 10.8%・影化で数 % | −100〜−300µs（推定） | judge step p50/p95 比較 |
| stage 2 変換（`sub_0021D6F0` 等） | step | exclusive 9.0% | −100〜−200µs（推定） | judge step p50/p95 比較 |
| page-diff base（`PS2X_PAGE_DIFF_BASE`） | load＋saveFull | load −~2.7ms 期待（未証明）／full −~2.9ms | load 側のみ効く（model b） | page-diff 再測 |
| `iopSubsystem` delta 化 | save | delta −20〜−40µs | −100〜−200µs | `save-breakdown-114` 同レシピ比較 |
| `vuInterpreter` dirty ゲート | save | −10〜−23µs | −50〜−115µs | `save-breakdown-114` 同レシピ比較 |

depth 4 の model (a) 残差 −1,176µs は stage 2 変換を複数関数積み上げた上で save 削減を組み合わせた場合に到達圏。model (b) は page-diff の load 効果が前提条件。

## stage 2 変換の step 改善見積もり（judge exclusive 実測 §6.134・形状 §6.133）

影化は `ctx->gpr[]` のメモリ読み書きをレジスタ影へ置き換える。改善幅は関数内 exclusive のうち GPR アクセス由来の割合に依存し、精密値は judge step 比較で確定する（以下は計画見積もり・±幅つき）。

| 関数 | exclusive share | reads | writes | direct | 影化改善見積もり（step 換算） |
|---|---|---:|---:|---:|---:|
| `sub_001F6290` | 10.8–11.5% | 64 | 40 | 9 | −40〜−120µs（−1.0〜−2.9%） |
| `sub_0021D6F0` | 7.5–9.0% | 552 | 296 | 41 | −40〜−80µs（−1.0〜−1.9%） |
| `sub_001F7AD0` | 12.9–14.8% | 1,063 | 565 | 144 | −40〜−120µs（−1.0〜−2.9%） |
| `sub_00239440` | 6.8–7.2% | 1,258 | 561 | 144 | −30〜−80µs（−0.7〜−1.9%） |

- 上位 4 関数の積み上げでも step −150〜−400µs 程度が見込みで、depth 4 の model (a) 残差 −1,176µs を単独では埋めない。save 削減（−100〜−200µs 寄与）と page-diff の load 効果の組み合わせが前提。
- spill 多発関数（direct 多数）は影化の効果が相殺されやすいため、direct が少ない小関数から着手する（`sub_001F6290`・`sub_0021D6F0` 優先）。
- **実測更新（§6.161）**: `sub_001F6290` の影化は step p50 を 4,183→10,340µs と悪化させたため棄却。ベースラインは fixed2（step 4,183µs）のまま。stage 2 の効果は関数ごとに実測で個別判定し、spill 監査 PASS だけでは採用しない。

## 差し替え待ち

- unify fixed judge の step p50/p95・harness burst が出たら上表の現行値を差し替え、depth 4／7 の削減量を再算定する。
- stage 2 変換後の step 実測も同様に差し替える。目標水準は下げない。
