# 既定 ON レバー棚卸し（2026-12-23 更新・nested `e69dd7d`）

コード実査（`scratch/vendor_unified`・nested `e69dd7d`・iop delta 既定 ON 適用済み・judge 進行中）に基づく既定 ON / 既定値レバーの一覧。効果実測と戻し手順の記録有無を明示する。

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
| `PS2X_EE_LAZY_FLUSH`（C1） | 2026-12-16 採用（`decisions/2026-12-16-c1-adoption-default-on.md`） | wall 0.95±0.16ms/F・決定論ゲート PASS | `PS2X_EE_LAZY_FLUSH=0`（legacy probe 挙動・`EeScheduler.cpp:100-112` で確定） | decision 2026-12-16・task 2026-12-15-perf-investigation |
| `PS2X_IOP_DELTA` | **既定 ON 採用（§6.174・nested `e69dd7d`・全ゲート PASS・朝の記録確定待ちのみ）** | `iopSubsystem` 53→37.5µs・remainder 117.0→83.0µs・saveDelta 210.5→96.0µs（§6.171）・env 未設定 save-breakdown で saveDelta 102/103µs・`iopSubsystem` 41/40µs 再確認（§6.174） | `PS2X_IOP_DELTA=0`（即時・bit 一致）／恒久戻しは `git revert e69dd7d` | `decisions/2026-12-23-iop-delta-default-on-provisional.md`・`reference/iop-delta-default-on-verdict-branch.md`・§6.171・§6.174 |

## 既定 OFF（presence・ON のみ有効・既定化しない）

| レバー | 用途 | 戻し |
|---|---|---|
| `PS2X_LOAD_CHAIN_FINAL_REMAINDER` / `PS2X_LOAD_CHAIN_IOP_FINAL` | chain 中間 delta の remainder/IOP RAM のみ適用 | 未設定で無効（既定） |
| `PS2X_PAGE_DIFF_BASE` | base-diff load（再測で load 悪化＋決定論崩壊・§6.155） | 既定 OFF 維持（`pagediff-default-on-decision-draft.md`） |
| `PS2X_IOP_CDVD_DELTA` | CDVD static スキップ | 既定 OFF・保留 |
| `PS2X_SCHED_DELTA` | scheduler 構造的コンテナゲート（投入準備完了・アンカー `e69dd7d` 再確認 PASS・profile `sched-delta-harness-114`／`-full-114` live） | 既定 OFF・未投入（投入条件: iop 既定 ON 判定＋stage 2 キュー判定） |
| `PS2X_LOAD_DELTA_PAGES` | load 部分上書き（診断 probe へ変更・`PS2X_LOAD_BASE_DIFF_PROBE`） | 既定 OFF・診断のみ |
| `PS2X_VU_DELTA` | vuInterpreter dirty ゲート（効果見込みなしで保留） | 未実装 |

## 既定値（数値）

| レバー | コード既定 | 備考 |
|---|---|---|
| `PS2X_GGPO_BASE_INTERVAL` | **60**（`ggpo_session.cpp:178-187`・clamp [1,240]・2026-12-20 12:01 JST ユーザー決定・`baseinterval_ab_2` 再検証） | 戻しは `PS2X_GGPO_BASE_INTERVAL=10`。`ggpo_session.cpp:100` の「default 10」コメントは stale（28daa0 judge 完了後のコメント訂正で解消） |
| `PS2X_ONLINE_NAV` | **OFF**（未設定・空文字 = nav driver thread なし・挙動不変・`ps2_runtime.cpp:4661`） | ON は `3500:75\|4500:75\|5500:75` 等の明示指定のみ |

## 切り分け結果（2026-12-23・コード実査で確定・変更不要）

- `PS2X_GGPO_BASE_INTERVAL`: 既定は 60 で正しい。齟齬は stale コメントのみ。コード変更は不要（コメント訂正は次回 nested commit と同梱）。
- `PS2X_EE_LAZY_FLUSH`: 既定 mask 31・`0` で legacy 挙動に戻る。変更不要。
- `PS2X_ONLINE_NAV`: 既定 OFF で正しい。変更不要。
- 残存の未記録: `PS2X_BASE_DELTA` の定量効果（saveFull 頻度換算）の単独実測記録（task 内に散在）。

## 既定化・性能主張の必須条件（2026-12-24）

既定化や性能主張の更新は、該当 evidence の
`tools/run/visual_gate_check.ps1` による `gate_result.json` が
PASS の場合に限る。メニュー・バトル中・最終フレーム＋
ロールバック前後のキャプチャが非黒で、ロールバックログと
manifest ハッシュが一致していること。詳細は
`docs/ai/rules/visual-gate-and-checkpoint-rule.md`。
