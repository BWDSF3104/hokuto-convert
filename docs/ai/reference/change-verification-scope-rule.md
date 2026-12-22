# 変更のたびに検証範囲を導出する手順（恒久規約・2026-12-22）

## 目的

検証項目を 1 つ足すだけでは、次に別の項目が抜ける。生成物切替・既定ON化・generator 変更のたびに、**変更面から検証範囲を導出する手順そのもの**を必須とする。由来は unify `0738079b` 回帰: スタブ差分 100 件と再エントリ case 欠落 165 関数が harness だけの検証を通り、battle 成立（`inBattle=0`）は 2-seat verify で初めて発覚した（§6.116）。検証項目の欠落は項目追加で塞がず、手順で塞ぐ。

## 手順

1. **変更面（壊れ得る場所）の列挙**: 変更の性質から「何が変わり得るか」を先に洗い出す。生成物切替・generator 変更では最低限以下を必ず含める:
   - 生成物の形状（関数数・noinline・呼び出し形状・checkpoint 挿入）
   - スタブ（`ps2_stubs::` 置換の有無と内訳）
   - 再エントリ（`switch (ctx->pc)` の case 充足・ラベル）
   - scene 遷移・battle 成立（セッション層の遷移条件）
   - 決定論（seat 間・同一生成物内）
   - ロールバック（save/load・delta/full・burst）
   - 性能（step/save/load の p50/p95）
   - 表示（GS 出力・描画）
   - 入力・状態保存/復元・スケジューラ・IOP・音声・セッション/ネットワーク・既定値/フラグ
2. **検証手段への対応付け**: 列挙した各項目に静的差分・harness・battle 成立ゲート・judge 決定論・実セッション・性能 A/B・画面確認などの検証手段を対応付ける。**検証手段のない項目があれば、切替前に検証手段を作るか、未検証として明記してユーザーに判断を仰ぐ。未検証のまま「確認済み」と報告しない。**
3. **説明不能な差分の扱い**: 差分・結果に説明できないものがあれば、その項目を「候補」として残したまま次工程へ進まず、因果特定か切り戻しで閉じる（fail-fast）。
4. **記録**: 列挙した変更面・対応付けた検証手段・結果をタスク文書に残し、投入順序表（`docs/ai/reference/generated-switch-gate.md`）の手順に組み込む。

## 検証対応表（生成物切替の標準例）

| 変更面 | 検証手段 |
|--------|---------|
| 生成物の形状・noinline・checkpoint | `tools/analysis/generated_equiv_gate.py`（等価性差分） |
| スタブ | 同上（スタブ集合 hard gate）＋ `gen_unify_verify.py` |
| 再エントリ | 同上（case 充足 hard gate）＋ `apply_entry_case_augment.py` |
| scene 遷移・battle 成立 | 2-seat verify → `verify_battle_established.py`（`inBattle=1`・step/save/load n>0・checksum >0） |
| 決定論 | `checksum_seat_compare.py`（seat 間 mismatch=0・battle 成立後） |
| ロールバック | harness delta/full（`rb-harness-114`／`rb-harness-full-114`） |
| 性能 | 同レシピ step p50/p95 の A/B（judge のみ） |
| 表示 | Playwright/画面確認（`docs/ai/rules/playwright-confirmation-rule.md`）または実セッション目視 |
| 状態保存/復元・IOP・音声 | `PS2X_SAVE_PROFILE`／`PS2X_LOAD_PROF` の同レシピ比較＋harness |

## 実例: unify `0738079b`（§6.116）

- 当時の検証は harness のみで、変更面の列挙がなかった。スタブ・再エントリ・battle 成立は列挙されず、検証手段もなかった。
- 本手順で列挙していれば「スタブ」「再エントリ」「battle 成立」が必ず含まれ、等価性差分ゲート（スタブ集合・case 充足）と battle 成立ゲートが切替前に FAIL を出していた。
- 修正版はスタブオーバーレイ＋case 補完で等価性差分ゲート PASS（`--allow-count-drift` 明示）・dev precheck 通過後に judge→harness→battle 成立→決定論の順で検証する。

## 適用範囲

生成物切替・既定ON化・generator 変更に必須。runtime／ホスト側の既定ON化でも、変更面の列挙（1）と検証手段の対応付け（2）は同様に適用する。
