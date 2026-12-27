# hot cluster 再測定結果（2026-12-23・新主線 2・ゲート判定不能）

`hot-cluster-remeasure-runbook.md` どおりに実行した再測定の結果。**exclusive share ゲートは判定できなかった**（測定カバレッジ不足）。pilot 対象は未確定のまま。

## 実行

- ジョブ `hot_cluster_remeasure`（profile `stage2-perfc-114`・run-only・`.114`・切り離し投入 10:31:19 JST）→ 10:31:57 JST に exit 0 完了（33 秒）。
- 前提確認: wrapper `stage2_perfc_114.ps1` の SHA256 はローカルと `.114` で一致、実行 exe は probe judge ビルド（58,811,904B・09:38:52・vendor `566b9ee`・generated `c2020f65…`・`RELEASE_OK`）。
- 両 seat とも `loop end`＋`pc_excl_top` の fail-fast チェック PASS（`battle entry frame=5499`・`loop end frames=8500 inBattle=1`）。
- seat err ログは workRoot（`C:\Build\HokutoConvert\scratch\`）に生成され、jobIsolation の artifact コピー先には現れなかったため、SMB で直接取得した（seat1 554,432B・seat2 550,779B・いずれも 10:31:57 JST）。

## 測定結果（battle 窓）

| 指標 | seat 1 | seat 2 |
|---|---:|---:|
| `samples_battle`（1-of-61 サンプリング） | 20 | 20 |
| `battle_ns`（`pc_time`） | 59,200 | — |
| `pc_excl_top` の PC 数 | 9 | 7 |

- 観測された PC はすべて `0x143300`／`0x143860`／`0x143c60`／`0x143a00`／`0x103a18`／`0x10e630`／`0x270140`／`0x2701c0`／`0x281610`／`0x23cbb0` 系で、**最終候補 `sub_001D64B0`（0x1d64b0）／`sub_001DC410`（0x1dc410）および caller `sub_001E01B0`（0x1e01b0）は両 seat とも 1 件も現れない**。
- 1 サンプルが share 約 5% を占める水準であり、統計的に意味のある exclusive share ではない。

## 原因の分類

測定系のカバレッジ不足である（pilot 候補の性能問題ではない）:

1. battle 窓のサンプル数が 20 件しかない（1-of-61 サンプリングで、57,479 件のうち大半が battle entry 前に消費されている）。
2. `pc_time_top`／`pc_excl_top` は dispatch 対象と direct call の 1-of-61 サンプリングのみを集計する（`ps2_frame_prof.cpp:382-464`、`control_flow_emitter.cpp:276-280`）。候補 2 件がこの battle スクリプト（`vs2p_mash`・StateLoadAt 4400 → 8500）で実行されていない可能性があり、静的ランキング（scalar アクセス数ベース）では battle での実行頻度は保証されない。

したがって「合計 exclusive time < 400µs」は**証拠なし**であり、ゲートを PASS とも STOP とも判定できない。照合表（`hot-cluster-crosscheck-template.csv`）への流し込みは `excl_us`／`dyn_call_count` が未取得のため行っていない。静的列（reads／writes／spills／blocks／dispatch 安全）は再確認済み（`sub_001D64B0`: reads 2,398・writes 1,321・spills 70・blocks 565・dispatch 安全；`sub_001DC410`: reads 1,619・writes 1,015・spills 75・blocks 342・dispatch 安全）。

## 次手（推奨）

battle 窓を長くし（例: target 20,000）、候補 PC がサンプリングされるかを確認する再測を行う。候補 PC が依然として 0 件なら、候補 2 件はこの battle スクリプトの実行経路外であり、静的ランキングの前提自体を見直す（battle 実行経路内の関数から再選定する）。同じレシピの再投入はしない（同結果の再現になる）。

## 現行 checkpoint 済み exe 再測（2026-12-28 06:15〜06:18・target 20,000）

ジョブ `hot_cluster_remeasure_current`（profile `stage2-perfc-long-114`・run-only・`.114`・exe `703AD9AB…975A0B5`・checkpoint 済み `ef3a601` live 生成物）で再測した。両 seat exit 0・`loop end`＋`pc_excl_top` PASS・seat err log 2,582,641B／2,584,337B @ 06:18:12 JST。battle 窓は実測できた（`samples_battle` ≈ 2.82M・`pc_excl` `battle_ns` 1,542,115,800／1,615,714,500 ns）。

関数別 exclusive share（`analyze_stage2_perfc.py`・両 seat 一致）:

| 関数 | seat1 share | seat2 share | excl_ns（seat1） |
|---|---:|---:|---:|
| `sub_001014E8_0x1014e8` | 16.278% | 19.830% | 251,024,500 |
| `sub_00270150_0x270150` | 15.088% | 14.844% | 232,678,900 |
| `sub_00295650_0x295650` | 10.334% | 9.837% | 159,361,200 |
| `sub_0011B860_0x11b860` | 4.196% | 3.574% | 64,714,000 |
| `sub_00290FA0_0x290fa0` | 4.005% | 3.868% | 61,759,200 |

battle 窓は約 14,499 frames（5501→20000）なので、battle `pc_excl` 合計は約 106µs/frame・top 2 関数合計は約 27µs/frame・top 3 合計は約 44µs/frame。exclusive share ゲート（対象 2 関数の合計 exclusive time 400µs・step p50 −400µs 目安）には**届かない**。guest 関数 exclusive 時間は step（約 4,183µs）の小部分であり、load（約 3,900µs）が支配的である load probe 結論と整合する。

**判定**: 400µs/frame 削減を guest 関数 pilot で狙うのは理論上成立しない。pilot は停止し、次手は load 削減の代替案（save 側 dirty リスト＋sanity check＋全量フォールバック・`load-reduction-alternative-design.md`）へ移る。

静的照合（`gpr_traffic_analysis.py`・`--top 30`）: exclusive share top 3（`sub_001014E8`／`sub_00270150`／`sub_00295650`）はいずれも scalar アクセス top 30 に入らず、GPR 密度も低く、pilot 候補の条件（scalar 上位圏・blocks 数百以上）を満たさない。`sub_00261470`（positive control）は share 3.2%/3.0% で測定系の sanity check を満たした。

## 長窓再測（2026-12-23 10:50〜10:56・target 20,000）

profile `stage2-perfc-long-114`（wrapper `stage2_perfc_long_114.ps1`・timeout 20 分）で再測した。結果は短窓と同一: `samples_battle=20`（`samples_total=57,479` も短窓と同一）、観測 PC は `0x143860`／`0x143300`／`0x143c60`／`0x143a00`／`0x103a18`／`0x10e630`／`0x281610`／`0x270140`／`0x2701c0` のみで、候補 2 件は依然として 0 件。窓を伸ばしてもサンプル数が増えていないため、候補 2 件はこの battle スクリプトの実行経路外（おそらくタイトル／キャラクタ選択側のコード）である可能性が高い。**ゲートは依然として判定不能**であり、候補は battle 実行経路内の関数から再選定する必要がある（次手）。
