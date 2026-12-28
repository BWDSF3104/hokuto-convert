# r9-delay8 結果（2026-12-28）

**Date**: 2026-12-28
**Job**: `hist_current_ggpo_livegen_114_r9_delay8`（InputDelayFrames 8・FrameDelay 2・capture 6400-7200 全フレーム）。09:17:33 終了・runExit=1・gate FAIL・judgment=FAIL。

## 結果

- 表示: 正常。contact_sheet 直接確認でタイトル・キャラ選択・バトル（6400-7200）全て表示され、黒フレームなし。非黒・inBattle・loop end 等の全チェック PASS。
- 入力遅延は機能: seat2 に depth 6（loaded=2・lastSaved=8）と depth 4（loaded=1701・lastSaved=1705）が発生。ただしどちらも session 前（E=5501）。
- post-session（loaded > E）は seat1 3 件・seat2 5 件、全て depth 1。dense capture 窓内も depth 1 のみ。
- gate FAIL: seat1/seat2 の厳密 bracket、any-seat、depth>=4、depth>=8 の 5 件。Finalize 規則により `result=FAIL`。

## 含意

- loopback では post-session の予測が 1 フレームで収束するため、入力遅延 8 でも post-session depth は上がらない。depth 4/6 が出たのは入力が疎な session 前フェーズ。
- 次シナリオ: post-session で入力が疎になる入力スクリプト（press 間隔 >8 フレーム）で depth>=4／>=8 を誘発するか試す。dense mash スクリプトでは post-session depth 1 に固定される可能性が高い。
- r9 は表示正常の証拠として有効だが、depth 4/8 厳密 bracket の証拠にはならない。checkpoint 対象外。
