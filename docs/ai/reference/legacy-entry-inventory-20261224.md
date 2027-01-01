# 旧入口残存棚卸しと生成物アーカイブ容量調査（2026-12-24）

設計書 `docs/ai/design/base-mechanism-design.md` §9 の対応。
調査のみ（形の確定・実装変更なし）。`.104` への新規ジョブ投入なし。

## 1. 直接 `background_build.ps1 start` 呼び出しの残存

実行可能な入口（`tools/` 配下の脚本）に直接呼び出しは
**`launch_job.ps1` 自身のみ**。残存はドキュメント例と
`docs/ai/tmp/` の使い捨て脚本のみ。

### 差し替え可能（設計変更不要・ドキュメント／脚本置き場の整理のみ）

- `AGENTS.md` 正典コマンド例（行 119・122）:
  `launch_job -Kind build -Script tools/analysis/r004/ninja_main_dev_noltcg.ps1`
  へ置き換え可能。ただし AGENTS.md は write-protected のため
  ユーザー明示承認が必要。
- `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md` の
  例（行 57・75）: 同上、ドキュメント編集のみ。
- `docs/ai/reference/` の dev precheck 手順群
  （`generated-switch-gate.md`・`equivalence-gate-pilot-procedure.md`・
  `generator-pilot-stage0-checklist.md` 等）:
  `launch_job -Kind build -SourceDir/-BuildDir` へ置き換え可能。
- `docs/ai/tmp/*.ps1`（26 ヒット）: 使い捨て脚本。`launch_job` は
  tmp 脚本を拒否する設計のため、置き換えには先に `tools/` へ
  昇格＋テストが必要（プロセス条件。`launch_job` 自体の
  設計変更は不要）。

### 設計変更が要るもの

- **remote（.114）投入**: `tools/rollback_gate/README.md` 行 38・
  `docs/ai/reference/dot114-relay-build-usage.md` 行 29。
  `launch_job` は local のみで、remote launcher は
  `Common_Operations` 配下のため `tools/` 制約に合わない。
  `launch_job` に remote モード（profile・ホストゲート・
  `-Detached` 意味論）を追加するか、remote 入口を別系統として
  残すかの設計判断が要る。
- **`heavy_build_run.ps1`**（Common_Operations・Strata 隔離の
  3 層構成）: 外部正典ツール。`launch_job` の preflight では
  Strata 停止／起動を扱えないため、重いビルドの別入口として
  残す設計判断が要る。
- **`launch_runner_peer_sync.ps1` の PeerSubmitScript**:
  bind 検知直後に remote 投入する peer 同期フロー。
  `launch_job` で包むと同期タイミングが変わるため設計変更要。

履歴記録（`docs/ai/tasks/`・`reports/`・`docs/ai/reference/job-launch-detach-impact-2026-12-23.md`
等）の記述は過去の事実として変更しない。

## 2. 生成物アーカイブ容量調査

実測（2026-12-24・live ツリー）:

- 生成 parts: 17 件・合計 91.78 MB（平均 5.4 MB）。
- `register_functions.cpp`: 6,046,893 バイト。
- 1 回のアーカイブ（parts＋register）: **≒ 97.5 MB**。
- 既存 evidence: `scratch/evidence/ggpo_battle_visual_20261224_2`
  3.5 MB（capture 30 点＋ログ・アーカイブ未作成）。
  `scratch/runs/` 最大でも 1.31 MB／ディレクトリ。
  `evidence/` のテスト成果物は 0 MB 台。

### 保持期間と容量上限の案（レビュー待ち・未実装）

- アーカイブは **台帳登録済みの battle チェックポイント
  （gate PASS）のみ**。demo・gate FAIL はアーカイブしない
  （復旧用途がないため判別力のない重複を増やさない）。
- 上限: recovery アーカイブ **最大 3 件（≒ 300 MB）**。
  4 件目以降は登録時に最古の recovery アーカイブの
  削除を明示承認のもと `kilo-safe-rmdir` で実施
  （自動削除スクリプトは作らない）。
- 非チェックポイント evidence（`evidence/`・
  `scratch/evidence/`）は 7 日で手動整理（現行の
  `archive_memory_bank.py` 対象外のため自動化しない）。
- この上限超過時の挙動（登録拒否か警告のみか）は
  レビューで確定する。
