# 104控えによる診断テスト保留（2026-12-29）

**Date**: 2026-12-29

## 状況

- 冗長率測定（prof Release exe・GGPO loopback・PS2X_DIRTY_REDUNDANT_PROF=1）で [dirty-redundant] 報告は 1678 件出たが、redundantPages == dirtyPages で changingWriteCount / redundantWriteCount は全て 0。変化 bitmap のマークが一度も発火していない。
- 診断用 prof ビルド（nested `ac6c7e7`・write32 初回呼び出し印字追加）を .114 に投入済み。
- 診断テスト（GGPO loopback・.104 local）は 104控え（STATE.json hold_104.active=true・commit 6675539）により投入不可。理由: GGPO loopback は .104 のローカル実行が必要で、.114 では seat 実行ができない。
- 投入せず保留。104控え解除後に診断テストを実施する。
