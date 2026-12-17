# loopback 2seat サイレント state 乖離（eoff_a5_seat2 型）＋ 中間 desync 自動比較の設計欠如 — CLEAN 完走するが seat 軌道が乖離

**Date**: 2026-12-17
**Status**: 未解決（コードパス帰属は 2026-12-17 読み取り解析で部分確定: 検出機構 = entry-gate one-shot＋偶発再発火のみ・**周期中間比較は設計上存在しない**確定。a5 乖離の機構（真乖離 vs prediction last-save artifact）は未確定・帰属解析残 = 後続）。Phase 1（.104・stallph_p1）の frame→hash 解析で発見。Phase 1 ゲート判定は本件により FAIL（anomaly あり）。Phase 3 の W 測定は非ブロック（E ON アームはクリーン・推奨は plan どおり進行・hold するかはユーザー判断）。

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