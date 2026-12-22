# hot cluster GPR shadow 候補順位表（2026-12-23・静的分析のみ・staging 未構築）

`hot-cluster-gpr-shadow-design.md` の候補を静的実測で順位付けしたもの。trial は分析コピー（`docs/ai/tmp/trial_shadow_stats.py`）上で `apply_gpr_shadow.py` + `audit_shadow_spill.py` を実行し、コピーは削除済み。live generated は変更していない。staging 構築は pilot（`sub_00270A50`）判定後の現行 live で行う。

## 順位付け基準

1. scalar アクセス数（`gpr_traffic_analysis.py`・現行 live `c2020f65…`）。
2. spill 比率 = spills / (reads + writes)（`apply_gpr_shadow.py` の trial 統計）。比率が高いと shadow の利得が spill/reload で相殺されやすい。
3. dispatch 安全性（`dispatchGuestBranch` が `STRICT_RETURN_DIAGNOSTICS` 外に出るか）。GPR shadow 自体は dispatch に依存しないが、pc-shadow との合成を将来行う場合は対象外になる。

## 順位表

| 順 | 関数 | part | scalar | reads | writes | spills | spill 比率 | blocks | dispatch 安全 | 監査 |
|---:|---|---|---:|---:|---:|---:|---:|---:|---|---|
| 1（pilot） | `sub_00270A50_0x270a50` | 013 | 10,716 | 6,954 | 3,780 | 661 | 6.2% | 5,285 | いいえ | PASS |
| 2 | `sub_001D64B0_0x1d64b0` | 007 | 3,717 | 2,398 | 1,321 | 70 | 1.9% | 565 | はい | PASS |
| 3 | `sub_00108D58_0x108d58` | 000 | 3,593 | 2,321 | 1,276 | 174 | 4.8% | 359 | はい | PASS |
| 4 | `sub_001DC410_0x1dc410` | 007 | 2,632 | 1,619 | 1,015 | 75 | 2.8% | 342 | はい | PASS |
| 5 | `sub_001AAA70_0x1aaa70` | 005 | 2,716 | 1,661 | 1,065 | 116 | 4.3% | 214 | はい | PASS |
| 6 | `sub_0016EAD0_0x16ead0` | 003 | 6,091 | 3,437 | 2,664 | 469 | 7.7% | 541 | はい | PASS |
| 7 | `sub_00152F30_0x152f30` | 002 | 2,591 | 1,645 | 998 | 127 | 4.8% | 222 | はい | PASS |
| 8 | `sub_00213510_0x213510` | 009 | 2,467 | 1,649 | 962 | 192 | 7.4% | 314 | はい | PASS |
| 9 | `sub_001F8B30_0x1f8b30` | 008 | 3,837 | 2,433 | 1,568 | 367 | 9.2% | 510 | はい | PASS |
| 10 | `sub_0015DB10_0x15db10` | 003 | 29,257 | 16,666 | 12,685 | 2,179 | 7.4% | 2,591 | はい | PASS |
| 11 | `sub_001FAFF0_0x1faff0` | 008 | 9,000 | 5,837 | 3,576 | 768 | 8.2% | 1,140 | はい | PASS |
| — | `sub_00242E80_0x242e80` | 011 | 3,947 | 2,571 | 1,547 | 233 | 5.6% | 1,945 | いいえ | PASS |
| — | `sub_0023D960_0x23d960` | 010 | 2,953 | 1,929 | 1,187 | 213 | 6.8% | 327 | いいえ | PASS |
| — | `sub_001330A0_0x1330a0` | 001 | 2,727 | 1,657 | 1,094 | 177 | 6.4% | 1,157 | いいえ | PASS |
| — | `sub_0011D078_0x11d078` | 000 | 2,706 | 1,828 | 892 | 47 | 1.7% | 221 | いいえ | PASS |
| — | `sub_001176C8_0x1176c8` | 000 | 2,343 | 1,509 | 848 | 100 | 4.3% | 212 | いいえ | PASS |
| — | `sub_002113F0_0x2113f0` | 009 | 2,292 | 1,550 | 880 | 181 | 7.4% | 300 | いいえ | PASS |
| — | `sub_00236B10_0x236b10` | 010 | 2,169 | 1,431 | 858 | 174 | 7.4% | 288 | いいえ | PASS |

「—」は dispatch が `STRICT_RETURN_DIAGNOSTICS` 外にあるため pc-shadow との合成ができない。GPR shadow 単独なら対象だが、順位は dispatch 安全な候補を優先する（合成の選択肢を残す）。

## 順位の根拠

- pilot `sub_00270A50`: scalar 2 位で絶対量が最大級。spill 比率 6.2% は中程度で、監査 PASS。dispatch 不安全でも GPR shadow は対象。
- 2〜5 位: spill 比率が 2〜5% と低く、spill 相殺リスクが小さい。scalar は 2,600〜3,700 と pilot の約 1/3 だが、1 件ごとの回帰リスクが低い。
- 6〜9 位: scalar は高いが spill 比率 7〜9% で相殺リスクが高い。pilot・2〜5 位の実測で GPR shadow の効果が出た場合のみ進める。
- 10 位 `sub_0015DB10`: scalar 最大（29,257）だが spills 2,179 件の絶対量が最大。`sub_001F6290` の回帰事例（spill 監査 PASS なのに step 悪化）と同型のリスクが高いため最後。
- 11 位 `sub_001FAFF0`: pc-shadow staging が既に存在する。GPR shadow との合成（GPR shadow → pc-shadow の順）は `hot-cluster-gpr-shadow-design.md` で規定済みだが、pc-shadow 判定が前提。

## 判定基準と停止条件

- 各件: `build_stage2_staging_from_live.ps1` で現行 live から staging 再構築 → `stage2_preconvert_check.ps1` PASS → 投入（1 part・退避・mtime 更新）→ smoke compile → dev precheck → force-rebuild → judge → harness delta/full → 2-seat verify。
- 採用: harness PASS・決定論 mismatch=0・battle 成立・**かつ** harness burst（d1/d8 p50）がベースラインより改善すること。監査 PASS だけでは採用しない。
- 停止条件: pilot（`sub_00270A50`）で harness FAIL・決定論 mismatch・step 悪化（d1/d8 がベースライン比 +2% 超）のいずれかで取り消し（退避 part で復旧・force-rebuild 付き judge で復旧確認）、hot cluster 拡張全体を停止する。
- 期待寄与: **未実測・上限見積もりのみ**。stage 2 採用 5 件は harness 等価だったため、GPR shadow 単独の寄与は数 µs〜数十 µs と小さい見込みで、depth 4 残差 −1,043µs を単独では埋めない。
