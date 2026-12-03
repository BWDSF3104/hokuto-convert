# 入力項目7 B1 実験の準備・設計（2026-12-03）

**Status**: 設計準備済み・未実施  
**Date**: 2026-12-03  
**Scope**: IOP SIO2 observability gate 後に優先する B1 相当の単一原因実験を、main runner を増やさずに準備する。実装・apply・run はこのファイル作成時点では行わない。

## 前提事実

- その26 の observability gate 判定では、`fps_input_diag_gate_1` の `vblank=44900` までで次が成立した。
  - SIO2 command write / command start / pad poll packet / IRQ17 queue は観測済み。
  - SIO2 DMA ch11/ch12、`padman` / `xpadman` load、`scePadPortOpen`、`scePad2CreateSocket`、`padread` は未観測。
- Fixer SIO2 / DualShock 2 full stack へ直行する前に、B1/B2 単一原因実験で足りるかを見る。
- B2 log gate は完了済み。
- 現行 main scratch の generated では `sub_0029A3C8_0x29a3c8` / `sub_0029A4A0_0x29a4a0` / `sub_0029A570_0x29a570` が元の request/table completion helper code 側になっており、`scePad2GetState` / `scePad2Read` / `scePad2GetButtonProfile` 直結 stub ではない。
  - 実測根拠: `scratch\vendor\PS2Recomp\ps2xRuntime\src\runner\generated\ps2_recompiled_functions_part_014.cpp` に 3 関数の本来 command が展開されている。
  - 同じ part に `scePad2GetState` / `scePad2Read` / `scePad2GetButtonProfile` 直結 stub は観測されていない。
- したがって KI-20261128-17 に書かれた「wrapper skip 版置換」は現行 main scratch では既に反映済みの可能性が高く、未来の B1 は同じ置換をやり直す実験にはならない。

## B1 の再定義

本設計での B1 は「wrapper 置換そのもの」ではなく、以下を単一原因で確かめる実験群とする。

1. wrapper 経路が current main scratch で本当に有効になっているかの静的確認。
2. wrapper 経路を通した guest request completion が、実際の jump-in 実行で pad socket / pad request helper まで到達しているかの証拠採取。
3. 到達しているなら socket open 側の診断を絞り、到達していないなら次壁 candidate を通常の単点 cycle で追う。

## 候補実験案

### B1-a. wrapper helper register state 静的監査

対象 helper:
- `0x29a808`
- `0x29a860`
- `0x29a8c8`
- `0x29a930`
- 関連 request/table helper: `0x29a070`, `0x29a790`, `0x299570`

目的:
- wrapper 復元後、helper 呼び先が登録済みか、未登録 dynamic entry として止まりうるかを確認する。

操作案:
- 対象住所を含む candidate file を scratch へ書き出す。
- `python tools/r004/audit_register_symbols.py --candidate scratch/<candidate_file>` で register state を見る。
- apply はしない。FAIL が出た住所だけ未来 candidate として記録する。

ゲート:
- local runner 起動なし。
- build なし。
- main scratch 変更なし。

### B1-b. 現行 main log / dump の pad helper 痕跡探索

対象:
- `scratch\main_capture_fullenv_16_run.log`
- `scratch\main_capture_fullenv_17_run.log`
- `scratch\main_capture_fullenv_18_run2.log` terminal 後
- `scratch\r013_stall_dump_main_fullenv_17\*`
- 以後の `r013_stall_dump_main_fullenv_18_run2\*`

目的:
- jump-in cycle が pad wrapper helper 群を通過しているか、wall がその周辺に現れているかを見る。

確認項目:
- `0x29a3c8` / `0x29a4a0` / `0x29a570` への dispatch watch。
- `0x29a808` / `0x29a860` / `0x29a8c8` / `0x29a930` への direct call trace。
- `scePad2CreateSocket` / `padman` / `xpadman` / `padread` の痕跡。
- wall PC が pad request helper 群近傍に移動するか。

ゲート:
- run が active 中は log 末尾を軽く確認するだけとし、main runner に干渉しない。
- terminal 後に harvest へ組み込む。

### B1-c. pad socket open 側の remote FPS 実験系統診断

目的:
- main line を止めずに、`scePad2CreateSocket` 側 guest call / stub return の有無を remote `.114` で分離する。

設計:
- `scratch/vendor_fps` 実験系統のみ。
- env 既定 off、low-volume log。
- 観測対象:
  - guest 側の `scePad2CreateSocket` syscall wrapper 入口。
  - stub `scePad2CreateSocket` 呼び出し回数。
  - socket state table 初期化前/後の主要値。
  - `scePad2Read` / `scePad2GetState` の return path。

制約:
- Fixer SIO2 full stack 実装は行わない。
- IOP DMA ch11/ch12 実装変更は行わない。
- remote job 投入は GPU `fps_gpu_readback_cumulative_gate_3` 終端後、relay が idle であることを確認してから行う。
- local FPS runner は使わない。

### B1-d. main jump-in への統合可否

目的:
- pad wrapper helper 群から新しい missing target wall が出る場合だけ、通常 candidate loop で単点統合する。

条件:
- main `main_capture_fullenv_18_run2` terminal 後に、次 candidate が pad wrapper helper 群または関連 request helper を runtime evidence で示す。
- candidate 形状が return stub 型ではなく、通常 jump-in 単点適用条件を満たす。
- 適用は 1 件だけ。build → fullenv run → state compare / dma/tick/wall 前進判定を行う。

禁止:
- wrapper 群の一括置換。
- 推定だけで register line を追加する apply。
- main dispatch tree への IOP / input full stack 反映。

## 判定表

| 結果 | 意味 | 次の判断 |
|---|---|---|
| wrapper helper 呼びが main run で観測され、socket open なし | wrapper 復元だけでは入力経路は開かない。IOP / pad driver 側不足へ進む | Fixer SIO2 full stack 評価を本格化するが、採用はユーザー判断 |
| wrapper helper 呼びが観測され、socket open も観測されるが read/state が 0 | pad API 経路は開いているが response / state 不足 | SIO2 response / DualShock2 model gate へ進む。full stack 前の単点診断を増やす |
| wrapper helper 周辺に new missing target wall が出る | wrapper 復元後の次段が dispatch 系統の blocker | 通常 candidate loop で 1 件単点適用 |
| wrapper helper 群が main wall と無関係 | B1 入力 hypothesis は main blocker ではない | 主線 jump-in を優先し、入力系統は別 remote diagnostic として維持 |

## 実行順序（main runner を止めない範囲）

1. 現行 main `main_capture_fullenv_18_run2` 終端を待つ。この間に B1-a / B1-b の read-only static / existing-log 確認だけ可能。
2. run18 terminal 後、次 candidate harvest 時に pad helper 群の wall evidence を検索する。
3. evidence がある住所だけ candidate file 化し、audit / apply 判断へ回す。apply は 1 件単位。
4. evidence がない場合は main candidate 系統を優先し、B1 remote diagnostic は GPU remote run 終端後に relay idle を確認してから投入する。

## 採用判断をしない境界

- Fixer SIO2 / DualShock 2 full stack 採用可否は決めない。
- main dispatch tree への入力 system 反映は行わない。
- Strata には触らない。
- 実装は、本設計の該当候補が runtime evidence を得た後、個別のユーザー判断を要る。
