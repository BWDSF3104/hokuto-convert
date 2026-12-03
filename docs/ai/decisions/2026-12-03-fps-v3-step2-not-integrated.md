# FPS DriveReview v3 Step2 統合不採用判断（2026-12-03）

**Status**: 有効（DriveReview v3 最終判定）
**Date**: 2026-12-03

## 判断

- Step2 は LTO OFF deterministic control 基準で速度が変わらない。
- 現状は main へ統合しない。
- 小変更単位の A/B は統合判断のための工程だったため、現状では remote ジョブを割いてまで実施しない。
- ただし、ビルド flavor 間の RAM 分岐調査に必要な remote 診断は本判断の例外として許可する。

## 根拠

- `fps_v3_minimal_ltoff_1`（LTO OFF / ninja / deterministic）は `demo:9000-13700 host_avg=11.3` で、`fps_full_rebase_gate_2` と同水準。Step2 由来の FPS 改善は deterministic 基準で確認されていない。
- LTO ON / PDB family（`fps_v3_pure_speed_control_1` / `fps_v3_minimal_test_1` / `fps_v3_minimal_test_2` / `fps_v3_lto_gsstats_control_1`）は速いが、main / gate2 / LTO OFF 側と vblank3800 の `ram` / `parts_ram` で分岐する。main integration admission gate を通さない。
- `fps_v3_minimal_ltoff_1` は gate2 / main 側 deterministic hash `0x66e5357820a13936` に残り、LTO ON / PDB family の `0xc1ff094b7a35bf71` とは初分岐 vblank3800 の RAM だけ。logs-on / `PS2X_GS_STATS` 未設定ではなく build flavor 側の RAM 分岐が強い候補。

## 影響

- DriveReview v3 の最終報告には「Step2 統合不採用」と「flavor 分岐調査」を分離して記載する。
- Step2 小変更の追加 A/B は行わない。ただし RAM 分岐の領域特定・描画影響判定のための remote 診断は実施してよい。
- main dispatch tree への統合判断は保留。原因がゲスト進行に実影響のない host timing / 未初期化 RAM 領域と確定するまで main 統合の材料にしない。

## RAM 分岐調査の最終判定（2026-12-03 その23）

- 採取点 `fps_rambranch_diag_lton_3` / `fps_rambranch_diag_ltoff_3` の target vblank13700 では、`gp_watch.txt`, `gs_registers.txt`, `scheduler.txt`, allocator list, target `pc/ra/dma/gif` が一致した。
- 分岐 byte は `0x9d2600` 系列、`0x9d4600` 系列、`0x1e58710` の IEEE754 float 下位 LSB に限定。64KB diff chunk は `0x009d0000` と `0x01e50000` の 2 件、256KB 粒度では 3 件。
- `0x9d2600` / `0x9d4600` は heap object `0x009d2400` 内の `{x,y,z,command-ish word}` 列。static descriptor `0x00308970` がこの object を参照し、内容は GS/draw primitive packet か vertex buffer の候補。
- `0x1e58710` は record pool `0x01e51440` の record idx `124` field `+0x80`。record manager slot `0x2fc4c0` から辿れる manager object `0x01e51040` が pool 先頭を保持し、manager object 内の record base pointer 列が target record を含む。値は child object 系の `±15.524` / `±3.871` 前後 float pair の LSB 差。
- frame PNG compare: byte diff `8949/1310720` (`0.683%`)、`>50` diff `2034` byte。差は輪郭縁の色差中心で、allocator / scheduler / request state の進行分岐ではない。
- 結論: この採取点ではゲーム進行状態の分岐は確認できない。分岐は draw / scene float の丸め差または表示 packet 差として扱う。したがって RAM 分岐そのものは main dispatch 継続の blocker ではない。ただし Step2 を main へ統合する理由にはしない。理由は deterministic LTO OFF 側で FPS 改善が確認されていないため。

## Supersede 範囲

- 既存の `docs/ai/decisions/2026-12-03-jumpin-batch-answer-fps-rebase.md` の FPS rebase 方針を置き換えるものではなく、DriveReview v3 の最終判断として追記する。
- Step2 技術候補自体の廃棄判断ではない。統合採用しないという運用判断のみ。
