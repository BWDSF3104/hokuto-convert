# GGPO オンライン stage — ロールバック範囲決定・base chain 統合・P2P 接続・60fps 実測

**Status**: 進行中
**Date**: 2026-12-09
**Next Action**: 3.1.2: §14.1-E base chain 統合 — ggpo_session.cpp onSaveGameState を saveStateDelta + rolling base + live rdram checksum へ、onLoadGameState を base+delta チェーン復元 + ring eviction（free_buffer）整合へ（設計書 §14.5・検証: synctest save 削減 + D3/D4 + DELTA 退行なし・60fps は session peer 付きで別途）

## 意図 / 背景

GGPO 統合 Stage 0-4（ビルド組込・コールバック・駆動ループ・決定論検証・ランチャー GGPO モード）と P2-b（サブシステム save/restore・D3 解消）完了後のオンライン stage。ユーザー計画（2026-12-09）の順:
1. **3.1.1 ロールバック範囲の確認（KI-20261209-40 解消・先）**: 対戦中 MC アクセスの有無をコード（sceMc* 呼び出し箇所）＋実測（対戦中 MC ホスト状態変化）で確認。確認できればロールバック範囲を「対戦開始時〜終了時」に限る設計決定とし KI-20261209-40 をクローズ、設計書 §12/§13 に記録。確認できなければ MC save coverage 拡張（P2-b 類 major）が必要 → ユーザー判断。
2. **3.1.2 §14.1-E base chain 統合**: ggpo_session.cpp onSaveGameState を full saveState → saveStateDelta へ切替、rolling base＋チェーン管理＋リング eviction、checksum を live rdram ハッシュへ。検証: synctest save 削減＋D3/D4＋DELTA 退行。60fps 直接実測は session モード（peer 付き）で行う。
3. **3.1.3 P2P 接続（signaling / STUN）**: Google STUN で公衆 IP/ポート発見＋signaling チャネルでアドレス交換。GGPO セッションは対戦開始時（scene 変数 0x30bfc1=2・キャラ選択後）に開始。接続待ちゲート＋タイムアウト設計。
4. **3.1.4 session モード 60fps 実測**: .104（1人目）/.114（2人目）で P2P 接続し session フレーム時間・60fps 維持・rollback オーバーヘッド・入力遅延を測定。

## 調査結果 / 変更内容

### 3.1.1 ロールバック範囲の確認（完了・2026-12-09）

**設計決定: ロールバック範囲を「対戦開始時〜終了時」に限る**（GGPO session 窓 = battle シーン `0x30bfc1` enum=2・対戦最初のフレームからシーン離脱まで・rematch は新規 session）。MC ホスト状態は GameState save/restore 対象外だが session 窓内は静的 → 窓内 rollback は MC 操作を跨がない → オンライン rollback に MC gap 乖離なし。**KI-20261209-40 クローズ**（archive 移設済み）＋ backlog MC coverage 項目廃止。MC save coverage 拡張はオンライン前提ではない。

**根拠**:
- **コード**: `sceMc*` guest 呼び出し箇所は boot／データ管理系統のみ — syscall wrapper `0x1105C0`〜`0x111xxx`（19 stub）caller = `sub_0029E770/E7E0/E8D0/E940/E8B0` → `sub_0029EBD0` → `sub_002A3090/3780/3870/3E30`。対戦ロジック caller なし。観測網羅: 16 MC コマンドは `setMcCommandResultLocked` → `[MC] Sync` 消費ログ・GetInfo/GetDir/Chdir 直接ログ・silent は Init/End のみ（caller boot 系統）。
- **実測**: 9 run で MC アクティブは boot single burst（vblank ~1000・attract）のみ。`mc_battle_verify_1`（target 60000・exit:0・4分30秒）: battle 7870→33702 / charselect 33702→34584 / battle 34584→48700 / charselect 48700→49582 / battle 49582→60000（post-match 遷移は START 30000/45000 発火）— vblank 1100 以降 `[MC]` ゼロ・capture 時 enum=2（battle intro）・MCSERV active=0。`autoop_charact_1`（battle 5318→20018・GAME OVER 結果画面）他 7 run も一致。

**記録**: 設計書 §12.8（決定）＋ §13.7（検証）／KI-20261209-40 Resolution 節＋archive／backlog 項目削除。

**残留（記録のみ）**: synctest frame 198 乖離は synctest の boot 実行 artifact（~197 frame 未満に限定する既存運用）／未観測コンテンツでの対戦中 MC アクセスは desync 検出（§7.6）で捕捉・確認時のみ coverage 拡張へ戻りユーザー判断。

## Verification

- **3.1.1 検証 run `mc_battle_verify_1`**（2026-12-09・local・exe 60,132,352 B・`docs/ai/tmp/mc_battle_verify_1.ps1`・auto-op v1 + scenario START×5（1500/2500/3500/30000/45000）・target 60000・`-Diag -SemaDiag`）: background job `mc_battle_verify_1_run`（pid 9356・**exit:0・4分30秒**・bg-build-notify 通知受信・ack 不要）。
  - 完了実確認: log `scratch/runs/mc_battle_verify_1/mc_battle_verify_1.log` 1,109,327 B @19:16:05・終端マーカー `reason=target-vblank vblank=60000` → `[run:main-loop-exit]` → `[run:game-join-done]` → `[run] exiting loop`・成果物 frame.png/rdram.bin/meta.txt @19:16:04。
  - MC 証拠: `[MC]` 行 = 1（boot burst・line 990・GetInfo+Sync cmd=1+GetDir '/BISLPM-66660'+Sync cmd=13・vsyncs=1024 近傍）→ vblank 1100 以降ゼロ（battle/post-match 窓含む）。capture（vblank 60000）時 rdram.bin 0x30bfc1 = 2,2,2,2（enum=2）・frame.png = KENSHIRO battle intro。
  - auto-op enum 遷移: 0@0 → 1@4958 → 2@5319 → 1@6988 → 2@7870 → 1@33702 → 2@34584 → 1@48700 → 2@49582 →（終端 60000・enum=2）。
- **既存 run 整合**: `autoop_charact_1`/`jumpin_autoop_disc_1`/`autoop_v1_*`（計 8 run）で MC burst は boot のみ・battle 窓クリーン。
- **記録反映**: 設計書 §12.8/§13.7・KI-40 archive（Resolution 節）・backlog 項目削除・本 task file。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（KI-20261209-40・2026-12-09 実施）
- [x] `backlog.md` の完了項目を削除（MC coverage 項目・2026-12-09 廃止記録付き削除）
