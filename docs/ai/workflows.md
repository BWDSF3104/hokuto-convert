# Workflows

## Git Workflow

### Branch Strategy
- `main`: 調査成果・確定した設計・検証済みコード
- Feature branches: `feature/short-description`
- Bug fix branches: `fix/short-description`

### Commit Checklist
Before every commit:

1. **Run verification**（変更内容に応じて `docs/TEST_STRATEGY.md` の該当コマンド）:
   - Python 解析スクリプト: `python <script.py>`
   - PowerShell スクリプト: `pwsh -NoProfile -File <script.ps1>`
   - C++ 実装（Phase 06〜）: `cmake --build build` ＋ `ctest`
2. **Check diff**: `git diff --cached` to review staged changes
3. **Check status**: `git status` to ensure only intended files are staged
4. **Never commit secrets / ゲームデータ**: ISO・BIOS・抽出素材・ビルド生成物（binary/obj/build）をステージしない。**ソースは除外しない** — `runner_sources/generated/` の再コンパイル済み C++17 と `runner_sources/` 手編集ソースは必須ソースで commit・push 対象（ユーザー確定 2026-12-14・`docs/ai/decisions/2026-12-14-push-scope-source-retain.md`）
5. **Write commit message**:
   - Prefix: `feat:`, `fix:`, `docs:`, `refactor:`, `test:`, `chore:`
   - Description in Japanese

### Commit Message Format
```
[type]: [日本語の説明]

[Optional detailed explanation]
```

## チェックポイント規則（本プロジェクト）

- 成功した工程（解析完了・ゲート合格・テスト合格）は即 commit する。
- 失敗した工程は `known-issues/` を記録して commit し、原因分析の結果と分離して保存する。
- 外部依存（PS2Recomp・GGPO 等）を使うコミットでは、使った**コミット SHA**を `docs/RECOMPATIBILITY.md` または `docs/ai/reference/external-input-paths.md` へ記録する。

## Deploy Verification（Phase 12）

1. ビルド成果物が PS2・PCSX2・BIOS 無しで起動すること
2. 対戦 1 試合が完走すること
3. 決定論性・ロールバックの回帰 suite が合格すること
4. 権利関係の確認記録（公開・配布前に必須）
