# native-first 監査＋再計画＋step 削減第1実装（ユーザー決定 2026-12-19 17:50/17:51・実装優先）

**Status**: 進行中（IOP gate コア実装完了: nested repo 4627461（3ファイル・43insertions・push禁止ローカル）＋ main repo mirror 同期（runner_sources/vendor_runtime・行数一致検証済・OFF既定=bit-identical）。compile check／heavy build／決定論ゲート／実測は未実施）
**Date**: 2026-12-19
**Next Action**: 検証チェーン（notification駆動・blocking wait禁止）: (1) compile check 高速事前チェック（dev incremental ninja_main_dev_noltcg.ps1 -Mode build・link不要）→ 合格後 (2) .114 judge build（release LTCG・host gate・~40分・background_build.ps1 start）→ (3) 決定論ゲート state_checksum_compare（固定窓16496・ON run 自身の決定論 seat1vsseat2 mismatch=0＋battle前（boot/charselect）無影响確認・ONvsOFF一致は期待しない（battle窓のIOP skipが意図された挙動変更））→ (4) 実測（step iopFlush 0.369ms削減・RPC traffic probe（battle RPC audio中心仮説検証）・バースト算定反映＝load 5.517ms(n=1)の扱い＋per-PC step caveat明記）。IOP gate完了後、順序どおり第2 guest ホットパス sizing（time-based per-PC・goal到達必須レバー・XL）→ 第3 GS frontend/resim省略へ。既定化判断のみユーザーへ戻す。

## 意図 / 背景

ユーザー決定（2026-12-19 17:50・監査＋再計画／17:51 追記・実装優先）: native-first（2026-12-17 承認・semantic state 抽出/構造体化主軸・ゲストコード改変可・env ゲート＋決定論ゲート＋ソース管理条件）で進んだのは **semantic save/load まで**で、**step は再コンパイル guest＋EE タイマ・DMA・GS・IOP の機械再現＝エミュレータ基準のまま**。候補B/C・DMA profiling は内部微調整で削減 µs〜0.1ms 級で頭打ち。目標「ロールバック実行してもカクつかない速度」（正典: `decisions/2026-12-19-perf-goal-rollback-stutter-free.md`）には **step 33〜54% 削減**（depth2 step≤4.41ms／depth3 ≤3.01ms・現行 6.548ms）が必要。

**指示（17:51 追記・優先）**: 監査・再計画で止めず **ネイティブ改修の実装が優先**（もともとそういう計画＝`reference/approach-native-rethink-design.md` §14 step4「step 削減実装・probe big物から env ゲート＋決定論ゲート＋ソース管理条件で 1 つずつ」）。監査は **第1実装対象選定に必要な範囲に絞り**、選んだ対象を **env ゲート付きで実装**し **決定論ゲート（固定窓16496）＋実測** まで進める。**既定化判断だけユーザーへ戻す**。**エミュレータ基準の微調整は主線にしない**。

## 調査結果 / 変更内容

### 1. 棚卸し＋分類（native-first 主線 vs エミュレータ基準微調整）

**現行の計画・候補・判断待ちを分類**（正典: `approach-native-rethink-design.md` §11/§12/§14・本 task・backlog・tsv・decisions）:

#### A. native-first 主線（強みを活用・実装対象）

| 項目 | 状態 | 効果（根拠） |
|---|---|---|
| step 再プロファイル probe（§7 Ph0・§14 step1） | **完了 2026-12-17** | step 6.485＝dispatch 5.095(79%)＋transfer+GS 0.709(11%)＋iopFlush 0.369(5.6%)＋idle 0.230＋RPC 0.019（dispatch task 一次分解） |
| semantic state 抽出・構造体化・save/load 置換（§3・§14 step2-3） | **完了（既定 新形式・`PS2X_SEMANTIC_STATE` 既定新形式・回帰 ON/OFF state hash DETERMINISTIC）** | save/load 側（step には効かない・load 5.517ms n=1 は別計測） |
| **step 削減実装（§14 step4・本 task の主戦場）** | **次工程（これが未消化の主線）** | 目標 step ≤3.67ms（depth3）→ ≤1.58ms（depth7） |
| gate 移行（§6・semantic hash 主軸化） | 未（semantic save/load 後） | checksum 診断 2413us→semantic hash ~us-ms |
| ソース管理整備＋可読性改善（§9/§10・§14 step5） | 一部済（棚卸し） | enabler（直接速度化なし） |
| 周期 checksum・乖離機構(i)・ホールパンチ＋外部接続（§14 step6） | 判断待ち（別系統） | native-first 土台後 |

#### B. エミュレータ基準の微調整（**主候補から外し・保留**・上限実証済 §8）

| 項目 | 状態 | 保留理由 |
|---|---|---|
| 候補B `PS2X_DISPATCH_FAST_MECH`（branch_pre 機構分） | **クローズ（非既定・2026-12-19 17:26）** | 実測削減≈0<<上限0.897ms・mechPre ON/OFF 差なし |
| 候補① DMA bookkeeping 削減 | **クローズ（追わない・2026-12-19 17:41）** | 除去可能 host 側 ~µs・大半 guest 観測可能/必須 |
| 候補②③ gif/vif host 効率 | **クローズ（同上）** | host 効率見込み小・ペイロード削減 high risk |
| save 直列化微調整（delta・圧縮・並列 memcpy・周波数・coalescing） | **保留（二次）** | 上限実証済: 最良組合せ ~0.4ms/F でも step+save≈6.65ms ≫ depth3 4.17ms（§8） |
| f-1（owned transition flag） | **reject（2026-12-19・本 workload 無効）** | owned static で両 arm 同 skip・save 効果 OFF 間ばらつき包含 |
| remainder delta 既定化 | **クローズ（非既定・2026-12-17）** | same-session net≈0・無益 |
| 候補#1／N=30 既定化 | 判断待ち（保留） | +0.080 BELOW shortfall・現行 exe 再評価不均一 |
| DMA profiling（submit/process/gif/vif 分解） | **完了・クローズ** | breakdown 実測済（submit 1.73ms・gif 0.789/vif 0.255） |

**分類結論**: 微調整側（B）は **主候補から外し保留**（§8「エミュレータ基準の save 微調整は目標に届かない」上限実証済・本監査で再確認）。**主線は A の「step 削減実装（§14 step4）」** — probe big物（dispatch/transfer+GS/iopFlush）からの env ゲート実装。

### 2. native-first 候補評価（期待削減＝step 比%と ms・根拠／決定論リスク／実装規模）

**照合前提値（20261219-174819・task 2026-12-18-dispatch「GGPO なし/あり 照合」節）**: step 6.548ms（**2seat 同一 PC・2 instance 競合値・実対戦 per-PC でない**・境界クリーン sync 混入なし）／save 1.155ms（saveBlend≈saveState・checksum 除外）／**load 5.517ms（n=1・depth-6・バースト律速級）**／step 内訳 dispatch 5.095(79%)・transfer+GS 0.709(11%)・iopFlush 0.369(5.6%)・RPC 0.019。

| 候補（ユーザー指示 最低4件） | 期待削減（step 比%と ms・根拠） | 決定論リスク | 実装規模 | 採用確度 |
|---|---|---|---|---|
| **(1) ロールバック再実行中の描画・GS 転送・音声省略（表示は最終 frame のみ）** | **resim frame あたり transfer+GS 0.709ms＋音声（未計測）＋描画（GS raster は async＝step 外）→ resim 削減 ~0.7-1.0ms/frame・ steady step に非効力（resim のみ）**。根拠: DMA gif 0.789/vif 0.255（transfer+GS 0.709 と整合）・描画は GS thread（async・step 外）。**depth2 バーストで ~1.4-2.0ms 削減のみ** | **高** — GS 転送省略は GS VRAM/FIFO 乖離（rdram gate は rdram のみ捕捉・GS VRAM 乖離は未捕捉）＋**EE が GIF FIFO 空きを待って stall する経路**（submitGifPacket・design「GS in-flight packet」未検証乖離 risk） | M（resim 経路 ggpo_session.cpp:1533＋runtime resim モード flag＋GS 処理ゲート） | **低〜中**（GS FIFO/EE stall 検証必須・rdram gate では GS 乖離検出不能） |
| **(2) IOP・EE タイマ等の機械再現をゲームが実際に使う範囲への置換** | EE タイマ＝**C1 済（0.95ms・adopted・遅延評価）**。IOP gate: **iopFlush 0.369ms（step 5.6%・post-C1・runEeCycles）＋save iopState 削減（remainder 680us 大部・static 化）**。根拠: 照合前提値 iopFlush 0.369・design §4.3.1（pre-C1 0.45-1.8ms は seat2 rollback 多め・post-C1 0.369）。**対戦 RPC が audio 中心の仮説**（pad は host 注入済 stub・MC 窓外） | **中〜高** — RPC が EE 状態へ影響する経路（iop.ram 経由・ac-style 候補1「iop.ram 省略不可」）を取りこぼすと乖離。**rdram gate は捕捉するが EE ハンギング（RPC 応待）は別 risk**・battle 窓検出 plumbing 要 | M（flushIopCycles EeScheduler.cpp:1982-2002 の runEeCycles ゲート＋RPC traffic 計装＋窓判定） | **中〜低**（RPC traffic probe 次第・design §4.3.1「probe 要」） |
| **(3) guest ホットパスの可読化とゲームロジックとしての書き直し** | **dispatch 5.095ms（step 79%）が唯一の 33-54% 到達レバー**。hot 小ユーティリティ分散（上位3≈27.7%: 0x2920a0 13.1%/0x292d10 8.0%/0x293d10 6.6%・call-count ベース）。**time-based（step 時間支配）プロファイル未実施**→ 関数毎削減 unknown。根拠: dispatch task 一次分解＋§4.3.4 | **中** — behavior-identical 証明必須（checksum gate）＋**per-instruction ctx->pc store（P5・dispatch/interrupt/rollback 要）の等価性**（native 置換でも ctx->pc 更新を再現 must） | **関数毎 S〜L・全体として XL（主戦場）** | **低**（§11「profile 要・1 関数毎のコスト高」・time-based sizing 未実施） |
| **(4) semantic state を活かした再実行自体の省略・短縮の可否** | **再実行省略は原理的に不可**（予測が誤った frame は実入力で再実行が必須・semantic state は入力適用を省略できない）。**短縮は (1)（resim 高速化）に帰着**。**semantic state 完備で native game logic を semantic 状態上直接 fast-forward** は可能だがそれは (3) の終了点（long-term vision・未到達） | 高（semantic 完備性未証明・漏れ検出器 §3.3 移行期） | XL（research・(3) と合流） | **低**（調査・short-term 実装不可） |

### 3. depth2/depth3 予算内到達算出（照合前提値使用・候補組み合わせ）

**バースト予算 16.67ms（60fps 名目・16667µs）。** 2 通りで算出（load 包含/除外・モデル明記）:

**(a) 確立モデル (D+1)×(step+save) ≤16.67（load 除外・approach-native-rethink:17）**:
- depth2: 3×(step+save)≤16.67 → step+save≤5.556 → **step≤4.40ms（現行 6.548・-33% 必要）**。
- depth3: 4×(step+save)≤16.67 → step+save≤4.167 → **step≤3.01ms（-54% 必要）**。

**(b) ユーザー定義バースト load＋D×resim＋新規 frame（load 5.517ms n=1 包含・各 frame step+save 近似）**:
- depth2: 5.517＋3×(step+save)≤16.67 → step+save≤3.72 → **step≤2.56ms（-61%）**。
- depth3: 5.517＋4×(step+save)≤16.67 → step+save≤2.79 → **step≤1.63ms（-75%）**。
- **※ load 5.517ms は n=1（depth-6 chain）で不確か** — depth1-2 の load は短 possible・more samples 要（follow-up）。load 包含では depth2 ですら -61% が要る。

**候補組み合わせの到達性（照合前提値・期待削減は上表・推測包含）**:

| 組み合わせ | 削減（step・根拠） | step+save | depth2 到達? | depth3 到達? |
|---|---|---|---|---|
| 現行（OFF arm） | — | 7.703 | ✗（3×7.703=23.1>16.67） | ✗ |
| (2) IOP gate のみ | -0.369（5.6%・iopFlush） | ~7.33 | ✗（22.0） | ✗ |
| (2)+(1) IOP gate＋resim 転送省略 | step -0.369・resim -0.709（burst のみ） | steady ~7.33・resim ~6.6 | ✗（load 含 5.517+2×6.6+7.33=26.1>16.67・load 除外でも 3×7.33=22.0>16.67） | ✗ |
| (2)+(1)+GS frontend 分離（transfer+GS 0.709 全部分・推測） | step -0.369-0.5≈-0.87 | ~6.83 | ✗（load 除外 3×6.83=20.5>16.67・-19% 不足） | ✗ |
| **(3) guest ホットパス（dispatch 79%・time-based sizing 要）** | **unknown・-33〜54% 到達には dispatch の実質削減が必須** | step≤4.40/3.01 必要 | **？（-33% 達成で✓・sizing 未実施）** | **？（-54%・遠い・確度低）** |

**算出結論（正直に）**: **(1)(2)(4) の subsystem 候補の組み合わせでは depth2/depth3 予算内に到達しない**（IOP gate 5.6%＋GS frontend 11%＋resim 省略は burst のみ・合計 stept+save ~6.8ms で depth2 には -19% 不足・load 包含では more 不足）。**depth2/3 到達には (3) guest ホットパス（dispatch 79%・唯一の 33-54% レバー）の実質削減が必須** — ただし **time-based sizing 未実施・behavior-identical 証明（ctx->pc 等価）困難・関数毎 XL で採用確度低**（§11）。load（5.517ms n=1）は depth1-2 バーストの律速級で **more samples＋load 削減（semantic state は save/load 側で済むが load 5.5ms は残る）が別課題**。

→ **goal（depth2/3 カクつかない）は step guest ホットパス削減（(3)・主戦場・XL・low確度）がないと到達不可。subsystem 候補（(1)(2)）は stepping stone（5.6-16%）にすぎない。**

### 4. 第1実装対象の選定（監査の目的・ユーザー 17:51「選んだ対象は env ゲート付きで実装」）

**選定基準**: (i) native-first 主線（§14 step4「probe big物から 1 つずつ」）／(ii) env ゲート＋決定論ゲートで検証可能／(iii) 実装規模が現実的（単発で完結）／(iv) 微調整でなく本物のネイティブ改変。

**選定: 候補(2) IOP gate（機械再現→ゲーム使用範囲への置換・§4.3.1「最有力候補」・§12 移行順序 step5・§14 step4 の big物 iopFlush）を第1実装対象とする。**

**理由（根拠）**:
1. **design doc の最有力候補＋確定計画の次フェーズ**（§4.3.1「最有力候補」・§12「5. IOP gate 実装（Phase 3）」・semantic 完了後の次工程）。
2. **完全なサブシステム置換（native-first の強み＝機械再現→ゲーム使用範囲）** — 微調整ではなく構造変更（§8 候補選定基準「ネイティブ移植の強みを使うか」満たす）。
3. **C1 前例（遅延評価/gate 機構・0.95ms・adopted）と同じ機構クラス** — 成功実績（§4.1「同種の遅延/gate 機構が step 側に他にあるか」が観点2の課題・IOP が次の同種候補）。
4. **決定論ゲートで検証可能** — rdram checksum（固定窓16496）が乖離を捕捉（RPC が EE 状態へ影響すれば FAIL＝仮説誤りを実測で判定・revert 可）。
5. **効果は stepping stone だが本物**（step iopFlush 0.369ms＋save iopState 削減） — **depth2/3 単独到達はしない（算出§3 正直結論）ことを明記の上で、主線（guest ホットパス (3)）への足場として最初の一歩**。
6. **候補(1) resim 省略は GS FIFO/EE stall＋GS VRAM 乖離が rdram gate 未捕捉 risk 大・候補(3) は XL/low確度で第1対象として非現実的・候補(4) は research** — いずれも第1実装として (2) が最も完結し検証可能。

**ただし正直な留保（報告＋task に明記）**: IOP gate は **step 5.6%＋save 削減の stepping stone**（depth2/3 到達には §3 の通り guest ホットパス (3) 主戦場が必須）。**RPC traffic probe（battle 窓の RPC 頻度/方向/内容・audio 以外あるか）が safe 実装の前提**（design §4.3.1「probe 要」）— **実装は env ゲート skeleton＋RPC traffic 計装（観測）を同一 change で行い、決定論ゲートで仮説を検証**する方針（probe 単独 run を挟まず実装＋ゲートで検証・ユーザー「実装優先」にfit）。

**再計画の順序（提示）**:
1. **第1: IOP gate（候補2・本 task で実装着地）** — env ゲート `PS2X_IOP_GATE`（既定 OFF）＋RPC traffic 計装（観測）＋runEeCycles ゲート → 決定論ゲート（固定窓16496）＋実測（step iopFlush 削減＋RPC 内訳）。**仮説（battle RPC audio 中心）検証が主目的・削減は stepping stone**。
2. **第2: guest ホットパス sizing（候補3・主戦場）** — time-based per-PC プロファイル（どの guest 関数が step 時間を支配か・未実施）→ hot 関数の native 置換を 1 つずつ（behavior-identical 証明＝checksum gate）。**depth2/3 到達の必須レバー（XL・low確度・関数毎）**。
3. **第3: GS frontend／resim 省略（候補1・burst 補強）** — transfer+GS 0.709 の分離/遅延＋resim 転送省略（GS FIFO/EE stall 検証必須・GS VRAM 乖離は rdram gate 外なので別途観測）。
4. **load 削減（別課題）**: load 5.517ms（n=1）の more samples＋semantic state での load 削減検討（save/load 側は済むが load 5.5ms 残る・depth1-2 バースト律速級）。
5. **gate 移行（§6）→ cleanup（§14 step5-6）**: semantic gate 主軸化・周期 checksum・可読性・ソース管理。

**実装着手は承認済（ユーザー 17:51）— 以下で IOP gate を env ゲート実装する。既定化判断のみユーザーへ戻す。**

### 5. 実装状況＋計画（本ターン＝監査/算出/選定/再計画・実装記録は §6）

**本ターンの成果物（docs）**: 棚卸し＋分類（§1）／候補評価 4 件（§2）／depth2/3 算出（§3・正直結論: **subsystem 候補の組み合わせでは到達不可・guest ホットパス (3) が必須**）／第1実装対象選定＝**IOP gate（§4・根拠 6 件＋正直留保付き）**／再計画順序（§4・5 段階）。**コード変更なし（監査＋算出＋選定のみ）・決定論ゲート/実測は未実施**。

**戦略的発見（§3 算出・報告必須）**: **goal（depth2/3 カクつかない）は step guest ホットパス削減（dispatch 79%・唯一の -33〜54% レバー・XL・time-based sizing 未実施・behavior-identical 証明困難・low 確度）がないと到達不可**。選定した IOP gate（5.6%）は **stepping stone**（depth2/3 単独到達しない）。subsystem 候補（IOP gate＋GS frontend＋resim 省略・合計 ~16%）でも depth2 に -19% 不足。**load 5.517ms（n=1）は depth1-2 バースト律速級（more samples 要）**。→ **goal 到達には guest ホットパス主戦場（XL）が本質的に必要** — これは §3 算出の正直な結果であり、第1実装（IOP gate）が stepping stone である根拠。

**IOP gate 実装計画（第1実装対象・次工程・複雑性実確認済）**:
- **env ゲート**: `PS2X_IOP_GATE`（既定 OFF・cached bool・OFF=bit-identical）。
- **ゲーティング点**: `EeScheduler::flushIopCycles`（EeScheduler.cpp:1982-2002・`advanceIopEeCycles`→`runEeCycles` IOP コード実行 skip）。
- **複雑性（実コード確認済・実装規模を押し上げる）**: (i) **セッション/窓判定 plumbing 要** — `inBattle` は main.cpp online loop の **ローカル bool**（:1523 宣言・:2554 真・:3058 偽）で EeScheduler/flushIopCycles から参照不能 → **runtime flag（`setIopGateActive`）を main.cpp online loop から配線** or sceneEnum（rdram[0x30bfc1]・ps2_runtime.cpp:2061）ベース判定。boot/charselect は IOP 必須（load/audio）のため **always-on ゲートは boot 破壊** → セッション/窓 aware 必須。(ii) **RPC 検証** — battle RPC が audio 中心の仮説未検証（design §4.3.1「probe 要」）→ RPC traffic 計装（頻度/方向/rpc_number/handled/fallback・既存 SifRpcDebug 基盤 RPC.cpp:24-120 流用 or 追加カウンタ）＋handleIopRpc fallback（既存・unhandled→copy/zero）で応答。(iii) **IOP-EE タイミング** — m_iopPendingEeCycles 蓄積（:1975）と runEeCycles skip の整合（IOP 遅延/キャッチアップ意味論）。
- **検証**: 決定論ゲート `state_checksum_compare.py`（固定窓16496・seat1vsseat2＋ONvsOFF・mismatch=0）＋RPC traffic 内訳実測＋step iopFlush 削減実測（[save-prof] iopFlush・post-gate A/B）。**仮説（battle RPC audio 中心）の検証が主目的・削減は stepping stone（5.6%）と明記**。
- **build/run**: runner/vendor ソース変更（nested repo・env ゲート・source 管理条件: 改変 record/rollForward）→ compile check（高速事前チェック）→ .114 judge build（host gate・notification 駆動 ~40分）→ 決定論ゲート run → 実測。**notification 駆動（blocking wait 禁止）・複数ターン跨ぎ**。
- **順序（§4 再計画どおり）**: 第1 IOP gate（本計画）→ 第2 guest ホットパス sizing（time-based per-PC・goal 到達必須レバー）→ 第3 GS frontend/resim 省略 → load 削減（別課題）→ gate 移行/cleanup。

**正直な留保（報告）**: 第1実装対象 IOP gate は **step 5.6%＋save 削減の stepping stone**（§3 算出の通り depth2/3 単独到達しない・goal 到達には guest ホットパス XL 主戦場が必須）。選定理由は design doc 最有力候補＋Phase3＋完全サブシステム置換＋決定論ゲート検証可能＋C1 同機構クラス（§4 理由 6 件）。**実装は複雑（セッション/窓 plumbing＋RPC 検証＋タイミング整合）・build/run notification 駆動で複数年.turn 跨ぎ**。

### 6. IOP gate 実装記録（ソース管理条件: 理由／差分／決定論影響／rollForward／env ゲート）

**実装状態（2026-12-19）**: コア実装完了（nested repo `scratch/vendor_unified/PS2Recomp` commit **4627461**・3 ファイル・43 insertions・**nested は push 禁止＝ローカル**）＋ main repo mirror 同期済（`runner_sources/vendor_runtime`・push 対象）。**compile check・heavy build・決定論ゲート・実測は未実施（次工程・notification 駆動）**。

**理由**: design §4.3.1 最有力候補／§12 Phase3／C1 と同機構クラス（env ゲート付き subsystem ゲート）／完全サブシステム置換／決定論ゲート検証可能（§4 理由 6 件）。削減期待＝step iopFlush 0.369ms（5.6%）＋save iopState 削減＝**stepping stone**（§3 算出の通り goal depth2/3 単独到達しない）。

**差分（3 ファイル・nested 4627461）**:
- `ps2xRuntime/include/runtime/ee_scheduler.h`: public setter/getter `setIopGateFreeze(bool)`／`iopGateFreeze()`（~489-490）＋ private `std::atomic<bool> m_iopGateFreeze{false}`（~662）。
- `ps2xRuntime/src/lib/Kernel/EeScheduler.cpp` `flushIopCycles()`（~1995）: pending==0 チェック後に freeze 判定 **`if (m_iopGateFreeze.load(relaxed)) { m_iopPendingEeCycles = 0u; return; }`** — `advanceIopEeCycles`→`runEeCycles` を skip＋**pending を discard**（skip 後の catch-up spike を回避・IOP-EE タイミング整合は §5(iii) の discard 方針で充足）。
- `ps2xRuntime/src/main.cpp`: online loop `inBattle = true` 直後（~2554-2562）**`if (std::getenv("PS2X_IOP_GATE") != nullptr) runtime.eeScheduler().setIopGateFreeze(true);`**＋`[online] IOP gate FREEZE at battle entry frame=` ログ／`inBattle = false` 直後（~3071-3073）**freeze 解除＋`IOP gate unfreeze at battle end` ログ** — セッション/窓判定 plumbing（§5(i)）は **inBattle（battle 窓）連動 freeze** で充足（boot/charselect は freeze 外＝IOP 実行維持・boot 破壊回避）。

**env ゲート**: `PS2X_IOP_GATE`（**presence=ON**・既定 OFF）。**OFF（既定）＝bit-identical**（`m_iopGateFreeze` false→従来経路・getenv 不在で freeze 未設定）。RPC は既存 `handleIopRpc` fallback（unhandled→copy/zero）が応答担う（新規 RPC コードなし・§5(ii) の RPC traffic probe は仮説検証 run で別途計装）。

**決定論影響**: battle 窓中のみ IOP コード実行を skip → ゲスト IOP 状態（IOP RAM・IOP 寄存器）は OFF と乖離する（**これが意図した挙動変更**）。boot/charselect（battle 前）は freeze 外で無影響。決定論ゲートは (a) ON run 自身の決定論（seat1vsseat2・固定窓16496・mismatch=0）＋ (b) battle 前の無影响を確認する対象（§5 検証計画参照）。**ONvsOFF 一致は期待しない**（挙動変更が機能）。

**rollForward／切り戻し**: 切り戻し＝`PS2X_IOP_GATE` 未設定（既定 OFF）＝bit-identical 従来経路（コードは env ゲートで tree 残留・削除不要）。rollForward 記録＝nested commit 4627461＋main repo mirror 同期 commit（両方）。

**ソース管理（両系統）**: nested repo（build/edit ツリー・push 禁止）commit 4627461＝ローカル patch 追跡。**main repo mirror 同期**: `runner_sources/vendor_runtime/ps2xRuntime/{include/runtime/ee_scheduler.h(+13), src/lib/Kernel/EeScheduler.cpp(+35), src/main.cpp(+411)}` — main.cpp の +411 は **mirror が stale だった既存分（54c3a98 状態までの先行変更）のキャッチアップ＋My 変更**（行数一致 3392==3392 検証済・My 変更は main.cpp 2555/3071・ee_scheduler.h 489/662・EeScheduler.cpp 1995 に存在確認済）。duplex 保持（nested＝編集元・mirror＝main repo push 対象）両同期。

**次工程（notification 駆動・blocking wait 禁止）**: compile check（高速事前チェック・dev incremental `ninja_main_dev_noltcg.ps1 -Mode build`）→ 合格後 .114 judge build（release LTCG・host gate・~40分）→ 決定論ゲート run（ON vs OFF・固定窓16496）→ 実測（step iopFlush 削減・RPC traffic probe・バースト算定反映＝load 5.517ms n=1 の扱い＋per-PC step caveat 明記）。

## Verification

**監査/算出/選定/再計画（docs）＋ IOP gate コア実装（nested 4627461・mirror 同期済）・検証は未実施**:
- ドキュメント整合チェック: `python tools/analysis/agents_pointer_check.py` → 結果は commit 時記録（完了条件）。
- 算出の根拠: 照合前提値（task 2026-12-18-dispatch「GGPO なし/あり 照合」節・step 6.548/save 1.155/load 5.517 n=1）＋ step 内訳（dispatch task 一次分解・dispatch 5.095/transfer+GS 0.709/iopFlush 0.369）＋ design §4.3/§5/§8/§11（候補評価・上限実証）。
- IOP gate コア実装: nested repo commit 4627461（3 ファイル・43 insertions・§6 差分記録）＋ main repo mirror 同期（行数一致・My 変更存在検証済・§6 ソース管理）。**OFF（既定）＝bit-identical**。
- **未実施（次工程・notification 駆動）**: compile check（高速事前チェック）→ heavy build → 決定論ゲート（固定窓16496・ON 決定論＋battle 前無影响・§6）→ 実測（iopFlush 削減・RPC traffic probe・バースト算定反映）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
