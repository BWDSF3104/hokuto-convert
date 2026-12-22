# Generator 一本化修正設計（unify `0738079b` の battle 未成立・2026-12-22）

## 問題の所在（§6.116 の静的特定）

unify 生成物は harness は PASS するが 2-seat verify で `inBattle=0`。差分の実体は生成器の生成差ではなく、stage 1 パイプラインが持っていた 2 つの後処理が unify 手順に欠けていること:

1. **スタブ置換オーバーレイ**: stage 1 は 115 関数を `ps2_stubs::` 手書きスタブに置換済み（part_000 に 100 件: `sceGsResetGraph`／`sceGsSyncV`／`sceDmaSend`／`sceCdRead`／`sceSif*`／`memcpy`／`__kernel_sinf` 等）。unify は 15 件しか持たず、残り 100 件がフル再コンパイルになっている。`split_parts.py` の carry-over は「template にあって combined に無い関数」のみで、combined にフルボディがある場合は combined 側を採用するため置換が失われる。3 件の noinline 残差（`sub_00113BB0`／`sub_00113240`／`sub_00112DC8`）もこれで説明できる。
2. **再エントリ case 補完**: stage 1 は `apply_direct_call_transform_notiming.py` が `dispatchGuestBranch` の内点ターゲット用に `switch (ctx->pc)` の case を追加済み。unify は生成器の直接呼び出しのみで、165 関数で case が欠落している（内点 dispatch 時に `default: break` で先頭から実行され得る）。

checkpoint_due +606（part_000 のみ）はスタブ→フルボディ化の副次効果で独立した原因ではない。direct_blocks 総数（34,807）は一致する。

## 修正設計（生成器本体は変更しない・後処理の復元）

1. **スタブ置換オーバーレイを `split_parts.py` に組み込む**: template の関数ボディに `ps2_stubs::` が含まれるときは、combined のボディに関係なく template ボディを採用する（現行の `name not in by_name` 判定に加えて `is_stub(template_body)` 判定）。これにより unify 出力のスタブ件数は template と一致し、noinline も 1,767 に戻るはず。
2. **再エントリ case 補完を新脚本 `docs/ai/tmp/apply_entry_case_augment.py` として追加**: split 後の各 part を読み、template（stage 1 parts）と同じ関数について template の `case 0x...u: goto label_...;` 行を unify 側の `switch (ctx->pc)` に union する。ラベル本体は生成コードに既存（同一 MIPS 関数）。template 側にあって unify 側に無い case のみ追加し、既存 case は触らない。
3. **静的検証の拡張**（`docs/ai/tmp/gen_unify_verify.py` 第 2 引数 template 指定時）: (a) part 単位のスタブ関数件数一致、(b) 関数単位の case 充足（unify cases ⊇ template cases）、(c) 既存の noinline==1,767。現行 unify 出力では (a) part_000 15 vs 115・(b) 165 関数欠落で FAIL することを確認済み。

## 検証手順

1. 修正版 split + case 補完で unify を再生成（`scratch/genproof_unify_out2` 等の新規出力先・live generated には触れない）。
2. `gen_unify_verify.py <out> scratch/genproof_unify_backup_live` が PASS（スタブ一致・case 充足・noinline 1,767）。
3. dev precheck → judge → harness（delta/full）＋ battle 成立ゲート（`verify_battle_established.py`）→ 2-seat 決定論（`checksum_seat_compare.py`）→ step p50 を stage 1（3,993/3,992µs）と同レシピ比較。
4. 合格したら `generator-unification-procedure.md` にオーバーレイ＋case 補完を恒久手順として追記し、既定化は都度ユーザー判断。

## 代替案（不採用）

- 生成器本体にスタブテーブルを埋め込む: 上流 PS2Recomp の生成器に変更を入れると差分追跡・上流更新対応が複雑化する。後処理オーバーレイは stage 1 と同じ置き場で差分が明確。
- case 欠落を「直接呼び出しで到達しない」として無視する: 内点 dispatch が残る経路（スタブ関数・ジャンプテーブル）の存在が未証明のため、stage 1 との挙動等価性を case union で担保する方が安全。
