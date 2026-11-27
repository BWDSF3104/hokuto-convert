# Backlog

## P0 (Critical)

- [ ] **R010 G1 blocker の heap 確保失敗を解消する。** 直接原因は確定済み: ゲスト dlmalloc `malloc`（`0x119CB8`）と `sys_alloc`（`0x119A60`）がビルド済み生成物で `ps2_stubs::malloc_r` / `malloc_extend_top` に差し替えられており、ゲストの `sbrk` / `EndOfHeap` 経路が一度も実行されないまま移植側 `allocateGuestBlockLocked` の空きブロック不足で 0 になっている。参照: `reference/guest-heap-allocator-layout.md` §10、`decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md`、`known-issues/KI-20261127-15`、`known-issues/KI-20261126-13`、`known-issues/KI-20261126-14`
- [ ] 案 B（移植側 heap 上限 `kGuestHeapHardLimit` / `kDefaultGuestHeapEnd` を 0x2000000 へ）と案 A（スタブ解除）の単独検証。**実装はユーザー判断待ち**（`decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §7）
- [x] 残存 `guest-branch Return target=0x0`（KI-20261126-08）— callback / syscall stub の正常 sentinel として分類済み。blocker ではない（診断ログ上限の問題のみ `KI-20261126-09`）
- [x] ユーザーの ISO パス受領 → R002 完了、R003 一部完了、R004 L1 完了、R006 FARC/PALH/TEXH/VAGp sample 解析完了。参照: `docs/ai/reference/external-input-paths.md`
- [ ] R006 の `GIBM` 非 audio 形式を確定する。索引・nested FARC・child tag→magic・request packet・**TEXH コンテナと decoder（`func_290600` / `func_290880`・4-bit LZ77・展開後 `ceil(w*h/16)*16`・全 501 block byte 精度再現済み）**・**PALH 色形式（u16 1:5:5:5・bit15=1）**・**EE 側 channel table 0x35D700 / slot table 0x360A48** は確定済み（`reference/hk-idx-container-layout.md` §9〜§9C・§13・§13A）。索引から payload 取得までの抽出経路は `hk_extract_bin.py` → `hk_idx_structure.py` → `hk_payload_survey.py` で全 749 entry に対して再現済み。残は PALH/TEXH の R/G/B 並び順と GS 配置・runtime asset ID 対応・`Dbc_Manager` socket 毎 device operation index 0..5 の API 対応・GIBM consumer 経路（IOP 側 server 登録、rpc_number jump table、packet field 読み書き、EE 側 RPC wrapper の packet field 意味、EE 側 FILEIO / iopheap / loadfile bind `0x80000001` / `0x80000003` / `0x80000006`、fileXio 風 rpc_number 候補、HK_I.IDX / HK_B.BIN の CDVD search file 経路 `0x80000597` は `module.pak`・生成コード・実行ログで確認済み）
- [ ] PCSX2 の導入とバージョン記録 → R005 のアドレス実測・R009 の状態保存一致性試験（G4）
- [ ] 方式 D（PCSX2 上ロールバック）を評価対象に含めるかのユーザー承認。参照: `decisions/2026-11-26-provisional-architecture-b-with-gates.md`

## P1 (High Priority)

- [ ] Dustloop「Hokuto No Ken Wiki」のフレームデータ・ヒットボックス取得可否と網羅性の確認（GAME_MECHANICS の数値確定）
- [ ] romhacking hack #6903 v2 の実パッチファイルと作者ブログを取得し、変更箇所の実測値を確定（R008 未完部分）
- [ ] PS2Recomp をビルドし `ps2x_tests` の失敗命令一覧を取得（ISO 不要の部分だけ先に行える）
- [ ] コマンド入力の資料間不一致（グレイヴシュート）を実機/PS2 版で確定

## P2 (Normal Priority)

- [ ] 仕様書記載の assemblergames 開発者スレッドの再検索（URL 破損。`known-issues/KI-20261126-01`）
- [ ] Demul 導入とアーケード版（Atomiswave）の動作確認 → PS2 版との差分観測手順の確定（R007 未完部分）
- [ ] PCSX2-MCP のライセンス・保守状態・現行 PCSX2 との互換確認
- [ ] PSRetrox の LICENSE.md の種類確認（参照実装利用の可否判断）
- [ ] 高画質化 AI 超解像モデルの候補比較（Phase 07 用。GPU 負荷含む）
