# dense capture 条件差分一覧（2026-12-28）

**Date**: 2026-12-28
**比較対象**: dev 側 `capture_render_start.ps1`（実測済み） vs Release 側 `dense_capture_release_114.ps1`（未投入）。

| 条件 | dev | Release | 一致 |
|---|---|---|---|
| モード | local play（`PS2X_LOCAL_PLAY=1`） | local play | ○ |
| 決定論 | `PS2X_SCHED_DETERMINISTIC=1` | 同一 | ○ |
| target | `PS2X_LOCAL_TARGET_FRAMES=5000` | 同一 | ○ |
| 入力スクリプト | `docs/ai/tmp/vs2p_mash_p1.txt` | 同一 | ○ |
| StateLoadAt | なし | なし | ○ |
| asset | なし | なし | ○ |
| nav | `PS2X_ONLINE_NAV` 未設定 | 未設定 | ○ |
| seat 構成 | 単一プロセス（seat1） | 単一プロセス（seat1） | ○ |
| capture フレーム | 500〜5000（250 間隔・19 点） | 同一 | ○ |
| GS DLL / resources | `scratch/build/pcsx2gs/Release`・`third_party/...` | 同一 | ○ |
| INPUT_LOG | `=1` | `=1` | ○ |

差分はゼロ。参照の取り直しは不要で、Release 側の投入後、フレーム単位の分布比較で判定できる。条件が一致しない run（StateLoadAt 有り・online seat・asset 違い等）との比較は判定根拠に使わない。
