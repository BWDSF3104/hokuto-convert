# Rule: 正典ポインタ（archive 対象を正典にしない）

**Status**: 有効（恒久ルール）

## 規則

1. **アーカイブ・削除されるファイルを正典（唯一の根拠）にしない。** 恒久事実・判断・手順は、アーカイブされない場所にファイルを作成して保持し、そのファイルへポインタを張る。
2. **重要な情報は `AGENTS.md` へ直接記載する。** 続行時に必ず必要になる値・住所・禁止事項・実行コマンドは、ポインタだけでなく AGENTS.md 本文に書く。
3. 進捗・未解決状態だけを保持するファイル（task・KI）は「状態の記録」としてのみ参照し、技術的根拠の正典として引用しない。根拠となる事実・住所・判断は恒久ファイルへ転記する。
4. 一時成果物（ログ・ビルド出力・スクラッチスクリプト）は再構成可能なものと扱い、引用する場合は「再現手順」を恒久ファイルへ書く。

## 恒久場所（アーカイブされない）

| 場所 | 用途 |
|---|---|
| `AGENTS.md` | 重要事項の直接記載・導線 |
| `docs/*.md` | 仕様・設計・統合結果・検証戦略（`PROJECT_SPEC` / `BASIC_DESIGN` / `ARCHITECTURE` / `RESEARCH_RESULTS` / `RECOMPATIBILITY` / `GAME_MECHANICS` / `GRAPHICS` / `NETWORK` / `TEST_STRATEGY`） |
| `docs/ai/reference/` | 常設参照。memory-bank-guide で「アーカイブしない」と明記 |
| `docs/ai/rules/` | プロジェクト固有の恒久ルール（global 正典が指定する rules フォルダ） |
| `docs/ai/decisions/` | 設計判断ログ。作成後は不変（変更は新ファイル + 旧ファイル冒頭に `**Superseded by**`） |
| `docs/ai/architecture.md` / `docs/ai/backlog.md` / `docs/ai/memory-bank-guide.md` / `docs/ai/workflows.md` | 常設 |
| `tools/` | 恒久スクリプト（git 追跡対象） |

## アーカイブ・削除される場所（正典引用禁止）

| 場所 | 挙動（`docs/ai/memory-bank-guide.md` のアーカイブルール） |
|---|---|
| `docs/ai/tasks/` | tsv 未参照 AND mtime 14 日以上で `docs/ai/tasks/archive/` へ移動 |
| `docs/ai/known-issues/` | 解決時に `docs/ai/known-issues/archive/` へ移動 |
| `docs/ai/tmp/` | 7 日以上更新のないエントリを削除（`bin/archive_memory_bank.py`） |
| `scratch/` / `output/` | .gitignore 対象。再構成可能な作業用 |
| `research/extracted/`、`external/` | .gitignore 対象の外部入力・抽出物 |

## 実装手順

1. 恒久事実が発生したら、まず `docs/ai/reference/<topic>.md` または `docs/ai/rules/<topic>.md` へ書く。
2. 判断は `docs/ai/decisions/YYYY-MM-DD-<slug>.md`（不変）。
3. `AGENTS.md` には「重要事項」本文として直接書き、導線表に恒久パスを列挙する。
4. task / KI には進捗と状態だけを残し、恒久ファイルへ参照を向ける。
5. 検証: `python tools/analysis/agents_pointer_check.py`（AGENTS.md の参照実在確認と archive 対象引用の検出）。

## ドキュメント整合更新（都度確認なし・ユーザー指示 2026-12-17）

1. **対象**: stale 記載の訂正（現状の事実と矛盾する Status／Next Action／blocker 文言）、正典入口間の整合（AGENTS.md ↔ task / backlog / current-task.tsv ↔ decisions / reference）、todo stale 解消（残った in_progress を実状態へ）。
2. **手順**: 不整合を発見したら都度のユーザー確認を待たず最新へ更新する。修正前に現状態をコミットして保全し、修正後は差分が必要分のみであることを確認する。current-task.tsv は canonical `task_manager`（update）経由のみで更新し、tsv を直接編集しない。更新後 `python tools/analysis/agents_pointer_check.py` で参照実在を確認する。
3. **境界**: 本規則が対象するのは「記録を既に確定済みの事実と整合させること」のみ。**判断そのものの変更（方針・既定化・優先順位の変更・新対策の実装）は従来どおりユーザー判断**。stale 記載を「整合更新」の名目で新判断に読み替えたり、スコープを拡大したりしない。
4. **訂正例（2026-12-17）**: current-task.tsv g3 行「P2-b Stage 1 実装進行中／D3 FAIL 残留（drift=3）」→ P2-b 完了・D3 PASS drift=0（証拠: ggpo-online-stage task・delta_reverify_1＋heavy build 再検証）。perf 行「C1 probe 進行中」→ C1 完了・既定 ON adopted（証拠: decisions/2026-12-16-c1-adoption-default-on.md・decision-brief「実装ゲート充足済」）。AGENTS.md blocker 文言 → ポインタ化（状況依存の変化状態は本ファイルへ転記しない・R004 恒久運用規則）。

## 関連

- `docs/ai/memory-bank-guide.md`（ファイル一覧・アーカイブルール）
- `AGENTS.md` §「正典ポインタの規則」と §「重要事項（直接記載）」
