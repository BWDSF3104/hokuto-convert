# AI Memory Bank ガイド

docs/ai/ は git 追跡対象。変更履歴は git commit に委ね、docs/ai/ は「なぜ変えたか」の文脈を記録する。docs/ のエントリ・参照・AGENTS.md コメントに変更履歴や経過記録（「〜から〜へ変更」「回収」「一時 FAIL→修正」等）は書かない。現在状態の事実と根拠のみを書く。

更新タイミングは git commit 前。Memory Bank の変更はコード変更と同じ commit に含める。プロジェクト知識・状態・判断が変化した場合のみ更新する（コード変更 ≒ Memory Bank 更新ではない）。

## ファイル一覧

| ファイル・ディレクトリ | 役割 | 更新タイミング | 必須 |
|----------|------|---------------|------|
| `current-task.tsv` | アクティブタスクへの参照（TSV 3 列: task_file / status / next_action） | `task_manager add` で参照行追加・`task_manager update` で status / next_action 更新・`task_manager end` で削除。edit ツールで直接編集しない | ✅ |
| `tasks/*.md` | タスクの個別ファイル（1タスク1ファイル方式、アクティブ・完了問わず）。意図・背景・Backlog 参照を含む | **タスク開始時に**（調査開始段階で）`task_manager add` で `docs/ai/tasks/YYYY-MM-DD-short-name.md` 作成。**設計・方針を選定・確定したタイミングで**「調査結果 / 変更内容」セクションを更新。Status・Next Action の更新は `task_manager update`。完了時は `task_manager end` で Status 更新 | ✅ |
| `decisions/` | 設計判断ログ（1エントリ1ファイル方式） | 構造・データフロー・新しい統合の設計判断時に `decisions/YYYY-MM-DD-short-name.md` を作成 | ✅ |
| `known-issues/` | 既知問題（1エントリ1ファイル方式）。トップ=未解決、`archive/`=解決済 | 新規問題発見時に `known-issues/KI-YYYYMMDD-NN-short-name.md` を作成。解決時に `known-issues/archive/` へ `mv` | ✅ |
| `backlog.md` | バックログ | 未実装項目の追加・完了時の削除 | ✅ |
| `architecture.md` | アーキテクチャ図 | decisions に記録した変更がシステム構成に反映されたときのみ更新 | ✅ |
| `reference/` | 常設参照（今後使うメモ。1エントリ1ファイル） | 今後も参照する恒久的な事実（パス・運用・外部制限等）をここに作成。アーカイブしない（tasks/ からは参照元タスクとしてリンクのみ） | ✅ |
| `rules/` | プロジェクト固有の恒久ルール（1ルール1ファイル）。global 正典が指定する rules フォルダ | 運用規則・禁止事項・恒久判断を恒久場所としてここに作成。アーカイブしない | ✅ |
| `tmp/` | スクラッチ置き場（使い捨てスクリプト・一時成果物） | 使用時に作成。タスク開始時のバッチクリーンアップ（`bin/archive_memory_bank.py`）で 7 日以上更新のないエントリを削除 | — |
| `tools/analysis/`（`docs/` 外） | 恒久スクリプト（git 追跡対象）。再利用する解析・検証スクリプトはここに置く | `tmp/` から恒久化が必要なスクリプトをここへ移す。`tmp/` を正典として引用しない | ✅ |

## AGENTS.md から移した恒久索引（本ファイルが索引）

- `docs/ai/reference/` 正典: `dist-packaging.md`（配布可能パッケージ組み立て・zip・展開同一性検証・env 既定OFF・法的境界・.114 不使用理由）、`dot114-relay-build-usage.md`（.114 中継基盤での再ビルド・並行検証の使い方・同期同一性確認・プロファイル使い分け・ツールチェーン・保護規則）、`external-input-paths.md`（ISO・BIOS 待受パス）、`ghidra-ee-environment.md`（Ghidra 運用・実測制約・MCP 判断）、`hokuto-data-sources.md`（データ出典）、`guest-heap-allocator-layout.md`（guest heap / allocator 住所・診断観測・追加手順・hang signature）、`headless-seat-feasibility.md`（.114 headless seat 実現可能性・window 生成と依存範囲・env ゲート headless vs virtual display 比較と推奨・実装なし）、`mandatory-addresses.md`（必須住所表: gp・ELF segment・game allocator・dlmalloc・sbrk・syscall wrapper・record manager・移植側 heap 上限・初期化順序 — 2026-12-18 AGENTS.md から移設）、`r004-dispatch-candidate-loop.md`（R004 dynamic dispatch candidate loop / hybrid batch 評価 / candidate evidence overlay / apply-audit-build-run 手順 / watch・snapshot・低FPS 制約）、`r004-jump-in-gap-loop.md`（jump-in 欠落解決の標準手順 / 候補状態表 / 採取ダンプ標準構成と frame.png）、`hk-idx-container-layout.md`（hk_i.idx 索引レイアウト・hk_b.bin entry 配置規則・抽出手順）、`ps2recomp-scratch-environment.md`（PS2Recomp 環境の再構成・L1〜L3 再現手順）、`ps2-performance-baseline.md`（perf baseline / GS 窓解析 / FPS 調査許可境界）、`semantic-state-mapping.md`（semantic state 住所・field マッピング正典・補足 14x/14y・scheme 比較／portability／timer 判別）、`semantic-evidence-probe-runbook.md`（E1-E4 証拠 run＋性能 probe P2→P1→P3 の実行 runbook・E1-E4 実施済 2026-12-18（判定 E1 PRE-RUN／E2・E3・E4 SUCCESS・ゲート DETERMINISTIC・per-frame cerr バッファ化修正）・性能 probe P2→P1→P3 は依然承認待ち・判断点 D1-D3・v5 recipe inline）、`windbg-ps2recomp-crash-analysis.md`（WinDbg クラッシュ解析手順）、`vendor-new-ggpo.md`（新GGPO版 vendor/new-ggpo: 位置づけ・正典 vendor/unified との関係（凍結）・同期方向 scratch→new-ggpo・third_party 復元手順＋SHA256 検証ポインタ・manifest 対応（上流ベース ccc1655＋自前 97 コミット）・取込同一性記録 2026-12-18）。
- `docs/ai/rules/` 恒久ルール: `canonical-pointer-rule.md`（正典ポインタ・archive 対象の区別）、`artifact-evidence-index-rule.md`（有界成果物索引・完了後再生成・索引優先検索）、`ps2recomp-scratch-and-diagnostics.md`（PS2Recomp scratch 運用・ランタイム診断・スクリプト置き場）、`pcsx2-cpu-only-and-build-monitoring.md`（PCSX2 CPU-only・長時間ビルド待機禁止・実コマンド）、`r004-snapshot-canonical-source-rule.md`（R004 runner source の vendor scratch → main snapshot 方向。`tools/r004/snapshot_runner_sources.py` の削除再生成で `runner_config/harvest/` や `tools/r004/pipeline/` だけへ恒久物を置かない）、`unified-line-runner-canonical.md`（正典ランナー方針: 全 run は `tools/analysis/r004/unified_line_run.ps1`・run 別スクリプト禁止・A/B は正典2回呼び・`-Interactive` 統合・`main_run_*.ps1` 代替対応表）。
- 恒久スクリプト: R004 pipeline は `tools/r004/`、汎用解析は `tools/analysis/`。代表: `r006_dump_func_disasm.py`、`r006_callers.py`、`r010_gp_slot_refs.py`、`r010_syscall_wrappers.py`、`r010_elf_heap_base.py`、`r010_elf_malloc_state.py`、`r010_compare_ghidra_ps2recomp.py`、`agents_pointer_check.py`、`r010_elf_sections.py`、`r011_state_hash_compare.py`、`hk_stub_audit.py`、`ps2recomp_patch_sync.py`。タスク別: `tools/analysis/r003/`（8 本）、`tools/analysis/r004/`（18 本）、`tools/analysis/r006/`（66 本）、`tools/analysis/ghidra/`（1 本）。
- 解析設定: `tools/analysis/config/ps2recomp_hokuto.toml`、`ps2recomp_hokuto_skip.toml`、`ps2recomp_hokuto_skip2.toml`、`ps2recomp_analyzer.toml`、`ps2recomp_analyzer_skip.toml`、`ps2recomp_analyzer_jump_tables.toml`、`ps2recomp_analyzer_jump_tables2.toml`。jump table TOML 生成: `tools/analysis/hk_make_jump_table_toml.py`、`tools/analysis/hk_make_jump_table_toml2.py`。
- patch レコード: `tools/analysis/patches/ps2recomp-scratch-modifications.patch`。再生成・往復検証と実測値は `docs/ai/reference/ps2recomp-scratch-environment.md` §0.1。
- 使い捨てスクリプト・一時成果物: `docs/ai/tmp/`（7 日で削除）と `scratch/`（git 外）。正典引用禁止。

## ユーザー指示 ledger（AGENTS.md から移した）

ユーザーが示したやり方の指示は `docs/ai/decisions/YYYY-MM-DD-<slug>.md` に 1 指示 1 ファイルで記録し、この表で行を追加する。文言だけの記録は禁止。必ず実ファイルパスを引く。

| ユーザー指示の内容（要旨） | 記録の正典 |
|---|---|
| PCSX2 CPU/software rendering・長時間ビルド/runner は background 起動 | `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md` |
| ISO gate | `docs/ai/decisions/2026-11-26-research-phase-iso-gated.md` |
| ISO・BIOS 待受パス | `docs/ai/reference/external-input-paths.md` |
| PS2Recomp scratch patch 限定 | `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md` |
| R010 callback stack 隔離実験 | `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md` |
| R010 heap 原因特定・修正判断ゲート | `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md` |
| 方式 B 暫定・ゲート G1〜G4 | `docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md` |
| Ghidra 環境分離 | `docs/ai/decisions/2026-11-26-ghidra-ee-analysis-environment.md` |
| `osdsrc` payload copy base 静的方針 | `docs/ai/decisions/2026-11-26-osdsrc-payload-copy-base-static-policy.md` |
| R004 runner source snapshot | `docs/ai/rules/r004-snapshot-canonical-source-rule.md` |
| dispatch evidence overlay | `docs/ai/decisions/2026-11-30-ps2recomp-dispatch-evidence-overlay.md` |
| crash/FPS parallel mapping | `docs/ai/decisions/2026-11-30-parallel-crash-fps-relay.md`、`docs/ai/decisions/2026-11-30-remote-114-fps-local-crash-parallel-mapping.md` |
| FPS source separation | `docs/ai/decisions/2026-11-30-fps-source-separation-external-review-v3.md` |
| candidate runner fast env | `docs/ai/decisions/2026-11-30-candidate-runner-fast-env-and-fps-priority.md` |
| FPS result crash nonimpedance gate | `docs/ai/decisions/2026-11-30-fps-result-crash-analysis-nonimpedance-gate.md` |
| wakeup notification-first | `docs/ai/decisions/2026-11-30-wakeup-notification-first.md` |
| ntfy priority3 / no-script notification integration | `docs/ai/decisions/2026-12-01-ntfy-priority3-no-script-notifications.md` |
| local build stop threshold relaxation | `docs/ai/decisions/2026-12-01-local-review-build-stop-threshold-relaxed.md` |
| 重量級 build remote 投入と local 用成果物取得 | `docs/ai/decisions/2026-12-01-heavy-remote-build-artifact-policy.md` |
| `.114` resource 確認は同一 SSH 鍵の振り分け接続 | `docs/ai/decisions/2026-12-01-114-same-ssh-dispatch-resource-query.md` |
| ビルド実行経路の使い分け（heavy / normal） | `docs/ai/decisions/2026-12-03-build-route-heavy-vs-normal.md` |
| jump-in 一括禁止の例外ポインタ化（return stub 型の型限定一括を承認） | `docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md` |
| 形状外 138 件は単点維持（追加判断なし）・vendor_fps rebase 承認 | `docs/ai/decisions/2026-12-03-jumpin-batch-answer-fps-rebase.md` |
| main→vendor_fps 766（現 764）登録行 full rebase 承認（main 側変更なし） | `docs/ai/decisions/2026-12-03-full-766-register-rebase-approval.md` |
| FPS gate run 早期打ち切り（perf 区間確保・壁通過証跡があれば stop、main 系統は対象外） | `docs/ai/decisions/2026-12-03-fps-gate-early-stop.md` |
| FPS ランナーは通知原則の例外（その5）: run 中に status/log を能動確認し、目安2点充足で remote stop | `docs/ai/decisions/2026-12-03-fps-runner-notification-exception.md` |
| FPS の次工程は main run 待機中に perf 窓比較設計を進める（その6・DriveReview Stage3 項目5 は前提にしない） | `docs/ai/decisions/2026-12-03-fps-perf-window-comparison-design.md` |
| FPS 改善は main dispatch tree 統合を前提とし、pure speed / nonimpedance gate は main admission として扱う（その8） | `docs/ai/decisions/2026-12-03-fps-main-integration-admission-gate.md` |
| 長時間ジョブ投入は turn を保持せず status / 通知で拾う（その11） | `docs/ai/decisions/2026-12-03-long-job-turn-release.md` |
| 長時間ジョブ投入は detached launcher でターン手放し（その12） | `docs/ai/decisions/2026-12-03-background-process-start-detached-launch.md` |
| AGENTS.md の task/blocker 状態列挙を恒久定数・ポインタ運用へ是正（その14） | `docs/ai/decisions/2026-12-03-agents-state-enumeration-correction.md` |
| AGENTS.md 構造再設計（その17・その16を吸収） | `docs/ai/decisions/2026-12-03-agents-structure-redesign.md` |
| 主線採取スクリプト GPU GS 化: tmp/ 前提の訂正（削除でありアーカイブではない・移動先なし）＋正典スクリプトが tmp/ にのみ存在するリスク（tools/ 移転の要否は判断待ち） | `docs/ai/decisions/2026-12-05-main-capture-gpu-switch-tmp-premise-correction.md` |
| 主線採取スクリプト tools/ 移転（正典の所在移行・9 スクリプト・tmp/ 残置・AGENTS.md 101 行不整合報告） | `docs/ai/decisions/2026-12-05-main-capture-scripts-migrate-to-tools.md` |

## タスク管理の呼び出し（正典）

呼び出しは PATH 登録済みの `task_manager`（`bin/task_manager.cmd` 経由）で行う。正典は `bin/` に1本のみで、プロジェクトごとにコピーは持たない。`--root` はトップレベル引数のためサブコマンドの前に置く。

```text
task_manager --root <project-root> add --slug <short-name> --title "<タスク名>"
task_manager --root <project-root> update --task <YYYY-MM-DD-short-name> --status 進行中 --next-action "<次の作業>"
task_manager --root <project-root> end --task <YYYY-MM-DD-short-name>
task_manager --root <project-root> receive --file "<リモートタスクファイルのパス>"
詳細な選択肢は各サブコマンドの --help で確認する（例：task_manager receive --help）。
```

- `add`: タスクファイルスケルトン作成と `current-task.tsv` 参照行追加
- `update`: タスクファイルの Status / Next Action 行と tsv 列の更新
- `end`: Status を完了へ更新し、tsv 参照行を削除
- `receive`: リモートタスクファイルを `docs/ai/tasks/` へ受領登録（登録成功後にのみソースファイルをゴミ箱へ送る）

## 1エントリ1ファイル方式

`decisions/`、`known-issues/` は各エントリを個別ファイルとして保持する。

### ファイル名規則

| ディレクトリ | 命名規則 | 例 |
|-------------|---------|-----|
| `decisions/` | `YYYY-MM-DD-short-name.md` | `2026-11-26-provisional-architecture-b-with-gates.md` |
| `known-issues/` | `KI-YYYYMMDD-NN-short-name.md` | `KI-20261126-02-ps2recomp-determinism-gaps.md` |

### ファイル内容形式

各ファイルは簡潔な Markdown で記述する。必須フィールドは `## ` タイトル行のみ。

**decisions/**: Date / Decision / Reason / Rejected Alternatives（任意）/ Impact（任意）

**known-issues/**: Date / 症状 / 原因 / 影響 / 修正方針

**tasks/**: Status / Date / Backlog（該当時）＋ 意図・背景・調査結果 / 変更内容・Verification・完了時 Memory Bank 操作チェックリスト

## アーカイブルール

ステータスは**フォルダの場所**で判定する（folder = status）。

- `known-issues/`: 解決時にファイルを `known-issues/archive/` へ `mv`（1回のみ・ワークフロー手順）
- `decisions/`: 作成後は不変。修正が必要な場合は新ファイルとして追加し旧ファイルの冒頭に `**Superseded by**: <新ファイル名>` を追加
- バッチクリーンアップ（新規タスク開始時に実行）: `python bin/archive_memory_bank.py`（dry-run 既定・`--apply` で反映）。`tasks/` は tsv 未参照 AND mtime 14 日以上で `tasks/archive/` へ `mv`、`tmp/` は 7 日以上更新なしを削除。本プロジェクトで正典 bin を参照する場合は `--root` を使う
- アーカイブ操作は `kilo-safe-remove` / `kilo-safe-rmdir` 経由（**Windows ゴミ箱へ**・復元可能）。ファイル内容の編集・書き換えは行わない（`current-task.tsv` の行削除のみ例外）
- **アーカイブ・削除されるファイル（`tasks/`、解決済み `known-issues/`、`tmp/`、`scratch/`）を正典として引用しない。** 恒久事実・判断・手順は `reference/`・`rules/`・`decisions/`・`docs/*.md`・`tools/analysis/` へ書き、そこへポインタを張る。重要な情報は `AGENTS.md` 本文へ直接記載する。規則: `docs/ai/rules/canonical-pointer-rule.md`。検査: `python tools/analysis/agents_pointer_check.py`

## 中断からの復帰

1. `docs/ai/current-task.tsv` を読む
2. `git status` / `git diff` を確認する
3. 最後に記録されたテストの状態を検証する
4. `current-task.tsv` の `next_action` から作業を続ける
5. 明確に指示されない限り、既存の変更を破棄しない
