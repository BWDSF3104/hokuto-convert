# 朝の判断材料 全件集約（2026-12-17 深夜 → 朝）

**Status**: 判断待ち（全 8 項目・本ファイルは材料提示のみ・自己判断なし）
**Date**: 2026-12-17
**性質**: 判断待ち項目の集成。項目は提示順＝優先度（作業を止めている順）。各項目＝推奨＋理由＋得るもの/失うもの＋次手順＋却下時影響＋詳細参照。詳細は各 task file / decision / reference へ。

## 結論（1 行）

判断待ち 8 項目すべて材料収集完了。推奨順序は「stall 対策の実装承認（計装先行・単一 build 同梱・全 env 既定 OFF）→ 周期 checksum A1（方針採用済・実装は性能検証 C1/P1a 後＋ユーザー判断）→ 候補#1 既定化は保留（現行 exe 再評価で判定材料不均一・stall 修正後に再計測）→ 乖離機構(i)（主線区切り後）→ remainder delta／N=30／spu2.ram probe（非既定化または待ち）→ ホールパンチ（stall 検証後）」。stall 修正が他の多く（候補#1 再計測・online 計測信頼性・ホールパンチ実現性）の前提になる。

## 判断待ち項目（優先度順・推奨付き）

### 1. stall 脆弱性対策（計装 E／fail-fast D2／イベント行 buffering F／lag throttle A3）— 実装承認待ち

推奨は E（計装）先行・単一 build に E+D2+F+A3 同梱（全 env 既定 OFF）です。理由は、stall が全 online 構成の blocker で、他の多く（候補#1 再計測・online 計測の信頼性・ホールパンチ実現性）の前提になるためです。イベント行書き込みが wall を支配する仮説（H4）は今回セッションで機構仮説として支持した（条件一致＋書き込み単価が両群で収束）が、因果判定は未確定で、計装 E の「イベント行書き込み時間 と 未説明残時間」の比較でのみ決着します。

- A（推奨・E 先行＋単一 build 同梱）：得るもの＝H4 の確認/反証＋安全網（明示失敗信号）＋wall 支配項除去の可能性＋個別承認/却下が実行時 env トグルで済む。失うもの・コスト＝build 1 回（増分 ~10-20 分）＋検証 run **~6.5-7 時間**（セッション5 正直再計算: Phase 3/4 は D2 OFF で 900s run ＋ doomed 確保 overhead・旧「4-5h」は過小だった）。
- B（次点・D2 のみ・early kill なし）：得るもの＝明示失敗信号のみ。失うもの・コスト＝壁時間節約不成立（片 seat 発火時、生存 seat が orphan hang で 900s 待たされる新発見のため）。
- B でない理由：early kill 付随変更なしと D2 の節約（480-610s/run 見積り）が実現しない。推奨が変わる条件：E の計測で H4 が反証（残時間が書き込みで説明付かない）なら F は外し、E+D2+A3 に絞る。
- 実装はユーザー承認後（自己判断しない）。**実装準備完了（承認後即着手可能）**: stall task に E 判定基準事前固定（H4 確認／反証の数値閾値・結果を見てから動かさない）＋単一 build 実装チェックリスト（file:line・env 既定 OFF・検証マトリクス・切り戻し）＋harness early-kill 設計（orchestrator 棚卸し＋ツリー終了＋race ガード＋検証手順・セルフレビュー訂正3 反映）を記録済。harness 側 early kill（script 毎 ~5-10 行）は D2 と同時実装が前提。**セッション5 訂正（実装前静的レビュー・ムラゴン精査）**: (1) residual_sum の二重控除を解消（rc4/rollback は advance 経路＝adv 区内側で旧定義は evwrite を二重控除→負になり得→「W≥2S」自明成立の穴。訂正: slack=iter−pump−adv−barrier を別掲・判定は W vs R 単軸へ・「W≥2S」除去）。(2) Phase 3（H4 判定）は **D2 OFF 必須**（D2 は ~8005 発火だが cu/rollback イベントの 82% が 8006 以降に集中→D2 ON だと W が全区間分の ~18% しか測れず反証側へバイアス・確認判定を覆す）。(3) 検証所要時間を正直再計算 **~6.5-7h**（旧 4-5h は Phase 3/4 の D2 OFF 900s run＋doomed 確保 overhead を過小評価）。

### 2. 周期 checksum（desync 検出・A1）— 方針採用済・実装は性能検証後（実装タイミングはユーザー判断）

**方針は採択済（新規推奨ではない）**: ユーザー 2026-12-16 に周期 checksum 照合 N=10＋高速 hash 併用が採決済（decision `2026-12-16-periodic-checksum-n10-design.md`・裁定「方針採用済み」）。**実装ゲート＝性能改善検証（C1・P1a）後＋ユーザー判断**（decision 原文: 今夜のスケジュールが圧迫する場合は実装せず本設計を判断待ちとして報告）。よって本項目の判断待ちは「採用するか」ではなく「実装タイミング」（性能検証後にゲート）。

- **T2 成立性（本セッション精査）**: A1 自身の測定（検出遅延・決定論非退行）には**まず実装が要る**（周期 gating＋desync 注入 observer 未実装）— 現行 exe＋短 run だけでは測れない。コストは per-frame 実測の償却計算でしか得られない: decision は高速 hash（xxHash64・32MB ~1-3ms → N=10 償却 ~0.1-0.3ms/frame）を採用；現行 FNV-1a（実測 2.7ms）償却＝0.27ms/frame（いずれも headroom 内）。**判定 exe 照合済**: 現行 canonical Release LTCG（vendor dc20313・manifest 9ff51d83c231084f・gate RELEASE_OK）が判定 exe；natfix build3（12-15）は旧 dedicated build で非該当。「build3 後」前提（CPU 競合回避）は充足済。
- **推奨（実装タイミング）**: 性能改善検証（C1・P1a）PASS 後に実装（採択済方針＋decision ゲートどおり）。理由: 本番 desync 検出は現状ゼロ（乖離が画面ズレ/stall としてのみ顕在化・エラー/ログなし）で、N=10 高速 hash コストは headroom 内（0.1-0.3ms/F）なので実装の見込みは立つ；ただし decision が性能検証後にゲートを明示（ユーザー順序: online 性能最優先）。推奨が変わる条件: 性能検証が長期化し desync 検出ゼロのリスクが許容でなければ、ユーザーが前倒し実装を判断可能（判断はユーザー）。
- 短 run（<13000・stall 非到達）の価値: A1 実装後の信頼できる counter 取得（stall 帯より前に完走 → timing flush）と **A2（mid-run save-load）／A3（depth 分布）** の測定（周期 checksum 実装不要）。
- 実装と既定挙動変更は測定結果を見てから（ユーザー条件）。詳細: rollback task A1 節「短 run 測定成立性精査」＋decision `2026-12-16-periodic-checksum-n10-design.md`。

### 3. 候補#1（full base 間隔 N=10→60）— 既定化保留

推奨は既定化保留（現行 exe で再計測）です。理由は、旧 exe 判定では正味 0.16-0.21ms/F が不足分 0.12 をカバーしたが、現行 exe（dc20313）再評価では #1 単独 2 サンプル平均 +0.080ms/F で不足分未満（BELOW）、combined（N=60+delta）+0.200 は 1 サンプルのみで load variance が劇的に大きく、判定材料が不均一のためです。

- A（推奨・保留＋stall 修正後に再計測）：得るもの＝証拠に基づく判断（clean N=60 run を増やして正味を確定）。失うもの・コスト＝その間 shortfall 0.12ms/F 未解消。
- B（次点・combined +0.200 の 1 サンプルでただち既定化）：得るもの＝full save amortization の潜在利益。失うもの・コスト＝ノイズ可能性大（load 側が rollback 数で 190 vs 57 と変動・単 run net は unreliable）。真値が +0.080 なら不足。メモリ +0.47GB/instance。
- B でない理由：不均一な材料での既定化は支持されない（current-task.tsv 記録「0.12 shortfall reliably cover 構成なし」）。推奨が変わる条件：現行 exe で clean N=60 run が 2 サンプル以上一貫して正味 ≥0.12。なお決定論ゲートは通過済（軌道集合不変）なので既定化自体は安全側。
- 再計測は stall 修正に block（現行 exe で N=60 clean 0/3・timeout 率 ~75%）。却下時影響：shortfall 0.12ms/F 残留（60fps 目標未達・現状 ~1.18 vs 目標 ~1.3）。

### 4. 乖離機構(i) 自前 resim カウンタ — 実装待ち（主線区切り後）

推奨は主線区切り後の実装です。理由は、ユーザー決定（2026-12-17）で修正方式＝自前 resim カウンタ方式が本命と確定済みだが、実装は「主線区切り後の判断事項」と記録されており、別トラック（性能/既定化主線）と統合 timing を揃えるためです。

- A（推奨・主線区切り後に実装）：得るもの＝rollback 再シミュレーションが unfilled slot を消費する既知乖離機構（itrace で SUPPORTED）の除去。失うもの・コスト＝主線区切り判断まで着手しない。
- B（次点・今すぐ実装）：得るもの＝乖離除去の早期化。失うもの・コスト＝主線統合 timing とずれる（ユーザー決定に反する）。
- B でない理由：ユーザー決定が主線区切り後と明記。設計は完了済（最小変更案・変更箇所具体化・検証 run 設計あり・コード変更なし）。

### 5. remainder delta 化 — 非既定化（保留）

推奨は非既定化です。理由は、delta 単独の正味効果 ≈0（-0.001ms/F・range -0.005..+0.003・N=10）で測定可能な削減をもたらさず（static block の flag が RAM 書き込み毎に設定され skip が発火希少）、ON arm が不安定と相関するがサンプル小で非決定のためです。

- A（推奨・非既定化）：得るもの＝無益な既定化と不安定相関の回避。失うもの・コスト＝ring メモリ ~0.13-0.26GB 削減機会（理論値・実測では常駐メモリ削減せず）。
- B（次点・設計 pursued）：得るもの＝iop.owned 2MB skip の実現可能性。失うもの・コスト＝mutation site 監査＋プロトタイプ＋.114 gate（blocked・使用不可条件継続）の工数。
- B でない理由：benefit ≈0 が same-session 実測。推奨が変わる条件：skip が発火する区間（changed_frames=0 かつ mutable）で実測削減が出れば。

### 6. N=30（ring 64・メモリ抑え）— 性能主候補でなくメモリ節約代替

推奨は性能主候補でなくメモリ節約代替です。理由は、N=30 単独 +0.064ms/F は不足分 0.12 未満（BELOW・1 サンプル）だが、peakWS を N=10 近傍（~1.78GB）に保持し N=60 の +0.47GB（2.235GB）を回避するためです。

- A（推奨・メモリ抑え代替として位置づけ）：得るもの＝ring 64 維持でメモリ N=10 近傍・retention budget 36（window 10-13 に対し安全）。失うもの・コスト＝save amortization は N=10〜N=60 中間で減弱（未計測）・性能は不足分未-cover。
- B（次点・性能対策として採用）：得るもの＝なし（+0.064 < 0.12）。失うもの・コスト＝判定材料としての位置づけ曖昧化。
- B でない理由：単独では shortfall を cover しない。推奨が変わる条件：メモリが配布先機の制約になる場合（N=30 は中間解として有効）。

### 7. spu2.ram 省略 probe — 候補#1 判断とセット

推奨は候補#1（項目 3）判断とセットです。理由は、設計済（~0.2ms/save 削減見込み・IRQ 計装前提・未実装）だが、#1 が保留なら性能改善の代替候補として、#1 が確定なら併用/排他の判断が要るためです。

- A（推奨・#1 判断とセット）：得るもの＝性能改善の代替手段を温存。失うもの・コスト＝IRQ 計装前提の実装工数。
- B（次点・単独で朝に判断）：得るもの＝早期着手の可能性。失うもの・コスト＝#1 との併用/排他関係が未整理で着手すると手戻りになる。
- B でない理由：#1 との併用/排他が未整理。推奨が変わる条件：#1 が明確に非cover と確定し性能改善が必要になれば。

### 8. ホールパンチ（外部接続）— 実装未着手（stall 検証後）

推奨は stall 検証（項目 1）後です。理由は、接続方式の主軸は決定済（ホールパンチ：STUN＋MQTT RoomId 交換＋受信時ホールパンチ・UPnP はフォールバックのみ・中継サーバ不採用）だが、loopback RTT<1ms で既に oscillation が発生し、実 network RTT（30-100ms）は rollback depth を増やして risk を増幅するため、stall 修正なしではホールパンチしても実用上不安定なためです。

- A（推奨・stall 検証後）：得るもの＝oscillation 解消を前提とした堅牢な外部接続。失うもの・コスト＝着手まで外部接続（ネットプレイ）未実現。
- B（次点・今すぐ実装）：得るもの＝早期化。失うもの・コスト＝GGPO ライブラリ改変（socket 公開＋サーバソケット共有 STUN・backlog 記録上 本命・パッチ範囲 ~10-25 行・ソース入手済）の割に、stall で実用上不安定なまま。
- B でない理由：socket 機構未解決（GGPO UDP ソケットはライブラリ内部）＋stall が real network で増幅。推奨が変わる条件：stall 修正で oscillation が解消確認できれば。却下時影響：外部接続未実現（LAN/loopback のみ）。

## 終わっていること（判断不要）

- stall 機構の具体化（持続的 pacing oscillation・deadlock/storm ではない）＋修正候補 E/D2/A3/F の実装可能レベル設計＋D2 閾値 offline 検証（clean 非発火 margin 41%・doomed 8/8 発火）＋H4 反証検証（機構仮説支持・因果判定は E 待ち）＋実装前レビュー（exit 3 伝播正常・D2 設計ギャップ発見・F valve 64-append 推奨・単一 build 案）— すべて記録済（stall task file）。コード変更なし・run なし・.114 非接触。
- 候補#1／remainder delta／N=30 のカウンタ実測は完了（判定材料は上記項目 3・5・6）。

## 未確認（判断に影響するもの）

- H4 の OS-level 機構（書き込み blocking vs AV scan vs descheduling 相関）— E の書き込み時間/残時間比較でのみ決着。項目 1 の推奨は変わらない（H4 が真でも偽でも E 先行は同じ）。
- 候補#1 の現行 exe 正味（clean N=60 run 増による）— stall 修正後。項目 3 の保留判断を確定させる。
- （解消）周期 checksum 判定 exe は照合済: 現行 canonical Release LTCG（vendor dc20313・manifest 9ff51d83c231084f・gate RELEASE_OK）が判定 exe、natfix build3（12-15）は非該当。A1 測定は実装が前提（項目 2・未確認ではない）。

## 詳細参照

- stall 対策（項目 1）: `docs/ai/tasks/2026-12-17-stall-vulnerability-investigation.md`（機構・E/D2/A3/F 設計・D2 検証・H4 反証・実装前レビュー）
- 周期 checksum（項目 2）: `docs/ai/tasks/2026-12-15-rollback-req-data-layout.md`（A1 2 層設計・N=10 推奨・測定計画）
- 候補#1／remainder delta／N=30（項目 3・5・6）: `docs/ai/tasks/2026-12-16-perf-shortfall-candidates.md`（カウンタ実測判定・rmd_repeat_r2／rmd_addl 再評価・trade-off 静的解析）
- spu2.ram probe（項目 7）: `docs/ai/reference/memory-reduction-investigation.md`＋perf task file（設計・IRQ 計装前提）
- 乖離機構(i)（項目 4）: `docs/ai/reference/divergence-mechanism-i-fix-design.md` §5（最小変更案・本命方式＝自前 resim カウンタ・ユーザー決定 2026-12-17）
- ホールパンチ（項目 8）: `docs/ai/decisions/2026-12-16-external-connection-tonight-cancelled-stun-mqtt-premise.md`＋`docs/ai/reference/nat-stun-mqtt-implementation-design.md`＋backlog 保留項目(3)
- 現行状態の正典: `docs/ai/current-task.tsv`（perf task 行・stall task 行）