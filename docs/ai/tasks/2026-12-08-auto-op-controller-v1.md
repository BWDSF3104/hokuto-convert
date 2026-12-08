# 自動操作コントローラ v1 実装（Option A closed-loop フック）

**Status**: 完了
**Date**: 2026-12-08
**Next Action**: ユーザー判断: closed-loop 経路の NON_DETERMINISTIC（press anchor 変動）を豁免（ground-truth 検証のみ）とするか v1.1 per-vblank 検出フック（実装ゲート）にするか

## 意図 / 背景

ユーザー判断（2026-12-08）: コントローラ設計 v1 は実測 3 シーン限定・attract = 観測のみ（Option A 確定）・**サブエージェントで実装開始指示**。設計正典: `docs/ai/reference/auto-op-controller-design-v1.md`（§5.3 Option A・§3 シーン別規則・§6 検証計画）。系統B の状態検出駆動自動操作を additive・env ゲートで実装し、既存 scenario/HID 経路を破壊しないことが要件。

## 調査結果 / 変更内容

**実装（scratch/vendor_unified・additive のみ・削除 0 行・約 190 行追加・コメント英語）**:
- `ps2xRuntime/include/runtime/ps2_pad.h`: `setAutoOpMask(uint16_t, bool)` 宣言＋atomic メンバ（m_autoOpMask/m_autoOpActive）＋readState 私的カウンタ。
- `ps2xRuntime/src/lib/ps2_pad.cpp`: `setAutoOpMask`（release store・:128-134）＋`readState` の auto-op 優先分岐（:333-355・scenario 分岐の前・信頼済みアクション時のみ auto-op マスク優先）＋`kAutoOpLogMax=4096`。
- `ps2xRuntime/src/lib/ps2_runtime.cpp`: `PS2X_AUTO_OP` env ゲート（:4200-4204）＋enum アドレス/stride/シーン定数・press 窓定数（duration 75・interval 300・mask 0xFFF7・:4205-4218）＋R013 サンプル点での scene 検出（getRDRAM で 0x30bfc1 quad 同値クロスクロスチェック・状態機械・setAutoOpMask・`[auto-op]` ログ・:4762-4870）。
- マスク意味 = **優先**（auto-op が信頼済みアクションを持つときのみ auto-op 優先・それ以外は scenario）。OR 合成は窓重なりでの二重押しを避けるため不採用。
- 設計からの逸脱（コードコメント記載）: (1) untrusted 時でも press フェーズならサイクルマスク維持（遷移点の一時的 inconsistency で charselect→battle 停止しないため）、(2) 信頼済み未知 enum（≥3）はフェーズ不変、(3) `status=apply` ログを readState 側に追加（guest 到達証拠・cap 4096）。
- 既存経路: AUTO_OP 未設定時 byte-identical（run N で `[auto-op]` 行ゼロを確認）。

**v1 確定（ユーザー決定 2026-12-08）**: closed-loop 経路の NON_DETERMINISTIC（press anchor 検出 vblank がホストタイミングでぶれる）は決定論の要求から豁免（v1 の目的は ground-truth 検証・G3 の決定論は固定入力でのゲーム本体の話のため豁免しても G3 は弱まらない）。auto-op コントローラ v1 確定。v1.1 per-vblank 検出フックは不実施・再現可能な自動操作シナリオが必要になった時に別タスクで検討。bp_target_2 凍結は既知ギャップとして保留（KI-20261208-38・解析タスクは立てない）。

## Verification

- **ビルド**: `ninja_main_dev_noltcg.ps1 -Mode build` 増分 exit 0（再実行 no work to do）・exe 58,791,936 B @2026-12-08 15:30:04。
- **run F** `autoop_v1_func_1`（AUTO_OP=1＋START×3・target 9000）PASS: enum 0→1@4960（start-press＋apply 行）→2@5319・rdram quad=2・frame=KENSHIRO vs RAOH・reason=target-vblank vblank=9007・crash/stall ゼロ。観察: 対戦中に enum 2→1@6988（reverse-no-input）→2@7867 の発振 → v2 シーン映射候補。
- **run N** `autoop_v1_base_1`（AUTO_OP 未設定・同 scenario・target 5000）PASS: parse entries=3 invalid=0・`[auto-op]` ゼロ・quad=1・frame=charselect・crash/stall ゼロ。
- **run G** `autoop_v1_attract_1`（AUTO_OP=1・scenario 未設定・target 5000）PASS: `[auto-op]` enum=0 observe-idle のみ（注入なし）・quad=0・frame=attract（THOUTHHER デモ）・crash/stall ゼロ。
- **決定論ペア**（PS2X_STATE_HASH=100・2026-12-08）: scenario 経路（AUTO_OP 未設定・target 5000）= common vblank 50 点 `DETERMINISTIC`・`fields_first_diff={}`（非退行成立）。closed-loop 経路（AUTO_OP=1・target 6000）= **NON_DETERMINISTIC**（first diff vblank 5000・ctx/ram/sched 分岐）→ 原因は press anchor（charselect 検出 vblank）が host タイミング依存で run 間で変動 → 設計 §5.2 の「決定論維持」claim は closed-loop 経路で実測により否定。**rules により記録＋報告して停止**・スコープ拡張なし。ユーザー判断待ち: 豁免 vs v1.1 per-vblank 検出フック。
- state hash 比較（auto-op vs observe 系列）は不可（observe 系列は PS2X_STATE_HASH 未設定・hashes=0）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
