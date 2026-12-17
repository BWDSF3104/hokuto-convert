# loopback 2seat サイレント state 乖離（eoff_a5_seat2 型）— CLEAN 完走するが seat 軌道が乖離・desync backstop 非発火

**Date**: 2026-12-17
**Status**: 未解決（帰属解析 = 後続フォロー）。Phase 1（.104・stallph_p1）の frame→hash 解析で発見。Phase 1 ゲート判定は本件により FAIL（anomaly あり）。Phase 3 の W 測定は非ブロック（E ON アームはクリーン・推奨は plan どおり進行・hold するかはユーザー判断）。

## 症状

Phase 1 e_off アーム（E OFF＝production 同等 baseline・E/D2/F/A3 全 OFF・INPUT_LOG ON・delta ON N=10・.104・release LTCG exe）の a5 run で、**seat2 の state 軌道が canonical 軌道から session frame 7109（global ~12614）以降サイレントに乖離**しているのに、run は **CLEAN 完走**（両 seat exit 0・target 22000 到達・wall 419s）。desync backstop（§7.6 entry-gate MISMATCH abort）**非発火** — 両 seat ログに MISMATCH/desync/abort/diverg 痕跡なし。

## 観測（scratch/stallph_20261217_093122_p1_e_off_a5_seat{1,2}_err.log・解析脚本 docs/ai/tmp/p1_phase1_gate_analysis.py + p1b_framekeyed_compare.py）

- **CLEAN 8 stream のうち 7 stream 同一**: frame→hash last-write 比較（16496 frames・session 0..16495・unique frames 全 stream 一致）で eon_a1_s1 / eon_a2_s1 / eon_a1_s2 / eon_a2_s2 / eoff_a1_s1 / eoff_a1_s2 / eoff_a5_s1 の全ペア = **rate 1.000000**（cross-run・cross-arm・cross-seat）。canonical 軌道のアンカーは強い。
- **eoff_a5_seat2 のみ outlier**: intra-run seat1 vs seat2 収束率 **0.462476**（7629/16496・first_mm session frame 7109: canonical 0x8fa30173bc88… 対乖離 0xe98a40c8bc88…）・これを involvedする cross-run/cross-arm ペアも全て 0.462（frame 7109 以降 mismatch）。
- **backstop サイレント**: a5 両 seat ログに MISMATCH/desync/abort/diverg 行なし。rollback イベント数は正常帯（s1=73 / s2=72・対照 a1 は 99/80）— rollback storm との相関なし。
- **同一アームの文脈（e_off arm・5 attempts）**: a2 = desync abort（global frame 11467/11472 seat1/seat2 local-vs-peer MISMATCH・wall 241s）・a3 = desync abort（15892/15897・wall 406s）・a4 = pure stall timeout（wall 905s・MISMATCH なし・seat1 session frame 7890 対 seat2 11460 ≈ ~3570 frame 遅 lag）・a1 = CLEAN 収束（step max 2.7s spike・506s）・a5 = CLEAN だが seat2 サイレント乖離（419s）。**乖離類イベントは e_off アーム 3/5**。
- **E ON アーム（e_on a1/a2）**: 両 seat 収束 1.0・CLEAN 2/2 — ただし a2 に step max **8.53s** 単発 spike（[ggpo:timing]・stall-diag fps min 4.6 window）= E ON run でも severe stall window は存在（乖離なし・timeout なし・完走）。n=2 対 5 で **E が乖離を防ぐとは結論できない**（観察のみ・Fisher 級で有意でない）。

## 未確認（仮説・帰属解析 = 後続）

- **機構未確定**: (a) a5_s2 の乖離 frame の last-save が **未補正 prediction frame** の可能性（frame の最終 simulation が provisional state のまま補正後 re-sim されていない — ログの last-write ≠ committed state）か、(b) **真の乖離**（seat2 のゲーム状態が実際に乖離したまま match が完走）＋ **desync backstop の coverage gap**（a2/a3 では発火し a5 では非発火の理由 — チェック頻度・比較対象・buffered flush timing の差）。
- **stream 終端と MISMATCH frame の基準**: a2 stream last_frame=5074（session）= global 10579 < MISMATCH global 11467 — [ggpo:state-checksum] は buffered（task file :588）で abort 時に未 flush 欠落の可能性（未確認・frame 基準の対応要確認）。
- **帰属解析手順（後続・未着手）**: commit frame と save frame の区別比較（peer hash exchange ログ・[ggpo:rollback] イベントとの相関）＋ e_off アーム再 run で再現確認＋ backstop（entry-gate MISMATCH）の発火条件コード読解。

## 影響

- **Phase 1 ゲート判定 FAIL（anomaly あり）の原因**: gate (1)(2)(3) が eoff_a5_s2 により違反（gate (4) entry hash は 14/14 MATCH・E ON アームは全ゲート clean）。
- **desync backstop（§7.6）の coverage gap 疑惑**: サイレント乖離が乖離状態のまま match 完走しうる — 決定論検証（rate 1.0）の信頼性・将来の online 対戦整合に影響。
- 既知問題との関係: KI-41（ggpo-session-solo-rc6-not-synchronized）／loopback sync race 系（AGENTS.md 修正案候補の背景）— 同乖離現象群。**「サイレント完走」型の最初の記録 case**。

## 参照

- task: `docs/ai/tasks/2026-12-17-stall-vulnerability-investigation.md`「Phase 1 完了＋判定（2026-12-17）」節。
- 証拠: `scratch/stallph_20261217_091843_p1_e_on_a{1,2}_seat{1,2}_*`（8）＋ `scratch/stallph_20261217_093122_p1_e_off_a{1..5}_seat{1,2}_*`（20）＋ `scratch/stallph_p1.log`（e_off アーム driver 出力）。
- 解析: `docs/ai/tmp/p1_phase1_gate_analysis.py`（timing/stall-diag/desync 観察・log-order 比較は wrong metric であることの記録）＋ `docs/ai/tmp/p1b_framekeyed_compare.py`（frame→hash ゲート比較・task file :508-512 semantics 準拠）。