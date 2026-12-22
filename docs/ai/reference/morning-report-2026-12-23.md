# 朝報告用材料（2026-12-23・深夜監視モード・2:30 JST 更新）

## 本日の決定

- **page-diff 既定 OFF 維持**（§6.155）: On は load p50 悪化（4,629/4,524µs vs Off 3,923/3,894µs）＋決定論崩壊（18,236/18,502 mismatch）。既定化しない。
- **stage 2 `sub_001F6290` 棄却**（§6.161）: step p50 4,183→10,340µs の回帰。復旧 judge で 4,202µs に復帰を確認。
- **.104 新規投入停止→解除**（§6.158・2026-12-22 15:22 UTC ユーザー指示で解除）。
- **glimmer-turbo 対応**: `background_build_heavy.ps1` に models-turbo.ini（port 8087・Muse-Glimmer-Start/Stop）対応を実装・DryRun 検証済み（Common_Operations `786aa36`）。
- **unify 既定化: 暫定判断で既定化済み**（`decisions/2026-12-23-unify-default-on-provisional.md`・朝の最終確認待ち）。live は既に unify ベース（`8f37a60d…`）のため生成物差し替えは不要。戻し手順の欠陥（`-Restore` が battle FAIL 版 `838515bf` を拾う）を発見し、明示 restore 脚本 `restore_stage1_parts.ps1` を作成済み。
- **iop delta の保留解除・判定 PASS・保持**: ユーザー指示により深夜に実装投入（nested `7d5f6b9`・`PS2X_IOP_DELTA` 既定 OFF・ps2xIOP 18 ファイル・generated/ps2_runtime 不変）。judge・harness ON/OFF 両モード・verify（battle・決定論 mismatch=0）すべて PASS。save-breakdown: `iopSubsystem` 53→37.5µs/save・remainder 117.0→83.0µs・saveDelta 210.5→96.0µs。**判定: 保持（既定 OFF のまま・既定化は朝の最終確認待ち・推奨は既定 ON・判断材料: `decisions/2026-12-23-iop-delta-default-on-draft.md`）**。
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
- load 診断 probe: iop 判定後に適用・judge・診断 run（相違率実測）。
- scheduler delta: 設計・適用脚本・precheck・harness profile（`sched-delta-harness-114`／`-full-114`）準備済み。効果天井は −1〜−3µs/save と低いため、28daa0 投入後の優先度再判定。
- 朝の最終確認待ち: unify 既定化・iop delta 既定化（両方とも暫定判断・推奨は既定化・iop delta は適用脚本準備済み）・`vendor/new-ggpo` 同期（マイルストーン時）。
- direct-call インライン化: 適格 leaf 8 件を実証選定・試験変換脚本 `inline_leaf.py` 実装・**8 件全て**の試験変換で transform precheck・等価性ゲート PASS。投入計画 `inline-injection-plan.md` 確定（28daa0 判定後・1 呼び出し元から）。
- scheduler delta: 適用脚本のアンカー検証 PASS・precheck・harness 配線（.114 配置済み）まで最終準備完了。投入は 28daa0 判定後・効果天井 −1〜−3µs/save。
- load 診断 probe: 測定手順・判定基準を `load-base-diff-probe-procedure.md` に文書化（相違率 ≥90% なら部分上書きは原理的に無効と確定）。
- 既定 ON レバー棚卸し: `PS2X_GGPO_BASE_INTERVAL` 既定 60・`PS2X_EE_LAZY_FLUSH` 既定 mask 31・`PS2X_ONLINE_NAV` 既定 OFF をコード実査で確定（変更不要・stale コメントのみ残存）。
- 朝の最終確認待ち: unify 既定化の確定（暫定判断）・`vendor/new-ggpo` 同期（マイルストーン時）。
