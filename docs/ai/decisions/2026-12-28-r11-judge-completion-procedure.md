# FrameDelay 8 判定 run 完了時の処理手順（2026-12-28）

**Date**: 2026-12-28
**状態**: 先行記録。判定 run（`hist_current_ggpo_livegen_114_r11_fd8_judge`）完了後に実行する。

## 処理手順

1. depth 分布: post-session（loaded > E）の rollback depth を seat 別に集計する。
2. depth>=4・depth>=8 の厳密 bracket（loaded-1 の capture と (loaded, lastSaved] の capture）を gate で確認する。
3. 参照（ref evidence）との同一シーン比較: scenario-match・VS2P 照合・`-ReferenceDir` 参照比較を通過すること。
4. 表示判定: 数値と画像（contact sheet・代表対戦フレーム）で示す。提示用画像は `evidence` 配下に用意する。
5. gate 通過時: その時点のソースを commit し、タグ（日付と確認内容を含む、例: `gate-pass-20291229-vs2p-depth8`）を付けて push する。evidence・exe ハッシュ・シナリオ条件とセットで記録する。
6. gate 不通過時: 原因を実物で特定し、次の単点変更案を根拠付きで記録する。同じ条件の再投入はしない。既定化・性能主張更新は厳密 gate 通過まで行わない。
