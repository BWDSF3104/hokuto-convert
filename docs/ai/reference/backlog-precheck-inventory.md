# backlog 上位項目の precheck 状態（2026-12-22）

投入前に必要な整備の有無を一覧化する。`ready` は投入可能、`design-only` は設計済みで実装未着手、`dormant` は再開条件待ちで投入しない。

| 項目 | 状態 | precheck 状態 |
|---|---|---|
| page-diff default-ON 判定 | 再測進行中（Off2） | ready（脚本・profile・preflight 完備） |
| stage 2 変換 `sub_001F6290` | 試験変換 PASS | ready（`stage2_preconvert_check.ps1`・検証チェーン文書化済み） |
| stage 2 変換 `sub_0021D6F0` | 試験変換 PASS | ready（同上） |
| `iopSubsystem` delta 化 | 設計のみ | design-only（変更範囲・検証手順は `iop-subsystem-delta-draft.md`・専用 harness profile 未整備） |
| unify 既定化 | 全ゲート PASS | ready（判断材料 `unify-default-on-decision-draft.md`・戻し手順明記） |
| `vuInterpreter` dirty ゲート | 設計のみ | design-only（効果見積もりのみ・変更範囲未整備） |
| PGO 既定化 | BLOCKED | dormant（計装 exe 即死・§6.94） |
| ホールパンチ実装 | 設計済み | design-only（ゲート待ち・性能主線完了後） |
| stall 乖離機構 | 未解消 | dormant（FULL_CRC 弁別 run 後に判断） |
| R004 object callback / dynamic entry | 休眠 | dormant（candidate loop 飽和・再開条件待ち） |
| R006 GIBM 非 audio 形式 | 条件待ち | dormant（アセット作業着手時） |
| GGPO オンライン stage 残課題 | 継続 | design-only（battle 窓未計測・決定論モード scene ブロック未解消） |
| profiles/relay 基盤 4 項目 | 後回し | dormant（build 経路安定後に再提示） |

## 未整備のもの

- `iopSubsystem` delta 化: 設計・変更範囲・precheck 一覧・検証手順は整備済み（`iop-subsystem-delta-draft.md`・`iop_delta_precheck.ps1` dry-run PASS）。残る未整備は専用 harness profile（`PS2X_IOP_DELTA=ON` 固定）のみで、実装着手時に `tools/build/profiles/relay-profiles.json` へ追加してから投入する。
- `vuInterpreter` dirty ゲート: 設計文書 `vu-interpreter-dirty-gate-draft.md` を起票済み（変更範囲 4 ファイル・precheck 一覧・検証条件）。実装は `iopSubsystem` delta 化の後に着手する。
