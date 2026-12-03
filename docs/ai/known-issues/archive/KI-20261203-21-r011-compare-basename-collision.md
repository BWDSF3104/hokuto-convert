# r011_state_hash_compare.py の basename 衝突

**Date**: 2026-12-03  
**Status**: Downgraded / Archived — 独立 KI として保持しない。運用注意は `tools/analysis/r011_state_hash_compare.py` の usage/docstring へ移した。

## 症状

`python tools/analysis/r011_state_hash_compare.py <run1.log> <run2.log>` で、異なるフォルダにある `run.log` 同士を比較すると、出力が正しい common 比較にならないことがある。

実測例:
- `scratch/relay_artifacts/fps_v3_pure_speed_control_1/run.log`
- `scratch/relay_artifacts/fps_full_rebase_gate_2/run.log`

basename 衝突時に pure speed と gate2 が `DETERMINISTIC` と誤判定された。同一ファイルを一意名へコピーして再実行したところ、`NON_DETERMINISTIC`（vblank3800 で ram 分岐）と正しく判定された。

## 原因候補

現行スクリプトは `runs = {Path(p).name: load(Path(p))}` のように basename を dict key にしている。複数の入力ファイル名が同じ場合、比較対象が dict 内で上書きまたは区別不能になる可能性がある。

## 暫定回避

remote relay 由来の `run.log` 同士を比較するときは、まず `scratch` 配下へ一意名へコピーしてから比較する。例:
- `scratch/fps_v3_pure_speed_control_1.log`
- `scratch/fps_full_rebase_gate_2.log`
- `scratch/main_capture_fullenv_10_run.log`

## 正典比較結果の再現実例

```text
Copy-Item -LiteralPath "scratch\relay_artifacts\fps_v3_pure_speed_control_1\run.log" -Destination "scratch\fps_v3_pure_speed_control_1.log"
Copy-Item -LiteralPath "scratch\relay_artifacts\fps_full_rebase_gate_2\run.log" -Destination "scratch\fps_full_rebase_gate_2.log"
python tools/analysis/r011_state_hash_compare.py scratch/fps_v3_pure_speed_control_1.log scratch/fps_full_rebase_gate_2.log scratch/main_capture_fullenv_10_run.log scratch/main_capture_fullenv_11_run2.log
```

## 未解決点

スクリプトを相対パス付き key へ修正するか、同一 basename を区別する表示 key へ修正するかは未実施。次に見つけた run compare 結果がこの回避なしで矛盾したら、tool 側修正を本流へ入れる。
