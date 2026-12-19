# dispatch 最適化調査（性能主線・online step 支配項 5.095ms/F の削減）

**Status**: 進行中（GGPO なし/あり 速度差照合完了・ユーザー指摘 2026-12-19 17:48/17:49・解析＋既存データ・新規 run なし: step 境界クリーン（_runtime.step()のみ・sync 待ち混入なし・save/checksum/load 境界外）・293fps は全体平均（menu/boot 500+/s 膨張）でバトル 121-200fps=5-8.3ms・online step 6.548（153fps）は single battle 範囲内→バトルで3倍差なし・2seat同一PC=2instance競合（online step は 2-instance 値・実対戦 per-PC でない）・load=5.517ms（n=1 depth-6）バースト律速級確定→旧「load未計測」はseat1 n=0誤読・訂正済・バースト算定(load除外)はdepth1ですら超過(20.9>16.67)→perf-goal decision 訂正節反映・dirty tracking common-mode・checksum artifact/step外/除外済・exe差交絡。前提訂正(デモ=バトル)perf-investigation注記済。照合限界: single mode step metric なし/synctest二重実行/session peer必須→clean 1-instance GGPO step 計測基盤不在）
**Date**: 2026-12-18
**Next Action**: ユーザー判断待ち(follow-up・実装なし): (i) single_speed_run.ps1 -ExePath judge2 run（~3分・1-instance whole-frame fps on judge2・exe差解消・無入力デモ前提訂正でバトル扱い）／(ii) load 分布 more samples（rollback 増 run・INPUT_LOG 計装済コード変不要・n=1→分布）／(iii) 1-instance GGPO step 計測（基盤変更要=実装・別途判断）。バースト算定再評価は per-PC step/load 確定後（現行算定は 2seat同一PC conservative 上限試算のみ有効・実対戦に過大・load過少）。残判断待ち: percentile別run案（推奨案A）／per-PC branch_pre span分解（候補B追及・未着手）。GS/DMA削減=クローズ済。

## 意図 / 背景

ユーザー決定 2026-12-18（decision `2026-12-18-probe-verdict-dispatch-mainline`）に従い、性能 probe の支配項である **dispatch（5.095 ms/F・step 6.485 の 79%）** の内訳を分解し、削減候補を効果推定・リスク・決定論影響とともに提示する。オンライン時パフォーマンスが最優先（シングルにしか効果のない案は主候補にせず保留候補へ）。調査・測定・検証は自律進行、実装の既定化・方針・優先順位の変更はユーザー判断。候補実装は env ゲート既定 OFF＋決定論ゲート＋ソース管理条件、heavy build は明示指示。

probe の実測（task 2026-12-17-post-c1-step-prof-probe・seat 平均 ms/frame）: step 6.485／dispatch 5.095／idle 0.230／transfer+GS 0.709／iopFlush 0.369／RPC 0.019。phase 合計 6.422 は実測 step と残差 −0.063 で整合（分解完備）。

## 調査結果 / 変更内容

### 一次分解（2026-12-18・周波数ベース・read-only）

**dispatch の構造**: perf_phase dispatch（`EeScheduler.cpp:1645-1703`・1/61 サンプリング）は EeScheduler executor の guest 関数ディスパッチ（`function(rdram, ctx, runtime)` 呼出）を計測。whole-run cumulative（battle reset 無し）→ whole-run frames（22000）で除算。seat1: dispatch 総額 ≈107.4s ÷ 22000 = 4.88 ms/F、seat2 5.31、平均 5.095。scheduler invocations ≈98/frame・invocation あたり ≈49.7 us。

**guest ブランチ事件**: `dispatchGuestBranch`（`ps2_runtime.cpp:1926`・全 guest ブランチの chokepoint・gDispatchCalls＋per-block histogram）は battle 窓 141.5M 回 ≈8550 event/frame。scheduler invocation（2.16M）に対して invocation あたり ≈87 guest ブランチ。

**hot 対象（disp_top＝gDispatchCalls ベース・battle 窓シェア・seat1）**: semantic-state-mapping Step 3 の静的解析と整合。
- 0x2920a0＝sub_002920A0 **13.1%** — 順序付け／選択ユーティリティ（float 主比較＋int 副比較→−1/0/1・per-frame 並べ替え／優先選択・推測）
- 0x292d10＝sub_00292D10 **8.0%** — バンプポインタ／スタック push ユーティリティ（16byte slot 積・小関数・推測）
- 0x293d10＝sub_00293D10 **6.6%** — float 座標→14bit 固定小数点変換（clamp 0..16383・位置系状態の有力候補・推測）
- 0x25bc20＝sub_0025BC20 **2.9%** — 単一 global getter stub（`jr $ra`＋delay slot lw）
- 0x297c60＝sub_00297C60 **2.5%** — stride 0x20 float 配列スキャン（負値 count／閾比較・per-object record スキャン・推測）
- 0x290f30＝sub_00290F30 **2.5%** — stride 0x40・uint16@+0 テーブル accessor（index<3000・技／フレーム／ステータス列の有力候補・推測）
- 上位 3 件 ≈27.7%・上位 10 件 ≈44%・**分布は分散**（単一 hotspot ではない）。

**解釈**: hot 対象はすべて小ユーティリティ（比較・push・変換・getter・accessor・スキャン）で、フレームあたり数百〜千余回の頻出呼出。dispatch cost は関数本体の重さではなく **呼出の集積＋branch/call 機構** に支配される可能性が高い（推測・per-PC timing 未計測のため未確定）。

### 削減候補（方向提示・効果推定は per-PC timing 待ち）

| 候補 | 内容 | 効果推定 | リスク | 決定論影響 | online 適否 |
|---|---|---|---|---|---|
| **A. per-PC timing 計装**（次工程・削減ではなく測定） | dispatch 経路に per-target 時間計装（env ゲート・sampling）追加 | 時間分解を精确化→的を絞った削減が可能に | 低（env ゲート・read-only・overhead は計装自体） | なし（観測のみ） | 両モード共通 |
| **B. dispatch/call 機構のオーバーヘッド削減** | dispatchGuestBranch＋EeScheduler invocation の per-call 機構（分岐解決・context・event）軽量化 | invocation あたり 49.7us の機構分占比次第（未計測・小〜中と推測） | 中（hot path・scheduling 影響可能性） | 要検証（nonimpedance ゲート） | 両モード共通 |
| **C. hot ユーティリティの codegen/native 化** | sub_002920A0 等上位関数の再コンパイル出力最適化 or native 置換 | 上位 3 件 27.7% 上限・native 化の速度差次第 | 高（game ロジック・codegen 変更） | 要検証（state hash・rollback test） | 両モード共通（battle ユーティリティ） |
| **D. 呼出頻度削減**（algorithmic） | guest 側の呼出回数を減らす（batch 化・キャッシュ） | game ロジック変更になるため限定的 | Very high（game 挙動変更） | 要検証（状態進化の変更） | 両モード共通だが実装困難 |

**主候補**: A（測定・次工程）→ B/C（A の結果で選定）。**D は保留**（game ロジック変更・決定論リスク過大）。**single-only の案は無し**（dispatch は guest 実行でオンライン／シングル共通）。

### 候補D（呼出頻度削減）見込み具体化（2026-12-19・展望段階・コード実装なし）

**内訳**: scheduler invocation ≈98/回/frame × invocation あたり ≈87 guest ブランチ ≈ **8578 guest ブランチ/frame**（battle 窓 141.5M・invocation ~49.7us）。guest 実行の制御流で決定されるため host 側 batch（機構分＝候補B）は回数を減らさない。

**削減可能な呼出（algorithmic・guest ロジック変更を伴う）**: hot ユーティリティ（上位10≈dispatch share 44%）が頻出呼出の的:
- 0x2920a0 順序付け／選択（13.1%）・0x292d10 スタック push（8.0%）・0x293d10 float→14bit 固定小数変換（6.6%）・0x290f30/0x297c60 accessor／スキャン。
- 削減手段: 純粋関数の memoization（0x293d10 変換・0x2920a0 順序）、accessor キャッシュ（0x290f30）、per-frame スキャンの batching。

**効果推定**: dispatch 5.095ms/F。hot 上位 Elimination 上限 ≈0.44×5.095≈2.2ms/F（非現実的）。memoization/キャッシュの hit 率は per-frame 入力変動（座標・状態変化）により low → 現実的 H≈10-30% なら ≈0.22-0.67ms/F（不確実・上位）。**呼出回数削減は機構分（B・4%）も同時に減らす**が、guest 制御流変更を伴うため限定的。

**決定論への影響**: **Very high**（guest 状態進化・制御流の変更）。state hash ON==OFF＋rollback test 必須。

**推奨（判断事項・未実施）**: **D は保留維持（低優先）**。理由: 効果限定的（guest ロジック律速・per-frame 入力変動で memoization hit 率低）＋決定論リスク過大。B（機構分）／C（codegen・上位 inclusive PC）が優先。着手する場合のみ 0x293d10（純粋変換）の memoization を env ゲート＋決定論ゲート付きで probe。

### 限界と次工程

- **限界**: 現計装は周波数ベース（disp_top＝count・時間なし）。per-PC の時間分解は per-PC timing 計装で計測中（下記）。invocation 49.7us の内訳（関数本体 vs 機構）は per-PC timing で分割予定。
- **次工程**: per-PC timing 計装（候補 A）は実装＋commit 完了（下記「per-PC timing 計装実装」）。build は user 決定「.114 build＋.104 計測」で .114 judge build 投入済み（heavy build は user 明示指示済み・Strata 非停止・.104）。
- **検証条件**: 候補実装は env ゲート既定 OFF・決定論ゲート（state hash ON==OFF・rollback test）・ソース管理条件（パッチ追跡・差分・commit+push 同時）を通す。

### per-PC timing 計装実装（2026-12-18・候補 A）

**実装**: `PS2X_PERF_PC_TIME` env ゲート（既定 OFF・cached bool・observation-only）。`dispatchGuestBranch`（ps2_runtime.cpp）に 1/61 サンプリング（plain call idx）で t0（entry）/t1（targetFn 直前）/t2（targetFn 直後）を計測。**機構分（候補 B）= t1−t0**（entry→pre-targetFn・global）・**候補 C = t2−t1**（guest targetFn 実行・per target PC・slot=(pc−0x100000)>>2・0x100000-0x39B100）。per-PC 配列は plain store（game/executor-thread writer・benign race・distribution data のみ＝gStepDeepDispatchHist 同方針）。battle-entry snapshot（markPerfPcTimeBattleEntry・per-PC 配列＋機構分）＋end-of-run dump（dumpPerfPcTime・`[step-deep] pc_time`／`pc_time_top` top-48・battle 窓 delta）。**fn は inclusive（ネスト含む）ため per-PC 合計は二重計上**・機構分（pre）はネスト汚染なし。
**ソース**: vendor nested repo commit `d23cdba`（5 files・174 insertions・push 禁止・HEAD）。ps2_frame_prof.h（宣言）／ps2_frame_prof.cpp（定義＋mark＋dump）／ps2_runtime.cpp（計装挿入）／main.cpp（battle entry mark）／ggpo_session.cpp（dump 呼び出し）。
**事前チェック**: dev 増分 compile-only。**初回 exit:1**（kStepDeepDispatchSlots を header 定義より前参照→C2065/C2131）→ kPerfPcTimeSlots をリテラル式 `(0x39B100u-0x100000u)>>2` にインラインで修正→**precheck2 exit:0**→機構分 battle snapshot 追加（cpp のみ）→**precheck3 exit:0**。
**build**: user 決定「.114 build＋.104 計測」（Strata 非停止）。**.114 judge build 投入済み**（slug `pc_time_judge_114`・profile `unified-release-ltcg-judge-114`・host gate PASS・vendor clean gate PASS HEAD d23cdba・`cmake --build PS2Recomp_unified_release_ltcg_114 --config Release --target ps2EntryRunner`・LTCG コード生成中）。
**計測準備**: probe_battle_run.ps1 に PS2X_PERF_PC_TIME（ON モード）＋PS2X_ONLINE_OBS_CHECKSUM（ON/OFF 共通・決定論ゲート）追加。解析スクリプト `tools/analysis/pc_time_summary.py`（per-PC 分解・機構分/C 占比）＋`tools/analysis/state_checksum_compare.py`（state-checksum ON/OFF 一致・決定論 nonimpedance）作成・py_compile PASS。

### 完了件数／総数（本ターン）

- 決定 3 件: **3/3 記録**（decision `2026-12-18-probe-verdict-dispatch-mainline`）。
- 性能 probe 解析: **完了**（ON/OFF run・glue・judge・判定 FAIL/RE-RUN・handling 決定）。
- dispatch 一次分解: **完了**（周波数ベース・hot 関数同定・候補 4 方向提示）。
- per-PC timing 計装実装（候補 A）: **完了**（vendor nested `d23cdba`・precheck PASS・解析スクリプト 2 本 py_compile PASS）。
- .114 judge build: **投入済み・完了待ち**（host gate PASS・vendor clean gate PASS・LTCG コード生成中）。
- dispatch 時間分解（per-PC timing）: **進行中**（.114 judge build 完了・exe 存在。charselect asset 再取得後 probe ON 投入済み・slug `probe_charselect_on`・OFF は直列次工程）。

### charselect asset 再取得＋scene enum マッピング訂正（2026-12-19・per-PC run 前提）

**背景**: 旧 asset（`asset_4400_vs2p_p2.bin`）は scene quad=[0,0,0,0] だが、scene enum=0 は title/menu/charselect を区別しないため「title 状態」は scene enum 単独では確定できない。ユーザー指示により charselect 状態 asset を再取得。

**取得手法（Run B 実証構成・`docs/ai/tmp/acquire_charselect_asset.ps1`）**: 既定 nav（START@1500/2500/3500/4500/5500）＋P0 `3000:3075@DOWN`（ハイライト VS CPU→VS 2P）＋P2 START（port 1 構成・dump 後注入）。dump frame=4200。nav 無効＋スクリプト-only の初回試行は title のまま f5959 まで遷移せず dump 4200 が title を捕捉（失敗・ログ `scratch/asset_charselect_acq_seat1_run1_titlefail_*` へ保持）。

**capture 証拠（`scratch/runs/asset_charselect_acq_seat1/capture`）**:
- f3400: メニューで **VS 2P ハイライト**（DOWN@3000 の証拠）。
- f4200/f4400: **PLAYER SELECT（キャラ選択グリッド・1P ケンシロウ＋2P ラオウ）**＝charselect 画面。
- f4623/f5000: enum=1 窓＝黒迁移＋**VS intro**（RAOH・キャラ確定後 staging）。
- f5501: enum=2＝battle ローディング（黒）。

**scene enum マッピング訂正（0x30bfc1）**: 実測 **0=title/menu/charselect（PLAYER SELECT）、1=VS intro/staging（確定後）、2=battle**。既往「1=charselect」は不正確（選択グリッドは enum=0）。dump 4200 の scene quad=[0,0,0,0] は charselect と整合。

**新 asset**: `scratch/runs/vs2p/asset_charselect_vs2p_p2.bin`（40,620,494B・dump 4200・charselect・VS 2P）。旧 asset と名称・状態で区別し保持。

**probe ON/OFF 結果（charselect asset・2026-12-19）**: ON（slug `probe_charselect_on`・8m48s）／OFF（`probe_charselect_off`・4m19s）両 exit 0・両 seat PASS（session=1・loopend 22000・inBattle=1）。**決定論ゲート**（state_checksum_compare）: seat1/seat2 とも on=off=16496・overlap=16496・**mismatch=0・state_hash_match=1**（per-PC 計装 nonimpedance PASS）。**per-PC**（ON・pc_time_summary）: seat1 機構分(候補B)=4.04%（80.4ns/branch）・seat2=4.07%・targetFn(候補C・inclusive)支配（~1912ns/branch）・top PC 0x2ba7a0=25.8%/0x1014e8=6.4%/0x293ba0=5.9%。**VS 2P 観測証拠**: capture f3400 メニュー VS 2P ハイライト（必須基準）＋probe scene-trace enum 0→1→2・session established。

### 影響切り分け: charselect 開始前提・モード前提に依存する過去結論（2026-12-19）

| 過去結論 | 前提 | charselect VS 2P 実測後の評価 |
|---|---|---|
| dispatch 5.095ms/F・step 6.485（79%） | アーケード/旧 asset run | **参考値**。charselect VS 2P では battle 窓が異なるため再計測値（下）を基準とする |
| per-PC 機構分 B ~5%・C ~95% | 旧 asset（title/ambiguous）run | 分布は整合（新実測 B=4.0%・C 支配）＝「削減標的是 C」は維持。数値は charselect 基準へ更新 |
| hot 関数分布 | モード非依存とされたが asset 状態依存 | **モード依存**として再区分。charselect VS 2P の top PC は下記 |
| アーケード run の per-PC/性能数値 | アーケードモード | **参考値として区別**（VS 2P charselect の基準値ではない） |

**結論**: 方策論（C 支配・B 小）は charselect VS 2P で維持。ただし数値の基準は charselect asset 再取得後の run（probe_charselect_on/off）であり、旧アーケード/旧 asset 数値は参考値。

### 候補C 設計準備（2026-12-19・コード実装・既定化は判断事項・実施せず）

**top PC 関数同定（register_functions.cpp＋generated 照合）**:
| PC | 関数 | 範囲/規模 | samples | inclusive share | 性格 |
|---|---|---|---|---|---|
| 0x2ba7a0 | sub_002BA7A0 | 0x2ba7a0-0x2ba8e0・~80 命令・gp 相対フラグ分岐＋ST 枠 | 1 | 25.8% | **低頻度・高時間**（one-shot heavy・battle 初期化系疑い）。inclusive はネスト含む |
| 0x1014e8 | sub_001014E8 | part_000:1640・低アドレス | 228 | 6.4% | **高頻度** ユーティリティ |
| 0x293ba0 | sub_00293BA0 | register 413414 | 219 | 5.9% | **高頻度** |

**inclusive 内訳**: 機構分 B=4.0%・targetFn C（inclusive）支配 ~95%。C はネスト込みのため単一 PC の自体短縮は exclusive 分のみ効果。

**codegen/native 化具体案（判断事項・推奨付き）**:
1. **高頻度 C（0x1014e8/0x293ba0）の recompiled codegen 改善**（冗長 READ32/WRITE64 排除・レジスタ割当改善）。効果: 中。決定論リスク低（codegen のみ・意味不変）。**推奨**（理由: 高頻度で per-frame 効く・意味不変でリスク低）。
2. **高頻度 C の native 置換**（hand-native）。効果: 中〜高。決定論リスク高（guest 意味の再実装）。非推奨（理由: リスク過大・C1 の native-first 方針と二重管理）。
3. **one-shot 0x2ba7a0 の最適化**: per-frame 効果限定的（one-shot）。優先度低。

**決定論ゲート・env ゲート・切り戻し**: env ゲート既定 OFF（新挙動は既定 OFF・global 規約）＋ON/OFF cross-run state-checksum 一致（決定論ゲート・state_checksum_compare）＋切り戻し＝env OFF で即復元（コード分岐は起動時確定・hot path overhead なし）。

### 候補C 実装承認と実物照合（2026-12-19・ユーザー承認 2026-12-19 朝・コード実装は行わない・判断待ち）

**承認**: ユーザーが候補C（hot 関数の recompiled codegen 改善）実装を承認（2026-12-19 朝）。既定化は範囲外・判定ビルドは .114 ホストゲート PASS 前提・計測は VS 2P（観測証拠必須）・決定論ゲート 16496 フレーム一致が条件として付与された。

**実物照合（設計 fb92e1c 提案1 の的を generated source／register_functions／per-PC ログの実物で確認）**:

| PC（inclusive share・samples） | 設計想定 | 実物（証拠） | codegen 改善の適否 |
|---|---|---|---|
| 0x1014e8（6.38%・228） | 冗長 READ32/WRITE64 を含む recompiled コード | **stub wrapper**（`ps2_recompiled_functions_part_000.cpp:1640` → `ps2_stubs::sceDmaSend` → `submitDmaSend`（`Support.h:1416`）→ `PS2Memory::processPendingTransfers`（`ps2_memory.cpp:2204`））。inclusive ≈1.6ms/call（366.3ms÷228）は native DMA/GS ペイロード処理＝意味上必須の処理 | **該当なし**（recompiled 命令が存在しない） |
| 0x293ba0（5.94%・219） | 同上 | ~30 命令の recompiled wrapper（`part_014:62696`・レスタ保存/復元＋JAL 3 本）。inclusive はネスト 0x1014e8（sceDmaSend）が支配。自体の冗長はゼロ加算（`daddu $r,$r,$zero` → `GPR_U64(ctx,Y)+GPR_U64(ctx,0)`）のみ | 効果微小 |
| 0x2ba7a0（25.81%・1） | one-shot heavy・ネスト inclusive | 設計どおり one-shot（battle 初期化系のネスト呼出）。per-frame 効果限定的 | 設計どおり優先度低 |
| 高頻度 PC（0x295650 4.51%・72856／0x262750 4.03%／0x261490 3.78% 等） | 設計で明示されず | 真の recompiled ロジック（`part_014:68945` 等）。冗長はゼロ加算（効果微小）と per-instruction `ctx->pc` store（除去は例外 PC・dispatch 継続・フレーム境界 pc セマンティクスため高リスク） | 採用不可 |
| 周波数ベース hot ユーティリティ（0x2920a0 13.1% calls 等・一次分解の的） | 候補C の当初的 | inclusive top-20 不在（<0.75%）→ per-call 数十 ns | 効果上限 <0.75% |

**結論**: 設計提案1 の前提（top 高頻度 PC の inclusive 時間が recompiled codegen の冗長にある）は**実物により反証**。実時間の正体は (a) native DMA/GS ペイロード処理（意味上必須・0x1014e8 自体と 0x293ba0 のネスト）、(b) ネスト込みのゲームロジック実行（inclusive 帰属・二重計上）。recompiled コードの冗長は効果微小（ゼロ加算）か高リスク（ctx->pc store）のいずれかであり、**意味ある効果×低決定論リスクを満たす候補C の実装対象は実物に存在しない**。

**対応**: ユーザー指示「設計と実物が食い違う場合は実物を確認して記録を整合させてから進める」に従い、記録整合（本節）を完了。コード実装・.114 判定ビルドは行わない（build する対象が存在せず・ホストゲートも投入しない＝録画ホストへの無用な負荷を避ける）。re-target（削減対象の変更）は判断そのものの変更のためユーザー判断待ち。

**判断待ちの選択肢と推奨**:
1. **候補C を候補B（dispatch/call 機構分オーバーヘッド削減）へ re-target（推奨）**。根拠: 現行 per-PC 分解で唯一実測裏付けのある削減対象＝機構分 4.04%（80.4ns/branch × ~8550 branch/frame ≒ 0.69ms/frame 上限・online 共通）。リスク中（hot path・nonimpedance ゲート必須）。効果推定は候補B 設計（本 task 一次分解 §候補B）に従い、env ゲート既定 OFF＋決定論ゲート＋切り戻し（fb92e1c §候補C と同一設計）。
2. **GS/DMA ペイロード効率の個別調査**（sceDmaSend inclusive ≈1.6ms/call の内訳 profilling）。GS 転送 path＝別線（既定 GPU バックエンド・low-FPS 制約線）且つ FPS 線決着済みの境界に重なるため、候補C 継続としては非推奨。別途調査タスク化する場合のみ着手。
3. **micro codegen cleanup（ゼロ加算除去等）の自己検証**: 非推奨（効果 5.744s 窓に対して測定ノイズ未満・build/ゲートコストに見合わない）。

**次手順**: ユーザー判断後、選択 option の設計に従い実装（env ゲート既定 OFF＋決定論ゲート 16496 フレーム＋切り戻し＋VS 2P 観測証拠＋.114 ホストゲート前提はfb92e1c 設計を維持・変更なし）。

### 候補B re-target 承認と self-time 会計検証（step 1・2026-12-19・検証済み上限 0.897ms/frame ≥ 0.30 → 実装へ進行）

**承認**: ユーザーが候補B（dispatch/call 機構分オーバーヘッド削減）への re-target を承認（2026-12-19 朝・検証ゲート付き）。候補C は実物照合で反証済み（1138e2b）＝再検討しない。

**per-PC 実物（`scratch/probe_on_seat{1,2}_err.log`・`[step-deep] pc_time` 行）からの再計算**:

| 項目 | seat1 | seat2 |
|---|---|---|
| branch_pre_ns（battle 窓） | 241,574,300 | 243,675,600 |
| branch_pre_samples（=samples_battle・両 seat 一致） | 3,003,457 | 3,003,457 |
| サンプリング | 1/61（`ps2_runtime.cpp:1939-1940`） | 同 |
| battle 窓 branch 呼出数 = samples×61 | 183,210,877 | 183,210,877 |
| 計測窓フレーム数（`[ggpo:state-checksum]` frame 0..16495・両 seat 16,496 行） | 16,496 | 16,496 |
| branches/frame | 11,106.4 | 11,106.4 |
| ns/branch（pre_ns÷samples） | 80.43 | 81.13 |
| 機構分 ms/frame = pre_ns×61÷frames | **0.8933** | **0.9011** |
| 機構分 share（pre÷(pre+fn)） | 4.036% | 4.069% |

**平均検証済み上限 = 0.8972 ms/frame**（seat1 0.8933／seat2 0.9011）。

**整合性**: branches/frame × ns/branch = ms/frame（11,106.4×80.43ns = 893.3µs ✓・seat2 も同式で整合）。pre_samples == samples_battle（両 seat）→ pre 計測窓 == battle 窓 ✓。

**二重計上チェック（機構分に inclusive 帰属が入っていないこと）**: pre span は t0→t1（targetFn 呼出直前で終了・`ps2_runtime.cpp:3102-3103`）→ ネスト機構分はネスト呼出自身の pre に帰属され、機構分には二重計上なし。判別証拠: fn_ns×61 = 350.4s > battle wall（60fps pacing 換算 ~275s）となりうるのは fn が inclusive（ネスト二重計上）だからのみ。pre×61 = 14.7s ≤ wall ✓（機構分は wall 以内）。

**訂正（記録を実物に整合）**: 従来引用「上限 0.69ms/frame ≒ 80.4ns × 8550 branch/frame」の 8550 はアーケード周波数窓（141.5M branch÷16550 frame）由来。charselect VS 2P 窓の実物は **11,106 branch/frame** であり、検証済み上限は **0.893-0.901ms/frame（平均 0.897）**。0.69 はアーケード窓の参考値としてのみ保持。

**ゲート判定**: 0.897 ≥ 0.30 → **候補B 実装へ進行**（f-1 probe への切替は不発火・切替条件を満たさず）。

### 候補B 実装記録と A/B 検証設計（2026-12-19・実装済・検証は build/run 待ち）

**実装（env ゲート既定 OFF・切替は起動時確定・hot path per-frame overhead なし）**:
- **変更**: `ps2xRuntime/src/lib/ps2_runtime.cpp`（scratch/vendor_unified・nested commit `c1347b7`・main repo 同期 commit `4eed085`・push 済）。
- **内容**: (1) `dispatchFastMechEnabled()`（`PS2X_DISPATCH_FAST_MECH`・cached static bool＝起動時確定・per-call getenv なし）。(2) dispatchGuestBranch で dense function-table slot を 1 回だけ解決（`generatedFunctionTableSlot`＋`g_ps2RecompiledFunctionTable` 直接読出・`directFn == nullptr` は従来 `!hasFunction(targetPc)` と等価）。(3) ゲート ON では `lookupFunction()` を経由せず `directFn` を使用＝**diag 用 dispatch-history ring push（`pushDispatchPc`・modulo 除算あり）と 2 回目 slot 解決を省略**。ゲート OFF は従来 `lookupFunction()` 経路そのまま（rollback = env OFF で即復元）。
- **guest コード改変**: なし（runtime  hand-written source のみ・generated 変更なし）。決定論影響: observation ではないが意味不変（slot 解決の重複排除と diag ring push 省略のみ・guest 状態への書き込みなし）。**diag trade-off（記録）**: ゲート ON では missing-function error の dispatch-history trace が空になる（ring push 省略）＝診断情報の劣化のみ・guest 意味不変。
- **compile check**: dev 増分 compile-only（`tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build`）exit 0・link まで完走。

**A/B 検証設計（build 完了後・.104 のみ・VS 2P）**:
- **exe**: .114 judge build（profile `unified-release-ltcg-judge-114`・buildDir `scratch/build/PS2Recomp_unified_release_ltcg_114`・slug `candb_judge_114_build`・host gate PASS・投入 2026-12-19 08:05 JST・pid 3540）。**同一 exe で env ON vs OFF**（baseline 別 exe 不要）。
- **run**: `docs/ai/tmp/candb_ab_run.ps1 -FastMech 0|1 -Slug <slug>`（probe mode ON 共通・dispatch/step/save ms/frame 分解取得・charselect asset 4200・capture frames 4300,4500,5600＝VS 2P 画面証拠）。**interleaved**: ON1, OFF1, ON2, OFF2（ノイズ判定・複数 run）。
- **決定論ゲート**: ON/OFF cross-run `state_checksum_compare.py` 全点一致（16496 フレーム・semantic fidelity/leakConj 従来基準）。
- **性能判定**: dispatch/step/save ms/frame ＋ばらつき（interleave 差）。**実測削減と検証済み上限 0.897ms/frame の整合**: 実測 << 上限の場合、機構分の残差（cached bool 検査・call overhead・branch mispredict・diag 検査）を per-PC/機構分再計測で切り分け、矛盾を説明してから結論（上限は機構分全排除の上限であり実装可能分ではない）。
- **VS 2P 観測証拠**: run 内 capture（PLAYER SELECT・P2 キャラクタ選択画面）＋scene-trace＋charselect-sync log＋asset 取得 run の menu highlight（f3400）を併記。capture ファイル名は seat 非含む（`capture_f<tick>.png`・両 seat 同一 dir で競合しうるが menu/charselect frame は両 seat 同内容想定・report で明記）。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）

### asset mode 誤認の訂正と恒久対策（2026-12-19 ユーザー訂正・判定不使用記録）

> **superseded（2026-12-19 後続節参照）**: 本節の「DOWN 1 回 = VS CPU」「旧 asset = VS CPU 由来」「probe run = VS CPU 前提」「上限 0.897 = 参考値降格」はメニュー自動連打モデルで再訂正済み。正確な mode 帰属は後記「メニュー自動連打モデルと asset mode 再訂正」を正とする。

**実物確認**:
- メニュー順 = ARCADE / VS CPU / VS 2P / TRAINING / SURVIVAL / HISTORY / OPTION / QUIT。メニュー表示時の既定ハイライトは **ARCADE**。
- acquire 脚本の入力は DOWN@3000 **1 回** = ARCADE→VS CPU（**VS 2P ではない**）→ sset_charselect_vs2p_p2.bin は **VS CPU 由来** asset（名称は誤名）。
- PLAYER SELECT 画面は ARCADE/VS CPU で同一 → charselect capture は **VS 2P の証拠にならない**。
- probe run（input script なし）は既定 nav = START chain のみ → メニュー確認で ARCADE 選択・state-load 4200 で charselect asset（VS CPU 由来）上書き → 計測窓の mode 前提 = VS CPU。

**判定不使用記録**:
- 
1_base_dev1（アーケード・DOWN 未設定）: 停止・判定不使用。
- 
1_vs2p_off1（VS CPU 由来 asset）: 停止（killed=9）・判定不使用。
- 過去 probe run（probe_charselect_on/off・per-PC ON/OFF）: **VS CPU 由来 asset 前提** → 数値は VS CPU 前提の参考値（下記切り分け）。
- 候補B A/B・f-1 ON/OFF は判定数値未実行 → **新 asset（asset_vs2p_charselect_p2.bin）で再実行**。

**過去数値/結論の切り分け（mode 前提依存 vs 非依存・一律無効化しない）**:
- **mode 前提依存（参考値・新 asset で再測定必要）**: per-PC top 分布と share・機構分 4.04%・検証済み上限 0.897ms/frame（同源）・hot PC 一覧・f-1 の arcade/VS2P run 数値（無効）・DMA 計測（未実施）。
- **mode 非依存（有効）**: scene enum mapping（0=title/menu/charselect・1=VS intro・2=battle・capture/scene-trace 基準）・決定論ゲート手法と ON==OFF nonimpedance（同一 asset 内比較）・state-load 機構の挙動・asset 取得経緯と誤名記録・wrapper/脚本の修正と恒久対策・compile check・候補B 実装自体（env ゲート・意味不変）。
- 上限 0.897ms/frame は **VS CPU 前提の参考値**へ降格。候補B の判定上限は新 asset A/B run の per-PC pre から再計算する。

**恒久対策（実装済・commit 対象）**:
- acquire 脚本: DOWN×2（3000:3075@DOWN|3100:3175@DOWN）＋新 dump path sset_vs2p_charselect_p2.bin＋capture f3400 = menu VS 2P ハイライト証拠＋INPUT_LOG 記録。再取得 run 投入済（slug sset_vs2p_acq1・pid 11552・通知駆動）。
- probe wrapper: 既定 StateLoadPath → 新 asset・-P1Input/-P2Input パススルー追加（既定 P1 = DOWN×2 script）→ 画面上もメニューで VS 2P を選択（ユーザー訂正項目5）。
- online_battle_start: -P1Input/-P2Input パススルー追加（seat 単位 -InputScript 中継）。
- f1/dma/candb 脚本: 新 asset path へ差し替え（docs/ai/tmp = gitignore throwaway・commit 対象外・記録は本節）。
- 旧 asset file はそのまま保全（誤名記録: 実体 VS CPU 由来・past run 用）。

### メニュー自動連打モデルと asset mode 再訂正（2026-12-19・capture 証拠・恒久）

**証拠（capture + zoom + pixel 検証・`docs/ai/tmp/menu_zoom.py` / `menu_highlight_check.py`）**:

- **DOWN×0（acq2・pid 9248・exit 0）**: f3400 ハイライト = **ARCADE**（zoom 実視：ARCADE のみ明色・他は暗色）→ メニュー既定ハイライト = ARCADE（item 1）確定。
- **DOWN×2 = 75f hold ×2（acq1）**: f3400 ハイライト = **SURVIVAL**（item 5）→ 2 entry で **4 move** → **75f hold 1 回 ≈ 2 move（自動連打）**。
- **旧 acquire（DOWN×1 = 75f hold ×1）**: 2 move → ARCADE→VS 2P → **旧 asset_charselect_vs2p_p2.bin = VS 2P 由来**（名称は正しい。前節「VS CPU 由来」は連打を無視した誤り）。整合証拠: 旧 asset load run（f1_vs2p_off1）の f4300 charselect = **CHALLENGER 2 名 + 2P 面板 RAOH**（2P 人間選択画面）＝VS 2P と整合。
- **acq3（短タップ 15f ×2・pid 19104）**: 連打 kick-in 未満 = 1 move ×2 → VS 2P。menu capture f3200/3300/3400 = VS 2P ハイライト証拠（検証後採用）。

**mode 帰属再訂正（切り分け更新）**:

- **旧 asset（asset_charselect_vs2p_p2.bin）= VS 2P** → probe_charselect_on/off（per-PC ON/OFF・機構分 4.04%・**検証済み上限 0.897ms/frame**）は **VS 2P 実測 = 有効**（前節の「参考値降格」は取り消し）。候補B の判定上限 0.897ms/frame は VS 2P 基準として維持。
- **f1_vs2p_off1 = VS 2P run**（停止・判定不使用は維持だが mode 前提は正しい）。
- **f1_base_dev1 = ARCADE**（nav なし = 既定ハイライト）→ 参考値区分は維持。
- **acq1 asset（asset_vs2p_charselect_p2.bin v1）= SURVIVAL**・acq2 = ARCADE: いずれも判定未使用・acq3 の VS 2P asset で上書き（v1 capture は `capture_survival_v1_downdown2`・acq2 は `capture_arcade_v0_downdown0` へ保全済）。
- 候補B A/B・f-1 OFF/ON は **acq3 asset（VS 2P・menu highlight 証拠付き）** で実行（スクリプトは既存 path 向きのまま）。

**恒久対策（更新）**:

- acquire 脚本: **短タップ ×2（3000:3015@DOWN|3060:3075@DOWN）**＝連打 kick-in 未満で正確 2 move。capture = menu f3200/3300/3400（VS 2P ハイライト証拠）＋charselect/battle 窓。hold（75f）入力は mode が連打量依存で再現しないため禁止。
- probe wrapper 既定 P1Input は **短タップ ×2（3000:3015@DOWN|3060:3075@DOWN）へ修正済**（自然 boot run 用）。**state-load run では load 前 input は無効**（load 4200 が state を上書き）ため mode は asset が決定する。

### f-1 probe run 走実況（2026-12-19・新 VS 2P asset・通知駆動）

- **off2（slug f1_vs2p_off2・08:50 起動）**: 劣化進行で**停止**（killed=9・理由記録）。battle 窓到達（scene enum=2・checksum 4352 frame/seat）だが約16分で 4.4 fps＝clean（~48-85fps）の 1/10〜1/20・`[ggpo] add_local_input failed rc=4` 1行＋`peer caught up at frame 5522`＝既知の間欠 pacing/stall 脆弱性（task 2026-12-17-stall-vulnerability-investigation）のシグネチャ。判定不使用。ログ保全: `scratch/runs/f1_vs2p_off2_evidence/`（wrapper log prefix は `probe_off_seat*` のため上書き前に保全）。
- **通知不整合**: off2 について「exit 0 / elapsed 8m45s」通知が届いたが、ライブ状態（seat runner pid 生存・frame 進行中・status=running）と矛盾 → **ライブ状態を正**として処理（停止判断の根拠）。
- **on2（slug f1_vs2p_on2）**: precheck FAIL exit 2（port 25500 を off2 が保持・順序制約の取り違え）→ 判定不使用・off3 完了後に再投入。
- **off3（slug f1_vs2p_off3・pid 19288・08:53 投入）**: OFF 再試行（通知駆動）。clean なら約5〜9分・再び低速なら環境依存の慢性能として切り分け（known-issues 記録候補）。
- **順序制約（再確認）**: .104 runner は同時1本。ON は OFF 完了通知後に投入する（on2 の失敗はこれを破ったため）。

### 実装・結論の前提監査（2026-12-19 ユーザー指示・実物確認・6項目）

VS 2P選択の誤りと同種の「前提未確認のまま結論化」の有無を実物で確認。形式＝確認方法／実物証拠／結論。

1. **候補B `PS2X_DISPATCH_FAST_MECH`**: 確認＝ソース読解（ps2_runtime.cpp:1926-1933・3025-3088）。証拠＝ゲートは `static const bool`（getenv 起動時解決・既定 OFF）；OFF は `lookupFunction(targetPc)`（従来経路そのまま・slot 計算2回の従来構造も維持）；ON は `directFn`（同一 slot 計算・diag ring push と 2回目解決のみ省略）；missing 経路は `directFn==nullptr` ≡ 旧 `!hasFunction`（同一 `generatedFunctionTableSlot`）。**0.897ms/frame の導出は旧 asset run（probe_charselect_on）由来＝旧 asset = VS 2P（連打モデル訂正後）⇒ mode 前提は VS 2P で有効**（VS CPU 依存ではない）。caveat＝per-PC 総和に boot/menu 窓の機構分が含まれ battle frame（16496）で割るため上限は battle 専用分を過大推計する方向（arm 間で共通・方法論的注記）。結論＝**問題なし**。
2. **f-1 `PS2X_REMAINDER_F1`**: 確認＝ソース読解（iop_memory.cpp:29-39・388-403・633-650・61-75・77-92・131-133）。証拠＝ゲート cached・既定 OFF；OFF = 無条件 `m_ownedDirty=true`（従来挙動）；ON = markOwned/free で `any_of` 遷移検査後に fill・遷移時のみ dirty；`reset()` は両モードで無条件 dirty（full reinit・従来どおり）；captureState の skip 論理は不変（ゲートは dirty 設定時のみ影響）；restore は ownedDirty を運ぶ（save/restore 状態）。判定基準（§5.1: skip ≥80%・save ≥0.15ms/F・決定論 PASS）は off3/on3 未実行＝**判定は未実施（未確認）**。結論＝**問題なし（判定実行は待ち）**。
3. **DMA profiling `PS2X_DMA_PROF`**: 確認＝ソース読解（ps2_memory.cpp:30-57・2250-2507・Support.h:1416-1423・ps2_memory.h:583-625・ggpo_session.cpp:1596-1597）。証拠＝ゲート cached・既定 OFF；timestamp 読取と counter accumulation は `if (enabled())` 内のみ；`SubmitGuard` は ON のときのみ clock 読取（OFF = cached bool load + member init のみ）；`dump()` は OFF で early return；counter は single-writer（guest executor thread）；制御流の変更なし（observation-only）。結論＝**問題なし**。
4. **semantic 新形式既定 ON**: 確認＝decision 文書（2026-12-18-semantic-scheme-b-adopted-conditional.md 既定化決定節）＋回帰 run ログ実物（semev_defaultreg_default_seat1_err.log）。証拠＝回帰 run は menu DOWN@3000 hold（連打モデルで 2 move = VS 2P）＋ v2 VS 2P asset（rdram 0xd76f72c411ce136a）state-load 4400＋scene 0→1→2 battle ⇒ **mode ラベル（vs2p）は連打モデル下で正しい**；ON vs OFF state hash DETERMINISTIC（全30 field・85 vblank）は mode 内部の形式同値 ⇒ mode 誤りの混入なし；性能数（step ~7.8-8.0ms・load ~9.0ms）は VS 2P 基準で有効。再検証範囲＝**不要**。結論＝**問題なし**。
5. **候補C反証・dispatch分解・per-PC数値**: 確認＝task file 切り分け節（c7d356b）＋probe run の asset 帰属。証拠＝候補C反証は静的コード読解（stub wrapper／native DMA/GS ペイロード・mode 非依存）；per-PC ON/OFF（機構分 4.04%・top PC 分布）は旧 asset = VS 2P ⇒ 有効；初期 dispatch 分解（5.095ms/F 等）は arcade/旧 run ⇒ 参考値区分済；f1_base_dev1 = ARCADE ⇒ 参考値。結論＝**問題なし（切り分けは訂正モデルと整合）**。
6. **GGPO同期・キャラ選択同期・battle entry**: 確認＝task 2026-12-16-vs2p-charselect-start-verification 実物＋off2 scene trace。証拠＝当該 task の VS 2P menu 証拠（f3200/f3400 highlight = VS 2P・DOWN@3000 hold = 2 move で連打モデルと整合）；v2 asset（P2 存在）= VS 2P charselect；csSync 検証（drift 0・gate MATCH・rate 1.0・inBattle=1）は v2 asset = VS 2P で実施 ⇒ mode 正しい；battle entry は新 VS 2P asset で off2 が再確認（session established・scene enum=2）；単機 control battle entry 5581 も VS 2P。結論＝**問題なし（中間の VS CPU 主張のみ誤り・c7d356b で訂正済）**。

**監査総括**: 6/6 項目確認・すべて「問題なし」（f-1 は判定実行待ちを未確認として明記）。混入していた前提誤りは VS 2P選択の1件のみで、他項目の mode 前提は連打モデル下で正しいと実物確認できた。未確認＝f-1/off3・on3 判定実行、候補B A/B 実行（judge build 待ち）。

### log prefix 衝突事故と f-1 ON 数値（2026-12-19・恒久対策込み）

- **事故**: f1 脚本は wrapper を常に `-ProbeMode off` で呼ぶ（probe 計装 OFF・f-1 env は脚本側）ため LogPrefixBase = `probe_off` が OFF/ON 両 arm で同一 → **on3 が off3 の seat log（probe_off_seat*）を上書き**し、off3 の生ログと checksum を喪失（保存済みの数値引用は残る）。on3 ログは `scratch/runs/f1_vs2p_on3_evidence/` へ保全済。
- **恒久対策（commit 対象）**: wrapper に `-LogPrefixBase` param 追加（空 = 従来 `probe_$ProbeMode`）。f1/candb/dma 脚本は slug 固有 prefix（`f1_<slug>` / `candb_<slug>` / `dma_<slug>`）を渡すへ修正（パース確認 4/4 OK）。candb A/B の arm 間上書きも同対策で防止。
- **off3（clean・5m27s・両 seat PASS・checksum 16499）**: saveDelta avg=2993µs/save（n=14849）・remainder avg=2865µs・dirty avg=127µs・saveFull 4322µs・battle dispatch 810ns/branch。生ログは喪失（上書き）＝数値は本記録と前報告の引用が証拠。
- **on3（clean・5m13s・両 seat PASS・checksum 16498・[rem-prof] changed_frames=0/300）**: saveDelta avg=2658µs（-335µs/save）・remainder avg=2539µs・dirty avg=119µs・saveFull 3948µs・battle dispatch 698ns/branch。**skip 発火 100%（300/300 サンプル・≥80% ゲート充足）**・save 削減 ≈0.30ms/frame（n/frame ≈0.90・≥0.15 ゲート充足）。
- **決定論ゲート**: on3（ON・新 asset）vs OFF arm が同一 asset で必要 → off3 生ログ喪失のため **off4（OFF 再実行・prefix f1_off4・pid 9456・通知駆動）** を投入。off4 完了後に state_checksum_compare で on3==off4 を判定（16496 フレーム基準）。
- **off4 FAIL（exit 2・15m7s・loopend 0・session=1）**: battle 窓 frame 16855 以降で `[charselect-sync] peer input missing ... applying released default` 反復（checksum 11264 で停止）→ loop 終端せず launch_runner cap kill。off2（低速進行）と同一の間欠 peer-wait/stall 系（task 2026-12-17-stall-vulnerability-investigation）。判定不使用。
- **off5（OFF 再々試行・pid 12076・通知駆動）**: 投入済。clean なら約5〜6分。OFF arm が clean になるまで決定論ゲートは保留（on3 は clean 維持）。prefix は脚本修正前で `f1_f1_off5_seat*`（f1 脚本の二重 prefix は `$Slug` へ修正済・cosmetic）。
- **off5 clean（exit 0・5m19s・両 seat PASS・loopend 22000）**: prefix `f1_f1_off5_seat*`。saveDelta avg=2593µs（n=14846）・remainder avg=2473µs・saveFull 3983µs。
- **決定論ゲート PASS**: `state_checksum_compare.py` on3 vs off5 両 seat: on_frames=16496・off_frames=16496・overlap=16496・mismatch=0・state_hash_match=1。
- **f-1 判定 = reject（本 workload で無効・§5.1 net≈0）**: 証拠 (1) `[rem-prof] block=iop.owned changed_frames=0/256・0/300` が **ON/OFF 両 arm で同一**＝battle 窓の owned bitmap は static で markOwned 呼び出し自体が発生しない ⇒ OFF の無条件 dirty も発火せず両 arm が owned copy を同様に skip する（f-1 の遷移限定 logic は此処で no-op）。(2) saveDelta: on3 2658µs vs off5 2593µs vs off3 2993µs＝**OFF 間ばらつき（±400µs）が効果（≤335µs）を包含**し削減未実証。(3) skip 発火カウンタはログ不在（rem-prof は遷移統計）⇒ skip ≥80% 基準はログから検証不能。決定論 PASS のみ充足。既定 OFF 据え置き（コード変更なし）。追及する場合の前提: skip カウンタ計装＋interleaved N≥2（設計のみ・未実施・判断待ち）。

### .114 judge build 実状態確認・帰送・候補B A/B 投入（2026-12-19 14:0x・ユーザー指示）

- **実状態**: .114 SMB 実物＝`ps2EntryRunner.exe` **57,318,912B・mtime 2026-12-19 08:40:06**＋sidecar manifest 08:40:09 ⇒ **ビルドは完了**（失敗・停止ではない）。ローカル outer poller は 08:20:07 に死亡（detached stdout が `remote_state=building` で停止・bg-build-notify が stale 化して監視外し・完了通知は将来ない）。**帰送のみ未実施**だった（poller 死亡が完了前のため）。録画プロセスには非接触。
- **provenance**: manifest `b3e74de37825bafb`・vendor head `c1347b73750e1e62ef3dae271d1a939e8a47eaac`＝**候補B commit 含む**・flagcheck PASS（/GL・/LTCG full・arch:AVX2・fp:fast）・class release_ltcg・host DESKTOP-4KSUC1J。
- **帰送**: robocopy /BYTES で exe＋manifest を .104 slug ツリー（`scratch/build/PS2Recomp_unified_release_ltcg_114/ps2xRuntime/Release/`）へ帰送（.114 側は read-only・正典 release_ltcg ツリーには非接触）。ローカル sha256 `32b64f20…c596` = manifest 一致。**run-exe gate: RELEASE_OK**。
- **再投入/代替のいらない判断**: ビルド完了済・帰送済のため再投入不要。stale 通知は poller 死亡による見かけの失敗。
- **候補B A/B 投入（優先）**: arm1 ON（slug `candb_on1`・pid 19884・judge exe・probe env ON・state-load 4200・prefix `candb_candb_on1`? 否＝wrapper 経由で `candb_$Slug`＝`candb_candb_on1` になる点注意・cosmetic）。interleaved 計画 ON1→OFF1→ON2→OFF2 は通知駆動で逐次（.104 runner 同時1本）。seat log prefix = `candb_candb_on1_seat*`（candb 脚本の `candb_$Slug` 二重 prefix・cosmetic・slug 固有で上書きなし）。決定論ゲートは全 arm 完了後 state_checksum_compare（ON arm 間・OFF arm 間・ON vs OFF cross）。
- **DMA profiling 指示（20261219-093000-dma-profiling-run.md）**: `I:\マイドライブ\kilo\remote-tasks` 再帰検索で**該当ファイル未検出**（未配信のまま）。指示内容は 2026-12-19 05:04 ユーザーメッセージ（VS 2P 経路・短タップ×2＋メニュー capture 証拠・計測のみ・既定 OFF 維持・follow-up 候補は効果見込み＋決定論リスク付き記録・実装しない）を正として処理。runner 直列の都合で A/B arm 完了後に実行（wrapper への -NoStateLoad 追加とメニュー capture frames 付与を先に行う）。

### state-load 方式是正（2026-12-19 ユーザー指示・実物で制約特定）

**旧方式の問題**: `PS2X_STATE_LOAD_AT=4200` は「起動 → title/menu → charselect まで通常実行 → frame 4200 で load」であり、開始直後にキャラ選択から始まらない＝state-load の意味がない。

**実物で特定した制約と回避**:

1. **loadAt=0 は load 無効**: `main.cpp:2636` の条件 `if (loadAt != 0 && !loadPath.empty() && frameNo == loadAt && !loadedFromFile)` ⇒ **最早の load frame = 1**。回避: STATE_LOAD_AT=1 を既定とする。
2. **load 点は online loop 内**（`frameNo == loadAt`・単発 latch）: session/csync の barrier は loop 開始前に成立するため、frame 1 load = session 確立後のゲーム進行前に charselect 状態で開始できる。GGPO 開始条件とは非競合。
3. **dump frame 4200 との関係**: asset = dump 時点（menu 確定後・char 確定前）の GameState 内容。runner の frameNo は load 後に 1 から数え直しても状態内容は同一でよい（両 seat 同一 offset ⇒ 決定論は保たれる。内部 vblank と runner frame の offset は両 seat 共通）。
4. **入力スケジュール**: 新方式では menu nav（DOWN tap）は charselect 窓でキャラカーソル移動になるため**不要・有害**。wrapper 既定 P1Input を "" へ変更（seat 既定の START nav chain = charselect 確定用が適用される）。自然 boot 用の短タップ script は本節に記録して保管（明示指定でのみ使用）。
5. **capture 証拠**: 新方式の VS 2P 証拠 = **開始直後 capture（frame 300）で PLAYER SELECT**＋battle HUD（frame 9000）。run 脚本の capture frames を 4300,4500,5600 → 300,9000 へ更新。

**実装（commit 対象）**: wrapper 既定 StateLoadAt 4200→1・P1Input 既定 ""・DESCRIPTION 更新。f1/candb/dma 脚本 -StateLoadAt 1 化・capture 300,9000。パース確認 4/4 OK。旧方式（4200 load）は全 run 脚本から削除（残置理由なし）。acquire 脚本は dump 側であり影響なし。

**arm 間条件の判定（項目2）**: 新方式は pre-load 窓が 0（旧方式は 0-4200 の title/menu/charselect 進行を伴う）ため per-PC 総和・timing 窓の構成が異なる ⇒ **arm 間条件は変わる**。実行中の candb ON1（旧方式）は**停止せず判定に使わない**（ユーザー指示どおり途中停止しない）。新方式で全 arm（ON1'→OFF1→ON2→OFF2）をやり直す。

**検証（項目3・runner 直列待ち）**: ON1 完了通知後に新方式 probe run を投入し、(a) frame 300 capture で PLAYER SELECT、(b) 両 seat PASS、(c) 決定論（checksum）を確認してから A/B 全 arm を投入する。DMA profiling run も新方式（load 1・capture 300,9000）で実行。

### 一時停止指示と撤回・vm1 FAIL 記録（2026-12-19 14:2x・状態記録）

**経緯（実物）**: 14:27 に「現在の作業をすべて停止」指示が届き状態記録を実施しかけたが、14:28 に**停止指示は誤り・従わないでください**と撤回された（commit コマンドはユーザー中断で未適用＝HEAD 925e722 のまま）。vm1_run は停止指示の干渉で seat exit=-1・session=0・loopend 0・exit 1（elapsed 8m15s）＝**新方式の失敗ではなく停止由来の FAIL**。vm1 の partial ログは判定不使用。作業は撤回どおり継続する。

**完了済み**:

- 候補B `PS2X_DISPATCH_FAST_MECH` 実装＋compile check＋.114 judge build 完了＋帰送（sha256 `32b64f20…` 一致）＋run-exe gate RELEASE_OK。
- f-1 `PS2X_REMAINDER_F1` 実装＋compile check＋OFF/ON probe（off3/on3/off5 clean）＋決定論ゲート PASS＋**判定 reject 記録**（owned static で両 arm 同 skip・save 効果は OFF 間ばらつきが包含・skip カウンタ不在）。既定 OFF 据え置き。
- DMA profiling `PS2X_DMA_PROF` 実装＋compile check（**run 未実施**）。
- VS 2P asset 取得＋検証（acq3: menu VS 2P ハイライト＋charselect CHALLENGER×2/2P 面板）＋メニュー自動連打モデル訂正＋mode 切り分け更新（旧 asset = VS 2P・上限 0.897ms/frame は VS 2P 有効値）。
- 実装・結論の前提監査 6 項目（すべて問題なし・f-1 判定実行待ちのみ未確認明記）。
- log prefix 衝突恒久対策（wrapper `-LogPrefixBase`＋slug 固有 prefix）。
- state-load 方式是正（既定 StateLoadAt=1・P1Input ""・capture 300,9000）＋制約実物特定（main.cpp:2636 loadAt!=0・session/csync は loop 前）＋arm 間条件変更判定（ON1 旧方式判定不使用・全 arm 新方式で再実施）。
- .114 build 実状態確認（完了 8:40・poller 死亡で帰送未実施だった実態）＋帰送＋gate。
- 記録 commit/push 複数（最新は本停止記録込み）＋`agents_pointer_check` 結果 OK を各ラウンドで確認。

**未完了（作業継続・順次実行）**:

- ~~新方式検証 probe: vm2（load@1）再投入・検証 (a)(b)(c)~~ → **完了（vm3 load@1 検証 FAIL 確定 → load 4200 フォールバック・実物根拠記録済・「load@1 検証 FAIL 確定」節参照）**。
- ~~候補B A/B 全 arm 新方式（ON1'→OFF1→ON2→OFF2 interleaved）~~ → **完了（全4arm PASS・judge2 exe・PHASE_TIMING OFF/INPUT_LOG=1・「全4arm 完了」節参照・失敗 ON'1（candb_j2on1）は判定不使用）**。
- ~~新方式決定論ゲート（state_checksum_compare ON arm 間/OFF arm 間/ON vs OFF cross）~~ → **完了（8/8 PASS・arm内 seat1vsseat2 ×4＋arm間 ONvsOFF ×4・mismatch=0・固定窓16496・「全4arm 完了」節参照）**。
- **DMA profiling run（dma_prof_vs2p1・17:27 JST 投入・judge2 exe・DMA_PROF=1・load 4200）実行中** → 完了後 **GS/DMA 削減 follow-up 候補記録**（効果見込み＋決定論リスク付き・実装しない）。

**判断待ち（ユーザー）**:

- 実行順序は既定どおり新方式検証 → 候補B A/B 全 arm → 決定論ゲート → DMA run（停止指示撤回により継続・ユーザー判断待ちではない）。
- ~~候補B の既定化（A/B 結果待ち）~~ → **決着（ユーザー決定 2026-12-19 17:26 JST）: 非既定化・env `PS2X_DISPATCH_FAST_MECH` 既定 OFF 維持・コード削除なし・追及実装（per-PC branch_pre span 分解）は開始しない（判断待ち）**。判断待ちから除外。詳細: `docs/ai/decisions/2026-12-19-candidate-b-fast-mech-not-default.md`。
- ~~GS/DMA 削減候補（①bookkeeping／②③host 効率）の実装着手／per-operation profiling~~ → **決着（ユーザー決定 2026-12-19 17:41 JST）: 追わない・候補①bookkeeping クローズ・per-operation profiling 開始しない**。判断待ちから除外。詳細: `docs/ai/decisions/2026-12-19-gs-dma-reduction-not-pursued.md`。DMA_PROF 計装（既定 OFF・observation-only）は観測ゲートとして残置・削減コード未実装のため削除不要。
- percentile 別run案（案A バッファ化 judge3／案B 集約モード）は**引き続きユーザー判断待ち**（未実施）。
- rollback loadState 計測（follow-up・掘り#1 推奨）は**ユーザー判断待ち**（per-load timing 計装＝コード変更要・未実施）。

### vm2 freeze と CD レジストリ制約（frame 1 load は実行不可・2026-12-19 実物＋コード）

**vm2（load@1）freeze 実物**: `[state-load] frame=1 ok=1 read_ms=9380` の直後から `sceCdRead unresolved LBN 0x109c7d sectors=271 (no mapped file and no configured CD image)` 無限反復・checksum 0・capture 0・両 runner Responding=False・CPU ほぼゼロ ⇒ freeze。ユーザー報告どおり。停止（killed=9・partial ログ判定不使用）。

**制約のコード実物**:

1. CD ファイルレジストリ `g_cdFilesByKey`（pseudo-LBN 写像・Support.h:20）は **guest 駆動の `registerCdFile`（CD.cpp:739・guest のファイル open stub から）でしか構築されない**。
2. レジストリは **GameState の capture/restore に含まれない**（`CdDebugSnapshot`（CD.cpp:225-258）は debug panel 専用（ps2_debug_panel.cpp:1832）＝状態転送経路に無い）。
3. 抽出 ISO は 2MB stub（4066 sectors）で、実イメージ fallback は高位 LBN（0x109c7d）を解決できない。
⇒ **charselect asset file の guest 登録（自然 charselect 進入時・~frame 4200）前に load すると解決不能 CD read spin = freeze**。frame 1 load は実行不可。`main.cpp:2636` の loadAt!=0 ガードも残る。

**回避方法（記録・未実施）**:

- (a) **load 4200 据え置き（採用・default へ戻済）**: title/menu を frame 4200 まで通常進行してから charselect 状態へ load。charselect 進入後の capture（4300）で PLAYER SELECT 証拠。
- (b) runner 改修案（ユーザー判断待ち）: CD レジストリを GameState に serialize/restore（または dump 時順序での pre-register を runner init に追加）。env ゲート＋決定論検証を要する runtime 変更で、本スコープでは実施しない。
- (c) 境界 probe（load 2000/3000/3600）: 登録完了 frame の実測探査。freeze 時 2 分 cap kill で探索可能だが、登録は charselect 進入時に完了するため 4200 未満での成立見込みは低い（未実施）。

**default 戻し（commit 対象）**: wrapper StateLoadAt 既定 1→4200（DESCRIPTION 含む）・f1/candb/dma 脚本 -StateLoadAt 4200＋capture 4300,4500,5600 へ戻し（パース 3/3 OK・Set-Content 使用のため BOM 無し・先頭バイト 35 32 100 = "# V" を実物確認）。

**ON1（旧方式）の判定可用性**: 新方式（load@1）が実行不可と確定したため、判定方式 = load 4200 に戻した。ON1 は probe on・FAST_MECH=1・load 4200・capture 4300/4500/5600 で実行済み＝**今後の arm と条件同一**（load 前の P1Input DOWN tap は load が state を上書きするため無効・"" arm と等価）⇒ **ON1 は ON arm 1 として判定に使用可**（撤回・判定不使用記録は superseded）。A/B は OFF1→ON2→OFF2 を逐次投入。

### shutdown dump 書き出し高速化＋CD レジストリ sidecar（2026-12-19 ユーザー指示・実装済）

**item 1 律速特定（実物）**: OFF1 は loop 終端（~14:51・vsyncs=21504）後、err log への dump 書き出しで ~4 分（14:55:21 最終 mtime）凍結＝loop 終端後の残り dump 線量 pc_time_top 48＋step-deep 計 206＋save-prof 群 ≈ 250 線が **1 線 ~1 秒**＝`std::cerr << ... << std::endl` の **per-line flush が律速**（CPU 低増分と整合・KI-46 の per-line flush 前例）。書き出しコード実物: `ps2_frame_prof.cpp:405-409` ほか per-line cerr。

**item 1 修正（ggpo_session.cpp・ observation-only・窓内挙動不変）**: shutdown dump 呼び出しブロック（save-prof/step-deep/pc_time/remainder/dma dump）を `std::ostringstream` へリダイレクトし、ブロック終了時に **1 回だけ flush**（rdbuf swap・content/ordering 不変・窓内（battle 中）の挙動・数値に影響しない＝shutdown 後のみ）。compile check: unity TU exit 0（cc_ggposession_build）。

**item 2 方式（sidecar・GameState codec 非変更）**: CD レジストリ `g_cdFilesByKey` は guest 駆動 registerCdFile 構築で GameState に転送されない（e4d02c0 実物）。**GameState codec を変更せず**、dump 時 env `PS2X_CD_REGISTRY_DUMP=1` で `<asset>.cdreg` sidecar（key|hostPath|size|baseLbn|sectors 行＋#nextPseudoLbn 行）を書き、load 時 env `PS2X_CD_REGISTRY_RESTORE=1` で **loadState 前に pre-register**（同一 pseudo-LBN 復元⇒解決可能）。既定 OFF＝従来経路。実装: Support.h  named namespace `ps2_stubs`（匿名 namespace のレジストリ参照可・main.cpp から呼べる形）＋main.cpp dump/load hook。compile check: main.cpp TU＋Support.h 参照 stub 全 TU＋unity＋link exit 0（cc_main_build・92s・ggpo_session は cc_ggposession_build 47s・いずれも数分ルール内）。

**検証計画（item 3・compile PASS 後）**: .114 host gate PASS 時のみ judge build 再投入（新 slug・.104 heavy build/Strata 停止なし）→ 新 exe で (a) `PS2X_CD_REGISTRY_DUMP=1` 済み asset 再取得（acquire run）→ (b) `PS2X_CD_REGISTRY_RESTORE=1`＋load 1 で freeze しない・capture で PLAYER SELECT・両 seat scene 遷移＋checksum 一致 → 決定論ゲート。経路不可なら実装と記録までで停止報告。

**A/B 比較可能性（item 4）**: 新 exe（item 1+2 含む）は ON1/OFF1/ON2 の exe（8:40 build・item 1+2 前）と**別バイナリ**＝strict に比較不能。item 1 は shutdown のみ・item 2 は env OFF で不発火だが、判定は exe 同一性が要件 ⇒ **新 exe で全 arm を interleaved に取り直す計画**（ON'1→OFF'1→ON'2→OFF'2・load 4200・probe on・FAST_MECH 0/1）。ON1/OFF1/ON2 は参考値扱い（判定不使用・記録は保全）。既定化はユーザー判断（自己判断しない）。

**ON2 完了・OFF2 見送り・per-run ノイズ観測（2026-12-19 15:0x）**: ON2（exit 0・8m26s・両 seat PASS・checksum 16504）完了。指示どおり停止せず完了まで実行。OFF2 は **judge2 build（新 exe）完了まで投入しない**（旧 exe arm は判定不採用品・runner が空いても無駄打ちを避ける）。参考数値の run 間ばらつき観測: battle dispatch avg_ns ON1 2111 / ON2 879 / OFF1 1077・branch_pre ns/branch ON1 83.1 / ON2 101.3 / OFF1 85.4＝**single-run per-PC metric は run 間 ±20-50% ばらつき**で、arm 判定には interleaved＋複数 sample＋exe 同一性が必要（現行の再実施計画と整合）。ON1/OFF1/ON2 の数値は参考値のみと確定。

### 計測条件統制の準備（2026-12-19 ユーザー指示・judge2 build 待ち・runner/vendor 非変更）

**item 1 checksum 比較器厳格化（tools/analysis/state_checksum_compare.py・commit 対象）**: 期待フレーム全数（battle 窓 0..expect-1）が両ログに連続して存在しなければ **FAIL（exit 1）**。mismatch は期待窓全体で判定（overlap 限定判定は廃止）。**expect 既定 = 固定窓 16496（ユーザー訂正 2026-12-19）**: 旧既定 min(max(on),max(off))+1 は両ログが同位置で欠くと窓が縮んで PASS し得たため、**脚本側で固定窓を既定化**（A/B 判定は引数なし固定窓運用・明示 expect_frames 引数で上書き可）。検証実物: ON1/OFF1 両 seat＋ON1/ON2 = exit 0（従来判定と一致）・片ログ欠損（frame 100-102）= exit 1・**両ログ同位置欠損（frame 500-502）= exit 1（on_missing=3 off_missing=3）**で FAIL。

**item 2 probe OFF 継承 env 除去（docs/ai/tmp/candb_ab_run.ps1・gitignore throwaway）**: OFF arm は probe/observation env 一覧（STEP_DEEP/FRAME_PROF/PERF_PROBE/SAVE_PROFILE/PERF_PC_TIME/FAST_MECH/REMAINDER_DELTA/REMAINDER_F1/DMA_PROF）を **明示 REMOVE**（親プロセス継承含め）。-DryRun 追加で arm 別 env map を出力。検証実物: FastMech 0 vs 1 の DryRun 差分 = **PS2X_DISPATCH_FAST_MECH のみ**（wrapper が -ProbeMode on の 5 probe env を両 arm へ設定するため対象 env の差分に収束）。

**item 3 run manifest 固定（tools/run/arm_run_manifest.ps1 新規・commit 対象）**: arm ごとに exe path+SHA256+size+mtime・asset path+SHA256+size・git main/vendor head・PS2X_* env 一覧・StateLoadAt・capture frames・開始時刻を 1 JSON へ記録（scratch/runs/<Slug>/run_manifest.json）。candb 脚本は wrapper 呼び出し前に自動実行（judge2 exe 到着後そのまま使用可）。selftest 実物: exe sha256 `32B64F20…`（judge exe 一致）・asset sha256 `10B085E0…`・git head 記録確認。

**item 4 per-PC battle-entry snapshot 設計記録（実装しない・次回 build 判断材料）**:
- **目的**: per-PC ns counter は現行プロセスマンマ（mark 付き battle 窓近似）で集計。battle entry（scene enum 0→2 trusted 遷移）時点の counter snapshot を取り、dump 時に **final − snapshot** で battle 窓のみの正確な差分集計とする。
- **変更箇所**: `ps2_frame_prof.cpp`（snapshot 配列 gPerfPcSnapshot[]＋capture 関数＋dump で差分出力）＋ scene 遷移 hook（main.cpp ggpo online loop の enum 0→2 trusted 判定 site で capture 呼び出し）。新規ファイルなし。
- **env ゲート**: `PS2X_PC_BATTLE_SNAPSHOT=1`（既定 OFF・OFF = 現行 mark ベース挙動そのまま）。
- **決定論影響**: observation-only（counter 読取のみ・state 変更なし・snapshot 読取は step ループ外）⇒ state hash 不変。nonimpedance は ON/OFF ゲートで検証。
- **検証方法**: (a) battle entry に snapshot 行をログ出力、(b) 差分整合（final − snapshot == dumped battle window 合計）、(c) env ON での決定論ゲート PASS、(d) mark ベースと snapshot ベースの battle 数値を同一 run で cross-check。

**item 5 save 数値の単位整理（換算式・同一窓同一分母）**:
- **定義**: 窓 frame 数 W = state-checksum overlap frame（現行 16496）。saveDelta 回数 n_save・branch 回数 n_branch は run ログから実測。
- **µs/save → ms/frame**: ms/frame = (avg_us/save × n_save / W) / 1000。**訂正（2026-12-19 ユーザー指摘・計算誤り）**: 旧記録の例「2993 × 0.900 / 1000 = 0.269」は **10 倍の計算誤り**。正しくは 2993 × 0.900 / 1000 = **2.693 ms/frame**（dev exe・saveDelta のみ・f-1 campaign の off3 実測）。出典ログ実数: off5 saveDelta avg_us=2593・off1（judge exe）avg_us=922。
- **従来記録 save ~1.2ms/frame との整合**: 従来基準 = judge exe の full+delta amortize（task 2026-12-16-perf-shortfall-candidates:819: saveFull 4403/9 ≈ 489µs/frame ＋ saveDelta 955 ≈ **1.44ms/frame** 級・本 campaign judge exe off1 = saveDelta 922×0.900/1000 = 0.83 ＋ saveFull 4420×0.100/1000 = 0.44 ⇒ **1.27ms/frame** で整合）。**dev exe の 2.693ms/frame は LTCG 無しの別 exe であり従来基準と比較不能**（exe 差で ~3 倍）。f-1 reject 結論は同一 exe（dev）内の OFF/ON 差（-335µs/save × 0.9 ≈ -0.30ms/frame） basis なので影響なし。
- **ns/branch → ms/frame**: ms/frame = (avg_ns/branch × n_branch / W) / 1e6。例: 810 ns/branch × (183744200/16496 ≈ 11139 branch/frame) / 1e6 = **9.02 ms/frame**（battle dispatch 全分・機構分は branch_pre のみで別算出）。
- **混同注意**: µs/save と ms/frame は「1 save あたり」と「1 frame あたり」。1 ms/frame = 1000 µs/frame。save/frame ≠ 1（n_save/W ≈ 0.9）なので avg_us をそのまま 1/1000 して ms/frame と呼ばない。
- 恒久判断: 周期checksum N=10 実装／GS/DMA 削減 follow-up（**2026-12-19 クローズ・追わない: decisions/2026-12-19-gs-dma-reduction-not-pursued.md**）／ホールパンチ外部テスト／コントローラ実装／配布パッケージ再作成／stall Phase 3 再開／AGENTS.md stale 参照（pcs2- vs pcsx2-・write-protected）修正。

### 性能指標集計の準備（2026-12-19 ユーザー指示・judge2 build 待ち・runner/vendor 非変更）

**集計脚本新規（tools/analysis/candb_arm_metrics_summary.py・commit 対象）**: candb 形式 A/B arm err log の shutdown サマリ行（[ggpo:timing] min/avg/max・[save-prof]・[step-prof]・[step-deep] pc_time/perf_phase/frame_prof_battle/rpc・[ggpo:event] code=1005・[online] 窓線・[ggpo:state-checksum] 行数）をパースし、item 5 の単位整理と同一換算式で ms/frame 化（**W=16496 固定窓・budget 16667µs/frame=60fps 名目・GGPO frame_delay=2 は入力遅延でペーシングに非関与**を出力に明示）。**次回 run ともそのまま再用可**: PS2X_GGPO_PHASE_TIMING=1（per-frame [ggpo:phase:adv]）または PS2X_ONLINE_INPUT_LOG=1（[ggpo:rollback] depth）が有効化されていれば脚本が p50/p95/p99・最大値・予算超過率・rollback 深度ヒストグラムを自動集計（**いずれもゲートはバイナリ実装済み・コード変更不要**）。py_compile PASS。

**集計結果（ON1/OFF1/ON2・参考値のみ・arm 判定不使用）**: 出力 = `scratch/candb_arm_metrics_20261219.txt`（+.json）。出典ログ = `scratch/candb_candb_{on1,off1,on2}_seat{1,2}_err.log`（judge exe build1・asset_vs2p_charselect_p2.bin・load 4200・battle entry 5505・loop end 22000）。**窓 = W 16496（frame 0..16495）・全換算の分母は共通**。

| arm | seat | step | saveBlend | deltaOnly | fullOnly | mechPre | dispAllIncl | tSync | rbEv |
|---|---|---|---|---|---|---|---|---|---|
| ON1 | 1 | 7.404 | 1.297 | 0.841 | 0.456 | 0.926 | 23.515 | 1 | 0 |
| ON1 | 2 | 7.363 | 1.297 | 0.841 | 0.455 | 0.957 | 10.346 | 5 | 0 |
| OFF1 | 1 | 7.019 | 1.272 | 0.830 | 0.442 | 0.951 | 11.995 | 6 | 0 |
| OFF1 | 2 | 7.023 | 1.272 | 0.831 | 0.441 | 0.942 | 10.861 | 1 | 0 |
| ON2 | 1 | 8.318 | 1.454 | 0.970 | 0.485 | 1.129 | 9.792 | 21 | 0 |
| ON2 | 2 | 8.331 | 1.452 | 0.969 | 0.483 | 1.110 | 10.146 | 38 | 0 |

（単位 ms/frame・tSync = timesync code=1005 イベント数・rbEv = [ggpo:rollback] イベント数（0 = 未計装）。換算式: step/save 系 = avg×n/W/1000・saveBlend = (full_n×full_avg + delta_n×delta_avg)/W/1000・mechPre = (branch_pre_ns/pre_samples)×(battle_n/W)/1e6・dispAllIncl = battle_avg_ns×battle_n/W/1e6（inclusive・機構分に非該当））
- **整合**: OFF1 saveBlend 1.272 = item 5 の 1.27（0.83+0.44）✓・mechPre ns/branch ON1 83.1/85.9・OFF1 85.4/84.5・ON2 101.3/99.6 = 従来記録（ON1 83.1／ON2 101.3／OFF1 85.4・seat1）と整合 ✓・dispAllIncl ON1 seat1 23.515 が outlier（avg_ns 2111・他 seat 879-1077）＝run 間ばらつき再確認。
- **予算位置（16667µs/frame 前提）**: step avg は全 seat 7.0-8.3ms で予算内（headroom 8.3-9.6ms）・max は全 seat で予算超過 ⇒ **超過率 ≥ 1/n**（ON1 seat1 step max 1.16s・OFF1 seat1 413ms・ON2 seat1 63ms）。**正確な超過率は現行ログでは取得不可**（下記 1・2）。
- **checksum 窓**: 全 seat unique 16496（0..16495）・window_ok=True。ON1 seat1 dups=6・ON2 seat1 dups=8 は **boot -phase artifact**（frame 3-8 の hash 相違・battle rollback ではない）。
- **timesync 観測**: ON2（21/38 イベント）は ON1（1/5）・OFF1（6/1）より peer stall 多い＝参考値のみ（判定不使用）。

**現行ログでは取得不可の指標（理由＋必要計装・実装はしない）**:
1. **p50/p95/p99（step/save/saveState/checksum/dispatch）**: 現行ログは min/avg/max の shutdown aggregate のみ保持（[ggpo:timing]・[save-prof]・[step-prof]）で、per-sample/per-frame 行が出力されていない ⇒ 事後に分布を再構成不能。**計装（コード変更不要・ゲートはバイナリ実装済み）**: `PS2X_GGPO_PHASE_TIMING=1` ＋ `PS2X_PHASE_TIMING_AGG_MS` 未設定/0 → per-frame `[ggpo:phase:adv] frame=.. addInput=.. syncInput=.. seatLog=.. step=.. advFrame=..`（µs・ggpo_session.cpp advanceFrame 経路）。脚本は行検出時に.percentile＋超過率を自動集計。**caveat**: phase:adv は GGPO session path の phase 分割のみをカバー — ループ全体 wall（session callback 外の render/GS 含む）の per-frame は未カバー → runner loop wall timestamp 行はコード変更必要（設計記録のみ・実装しない）。
2. **予算超過率（正確値）**: 上記同上（超過率は per-frame サンプルの 16667µs 超過比 — min/avg/max から導出不能）。現行ログで言えるのは avg headroom と max>budget ⇒ ≥1/n の bounded 記述のみ。計装 = 上記同上。
3. **rollback バースト（深度別再実行 frame 数・推定 ms）**: `[ggpo:rollback] seat=.. loaded=.. lastSaved=.. depth=..` 行は `PS2X_ONLINE_INPUT_LOG=1` ゲート背后で candb arm では未有効 ⇒ **深度データは現行ログに存在しない**。timesync code=1005 frames_ahead は peer stall 通知で **rollback ではない**（代替不可）。**計装（コード変更不要）**: `PS2X_ONLINE_INPUT_LOG=1` → [ggpo:rollback] depth 行（ggpo_session.cpp loadState 経路）— 脚本は検出時に深度ヒストグラム＋推定 ms を自動算出。推定 ms は depth × (load_avg + step_avg) の **proxy** — 現行 [ggpo:timing] load n=0..2 は rollback load が個別計時されないことを示す → per-load サンプルはコード変更必要（設計記録のみ・実装しない）。
4. **per-save/per-step 分布（save ヒストグラム）**: save-prof は average のみ・per-save µs 値は未ログ。shutdown 時 log2 histogram bucket 出力で簡潔な分布が取れる（コード変更必要・設計記録のみ・実装しない）。

**位置づけ**: 本節の数値はすべて**参考値**（ON1/OFF1/ON2 = 旧 judge exe build1・judge2 の新 exe と別バイナリ）であり **arm 判定には使用しない**（判定は新 exe interleaved campaign＋決定論ゲート基準・「A/B 比較可能性」節の再実施計画は変更なし）。build 完了通知到着時は本作業を中断し早期 load 検証 → 全 arm interleaved 再実施を優先する（ユーザー指示 2026-12-19）。

### 計測ゲート2件の有効化（2026-12-19 ユーザー指示・judge2 後全arm再実施に適用・runner/vendor 非変更）【superseded: PHASE_TIMING 判定arm OFF に変更 — 後節「ON'1 FAIL＋判断適用」参照】

**指示（ユーザー 2026-12-19）**: 次回arm（judge2新exeでの全arm interleaved再実施）で計測ゲート2件を有効化 — `PS2X_GGPO_PHASE_TIMING=1`（`PS2X_PHASE_TIMING_AGG_MS` 未設定または0で per-frame 行）＋ `PS2X_ONLINE_INPUT_LOG=1`。条件: 全arm・両seat同一＋manifest env一覧記録／OFF arm 除去対象に誤含めないこと確認／per-frame ログの影響（ログ量・step時間）が検証できる形／影響が判定を歪めるほど大きい場合は根拠示して報告＋判定用armと別runの案提示（自己判断の既定化・方針変更はしない）／arm完了後に集計脚本で p50/p95/p99・最大値・予算超過率・rollback深度ヒストグラム（窓と分母明記）／judge2 通知来たら早期load検証優先・本指示はその後の全arm再実施に適用。

**ゲート設定（docs/ai/tmp/candb_ab_run.ps1・gitignore throwaway・manifest呼び出し前に設定）**: `$env:PS2X_GGPO_PHASE_TIMING="1"`・`$env:PS2X_PHASE_TIMING_AGG_MS="0"`（明示0＝per-frame `[ggpo:phase:adv]` 行。ggpo_session.cpp は unset/空/0 のいずれも per-frame モード選択）・`$env:PS2X_ONLINE_INPUT_LOG="1"`（`[ggpo:rollback]` depth 行＋peer-stats バッファ約300フレームごと。checksum は wrapper `PS2X_ONLINE_OBS_CHECKSUM=1` 既有で行数不変・master ゲートでも重複なし）。FastMech 分岐前に設定＝**全arm・両seat同一**（wrapper probe_battle_run.ps1 は env 設定のみで除去なし → seat へ継承）。

**OFF arm 除去対象との切り分け（条件1・実物検証）**: ゲート3件は `$probeEnvNames`（除去対象9件: STEP_DEEP/FRAME_PROF/PERF_PROBE/SAVE_PROFILE/PERF_PC_TIME/FAST_MECH/REMAINDER_DELTA/REMAINDER_F1/DMA_PROF）に**含まれない**＝OFF arm の明示 REMOVE では消えない。**DryRun 実物**（docs/ai/tmp/dryrun_off.txt / dryrun_on.txt）: OFF arm = 除去9件全 `<unset>` ＋ ゲート3件 `=1/0/1 [gate]`・ON arm との差分 = **PS2X_DISPATCH_FAST_MECH のみ**（ゲート3件は両armで同一値）＝条件1充足。

**manifest 記録（条件1）**: `tools/run/arm_run_manifest.ps1` はプロセス env の `PS2X_*` 全件を走査して env 一覧に記録（実物 60-63行目）→ ゲート3件は candb 脚本の manifest 呼び出し（63行目）より前に設定するため **run_manifest.json の env 一覧へ自動記録**（脚本側変更なし・順序のみ確認）。

**ログ量影響の予測（条件2・実測ベース）**: per-seat ベースライン = err log **約1.11MB**（ON1/OFF1/ON2 実測・state-checksum 16.5k行主体）。ゲート追加予測: `[ggpo:phase:adv]` **約16.5k行/seat ≈ +1.6MB/seat**（per-frame cerr+endl＝state-checksum と同一書き出しパターン → per-frame ログI/O 約2倍）、`[ggpo:rollback]` はイベント駆動（現行ログ0行・実測不在）、`[ggpo:peer-stats]` 約55行/seat ≈ +6KB（**バッファ済み**・300フレームごと flush＝addendum 51/54 で per-frame cerr 律速（0.3 frame/s）は修正済み）。**step時間影響は予測不能なため実測で検証**（下記）。

**影響検証計画（条件2・未実施・arm完了後）**:
- **検証方法**: (a) 集計脚本が per-seat でログ量（err log bytes・phase:adv/rollback/peer-stats 行数）と step ms/frame（ggpo:timing＋phase:adv percentile）を報告（**脚本に追加済・commit aad8f34 後続**）→ ゲートarm間でログ量と step を対比。(b) ゲートなし参考（build1 ON1/OFF1/ON2・step 7.0-8.3ms・err log 1.11MB）との一階比較 — judge2 の in-window 等価性（item1=shutdown のみ・item2=env OFF 不発火）を根拠に概ね gate overhead＋exe 差≈0 と解釈。(c) 疑義時 = **同一exe・同一arm・ゲートOFF の control run 1本**で gate overhead を直接定量。
- **歪み判定基準**: ゲートarmの step がゲートなし参考を run 間ばらつき帯（±20-50%・前節観測）を超えて系統的に超過する場合、または arm 間rollback行数/ログ量に大幅差がある場合（例: FAST_MECH が rollback 挙動に影響しログ量差で overhead が arm 依存になる場合）は「判定を歪めるほど大きい」と報告。
- **分run案（提示のみ・自己判断で実行しない）**: 歪み確認時は (i) 判定用arm = ゲートOFF（従来条件・build1 参考と連続性）＋ (ii) 計測用run = ゲートON 別slug、の分離を提案。**既定化・方針変更はユーザー判断**（本節は適用準備まで・実行はjudge2後）。
- **common-mode 注記**: 全armゲートONにより、overhead が arm 非依存なら ON vs OFF 差は共通モードで相殺（arm判定への直接歪みは小さい）。歪みリスクは主としてログ量差（rollback 行数の arm 間差）＝上記 (b)/(c) で検出。

**arm完了後の集計（条件3）**: `tools/analysis/candb_arm_metrics_summary.py` がゲート行検出時に自動出力 — phase:adv の **p50/p95/p99・最大値・予算超過率**（total/step 別・budget 16667µs/frame=60fps名目）＋ **rollback 深度ヒストグラム**＋推定ms（depth×(load_avg+step_avg) proxy・caveat 記録済）。**窓と分母は出力に明記**: 窓 = W 16496（frame 0..16495・state-checksum 固定窓）／分母 = 換算式ごとの n（step n≈16.5k・save n≈16.5k・phase:adv n=窓内 frame 数）。phase:adv percentile は **GGPO session path の phase のみ**（ループ全体 wall の render/GS 含む per-frame は未カバー — 前節「取得不可」1 の caveat 従来）。

**検証・記録**: candb 脚本 DryRun 2回 exit 0（パース確認）／集計脚本 py_compile PASS＋既存6ログ回帰（既存数値不変・phAdv 列・log volume 行追加）／runner/vendor 非変更／pointer check・差分確認・commit+push は完了条件に従い実施（下記報告）。

### judge2 到着実物検証＋acquire 起動（load@1 sidecar 検証準備・2026-12-19・通知駆動）

**judge2 build 完了実物検証**: 通知2件（15:44 `_run` milestone・elapsed 0秒＝launcher elapsed／15:49 元 build slug・elapsed 39分38秒）＝同一 build（15:04:42 投入・remote 完了 15:43:19・polling せず detached stdout log で実確認）。完了判定＝exit 0＋ログ末尾＋成果物実物: `remote_state=done buildExit=0`・exe **57,335,808B・mtime 15:43:16**・**sha256 `0B0E2E205A22C0DDEF6173E6EF2C4A619860DC6A4106FEB387E30668460DD431`**・sidecar manifest_id `bdfb118f1e189287`（class release_ltcg・ltcg full・flagcheck PASS: /GL /LTCG arch:AVX2 fp:fast）・**vendor head `54c3a98af48adff2e0be7a3de296ec85c21bc90b`＝item1（shutdown dump バッファ化）＋item2（CD registry sidecar）込**・run-exe-gate **RELEASE_OK**（remote post-build 実施）・成果物帰送済（exe＋ps2EntryRunner.manifest.json＋build-manifests/main_release_ltcg_114_build.json・remote 側自動 copy・`run_artifact_missing=…run.log` は build-only のため正常）。LNK4088（/FORCE）warning は recipe 既知（build1 と同パターン・blocker ではない）。ローカル exe sha256＝manifest `exe.sha256` 一致を実物確認。

**acquire run 起動（sidecar 付き新 asset）**: slug `acq_judge2`（pid 7124・通知駆動・log `scratch/acq_judge2.log`・完了後に検証 run 投入・runner 直列）。acquire 脚本変更（docs/ai/tmp・gitignore・parse check OK）: envMap に **`PS2X_CD_REGISTRY_DUMP=1`** 追加（dump 時 `<DumpPath>.cdreg` 書込）＋証拠スロット `asset_acq_judge2_seat1` へ分離（capture dir/gs_cache/LogPrefix・**acq3 の旧証拠は保全**）。**新 asset = `scratch/runs/vs2p/asset_vs2p_charselect_p2_judge2.bin`**（旧 asset `asset_vs2p_charselect_p2.bin` sha `10B085E0…` は保全＝参考/旧方式互換）。短タップ×2（`3000:3015@DOWN|3060:3075@DOWN`）＝VS 2P 選択・dump 4200・target 6000・portBase 25510（acq3 と同一条件・ exe のみ judge2）。sidecar roundtrip 実装確認（Support.h ps2_stubs 実物）: `getCdRegistrySnapshot`＝全 entry（key/hostPath/sizeBytes/baseLbn/sectors・key sort）＋nextPseudoLbn 取得／`preRegisterCdFiles`＝emplace 登録＋nextPseudoLbn は raise-only（live が大きければ維持）。

**検証 run 準備（vm3_load1・acquire 完了通知後に起動）**: probe wrapper 直呼び（candb 脚本は load 4200＋旧 asset ハードコードのため不使用）・judge2 exe・`-StateLoadAt 1 -StateLoadPath <新asset>`・**`PS2X_CD_REGISTRY_RESTORE=1`**・ゲート2件（`PS2X_GGPO_PHASE_TIMING=1`＋`PS2X_PHASE_TIMING_AGG_MS=0`＋`PS2X_ONLINE_INPUT_LOG=1`）・**capture 300,9000**（設計意図310行: f300＝PLAYER SELECT 証拠・f9000＝battle HUD）・P1Input/P2Input ""（309行: 新方式では menu nav 不要・有害＝seat 既定 START nav chain）・target 22000・LogPrefixBase `vm3_load1`・run manifest（arm_run_manifest.ps1・RESTORE/ゲート env 記録）。**検証基準（5行目・315-316行）**: (a) f300 capture PLAYER SELECT・(b) 両 seat PASS（exit 0・session=1・loopend 22000・inBattle=1）・(c) seat1 vs seat2 checksum 一致（state_checksum_compare・固定窓 16496 ⊂ session 窓・load@1 では battle entry ~1306・session 窓 ~20694 frame）＋副次証拠: `[cd-reg] sidecar restored entries=N frame=1` 行・`sceCdRead unresolved` ゼロ・`[state-load] frame=1 ok=1`。checksum frame は **session 相対**（entry 5505 起点・22000-5505=16495 で実物整合）である点を窓解釈に明記。

**全arm再実施の load 方式＝ユーザー判断待ち（推奨付き）**: 記録contradiction — 377行目「全arm interleaved 再実施・**load 4200**」（load@1 到達不能前提で記述されたフォールバック時の記録）vs 設計意図306-316行「**新方式（load@1）**・全arm new method・365行目の 4200 戻しは『新方式が実行不可と確定した』条件付き」。検証 PASS は到達不能前提を解消する ⇒ 方式選択（4200 vs load@1）は 4 run＋判定比較可能性に影響する方針変更＝**ユーザー判断**（自己判断しない）。**推奨（理由付き）**: 検証 PASS＋新 asset の VS 2P 証拠（acq_judge2 capture）確認後なら **load@1** — 根拠: per-PC 窓の boot/menu 汚染が小さい（pre-load 窓 0）・session 窓が長い（~20694 vs 16495 frame）・設計意図（306-316行・commit 実装済）の復元。不利: 新方式は未検証（検証 run 次第）・新 asset 証拠依存・candb 脚本更新要（StateLoadAt 1・新 asset・capture 300,9000・RESTORE=1）。4200 の利点: 記録済計画どおり・旧 asset（検証済）使用可・脚本変更なし。

### load@1 検証 FAIL 確定＋sidecar 方式無効化（2026-12-19・acq_judge2＋vm3 実物）

**acq_judge2 結果（asset 取得は成功・sidecar は空）**: asset `asset_vs2p_charselect_p2_judge2.bin` 40,620,494B・**rdram hash `0x57e882c2989f671d`＝旧 asset/ON1 と一致**（guest 状態同一・決定論的再取得確認）・sha256 `B7EB71F7…C40B` ≠ 旧 `10B085E0…99E15`（ファイルバイトは相違＝非 guest-state メタデータ差・rdram は同一）。**sidecar `.cdreg` = 24B・`#nextPseudoLbn=1048576`（kCdPseudoLbnStart 既定値）のみ・entries=0** — dump 時点（frame 4200）で `g_cdFilesByKey` は空だった（`[cd-reg] sidecar dumped entries=0` 実物）。acquire run 自体は clean（natural boot・enum 0→1@4623・peer sync timeout は単一 seat のため想定内・dump は成立）。

**root cause 解析（実物コード＋ログ）**:
1. `g_cdFilesByKey` は **`sceCdSearchFile`（CD.cpp:739）経由でのみ populate** される。本ゲームは boot→charselect→battle 系で **sceCdSearchFile/registerCdFile を一度も呼ばない**（ON1 battle run: sceCdRead/unresolved/cd-reg/registerCdFile **0 行**・acquire run: 5501 まで CD 活動ゼロ）。よって registry は恒常的に空で、sidecar に復元すべきエントリが存在しない。
2. **`cdImage`（IoPaths）は runtime ソース全体で代入 sites ゼロ**（読み出し getCdImagePath のみ・setIoPaths は normalize のみ）＝「configured CD image」フォールバックは常に空。
3. ゆえに CD 読取は **両機構とも未解決**で、natural 進行では CD 読取自体が発生しない（ON1/acquire 実証）。
4. **e4d02c0 の diagnosis（「registry が GameState に転送されない → early load freeze」）は不完整**: registry は元から空（entry 0）＝「転漏」ではなく「ゲームが使用していない」。freeze は registry 欠如ではなく **frame-1 load 固有の artifact**（下記）。

**vm3 検証 run（load@1＋RESTORE=1・judge2 exe・短timeout 180s）＝FAIL 確定**:
- **sidecar restore 経路は安全実行**（新 judge2 コード動作確認）: `[cd-reg] sidecar restored entries=0 frame=1`（crash なし・0 entry 登録のみ）→ `[state-load] frame=1 ok=1 read_ms=64 load_ms=530 rdram=0x57e882c2989f671d`（load 成功・rdram 一致）。
- **freeze 実物確認（vm2 と同一）**: `[sceCdRead] unresolved request pc=0x29ac2c ra=0x29ac2c a0=0x109c7d a1=0x10f(271) a2=0x16ba500` ＋ `sceCdRead unresolved LBN 0x109c7d sectors=271 (no mapped file and no configured CD image)` **268 行無限反復**。
- 終端: seat1 exit=2（timeout kill）・seat2 killed・**session=0・loopend_frames=0**（battle 未到達）・wrapper exit=1・RESULT=FAIL。runner slot 解放確認（プロセス消滅）。

**機構（仮説・未確定）**: loadState は CPU 状態（`m_cpuContext = in.cpu`）含むほぼ完全復元（rdram/scratchpad/IOP RAM/GS VRAM+regs/VIF/DMA/EE timers/TLB/ioRegs/VU0+1 code&data&interpreter/codeRegions/transient/RPC+SIF+audio host/IOP subsystem/RNG/guest heap/EE scheduler・実物 ps2_runtime.cpp:6924-7040）。よって frame-1 load 後 guest は charselect 状態だが、**host 側 runtime context が frame 1（early boot）と frame 4200（natural 進行済）で異なる**ためゲームが natural 進行では発生しない CD 読取経路（0x29ac2c）に分岐する、が有力仮説。正確な機構は **Ghidra 解析（0x29ac2c の関数特定）＋ frame1 vs 4200 host-state diff** を要す（調査 detour・未実施）。

**判定**: **sidecar 方式（item 2）は目的（load@1 freeze 解決）に対して無効** — registry は空（ゲームが不使用）で復元するものが無く、freeze は registry 起因ではない。**load@1 は現行 asset 設計では到達不能**（frame-1 context 分岐・quick fix 不在・load frame は natural 進行点 ~4200 一致が必要で「早期」load は charselect asset と非両立）。**load@4200 は有効（ON1/OFF1/ON2 実証済・recorded fallback）**。item 2 のコード（sidecar dump/restore 経路）は安全動作を確認済み＝将来 registry を使うゲーム/経路には再応用可だが、本ゲーム本線では無効。

**全arm load 方式（ユーザー判断適用済・contradiction 整合済・2026-12-19）**: ユーザー判断（2026-12-19 07:0x）: 検証 PASS → 全arm load@1、**検証 FAIL → 4200フォールバック＋失敗の実物根拠添えて報告**。vm3 検証は **FAIL**（実物根拠: `sceCdRead unresolved LBN 0x109c7d sectors=271` freeze **268行**≠ゼロ・pc=0x29ac2c・session=0・loopend_frames=0・f300 capture 未到達・seat1 exit=2 timeout kill・完了通知 Result=FAIL 補強）⇒ **load 4200フォールバックを適用**。**記録 contradiction 整合（検証結果に准ず）**: 306-316行の設計意図（load@1 新方式）＝検証 FAILにより **superseded**（load@1 到達不能・sidecar 無効）／365行目のフォールバック条件（「新方式実行不可と確定」）＝**成立**／377行目「全arm再実施 load 4200」＝**現行方式**。よって全armは **load 4200** で interleaved 進行（judge2 exe・ゲート2件・manifest・旧 asset sha `10B085E0`・ON'1→OFF'1→ON'2→OFF'2）。per-PC 窓の boot/menu 汚染＝269行目 caveat 既知（arm 間共通モード・ON vs OFF 差は有効）。load@1 分岐調査＝任意 detour（**未着手**・ユーザーが望めば着手・Ghidra 0x29ac2c＋frame1 vs 4200 host-state diff）。

### ON'1 FAIL（PHASE_TIMING per-frame KI-46 slow mode）＋ゲート縮小判断の適用（2026-12-19・全arm interleaved 再実施へ）

**ON'1 run（candb_j2on1・ゲート2件 ON・load 4200・judge2 exe）＝FAIL**:
- **結果（実物）**: seat1 exit=2（timeout 900s kill）・seat2 exit=killed・**session=1・loopend_frames=0**・wrapper exit=1・RESULT=FAIL。判定不使用（記録は保全）。
- **進行実物**: session 進行は **frame 0..903 のみ**（phase:adv 904行・seat2 905行）＝900秒で ~900 frame ≈ **1 frame/秒**。capture f4300/4500/5600 は load 前後の自然進行・session 開始直後のもので session 進行とは別窓。peer-stats frame 5505..6404（session 相対 0..899）で整合。
- **root cause（実物）**: `PS2X_GGPO_PHASE_TIMING=1`＋`AGG_MS=0` の per-frame `[ggpo:phase:adv]` は **unbuffered `std::cerr<<…<<std::endl`**（ggpo_session.cpp ~855-875）→ **KI-46 slow mode（per-frame cerr+endl ~0.9-1秒/行・ki46_obs1-4 前例）**。904行 × ~1秒 ≈ 900秒 = timeout ちょうど。**phase 計測自体は正常**: step avg **14808.6µs**（n=904）・max 1.32s — wall ~1秒/frame の ~985ms 差は phase 外＝phase:adv 書き込み律速。**INPUT_LOG は犯人でない**: peer-stats はバッファ済み（kPeerStatsFlushEvery=300）・rollback 0行。
- **下流帰結**: ~1fps starved で ping_ms 505-1238・local_behind 31-75・`CONNECTION_INTERRUPTED(1006)/RESUMED(1007)` **各15行** — ゲート慢性の帰結であり回帰ではない。

**ユーザー判断（2026-12-19 16:5x JST・適用済）**: 判定armは **PHASE_TIMING OFF**・**INPUT_LOG=1 維持**。**全arm（ON'1 から）をこの条件で interleaved 再実施**。失敗した ON'1（candb_j2on1）は**判定に使用しない**。条件3件: (1) PHASE_TIMING 系 env の継承残存を明示除去＋DryRun で ON/OFF 差分=FAST_MECH のみ確認＋manifest 記録／(2) INPUT_LOG のログ量・step時間影響を arm 完了後に集計脚本で確認・歪みなら根拠付き報告／(3) p50/p95/p99・予算超過率は**判定armでは取得しない**・別run案を記録（実装・実行は判断待ち）。

**条件1 適用＋検証（実物）**:
- **脚本変更（docs/ai/tmp/candb_ab_run.ps1・gitignore throwaway）**: PHASE_TIMING 2変数の設定行を撤去し、**全arm（ON/OFF 両方）で `Remove-Item Env:` による明示除去**に変更（親プロセス/前arm からの継承を遮断）。`PS2X_ONLINE_INPUT_LOG="1"` は全arm 設定維持。manifest（arm_run_manifest.ps1 は env 一覧を自動記録）は **INPUT_LOG=1 を記録・PHASE_TIMING 系は不在=OFF 状態を記録**。前節（433行）のゲート設定は **superseded**（見出しに明記済）。
- **DryRun 実物（ON/OFF 両arm・exit 0）**: ON arm = `PS2X_DISPATCH_FAST_MECH=1`・`PS2X_GGPO_PHASE_TIMING=<unset>`・`PS2X_PHASE_TIMING_AGG_MS=<unset>`・`PS2X_ONLINE_INPUT_LOG=1`／OFF arm = 同値で FAST_MECH のみ `<unset>`。**ON/OFF 差分 = PS2X_DISPATCH_FAST_MECH のみ**（除去対象9件＋gate 3件の全行が同一）＝条件1充足。パース確認 OK。

**条件2（arm 完了後・未実施）**: 全arm完了後 `tools/analysis/candb_arm_metrics_summary.py` で per-seat の **err log bytes・rollback/peer-stats 行数・step ms/frame** を集計し、(a) INPUT_LOG ありの judge2 arm 間ばらつき、(b) build1 参考（err log ~1.11MB・step 7.0-8.3ms）との一階比較、(c) 疑義時は同一exe・ゲートOFF control run 1本で直接定量（歪み判定基準は447行に従う）。rollback 0行・peer-stats バッファ済み（~55行/seat）を踏まえると予測影響は小さいが、**実測で確認して報告**する。

**条件3（percentile 別run案・記録のみ・実装・実行は判断待ち）**: 判定armは PHASE_TIMING OFF のため **per-frame phase サンプル不存在 → p50/p95/p99・予算超過率は判定armでは取得しない**。別run案（未実施・ユーザー判断待ち）: **案A** = ggpo_session.cpp の phase:adv を KI-46 同方式**バッファ化**＋judge3 build＋PHASE_TIMING ON の計測用run（percentile を満たす唯一の実用経路・observation-only・~40分 build）／**案B** = 集約モード `AGG_MS>0`（`[ggpo:phase:agg]` バッファ済み・完走するが**per-frame percentile 不可**・窓平均のみ）。rollback 深度ヒストグラムは INPUT_LOG（バッファ済み）で判定arm内でも取得可能。

**ON'1 再run 起動（candb_j2on1b・interleaved 1本目）**: `background_build.ps1 start candb_j2on1b`（**16:59:53 JST**・pid=1800・seat1 pid=9544・seat2 pid=12552・log `scratch/candb_j2on1b.log`・status `scratch/candb_j2on1b.status`・manifest `scratch/runs/candb_j2on1b/run_manifest.json`）。条件: judge2 exe・load 4200・旧 asset・target 22000・timeout 900s・PHASE_TIMING 除去済・INPUT_LOG=1・FAST_MECH=1。完了通知後に実物確認（exit・session・loopend・manifest env）→ OFF'1（candb_j2off1）→ ON'2（candb_j2on2）→ OFF'2（candb_j2off2）を**逐次 interleaved** で投入（runner 同時1本・通知駆動・blocking wait 禁止）。

**ON'1b 結果（PASS・2026-12-19 17:04:54 JST 完了・elapsed 4分57秒）**:
- **完了実物確認（終了コードのみならず併記）**: seat1/seat2 とも **exit=0・session=1・loopend_frames=22000 => PASS**・RESULT=PASS・wrapper exit=0。err log seat1 **2,885,045B**／seat2 2,883,875B・mtime 17:04:54（elapsed と整合）・out log 19,777B×2・capture f4300/4500/5600 3点あり（243,701/244,176/454,059B）・seat1 err 末尾 = step-deep shutdown サマリ（正常終端）。manifest 実物: env = `FAST_MECH=1`＋`INPUT_LOG=1`＋capture 2件のみ・**PHASE_TIMING 系不在**（除去=OFF 状態を記録）・exe sha `0B0E2E20…`・asset sha `10B085E0…`・vendor head `54c3a98`・state_load_at=4200。
- **slow mode 消失確認**: peer-stats frame 進行は ping_ms 15-22・local_behind 1-4（失敗時 505-1238/31-75 と別物）・22000 frame 完走 = PHASE_TIMING 除去で KI-46 律速が解消された実証。
- **集計脚本素点（条件2 早期信号・参考のみ）**: step **7.673/7.656 ms/frame**（参考帯 7.0-8.3 内）・saveBlend **1.288**（両seat）・mechPre **0.933/0.924**・timesync イベント s1=12/s2=3（frames_ahead 3-5・参考帯内）・checksum 16496 行 unique dups=0 window_ok。**rollback 0 行** — 脚本の「INPUT_LOG not set」注記は脚本側の推定であり、manifest で INPUT_LOG=1 を実物確認済 ⇒ 正解釈は「**ゲート有効・rollback イベントゼロ**」（phase:adv 不在は PHASE_TIMING OFF で設計どおり）。
- **ログ量（条件2 早期信号）**: err log **2.885MB/seat** = 参考（build1・INPUT_LOG なし ~1.11MB）比 **+1.78MB** — 内訳は `[ggpo:peer-stats]` **16,495 行/seat（1行/frame・バッファ済み・300フレームごと flush）**≈108B/行。step 時間は参考帯内で INPUT_LOG の律速兆候なし（formal 判定は全arm完了後の集計で）。

**OFF'1 起動（candb_j2off1・interleaved 2本目・17:06 JST）**: `background_build.ps1 start candb_j2off1`（pid=6240・seat1 pid=2976・seat2 pid=17676）。manifest 実物: env = `INPUT_LOG=1`＋capture 2件のみ・**FAST_MECH 不在（OFF arm 正确）・PHASE_TIMING 系不在**。完了通知後に実物確認 → ON'2（candb_j2on2）へ。

**OFF'1 結果（PASS・2026-12-19 17:10:08 JST 完了・elapsed 4分27秒）**:
- **完了実物確認**: seat1/seat2 **exit=0・session=1・loopend_frames=22000 => PASS**・RESULT=PASS・wrapper exit=0。err log seat1 **2,888,552B**／seat2 2,889,635B・mtime 17:10:08（起動 17:05:41＋4:27 整合）・out log 19,783B×2・capture f4300/4500/5600 3点（243,701/244,176/454,059B = **ON'1b とバイト同一サイズ**）・末尾 step-deep shutdown サマリ。
- **集計（参考のみ・判定は全arm後）**: step **6.406/6.439 ms/frame**・saveBlend **1.135/1.137**・mechPre **0.862/0.870**・battle dispatch 6.693/7.642・timesync s1=18/s2=16（frames_ahead 3-8・peer caught up 5/1）・checksum s1 16496 unique dups=0／s2 dups=6（boot artifact・window_ok=True）。
- **rollback 深度行 初取得（条件3 関連の実証）**: seat2 **[ggpo:rollback] 1 event・depth_hist={6:1}・total_resim=6・est_ms(proxy)=71.7** — INPUT_LOG ゲートで rollback depth 計装が実働（ON'1b は 0 event）。seat1 は 0 event。
- **ON'1b vs OFF'1 参考対比（1ペア目・noise 大・判定せず）**: step ON 7.67/7.66 vs OFF 6.41/6.44（ON +20% 方向・参考帯外 BELOW 側）・saveBlend 1.288 vs 1.135・mechPre 0.93/0.92 vs 0.86/0.87・tSync 12/3 vs 18/16。**FAST_MECH=1 が遅い方向の信号あるが単ペア＋run 間ばらつき（±20-50%）で結論不可** — ON'2/OFF'2 2ペア目で再確認（判定は全arm完了後・決定論ゲート併用）。
- **ログ量（条件2）**: err log 2.889MB/seat = ON'1b（2.885MB）とほぼ同一（peer-stats 16,495行/seat 共通・rollback +1行 negligible）→ INPUT_LOG のログ量影響は arm 間共通モードで ON/OFF 差なし。

**ON'2 起動（candb_j2on2・interleaved 3本目・17:11 JST）**: `background_build.ps1 start candb_j2on2`（pid=7716・seat1 pid=18884・seat2 pid=14144）。manifest 実物: env = `FAST_MECH=1`＋`INPUT_LOG=1`＋capture 2件・**PHASE_TIMING 系不在**。完了通知後に実物確認 → OFF'2（candb_j2off2）へ。

**ON'2 結果（PASS・2026-12-19 17:14:43 JST 完了・elapsed 約3分50秒・Strata 再起動と無関係に完走）**:
- **完了実物確認（自前確認・通知待ちでなし）**: status `exit:0`・seat1/seat2 **exit=0・session=1・loopend_frames=22000 => PASS**・RESULT=PASS・wrapper exit=0・プロセス消滅確認。err log seat1 **2,881,199B**／seat2 2,882,359B・mtime 17:14:43・out log 19,777/19,782B・capture f4300/4500/5600（243,701/244,176/454,059B = **ON'1b/OFF'1 とバイト同一サイズ**）・末尾 step-deep shutdown サマリ。ack 済（already-recorded・通知 ledger 済）。
- **集計（参考のみ）**: step **6.818/6.816 ms/frame**・saveBlend **1.242/1.247**・mechPre **0.879/0.867**・battle dispatch 7.807/9.046・timesync 5/5（frames_ahead 3・peer caught up 3/2）・checksum window_ok（dups 0/8 boot artifact）・**rollback s1=0・s2=2 event（depth_hist={2:1,6:1}・total_resim=8・est 107.0ms proxy）**。
- **arm 間ばらつき観測（参考対比・判定せず）**: step ON'1b 7.67/7.66 vs **ON'2 6.82/6.82**（同 ON 種別で ~0.85ms 差）vs OFF'1 6.41/6.44 → **run 間ばらつきが ON-OFF 差（+20%方向）と同オーダー**である証拠 strengthens「単ペアで結論不可」。2ペア目（ON'2 vs OFF'2）＋全arm完了後の formal 集計で判断。
- **ログ量（条件2）**: 2.88MB/seat = ON'1b/OFF'1 と同一帯（peer-stats 16,495行/seat・rollback +2行 negligible）→ common mode 確認継続。

**OFF'2 起動（candb_j2off2・interleaved 4本目・最終arm・17:16 JST）**: `background_build.ps1 start candb_j2off2`（pid=7772・seat1 pid=8100・seat2 pid=3900）。manifest 実物: env = `INPUT_LOG=1`＋capture 2件のみ・**FAST_MECH 不在（OFF arm 正确）・PHASE_TIMING 系不在**。完了通知後に実物確認 → **全4arm完了後: 決定論ゲート（state_checksum_compare・固定窓16496・seat1vsseat2＋ONvsOFF ペア）→ 指標集計 formal（2ペア）→ INPUT_LOG 影響 formal 検証**へ。

### 全4arm 完了＋決定論ゲート 8/8 PASS＋formal 指標集計＋条件2 formal 検証（2026-12-19 17:2x・judge2 再実施の集約記録）

**OFF'2 結果（PASS・17:19:46 JST 完了・elapsed 4分15秒）**: status `exit:0`・seat1/seat2 **exit=0・session=1・loopend_frames=22000 => PASS**・RESULT=PASS・wrapper exit=0。err log seat1 **2,886,311B**／seat2 2,885,631B・mtime 17:19:46（起動 17:15:31＋4:15 整合）・out log 19,777/19,782B・capture 3点（243,701/244,176/454,059B = **全arm バイト同一サイズ**）・末尾 step-deep shutdown サマリ。集計（参考）: step **6.686/6.662**・saveBlend 1.175/1.173・mechPre 0.903/0.915・timesync 10/13・rollback s1=1（depth 6・est 79.9ms）/s2=0・checksum window_ok。**全4arm（ON'1b/OFF'1/ON'2/OFF'2）PASS 完了**。

**決定論ゲート（state_checksum_compare・固定窓16496・8/8 全 PASS）**:
- **arm 内 seat1 vs seat2**（実行内決定論・両 peer 一致）: ON'1b／OFF'1／ON'2／OFF'2 とも **mismatch=0・state_hash_match=1・全窓16496 frame 一致**。
- **arm 間 ON vs OFF**（FAST_MECH 挙動中立性・2ペア×2seat）: pair1（ON'1b vs OFF'1）s1/s2・pair2（ON'2 vs OFF'2）s1/s2 とも **mismatch=0・state_hash_match=1・全窓16496 frame 一致**。
- ⇒ **FAST_MECH は状態列として挙動中立**（ON/OFF arm 間で rdram 状態列が完全一致）＋各 run の座席間決定論確認。決定論ゲート（task 191行目の検証基準）充足。

**formal 指標集計（参考のみ・8ログ・W=16496・budget 16667µs/frame・判定は以下分析参照）**:

| arm | seat | step ms/frame | saveBlend | mechPre | tSync | rbEv |
|---|---|---|---|---|---|---|
| ON'1b | 1/2 | 7.673/7.656 | 1.288/1.288 | 0.933/0.924 | 12/3 | 0/0 |
| OFF'1 | 1/2 | 6.406/6.439 | 1.135/1.137 | 0.862/0.870 | 18/16 | 0/1 |
| ON'2 | 1/2 | 6.818/6.816 | 1.242/1.247 | 0.879/0.867 | 5/5 | 0/2 |
| OFF'2 | 1/2 | 6.686/6.662 | 1.175/1.173 | 0.903/0.915 | 10/13 | 1/0 |

- **step 2ペア対比**: pair1 ON 7.67/7.66 vs OFF 6.41/6.44（ON **+1.25ms 遅い方向**）・pair2 ON 6.82/6.82 vs OFF 6.69/6.66（ON **+0.14ms 遅い方向**）→ **削減は観測されず**（両ペアとも ON が同等〜遅い）。同 arm 種別の run 間ばらつき: ON'1b 7.67 vs ON'2 6.82 = **0.85ms ≥ ON-OFF 差** → N=2ペアでは分解不能（ノイズフロア以上.effect 不在）。
- **mechPre（branch_pre＝機構分の直接計測・pc_time sampled）**: 全arm **0.862-0.933 ms/frame** ≈ 元 probe 実測（0.893-0.901・167行目）— **ON/OFF 差なし**（pair1 ON 高い・pair2 ON 低い＝矛盾＝noise 支配）。ns/branch 77.4-83.8 も同結論。**FAST_MECH=1 で機構分コストが低下した形跡なし**。
- **saveBlend**: ON が一貫して高い（pair1 +0.15・pair2 +0.07ms）— 幅 Small・2ペアで断言不可（記録のみ・機構と save の因果既知なし）。
- **dispAll（battle dispatch inclusive）**: 6.7-16.1 ms/frame 大変動（ON1B_s1=16.1 outlier）— sampled/inclusive・semantics 未確認・**判定不使用**（脚本自身 caveat 192行目趣旨どおり）。
- **timesync/rollback**: ON/OFF パターンなし（rollback 散発 0-2 event/arm・depth {2,6}・est 72-107ms proxy・INPUT_LOG 実働確認）。

**条件2 formal 検証（INPUT_LOG 影響・判定歪みなし）**:
- **ログ量**: 全arm ~2.88MB/seat（peer-stats **16,495行/seat 共通**・rollback 0-2行 negligible・phase:adv 0行=PHASE_TIMING OFF）= build1 参考（~1.11MB）比 +1.78MB/seat だが **arm 共通モード（ON/OFF 差なし）→ arm 依存歪みなし**。
- **step 時間**: 全arm 6.4-7.7ms 帯 = build1 参考（7.0-8.3ms）と同オーダー・ INPUT_LOG による系統的膨張の兆候なし（peer-stats バッファ済み・300フレームごと flush）。
- ⇒ **INPUT_LOG の判定歪みは検証されず（条件2の「歪むほど大きい」条発動せず・本節が検証記録）**。

**判定分析（A/B 設計192行目「実測削減と検証済み上限の整合」に従う）**:
- **実測削減（≈0・ノイズ帯）<< 検証済み上限 0.897ms/frame** → 設計の残差切り分け条項が発動。
- **機構分再計測（arm 内付 pc_time branch_pre＝mechPre）は低下なし** → 除去した部分（diag ring push＋2回目 slot 解決＋lookupFunction 間接参照・実装記録184行目）は branch_pre span 中で**無視できる割合**であり、span は残差コスト（cached bool 検査・dense slot 解決のメモリ読出・call overhead・branch mispredict）支配。上限 0.897 は「機構分**全排除**の上限」であり実装可能分ではない（設計192行目原文どおり・矛盾なし）。
- **fast path 発火の直接ログ証拠なし**（env manifest のみ・ON arm に missing-function error 不在で ring push 空欠観察も不能）— 追及する場合の次工程は **per-PC branch_pre span 分解**（follow-up・未実施）。
- **推奨（判断はユーザー・自己判断しない）**: **候補B は既定化しない**（実測 benefit 不在・remainder-delta 先例「無益なら非既定化」整合・env ゲート既定 OFF 維持）。 pursuit する場合: (a) per-PC branch_pre span 分解で残差を切り分け（除去可能割合の実測）、(b) N 増やして step 統計力向上 — ただし mechPre に信号なしのため同計測の run 増で benefit が現れる可能性は低い。**既定化/reject はユーザー判断待ち（344行目の判断待ち項目）**。

**条件3（percentile・記録のみ・実装・実行は判断待ち）**: 判定armは PHASE_TIMING OFF のため **per-frame サンプル不存在 → p50/p95/p99・予算超過率は判定armでは取得しない**（ユーザー判断どおり）。別run案: **案A** = ggpo_session.cpp の phase:adv を KI-46 同方式バッファ化＋judge3 build＋計測用run（percentile を満たす唯一の実用経路・observation-only・~40分 .114 build＋host gate）／**案B** = 集約モード `AGG_MS>0`（`[ggpo:phase:agg]` バッファ済み・完走するが per-frame percentile 不可・窓平均のみ）。**rollback 深度ヒストグラムは判定arm内で INPUT_LOG により取得済**（4arm 合計 4 event・depth {2,6}・est 72-107ms proxy・上表 rbEv 列）。

**次工程（実行順序343行目どおり）**: **DMA profiling run**（`PS2X_DMA_PROF`・実装＋compile check 済326行目・run 未実施・load 4200 現行方式）→ GS/DMA 削減 follow-up 候補記録（効果見込み＋決定論リスク付き・実装しない・339行目）。候補B 既定化＝**決着（非既定・decisions/2026-12-19-candidate-b-fast-mech-not-default.md・後述）**。percentile 別run案＝ユーザー判断待ち。

### DMA profiling run 起動＋judge2 exe 使用可否実物再確認（2026-12-19 17:27 JST・ユーザー指示「判断待ちで止まらず次工程へ」）

**ユーザー判断（2026-12-19 17:2x）**: 候補B 既定化/reject＋percentile 別run案は**ユーザー判断待ちのまま・既定 OFF 維持**（追及実装＝per-PC branch_pre span 分解は**着手しない**）。次工程の **DMA profiling run へ進行**＋GS/DMA 削減 follow-up 候補を効果見込み・決定論リスク付きで記録（**候補の実装はしない**）。【更新 2026-12-19 17:2x 後: 候補B 既定化は**決着（非既定・decisions/2026-12-19-candidate-b-fast-mech-not-default.md）**・percentile 別run案は引き続き判断待ち】

**judge2 exe 使用可否 実物再確認（前提の再検証・全項目 PASS）**:
- **exe 実物**: `scratch/build/PS2Recomp_unified_release_ltcg_114/ps2xRuntime/Release/ps2EntryRunner.exe`・57,335,808B・mtime 2026-12-19 15:43:16・sha256 `0B0E2E205A22C0DDEF6173E6EF2C4A619860DC6A4106FEB387E30668460DD431`（judge2 一致）。
- **sidecar manifest（`ps2EntryRunner.manifest.json`・2797B）**: slug `main_release_ltcg_114_build`・vendor head `54c3a98af48adff2e0be7a3de296ec85c21bc90b`・build_type Release・cxx `/GL /Gy /Gw /fp:fast /arch:AVX2`・linker `/LTCG`・flagcheck（/GL・/LTCG・arch:AVX2・fp:fast・ltcg_mode full）在り → **release LTCG exe**（run-exe gate RELEASE_OK 帯・dev exe 性能比較禁止規則充足）。
- **DMA_PROF ゲート包含**: commit `18ecd51`（PS2X_DMA_PROF ペイロード分解 probe）は judge2 head `54c3a98` の**祖先**（`git merge-base --is-ancestor` = True）＋ head でゲートコード実在（`ps2_memory.cpp:30-63,2253-2507`・`Support.h`・`ggpo_session.cpp`）。
- **runner 空き**: ps2EntryRunner プロセス不在・ポート 25500/25501 空。
- ⇒ **judge2 exe で DMA profiling run 実施可能**（DMA_PROF ゲート包含・release exe・runner 空き）。

**DMA profiling run 起動（dma_prof_vs2p1・17:27 JST）**: `background_build.ps1 start dma_prof_vs2p1 -Command "…dma_prof_run.ps1 -Slug dma_prof_vs2p1 -ExePath <judge2>"`（pid=8252・seat1 pid=5016・seat2 pid=18036・log `scratch/dma_prof_vs2p1.log`・status `scratch/dma_prof_vs2p1.status`）。**条件（実物確認）**: exe=judge2（`devExe=False`・wrapper log 確認）・state-load=charselect asset **4200**（VS 2P）・`PS2X_DMA_PROF=1`・**ProbeMode off**（wrapper 確認: obs-checksum=ON は両モード・probe env のみ inert・DMA_PROF は独立ゲート）・target 22000・timeout 900s・capture 4300/4500/5600。**初動 healthy**: capture f4300/f4500 取得（result=1）・scene-trace frame 4627 enum=1 進行中。
- **DMA_PROF 出力方式（実装実物・ps2_memory.cpp）**: **shutdown dump**（run 中 0 行・完了時 `[dma-prof] calls=…` 集計1行）— カウンタ = submit/process/gif/vif ペイロード分解 ns（dmaT0→T1 submit・T1→T2 gif・T3→T4 vif・T0→T4 process・`ps2_dma_prof::enabled()` = `getenv("PS2X_DMA_PROF")!=nullptr` cached static・observation-only・セマンティック不変）。⇒ **候補記録は run 完了（shutdown dump）後**に breakdown データで実施。
- **完了後工程（通知駆動）**: 完了実物確認（exit/session/loopend・`[dma-prof]` breakdown 行）→ **GS/DMA 削減 follow-up 候補記録**（効果見込み ms/frame＋決定論リスク付き・**実装しない**・339行目）→ 正典入口整合（結果・判断・状態変化）→ pointer check → commit+push（ソース必須・今回ソース変更なし＝docs のみ）→ 報告（完了件数/総数）。

### 候補B 非既定化 決定の適用＋正典整合（2026-12-19 17:26 JST ユーザー決定・判断待ちから除外）

**ユーザー決定（2026-12-19 17:26 JST）**: **候補B（dispatch 機構分 `PS2X_DISPATCH_FAST_MECH`）は非既定化・env 既定 OFF 維持**。理由: 全4arm 実測で削減が観測されず（step 2ペアとも ON 同等〜遅い: pair1 ON 7.67/7.66 vs OFF 6.41/6.44・pair2 ON 6.82/6.82 vs OFF 6.69/6.66・mechPre ON/OFF 差なし 0.86-0.93≈元 probe 0.89-0.90・実測削減 ≈0 << 上限 0.897ms/frame）、決定論ゲート 8/8 PASS で挙動中立ではあるが**既定 ON にする benefit がない**。

**適用（正典入口整合・本ターン）**:
- **decisions 新規**: `docs/ai/decisions/2026-12-19-candidate-b-fast-mech-not-default.md`（決定・理由4項目・影響と関連記録・再判断条件・remainder-delta 先例整合）。
- **task file**: §判断待ち「候補B の既定化」＝**決着（非既定）として除外マーク＋decision 参照**／§未完了リスト 336-338（新方式検証・A/B全arm・決定論ゲート）＝完了マーク・339（DMA run）＝実行中／DMA 起動節の判断待ち言及＝更新済。
- **current-task.tsv**: task_manager 経由で更新（候補B 決定済み・percentile のみ判断待ち・DMA run 実行中）。
- **backlog**: 候補B 既定化の該当項目なし（grep 確認済・「朝の判断材料」は候補#1 等別候補）→ **更新不要**。
- **コード**: 削除しない（指示なし・vendor `c1347b7` env opt-in 経路として残置・rollback = env OFF で即復元）。
- **追及実装**: per-PC branch_pre span 分解は**開始しない**（ユーザー判断待ち・mechPre に信号なしのため同計測 run 増での benefit 出現は低可能性）。

**判断待ちの残（本決定でも不変）**: **percentile 別run案**（案A phase:adv バッファ化＋judge3 build／案B 集約モード AGG_MS>0）＝引き続きユーザー判断待ち・未実施。**DMA run 完了後の GS/DMA 削減 follow-up 候補記録**は実行中指示どおり進行（判断待ちではない・DMA run 完了後）。

**DMA profiling run の継続（20261219-172448 参照・判断待ちで止まらず）**: `dma_prof_vs2p1` は実行中（17:27 JST 起動・judge2 exe・DMA_PROF=1・load 4200・通知駆動）。完了通知後に GS/DMA 削減候補記録＋正典整合＋commit/push を実施（上記「完了後工程」どおり）。

### DMA profiling run 結果＋GS/DMA 削減 follow-up 候補記録（2026-12-19 17:31 JST 完了・候補実装なし）

**完了実物確認（終了コードのみならず併記）**: status `exit:0`・seat1/seat2 **exit=0・session=1・loopend_frames=22000 => PASS**・RESULT=PASS・wrapper exit=0・ack 済（already-recorded・自前確認）。err log seat1 **1,099,540B**／seat2 1,099,095B・mtime 17:31:09（起動 17:27:06＋~4分 整合・ProbeMode off のため arm の 2.88MB より小型＝probe/peer-stats 行なし）・out log・capture f4300/4500/5600（243,701/244,176/454,059B = **全arm バイト同一サイズ**）・`[dma-prof]` shutdown dump 取得（ggpo_session.cpp:1603 呼出）。

**DMA breakdown 実測（`[dma-prof]`・W=16496・calls=16476 ≈1 call/frame・両seat 一致）**:

| セグメント | seat1 total | seat1 ms/frame | seat2 ms/frame | submit 比 | 正体（実装実物） |
|---|---|---|---|---|---|
| **submit（全体）** | 28.54s | **1.730** | 1.721 | 100% | submitDmaSend 全体（SubmitGuard RAII・Support.h:1424） |
| bookkeeping | 11.30s | **0.685** | 0.682 | 39.6% | submit-process＝チャネルレジスタ bookkeeping（事前 setup 1430-1463: reg 読出/channelBase 解決/toDmaPhys/CHCR 読/QWC 正規化/QWC・MADR・TADR・CHCR 書込＋事後 1466+: consumeCompletedDmacCauses/CHCR 読） |
| **process（コア）** | 17.24s | **1.045** | 1.039 | 60.4% | processPendingTransfers（dmaT0→T4・Support.h:1464/1546 呼出） |
| gif | 13.02s | **0.789** | 0.789 | 45.6% | GIF パケット転送ループ（submitGifPacket・T1→T2） |
| vif | 4.21s | **0.255** | 0.249 | 14.7% | VIF 処理（VU0 code/data・T3→T4） |
| loop_other | 9,311µs | ~0.0006 | ~0.0005 | ~0% | process-gif-vif（GIF QWC 観測＋gap・negligible） |

- **avg_submit = 1732/1723 µs/call**（~1.73ms/call・既知「sceDmaSend inclusive ≈1.6ms/call」（147行目）と整合）。
- **DMA submit は step 比 ≈26%**（1.73 / step ~6.7ms/frame・arm 実測帯）。
- 両seat 一致（submit 1.730 vs 1.721・bookkeeping 0.685 vs 0.682・gif 0.789 vs 0.789・vif 0.255 vs 0.249）＝決定論的整合（breakdown は seat 非依存）。

**GS/DMA 削減 follow-up 候補（効果見込み＋決定論リスク付き・実装しない・ユーザー判断待ち）**:

1. **候補① submitDmaSend bookkeeping .overhead（0.685 ms/frame・DMA submit の 39.6%・step の ~10%）** — **主目標**。
   - **内容**: processPendingTransfers コアの外のチャネルレジスタ bookkeeping（事前: chanArg/payloadArg/countArg 読出・resolveDmaChannelBase・toDmaPhys・CHCR 読・normalizeQwcFromArg・QWC/MADR/TADR/CHCR IO レジスタ書込／事後: consumeCompletedDmacCauses・CHCR 読・完了処理）。
   - **決定論リスク: 低〜中** — host 側計算部（channelBase 解決・toDmaPhys・QWC 正規化）は guest 不変だが、**IO レジスタ書込（QWC/MADR/TADR/CHCR）と consumeCompletedDmacCauses は guest 観測可能な DMA チャネル状態**＝除去/スキップは観測可能状態を変え得る。各除去操作は **guest 観測可能 DMA 状態不変の検証が必須**（FAST_MECH の挙動中立確認と同等以上の精査・FAST_MECH は slot 解決重複排除のみで IO 書込不変だったのに対し、bookkeeping は IO 書込に直接触れる）。
   - **効果見込み**: **上限 ~0.685 ms/frame**（bookkeeping 全排除の上限・現実には一部 — channelBase 解決キャッシュ・IO 書込バッチ化・完了処理集約等）。
   - **follow-up**: guest 観測可能 DMA チャネル状態を変えずに除去可能な bookkeeping 操作の特定（静的解析＋決定論ゲート必須）。
2. **候補② gif パケット host 処理効率（0.789 ms/frame の host 側一部・45.6%）** — **ペイロード量削減は非推奨**。
   - **内容**: submitGifPacket 転送ループ（GIF パケットの GS への copy/queue）。
   - **ペイロード量削減（GIF データ量減）: 決定論リスク高** — GS 入力変化 → 描画/ゲーム状態変化＋GS セマンティクス（low-FPS 制約線）に直接触れる。**決定論ゲート＋GS 解析なしでは非推奨**。
   - **host 処理効率（copy/queue  オーバーヘッド削減・ペイロード不変）: 低リスク・効果限定的**（copy は本質的に必要・gifNs は主として copy/queue 自体）。
3. **候補③ vif 処理 host 効率（0.255 ms/frame の host 側一部・14.7%）** — 候補② と同構造。
   - **ペイロード量削減（VU0 code/data）: 決定論リスク高**（VU 入力変化 → 挙動変化）。**host 処理効率: 低リスク・効果限定的**。

**総合評価**: DMA submit 1.73 ms/frame（step ~26%）のうち、**安全な削減余地は主として bookkeeping（0.685 ms/frame・上限・低〜中リスク・IO 書込精査必須）**。gif/vif ペイロード（1.045 ms/frame・60.4%）は **ゲーム駆動（high risk）** で、量削減は GS/VU セマンティクス変化 → 非推奨（決定論ゲート＋解析なしでは）。**大きな安全削減は一見せず** — 現実的なheadroom は bookkeeping 部（上限 0.685・現実にはより小さい）＋限定的な host 効率。**候補の実装はしない**（ユーザー判断待ち・本記録は follow-up 候補の特定まで）。

**判断待ち（残・本記録でも不変）**: GS/DMA 削減候補（①bookkeeping／②③host 効率）の実装着手はユーザー判断待ち。**percentile 別run案**（案A バッファ化 judge3／案B 集約モード）は引き続きユーザー判断待ち。**候補B 既定化は決着済（非既定・decisions/2026-12-19-candidate-b-fast-mech-not-default.md）**。【superseded 2026-12-19 17:41: GS/DMA 削減候補＝**クローズ・追わない・判断待ちから除外**（decisions/2026-12-19-gs-dma-reduction-not-pursued.md・per-operation profiling 開始しない）。残判断待ち＝percentile 別run案＋rollback loadState 計測＋per-PC branch_pre span分解（候補B追及・未着手）】

**実行順序（343行目）の完了**: 新方式検証（load@1 FAIL→4200 fallback）→ 候補B A/B 全 arm（4/4 PASS）→ 決定論ゲート（8/8 PASS）→ DMA profiling run（完了＋候補記録）＝**全工程完了**。残はユーザー判断待ち（GS/DMA 候補実装・percentile 別run・その他恒久判断項目）のみ。

### 候補① bookkeeping 静的解析＋候補②③ host 効率確認（2026-12-19・実装なし・実装判断材料）

**スコープ／方法（ユーザー指示 2026-12-19 17:3x・実装しない）**: submitDmaSend bookkeeping（0.685 ms/frame 上限）の各操作について、**guest 観測可能な DMA チャネル状態（QWC/MADR/TADR/CHCR 等 IO レジスタ・consumeCompletedDmacCauses）を変えずに除去・キャッシュ・バッチ化できるか**を静的解析（コード読解・vendor 54c3a98）で特定。候補②③（gif/vif host 効率）もペイロード不変で削れる部分を確認。**実装はしない**（判断待ち材料の記録まで）。

**submitDmaSend 構造（Support.h:1421-1524・SubmitGuard=submit 全体・processPendingTransfers:1464=process コア）**:
bookkeeping（submit−process）＝ 以下（時系列）:
1. reg 読出 ×3（getRegU32 ctx 4/5/6: chanArg/payloadArg/countArg）— host・guest レジスタ読出（書込なし）。
2. resolveDmaChannelBase（1433・Support.h:1381）— 既知チャネルは `isKnownDmaChannelBase`→chanArg 返却（fast）／不明時 `kDmaChannelBases` table／masked／**tryReadWordFromRdram ×2**（slow・rdram 読）。battle 実態は既知チャネル＝fast。
3. toDmaPhys（1439・1319）— 純算術（ps2DmacAddressToEe＋scratchpad 判定＋mask）。
4. readIORegister(channelBase+0x00)（1447・CHCR 読）— guest 観測レジスタの**読出**（書込なし）。
5. chcr 算術＋normalizeQwcFromArg（1448-1458・1337 純算術）。
6. **writeIORegister ×4**（1460-1463: QWC+0x20／MADR+0x10／TADR+0x30／CHCR+0x00）— **guest 観測可能な DMA チャネル状態の書込**。writeIORegister（ps2_memory.cpp:1371）は MMIO dispatch（EE timer/GS priv/DMA 分岐）。
7. **processPendingTransfers（1464）＝process コア**（gif 0.789＋vif 0.255）— bookkeeping 外。
8. **consumeCompletedDmacCauses（1466・ps2_memory.cpp:2517）**— mutex＋vector swap（cheap）＝完了 cause 取得（guest 割込機構への入力）。
9. 合成 cause ロジック（1467-1481）— completedCauses 空＋CHCR&0x100==0 時、channelBase に応じ合成 cause（0/1/2）push。host 側だが割込セマンティクス。
10. **lock_guard(g_dmaStubMutex)＋g_dmaPendingPolls[channelBase]=1（1483-1485・Support.h:1310 unordered_map）**— host 状態（submitDmaSync:1577-1592 の poll で読出・erase）。
11. **RUNTIME_LOG（1486-1515・g_dmaStubLogCount<kMaxDmaStubLogs  capped）＋tag 読出（getConstMemPtr＋memcpy・log 用）**— 診断のみ（capped・guest 不可視）。
12. **dispatchDmacHandlersForCause ×completedCauses（1518-1521・Interrupt.cpp:68→`eeScheduler().dispatchIrq(true, cause)`）**— **guest IRQ ハンダ実行（recompiled guest コード）＝guest 挙動**。DMA 完了割込の本体。

**bookkeeping 操作分類（除去可能／条件付き／不可・根拠・期待削減・決定論検証）**:

| # | 操作 | guest 観測性 | 分類 | 根拠 | 期待削減（静的見積り・実測でない） | 決定論検証方法 |
|---|---|---|---|---|---|---|
| 6 | writeIORegister ×4（QWC/MADR/TADR/CHCR） | **あり**（チャネル状態・guest が poll 読出可） | **不可** | チャネル状態そのもの＝guest が設定/観測する DMA レジスタ。除去/スキップは観測可能状態変化。writeIORegister 自体は MMIO dispatch で単発 cost 小 | ~0（不可・書込は残る） | —（除去しない） |
| 12 | dispatchDmacHandlersForCause（dispatchIrq→guest IRQ ハンダ） | **あり**（guest 割込 ハンダ実行＝guest 挙動） | **不可** | guest の DMA 完了割込処理本体。除去は guest 実行/状態変化 | ~0（不可・guest 挙動） | —（除去しない） |
| 8+9 | consumeCompletedDmacCauses＋合成 cause | **あり**（割込機構への入力） | **不可** | 完了割込セマンティクス。除去は割込挙動変化 | ~0（不可） | — |
| 10 | g_dmaPendingPolls[channelBase]=1 | 間接（submitDmaSync poll が読出） | **不可**（map 操作は最適化余地） | poll セマンティクス依存。除去不可だが unordered_map 挿入は構造化回避余地（小） | 小（map 操作のみ・不可部は除く） | state_checksum＋poll 挙動確認 |
| 2 | resolveDmaChannelBase | なし（host 計算・fast path） | **条件付き**（キャッシュ余地・小） | 既知チャネル fast（table 返却）＝cheap。不明時 slow（rdram 読）だが battle 実態は既知。キャッシュしても fast path ixer | 小〜限定的（fast path は元々 cheap） | state_checksum＋チャネル解決結果不変確認 |
| 3+5 | toDmaPhys／normalizeQwcFromArg | なし（純算術） | **条件付き**（cheap・削減余地小） | 純算術（分岐数命令）＝already cheap。キャッシュしても効果小 | 限定的（算術自体が小） | state_checksum |
| 1+4 | getRegU32 ×3／readIORegister(CHCR) | なし（読出のみ） | **不可**（読出は必須・書込なしで観測状態を変えない） | 引数/CHCR 読出は後続算術・書込に必須。読出削除は機能影響 | ~0 | — |
| 10b | lock_guard(g_dmaStubMutex)（1484）＋m_completedDmacMutex（queue/consume） | なし（host 同期） | **条件付き**（single-writer なら緩和余地） | mutex は g_dmaPendingPolls/g_dmaStubLogCount/m_completedDmacCauses 保護。**guest executor 単一スレッドなら緩和（relaxed/排除）余地**がが——スレッドモデル検証必須（複数スレッドから DMA submit あり得る）。uncontended lock は ~数十 ns | 小（uncontended mutex・単一スレッド検証後） | **スレッドモデル検証＋state_checksum**（緩和後） |
| 11 | RUNTIME_LOG（capped）＋tag 読出（log 用） | なし（診断・guest 不可視・capped） | **除去可能**（診断のみ） | g_dmaStubLogCount<kMaxDmaStubLogs capped＝cap 後 count check のみ（cheap）。tag 読出も capped。guest 不可視＝除去しても状態不変。ただし **already cheap**（capped） | 小（capped 後ほぼ 0・除去しても効果限定的） | state_checksum（guest 状態不変確認）＋診断ログ喪失の受容 |

**主要な知見（正直な結論）**:
1. **bookkeeping の大半は guest 観測可能／必須**（IO 書込＝チャネル状態・dispatchIrq＝**guest IRQ ハンダ実行**・完了 cause＝割込セマンティクス・poll フラグ）。これらは**除去不可**（除去は guest 挙動/状態変化）。
2. **dispatchIrq（guest IRQ ハンダ）が bookkeeping 685 µs/frame の支配的構成要素である可能性が高い**（host 側操作—算術/mutex/log/IO 書込—は単発で cheap：静的見積りでは host infra 全体で ~µs/frame オーダー）。すなわち「0.685 ms/frame 上限」は**理論値（bookkeeping 全排除）であり、除去可能な host Overhead はその一部（小）にすぎない** — 大半は guest 挙動（IRQ ハンダ）＋必須チャネル状態。
3. **コスト内訳は現行 DMA_PROF 粒度（submit/process/gif/vif）では計測不可** — bookkeeping を IO 書込／算術／mutex／log／dispatchIrq に分解する計装が必要（**コード変更＝新計装・今回指示なし**）。よって操作別期待削減は**静的見積り（order of magnitude）のみ**・実測帰属は不可。
4. ** safely 除去可能な host 側候補は限定的**: (a) 診断ログ除去（capped 後ほぼ 0・効果小）、(b) mutex 緩和（single-writer 検証後・uncontended ~数十 ns・効果小）、(c) channelBase 解決キャッシュ（fast path は元々 cheap・効果小）。**いずれも小規模・0.685 上限から見るかに遥かに小さい**。

**期待削減の内訳（結論）**: **現実的な除去可能削減は 0.685 ms/frame 上限より遥かに小さい（host infra 合計で ~µs/frame オーダーの静的見積り・実測でない）**。bookkeeping の支配的構成（guest IRQ ハンダ＋チャネル状態書込）は除去不可。よって**候補①の実装着手は非推奨（効果見込み小・risk/effort 比不良）** — 主持証は「bookkeeping 大半が guest 観測可能/必須＋dispatchIrq guest 挙動＋host infra は cheap」。**もし pursuing する場合の前提**: (i) per-operation profiling（bookkeeping 分解計装・コード変更）でコスト帰属を FIRST に確定、(ii) dispatchIrq が支配的話は它是除不可（guest 挙動）＝削減余地なし、(iii) host infra（mutex/log/計算）が意外に大きければ那部分のみ除去（small・決定論ゲート必須）。

**決定論検証方法（全候補共通・実装時）**: `state_checksum_compare.py`（固定窓16496・seat1vsseat2＋ONvsOFF・mismatch=0）＋**guest 観測可能 DMA チャネル状態不変確認**（チャネルレジスタ読戻し・割込挙動・poll 結果）。mutex 緩和は**スレッドモデル検証**（guest executor 単一スレッド証明）を prerequisite。診断ログ除去は state_checksum（guest 状態不変）で確認。

**候補②③ host 効率（ペイロード不変で削れる部分・静的確認）**:
- **候補② gif（0.789 ms/frame）**: gifNs＝chunked copy ループ（processPendingTransfers:2273-2334・translateAddress＋16B chunk）＋submitGifPacket（ps2_memory.cpp:2551・`pcsx2gs::submitGif`＋`m_gifArbiter->submit`＋Path3 mask FIFO）。**ペイロード（GIF データ）はゲーム駆動**（量削減＝GS 入力変化＝high risk・非推奨）。**host 側（GS submit＋arbiter）はペイロード転送の機構そのもの**＝submitGifPacket は data ポインタを直接渡す（大きな中間 copy はない・chunk loop は rdram/scratchpad からの読出）。ペイロード不変で削れる host 効率＝**限定的**（GS submit/arbiter の micro-opt・転送自体は本質）。**見込み小の根拠**: gifNs の支配はペイロード量×GS 処理（ゲーム駆動）で、host 側は pointer 受け渡し＋arbiter submit で copy オーバーヘッド最小化済み。
- **候補③ vif（0.255 ms/frame）**: vifNs＝processVIF0Data（chunked loop:2344-2398・VIF0/VIF1 transfer）。**ペイロード（VU0 code/data）はゲーム駆動**（量削減＝VU 入力変化＝high risk・非推奨）。host 側＝VIF コマンド処理（機構そのもの）。**見込み小の根拠**: 候補②と同構造（ペイロード転送＋VIF 処理が支配・host 効率余地限定的）。
- **結論（候補②③）**: **ペイロード不変の host 効率削減見込みは小**（転送＋GS/VIF 処理が機構そのもの・copy 最小化済み）。**ペイロード量削減は high risk（GS/VU セマンティクス変化）で非推奨**（ユーザー指示どおり着手しない）。

**実装判断材料としての総括**: 候補①（bookkeeping）は**静的解析で「除去可能 host 側は限定的・大半は guest 観測可能/必須（dispatchIrq guest IRQ ハンダ含む）・コスト帰属は現行粒度で計測不可」**が確定 → **実装着手は非推奨（効果見込み小）**。pursuing 前提は per-operation profiling でのコスト帰属 FIRST 確定。候補②③も**ペイロード不変_host 効率見込み小・ペイロード量削減 high risk 非推奨**。よって **GS/DMA 削減は安全な大き頭余地が静的解析で見出されず** — DMA submit 1.73 ms/frame（step ~26%）は主としてゲーム駆動ペイロード転送（gif/vif 60.4%）＋guest IRQ 挙動（bookkeeping 支配）で、host 側 safe 削減は小規模。**実装指示は得ていない（判断待ち・本記録は静的解析材料まで）**。

### 性能目標の表現是正＋評価基準（ロールバックカクつかない）＋現行実測算出＋候補①の本基準評価（2026-12-19・ユーザー決定 2026-12-17 指摘/2026-12-19 再確認）

**是正（正典: `decisions/2026-12-19-perf-goal-rollback-stutter-free.md`）**: 目標＝**「ロールバック実行してもカクつかない速度まで改善する」**。「ノートPC級60fps維持」は古い目的表現（superseded）・**定常60fps維持は必要条件・参考換算に過ぎず十分条件ではない**。**評価基準**＝online step/save ms/frame ＋ **ロールバック再実行バースト（load＋depth 再実行＋新規 frame）≤16.67ms** ＋ depth 分布 ＋ p95/p99・予算超過率。確立モデル（approach-native-rethink:17・ユーザー観測「depth 1 がやっと予算内・depth 3〜7 でカクつく」と一致）: **(D+1)×(step+save) ≤ 16.67ms**。

**現行実測算出（judge2 exe・OFF arm＝既定・battle 窓 W=16496・shutdown aggregate）**:
- step（OFF arm 平均）6.548 ms/frame（OFF'1 6.406/6.439・OFF'2 6.686/6.662）／save（saveBlend）1.155（OFF'1 1.135/1.137・OFF'2 1.175/1.173）／**step+save 7.703 ms/frame**。
- **D=1: 2×7.703=15.41ms ≤16.67 ✓（余裕 1.26ms・ぎり）／D=2: 3×7.703=23.11ms ✗（超過 6.44ms・1.39倍）→ 予算内最大 depth=1**。
- **save=0 でも D≤1.54→D=1**（step 6.548 硬い律速・approach-native-rethink:18 整合）。
- **depth 別 必要 step（save 1.155）**: D=1 ≤7.19（現行 ✓）／D=2 ≤4.41（-33%）／D=3 ≤3.01（-54%）／D=6 ≤1.23（-81%）。
- **観測 depth 分布（4arm・n=4）**: depth 2 ×1・depth 6 ×3 → **depth 2: 23.11ms（1.39倍・カクつく）／depth 6: 53.92ms（3.24倍・大幅カクつく）→ 観測 depth は全て予算超過＝ロールバックはカクつく（目標未達）**。depth 6 でカクつかなくするには step ≤1.23ms（-81%）必要・現状到達不能。
- **p95/p99・予算超過率: 算出不可**（per-frame サンプル不存在・判定arm PHASE_TIMING OFF・min/avg/max のみ）→ percentile 別run案（案A/案B）待ち。予算超過率（観測 depth 基準）=100%。
- **条件**: judge2 exe／OFF arm（既定）／**battle 窓 W=16496**（全体run値でない）／shutdown aggregate（per-frame でない）／**rollback loadState 個別未計測**（load n=0..2）。
- **load caveat**: ユーザー定義バーストは load を含むが未計測。state MB 級（delta entry ~7.06MB・ring N=10 ~0.44GB・一般 10-50KB の ~100-700倍）→ loadState 無視できず **D=1 余裕 1.26ms は load で消費され得る** → D=1 の実際適合は load 実測依存（follow-up: rollback loadState 計測）。

**候補① bookkeeping 静的解析（20261219-173623）の本評価基準での評価: 意味なし（benefit 不在）**:
- 候補①（bookkeeping ⊂ submit ⊂ step・host 側 0.685ms/frame 上限・現実的除去可能 ~µs オーダー）は step を削減するが、**現実的除去量（~µs）は step 6.548ms に対し無視できる** → step 変化ほぼなし → **fitting depth D=1 のまま不変**・観測 depth（2〜6）のカクつきに寄与せず。
- **上限試算（0.685 全除去・現実でない）でも**: step 5.863・step+save 7.018 → D=1: 14.04ms（ぎり）／D=2: 21.05ms（**依然 ✗**）→ **fitting depth 不変**。
- 観測 depth 6 カクつき回避には step ≤1.23ms（-81%）必要 — bookkeeping（host ~µs・上限 0.685）では不足。**律速は step（guest 実行）**・bookkeeping host 側はその一部（大半 guest 観測可能/必須 dispatchIrq）。
- ⇒ **候補①は本基準では意味なし・実装未承認のまま（非推奨確認）**。

**正典整合（過去経緯は書き換えない・現行基準が分かる形）**: 現行基準の正典＝`decisions/2026-12-19-perf-goal-rollback-stutter-free.md`＋本節。**整合済**: `reference/semantic-evidence-probe-runbook.md` §2.0a 評価基準（旧「ノートPC級 60fps 維持」→ 現行基準参照＋ロールバックバースト基準追加）／本 task。**書き換えない（履歴・現行基準は decisions＋本節が権威）**: approach-native-rethink:19「ノートPC級目標（既往）」（既往マーク済・burst モデル :17 は現行有効）／perf-investigation:103「実質目標 2026-12-15」（履歴）／ggpo-battle-integration §1 goal#5・§9.2「60fps 達成可」（旧 step 2.9ms ベース設計記録・§0 21行目「60fps は条件ではない」整合済）／ggpo-online-stage:13/1758/3796（:1758 本基準接近済）／ac-style:131（調査記録・未確認マーク済）／nat-external-test-prep:42（テスト準備前提）／launcher-ggpo-mode:12（task 記録）。**AGENTS.md/backlog/current-task.tsv/todo: 古い目的表現の現行基準記述なし（grep 確認済）→ 変更不要**。

### GS/DMA 削減 追わない・クローズ＋次に掘る場所の提示（2026-12-19 17:41 JST ユーザー決定・判断待ちから除外）

**ユーザー決定（2026-12-19 17:41 JST）**: **候補① submitDmaSend bookkeeping は閉じる。GS/DMA 削減は追わない。per-operation profiling（bookkeeping 分解計装）は開始しない。** 理由（静的解析 commit 42485a1）: 除去可能な host 側は ~µs オーダーと限定的／大半は guest 観測可能・必須（IO 書込＝DMA チャネル状態・dispatchIrq＝**guest IRQ ハンダ実行**・完了 cause＝割込セマンティクス）／候補②③（gif/vif host 効率）見込み小・**ペイロード量削減は high risk**（GS/VU セマンティクス変化）。正典: `docs/ai/decisions/2026-12-19-gs-dma-reduction-not-pursued.md`。

**性能目標是正（20261219-174036・目標＝「ロールバック実行してもカクつかない速度」・正典 `decisions/2026-12-19-perf-goal-rollback-stutter-free.md`）との併走**: 本クローズは GS/DMA host 側の.safe 削減余地が限定的であること（律速は step guest 実行）を確定したものであり、性能目標の追跡（カクつかない速度の到達）は継続する。**実装の既定化・方針変更はユーザー判断のまま**（本節は判断材料の提示まで）。

**適用（正典入口整合・本ターン）**:
- **decisions 新規**: `docs/ai/decisions/2026-12-19-gs-dma-reduction-not-pursued.md`（決定・理由4項目・影響と関連記録・再判断条件・先例整合）。
- **本 task**: §判断待ちリスト（GS/DMA 候補＝決着マーク＋decision 参照・rollback loadState 計測＝判断待ち明記）／5行目ヘッダ（残判断待ち更新）／403行目恒久判断リスト（GS/DMA follow-up クローズ注記）／637行目判断待ち記述（superseded 注記）。
- **current-task.tsv**: task_manager 経由で更新（残判断待ち＝percentile 別run案・rollback loadState 計測・per-PC branch_pre span分解）。
- **backlog**: GS/DMA 削減の該当項目なし（grep 確認済）→ 更新不要。AGENTS.md 該当記載なし（grep 確認済）→ 更新不要。
- **perf-goal decision**: 候補①評価節にクローズ注記追加（正典整合・履歴は書き換えない）。
- **コード**: 削減コード未実装→削除不要。DMA_PROF 計装（`PS2X_DMA_PROF`・observation-only・既定 OFF・vendor `18ecd51` ⊂ judge2 head `54c3a98`）は観測ゲートとして残置。
- **per-operation profiling**: 開始しない（ユーザー指示・候補① pursuing 前提も本決定により開始しない）。

**次に掘る場所の提示（再実行バースト評価の観点・depth 分布／load/step/save 内訳／p95/p99・予算超過率）**:

バーストモデル（確立済・`reference/approach-native-rethink-design.md:17`）: **(D+1)×(step+save) ≤ 16.67ms**。現行 step+save=7.703ms（step 6.548・85%／save 1.155・15%）→ **予算内最大 depth=1**（D=1: 15.41ms ぎり✓・余裕 1.26ms）／**観測 depth {2×1, 6×3}（n=4・INPUT_LOG）は全て予算超過＝カクつく（目標未達）**。

| 評価観点 | 現状（実測） | ギャップ（未解） | 次に掘る場所 |
|---|---|---|---|
| **load/step/save 内訳** | step 6.548（85%・**硬い律速**・save=0 でも D≤1.54→D=1）／save 1.155（15%）／step+save 7.703 | **load 未計測**（`[ggpo:timing] load n=0`・state MB 級→ D=1 余裕 1.26ms を load が消費し得る） | **掘り#1: rollback loadState 計測** — per-load timing 計装（コード変更・observation-only・env ゲート）＋計測 run。**D=1 が実際に予算内か**の判定前提。ユーザー判断要 |
| **depth 分布** | 観測 {2×1, 6×3}（n=4・depth 6 優位 75%）・全て予算超過 | 観測 depth でカクつかなくするには step≤4.41（D=2・-33%）或は ≤1.23（D=6・-81%）— **host 側 micro-opt では到達不能**（GS/DMA クローズ済・律速は guest 実行） | **掘り#2: depth サンプル増＋depth6 帰属** — サンプル増はコード変更不要（INPUT_LOG 計装済・run 追加で分布幅）／depth6 帰属＝**stall・pacing 脆弱性線**（task 2026-12-17-stall-vulnerability-investigation 接続）。観測 depth でのカクつき回避は「step 根本削減」或は「depth 抑制（pacing）」のいずれか |
| **p95/p99・予算超過率** | **算出不可**（判定arm PHASE_TIMING OFF・min/avg/max のみ）／超過率（観測 depth 基準）=100% | per-frame 分布不明→**evidence-based な step ターゲティング不可** | **掘り#3: percentile 別run（推奨 案A）** — 案A＝phase:adv バッファ化＋judge3 build（per-frame サンプルの唯一の実用経路・observation-only・~40分 build）／案B＝集約モード AGG_MS>0（窓平均のみ・percentile 不可）。ユーザー判断要（build＋run） |
| **step 律速（横断）** | step＝guest 実行 6.548ms（硬い律速・85%）／dispatch＝step の 79%（5.095ms）・**候補B 飽和**（benefit 不在・非既定）／hot 小ユーティリティ分散（上位3≈27.7%・単一 hotspot :not） | GS/DMA host 側 safe 削減は**クローズ**（~µs オーダー）→ 残 step レバー＝**guest 実行効率そのもの** | **掘り#4: step 削減（ギャップ定量化後）** — per-PC branch_pre span 分解（候補B追及・判断待ち・未着手）或は recompilation 品質。-33%〜-81% は大規模工数→**掘り#1/#3 の計測でギャップを定量化してから判断** |

**推奨順序（理由付き・判断はユーザー）**: **掘り#1 load 計測 → 掘り#3 percentile（案A）→ 掘り#2 depth サンプル増／帰属 → 掘り#4 step 削減（ギャップ定量化後）**。【**更新 2026-12-19 17:48 照合**: 掘り#1「load 計測」は **load が計装済・n=1 実測判明**（j2off1 seat2 load=5.517ms・depth-6）により **superseded** — 計装＋run ではなく **load 分布の more samples**（rollback 増 run・コード変更不要）へ。load はバースト律速級（5.517ms・depth1 で予算超過 20.9ms>16.67）に確定 → 後記「GGPO なし／あり 速度差の照合」節＋perf-goal decision 訂正節参照。】
- **理由**: load は D=1 ですら無効化し得る唯一の未計測構成要素（現行「ぎり✓」は load 無視depend）→ 先に計測して D=1 適合を確定。percentile は実超過率を定量し evidence-based ターゲティングの前提。depth 帰属はカクつき回避経路が「step 削減」か「depth 抑制（pacing）」かを決定 — 観測 depth 6 は step -81% 必須（到達不能）のため **depth 抑制（stall/pacing 線）が現実的な方向**。step 削減は大規模工数で計測後に判断。
- save 側再設計（backlog「朝の判断材料」: spu2.ram 省略 ~0.2ms/save 等）は **D=2 未満には不十分**（save=0 でも D=1）— 単独では目標に寄与しない（記録のみ・別途判断）。
- **実装の既定化・方針変更はユーザー判断のまま**（本提示は判断材料・自己判断で着手しない）。

### GGPO なし／あり 速度差の照合＋バースト算定前提の訂正（2026-12-19 17:48/17:49 JST ユーザー指摘・実装なし）

**ユーザー指摘（17:48）**: GGPO なしなら 3 倍以上のフレームレートが出るはずなのに、online step 6.548ms/frame（約153fps換算）＋save 1.155ms という数字と合わないのではないか。**前提訂正（17:49）**: デモはバトル扱い — シングル uncapped 実測（avg 293.1fps・heavy 面 121-200fps）のデモ区間はバトルとして扱う（「実バトル未到達」の旧留保は誤り・perf-investigation item1 注記済み）。

**照合方法**: 同一 exe（judge2）・同一 battle 区間・同一入力で比較する意図だが、**実測の制約**により完全な同一条件比較は不可（後述「照合の限界」）。既存データ（シングル 293fps・online judge2 全4arm）＋コード静的解析（step 計測境界・dirty tracking・checksum・load 経路）で突合し、差の来源を切り分けた。**新規 run は未実施**（照合は解析＋既存データで決定的・follow-up として same-exe run を提示）。

#### 決定的知見 1: step 計測境界はクリーン（sync 待ち混入なし）

`ggpo_session.cpp:824-828`: **step = `_runtime.step(fi)` のみ**（phT3→phT4 で括弧）。
- **入力 sync 待ち（`ggpo_synchronize_input`・1510）は step 境界より前**（phT3 の前）→ **sync _wait は step に混入していない**。
- **save/checksum/load は step 境界外**（save=`_saveTiming`・checksum=`_checksumTiming`・load=`_loadTiming`・いずれも step 後段の save/advance_frame/load 経路）。
- ⇒ **step 6.548ms は「guest 実行そのもの」**であり、sync 待ち・save・checksum による膨張なし。**「sync 待ちが step に混入」容疑は否定**。
- resim（ロールバック再実行・1533-1536）も `_stepTiming` に加算されるが、resim は希少（全4arm 合計 n=4・窓 W=16496 に対し微量）→ step 平均への寄与は無視できる。

#### 決定的知見 2: 293fps は「全体平均（menu 膨張）」でありバトル速度ではない

`perf_item1_single_uncapped_profile.log`（single uncapped・release_ltcg exe・無入力・window 150s・windows=145）:
- **avg 293.1fps は全 window 平均** — fast 面（boot/menu/遷移）**500+/s** に膨張された平均。
- **heavy 面（デモ battle 含む）= 121-200fps = 5-8.3ms/frame**（perf-investigation item1 既存記録・「online step 内訳 5-8ms と整合」と既記）。
- ⇒ **オンライン step 6.548ms（153fps）はシングル heavy 面（121-200fps=5-8.3ms）の範囲内**。**バトルレベルでは 3 倍差ではない** — 「3 倍」は **avg（menu 膨張 293fps）vs オンライン step（バトル 153fps）** の比較であり、条件が非対称（平均 vs バトル・whole-frame vs guest実行のみ・1instance vs 2instance・別exe）。

#### 決定的知見 3: 2seat 同一 PC ＝ guest インスタンス 2 個（競合）

オンライン判定条件（candb・judge2）は **seat1/seat2 とも同一 PC（.104）上で別プロセス**＝**guest インスタンス 2 個が CPU/GPU を争う**。シングル（293fps 測定）は **1 インスタンス**。
- step 6.548ms ÷ シングル全体 3.41ms（293fps）= **1.92 ≈ 2 倍** — **2 インスタンス競合と概ね整合**。
- ただしオンライン step は **guest 実行のみ**（render/GS/save/checksum/sync 外）で、シングル 3.41ms は **whole-frame**（render/GS 含む）→ 厳密な競合係数は未確定（**1 instance の step を同一 exe で測る基盤なし** — シングル mode は `[ggpo:timing]` step を持たず whole-frame fps のみ・synctest は二重実行・session は peer 必須）。
- ⇒ **オンライン step 6.548ms は「2seat 同一 PC（2 instance）」の値**であり、**実対戦（別 PC・各 PC 1 seat・1 instance）の per-PC 値ではない**。実対戦の step はこれより低い（1 instance・競合なし）見込み。

#### 決定的知見 4: rollback loadState = 5.517ms（n=1）— バースト算定の律速級コストが定量済

`candb_candb_j2off1_seat2_err.log`: **`[ggpo:timing] load n=1 us min/avg/max=5517/5517/5517`**（depth-6 ロールバック・loaded=2 lastSaved=8）。
- **load は計装済**（`ggpo_session.cpp:1344 tLoad0 → 1455-1456 _loadTiming.add`・full/delta chain 両経路）— 旧「load 未計測」は **seat1（rollback 0 event）の n=0 による誤読**であり、rollback occurred seat では計測されることを実物確認。
- **5.517ms は step 6.437ms（seat2）に次ぐ大きさ** — バースト（load ＋ depth 再実行 ＋ 新規 frame）で **load は無視不能**。
- **n=1 のみ**（分布不明・depth-6 chain load）→ more samples 要（follow-up）。
- ⇒ **perf-goal decision（87c2523 系）のバースト算定 (D+1)×(step+save) は load を包含していない** → **load 5.517ms を加えると depth 1 ですら予算超過**（5.517 + 2×7.703 = 20.9ms > 16.67ms）。**算定前提の訂正要**（decisions へ反映済・後述）。

#### 決定的知見 5: dirty tracking は step 内・既定 ON・single/online 共通（common-mode）

`ps2_memory.h:99 ps2MarkRdramDirty`（write macro 経由・**全 RDRAM 書込で発火**・`g_ps2RdramDirtyTracking` 既定 ON＝`PS2X_RDRAM_DIRTY` 未設定時・ps2_memory.cpp:24-28）:
- dirty marking は **step 内**（guest 実行中の RDRAM 書込）だが、**single mode でも発火**（write macro は mode 非依存・recompiled guest コード共通）→ **single/online 共通のオーバーヘッド（common-mode）**。
- single では bitmap を消費しない（saveStateDelta 無し）＝**pure overhead**（backlog「single dirty tracking OFF」候補・別途判断）だが、**オンライン step とシングル step の差を生む要因ではない**（両方とも marking を払う）。
- ⇒ **dirty tracking は「オンライン step がシングルより遅い」の差分説明因子ではない**（共通コスト）。

#### 決定的知見 6: checksum（2.481ms）は計測 artifact・step 外・バースト算定は既に除外

`candb_candb_j2off1_seat1`: `[ggpo:timing] checksum n=16496 avg=2481µs`・`saveState avg=1148µs`・`save avg=3683µs`（=saveState+checksum）。
- **checksum は obs-checksum（`PS2X_ONLINE_OBS_CHECKSUM=1`・wrapper が両 mode で設定・決定論検証用）＝計測 artifact**（本番実対戦では OFF 見込み）。**step 境界外**（save 経路・1140 `_checksumTiming.add`）。
- バースト算定が用いた **save 1.155ms は saveBlend（[save-prof] full+delta amortize）≈ saveState（1.148ms）** であり、**checksum（2.481ms）は除外済** → 本番見積りとしては正しい除外（obs-checksum は artifact）。
- ⇒ checksum は step にもバースト算定にも混入していない。**「checksum が step を膨張」容疑は否定**。

#### 容疑者の切り分け（集計）

| 容疑 | 判定 | 根拠 |
|---|---|---|
| **sync 待ちが step に混入** | **否定** | step 境界＝`_runtime.step()` のみ・synchronize_input は境界前（824-828/1510） |
| **save/checksum が step に混入** | **否定** | save/checksum/load は step 境界外（別 timing・824-828 vs 1140/1276/1456） |
| **dirty tracking が step 膨張** | **common-mode（差分でなく共通）** | ps2MarkRdramDirty 全書込発火・single/online とも ON 既定（ps2_memory.h:99・ps2_memory.cpp:24） |
| **INPUT_LOG 等計測 env** | **否定（検証済）** | 条件2 formal: peer-stats バッファ済み・arm 共通モード・step 系統膨張なし（全4arm 6.4-7.7ms 帯） |
| **2seat 同一 PC の CPU/GPU 競合** | **主容疑（支持）** | 2 instance/1 PC・step 6.548÷single 3.41=1.92≈2倍・オンライン step は 2-instance 値 |
| **pacing** | **step 外（別系統）** | GGPO frame_delay=2 は入力遅延でペーシング非関与・step 境界外 |
| **exe 差（release_ltcg 60MB vs judge2 57MB）** | **交絡（明示要）** | シングル 293fps=release_ltcg・online=judge2・別バイナリで直接比不能 |
| **rollback load（5.517ms n=1）** | **バースト算定の律速級（旧「未計測」は誤読）** | j2off1 seat2 load n=1=5517µs 実物・depth-6 chain |

#### 結論: バースト算定（87c2523 系）の step/save 値の妥当性＋実対戦見込み

1. **step 6.548ms は「2seat 同一 PC（2 instance 競合）」の値** — クリーンな境界（sync 混入なし）だが、**実対戦（別 PC・1 instance/PC）の per-PC 値ではない**。実対戦の step はこれより低い見込み（競合なし・1 instance）。**バースト算定に 6.548ms を使うのは 2seat 同一 PC 構成では妥当だが、実対戦には過大（pessimistic）**。
2. **save 1.155ms（saveBlend≈saveState・checksum 除外）は妥当**（obs-checksum artifact は除外済で本番見積りに正しい）。
3. **load 5.517ms（n=1）がバースト算定に欠落** — (D+1)×(step+save) は load を包含せず、**load を加えると depth 1 ですら予算超過**（5.517+15.406=20.9ms>16.67）。**算定前提の訂正要**。
4. **実対戦（別 PC）の見込み値（条件明記）**: step = **1 instance・競合なし**（6.548ms より低く・正確値は 1-instance step 計測必要＝現行基盤で不可・推測のみ）／save ≈ 1.155ms／**load ≈ 5.5ms（n=1・dominant・more samples 要）**／checksum ~0（obs-checksum OFF 本番）／sync = network（別 PC・loopback ではない）。**バースト = load(5.5) + (D+1)×(step+save)** → load が支配的 depth 予算を圧迫。
5. ⇒ **「GGPO なし 3 倍」の期待は avg（menu 膨張）vs バトルの非対称比較に由来** — バトルレベルではオンライン step（153fps）はシングル heavy 面（121-200fps）範囲内。**差の主来源は 2seat 同一 PC 競合（step）＋ load（5.5ms・バースト律速級）であり、GGPO の guest 実行そのものが 3 倍遅いわけではない**。

#### 照合の限界（同一条件比較が完全不可の理由・follow-up）

- **(a) シングル on judge2**: 可能だが **single mode は `[ggpo:timing]` step を持たず whole-frame fps のみ** → step-to-step 直接比較不可。かつ **無入力デモ**（VS 2P バトルと区間/入力が異なる・前提訂正どおりデモ＝バトル扱いだが VS 2P とは別コンテンツ）。exe 差（release_ltcg vs judge2）は `-ExePath` 切替で解消可（~3分 run・ WindowSec=150）。
- **(b) GGPO あり 1seat**: **clean に不可** — synctest は **フレーム二重実行**（prediction+verify・main.cpp:3218-3221「session-mode per-frame cost は synctest の約半分」→ 半分で概算可能だが厳密でない）／session は **peer 必須**（1seat で完走しない）。⇒ **1 instance の GGPO step を clean に測る基盤なし**（実装＝コード変更要・今回指示なしで実施しない）。
- **(c) 2seat 同一 PC**: 既存データ（judge2 全4arm）使用済。
- **load サンプル**: n=1 のみ → **more rollback event（depth 分布・load 分布）には run 増要**（INPUT_LOG 計装済・コード変更不要）。
- ⇒ **follow-up（ユーザー判断）**: (i) single_speed_run.ps1 を judge2 へ `-ExePath` 切替 run（~3分・1-instance whole-frame fps on judge2・exe 差解消・debattle 区間）／(ii) rollback 増 run で load 分布（n 増）／(iii) 1-instance GGPO step 計測は基盤変更（実装）要＝別途判断。

**正典整合**: 本節は照合記録（解析＋既存データ・新規 run なし）。**バースト算定前提の訂正は `decisions/2026-12-19-perf-goal-rollback-stutter-free.md` へ反映済**（step=2seat同一PC 値・load 5.517ms 包含・実対戦見込み）。**前提訂正（デモ＝バトル）は perf-investigation item1 注記済**。**実装・既定化はしていない**（照合＋記録のみ・follow-up はユーザー判断）。
