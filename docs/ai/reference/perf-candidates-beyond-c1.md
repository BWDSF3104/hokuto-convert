# C1 以外の性能改善候補 — 外部調査の評価記録（2026-12-16・task 登録済）

> **状態更新（2026-12-16・adoption 後）**: 着手判断済み（ユーザー決定）→ 不足分候補として **task `2026-12-16-perf-shortfall-candidates` 登録**（pre 計測3点 → 効果/リスク順に1つずつ: **full base 間隔延長先頭**・rollback 復元 chain 長＋load p95/p99 計測含め → remainder 差分化）。**IPU/GIF batching は C1 scope=all に内含済**（per-call 62ns 中 ipu 25-26ns＋gif 16-17ns ≈ 66% が adopted flip で既に遅延済み）→ **候補外**。**rolling base／non-temporal store は実測根拠なしで計画値不入り**（pre 計測の LLC/DTLB＋cache 汚染実測が前提・外部精査どおり楽観的見積り）。C1 採用状態: **既定ON**（decisions/2026-12-16-c1-adoption-default-on.md・wall 0.95±0.16ms/F・目標 ~1.3ms に対し不足 ~0.35ms・counter乖離 ~1.18ms/F は per-frame 計装で解明候補）。**remainder 差分化: ユーザー決定確定（2026-12-17）＝非既定化**（実測: net≈0（-0.001ms/F・range -0.005..+0.003・N=10）・常駐メモリ削減≈0（N=60 ON 2.28GB 対 OFF 2.25GB）・dirty flag が RAM 書き込み毎に立ち skip 発火希少 → 見積り前提（40-80% skip→0.28-0.55ms/F）不成立。env `PS2X_REMAINDER_DELTA` 既定 OFF 維持・コード削除なし・詳細 decisions/2026-12-17-remainder-delta-not-default.md）。**2026-12-17 実測更新**: 各候補の効果推定（数値と根拠）／採用確度（高・中・低と理由）／確度を上げるために必要な計測は §「候補の効果推定と採用確度（2026-12-17 現行実測更新）」を正とする。不足分 basis ~0.12ms/F（adopted C1 ~0.95＋#2a ~0.23＝~1.18 対目標 ~1.3・ユーザー計算）。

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
| **full base 間隔延長 10→60** | 0.15〜0.22ms | S | 低〜中 | save-full 間隔の延長（full save 減・delta 増）。SAVE_PROFILE で saveFull n=1650 vs saveDelta n=14850（約1:9）→ 1:60 へ。即効だが delta 再構築コストの増減は実測要。**2026-12-17 更新: 現行 exe 2サンプル平均 +0.080ms/F・shortfall 0.12 未達（BELOW）— load variance 大で単run net 信頼不可・stall 修正後再計測要 → §効果推定と採用確度** |
| **remainder 差分化**（**決定 2026-12-17: 非既定化**） | 0.30〜0.55ms→**実測 net≈0**（見積り前提不成立） | M | 中 | save-prof「remainder」節（delta 時 ~941us/save）の差分化。**実サイズ次第**（着手前計測1の save 分解が前提）。 |
| **VPU/GIF batching** | 保守的 0.40ms | M | **中** | **C1 の scope=ipugif 切り分けが直接の材料**（IPU/GIF 遅延が乖離するなら同リスク）。名称は**IPU で確定**（第5弾・advanceEeTimers＝IPU advance・VPU と別物）→ 0.40ms は裏付け不足・IPU/GIF batching として再評価するか VPU 対象なら別候補化。**2026-12-17: scope=ipugif 切り分け完了 — 決定論中立確定（cross-run 16496/16496 完全一致）・wall 観察 -0.59ms/F は noise 帯 0.68ms/F 内（性能分未確定）。IPU/GIF 遅延は C1 scope=all に内含済・既定ON adoption 済 → §効果推定と採用確度** |
| **non-temporal store** | 0.10〜0.25ms | S〜M | 低〜中 | save コピー（rdram 転写）のストリーミングストア（キャッシュ汚染回避）。write-once バッファで妥当性おおむね保てるが、LLC/DTLB カウンタ（前提3）で効果確認。 |
| **ホスト GS 描画スレッド分離** | 0.20〜0.50ms | M〜L | 中 | **要プロファイル**。注: 既存の GS worker あり（main.cpp:1234 "GS worker"）→ 完全な未分離ではなく更なるデカップリングか。GS タイミングの決定論リスク。 |
| **非同期ローリング base** | 0.18〜0.27ms＋スパイク消滅 | M | 中 | base save の非同期化＋スパイク（saveFull 瞬間のフレーム律速）消滅。非同期 save の整合性リスク。 |

## 候補の効果推定と採用確度（2026-12-17 現行実測更新）

> **basis**: 上表の数値は外部調査の見積りのまま（歴史記録）。本節が現行実測に基づく更新値。出典は主として `tasks/2026-12-16-perf-shortfall-candidates.md`（カウンタ実測・rmd 系列・trade-off 静的解析）／`tasks/2026-12-16-c1-pursue-determinism-fix.md`（C1 scope 切り分け・wall 分散是正）／`reference/ac-style-perf-candidates-investigation.md`（候補1-4 設計）／`tasks/2026-12-17-stall-vulnerability-investigation.md`（stall 対策）。**不足分 basis**: adopted C1 steady wall ~0.95ms/F（A/B 3+3 交互・t≈6 有意）＋#2a ~0.23ms/F＝~1.18 対目標 ~1.3 → **shortfall ~0.12ms/F**（ユーザー計算・task file 記録）。**各候補の既定化はユーザー判断のまま**（自己判断しない・本節は確度の記録であり判断ではない）。

### remainder 差分化 — 候補から外し（決定 2026-12-17: 非既定化）

- **効果推定**: 実測 net ≈ 0（**-0.001ms/F**・range -0.005..+0.003・N=10・same-session 順序入替対照 B(AFTER) vs A(BEFORE)・1 sample）。常駐メモリ削減 ≈ 0（N=60 ON 2.28GB 対 OFF 2.25GB・ring ~0.13-0.26GB は理論値のみ）。見積り前提（40-80% skip → 0.28-0.55ms/F）**不成立**: dirty flag が RAM 書き込み毎に設定され（write8/16/32）skip 発火希少。
- **採用確度**: **対象外**（決定済: 非既定化）。env `PS2X_REMAINDER_DELTA` 既定 OFF 維持・コード削除なし。
- **確度を上げるために必要な計測**: 対象外のため不要。再検討条件: skip が発火する区間（changed_frames=0 かつ mutable）で実測削減が出れば。
- 出典: `decisions/2026-12-17-remainder-delta-not-default.md`／task file「delta-alone 補完＋load variance 反復結果」「stall 原因切り分け Task 2-3」。

### 候補#1 full base 間隔延長（N=10→60）— 既定化保留・stall 修正後再計測

- **効果推定（現行実測）**: 現行 exe（vendor dc20313）カウンタ実測: **#1 単独（N=60 OFF）2サンプル平均 +0.080ms/F**（range +0.058..+0.102・sample1 +0.102／sample2 n60_off_r2 +0.058）→ **shortfall 0.12 未達（BELOW・margin -0.040）**。旧 exe（23884a6 -era）の 0.161-0.211 COVERS は **superseded**（round2 exe＋load variance）。**load variance 劇的**: 同一 N=60 OFF 構成で loadN 190 vs 57・loadTot 215.2 vs 84.7 us/F → **単run net 信頼不可**。N=30 単独 +0.064（1 sample・BELOW・peakWS 1.778GB≈N=10 で +0.47GB 回避）。combined（N=60 ON）+0.200（**1 sample のみ**・COVERS だが noise 可能性大 — r2/r3 の ON arm は全 timeout）。save 側削減 basis: full base 保存回数 **1687→275（実測カウント）**×per-save コスト。メモリ **+0.47GB/instance**（N=60 ring128・peakWS ~2.25GB 対 N=10 ~1.78GB）。
- **採用確度**: **低**（shortfall 解消策として）。理由: 現行 exe 2サンプル平均が shortfall 未満・load variance で単run net 信頼不可・combined は 1 sample のみ。**ただし安全性は高**: 決定論ゲート通過済（軌道集合 {A,B} 不変・load 失敗ゼロ・entry gate MATCH・.114 flip 再現性 PASS）＋ env 不在時 bit-identical（構造的安全網）→ 既定化自体は安全側で、benefit が未確定。
- **確度を上げるために必要な計測**: 現行 exe での再計測 — clean N=60 run を 2 サンプル以上確保し正味 ≥0.12 を一貫確認（load variance 対策にサンプル増）。前提は **stall 対策の実装**（stall は N 非依存のため再計測は stall 脆弱性自身に block される・N=60 固有ではない）。
- 出典: task file「候補#1 カウンタ実測判定」「delta-alone 補完＋load variance 反復結果」「追加検証結果」「trade-off 静的解析 3a/3b」。

### spu2.ram 省略 probe（ac-style 候補1）— **採用・既定 ON（2026-12-20 ユーザー決定・task 2026-12-19-native-first-audit-replan §6.3/§6.5・A/B PASS 決定論ゲート 3/3・step+save 12.062→11.441ms・切り戻し `PS2X_SPU2_RAM_SAVE_SKIP=0`）**

- **効果推定**: save copy ~2MB/save 削減 → **~0.2ms/save**（memcpy ~10GB/s 試算・iopSubsystem 0.63-0.69ms/save 中の一部）。per-frame 換算は save 頻度依存（~1 save/step → ~0.2ms/F 規模・数値上 shortfall 0.12 を超えるが **確定しない・probe 実測要**）。メモリ: **~128MB/instance 削減余地**（ring 64 slot × spu2.ram 2MB 保持 basis）— ただしこれは **ring slot から spu2.ram を除去する（GameState 構造変更・大）場合の上限**で、save のみ省略では ring memory は削減しない。
- **採用確度**: **低**。理由: 正味 ms/frame 未計測（見積りのみ）・音声 resync 設計未実装（fade-out/in 推奨・未実装）・未確定残: SPU2 IRQ 影響は **コード追跡で解決済＝影響なし**（checkIrq は core/voice 状態依存・spu2.ram 内容非依存・`iop_spu2.cpp:497-509`・2026-12-17 補足調査）だが、残るは **逆DMA 読戻し**（spu2.ram→iop.ram 逆経路・`iop_spu2.cpp:636-662`）・libsd ゲストドライバの spu2.ram 内容読取→EE 書戻し経路（極低可能性）・正確な音声 artifact＋fade の知覚要否（聴取確認要）→ **probe 必須**。
- **確度を上げるために必要な計測**: probe 実装（SPU2 IRQ trace＋iop.ram 域別使用＋CD streaming 有無）→ A/B 決定論ゲート（spu2.ram 保存 ON/OFF cross-run 全点一致＋rdram checksum 不変）＋音声 artifact 聴取確認＋save 側正味 ms/F カウンタ実測。
- 出典: `reference/ac-style-perf-candidates-investigation.md` 候補1／decision-brief 項目7／task file「既定化判断への含意＋推奨」。

### ipugif 遅延単独（C1 scope=ipugif 切り分け）— 性能分未確定・決定論中立確定

- **効果推定**: wall 観察 **-13s ≈ -0.59ms/F**（ipugif 245s 対 OFF 258s・旧 exe 基準）— ただし **wall noise 帯内**: 同一 exe 同一 env で OFF-a 268s vs OFF-b 253s＝Δ15s ≈ **0.68ms/F** の noise → **性能分未確定**（noise range 内に格下げ・第5弾指摘が実測で実証）。**決定論中立は確定**: scope=ipugif cross-run **16496/16496 完全一致**＋gate hash 0x15adf9999b186a51 同一（乖離原因は timer 遅延単独・IPU/GIF は exonerate）。
- **採用確度**: **独立候補としては対象外**（IPU/GIF 遅延は C1 scope=all に内含済・**既定ON adoption 済**: mask=31・steady 0.95±0.16ms/F・t≈6 有意）。ipugif 単独は scope 切り分け計測であり、別途積み増し可能な候補ではない。
- **確度を上げるために必要な計測**: ipugif 単独を独立評価する場合のみ: exclusive CPU time 計測＋反復 run＋p50/p95/p99（単run wall A/B は noise 帯 0.68ms/F を超えないため不可信）。
- 出典: `tasks/2026-12-16-c1-pursue-determinism-fix.md`「切り分け結果」「wall 分散是正」「IPU/GIF 遅延の性能分」。

### 逆delta化（ac-style 候補4）— 保留（メモ留保）

- **効果推定**: save 側 delta 化（dirty page のみ・base 間隔依存せず毎 frame small）— **改善未証明**: write barrier hook cost（全 rdram 書込の old page 退避判断）＋メモリ増（old page 保持）＋chain 構造変更（base 基準→write 基準・候補#1 と干渉）。経路網羅性未確認（全書込が writeGuest/writeGuestU32/memcpy 経由か・直接 pointer write 漏れなしの検証なし）。
- **採用確度**: **低**。理由: 改善未証明（hook cost 未計測）・経路網羅性未確認・候補#1 の chain 構造と干渉。
- **確度を上げるために必要な計測**: rdram 書込経路の網羅性監査＋write barrier hook cost 計測＋side-table 構造変更影響評価。
- **2026-12-17 訂正注記**: ac-style 候補4 の「候補#1 実測済 COVERS 確実」basis（net 0.161-0.211）は現行 exe 再評価（2サンプル +0.080 BELOW）で superseded — `reference/ac-style-perf-candidates-investigation.md` 候補4 訂正注記参照。
- 出典: ac-style 候補4／perf-shortfall task file。

### 増分 hash（dirty ページのみ・ac-style 候補2）— 保留（周期 checksum の拡張留保）

- **効果推定**: **検出候補**であり高速化候補ではない（コスト追加）。毎 frame desync 検出: ~183 page/frame × ~0.4us/page ≈ 73us/frame＋合成で **~0.1-0.2ms/frame order**（見積り）→ 周期 checksum N=10 の **10 倍頻度**で検出・コストは N=10＋xxHash64 amortized ~0.1-0.3ms/F と同 order。検出遅延: 毎 frame（対 N=10 最大 ~167ms）。
- **採用確度**: **低**。理由: dirty marking path 完全性未確認（KI-42 battle-window 同根源リスク）・hash 配列 rollback 整合設計の complexity（64KB/slot＋snapshot or 再計算）・周期 N=10 の検出遅延 ~167ms は GGPO 予測上限 8＋margin で伝播限定に十分 → 当面は周期 N=10 優先。
- **確度を上げるために必要な計測**: dirty marking path 完全性監査＋hash unit の決定論性（同一 state→同一 hash）／rollback 復元整合検証＋人工 desync 注入での検出率 A/B。
- 出典: ac-style 候補2／`decisions/2026-12-16-periodic-checksum-n10-design.md`。

### single mode dirty tracking OFF（PS2X_RDRAM_DIRTY=0）— 保留（single 最適化は主線でなく）

- **効果推定**: single（GGPO save/rollback 無し）は dirty bitmap 消費なし＝**pure overhead**；OFF にしても online 対戦速度には直接効かない（online は delta-save が dirty tracking を使用）。**効果幅度未計測**（single _mode 固有の計測なし・backlog 記録上は「主候補でなく後回し」）。
- **採用確度**: **低**。理由: 機構は確定（single で bitmap 消費なし）だが幅度未計測・single モード最適化は現行主線ではない（優先度低下・ユーザー決定 2026-12-15）。
- **確度を上げるために必要な計測**: single mode A/B（PS2X_RDRAM_DIRTY=0 対既定）の step/save timing 計測。
- 出典: backlog 保留・延期項目 (4)。

### stall 対策（E/D2/F/A3）— 崩壊防止であり steady fps 高速化ではない

- **位置づけ**: stall 対策 E（計装）／D2（fail-fast）／F（イベント行 buffering）／A3（lag throttle）は **崩壊防止（wall budget 保護・明示失敗信号・oscillation 抑制）** であり、steady fps 高速化候補とは **区別** する。pre-existing stall（持続的 pacing oscillation が wall budget を枯渇→900s timeout kill）は全 online 構成に影響するが、steady fps の改善策ではない。
- **状態**: Phase 1（E overhead A/B・clean 2+2・**実行中**・2026-12-17 .104）／Phase 3（H4 W vs R 判定・**D2 OFF 必須**）／Phase 4（A3 A/B・oscillation median fps≥40 判定）は **結果待ち** → F/A3 の採用判定は Phase 3/4 結果依存。
- 出典: `tasks/2026-12-17-stall-vulnerability-investigation.md`／decision-brief 項目1。

## 組み合わせ推奨案（外部調査・見積り）

remainder差分化 0.30＋非同期base 0.18＋non-temporal 0.10＋GS分離 0.20＋VPU/GIF 0.40＋その他 0.10＝**約1.28ms**。
> **2026-12-17 注記**: 本組み合わせは外部調査の見積りのまま。remainder 差分化は実測 net≈0・**候補から外し（非既定化確定）**、非同期base／non-temporal は実測根拠なしの計画値 → 現行実測は §「候補の効果推定と採用確度（2026-12-17 現行実測更新）」を正とする。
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
