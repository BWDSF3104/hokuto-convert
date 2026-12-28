# FrameDelay 8 判定 run の投入条件と判定手順（2026-12-28）

**Date**: 2026-12-28
**状態**: 先行記録。ref 完了後に投入する。

## 投入条件

- ref run（`hist_current_ggpo_livegen_114_r11_fd8_ref`）の完了通知を受け、evidence が生成されていること。
- 参照と判定は全く同じシナリオ条件: FrameDelay 8・VS2P（StateLoadAt 4200・asset_vs2p_charselect_p2.bin）・入力スクリプト・nav・seat 構成・capture フレーム（807 点）。判定 run は RemoteInputHoldFrames 8 のみが異なる。
- profiles.json 同期・既定スクリプト（`background_build_remote.ps1`）・条件照合・VS2P 照合を通すこと。

## 判定手順

1. depth 分布: post-session（loaded > E）の rollback depth を seat 別に集計する。
2. depth>=4・depth>=8 の厳密 bracket（loaded-1 の capture と (loaded, lastSaved] の capture）を gate で確認する。
3. 参照（ref evidence）との同一シーン比較: scenario-match・VS2P 照合・`-ReferenceDir` 参照比較を通過すること。
4. 表示判定: 数値と画像（contact sheet・代表対戦フレーム）で示す。

## gate 通過時のタグ付き commit（ユーザー指示 2026-12-28）

- 厳密 gate・VS2P・depth>=4／>=8 bracket 充足・参照比較正常を一度通ったら、その時点のソースを commit し、状況が分かるタグ（日付と確認内容を含む、例: `gate-pass-20261229-vs2p-depth8`）を付けて push する。
- 記録は evidence・exe ハッシュ・シナリオ条件とセットで残す。
- 正常を確認したタイミングでは未コミットのまま進めず、その時点で commit して戻れる地点を作る。

## 失敗時の扱い

- FrameDelay 8 でも depth 4／8 が取れない場合は、原因を実物で特定し、次の単点変更案を根拠付きで記録する。同じ条件の再投入はしない。
