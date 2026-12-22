# 朝報告用材料（2026-12-23・深夜監視モード・6:08 JST 最終形）

## 最終形サマリ（朝の確認用・6:08 JST）

- **現行 live**: generated `571073bd…`（fixed2 + stage 2 `sub_0021D6F0`／`sub_0028DAA0`／`sub_0023C8A0`／`sub_00239440` 投入）・nested `e69dd7d`（iop delta 既定 ON 採用 §6.174）。`sub_00239440` は judge 進行中・判定待ち。
- **判断事項**: 6 件すべて確定（2026-12-23 ユーザー最終確認・`morning-decision-checklist.md`）。① unify 既定化を確定（生成物差し替え不要・戻しは `restore_stage1_parts.ps1`）。② iop delta 既定 ON を確定（§6.174・戻しは `PS2X_IOP_DELTA=0`）。③ PGO 既定化は投入しない（BLOCKED・再検証しない）。④ ホールパンチ実装は性能主線完了後。⑤ stall 乖離機構は FULL_CRC 弁別 run の結果で特定してから。⑥ `vendor/new-ggpo` 同期はマイルストーン時（今は同期しない・`vendor/unified` は凍結維持）。
- **次工程**: `sub_00239440` 判定（harness → verify）→ `sub_001F7AD0`（現行 live 再構築）→ インライン化 1 件目（効果確認が前提）→ pc-shadow pilot → 次点群 → stage 2 予備 → scheduler delta → load 診断 probe。投入順・停止条件は `depth-residual-candidate-priority.md`・チェックリストは `injection-precheck-checklists.md`。
- **depth 現状**: step 4,183µs・save 194µs・load 3,900µs。depth 4 model (a) 残差 −1,043µs・model (b) −1,823µs（`depth-budget-table.md`）。

## 本日の決定

- **page-diff 既定 OFF 維持**（§6.155）: On は load p50 悪化（4,629/4,524µs vs Off 3,923/3,894µs）＋決定論崩壊（18,236/18,502 mismatch）。既定化しない。
- **stage 2 `sub_001F6290` 棄却**（§6.161）: step p50 4,183→10,340µs の回帰。復旧 judge で 4,202µs に復帰を確認。
- **.104 新規投入停止→解除**（§6.158・2026-12-22 15:22 UTC ユーザー指示で解除）。
- **glimmer-turbo 対応**: `background_build_heavy.ps1` に models-turbo.ini（port 8087・Muse-Glimmer-Start/Stop）対応を実装・DryRun 検証済み（Common_Operations `786aa36`）。
- **unify 既定化: 確定**（2026-12-23 ユーザー最終確認・`decisions/2026-12-23-unify-default-on-provisional.md`・生成物の差し替えは不要）。live は既に unify ベースのため差し替えは不要。戻し手順は明示 restore 脚本 `restore_stage1_parts.ps1`（`-Restore` が battle FAIL 版 `838515bf` を拾う欠陥のため使わない）。
- **iop delta の保留解除・判定 PASS・保持**: ユーザー指示により深夜に実装投入（nested `7d5f6b9`・`PS2X_IOP_DELTA` 既定 OFF・ps2xIOP 18 ファイル・generated/ps2_runtime 不変）。judge・harness ON/OFF 両モード・verify（battle・決定論 mismatch=0）すべて PASS。save-breakdown: `iopSubsystem` 53→37.5µs/save・remainder 117.0→83.0µs・saveDelta 210.5→96.0µs。**判定: 既定 ON 採用（§6.174・確定・戻しは `PS2X_IOP_DELTA=0`・判断材料: `decisions/2026-12-23-iop-delta-default-on-provisional.md`）**。
- **load 削減は診断 probe に限定**: page-diff 型は load チェーン契約（base ロード時点の live rdram は先行フレーム状態）で成立しないと再確認し、挙動不変の診断 probe `PS2X_LOAD_BASE_DIFF_PROBE`（適用脚本準備済み・適用は iop 判定後）に絞った。
- **vuInterpreter dirty ゲートは保留**: バトル中 dirty が常時 true のため効果見込みなしと評価。次点の save 削減は scheduler 構造的コンテナ（設計・適用脚本準備済み・効果 −1〜−3µs/save と天井が低い）。

## 実測（固定2・`f2bc5729`）

- harness delta: d1 7,524.4µs／d8 17,084.2µs・harness full: d1 5,256µs／d8 32,592.4µs（mismatch −1）。
- 2-seat verify: battle 成立・決定論 mismatch=0・step p50 4,183µs。
- save 内訳: delta 210.5µs・full 3,881.5µs・remainder `iopSubsystem` 53µs（50.0%）／`vuInterpreter` 29µs（27.4%）／`scheduler` 10µs。
- page-diff Off: load p50 3,923/3,894µs・base avg 3,475/3,453µs・load n≈11,600。
- stage 2 `sub_0021D6F0` 変換（`8f37a60d…`）: harness 両モード・battle・決定論 PASS（verify step はメニューフレーム支配で inconclusive・harness burst が権威）。

## 深夜の並行作業成果（judge 待ち・すべて記録済み）

- stage 2 次点 4 件＋予備 2 件の試験変換: staging コピーで preconvert 全 PASS・drift 0。投入順序表・期待寄与・回帰時取り消し手順を `stage2-injection-plan.md` に確定。
- direct-call インライン化の実証設計: direct call 35,054 箇所・上位 leaf（`sub_0020D340` 834 sites 等）を静的分析で選定・診断 run 手順まで具体化（`direct-call-inlining-design.md`）。
- GPR ctx トラフィック: scalar:vec = 33:1・`ctx->pc` 612,564 箇所を実測し、支配項を shadow／呼び出し境界／pc 更新に特定（`gpr-ctx-traffic-candidates.md`）。
- depth 4 残差を現行実測で更新: model (a) −1,176µs・model (b) −956µs（load 3,900 実測採用・旧仮置き 4,800 から縮小）。
- 検証ゲート一括脚本 `switch_verify_chain.ps1` の dry-run を再確認（等価性ゲート PASS）。

## 進行中・残件

- stage 2 投入: `sub_0028DAA0` は judge・harness 両モード・verify（battle・決定論 mismatch=0）すべて PASS・採用（§6.172）。`sub_0023C8A0` は live 適用・smoke・dev precheck・force-rebuild 済み・judge `stage2_23c8a0_judge` 進行中（generated `5d362f5f…`）。次点 `sub_00239440`（期待 aggregate `571073bd…`・preconvert PASS）→ `sub_001F7AD0`（期待 aggregate `0f5259aa…`・preconvert PASS）・インライン化 1 件目 staging（aggregate `96ee6c8e…`・ゲート PASS）まで準備完了。
- **judge 待ち並行作業（追加分2・4:06 JST）**: インライン化 2 件目以降を現行 live（`5d362f5f…`）から全件再構築し、transform precheck・等価性ゲート（direct_calls −1 のみ・他 drift 0）すべて PASS（`staging_inline_1ce800` `2a7aece5…`・`1cdbe0` `933d60c0…`・`1b5ec0` `2c514f66…`・`1cdb50` `39b170d2…`・`122cd0` `0b3134cf…`・`28eb00` `13d17025…`・`1ccb40` `89a78f89…`）。旧 staging（`staging_inline_rest4`/`multi`）は旧 live ベースで `sub_0023C8A0` 未変換分を含むため廃止扱い。
- **pc-shadow 設計具体化**: 静的実測で「ブロック境界同期のみ」案を棄却（pc は条件判定からも読まれる）し、同期点規則つき設計 `gpr-pc-shadow-design.md` を確定。変換脚本 `apply_pc_shadow.py` 実装・pilot `sub_002ACB20` staging（aggregate `4843c838…`・rewrites 3,143・syncs 16・drift 0）で precheck・等価性ゲート PASS。投入順: pilot → `sub_001D64B0` → `sub_001E5AC0` → `sub_0015DB10`。
- **load 診断 probe 準備完了**: anchor チェック PASS・挙動不変の欠陥（probe 分岐が dirty 再baseline を飛ばす）を修正・ラッパー `load_base_diff_probe_114.ps1`（probe 行 ≥30/seat fail-fast）と profile `load-base-diff-probe-114`（live 146 件目）を .114 へ配置・SHA256 照合済み。適用は judge 完了後。
- **再生成キュー（judge 待ち・4:06 JST 以降）**: stage 2 予備 2 件を現行 live から再構築し preconvert 全 PASS（`staging_1e3480_next` aggregate `acad9d47…`・`staging_2920a0_next` aggregate `52a48f2e…`）。pc-shadow 次点 pilot 2 件も staging 化・ゲート PASS（`staging_pcshadow_1d64b0` `9cd0045b…`・`staging_pcshadow_1e5ac0` `92980ffe…`）。旧 `staging_1e3480`/`staging_2920a0` は旧 live ベースのため廃止扱い。
- **judge 待ち並行作業（追加分3・4:25 JST）**: pc-shadow 全 5 件 staging 化完了（`15db10` `abc60fac…`・消去 13,643・sync 比率 44.3%／`1faff0` `8f800af1…`・消去 5,525・39.2%）・期待寄与を静的消去数表で記録（`gpr-pc-shadow-design.md`）。stage 2 予備 2 件の投入準備完了: force-rebuild profile `part000/001/002/007-114` を push（live 150 件目）・verify ラッパー 2 本を .114 配置（SHA256 照合）。インライン化投入順序を最終確定（sites 降順・全呼び出し元 shadow 未変換を確認・1 件目効果なければ残り投入停止）。
- **`sub_0023C8A0` 判定 PASS・採用（§6.173・4:36 JST）**: judge（vendor `7d5f6b9`・generated `5d362f5f…`・exe 58,824,192B）→ harness delta d1 7,424.5µs／d8 16,823.8µs・full d1 5,278.2µs／d8 32,463.5µs・mismatch −1 → verify battle 両 seat・決定論 mismatch=0／3,002 frames。iop delta 既定 ON は適用・precheck PASS・nested commit `e69dd7d`・dev precheck PASS（48 秒）→ judge 進行中（harness env 未設定→verify→save-breakdown の順）。次は `sub_00239440`（`staging_239440_next`・aggregate `571073bd…`）。
- **judge 待ち並行作業（追加分・4:44 JST）**: `sub_00239440` 投入・FAIL 復旧の実コマンド列を `stage2-239440-verdict-branch.md` に確定。pc-shadow 投入計画（順序・固定ゲート・取り消し手順・投入直前の staging 再構築義務）を `pc-shadow-injection-plan.md` に確定。scheduler delta はアンカーを nested HEAD `e69dd7d` で再確認 PASS・準備完了（投入条件: iop 既定 ON 判定＋stage 2 キュー判定）。
- **judge 待ち並行作業（追加分・4:50 JST）**: iop delta 既定 ON の判定分岐を `iop-delta-default-on-verdict-branch.md` に確定（PASS: harness env 未設定→verify→save-breakdown→`sub_00239440`／FAIL: env `=0` 即時戻し→`git revert e69dd7d`）。既定 ON 用 verify/save-breakdown ラッパー 2 本と profile（live 152 件目）を .114 へ配置・SHA256 照合済み。pc-shadow 1 件目 staging は現行 live と差分が pilot 関数 1 件のみで再構築不要を確認。scheduler delta の `-SchedDelta` 配線を再確認済み。
- **judge 待ち並行作業（追加分2・4:55 JST）**: `sub_00239440` 投入準備の最終確認完了（staging 差分は対象関数 1 件のみ・preconvert 全 PASS・aggregate `571073bd…`・force-rebuild-part010-114・verify ラッパー SHA256 照合済み）。pc-shadow 2〜5 件目・インライン化 2〜8 件目・`sub_001F7AD0`・stage 2 予備 2 件の staging がすべて現行 live（`5d362f5f…`）との差分が対象 1 関数／1 呼び出し元ののみで、記録 aggregate と一致することを確認済み。
- **judge 待ち並行作業（追加分3・5:02 JST）**: depth 到達表を現行実測（step 4,183・save 194・load 3,900）で全面更新し、model (b) depth 4 残差の誤記（−823µs → 正しくは −1,823µs）を訂正。backlog の stage 2 順序・判断待ち一覧を現状に整合（28daa0/23c8a0 採用・既定値齟齬決着を除外）。既定 ON レバー棚卸しを nested `e69dd7d` 基準に最新化。`agents_pointer_check` OK（61 件）。
- **judge 待ち並行作業（追加分4・5:11 JST）**: depth 残差候補の優先順位を `depth-residual-candidate-priority.md` に再整理（stage 2 次点 → インライン化 1 件目 → pc-shadow pilot → 次点群 → scheduler delta → load 診断・depth 4 model (a) は楽観合算でも上限依存と評価）。load 診断 probe 結果分岐を `load-probe-result-branches.md` に確定（相違率 ≥90%／50〜90%／<50%・memcmp 条件）。scheduler delta はアンカー・パース・profile・配線を最終確認済み。
- **judge 待ち並行作業（追加分5・5:17 JST）**: 投入順序表の各候補の投入直前チェックリストを `injection-precheck-checklists.md` に文書化（共通チェック＋候補 9 件）。朝報告の判断事項一覧と暫定判断 2 件（unify 既定化・iop delta 既定 ON）の最終確認材料を `morning-decision-checklist.md` に整理（推奨は両方「確定」・iop delta は judge 判定 PASS が条件）。`current-task.tsv` の native-first タスク Next Action を現行工程に更新（`task_manager update`）。
- **judge 待ち並行作業（追加分6・5:41 JST）**: iop delta 既定 ON 判定 PASS（§6.174）後の `sub_00239440` 投入・dev precheck PASS・force-rebuild-part010・judge 進行中。次点 3 件の最終確認: `sub_001F7AD0`／インライン化 1 件目／pc-shadow pilot の staging は 239440 投入分（part_010）のみ stale で、対象関数自体は有効・投入直前の現行 live 再構築義務を各計画文書に明記。verify ラッパー `stage2_1f7ad0_verify_114.ps1` と force-rebuild-part015-114 を追加・push（live 153 件目）・配置（SHA256 照合）。
- **judge 待ち並行作業（追加分2・5:48 JST）**: 投入直前チェックリストの候補 9 件すべてに再構築義務と停止条件があることを突合済み。scheduler delta・load 診断 probe のアンカーを nested HEAD `e69dd7d` で最終確認 PASS（`ANCHOR_CHECK_PASS`／`LOAD_BASE_DIFF_PROBE_ANCHOR_PASS`・py_compile・パース OK・nested clean）。
- **judge 待ち並行作業（追加分3・5:52 JST）**: depth 到達表・候補寄与を §6.174（iop delta 既定 ON 採用・env 未設定 save-breakdown 再確認）・`sub_00239440` judge 進行中に整合更新。backlog・既定 ON レバー棚卸しも iop delta 採用・239440 進行中へ最新化。
- **judge 待ち並行作業（追加分4・5:56 JST）**: 朝報告の判断事項一覧を最終確認（iop delta 既定 ON は §6.174 で採用済み・記録確定のみ残存、unify 既定化のみ朝の最終確認待ち）。投入順序表（優先順位・チェックリスト・stage 2 plan）の 1〜9 一致を突合済み。backlog の判断待ち一覧から iop delta 既定 ON を決着済みへ移動。
- **judge 待ち並行作業（追加分5・6:03 JST）**: unify 既定化の最終確認材料を最新化（現行 live `571073bd…`・stage 2 採用 3 件＋iop delta 既定 ON §6.174・戻し用バックアップ `d69fed95…` 再確認）。次点候補の不足分を補完: force-rebuild-part003-114 を追加・push（対象 part 10 本すべて揃い・live 154 件目）。
- load 診断 probe: 測定手順・判定基準を `load-base-diff-probe-procedure.md` に文書化（相違率 ≥90% なら部分上書きは原理的に無効と確定）。
- scheduler delta: 適用脚本のアンカー検証 PASS・precheck・harness 配線（.114 配置済み）まで最終準備完了。投入は 28daa0 判定後・効果天井 −1〜−3µs/save。
- 判断事項 6 件はすべて確定済み（2026-12-23 ユーザー最終確認・`morning-decision-checklist.md`）。`vendor/new-ggpo` 同期はマイルストーン時（今は同期しない）。
