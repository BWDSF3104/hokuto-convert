# 生成器レベル pilot 候補の direct-call グラフ SCC 解析（2026-12-23・静的解析のみ）

`generator-level-pilot-verdict-branch.md` の「direct-call 連結の SCC 条件」（循環を含む連結は対象外）の判定材料。live 生成コード 17 parts（`c2020f65…`、5,599 関数・19,744 edge）に対して `docs/ai/tmp/scc_analysis.py` で Tarjan SCC を計算した。

## 全体

- SCC 数 5,140（単体 5,114、サイズ >1 が 26 成分・485 関数）。最大 SCC は 338 関数。
- 候補 2 件とその直接 callee・直接 caller はすべて単体 SCC（サイズ 1）であり、self-loop もない。

## 候補 2 件

| 指標 | `sub_001D64B0_0x1d64b0`（part_007:25940） | `sub_001DC410_0x1dc410`（part_007:48994） |
|---|---|---|
| SCC サイズ | 1 | 1 |
| self-loop | なし | なし |
| 直接 caller | `sub_001E01B0_0x1e01b0` のみ | `sub_001E01B0_0x1e01b0` のみ |
| 直接 callee（4 件共通） | `sub_0026DA60`・`sub_001DF020`・`sub_001D5F00`・`sub_001D60A0` | 同左 |
| 外部 `runtime->*` | `dispatchGuestBranch`・`eeCheckpointDue`・`isStopRequested` のみ | 同左 |
| `return;` 数 | 2 | 2 |

## 連結候補 edge の循環判定

全 edge について「callee が caller に到達するか（推移的循環）」まで確認した。結果は **全 edge 非循環**：

- 候補 → 4 callee（計 8 edge）: callee はすべて単体 SCC、候補へ到達しない。
- caller `sub_001E01B0` → 候補（2 edge）: 候補は caller へ到達しない、caller も単体 SCC。
- 候補同士: 直接 edge なし、到達もなし。

したがって構成 C の連結は、候補へ向かう edge・候補から callee への edge のいずれも循環を含まず、SCC 条件を満たす。連結の深さに上限は SCC 上では不要だが、callee 側の内部境界（`sub_001D60A0` は自ら 21 件の直接 call を持つ）は callee 側の materialize を維持する前提は変わらない（`materialize-boundary-inventory.md`）。

## 注意

- `dispatchGuestBranch` は候補の末尾 JR `$ra`（`sub_001D64B0`:41512、`sub_001DC410`:59435）で 1 箇所ずつ、かつ `PS2X_STRICT_RETURN_DIAGNOSTICS` 有効時のみ現れる（本番ビルドでは通常 `return;`）。SCC 解析には無関係だが、連結時はこの分岐をそのまま残す。
- 解析対象は direct call（`sub_..._0x....(rdram, ctx, runtime);` 形式）のみ。indirect call（`dispatchGuestBranch` 経由）は SCC に含めていない — indirect 経路は連結対象外であるため SCC 条件の判定には使わない。
