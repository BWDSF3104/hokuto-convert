# KI-47 peer-disconnect handling: 静的解析＋最小修正案（実装→検証→control で regression 判明→revert・semantics 判断は user 待ち）

**Date**: 2026-12-15
**Status**: **決定確定（2026-12-15 07:54 JST ユーザー指示）= Option 4「何もしない」** — revert 維持（vendor 2274040・source = 994df2d 状態）・**追加修正なし**。semantics 判断はクローズ（degraded continuation 維持・KI-47 hang は launch_runner 10 分 wall self-healing を容認）。解析記録（機構確定・option 比較・revisit 条件）は本文件的として残置。
**対象**: KI-20261215-47（GGPO 片seat 早期完了後の他seat orphan hang）

## 機構（静的解析で確定・有効）

- **KI-47 hang 位置**（ki46_obs4_off_seat1・修正前コード読解＋ログ照合）: online loop の §5.2 peer-wait barrier（main.cpp:1695-1731・修正前行番）。advanceOneFrame false → barrier retry loop（timeout check → pumpNetwork(10) → sleep 45ms → advanceOneFrame）。観測: rc=4 **実数 11 行**（storm と記録されたが実態は少数・~0.6 秒分）→ 最後の行 `[ggpo:event] code=1006` → 以後沈黙。「peer wait timeout - stopping」行なし・epilogue なし → **60s timeout 未到達 = 制御が barrier 内の GGPO library call（add_local_input / synchronize_input / ggpo_idle）で trapped**。
- **1006 は終了信号として消費されない**（修正前 callback はログのみ・default case）。
- **disconnectFlags は握りつぶし**: advanceOneFrame は `ggpo_synchronize_input(..., &disconnectFlags)` の出力を受け取るが未検査（ggponet.h:473-476・非ゼロ = disconnect 済み player の slot 入力が zero-clear 済み）。
- **timeout ベース保護の限界**: retry loop が library call で block すると timeout check に到達しない。

## 実装 Attempt（vendor 88de615・revert 済 2274040）

- 内容: 1004/1006 event + disconnectFlags 非ゼロ → `_peerDisconnected` atomic フラグ → advanceOneFrame エントリで library 再入なし（即 false）→ barrier top-of-loop チェック → clean exit（「peer disconnected ... (no reconnect path) - stopping」）。
- ninja dev compile exit:0（ki47_ninja_build）。
- **検証 run（ki47_verify・dev exe 88de615・seat2 6600/seat1 6700）**: 両seat clean exit（seat2 6509/seat1 6518・epilogue 到達・exit 0・wall 50s）— hang は解消。**ただし両seat とも target 未到達**（相互早期 1006 → 早期終了）。
- **control run（ki47_ctrl・release exe 994df2d 修正前・同一 scenario）— 決定的対照**: 両seat に 1006 発生（seat1 は 1004 も）→ **修正前コードは生存して完走**（seat1 loop end **6700**/seat2 **6600**・exit 0・checksum 208/106 行・wall 57s）。rc=4 ×67/×31 は intermittent で最終的に recovery。
- ⇒ **1006/1004 は「生存可能」イベント**（GGPO の degraded continuation: peer 切断後も session は完走可能・1007 RESUMED  も存在）。修正版の「1006/1004 = terminal」semantics は **この生存可能挙動を早期終了に置換する regression**。KI-47 hang（obs4・rare intermittent・library call block）を解消する代わりに、common な「disconnect 生存・完走」ケースを壊す → **trade-off 不成立・revert**。
- revert 検証: `git diff 994df2d..HEAD`（3ファイル）= empty（source は 994df2d 状態に一致・判定 exe 994df2d と整合・**release 再 build 不要**）。

## KI-49（別異常・KI-47 とは切り離し）

verify run（dev exe・修正版）で観測された **相互早期 1006**（両seat が entry 直後 ~8-17 session frame で disconnect 宣言・control では 1006 はより深く rc=4 storm 後に来た）は未根因确定の別異常 → `KI-20261215-49-mutual-early-connection-interrupted.md` に記録（dev exe build 固有仮説含む・revert 後 dev exe 再 run で事前存在確認予定）。修正 code path は 1006 を生成しない（library network 層発火・disconnectFlags 経路も未発火）ため修正 regression では NOT。

## 修正案 options（user 判断待ち・推奨付き）

| Option | 内容 | 利点 | 欠点 |
|---|---|---|---|
| 1. terminal on 1004/1006（実装済→revert） | disconnect 検出で session 終了 | KI-47 hang 解消（clean exit・10 分残留なし） | **生存可能な degraded continuation を壊す**（control 実測: 完走ケースが早期終了に置換）・verification run の完走挙動が変わる |
| 2. env-gate（Option 1 を `PS2X_ONLINE_PEER_DISCONNECT_EXIT=1` 等・default OFF） | default は pre-fix 挙動・opt-in で clean exit | default 不変（regression なし）・hang 傾向時の逃生口 | dead-code knob（default OFF の価値は限定的・trade-off を理解しない有効化のリスク）・KI-47 は self-healing 済なので opt-in 実需用途が薄い |
| 3. watchdog thread | 別 thread が main の library call block（1006 後 N 秒）を監視 → force exit | hang 解消 **かつ** degraded continuation 保持（call が戻る間は通常挙動） | 実装重量（thread安全・_Exit semantics・epilogue skip・race）・library 内部 block の検知窓設計が難しい |
| 4. **何もしない（推奨）** | status quo 維持: 1006/1004 log-only・degraded continuation・KI-47 hang は launch_runner 10 分 wall で auto-kill | **無変更・無リスク**。control 実証どおり大多数の disconnect は生存完走する。hang は rare intermittent＋self-healing | orphan hang 時 ~10 分 process 残留（実害限定: local run ののみ・production 影響は別） |

**推奨 = Option 4（何もしない）＋理由**: (a) control 実測で disconnect の大多数は生存完走すること（1006 log-only で完走 6700/6600）が示され、terminal semantics は common case を壊す。(b) KI-47 hang は rare intermittent（obs4 1 回・library call block の機構は library 内部・再現間欠）＋ self-healing（10 分 wall auto-kill・手動 intervention 不要）。(c) Option 3（watchdog）は hang も continuation も両立するが実装重量があり、current の非 block 優先順位では割に合わない。(d) **revisit 条件**: orphan hang の残留が実運用で問題化した場合（production UX・run 頻度上昇）は Option 3 を検討、または「peer disconnect = match end」を product semantics として確定できるなら Option 1/2 を再評価。

## 未解決・将来

- **KI-47 hang の library 内部機構は未確定**: obs4（1006 後 call block・hang）vs control（1006 後 call return・生存完走）で結果が分かれる — block のcondition（library 内部状態・socket 状態・タイミング）は GGPO library 内部（prebuilt DLL/LIB・source 非梱包）のため深掘り不可（current 素材では）。revisit 時は library 側調査 or Option 3 設計。
- **ggpo_close_session の disconnect 済み session での挙動**: verify run の epilogue で両seat 完走確認（block なし）— Option 1 系を検討する際の前提として記録。
- **KI-49（相互早期 1006・dev exe run）**: revert 後 dev exe 再 run（ki47_revert_run）で事前存在確認＋pre-fix 挙動（生存完走 or hang 再現）を取得予定 → KI-49 に追記。
- disconnect 後の peer 入力 zero-clear（disconnectFlags 検出 frame・active-low 0x0000 = 全押し）は pre-fix も post-revert も未処理（既存挙動・session 完走に実害未観測）— 別課題。