# 生成物切替ゲート（恒久手順・2026-12-22）

生成物（`ps2xRuntime/src/runner/generated` の 17 parts）を切り替える作業の必須ゲート。由来は unify `0738079b` 回帰: スタブ差分 100 件と再エントリ case 欠落 165 関数が harness を素通りし、2-seat verify で初めて `inBattle=0` が捕まった（§6.116）。本手順は既定ON化・生成物切替・generator 変更のたびに適用する。

## 投入順序（fail-fast・順序の省略不可）

0. **検証範囲の導出**（必須・`docs/ai/reference/change-verification-scope-rule.md`）: 変更面（壊れ得る場所）を列挙し、各項目に検証手段を対応付ける。検証手段のない項目は切替前に手段を作るか、未検証として明記してユーザー判断を仰ぐ。未検証のまま「確認済み」と報告しない。
1. **等価性差分ゲート**（切替前・必須）: `python tools/analysis/generated_equiv_gate.py <new_dir> <baseline_dir>`。関数集合・スタブ集合・再エントリ case 充足・noinline 件数を hard gate し、checkpoint_due／direct-call 件数のドリフトは `--allow-count-drift "<理由>"` の明示が必要。**説明できない差分が 1 件でもあれば切替を止める**（「候補」として残したまま次工程へ進まない）。
2. **変換 precheck**: 対象 part ごとに `transform_precheck.py` → `smoke_compile_part.ps1`（`docs/ai/rules/transform-precheck-rule.md`）。
3. **dev precheck**: `ninja_main_dev_noltcg.ps1 -Mode build`（`background_build.ps1 start` 経由）。
4. **judge ビルド**（`.114`・`unified-release-ltcg-judge-114`）: manifest（vendor head・generated hash・flagcheck）実確認。
5. **harness ゲート**: `rb-harness-114`（delta）＋ `rb-harness-full-114`（full）。exit 0・全 depth サンプル・`first_mismatch_frame=-1`（`tools/rollback_gate/README.md`）。
6. **battle 成立ゲート**: 2-seat オンライン verify（`unify-verify-114` 等）→ `python docs/ai/tmp/verify_battle_established.py <seat1_err.log> <seat2_err.log>`。`inBattle=1`・step/save/load `n>0`・`[ggpo:state-checksum]` >0 を必須とする。harness PASS だけではセッション層の battle 未成立を検出できない。
7. **決定論ゲート**: `python docs/ai/tmp/checksum_seat_compare.py <seat1> <seat2>` で seat 間 mismatch=0（battle 未成立時は checksum が 0 件になるため、6 を先に通す）。
8. **性能比較**: 同レシピの step p50/p95 を基準生成物と比較し、悪化がないことを確認。
9. **既定化の判断**: 1〜8 すべて PASS した上で、既定化は都度ユーザー判断。

## 既定ON化（env 既定変更）の位置

生成物切替と同様に step 0（検証範囲の導出）から適用する。`PS2X_PAGE_DIFF_BASE` の既定ON化は、page-diff 再測（`pagediff-remeasure-off-114` → `-on-114`・同レシピ・load n≥100・base n≥30／seat・seat mismatch=0・ON の base avg／load p50 が OFF より低いこと）を先に合格させてから判断する。脚本・profile は投入可能状態（§6.117）。page-diff 再測は unify 修正の全ゲート合格後に投入する。

## 実証（2026-12-22）

- `d69fed95`（stage 1）vs 自身: **PASS**（functions 5,599・noinline 1,767・cases 68,250）。
- `0738079b`（unify・未修正）vs `d69fed95`: **FAIL**（168 件の説明不能差分: part_000 スタブ集合・noinline +3・case 欠落 165 関数）。
- 修正版（スタブオーバーレイ＋case 補完）vs `d69fed95`: **PASS**（`--allow-count-drift` 明示下・cases +81・direct_calls +49・checkpoint_due +49）。
- 修正版 2 世代（`ps2_syscalls::` スタブも復元・`f2bc5729…`）vs `d69fed95`: **PASS**（cases +1・direct_calls −3・checkpoint_due +1）。内訳は `sub_0010D280`／`sub_0010D290`／`sub_0010D2A0`／`sub_001124C8` の entry エイリアス直接呼び出しが生成器ネイティブの `dispatchGuestBranch` 形になったもの（挙動等価・性能最適化のみの差）で、説明可能な意図的差分として記録する。スタブ種別は `ps2_stubs`／`ps2_syscalls` の 2 名前空間が全てであり、ゲートは両方を hard gate する。
- 修正版 1 世代（`838515bf…`・`ps2_syscalls::` 未復元）相当 vs `d69fed95`: **FAIL**（現行ゲート・スタブ集合 hard gate・exit 1）。当時は `ps2_syscalls` 未判定で PASS 扱いだったため、ゲートの判定対象を全スタブ種別に拡張することが恒久対策である。

## 関連

- 静的検証の補助: `docs/ai/tmp/gen_unify_verify.py <parts_dir> [template_dir]`（noinline・スタブ件数・case 充足）。
- unify 修正設計: `docs/ai/reference/unify-fix-design.md`。
- harness／battle 成立ゲートの詳細: `tools/rollback_gate/README.md`。
- 二分手順（回帰発生時）: `docs/ai/reference/unify-battle-bisect-procedure.md`。
