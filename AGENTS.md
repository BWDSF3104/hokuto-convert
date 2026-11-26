# HokutoConvert

PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』（SLPM-66660 / 廉価版 SLPM-66941）の対戦部分を Windows ネイティブアプリとして再現し、ロールバックオンライン対戦まで実現するための調査・開発プロジェクト。

## 共通規約

言語・分かりやすい説明・実装開始ゲート・ターミナル安全・コマンド実行ルール・正典ツール（`bin/`）・コード検証の共通条・Memory Bank 運用・Git 規約は global 正典 `AGENTS.md`（`C:\Users\fujim\.config\kilo\AGENTS.md`）を参照。このファイルにはプロジェクト固有項目のみ記載する。

## フェーズと実装ゲート（本プロジェクト固有）

- Phase 00〜05 は調査フェーズ。ここで許可される作成物: `docs/`、`research/`、`tools/` 内の解析スクリプトと解析報告、`docs/ai/` の記録。
- **Phase 06 以降（ゲーム本体・ランタイム・ネットコードの本実装）は、ユーザーの明示的な実装開始指示があるまで開始しない。** 方式選定（Phase 05）まで大規模実装に進まない。
- 各 Phase は客観的な完了条件とテスト結果を要求する。ビルド成功だけで完了扱いしない。
- ゲート条件: Phase 02 で PS2Recomp の適合性が低ければ無理に採用しない。Phase 08（決定論的シミュレーション・状態保存復元）の合格前にオンライン対戦の本実装へ進まない。

## 入力データと著作権境界

- 原作 ISO・PS2 BIOS・抽出素材はリポジトリに含めない。ユーザー指定のローカルパス（`external/` は .gitignore 対象）から読み込む。待受パスは `docs/ai/reference/external-input-paths.md`。
- PS2Recomp が生成する C++（原作実行コードの派生物）もリポジトリへコミットしない。コミットするのは解析設定・報告・独自実装コードのみ。
- 公開・配布前に著作権・商標・素材の利用許諾を確認する（技術的実現性とは別に扱う）。

## コード検証（本プロジェクト）

- Python 解析スクリプト変更後: `python <script.py>`
- PowerShell スクリプト変更後: `pwsh -NoProfile -File <script.ps1>`
- C++ 実装開始後（Phase 06〜）: CMake/Ninja の build・`ctest`。具体的なプリセット名は Phase 06 開始時に確定して本ファイルへ追記する。
- 決定論性テスト（Phase 08）: 同一初期状態＋同一入力列で状態ハッシュ一致を検証。合格まで対戦の本実装を進めない。

## 実行環境・ビルド運用（本プロジェクト固有）

- PCSX2 を調査に使う場合は、ローカルエージェントが GPU を占有しているため GPU アクセラレーションやハードウェアレンダリングを有効にしない。CPU/software レンダリングで動作させる。詳細: `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md`。
- PS2Recomp や `ps2EntryRunner` の再ビルド、runner 実行のような長時間コマンドは foreground で待たず、Kilo の `background_process` の `start` で開始する。監視で待機せず、完了確認は後で `status` / `logs` / `scratch/` のログで行う。詳細: `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md`。
- ユーザーが示したやり方の指示（例: PCSX2 CPU-only、ビルド待機禁止）は `docs/ai/decisions/` に記録し、本ファイルから導線化する。

## 静的解析環境 Ghidra / PS2 Emotion Engine（本プロジェクト固有）

- 導入済み: Ghidra 12.2 + Eclipse Temurin JDK 25.0.5.1+2 + ghidra-emotionengine-reloaded v2.1.39。置き場所は `S:\AppS\Ghidra_PS2`（プロジェクト外）。グローバル `PATH` / `JAVA_HOME` は未変更で、`JAVA_HOME` は起動スクリプトがプロセス内でのみ設定する。
- 使い方（起動・headless 手順・自作スクリプト一覧・つまずく点）の正典は `docs/ai/reference/ghidra-ee-environment.md` 1 本。プロジェクト内にメモコピーを作らない。
- 選定根拠と環境分離の方針: `docs/ai/decisions/2026-11-26-ghidra-ee-analysis-environment.md`。導入と検証結果: `docs/ai/tasks/2026-11-26-ghidra-ee-analysis-env.md`。
- 対象 ELF（`scratch/extracted/SLPM_666.60`）は読み取り専用。Ghidra の解析結果・プロジェクト・報告は `S:\AppS\Ghidra_PS2\projects` と `S:\AppS\Ghidra_PS2\work` に置き、リポジトリへコミットしない。
- 既存 PS2Recomp 環境（`scratch/build/PS2Recomp`・`ps2_analyzer`・`ps2EntryRunner`）と生成 C++ は Ghidra 側から変更しない。Ghidra は補完であり置換ではない。
- Ghidra の出力は推定として扱い、命令・アドレス・参照関係との照合を経てから確定扱いにする。特に syscall 名・関数境界・decompiler の変数名は単独で正解としない。
- Ghidra MCP は未導入。判断記録は `docs/ai/tasks/2026-11-26-ghidra-ee-analysis-env.md` の MCP 節。再評価条件を満たすまで導入しない。

## 記録の規約（本プロジェクト固有）

- 調査タスクは R001〜R010 に対応する `docs/ai/tasks/` のタスクファイル 1 本ずつ。統合結果と方式選定は `docs/RESEARCH_RESULTS.md`。
- 解析結果は「確定（一次情報・実測で確認）」「推測（未確認）」を明示的に区別する。未解析値を仮の数値で埋めて完成扱いしない。
- 原作の技・判定データは攻略資料と実測の照合で確定値を作る。出典を必ず併記する。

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
├── .gitignore
├── docs/
│   ├── PROJECT_SPEC.md        # 開発仕様書（暫定 v0.1・正典）
│   ├── ARCHITECTURE.md        # 方式比較と暫定アーキテクチャ
│   ├── RESEARCH_RESULTS.md    # R001〜R010 統合結果と方式選定
│   ├── RECOMPATIBILITY.md     # PS2Recomp 適合性評価
│   ├── GAME_MECHANICS.md      # ゲーム仕様データベース（確定/推測を分離）
│   ├── GRAPHICS.md            # 高画質化方針
│   ├── NETWORK.md             # ロールバック/GGPO 要件
│   ├── TEST_STRATEGY.md       # 検証戦略
│   └── ai/                    # AI Memory Bank（1エントリ1ファイル世代）
│       ├── current-task.tsv   tasks/（+ archive/）  decisions/
│       ├── known-issues/（+ archive/）  reference/  rules/  tmp/
│       ├── backlog.md  architecture.md  memory-bank-guide.md  workflows.md
├── research/
│   ├── iso/  elf/  ps2recomp/  pcsx2/  atomiswave/  reports/
│   └── extracted/             # 抽出素材（gitignore・リポジトリ外）
├── tools/                     # 解析ツール（iso-analyzer 等。Phase 01〜で追加）
├── external/                  # ISO・BIOS 等の外部入力置き場（gitignore）
├── scratch/  output/          # 作業用（gitignore）
└── src/  data/  tests/        # Phase 06 以降に作成（未作成）
```
