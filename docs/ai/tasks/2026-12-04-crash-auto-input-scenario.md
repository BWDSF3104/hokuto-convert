# 自動キー入力シナリオ段階拡張（タイトル放置以外）

**Status**: 進行中（Stage 0〜3 設計作成済み、run未実施）
**Date**: 2026-12-04
**Next Action**: main jump-in 検証 run 終端後に Stage 0 入力受領確認用短時間 run 手順を実施

## 意図 / 背景

クラッシュ調査の自動実行はタイトル画面放置／アトラクト観察中心で、スタート入力→メニュー遷移→キャラ選択→試合開始→試合中入力へ進む準備が不足している。KI-20261128-17 が入力受領未確認を壁にしているため、まず入力届出を確認し、その後に段階的な自動入力シナリオを定義する。主線 jump-in cycle と競合させず、ローカル runner は1本ずつ、実行中 run の終端判定を優先する。

## 調査結果 / 変更内容

- **jump-in 自動操作システム設計（2026-12-08・設計のみ）**: `docs/ai/reference/jump-in-auto-operation-design.md` を作成。タイトル→キャラ選択→対戦→アーケード進行の自動操作を 7 項目（全体像／状態検出／入力シーケンス／既存 auto-input との関係／jump-in 調査連携／対戦モードの扱い／停止条件）で設計。確定事実（scenario provider 単一マスク制限・HID port 対応・状態検出未実装）と提案・未確定を分離。実装は設計確定後のユーザー指示待ち。長時間の自動操作 run のみ stall root cause（KI-20261208-37）解消が前提（観測短 run は前記訂正により stall 解消前から実施可）。
- **観測 run 実測（2026-12-08・.104 ローカル・`scratch/runs/observe_*`）**: 無入力 baseline = アトラクト（vblank 0-5014 安定・frame.png 取得）。START 連打（27・target 8000）= 対戦シーン＋ポーズメニュー（**scenario 入力がゲームに届くことを確認**・対戦中 START = ポーズメニュー）。START×3（1500/2500/3500・target 5000）= キャラ選択/VS 画面（KENSHIRO）。START×3+RIGHT = 同一画面・RIGHT でキャラ変化なし（方向移動はインタラクティブメニューで未実測）。設計書 §5 観測結果＋§10 に反映済み。診断計装 dump ハング（StackWalk64/dbghelp・observe_baseline_1 で検出）は context-only 版に修正・observe_baseline_2 で dump 完走検証。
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
