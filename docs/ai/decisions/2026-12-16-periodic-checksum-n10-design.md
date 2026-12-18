# 周期 checksum 照合 N=10 設計（高速hash・実装は性能改善検証後）

**Date**: 2026-12-16 **Status**: 設計のみ（実装は性能改善検証後・A1 周期checksum A/B）。裁定: 方針採用済み（ユーザー 2026-12-16）＝周期checksum照合 N=10＋高速hash併用。

## 目的

online 2seat の desync（seat 間 state 乖離）を、per-frame ObsChecksum（~3ms/frame 汚染・決定論 timing 判定に不向き）ではなく、低コストの周期照合で検出する。N=10（10 フレームごと）。

## 高速 hash 選定

- 現行 entry-gate / state-checksum は FNV-1a-64 を全 rdram（32MB）に適用。FNV-1a は byte シリアルで ~GB/s 未満、32MB で ms オーダー。
- **選定: xxHash64（または同等の multiply-xor 非同期 hash）**。32MB で ~10-30GB/s、32MB ハッシュ ~1-3ms→毎フレームではなく N=10 なら amortized ~0.1-0.3ms/frame。
- 代替（依存追加を避けたい場合）: 既存の multiply-xor rolling hash（`h = (h ^ word) * K` を word 単位）を rdram word 列に適用。依存ゼロ・~GB/s。
- ハッシュ対象: guest rdram 全体（scene/match 状態を含む）。IOP/GS レジスタは従来どおり未計測（state hash と同じ scope）。

## 照合プロトコル

1. 各 seat は N=10 フレームごとに rdram の高速 hash を計算し、`[checksum:N] frame=<f> hash=0x<hex>` を err log へ出す（per-frame ではない・N=10 のみ）。
2. 照合はオフライン（両 seat log の `[checksum:N]` 行を frame で突合）または GGPO event 経由の任意チャネルで Cross-seat 比較。初期実装はオフライン突合でよく、決定論ゲート（rate 1.0・drift 0）の補助証拠とする。
3. entry-gate（battle entry 時 MATCH）は維持し、N=10 は battle 区間の追加監視。

## desync 検出時の挙動

- 乖離検出（両 seat hash 不一致）は **log＋flag のみ**。自動 rollback はしない（rollback は入力乖離用・state 乖離は desync として記録・cause 切り分け）。
- 検出時はその frame の前後の `[ggpo:peer-stats]`・`code=1005 frames_ahead`・rollback 回数を併記し、乖離の発生源（rollback artifact vs real gap）を切り分ける。

## 平均コスト見込み

- xxHash64 32MB ≈ 1-3ms、N=10 なら amortized ≈ 0.1-0.3ms/frame。ObsChecksum（~3ms/frame）の 1/10〜1/30。
- 性能A/B の「probe ON/OFF」計測には影響させない（N=10 checksum は本番 OFF 既定・診断時のみ ON）。

## 実装ゲート

- 実装は性能改善検証（C1・P1a）後。今夜のスケジュールを圧迫する場合は実装せず、本設計を判断待ちとして報告する（ユーザー指示 2026-12-16）。

## 実装設計具体化（2026-12-19・展望段階・コード実装なし・判断待ち）

**位置づけ**: KI-20261217-50（stall Phase 1 e_off a5: seat2 サイレント乖離 session frame 7109 以降・run は CLEAN 完走・検出は entry-gate one-shot のみ）の**検出ギャップを埋める**毎 N フレーム照合。stall Phase 3 再開の前提（post-hoc 乖離チェック）にも直結。

1. **hash 対象範囲**: guest rdram 全体（32MB・scene/match 状態を含む）・現行 state hash と同一 scope。IOP/GS レジスタは従来どおり未計測。xxHash64（依存追加回避なら既存 multiply-xor rolling hash・word 単位）。
2. **照合タイミング**: battle 窓（scene enum=2 trusted）中・**N=10 フレームごと**に `[checksum:N] frame=<f> hash=0x<hex>` を err log へ（per-frame ではない）。entry-gate（battle entry MATCH）は維持し N=10 は追加監視。照合はオフライン突合（両 seat log を frame で突合）＝初期実装。検出遅延最大 10 frame（~167ms）は GGPO 予測上限（GGPO_MAX_PREDICTION_FRAMES=8）＋margin で伝播限定に十分。
3. **desync 検出時挙動**: 乖離（両 seat hash 不一致）は **log＋flag のみ・自動 rollback しない**（rollback は入力乖離用・state 乖離は desync として記録）。検出 frame の前後 `[ggpo:peer-stats]`・`code=1005 frames_ahead`・rollback 回数を併記し乖離発生源（rollback artifact vs real gap）を切り分け。
4. **性能影響推定**: xxHash64 32MB ~1-3ms → N=10 amortized **~0.1-0.3ms/frame**（ObsChecksum ~3ms/frame の 1/10〜1/30）。**本番 OFF 既定・診断時のみ ON**＝性能 A/B（probe ON/OFF）を汚染しない。
5. **決定論ゲート**: N=10 checksum は observation-only。ON/OFF cross-run の state-checksum 完全一致（nonimpedance・state_checksum_compare）で計装非汚染を証明。決定論判定（rate 1.0・drift 0）の補助証拠とし、判定 timing は汚染しない。
6. **env ゲート**: `PS2X_PERIODIC_CHECKSUM_N`（既定 **0=OFF**・>0 で間隔 N フレーム）。global 規約どおり新挙動は既定 OFF・hot path に per-frame overhead を持ち込まない（N=10 のみ計算・分岐は起動時確定）。

**推奨（判断事項・未実施）**: 実装は性能改善検証後＋ユーザー判断。理由: 検出ギャップ（KI-50）は実在するが、N=10 checksum は診断用であり本番性能経路には入れない（OFF 既定）。stall Phase 3 再開時は post-hoc 乖離チェックとして N=10 を組み込んで実行可能（task 2 参照）。

## 実物照合による準備深化（2026-12-19・設計のみ・実装/既定化なし）

**hash 実物の確定（xxHash 依存は不要）**: 実物には設計の「高速 hash」と同系の multiply-xor word hash が既存取在する。
- `ggpoSessionRdramHash64`（`ggpo_session.cpp:51-56`・word-based 4-lane FNV-1a-64・32MB で ~3ms・per-frame state-checksum で使用中）。
- `semantic_state::fullRdramHash`（`semantic_state.cpp:112-147`・同一 family・semantic capture の fullCrc に使用）。
- byte-wise FNV（`r011Fnv1a`・EeScheduler.cpp）は ~45ms/32MB で per-frame 使用不可＝設計の「FNV byte serial は ms オーダー」記述は word 4-lane 版で解消済みと整合。
- **裁定**: N=10 実装時は **新規依存（xxHash）を追加せず既存 `ggpoSessionRdramHash64` を再利用**（決定・実装ではない）。hash 対象 scope = guest rdram 全体 32MB（現行 state hash と同一・実物で確認）＝設計 §14 のままと整合。IOP/GS レジスタ未計測も従来どおり。

**コスト推定の訂正**: 既存 word 4-lane 実測 family cost ~3ms/32MB → N=10 amortized = **~0.3ms/frame**（設計記載 0.1-0.3ms/frame の上限側。xxHash 換算 1-3ms 仮定は word 4-lane 実物で上書き）。ObsChecksum per-frame（~3ms/frame）の 1/10。

**挿入点とゲート/切り戻しの具体化（実物パターン準拠）**:
- 挿入点: `ggpo_session.cpp` の per-frame state-checksum 発生 site（`:1161-1169`・buffered line pattern・KI-46 flush 機構再利用）。N=10 は battle 窓（scene enum=2 trusted）中のみ計算し `[checksum:N] frame=<f> hash=0x<hex>` を buffered line として追加（per-frame cerr 書き込まない・KI-46 教訓）。
- env ゲート: `PS2X_PERIODIC_CHECKSUM_N`（既定 0=OFF）。**値は session ctor で 1 回だけ getenv してキャッシュ**（`semantic_state.h:26` の「per-frame hot path で getenv しない」パターン準拠・`_semanticMode` と同じ形）。`ggpoStallDiagInterval()` の per-call getenv パターンは採用しない（hot path 再読み込み）。
- N=0（既定）では計算・line ともに存在せず、コードパスは現行と同一＝**切り戻しは env 0 で即復元**（コード分岐なし・hot path overhead なし）。
- 決定論ゲート: observation-only のため ON/OFF cross-run の state-checksum 完全一致（`state_checksum_compare.py`・16496 フレーム）で nonimpedance を証明してから判定材料にする。

**コスト実測手順（確定・実装承認後）**:
1. **.104 probe run**: charselect VS 2P asset（`scratch/runs/vs2p/asset_charselect_vs2p_p2.bin`）で `PS2X_PERIODIC_CHECKSUM_N=10` ON vs OFF（他 env 同一・clean run・sample ≥2）。step/dispatch/save ms/frame の delta を比較（期待: ON で +~0.3ms/frame 未満）。
2. **hash 単価の実測**: 現行 per-frame state-checksum ON run の step 汚染（~3ms/frame 既知）を基準として hash 単価を検証（N=10 amortized と整合するか）。
3. **nonimpedance**: ON/OFF cross-run state-checksum 一致（gate 16496 フレーム）＋semantic fidelity/leakConj 従来基準。
4. 判定: amortized コストが 0.3ms/frame 未満かつ nonimpedance PASS → 診断用として採用判断材料。超える場合のみ N を上げる（N=30 等）を再検討。

**推奨（判断事項・未実施）**: 実装は性能改善検証後＋ユーザー判断（従来どおり）。準備深化により実装規模は **S〜M**（既存 hash 再利用＋ctor キャッシュ＋buffered line 追加・新規 hash 実装なし）に縮小＝実装承認時のリスクは低下。