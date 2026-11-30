# Backlog

## P0 (Critical)

- [x] **R010 G1 blocker の heap 確保失敗は解消済み（run91 実測で record manager pool が生成され、`sub_001CDD40` の無限循環は未観測）。** 残る技術的根拠: ゲスト dlmalloc `malloc`（`0x119CB8`）と `sys_alloc`（`0x119A60`）がビルド済み生成物で `ps2_stubs::malloc_r` / `malloc_extend_top` に差し替えられている事実。移植側上限は `0x2000000`、async callback stack floor は `0x1F00000` で通過。参照: `reference/guest-heap-allocator-layout.md` §10、`decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md`、`known-issues/KI-20261127-15`、`known-issues/KI-20261126-13`、`known-issues/KI-20261126-14`
- [x] 案 B（移植側 heap 上限 `kGuestHeapHardLimit` / `kDefaultGuestHeapEnd` を 0x2000000 へ）の単独隔離検証 run36: 確保成功、`alloc-fail` 0 件、`mgr-create` 到達。正式採用判断は未実施。参照: `decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §10
- [x] 案 A（スタブ解除）の単独隔離検証 run37: ゲスト `sbrk` 経路は復旧するが `0x1F00000` 上限で 24 MB 要求が失敗。参照: `decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §11
- [x] 案 B + 案 A 単純併用 run38: `EndOfHeap=0x2000000` でもゲスト `sbrk` 終端 `0x2010000` が RAM 上限を超過して失敗。参照: `decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §12
- [x] 案 B 最小実装候補（heap limit 0x2000000 / callback floor 0x1F00000 分離）の副作用レビュー: run36 / run38 / run40 基準で「heap/callback 重複は条件付き」「callback floor 分離は必須」「guestMalloc/guestFree 分割結合は限定的に問題なし」「target-candidate 監視は影響なし」「Phase06/GGPO 確保量と guard 挙動は未確認」と分類。正式採用判断は未実施。参照: `decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §13
- [x] caseB watch run40: heap 確保成功を task queue watch 付きビルドで再現。`0x2FC3AC` / `0x2FC3B0` への non-zero write は tick 9120 まで未観測。参照: `tasks/2026-11-26-r004-instruction-coverage.md` run40 節、`decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` §14
- [x] R004 object callback `+0x64` / `+0x28` 静的追跡: `sub_00253F90` の caller 3 件、source object `+0x4 == 0xB` で `+0x64`、`+0x4 == 0xA` で `+0x50` へ保存する分岐、`sub_00242E80` / `sub_001330A0` の `+0x64 -> +0x28` consumer を確認。参照: `tasks/2026-11-26-r004-instruction-coverage.md` object callback 静的追跡節
- [ ] R004 object callback runtime 型対応確認: run41 baseline heap では未到達、run42 caseB heap では heap 成功だが object target が `dispatchGuestBranch` 経由で 0 件。次は generated function entry 側診断で直接呼び出し経路を含む到達を確認する。
- [ ] R004 dynamic entry 登録チェーン: run54 / run55 / run56 / run57 / run58 / run59 / run60 / run61 / run62 で `0x2a46b0`, `0x145750`, `0x145550`, `0x144f50`, `0x1451b0`, `0x2a4670`, `0x29fe20`, `0x29fea0`, `0x2a45f0`, `0x283950` を登録し、request handler / pump / DMA / GS textured draw / memory card 検索 / display packet builder 候補まで到達。run62 の missing target は `0x143c60`。run63 で `0x143c60` 登録済み。次は `0x2F9140` scene handler table の未登録入口、asset wrapper 誤分類実験、display packet builder 経路を優先する。参照: `tasks/2026-11-26-r004-instruction-coverage.md` run57-run63 節、`scratch\r004_scene_handler_table_registration.txt`
- [ ] **R004 dynamic dispatch candidate loop 現行 blocker: `0x1f7e30`。** 2026-11-30 時点で diag82 fast run PASS / `last_pc=0x1f8970` / `RA=0x280e00`、静的 batch 4候補 apply 後の `diag83_fast_batch4_run` PASS / `last_pc=0x1fe030` / `RA=0x28112c`。harvest は `scratch/r004_candidates_diag83_run.txt` の `0x001FE030` 1件、diag82 vs diag83 common vblank `100..13500` state compare は `DETERMINISTIC`。batch 候補 `0x1f8930`, `0x1ffcd0`, `0x1ffd20` の個別 label/target は runtime log へ直接出なかったが、`0x1f8970` blocker 解除と次候補前進を同時観測した。次 candidate batch は `scratch/r004_candidates_diag83_static_batch.txt` として `0x001FE030`, `0x001FDFB0`, `0x001FDFE0`, `0x001FE020`, `0x0020D340`, `0x0020B920`, `0x00200CC0`, `0x00205C90`, `0x001CFBE0`, `0x0013A9E0` を apply / audit 済みで、raw audit PASS、combined applied audit `candidate_count=116` / `verdict=PASS`。`diag84_fast_batch3_run` 完了: `exit:0` / elapsed `16分57秒` / `last_pc=0x1f7e30` / `RA=0x280dd4`、harvest `scratch/r004_candidates_diag84_run.txt` 1件、diag83 vs diag84 common vblank `100..13500` state compare `DETERMINISTIC`。次 candidate `0x1f7e30` apply / raw audit PASS / combined audit `candidate_count=117` PASS、`diag85_fast_1f7e30_build` 完了 / `diag85_fast_1f7e30_run` 実行中。目視ではタイトル画面から対戦デモへ入る時点のランナー終了は解消したが、対戦デモ内でのランナー終了と低 FPS が残る。ここでいうクラッシュは、デモが続けられなくなるランナーの予期しない終了を指す。host 側では diagnostic stop により exit code `0` になるため、native access violation とは別扱いで追跡する。visual では低 FPS が支配的で、数秒だけ 60fps へ戻る時間帯が複数ある。diag81 vs diag82 / diag82 vs diag83 common vblank `100..13500` state compare は DETERMINISTIC。diag67/diag68 (PDB track) 対 diag69..diag83 (fast track) の分歧は build track 側の差として扱う。通過済みまたは進行確認済みの候補は `0x247150`, `0x1fff80`, `0x23f800`, `0x24f790`, `0x1fca30`, `0x1e2ad0`, `0x23a330`, `0x2472c0`, `0x23f6f0`, `0x2394a0`, `0x24f680`, `0x1e2160`, `0x1e2150`, `0x1e2d30`, `0x24f670`, `0x24f020`, `0x24efc0`, `0x24efa0`, `0x2000c0`, `0x1fca20`, `0x2452f0`, `0x247230`, `0x2472d0`, `0x1f89a0`, `0x1ffd70`, `0x1f8970`, `0x1fe030`。static batch candidate discovery を恒久手順化するかは、diag84 以降の実測で判断する。評価は registration correctness / execution confirmation / runtime stability を分離し、`DETERMINISTIC` だけでは候補実行を保証しない。参照: `docs/ai/reference/r004-dispatch-candidate-loop.md`。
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
