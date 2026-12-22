# direct-call インライン化の実証設計（2026-12-23）

## 実証データ（`docs/ai/tmp/direct_call_analysis.py`・live `8f37a60d…`）

- 全 direct call: **35,054 箇所**（関数 5,599 本）。上位対象は小さい leaf が支配的:

| 対象 | sites | callers | lines | reads/writes | own direct | 区分 |
|---|---:|---:|---:|---:|---:|---|
| `sub_0020D340_0x20d340` | 834 | 470 | 45 | 6/4 | 0 | leaf |
| `sub_001CE800_0x1ce800` | 647 | 483 | 78 | 20/9 | 0 | leaf |
| `sub_001CDBE0_0x1cdbe0` | 420 | 342 | 46 | 6/4 | 0 | leaf |
| `sub_001CDB50_0x1cdb50` | 274 | 197 | 81 | 10/5 | 0 | leaf |
| `sub_001B5EC0_0x1b5ec0` | 265 | 177 | 38 | 3/2 | 0 | leaf |
| `sub_00122CD0_0x122cd0` | 251 | 57 | 45 | 8/6 | 0 | leaf |
| `sub_0028EB00_0x28eb00` | 184 | 103 | 59 | 5/2 | 0 | leaf |

- 対照: 上位 2 件（`sub_001CE2D0` 1,307 sites・1,852 lines・`sub_00125120` 1,196 sites・595 lines）は internal でインライン対象外。

## 対象選定基準（全て満たすもののみ）

1. leaf 判定: own direct calls = 0。`dispatchGuestBranch` は `#if PS2X_STRICT_RETURN_DIAGNOSTICS` 条件内のみ許容（診断専用分岐は変換脚本が条件文とともにそのまま移植し、`return;` を `goto <inline_done>` へ置換する）。`eeCheckpointDue`/`isStopRequested` は pc/flag のみでインライン本文からそのまま呼べる。
2. 小規模: lines ≤ 150。
3. 高頻度: call sites ≥ 150・callers ≥ 50。
4. 呼び出し元が shadow 変換済みでないこと（1 件目）— callee 本文の `GPR_*`/`SET_GPR_*` は ctx 直アクセスのまま移植でき、呼び出し境界の spill/reload が消える。
5. 対象関数本体の内部 goto は同一関数内のラベルに限定されること（検証: 変換脚本がラベル集合を照合）。

選定脚本 `docs/ai/tmp/inlining_eligibility.py` で実測した適格 8 件（live `8f37a60d…`）: `sub_0020D340_0x20d340`（834 sites・part_009）・`sub_001CE800_0x1ce800`（647・part_006）・`sub_001CDBE0_0x1cdbe0`（420・part_006）・`sub_001CDB50_0x1cdb50`（274・part_006）・`sub_001B5EC0_0x1b5ec0`（265・part_006）・`sub_00122CD0_0x122cd0`（251・part_000）・`sub_0028EB00_0x28eb00`（184・part_014）・`sub_001CCB40_0x1ccb40`（156・part_006）。1 件目は `sub_0020D340` の非 shadow 呼び出し元 1 箇所から診断する。

## 期待寄与

- 1 対象あたり sites ×（call/return + ctx スピル／再ロード + re-entry switch 分岐）。`sub_0020D340`（834 sites）で step −30〜−100µs と推定（計画見積もり・実測で確定）。上位 7 leaf の積み上げで step −100〜−400µs（stage 2 影化の積み上げと同オーダー）。
- 呼び出し元が shadow 変換済みの場合は、インライン化と同時に callee 本文を `SHADOW_*` へ書き換え、境界の spill/reload を除去する（2 件目以降の拡張・別 PR）。

## 試験変換結果（2026-12-23・staging コピー上・各 1 呼び出し元）

| 対象 | sites | 1 呼び出し元 | transform precheck | 等価性ゲート |
|---|---:|---|---|---|
| `sub_0020D340_0x20d340` | 834 | `sub_001EA620_0x1ea620`（part_007） | PASS | PASS（direct −1 明示） |
| `sub_001CE800_0x1ce800` | 647 | `sub_00127CA0_0x127ca0`（part_001） | PASS | PASS（3 件合計 direct −3 明示） |
| `sub_001CDBE0_0x1cdbe0` | 420 | `sub_0012B560_0x12b560`（part_001） | PASS | PASS（同上） |
| `sub_001B5EC0_0x1b5ec0` | 265 | `sub_0011FFD0_0x11ffd0`（part_000） | PASS | PASS（同上） |

投入順は sites 降順（`sub_0020D340` → `sub_001CE800` → `sub_001CDBE0` → `sub_001B5EC0` → `sub_001CDB50` → `sub_00122CD0` → `sub_0028EB00` → `sub_001CCB40`）。各対象はまず 1 呼び出し元で judge step を測り、効果が確認できたら全呼び出し元へ拡張する。

## 診断 run（投入可能な状態）

1. 静的選定: `python docs/ai/tmp/direct_call_analysis.py <parts_dir> --top 25` で基準 1〜3 を満たす対象を確認。
2. 試験インライン（staging コピー上）: 対象 1 件を 1 呼び出し元 1 箇所のみ展開する変換脚本 `docs/ai/tmp/inline_leaf.py`（実装済み・2026-12-23）→ transform precheck・等価性ゲート（direct_calls −1 を明示理由で許容）。**試験結果**: `sub_0020D340_0x20d340` を `sub_001EA620_0x1ea620` の 1 呼び出し元へ展開し、transform precheck PASS・等価性ゲート PASS（functions/noinline/cases/checkpoint_due drift 0・direct_calls −1）。次工程は smoke compile（28daa0 judge 完了後・live 適用時）。
3. `smoke_compile_part.ps1` → dev precheck → force-rebuild → judge → harness 両モード → 2-seat verify（battle・決定論・step 比較）。
4. 診断判定: step p50 がベースライン（4,183µs）より悪化したら取り消し（下記）。1 呼び出し元で効果が見えたら全呼び出し元へ拡張する。

## 等価性ゲート・回帰時の取り消し

- 等価性ゲート: 関数集合・スタブ集合・case 充足・noinline 件数は不変（インライン化は呼び出し置換のみ・対象関数は残置）。`generated_equiv_gate.py` で drift 0 を必須とする。対象関数を削除する場合は関数集合が変わるため禁止（呼び出し置換のみ）。
- 取り消し: 変換前の part を `docs/ai/tmp/live_backup_<fn>_part_<NNN>.cpp` から復旧 → aggregate 確認 → force-rebuild → judge → step 復旧確認（`stage2-injection-plan.md` と同手順）。

## リスク

- 生成器側の変更ではない（生成物への後処理）ため、次回生成で消える。恒久化は生成器側の対応が別途必要（本設計の範囲外・記録のみ）。
- 呼び出し元が shadow 変換済みの場合は ctx 同期の取りこぼしが決定論崩壊につながるため、1 件目は非 shadow 呼び出し元に限定する。
