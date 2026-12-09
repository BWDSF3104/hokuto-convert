# delta save GGPO パス統合 + 60fps 検証（§14.1-A）

**Status**: 完了
**Date**: 2026-12-09
**Backlog**: P2 delta save 実装
**Next Action**: （完了・次アクションなし）ユーザー決定 (B): コンポーネント判定で完了（session 60fps は delta save + hash 遅延で達成可能・フレーム ≈ 4-7ms < 16.7ms）。§14.1-E base chain 統合（GGPO パスへの delta save 組み込み）はオンライン stage へ延期済み・作業記録は設計書 §14.5。後続 = オンライン stage（peer 接続・backlog P2）/ MC save coverage（KI-20261209-40・backlog P2）。

## 意図 / 背景

ユーザー指示（2026-12-09・実装開始承認）: ゴール2 実測で判明した問題1（full save 17.6ms で 60fps の実用保証に不十分）を解消するため、delta save（設計書 §14.1-A）の実装と検証を開始する。

- 前提: GGPO 統合 Phase 09（Stage 0-4・commit ec2ca88/e831ccc/a9dc84f/70a3170）+ ランチャー GGPO モード（commit 3526f65）完了済み。ゴール2 実測（synctest 150f）で full save 17.6ms >> 1.67ms 予算 = ボトルネックと特定し、delta save（§14.1-A・551-1,041µs・予算内）を 60fps 前提条件と記録済み（backlog P2）。
- 作業内容（ユーザー指示）: (1) delta save 実装（§14.1-A・dirty-page tracking・「Stage 0（C+D）と Stage 1（A）は完了済みのはずだが delta save 自体が未完了。設計書 §14 を確認し不足分を実装」）。(2) 検証: GGPO モード（synctest）で 60fps が出るか実測（save 時間・loop 平均・fps 換算）→ 判定。耐えなければボトルネック特定。
- 完了条件: delta save 実装 + 検証結果の記録 + 60fps 達成可否の判定 + 記録・コミット・push。各段階で記録・コミット・push、真の判断点か計画の終わりだけ停止。

## 調査結果 / 変更内容

### ギャップ分析（2026-12-09・設計書 §14.1 vs 現行コード grounding）

**完了済み（delta save プリミティブ・§14.4 実装記録 + コード実読で確認）**:

- **§14.1-A rdram dirty tracking**: `g_ps2RdramDirtyBitmap`（8KB static・1B/4KB ページ・8192 ページ）+ `ps2MarkRdramDirty(offset,size)`（ps2_memory.cpp 定義・ps2_memory.h extern）。marking 挿入点: `Ps2FastWrite8/16/32/64/128`・`serviceIpuDma`・`EeScheduler::writeGuestU32` + vsyncTick memcpy・`PS2IopHostAdapter::writeGuest/zeroGuest`・libc stub（memset/memcpy/memclr/memmove/strcpy 等・production バグ修正済み §14.4:765）・RPC rdram（rpcCopyToRdram/rpcZeroRdram + markSifStructDirty・task 2026-12-09-rpc-rdram-marking）。`PS2X_RDRAM_DIRTY=0` で無効化（A/B 計測用）。
- **delta save/load プリミティブ**: `PS2Runtime::saveStateDelta(out)`（ps2_runtime.cpp:5559-5586・rdram→dirty ページリスト + データ・**bitmap 消費（per-page clear）**・`saveStateRemainder` 共有）/ `loadStateDelta(in)`（:5588-5610・current rdram 上にページ適用（**caller contract: current rdram == delta の base**）+ `restoreStateExceptRdram` + re-baseline）/ `resetRdramDirtyTracking()`（:5612）/ `rdramDirtyPageCount()`（:5620）。
- **GameState delta フィールド**: `rdramDeltaEncoded`/`rdramDirtyPages`/`rdramDirtyData`（ps2_runtime.h:628-632・save OUTPUT・`PS2_GAME_STATE_FIELDS` X-macro 除外・coverage check 40-3=37）。
- **§14.1-C バッファプール**: `preallocateSaveBuffers()`（:5633・resize で pre-touch・cold ~7ms spike 解消）/ `acquireSaveBuffer()`（rotating depth 2）。
- **§14.1-D save/hash 分離**: `saveState` は pure copy（hash call なし・§14.4:728 コード検査確認）。`computeSaveStatePartsHash` は独立メソッド（診断間隔/on-demand・save 路径外）。per-save checksum は「将来の optional deferred hook として設計どおり分離維持」。
- **DELTA 検証 driver（runGapTest kind=DELTA・ps2_runtime.cpp:6276-6442）: PASS** — completeness（divergent_pages=0・live==recon）+ speed（**save のみ計測・hash 除外・プール経由**・delta_save avg 1041.83µs ≤ budget 1667µs・full_save avg ~2860µs 比較・last_dirty ~370KB/frame）。P2-b Stage 3 後も delta_avg 1041.83µs（budget 内）。

**不足分（GGPO パス統合・今回こそが「delta save 自体」の未完了分）**:

- `Ps2GgpoSession::onSaveGameState`（ggpo_session.cpp:344-373）は **full `saveState`**（`saveStateDelta` ではない）+ 同期 checksum（`ggpoSessionRdramHash64(state.rdram)` + synctestMode のみ `computeSaveStatePartsHash`）を使用。§14.4:727 「将来 GGPO `save_game_state` wrapper はここ acquiring（文書化済み・**GGPO 本体は未実装**）」= プリミティブは完成しているが GGPO 側への統合が未実施。
- `onLoadGameState`（:375-392）は full `loadState`。
- サイドテーブル `_sideTable[frame]`（map insert = **コールド確保 ~7ms**・プール未使用）。
- runner `main.cpp` GGPO ループ（:414-430）は `pumpNetwork(0)` + `advanceOneFrame`（add_local_input→synchronize_input→step→ggpo_advance_frame）。save は `ggpo_advance_frame` 内部（`Sync::IncrementFrame`→`SaveCurrentFrame`→`save_game_state`）で毎フレーム呼ばれる。

**統合の難所（§14.1-E base chain・設計書「大」・Stage 2「必要なら」）**:

1. **任意フレーム rollback の base チェーン**: `saveStateDelta` は bitmap を消費 → delta(N) = 「N-1 基準」の差分。GGPO rollback は任意フレームを load（synctest は `LoadFrame(_last_verified=N-1)`・session は `AdjustSimulation(seek_to)` ≤ MAX_PREDICTION_FRAMES=8）→ `loadStateDelta(K)` の contract（current rdram == base）を満たすには rdram(K) = base + delta チェーン復元が要る。rolling base（N フレーム毎 full save）+ チェーン管理 + リング eviction（free_buffer・10 フレーム）との整合が必要。§14.1-E「大: フォーマット＋base ローテーション＋GGPO バッファ統合・rollback 先フレームまでの base チェーン管理」。
2. **checksum**: delta 状態は `rdram` を空 clear（saveStateDelta:5566）→ `ggpoSessionRdramHash64(state.rdram)` は空ハッシュで壊れる。**live rdram ハッシュ（`m_memory.getRDRAM()`・~3ms）への変更が必須**。synctest は同期 checksum 必須（検証・§12.7:6 不一致で abort）→ §14.1-D「hash 遅延」は synctest と非両立（session モードは checksum optional §12.7:9 のみ遅延可）。
3. **プール統合**: サイドテーブルは per-frame 永続 → depth-2 ローテーションプールに直接置換不可。delta エントリ ~7.5MB（dirty ~1.5MB + remainder ~6-10MB・iopState 6-8MB 含む）× リング 10 = ~75MB。

### 検証前提の問題（synctest では 60fps が出ない）

**synctest は構造的に 60fps を出せない**（synctest.cpp:102-158 + main.cpp:406-409 + 実測 150f）:

- 毎フレーム **2 重実行**（prediction + verify・check_distance=1・`LoadFrame(N-1)` → 再シミュレート N）+ **同期 full checksum**（rdram hash ~3ms + parts hash ~6ms・synctestMode）。
- 実測分解（150f・loop 51.8ms/frame・total 7.77s）: save n=301 avg 17.6ms = **loop の 68%**（5.3s/7.77s）。save 17.6ms ≈ saveState コールド ~7ms（40%）+ rdram hash ~3ms（17%）+ parts hash ~6ms（34%）と概算（DELTA 全 save 2.86ms warm + §14.1 cold 7.1ms + §14.1-F「32MB FNV ≈30ms→SIMD ~1-3ms」grounding）。load n=150 avg 3.9ms + step n=300 avg 2.9ms = 残り。
- **delta save をしても**（saveState 7→1ms）synctest save ≈ 1+3+6 = 10ms → 2×save 20ms + 2×step 5.8ms + load 3.9ms ≈ loop 31.7ms → **fps_equiv ~31・60fps 不到着**。parts hash を下げても ~33 程度。synctest は検証モードであり 60fps 経路ではない。
- **60fps 標的経路 = session モード**（1×・checksum optional/deferred §14.1-D/§12.7:9）。session フレーム ≈ step 2.9 + delta save 1 +（hash 遅延なら 0・同期なら rdram hash 3）≈ **4-7ms < 16.7ms → 60fps 達成可能**（コンポーネント解析）。ただし **session solo は不可**（KI-20261209-41・rc=6 NOT_SYNCHRONIZED・GGPO P2P は peer 必須・CheckInitialSync は peer UDP イベントのみ）→ 実測はオンライン stage（remote player 接続 + signaling）後。
- 注: session 60fps（フレーム ≤16.7ms）は full save でも到達見込み（session フレーム ≈ 2.9 + 6-10 = 9-13ms < 16.7ms）だが、save がフレームの 40-60% を占め **10% rule（save ≤1.67ms）違反**。delta save は「save ≤1.67ms 予算（10% rule）」を満たすための修正であり、rollback burst + ネットワークジッタの余裕を確保する設計原則。

**結論**: synctest による 60fps 直接実測は不可（検証モードの 2 重実行 + 同期 checksum が本質）。「delta save で 60fps が持つか」は (i) session モードのコンポーネント解析（**達成可能と判定**・session フレーム ~4-7ms < 16.7ms）または (ii) オンライン stage（peer 接続）の実測でのみ回答可能。

### 判断点（ユーザー決定要・ここで一時停止）

ユーザーの計画は 2 つの前提に立つが、いずれも現状と異なる:

1. **「delta save 自体が未完了」** → 正確には: delta save プリミティブ（§14.1-A saveStateDelta/loadStateDelta + C プール + D hash 分離）は**完成 + 検証済み**（DELTA test PASS・1041µs ≤ 予算）。不足分は **GGPO パス統合**であり、それは **§14.1-E base chain（「大」・複雑・rollback 正しさのリスク高）**を要する。
2. **「synctest で 60fps を検証」** → synctest は 2 重実行 + 同期 full checksum の検証モードであり、**delta save を実装しても 60fps は出ない**（fps_equiv ~31 が上限）。60fps 標的は session モードだが solo 不可（KI-41・peer 必須 = オンライン stage）。

選択肢:

- **(A) §14.1-E base chain 統合を今実装**（session 60fps の前提条件-build）: 「大」・複雑・correctness リスク（rollback lossless・D3/D4 で検証済みだが delta 統合で再検証要）。検証 = synctest save 削減（17.6→~10ms）+ D3/D4（rollback 正しさ）+ DELTA 退行なし。**60fps 直接実測は不可**（session は peer 要・オンライン stage まで検証不能）。
- **(B) コンポーネント解析判定で本タスク完了・統合はオンライン stage へ延期**: 判定「session 60fps は delta save + hash 遅延で達成可能（session フレーム ~4-7ms < 16.7ms・10% rule も delta save で充足）」。大きなリスク実装は行わず、base chain 統合はオンライン stage（peer 接続・session 実測可能時点）で実施。
- **(C) 部分修正を今実施**: GGPO パスへプール（C・コールド spike 解消）+ hash 遅延（D・session のみ・checksum を critical path 外へ）を統合し、delta base chain は延期。synctest save は ~7ms（cold）→ ~3ms（warm full）へ改善だが **1.67ms 予算は未充足**（full saveState warm 2.86ms > 1.67ms）。

**推奨**: ユーザーのゴール本質は「60fps 判定」。コンポーネント解析で判定は既得出（session 60fps は delta save で達成可能）。base chain 統合（A）は session mode の前提だが **オンライン stage まで 60fps を検証不能**（peer 必須）→ 今 (A) を実施しても「実装 + synctest save 削減検証」までで「60fps 判定」は結論出不Changes。よって **(B)（コンポーネント判定提示 + 統合はオンライン stage へ）を推奨**。ただしユーザーの実装意図が明確であれば (A) も可（ただし検証限界 = synctest で 60fps 不出を承諾前提）。

### ユーザー決定: (B) 採用（2026-12-09・JST）

**決定**: 本タスクは **(B) コンポーネント判定で完了**とする。§14.1-E base chain 統合（GGPO パスへの delta save 組み込み）は **オンライン stage（session を peer 付きで実測できる時点）へ延期**。今は実装しない。

**理由（提示どおり受理）**:

1. **synctest では 60fps を直接検証できない** — 検証モードの 2 重実行 + 同期 full checksum が本質で、delta save 化でも fps_equiv ~31 が上限（「検証前提の問題」節）。
2. **§14.1-E base chain は「大」・高リスク** — 任意フレーム rollback の base チェーン復元（rolling base + リング eviction 整合）・checksum の live rdram ハッシュ化・プール統合。rollback 正しさのリスクが高く、60fps を直接検証できない環境では完了判定の裏付けにならない。
3. **session 実測はオンライン stage 後** — session solo 不可（KI-20261209-41・GGPO P2P は peer 必須・CheckInitialSync は peer UDP イベントのみ）。60fps の実測は peer 接続 + signaling 実装後でしかできない。

**60fps 判定（コンポーネント解析・本タスクの最終判定として提示）**:

- **session モード 60fps は delta save + hash 遅延で達成可能**: session フレーム ≈ step 2.9ms + delta save ~1.0ms（実測 avg 1036.52µs ≤ budget 1.67ms）+（hash 遅延なら 0・同期 rdram hash なら ~3ms）≈ **4-7ms < 16.7ms**。10% rule（save ≤1.67ms）も delta save で充足（full save 3.0ms は超過）。
- 直接実測はオンライン stage（peer 接続時）に実施 — 判定はコンポーネント解析ベース（step/delta save は実測値、合成は算術）。
- **延期分の記録**: §14.1-E base chain 統合の作業内容（onSaveGameState → saveStateDelta + rolling base + live rdram checksum／onLoadGameState → base チェーン復元／プール統合）と検証条件（synctest save 削減 + D3/D4 + DELTA 退行）は本タスクファイル「調査結果」§統合の難所 + 設計書 §14.5 に恒久記録済み。オンライン stage での実装時に参照する。

**完了処理**: 設計書 §14.5 に決定を記録／引き継ぎ文書更新／backlog の delta save 項目を「GGPO 統合（§14.1-E・オンライン stage 延期）」へ更新／task_manager end でクローズ。KI-20261209-40/41 は未解決のため archive しない。

## Verification

### 決定論再検証（2026-12-09・新規 run・`docs/ai/tmp/delta_determinism_reverify.ps1`・既存 runner exe・ps2_runtime.cpp は P2-b d902331 以降不変）

ユーザー補足（決定論検証追加）対応。**全 PASS**（ログ `scratch/delta_reverify_*.log`）:

| テスト | 結果 | 詳細 |
|---|---|---|
| **DELTA**（delta save 完全性 + speed） | **PASS** complete=1 | divergent_pages=0・live==recon=`0xd2954ef982bfb723`・dirty_pages=370（B=300→N=600・1,515,520 B）・delta_save avg=**1036.52µs** ≤ budget 1667µs（full_save avg 3004.98µs・last_dirty 536,576 B/frame） |
| **D1**（3×600  in-process 決定論） | **PASS** drift=0 | iterations=3 target_vblank=600 |
| **D3**（mid-run save→restore→re-run rollback） | **PASS** drift=0 | trials=3・600→660 |
| **D4**（100×100 save/load 往復） | **PASS** drift=0 | iterations=100 target_vblank=100 |
| **D2**（3-process 決定論） | **DETERMINISTIC** ×2 | d2_a vs d2_b + d2_b vs d2_c 両方 fields_first_diff={}・30 field 一致（parts_save* 含む） |

**解釈（delta save 決定論）**:
- **DELTA 完全性（live==recon・divergent=0・complete=1）= delta save marking 完全性の直接検証**。marking 漏れがあれば recon（delta 再構成）が live と不一致 → 決定論破壊。live==recon 一致は **全 rdram 書き込み path が marking 済み**ことを証明（§14.4:765 の libc stub/RPC/guest heap/syscall 層修正 + rpc-rdram-marking task で網羅）→ **delta save 復元 == full save 復元 → 決定論は壊れない**。
- D1/D3/D4 = 全体決定論/rollback ベースライン（full save/load）維持（drift=0）。D3 = rollback（mid-run save→restore→re-run）決定論。D2 = プロセス間決定論。
- **速度**: delta_save avg 1036.52µs ≤ 1.67ms 予算（10% rule 充足）。full_save 3004.98µs > 予算（delta save が予算内に収まる唯一の案）。

**「delta save 有効な D1/D2/D4」の範囲注記**: D1/D2/D3/D4 は **full save/load**（ベースライン決定論）を使用。delta save 固有条件論検証 = **DELTA 完全性テスト**（live==recon で marking 漏れなしを証明・marking 漏れ → 復元状態乖離 → 決定論破壊、というユーザー懸念への直接回答）。「delta save を使った rollback の D1/D2/D4」（GGPO rollback 経路を delta save に切り替えた再検証）= §14.1-E base chain 統合（判断点・未実装）が前提。DELTA テストは runtime レベルで delta save 機構自体（marking 完全性 + 速度）を検証済み。

### GGPO 統合 + 60fps 検証（判断点・ユーザー決定待ち）

「調査結果」§判断点参照 — GGPO 統合は §14.1-E base chain（「大」・複雑・rollback 正しさリスク）を要り、synctest では 60fps 不出（2 重実行 + 同期 checksum が本質・delta save 化でも fps_equiv ~31 上限）。60fps 標的は session モードだが solo 不可（KI-20261209-41・peer 必須）。よって 60fps 直接実測はオンライン stage 後。決定論検証（上表）は完了・全 PASS。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（`task_manager end` で実施）
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv` — **該当なし**（KI-20261209-40/41 は未解決のまま現役・オンライン stage で対応）
- [x] `backlog.md` の完了項目を削除 — delta save 項目は **完了ではない**（§14.1-E GGPO 統合が延期分として残る）ため削除せず「GGPO 統合（§14.1-E base chain・オンライン stage 延期・プリミティブ完成済み）」へ文言更新
