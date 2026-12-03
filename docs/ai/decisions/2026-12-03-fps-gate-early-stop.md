# 2026-12-03 FPS gate run 早期打ち切り方針（その3）

## 決定

FPS 系統の remote gate run は、ストールまたは自動終了まで待たない。到達区間の性能計測が目的のため、次の2条件がそろった時点で run を打ち切って次工程へ進める。

## 打ち切り条件

1. 前回の壁アドレスを通過した証跡が `run.log` で確認できる。
   - 当該壁アドレスの `[guest-branch:missing-target]` または `Game thread returned. PC=<wall>` 終端で止まっていない。
   - 可能なら `run.log` 上の当該アドレスが missing-target として出現しない、または当該アドレスより後方の perf / trace が継続していることを併せて確認する。
2. 計測対象区間（デモ／対戦区間）の perf サンプルが十分そろう。
   - 当面の運用値: `[perf]` 計測がデモ／対戦区間に入り、同一 gate 内の対象区間で perf サンプル **30 件以上**。より良い場合は 50 件以上を優先する。
   - 従来 perf report で使った `9000-13600` 級区間を目安にするが、壁が移動した場合は当該 gate の観測可能な到達区間に合わせてよい。

## 到達点判定との使い分け

- 登録追加の前進／退行判定など「到達点の比較」が必要な変更では、壁通過の証跡が前進判定を兼ねる場合は打ち切り可。
- 壁通過の証跡が不十分な場合は従来どおり停止または stall まで待つ。
- main 系統（クラッシュ調査）のストール採取 run は対象外。ストール終端ダンプが必要な local run は従来の stall / target-vblank 完了を待つ。

## Remote stop 手順

- remote 受け口は既存の `stop <slug>` を使う。
  `pwsh -NoProfile -File docs\ai\tmp\relay_query.ps1 -Cmd 'stop <slug>'`
- 打ち切り後は remote `.status` が `stopped` になったことを確認し、`run.log` の perf/gsstats を取得して次工程へ使う。
