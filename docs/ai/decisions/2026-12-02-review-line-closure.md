# review（GhidraRebuild）系統の閉鎖（2026-12-02・ユーザー決定）

## 決定

review 系統（`scratch/vendor_review`・GhidraRebuild 分割生成・review Ninja 系統）は、table 再生成ゲートの検証 1 回の結果を受けて**閉鎖**する（ユーザー決定 2026-12-02）。以後 review tree は読み取り専用（監査・比較参照用）とし、追跡・修正を進めない。クラッシュ調査はメイン側（diag128・終端 0x1fb510）で継続する。

## 検証結果（閉鎖の根拠・run7_regen1 実測）

- 再生成（changed 196,513・head 参照 196,500 解消・prototype +2,986）後の build_8（58分11秒・`exit:0`）+ 採取 run: **vblank 2523 到達**したが、**request init 未実行**（gp_watch 全 0・sbrk cursor 0x39b100 静的値）・止点 **0x10cac0**（kernel フラグ polling loop・main 側 `sub_0010CAC0` 領域）・**描画なし**（dma/gif/gsw/vif 0 全期間）・GsCallback 0 件・library threads 消滅（activeThreads 4→1）。
- 旧 head fan-in 循環（0x2900c0・0x27e7f8）は消滅。単点修正 3 件（0x11f570 / 0x2900c0 gap / 0x27e7f8）は再生成に維持された。
- 改善（循環消滅・vblank 進行）と退行（起動チェーンが request init より手前で停止）が混在し、per-entry 追跡でも bulk 再生成でもゲート（0x1fb5f0 到達・diag127 比較）は成立しなかった。

## 得られた知見（恒久）

1. **分割 body は fall-through 前提のコードで仕事が抜ける**: GhidraRebuild の分割・gap body は「entry から dispatch され switch case で入る」ことを前提generatedされ、境界跨ぎの線形継続（fall-through）を保たない。head 参照だった internal pc を本来の body へ再付着すると、その内部pcが前提としていた線形進行（head 末尾の `j` 経由の連鎖）が消え、起動チェーンが途中で止まる。
2. **巨大 head の線形実行がブートを運んでいた面がある**: 再生成前、0x11F570 突破・request init 実行・起動チェーン進行は巨大 head（`FUN_0026d860` switch body・巨大 overlay）の線形/switch 実行に依存していた。review 分割生成はこの「運んでいた面」を再現できない。
3. per-entry 再付着（1 件ずつ）と包含ベース bulk 再生成の両方針を試み、いずれも境界品質（`FUN_001cc430` starts_inside=3,977）の根本問題を解決できないことを実証した。

## 保持資産（削除しない）

- `tools/r004/pipeline/r004_regen_dispatch_table_from_bodies.py`（包含ベース table 再生成・メイン側でも利用可）
- R013 採取装置の実装（`scratch/vendor_review/.../ps2_runtime.cpp`・メイン側への移植元。移植は `decisions/2026-12-02-review-runtime-stall-capture-device.md`）
- decisions 一式（selfloop 再付着 / overlap 受理 / 再生成方針 / 本閉鎖）
- backup: `scratch/old_vendor/register_functions_pre_table_regen.cpp`・`scratch/old_vendor/vendor_review_pre_combined_grouped`（旧 7022 本）
- 恒久手順: `docs/ai/reference/r004-dispatch-candidate-loop.md`（per-entry 手順はメイン側で有効なまま）

## Supersede 関係

- `decisions/2026-12-02-review-giant-head-selfloop-table-reattachment.md` の「当面運用（1 件ずつ再付着）」は本閉鎖により review 系統では終了（メイン側では有効）。
- `decisions/2026-12-02-review-table-regen-from-body-ranges.md` の検証ゲートは実施完了（本ファイルがその結果としての閉鎖を記録）。
