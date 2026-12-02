# Review 巨大 head 自己ループ（0x2900c0）と table 再付着方針

作成日: 2026-12-02
状態: 採用（単点修正実施・方針は backlog 恒久課題の強化）

## 現象（run2 実測 + 画面確認）

- `review_combined_grouped_ninja_run2`: tick 4560〜27840 で `pc=0x2900c0` 一定（ra=`0x1cab54` 不変）、`dma=1 gif=1 activeThreads=2`、missing-target 0 件。ユーザー画面確認: ランナー画面に何も映らない。
- 比較（main 側通常クラッシュ調査 source・diag127 run）: 同 tick5040 で `pc=0x297d98`、`dma=5586 gif=5586 activeThreads=4`、`dispfb1=0x80000001400`（表示転送稼働）。
- 判定: クラッシュではなく boot 段階のループ停止。GS 描画段階へ到達していないため画面空白。

## 原因連鎖（全て一次情報で確定）

1. review 側 table `[409646] = FUN_001cc430_0x1cc430; // 0x2900c0`（巨大内部 pc の fan-in 計 196,509 行が head を参照）。
2. head body（part_006:112744・`Address: 0x1cc430 - 0x1cc43f`）は switch 無し。entry 0x2900c0 で呼ばれると 0x1cc430 線形実行: `addiu $v0,1` → `j func_2900C0`（delay `sw $v0,-0x7BB4($gp)`）→ `dispatchGuestBranch(0x2900C0)` → table で再び head → **無限自己ループ**。每反復で `$v0=1` を `gp-0x7BB4=0x2FC4BC`（record manager 領域 0x2FC4C0 側）へ書き込む guest state汚染を伴う。
3. guest 実コード: `0x2900c0: 0x3e00008 jr $ra`（巨大 end 0x2900c7 の関数終端）。caller は 0x1cab4c `jal func_2900C0`（delay `addiu $a0,3`・ra=0x1cab54）。正しくは即 return するだけの呼び出し。
4. main 側同一 slot: `[409646] = sub_002900B0_0x2900b0; // 0x2900c0`。`sub_002900B0`（part_014）は `case 0x2900c0u: goto label_2900c0` と `// 0x2900c0: jr $ra` を含み、return が実行されて boot が進行する。
5. review の分割生成物には正しい body が存在する: `FUN_001cc430_gap_0x2900b8_0x2900b8`（`0x2900b8-0x2900c7`、switch に `case 0x2900c0u`、`label_2900c0: jr $ra`）。欠落は (a) table が head 参照のまま、(b) review header に gap 系 prototype が 1 本も無い（6842 本全て head/通常関数）。

## 実施（単点修正・機構検証）

- `register_functions.cpp` `[409644..409647]`（0x2900b8/0x2900bc/0x2900c0/0x2900c4）を `FUN_001cc430_gap_0x2900b8_0x2900b8` へ差し替え（行置換。head 参照は残さない）。
- candidate file `scratch/r004_candidates_review_combined_grouped_loopfix1.txt`（verdict=REGISTER_BLOCK_ENTRY・source=runtime_tick_loop_analysis）。post-audit `verdict=PASS total_problems=0`（switch/case/label・range・slot 全て一致）。
- prototype `FUN_001cc430_gap_0x2900b8_0x2900b8` を header 6380 行目へ注入（apply 脚本経由）。
- 脚本恒久修正（この日の 2 件目）: apply の `header_re`/`proto_re`/`reg_anchor_re` が `[0-9A-Fa-f]+` で gap 名（`FUN_001cc430_gap_0x2900b8`）に不一致 → plan 空・prototype 0 報告。`[0-9A-Za-z_]+` へ修正後 prototype 1 注入を実測。

## 検出手順（恒久・candidate 源の追加）

- `[run:tick]` の pc が複数サンプルで一定 + ra 不変 + missing-target 0 件 → head 自己ループ疑い。
- 手順: table のその pc の comment 行を追う → 参照先 head の body に `j` 先自己循環があるか確認 → pc を覆う gap body（switch case 付き）の有無を確認 → あれば行置換で再付着（audit 必須）、なければ候補記録（生成側欠落として backlog）。
- ループ観測は missing-target harvest とは別に、手作成 candidate（REGISTER_BLOCK_ENTRY / REGISTER_FUNC_START）で evidence overlay 系統に乗せる。画面確認（何も映らない）はこの検出のトリガーとして有効。

## 方針

- 巨大内部 pc の entry 問題は単点修正では 196,509 行全体をカバーしない。当面は観測されたループ/missing-target に対して 1 件ずつ再付着する（candidate loop 規則どおり）。
- 恒久解は split 境界に基づく table 再生成（backlog 恒久課題「分割 body 対応の register_functions.cpp 再生成」の runtime 実証）。bulk での head→gap 一括置換は行わない（根拠が per-entry になるまで禁止）。

## 関連

- `docs/ai/tasks/2026-12-02-drivereview-stage3-split-compare.md` 項目5
- `docs/ai/reference/r004-dispatch-candidate-loop.md` Review candidate loop 運用
- `docs/ai/backlog.md` P0「Stage3 combined 生成パイプラインの恒久修正2件」
- 比較 source: `scratch/vendor/.../register_functions.cpp`（slot 409646）・`scratch/vendor/.../generated/ps2_recompiled_functions_part_014.cpp`
