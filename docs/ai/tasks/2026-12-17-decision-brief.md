# 朝の判断材料 全件集約（2026-12-17 深夜 → 朝）

**Status**: 判断待ち（旧 8 項目・うち 2 項目は 2026-12-17 決着済で実質 6 項目＋**2026-12-17 新增 2 項目（9 アプローチ根本見直し／10 save 再設計 probe）＝実質 8 項目判断待ち**・本ファイルは材料提示のみ・自己判断なし）**[2026-12-17 更新: 項目 9（アプローチ根本見直し）は最初 probe（post-C1 step 分解再プロファイリング）承認＋実行中（build pid 2108）／方針転換（native-first 主軸）承認済み — 項目 9 の probe・方針転換は決定済。残る既定化／解除範囲判断は都度ユーザーへ。項目 10（save 再設計 probe）は判断待ちのまま]** **[2026-12-18 更新: **項目 11 新增（semantic state 個別判断: scheme 採用／field 意味／runtime 証拠／portability）** — semantic state 解析は補足 14y まで完了（`reference/semantic-state-mapping.md`）: scheme(b) 訂正後 最小 4B（+0x68 state base・rec+0x64 ≠ type table +0x10）／+0x70 は 0B 再導出可（21/21）／portability v5≡step2_Ph 同一 config 一致（決定論的 heap・2P 確認）／timer gating は offline 判別不能（全 dump timer=0）／runtime 証拠統合ログ設計済 未実施（E1-E4 単一 run・1-2 run ~15-35 分・.114 適用可）。項目 11 はこれを参照。項目 9 の最初 probe（step 分解）は完了済（step1 core 提供・主線2 へ handoff）。]** **[2026-12-18 第二批: 項目 11 の裏取り／仕様監査／runbook 新設（`reference/semantic-evidence-probe-runbook.md`・実行粒度用意）・round-trip 検証（capture 539B/16.5KB）・E1-E4 analyzer（selftest 14/14）・P2 bound 再計算（9/9 再現）・D1-D3 精査（11e）完了 — 実施・判定はいずれもユーザー判断待ち]** **[2026-12-18 第三批: .114 拡張検証 PASS（06:21 precheck・.104≡.114 結果一致）／E1-E4 analyzer selftest 23/23＋env・接頭辞衝突チェック（衝突なし）／cross-frame restore シミュレーション（動的小計数 rec_P1 19B・rec_P2 10B・band_rest 67/51B 分散・state_head 0B=template static 弱い支持）／P1・P3 bound 再計算（band [3.61,5.31] width 1.70・P3 0.708・point 4.83 再現・中間値 4.85→4.856 記録側更新）完了 — 実施・判定はいずれもユーザー判断待ち]** **[2026-12-18 監査: 項目1 stall 実装承認済＋P1 完了／P2・P3 保留（詳細は項目1 参照）・判断待ち一覧は過不足なし（項目1-11＋周縁注記で網羅）]** **[2026-12-18 第四批: cross-frame restore 全frame拡張（9 ペア・.104≡.114 一致）— in-band 漏れ連言発火 subset 9/9 vs full-slot 0/9（full-slot は band 全量 capture）／band_rest 1-81B 分散（距離＋event activity 増）／state_head diff=0 全ペア（template static・scheme b 前提の弱い支持）／pointer 9/9 stable／full-slot 仕様具体化（11seg/16,947B・主計画候補・semantic task §項目2 第四批具体化）／E1-E4 analyzer 異常系拡張 selftest 34/34（重複／逆転／壊れ行／空ログ／E2 ev-only→INDETERMINATE 或 caveat）／性能 probe 判定基準 事前固定（runbook §2.5・P2 ≤0.05/P1 ≤0.10/P3 ≤0.02・overhead ≤3%・再 run 条件 6）＋ P4（vifgif sub-split）は既存ログから不可（単一集約 cumulative・sub-counter 要）— 実施・判定はいずれもユーザー判断待ち]** **[2026-12-18 第五批: outside bone/secondary 再導出性 prior オフライン定量済（`semantic_outside_bone_quantify.py`・全 253 ペア）— bone/secondary ページ 89.9% stable・entity-static 16 bone 変化は全例 gF18/tick（capture 済み）変化を伴い・gF18/tick static で bone 変化 0/253 → bone は capture 済み entity 状態駆動の強い支持＝full-slot 再導出可能の prior favourable（確定は実装時 rollback test 待ち・gF18/tick 意味未確定）／full-slot segment manifest＋validator（`semantic_capture_validator.py`・offset 重複なし・合計 16,947B・restore 順序依存・hash 入力=capture 範囲・自己テスト 6/6・subset 539B 照合）／E1-E4 analyzer property/fuzz（固定 seed 20261218・P1 例外なし・P2 integrity→INDETERMINATE・34/34 維持＋fuzz PASS・crashes=0 violations=0）／P4 GIF/VIF/DMA sub-counter 最小計装設計（設計のみ・挿入箇所/集計粒度/overhead <1-3%/env 既定 OFF/決定論ゲート）＋ P2→P1→P3 parser/判定プロトタイプ（`perf_probe_judge.py`・自己テスト 15/15・§2.5 基準機械判定可能確認）／.114 照合（07:25 precheck PASS→validator/analyzer/judge .104 完全一致・cross-host 再現性）完了 — 実施・判定はいずれもユーザー判断待ち・scheme 採用/実装着手の決定なし]** **[2026-12-18 更新: **項目11c E1-E4 証拠run 実施済**（承認済・.104 ninja dev・判定 E1 PRE-RUN／E2 SUCCESS／E3 SUCCESS 部分（timer A/B 8/168・mixed gating）／E4 SUCCESS（template static・14（player,act）群安定→scheme (b) 再導出の前提確認・全面未検証）／ゲート DETERMINISTIC 87/87・per-frame cerr バッファ化修正）— 残る判断は 11a scheme(a)/(b) 採用／11b field 意味／11d portability／11e D1-D3（判断変更なし・材料のみ更新）・検証準備（全面static設計／rollback test設計／E3再解析）は semantic task 検証準備節参照]** **[2026-12-18 第六批: **項目11a 決着 — scheme (b) 再導出方式を本命採用（条件付き）**（ユーザー決定 2026-12-18: 採用確定条件＝全面（全action）static確認＋bone再導出rollback test通過／(a) 堅牢代替保持（導出依存なし・43,520B）／既定化は都度判断・`decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`）。第一批 coverage run 完了（C1-C5 × ON/OFF 10 run exit 0・E4 SUCCESS 6/6・tsig 一定 0xf74a92d4・54 群 ssig stable・決定論ゲート 5/5 DETERMINISTIC・coverage P1 10.4%/P2 12.3% class gap 残・C2 E3 FAIL は phase 駆動 stall 再解析と整合）。条件判定: 条件1 部分充足／条件2 未実施（host 側 capture/restore 実装要・設計 `reference/semantic-implementation-design.md` ホスト側/ゲストコード改変分割・ゲストパッチ 0 期待・実装着手指示待ち）。残る判断＝11b field 意味／11d portability／11e D1-D3＋実装着手指示＋全面 static 確認の scope 裁定（全 id か対戦到達可能 class 全称か）。タグ `checkpoint/old-format-ggpo-20261218`（5d69c48・HEAD c64e205・旧形式 GGPO 状態）origin push 済・指し先コミット不変]**
**Date**: 2026-12-17
**性質**: 判断待ち項目の集成。項目は提示順＝優先度（作業を止めている順）。各項目＝推奨＋理由＋得るもの/失うもの＋次手順＋却下時影響＋詳細参照。詳細は各 task file / decision / reference へ。

## 結論（1 行）

判断待ち 8 項目すべて材料収集完了。推奨順序は「stall 対策の実装承認（計装先行・単一 build 同梱・全 env 既定 OFF）→ 周期 checksum A1（方針採用済・実装ゲート C1/P1a 充足済・タイミングはユーザー判断）→ 候補#1 既定化は保留（現行 exe 再評価で判定材料不均一・stall 修正後に再計測）→ 乖離機構(i)（主線区切り後）→ remainder delta／N=30／spu2.ram probe（非既定化または待ち）→ ホールパンチ（stall 検証後）」。stall 修正が他の多く（候補#1 再計測・online 計測信頼性・ホールパンチ実現性）の前提になる。**[2026-12-18 監査訂正: 推奨順序の最初の一歩「stall 対策の実装承認」は承認済（2026-12-17）＋P1 完了／P2・P3 保留（native-first 優先）— 現行の stall 関連判断＝P3 再判断＋P2 補完の可否（ユーザー判断・stall task Next Action）。推奨順序の残部（checksum A1 タイミング／候補#1 保留／乖離機構(i)／remainder・N=30・spu2.ram／ホールパンチ）は不変；項目9 方針転換（native-first 主軸）承認済]**

## 判断待ち項目（優先度順・推奨付き）

### 1. stall 脆弱性対策（計装 E／fail-fast D2／イベント行 buffering F／lag throttle A3）— 実装承認済（2026-12-17）＋P1 完了／P2・P3 保留（P3 はユーザー再判断待ち）**[2026-12-18 監査訂正: 旧「実装承認待ち」は stale — 実装承認＋build 完了（nested 506d33b・main dc351ca）／P1 完了＋判定済（ゲート FAIL anomaly KI-20261217-50・eoff_a5_seat2 サイレント乖離・E overhead positive 信号なし・判定ホスト=.104）／P2 保留（.114 確保 12/12 CLEAN fire=0 no-go・.104 再実行 a1/a2 CLEAN fire=0 部分データ・a3 中断・後回し）／P3 保留（ユーザー再判断待ち・native-first 優先＋probe exe ロック競合）— 詳細: stall task Status/Next Action＋backlog。下文は 2026-12-17 朝のスナップショットとして保持]**

推奨は E（計装）先行・単一 build に E+D2+F+A3 同梱（全 env 既定 OFF）です。理由は、stall が全 online 構成の blocker で、他の多く（候補#1 再計測・online 計測の信頼性・ホールパンチ実現性）の前提になるためです。イベント行書き込みが wall を支配する仮説（H4）は今回セッションで機構仮説として支持した（条件一致＋書き込み単価が両群で収束）が、因果判定は未確定で、計装 E の「イベント行書き込み時間合計 W と stall 持続時間 R（H4 予測帯）の比較」でのみ決着します（セッション5 訂正: 旧 residual 定義は二重控除で廃止・判定は W vs R 単軸）。

- A（推奨・E 先行＋単一 build 同梱）：得るもの＝H4 の確認/反証＋安全網（明示失敗信号）＋wall 支配項除去の可能性＋個別承認/却下が実行時 env トグルで済む。失うもの・コスト＝build 1 回（増分 ~10-20 分）＋検証 run **~6.5-7 時間**（セッション5 正直再計算: Phase 3/4 は D2 OFF で 900s run ＋ doomed 確保 overhead・旧「4-5h」は過小だった）。
- B（次点・D2 のみ・early kill なし）：得るもの＝明示失敗信号のみ。失うもの・コスト＝壁時間節約不成立（片 seat 発火時、生存 seat が orphan hang で 900s 待たされる新発見のため）。
- B でない理由：early kill 付随変更なしと D2 の節約（480-610s/run 見積り）が実現しない。推奨が変わる条件：E の計測で H4 が反証（W が R を説明しない・W≤129s 反証帯）なら F は外し、E+D2+A3 に絞る。
- 実装はユーザー承認後（自己判断しない）。**実装準備完了（承認後即着手可能）**: stall task に E 判定基準事前固定（H4 確認／反証の数値閾値・結果を見てから動かさない）＋単一 build 実装チェックリスト（file:line・env 既定 OFF・検証マトリクス・切り戻し）＋harness early-kill 設計（orchestrator 棚卸し＋ツリー終了＋race ガード＋検証手順・セルフレビュー訂正3 反映）を記録済。harness 側 early kill（script 毎 ~5-10 行）は D2 と同時実装が前提。**セッション5 訂正（実装前静的レビュー・ムラゴン精査）**: (1) residual_sum の二重控除を解消（rc4/rollback は advance 経路＝adv 区内側で旧定義は evwrite を二重控除→負になり得→「W≥2S」自明成立の穴。訂正: slack=iter−pump−adv−barrier を別掲・判定は W vs R 単軸へ・「W≥2S」除去）。(2) Phase 3（H4 判定）は **D2 OFF 必須**（D2 は ~8005 発火だが cu/rollback イベントの 82% が 8006 以降に集中→D2 ON だと W が全区間分の ~18% しか測れず反証側へバイアス・確認判定を覆す）。(3) 検証所要時間を正直再計算 **~6.5-7h**（旧 4-5h は Phase 3/4 の D2 OFF 900s run＋doomed 確保 overhead を過小評価）。

**承認粒度補足（項目1・検証/承認の粒度・事実・各項目の選択はユーザー判断・詳細は stall task 単一build 実装チェックリスト）**:

- **(a) harness early-kill 既定 ON/OFF**: early-kill は harness 脚本変更（runner/vendor 非変更・env 無し）。個別制御は `-EarlyKill`/`-NoEarlyKill` スイッチ。**提案既定: orchestrator（online_battle_start.ps1）は ON** — 理由: 片 seat が D2 発火（exit 3）した際、生存 seat のプロセスツリーを早期 kill しないと orphan hang で 900s 待ち（KI-47）し D2 の壁時間節約（480-610s/run 見積り）が実現しないため。**この提案は early-kill 設計時に判断事項として提示したもの（自己判断ではない）・最終既定はユーザー判断**。
- **(b) 検証マトリクス時間内訳と Phase 4 トレードオフ**: 合計 **~6.5-7h** の内訳 = Phase 1（E overhead A/B・clean 2+2）~36min＋Phase 2（D2 検証・doomed≥4＋clean≥2）~55min＋Phase 3（H4 判定・**D2 OFF 必須**）~96-150min＋Phase 4（A3 A/B・D2 OFF）~3.4h。**Phase 4 の時間トレードオフ**: D2 ON 代替にすると合計 **~5-5.5h**（doomed を 8005 で ~6min cutoff）だが **A3 有効性低下**（A3 の標的 oscillation は 8006 以降・D2 ON では oscillation median fps≥40 判定基準を測れず完走率＋rc4/fps(entry→8005) で代替）。**推奨は D2 OFF（~6.5-7h）** — 理由: A3 判定有効性（oscillation median fps≥40 が A3 の主要判定基準）を保つため；D2 ON 代替は ~1.5h 節約に留まり A3 判定力を犠牲にする。**ただし選択はユーザー判断**（時間優先なら D2 ON 代替可）。
- **(c) 検証 run の一括 vs Phase 区切り**: **Phase 区切りは可能**（Phase 1→2→3→4 各々独立実行可）。**区切り可能点** = 各 Phase 完了後（中間報告可: Phase 1 → E overhead＋決定論ゲート (1)(3)(4)／Phase 2 → D2 発火/非発火＋early-kill 有効性／Phase 3 → W vs R の H4 判定／Phase 4 → A3 A/B）。各 Phase 単独所要: Phase 1 ~36min／Phase 2 ~55min／Phase 3 ~96-150min／Phase 4 ~3.4h（D2 OFF）または ~2-2.5h（D2 ON 代替）。**推奨は Phase 区切り** — 理由: 中間報告が挟め、後続 Phase を前結果で調整できる（例: Phase 3 の W 測定を踏まえて Phase 4 優先）；失うもの = 壁時間合計は一括と同じだがやり取り回数が増える。一括（全 Phase 同時 ~6.5-7h）も可だが中間報告不可。**選択はユーザー判断**。

### 2. 周期 checksum（desync 検出・A1）— 方針採用済・実装ゲート（C1・P1a）充足済（実装タイミングはユーザー判断）

**方針は採択済（新規推奨ではない）**: ユーザー 2026-12-16 に周期 checksum 照合 N=10＋高速 hash 併用が採決済（decision `2026-12-16-periodic-checksum-n10-design.md`・裁定「方針採用済み」）。**実装ゲート（性能改善検証 C1・P1a）は充足済**: C1 完了（既定ON adoption・flip ゲート全3本 PASS＋cross-run 16496/16496 完全一致・task `2026-12-16-c1-pursue-determinism-fix` Status 完了）／P1a drift 0 検証 PASS（adoption 条件3・2026-12-16）。よって残る判断は「実装タイミング」のみ（ユーザー判断・perf task 解釈: 「N=10 設計は再検討対象・ユーザー判断」）。tech blocker は無い。

- **T2 成立性（本セッション精査）**: A1 自身の測定（検出遅延・決定論非退行）には**まず実装が要る**（周期 gating＋desync 注入 observer 未実装）— 現行 exe＋短 run だけでは測れない。コストは per-frame 実測の償却計算でしか得られない: decision は高速 hash（xxHash64・32MB ~1-3ms → N=10 償却 ~0.1-0.3ms/frame）を採用；現行 FNV-1a（実測 2.7ms）償却＝0.27ms/frame（いずれも headroom 内）。**判定 exe 照合済**: 現行 canonical Release LTCG（vendor dc20313・manifest 9ff51d83c231084f・gate RELEASE_OK）が判定 exe；natfix build3（12-15）は旧 dedicated build で非該当。「build3 後」前提（CPU 競合回避）は充足済。
- **推奨（実装タイミング）**: ゲート（C1・P1a）充足済 → 実装可能・タイミングはユーザー判断（tech blocker 無し・判断待ちはタイミングのみ）。理由: decision の実装ゲート（性能改善検証 C1・P1a の後）は充足した — C1 完了（既定ON adoption・flip ゲート全3本 PASS＋cross-run 完全一致）・P1a drift 0 検証 PASS（2026-12-16）；本番 desync 検出は現状ゼロ（乖離が画面ズレ/stall としてのみ顕在化・エラー/ログなし）で、N=10 高速 hash コストは headroom 内（0.1-0.3ms/F）なので実装の見込みは立つ。推奨が変わる条件：特になし（ゲート充足済・残はユーザーの着手判断）。
- 短 run（<13000・stall 非到達）の価値: A1 実装後の信頼できる counter 取得（stall 帯より前に完走 → timing flush）と **A2（mid-run save-load）／A3（depth 分布）** の測定（周期 checksum 実装不要）。
- 実装と既定挙動変更は測定結果を見てから（ユーザー条件）。詳細: rollback task A1 節「短 run 測定成立性精査」＋decision `2026-12-16-periodic-checksum-n10-design.md`。

### 3. 候補#1（full base 間隔 N=10→60）— 既定化保留

推奨は既定化保留（現行 exe で再計測）です。理由は、旧 exe 判定では正味 0.16-0.21ms/F が不足分 0.12 をカバーしたが、現行 exe（dc20313）再評価では #1 単独 2 サンプル平均 +0.080ms/F で不足分未満（BELOW）、combined（N=60+delta）+0.200 は 1 サンプルのみで load variance が劇的に大きく、判定材料が不均一のためです。

- A（推奨・保留＋stall 修正後に再計測）：得るもの＝証拠に基づく判断（clean N=60 run を増やして正味を確定）。失うもの・コスト＝その間 shortfall 0.12ms/F 未解消。
- B（次点・combined +0.200 の 1 サンプルでただち既定化）：得るもの＝full save amortization の潜在利益。失うもの・コスト＝ノイズ可能性大（load 側が rollback 数で 190 vs 57 と変動・単 run net は unreliable）。真値が +0.080 なら不足。メモリ +0.47GB/instance。
- B でない理由：不均一な材料での既定化は支持されない（current-task.tsv 記録「0.12 shortfall reliably cover 構成なし」）。推奨が変わる条件：現行 exe で clean N=60 run が 2 サンプル以上一貫して正味 ≥0.12。なお決定論ゲートは通過済（軌道集合不変）なので既定化自体は安全側。
- 再計測は stall 修正に block — 注: stall は **N 非依存・delta 非依存**（三重反証: N=10 も timeout）ため、block は N=60 固有ではなく **stall 脆弱性自身**。（「N=60 clean 0/3・timeout 率 ~75%」は **r3 旧 exe（23884a6）集計**；現行 exe（dc20313）では N=60 OFF（delta OFF）は clean あり（n60_off_r2 等・#1-alone 2 サンプルの basis）、N=60 ON（delta ON）は timeout（n60_on_r2／n60_on）・combined は clean 1 サンプルのみ）。却下時影響：shortfall 0.12ms/F 残留（60fps 目標未達・現状 ~1.18 vs 目標 ~1.3）。

### 4. 乖離機構(i) 自前 resim カウンタ — 実装待ち（主線区切り後）

推奨は主線区切り後の実装です。理由は、ユーザー決定（2026-12-17）で修正方式＝自前 resim カウンタ方式が本命と確定済みだが、実装は「主線区切り後の判断事項」と記録されており、別トラック（性能/既定化主線）と統合 timing を揃えるためです。

- A（推奨・主線区切り後に実装）：得るもの＝rollback 再シミュレーションが unfilled slot を消費する既知乖離機構（itrace で SUPPORTED）の除去。失うもの・コスト＝主線区切り判断まで着手しない。
- B（次点・今すぐ実装）：得るもの＝乖離除去の早期化。失うもの・コスト＝主線統合 timing とずれる（ユーザー決定に反する）。
- B でない理由：ユーザー決定が主線区切り後と明記。設計は完了済（最小変更案・変更箇所具体化・検証 run 設計あり・コード変更なし）。

### 5. remainder delta 化 — **決定済（2026-12-17）: 非既定化**

**ユーザー決定確定（2026-12-17）: 非既定化。env `PS2X_REMAINDER_DELTA` 既定 OFF 維持・コード削除は今回なし・判断待ち項目から除外。詳細: `docs/ai/decisions/2026-12-17-remainder-delta-not-default.md`。**

推奨は非既定化（決定として採用）。理由は、delta 単独の正味効果 ≈0（-0.001ms/F・range -0.005..+0.003・N=10）で測定可能な削減をもたらさず（static block の flag が RAM 書き込み毎に設定され skip が発火希少）＝「無益」だからです。以前の「ON arm が不安定と相関」は**順序・環境の交絡**（stall 三重反証: stall は delta 非起因・pre-existing・intermittent・N=10 も timeout）であり、delta の理由ではない（perf task: 推奨の理由は「不安定」から「無益」へ迁移）。

- A（推奨・非既定化）：得るもの＝無益な既定化（benefit ≈0）の回避。失うもの・コスト＝ring メモリ ~0.13-0.26GB 削減機会（理論値・実測では常駐メモリ削減せず）。
- B（次点・設計 pursued）：得るもの＝iop.owned 2MB skip の実現可能性。失うもの・コスト＝mutation site 監査＋プロトタイプ＋.114 gate（blocked・使用不可条件継続）の工数。
- B でない理由：benefit ≈0 が same-session 実測。推奨が変わる条件：skip が発火する区間（changed_frames=0 かつ mutable）で実測削減が出れば。

### 6. N=30（ring 64・メモリ抑え）— 性能主候補でなくメモリ節約代替

推奨は性能主候補でなくメモリ節約代替です。理由は、N=30 単独 +0.064ms/F は不足分 0.12 未満（BELOW・1 サンプル）だが、peakWS を N=10 近傍（~1.78GB）に保持し N=60 の +0.47GB（2.235GB）を回避するためです。

- A（推奨・メモリ抑え代替として位置づけ）：得るもの＝ring 64 維持でメモリ N=10 近傍・retention budget 36（window 10-13 に対し安全）。失うもの・コスト＝save amortization は N=10〜N=60 中間で減弱（未計測）・性能は不足分未-cover。
- B（次点・性能対策として採用）：得るもの＝なし（+0.064 < 0.12）。失うもの・コスト＝判定材料としての位置づけ曖昧化。
- B でない理由：単独では shortfall を cover しない。推奨が変わる条件：メモリが配布先機の制約になる場合（N=30 は中間解として有効）。

### 7. spu2.ram 省略 probe — 候補#1 判断とセット

推奨は候補#1（項目 3）判断とセットです。理由は、設計済（**~0.2ms/save 削減見込み** — これは **save 1 回あたり**（spu2.ram 2MB copy・memcpy ~10GB/s 試算）であり per-frame でない。per-frame 換算は save 頻度依存: iopRam #2a 前例 ~1 save/step → **~0.2ms/F 規模**で数値上は shortfall 0.12 を超えるが、reference は「正味 ms/frame は save 頻度依存 → **probe 実測要（見積り・確定しない）**」と明記＝**未確定**。audio 整合（fade-out/in）＋IRQ 計装前提・未実装）だが、#1 が保留なら性能改善の代替候補として、#1 が確定なら併用/排他の判断が要るためです。**0.2（save）と 0.12（frame）を単位換算せず直接比較しないこと。**

- A（推奨・#1 判断とセット）：得るもの＝性能改善の代替手段を温存。失うもの・コスト＝IRQ 計装前提の実装工数。
- B（次点・単独で朝に判断）：得るもの＝早期着手の可能性。失うもの・コスト＝#1 との併用/排他関係が未整理で着手すると手戻りになる。
- B でない理由：#1 との併用/排他が未整理。推奨が変わる条件：#1 が明確に非cover と確定し性能改善が必要になれば。

### 8. ホールパンチ（外部接続）— 実装未着手（stall 検証後）

推奨は stall 検証（項目 1）後です。理由は、接続方式の主軸は決定済（ホールパンチ：STUN＋MQTT RoomId 交換＋受信時ホールパンチ・UPnP はフォールバックのみ・中継サーバ不採用）だが、loopback RTT<1ms で既に oscillation が発生し、実 network RTT（30-100ms）は rollback depth を増やして risk を増幅するため、stall 修正なしではホールパンチしても実用上不安定なためです。

- A（推奨・stall 検証後）：得るもの＝oscillation 解消を前提とした堅牢な外部接続。失うもの・コスト＝着手まで外部接続（ネットプレイ）未実現。
- B（次点・今すぐ実装）：得るもの＝早期化。失うもの・コスト＝GGPO ライブラリ改変（socket 公開＋サーバソケット共有 STUN・backlog 記録上 本命・パッチ範囲 ~10-25 行・ソース入手済）の割に、stall で実用上不安定なまま。
- B でない理由：socket 機構未解決（GGPO UDP ソケットはライブラリ内部）＋stall が real network で増幅。推奨が変わる条件：stall 修正で oscillation が解消確認できれば。却下時影響：外部接続未実現（LAN/loopback のみ）。

### 9. アプローチ根本見直し（semantic state 抽出／ネイティブ置換／gate 移行）— 最初 probe 承認済＋完了（step1 core 提供・主線2 へ handoff）＋方針転換承認（2026-12-17）／semantic state 解析は補足 14y まで完了・個別判断（scheme 採用／field 意味／runtime 証拠／portability）は項目 11 参照

調査・設計完了（`reference/approach-native-rethink-design.md`）。現行アプローチ（エミュレータ基準＋full machine save）は **depth 3/7 予算が save 側単独では到達不可**と実証済（step 6.25ms 律速・save=0 でも depth 1 上限）。見直しの主軸は semantic state 抽出（既存チャネル乗車で実装可能・漏れ検出器＝semantic hash ∥ full checksum 並行照合・確度中）／IOP 分離 gate（battle RPC audio-only は仮説未検証・確度中〜低）／gate 移行（semantic hash 主軸・確度中）／段階移行（全機構 env ゲート既定 OFF・stall Phase 1〜4 後）＋候補選定基準「ネイティブ移植の強みを使うか」更新提案（判断はユーザー）。

- 最初 probe（推奨）: **post-C1 step 分解再プロファイリング**（IOP RPC トラフィック＋dirty page 分布を同一 run 同梱）。理由: step が硬い律速で、内訳が観点2/3（IOP gate・ホットパス）の sizing をすべて gate する; run7 [step-prof] observer pattern 再利用（pre-C1 既知・post-C1 未計測）; env ゲート・挙動不変; ~1 run コスト。得るもの: IOP gate／guest ホットパス native 置換の着手可否と規模判断。失うもの・コスト: .104 run 1 本（stall Phase 1〜4 後・runner 直列）。却下時影響: エミュレータ基準残留（depth 1 上限実証済）・depth 3/7 到達の可能性は一旦撤回。
- ソース管理整備（推奨）: runner_sources mirror 再同期（**ggpo_session 621/133 行遅れ**・main.cpp/ps2_runtime 未反映・**iop_* 7 files カバレッジ gap**）＋RUNNER_SRCS リスト拡張＋自前改変 manifest 文書化（nested repo `origin/main..HEAD` = 自前改変一覧・local-only）。理由: register_functions.cpp が mirror のみ tracking の単一保全点＋ゲストコード改変の前提条件（差分追跡・再生成再適用）。タイミングはユーザー判断（push 時 vs milestone 時 — decision 2026-12-14 に「依然としてユーザー判断」と記録済）。得るもの: 保全完全性・上流分離の manifest 化。失うもの: 小（スクリプト修正＋同期実行）。却下時影響: stale mirror 残留（即時の実害なし・ゲストコード改変の前提未充足）。
- 旧禁止「生成済み guest コード・ELF・IRX の変更」（R004/R010 調査スコープ記録）の**解除範囲はユーザー判断**（本指示はゲストコード改変をソース管理条件付きで候補 category として扱う → 未確認のまま確定扱いしない・hand-written 層優先を推奨として記録）。

### 10. save 再設計の最初 probe（f-1 owned transition flag）承認 判断待ち（2026-12-17 新增）

調査・設計完了（`reference/save-redesign-candidates.md`）。save ≤0.5ms/frame は組合せ（f-1＋e-1＋e-2＋N=60 または a）で境界的到達可（~380-400us/F 試算）だが、**depth 3/7 は save 設計単独では到達不可**。

- 最初 probe（推奨）: **f-1（owned transition flag）**— 変更最小 ~5-10 行・basis 最強（REMAINDER_PROF owned changed_frames=0/3000 static）・resim-safe 設計済・env は既存 `PS2X_REMAINDER_DELTA` 流用。得るもの: save ~0.18ms/F 削減への最短経路検証＋skip 発火率 ≥80% かつ save 削減 ≥0.15ms/F かつゲート PASS の事前固定判定。失うもの・コスト: build 1 回＋counter A/B（.104・sample ≥2）＋決定論ゲート（.114）。却下時影響: save 現行 1.22ms/F 残留・≤0.5ms への組合せ経路が未検証のまま。
- 項目 9 の probe（step 分解）とは**独立して並行キュー可能**（別 build/run・save 側 vs step 側）。両 design を通した単一 probe キューとする場合の推奨: **step 分解を先**（step が main 線の律速・内訳が方向を決める）— f-1 は save 側 quick win として随時投入可。

### 11. semantic state 抽出の個別判断（scheme 採用／field 意味／runtime 証拠／portability／runbook 判断点 D1-D3）— **11a 決着済（2026-12-18: scheme (b) 本命採用（条件付き））／11b・11d・11e 判断待ち**（2026-12-18 新增・解析は補足 14y まで・第二批: 裏取り／監査／runbook／round-trip／analyzer／P2 再計算・第三批: .114 拡張検証／cross-frame restore／P1・P3 再計算・第四批: cross-frame 全frame／full-slot 仕様具体化／analyzer 異常系／probe 判定基準事前固定・第五批: outside bone prior／full-slot validator／analyzer fuzz／P4 設計＋parser プロトタイプ 完了済・E1-E4 証拠run 実施済（11c・判定 E1 PRE-RUN／E2・E3・E4 SUCCESS／ゲート DETERMINISTIC）・11e = D1-D3 精査・11a 決着（2026-12-18: scheme (b) 本命採用（条件付き））＋第一批 coverage run 完了（E4 6/6・ゲート 5/5・coverage 10.4/12.3%））

経緯: semantic state 抽出（項目 9 の主軸）の詳細解析は補足 14y まで完了（`reference/semantic-state-mapping.md`）。field 機構は確定（+0x18/+0x5c/+0x64/+0x68/+0x70/+0x04/+0x0C/+0x10・意味は未確定）。scheme(b) 訂正（rec+0x64 ≠ type table +0x10 → +0x68 は 4B 保存要・+0x70 のみ 0B 再導出可 21/21）・portability 確認（v5≡step2_Ph 同一 config 一致・決定論的 heap）・timer gating は offline 判別不能（全 dump timer=0）・runtime 証拠ログ設計済（未実施・semantic task 後続6項目 項目1）。

- **11a. scheme (a)/(b) 採用** — **決着済（2026-12-18・ユーザー決定）: scheme (b) 再導出方式を本命採用（条件付き）**。
  - 経緯/条件: scheme(a)=content 保存（上限 43,520B/player・sharing で 413B まで削減可）。scheme(b)=再導出（訂正後 最小 4B +0x68 state base・+0x70 は 0B 再導出可）。scheme(b) は type table＋state table template の static/再構築可能が前提（**未確認** — write-trace 要）。full snapshot=全 rdram（再導出不要）→ scheme(b) 便益は semantic/partial load 限定。
  - 数値: scheme(a) 43,520B/player（上限）vs scheme(b) 最小 4B（＋entry content）。413B diff=per-player（prefix 1496B 共有）。
  - 推奨: **semantic load を追うなら scheme(b) 訂正版（4B＋entry content）が容量で優位**（scheme(a) 43,520B に対し小）、ただし **template static 性未検証依存**。**scheme(a) が堅牢性で優位**（導出依存なし・content 直接）。full snapshot は既に再導出不要にする → (b) 便益は semantic/partial load 限定。
  - 根拠＋反証可能性: 根拠＝(b) 訂正後 最小 4B（rec+0x64 乖離実測・14x）は (a) 43,520B より遥か小；template static 性は previously 未確認だったが **E4 SUCCESS（2026-12-18）で static 確認**（type_sig 一定＋state_sig 14（player,act）群安定）→ **scheme (b) 再導出の前提成立・(b) 実用化を支持**（容量優位: 最小 4B＋entry content）。留意: 全面（全 action）未検証（本次入力 14 群のみ）＋bone/secondary 再導出決定論は rollback test 待ち（第五批 prior favourable）；scheme (a) は堅牢代替として不変（導出依存なし・43,520B）。反証可能性＝write-trace（E4）で template が動的（署名変化）なら (b) 崩壊→(a) 要る；template static（E4 stable）なら (b) 成立。**方式決定そのものはしない**（ユーザー判断）。
  - **第四批更新（2026-12-18・判断材料のみ・採用決定はしない）**: cross-frame restore 全frame拡張（9 ペア・.104≡.114）で定量 — **state_head（band+0xD2C 64B）diff=0 全ペア→当該領域の template static 性の弱い支持**（scheme b の前提だが・E4 の type/state table template static 検証は依然要）；band_rest（subset capture 外 in-band 動的小計数）1–81B 分散→**full-slot（16,947B）は in-band 漏れ連言発火 0/9（subset は 9/9）**。full-slot 仕様具体化済（semantic task §項目2 第四批具体化: 11seg/16,947B 内訳・restore 順序・hash 入力・連言+fallback 発火条件・env 既定 OFF・決定論ゲート・受入条件 (a)-(e)・subset 比較）→ **full-slot＝主計画候補・subset＝次点**。scheme (a)/(b) 採用＋full-slot/subset 選択は依然ユーザー判断待ち（E4＋実装検証）。**[第五批更新（2026-12-18・判断材料のみ・採用決定はしない）: outside bone/secondary 再導出性の prior をオフライン定量済（`semantic_outside_bone_quantify.py`・全 253 ペア）— bone/secondary ページ（0x01E76xxx・4KB）89.9% stable・entity-static 17 ペア中 16 の bone 変化は全例 gF18（rec+0x18）／tick（rec+0x5c）＝capture 済み driver 変化を伴い・**gF18/tick static で bone 変化は 0/253** → bone は capture 済み entity 状態駆動の強い支持＝full-slot 再導出可能の prior favourable（詳細は「未確認」節 outside bone エントリ・確定は実装時 rollback test 待ち・gF18/tick 意味未確定）。full-slot＝主計画候補は不変；scheme (a)/(b)＋full-slot/subset 採用は依然ユーザー判断待ち。**]
  - **決着（2026-12-18・ユーザー決定）**: **scheme (b) 再導出方式を本命採用**。採用確定条件＝(1) 全面（全action）static 確認（第一批 部分充足: E4 6/6 SUCCESS・tsig 一定・54 群 ssig stable・ゲート 5/5 DETERMINISTIC・coverage P1 10.4%/P2 12.3% class gap 残）＋(2) bone 再導出 rollback test 通過（未実施・host 側 capture/restore 実装要・設計済）。**scheme (a)（content 保存・43,520B/player・導出依存なし）は堅牢代替として保持**（条件失敗時 fallback）。既定化は都度判断のまま。実装設計正典: `reference/semantic-implementation-design.md`（ホスト側／ゲストコード改変の明示分割・ゲストパッチ 0 期待・パッチ追跡テンプレート付き）。詳細: `decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`。注: full-slot/subset の選択は依然判断待ち（本決着は scheme (a)/(b) のみ）。
- **11b. field 意味確定**（+0x18/+0x5c/+0x68/+0x70）— 判断待ち。
  - 経緯/条件: 機構は確定（14w/14x: +0x18=gF18 snapshot・+0x5c=tick・+0x68=state table pointer・+0x70=phase substructure pointer・gF18 単位=frame counter・timer A=event/B=per-frame decrement）、意味は未確定。意味確定には runtime 証拠（E1-E4）＋ gameplay 検証が要る。
  - 推奨: **保留（runtime 部分証拠取得済・2026-12-18）**。根拠＝機構確定；E1 が部分証拠提供 — p64（rec+0x64）と t10（type_entry+0x10）は spawn（f=5519）から乖離する別フィールドだが、**+0x18/+0x5c/+0x68/+0x70 の全面意味確定は依然 runtime 証拠＋gameplay 検証要**。反証可能性＝意味仮説は runtime 証拠（E1 部分＋後続 probe）で確認/反証可能。
- **11c. runtime 証拠取得**（rec+0x64 乖離／type table base 書き込み元／timer gating／template static 性）— **実施済（2026-12-18・.104 ninja dev・承認済）**。判定: E1 PRE-RUN（p64/t10 は spawn f=5519 から乖離・別フィールド）／E2 SUCCESS（tb は f=66 guest 書き込み・state-load 4400 再書き込みなし）／E3 SUCCESS 部分（timer A/B 8/168・mixed gating）／E4 SUCCESS（template static・14 群安定）／ゲート DETERMINISTIC（87/87）。バッファ化修正（per-frame cerr 律速・OFF 対照 72x・ON 42 秒/8700 frame）。詳細: runbook §1＋semantic task Status。
  - 経緯/条件: 統合ログ設計完了（semantic task 後続6項目 項目1: E1-E4 単一 run・env `PS2X_SEMANTIC_EVIDENCE`・1-2 run ~15-35 分・決定論ゲート・.114 適用可・録画非接触/判定 exe 非上書き）＋第二批裏取り訂正 C1-C3（E1/E2 sampling-first・挿入箇所 main.cpp:691-770 step 直後・build 経路 ninja dev 既定）＋**runbook §1（実行粒度用意・v5 recipe inline）**＋**判定プロトタイプ `tools/analysis/e1_e4_log_analyze.py`（合成 fixture selftest 34/34 PASS・第四批異常系: 重複 frame 行／順序逆転／壊れ行／空ログ／E2 ev-only→INDETERMINATE 或 caveat・境界ケース・env/接頭辞衝突チェック済）**。probe 実施＝別判断（本タスクは probe 実施しない）。
  - 推奨: **実施済（2026-12-18・E1-E4 証拠run 完了・承認済・.104 ninja dev・バッファ化修正済）— 残る判断は 11b（field 意味）／11d（portability）／11e（D1-D3・実施時判断）（11a 決着済: scheme (b) 本命採用（条件付き）・2026-12-18）**。判定＝E1 PRE-RUN（p64/t10 は spawn f=5519 から乖離・別フィールド）／E2 SUCCESS（tb[0x30BA48] は f=66 guest 書き込み・state-load 4400 再書き込みなし）／E3 SUCCESS 部分（timer A/B は 8/168 のみ・mixed gating）／E4 SUCCESS（type_sig 一定＋state_sig 14（player,act）群安定→template static・**scheme (b) 再導出の前提確認**・全面未検証・bone 再導出は rollback test 待ち）／ゲート DETERMINISTIC（87/87 全 field 一致）。根拠（履歴）＝E1-E4 は scheme 採用（11a）・field 意味（11b）の前提で、単一 run 統合でコスト最小（1-2 run）。反証可能性＝E1-E4 成功/失敗判定証拠は事前固定（項目1）；結果が scheme(b)・field 意味仮説を支持/反証（E4 stable→(b) 支持・per-frame 再解析で timer A=イベントゲート確定／walk blocking は misattribution 訂正＝semantic task 検証準備節）。詳細: runbook §1＋semantic task Status。
- **11d. cross-machine portability**（2 台コンソール）— 判断待ち。
  - 経緯/条件: 同一 config 2P portability は確認済（v5≡step2_Ph 一致・決定論的 heap・14y 項目3）。cross-machine（2 台コンソール）は未検証（.114 は host copy で独立 instance でない）。
  - 推奨: **保留**。根拠＝同一 config 確認済・cross-machine は 2 台実測要。反証可能性＝cross-machine run で heap address 決定論の machine 横断を確認/反証可能。
- **11e. runbook 判断点 D1-D3（実施時判断）— 精査済（2026-12-18 第二批・決定はしない）**: 詳細＝`reference/semantic-evidence-probe-runbook.md` §4。
  - **D1 性能 probe build 出力（判定 exe 非上書きとの両立）**: (a) release ツリー増分上書き（past practice post-c1:42）＝所要 増分 LTCG ~15-30 分（実測）・決定論影響なし（計装 env OFF inert＋判定 run も env OFF → 挙動不変）・判定 exe = **ファイル上書き**（recipe 同一＋inert 保証 → 判定能力維持・**build 前 exe copy backup で復元可能**）・録画影響なし・切戻し＝backup 復元 or vendor checkout＋rebuild。 (b) 判定 exe 別出力ディレクトリ＝所要 full build ~30-60 分（見積り・実測なし）・決定論/録画影響 (a) と同一・判定 exe = **非上書き**（baseline 構造的無傷）・切戻し＝ディレクトリ削除（kilo-safe-rmdir）。 **推奨: 制約を「判定挙動不変」解なら (a)＋build 前 exe copy backup**（実測実績あり・最短所要・inert 保証・backup で上書き可逆）；**「ファイル非接触」厳密解なら (b)**（コスト＝full build ~30-60 分）。理由＝(a) 実測 15-30 分 vs (b) 見積り 30-60 分・差は判定 exe の「ファイル上書き」有無のみ。決定＝ユーザー。
  - **D2 E1 KI-42 rec page trace の window 配線**: (a) sampling-only（既定）＝所要 0（配線なし）・決定論影響なし（読取のみ）・判定 exe/録画 影響なし・限界＝「who」（writer RIP）不明（onset＋which side のみ）。 (b) window 配線＋短窓 trace＝所要 配線 ~0.5-1 日（runGapTest window 制御 7858/7911 の localplay path への拡張＝コード変更＋build 15-30 分＋テスト）＋trace run・決定論＝**VEH trap＋single-step replay → guest 実行経路が変化 → 決定論ゲート必須**・page trap＝heavy（step +16-65% 推定・証拠 run 専用・判定不可）・切戻し＝配線除去。 **推奨: (a) sampling-only 既定**。理由＝E1 は onset＋側で判定完結；「who」は type10 側変化なら E2（KI-42 static page・配線不要）で取得可、rec64 側変化かつ writer 同定が要れば其后 (b)（YAGNI・先回りは wiring コストムダ）。決定＝ユーザー。
  - **D3 周期 full snapshot 間隔 N**: (i) 毎 frame full snapshot＝KB級目的達成せず（32MB×頻度）。 (ii) 漏れ検出トリガーのみ（連言検出時のみ snapshot）＝周期コストゼロ・hash collision 時の安全網なし（64bit hash なら無視可）。 (iii) **sparse periodic N≥300＋漏れトリガー**＝amortized コスト 32MB memcpy ~3.2ms（@10GB/s）÷300 ≈ **~0.011 ms/F**（0.12 ms/F budget 比 無視可程度）；N=60 だと ~0.053 ms/F（budget の 44%・過大）。 **推奨: (iii) N≥300＋漏れトリガー**。理由＝連言（full crc 変化 ∧ semantic hash 不変）は未 capture 変化を全て検出・周期 full snapshot は hash collision 失敗への二重安全網・N=300 で amortized 無視可。N 最終値＝実装 parameter（制約＝amortized ≤~0.01-0.02 ms/F → N≥300）。決定＝実装時。
  - **性能 probe 実施（P2→P1→P3）— 判断待ち（第四批 基準事前固定済）**: runbook §2.5 に数値成功基準を事前固定 — P2 残存 ≤0.05／P1 各 ≤0.10／P3 ≤0.02 ms/F・sampling overhead ≤3% of step（≤0.19 ms/F・目標 ≤1%）・再 run 条件 6（state hash 不一致／overhead 超過／正規化残差 >0.05／point 残存 > 閾値／battle 窓未達／point 物理 bound 外）。推奨順序 P2→P1→P3（最小組合せ P1+P2 で 0.35ms shortfall 帰属）。**P4（vifgif sub-split）は既存ログから不可**（vifgif_ns 単一集約 cumulative・GIF/VIF/DMA sub-counter＋battle-entry snapshot 要・スクリプト化せず）。実施＝別判断（D1 build 出力判断が前提・post-c1/semantic task Next Action）。
  - **上記いずれも決定しない**（材料提示・実施時/実装時のユーザー判断）。
- units/scale secondary・七星 lamp 保留（変更なし）。**field 意味確定しない・scheme 採用しない（→ 2026-12-18: scheme (b) 本命採用（条件付き）決定・11a 決着参照）・probe/build/既定化/runner 変更しない**。

## 終わっていること（判断不要）

- stall 機構の具体化（持続的 pacing oscillation・deadlock/storm ではない）＋修正候補 E/D2/A3/F の実装可能レベル設計＋D2 閾値 offline 検証（clean 非発火 margin 41%・doomed 8/8 発火）＋H4 反証検証（機構仮説支持・因果判定は E 待ち）＋実装前レビュー（exit 3 伝播正常・D2 設計ギャップ発見・F valve 64-append 推奨・単一 build 案）— すべて記録済（stall task file）。コード変更なし・run なし・.114 非接触。
- 候補#1／remainder delta／N=30 のカウンタ実測は完了（判定材料は上記項目 3・5・6）。

## 未確認（判断に影響するもの）

- H4 の OS-level 機構（書き込み blocking vs AV scan vs descheduling 相関）— E の W vs R 比較（H4 予測帯）でのみ決着。項目 1 の推奨は変わらない（H4 が真でも偽でも E 先行は同じ）。
- 候補#1 の現行 exe 正味（clean N=60 run 増による）— stall 修正後。項目 3 の保留判断を確定させる。
- **outside bone/secondary 再導出の決定論（第四批設計論点・項目11a/実装に影響）**— full-slot semantic hash は outside bone/secondary（0x01E76xxx・143,489–960,031B/pair）を除外 → rollback 時 bone が entity state から決定論的に同一再導出されなければ漏れ連言（full crc 変化 ∧ semantic 不変）が毎 frame 発火 → full snapshot fallback 高頻度。実 rollback では bone 同一再導出（決定論）→ full crc 一致 → 発火しない **前提だが・実装時検証要**（E1-E4/rollback test）。何が分かれば確定するか: bone 再導出の決定論性（E1-E4/rollback test）。**[第五批項目1 更新（2026-12-18・判断材料のみ・決定はしない）: offline prior 定量済（`semantic_outside_bone_quantify.py`・全 253 ペア）— bone/secondary ページ（0x01E76000-0x01E76FFF・4KB）は 89.9% stable（3683/4096B・template）・dynamic 413B は per-player pose block（0xA18-0xF40）に集中；bone_page_diff 0-406B/pair（mean 137.6・P2_jump 最大/P1_x 最小）；action 変化時 mean 156.6 vs 同一時 64.1（idle でも動く＝animation-time 追従）；決定的 prior＝entity-static（action/pos/hp）17 ペア中 16 が bone 変化だが全 16 は gF18（rec+0x18）／tick（rec+0x5c）＝rec 内 capture 済み driver も変化・**gF18/tick も static で bone 変化は 0/253** → bone は capture 済み entity 状態（tick/gF18 frame counter）駆動の強い支持＝再導出可能の prior  favourable；bone/secondary は total outside の 0.00-0.06%（outside は non-bone rendering/scratch 支配）→ 漏れ寄与 minor。closest-entity（captured_diff=0）は pre-battle のみ・全 battle ペアは captured_diff>0（tick 進行）→ semantic hash は常に相違。 **制約: gF18/tick 意味未確定（項目11b）・相関は再導出の証明ではない・23 sparse frame → 確定は実装時 rollback test（ここではしない）**。rollback test 事前固定済: 判定条件＝restore 後再導出 bone ページが実 T+k と byte-identical／必要 frame≈16 以上（全 action/位相クラス×2P・k=1＋transition）／発火率閾値 ≤1%（>1% → uncaptured driver → bone/secondary capture or full-snapshot fallback）。乖離時軽減安価（dynamic 413B／ページ 4KB capture で KB級維持）。**scheme (b) 本命採用決定済（2026-12-18・条件付き）— rollback test は採用確定条件2（未実施・確定は本 test＋条件1 全面確認の通過待ち）**。]
- （解消）周期 checksum 判定 exe は照合済: 現行 canonical Release LTCG（vendor dc20313・manifest 9ff51d83c231084f・gate RELEASE_OK）が判定 exe、natfix build3（12-15）は非該当。A1 測定は実装が前提（項目 2・未確認ではない）。
- **網羅性注記（brief 8項目外の判断待ち・承認要事項の棚卸し・backlog/current-task.tsv/known-issues 現行記載より）**: (1) ggpo-hid-controller-test タスク（current-task.tsv 行21）に「判断待ち2件・フォロー調査はユーザー判断」: ①決定論19フレーム過渡乖離（frames 8229-8247・8248再収束）の帰属—rollback/barrier recovery artifact or real gap（深計測要）②「試合終了後自動停止CPU戦」観察—online runner は scene/match/CPU 遷移を日志せず logs から確認不能。項目9追加ではなく未確認節に注記する理由: 両件はコントローラ検証のフォロー調査判断で性能/stall/online 主線判断（brief 8項目）周縁・①は項目4乖離機構(i)と別現象（過渡的再収束 vs 機構(i)の恒久乖離）。(2) backlog/tsv の他判断事項（incremental LTCG 既定化・シングル向け最適化・profiles 分離）は全て条件待ち（再提示条件記録済・休眠）、NAT 外部接続タイミングは項目8がカバー → 即時の未カバー判断は他無し。(3) 別に承認要のドキュメント不整合3件（維持・未修正・詳細は完了報告参照）: current-task.tsv 行17（g3「P2-b Stage 1 実装進行中」）stale／AGENTS.md:152 blocker 文言が現行主線と不整合／current-task.tsv 行19（perf-investigation）が C1 を「probe 進行中・決定論ゲート＋性能A/B 待ち」と記載だが C1 は完了済（既定ON adoption・flip ゲート全PASS・P1a drift0 PASS）。**[2026-12-17 訂正: 3件すべて修正済（commit 328dd19・ドキュメント整合更新の常設ルールも同時記録）]**

## 詳細参照

- stall 対策（項目 1）: `docs/ai/tasks/2026-12-17-stall-vulnerability-investigation.md`（機構・E/D2/A3/F 設計・D2 検証・H4 反証・実装前レビュー）
- 周期 checksum（項目 2）: `docs/ai/tasks/2026-12-15-rollback-req-data-layout.md`（A1 2 層設計・N=10 推奨・測定計画）
- 候補#1／remainder delta／N=30（項目 3・5・6）: `docs/ai/tasks/2026-12-16-perf-shortfall-candidates.md`（カウンタ実測判定・rmd_repeat_r2／rmd_addl 再評価・trade-off 静的解析）
- spu2.ram probe（項目 7）: `docs/ai/reference/memory-reduction-investigation.md`＋perf task file（設計・IRQ 計装前提）
- 乖離機構(i)（項目 4）: `docs/ai/reference/divergence-mechanism-i-fix-design.md` §5（最小変更案・本命方式＝自前 resim カウンタ・ユーザー決定 2026-12-17）
- ホールパンチ（項目 8）: `docs/ai/decisions/2026-12-16-external-connection-tonight-cancelled-stun-mqtt-premise.md`＋`docs/ai/reference/nat-stun-mqtt-implementation-design.md`＋backlog 保留項目(3)
- アプローチ根本見直し（項目 9）: `docs/ai/reference/approach-native-rethink-design.md`（§12 推奨順序・§11 候補評価表）＋task `docs/ai/tasks/2026-12-17-approach-native-rethink.md`
- save 再設計（項目 10）: `docs/ai/reference/save-redesign-candidates.md`（§5 probe 計画）＋task `docs/ai/tasks/2026-12-17-save-redesign-investigation.md`
- semantic state 個別判断（項目 11）: `docs/ai/reference/semantic-state-mapping.md` 補足 14y（scheme(a)/(b) 比較表／portability v5≡Ph／timer 判別不能＋per-frame log 設計／rec+0x64 乖離 静的 dead end＋最小ログ設計）＋task `docs/ai/tasks/2026-12-17-semantic-state-extraction-probe.md`（後続7項目＋後続6項目設計 項目1-2＋裏取り／監査節＋第二批＋第三批（.114 拡張検証／cross-frame restore／P1・P3 再計算）＋第四批（cross-frame 全frame 9 ペア／**full-slot 仕様具体化 §項目2 第四批具体化**／analyzer 異常系 34/34／probe 判定基準 事前固定））＋性能 probe 順序（項目5・後続6項目 項目3）: `docs/ai/tasks/2026-12-17-post-c1-step-prof-probe.md`＋**runbook（E1-E4 実施＋P2→P1→P3＋§2.5 判定基準 事前固定＋P4 既存ログから不可・承認後そのまま実行可能な粒度・判断点 D1-D3）: `docs/ai/reference/semantic-evidence-probe-runbook.md`**＋決定 **`docs/ai/decisions/2026-12-18-semantic-scheme-b-adopted-conditional.md`**（scheme (b) 本命採用（条件付き）＋タグ記録）＋実装設計 **`docs/ai/reference/semantic-implementation-design.md`**（ホスト側／ゲストコード改変分割・ゲストパッチ 0 期待）
- 現行状態の正典: `docs/ai/current-task.tsv`（perf task 行・stall task 行）