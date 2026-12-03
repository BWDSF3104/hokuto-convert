# return stub 型 jump-in 欠落のバッチ適用許可（2026-12-03）

**Status**: 決定（ユーザー指示）
**Date**: 2026-12-03
**Slug**: 2026-12-03-return-stub-jumpin-batch-approval
**Supersedes**: `docs/ai/decisions/2026-12-02-review-line-closure.md` の「jump-in 系統の一括登録禁止」のうち、本 decision の形状条件に合致する return stub 型に限る部分（他型・一括再生成に対する禁止は有効のまま）。

## ユーザー決定（指示の要旨）

- 対象は「return stub 型」の未登録 jump-in 先に限る。形状条件:
  - 対象 stub 関数の範囲内にある
  - nop 列の末尾の `jr $ra` を指す target である
  - 追加する行は既存の同じ stub 本体への `REGISTER_BLOCK_ENTRY` である
- 静的見積り 180 件／未登録 154 件を出発点とし、適用前に形状条件で対象リストを確定させ、`docs/ai/reference/r004-jump-in-gap-loop.md` の候補表へバッチとして記録する。
- 手順: (1) 実行中の `main_capture_fullenv_8_run`（0x1fd820 検証）の終端を適用前ベースラインとして確定 (2) 全件を一括でテーブルへ追加し通常ビルドで増分 (3) full env 採取 run で検証（判定基準は単点と同じ: state hash 軌跡の整合＝DETERMINISTIC、終端が従来の wall 群を越えて前進＝dma / vblank / 到達 pc） (4) 前進確認できたらバッチ全体を「適用・検証済み」と候補表へ記録 (5) 退行ならバッチを二分探索（半分戻して再ビルド・再 run）で問題行を切り分け、該当行だけ取り消し「棄却」と理由を記録。残りは維持可 (6) 形状条件に合わない候補は従来通り単点サイクル。
- **この一括許可は return stub 型のこのバッチ限り**。他の型・一括再生成には広げない。
- 決定と実施結果（対象件数・検証 run・前進の実測・切り分けの内容）は reference とタスク記録の両方へ残す。

## 形状条件の実装と実測

- 列挙スクリプト: `tools/analysis/r004/jumpin_return_stub_candidates.py`（`--lo 0x1faff0 --hi 0x200220`）。命令コメント語が `0x3e00008`（`jr $ra`）で、直前と同じ範囲内に語 `0x0`（nop）が 1 件以上連続するものだけを対象化。
- 実測（2026-12-03）: `jr_ra_in_range=180` / `unregistered_jr_ra=154` / **`batch_shape_ok_nop_run=16`** / `excluded_no_preceding_nop=138`。
- 除外例の実地確認: `0x1fb504` は `lq $s1,0x10($sp)` / `lq $s0,0x0($sp)` の直後の `jr $ra`（nop 前置なし）＝通常の epilogue で、形状条件外。→ 138 件は単点サイクル側で扱う。
- 対象 16 件（part_008・いずれも nop 前置 1〜3）: `0x1fb9e0` `0x1fc110` `0x1fc300` `0x1fc640` `0x1fc790` `0x1fc960` `0x1fd4e0` `0x1fd550` `0x1fd700` `0x1fd890` `0x1fd8e0` `0x1fe490` `0x1fe5a0` `0x1fe670` `0x1fe6c0` `0x1ffe00`。一覧は `scratch/jumpin_return_stub_list.txt`。
- 適用前の audit（candidate 形式ファイル `scratch/r004_candidates_jumpin_return_stub_batch.txt`）: `candidate_count=16 not_in_register_count=16 total_problems=16 verdict=FAIL`（未登録 16 件＝期待値）。
- dry-run: `[gen] ps2_recompiled_functions_part_008.cpp: +32 edits`（case 16 + label 16）・`[reg] planned new table lines = 16`・`[decl] 0`。
- 副産物: 対象に `0x1fe6c0` が含まれる（partial env 止点として既知・単点候補 `tools/analysis/r004/candidates/r004_candidates_jumpin_1fe6c0.txt` は未適用だった）。バッチで同時に解消される。

## 影響範囲と回帰リスク

- 変更されるのは `scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_008.cpp` の dispatch switch への `case 0x<addr>u: goto label_<addr>;` と `label_<addr>:` の挿入、`register_functions.cpp` への table 行 16 件追加。生成 guest コードの命令列そのものは変更しない。
- リスク: 2026-12-02 の review 系統退行（jump-in case の fall-through 意味変化）と同じ編集箇所へ 16 件を同時に入れる。退行時は二分探索（半分戻して再ビルド・再 run）で切り分け、該当行のみ棄却する。
- 単点サイクルの実績（同一 tool・同一形状の 1 件版）7 件すべてで前進しており、tool と挿入形状は同じ。違いは同時件数だけ。

## 検証計画

- 適用前ベースライン: `main_capture_fullenv_8_run`（0x1fd820 適用後・実行中）。
- 検証 run: `main_capture_fullenv_9_run`（バッチ適用後・full env 正典 env 5 変数のうち DIAG_STOP なし・ダンプ先 `scratch/r013_stall_dump_main_fullenv_9`）。
- 判定: ① state hash 軌跡が run8 と整合（分岐点はバッチの効果が出る点から）② 終端が従来の wall 群を越える（dma/gif 16896 超・到達 pc が 0x1fd820 より後方・frame.png の animation 進行）③ `allocFailCount=0` の維持。

## その26 路線終了（2026-12-04）

- r016 で return-stub 厳密形状（`jr $ra` + nop delay slot）の runtime boundary は 0 件、観測 candidate は非 return-stub `0x1facc0` のみ。
- return stub 一括路線、および選択肢 (C) を含む一括拡大案は「基準未達で終了」とする。
- その25 項目4の提案準備は不要として閉じる。以後の形状外 stub・new missing target は単点サイクルの材料として扱う。
