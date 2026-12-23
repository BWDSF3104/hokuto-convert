# 生成器 pilot のリスク一覧と戻し手順（2026-12-23・設計のみ・未着手）

生成器レベル pilot（A 現行／B 常駐＋PC ローカル／C B＋連結）の回帰リスクと戻し手順。設計は `generator-inventory-design.md`・`generator-pilot-file-plan.md`・`generator-pilot-b-config-example.md`。

## 回帰の壊れ得る場所と検証手段

| 壊れ得る場所 | 壊れ方 | 検証手段 |
|---|---|---|
| スタブ | `ps2_stubs::`／`ps2_syscalls::` の発行が shadow／pc_local 化で壊れ、syscall 境界で ctx が不整合になる | `generated_equiv_gate.py` の stub 集合ハードゲート（差分 0）・harness 両モード・verify（battle 成立） |
| 再エントリ case | entry `switch (ctx->pc)` の case が減ったり `pc_local` 初期化が漏れ、再入時に誤ったラベルへ飛ぶ | `generated_equiv_gate.py` の re-entry case ハードゲート・決定論 mismatch=0（2-seat verify） |
| materialize 漏れ | direct call・dispatch・return・外部 call の直前で `ctx->pc = pc_local`／spill が漏れ、callee または host が stale な ctx を読む | `audit_shadow_spill.py` の規則移植による単体検証（live-out マスク照合）・決定論 mismatch=0・harness PASS |
| liveness 誤判定 | live-out マスクが狭すぎて spill が漏れ、callee の書き換え後に古い shadow を読む | 生成器側 liveness の単体検証（既存試験変換との差分比較）・`audit_shadow_spill.py` の violations=0・決定論 mismatch=0 |
| pc ローカル保持の漏れ | per-instruction pc store が `pc_local` 化されず、条件判定（`if (pc_local == ...)`）と ctx の pc が乖離する | `bodyReadsPc()` の pc_local 対応・`generated_equiv_gate.py` の count drift 検査・harness PASS |
| 連結（構成 C）のラベル衝突 | callee のラベルを名前空間化せず、caller のラベルと衝突して誤った遷移をする | 連結対象のラベル名前空間化（`inline_leaf.py` と同一規則）・smoke compile・harness PASS |

## 対象集合を空に戻す手順

1. 生成器設定の対象関数集合を空にする（既定は現行発行）。
2. 全量再生成し、現行 live（後段変換適用済み）との差分が 0 件であることを `generated_equiv_gate.py`（count drift なし）で確認する。
3. smoke compile → dev precheck → judge → harness delta/full → 2-seat verify を通し、現行発行と同一の挙動を確認する。

## 生成物差し替えの戻し方

1. 投入前に現行 live generated の全 17 parts を `docs/ai/tmp/live_backup_<tag>_generated/` へ退避する（生成器 pilot は全量再生成のため、1 part 差し替えではない）。
2. 回帰時は退避した全 17 parts を live generated へ戻し、`compute_aggregate.py` で退避時点の aggregate を確認する。
3. `background_build.ps1 start` → `ninja_main_dev_noltcg.ps1 -Mode build`（dev precheck）→ `unified-release-ltcg-judge-114`（manifest 確認）→ harness delta/full → 2-seat verify で復旧を確認する。
4. 棄却理由を task ファイルに記録し commit+push する。

## 中止条件

- 全量再生成で `generated_equiv_gate` のハードゲート違反が 1 件でも出たら生成器変更を取り消す。
- harness/verify FAIL・決定論 mismatch・step 悪化（d1/d8 がベースライン比 +2% 超）なら対象関数集合から除外し、後段変換への切り戻しで復旧する。
- 生成器変更が `ps2xRecomp` の他機能に波及する場合は着手を見直す。
