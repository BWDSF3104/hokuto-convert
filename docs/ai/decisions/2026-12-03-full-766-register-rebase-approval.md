# 2026-12-03 main→vendor_fps 登録行 full rebase 承認（その2）

## 決定

ユーザー判断により、`scratch/vendor` の register table にのみ存在する登録行を `scratch/vendor_fps` へ一括複写する full rebase を承認する。

- 承認範囲: **main にのみ存在する登録行の vendor_fps への複写のみ**。
- 承認範囲外: main 側の登録行変更、main 側の jump-in 一括登録、return stub バッチ例外の拡張、dispatch 機構変更、GS/FPS 実処理方針の別変更。
- 対象: `tools/analysis/r004/register_table_diff_main_to_fps.py` が報告する `only_in_main` 候補。現在の差分実測では `only_in_main=764`。これは 2026-12-03 の単点反映で解消済みの `0x1fc4c0` / `0x1ff3d0` を除いた現行値である。

## 条件

1. 適用前に全件監査を行う。
   - vendor_fps 側の生成コードに対象ブロックが存在すること。
   - 対象住所が命令境界として存在すること。
   - 対象住所を含む生成関数の block 先頭が main 側の symbol 開始アドレスと一致すること。
   - 適用対象関数に `switch (ctx->pc)` head が存在すること。
   - 不一致は full rebase から除外し、件数と住所を報告する。
2. 検証は一括適用後の remote gate run で行う。
   - 従来基準で到達点・vblank・dma/gif・frame/state-hash を比較する。
   - 退行した場合は二分探索で問題行を切り分けて取り消す。

## 実装経路

- 差分候補生成: `tools/analysis/r004/register_table_diff_main_to_fps.py`
- 事前全件監査: `tools/analysis/r004/register_diff_main_to_fps_preflight_audit.py`
  - eligible candidate 出力、excluded 一覧、summary を出す。
- 一括適用: `tools/r004/pipeline/r004_apply_dispatch_entries_v2.py <eligible_candidates> --apply --gen-dir scratch/vendor_fps/... --register scratch/vendor_fps/...`
- gate: remote `.114` job。local runner は使わない。profile は `fps-dev-noltcg-ninja`、source は `-SyncVendorFps`。

## Supersedes / Range note

- `docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md` の main 側「return stub 型・このバッチ限り」一括例外は変更しない。
- `docs/ai/decisions/2026-12-03-jumpin-batch-answer-fps-rebase.md` の vendor_fps rebase 承認を、main-only register diff の full rebase まで範囲を明示的に拡張した。vendor_fps 側の単点壁反映は full rebase の前段として実施済み。
