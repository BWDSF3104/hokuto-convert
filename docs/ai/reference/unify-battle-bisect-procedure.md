# Generator 一本化（unify）battle 未成立の二分手順

## 発見

- unify 生成物（aggregate `0738079b…`・vendor `e984ebb`・judge `unify_judge_114`・exe 58,752,000B・flagcheck PASS）で harness（delta/full・1200 frames）は PASS するが、2-seat verify（`unify_verify_114`・StateLoadAt 4400・target 8500・mash・ObsChecksum）では両 seat が `loop end frames=8500 inBattle=0`・`[ggpo:timing]` 全カテゴリ `n=0`・`[ggpo:state-checksum]` 0 件。`[state-load] ok=1`・rdram hash は stage 1 と同一（`0xd76f72c411ce136a`）で、load 自体は成功している。
- stage 1（`d69fed95`）・default（`d3641cfe`）の同レシピ verify は `inBattle=1`・step n≈3,000・step p50 3,993/3,992µs（stage 1）／7,078µs（default）。
- 判定は `docs/ai/tmp/verify_battle_established.py`（loop end・inBattle=1・step/save/load n>0・checksum >0）。harness PASS だけでは battle 未成立を検出できない（harness は戦闘スナップショットから `step()` を直接駆動するため）。

## 静的差分（unify `0738079b` vs stage 1 `d69fed95`・live generated には触れず・`docs/ai/tmp/diff_unify_vs_stage1.py`）

- 5,629 関数中: guard/pc のみ差 5,233（`ctx->pc` 行・`eeCheckpointDue(8u)` ガードの有無差）・identical 38・other 311。
- **スタブ差分 100 件（全て part_000）**: stage 1 は `ps2_stubs::` 手書きスタブ（`sceGsResetGraph`／`sceGsSyncV`／`sceDmaSend`／`sceCdRead`／`sceSif*`／`memcpy`／`__kernel_sinf` 等）、unify はフル再コンパイル。3 件の noinline 残差（`sub_00113BB0`／`sub_00113240`／`sub_00112DC8`）もこのスタブ復元差で説明できる。
- **再エントリ case 差分**: part_011/009/010 等で stage 1 が持つ `switch (ctx->pc)` の内点 case が unify に欠落（§6.43 の label/case drift）。内点へ dispatchGuestBranch される経路では unify が `default: break` で関数先頭から実行され得る。
- checkpoint_due 総数 35,413 vs 34,807（+606）は part_000 のみで、スタブ→フルボディ化の副次効果。独立した原因候補ではない。
- direct_blocks 総数 34,807 で一致。function_guard は両者 0。

## 二分順序

各段は dev precheck → judge → `unify-verify-114`（または該当 profile）→ `verify_battle_established.py` の順。`inBattle=1` に戻った段の直前変更が原因。

1. **対照（進行中）**: stage 1（`d69fed95`）復元 judge（`stage1_restore_judge_114`）→ `stage1-verify-114`。`inBattle=1` でなければ verify 脚本・環境側の問題として unify 差分ではなく切り分ける。
2. **part_000 切り戻し**: unify parts のうち part_000 のみ stage 1 版へ差し替え（他 16 part は unify）。`inBattle=1` → part_000（スタブ 100 件＋その副次）が原因。`inBattle=0` のまま → 3 へ。
3. **スタブのみ復元**: unify part_000 内の 100 スタブ関数だけ stage 1 版へ置換（`diff_stub_vs_full.py` の一覧）。`inBattle=1` → スタブ復元が原因で、unify 手順に「再生成後にスタブ置換オーバーレイを再適用する」工程が欠けている。`inBattle=0` のまま → 4 へ。
4. **再エントリ case 補完**: unify parts へ stage 1 の `switch (ctx->pc)` case を復元（label/case drift 補完）。`inBattle=1` → case 欠落が原因で、unify 手順に case 補完工程を追加する。
5. それでも `inBattle=0` の場合: guard/pc 差分（5,233 関数）の中から part_000 以外の候補を二分（part 単位で stage 1 へ差し替え）。

## 恒久化

原因が判明したら `docs/ai/reference/generator-unification-procedure.md` に欠けていた工程（スタブ置換オーバーレイ／case 補完のいずれか）を追加し、unify 出力を再生成して harness＋battle 成立ゲート＋決定論ゲートを全て通してから既定化を判断する。既定化は都度ユーザー判断。
