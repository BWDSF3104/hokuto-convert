# GGPO 片seat 早期完了後の他seat orphan hang（CONNECTION_INTERRUPTED → epilogue 未到達）

**Date**: 2026-12-15
**Status**: Open（非 block・launch_runner 10 分 bound で auto-kill される・KI-46 とは別問題）

## 症状

2seat online loopback run で、片方の seat が target（6700）に到達して先に exit すると、残う seat が ggpo session から孤立し、epilogue（`[online] loop end` ＋ `[ggpo:timing]` サマリー）に到達せず hang する。launch_runner の bounded wait（10 分）で auto-kill されるまで runner プロセスが残留する。

## 観測（ki46_obs4_off・2026-12-15 01:58-02:08 JST・run 4 = OFF 条件）

- seat2: 6700 到達 → `loop end frames=6700 inBattle=1` → timing サマリー出力 → 正常 exit（save avg 4,458us・fast）。
- seat1: `battle entry frame=6501 session established` の後、`[ggpo] add_local_input failed rc=4`（GGPO_ERRORCODE_PREDICTION_THRESHOLD）の storm → 最後の行 `[ggpo:event] code=1006`（GGPO_EVENTCODE_CONNECTION_INTERRUPTED）→ その後のログなし（1:58:53 以降）→ epilogue 未到達。
- seat1 runner（pid 7488・start 1:58:11）は CPU ~8-15% で残留（完全停止ではなく retry/barrier loop か ggpo_idle 待ちか）。launch_runner 10 分 bound（~2:08:11）で auto-kill・確認済（2:08:44 に processes=0）。
- 条件: OFF（fast・save ~5ms）。fast run では両seatの完了時刻がわずかにずれる → 先に完走した seat が exit すると残う seat の prediction window が枯渇。

## 機構（推測・未確定）

1. seat2 が 6700 到達・exit → GGPO connection 切断。
2. seat1 はまだ battle 内（seat2 より少し遅れて進行）。seat2 の input を待つが seat2 はもういない → `add_local_input` が prediction threshold 超過で rc=4 を返し続ける。
3. seat2 プロセス完全終了 → seat1 に `CONNECTION_INTERRUPTED`（1006）イベント。
4. seat1 の session loop は epilogue に到達できない（peer wait barrier の retry か ggpo_idle が disconnected peer で終了しない）→ hang。
5. launch_runner の 10 分 timeout で kill されるまで残留。

## 未確認点（次回確認）

- seat1 hang 時の実際の実行経路: peer wait barrier（main.cpp:1659-1694「peer wait timeout - stopping」）が発火しないのか、ggpo_idle/advanceOneFrame が disconnected session でブロックするのか。ログに「peer wait timeout - stopping」行がない → barrier timeout も発火していない疑い。
- CONNECTION_INTERRUPTED（1006）受信後の runner の処理分岐（ggpo_session.cpp の event callback が 1006 をどう扱うか）。
- 両seatの target 同一（6700）なのに片方が先に完走する理由: frame_delay=2 による seat 間の自然な前後。fast run で顕在化。

## 回避（current）

- launch_runner の bounded wait（10 分）が auto-kill → 手動 intervention 不要（self-healing）。
- 解析時は「seat1 に timing サマリーなし + rc=4 storm + code=1006」を orphan hang の signature として扱う（run 完走ではないため seat1 の timing 値は使わない）。
- 望ましければ: 片seat 完了時に他seat も session を正常終了させる機構（GGPO disconnect を検出して epilogue へ導く）が必要 — 未実装・未設計。

## 関連

- KI-20261215-46（save gap）: 別問題。KI-46 は ON（slow）run で顕在化する save span 内 cerr 書き込み遅延。KI-47 は peer 終了後の orphan hang。obs4 は OFF（fast）run で KI-47 が顕在化（KI-46 とは無関係）。
- rc=4 = GGPO_ERRORCODE_PREDICTION_THRESHOLD は常時 intermittent に発生し得る（item2_ctrlA fast cluster で 74 回・hidwire_rel で 0 回・obs2_off で seat1=31/seat2=2）。単発の rc=4 は正常な GGPO 挙動（prediction window 内入力）。orphan hang は rc=4 storm ＋ peer 終了 ＋ disconnect の組み合わせ。

## 証拠

- logs: `scratch/ki46_obs4_off_seat1_err.log`（rc=4 storm + code=1006 + epilogue なし）/ `scratch/ki46_obs4_off_seat2_err.log`（正常完走・timing サマリーあり）。
- 比較: `scratch/ki46_obs1_on_seat1_err.log` / `ki46_obs3_on_seat1_err.log`（ON slow run・両seat完走・orphan なし）。
- GGPO event codes: `scratch/vendor_unified/PS2Recomp/ps2xRuntime/third_party/ggpo/include/ggpo.h`（1006=CONNECTION_INTERRUPTED・1007=CONNECTION_RESUMED）。
- rc=4 baseline: `scratch/item2_ctrlA_seat1_err.log`（74 回・fast cluster・完走）。