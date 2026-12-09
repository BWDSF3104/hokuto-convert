# GGPO 統合（Phase 09）— ライブラリ組込＋frame delay 2＋rollback 検証

**Status**: 完了
**Date**: 2026-12-09
**Next Action**: なし（オンライン実用化・パッケージ化は別段階）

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

### Stage 3 駆動ループ接続 2026-12-09（完了・smoke test PASS）

**設計（設計書 §4.2/§7.2/§12.4/§12.7/§13.1 + runGapTest STEP テンプレート）**:
- **GGPO モード（env-gated）**: main.cpp `PS2X_GGPO_MODE=synctest|session` → `Ps2GgpoSession` による headless 固定ステップ駆動ループ。毎フレーム `pumpNetwork`（`ggpo_idle`・packet 転送 + rollback の大半・§12.7 毎フレーム必須）→ `advanceOneFrame`（`ggpo_add_local_input`→`ggpo_synchronize_input`→`step`→`ggpo_advance_frame`・§4.2/§7.2）。unset → 従来 `run()`（realtime blocking）。`PS2X_DETERMINISM_TEST` と同 env-gated パターンで `runtime.run()` の前に注入。
- **headless simulation（§13.1）**: step 駆動（カウンタ基準・wall-clock/presentation 非依存）。GS/audio presentation は別層（後段・§13.1 line 491: presentation ループは別スレッド/タイマが確定 frame state を 60fps 消費・simulation は待たない）。§13.1 実測済み: simulation-only（step・GS presentation なし）≡ フル run() の state 一致 → presentation/pacing の有無は state を変えない。
- **入力源**: Stage 3/4 は決定論的テスト入力（`0xFFFF` released・determinism test §14.2 整合・`runGapTest` STEP も同値使用）。pad/ControllerMap（§12.6 物理→論理ビット列）入力はオンライン実用化段階で combine（範囲外・ユーザー指示）。
- **frame delay**: `PS2X_GGPO_FRAME_DELAY`（default 2・§12.4 ユーザー決定 2026-12-09・断裂優先）。session mode は `ggpo_set_frame_delay` へ渡す（初回 synchronize_input 前必須・ggponet.h:420-427）。synctest mode は 0（ローカル検証・ネットワーク delay 不問）。
- **stop 条件**: `PS2X_GGPO_TARGET_FRAMES`（default 300）。`advanceOneFrame` 失敗時（§7.4 prediction barrier / peer disconnect → GGPO 停止報告）は state を進めずループ break（guessed input で進行しない・TEST_STRATEGY R4）。
- **前提**: `PS2X_SCHED_DETERMINISTIC=1`（step 前提・§14.2・無効なら step error+false）。GGPO モード実行には本 env 必須（launcher/test harness が設定）。
- **include 方針（Stage 2 計画 supersede）**: main.cpp は相対 include `runner/ggpo_session.h`（`#ifdef PS2X_GGPO_AVAILABLE` 内）採用。Stage 2 記録の「include dir は Stage 3 で追加」は **不採用**（相対 include で代替）— `target_include_directories` 変更は全 runner TU 再コンパイル（heavy）を引き起こすため。MSVC は quoted include をネストファイル（main.cpp=src/）基準で解決（unity build でも有效・`src/runner/` 相対で header 到達）。CMakeLists.txt は Stage 1 状態のまま無変更。
- **launcher 変数（§13.6）**: `Settings.ggpoFrameDelay = 2`（launcher_win32.h）+ ApplyEnv が `PS2X_GGPO_FRAME_DELAY` 設定（launcher_win32.cpp・clamp >=0・fpsLimit/gsScale パターン準拠）。GUI コントロール / ini 永続化は後段（オンライン段階）。runner は env unset 時(default 2)でも同一 → 非 GGPO 起動は非影響。
- **deferred（Stage 4+）**: synctest 実行検証（§3.4・prediction+verify 二重実行 + checksum 一致）/ D1/D2/D4 決定論維持確認 / 実 pad 入力 combine / presentation 層（§13.1）/ frame delay 実測調整（§12.4 プロトコル）。

**files**:
- `src/main.cpp`: GGPO include block（`#ifdef PS2X_GGPO_AVAILABLE` + 相対 include）+ env-gated 駆動ループ（`runtime.run()` 前・`PS2X_DETERMINISM_TEST` の後）。初回 build（ggpo_stage3_build）は exit 0 だが C4566 警告（main.cpp:402 文字列リテラル内 em dash `—` U+2014・コードページ 932 表示不能）→ 修正: 文字列リテラル + コメントの em dash/矢印 `→` を ASCII（`-`/`->`）化（§ 設計参照は維持・コメント内 §/— は非フラグだが警告文字と同種ののため置換）。
- `src/launcher/launcher_win32.h`: `Settings.ggpoFrameDelay = 2` フィールド追加（gsScale 後・§12.4/§13.6 コメント）。
- `src/launcher/launcher_win32.cpp`: ApplyEnv に `PS2X_GGPO_FRAME_DELAY` 渡し追加（PCSX2GS_SCALE 後・clamp >=0）。

**build 検証（完了・exit 0・両ターゲット clean）**:
- `ggpo_stage3b_build`（main.cpp C4566 警告修正検証）: exit 0 / 13秒 / ログ末尾 clean（警告 C4566 再発なし・error なし）→ exe `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe` 16:52:58 / 60128256B（Stage 2 基準 +8192B = GGPO 駆動ループコード増）/ GGPO.dll staging 71168B。
- `ggpo_stage3_launcher_build`（-Target hokuto_launcher）: exit 0 / 8秒 / ログ `[1/6]`〜`[5/6] Linking CXX executable ps2xRuntime\hokuto_launcher.exe` clean → exe 16:54:36 / 1910272B。

**smoke test ハング発見 + boot 修正（prepareSimulationBoot）**:
- 現象: `PS2X_GGPO_MODE=synctest` + `PS2X_SCHED_DETERMINISTIC=1` + `PS2X_GGPO_TARGET_FRAMES=30`（ELF scratch/extracted/SLPM_666.60）実行 → `[ggpo] synctest started` / `[ggpo] driver loop` / `[ggpo:event] code=1003`（GGPO_EVENTCODE_RUNNING）後、30 frame 完走せずハング（120秒 timeout・孤児プロセス kill 済み）。
- 根本原因: GGPO 駆動経路は `run()` を迂回するため、`run()` が行う boot 初期化が一切実行されない — `ps2_stubs::resetSifState` / `resetIop` / `resetAudioStubState` / `resetMpegStubState` + `initializeEeKernelState(rdram)` + cpuContext（r4/r5/r29・debugPc/Ra/Sp/Gp）+ **`m_eeScheduler->reset(rdram, cpuContext)`**（run() gameThread・ps2_runtime.cpp:4025）。`step()` の前提は「initialized scheduler」（ps2_runtime.h:754-756 コメント・`deterministicEnabled` は env static read のみで scheduler 状態は検査しない）→ 未 reset scheduler で `m_eeScheduler->run()` が未初期化状態（rdram/callbacks/PC 上下文なし）で実行されハング。既知パターンは `runDeterminismTest` の simulation-only boot（6425-6436）と `runGapTest` STEP（6200-6214: reset → scheduler->reset → step ループ）。
- 修正: public `PS2Runtime::prepareSimulationBoot()` 新設（ps2_runtime.h 宣言 step() 直後 / ps2_runtime.cpp 実装 step() 直前）= runDeterminismTest の simulation-only boot（stub reset 群 + initializeEeKernelState + r4/r5/r29 + debugPc/Ra/Sp/Gp）+ `m_eeScheduler->reset(rdram, cpuContext)` を一体化。main.cpp GGPO モードはセッション start 成功後・駆動ループ前に呼び出し（comment: step-driven loop replaces run()'s host loop）。`run()` / `runDeterminismTest` は無変更（検証済み経路の回帰リスク回避・重複は boot 序列のみで許容）。
- 検証（完了・PASS）: `ggpo_boot_fix_build`（pid 20924・elapsed 13分41秒・log `scratch/ggpo_boot_fix_build.log`）→ `[53/54] Linking CXX executable ps2xRuntime\ps2EntryRunner.exe`・error/FAILED/warning なし → exe 17:20:27 / 60128768B（修正前 16:52:58 / 60128256B・+512B = boot 修正コード）/ GGPO.dll staging あり（71168B）。
- smoke test（PASS・`docs/ai/tmp/ggpo_smoke_test.ps1`）: synctest 30 frame（`PS2X_SCHED_DETERMINISTIC=1`・`PS2X_GUEST_HEAP_GUARD=0`・ELF SLPM_666.60）→ exit 0・駆動ループ完走・**全フレーム checksum 一致**（stdout "Checksum N for frame N matches." frames 1-30・`scratch/ggpo_smoke_*.log`）= §3.4 prediction+verify 二重実行検証通過（save/load/step rollback 経路＋決定論の end-to-end 確認）。IOP IRX 読込・guest heap 確保（0x1700040 @ 0x8cb140）でゲーム動作確認。RUNNING イベント（code=1003）後のハング消失（boot 修正有効）。
- .gitignore 回帰と修正: milestone 同期（`sync_scratch_to_vendor.ps1`・乖離駆動）が scratch 側旧版 .gitignore（ggpo_session 例外なし・ディレクトリ丸ごと ignore）で vendor 側例外版（e831ccc）を上書き → vendor は `git checkout HEAD --` で復元・scratch へ vendor 版（CRLF・827B）を byte 同一コピー → divergence=0。**教訓**: 同期方向 scratch→vendor のため正典編集は必ず scratch 側へ行う（vendor 直接編集は次回同期で上書きされる・Stage 2 の例外編集は vendor のみだったため再発）。

### Stage 4 rollback 動作検証 + D1/D2/D4 決定論維持確認 2026-12-09（完了・全 PASS）

**synctest（rollback 動作検証・§3.4）**:
- Stage 3 smoke test が synctest 検証を充足: 30 frame 完走・exit 0・**全フレーム checksum 一致**（"Checksum N for frame N matches." frames 1-30）= prediction+verify 二重実行通過（save/load/step rollback 経路＋決定論の end-to-end 確認）。checksum = rdram hash + computeSaveStatePartsHash().aggregate（フルサブシステム網羅・Stage 2 実装・synctest モードでのみ partsHash 合成）。

**D1/D2/D4 決定論維持確認（`docs/ai/tmp/ggpo_stage4_verify.ps1`・2026-12-09 17:24 JST 開始・bgp_259e80f49001vU4eclCrv81GFH・完了・前回 PASS スイートと同一パラメータ）**:
- D1（3×600）: exit 0・`[determinism:D1] verdict=PASS iterations=3 target_vblank=600 drift=0`（`scratch/ggpo_stage4_d1.log`）
- D4（100×100）: exit 0・`[determinism:D4] verdict=PASS iterations=100 target_vblank=100 drift=0`（`scratch/ggpo_stage4_d4.log`）
- D2（3 プロセス×1000 vblank・unified_line_run -Diag・gg_stage4_d2_a/b/c）: compare a-vs-b / b-vs-c とも `verdict=DETERMINISTIC`・**30 field 全一致**（identical_fields 30・fields_first_diff={}・vblank_range=100..1100・common_vblanks=11）
- 結論: Stage 3 変更（prepareSimulationBoot() 新設 + main.cpp GGPO env-gated ブロック + launcher 変数）は**非回帰** — 決定論経路（PS2X_DETERMINISM_TEST・GGPO モードは env 未設定でスキップ）は変更前と同一の drift=0 / DETERMINISTIC を維持。

## Verification

（完了・全 PASS・詳細は各 Stage 記録参照）

| 検証 | コマンド/スクリプト | 結果 | 証拠 |
|---|---|---|---|
| Stage 1 build | ninja_main_dev_noltcg.ps1（GGPO IMPORTED lib + POST_BUILD staging） | exit 0・exe 更新 + GGPO.dll staging | commit ec2ca88 記録 |
| Stage 2 build | ggpo_stage2b_build | exit 0・exe 60120064B（+1536B = GGPO import） | commit e831ccc 記録 |
| Stage 3 build | ggpo_stage3b_build / ggpo_stage3_launcher_build | 両 exit 0 clean・exe 60128256B / 1910272B | commit a9dc84f 記録 |
| boot 修正 build | ggpo_boot_fix_build（13分41秒） | exit 0・exe 17:20:27 / 60128768B（+512B）・警告なし | 本 task Stage 3 節 |
| synctest smoke | docs/ai/tmp/ggpo_smoke_test.ps1（30 frame） | PASS・exit 0・全フレーム checksum 一致 | scratch/ggpo_smoke_*.log |
| D1 | PS2X_DETERMINISM_TEST=D1（3×600） | PASS・drift=0 | scratch/ggpo_stage4_d1.log |
| D4 | PS2X_DETERMINISM_TEST=D4（100×100） | PASS・drift=0 | scratch/ggpo_stage4_d4.log |
| D2 | unified_line_run -Diag 3 プロセス + r011 compare | DETERMINISTIC・30 field 一致 | scratch/runs/gg_stage4_d2_*/ |

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（task_manager end・本コミット）
- [x] `known-issues/` 対応: N/A（本タスクで新規 known-issue ファイルなし・.gitignore 回帰教訓は本 task file に記録）
- [x] `backlog.md` 対応: N/A（GGPO 項目なし・2026-12-09 確認）
