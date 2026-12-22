# hot cluster GPR shadow 拡張設計（2026-12-23・設計のみ・未着手）

対象: stage 2 採用 5 件（`sub_0021D6F0`/`sub_0028DAA0`/`sub_0023C8A0`/`sub_00239440`/`sub_001F7AD0`）以外に、scalar GPR アクセスが多い関数群。現行 live（`c2020f65…`・インライン化 1 件目＋pc-shadow pilot 投入済み・judge 進行中）の静的実測に基づく。

## 選定根拠（既存の静的実測）

`docs/ai/tmp/gpr_traffic_analysis.py`（live `5d362f5f…`・scalar:vec = 33.14:1・scalar 合計 686,950・`ctx->pc` 612,564 箇所）:

| 関数 | part | scalar | vec | pc_assign | direct calls | dispatch 安全 | 状態 |
|---|---|---:|---:|---:|---:|---|---|
| `sub_0015DB10` | 003 | 29,257 | 94 | 15,892 | 2,179 | はい | pc-shadow staging 済み |
| `sub_00270A50` | 013 | 10,716 | 18 | 9,379 | — | いいえ（dispatch 外） | 未変換 |
| `sub_001FAFF0` | 008 | 9,000 | 414 | 7,017 | 768 | はい | pc-shadow staging 済み |
| `sub_0016EAD0` | 003 | 6,091 | 10 | 3,286 | 469 | はい | 未変換 |
| `sub_002ACB20` | 015 | 6,058 | 1,084 | 3,143 | 0 | はい | pc-shadow pilot 投入中 |

`sub_00270A50` は dispatch が `STRICT_RETURN_DIAGNOSTICS` 外に現れるため pc-shadow は対象外だが、GPR shadow は dispatch に依存しない（`apply_gpr_shadow.py` は dispatch/checkpoint を pc/flag のみとして spill しない）。

## 同期点規則（既存 `apply_gpr_shadow.py` と同一）

- 関数ローカル `__m128i shadow[32]` にレジスタファイルを保持し、`GPR_*`/`SET_GPR_*` を `SHADOW_*` に置換。
- entry `switch (ctx->pc)` 終了直後と各ラベル直後に `Ps2ShadowLoad` ガード（`shadowLoaded` フラグで 1 回だけ実ロード）。
- direct call の前: live-out マスクで `Ps2ShadowSpill`、呼び出し後 `Ps2ShadowLoad` で全量再ロード。
- `return` の前: 全量 spill（mask `0xFFFFFFFE`）。
- `dispatchGuestBranch`/`eeCheckpointDue`/`isStopRequested` は pc/flag のみで spill 不要。
- pc-shadow との合成順序は GPR shadow → pc-shadow（`apply_pc_shadow.py` は shadow 済み関数でも precheck PASS を確認済み）。

## 変換脚本の要否

**要らない（既存脚本の流用）**: `apply_gpr_shadow.py`（変換）・`audit_shadow_spill.py`（spill 監査・violations=0）・`transform_precheck.py`・`stage2_preconvert_check.ps1`（等価性ゲート含む）・`build_stage2_staging_from_live.ps1`（現行 live から staging 再構築）で stage 2 採用 5 件と同じ手順が通る。新しい脚本は作らない。

## Pilot 候補 1 件

**`sub_00270A50`（part_013）を推奨。** 理由: scalar 10,716 で 2 位・staging コピーでの試験変換が spill 監査 PASS（violations=0・blocks=5,285）・transform precheck PASS を確認済み（2026-12-23・コピーのみ・live 未変更）。spills 661 件（reads 6,954・writes 3,780・returns 7・loads 5,285）は多いため、効果は実測判定に委ねる。`sub_0015DB10` は scalar 最大だが direct 2,179・pc-shadow でも sync 比率 44.3% と高く、pilot としてはリスクが高い。`sub_0016EAD0`（scalar 6,091・direct 469）は pilot の次点。

## 判定基準と停止条件

- 判定: `stage2-injection-plan.md` の固定ゲート順序（staging preconvert → 投入（1 part・退避・mtime 更新）→ smoke compile → dev precheck → force-rebuild-part013-114（投入時に profile を追加・push）→ judge → harness delta/full → 2-seat verify）。
- 採用: harness delta/full PASS・決定論 mismatch=0・battle 成立・**かつ** harness burst（d1/d8 p50）がベースライン（pc-shadow pilot 判定時の値）より改善すること。stage 2 採用 5 件はすべて harness 等価だったため、「監査 PASS だけでは採用しない」（`sub_001F6290` 棄却の教訓）。
- 停止条件: pilot で harness FAIL・決定論 mismatch・step 悪化（d1/d8 がベースライン比 +2% 超）のいずれかで取り消し（退避 part で復旧・force-rebuild 付き judge で復旧確認）、hot cluster 拡張全体を停止する。
- 期待寄与: **未実測・上限見積もりのみ**。stage 2 採用 5 件の実測が harness 等価だったことから、GPR shadow 単独の寄与は数 µs〜数十 µs と小さい見込みで、depth 4 残差 −1,043µs を単独では埋めない。

## 着手条件

pc-shadow pilot（`sub_002ACB20`）の判定完了後。pilot が回帰した場合は GPR shadow 拡張も見直す（shadow 系変換の共通リスクの可能性）。
