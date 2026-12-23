# 測定契約 追補（理論モデルと harness 実測の統一・2026-12-23・並行作業）

`measurement-contract.md` の残課題を、ゲート判定直後に使える形で補う。
**実ソース照合済み**: `ps2xRuntime/src/main.cpp` の rollback harness（`PS2X_RB_HARNESS` 分岐）。

## 1. harness burst の計測範囲（訂正）

`measurement-contract.md` の「harness は load を step burst の外で計測しない」は誤り。
実測範囲は `main.cpp:595-613`:

- burst 1 件 = `load`（`rbLoad(f-1)`: full load か delta chain 適用）+ `depth` 回の
  `step()` + `rbSave(f+k)`。
- 32MB rdram hash は計測窓の外（検証用・rollback 作業ではない）。
- したがって burst p50（depth D）≈ `load + D × (step + save)`。

理論モデルとの対応:

| 式 | 意味 | harness burst との関係 |
|---|---|---|
| model (a): `(D+1) × (step + save) ≤ 16,670µs` | load を含めない楽観モデル | burst p50 − load + (step + save) と置き換えて評価する（load を外すための補正） |
| model (b): `load + (D+1) × (step + save) ≤ 16,670µs` | load を含む保守モデル | burst p50 + (step + save) と置き換えて評価する（burst は load + D 回分なので 1 回分を追加） |

判定の統一: **pilot の合格判定は burst p50 の相対比較**（構成 A/B/C 同レシピ）。
depth 到達の理論判定は上記の置き換えで `depth-budget-table.md` の step 上限と比較する。
`step + save` の単価は burst p50 から逆算する際は depth 別に分離する:
`step + save ≈ (burst_p50(D) − load_p50) / D`（load_p50 は単独計測値 3,900µs を使用）。

## 2. p95／burst の判定基準（具体化）

- p50: 主要判定。400〜500µs 削減または 10% 以上。
- p95: 構成 B/C の p95 が構成 A の p95 を超えれば不合格（同方向の改善でも p95 悪化は不可）。
- burst: depth 1 のみ改善しても合格にしない。depth 4 と depth 8 の burst p50 が
  両方とも改善方向であること。depth 4/8 のうち 1 件でも悪化したら不合格。
- 再測: 1 回の測定で確定しない。同一構成を 2 回測り、同方向の改善が再現すること。

## 3. full save を含む burst と含まない burst の分離

`main.cpp:529-541` の `rbSave`: delta モード（`rbDelta=1`）では `f % 32 == 0` の
フレームだけ full save、それ以外は delta save。full モード（`rbDelta=0`）は全フレーム
full save。したがって:

- **delta モード（`rb-harness-114`・`rb-harness-perfc1200-114`）**: burst に full save
  が入るのは anchor フレーム（32 の倍数）を含む depth 区間のみ。burst の p50 は
  delta 支配で、full save 混入 burst は p95 側に現れる。
- **full モード（`rb-harness-full-114`・`Delta 0`）**: 全 burst が full save を含む。
  delta/full の相対比較は full モード同士、または delta モード同士で行う。
- 判定の前提: 構成 A/B/C で `Delta` フラグと `Frames`（1200）を固定し、save 構成が
  変わらないことを確認する。save の内訳（`saveFull`／`saveDelta`）は
  `save-breakdown` の実測を参照する。

## 判定直後の使い方

1. `gate_judgment.py` で exclusive share ゲートを判定する（STOP/MARGINAL/PASS）。
2. ゲート PASS なら pilot 段 0 以降の測定は本追補の §1〜§3 で行う。
3. ゲート STOP/MARGINAL なら `gate-failure-alternatives.md` の代替案を根拠付きで報告する。
