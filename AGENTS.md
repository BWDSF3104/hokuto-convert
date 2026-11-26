# HokutoConvert

PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』（SLPM-66660 / 廉価版 SLPM-66941）の対戦部分を Windows ネイティブアプリとして再現し、ロールバックオンライン対戦まで実現するための調査・開発プロジェクト。

## 共通規約

言語・分かりやすい説明・実装開始ゲート・ターミナル安全・コマンド実行ルール・正典ツール（`bin/`）・コード検証の共通条・Memory Bank 運用・Git 規約は global 正典 `AGENTS.md`（`C:\Users\fujim\.config\kilo\AGENTS.md`）を参照。このファイルにはプロジェクト固有項目のみ記載する。

## フェーズと実装ゲート（本プロジェクト固有）

- Phase 00〜05 は調査フェーズ。許可される作成物と実際の置き場:
  - 解析報告: `docs/RESEARCH_RESULTS.md`、`docs/RECOMPATIBILITY.md`、`research/iso/`、`research/elf/`、`research/ps2recomp/`、`research/pcsx2/`、`research/atomiswave/`、`research/reports/`（`research/extracted/` は .gitignore 対象）
  - 解析スクリプト: `docs/ai/tmp/*.py`（.gitignore 対象。代表一覧は `docs/ai/reference/guest-heap-allocator-layout.md` §8）
  - 記録: `docs/ai/`（ファイル構成の正典 `docs/ai/memory-bank-guide.md`）
  - `tools/` は現在空（未作成）
- **Phase 06 以降（ゲーム本体・ランタイム・ネットコードの本実装）は、ユーザーの明示的な実装開始指示があるまで開始しない。** 方式選定（Phase 05）まで大規模実装に進まない。ゲート定義の正典: `docs/PROJECT_SPEC.md` §11「開発工程・ゲート」・§14「Kilo Code 自律開発ルール」・§16「最初のマイルストーン（MVP）」、`docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md`、`docs/ai/decisions/2026-11-26-research-phase-iso-gated.md`。
- 各 Phase は客観的な完了条件とテスト結果を要求する。ビルド成功だけで完了扱いしない。検証手順の正典: `docs/TEST_STRATEGY.md` §「Phase 別の検証コマンド」・§「記録」。
- ゲート G1〜G4 の定義と現状の合否: `docs/RESEARCH_RESULTS.md` §9 のゲート指定行、`docs/TEST_STRATEGY.md` §「決定論性 5 試験（Phase 08 ゲート・G3）」・§「ロールバック試験（Phase 09）」・§「状態ハッシュ」。G1 相当の現 blocker: `docs/ai/known-issues/KI-20261126-13-ps2entryrunner-chain-walk-hang.md`、`docs/ai/known-issues/KI-20261126-14-port-heap-limit-0x1f00000-below-game-demand.md`。
- Phase 02 の PS2Recomp 適合性評価: `docs/RECOMPATIBILITY.md`。適合性が低ければ無理に採用しない。

## 入力データと著作権境界

- 原作 ISO・PS2 BIOS・抽出素材はリポジトリに含めない。ユーザー指定のローカルパス（`external/` は .gitignore 対象）から読み込む。待受パスの正典: `docs/ai/reference/external-input-paths.md`。
- .gitignore の該当規則（実ファイル `.gitignore`）: `external/`、`research/extracted/`、`*.iso`、`*.bin`、`*.chd`、`scratch/`、`output/`、`docs/ai/tmp/`、`build/`、`vendor/**/build/`、`imgui.ini`。
- PS2Recomp が生成する C++（原作実行コードの派生物）もリポジトリへコミットしない。生成物の置き場は `scratch/ps2recomp_out_skip/` と `scratch/build/PS2Recomp/`（git 外）。コミットするのは解析設定・報告・独自実装コードのみ。
- 公開・配布前に著作権・商標・素材の利用許諾を確認する（技術的実現性とは別に扱う）。注意事項の正典: `docs/PROJECT_SPEC.md` §17「注意事項」。

## コード検証（本プロジェクト）

- Python 解析スクリプト変更後: `python <script.py>`。現行スクリプトは `docs/ai/tmp/`（git 外）。R010 heap 調査で使う正典スクリプト: `docs/ai/tmp/r010_elf_heap_base.py`、`docs/ai/tmp/r010_elf_malloc_state.py`、`docs/ai/tmp/r006_dump_func_disasm.py`、`docs/ai/tmp/r006_callers.py`、`docs/ai/tmp/r010_gp_slot_refs.py`、`docs/ai/tmp/r010_syscall_wrappers.py`。出力は `scratch/*.txt`。
- PowerShell スクリプト変更後: `pwsh -NoProfile -File <script.ps1>`。
- PS2Recomp / `ps2EntryRunner` の現行ビルドコマンド（Phase 06 前の scratch 運用）: `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner`。生成物: `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe`。パッチ適用範囲の判断記録: `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md`。
- C++ 本実装開始後（Phase 06〜）: CMake/Ninja の build・`ctest`。プリセット名は Phase 06 開始時に確定して本ファイルと `docs/TEST_STRATEGY.md` §「Phase 別の検証コマンド」へ追記する。
- 決定論性テスト（Phase 08・G3）: 手順は `docs/TEST_STRATEGY.md` §「決定論性 5 試験（Phase 08 ゲート・G3）」・§「状態ハッシュ」。既知の決定論性ギャップ: `docs/ai/known-issues/KI-20261126-02-ps2recomp-determinism-gaps.md`。適合性評価: `docs/NETWORK.md`、`docs/ai/tasks/2026-11-26-r009-ggpo-determinism.md`。合格まで対戦の本実装を進めない。
- 検証結果の記録場所: 各タスクファイルの Verification 節（`docs/ai/tasks/`）。コマンド・結果・経過時間を記録し、`docs/ai/current-task.tsv` は canonical `task_manager` で更新する。

## 実行環境・ビルド運用（本プロジェクト固有）

- PCSX2 を調査に使う場合は、ローカルエージェントが GPU を占有しているため GPU アクセラレーションやハードウェアレンダリングを有効にしない。CPU/software レンダリングで動作させる。詳細: `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md`。
- PS2Recomp や `ps2EntryRunner` の再ビルド、runner 実行のような長時間コマンドは foreground で待たず、Kilo の `background_process` の `start` で開始する。監視で待機せず、完了確認は後で `status` / `logs` / `scratch/` のログで行う。詳細: `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md`。
- ユーザーが示したやり方の指示は `docs/ai/decisions/YYYY-MM-DD-<slug>.md` に 1 指示 1 ファイルで記録し、下の表で行を追加する（文言だけの記録は禁止。必ず実ファイルパスを本ファイルから引く）。

| ユーザー指示の内容 | 記録の正典 |
|---|---|
| PCSX2 は CPU/software レンダリングのみ（GPU アクセラレーション無効） | `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md` |
| 長時間ビルド・runner 実行は foreground で待機しない（`background_process` の `start`） | `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md` |
| ISO 受領まで Phase 02 以降をゲートし、調査順序を守る | `docs/ai/decisions/2026-11-26-research-phase-iso-gated.md` |
| ISO・BIOS の待受パスは指定パスから読む | `docs/ai/reference/external-input-paths.md` |
| PS2Recomp は `scratch/` 内の patch 適用に限定し、本家リポジトリは変更しない | `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md` |
| R010 は callback stack 隔離実験まで許可（機能修正は行わない） | `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md` |
| R010 heap 確保失敗は原因特定と修正案提示まで（修正は判断後） | `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md` |
| 方式 B 暫定・フォールバック C・追加候補 D は承認待ち。ゲート G1〜G4 を守る | `docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md` |
| Ghidra はプロジェクト外 `S:\AppS\Ghidra_PS2` に分離し、グローバル環境を変えない | `docs/ai/decisions/2026-11-26-ghidra-ee-analysis-environment.md` |
| `osdsrc` payload copy base は静的方針で扱い推測修正しない | `docs/ai/decisions/2026-11-26-osdsrc-payload-copy-base-static-policy.md` |

## 静的解析環境 Ghidra / PS2 Emotion Engine（本プロジェクト固有）

- 導入済み: Ghidra 12.2 + Eclipse Temurin JDK 25.0.5.1+2 + ghidra-emotionengine-reloaded v2.1.39。置き場所は `S:\AppS\Ghidra_PS2`（プロジェクト外）。グローバル `PATH` / `JAVA_HOME` は未変更で、`JAVA_HOME` は起動スクリプトがプロセス内でのみ設定する。
- 使い方（起動・headless 手順・自作スクリプト一覧・つまずく点）の正典は `docs/ai/reference/ghidra-ee-environment.md` 1 本。プロジェクト内にメモコピーを作らない。
- 選定根拠と環境分離の方針: `docs/ai/decisions/2026-11-26-ghidra-ee-analysis-environment.md`。導入と検証結果: `docs/ai/tasks/2026-11-26-ghidra-ee-analysis-env.md`。
- 対象 ELF（`scratch/extracted/SLPM_666.60`）は読み取り専用。Ghidra の解析結果・プロジェクト・報告は `S:\AppS\Ghidra_PS2\projects` と `S:\AppS\Ghidra_PS2\work` に置き、リポジトリへコミットしない。
- 既存 PS2Recomp 環境（`scratch/build/PS2Recomp`・`ps2_analyzer`・`ps2EntryRunner`）と生成 C++ は Ghidra 側から変更しない。Ghidra は補完であり置換ではない。
- Ghidra の出力は推定として扱い、命令・アドレス・参照関係との照合を経てから確定扱いにする。特に syscall 名・関数境界・decompiler の変数名は単独で正解としない。
- Ghidra MCP は未導入。判断記録は `docs/ai/tasks/2026-11-26-ghidra-ee-analysis-env.md` §「MCP 導入価値の評価（未導入・判断のみ）」（同ファイル 64 行目）。同節の再評価条件を満たすまで導入しない。

## 記録の規約（本プロジェクト固有）

- Memory Bank のファイル構成・更新タイミング・アーカイブ規則の正典: `docs/ai/memory-bank-guide.md`。Git commit / push 手順の正典: `docs/ai/workflows.md`。`docs/ai/rules/` は現在 `.gitkeep` のみ（プロジェクト固有 rule は未作成）。
- 調査タスク R001〜R010 と研究全体のタスクファイル（1 調査 1 本）:
  - `docs/ai/tasks/2026-11-26-hokuto-research-phase.md`（研究全体）
  - `docs/ai/tasks/2026-11-26-r001-ps2recomp-survey.md`
  - `docs/ai/tasks/2026-11-26-r002-iso-analysis.md`
  - `docs/ai/tasks/2026-11-26-r003-elf-analysis.md`
  - `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`
  - `docs/ai/tasks/2026-11-26-r005-pcsx2-debug-bridge.md`
  - `docs/ai/tasks/2026-11-26-r006-asset-formats.md`
  - `docs/ai/tasks/2026-11-26-r007-atomiswave-comparison.md`
  - `docs/ai/tasks/2026-11-26-r008-hd-patch-analysis.md`
  - `docs/ai/tasks/2026-11-26-r009-ggpo-determinism.md`
  - `docs/ai/tasks/2026-11-26-r010-architecture-decision.md`
  - `docs/ai/tasks/2026-11-26-ghidra-ee-analysis-env.md`
  - 完了済みは `docs/ai/tasks/archive/`（現在 0 件）。Status / Next Action の更新は canonical `task_manager`（`docs/ai/current-task.tsv` を直接編集しない）
- 統合結果と方式選定: `docs/RESEARCH_RESULTS.md`（§10 未確定事項・§11 次の実行に必要なもの）。開発仕様: `docs/PROJECT_SPEC.md`。基本設計: `docs/BASIC_DESIGN.md`。暫定アーキテクチャ: `docs/ARCHITECTURE.md` と `docs/ai/architecture.md`。
- 解析結果は「確定（一次情報・実測で確認）」「推測（未確認）」を明示的に区別する。未解析値を仮の数値で埋めて完成扱いしない。分離の実例: `docs/GAME_MECHANICS.md`、`docs/RESEARCH_RESULTS.md` §10、`docs/ai/decisions/2026-11-26-osdsrc-payload-copy-base-static-policy.md`。
- 原作の技・判定データは攻略資料と実測の照合で確定値を作る。出典を必ず併記する。出典一覧の正典: `docs/ai/reference/hokuto-data-sources.md`。
- ローカル issue（`docs/ai/known-issues/`）の一覧:
  - `docs/ai/known-issues/KI-20261126-01-spec-reference-urls-unusable.md`
  - `docs/ai/known-issues/KI-20261126-02-ps2recomp-determinism-gaps.md`
  - `docs/ai/known-issues/KI-20261126-03-release-date-source-conflict.md`
  - `docs/ai/known-issues/KI-20261126-04-hokuto-asset-filenames-missing.md`
  - `docs/ai/known-issues/KI-20261126-05-ps2recomp-tests-msvc-build-failure.md`
  - `docs/ai/known-issues/KI-20261126-06-ps2recomp-output-worker-queue-error.md`
  - `docs/ai/known-issues/KI-20261126-07-ps2entryrunner-boot-reaches-tick-130.md`
  - `docs/ai/known-issues/KI-20261126-08-ps2entryrunner-return-target-zero.md`
  - `docs/ai/known-issues/KI-20261126-09-missing-function-report-cap-hides-callback-sentinel-volume.md`
  - `docs/ai/known-issues/KI-20261126-10-syscall-v1-unresolved-values.md`
  - `docs/ai/known-issues/KI-20261126-11-osdsrc-payload-copy-base-j-target.md`
  - `docs/ai/known-issues/KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md`
  - `docs/ai/known-issues/KI-20261126-13-ps2entryrunner-chain-walk-hang.md`
  - `docs/ai/known-issues/KI-20261126-14-port-heap-limit-0x1f00000-below-game-demand.md`
  - 解決済みは `docs/ai/known-issues/archive/`（現在 0 件）
- `docs/ai/reference/` の正典一覧:
  - `docs/ai/reference/external-input-paths.md`（ISO・BIOS 待受パス）
  - `docs/ai/reference/ghidra-ee-environment.md`（Ghidra 運用）
  - `docs/ai/reference/hokuto-data-sources.md`（データ出典）
  - `docs/ai/reference/guest-heap-allocator-layout.md`（guest heap / allocator 住所・診断観測）
- 未解決一覧（優先度付き）: `docs/ai/backlog.md`。

## R010 G1 blocker（heap 確保失敗 → record manager 未生成）調査の導線（本プロジェクト固有）

続行時に最初に読む正典は `docs/ai/reference/guest-heap-allocator-layout.md` 1 本。他のファイルはすべてそこへ集約するポインタであり、同じ内容をプロジェクト内に重複記載しない。

| 目的 | 正典 |
|---|---|
| 住所・field・層の対応表・診断観測一覧 | `docs/ai/reference/guest-heap-allocator-layout.md` |
| 原因分類（A〜G）・修正案・影響範囲・回帰リスク・検証手順 | `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md` |
| hang の連鎖と実行ログの対応 | `docs/ai/known-issues/KI-20261126-13-ps2entryrunner-chain-walk-hang.md` |
| 移植側 heap 上限 `0x1F00000` と要求終端 `0x1FB1100` の不一致 | `docs/ai/known-issues/KI-20261126-14-port-heap-limit-0x1f00000-below-game-demand.md` |
| R010 タスクの Status / Next Action | `docs/ai/tasks/2026-11-26-r010-architecture-decision.md`（更新は canonical `task_manager update`） |
| 研究全体の統合結果と次の実行項目 | `docs/RESEARCH_RESULTS.md` §10・§11、`docs/ai/architecture.md`「実行時の heap / allocator 層」 |
| 未解決一覧（優先度付き） | `docs/ai/backlog.md` P0 |

- 診断コードの置き場: `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` の `dispatchGuestBranch` 内観測専用ブロック。**scratch 内のみ・git 管理外**。機能コード・guest 生成物・ELF/IRX は変更しない。
- 診断ログ: `scratch/ps2EntryRunner_run*.txt`（git 管理外）。ビルドログ: `scratch/build_r010_*.log`。
- 再ビルドと runner 実行は foreground で待たない（`background_process` の `start` → 完了確認は `scratch/` のログと exe の更新日時/サイズ）。手順: `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md`。
- 観測専用タグと対象住所の一覧は `docs/ai/reference/guest-heap-allocator-layout.md` §7。dlmalloc の top は `[0x2C81E0]`（`0x2C81CC` ではない）。
- この調査で禁止しているもの: heap 容量を根拠なく増やす、初期化順序の変更、callback 強制実行、`sub_001CDD40` の loop 回避だけ、NULL manager を仮オブジェクトで埋める、allocator / runtime の大規模改修、生成済み guest コードの変更。修正実施は `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md` に対するユーザー判断後。

## Project Structure

```
HokutoConvert/
├── AGENTS.md
├── README.md
├── .gitignore                 # 除外規則の実一覧は「入力データと著作権境界」に明記
├── docs/
│   ├── PROJECT_SPEC.md        # 開発仕様書（暫定 v0.1・正典。§11 ゲート §12 R001〜R010 §15 未確定 §17 注意事項）
│   ├── BASIC_DESIGN.md        # 基本設計
│   ├── ARCHITECTURE.md        # 方式比較と暫定アーキテクチャ
│   ├── RESEARCH_RESULTS.md    # R001〜R010 統合結果と方式選定（§9 ゲート §10 未確定 §11 次の実行）
│   ├── RECOMPATIBILITY.md     # PS2Recomp 適合性評価（Phase 02）
│   ├── GAME_MECHANICS.md      # ゲーム仕様データベース（確定/推測を分離）
│   ├── GRAPHICS.md            # 高画質化方針
│   ├── NETWORK.md             # ロールバック/GGPO 要件
│   ├── TEST_STRATEGY.md       # 検証戦略（Phase 別コマンド・G3 決定論性 5 試験・状態ハッシュ）
│   └── ai/                    # AI Memory Bank（1エントリ1ファイル世代）
│       ├── current-task.tsv        # canonical task_manager が更新（直接編集しない）
│       ├── memory-bank-guide.md    # 構成・更新タイミング・アーカイブ規則の正典
│       ├── workflows.md            # git commit / push 手順の正典
│       ├── backlog.md              # 未解決一覧（優先度付き）
│       ├── architecture.md         # 構成図と現状（heap / allocator 層を含む）
│       ├── tasks/                  # 11 本。一覧は「記録の規約」。archive/ は 0 件
│       ├── known-issues/           # KI-20261126-01..14。一覧は「記録の規約」。archive/ は 0 件
│       ├── reference/              # 4 正典。一覧は「記録の規約」
│       ├── rules/                  # .gitkeep のみ（プロジェクト固有 rule 未作成）
│       └── tmp/                    # 使い捨てスクリプト（gitignore）
├── research/
│   ├── iso/  elf/  ps2recomp/  pcsx2/  atomiswave/  reports/
│   └── extracted/                  # 抽出素材（gitignore・リポジトリ外）
├── tools/                          # 空（Phase 01〜で iso-analyzer 等を作成予定）
├── external/                       # ISO・BIOS 等の外部入力置き場（gitignore）
├── scratch/                        # 作業用（gitignore）。PS2Recomp 生成物・ps2EntryRunner・診断ログ
├── output/                         # 生成ファイル出力（gitignore）
├── mc0/  mc1/                      # 空ディレクトリ（git 外・用途未記録）
└── src/  data/  tests/             # Phase 06 以降に作成（未作成）
```
