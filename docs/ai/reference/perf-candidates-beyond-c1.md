# C1 以外の性能改善候補 — 外部調査の評価記録（2026-12-16・task 登録済）

> **状態更新（2026-12-16・adoption 後）**: 着手判断済み（ユーザー決定）→ 不足分候補として **task `2026-12-16-perf-shortfall-candidates` 登録**（pre 計測3点 → 効果/リスク順に1つずつ: **full base 間隔延長先頭**・rollback 復元 chain 長＋load p95/p99 計測含め → remainder 差分化）。**IPU/GIF batching は C1 scope=all に内含済**（per-call 62ns 中 ipu 25-26ns＋gif 16-17ns ≈ 66% が adopted flip で既に遅延済み）→ **候補外**。**rolling base／non-temporal store は実測根拠なしで計画値不入り**（pre 計測の LLC/DTLB＋cache 汚染実測が前提・外部精査どおり楽観的見積り）。C1 採用状態: **既定ON**（decisions/2026-12-16-c1-adoption-default-on.md・wall 0.95±0.16ms/F・目標 ~1.3ms に対し不足 ~0.35ms・counter乖離 ~1.18ms/F は per-frame 計装で解明候補）。**remainder 差分化: ユーザー決定確定（2026-12-17）＝非既定化**（実測: net≈0（-0.001ms/F・range -0.005..+0.003・N=10）・常駐メモリ削減≈0（N=60 ON 2.28GB 対 OFF 2.25GB）・dirty flag が RAM 書き込み毎に立ち skip 発火希少 → 見積り前提（40-80% skip→0.28-0.55ms/F）不成立。env `PS2X_REMAINDER_DELTA` 既定 OFF 維持・コード削除なし・詳細 decisions/2026-12-17-remainder-delta-not-default.md）。

ユーザー提供の外部調査（C1 以外の性能改善手段）を記録＋評価したもの。**着手判断は C1 修正後の不足分を見てからユーザー判断**（自己判断で同時実装しない・2026-12-16 ユーザー指示）。数値はすべて**見積り**であり、実測裏取り before 採用判断。C1 切り分け（c1_scope_1_build・進行中）とは独立に積めるのが利点。

> **第5弾レビュー精査の反映（2026-12-16・外部レビュー・公開HEAD 0043e82 照合）**: 下表の見積りに付加条件明的化。VPU/IPU 名称は **IPU で確定**（advanceEeTimers が進めるのは IPU・VPU とは別物）→「VPU/GIF batching」候補は IPU/GIF batching として読むか、VPU 対象なら別候補として再評価が必要（0.40ms は裏付け不足）。非同期 rolling base は**平均削減でなく spike 平滑化**・single-core では負荷移動の可能性（0.18〜0.27ms は楽観的）。non-temporal store の 0.10〜0.25ms は **cache 汚染実測なしの計画値**。full base 延長は理論 ~0.255ms だが **rollback 復元 chain 長と load p95/p99 の計測必須**。save 分解は **exclusive time で計測**（RDRAM Full/Delta・Remainder・Metadata・Allocation・Synchronization・Hash・Restore を分離・既存数値の単純加算不可）。詳細は task ファイル第5弾セクション。

## 前提: 最大の不確実性＝save 約2.05ms の内訳分解が未計測

着手前計測（ユーザー推奨・3点）:
1. **save 3分解**: save コスト（約2.05ms 見積り）を copy / checksum / alloc 等へ分解。一部基盤は既存在（`ggpo_session.h` の "save-timing split (saveState copy vs checksum hash)" コメント・SAVE_PROFILE の saveFull/saveDelta/remainder 分解）。3分解へ精密化が必要。
2. **残余 step 約3.87ms のプロファイル**: save 以外の step コスト（約3.87ms 見積り）の内訳プロファイル。
3. **LLC/DTLB カウンタ**: キャッシュ/TLB ミスカウンタ（non-temporal store・GS 分離の判断材料）。新規計測要（ETW/perf or rdtsc ベース）。

注: 本 A/B（c1_gate_1・SAVE_PROFILE=1）で既計測の save 実測あり（saveDelta avg ~1068-1108us・saveFull avg ~4132-4321us・remainder 分解行あり）→ 外部調査の見積り（save 約2.05ms）と突合可能。見積りと実測の乖離は着手前計測で解消する。

## 候補（保守的下限の合算で約1.3ms/frame 圏内・見積り）

| 候補 | 削減見込み | 工数 | 決定論リスク | 評価（現行コードとの関係） |
|---|---|---|---|---|
| **full base 間隔延長 10→60** | 0.15〜0.22ms | S | 低〜中 | save-full 間隔の延長（full save 減・delta 増）。SAVE_PROFILE で saveFull n=1650 vs saveDelta n=14850（約1:9）→ 1:60 へ。即効だが delta 再構築コストの増減は実測要。 |
| **remainder 差分化**（**決定 2026-12-17: 非既定化**） | 0.30〜0.55ms→**実測 net≈0**（見積り前提不成立） | M | 中 | save-prof「remainder」節（delta 時 ~941us/save）の差分化。**実サイズ次第**（着手前計測1の save 分解が前提）。 |
| **VPU/GIF batching** | 保守的 0.40ms | M | **中** | **C1 の scope=ipugif 切り分けが直接の材料**（IPU/GIF 遅延が乖離するなら同リスク）。名称は**IPU で確定**（第5弾・advanceEeTimers＝IPU advance・VPU と別物）→ 0.40ms は裏付け不足・IPU/GIF batching として再評価するか VPU 対象なら別候補化。 |
| **non-temporal store** | 0.10〜0.25ms | S〜M | 低〜中 | save コピー（rdram 転写）のストリーミングストア（キャッシュ汚染回避）。write-once バッファで妥当性おおむね保てるが、LLC/DTLB カウンタ（前提3）で効果確認。 |
| **ホスト GS 描画スレッド分離** | 0.20〜0.50ms | M〜L | 中 | **要プロファイル**。注: 既存の GS worker あり（main.cpp:1234 "GS worker"）→ 完全な未分離ではなく更なるデカップリングか。GS タイミングの決定論リスク。 |
| **非同期ローリング base** | 0.18〜0.27ms＋スパイク消滅 | M | 中 | base save の非同期化＋スパイク（saveFull 瞬間のフレーム律速）消滅。非同期 save の整合性リスク。 |

## 組み合わせ推奨案（外部調査・見積り）

remainder差分化 0.30＋非同期base 0.18＋non-temporal 0.10＋GS分離 0.20＋VPU/GIF 0.40＋その他 0.10＝**約1.28ms**。
**Low-risk のみでは約0.88〜1.08ms で目標（~1.3ms）不足** → **VPU/GIF か remainder 上振れが必要**。
→ つまり目標到達には決定論リスク中（VPU/GIF・remainder・GS分離・非同期base）の少なくとも一つを含む組み合わせが必要。C1 切り分け結果（VPU/GIF の決定論リスク）が VPU/GIF batching の採用可否に直結。

## 不採用として記録済み（外部調査・再評価不要）

圧縮／チェックポイント間引き（損益分岐ロールバック率約14.5%で悪化）／非タイマー割り込み coalescing（約0.04ms のみ）／save 並列 memcpy／EE/IOP 並列実行／dirty 粒度変更／VirtualProtect 方式。
**PGO**: 現行 Release LTCG で LTO 相当が有効なため PGO 分のみ約0.10ms 見込み（主力候補ではない）。

## 着手判断の扱い（判断待ち・推奨付き）

- **状態: 着手判断待ち（ユーザー判断）**。自己判断で simultaneous 実装しない。
- **推奨 sequence**: (1) C1 修正のゲート結果＋性能A/B で「C1 が目標に近いか／不足分か」を確定。(2) 不足分が見えたら、本候補のうち**着手前計測3点（save 分解・step プロファイル・LLC/DTLB）を先**に実施（見積りの実測裏取り）。(3) 裏取り後、low-risk（full base 間隔・non-temporal）を先に積み、決定論リスク中（VPU/GIF・remainder・GS分離・非同期base）は C1 切り分け＋決定論ゲート thru 後に判断。(4) VPU/GIF batching は C1 の IPU/GIF 切り分け結果（scope=ipugif の乖離有無）を共有材料として使う。
- **理由**: 数値が見積りのため、着手前計測なしでは採用可否（特に remainder の実サイズ・save 分解・VPU/GIF の決定論リスク）が確定しない。C1 修正と独立に積めるが、決定論リスク中の候補は C1 切り分けの知見（state 透明性の要件）を共有する。
- **VPU/IPU の名称確認**: **解決済（第5弾）— advanceEeTimers が進めるのは IPU（VPU とは別物）**。「VPU/GIF batching」は IPU/GIF batching として扱うか、VPU 対象なら再評価（0.40ms 裏付け不足・C1 の scope=ipugif 切り分けが IPU/GIF 側的直接材料）。

## 関連

- `docs/ai/decisions/2026-12-16-c1-ee-timer-lazy-evaluation-probe.md`（C1 系統・ゲート結果・候補1 IPU/GIF batching の既往分析）
- `docs/ai/tasks/2026-12-16-c1-pursue-determinism-fix.md`（C1 追求 task・並行候補の起点）
- `docs/ai/tasks/2026-12-15-perf-investigation.md`（perf 調査の既往・deep breakdown）
- `docs/ai/reference/dist-packaging.md`（性能数値の判定 exe 出所）
