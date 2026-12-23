# pilot 候補 2 関数の最大同時 live GPR 数の静的見積り（2026-12-23）

`gpr-liveness-design.md` の規則（ラベル境界で基本ブロック分割、後方伝播による live_in/live_out 固定点、r0 除外）で `docs/ai/tmp/gpr_liveness_estimate.py` が生成コード part_007 を解析した見積り。defs 数は trial 統計の writes と完全一致（1,321／1,015）し、抽出の妥当性を確認済み。直接 call 数も一致（70／75）。

## 見積り結果

| 指標 | `sub_001D64B0_0x1d64b0` | `sub_001DC410_0x1dc410` |
|---|---:|---:|
| ブロック数（到達可能） | 565（全到達） | 342（全到達） |
| live になったことのあるレジスタ（r0 除外） | 8: {2,3,4,5,6,16,29,31} | 9: {2,3,4,5,6,7,16,29,31} |
| 最大 live_in | 8 | 9 |
| 最大 live_out | 7 | 8 |
| 最大同時 live（文境界） | 8 | 9 |
| direct call 前 live-out | 最大 7（平均約 5） | 最大 8（平均約 5） |
| `return;` 直前の live | 0（終端ブロック）※ | 0（終端ブロック）※ |

※ return は設計規則どおり live に関係なく全量 spill（mask `0xFFFFFFFE`）を発行する。2 箇所のみでコストは無視できる。

## callee 側（構成 C の連結評価用）

| callee | 最大 live_in | 直接 call 数 |
|---|---:|---:|
| `sub_001D5F00` | 2 | 0 |
| `sub_001D60A0` | 7 | 21 |
| `sub_001DF020` | 12 | 2 |
| `sub_0026DA60` | 2 | 0 |

構成 C で callee を候補に連結した場合、call 境界での同時 live は caller の live-out（最大 8）と callee の live-in（最大 12）の和ではなく和集合であり、レジスタ集合が重なるため上限は約 12〜14 程度に収まる見込み。

## spill リスク評価

- **native stack spill のリスクは低い**。`shadow[32]` は `__m128i` 配列（512 B・関数ローカル）だが、索引は生成コードでリテラル定数であり、同時 live が最大 9 レジスタまでならコンパイラは熱いスロットを XMM レジスタに昇格でき、残りはスタックスロットに残る。既存 stage-2 変換済み関数（part_008 等）で同一パターンが実証済み。
- **call 境界の spill は live-out のみ（最大 8 レジスタ）**。trial 統計の spills（70／75）は直接 call 数と完全に一致しており、call 以外の spill 点は発生していない。call 後の全量 reload は `Ps2ShadowLoad` のループ（31 レジスタのコピー）で、性能への影響は harness の p95／burst で判定する。
- **見積りの限界**: 静的 liveness は動的 `READ*`/`WRITE*` のアドレス式を GPR オペランド経由で拾う方式で、opaque な命令は def/use 判定に含めていない。過小評価の方向に倒れる可能性があるため、最終判定は `audit_shadow_spill.py`（violations=0）と harness／verify で行う。コンパイラの実際のレジスタ割り当て（LTCG 下での shadow スロットの昇格）は静的解析では証明できず、測定契約の p95／burst 悪化チェックに委ねる。
