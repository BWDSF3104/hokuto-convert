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

## 次点候補の試験変換結果整理（2026-12-23 深夜・すべて staging コピー上・live 未変更）

投入順は spill 少ない順。いずれも `stage2_preconvert_check.ps1`（spill 監査・transform precheck・等価性ゲート）全 PASS・drift 0。

| 投入順 | 関数 | part | reads | writes | direct | spills | blocks | spill 監査 | 等価性 drift |
|---:|---|---|---:|---:|---:|---:|---:|---|---:|
| 1 | `sub_0028DAA0_0x28daa0` | 014 | 616 | 240 | 0 | 0 | 43 | PASS（violations=0・spill markers=15） | 0 |
| 2 | `sub_0023C8A0_0x23c8a0` | 010 | 469 | 248 | 57 | 57 | 124 | PASS（violations=0・spill markers=70） | 0 |
| 3 | `sub_00239440_0x239440` | 010 | 1292 | 751 | 144 | 144 | 242 | PASS（violations=0・spill markers=183） | 0 |
| 4 | `sub_001F7AD0_0x1f7ad0` | 008 | 1097 | 744 | 144 | 144 | 221 | PASS（violations=0・spill markers=252） | 0 |

各投入の固定順序: live 適用（1 件のみ）→ `smoke_compile_part.ps1 -Part <NNN>` → dev precheck → force-rebuild（part014/part010/part008 profile・stale object 削除）→ judge（manifest 確認）→ harness delta/full → 2-seat verify（battle 成立・決定論・step 比較）。step 悪化時は 1 件取り消しして記録する。force-rebuild profile: part014・part010 は 2026-12-23 追加済み（`relay-profiles.json`・`.114` push 待ち）、part008 は既存。

予備候補（preconvert PASS・効果は微小のため上位 4 件の後）: `sub_001E3480_0x1e3480`（part_007・reads 29・spills 4）・`sub_002920A0_0x2920a0`（part_014・reads 17・spills 0）。exclusive share は高いが関数本体が小さいため影化の絶対利得は数 µs 見込み。投入は step 残差が残る場合のみ。

## `sub_0028DAA0` 試験変換（2026-12-23 深夜・preconvert PASS）

- part_014・direct 0・labels 43・reads 616・writes 240・spills 0・returns 15・loads 43。
- `stage2_preconvert_check.ps1` 全 PASS: spill 監査 violations=0・transform precheck PASS・等価性 drift 0。
- 投入順: iop delta judge/harness 完了後に live 適用 → smoke_compile → dev precheck → force-rebuild-part014 → judge → harness 両モード → verify。

## `sub_001F6290` の投入結果（2026-12-22・結論保留）

- 変換版 judge（generated `fc813652…`）は harness 両モード PASS・決定論 mismatch=0・battle 成立だったが、2-seat verify の step p50 が 10,340/10,354µs とベースライン（4,183/4,184µs）から 2.5 倍の回帰に見えた。
- しかし復旧 judge（`stage2_1f6290_revert_judge`〜3）は stale object を再利用して relink されておらず（exe タイムスタンプが変換版のまま）、復旧 verify でも step 10,327µs のままだった。原因は stale object であり、変換そのものの step 効果は未確定。
- 対処: `force-rebuild-part008-114` profile で stale object を削除してから judge（`stage2_1f6290_revert_judge4`）を投入し、step が 4,183µs 前後に復旧することを確認する。その後、変換を再適用し force-rebuild 付きで step を再測定してから採用／棄却を決める。
