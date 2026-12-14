# GGPO 片seat 早期完了後の他seat orphan hang（CONNECTION_INTERRUPTED → epilogue 未到達）

**Date**: 2026-12-15
**Status**: **Accepted・won't-fix（2026-12-15 07:54 JST ユーザー決定「何もしない」）** — revert 維持（vendor 2274040）・追加修正なし。hang は launch_runner 10 分 wall auto-kill self-healing を容認（rare intermittent・control/revert run で大多数の disconnect は生存完走実証）。解析記録＝`docs/ai/decisions/2026-12-15-ki47-peer-disconnect-clean-exit.md`（機構確定＋option 比較＋revisit 条件: orphan hang 残留が実運用問題化時）。

## 症状

2seat online loopback run で、片方の seat が target（6700）に到達して先に exit すると、残う seat が ggpo session から孤立し、epilogue（`[online] loop end` ＋ `[ggpo:timing]` サマリー）に到達せず hang する。launch_runner の bounded wait（10 分）で auto-kill されるまで runner プロセスが残留する。

## 観測（ki46_obs4_off・2026-12-15 01:58-02:08 JST・run 4 = OFF 条件）

- seat2: 6700 到達 → `loop end frames=6700 inBattle=1` → timing サマリー出力 → 正常 exit（save avg 4,458us・fast）。
- seat1: `battle entry frame=6501 session established` の後、`[ggpo] add_local_input failed rc=4`（GGPO_ERRORCODE_PREDICTION_THRESHOLD）の storm → 最後の行 `[ggpo:event] code=1006`（GGPO_EVENTCODE_CONNECTION_INTERRUPTED）→ その後のログなし（1:58:53 以降）→ epilogue 未到達。
- seat1 runner（pid 7488・start 1:58:11）は CPU ~8-15% で残留（完全停止ではなく retry/barrier loop か ggpo_idle 待ちか）。launch_runner 10 分 bound（~2:08:11）で auto-kill・確認済（2:08:44 に processes=0）。
- 条件: OFF（fast・save ~5ms）。fast run では両seatの完了時刻がわずかにずれる → 先に完走した seat が exit すると残う seat の prediction window が枯渇。

## 機構（静的解析で確定・2026-12-15）

1. seat2 が 6700 到達・exit → GGPO connection 切断。
2. seat1 はまだ battle 内（seat2 より少し遅れて進行）。seat2 の input を待つが seat2 はもういない → `add_local_input` が prediction threshold 超過で rc=4 を返し続ける。
3. seat2 プロセス完全終了 → seat1 に `CONNECTION_INTERRUPTED`（1006）イベント。
4. seat1 の session loop は epilogue に到達できない（peer wait barrier の retry か ggpo_idle が disconnected peer で終了しない）→ hang。
5. launch_runner の 10 分 timeout で kill されるまで残留。

### 静的解析による確定（修正前コード読解・ki46_obs4_off_seat1 ログ照合）

- **hang 位置 = online loop の peer-wait barrier retry loop**（main.cpp:1695-1731・修正前）: advanceOneFrame false → `while(true) { timeout check; pumpNetwork(10); sleep(45ms); advanceOneFrame }`。**rc=4 は実数 11 行のみ**（~0.6 秒分・storm と記録されたが実態は少数）→ 最後の行 1006 → 以後沈黙。「peer wait timeout - stopping」行なし・epilogue なし → **60s timeout 未到達 = 制御が barrier 内の GGPO library call（add_local_input / synchronize_input / ggpo_idle）で trapped**。timeout は retry loop 内でチェックされるが、library call が disconnect 配送後に Return しないとチェックに到達しない（timeout ベース保護はこの障害モードで無効）。
- **1006 は終了信号として消費されない**: event callback（ggpo_session.cpp ggpoSession_onEvent・修正前）は 1006 をログするだけ（default case）。
- **disconnectFlags は握りつぶし**: advanceOneFrame は `ggpo_synchronize_input(..., &disconnectFlags)` の出力を受け取るが未検査（ggponet.h: 非ゼロ = disconnect 済み player の slot 入力が zero-clear 済み）。
- **CPU 8-15% 残留**は block だけでなく library 内部 spin / 他 thread 含む可能性（確定不要・修正は library call 再入回避で成立）。

## 未確認点（解決状況・2026-12-15）

- ~~seat1 hang 時の実際の実行経路~~ → **解決**: barrier retry loop 内の library call で trapped（上記・timeout 行なし＋rc=4 11 行で確定）。
- ~~CONNECTION_INTERRUPTED（1006）受信後の runner の処理分岐~~ → **解決**: callback はログのみ・終了分岐なし（欠陥として修正に反映）。
- 両seatの target 同一（6700）なのに片方が先に完走する理由: frame_delay=2 による seat 間の自然な前後。fast run で顕在化（再現条件として維持・修正検証 run では seat2 target 6600 で意図的に再現）。

## 修正案（実装→検証→control で regression 判明→revert・decisions 正典）

- **静的解析（確定）**: hang 位置 = online loop peer-wait barrier retry loop 内の GGPO library call（rc=4 実数 11 行 → 1006 → 沈黙・60s timeout 未到達・epilogue なし）。1006 は callback で log-only（終了分岐なし）・disconnectFlags は未検査が欠陥。
- **実装 Attempt（vendor 88de615・2026-12-15）**: 1004/1006/disconnectFlags → `_peerDisconnected` フラグ → advanceOneFrame エントリで library 再入なし → barrier clean exit。ninja compile exit:0。
- **検証（ki47_verify・dev exe・seat2 6600 / seat1 6700）**: 両seat clean exit（hang 解消・wall 50s）— ただし両seat target 未到達（相互早期 1006 → 早期終了・KI-49 参照）。
- **control（ki47_ctrl・release exe 994df2d 修正前・同一 scenario）— 決定的対照**: 1006×両seat＋1004（seat1）が発生しても **修正前コードは生存完走**（seat1 6700/seat2 6600・exit 0・checksum 208/106・wall 57s）→ 1006/1004 は**生存可能イベント**（GGPO degraded continuation）。修正の「disconnect = terminal」semantics はこの生存可能挙動を早期終了に置換する **regression** → **revert（vendor 2274040・source = 994df2d 状態・判定 exe 整合・release 再 build 不要）**。
- **current 処遇**: KI-47 は Open のまま（non-block・launch_runner 10 分 wall auto-kill self-healing）。修正 semantics の option 比較（terminal / env-gate / watchdog / 何もしない）＋**推奨 = 何もしない**＋revisit 条件は `docs/ai/decisions/2026-12-15-ki47-peer-disconnect-clean-exit.md` に記録（user 判断待ち）。
- **解析時 signature（更新）**: 「rc=4 storm ＋ code=1006 ＋ timing サマリーなし（epilogue 未到達）」= orphan hang。但し control 実証どおり 1006 単独は生存可能（完走 log にも 1006 あり）— hang 判定は「1006 後 epilogue/timing サマリー不在」で行う。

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