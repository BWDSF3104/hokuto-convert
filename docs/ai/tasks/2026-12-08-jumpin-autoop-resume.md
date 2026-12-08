# jump-in 調査再開（auto-op v1 使用・単点サイクル）

**Status**: 進行中
**Date**: 2026-12-08
**Next Action**: r084 検証 run（background・target 1000000）完了通知 → 止点分類＋missing-target harvest → 単点適用サイクル。battle 表面の auto-op discovery リトライはキュー待ち（local runner 同時 1 本）

## 意図 / 背景

ユーザー指示（2026-12-08）: jump-in 調査を auto-op v1 を使って再開する。auto-op v1（状態検出・コントローラ・シナリオ）で attract → charselect → battle の各シーンへ自動操作で進め、jump-in target を観測・記録する。手順は正典 `docs/ai/reference/r004-jump-in-gap-loop.md`（止点分類 → 候補列挙 → 単点サイクル → 検証）。確認された欠落 target は常駐ルール「jump-in 修正は承認不要で即座に改修」により単点サイクル（1 件追加 → 増分ビルド → 採取 run）で即座に登録。範囲外: GGPO 設計最終化・v1.1 per-vblank フック・他フェーズの本実装。

## 調査結果 / 変更内容

**discovery run `jumpin_autoop_disc_1`（2026-12-08・local・auto-op v1 ＋ scenario START×3 @1500/2500/3500・`-Diag -SemaDiag`・target 20000）**:
- **auto-op 進行確認**: enum 0（observe-idle）→ 1@4958（start-press・charselect）→ 2@5320（observe-battle・対戦到達）。oscillation 2→1@6986（reverse-no-input）→ 2@7868（observe-battle）= run F と同一形状。
- **stall**: vblank 7883 で `reason=stall`（elapsed 28.9s・dma/gif 4224）。scheduler.txt: thread2/3/4 が sema 4/9/10 で wait（waitEnterVblank 7867-7871・waiters=1・lastSignaler=1）、thread1 停止（status=0・ready_queues=none・waitEnterVblank=7883）→ **wait 系統（sema 4/9/10 デッドロック pattern・0x28a1cc / main-run18 止点同類）**。jump-in missing-target 壁ではない。
- **missing-target = 0 行**（run F も 0 行）→ この run 形状では battle 表面に jump-in 候補ゼロ。deadlock capture 0・EDEADLK 0・allocFailCount=0。
- **分類（手順 step 1）**: wait → 手順 step 5 で wait 機構はユーザー判断事項 → 修正せず報告。battle 表面の jump-in 探索はこの stall で遮断（run F は 9007 まで stochastic 通過 → 非決定論的）。
- **次の入口**: 正典候補状態表の保留項目（0x21bd70 検証 run r084 待ち・0x1f9190 延期）と attract 深部表面（歴史的 wall 系統・vblank 30700+）の探索。
- **正典保留項目の投入**: r084 検証 run `r084_jumpin_21bd70_verify_1` を background 投入（`-Line main -Diag -SemaDiag -TargetVblank 1000000`・exe 58,791,936 B @15:30:04 に 0x21bd70 登録込み・見込み ~55 分）→ 完了通知で wall 移動／missing-target harvest を評価。
- archive_memory_bank.py: dry-run 確認（58 件・2026-11-30 の tmp）→ --apply 済み。

**r084 検証結果（2026-12-08・exit 0・11分48秒）**: `reason=stall vblank=201600 pc=0x28a1b4`・dma/gif 109691・**0x21bd70 missing-target ゼロ（登録有効・前進）**。止点 0x28a1b4 = wait/manager 系統（sema 4/10・ユーザー判断事項・jump-in ではない・手順により修正せず）。missing-target 残り: 0x1e1a70 ×15（登録禁止 KI-20261204-25・除外）+ 0x1f9190 ×1。

**0x1f9190 単点サイクル**: r084 harvest（2  candidates・0x1f9190 のみ適用・0x1e1a70 は NOT_INSTRUCTION_BOUNDARY＋登録禁止で除外）→ 恒久 candidate `tools/analysis/r004/candidates/r004_candidates_jumpin_1f9190.txt` → pre-audit FAIL 期待 → apply（2 generated edits・1 register line）→ post-audit PASS → 増分ビルド exe 58,791,936 B @17:21:59 → 検証 run `apply_1f9190_verify_1` 起動（r084 と同一 env・~12 分・完了通知待ち）。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
