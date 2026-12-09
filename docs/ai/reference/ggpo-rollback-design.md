# GGPO ロールバックオンライン対戦 設計ドラフト

**Status**: ドラフト（**設計のみ・未実装**）。G3（決定論性5試験）**未達**・`SaveState`/`LoadState` API **不在**・決定論 blocker 有効（KI-20261126-02）。**Phase 08 合格前に実装へ進まない**（PROJECT_SPEC §11・NETWORK.md「Phase 08 前に GGPO を組み込まない」）。本ファイルは設計ドラフトであり、実装許可を意味しない（Phase 06 以降はユーザーの明示的な開始指示後）。**改善案は記録のみ・実装しない。**
**Date**: 2026-12-08
**対象**: PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』Windows ネイティブ移植＋ロールバックオンライン対戦（REQ-005/013）。
**根拠（正典）**: 方式 B decision（`docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md`）／R009（`docs/ai/tasks/archive/2026-11-26-r009-ggpo-determinism.md`）／決定論棚卸し（`docs/RECOMPATIBILITY.md` §決定論性）／決定論 blocker（`docs/ai/known-issues/KI-20261126-02-ps2recomp-determinism-gaps.md`）／gates・試験（`docs/TEST_STRATEGY.md`・`docs/PROJECT_SPEC.md` §9/§11/§16・`docs/BASIC_DESIGN.md` §4.8/§9/§10）／ネットワーク（`docs/NETWORK.md`）／構成（`docs/ai/architecture.md`）／GGPO API（`github.com/pond3r/ggpo`・doc/DeveloperGuide.md・ggponet.h・MIT）。

---

## 1. ゴールと前提（ゲート）

- **目的**: 対戦部分を Windows ネイティブアプリとして再現し、ロールバックオンライン対戦を実現する（PROJECT_SPEC §1）。
- **方式**: 暫定主軸は**方式 B**（EE 実行コードは PS2Recomp で静的再コンパイル、GS 描画・音声・入力は Windows 向け自作、**simulation と presentation を最初から分離**）。フォールバック C（ロジック再実装）、追加候補 D（PCSX2 上 rollback・採用はユーザー承認要）（decision 2026-11-26）。
- **ネットコード**: GGPO（`pond3r/ggpo`・MIT）を第一候補。格闘ゲームの標準。2006 年にエミュレーター（FinalBurn Alpha）でロールバックを実証済み（Tony Cannon / ggpo.net）＝**エミュレーターへの rollback 統合は実績あり**（R009）。
- **統合順序（NETWORK.md・ゲート順）**:
  1. **Phase 08 前に GGPO を組み込まない**。まず simulation/presentation 分離と save/load/step を単体で実装・検証。
  2. 決定論性 blocker 解消 → 決定論性 5 試験（G3）全合格。
  3. GGPO 導入 → **ローカル 2 プロセス**でロールバック試験（意図的な入力遅延・予測誤り）→ desync 0（Phase 09）。
  4. 別 PC・インターネット対戦へ（Phase 10）。
- **acceptance**: 各 Phase は客観的な完了条件とテスト結果を要求。ビルド成功だけで完了扱いしない（PROJECT_SPEC §11・TEST_STRATEGY）。

---

## 2. GGPO が要求するエンジン条件（DeveloperGuide・R009）

ゲームエンジンが満たすべき **3 条件**:

1. シミュレーションが**完全決定論的**（同一状態＋同一入力で 1 フレーム進行が全プレイヤーで同一）。
2. ゲーム状態が**完全にカプセル化され、シリアライズ可能**。
3. **描画せずに 1 シミュレーションフレームの load / save / 実行**が可能（ロールバック用）。

追加要件（同ガイド）:

- **乱数**: 完全決定論的。seed を frame 0 で両プレイヤー一致させ、**RNG の状態をゲーム状態に含める**（ロールバックで再生成回数が変わっても同一値）。
- **game state と non-game state の分離**: レンダラ・テクスチャ・ルックアップテーブル・音声データ・コードセグメントは non-game state として**保存しない**。
- **状態保存の範囲**: 「次の決定論的状態に影響しうる全値」を捕捉（位置・タイマ・RNG 状態・ゲームが読むアニメーション状態・隠しカウンタ）。
- **演出系**（パーティクル・SE）: gameplay に影響しないなら「発生した」という状態だけ保持し、誤予測時にキャンセルする手法が標準。
- **速度**: 状態保存は **1 フレーム時間の 10% 未満**で完了する速度が必要（60Hz ≈ 16.7ms → < ~1.67ms）。

---

## 3. GGPO API 統合方針（C API・ggponet.h）

DeveloperGuide（pond3r/ggpo）の C API に基づく。**正確なシグネチャは実装時に ggponet.h / Reference 節で確定する**（本設計は統合方針のレベル）。

### 3.1 セッション生成とコールバック

`GGPOSession` オブジェクトが GGPO framework とのインターフェース。`GGPOSessionCallbacks` を設定して `ggpo_start_session` で生成する（ローカル bind port・opponent の IP/port・プレイヤー数・入力パケットサイズ）。**全コールバック必須**（未使用でも少なくとも `return true`）:

| コールバック | 役割 |
|---|---|
| `begin_game` | ゲーム開始通知 |
| `advance_frame` | GGPO が 1 フレーム進行を要求（step 実行・正確な呼出規約は ggponet.h で確定） |
| `load_game_state` | 保存済みバッファから状態復元（rollback 時） |
| `save_game_state` | 現状態をバッファ化して返す（`unsigned char**buffer, int*len, int*checksum, int frame`） |
| `free_buffer` | save で確保したバッファの解放 |
| `on_event` | ネットワーク/セッションイベント（切断・相手着信等） |

- 1 `GGPOSession` は 1 ゲームセッション専用。opponent 変更時は `ggpo_close_session` → 新規 `ggpo_start_session`。
- `save_game_state` は状態十分量を含むバッファを確保して `buffer`/`len` 返し `true`。`load_game_state` は `memcpy`（またはデシリアライズ）で復元し `true`。`free_buffer` で解放（GGPO が不要時に呼ぶ）。

### 3.2 毎フレームの同期と進行

入力の同期は**各ゲームフレームの冒頭**:

1. 各 local player ごとに `ggpo_add_local_input(ggpo, player_handle, &input, sizeof(input))`。
2. `ggpo_synchronize_inputs(ggpo, inputs[], sizeof(inputs))` を呼ぶ。**戻り値が `GGPO_OK` の場合のみ state を進める**。
   - 非 OK は GGPO が相手パケットを長らく受領できず内部 prediction limit に到達した状態。**このフレームは state を進めない**（TEST_STRATEGY R4: guessed 入力で進行しない・GGPO が停止を報告）。
3. **必ず `synchronize_inputs` の戻り値-used inputs で進行する**（ローカルコントローラ生値ではない）。rollback 中 `synchronize_inputs` は `add_local_input` の値を以前フレームの値に置換して返す。
4. **rollback 中のフレームでも毎フレーム `ggpo_synchronize_inputs` を呼ぶ**。
5. 1 フレーム完了後・次フレーム開始前に `ggpo_advance_frame(ggpo, frame_number)` で GGPO に通知。

- local 入力遅延（frame delay）を manual に入れた場合、`add_local_input` の値は delay フレーム経過後に初めて `synchronize_inputs` で返る。

### 3.3 チューニング: frame delay vs speculative execution

- **frame delay（local 入力遅延）を上げると**: rollback 幅が縮み、rollback 中の断裂（誤予測フレーム実行による画面のちらつき等）が軽減。代償に入力の反応性低下。
- **rollback 幅 ≈ transport frames − frame delay** の目安。例: 画面がボタン押下後 2 フラッシュする演出で frame delay=1・packet transport=4 frames なら rollback ~3 frames → フラッシュが rollback に丸ごと消費され相手ユーザーが見えない（DeveloperGuide の例）。
- **パラメータは実測で調整**（NETWORK.md 未確定）。

### 3.4 SyncTest（決定論性検証の主要ツール）

- 単一プレイヤー.special session。毎フレーム 1 フレーム rollback を実行し、初回実行時と rollback 時の状態を比較し、相違時に エラーを送出。
- **決定論性バグの自動検出**に使用。D1〜D4 の検証・回帰 suite 化に組み込む（§10 改善案）。

### 3.5 ベストプラクティス（DeveloperGuide）

- **ゲーム状態を non-game state から隔離**（可能なら単一 C 構造体にカプセル化）→ game/non-game 境界明確化・save/load callback 容易化。
- **ゲーム状態更新とレンダリングを分離** → rollback 中に 生成された effects/sounds は rollback 完了まで defer。
- **static 変数・hidden state に警戒** → counter 等を global へ移動し `load_game_state` callback で復元。
- **SyncTest を多用**。

---

## 4. 現行 runner simulation ループ → advance_frame 対応

### 4.1 現行モデル（研究 phase の `ps2EntryRunner`・ゲーム本体ではない）

- `src/main.cpp` → `PS2Runtime::run()`（blocking・main.cpp:301）→ 内部で:
  - **GameThread 単一**が `EeScheduler::run()`（EeScheduler.cpp:509）を呼び guest 実行。vblank/alarm を `std::chrono::steady_clock::now() + period`（host deadline）で進行（**host clock 律速**・RECOMPATIBILITY §2）。
  - **vsync worker**（FIELD bit・`ps2_memory.cpp:126`）＋ **GS thread**（別スレッド・guest RDRAM を非参照）が並行。
  - 入力は pad/SIO2 をリアルタイムサンプリング。
- リアルタイム paced（`PS2X_PCSX2GS_VSYNC=0` で turbo・~325 vblank/s 観測）。描画は毎フレーム。
- 研究計装（stall 検出・r013 dump・state hash・watchdog）は observation only で guest の決定論的状態に進めない。

### 4.2 GGPO 対応モデル（simulation/presentation 分離）

- **headless fixed-step simulation**: `step(frame_input)` は**描画・音声・ネットワーク I/O を実行せず、ゲーム状態だけを次フレームへ進める**（BASIC_DESIGN §4.3）。固定 60Hz。
- 現行の「host clock で vblank を進める」を**決定論的フレームカウンタ駆動**へ置換（§6）。EeScheduler の vblank/alarm を cycle 基準（host deadline 非依存）へ。
- **GGPO セッションが駆動ループを置換**:
  - 毎フレーム: `ggpo_add_local_input` ＋ `ggpo_synchronize_inputs`（used inputs 取得）→ `step(used_inputs)`（1 guest frame）→ `ggpo_advance_frame(frame)`。
  - rollback 時: GGPO が `load_game_state` → `advance_frame`（再実行フレーム each）を呼ぶ → 各再実行で `step` ＋ `ggpo_advance_frame`。
- **presentation は simulation の外**: 描画（GS 置換層）と音声は rollback 確定後のみ実行。rollback 中に発生した演出/音は defer/cancel（BASIC_DESIGN §4.6/§4.8・TEST_STRATEGY R3）。GS レイヤは guest RDRAM を参照しない現行設計を維持（simulation 副作用なし）。
- 研究計装（stall 検出・dump・state hash）は simulation の決定論的状態に進めない（non-game state・observation only）。

### 4.3 対応表（現行 → GGPO）

| 現行（ps2EntryRunner） | GGPO 対応 |
|---|---|
| `EeScheduler::run()` の host-clock vblank/alarm | 決定論的 frame counter ＋ cycle-based scheduler の `step()` |
| リアルタイム入力サンプリング（pad/SIO2） | `ggpo_add_local_input`（frame 番号付き論理入力） |
| 毎フレーム描画（GS thread・RDRAM 非参照） | presentation 層・rollback 確定後のみ・simulation 外 |
| `run()` blocking ループ | `ggpo_synchronize_inputs` → `step` → `ggpo_advance_frame` |
| （状態保存機構なし・RECOMPATIBILITY §5） | `save_game_state` / `load_game_state` / `free_buffer` callback |
| 演出/SE（guest 側＋audio backend） | 「発生した」記録のみ保持・誤予測時 presentation で cancel |

---

## 5. 状態の保存／復元（シリアライズ）設計

### 5.1 現状（確定・RECOMPATIBILITY §5）

- `ps2xRuntime/src` に **`SaveState` / `LoadState` / スナップショット復元 API は存在しない**。
- あるのは `EeScheduler::snapshot()`（**読み取り専用** debug 公開・`publishSnapshot()` が host mutex 下で生成）のみ。guest RAM・DLmalloc state・host static（rand state・stub 残り状態）を戻す機能なし。
- → **TEST_STRATEGY D3（保存→復元一致）・D4（ロールバック一致）は現行 runtime 単体では実施不能。Phase 08 前に保存機構の自作が必要**。

### 5.2 保存対象（simulation state）

R009/DeveloperGuide「次の決定論的状態に影響しうる全値」に基づき、以下を保存対象とする（**確定分と要確定分を分離**）:

**確定（runtime が明示保持・原理的に save/restore 可能・R009）**:
- guest RAM 全域（32MB RDRAM・16KB scratchpad）。
- CPU context: 全 EE thread の GPR/PC/HI-LO/COP0/COP1（FPU）/VU0 マクロ状態。
- EE scheduler 状態: `eeCycle`/`sliceEndCycle`/`nextEventCycle`/実行中 thread id/vsync tick/id 採番カウンタ/deadline・invocation・sema・evflag・alarm 数/priority queue 長/thread・sema・evflag スナップショット列（state hash の `sched` field に反映済み・RECOMPATIBILITY §6）。

**要確定（保存漏れは desync として現れる・R009）**:
- **IOP 状態**（R3000A IRX 実行・DMA・SIF・RPC server 状態）。
- **VU1 パイプライン状態**（上位/下位命令・vf0 タイミング）。
- **DMA キュー／VIF／GS コマンド進行状態**（guest 進行に影響するもの。GS の描画出力ピクセルは presentation だが、guest RAM 内 framebuffer は simulation state に含まれる）。
- **guest dlmalloc state**（`0x2C7ED8` 系・top 含む）。※ guest dlmalloc は host stub 化されているため（KI-20261127-15）保存対象は host stub 側状態＋guest 側要求終端の整合で要確定。
- **RNG 状態**: `g_newlibRandNext`（host static だが guest 可視・**明示的に保存対象へ移す**・§6 §3）。
- **alarm host deadline**（host clock 依存を除去し cycle 基準へ・§6 §2）。
- 演出イベントカウンタ（「発生した」記録・TEST_STRATEGY 状態ハッシュ対象）。
- ゲームが読むアニメーション状態・隠しカウンタ。

### 5.3 non-game state（保存しない）

レンダラ状態・テクスチャ/LUT・音声データ・コードセグメント（再コンパイル済み guest コード）・GS の描画出力（framebuffer ピクセルは presentation。ただし guest RAM 内 framebuffer は §5.2 参照）・UI ウィンドウ状態（BASIC_DESIGN §4.1「UIアニメーションやウィンドウ状態は rollback 対象に含めない」）。

### 5.4 直列化方式（候補・記録のみ）

- **単一 `GameState` 構造体（またはセクション化レコード）** へ全 simulation state を集約し、`save_game_state` で flat バッファ化（DeveloperGuide「単一 C 構造体」best practice・game/non-game 境界明確化）。
- **状態ハッシュ（毎フレーム）**: `ram`（32MB FNV-1a）＋`ctx`＋`sched`＋RNG＋IOP＋演出カウンタ。用途: desync 検出＋保存漏れ検出（save→restore→1 フレーム進行でハッシュが保存時点の期待値と異なる箇所を差分表示・TEST_STRATEGY §状態ハッシュ）。
- **速度要件**: 保存は 1 フレーム時間（60Hz ≈16.7ms）の 10% 未満（< ~1.67ms）。32MB RAM 全域コピー（`memcpy` ≈ 数ms）＋ハッシュは 10% を超過の可能性 → **増分/ページ単位ハッシュ・dirty page tracking・RAM 差分保存**の最適化が必要（§10 改善案・実測で確定）。

### 5.5 state hash カバーレッジ缺口（現行・未測定）

現行 `[r011:state-hash]`（RECOMPATIBILITY §6）が**含まない（未測定）**: IOP 状態・GS レジスタ・DMA キュー・host static（`g_newlibRandNext`・DLmalloc host 状態・alarm host deadline）・VU 状態。→ 保存機構設計時に**これらをハッシュ対象＋保存対象へ追加が必要**（保存漏れ早期検出のため）。ハッシュ対象と保存対象は一致させる。

---

## 6. 決定論性の要件（G3 5試験・R009）と充足・検証

### 6.1 5 試験（Phase 08 ゲート・G3・TEST_STRATEGY）

| ID | 試験 | 合格条件 |
|---|---|---|
| D1 | 同一初期状態＋同一入力列 600 フレーム進行（同一プロセス内 3 回） | 最終状態ハッシュ一致 |
| D2 | 同一条件で**別プロセス**・**別マシン**で各 3 回 | 状態ハッシュ一致（マシン間決定論性） |
| D3 | 途中状態を保存→復元→同一入力で再実行 | 保存時点以降の状態ハッシュ一致 |
| D4 | 保存→復元を 100 回繰り返す | 漂移 0（RNG・タイマ・カウンタ漏れの検出） |
| D5 | 描画・音声無効の headless で 1 フレーム step | 正常 step・状態が描画実行時と一致（二重実行防止） |

**いずれか未合格のままオンライン対戦の本実装へ進まない。** G3 判定は証拠ログ・再現手順・テスト結果を添えて行う（BASIC_DESIGN §9.4）。

### 6.2 現状（確定・RECOMPATIBILITY §7）

- **D2 のローカル部分（同一マシン内別プロセス）で状態ハッシュ不一致を観測済み**。run93（単独）vs run94/95（同時起動・CPU 競合）: `ram`/`ctx`/`sched` が vblank 100 で不一致・`eeCycle` は vblank 2600 で差。**`ram`/`sched` が `ctx` より先に分歧**（run94 vs run95 では vblank 200 で RAM と kernel 構造がズレ、実行コンテキストの分歧は 300）。分岐時点でも `eeCycle` は一致 → **cycle 順序の揺れより先に guest RAM の内容が変わっている**。主因候補は §1 の壁時計由来値の guest RAM 書き込み。
- **D1（同一プロセス内 3 回）は実行状態の reset 機構不在で実施不能**（§5.1 の SaveState 不在と関連）。
- diag57（同一 env 反復）: baseline（run97/99）・virtual-clock（run98/100）とも `ram`/`ctx`/`sched` が vblank 100 で不一致。4 run 共通一致 field は `heapEnd` のみ。
- `PS2X_GUEST_VIRTUAL_CLOCK` は §1 の壁時計由来 guest 可視値を変えるが、**単独では決定論性を回復させない**。
- **結論（確定）: §1・§2・§3 の壁時計・host static・scheduler host clock 経路を客観的に塞がない限りロールバック対戦は成立しない。**

### 6.3 決定論 blocker と充足方針（KI-20261126-02・RECOMPATIBILITY §1-§3）

**§1 壁時計 → guest 可視値（5 経路・確定）**:
| 経路 | 実装位置 |
|---|---|
| IOP CDVD 現在時刻 | `ps2xIOP/.../iop_cdvd.cpp` の `std::time(nullptr)` |
| EE `sceCdGetDiskType` 系 stub 時刻 | `ps2xRuntime/.../Stubs/CD.cpp` の `std::time(nullptr)` |
| メモリカード更新時刻 | `Stubs/MemoryCard.cpp` の `std::time(nullptr)` ＋ file mtime→`system_clock` |
| syscall helper 時刻・stat | `Syscalls/Helpers/Runtime.h` の `std::time(nullptr)` ＋ `file_time_type::clock::now()`→`system_clock` |
| 仮想 FS の mtime | `ps2_vfs.cpp` の `system_clock` 変換 |

→ **固定 clock 差し替え or guest 時刻の仮想化**（`PS2X_GUEST_VIRTUAL_CLOCK` を拡張し guest 可視値をすべて virtual clock 基準へ）。実行日時・file mtime の guest 状態混入を除去し、保存→復元・2 ノード比較で一致させる。

**§2 EE スケジューラが host 壁時計で event 順を決定（確定）**:
- VBlank event を `steady_clock::now() + kVBlankPeriod`（hostDeadline）で再スケジュール。alarm も `steady_clock::now() + microseconds(...)`。
- `processDueDeadlines()` は deadline を「`deadlineCycle <= m_eeCycle` **かつ** host wall clock の `hostDeadline` 到達」で発火（host が速ければ cycle 律速・遅ければ wall clock 律速）。
- VBlank が 1 period 以上遅延すると `hostBase` を `now` で再アンカー（滞留 deadline を流す処理・**この分岐自体が host 速度に依存**）。
- → **cycle 基準の決定論的スケジューラ**へ（host deadline 非依存・event 順を `eeCycle` のみで決定・再アンカー分岐の除去または決定論化）。host 実行速度が event 発火順を変えないようにする。低 FPS 制約（GS raster 律速を無効化して FPS を稼がない方針）はこの溝を隠さないために必要。

**§3 乱数（確定）**:
- `ps2_stubs::rand` は newlib 系 LCG（`g_newlibRandNext * 6364136223846793005 + 1`・`>>32 & 0x7FFFFFFF`）。`ps2_stubs::srand` は guest `$a0` を seed に（guest 入力由来）。
- ただし state `g_newlibRandNext` は **host 側 static**で guest RAM 外 → save/load・ロールバック時に復元対象にならない。
- → **guest 側 newlib 互換の独自実装に置換し、RNG 状態を save/load に含める**（seed は frame 0 で一致・guest 由来）。※ KI-20261126-02: `rand()` が 15bit（newlib は 31bit・#440・パーティクルが 1 点に潰れる）・host `std::rand` 使用で guest seed 消失・RAND_MAX 変化（#406）。

**その他 PS2Recomp 決定論バグ（KI-20261126-02・R001 issue 実測）**:
- `EeScheduler` が同優先度スレッドを time-slice（EE kernel はしない・#441）→ 原作順序への統一（決定論的順序の固定）。
- `PSLLH/PSRLH/PSRAH` の shift 16-31 が SSE マスク挙動依存（#434）・`PADDUH/PSUBUH`・`PABSW/PABSH`・`PSLLVW/PSRLVW/PSRAVW` 誤値（#397）・`PROT3W` 誤翻訳（#435）→ 該当命令を**スカラー実装へ置換＋命令単位一致テスト**（`tests/determinism/`）。
- VU0 macro-mode `VRNEXT/VRGET/VRINIT/VRXOR` の R レジスタ意味論未実装（#439）・VU1 interpreter 上位/下位命令の vf0 タイミング（#393）→ 意味論是正＋VU 出力ハッシュ比較。
- `BC0T/BC0TL` 常に不成立・`BC0FL/BC0TL` delay slot 無条件実行 → 命令単位回帰テスト。
- **浮動小数**: PS2 FPU/VU の丸めがホスト IEEE754 と一致する保証は**未検証**。不一致時は固定小数点化または FPU 再現が必要（Phase 02 で実測・不一致が広範囲なら方式 C 検討）。**実測プロトコル最終化（2026-12-08）**: 単独テスト harness（runner 競合なし）で再コンパイル FP 命令結果を IEEE754 単精度参照命令セット（add/sub/mul/div/sqrt/変換・random seed）と比較＋コンパイラ FP フラグ（/fp precise・fast-math 無・FMA contraction 無）を確認。不一致検出時 → 固定小数点化または FPU 再現（方式 C 検討）。**実測完了（2026-12-08・単独 harness・MSVC 単一 TU）**: 実機 hardware vectors（ps2autotests・`ps2_float_hw_vectors.inc`）against **FAIL=0**（checked 173・exact 163・lastbit 10・skip 1）→ runtime PS2 float semantics（`ps2_fadd` 等）は実 PS2 ハードウェアに一致（lastbit 10 は既知の ADD.S/MUL.S/DIV 最終ビット丸め差・hardware は round-to-nearest せず）。IEEE754 単精度参照（random seed・N=100000）match: add=99.58% / sub=99.42% / mul=82.65% / div=82.38% / sqrt=99.25% / rsqrt=88.79% → 通常値は IEEE754 一致・特殊値のみ乖離。PS2 format は Inf/NaN/denormal 無し・exponent 255 通常・饱和 ±0x7FFFFFFF・div-zero → ±max（by design）。runtime は PS2 正セマンティクスを実機検証済み実装・recompiled code は `FPU_*` → `ps2_fadd` 等 helper 使用（`INFINITY` でない）→ **固定小数点化・方式 C 不要・FPU 再現は既存実装で充足**。
- **修正は upstream へ PR**（fork 管理ではなく上流追随）し、使うコミット SHA を `docs/RECOMPATIBILITY.md` へ固定。

### 6.4 thread model（確定・RECOMPATIBILITY §4）

- guest 実行は GameThread 単一（`PS2Runtime` の gameThread が `EeScheduler::run()`）。GS 処理は別スレッド（GS backend は guest RDRAM 非参照）。`ps2xIOP`・オーディオ backend に `std::thread` なし。
- → **決定論性を壊すのはスレッド競合より host 時計**。診断用共有カウンタのみ atomic（`[r010:*]` watermark 系）。simulation step は単一スレッド決定論的に保ち、GS/presentation は別スレッドで simulation 非干渉。

### 6.5 検証手段

- **SyncTest**（GGPO・毎フレーム 1 フレーム rollback で決定論違反検出）を決定論性検証の主要ツールに。
- **state hash run 間比較**: `python tools/analysis/r011_state_hash_compare.py <run1.log> <run2.log> <run3.log>`（vblank 単位で `eeCycle`/`heapEnd`/`ram`/`ctx`/`sched` 突き合わせ・最初にズレた成分と vblank を返す）。
- **命令単位回帰**: `tests/determinism/`（PS2 実測 or PCSX2 比較）。
- D1〜D5 を `ctest -R determinism` で自動化（TEST_STRATEGY §Phase 別検証）。

---

## 7. 入力の扱い（ローカル＋リモート・入力遅延・予測）

### 7.1 論理入力（BASIC_DESIGN §4.2）

- 方向: 上下左右（斜めは方向ビットの組み合わせ）。
- ボタン: 弱P / 強P / 弱K / 強K / ブースト（A/B/C/D/E 相当）。必要に応じて Start/Select 等のメニュー入力を分離。
- SDL3 候補・物理デバイス入力をゲーム固有の論理入力ビット列へ変換・ボタン配置ユーザー変更可能。
- **対戦中の入力表現は固定長・決定論的な形式**。
- 未確定: 原作の同時押し・入力優先順位・先行入力受付・方向保持・入力バッファの詳細は PCSX2 実測で確定。

### 7.2 frame 番号紐付けと供給経路

- **入力サンプルは frame number と紐付け**、rollback 再実行時は同じ入力列を供給（BASIC_DESIGN §4.2）。
- 供給経路（GGPO）: local 入力 → `ggpo_add_local_input`（frame 付き）→ `ggpo_synchronize_inputs` が local＋remote（predict 込み）の **used inputs** を返す → **必ず used inputs で `step`**（ローカル生値ではない）。
- OS イベントや入力ポーリング時刻をゲームフレームへ直接混入させない（BASIC_DESIGN §4.1）。入力はフレーム番号に割り当ててから Simulation へ渡す。

### 7.3 入力遅延（frame delay）

- rollback の影響（断裂）を緩和するため local 入力に delay を付与（GGPO frame delay 設定 or manual）。
- delay 長いと反応性低下・短いと rollback glitch が見えやすい（§3.3・DeveloperGuide の flash 例）。
- **パラメータは実測で調整**（NETWORK.md 未確定）。

### 7.4 予測（prediction）と rollback

- remote 入力未着フレームを GGPO が予測（guess）。予測誤りで rollback・再実行（§4.2）。
- **prediction limit 到達時**は `ggpo_synchronize_inputs` が非 OK を返す → **state を進めず停止報告**（TEST_STRATEGY R4: GGPO が停止を報告し、ゲームが guessed 入力で進行しない）。
- rollback 幅 ≈ transport frames − frame delay（目安）。60Hz・RTT 100ms ≈ 6 frames → frame delay 1-2 で rollback ~3-5 frames。実測で調整。

### 7.5 演出と入力の非依存性

- 演出（パーティクル/SE）は gameplay 非影響なら「発生した」状態だけ保持・誤予測時 presentation 層でキャンセル（TEST_STRATEGY R3・simulation 非干渉）。
- rollback 再実行時に同じ SE/BGM を重複再生しないよう、イベント ID・frame 番号で抑制/取消し（BASIC_DESIGN §4.6）。

### 7.6 desync 検出

- 毎フレーム状態ハッシュをログへ残し、GGPO の状態同期ズレと量を報告。※ 不一致検出時に入力列・状態保存を再現可能な形で保存（`tests/rollback/` の回帰素材・NETWORK.md §desync 検出）。

---

## 8. ネットワークプロトコル方針

### 8.1 採用候補（NETWORK.md）

| 項目 | 選定 | 根拠 |
|---|---|---|
| ロールバックライブラリ | **GGPO**（`github.com/pond3r/ggpo`・MIT） | 格闘ゲームの標準。2019-10-03 MIT 公開。日本語 README あり |
| 輸送 | UDP / P2P、NAT 越え不可時のみリレー | GGPO は P2P 前提 |
| 相手検索（REQ-013・推奨） | 未選定（Phase 10 で検討） | — |

### 8.2 同期するもの／しないもの（BASIC_DESIGN §4.8）

- **同期するもの**: session/game version・キャラクター選択等の対戦初期条件・frame 番号付き論理入力・必要な同期/診断メタデータ。
- **毎フレーム送らないもの**: 画像・音声波形・描画コマンド・全ゲーム状態（通常の rollback 入力同期では不要）。状態ハッシュは診断・desync 検出用途として定期送信を検討。
- **transport・matchmaking・relay は rollback core と分離**（§4.8）。GGPO の transport 層（P2P・UDP）を使い、NAT 越え不能等の場合のみ relay（GGPO は relay 非対応のため別途検討・未確定）。

### 8.3 セッション成立フロー（案・記録のみ）

matchmaking（相手特定・game version 一致確認）→ 対戦初期条件同期（キャラ選択等）→ `ggpo_start_session`（local port・opponent）→ rollback ループ（§4.2）→ 切断処理（`on_event`・再接続は新規セッション）。

### 8.4 未確定（NETWORK.md）

- GGPO 現行コードの Windows/MSVC ビルド状態（未検証）。
- PCSX2 経路（方式 D）での状態保存の一致性（G4 未測定）。
- 入力遅延・予測上限のパラメータ（実測で調整）。

### 8.5 著作権境界（PROJECT_SPEC §17）

公開・配布前に著作権・商標・素材の利用許諾を確認する（技術的実現性とは別に扱う）。GGPO は MIT・利用可能。原作 ISO・BIOS・抽出素材はリポジトリに含めない（external-input-paths 参照）。

---

## 9. 統合順序とゲート（実施計画・未着手）

1. **Phase 08 前に GGPO を組み込まない**。まず simulation/presentation 分離＋save/load/step を単体実装・検証。
2. **決定論 blocker 解消**（§6.3: 壁時計仮想化・cycle ベース scheduler・RNG 状態保存・命令スカラー化・FPU 実測・scheduler 原作順序統一）→ state hash で D1/D2 一致確認。
3. **SaveState/LoadState 機構自作**（§5）→ D3/D4（保存復元・100 回漂移 0）＋ D5（headless step）。
4. **G3（5 試験）全合格**を証拠付きで判定（BASIC_DESIGN §9.4）。
5. **GGPO 導入**（C API・§3）→ ローカル 2 プロセス rollback 試験（R1〜R4・desync 0）→ Phase 09。
6. 別 PC・インターネット対戦（transport・Phase 10）。

ロールバック試験（Phase 09・TEST_STRATEGY）: R1（ローカル 2 プロセス・RTT 0ms・予測誤り 0 → desync 0）／R2（意図的な入力遅延 +100/+200ms と予測誤り発生下で rollback 発生 → 最終状態一致）／R3（rollback 中の演出誤予測は presentation 層のみでキャンセル・simulation 非干渉）／R4（予測上限到達時に GGPO が停止報告・guessed input で進行しない）。

---

## 10. 改善案（記録のみ・実装しない）

以下はすべて**記録のみ**。実装は Phase 06 以降のユーザー明示指示＋G3 合格後。

- **RAM 保存の速度要件**: 32MB 毎フレームコピー＋ハッシュは 10% 要件（< ~1.67ms）を超過の可能性 → dirty page tracking・増分ハッシュ・RAM 差分保存の検討（実測で確定）。
- **state hash カバーレッジ缺口**（IOP/GS レジスタ/DMA キュー/host static/VU・§5.5）の段階的拡張（保存漏れ早期検出）。ハッシュ対象＝保存対象の一致。
- **SyncTest の CI 組込み**（毎フレーム決定論違反検出を regression suite 化）。
- **frame delay の適応調整**（transport RTT 実測に基づく動的 delay）。
- **演出 defer/cancel の presentation 層実装**（rollback 中の一貫性・SE/BGM 重複抑制）。
- **guest dlmalloc host stub 化（KI-20261127-15）と save/load の整合**（stub 側状態の保存方針）。
- **方式 D（PCSX2 rollback・G4）の並行評価**（採用はユーザー承認要・製品方式には含めない）。
- **alarm host deadline の cycle 基準化**と VBlank 再アンカー分岐の決定論化（§6.3 §2）。
- **浮動小数丸めの固定小数点化**（FPU 再現が不可能な場合のフォールバック・§6.3）。

---

## 11. 未確定・要実測（実装前に確定）

**2026-12-08 更新**: 大半を §12 で詳細設計確定（**設計のみ・未実装・G3 未達のため実装禁止**）。各項目の状態:

- **保存対象の完全範囲** → **§12.1 で確定**（IOP／DMA queue＋VIF／GS レジスタ／VU1／RNG／演出カウンタ＝保存対象・**guest RAM だけで完全でない**）。**要確定 3 最終化済み（2026-12-08・§12.1 設計決定）**: ① GS コマンド進行の simulation 帰属 = guest 可視コマンドインターフェース状態（FIFO position/status）＋DMA queue/VIF = 保存対象・GS worker thread 内部進行 = presentation 非保存。② guest dlmalloc host stub = host 側状態は保存／復元しない・guest 可視 heap 状態（RAM 制御 block＋RAM 内容）を保存／復元。③ VU0 マイクロプログラムメモリ = boot 読込定数・save point 一回保存・VU0 マクロ／レジスタ状態 = per-frame cop2 コンテキスト。残存リスクと検証手段（desync 検出＋実測）は §12.1。
- **浮動小数丸め一致**（PS2 FPU/VU vs host IEEE754）— **計測済み（2026-12-08・§6.3 単独 harness）**: 実機 hardware vectors（ps2autotests）FAIL=0・IEEE754 は通常値一致 / 特殊値乖離（by design: Inf/NaN/denormal 無し・exponent 255 通常・饱和・div-zero → ±max）。runtime は PS2 正セマンティクス（`ps2_fadd` 等）を実機検証済み実装・recompiled code は这些 helper 使用 → **固定小数点化・方式 C 不要・FPU 再現は既存実装で充足**。詳細は §6.3。
- **GGPO 現行コードの Windows/MSVC ビルド状態** → **§12.2 で確定**（**ビルド可能**・CMake 4.x は `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` 回避要・実測 GGPO.lib/dll 生成・エラーなし）。
- **入力遅延/予測上限/rollback 幅のパラメータ** → **§12.4 で初期値確定**（frame delay=2・ユーザー決定 2026-12-09・根拠付）・**実測調整は依然未確定**（NETWORK.md）。
- **原作入力仕様**（同時押し・優先順位・先行入力受付・方向保持・バッファ）→ **§12.6 で確定**（枠組み ControllerMap 論理入力・**gameplay 挙動はユーザー決定 2026-12-08: PCSX2 実測不要**・忠実再コンパイルコードで決定・コントローラ実機テスト違和感なし）。
- **guest dlmalloc stub 化と状態保存の整合** → **§12.1 要確定**（host stub 状態の方針未定・KI-20261127-15）。
- **state hash の save/load 整合**（ハッシュ対象＝保存対象）→ **§12.5 で拡張設計確定**（IOP/GS/DMA/host static/VU ハッシュ追加・ハッシュ＝保存一致）。
- **GGPO `advance_frame` callback の正確な呼出規約** → **§12.7 で確定**（ggponet.h 実読・§3.1 の修正含む: コールバック 7 個／log_game_state／ggpo_idle／ggpo_add_player／synchronize_input 単数）。

---

## 12. 詳細設計確定（2026-12-08・§11 未確定項目の固め・設計のみ／未実装）

ユーザー指示（2026-12-08）: stall ランナー待ち中に Phase 6（GGPO）残詳細設計を固める。本節は §11 未確定項目を項目別に確定する。**すべて設計であり、G3 未達のため実装へ進まない**（PROJECT_SPEC §11・§9 統合順序）。改善案は記録のみ（§10）。

### 12.1 保存対象の完全範囲（項目1・§5.2「要確定」の解消）

原則: 「次の決定論的状態に影響しうる全値」（DeveloperGuide・§2）。**guest RAM だけで完全と仮定しない**（BASIC_DESIGN §4.3）。保存／復元の要否判定（**ハッシュ対象＝保存対象一致・§12.5**）:

| 状態 | 保存要否 | 位置／根拠 |
|---|---|---|
| guest RAM（32MB RDRAM＋16KB scratchpad） | **要** | simulation 中核（framebuffer／ゲームデータ／スタック／heap とも内包）。 |
| EE thread CPU context（GPR/PC/HI-LO/COP0/COP1） | **要** | 実行状態・state hash `ctx` カバー済み。 |
| EE scheduler 状態（eeCycle/sliceEnd/threads/sema/evflag/readyQueues/invocations/deadlines） | **要** | kernel 状態・state hash `sched` カバー済み（EeScheduler.cpp:2840-2896）。 |
| alarm／deadline | **要（cycle 基準化後）** | 現行 host deadline（steady_clock）→ cycle 基準化（§6.3 §2）後 cycle として保存。`m_alarms`/`m_deadlines`。 |
| **IOP 状態**（IOP RAM・IOP CPU context・IOP scheduler/timers・SIF・RPC server） | **要** | IOP が guest code（CDVD/メモリカード/SIF）を実行し simulation に影響。`IopSubsystem`（ps2_runtime.h:542 `m_iopSubsystem`・`:790` 生成）・`IopSubsystem::reset()` 存在（SIF.cpp:530）。 |
| **DMA queue／VIF 状態** | **要** | DMA 転送（guest RAM↔IOP↔GS）＋VIF FIFO/packet 状態が guest 進行に影響。m_memory の dma/gif counter は observation のみ・queue/packet 状態本体が保存対象。 |
| **GS レジスタ**（display mode 等・guest 可視） | **要** | guest が読む GS レジスタ＝simulation 状態。`m_memory.gs()`（GSRegisters）。 |
| GS コマンド進行（コマンド FIFO/status） | **確定（2026-12-08 設計決定）** | GS raster 描画出力＝presentation（ピクセルは保存しない・guest RAM 内 framebuffer は RAM として保存）。guest 可視のコマンドインターフェース状態（FIFO position/status）＋DMA queue/VIF = 保存対象。GS worker thread 内部進行 = presentation 非保存（GS thread は RDRAM 非参照・§6.4 → guest 影響なし・復元時は worker をインターフェース状態から再開）。残存: save instant の in-flight partial packet（frame 境界 save で窓が小さい）→ desync 検出で検証（§10）。 |
| **VU1 パイプライン**（マイクロプログラムメモリ・レジスタ・上位/下位命令・vf0 タイミング） | **要** | VU1 が guest マイクロプログラムを実行し simulation に影響（出力→RAM/レジスタ）。`ps2_vu1_core/upper/lower.cpp`・`VU1Interpreter::resetScheduler()`（ps2_vu1_core.cpp:67）。 |
| VU0 状態 | **確定（2026-12-08 設計決定）** | VU0 マクロ／レジスタ状態 = per-frame CPU context（cop2）保存。VU0 マイクロプログラムメモリ = boot 読込定数・save point 一回保存（per-frame ではない）。分離確定: 実測／desync 検出で game が micro memory を書き換えることが判明した場合のみ per-frame 保存へ移す（§10）。 |
| **guest dlmalloc 状態** | **確定（2026-12-08 設計決定）** | guest 側制御 block（0x2C7ED8 系・game allocator 0x3088D0 系）は RAM として保存。host stub 側 allocation metadata は保存／復元しない（host malloc 状態は guest 非可視かつ決定論的復元不可）。復元時 guest 可視 heap 状態（制御 block＋RAM 内容）を戻し、save 後の host 側割当はリークする（セッション／rollback 回数で bounded・許容）。guest 要求終端整合 = RAM 制御 block の復元でそのまま整合。 |
| **RNG 状態（g_newlibRandNext）** | **要** | host static だが guest 可視（LibC.cpp:1117・LCG）。**game state へ明示移設**（§6.3 §3）・seed は frame 0 一致（guest 由来）。 |
| 演出イベントカウンタ（「発生した」記録） | **要** | TEST_STRATEGY 状態ハッシュ対象・誤予測時 cancel（§7.5・presentation 層）。 |
| ゲームが読むアニメーション状態・隠しカウンタ | **要** | DeveloperGuide「次の決定論的状態に影響しうる全値」（位置/タイマ/隠しカウンタ）。 |

**確定**: guest RAM／CPU context／EE scheduler／IOP／DMA queue＋VIF／GS レジスタ／VU1／RNG／演出カウンタ／アニメーション状態＝保存対象。**要確定 3 最終化済み（2026-12-08・設計決定・各行参照）**: GS コマンド進行 = guest 可視インターフェース状態保存・GS thread 内部 = presentation 非保存／dlmalloc = host 側非保存・guest 可視 heap 状態保存／VU0 micro memory = 定数・一回保存。検証手段 = desync 検出＋実測（§10）。**non-game state（保存しない・§5.3）**: レンダラ状態／テクスチャ LUT／音声データ／コードセグメント／GS raster 描画出力ピクセル／UI ウィンドウ状態。

### 12.2 GGPO Windows/MSVC ビルド状態（項目2・§8.4 解消・実測確定）

**結論: Windows/MSVC でビルド可能**。実測（2026-12-08・`scratch/ggpo_build_test` 隔離実験・clone `pond3r/ggpo`）:
- **障害**: リポジトリ `CMakeLists.txt:1 cmake_minimum_required(VERSION 3.2)` を CMake 4.x が拒否（"Compatibility with CMake < 3.5 has been removed from CMake"）。
- **回避策**: `-DCMAKE_POLICY_VERSION_MINIMUM=3.5`（CMake 提示の escape hatch）→ configure 成功。または CMakeLists.txt を `VERSION 3.5` へ patch、または CMake 3.x 使用。**引用符で渡すこと**（引用符なしだと "3" に丸められ "Invalid CMAKE_POLICY_VERSION_MINIMUM value" エラー）。
- **実測結果**: VS2022 BuildTools（MSVC 14.44.35207）＋CMake 4.4.4＋`-G "Visual Studio 17 2022" -A x64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DGGPO_BUILD_VECTORWAR=OFF` → configure 成功（CMP0177 install DESTINATION warning は無害）→ **GGPO 全ソース compile・`GGPO.lib`＋`GGPO.dll` 生成・エラーなし**（bitvector/game_input/input_queue/log/main/poll/sync/timesync/platform_windows/udp/udp_proto/p2p/spectator/synctest・成果物 `b2/bin/x64/Release/GGPO.dll`）。
- **補足**: `BUILD_SHARED_LIBS=ON` 既定（DLL＋import lib・winmm/ws2_32 リンク・`GGPO_SHARED_LIB`/`GGPO_SDK_EXPORT` 定義）／static リンク＝`BUILD_SHARED_LIBS=OFF`（configure_windows.cmd 既定 off）。vectorwar（Windows 専用 demo app）は `-DGGPO_BUILD_VECTORWAR=OFF` で省略可（SDK 単独ビルド可）。公式 CI＝AppVeyor VS2019（appveyor.yml・Debug/Release x64・shared on/off 両 matrix）・本実測は VS2022。
- **対処（記録のみ）**: 統合時は回避策使用または CMakeLists patch（使う commit SHA を RECOMPATIBILITY へ固定・§6.3 upstream PR 方針と併記）。

### 12.3 D1 実施のための reset 機構（項目3・§6.2「D1 実施不能」の解消設計）

D1＝同一プロセス内 3 回状態ハッシュ一致（同一初期状態＋同一入力列 600 フレーム・§6.1）。**全 simulation 状態（§12.1 保存対象）を初期状態（load 後・run 前）へ復元**する機構が必要。

**既存 reset primitive（確定・実在）**:
- `loadElfIntoGuestMemory(hostPath, rdram, runtime, ...)`（Loader.h:270/430）— ELF→guest RAM 再ロード。
- `PS2Runtime::resetIop()`（ps2_runtime.cpp:925・宣言 ps2_runtime.h:532・`:1019`/`:3941` 初期化経路で呼ばれる）＋ `IopSubsystem::reset()`（SIF.cpp:530・physical IOP allocator 初期化）。
- `EeScheduler::reset(uint8_t *rdram, const R5900Context &mainContext)`（EeScheduler.cpp:422）。
- `PS2Runtime::resetGuestHeapLocked(guestBase, guestLimit)`（ps2_runtime.cpp:2990）。
- `VU1Interpreter::resetScheduler()`（ps2_vu1_core.cpp:67）。

**設計: `determinismReset()`**（初期化逆順合成・記録のみ・未実装）:
1. guest RAM 再ロード（`loadElfIntoGuestMemory` または初期 RAM スナップショット復元）。
2. CPU context＋全 EE thread 復元（`EeScheduler::reset`）。
3. IOP 復元（`resetIop`＋`IopSubsystem::reset`）。
4. DMA/VIF/GS レジスタ復元。
5. VU1 復元（`resetScheduler`）＋VU0 復元。
6. **host static 復元（鍵・ELF 再ロードではカバーされないため明示的に要）**: `g_newlibRandNext`＝初期値、dlmalloc host 状態、その他 host static（§6.3 §3）。
7. guest heap 復元（`resetGuestHeapLocked`）。
8. RNG seed は frame 0 で一致（guest 由来・§6.3 §3）。

**実装経路 2 案**:
- (a) **再初期化経路**: ELF/ISO 再ロード＋全サブシステム reset＋host static reset。**SaveState 実装前から利用可**（D1 を早期実施可能）。
- (b) **初期状態スナップショット復元**: SaveState/LoadState 実装（§5・GGPO save と共通機構）後、初期スナップショットを復元。**D3/D4 と共通機構**（保存→復元の一貫性を同時に検証）。

**検証**: reset 後 frame 0＋600 フレーム後の状態ハッシュ一致（3 run 一致・`tools/analysis/r011_state_hash_compare.py`）。**注意**: host static 復元漏れ（g_newlibRandNext 等）は D1 不一致の原因→§12.5 state hash 拡張で各成分を覆う。

### 12.4 frame delay 初期値（項目4・§7.3 解消）

**初期値: frame delay = 2**（**ユーザー決定 2026-12-09**・local player 毎・`ggpo_set_frame_delay(session, player, 2)`・**初回 `ggpo_synchronize_input` の前に必須**・ggponet.h:420-427）。

**launcher 変数**: frame delay は **launcher から変更可能な変数**として公開する（セッション起動パラメータ／設定ファイル・launcher が `ggpo_set_frame_delay` へ渡す）。ハードコードしない。実行中の変更は新規セッション経由（同 API・初回 synchronize_input の前に呼ぶ必要あり）。

**根拠と履歴**:
- **2026-12-09 ユーザー決定: 初期=2（断裂優先）**。旧初期=1（平滑化優先）は本決定で supersede。DeveloperGuide:178「格闘ゲームは frame delay >1 を中級者の大半が知覚し、上級者は 1 フレームでも知覚しうる」→ 反応性コストを許容し、rollback 断裂（誤予測フレーム実行によるちらつき等）の解消を優先する。
- rollback 断裂（DeveloperGuide:180「2 フレームフラッシュが rollback に丸ごと消費され相手ユーザーが見えない」例・§3.3）は同ガイド推奨の **presentation 層 defer/cancel（§7.5・演出を rollback 確定まで defer）** と併用する（断裂対策の第二層・§13.1）。
- 予測上限 `GGPO_MAX_PREDICTION_FRAMES=8`（ggponet.h:34）→ frame delay=2 でも rollback 幅 ≈ transport−2 で上限内（60Hz・RTT 100ms≈6 frames なら rollback ~4 frames < 8）。
- **実測調整（実装後フェーズ・NETWORK.md 未確定・§8.4）**: 反応性優先が実測示されれば 0/1 も候補（初期=2 固定ではない）。
- **調整実測プロトコル（2026-12-08 最終化・実装後フェーズ）**: rollback 実装後に frame delay 0/1/2 ごとに (1) rollback 幅 ≈ transport − frame delay、(2) 断裂可視性（presentation defer/cancel の効果・§7.5）、(3) 反応性（入力反応フレーム）を計測し、実測で選択する。実装前の計測は不可（GGPO 実装禁止・G3＋明示指示待ち）。

### 12.5 state hash カバレッジ拡張（項目5・§5.5 缺口の解消設計）

**現行**（EeScheduler.cpp:17-19 宣言／`:2840-2909` 実装・FNV-1a `r011Hash*` 群・offset basis 0xcbf29ce484222325）: `ram`（32MB 全域）＋`ctx`（running-context scalars）＋`sched`（threads/sema/evflag/alarms/readyQueues/invocations/deadlines・`:2840-2896`）＋`[r011:state-parts]`（cpu/gpr128/cop0 等・`:2905-2909`）。**除外＝IOP／GS レジスタ／DMA queue／host static／VU**（`:19` 明示 "Excludes IOP / GS registers / DMA queues (treated as unmeasured)"）。

**拡張設計（ハッシュ対象＝保存対象 §12.1 一致・`r011Hash*` 流用）**:
- **IOP 状態ハッシュ**: IOP RAM＋IOP CPU context＋IOP scheduler/timers＋SIF 状態。
- **GS レジスタハッシュ**: `m_memory.gs()`（GSRegisters 全域）。
- **DMA queue ハッシュ**: DMA channel 状態＋VIF FIFO/packet 状態。
- **host static ハッシュ**: `g_newlibRandNext`＋dlmalloc host 状態＋その他 host static。
- **VU ハッシュ**: VU0（マイクロプログラムメモリ/レジスタ/マクロ状態）＋VU1（マイクロプログラムメモリ/レジスタ/上位下位命令状態）。

**実装位置**: 現行 state hash は EeScheduler 内（EE scheduler 状態）。IOP/GS/VU 状態は PS2Runtime/m_memory にあるが、EeScheduler は `m_runtime` 参照を持つ（`m_runtime.guestHeapEnd()` 等を既使用・`:2900`）→ EeScheduler.cpp state hash 側で拡張可能、または PS2Runtime 側で独立ハッシュ追加。
**用途**: 保存漏れの早期検出（§5.5）＋run 間比較（`r011_state_hash_compare.py`）で成分単位の漏れ特定。**§12.1 保存対象はすべてハッシュ対象とする**（ハッシュ＝保存一致）。

### 12.6 原作入力仕様（項目6・§7.1 枠組み確定・gameplay 挙動はユーザー決定 2026-12-08 で確定）

**枠組み（既存・確定）**: 物理デバイス→`hokuto_input::ControllerMap`（`ps2_controller_map.cpp`・物理→論理ボタンマッピング・ユーザー変更可能・`DefaultControllerMap`/`ParseControllerMapFile`/`LoadControllerMap`/`SaveControllerMapFile`・launcher GUI `ReadMapControls`）→**論理入力（固定長決定論的ビット列・frame 番号紐付け・§7.1/§7.2）**→guest Sio2/pad。方向＝方向ビットの組み合わせ・ボタン＝弱P/強P/弱K/強K/ブースト等（§7.1）。

**gameplay 挙動（同時押し・入力優先順位・先行入力受付・方向保持・入力バッファ）**: **ユーザー決定（2026-12-08）: PCSX2 実測不要**。原作入力挙動は忠実に再コンパイルされたコードから決まり、コントローラ実機テストで違和感なし。→ 論理入力枠組み（§7.1/§7.2・ControllerMap・固定長決定論的ビット列・frame 番号紐付け）で充足。静的予備特定（guest の pad/Sio2 読取りコード・Sio2Man syscall handler のバッファ構造）は参考のみ・挙動確定の前提ではない。旧「PCSX2 実測要」枠組み（計測項目 4 件・manual セッション要・自律環境で manual playtest 不可）はユーザー決定により不採用。

### 12.7 GGPO `advance_frame` 呼出規約（項目7・§3.1 解消・ggponet.h 実読確定）

**`advance_frame` callback**（ggponet.h:243）: `bool (__cdecl *advance_frame)(int flags)`。
- **rollback 中に呼ばれる**（`:235` "Called during a rollback"）。内部規約（`:236-239`）: **毎フレーム前**に `ggpo_synchronize_input`（そのフレーム使用入力取得）→**ゲーム状態を正確に 1 フレーム進行**→**毎フレーム後に** `ggpo_advance_frame`（GGPO へ完了通知）。
- `flags` パラメータは予約・現在は無視して安全（`:241`）。戻り値 bool。

**`ggpo_advance_frame(GGPOSession*)`**（`:500`）: ゲーム状態を 1 フレーム進行する**たび**（rollback 含む）呼ぶ（`:496-497`）。**この関数が戻る前に GGPO が save_game_state callback を呼ぶことがある**（`:498`）→ save_game_state は再入可能・軽微でなければならない。

**`ggpo_synchronize_input(GGPOSession*, void*values, int size, int*disconnect_flags)`**（`:478`・**単数形**）: 毎フレーム実行の前（rollback 中のフレームも含め・`:464-465`）に呼ぶ。`values`＝出力：そのフレームの used inputs（全プレイヤー・配列サイズ ≥ size×players・`:467-469`）。`disconnect_flags`＝切断プレイヤーフラグ（1<<flag・`:473-476`）。戻り値 `GGPOErrorCode`・**`GGPO_ERRORCODE_SUCCESS` のときのみ進行**（`GGPO_SUCCEEDED` マクロ `:114`）— 非 OK（例 `GGPO_ERRORCODE_PREDICTION_THRESHOLD=4`）は state を進めず停止（§3.2/R4）。

**ドラフト §3.1/§3.2 への修正（ggponet.h 実読・正本は本節）**:
1. **コールバックは 6 個でなく 7 個**: `log_game_state(char*filename, unsigned char*buffer, int len)`（`:226`・診断用・save state を ggpo_log へ human-readable 出力）が §3.1 table に欠落。全 7 個必須（未使用でも少なくとも `return true`・`:309-310`）。
2. `ggpo_synchronize_inputs`（複数形）は実際は **`ggpo_synchronize_input`（単数形）**＋`disconnect_flags` out パラメータ（`:478`）。§3.2 の「used inputs で進行」は本規約で確認（values に used inputs 返る・`:467-469`）。
3. **`ggpo_add_player(session, GGPOPlayer*, handle)` 必須**（`:341`・各プレイヤーごとに呼ぶ・type=LOCAL/REMOTE/SPECTATOR `:43-47`・GGPOPlayer に size/type/player_num/remote ip+port）。§3.1 は start_session のみ記載で add_player 欠落。
4. **`ggpo_idle(session, timeout_ms)` 必須**（`:438`・DeveloperGuide:172「at least once per-frame」・**packet 転送と rollback の大半はここで実行** `:433`）→ 主ループで毎フレーム呼ぶ必要（§4.2 GGPO 駆動ループへ追加）。
5. `ggpo_start_session` シグネチャ確定（`:322`）: `(GGPOSession** session, GGPOSessionCallbacks* cb, const char* game, int num_players, int input_size, unsigned short localport)`。num_players は固定（変更/切断時は新規セッション・`:314-316`）。
6. **SyncTest**: `ggpo_start_synctest(session, cb, game, num_players, input_size, frames)`（`:370`）— **毎フレームを 2 回実行（prediction mode＋検証）・save state checksum 不一致で test abort**（`:349-352`）・frames 推奨値 1（`:366-367`）。D1〜D4 決定論性検証の主要ツール（§3.4/§6.5）。
7. 定数: `GGPO_MAX_PREDICTION_FRAMES=8`（`:34`・予測上限）／`GGPO_MAX_PLAYERS=4`（`:33`）／`GGPO_MAX_SPECTATORS=32`（`:35`）。
8. エラーコード（`:92-106`）: `GGPO_OK=0`／`GGPO_ERRORCODE_SUCCESS=0`／`GENERAL_FAILURE=-1`／`PREDICTION_THRESHOLD=4`／`UNSUPPORTED=5`／`NOT_SYNCHRONIZED=6`／`IN_ROLLBACK=7`／`INPUT_DROPPED=8`／`PLAYER_DISCONNECTED=9` 等。
9. `save_game_state` 規約確認（`:204-210`）: client がバッファ確保＋状態全内容コピー＋`*len` 設定＋optional `*checksum`＋`frame` 引数。`load_game_state`（`:212-219`）: rollback 冒頭に呼ばれ buffer/len から状態復元。`free_buffer`（`:228-232`）: save で確保したバッファ解放。`begin_game`（`:198-202`）: **deprecated**（実装必須だが `game` パラメータ無視）。

### 12.8 ロールバック範囲と MC ホスト状態（KI-20261209-40 解消・設計決定 2026-12-09）

**決定: ロールバック範囲を「対戦開始時〜終了時」に限る**（GGPO session 窓 = battle シーン `0x30bfc1` enum=2・対戦最初のフレームからシーン離脱まで・ rematch は新規 session）。MC ホスト状態（`g_mcCommandPending` / `g_mcLastCmd` / `g_mcLastResult` / `g_mcFiles` カーソル / `g_mcPorts`）は **GameState save/restore の対象外**（KI-20261209-40）だが、本決定により session 窓内の rollback に限定し、MC アクセスは session 外（boot / attract・キャラ選択）に限られるため、窓内 rollback は MC 操作を跨がない → オンライン（session）rollback に MC gap による乖離が生じない。**MC save coverage 拡張はオンラインの前提条件ではない**（backlog 項目は廃止）。

**根拠（コード＋実測・2026-12-09・§13.7）**:
- **コード**: `sceMc*` の guest 呼び出し箇所は全て boot／データ管理系統 — syscall wrapper `0x1105C0`〜`0x111xxx`（19 stub 置換）の caller は `sub_0029E770`（GetDir）/ `sub_0029E7E0`（GetInfo）/ `sub_0029E8D0`（Sync）/ `sub_0029E940`（Init）/ `sub_0029E8B0`（End）→ `sub_0029EBD0` → `sub_002A3090/3780/3870/3E30`。対戦ロジックからの caller は直接レベルでなし。
- **観測網羅**: MC ファイル／情報コマンド 16 種は全て `setMcCommandResultLocked` 経由 → `sceMcSync` 消費時に `[MC] Sync` ログ、`GetInfo/GetDir/Chdir` は直接ログ。silent は `sceMcInit/End`（状態リセット・caller は boot 系統）と `ChangeThreadPriority/GetSlotMax`（状態変化なし）のみ → 「`[MC]` 行なし」＝「MC アクセスなし」（Init/End 除く・その caller も boot 系統限定）。
- **実測**: 9 run で MC アクティブは boot single burst（vblank ~1000・attract / enum=0: `GetInfo` + `Sync cmd=1` + `GetDir '/BISLPM-66660'` + `Sync cmd=13`）のみ。対戦窓はクリーン: `autoop_charact_1`（battle 5318→20018・capture 時 enum=2・GAME OVER 結果画面）と `mc_battle_verify_1`（target 60000: battle 7870→33702 / charselect 33702→34584 / battle 34584→48700 / charselect 48700→49582 / battle 49582→60000・capture 時 enum=2 = battle intro）で **vblank 1100 以降 `[MC]` 行ゼロ**。capture 時 `iop_state.txt` は MCSERV active=0。

**範囲と残留**:
- session 窓の定義: 対戦最初のフレーム（`0x30bfc1`=2）からシーン離脱（enum≠2）まで。キャラ選択／メニュー／boot での MC アクセスは窓外。
- synctest mode の frame 198 乖離（KI-20261209-40）は **synctest が boot から実行する artifact**（synctest の rollback 窓が boot MC 操作を跨ぐ）。synctest は ~197 frame 未満または MC 無窓に限定（既存記録: 300f 計測は 150f 代替）。本制限は session mode に影響しない（窓は boot MC 完了後に開始）。
- 未観測コンテンツ（未踏キャラ／ステージ／イベント）は差異の可能性あり → desync 検出（§7.6）で捕捉。対戦中 MC アクセスが確認された場合のみ MC save coverage 拡張（P2-b 類 major 作業）へ戻りユーザー判断を仰ぐ。

---

## 13. GGPO 前提の設計・検証・実測（2026-12-09・項目1〜5・設計／検証／実測のみ・実装しない）

タスク: `docs/ai/tasks/2026-12-09-ggpo-predesign-verify.md`。ユーザー指示（2026-12-09）: 設計・検証・実測のみ。正式実装（step API・save 最適化・GGPO 統合・P1-a 等）は結果確認後にユーザーと另行で判断。範囲外: P1-a（延期）・P1-b/P1-c/P2-b・v1.1 per-vblank hook・PCSX2 原作入力実測。

### 13.1 simulation/presentation 分離（項目1）

**目標（§4.2）**: headless 固定ステップ simulation（`step(frame_input)`・カウンタ駆動・wall-clock 非依存・presentation/audio/network I/O なし）＋ presentation 層（60fps pacing・defer/drop）＋ GGPO 駆動ループ（§12.7: `ggpo_synchronize_input` → `step` → `ggpo_advance_frame`・毎フレーム `ggpo_idle`）。**待ち（pacing/network/rollback）は全て presentation 側に置き、simulation は待たない。**

**現状（検証済み事実）**:
- `PS2Runtime::run()`: GameThread が EeScheduler::run()（hostDeadline wall-clock pacing・`PS2X_SCHED_DETERMINISTIC=1` で選択は cycle-based）、GS スレッドは分離（nonimpeding・RDRAM 非参照）、vsync worker、pad はリアルタイムサンプリング。
- **wait が state に影響しないことの検証（既存証拠）**:
  1. **contention D2**（`.114`・runner 3 本並列・loop_tick ばらつき 1920〜6600 = pacing 3.4 倍変動）: 全ペア state hash DETERMINISTIC → host loop の pacing 変動は guest state を変えない。
  2. **D1 vs D2 ram hash 一致**: simulation-only（`runDeterminismTest`・GS presentation/host loop なし）の vblank=100 `ram=0x3a1f300ee7ee1cc0` == フル `run()` の vblank=100 同値（D2 3 プロセス・D1・D4 で一致）→ presentation/pacing の有無は state を変えない。
  3. **D4 100 サイクル**: save→load→再 run ×100 で drift=0 → 状態遷移の反復で drift を蓄積しない。

**設計（実装は後続・今回実施しない）**:
- simulation ループ: `while (!stop) { ggpo_synchronize_input → step(logical_inputs[frame]) → ggpo_advance_frame }`。`step` は 1 vblank frame だけ進行して frame 境界で戻る（§13.2 要件）。blocking なし。
- presentation ループ: 別スレッド／タイマが確定済み最新 frame state を 60fps で消費。simulation が先行したら defer/drop（§7.5・演出を rollback 確定まで defer）。待ち・_buffer 枯渇・表示は全てここ。
- **依存**: P1-a（host clock 除去・完全 cycle-based）— 現状は SCHED_DETERMINISTIC=1 で選択が cycle-based だが hostDeadline がイベント fired に影響しうる → machine 間 robust 分離には P1-a 要（延期・G3 記録）。
- 入力注入: frame 番号紐付け論理入力（§7.1/§7.2・ControllerMap）を `step` 引数に。simulation mode では pad backend のリアルタイムサンプリングを論理入力注入へ置換（検証環境は btns 定数で既充足）。

### 13.2 単一 frame step の可否と要件（項目2）

**現状: step API は存在しない。** frame 粒度の制御は `run()` ＋ `setTargetVSyncTick(N)`（vblank N で停止・`runDeterminismTest` 使用）のみ。任意状態から 1 frame だけ進行する真の single-frame step は未実装。

**現時点で検証可能なもの**:
- boot からの frame 粒度再現: D1 target=1（bisect で使用）・target=100 で検証済み。
- boot 時 save→load→再 run: D4（100 サイクル）検証済み。
- **mid-run（任意 frame）save→restore→再 run（D3 相当）は未検証**: API 自体は公開済み（`saveState`/`loadState`）で技術的には可能（frame N で save → N+K まで run → loadState → N+K まで run → hash 比較）だが、callback／transient state の整合が未確認（D3 延期理由・下記要件 3/4）。**今回実装しない。**

**要件リスト（step 実装時・ユーザーと另行判断）**:
1. `step(frame_input)` 公開 API: 現状態から正確に 1 vblank frame 分だけ進行（callback 含む）・frame 境界で戻る。presentation/audio/network I/O なし。
2. frame 入力注入: frame 番号紐付け論理入力（§7.1/§7.2）を step 引数で受ける。simulation mode は pad リアルタイムサンプリングを置換。
3. **callback 直列化**: std::function callback（GIF packet/VU1 mscal/mscnt/GS vsync 等）が再入可能かつ保存整合（loadState 後の callback 内部状態が復元状態と不一致にならない）。D3 blocker・GGPO rollback 再実行の前提。
4. **transient state 処理**: mid-run の pending transfer（GIF/VIF queue・DMA packet・path3 mask 等）は現行 loadState で clear のみ → frame 境界で空を保証するか capture/restore が必要。
5. hostDeadline の cycle-based 化: P1-a（延期）— wall-clock 非依存 step の robust 化の前提。
6. GS スレッド分離: frame 中も GS thread が RDRAM を参照しない（現状 nonimpeding で充足）・presentation 消費は frame 確定後。

### 13.3 state hash 完全性監査（項目3・ハッシュ対象＝保存対象の照合）

**ハッシュ機構 3 層（現行）**:

| 機構 | 出力箇所 | カバー |
|---|---|---|
| 周期 `[r011:state-hash]` | EeScheduler.cpp:3467（`PS2X_STATE_HASH` 間隔・VBlankStart） | vblank/eeCycle/heapEnd/ram（32MB FNV-1a）/ctx/sched |
| 周期 `[r011:state-parts]` | EeScheduler.cpp:3474 | heapEnd/cpu（full）/gpr128/cop0/cop1/cop2/vu0/delay/sched（alarm 詳細込）/ready（queue size+threadId）/pending（invocation 毎）/alarm（alarm 毎）/deadline（cycle/event/seq 毎）/ram＋ram_N（chunk 毎） |
| `DeterminismFingerprint` | EeScheduler.cpp:945-1055（D1/D4・runDeterminismTest 出力） | ramHash（32MB）/ctxHash（running thread の pc+GPR のみ）/schedHash（scalar＋thread の tid/pc/status/priority/waitReason＋sema の id/count/waiters.size＋evflag の id/bits）/eeCycle/vsyncTick/**rng** |

**保存対象（`GameState`・`saveState` ps2_runtime.cpp:5175）**: rdram/scratchpad/iopRam/gsVram/GS レジスタ（copyGsRegisters）/vif0+vif1 レジスタ/dma レジスタ ×10/EE タイマ ×4（count/mode/compare/hold/clockRemainder）/TLB/ioRegisters/VU0+VU1 code+data/codeRegions/rng/cpu/guest heap（base/end/limit/suggestedBase/configured・callbackStack floor+top・blocks）/scheduler（`EeScheduler::saveState`:522 — thread 全 context＋entry/stack/gp/attr/priority/status/waitReason/wait payload＋ID counters（semaphore/eventFlag/alarm/intc/dmac）＋intc/dmac handler queue＋eventSequence/invocationSequence＋vsyncFlag/TickAddress＋gsVSyncCallback(+gp/sp)）。`loadState`:5260 は更に transient を clear（pendingGif/Vif0/Vif1 transfer・completedDmacCauses・path3Masked(Fifo)・vif1PendingPath2*・stalledDrainChannel）し rng/cpu/heap/scheduler を復元。

**ギャップ表（保存 vs ハッシュ vs §12.1 要件）**:

| 状態 | 保存 | 周期 hash | fingerprint | §12.1 | 缺口 |
|---|---|---|---|---|---|
| rdram | ✓ | ✓（ram+chunk） | ✓ | 必須 | 一致 |
| scratchpad | ✓ | ✗ | ✗ | 必須 | **hash 欠** |
| iopRam | ✓ | ✗ | ✗ | 必須（IOP） | **hash 欠** |
| IOP CPU/scheduler/timers | ✗（resetIop のみ） | ✗ | ✗ | 必須 | **保存＋hash 欠** |
| gsVram | ✓ | ✗ | ✗ | GS 内部（presentation 寄り） | hash 欠（保存は無害） |
| GS レジスタ | ✓ | ✗ | ✗ | 必須 | **hash 欠** |
| VIF0/VIF1＋DMA レジスタ | ✓ | ✗ | ✗ | 必須（DMA/VIF） | **hash 欠** |
| DMA queue/packet 内部 | ✗（transient・load 時 clear） | ✗ | ✗ | 必須 | **保存欠** |
| EE タイマ | ✓ | ✗ | ✗ | guest-visible | **hash 欠** |
| TLB | ✓ | ✗ | ✗ | guest-visible | **hash 欠** |
| ioRegisters（MMIO） | ✓ | ✗ | ✗ | 必須 | **hash 欠** |
| VU0/VU1 code+data | ✓ | vu0 part ✓ | ✗ | 必須 | fingerprint 欠 |
| VU interpreter 内部 | ✗（reset のみ） | ✗ | ✗ | 必須（VU1 pipeline） | **保存欠** |
| rng | ✓ | ✗ | ✓ | 必須（host static） | **周期 hash 欠**（D2 比較は未カバー） |
| main CPU context | ✓ | parts: cpu/gpr128/cop0/1/2/delay ✓ | ctx（pc+GPR のみ） | 必須 | fingerprint は parts より狭い |
| thread 全 context（HI/LO/COP/FPU・非実行 thread 含む） | ✓ | schedHash は tid/pc/status/priority/waitReason のみ | 同左 | 必須 | **hash 深度欠** |
| scheduler scalar/ID/queue | ✓ | sched+ready+pending+alarm+deadline ✓ | schedHash ✓ | 必須 | 一致 |
| heap blocks | ✓ | heapEnd のみ | ✗ | 必須 | **hash 深度欠**（blocks 本体は未ハッシュ） |
| RPC host 状態 | ✗（resetRpcState） | ✗ | ✗ | guest-visible 構造体は rdram 内 ✓ | **保存欠**（P2-a 発見・reset で対応済） |
| SIF host レジスタ | ✗（reset/reseed） | ✗ | ✗ | guest-visible は ioRegisters/RAM ✓ | 保存欠（低リスク） |
| pad backend 状態 | ✗ | ✗ | ✗ | 入力は GGPO 供給 | 対象外（host 観測のみ） |
| hostDeadline | ✗（load 時 cycle-based・設計どおり） | ✗ | ✗ | cycle-based 後必須 | **既知缺口・P1-a 依存** |
| presentation／演出カウンタ | ✗（未実装） | ✗ | ✗ | 必須 | **未実装**（presentation 層なし） |

**結論**:
1. **保存 ⊃ ハッシュ**: scratchpad/iopRam/gsVram/GS レジスタ/VIF/DMA レジスタ/タイマ/TLB/ioRegisters/VU code/heap blocks は保存されるがハッシュ未対象 → これらの desync は D1/D2/D4 で直接検出されない（guest 挙動 → RAM 分岐として間接・遅延検出）。**silent desync リスク**。
2. **§12.1 必須だが保存欠**: IOP CPU/scheduler・VU1 pipeline 内部・DMA queue/packet 内部・RPC host 状態・transient transfer（clear のみ）・hostDeadline（P1-a 依存）・presentation カウンタ（未実装）。
3. **rng が周期 hash 不入** → D2 プロセス間比較は rng をカバーしない（D1/D4 fingerprint のみカバー）。
4. §12.5 拡張設計（IOP/GS レジスタ/DMA queue/host static/VU ハッシュ）は未実装 — 本監査で現行缺口が §12.5 予測と一致＋P2-a 追加事項（rng の fingerprint 載せ・保存側）を確認。
5. **§12.5 原則「ハッシュ＝保存一致」は現状不満足** → GGPO 実装の前提条件として §12.5 拡張実装が必要（保存漏れの早期検出・§12.5 用途）。

### 13.4 save 速度実測（項目4）

**手法**: `runDeterminismTest` に `PS2X_SAVE_TIMING=<n>` env-gate 計測を追加（ps2_runtime.cpp・boot/captureInitialState 後・loop 前）: n 回の `saveState(timingState)`/`loadState(timingState)` を `steady_clock` µs で計測・min/avg/max 出力・初回（cold-alloc）を単独出力。計測後 state = 復元済み boot 状態（D1 loop の iter 0 は reset なしでこの状態から実行・fingerprint 一致で無副作用を確認）。

**結果（2026-12-09 実測・.104・boot 状態・50 サイクル・D1 target=100 iter=1・`PS2X_SAVE_TIMING=50`）**:
- cold-alloc（初回・GameState ベクタ確保込み）: **save=7091µs / load=3548µs**
- warm（capacity 再利用・min/avg/max µs）: **save=2637/3405/7091・load=2639/3747/4636**（avg は cold 含む。warm 平均 ≈ save 3.3ms / load 3.75ms）
- **判定: budget 超過**。1 frame budget = 16.67ms の 10% ≈ **1.67ms** に対し、warm save ≈ 3.3ms（**約 2 倍**・frame 時間の約 20%）／cold ≈ 7.1ms（約 4.3 倍）／load ≈ 3.75ms（約 2.2 倍）。→ **最適化設計が必須**（実装は後続判断・下記）。
- 副作用なし確認: 計測ループ後の D1 fingerprint は参照値と完全一致（ram=0x3a1f300ee7ee1cc0・ctx/sched/rng 一致・verdict=PASS drift=0）→ save→load ラウンドトリップは状態を保持（§13.3「保存＝復元一致」の追加証拠）。
- 条件: boot 状態（heapBlocks=0・heapEnd=0x39c100）で計測。mid-run（heapEnd≈0x1fcb180・blocks=3）はやや増加見込みだが同オーダー。

**最適化設計（超過確認済み・実装は後続判断）**:
- **dirty page tracking**: rdram ページ別 dirty bitmap（32MB/4KB = 8192 ページ）→ dirty ページのみ保存。prediction 中の rollback 再実行は read-only → dirty rate は低い見込み。
- **ページ単位増分ハッシュ**: ページ別ハッシュ（現行 ram_N chunk = 64KB × 512 が基礎）→ dirty ページのみ再ハッシュ。rollback 時にページ別 hash 比較で差分領域特定。
- **buffer 戦略**: GGPO `save_game_state` は save 毎バッファ確保＋`free_buffer` 解放（§12.7:9）→ 事前確保の再利用可能バッファプールで 32MB 確保を回避（本計測は capacity 再利用の best case・cold-alloc 回数を別計上）。
- **保存とハッシュの分離**: state コピー（memcpy）が critical path・checksum は optional（§12.7:9）→ ハッシュは遅延／別スレッド化。

### 13.5 PS2Recomp 決定論バグ監査と修正方針（項目5）

**監査方法**: 現行ツリー（scratch/vendor_unified・upstream pin `ccc1655`）＋ upstream issue（#434/#397/#435/#439/#393・github.com/ran-j/PS2Recomp）＋ 北斗生成コード（generated parts）での使用 grep。

**項目別結果（全バグはコード上に存在・北斗生成コードはいずれも未使用）**:

| 命令／機構 |  locations | バグ | 正解 semantics | 北斗での使用 |
|---|---|---|---|---|
| PSLLH/PSRLH/PSRAH（#434） | mmi_translator.cpp:110-115 | raw `sa` を `_mm_slli/srli/srai_epi16` へ渡す | `sa[3:0]`（sa=16→変化なし・sa=31→shift 15） | **未使用**（生成コードに `_mm_slli/srli/srai_epi16` 皆無） |
| PADDUH/PSUBUH（#397） | mmi_translation_helpers.cpp:107-110 | `_mm_add/sub_epi16`（wrap） | 符号なし飽和 → `_mm_adds/subs_epu16`（PADDUB/PSUBUB は `_mm_adds_epu8` で正しい） | **未使用** |
| PABSW/PABSH（#397） | 同:84/92 | `rs` を読む（EE は `rt`）＋ most-negative clamp 欠 | `rt` read＋clamp（0x80000000→0x7FFFFFFF・0x8000→0x7FFF） | **未使用** |
| PSLLVW/PSRLVW/PSRAVW（#397） | 同:137-140/177-196 | rs 全 4 word を rt で shift | value=rt・count=rs・word 0/2 のみ・count&31・符号拡張 64-bit ×2 | **未使用** |
| PROT3W（#435） | 同:521-526 | `_MM_SHUFFLE(0,3,2,1)` が全 4 word を rotate | 下位 3 word のみ rotate・上位 word 保持 | **未使用** |
| VU0 macro VRNEXT/VRGET/VRINIT/VRXOR（#439） | vu_translation_helpers.cpp:180-196/832-886 | 全 4 つが fabricated placeholder（4-word xorshift/LCG・VRNEXT は ft に書かない） | R=`0x3F800000｜23bit LFSR`（repo 内 VU1 interpreter ps2_vu1_lower.cpp:613-648 が参照 semantics） | **未使用**（ただし cfc2/ctc2 `$vi20` は R を読書込み — 下記） |
| VU1 vf0 timing（#393） | ps2_vu1_core.cpp:43-44/1686-1723/1770-1772 | `addVfWrite` が reg 0 を無視＋pair 実行が vf[0] を backup/restore しない → lower 命令が upper の vf0 上書きを読む | hardware は vf0 書き込みを無視 | **runtime バグ・VU1 microcode 経由でpotentially 影響（vf0 discard idiom common）・impact 未検証** |

**cfc2/ctc2 `$vi20` nuance**: `cfc2.ni $v0, $vi20`（part_000.cpp:2633）が VU0 R レジスタ読取り・`ctc2.ni`（:2941）が書込み — ゲームが cop2 経由で R を触る（state dump 系列）。CTC2 は **raw GPR 値 store**（PCSX2 風 `0x3F800000｜23bit` マスク無し・#439 関連）→ potential semantic 差異・未検証。

**修正方針（§6.3 policy・今回は実装しない）**:
1. upstream PR（github.com/ran-j/PS2Recomp）へ: translation バグ（#434/#397/#435/#439）＋ runtime（#393）。マージ SHA を RECOMPATIBILITY.md に pin。
2. translation 修正は guest code 再生成（recompile）必須 → 修正後に再生成＋D1/D2 再検証。
3. runtime 修正（#393）は再生成不要・ビルドで反映。
4. 検証: PS2Recomp 側 per-instruction テスト（ps2autotests/MMI）＋ VU 出力ハッシュ比較。
5. **本ゲームでの優先度**: MMI/VU0 macro バグは全未使用 → critical path 外。**#393 VU1 vf0 が唯一の potentially 影響 runtime バグ** → 実装時に microcode impact 検証（北斗 VU1 microcode に vf0-discard idiom が存在すれば修正必須・無ければ記録して監視）。cfc2/ctc2-R マスク差異は実装時に検証（ゲームが R 値に依存するなら hardware/PCSX2 と照合）。

### 13.6 frame delay 初期値更新（launcher 変数）

§12.4 を更新済み: **初期値 frame delay = 2**（ユーザー決定 2026-12-09・断裂優先）＋ **launcher から変更可能な変数**として公開（セッション起動パラメータ／設定・ハードコードしない・実行中変更は新規セッション経由）。§11  cross-reference も同期更新。調整実測プロトコル（実装後・0/1/2 計測）は従来どおり有効。

### 13.7 ロールバック範囲の確認（MC アクセス・2026-12-09・実測のみ）

オンライン stage 計画（3.1.1）の手法どおり、対戦中 MC アクセスの有無をコード（`sceMc*` 呼び出し箇所）＋実測（対戦中 MC ホスト状態変化）で確認した。設計決定と根拠は **§12.8**（KI-20261209-40 クローズ）。

- **検証 run**: `mc_battle_verify_1`（`docs/ai/tmp/mc_battle_verify_1.ps1`・auto-op v1 ＋ scenario START×3 @1500/2500/3500 ＋ post-match START×2 @30000/45000・target 60000・`-Diag -SemaDiag`・exe 60,132,352 B・exit:0・4分30秒・log `scratch/runs/mc_battle_verify_1/mc_battle_verify_1.log` 1,109,327 B @19:16:05・clean exit: `reason=target-vblank` → `main-loop-exit` → `game-join-done` → `exiting loop`）。
- **結果**: `[MC]` = 1 行のみ（boot burst・vblank ~1000）。auto-op enum 遷移: battle 7870→33702 / charselect 33702→34584 / battle 34584→48700 / charselect 48700→49582 / battle 49582→60000（post-match 遷移は START 30000/45000 で発火・いずれも窓内 `[MC]` ゼロ）。capture（vblank 60000）時 scene enum = 2,2,2,2（battle intro・frame.png = KENSHIRO 紹介画面）。
- **既存 run との整合**: `autoop_charact_1`（battle 5318→20018・GAME OVER 結果画面まで）他 7 run でも MC burst は boot のみ。9 run 一致。

---

## 14. GGPO ギャップ解消設計（2026-12-09・3件・設計のみ／実装しない）

タスク: `docs/ai/tasks/2026-12-09-ggpo-gap-design.md`。ユーザー指示（2026-12-09）: §13 で発見された 3 ギャップ（save 速度・step API・hash カバレッジ）の**解消設計のみ**。正式実装は結果確認後にユーザーと共同で判断。範囲外: 3件の正式実装・GGPO 実装・P1-a（延期）・P1-b/P1-c/P2-b・v1.1 hook・PCSX2 実測。code grounding はすべて `scratch/vendor_unified`（upstream pin `ccc1655` ＋ P2-a 追加）の実読に基づく。

### 14.1 save 速度最適化設計（ギャップ: warm save ≈3.3ms ＞ budget 1.67ms・§13.4）

**現行コスト構造（実測 §13.4＋コード grounding）**:
- saveState コピー量: rdram 32MB＋iopRam 2MB＋gsVram 4MB＋scratchpad 16KB＋VU0/VU1 code+data 40KB＋codeRegions/ioRegisters/TLB/heapBlocks/scheduler スナップショット ≈ **38.1MB**（ps2_runtime.cpp:5179-5257）。
- warm save ≈3.3ms ≈ **11.5GB/s**（single-thread memcpy bandwidth bound）／cold 7.1ms（GameState ベクタ確保込み）／load ≈3.75ms。
- budget: 1 frame 16.67ms × 10% = **1.67ms**。save は毎フレーム呼ばれる（GGPO `save_game_state` は `ggpo_advance_frame` が戻る前に呼ばれうる・§12.7:9/§12.7 advance_frame 注記）。

**書き込み chokepoint（dirty tracking 実現性の grounding）**:
- 生成コードの全 RAM 書き込みは `WRITE8/16/32/64/128` マクロ → **`Ps2FastWrite8/16/32/64/128(rdram, addr, val)`**（ps2_runtime_macros.h:495/549-551/585-651）。special アドレス（IO 等）は `runtime->Store*` へ分岐（`isSpecialAddress`・ps2_runtime.h:787）。
- `ps2TraceGuestWrite` は全書き込みで呼ばれ済み（inline・無効時 early-return・ps2_runtime.h:241-286）→ 診断 hook の先行例。
- **→ dirty-page bitmap の挿入点は `Ps2FastWrite*`**（または trace hook 近傍）: 1 write ごと bitmap store 1回。32MB/4KB = 8192 ページ・1bit/ページ = 1KB（または 1B/ページ = 8KB）・L1/L2 レジデント。
- 生成コード以外の変更元（DMA/GIF/VIF/IPU/SIF transfer = PS2Memory 関数群・IOP モジュール実行・GS raster → gsVram）は別 path → **stage 分割**: rdram のみ dirty tracking（chokepoint 確認済み）＋ iopRam/gsVram/scratchpad/VU/ioRegs は always-full save（≈6.1MB ≈ 0.53ms @11.5GB/s）。

**最適化案（見込み効果 × 実装規模）**:

| 案 | 機構 | 見込み効果 | 実装規模 | リスク／検証 |
|---|---|---|---|---|
| **A. rdram dirty-page tracking**（本命） | Ps2FastWrite* ＋ bitmap・save = bitmap scan ＋ dirty ページのみ | dirty X MB → コピー ≈ X/38.1×3.3ms。X≈2-4MB/frame なら **≈0.2-0.4ms**（＋scan ~10µs）。overhead: RAM write 毎 +1 store（EE 実行の ~1-3% 見込み・実測要） | **大**: bitmap 基盤＋save フォーマット（ページリスト）＋load 適用＋PS2Memory path 網羅監査＋スレッド安全性文書化＋検証テスト | 書き込み path 漏れ → dirty set 不完全 → **dirty-save vs full-save hash 一致テスト**（random frame）必須。dirty pages/frame の実測分布が前提（prototype 計測を先行） |
| **B. マルチスレッド chunk コピー**（暫定／fallback） | 38MB を N chunk 並列 memcpy | bandwidth bound ~2-3× → **≈1.1-1.6ms**（budget 危うい） | **小中**: chunk 分割＋thread pool＋join | GS/レンダースレッドとの bandwidth 競合（実測）。コピー結果は決定論的 ✓ |
| **C. バッファプール** | GameState バッファ事前確保＋ローテーション（GGPO save/free パターン） | **cold 7.1ms spike 解消**（warm 不変） | **極小**: save_game_state wrapper のバッファ cache | バッファ lifetime 管理（free_buffer 連携） |
| **D. save/hash 分離** | per-save checksum を遅延／非同期（GGPO checksum は optional・§12.7:9） | save path = pure copy（hash を critical path 外へ） | **極小** | hash 遅延窓（desync 検出遅延・診断用途のみ） |
| **E. base+diff 増分 save**（A 拡張） | rolling base（N フレーム毎）＋毎フレーム dirty ページリスト・load = base＋リスト適用 | 毎フレーム save = dirty のみ（**≈0.2-0.4ms**・A と同）＋base 管理 | **大**: フォーマット＋base ローテーション＋GGPO バッファ統合 | rollback 先フレームまでの base チェーン管理 |
| **F. ページ単位増分ハッシュ**（検出用） | ページ別ハッシュ（4KB×8192）・dirty のみ増分再ハッシュ（A 依存）・full 再ハッシュは critical path 外（D） | 検出（速度ではない）: rollback 時 differ ページ特定 | **中**: hash helper＋chunk 管理 | full 再ハッシュ 32MB FNV ≈30ms → SIMD hash ~1-3ms（D 分離必須） |

**stage 推奨**:
- **Stage 0（即時・極小）**: C＋D — cold spike 解消＋hash を critical path 外へ。
- **Stage 1（本命・大）**: A（rdram dirty tracking）＋ iopRam/gsVram/scratchpad/VU/ioRegs always-full。合計 ≈ **(X＋6.1MB)/11.5GB/s** — X≈2-4MB なら **≈0.7-1.0ms**（budget 内）。budget 内には X ≲ 13MB が必要（X=32MB 全 dirty なら現状 3.3ms へ退化）。実装前 prototype 計測: (i) dirty pages/frame 分布、(ii) Ps2FastWrite overhead、(iii) memcpy bandwidth（.104 single/multi-thread）。
- **Stage 2（必要なら・大/中）**: E（ネットワーク効率）＋F（desync 検出）— A 基盤上。
- **Fallback**: A が block（書き込み path 網羅不足）なら B（≈1.1-1.6ms 危うい）＋C＋D。
- **budget 注記**: 1.67ms = 10% rule（ユーザー設定）。headless simulation（pacing なし）では余裕あるが、設計は 10% rule に従う。

### 14.2 step API 設計（ギャップ: step 不在・§13.2 要件6件）

**API 形状**:
```cpp
struct FrameInput { uint64_t frameNumber; uint32_t buttons; };  // §7.1/§7.2 論理入力（固定長決定論的ビット列）
bool PS2Runtime::step(const FrameInput &frame);  // false = stop/error
```
- `step` は正確に 1 vblank period（frame 境界: VBlankStart → 次 VBlankStart）だけ進行して戻る。presentation/audio/network I/O なし。

**実装基盤（既存 primitive・grounding）**:
1. **cycle-only イベント処理**: `schedulerDeterministicEnabled()` 分岐（EeScheduler.cpp:3159-3169）— deterministic mode では deadline を cycle のみで処理（`deadlineCycle <= m_eeCycle`）・**wall-clock 待ちなし**（hostDeadline は非 deterministic pacing でのみ使用 :3172-3206）→ **step は P1-a 以前でも wall-clock 非依存**。
2. **target vblank 停止**: `setTargetVSyncTick(tick)`（ee_scheduler.h:412）＋停止判定（:3282 `m_vsyncTick >= m_targetVSyncTick`）→ `setTargetVSyncTick(vsyncTick+1)` ＋ `run()` で正確に 1 frame。
3. **run() ループ**（EeScheduler.cpp:1057）: `while (!m_stopRequested)` — **再入性要検証**: D1 ループは毎 iteration `reset()+run()`（ps2_runtime.cpp:5528-5530）。target 停止が m_stopRequested を立てるなら連続 step には `runToVblank(target)` 内部 API（ループ本体共有・stop flag 経由ではない）が必要 → **実装ゲート項目**。
4. **入力注入**: PSPadBackend injection mode — 先行例: auto-op（PS2X_AUTO_OP・setAutoOpMask・readState auto-op 優先分岐）。`setInjectedButtons(frame, mask)` → readState 優先順位: **injection ＞ auto-op ＞ realtime**。step() は run 前に注入。

**step() 本体設計**:
```
step(frame):
  1. deterministic mode を assert（または scheduler flag を有効化）
  2. padBackend.injectInput(frame.frameNumber, frame.buttons)
  3. scheduler.setTargetVSyncTick(scheduler.vsyncTick() + 1)
  4. scheduler を target まで実行（run() または runToVblank()）
  5. frame 境界で戻る（vsyncTick+1 後・当該フレームの全 cycle deadline 処理済み）
```

**要件6件マッピング（§13.2）**:
1. step API → 上記（実装ゲート: run() 再入性）。
2. frame 入力注入 → pad injection mode（auto-op 先行例）＋FrameInput 構造＋入力記録（replay 用）。
3. **callback 直列化** → 不変条件: simulation を影響する callback は全て (a) stateless `[this]` member binding か (b) guest アドレス（addr+gp+sp 保存済み）。現行 inventory: VU1 mscal/mscnt = `[this]` lambda（ps2_runtime.cpp:985/:1003・capture data なし → loadState 後整合 ✓）・GIF packet = **test-only 登録**（本番未登録 → 不変条件として文書化）・gsVSyncCallback = guest アドレス（scheduler snapshot 保存 ✓）・DebugUiCallback = host UI（presentation 側・simulation state 外）。**GifArbiter 内部 queue 状態は未保存**（host オブジェクト・ps2_gif_arbiter.h）→ transient capture 要件（下記4）。新しい stateful callback は capture 状態を GameState へ登録必須。callback は loadState 中に dispatch されない（同期 restore ✓）。
4. **transient 整合** → GameState 拡張: pendingGif/Vif0/Vif1Transfers・completedDmacCauses（mutex 保護）・path3Masked/Fifo・vif1PendingPath2ImageQwc/DirectHl・stalledDrainChannel・**GifArbiter 内部状態**（snapshot/restore メソッド追加または PS2Memory serializable state へ移設）を capture/restore。loadState の clear-only（:5325-5339・"Capturing mid-run transient state for GGPO rollback is a follow-up"）は mid-run save では restore へ変更・clear は initial-state capture（transient が空）でのみ維持。**boundary quiescence は仮定しない**（GIF/VIF transfer は非同期・フレーム跨ぎ可 — capture が robust 設計）。
5. hostDeadline cycle-based 化（P1-a）→ **step の前提ではない**（deterministic 分岐は既に cycle-only）。P1-a は非 deterministic／realtime path の除去として延期維持。
6. GS スレッド分離 → 現状 nonimpeding（RDRAM 非参照）✓。gsVram は GS スレッド所有 → save/hash は frame 境界 quiescence または GS lock 要（§14.1/§14.3 関連）。

**D3/D5 検証設計（実装後・今回は実施しない）**:
- **D3**（mid-run save→restore→再実行）: frame N まで run → saveState → N+K まで run → loadState(saved) → N+K まで run → fingerprint（＋§14.3 full-coverage hash）一致。
- **D5**（headless step 検証）: step() ループで K frame vs 同一 target への単発 run() → hash 一致（step ≡ run 同値性）。
- 両者は GGPO SyncTest の前提（§12.7:6 — checksum 不一致で abort）。

### 14.3 state-hash ギャップ解消設計（ギャップ: 保存 ⊃ ハッシュ・§13.3）

**設計原則: ハッシュ対象 ≡ 保存対象の構造的一致** — §12.5 原則「ハッシュ＝保存一致」は現状不満足（§13.3 結論5）。手動フィールドリスト維持は乖離リスク → **X-macro 単一網羅源**:
```cpp
#define PS2_GAME_STATE_FIELDS(X) \
  X(rdram) X(scratchpad) X(iopRam) X(gsVram) X(gs) X(vif0) X(vif1) X(dma) \
  X(eeTimers) X(tlb) X(ioRegisters) X(vu0Code) X(vu0Data) X(vu1Code) X(vu1Data) \
  X(codeRegions) X(rng) X(cpu) X(guestHeapScalars) X(guestHeapBlocks) X(scheduler)
```
GameState 定義・saveState・hash が同一リストから展開 → **一致の構造的保証**（フィールド追加が両側に自動反映）。

**ハッシュ追加項目（§13.3 ギャップ表・保存対象すべて）**:

| 項目 | サイズ | ハッシュ方式 | 備考 |
|---|---|---|---|
| scratchpad | 16KB | FNV-1a（或 4KB×4 chunk） | 小 |
| iopRam | 2MB | 64KB chunk ×32 | chunk 粒度の差異特定 |
| gsVram | 4MB | 64KB chunk ×64 | **GS スレッド所有** → frame 境界 quiescence 或 diagnostics 専用（race 文書化） |
| GS レジスタ | GSRegisters | field-wise FNV | |
| VIF0/VIF1 レジスタ | ×2 | field-wise | |
| DMA レジスタ | ×10 | field-wise | |
| EE タイマ | ×4 | field-wise（count/mode/compare/hold/clockRemainder） | |
| TLB | entry 数 | vpn/pfn/mask/valid ×N | |
| ioRegisters | map | **ソート済み key-value** ハッシュ（unordered_map 順序不定 → sort 必須） | |
| VU0/VU1 code+data | 40KB | FNV | |
| codeRegions | regions | start/end＋modified bitmap | |
| heap scalars＋blocks | — | base/end/limit/suggested/configured・callbackStack floor/top＋addr/size/free ×N | |
| thread 全 context | per-thread | **schedHash を HI/LO/COP0/COP1/FPU/VF まで拡張**（現行 tid/pc/status/priority/waitReason のみ） | parts cpu hash は main context のみ → per-thread 網羅へ |
| rng | u64 | **周期 hash へ追加**（現行 fingerprint のみ・D2 比較が未カバー） | |
| scheduler 残部 | — | intc/dmacHandlers＋eventSequence/invocationSequence＋vsyncFlag/TickAddress＋gsVSyncCallback の parts coverage 確認（欠如なら追加） | |

**配置と出力**:
- 新設 `PS2Runtime::computeSaveStatePartsHash()`（或 EeScheduler 側拡張・`m_runtime` 参照既存 :2900 先行）→ **`[r011:state-parts]` 出力拡張**（新 `save=0x...` aggregate＋subsystem 別 parts）→ D1/D2/D4 比較ツール（`r011_state_hash_compare.py`）フィールド更新。
- **Fingerprint（D1/D4）は診断サブセット維持**（ram/ctx/sched/rng）＋full coverage は parts 側（save 毎の full hash はコスト過大 → §14.1-D 分離）。
- **コスト**: +6MB（iopRam＋gsVram）chunked hash＋小項目 ≈ 現行 ram hash +~20% — STATE_HASH 間隔（診断）で実行 → 許容。
- **per-save checksum（GGPO）**: optional・遅延（D）・軽量 aggregate（rdram chunk hash のみ等）は trade-off 項目 — 設計判断: full-coverage hash は diagnostic 専用・per-save checksum は optional aggregate。

**検証設計（実装後）**:
- ハッシュ網羅＝保存対象一致: X-macro 静的保証＋unit test（GameState フィールドリスト vs hash 展開の照合）。
- desync 検出検証: 各項目へ 1-byte 変化を注入 → parts hash 変化を確認（項目別感度テスト）。
- D2 プロセス間: full parts coverage 一致（rng・新項目含む）。

### 14.4 実装記録（2026-12-09・実装指示 received・Stage 0→1）

ユーザー実装指示（2026-12-09）を受け、§14 設計どおり実装。コード grounding は `scratch/vendor_unified/PS2Recomp`（vendor/unified 同期＋runner_sources snapshot は commit 時）。

**Stage 0（C＋D・極小）**:
- **C バッファプール**: `PS2Runtime::acquireSaveBuffer()`／`preallocateSaveBuffers()`（ps2_runtime.h/.cpp）— rotating depth 2・lazy pre-reserve（rdram 32MB/scratchpad/iopRam 2MB/gsVram 4MB/VU code+data）→ per-save コールド確保（~7ms）を除去。`PS2X_SAVE_TIMING` 計測ブロックはプール経由に切替（全サイクル warm コピー路径）。将来 GGPO `save_game_state` wrapper はここ acquiring（文書化済み・GGPO 本体は未実装）。
- **D save-hash 分離**: `saveState` は pure copy（ハッシュ call なし・コード検査で確認）。`computeSaveStatePartsHash` は独立メソッド（診断間隔／on-demand・save 路径外）。per-save checksum は将来の optional deferred hook として設計どおり分離維持。

**Stage 1（A rdram dirty tracking＋always-full）**:
- **dirty bitmap**: `g_ps2RdramDirtyBitmap`（8KB static・1B/4KB ページ・8192 ページ）＋`g_ps2RdramDirtyTracking`（ps2_memory.cpp 定義・ps2_memory.h extern＋`ps2MarkRdramDirty(offset,size)` inline）。`PS2X_RDRAM_DIRTY=0` で marking 無効（A/B overhead 計測用・デフォルト ON）。
- **marking 挿入点**（全 rdram 書き込み chokepoint）: (1) `Ps2FastWrite8/16/32/64/128`（ps2_runtime_macros.h:474-541・生成コード全 RAM 書き込み・wrap 書き込みは head/tail 2 range）, (2) `PS2Memory::serviceIpuDma`（ps2_memory.cpp:2011・IPU drain→rdram）, (3) `EeScheduler::writeGuestU32`（:3600・vsync flag/semaphore 結果）＋vsyncTick memcpy（:3300）, (4) `PS2IopHostAdapter::writeGuest/zeroGuest`（ps2_iop_host.cpp:165/181・IOP→guest RAM）。GIF copy path は rdram **読み取りのみ**（submitGifPacket→GS・marking 不要・grounding 確認済み）。boot/ELF load 書き込みは tracking reset（baseline）で除外（設計どおり）。
- **delta save/load**: `saveStateDelta(out)`（rdram→dirty ページリスト＋データ・bitmap 消費（per-page clear）＋always-full remainder＝`saveStateRemainder` 共有）／`loadStateDelta(in)`（current rdram 上にページ適用＋`restoreStateExceptRdram` 共有・caller contract: current rdram == base）／`resetRdramDirtyTracking()`（baseline reset）／`rdramDirtyPageCount()`（診断）。GameState 拡張: `rdramDeltaEncoded`/`rdramDirtyPages`/`rdramDirtyData`（save OUTPUT・X-macro 除外）。
- **saveState/loadState リファクタ**: `saveStateRemainder`/`restoreStateExceptRdram` 抽出（full save/load と delta save/load が remainder を共有・乖離防止）。

**step API（§14.2）**:
- `PS2Runtime::step(const FrameInput&)`（FrameInput = {frameNumber, buttons}・デフォルト 0xFFFF=released）— deterministic mode 必須（`schedulerDeterministicEnabled` 不然 return false）→ pad 注入 → `setTargetVSyncTick(vsyncTick+1)` → `run()` → **`clearStopRequest()`**（run() は target 到達で requestStop する＝再入不可だったため・simple flag clear で resume・determinism 単一スレッド使用限定）→ `setTargetVSyncTick(0)`。advance 判定（vsyncTick 進行）を return。
- **scheduler API 追加**（ee_scheduler.h）: `vsyncTick()` getter／`clearStopRequest()`／`deterministicEnabled()`。
- **pad 注入**（ps2_pad.h/.cpp）: `setInjectedMask(mask, active)`＋atomic メンバ＋readState 最優先分岐（**injected ＞ auto-op ＞ scenario ＞ hid ＞ keyboard**・auto-op v1 と同 priority-chain 拡張・single-mask 制限は auto-op 踏襲・release/acquire pairing 同一）。
- **transient 整合**（§14.2 要件4）: GameState 拡張 — `pendingGif/Vif0/Vif1Transfers`（PendingTransferSnapshot）/`completedDmacCauses`（mutex 保護コピー）/`path3Masked`/`path3MaskedFifo`/`vif1PendingPath2ImageQwc`/`vif1PendingPath2DirectHl`/`stalledDrainChannel`/`gifArbiterQueue`（GifArbiterPacketSnapshot）。`captureTransientState`/`restoreTransientState` 新設・saveState が capture・loadState が **restore**（旧 clear-only を置換・initial capture は empty restore ＝旧動作を内包）。**GifArbiter**: `queue()`/`setQueue()` accessor 追加（m_processFn は snapshot 外＝callback 不変条件「stateless binding」を構造化）。
- **callback 直列化（§14.2 要件3）**: 不変条件「simulation 影響 callback は stateless `[this]` binding か guest アドレス」をコードコメント化。VU1 mscal/mscnt=`[this]` lambda（無改変で整合）／GIF packet=test-only 登録（本番未登録）／gsVSyncCallback=guest アドレス（scheduler snapshot 保存済み）。stateful callback 増加時は GameState 登録必須（設計文書化済み）。

**state-hash 拡張（§14.3）**:
- **X-macro 単一網羅源**: `PS2_GAME_STATE_FIELDS(X)`（ps2_runtime.h・37 state fields・delta output 3 fields 除外）＋`tools/analysis/ggpo_hash_coverage_check.py`（GameState フィールド vs X-macro 照合・**PASS: 40−3=37 一致**）。hash 実装は subsystem 別 hand-written dispatch（X-macro↔hash 同期は review 維持・coverage script が struct↔list 乖離を検出）。
- **`computeSaveStatePartsHash(SaveStatePartsHash&)`**（ps2_runtime.cpp・non-const: completedDmacMutex lock）: memBlocks（scratchpad+iopRam+gsVram・64KB chunk）/memRegs（GS・VIF0/1・DMA×10 raw（uniform layout static_assert 済み・padding 無）＋EE タイマ field-wise＋TLB field-wise（bool padding 回避）＋ioRegisters **ソート済み key-value**）/vuAndCode（VU0/1 code+data＋codeRegions start/end+modified bitmap）/heap（scalars+blocks）/transient（pending queues＋completed dmac＋path3/vif1＋stalled drain＋gif arbiter queue）/rng（g_newlibRandNext）/aggregate（全 parts fold・rdram は ram=/ram_N がカバー）。
- **EeScheduler parts 拡張**（EeScheduler.cpp:3467+）: `tctx`（thread 別 full CPU context・r011HashContextFull per-thread）＋`sextra`（eventSequence/invocationSequence/intc/dmac head/tail order/enabled masks/vsyncFlag/TickAddress/gsVSyncCallback+gp/sp＋IRQ handler maps **ソート済み id 順**）＋state-parts 行に `save=`/`tctx=`/`sextra=`/`saveIopGs=`/`saveMemRegs=`/`saveVuCode=`/`saveHeap=`/`saveTr=`/`rng=` 追加＋**state-hash 行に rng= 追加**（D2 プロセス間比較が rng をカバー）。
- **比較ツール更新**: `tools/analysis/r011_state_hash_compare.py` — LINE_RE rng optional capture（旧ログ互換）＋新フィールド解釈行（parts_save*/parts_tctx/parts_sextra/rng）。
- **Fingerprint（D1/D4）は診断サブセット維持**（ram/ctx/sched/rng）— §14.3 設計どおり。

**検証 driver（runDeterminismTest 拡張・kind dispatch）**:
- **D3**（mid-run save→restore→再 run）: checkpoint=N（targetVblank）・resume=N+60。Branch A（direct N+K）vs Branch B（N で saveState → N→N+K → loadState → scheduler reset → N→N+K）fingerprint 一致＋trial 間 reference drift。verdict PASS/FAIL。
- **STEP**（step ≡ run 同値性）: Mode S（step() ループ targetVblank 回・injected buttons=0xFFFF）vs Mode R（単発 run・injection 無効化後）fingerprint 一致＋trial 間 drift。step_ok 記録。
- **DELTA**（completeness＋speed）: B=targetVblank/2 で full baseline save＋`resetRdramDirtyTracking` → N=targetVblank まで run → 累積 delta（B→N）を baseFull rdram 上に再構築 → **live rdram hash vs reconstructed hash 一致＝marking 完全性**（不一致＝未 marking 書き込み path 存在）→ speed rhythm（1 frame 毎 delta save・iterations 回・min/avg/max＋full save 比較・pool buffer 経由）→ budget 1667µs 判定。verdict = complete && deltaAvg ≤ budget。
- main.cpp: kind defaults（D3/STEP=3 trials/600・DELTA=10/600・env override 従来どおり）。

**既知の残留事項（実装時に確認・文書化）**:
- RPC/SIF rdram marking coverage: **libc stub（memset/memcpy/memclr/memmove/strcpy/strncpy/strcat/strncat/fread）・writeGuestBytes バイトループ・guest heap（guestCalloc/guestRealloc）・syscall 層（Copy/fioRead/writeGuestKernelWord/OSD）・PS2Memory writeN×5・setVSyncFlag は marking 済み**（§14.4 検証 — DELTA divergent=0・場面遷移 memset(0xFF) 漏れを修正）。**`rpcCopyToRdram`/`rpcZeroRdram`（Runtime.h バイトループ・RPC プール 0x01F00000+）と RPC.cpp 構造体フィールド書き（SifRpcClientData/ServerData/DataQueue）— follow-up 実装済み（2026-12-09・task `docs/ai/tasks/2026-12-09-rpc-rdram-marking.md`）**: rpcCopyToRdram/rpcZeroRdram バイトループ直前に境界クランプ付き `ps2MarkRdramDirty` 追加；RPC.cpp は helper `markSifStructDirty`（クランプ集約）＋ call 13 で全構造体フィールド書きをカバー（SifBindRpc client／SifCallRpc client+server／SifRegisterRpc sd+queue+cur+cd／SifSetRpcQueue qd+cur／SifRemoveRpcQueue cur／SifRemoveRpc qd+sd 早期統合+cur。SifBindRpc dummy server は rpcAllocServerAddr→rpcZeroRdram でカバー済み・個別 marking 省略）。検証（incremental 12 ステップ・exit 0・exe 59,993,600 B・errors 0）: DELTA completeness **PASS 維持**（divergent=0・dirty_pages 369→**370**＝RPC 書き込み path が marking 捕獲・delta_avg 551.66→597.97µs ≤ budget 1667µs・live==recon）、D1/D4 hash **baseline と byte 同一**（ram=0xd2954ef982bfb723 / 0x3a1f300ee7ee1cc0）、D2 DETERMINISTIC ×2 → **determinism 回帰なし**。production 戦闘窓（SIF RPC アクティブ）の leak リスク解消。D3 は本 marking とは無関係で FAIL のまま（P2-b・範囲外）。
- gsVram は GS スレッド所有 → hash は frame 境界（VBlank handler 内・診断間隔）でのみ実行（race 文書化・§14.3）。saveState の gsVram copy race は既存挙動（変更なし）。
- hash↔X-macro 同期は hand-written dispatch＋review（coverage script は struct↔list を検証・hash 実装↔list は review）。
- run() 再入性は `clearStopRequest()` で対応（`runToVBlank` 内部 API は不要と確認 — target stop は requestStop のみ・clear で resume 可能）。GGPO 実装時の formal step 検証（SyncTest）は別項目。

**検証結果**（2026-12-09・build9・`.104` local runner・ninja dev LTO OFF ツリー・検証スクリプト `docs/ai/tmp/ggpo_gap_verify.ps1`・ログ `scratch/ggpo_gap_*.log`）:

- **DELTA（§14.1 save 最適化 Stage 0→1）: PASS** — completeness: B=300→N=600 で dirty_pages=369（1,511,424 B）・**divergent_pages=0**・live==recon（`0xd2954ef982bfb723`）・first_incomplete_vblank=0。speed: delta_save avg=**551.66µs** ≤ budget 1667µs（full_save avg 約 2860µs 比較・last_dirty 約 370KB/frame）。
  - **調査中に実 production バグを特定・修正**: libc stub が rdram へ raw ポインタで marking 外書き込みしていた — `memset`/`memcpy`/`memclr`/`memmove`/`strcpy`/`strncpy`/`strcat`/`strncat`/`fread`（LibC.cpp）＋ `writeGuestBytes` バイトループ（Support.h）＋ guest heap `guestCalloc`/`guestRealloc` ＋ syscall 層 `Copy`/`fioRead`/`writeGuestKernelWord`/OSD ＋ `PS2Memory::write8/16/32/64/128` ＋ `setVSyncFlag`。ゲームの場面遷移 `memset(heap, 0xFF, 約1.5MB)` が tracking を抜け（0x538000-0x76f000 に uniform 0xFF 填充・169 ページ diverge）。marking 20 箇所超（chunk/byte 単位・rdram レンジチェック付き）適用後 divergent=0。**production GGPO では delta save が libc stub 書き込みを脱落 → rollback 破損を生じていた — 修正済み。**
- **TIMING（§14.1-C pool）: pre-touch 有効** — `preallocateSaveBuffers` を reserve→resize（reserve はページ未コミットで初回 save が約 6.5ms のページコミット成本を払っていた）: cycle1 save=**2730µs**（旧 6576µs）・warm save min/avg/max=2535.8/3014.72/4111.5µs・load=2545.5/2969.41/3559.1µs（50 cycle）。
- **Overhead A/B: ratio 0.9871**（dirty OFF=0.7399s vs ON=0.7304s・marking コスト ≈0／ノイズ範囲）。
- **STEP（§14.2 step API）: PASS** — 3 trial・drift=0・step≡run（step_ok=1 match=1）・hashes = D1 参照値（`ram=0x3a1f300ee7ee1cc0 ctx=0x53945e9e9c337bf sched=0x38bd68d38b7ab17a rng=0x1` @ vblank=100）。
- **hash coverage（§14.3）: PASS** — coverage script（struct 40 field − delta output 3 = X-macro 37）。**D2 DETERMINISTIC ×2**（vblank 100-1100・新フィールド save=/tctx=/sextra=/saveIopGs=/saveMemRegs=/saveVuCode=/saveHeap=/saveTr=/rng= 全一致・fields_first_diff={}）。
- **decisiveness 回帰: 回帰なし** — D1 PASS（3×600・drift=0）・D4 PASS（100×100・drift=0 → **captured 状態（transient 含む）の save→load が lossless ＝ transient 整合検証済み**）・STEP PASS・D2 DETERMINISTIC。
- **D3（mid-run save→resume→restore→re-run）: FAIL（残留・P2-b スコープ）** — 3 trial・drift=3。Branch B の resume run（600→660）がホストサブシステム（IOP CPU/scheduler・VU interpreter 内部・RPC/SIF ホスト・audio）を N+K 状態まで前進させるが、loadState は captured 状態（rdram/CPU/transient）のみ復元しサブシステムを巻き戻せない → 再実行が 60 フレーム先行状態から始まる → ram/ctx/sched 乖離（**eeCycle 同一＝タイミングではなく状態内容の乖離**）。§13.3 既知の save gap（サブシステム状態が GameState 外）。transient 整合自体は D4 PASS で lossless を実証。full rollback の巻き戻しには P2-b（サブシステム save/restore）が要る — 実装指示によりスコープ外。
  - **[2026-12-09 更新: P2-b 実装済み・D3 解消（PASS drift=0）]** サブシステム巻き戻し（Stage 1 RPC/SIF/audio + Stage 2 VU + Stage 3 IOP フル状態スナップショット）＋ invocation dispatcher thread 保存修正（`EeScheduler::saveState` が id<0 を skip していたため loadState で invocation thread プールが消失 → 再実行が thread=-2 を新規採番し余分な invocation stack を予約 → 14 bytes乖離していた、を修正）により、Branch B 再実行が thread=-1 + cached stack SP を reuse → Branch A と **bit 一致**（ramHash A=B=`0xd3f6462ddd7199f5`・diffBytes=0・3 trials）。D1/D2/D4/STEP/DELTA 退行なし（D2 DETERMINISTIC ×2・DELTA complete=1 delta_avg 1041.83µs ≤ budget）。**lossless rollback のサブシステム巻き戻し基盤完成 = GGPO frame-delay 2 統合（Phase 09・R1-R4 オンライン対戦）の前提充足**。詳細: `docs/ai/tasks/2026-12-09-p2b-ggpo-impl.md` + commit `d902331`。

### 14.5 GGPO 統合判定と延期決定（2026-12-09・ユーザー決定 (B)）

タスク: `docs/ai/tasks/2026-12-09-delta-save-ggpo-integration.md`（完了・commit `b0ea647` + 決定記録コミット）。

**現状確定（delta save プリミティブ §14.1-A/C/D・完成 + 検証済み）**:

- dirty-page tracking + `saveStateDelta`/`loadStateDelta` + バッファプール + save/hash 分離は Stage 0-1 実装済み（§14.4）。**GGPO パス（`Ps2GgpoSession::onSaveGameState`/`onLoadGameState`）への統合のみ未実施** — 現行は full `saveState` + 同期 checksum。
- **決定論再検証（2026-12-09・新規 run）全 PASS**: DELTA 完全性（complete=1・divergent_pages=0・live==recon=`0xd2954ef982bfb723` = marking 漏れなし・delta_save avg 1036.52µs ≤ budget 1667µs）/ D1・D3・D4 drift=0 / D2 DETERMINISTIC ×2。DELTA 完全性 = 「delta save 復元 == full save 復元 → 決定論は壊れない」の直接証明。

**60fps 判定（コンポーネント解析・最終判定）**:

- **session モード 60fps は delta save + hash 遅延で達成可能**: session フレーム ≈ step 2.9ms（実測）+ delta save ~1.0ms（実測 1036.52µs）+ hash 遅延 0（同期 rdram hash なら ~3ms）≈ **4-7ms < 16.7ms**。10% rule（save ≤1.67ms）も delta save で充足（full save 3.0ms は超過）。
- **synctest では 60fps 直接検証不可**（2 重実行 + 同期 full checksum が本質・delta save 化でも fps_equiv ~31 上限）。60fps 標的経路は session モード（1×・checksum optional §12.7:9）。
- **session solo 実測不可**（KI-20261209-41・GGPO P2P は peer 必須・`CheckInitialSync` は peer UDP イベントのみでトリガー）。

**ユーザー決定 (B)（2026-12-09）**: コンポーネント判定で本タスク完了。**§14.1-E base chain 統合（GGPO パスへの delta save 組み込み）はオンライン stage（session を peer 付きで実測できる時点）へ延期**。理由: (1) synctest で 60fps 直接検証不能、(2) §14.1-E は「大」・rollback 正しさの高リスク、(3) 60fps 実測はオンライン stage 後でしかできない。

**延期分の作業内容（オンライン stage 実装時の参照・§14.1-E）**:

1. `onSaveGameState` → `saveStateDelta` + rolling base（N フレーム毎 full save）+ **checksum を live rdram ハッシュへ変更**（delta 状態は rdram 空 clear → 現行 `ggpoSessionRdramHash64(state.rdram)` は空ハッシュで壊れる）。
2. `onLoadGameState` → base + delta チェーン復元（`loadStateDelta` contract: current rdram == base・任意フレーム rollback には base チェーン管理 + リング eviction（free_buffer・10 フレーム）整合が要る）。
3. サイドテーブルのプール統合（per-frame 永続 → depth-2 ローテーションプール直接置換不可・delta エントリ ~7.5MB × リング 10 ≈ 75MB）。
4. 検証: synctest save 削減 + D3/D4（rollback 正しさ）+ DELTA 退行なし + **session 60fps 実測（peer 接続後・本判定の最終確認）**。

---

## 15. オンライン stage: P2P 接続の設計決定（2026-12-09・3.1.3・ユーザー決定反映）

タスク: `docs/ai/tasks/2026-12-09-ggpo-online-stage.md`（3.1.3）。ユーザー決定 2026-12-09 20:28 JST（論点 1・論点 2・実装指示）。

### 15.1 GGPO p2p 同期の制約（調査確定・ggpo_build_test clone 実読）

- **GGPO の接続同期はゲーム状態を照合しない**: `udp_proto.cpp` NUM_SYNC_PACKETS=5 の固定 round-trip + magic number 照合のみ（`CheckInitialSync` は全 endpoint の UDP 同期完了を見るだけ・`p2p.cpp:603-627`）。→ **session 開始時の両側ゲーム状態は元から一致している必要があり、不一致は desync（§7.6）としてしか検出されない**。session 開始前の差異は rollback で修復不能（rollback は session 窓内の ring フレームのみ・§14.1-E）。
- **headless session mode は scene に到達しない**: 現行 session mode は `prepareSimulationBoot` + step ループ（CD boot／attract／charselect なし）→ scene enum=2（battle）到達不能。「対戦開始時 session 開始」にはフルゲームモード統合が別途必要。
- **boot 決定論は検証済み**（D1/D2/D4: host pacing 変動は guest state を変えない・§13.1）→ ローカル 2 プロセス（同一 ELF + deterministic）では boot 状態一致が成立し、R1 検証の前提を満たす。

### 15.2 signaling 方式決定（論点 2・ユーザー決定: PingTester 参考・初手は手動交換可）

- **第一步 = 手動交換**: runner env `PS2X_GGPO_PEER=IP:Port` + `PS2X_GGPO_SEAT=1|2` で AddPlayer REMOTE。ローカル 2 プロセス（loopback）／同一 LAN（.104/.114・private IP 直接接続）で検証。
- **MQTT 自動交換は延期**: (1) PingTester と同一ブローカー/トピック構造（`broker.hivemq.com:8883` TLS・`{base}/room/{roomId}/+/info` 購読 + `{roomId}/{senderId}/info` retain 送信・JSON {sender,name,port_info}・QoS1・固定 senderId=MachineName_MAC・切断時 retain クリア）は参考実装として把握済みだが、(2) **.104/.114 同一 LAN では外部 IP 一致 → PingTester 型自己識別（`ip == GIPStr` で相手エントリ登録スキップ・`MainProcess.cs:658`）がブロック**する（ユーザー明示の制約）、(3) C++ 側 MQTT クライアント依存が重い（MQTTnet は C#）。インターネット対戦段で方式再検討（private IP variant・専用 signaling ツール等）。
- **STUN は延期（設計制約）**: PingTester の STUN は **サーバソケット共有が必須**（[2026-04-18] 修正教訓: 別ソケット STUN は実通信と異なる NAT マッピング生成 → 通知外部ポートと実通信ポート不一致）。GGPO の UDP ソケットはライブラリ内部（`ggpo_start_session` の localPort バインド・ハンドル非公開）で共有 STUN 不能、別ソケット STUN はマッピング不一致で不可。→ **インターネット対戦には GGPO ライブラリ改変（ソケット公開）または代替（UPnP・リレー）が必要**（第三步以降で判断）。第一步（LAN/loopback）は NAT 越え不要。
- **PingTester から引き継ぐ設計要素**（インターネット対戦段）: RoomId トピック + retain 交換（後着も既存情報即取得）/ 固定 senderId（再起動後も retain 上書き）/ STUN ソケット共有 + 複数サーバ照会による **Symmetric NAT 検出**（hole punching 不能判定）/ **ホールパンチング**（相手情報受信時ダミーパケット x3）/ UPnP ポートマッピング フォールバック（STUN 失敗時・`UPnPWanService`）/ サーバソケット共有 UDP ping（RTT min/max/avg）。

### 15.3 セッション開始点の段階（論点 1・ユーザー決定）

- **第一步 = boot 開始（scene 非関与）**: 既存 headless session mode 拡張（AddPlayer REMOTE + 接続ゲート）。P2P 接続・rollback・入力同期の機構検証。
- **第二步 = キャラ選択開始（scene=1 検出）候補**: フルゲームモード統合（CD boot → attract → charselect）+ scene 検出。
- **第三步 = バトル開始（scene=2 検出・最終目標）**: ロールバック窓が対戦のみ → セーブデータの違いが問題にならない（ユーザー判断・§12.8 と整合）。前提: フルゲームモード + GGPO は状態非照合（§15.1）→ キャラ選択結果の両側一致策略（入力同期による自然一致 or 選択結果の signaling 交換 + replay）が必要。
- **セーブデータ懸念の解消**: boot 直後 MC バーストでのセーブデータ読込による両側状態不一致の懸念は、ロールバック窓 = 対戦（§12.8）で構造的に解消（対戦窓は MC アクセスなし・§12.8 実測）。

### 15.4 接続ゲートとシートモデル（第一步実装）

- **接続待ちゲート**: `startSession` 後 `waitForPeerSync(timeoutMs)` — `ggpo_idle` ポーリングで GGPO_EVENTCODE_RUNNING（CheckInitialSync 完了）を待ち、timeout（env `PS2X_GGPO_CONNECT_TIMEOUT_MS`・既定 30000ms）でエラー終了。solo は永遠に RUNNING にならない（KI-20261209-41）ため peer モードのみ。
- **シートモデル**: 両側で player_num 割当を一致（A = local seat 1 + remote seat 2、B = local seat 2 + remote seat 1 → queue 割当一致: queue s-1 = seat s）。`advanceOneFrame`/`onAdvanceFrame` は自シート入力 `inputs[localSeat-1]` を使用（rollback 再実行も自シート入力）。
- **入力**: 第一步は testInput（0xFFFF released・§13.1「検証環境は btns 定数で既充足」）。2 プレイヤー入力統合（2 ポート・ControllerMap・§12.6）は実プレイ段（第二步以降）。
- **検証 = ローカル 2 プロセス（R1 相当）**: 同一マシン 2 runner（port 25500/25501・seat 1/2・peer=loopback・`PS2X_SCHED_DETERMINISTIC=1` + `PS2X_GUEST_HEAP_GUARD=0`）→ 接続確立（RUNNING）→ frame ループ完走 → desync 0。R2（入力遅延 + rollback 発生）は後段。スクリプト: `docs/ai/tmp/ggpo_p2p_local2.ps1`。

### 15.5 live rollback 検証の延期（D3 を現行検証水準と認める・2026-12-09 ユーザー決定）

- **決定**: live 2-peer session での rollback トリガー検証（prediction error による `load n>0`・§7.4）は**延期**する。**D3（決定論レベル・drift=0・サブシステム巻き戻し）を現行の rollback 検証水準として認める**（task `2026-12-09-p2b-ggpo-impl`）。
- **根拠（locally 検証は不安定・非 viable）**:
  - 実測フレーム時間 ~1s ≥ 125ms → rollback を起こす狭い delay 窓（`2×ft < delay < 250ms`）は viable でない（rollback には delay > 2×ft ≈ 2s 要し、clean sync 上限 250ms を遥か超過・R3 は delay=700 で sync 攪乱を実証済み）。
  - 実ネットワーク（.104/.114 同一 LAN・RTT ~1-10ms・stable）は低遅延で prediction error 非発生（loopback 同様 load n=0）。
  - rollback 機構自体（save/load/restore・チェーン復元）は D3 検証済み。GGPO rollback は実証みライブラリコード（pond3r/ggpo・多数のタイトルで使用）。
- **live トリガー（load n>0）の検証環境**: 本物のオンライン対戦（実遅延／ジッタ／パケットロスを実質的に持つ環境）で検証する。locally の人工遅延注入は sync 攪乱のため検証手段として不適。
- **status**: live session での rollback 発火は**未検証**（既知の制限として記録）。desync 検出（§7.6）はバックストップとして存続。

---

## 関連正典

- 方式 B decision: `docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md`
- R009 GGPO 適合性: `docs/ai/tasks/archive/2026-11-26-r009-ggpo-determinism.md`
- 決定論棚卸し: `docs/RECOMPATIBILITY.md` §「決定論性: 実時間・乱数・スレッドの実装棚卸し」
- 決定論 blocker: `docs/ai/known-issues/KI-20261126-02-ps2recomp-determinism-gaps.md`
- ゲート・試験: `docs/TEST_STRATEGY.md`（決定論性 5 試験・ロールバック試験）・`docs/PROJECT_SPEC.md` §9/§11/§16・`docs/BASIC_DESIGN.md` §4.8/§9/§10
- ネットワーク: `docs/NETWORK.md`
- 構成: `docs/ai/architecture.md`（目標構成・simulation/presentation 分離）
- GGPO API: `github.com/pond3r/ggpo`（doc/DeveloperGuide.md・ggponet.h・MIT）