# Charselect イベント順序交換同期設計（item 2）

状態: 設計record（2026-12-14・user 指示 18:31 の本命方式＝feasibility PASS 追加46 後）。実装は ggpo-online-stage task (C)。
**更新（2026-12-15）**: Phase B（共通 snapshot 両seat LOAD・decisions/2026-12-15-phase-b）が入口ズレ対策を ordering 方式から snapshot 方式へ置換 → 確定 barrier は不要処遇（backlog 再開条件充足・末尾処遇節参照）。ready barrier（暗転解除 done edge）は再評価で **snapshot flow で不発確定 → session 開始ゲートとして廃止推奨**（default battle entry = 検証済有効経路・phase-b 決定文書「未解決項目の再評価」節）。disconnect gap G2 は **KI-47 修正で解消**（1004/1006→clean exit・disconnectFlags 検査済・vendor 88de615）。チャネル自体（TCP 順序保証・change edge・port 1 注入）は実装済で Phase B (b) seat 固定マッピングが使用継続。

## 方針（user 指示 2026-12-14 18:31・変更禁止ではないが再検討は判断待ち）

1. 自分の入力はローカルポート（port 0）へ即時反映。
2. 入力イベント（方向・確定・キャンセル等）は相手へ**順序保証付き**で送信。
3. 受信側は相手ポート（port 1）へ**届いた順**に入力を適用。
4. **frame 単位 lockstep にしない**（rollback も charselect 窓では不使用）。
5. 両者確定 → 自然に読み込みへ。読み込み暗転中は**非同期**。
6. ~~暗転解除時 ready barrier → 対戦開始点から GGPO（既存 SESSION_AT=ready ＋ waitForPeerSync をそのまま使用）~~ → **更新（2026-12-15）**: ready barrier は snapshot flow で不発確定（state9c done edge 未到達・battle entry は machine done を前提としない）→ 廃止推奨。**default battle entry trigger（trusted && scene==2）が有効経路**（phaseb_verify PASS・入口 6501/6501・checksum 200/200）。詳細: decisions/2026-12-15-phase-b「未解決項目の再評価」節。

根拠: ggpo-rollback-design.md §12.8（rollback 窓＝対戦のみ）・§15.1（GGPO は状態非照合）。charselect 窓は MC 操作が窓外のため rollback 不要（KI-20261209-40 archive と整合）。

## チャネル: TCP 順序保証（GGPO UDP とは別ポート）

- seat 1 = server（bind `PS2X_ONLINE_CHARSELECT_PORT`・既定 25502）、seat 2 = client（connect 失敗時 retry）。
- 理由: 「順序保証」が要件。TCP が無料で提供する。GGPO の unreliable UDP に app-level ordering を載せる案は信頼性再実装になるため不採用。
- GGPO セッションポート（25500-25501）とは別。charselect 窓（pre-session）でのみ活性、battle entry で close 可（close せず対戦中も維持してもよい＝implementation 判断）。

## イベント形式と適用

- イベント: `{seq uint64, mask uint16}`（active-low・press/release は mask のビット変化で表現）。seq は送信側単調増加。
- 送信: LOCAL loop で毎 frame 送 local input（script/HID）の **change edge**（mask != 前回送信値）のみ送信。heartbeat 不要。
- 受信: 到着順に queue へ積み、LOCAL step ごとに port 1 の button state へ順適用（bit set/clear）。current state を `FrameInput.buttons2/useButtons2` で注入（既存 setInjectedMaskP2 経路・ps2_runtime.cpp:6496）。
- port 0（ローカル）は既存経路のまま不変。per-port 独立性は追加46 で実測済。
- 確定（START）も通常イベントとして届く → game 側が両ポート確定で遷移するため、追加の同期メッセージ不要。

## 同期解除と barrier

- 両者確定後の loading 暗転: 非同期（同期しない）。
- ~~暗転解除: 既存 ready barrier（`PS2X_ONLINE_SESSION_AT=ready`・loading done state 0x39249C edge + `waitForPeerSync`）をそのまま battle 開始点として使用~~ → **更新（2026-12-15）**: ready barrier 不発確定（done 値 {0x13,0xd} は snapshot flow で書込ゼロ・state9c=14 停止・battle entry は done 不要）→ **default battle entry（scene==2）を対戦開始点として使用**。SESSION_AT=ready コードは温存（opt-in・observation のみ）。frame 番号振り直しは既存 session frame space。

## timeout / 切断

- connect timeout（charselect 窓内）または TCP read error: log（`[charselect-sync]`）＋ run 中止（charselect 窓は recovery しない）。~~ggpo session 切断処理（1004/1006/1007 log-only・disconnectFlags 未使用＝gap G2）は別課題としてそのまま~~ → **更新（2026-12-15）: gap G2 解消** — KI-47 修正（vendor 88de615・decisions/2026-12-15-ki47-peer-disconnect-clean-exit）で 1004/1006 event → disconnect フラグ → advanceOneFrame エントリ検査（library 再入なし）→ peer-wait barrier clean exit（「peer disconnected ... (no reconnect path) - stopping」）＋ disconnectFlags 非ゼロ検査。1007（RESUMED）は log-only のまま（再接続経路なし・disconnect = session end が決定事項）。

## stage / RNG ズレ（未検証・2-seat 検証で決定）

- 確定／遷移時の両 seat 間 state 比較は battle entry の state-checksum ログ（既存）で確認。ズレる場合の最小限の揃え方候補: (a) stage 選択をイベントで送って両 seat 同一 stage に固定、(b) 固定 stage へ forced。実測結果により判断（ズレなければ何もしない）。

## 検証計画

1. 2-seat loopback run（charselect sync env ON・script なし・HID/script で両 seat 方向入力）→ 両 capture で 1P/2P カーソルが互いの入力に追従することを確認。
2. 片側だけ入力 → 相手カーソルのみ動くこと（per-port 独立性再確認）。
3. battle entry state-checksum 一致（ズレ検査）。ズレ時のみ揃え方を実装。
4. 切断試験: charselect 中に peer kill → log + 中止確認。

## 検証結果とズレ発見（2026-12-14・ggpo-online-stage 追加46/48/49/52/53 参照）

- transport＋apply: PASS（TCP 順序保証・change edge・到着順 port 1 注入は双方向成立）。
- **ズレ発見（cs4）**: sync ON 時、確定 timing が peer イベント駆動になり seat ごとに確定がずれる → battle entry が ~934 frame 不一致（5501 vs 4567）→ session frame 0 から state-checksum 全滅（509/509 mismatch）。対照: sync OFF（nav 確定）は entry 一致で checksum 509/509 一致（run #2）。GGPO は状態非照合（§15.1）のため入口ズレを修復しない。
- **最小限の揃え方（推奨・判断待ち）= 確定 barrier**: charselect 同期モードでローカルの確定 START を peer の確定イベント受信までホールドし、両 seat が ~1 RTT 内に確定するよう loading 入口を game-time 同期する（チャネルに確定イベント種を追加する小変更）。代替: entry 一致検査＋再同期（修復が重い）／sync OFF への回帰（item 3 人間対戦と非両立）。
- barrier 導入後は entry frame と state-checksum 一致の再実測で有効性を確認する。
- **処遇（2026-12-15・不採用＝不要）**: Phase B 共通 snapshot 両seat LOAD（LOAD_AT=4400・同一 asset）が入口ズレ対策を置換 → backlog 保留項目「確定 barrier」の再開条件（「Phase B snapshot 開始で入口ズレが解消するかを先に確認」）充足: **入口ズレは解消実証済**（phaseb_verify 入口 6501/6501 一致・checksum 200/200）→ backlog 項目の「解消すれば不要の可能性が高い」どおり**確定 barrier は不要処遇**（backlog から削除・task file 追加68 に記録）。ordering 方式の入口ズレ（cs4: 5501 vs 4567）は snapshot 方式で再発しない（両seat 同一 state から決定論進行）。

## env（実装時）

- `PS2X_ONLINE_CHARSELECT_SYNC=1`（既定 OFF）
- `PS2X_ONLINE_CHARSELECT_PORT`（既定 25502・seat 1 bind / seat 2 connect）
- peer address: 既存 seat 起動経路（online_seat_launch.ps1）から渡す（loopback=127.0.0.1・LAN=peer IP）。