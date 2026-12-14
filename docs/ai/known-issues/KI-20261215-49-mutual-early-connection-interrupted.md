# loopback 2seat run での相互早期 CONNECTION_INTERRUPTED（1006）— 両seat とも target 未到達で早期終了

**Date**: 2026-12-15
**Status**: Open（非 block・記録のみ・枝打ちなし・KI-47 修正の検証中に発見）

## 症状

ki47_verify run（unified dev ninja exe・vendor 88de615（KI-47 修正含）・`-DevExe`・seat2 target 6600 / seat1 6700・ObsChecksum・loopback・GPU GS・wall 50s）で、**両seat が battle entry 直後から数 session frame で相互に `code=1006 disconnect_timeout=4250`（CONNECTION_INTERRUPTED）を受信し、early 終了**（seat2 frame 6509 / seat1 6518・両者とも target 6600/6700 未到達）。KI-47 修正の clean exit 経路で両seat とも epilogue 到達・exit 0（hang なし）。

## 観測（scratch/ki47_verify_seat{1,2}_err.log）

- 両seat: waitForPeerSync RUNNING（1003）→ `battle entry frame=6501 session established` → rc=4（seat1 ×6 / seat2 ×7・PREDICTION_THRESHOLD）→ `code=1006 disconnect_timeout=4250` → `[online] peer disconnected at frame=N (no reconnect path) - stopping`（KI-47 修正ログ）→ `loop end` → timing summary → exit 0。
- session frame 進行: seat1 save n=18（checksum frames 0-17）/ seat2 save n=9（frames 0-8）→ 数 frame は同期進行後に入力交換停止。
- **checksum 一致**: 両seat session frames 0/1/2 の rdram hash 同一（0x2752a51dcb1a5f75 / 0x84e90f1f161bd3b5 / 0xdfb68704067345f3）→ pairing 正常・開始時 desync なし。
- 対照 run: phaseb_verify / input_refl_verify（release exe・両seat target 6700・修正前コード）は 6700 完走・checksum 200/200・early disconnect なし → 本症状は本 run の scenario（target 不一致 6600/6700＋dev exe＋KI-47 修正後コード）で出現。

## コードパス解析（修正が 1006 を「生成」しないことの根拠）＋revert

- 1006 event は **GGPO library の network 層が発火**（runner コードは生成しない）。KI-47 修正（88de615）は event を**消費**するだけ（flag 設定 → barrier clean exit）。disconnectFlags 経路は未発火（ログ行なし）。barrier/advanceOneFrame のチェックは flag false 時 no-op。
- ⇒ 修正は 1006 を「引き起こさない」。ただし修正は 1006 を**早期終了に変換**する — control が示す生存可能事象（後述）を終わらせる点で regression → **修正は revert 済**（vendor 2274040・source = 994df2d 状態）。

## control 結果（ki47_ctrl・2026-12-15 04:35 JST・決定的対照）

- **release exe 994df2d（修正前）・同一 scenario（seat2 6600 / seat1 6700）**: 両seat に 1006 発生（seat1 は 1004 も受信 = peer close 検知）→ **生存して完走**: seat1 loop end **6700**（rc=4 ×67・checksum 208 行）/ seat2 loop end **6600**（rc=4 ×31・checksum 106 行）・両seat exit 0・wall 57s。
- ⇒ **(1) 1006/1004 は生存可能イベント**（GGPO degraded continuation・rc=4 は intermittent で recovery 完走可能）。修正版の terminal semantics はこの挙動を壊す → revert 判断の根拠。
- ⇒ **(2) control では「相互早期 1006」は再演されず**（1006 は rc=4 storm の後段に発生・完走）。本 KI の異常（entry 直後 ~8-17 frame の相互早期 1006）は **verify run（dev exe・修正版）固有の観測**のまま — 未根因確定。
- **revert run 結果（ki47_revert_run・reverted dev exe〔994df2d 状態・04:38:52 build・修正文字列不在確認済〕・同一 scenario・2026-12-15 04:40 JST）**: **seat1 1006×2＋1004 → 生存完走 6700**（rc=4 ×144 intermittent recovery・checksum 214 行・save n=214・exit 0）/ **seat2 完走 6600**（rc=4 ×1・checksum 100 行・exit 0）・wall 57s。⇒ (a) **dev exe でも pre-fix 挙動 = 生存完走**（control release exe と整合）— verify run の早期終了の唯一の原因は修正の terminal semantics。(b) **KI-47 hang は本 run で再現せず**（intermittent・obs4 one-off のまま）。(c) 早期タイミングの相互 1006（verify run の 6509/6518）は revert run では早期終了として観測されず（1006 は発生するが生存）— verify run 固有の one-off 可能性。根因は未確定だが **影響は限定**（terminal semantics 修正下でのみ顕在化・修正は revert 済）。

## 仮説（未検証・推測と明記）

1. **rc=4 デッドロック → library disconnect 宣言**: 両seat が peer の confirmed input を待ち（frames_behind >= 8）、advance できず input を送れない状態が両側で成立 → library が接続断を宣言。ただし disconnect_timeout=4250（ms なら 4.25 秒）は実測 wall（session ~0.5-1s）と不一致 → timeout 駆動而非定か（単位/意味は library 内部・未確認）。
2. **dev exe build 固有**: 対照（phaseb/input_refl）は release exe。dev exe（LTO OFF・unity build）のタイミング差が prediction threshold / handshake と相互作用の可能性。control run（release exe・修正前）で弁別。
3. **scenario 固有**: target 不一致（6600/6700）＋frame_delay=2 の相互作用。片seat が target 未到達で止まる設計外タイミング。
4. **harness/loopback ネットワーク環境**: firewall preflight は通過済（run 開始）。UDP loopback のソケット状態（直前の無効 run の kill  aftermath）の可能性は低いが未排除。

## 影響

- **KI-47 再現 scenario（seat2 が target 完走 → exit → seat1 orphan）は未再現** — verify run は相互 disconnect scenario になった（修正版は clean exit するが target 未到達）。修正は revert 済のため current code（994df2d 状態）では本 scenario の挙動 = control 準拠の生存完走 or KI-47 hang（intermittent）のいずれか。
- 症状自体は今夜のタスクに非 block（修正は revert 済・current 挙動は pre-fix と同一）。GGPO online 品質（library の disconnect 宣言積極性・dev exe timing 相互作用）の別調査対象。
- 明日の実機テスト（HID・実 session・release exe 994df2d）で本症状が現れる場合の初期調査材料として記録。

## 関連

- KI-20261215-47（peer-exit orphan hang・修正検証中に本症状を発見）/ `docs/ai/decisions/2026-12-15-ki47-peer-disconnect-clean-exit.md`
- logs: `scratch/ki47_verify_seat{1,2}_err.log` / `scratch/ki47_verify_run.log`（wall 50s・両seat exit 0）
- control: `scratch/ki47_ctrl_run.log` / `scratch/ki47_ctrl_seat{1,2}_err.log`（結果追記待ち）
- task file 追加68 に記録。