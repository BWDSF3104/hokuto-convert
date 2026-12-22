# pc-shadow 設計（投入可能な状態・2026-12-23）

## 目的と根拠

`ctx->pc` は生成コードで命令ごとに書かれ、読み出しも多発する。現在の live（`5d362f5f…`）の静的実測（`docs/ai/tmp/pc_usage_analysis.py`・`pc_other_read_samples.py`）:

- `ctx->pc` 総出現 612,564 箇所: entry `switch (ctx->pc)` 4,359・リテラル代入 449,737・非リテラル代入 14,210・条件読み出し（`if (ctx->pc == …)`）109,450。
- pc は entry switch 専用ではない。delay slot・branch 判定で関数内部からも読まれるため、「ブロック境界同期のみ」は等価にならない。pc をローカル変数に保持し、ctx へは同期点でのみ書き戻す変換が必要。
- `ctx->hi`/`ctx->lo` は 3,129/2,508 箇所のみで支配項ではない。scalar GPR アクセスは GPR shadow（stage 1/2）が既に対処済み。

## 変換（`docs/ai/tmp/apply_pc_shadow.py`）

対象関数 1 件に対して:

1. 関数ヘッダ直後に `uint32_t pc_local = 0;` を宣言する。
2. entry `switch (ctx->pc)` は書き換えない（dispatch 前に ctx->pc が必要）。switch 終了直後に `pc_local = ctx->pc;` を入れる。
3. switch 以外の全 `ctx->pc` を `pc_local` に置換する（リテラル代入・`jumpTarget` 代入・条件読み出しすべて）。
4. 同期点で `ctx->pc = pc_local;` を挿入する:
   - direct call の前（callee は entry switch で ctx->pc を読む）→ 呼び出し後 `pc_local = ctx->pc;` で復元。
   - `runtime->*` 呼び出しの前（`eeCheckpointDue`・`isStopRequested` の純クエリを除く）→ 呼び出し後 `pc_local = ctx->pc;` で復元（syscall/handler が pc を書き換え得るため）。
   - `return` の前（単独行・`{ return; }` インライン形の両方）。
5. 拒否条件: `dispatchGuestBranch` が `PS2X_STRICT_RETURN_DIAGNOSTICS` 外に現れる関数・既に pc-shadow 済み関数。

GPR shadow 済み関数への適用は可能（direct call 前に spill が入っている箇所に pc 同期が併記される）。順序は GPR shadow → pc-shadow を推奨し、pc-shadow は常に最後に適用する。合成試験: `staging_2920a0_next`（shadow 変換済み）へ `sub_002920A0` の pc-shadow を適用し、transform precheck PASS・shadow シンボル保持を確認済み（2026-12-23）。

## Pilot 試験結果

`sub_002ACB20_0x2acb20`（part_015・pc_assign 3,143・pc_reads 0・direct call 0・checkpoint 13・dispatch 安全）を現行 live から staging 化（初版 `docs/ai/tmp/staging_pcshadow_2acb20`・aggregate `4843c838…`・ベース `5d362f5f…`）。インライン化 1 件目適用後の現行 live（`3bfc842d…`）から再構築した `staging_pcshadow_2acb20_current`（aggregate `c2020f65…`・差分は pilot 関数 1 件のみ・precheck・等価性ゲート PASS・drift 0）も投入準備済み:

- 変換: rewrites 3,143・syncs 16・restores 1・direct_calls 0・runtime_calls 1・returns 15。
- `transform_precheck.py` PASS・`generated_equiv_gate.py` PASS（全指標 drift 0）。
- 差分は pilot 関数 1 件のみ。

## 投入順序（1 件ずつ・固定ゲート順序）

pilot `sub_002ACB20`（等価性確認）→ `sub_001D64B0` → `sub_001E5AC0` → `sub_0015DB10` → `sub_001FAFF0`。全 5 件 staging 化・precheck・等価性ゲート PASS（drift 0）済み。

| 対象 | staging aggregate | rewrites | syncs | restores | 消去 ctx->pc アクセス（静的・rewrites−syncs−restores） | sync 比率 |
|---|---|---|---|---|---|---|
| `sub_002ACB20` | `c2020f65…`（現行 live `3bfc842d…` ベース・`staging_pcshadow_2acb20_current`） | 3,143 | 16 | 1 | 3,126 | 0.5% |
| `sub_001D64B0` | `68e98529…`（`staging_pcshadow_1d64b0_current`） | 2,693 | 283 | 71 | 2,339 | 12.6% |
| `sub_001E5AC0` | `32c39c4a…`（`staging_pcshadow_1e5ac0_current`） | 2,768 | 384 | 91 | 2,293 | 15.7% |
| `sub_0015DB10` | `c1c9095b…`（`staging_pcshadow_15db10_current`） | 24,608 | 8,769 | 2,196 | 13,643 | 44.3% |
| `sub_001FAFF0` | `712c7bdb…`（`staging_pcshadow_1faff0_current`） | 10,073 | 3,600 | 948 | 5,525 | 39.2% |

全 5 件は現行 live（`3bfc842d…`）から再構築した `*_current` staging で precheck・等価性ゲート PASS（drift 0）。旧 staging（`4843c838…` 等・`5d362f5f…` ベース）は**廃止扱い**。

期待寄与は静的消去数と sync 比率で評価する（呼び出し頻度は静的情報にないため step µs は推定しない）。`sub_0015DB10` は消去数が最大だが `return` 同期（6,573 件）が sync の大半を占めるため、pilot 群の実測（step 非悪化）を確認してから投入する。`sub_001FAFF0` は `runtime->*` 同期が 180 件あるため、同期規則の妥当性が最も厳しく検証される。

各件: staging で transform precheck + 等価性ゲート（drift 0 必須）→ live へ 1 part のみ投入（事前退避 + mtime 更新）→ `smoke_compile_part.ps1` → dev precheck → force-rebuild → judge → harness delta/full → 2-seat verify。step 悪化・harness FAIL・mismatch のいずれかで退避 part で復旧し、棄却理由を本ファイルに記録する。

## リスクと未解決

- `runtime->*` の同期規則は保守的（純クエリ以外は全て同期）。同期点の漏れは harness 決定論ゲートで検出できる見込みだが、pilot 通過をもって全関数の安全性は保証しない。
- 期待寄与は未実測（step −1〜−3% の推定）。採用判定は judge step 実測のみ。
- 既定化・generator 恒久化は本設計の対象外。投入は生成物レベルの 1 件ずつ変換のみ。
