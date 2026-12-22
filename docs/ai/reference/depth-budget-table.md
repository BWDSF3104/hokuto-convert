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

## 差し替え待ち

- unify fixed judge の step p50/p95・harness burst が出たら上表の現行値を差し替え、depth 4／7 の削減量を再算定する。
- stage 2 変換後の step 実測も同様に差し替える。目標水準は下げない。
