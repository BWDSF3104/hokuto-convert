# 自動キー入力シナリオ段階拡張（タイトル放置以外）

**Status**: 進行中（Stage 0〜3 設計作成済み、run未実施）
**Date**: 2026-12-04
**Next Action**: main_capture_fullenv_18_run2終端優先後にStage 0入力受領確認用短時間run手順を具体化する

## 意図 / 背景

クラッシュ調査の自動実行はタイトル画面放置／アトラクト観察中心で、スタート入力→メニュー遷移→キャラ選択→試合開始→試合中入力へ進む準備が不足している。KI-20261128-17 が入力受領未確認を壁にしているため、まず入力届出を確認し、その後に段階的な自動入力シナリオを定義する。主線 jump-in cycle と競合させず、ローカル runner は1本ずつ、実行中 run の終端判定を優先する。

## 調査結果 / 変更内容

- 設計正典: `docs/ai/decisions/2026-12-03-crash-auto-input-scenario-stages.md`
- 関連 B1 設計: `docs/ai/decisions/2026-12-03-input-b1-experiment-design.md`
- 関連 observability gate: `docs/ai/decisions/2026-12-03-input7-user-judgment-table.md` §その26
- 現行 host backend の key mapping を `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_pad.cpp:31` 付近で確認。`Enter` は `PAD_START`、`Z/X/C/V` は Square/Cross/Circle/Triangle。
- Stage 0 合格条件を定義した: `PS2X_PAD_FORCE_KEYBOARD=1` / `PS2X_PAD_READ_DIAG=1` で `[padread] btns` 変化と、タイトル→menu相当の画面遷移を同時に確認する。`padread` だけでは本来入力経路の証明にならない。
- Stage 1 以降は vblank 固定 scenario provider を推奨した。runtime 内 synthetic input は game が pad state を消費する確認には有効だが、IOP / padman / scePad2 本来経路の再現証明ではないため、Stage 0 host 入力確認を通してから使う。
- Fixer SIO2 / DualShock 2 full stack 移植は境界として維持。入力変更は単点変更案としてのみ扱う。

## Verification

- 2026-12-03: run18 実行中のため run / build / input injection は未実施。
- 2026-12-03: 設計文書作成と task 登録のみ完了。実装ゲートは Stage 0 run まで保留。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
