# stage 2 試験変換 spill 監査結果（判断材料・2026-12-22）

変換はすべてコピー上で実施し、live generated は変更していない。監査は `docs/ai/tmp/audit_shadow_spill.py`（violations=0 が合格）＋ `transform_precheck.py`（括弧バランス・影シンボル照合）＋ `stage2_preconvert_check.ps1`（等価性差分含む）。

## 試験変換結果（fixed2 生成物基準）

| 関数 | exclusive share（judge） | reads | writes | spills | returns | loads | spill 監査 | transform precheck |
|---|---|---:|---:|---:|---:|---:|---|---|
| `sub_001F6290` | 10.8–11.5% | 64 | 40 | 9 | 2 | 11 | PASS（violations=0・blocks=11） | PASS |
| `sub_0021D6F0` | 7.5–9.0% | 532 | 226 | 41 | 11 | 393 | PASS（violations=0・blocks=393） | PASS |

`sub_0021D6F0` の静的形状（live `f2bc5729`・3,631 行・labels 393・direct 41・runtime_calls 88）は変換監査の blocks 数と一致する。`sub_001F6290` は 11 blocks・spills 9 で小規模。
| `sub_00143930`（.104 予備） | 38.7%（dev・予備証拠） | 227 | 140 | 15 | 10 | 31 | PASS（violations=0） | PASS |

- `sub_001F6290` は小関数で spills が少なく、影化の効果が最も確実。`sub_0021D6F0` は reads が多いが spills 41 件で監査 PASS。
- 投入順は `sub_001F6290` → `sub_0021D6F0`（1 関数ずつ・検証チェーン `stage2-conversion-verification.md`）。

## step 改善見積もり（judge step 比較で確定）

| 関数 | exclusive share | step 改善見積もり | 備考 |
|---|---|---|---|
| `sub_001F6290` | 10.8–11.5% | −40〜−120µs（−1.0〜−2.9%） | 小関数・spills 9・効果確実性高 |
| `sub_0021D6F0` | 7.5–9.0% | −40〜−80µs（−1.0〜−1.9%） | reads 532・spills 41 |
| `sub_001F7AD0` | 12.9–14.8% | −40〜−120µs（−1.0〜−2.9%） | 未試験・direct 144 で効果は不確実 |
| `sub_00239440` | 6.8–7.2% | −30〜−80µs（−0.7〜−1.9%） | 未試験 |

上位 4 関数の積み上げでも step −150〜−400µs 程度が見込みで、depth 4 の model (a) 残差 −1,176µs を単独では埋めない（`depth-budget-table.md` 参照）。

## 投入前の確認

- 変換済みコピーで `stage2_preconvert_check.ps1`（spill 監査・transform precheck・等価性差分）を dry-run し PASS を確認済み（ドリフト 0）。
- live コピー後は `smoke_compile_part.ps1 -Part <NNN>` → dev precheck → judge → harness 両モード → 2-seat verify の順。
