# GGPO 統合（Phase 09）— ライブラリ組込＋frame delay 2＋rollback 検証

**Status**: 進行中（Stage 2 完了）
**Date**: 2026-12-09
**Next Action**: Stage 3: 駆動ループ接続（GGPO セッション駆動 synchronize_input→step→ggpo_advance_frame・run() env-gated ラップ）+ frame delay 2 + launcher 変数（§13.6）+ CMake src/runner include dir（main.cpp が ggpo_session.h を include）

## 意図 / 背景

ユーザー決定（2026-12-09）: GGPO 統合（Phase 09）へ継続的に進む。P2-b（D3 解消・commit d902331/d6a7f89）は完了済みで、lossless rollback のサブシステム巻き戻し基盤を提供。

**目的**:
1. **GGPO ライブラリ統合** — ビルド検証済み GGPO（scratch/ggpo_build_test/・pond3r/ggpo・MIT・commit 7ddadef・GGPO.lib import 4962B + GGPO.dll 71168B + ggponet.h）をゲーム本体へ統合。設計書 §3（API）/§4（simulation loop→advance_frame）/§12/§13/§14 に従う。
2. **frame delay** — 初期値 2（§12.4・ユーザー決定 2026-12-09・断裂優先）。ランチャーから変更可能な変数（§13.6・hokuto_launcher）。
3. **rollback 動作検証** — save/load/step による rollback が GGPO 経由で動作することを確認 + D1/D2/D4 決定論維持。

**範囲外**: jump-in 保留・P1-a 延期（hostDeadline リーク確認されない限り再開しない）・オンライン対戦の実用化（シグナリング/マッチング/接続待ちゲート）と単一フォルダへのパッケージ化は GGPO 統合後の段階。

## 調査結果 / 変更内容

### Stage 0 探索 2026-12-09（GGPO 接続点の特定）

**既存機構（GGPO 統合で再利用・再実装不要）**:
- `PS2Runtime::step(const FrameInput&)`（ps2_runtime.cpp:5664）— 決定論的単一フレーム進行。`PS2X_SCHED_DETERMINISTIC=1` 必須（無効なら error+return false）。入力は `padBackend().setInjectedMask(frame.buttons, true)`（frame-locked 論理入力・readState 最優先・§14.2）で注入 → `setTargetVSyncTick(vsyncTick+1)` → `run()` → `clearStopRequest()` → `setTargetVSyncTick(0)`。進行有無を返す。**= GGPO `advance_frame` callback のフックそのもの**（STEP テストで step loop ≡ single run drift=0 検証済み）。
- `FrameInput`（ps2_runtime.h:757）— `{uint64_t frameNumber=0; uint32_t buttons=0xFFFFu（released）}`。GGPO input_size は buttons（uint32）または FrameInput 整体。
- `saveState(GameState)` / `loadState(GameState)`（ps2_runtime.cpp:5255/5365）＋ `saveStateDelta`/`loadStateDelta`（:5559/5588・dirty-page）＋ `acquireSaveBuffer`（:5653）。**= GGPO `save_game_state`/`load_game_state` callback のフック**。
- `GameState`（ps2_runtime.h:566）— rdram（32MB vector）+ scratchpad/iopRam（dead buffer）/gsVram + iopState/gs/vif0/vif1/dma/eeTimers/tlb/ioRegisters/vu1Interpreter 等 + `PS2_GAME_STATE_FIELDS` X-macro（:652・30 field）。GGPO save_game_state は flat `unsigned char*` buffer 必須 → **GameState の flat 直列化層が要る（§5.4・Stage 2 作業）**。vector（rdram 32MB 等）は struct 内非連続なので raw struct copy 不可・明示 serialize 要。
- runner エントリ `ps2xRuntime/src/main.cpp:197` — main → `runtime.initialize` → `loadELF` → （`PS2X_DETERMINISM_TEST` env → runGapTest/D1/D4・gated） else `runtime.run()`（realtime blocking・§4.1 host-clock vblank）。
- CMakeLists（ps2xRuntime/CMakeLists.txt）— `ps2_runtime` STATIC lib（src/lib + Kernel）+ `ps2EntryRunner` executable（src/runner + generated + main.cpp）+ `hokuto_launcher`（Win32 dialog・src/launcher/main.cpp:1129・runner env 組立＋ps2EntryRunner 起動）。依存パターン: raylib/SDL2/imgui=FetchContent（GitHub）・ffmpeg=ExternalProject（prebuilt DLL download）+ IMPORTED + POST_BUILD DLL staging（`ps2x_stage_ffmpeg_runtime_dlls`・**GGPO 組込の模型**）・third_party/pcsx2gs_ref=ローカル vendoring（gitignored・runtime DLL を env で配置）。
- launcher（hokuto_launcher）= **frame-delay 変数の置き場**（§13.6・runner env を組立て ps2EntryRunner を起動するため、env 経由で frame delay を runner へ渡せる）。

**GGPO 成果物**（scratch/ggpo_build_test/・pond3r/ggpo・commit 7ddadef「Merge PR #46」・MIT LICENSE）:
- `b2/lib/x64/Release/GGPO.lib`（4962B・**import lib**・DLL ビルド）+ `b2/bin/x64/Release/GGPO.dll`（71168B・winmm/ws2_32 依存）+ `src/include/ggponet.h`（21596B・自己完結 C API・`<stdarg.h>` のみ include）+ `LICENSE`。
- ggponet.h API（実読確認）: `GGPOSessionCallbacks`（begin_game/save_game_state`(buffer,len,checksum,frame)`/load_game_state`(buffer,len)`/log_game_state/free_buffer/advance_frame`(flags)`/on_event・全実装必須）/ `ggpo_start_session(session,cb,game,num_players,input_size,localport)` / `ggpo_add_player` / `ggpo_set_frame_delay(session,player,delay)`（**初回 synchronize_input 前必須**・ggponet.h:425）/ `ggpo_synchronize_input(session,values,size,disconnect_flags)`（毎フレーム・rollback 中も）/ `ggpo_advance_frame(session)`（毎フレーム進行後・rollback 中も）/ `ggpo_idle(session,timeout)` / `ggpo_close_session` / **`ggpo_start_synctest`**（決定論検証・毎フレーム prediction+verify 二重実行・checksum 不一致で abort・§3.4）。`GGPO_SHARED_LIB` 定義で dllimport（GGPO_SDK_EXPORT 未定義時）。

**統合アーキテクチャ（設計書 §4.2・GGPO セッションが駆動ループを置換）**:
- 毎フレーム: `ggpo_add_local_input`（local 入力）+ `ggpo_synchronize_input`（used inputs 取得・非 OK なら state 進めず停止）→ `step(used_inputs)`（1 guest frame・§14.2 注入経路）→ `ggpo_advance_frame(frame)`。
- rollback 時: GGPO が `load_game_state`（→ GameState 逆直列化 + loadState）→ `advance_frame`（再実行 each・各々 step + ggpo_advance_frame）。
- save_game_state: GameState を flat buffer へ serialize（rdram 32MB + subsystem POD blob）+ checksum。free_buffer: 解放。
- presentation（GS 描画・音声）は simulation の外（rollback 確定後のみ・§4.2）。研究計装は non-game state。
- frame delay=2（ggpo_set_frame_delay・local player 毎・初回 synchronize_input 前・launcher env 経由）。

**計画（多段階・各段階記録/commit/push）**:
- **Stage 1**: GGPO ビルド組込 — third_party/ggpo/ vendoring（ggponet.h + GGPO.lib + GGPO.dll + LICENSE + provenance）+ CMake IMPORTED lib `ggpo` + POST_BUILD GGPO.dll staging + ps2EntryRunner リンク。ビルド成功確認。
- **Stage 2**: GGPOSessionCallbacks 実装 — GameState flat 直列化層（save/load buffer↔GameState）+ callbacks（save_game_state/load_game_state/advance_frame=step/free_buffer/begin_game/log_game_state/on_event） bridging。
- **Stage 3**: 駆動ループ接続 — GGPO セッション駆動（synchronize_input→step→advance_frame・run() 置換/ラップ・新規モード env-gated）+ frame delay 2 + launcher 変数（§13.6）。
- **Stage 4**: rollback 動作検証 — synctest（決定論 + rollback 二重実行検証・§3.4）またはローカル検証 + D1/D2/D4 決定論維持確認。

### Stage 1 GGPO ビルド組込 2026-12-09（完了・exit 0）

**Vendoring（`ps2xRuntime/third_party/ggpo/`・gitignored・ローカル）**:
- `docs/ai/tmp/ggpo_vendor_stage1.ps1` で scratch/ggpo_build_test/ から複製: `include/ggponet.h`（21596B）+ `lib/GGPO.lib`（4962B・**import lib**・DLL ビルド）+ `bin/GGPO.dll`（71168B）+ `LICENSE`（MIT）。
- **Provenance**: pond3r/ggpo・commit `7ddadef8546a7d99ff0b3530c6056bc8ee4b9c0a`（remote https://github.com/pond3r/ggpo.git）。SHA256: ggponet.h=`FA1F0D7C…AA9FE29` / GGPO.lib=`9D5F334B…61E0E2CA` / GGPO.dll=`90ADAC0C…CB934494` / LICENSE=`0CC7FDB8…C4580288`（全文サロゲートは third_party/ggpo/PROVENANCE.md・gitignored）。
- build（§12.2・検証済み）: VS2022 MSVC 14.44.35207 + CMake 4.4.4 + `-DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DGGPO_BUILD_VECTORWAR=OFF` → shared（GGPO.dll + import lib）・winmm/ws2_32 依存。

**CMakeLists（`ps2xRuntime/CMakeLists.txt`・game_overrides_hokuto ブロック後）**:
- `add_library(ggpo SHARED IMPORTED GLOBAL)`: IMPORTED_IMPLIB=`lib/GGPO.lib` + IMPORTED_LOCATION=`bin/GGPO.dll` + INTERFACE_INCLUDE_DIRECTORIES=`include` + INTERFACE_COMPILE_DEFINITIONS=`GGPO_SHARED_LIB`（ggponet.h の dllimport 経路）。
- `target_link_libraries(ps2EntryRunner PRIVATE ggpo)` + `target_compile_definitions(ps2EntryRunner PRIVATE PS2X_GGPO_AVAILABLE=1)`（Stage 2/3 の GGPO コード条件コンパイル用）。
- POST_BUILD `copy_if_different bin/GGPO.dll → $<TARGET_FILE_DIR:ps2EntryRunner>`（ffmpeg DLL-staging パターン踏襲）。
- `if(EXISTS …)` ガード: 成果物欠如時 WARNING + GGPO 無効化（fresh clone への graceful degrade・Stage 2/3 コードは PS2X_GGPO_AVAILABLE でガード）。

**Build 検証（`ninja_main_dev_noltcg.ps1 -Mode build -Parallel 4`・BuildDir scratch/build/PS2Recomp_unified_dev_noltcg_ninja）**:
- 再構成成功: `-- GGPO: import lib + include linked; GGPO.dll staged (third_party/ggpo)` + Configuring done 5.6s。
- full runner 再コンパイル（`PS2X_GGPO_AVAILABLE=1` が compile flags 変更 → 全 TU 再コンパイル・24 step・generated functions part 000-016 が重い）+ link（[21/24] Linking）。
- **exit code 0**: status exited + 再実行 `ninja: no work to do.` + `$LASTEXITCODE=0` で完了・成功を実確認（AGENTS.md「成果物の存在だけでは成功としない」対応）。
- exe: ps2EntryRunner.exe **16:06:03 更新**（ビルド前 15:00:42）・size 60,118,528（**同一** — GGPO 未参照のため linker が未使用 import を drop・Stage 2 で GGPO コードが参照して初めて依存化・予想通り）。
- **GGPO.dll staging 確認**: exe 同ディレクトリに `GGPO.dll`（71168 bytes・16:06:04・POST_BUILD 成功・ffmpeg avcodec 等 + SDL2.dll と並ぶ）。
- コンパイル/リンクエラーなし。

**結論**: Stage 1 完了 — GGPO が runner ビルドでリンク可能になった（import lib + include + DLL staging + PS2X_GGPO_AVAILABLE）。GGPO コードは未参照（Stage 2 callbacks で参照 → GGPO.dll runtime 依存化）。third_party/ggpo/ は gitignored（provenance は PROVENANCE.md + 本ファイルに記録・再取得/再ビルド可能）。CMakeLists.txt は scratch→vendor/unified（正典）同期 + コミット対象。

### Stage 2 GGPOSessionCallbacks 実装 2026-12-09（完了・exit 0 検証済み）

**設計決定（確定・GGPO sync.cpp/ggponet.h 実読に基づく）**:
- **ハンドル方式（§5.4 裁量）**: sync.cpp 実測で save buffer は不透明保管（`buf` を store/pass/free のみ・content 非精査・`cbuf` は int len）。buffer = ヒープ確保 `{uint32 frame}` ハンドル（非NULL・len=sizeof=4 で sync.cpp:189 `ASSERT(state->buf && state->cbuf)` 充足）。実状態はサイドテーブル `std::map<uint32_t, GameState>`（frame→状態）に保持 → **flat 直列化層（~1000行・IopStateSnapshot が vector/string/map 含む）不要**。サイドテーブル ≤10 frame（GGPO リング `MAX_PREDICTION_FRAMES+2`・free_buffer で逐次 eviction）≈370MB（検証許容・delta/プール最適化は後段）。
- **checksum（`_synctestMode` 分岐）**: normal=`ggpoSessionRdramHash64`（ワード単位 4レーン FNV-1a 64・~3ms/32MB。canonical r011Fnv1a はバイト単位移行 ~45ms で per-frame には過 heavyweight）のみ。synctest=`^ computeSaveStatePartsHash().aggregate`（rdram 以外の全サブシステム・ggpo-rollback-design §14.3・prediction-vs-actual 検証の感度重視）。`step()` の `frameNumber` は診断ログ専用と確認（実進行は vsyncTick・`setTargetVSyncTick(before+1)`→`run`）→ session 内 `_framesSimulated` カウンタを注入。
- **callback マッピング**（ggponet.h 署名実読）: `begin_game`（deprecated・return true）/ `save_game_state(unsigned char**, int* len, int* checksum, int frame)`（`saveState`→サイドテーブル[frame] + checksum + ハンドル確保）/ `load_game_state(unsigned char*, int len)`（ハンドル→frame→サイドテーブル→`loadState`）/ `free_buffer(void*)`（サイドテーブル erase + ハンドル delete）/ `advance_frame(int flags)`（rollback 時: `ggpo_synchronize_input`→`step`→`ggpo_advance_frame`・ggponet.h 規約）/ `log_game_state`（frame 記録・full dump は後退・rollback 正しさ非依存）/ `on_event`（ログ）。
- **ドライバ interface**: `advanceOneFrame(localButtons)` = `ggpo_add_local_input`→`ggpo_synchronize_input`→`step(inputs[0])`→`ggpo_advance_frame`（Stage 3 主ループが使用・rollback は synchronize_input 内部で onAdvanceFrame 経由）/ `pumpNetwork(timeoutMs)` = `ggpo_idle` / `startSession(numPlayers, port, frameDelay)`（local player 1 追加 + `ggpo_set_frame_delay` 初回 sync 前・§12.4）/ `startSynctest(numPlayers, frames)`（§3.4・synctest mode）。
- **単一セッション**: GGPO C callback は user context 無し __cdecl 関数ポインタ → file-static instance pointer（`ggpoSession_active`・anonymous namespace trampoline）で dispatch。1 Ps2GgpoSession が 1セッション保持。
- **配置/ガード**: `src/runner/ggpo_session.{h,cpp}`（glob CONFIGURE_DEPENDS 自動 pickup）。ヘッダは ggponet.h 不要（`struct GGPOSession` forward decl・`GGPOEvent` は anonymous-struct typedef のため header に出さず on_event は trampoline内処理）。`#ifdef PS2X_GGPO_AVAILABLE` で実装/stub 分岐（third_party 欠如でもリンク可・fresh clone graceful）。`src/runner` include dir は Stage 3 の main.cpp 変更と同時に追加（Stage 2 は ggpo_session.cpp が同ディレクトリヘッダを include するのみで不要・全 TU 再コンパイル回避）。
- **input**: `input_size=sizeof(uint32_t)=4`（buttons マスク）・`inputs[GGPO_MAX_PLAYERS]` バッファ・`inputs[0]` を guest 入力をして `step` に注入（`padBackend().setInjectedMask`・§14.2）。multi-player マッピングは Stage 3+。
- **deferred（Stage 3+）**: サイドテーブル cold alloc 最適化（~7ms/frame・§14.1-C `acquireSaveBuffer` / free-list 再Utilize）・remote player 追加（online 2P）・`log_game_state` full dump・checksum の per-frame コスト実測（partsHash は gsVram/iopRam バイト単位のため要計測）。

**files**:
- `src/runner/ggpo_session.h`（4694B）: Ps2GgpoSession クラス宣言（public ドライバ API + callback bridge on* + private サイドテーブル/状態）。copy 禁止（`_runtime` 参照メンバ + セッション所有）。
- `src/runner/ggpo_session.cpp`（15815B）: `#ifdef PS2X_GGPO_AVAILABLE` 実装（anonymous namespace: ggpoSession_active + 7 trampoline + ggpoSessionRdramHash64 + ggpoSession_fillCallbacks / クラスメソッド本体）+ `#else` stub（startSession 等は false・ログ）。

**build 検証（完了・exit 0）**:
- 1回目 `ggpo_stage2_build`（pid 17000・18秒・16:33 検知）: **exit:1** — `ggpo_session.cpp:230` error C2664: `ggpo_start_synctest` 第3引数は `char *game`（**non-const**・ggponet.h:372・`ggpo_start_session` の `const char *game` と非対称）に対し文字列リテラル `"HokutoConvert"`（const char[14]）を渡した → MSVC `/Zc:strictStrings` 拒否。unity バッチは 230 行目まで到達＝他 callbacks（save/load/free/advance/begin/log/event・hash 関数）はコンパイル通過。
- 修正: `char gameName[] = "HokutoConvert";`（mutable 配列）を start_synctest に渡すよう変更。
- 2回目 `ggpo_stage2b_build`（pid 9028・26秒・16:34 完了）: **exit:0**。ログ `[1/3] Building unity_0_cxx.cxx.obj` → `[2/3] Linking ps2EntryRunner.exe`・FAILED/error 行なし。
- **成果物実確認**（AGENTS.md「終了コードだけで済ませずログ末尾と成果物の更新日時・サイズを併せ」）: exe **16:34:16 更新**（ビルド前 16:06:03）・size **60120064B**（ビルド前 60118528B・**+1536B**）— ggpo_session.cpp が ggpo_* 関数を参照したため GGPO.dll import table が追加され exe 増大（Stage 1「GGPO 未参照＝size 同一」から依存化へ移行・GGPO コードが実際にリンクされた証跡）。GGPO.dll 71168B staging（POST_BUILD copy_if_different・content 同一のため mtime 16:06:04 据え置き＝正常）。
- 再実行 `tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build -Parallel 4`: `ninja: no work to do.` + `$LASTEXITCODE=0`（idempotency・完了実確認）。
- build 通知: ggpo_stage2_build（exit:1・ack 済み already-recorded）/ ggpo_stage2b_build（exit:0・通知到着＋手動検証済み・AGENTS.md「通知到着＋処理済みなら ack 不要」により ack せず）。

**.gitignore 例外（canonical snapshot 追跡用）**: `vendor/unified/PS2Recomp/.gitignore` の `ps2xRuntime/src/runner`（ディレクトリ丸ごと ignore・generated 配下）を `ps2xRuntime/src/runner/*`（content ignore）+ `!ps2xRuntime/src/runner/ggpo_session.h` / `!...ggpo_session.cpp`（hand-written 例外）へ変更。generated（register_functions.cpp・ps2_recompiled_functions.cpp・generated/）は `*` で引続き ignore（`git check-ignore` で register_functions.cpp → `src/runner/*` match 確認）、ggpo_session.{h,cpp} のみ追跡化（`git add --dry-run` で両 file の add 確認）。scratch→vendor バイト同一同期済み（SHA256 一致・cpp 16067B = 修正後版 = build exit 0 と整合）。CMakeLists.txt は Stage 1 状態のまま無変更（`src/runner` include dir 追加は Stage 3 の main.cpp 変更と同時に — Stage 2 は ggpo_session.cpp が同ディレクトリヘッダを include するのみで不要・全 TU 再コンパイル回避）。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
