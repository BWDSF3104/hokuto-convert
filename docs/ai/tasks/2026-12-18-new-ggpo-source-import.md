# 新GGPO版ソース取込（vendor/new-ggpo 配置・third_party 除外・manifest 対応）

**Status**: 進行中
**Date**: 2026-12-18
**Next Action**: commit/push＋報告後 end

## 意図 / 背景

ユーザー決定 2026-12-18（ソース管理）: 正典 `vendor/unified` を上書きせずに、作業中ソース（build/edit ツリー・semantic＋既定化＋flush 修正含む）を「新GGPO版」として main repo へ commit/push 管理する。决定事項: **generated（再コンパイルC++17・register_functions.cpp・ps2_recompiled_functions.cpp・ヘッダ含む）は含め、third_party は除外**（main repo .gitignore の third_party 除外規約は維持）。third_party の上流 SHA256 検証・再取得前提と手順へのポインタを入口ドキュメントに記録し build 時に迷わないようにする。除外は ISO・抽出アセット・ビルド生成物のみ（ソース必須・秘密情報なし）。完了条件: ドキュメント整合チェック／対象のみ明示ステージで commit＋push 同時／報告（完了件数・総数・取込ファイル数・同一性検証結果・置き場パス）。完了後、性能 probe P2→P1→P3 へ進む。

## 調査結果 / 変更内容

- **置き場**: `vendor/new-ggpo/PS2Recomp`（main repo 追跡・新規）。3ツリー関係: 正典 `vendor/unified`（凍結・pre-semantic・最終同期 b941d5d 2026-12-16 まで・追跡 345）／**新GGPO版**（現行作業ソース・取込 372 ファイル）／作業ツリー `scratch/vendor_unified/PS2Recomp`（別 nested repo・push 禁止・build/edit 元）。同期方向: scratch → vendor/new-ggpo（マイルストーン時）。**改修は新GGPO版側・正典と混ぜない**。vendor/unified への同期はユーザー決定 2026-12-18 で見送り（凍結）。
- **取込**: `robocopy scratch\vendor_unified\PS2Recomp vendor\new-ggpo\PS2Recomp /E /XD .git third_party` → **372 ファイル / 120.83 MB / exit 1（成功）**。除外: `.git`・`third_party`（383 = ggpo 5 + pcsx2gs_ref 378・ユーザー決定）・ビルド生成物（作業ツリーに 0 件あることを事前確認）。中間コピーなし（直接取込・整理対象なし）。
- **.gitignore（2層）**: 新GGPO版内 = ビルド生成物のみ除外に差し替え（作業ツリー版の `src/runner/*` blanket ignore・生成ヘッダ除外を撤廃）。main repo = negation 4 行追加（`!vendor/new-ggpo/PS2Recomp/ps2xRuntime/src/runner/generated/`・`register_functions.cpp`・`ps2_recompiled_functions.cpp`・`ps2xStudio/external/`＝上流 Font アセット 2 ttf が `external/` 規則に引っかかるため）＋ `vendor/**/third_party/` 除外規約維持。
- **manifest 対応**: 上流ベース = nested repo ルート ccc1655（ran-j/PS2Recomp #359・2026-11-24）＋自前 **97 コミット**（ccc1655..b446f36・改変 107 ファイル A38/M69）。改変ごとの理由/差分/決定論影響/切り戻し = nested コミットメッセージ＋decisions/tasks（主要採用: C1 0ab0a64／#2a 8d2feaa／semantic 既定化 b446f36）。旧 patch レコード `tools/analysis/patches/ps2recomp-scratch-modifications.patch`（2026-12-03）は semantic 前で stale → 新GGPO版スナップショットが再構築用途の役目を引き継ぐ（memory-bank-guide の pointer は scratch 環境再構成向けとして有効）。詳細 = `docs/ai/reference/vendor-new-ggpo.md`。
- **入口ドキュメント**: `docs/ai/reference/vendor-new-ggpo.md` 新設（位置づけ・正典との関係・third_party 復元手順＋SHA256 検証ポインタ・manifest・build 注意）。AGENTS.md「現行ソースツリー（宣言）」更新（新GGPO版の位置づけ・正典凍結・同期方向・third_party ポインタ）。memory-bank-guide 索引エントリ追加。AGENTS.md :133「現在地」4点訂正（決定1・write-protected 承認済: 既定新形式／scope 裁定確定／条件2 rollback PASS／採用確定＋既定化）。
- **AGENTS.md 他 stale 検索（決定1）**: :59（env ゲート既定 OFF 原則＋既定化都度判断）＝一般原則として stale ではない（semantic 既定化はユーザー決定済の例外）／:75（既定判定 exe = 正典 build ツリー）＝build 管理の別件として stale ではない／:143（gitignore 落とし穴注意）＝有効。
- **archive_memory_bank.py**: dry-run 実施（150 action planned・0 error・tmp は 7 日以内全 keep）。apply は staging 154 path となるため本コミット（対象のみ明示ステージ）と混在させず別衛生活動へ延期。
- **task**: semantic タスク（2026-12-17-semantic-state-extraction-probe）を end（既定化完了・回帰全項目 PASS・AGENTS.md 承認済）。本タスクを add。

## Verification

- robocopy exit 1（成功）・取込 372 ファイル（期待値 755−383 third_party と一致）。
- ignore 検証: `git check-ignore -v`（generated part/register_functions/Font ttf/生成ヘッダ = 非除外・third_party = 除外維持）＋ `git add -n vendor/new-ggpo` = 372 行（全ファイル追跡可能）＋ `git status --ignored` = 0 件。
- 同一性検証（`docs/ai/tmp/import_verify_newggpo.ps1`）: src/dst = 372/372・only_in_src=0・only_in_dst=0・len_diff=1（`.gitignore` = 意図的差し替えのみ）・**SHA256 比較 371 ファイル mismatch 0**・代表ハッシュ 4件（semantic_state.cpp / ggpo_session.cpp / generated part_000 / register_functions.cpp）all SAME。
- `python tools/analysis/agents_pointer_check.py`: result=OK（checked=60・archive_bound_refs=0）。
- commit＋push: 本コミット（対象のみ明示ステージ・push 同時）。結果は git log で確認。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
