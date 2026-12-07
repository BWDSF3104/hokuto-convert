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

`GGPOSession` オブジェクトが GGPO framework との接口。`GGPOSessionCallbacks` を filled in して `ggpo_start_session` で生成する（ローカル bind port・opponent の IP/port・プレイヤー数・入力パケットサイズ）。**全コールバック必須**（未使用でも至少 `return true`）:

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

- 単一プレイヤー.special session。毎フレーム 1 フレーム rollback を実行し、初回実行時と rollback 時の状態を比較し、相違時に error をraising。
- **決定論性バグの自動検出**に使用。D1〜D4 の検証・回帰 suite 化に組み込む（§10 改善案）。

### 3.5 ベストプラクティス（DeveloperGuide）

- **ゲーム状態を non-game state から隔離**（可能なら単一 C 構造体にカプセル化）→ game/non-game 境界明確化・save/load callback 容易化。
- **ゲーム状態更新とレンダリングを分離** → rollback 中に generated された effects/sounds は rollback 完了まで defer。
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
- **DMA キュー／VIF／GS コマンド進行状態**（guest 進行に影響するもの。GS の描画出力像素は presentation だが、guest RAM 内 framebuffer は simulation state に含まれる）。
- **guest dlmalloc state**（`0x2C7ED8` 系・top 含む）。※ guest dlmalloc は host stub 化されているため（KI-20261127-15）保存対象は host stub 側状態＋guest 側要求終端の整合で要確定。
- **RNG 状態**: `g_newlibRandNext`（host static だが guest 可視・**明示的に保存対象へ移す**・§6 §3）。
- **alarm host deadline**（host clock 依存を除去し cycle 基準へ・§6 §2）。
- 演出イベントカウンタ（「発生した」記録・TEST_STRATEGY 状態ハッシュ対象）。
- ゲームが読むアニメーション状態・隠しカウンタ。

### 5.3 non-game state（保存しない）

レンダラ状態・テクスチャ/LUT・音声データ・コードセグメント（再コンパイル済み guest コード）・GS の描画出力（framebuffer 像素は presentation。ただし guest RAM 内 framebuffer は §5.2 参照）・UI ウィンドウ状態（BASIC_DESIGN §4.1「UIアニメーションやウィンドウ状態は rollback 対象に含めない」）。

### 5.4 直列化方式（候補・記録のみ）

- **単一 `GameState` 構造体（またはセクション化レコード）** へ全 simulation state を集約し、`save_game_state` で flat バッファ化（DeveloperGuide「単一 C 構造体」best practice・game/non-game 境界明確化）。
- **状態ハッシュ（毎フレーム）**: `ram`（32MB FNV-1a）＋`ctx`＋`sched`＋RNG＋IOP＋演出カウンタ。用途: desync 検出＋保存漏れ検出（save→restore→1 フレーム進行でハッシュが保存時点の期待値と異なる箇所を差分表示・TEST_STRATEGY §状態ハッシュ）。
- **速度要件**: 保存は 1 フレーム時間（60Hz ≈16.7ms）の 10% 未満（< ~1.67ms）。32MB RAM 全域コピー（`memcpy` ≈ 数ms）＋ハッシュは 10% を超過の可能性 → **増分/ページ単位ハッシュ・dirty page tracking・RAM 差分保存**の最適化が必要（§10 改善案・実測で確定）。

### 5.5 state hash カバーレッジ缺口（現行・未測定）

現行 `[r011:state-hash]`（RECOMPATIBILITY §6）が**含まない（未測定）**: IOP 状態・GS レジスタ・DMA キュー・host static（`g_newlibRandNext`・DLmalloc host 状態・alarm host deadline）・VU 状態。→ 保存機構設計時に**これらをハッシュ対象＋保存対象へ追加** necessity（保存漏れ早期検出のため）。ハッシュ対象と保存対象は一致させる。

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
- **浮動小数**: PS2 FPU/VU の丸めがホスト IEEE754 と一致する保証は**未検証**。不一致時は固定小数点化または FPU 再現が必要（Phase 02 で実測・不一致が広範囲なら方式 C 検討）。
- **修正は upstream へ PR**（fork 管理ではなく上流追随）し、使うコミット SHA を `docs/RECOMPATIBILITY.md` へ固定。

### 6.4 thread model（確定・RECOMPATIBILITY §4）

- guest 実行は GameThread 単一（`PS2Runtime` の gameThread が `EeScheduler::run()`）。GS 処理は別スレッド（GS backend は guest RDRAM 非参照）。`ps2xIOP`・オーディオ backend に `std::thread` なし。
- → **決定論性を壊すのはスレッド競合より host 時計**。診断用共有カウンタのみ atomic（`[r010:*]` watermark 系）。simulation step は単一スレッド決定論的に保ち、GS/presentation は別スレッドで simulation 非干与。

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

- rollback の影響（断裂）を緩和するため local 入りに delay を付与（GGPO frame delay 設定 or manual）。
- delay 長いと反応性低下・短いと rollback glitch が見えやすい（§3.3・DeveloperGuide の flash 例）。
- **パラメータは実測で調整**（NETWORK.md 未確定）。

### 7.4 予測（prediction）と rollback

- remote 入力未着フレームを GGPO が予測（guess）。予測誤りで rollback・再実行（§4.2）。
- **prediction limit 到達時**は `ggpo_synchronize_inputs` が非 OK を返す → **state を進めず停止報告**（TEST_STRATEGY R4: GGPO が停止を報告し、ゲームが guessed 入力で進行しない）。
- rollback 幅 ≈ transport frames − frame delay（目安）。60Hz・RTT 100ms ≈ 6 frames → frame delay 1-2 で rollback ~3-5 frames。実測で調整。

### 7.5 演出と入力の非依存性

- 演出（パーティクル/SE）は gameplay 非影響なら「発生した」状態だけ保持・誤予測時 presentation 層でキャンセル（TEST_STRATEGY R3・simulation 非干与）。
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

ロールバック試験（Phase 09・TEST_STRATEGY）: R1（ローカル 2 プロセス・RTT 0ms・予測誤り 0 → desync 0）／R2（意図的な入力遅延 +100/+200ms と予測誤り発生下で rollback 発生 → 最終状態一致）／R3（rollback 中の演出誤予測は presentation 層のみでキャンセル・simulation 非干与）／R4（予測上限到達時に GGPO が停止報告・guessed input で進行しない）。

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

- **保存対象の完全範囲**（IOP/DMA/VIF/GS 進行/VU1 パイプラインの保存要否）— 実測＋desync 検出で確定。**guest RAM だけで完全と仮定しない**（BASIC_DESIGN §4.3「状態保存の対象範囲は実測に基づき確定し、guest RAM だけで完全と仮定しない」）。
- **浮動小数丸め一致**（PS2 FPU/VU vs host IEEE754）— 未検証。
- **GGPO 現行コードの Windows/MSVC ビルド状態**。
- **入力遅延/予測上限/rollback 幅のパラメータ**実測。
- **原作入力仕様**（同時押し・優先順位・先行入力受付・方向保持・バッファ）— PCSX2 実測。
- **guest dlmalloc stub 化と状態保存の整合**。
- **state hash の save/load 整合**（ハッシュ対象＝保存対象）。
- **GGPO `advance_frame` callback の正確な呼出規約**（ggponet.h / Reference 節で確定・§3.1）。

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