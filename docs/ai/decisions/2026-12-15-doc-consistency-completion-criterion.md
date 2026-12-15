# ドキュメント整合チェック＝全タスク完了条件（ユーザー決定 2026-12-15）

**Date**: 2026-12-15
**Status**: 確定（ユーザー決定。今後の全タスクの完了条件に組み込む）

## 決定

全タスクの完了条件に「ドキュメント整合チェック」を追加する。タスク完了報告の前に、
そのタスクで決めたこと・変えたことについて正典入口を検索し、整合させること。

## 背景（再発見事例）

decisions / task file へ記録しても正典入口が古いまま残り、後で事故として再発見される事例:
- AGENTS.md の tmp スクリプト参照（`docs/ai/tmp/main_run_capture_fullenv.ps1` を参照。2026-12-05 に
  既知不整合として記録されたまま放置。正典は `tools/analysis/r004/main_run_capture_fullenv.ps1`（git 管理）
  → 2026-12-15 ユーザー承認で修正済・正典 tools/ 版へ付け替え）。
- NAT 仲介サーバ低額 VPS 推奨の残存（2026-12-15不採用決定済みだが一部記述に残る可能性）。
- [nat]「NAT 未実装」という誤前提（`ggpo_nat.cpp` は実在し main.cpp:1625 が消費済み。2026-12-15 訂正）。
- todo の stale（完了済みが in_progress/pending のまま）。
- backlog の stale 項目（完了済みが残存）。

## 完了条件（完了報告前に必ず実施）

1. **正典入口の整合検索**: そのタスクで決めたこと・変えたことについて、以下を検索し整合させる:
   AGENTS.md / `docs/ai/backlog.md` / `docs/ai/current-task.tsv`（task_manager 経由）/ todo /
   関係する reference / runbook / decisions。
2. **古い参照を同じ作業内で是正**: 古い記述・矛盾する参照を見つけたら同じ作業内で直す。
   直せないもの（AGENTS.md の write-protected 箇所など）は、**既知不整合として直すのに必要な承認と一緒に
   報告へ明記**する。放置して完了扱いにしない。
3. **todo を実状態に更新**: 完了済みを in_progress/pending のまま残さない。
4. **報告に整合結果を含める**: 完了報告に「確認した入口・直した箇所・直せなかった既知不整合」を
   1 行以上含める。あわせて「完了した件数／総数」と「すべて完了したかどうか」を表示する。

## 適用

- 進行中の config-nat [nat] 訂正＋測定スクリプト既定値棚卸しに即時適用（ユーザー指示 2026-12-15）。
- 実行中の build・測定は止めない。

## 既知不整合（是正にユーザー承認を要するもの）

- **AGENTS.md 126 行 → 解消済み（2026-12-15・ユーザー承認＋付け替え済）**: 正典コマンドが
  `docs/ai/tmp/main_run_capture_fullenv.ps1`（tmp・7 日削除対象）を参照していたが、正典
  `tools/analysis/r004/main_run_capture_fullenv.ps1`（git 管理・decisions 2026-12-05 で確定）へ
  付け替え完了。ユーザー承認取得・write-protected 解除不要（IsReadOnly=False）・変更は 126 行のみ。