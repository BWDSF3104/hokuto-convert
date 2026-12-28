# dense capture 比較の判定基準（先行記録・2026-12-28）

**Date**: 2026-12-28

## 同一シナリオ条件（機械照合済み）

dev（`capture_render_start.ps1`）と Release（`dense_capture_release_114.ps1`）は以下が同一:
`PS2X_LOCAL_PLAY=1`・`PS2X_SCHED_DETERMINISTIC=1`・`PS2X_LOCAL_TARGET_FRAMES=5000`・入力 `vs2p_mash_p1.txt`・`PS2X_ONLINE_INPUT_LOG=1`・capture `500..5000`（250 間隔）・StateLoadAt なし・nav なし・GS DLL/resources 同一。
条件が 1 つでも違う run 同士の比較は判定根拠に使わない。タイミングがずれている run はズレ自体を異常として比較対象から外す。

## dev 側の分布（既存実測）

描画: f2500（97KB）・f3750（21KB）・f4750（86KB）・f5000（86KB）。黒: f500〜f2250・f2750・f3000（3763 bytes）・f3250・f4000・f4250・f4500。

## 判定基準

- Release 側も同じ分布（描画が同フレームのみ・黒が同フレーム）→ 共通問題（シナリオ／capture 経路側）。dev 固有とは判定しない。
- Release 側が全フレーム描画（黒 0 件）で dev が黒が多い → dev ビルド固有の提示欠陥と確定する。
- Release 側が描画フレームで内容が dev と異なる（同一フレームでシーンが違う）→ タイミングズレとして異常扱いし、比較対象から外す。
- どちらでも r10 は、同一シナリオの参照との比較で正常と判定できるまで投入しない。
