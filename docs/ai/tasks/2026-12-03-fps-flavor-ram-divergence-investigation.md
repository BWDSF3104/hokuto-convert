# FPS flavor RAM 分岐調査

**Status**: 進行中（fps_rambranch_diag_lton_3 build完了/run開始）
**Date**: 2026-12-03
**Next Action**: fps_rambranch_diag_lton_3 run terminal後、fps_rambranch_diag_ltoff_3 terminal待ち。terminal後 run.log を一意名コピーし r011_ram_chunk_first_diff.py / r013_rdram_bin_diff.py / meta compare

## 意図 / 背景

ユーザー判断（2026-12-03）: Step2 は LTO OFF deterministic control 基準で速度が変わらないため、現状は main へ統合しない。これを DriveReview v3 の最終判定へ織り込む。小変更単位の A/B は統合判断のための工程だったので、今後は remote ジョブを割かない。ただしビルド flavor 間の RAM 分岐調査に remote 診断が必要な場合はその限りではない。

調査対象: LTO ON / PDB build tree 系と LTO OFF / ninja build tree 系で、`r011_state_hash_compare.py` による比較が vblank3800 の `ram` / `parts_ram` で分岐する原因。既存実測では `eeCycle`, `ctx`, `cpu`, `gpr128`, `cop1`, `sched`, `ready`, `pending`, `alarm`, `deadline`, `heapEnd` は一致し、RAM だけが分岐する。目的は (1) 分岐 RAM の領域・アドレス特定、(2) 同一 vblank の描画・進行状態の実影響判定、(3) 原因仮説の証拠付き絞り込み。

## 調査結果 / 変更内容

- DriveReview v3 最終判定を `docs/ai/decisions/2026-12-03-fps-v3-step2-not-integrated.md` に記録。Step2 は main 統合不採用。理由は LTO OFF deterministic control 基準で速度改善が確認できず、LTO ON / PDB family は vblank3800 RAM 分岐で main integration admission gate を通さないため。
- 診断装置移植: remote 比較で `ram` 単独 hash から 1MB 単位 `ram_0..ram_31` まで特定するため `PS2X_STATE_RAM_CHUNKS=1` を追加。target vblank 13700 で `rdram.bin`, `frame.png`, `gp_watch.txt`, `meta.txt`, `scheduler.txt`, `gs_registers.txt`, `tick_ring.txt` を採取するため main vendor 側の R013 装置を vendor_fps へ移植。
- 同期経路の落とし: remote sync は `scratch\vendor_fps` を対象にする。初回編集は `vendor/fps` だけに行われ、v1/v2 は診断なしで走った。以後 remote 診断は `scratch\vendor_fps` へ反映済みの v3 を使う。
- 比較補助スクリプト: `docs/ai/tmp/r011_ram_chunk_first_diff.py` と `docs/ai/tmp/r013_rdram_bin_diff.py` を準備。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
