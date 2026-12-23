# 外部 call 前 spill ギャップの影響範囲（2026-12-23・静的確認のみ・修正未投入）

後段変換の `apply_gpr_shadow.py` は direct call の前（live-out マスク）と return の前（全量）のみ spill し、外部 call（`runtime->*`・純クエリ `eeCheckpointDue`／`isStopRequested` と `dispatchGuestBranch` を除く）の前には spill しない。`handleSyscall` 等の handler は `ctx->r[]` を読む（`ps2_runtime.cpp:3255` の `getRegU32(ctx, 3)` 等）ため、shadow 保持中の GPR が stale になると handler が誤った値を読む潜在的な不整合である。

## 現行 live 生成物での影響範囲（静的確認）

`docs/ai/tmp/runtime_call_gap_check.py`（現行 live `c2020f65…`）:

| 関数 | shadow 化済み | 外部 runtime call（純クエリ・dispatch 除く） |
|---|---|---|
| `sub_0021D6F0_0x21d6f0` | はい | 0 |
| `sub_0028DAA0_0x28daa0` | はい | 0 |
| `sub_0023C8A0_0x23c8a0` | はい | 0 |
| `sub_00239440_0x239440` | はい | 0 |
| `sub_001F7AD0_0x1f7ad0` | はい | 0 |
| `sub_002ACB20_0x2acb20` | いいえ（pc-shadow のみ） | 0 |

**影響は現行 live では未発現**（採用済みの shadow 関数は外部 runtime call を 1 件も含まないため、決定論が壊れていない）。生成コード全体の外部 runtime call は 260 箇所（`handleSyscall` 167・`handleBreak` 44 等・104 関数）だが、それらは shadow 化されていない関数のみにある。

## 対応

- **修正は投入しない**（本調査は静的確認のみ）。
- 生成器レベル設計では外部 call の前後に全量 spill／全量 reload を発行する（`materialize-boundary-inventory.md`・`gpr-liveness-design.md`）。
- 将来の shadow 候補は投入前に外部 runtime call の有無を `runtime_call_gap_check.py` でスクリーニングし、1 件でもあれば全量 spill／全量 reload の規則で変換すること（後段変換の `apply_gpr_shadow.py` を使う場合は外部 call 前の spill を手動で追加するか、生成器レベルでのみ投入する）。
