# 既定 ON レバー棚卸し（2026-12-23 更新）

コード実査（`scratch/vendor_unified`・nested `7d5f6b9`）に基づく既定 ON / 既定値レバーの一覧。効果実測と戻し手順の記録有無を明示する。

## 既定 ON（`=0` で戻し）

| レバー | 既定化日・根拠 | 効果実測 | 戻し手順 | 記録 |
|---|---|---|---|---|
| `PS2X_SEMANTIC_STATE` | 2026-12-18 既定化（semantic 新形式） | rollback test PASS・旧/新形式 state hash DETERMINISTIC | `PS2X_SEMANTIC_STATE=0`（旧形式） | `decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`・`reference/semantic-implementation-design.md` |
| `PS2X_BASE_DELTA` | 2026-12-20 21:00 JST ユーザー決定 | base 間 delta 化・full save 頻度低減（実測値は task §6.10x 系に記録） | `PS2X_BASE_DELTA=0` | `ggpo_session.cpp:155` コメント＋task ファイル |
| `PS2X_REMAINDER_DELTA` | 2026-12-20 21:00 JST ユーザー決定 | owned bitmap スキップ（delta エントリ限定） | `PS2X_REMAINDER_DELTA=0`（`PS2X_REMAINDER_F1=0` でも無効化） | `ps2_runtime.cpp:6891` コメント |
| `PS2X_REMAINDER_F1` | 2026-12-20 ユーザー決定 | remainder fast-path（ownedDirty 判定） | `PS2X_REMAINDER_F1=0` | `iop_memory.h:118` コメント |
| `PS2X_CODEREGION_DELTA` | 2026-12-20 21:00 JST ユーザー決定（judge 再検証条件付き） | codeRegions dirty 時のみキャプチャ | `PS2X_CODEREGION_DELTA=0` | `ps2_runtime.cpp:6997` コメント |
| `PS2X_SPU2_RAM_SAVE_SKIP` | 2026-12-20 ユーザー決定 | SPU2 RAM save 省略 | `PS2X_SPU2_RAM_SAVE_SKIP=0` | `iop_spu2.cpp:13` コメント |
| `PS2X_IOP_RAM_PAGE_DIFF` | 2026-12-20 ユーザー決定（暫定） | dirty 4KB ページのみコピー（battle window p99=46/512 ページ） | `PS2X_IOP_RAM_PAGE_DIFF=0` | `iop_memory.h:97`／`iop_memory.cpp:46` コメント |
| `PS2X_EE_LAZY_FLUSH`（C1） | 2026-12-16 採用（`decisions/2026-12-16-c1-adoption-default-on.md`） | wall 0.95±0.16ms/F・決定論ゲート PASS | `PS2X_EE_LAZY_FLUSH=0`（要再確認: 既定判定は `EeScheduler.cpp:104`） | decision 2026-12-16・task 2026-12-15-perf-investigation |
| `PS2X_IOP_DELTA` | **暫定 2026-12-23（朝の最終確認待ち）** | `iopSubsystem` 53→37.5µs・remainder 117.0→83.0µs・saveDelta 210.5→96.0µs（§6.171） | `PS2X_IOP_DELTA=0`（即時・bit 一致） | `decisions/2026-12-23-iop-delta-default-on-provisional.md`・§6.171 |

## 既定 OFF（presence・ON のみ有効・既定化しない）

| レバー | 用途 | 戻し |
|---|---|---|
| `PS2X_LOAD_CHAIN_FINAL_REMAINDER` / `PS2X_LOAD_CHAIN_IOP_FINAL` | chain 中間 delta の remainder/IOP RAM のみ適用 | 未設定で無効（既定） |
| `PS2X_PAGE_DIFF_BASE` | base-diff load（再測で load 悪化＋決定論崩壊・§6.155） | 既定 OFF 維持（`pagediff-default-on-decision-draft.md`） |
| `PS2X_IOP_CDVD_DELTA` | CDVD static スキップ | 既定 OFF・保留 |
| `PS2X_SCHED_DELTA` | scheduler 構造的コンテナゲート（未実装・設計済み） | 既定 OFF・未投入 |
| `PS2X_LOAD_DELTA_PAGES` | load 部分上書き（診断 probe へ変更・`PS2X_LOAD_BASE_DIFF_PROBE`） | 既定 OFF・診断のみ |
| `PS2X_VU_DELTA` | vuInterpreter dirty ゲート（効果見込みなしで保留） | 未実装 |

## 既定値（数値）

| レバー | コード既定 | 備考 |
|---|---|---|
| `PS2X_GGPO_BASE_INTERVAL` | **10**（`ggpo_session.cpp:100` コメント・clamp [1,240]） | launch 側で 60 を指定している記述（AGENTS.md 旧記載）との齟齬を確認要・朝報告へ |
| `PS2X_ONLINE_NAV` | 未設定時デフォルトあり（`main.cpp:842`／`ps2_runtime.cpp:4661`） | 既定値は要確認（本棚卸しでは未検証） |

## 未記録・要確認

- `PS2X_EE_LAZY_FLUSH` の既定判定式（`EeScheduler.cpp:104`）と `=0` での無効化可否。
- `PS2X_GGPO_BASE_INTERVAL` の実効値（コード既定 10 対 launch 指定 60 の齟齬）。
- `PS2X_ONLINE_NAV` の未設定時既定値。
- `PS2X_BASE_DELTA` の定量効果（saveFull 頻度換算）の単独実測記録（task 内に散在）。
