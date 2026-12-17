# loopback 2seat サイレント state 乖離（eoff_a5_seat2 型）＋ 中間 desync 自動比較の設計欠如 — CLEAN 完走するが seat 軌道が乖離

**Date**: 2026-12-17
**Status**: 未解決（コードパス帰属は 2026-12-17 読み取り解析で部分確定: 検出機構 = entry-gate one-shot＋偶発再発火のみ・**周期中間比較は設計上存在しない**確定。a5 乖離の機構（真乖離 vs prediction last-save artifact）は未確定・弁別は後続）。Phase 1（.104・stallph_p1）の frame→hash 解析で発見。Phase 1 ゲート判定は本件により FAIL（anomaly あり）。**Phase 3 はユーザー決定（2026-12-17）で保留継続**（native-first 方針転換が優先・stall 検証は後回し）。帰属解析 3 項目（backstop 発火条件／a2・a3 発火 vs a5 非発火の差／P3 W 測定汚染評価）は完了 — 下記「帰属解析」節。W 汚染評価 = **直接汚染は probable でない**（乖離は stall と別機構・a5 は乖離だが CLEAN・rollback 正常）＋ post-hoc frame→hash チェックで可視化・制御可能。P3 起動可否はユーザー再判断待ち。

## 症状

Phase 1 e_off アーム（E OFF＝production 同等 baseline・E/D2/F/A3 全 OFF・INPUT_LOG ON・delta ON N=10・.104・release LTCG exe）の a5 run で、**seat2 の state 軌道が canonical 軌道から session frame 7109（global ~12614）以降サイレントに乖離**しているのに、run は **CLEAN 完走**（両 seat exit 0・target 22000 到達・wall 419s）。乖離検出は**設計上 entry-gate one-shot（battle entry）のみ**（§7.6 の毎フレームハッシュログは存在するが自動比較は未実装）で、a5 では scene 遷移→偶発再発火が起きず**無検出**のまま完走した。

## 観測（scratch/stallph_20261217_093122_p1_e_off_a5_seat{1,2}_err.log・解析脚本 docs/ai/tmp/p1_phase1_gate_analysis.py + p1b_framekeyed_compare.py）

- **CLEAN 8 stream のうち 7 stream 同一**: frame→hash last-write 比較（16496 frames・session 0..16495・unique frames 全 stream 一致）で eon_a1_s1 / eon_a2_s1 / eon_a1_s2 / eon_a2_s2 / eoff_a1_s1 / eoff_a1_s2 / eoff_a5_s1 の全ペア = **rate 1.000000**（cross-run・cross-arm・cross-seat）。canonical 軌道のアンカーは強い。
- **eoff_a5_seat2 のみ outlier**: intra-run seat1 vs seat2 収束率 **0.462476**（7629/16496・first_mm session frame 7109: canonical 0x8fa30173bc88… 対乖離 0xe98a40c8bc88…）・これを involvedする cross-run/cross-arm ペアも全て 0.462（frame 7109 以降 mismatch）。
- **痕跡なし**: a5 両 seat ログに MISMATCH/desync/abort/diverg 行なし。rollback イベント数は正常帯（s1=73 / s2=72・対照 a1 は 99/80・rc storm なし）。
- **同一アームの文脈（e_off arm・5 attempts）**: a2 = **entry-gate 偶発再発火による abort**（battle 中盤の scene 遷移→session shutdown→再 trigger・MISMATCH global frame 11467/11472・wall 241s）・a3 = 同（15892/15897・wall 406s）・a4 = pure stall timeout（wall 905s・MISMATCH なし・seat1 session frame 7890 対 seat2 11460 ≈ ~3570 frame 遅 lag）・a1 = CLEAN 収束（step max 2.7s spike・506s）・a5 = CLEAN 完走だが seat2 サイレント乖離（419s）。
- **E ON アーム（e_on a1/a2）**: 両 seat 収束 1.0・CLEAN 2/2 — ただし a2 に step max **8.53s** 単発 spike（[ggpo:timing]・stall-diag fps min 4.6 window）= E ON run でも severe stall window は存在（乖離検出/abort なし・完走）。n=2 対 5 で **E が乖離を防ぐとは結論できない**（観察のみ）。

## コードパス解析（2026-12-17・読み取りのみ・main.cpp）

- **entry-gate は battle entry の one-shot チェック**（main.cpp:1684-1729）: `if (!inBattle)` 節内・sessionTrigger（entry policy = trusted && scene==2 の最初の frame・:1680）で発火 → entryHash=fnv1a64(rdram) を charselect-sync 制御チャネルで交換（:1697-1698）・peer 最大 20s 待ち（:1701-1716）・`gotPeer && peerHash != entryHash` → MISMATCH abort `_Exit(2)`（:1717-1723）・MATCH → "starting GGPO"（:1725-1729）・timeout/channel-dead は fail-open（:1689-1690 コメント）。**:1690-1694 コメントに「snapshot re-sync insurance is NOT implemented（abort is safer than desync）」と明記**。
- **inBattle はラッチ**（:802 初期 false・:1819 session start で true・:2241 battle-end shutdown でのみ false）→ entry-gate 再発火は **battle 中盤の scene 遷移（battle-end 様イベント）→ session shutdown（:2238-2244 ggpo.shutdown＋inBattle=false）→ scene==2 再 trigger** 経路でのみ可能。
- **a2/a3 の MISMATCH = 偶発再発火**: 両 seat とも entry @5505 で MATCH 後、中盤（11467/15892）に再発火。**両 seat の再 trigger frame が 5 frame ずれる**（11467/11472・15892/15897）— 決定論的 simulation＋local rdram のみからの scene 読取では、収束済みなら同一 frame で再 trigger するはず → **5 frame offset は seat 間乖離的支持**（ただし再発火時の hash 比較は frame 不整合（11467 local 対 11472 peer）で単独では無効 — 乖離の独立証拠としては offset 推理が主）。乖離 onset は再発火まで無検出（発火時点からの遡及不能）。
- **周期中間 desync 比較は設計上存在しない**: §7.6（ggpo-rollback-design.md:273-275）= 毎フレーム状態ハッシュのログ＋報告（設計記述どおり・自動 abort 主張なし）・ログ（[ggpo:state-checksum] stream）は実在するが、**自動比較は未実装** → 運用上の desync 検出 = entry-gate one-shot＋偶発再発火（scene 遷移依存）のみ。**scene 遷移を伴わない乖離は unchecked**（a5 型）。
- **a5 の乖離機構は未確定**: (a) 真の乖離が unchecked（coverage gap 実在・本 KI の主張慌）か、(b) **ログ artifact**（seat2 の frame N 最終 save が未補正 prediction state — ゲームプレイは整合で、stream last-write のみ乖離を示す）か。(b) を支持する傍証: rollback 数正常（72/73・storm なし）＋CLEAN 完走＋rc 行の異常なし。decimation（機構弁別）には **commit frame と save frame の区別比較**（peer hash exchange ログ・[ggpo:rollback] イベントとの相関・必要なら seat2 の prediction/confirmed 割り当てログ）が要る。

## 帰属解析（2026-12-17・ユーザー依頼 3 項目）

### 1. backstop 発火条件 — 発火可能なのは entry-gate one-shot のみ・§7.6 backstop は設計上発火不能

- **本番コードで発火可能 な desync 検出 = entry-gate のみ**（main.cpp:1684-1729）。発火条件: `sessionTrigger = trusted && scene == 2`（:1680）を battle entry で満たす → entryHash=fnv1a64(rdram) を charselect-sync 制御チャネルで peer と交換（:1697-1698）→ peer hash 最大 20s 待ち（:1701-1716）→ `gotPeer && peerHash != entryHash` → MISMATCH abort `_Exit(2)`（:1717-1723）。timeout／channel-dead は **fail-open**（:1689-1690 コメント＋:1731 以降）— チャネル健康は match をブロックしない。
- **再発火経路は scene 遷移依存のみ**: inBattle はラッチ（:802 初期 false → :1819 session start で true → :2241 battle-end shutdown でのみ false）→ entry-gate 再発火は「battle 中盤の scene 遷移（battle-end 様イベント）→ session shutdown（:2238-2244）→ scene==2 再 trigger」でのみ可能。**scene 遷移なし＝再発火なし**。
- **§7.6 の「backstop」は発火不能**: ggpo_session.cpp:137「desync detection (§7.6) is the backstop」が指す §7.6（ggpo-rollback-design.md:273-275）は毎フレーム state hash の**ログ**（[ggpo:state-checksum] stream）＋報告のみ。**自動比較は未実装**（設計記述に auto-abort 主張なし）→ §7.6 backstop は**発火条件を持たない**（検出ロジック欠如・構造的に発火不能）。「backstop」は設計上の願望であり、実 detection は entry-gate one-shot のみ。
- **結論**: scene 遷移を伴わない乖離（a5 型）は**構造的に検出不能**（coverage gap 実在）。乖離検出は「scene 遷移がたまたま再発火を引き起こす」偶然（a2/a3 型）依存。

### 2. a2/a3 発火 vs a5 非発火の差 — 検出ロジックの差ではなく「scene 遷移を伴ったか」の coverage 差

- **a2/a3（発火）**: 乖離 onset は無検出のまま、**battle 中盤に scene 遷移が発生**（global 11467/15892）→ session shutdown → scene==2 再 trigger → entry-gate **再発火** → MISMATCH 検出 → abort。再発火時の hash 比較自体は frame 不整合（local 11467 対 peer 11472 = 5 frame offset）で単独無効だが、**再 trigger frame の 5 frame offset そのものが seat 間乖離の証拠**（決定論的 simulation＋local rdram からのみ→収束済みなら同一 frame で再 trigger するはず）。
- **a5（非発火）**: 乖離 onset session frame 7109（global ~12614）、以降の run で **scene 遷移なし** → entry-gate 再発火せず → 乖離が**無検出**のまま CLEAN 完走（両 seat exit 0・target 22000・wall 419s）。
- **差** = 乖離 onset から run 終了の間に scene 遷移（再 trigger 経路）が起きたか。a2/a3 は偶然起きた（11467/15892）、a5 は起きなかった。**検出ロジックの差ではない** — scene 遷移依存発火の coverage 差。a5 が「サイレント完走」型 coverage gap の最初の記録 case。
- **補足（a4）**: pure stall（timeout 905s・MISMATCH なし・seat1 frame 7890 対 seat2 11460 ≈ 3570 frame lag）— lag は乖離または stall 起因 lag を示唆；entry-gate 再発火なし（無検出）。a4 の分類（乖離 vs stall-lag）は不定。

### 3. P3 W 測定汚染の評価 — 直接汚染は probable でない・post-hoc 乖離チェックで可視化／制御可能

- **W の測定対象**: P3 W = evwrite_sum（per-event cerr 書き込み stall 蓄積・rc4/rollback/event/cu 4 site）で H4 判定（W≥216s 確認／≤129s 反証／中間判定不能）。doomed run（oscillation）で計測・E ON・VALVE_N=1・D2 OFF・INPUT_LOG ON・.104 のみ。
- **乖離 ≠ stall**: W は書き込み stall（H4 = oscillation run で per-event cerr 書き込みが wall を支配）を測る。乖離は state/prediction 機構。a5 は乖離したが CLEAN 完走（stall なし・wall 419s）→ 乖離は stall を必ずしも引き起こさない。
- **乖離→pacing 汚染の経路は観察されず**: a5 の rollback 数は正常帯（72/73 対 a1 99/80 — むしろLOWER）＋ rc storm なし → a5 サンプルでは乖離が rollback/event 書き込み数を増やしていない。W（event 書き込み蓄積）は乖離の影響を受けない probable。
- **E ON アーム（P3 の材料）は乖離を示さず**: e_on a1/a2 = 両 seat 収束 1.0・CLEAN 2/2（n=2）。ただし e_on a2 に step max 8.53s spike（severe stall window・乖離検出/abort なし・完走）→ E ON run は乖離なしでも stall  しうる。乖離と stall は分離可能。
- **汚染シナリオ（residual risk）**: P3 run がサイレント乖離した場合（run 中無検出 — 周期比較なし）、その W は乖離軌道を反映する。W を収束システムの性質と解釈するなら乖離 data point は疑わしい。ただし W は state 収束と独立な書き込み stall 測定；乖離した stalled run の W も有効な書き込み stall 測定。かつ a5 証拠は乖離が event 書き込みを膨張させないことを示す。
- **緩和（可視化／制御）**: P3 ログの post-hoc frame→hash stream 解析（Phase 1 方式・脚本既存 `docs/ai/tmp/p1b_framekeyed_compare.py`）→ P3 run のサイレント乖離を検出 → 乖離 run を W 統計から flag/exclude。低コスト（脚本既存・新規計装不要）。
- **評価**: **P3 W 測定はサイレント乖離により直接汚染される probable でない**（乖離は別機構・a5 は乖離だが CLEAN＋rollback 正常・E ON アーム n=2 で乖離なし・W は収束と独立な書き込み stall 測定）。residual risk = P3 run の乖離が run 中無検出だが、post-hoc frame→hash チェックで制御可能。**P3 起動は post-hoc 乖離チェックを解析に組み込めば実行可能** — ただし P3 はユーザー決定で保留継続・起動はユーザー再判断待ち。

### 4. a5 乖離機構弁別の first-pass（2026-12-17・既存ログ解析・決定的弁別は後続）

- **既存 P1 ログでは決定的弁別不可**: `[ggpo:state-checksum]` は **per-frame save-frame hash のみ**（frame=N seat=S rdram=0x…・1 frame 1 hash・独立 commit-frame hash なし）→ **commit-frame vs save-frame 比較は既存ログから不能**。真の弁別（真乖離 (a) vs prediction-save artifact (b)）には**新規計装**（commit-frame＋save-frame hash 両記録または prediction/confirmed 割り当てログ）が要る → e_off 再現 run（.104 — probe と競合 → 後回し・ユーザー判断）。
- **first-pass 手がかり（既存 a5 ログ・frame 7105-7114 窓）**: (i) **frame 7109 = 最初乖離**（seat2 0xe98a40c8**bc8826a7** 対 seat1 0x8fa30173**bc8826a7**）— **下位 32bit（bc8826a7）一致が異常**（真乖離なら fnv1a64 は全 64bit flip・下位 32bit 一致は確率 2^-32）→ **checksum 実装検証済**（`ggpoSessionRdramHash64`・ggpo_session.cpp:58-94 = 4-lane FNV-1a 変種: words を h0-h3 へ分散・各 lane FNV（kOffset 0xcbf29ce484222325/kPrime 0x100000001b3）・末尾 XOR-mul 結合 h=(h^h1)*p;(h^h2)*p;(h^h3)*p → **全 64bit 拡散**）→ 下位 32bit 一致は**偶然でない**（確率 2^-32・hash 構造では説明付ず・「上位領域限定乖離」も下位 32 を保持しない）→ 乖離は単純 rdram state 差でなく **ログ/計算 artifact または構造的異常を示唆**・解明には commit-frame/prediction-confirmed 割り当てデータ要（既存ログなし）。(ii) 窓内 7110-7112 は再収束（intermittent）だが KI-50 p1b 大域 = 7109 以降 ~94.5% mismatch（mostly persistent）＋ ~5.5% intermittent 再収束。(iii) **seat1 frame 7113 に rollback 二重書込**（0x7b3d7054…→0x63f06d39…）・last-write は seat2 と一致。(iv) **seat2 frame 7109 で rollback なし**（nearest loaded=7202・93 frame 後）。
- **暫定読み**: 7109 以降の mostly-persistent 乖離（~94.5% mismatch）は **真乖離 (a)（coverage gap 実在）寄り**だが確定 নয় — (b) を除外できない（intermittent 再収束＋下位 32bit 一致異常＋7109 で rollback なし）。**精化の根拠への影響（確定扱いしない）**: checksum 検証（全拡散→7109 下位 32bit 一致は偶然でない）により 7109 単独乖離は artifact/ログ異常見えに寄り「真乖離寄り」根拠はわずかに弱まる — 一方 7109 以降の mostly-persistent ~94.5% mismatch は真乖離を支える別途シグナルで両者は方向が異なり、暫定読みは未確定のまま（確定扱いしない）。
- **次手順**: 決定的弁別 = commit-frame＋save-frame 計装の e_off 再現 run（.104 — probe 完了待ち・ユーザー判断）。~~(1) checksum 実装検証~~ は 2026-12-17 完了済（9874dd0・上記 (i) 参照: 4-lane FNV-1a 全 64bit 拡散 → 下位 32bit 一致は偶然でない → 乖離は単純 rdram state 差でない）。

## 影響

- **Phase 1 ゲート判定 FAIL（anomaly あり）の原因**: gate (1)(2)(3) が eoff_a5_s2 により違反（gate (4) entry hash は 14/14 MATCH・E ON アームは全ゲート clean）。
- **中間 desync 検出の設計欠如**: 乖離が乖離状態のまま match 完走しうる（a5 型・機構 (a) の場合）または検出不能（機構 (b) の場合でも stream 解析でしか判明しない）— 決定論検証（rate 1.0）は手動 frame→hash 解析に依存・automation 欠如。将来 online 対戦の整合検証にも同じ欠如が関わる。
- **entry-gate 偶発再発火の挙動**: a2/a3 で abort を引き起こした経路は設計外の偶発的もの（scene 遷移→shutdown→再 trigger）— 再発火可否・再発火時の比較妥当性（frame 不整合）は設計レビュー対象（本 KI は記録のみ・修正提案はユーザー判断）。
- 既知問題との関係: KI-41（ggpo-session-solo-rc6-not-synchronized）／loopback sync race 系（AGENTS.md 修正案候補の背景）— 同乖離現象群。**「サイレント完走」型の最初の記録 case**。

## 参照

- task: `docs/ai/tasks/2026-12-17-stall-vulnerability-investigation.md`「Phase 1 完了＋判定（2026-12-17）」節。
- 証拠: `scratch/stallph_20261217_091843_p1_e_on_a{1,2}_seat{1,2}_*`（8）＋ `scratch/stallph_20261217_093122_p1_e_off_a{1..5}_seat{1,2}_*`（20）＋ `scratch/stallph_p1.log`（e_off アーム driver 出力）。
- 解析: `docs/ai/tmp/p1_phase1_gate_analysis.py`（timing/stall-diag/desync 観察・log-order 比較は wrong metric であることの記録）＋ `docs/ai/tmp/p1b_framekeyed_compare.py`（frame→hash ゲート比較・task file :508-512 semantics 準拠）。
- コード: `main.cpp:802,1650,1680,1684-1729,1819,2238-2244`（entry-gate・inBattle ラッチ）／`ggpo-rollback-design.md:273-275`（§7.6 = ログ＋報告・自動比較主張なし）。