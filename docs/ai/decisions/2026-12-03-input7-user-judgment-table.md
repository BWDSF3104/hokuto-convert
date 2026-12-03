# 入力項目7  Fixer SIO2 / DualShock 2 採用案と従来単一原因実験案の比較（ユーザー判断用）

**Status**: 提案（未採用・実験未実施）
**Date**: 2026-12-03
**Scope**: KI-20261128-17 の入力受領未確認をどう解決するか。主線 jump-in cycle とは別に扱い、採用・実装・実験はユーザー判断後に開始する。

## 前提事実（現行）

- `main_capture_fullenv_15_run.log` / `main_capture_fullenv_16_run.log` 起動部で確認できる IOP IRX は `sio2man`, `dbcman`, `sio2d` の 3 件だけ。`padman` / `xpadman` / `libpad` / `scePad2` / `[padread]` は観測 0 件。
- 先行した入力診断 `main_pad_diag_run_1` では `PS2X_PAD_FORCE_KEYBOARD` と `PS2X_PAD_READ_DIAG` を追加したが、terminal `vblank=8109` までの log に `padread` / `pad` / `padman` / `xpadman` / `libpad` / `scePad2` のいずれも 0 件。
  - これは `PSPadBackend::readState()` の poll 痕跡がその区間で取れていないことを示す。入力 API 不在の完全証明ではない。
- 現行 generated では `sub_0029A3C8` / `sub_0029A4A0` / `sub_0029A570` が `scePad2*` stub へ直結されているが、skip 版本来 code は request/table completion helper 候補。入力 API 直接呼びなのか wrapper 誤分類なのか未確定。

## Fixer SIO2 実装の要点（patch 精読より）

- `iop_sio2.cpp` / `iop_sio2.h` は PCSX2 の `Sio2.cpp` / `PadDualshock2.cpp` を参考にした IOP SIO2 + DualShock2 model。
- レジスタ空間: `0x1F808200`〜`0x1F808284` 付近。`handles()` は `0x1F808200`〜`0x1F808288`。
- IOP memory は SIO2 に対して read-modify-write を避け、`readHardware32Raw()` / `writeHardware32()` で `m_sio2.read32()` / `write32()` を呼ぶ。`read32()` の output FIFO pop が重要。
- command queue: `m_cmdQueue[16]`, `m_queueRead`, `m_queuePosition`, `m_commandLength`, `m_fifoIn`, `m_fifoOut`。
- DMA: `dmaIn()` / `dmaOut()` は IOP DMA ch11 (SIO2in) / ch12 (SIO2out) 相当。Fixer では `dmac_request` (ordinal 28) と `dmac_transfer` (ordinal 32) で channel 11/12 を処理する。
- interrupt: `takeInterrupt()` が transfer finished を返し、IOP scheduler が `pendingDmaInterrupts[17] = totalCycles + 64u` で INTC line 17 を予約する。
- DualShock2 protocol: mode `0x41` digital, `0x73` analog, `0x79` DS2, config `0xF3`。`0x42` poll reply で buttons / sticks / pressure、`0x43` config、`0x44` mode switch、`0x45` status、`0x4D` actuator map を扱う。
- host input supply: `g_dodPadStateProvider` と `g_dodPadPollStateProvider`。normal poll だけ retained press を消費する分離がある。`DOD_PAD_TRACE=1` で `[pad] sio2 poll=... buttons=...` low-volume trace。
- SIF DMA: Fixer は `sceSifSetDma` case 7 に加え `sceSifSetDmaIntr` case 32 を same transfer completion として扱う。失敗時 traceDmaFailure を `[pad:sifdma] fail=...` で出す。

## 判断の目的

- 「ゲーム独自の pad stack / libpad2 経路を再現する」ために Fixer 側のような IOP SIO2 完整化を本命にするか、
- まず request wrapper 復元や診断 log などの低リスク単一原因実験を先に進めるか、
をユーザーが選べるようにする。

## 比較表

| 案 | 内容 | 期待できること | 根拠 | 実装規模・リスク | 次のゲート |
|---|---|---|---|---|---|
| A. Fixer SIO2 / DualShock 2 スタック採用 | IOP SIO2 register / command queue / FIFO / IRQ17 / ch11 / ch12 dmacman / DualShock2 command parsing / host pad state provider を Fixer 準拠で実装し、guest 側 `padman` / `xpadman` / `sio2d` 本来経路を走らせる | 入力未確認の根本原因が IOP SIO2 不在であるなら解消候補。ゲーム側の本来 pad polling と request completion を同時に確認できる | Fixer `DoD_RUNTIME_PATCHES.md` #32 / #127。現行 Hokuto は `sio2man` / `dbcman` / `sio2d` load 後、`padman` / `xpadman` / `scePad2` 痕跡なし | 大。IOP / kernel / input system 変更。jump-in cycle 外。IRQ / DMA / callback 順が guest state に影響する可能性があり、決定論比較と visual gate 必須。main dispatch tree へ直接入れるのは危険 | full 実装前に IOP SIO2 observability gate を承認。単点診断で command / IRQ / DMA 発生を観測してから採用可否を判断 |
| B1. request / asset wrapper 復元 | `sub_0029A3C8` / `sub_0029A4A0` / `sub_0029A570` の skip 版復元、または関連 dynamic dispatch candidate を既存 jump-in 標準手順で慎重に進める | 低FPS・request loop・入力 polling 欠如が wrapper 誤分類由来なら進行前進の可能性 | 現行KI: wrapper 本来 code は table search / request table update / helper calls を含む。置換 target は静的に register済み候補あり | 中〜低。既存 candidate cycle に近い。入力直接解決かは不明 | 1件単点 apply → build → full env run → state compare / visual / input logs |
| B2. pad API / socket 診断追加 | `scePad2CreateSocket` / `scePad2Read` / `scePad2GetState` / `scePad2RequestMode` / IRX load / SIO2 command 観測の low-volume log を追加 | 入力経路が本当に呼ばれているか、呼ばれているならどこで止まるかを確定できる | 既存 padread 区間未観測。`[padread]` は backend read 側であり libpad2 socket open を保証しない | 低。ただし log だけでは解決しない。診断負荷で FPS が変わる可能性あり | log-only gate を承認。main build 前に env 既定 off / low volume 条件を固定 |
| B3. pad backend override / synthetic input | `PS2X_PAD_FORCE_KEYBOARD` 強化、guest queue に直接 synthetic button を流す、または backend mapping を明示化する | ゲーム state が pad bit を受け取るかだけを早く試せる | 現行 backend は gamepad availability 分岐を持つ。ただし poll 痕跡が未確認 | 低〜中。本来経路を bypass するため「解決した」と誤認しやすい。決定論 run では補助実験向き | guest state diff / UI response / visual confirmation を必須とする |

## 推奨（判断依頼）

第一推奨は **A の本命化、ただし full 実装ではなく observability gate から**です。

1. まず IOP SIO2 側の観測だけを増やす: command write、FIFO、IRQ17、ch11/ch12 DMA、`padman` / `xpadman` load、`scePad2*` socket open の low-volume log。
2. そこで SIO2 command / IRQ / DMA が現れるなら、Fixer full stack 前に B1/B2 の単一原因実験で足りる可能性が高い。
3. SIO2 command / IRQ / DMA が最後まで現れないなら、入力問題は IOP SIO2 不在として扱い、Fixer SIO2 / DualShock 2 スタックの移植評価を本命に上げる。

## 採用条件（案Aを先に進める場合）

- 実装前にユーザー承認が必要。jump-in 単点サイクルの許可範囲ではない。
- 実装場所は main dispatch tree ではなく、まず `vendor_fps` / 実験系統または分離 worktree で評価する。
- state compare: RDRAM / ctx / sched first diff を確認し、入力系変更による分岐を説明できるまで mainline 反映禁止。
- visual gate: タイトル / demo 進行、黒枠、入力応答、audio underrun を目視または log で確認。
- determinism gate: 同一初期状態 + 同一入力で同一 state。IOP IRQ / DMA 追加は scheduler order を変えうるため特に注意。

## 判断に必要な追加情報

- IOP SIO2 observability gate の log 設計と env 条件（実装はまだしない）。
- 現行 `padman` / `xpadman` IRX が game ISO から読めるかどうか、load 対象に追加できるかどうかの静的確認。
- Fixer patch の SIO2 / pad 該当 hunk 全文精読と、現行 `ps2xIOP` 構造への差分見積り。

## その25 observability gate 実装と partial FPS evidence

2026-12-03 のユーザー承認により、input observability gate を `scratch/vendor_fps` の FPS 実験系統のみで実装した。main dispatch tree には反映しない。

追加した env は `PS2X_INPUT_DIAG=1` で、既定 off。low-volume 計測:
- `iop_sio2.cpp`: SIO2 command queue write、command start、mode/command process、ctrl start / IRQ17 pending
- `iop_memory.cpp`: SIO2 IRQ17 queue、SIO2 DMA ch11/ch12 start
- `iop_module_manager.cpp`: `padman` / `xpadman` の HLE load / physical load
- `Pad.cpp`: `scePadPortOpen`、`scePad2CreateSocket`

remote profile を `\\192.168.2.114\Build\relay\profiles.json` へ追加し、job `fps_input_diag_gate_1` を detached 投入した。profile は `fps-dev-noltcg-ninja-input-diag`。build milestone `fps_input_diag_gate_1_build` は `exit:0`、elapsed 1分50秒、run 開始済み。remote status は 2026-12-03 21:19 時点で `state=running`。

partial log evidence (run elapsed 約8分):
- `input-diag:sio2_cmd_write` = 32
- `input-diag:sio2_command_start` = 64
- `input-diag:sio2_process` = 64
- `input-diag:sio2_irq_queue` = 32
- `input-diag:sio2_dma` = 0
- `input-diag:pad_port_open` = 0
- `input-diag:pad2_socket_open` = 0
- `input-diag:module` = 0

確認できた最初のパケット形状:
- `[input-diag:sio2_cmd_write] address=0x1f808200 value=0x00140540`
- `[input-diag:sio2_command_start] queue=0 port=0 length=5 descriptor=0x00140540`
- `[input-diag:sio2_process] mode=0x01 command=0x42 port=0 fifoIn=4 fifoOut=0`
- `[input-diag:sio2_ctrl_start] irq=17 ctrl=0x000003bd recv1=0x00001100 istat=0x00000001`
- `[input-diag:sio2_irq_queue] irq=17 address=0x1f808268 value=0x000003bd delay=64`

この partial evidence だけなら、SIO2 command / IRQ17 は FPS 実験系統で観測されている。`padman` / `xpadman` load、`scePadPortOpen`、`scePad2CreateSocket`、ch11/ch12 DMA は run 進行中にまだ観測されていない。terminal まで待ってから、observability gate の判定「SIO2 command / IRQ / DMA が現れる」を正式に採用し、Fixer full stack 前に B1/B2 の単一原因実験を優先するか判断する。

## その26 observability gate 正式判定（2026-12-03）

`fps_input_diag_gate_1` は 30分 timeout 時点で remote runner が `run.log` file lock を取得できず `runner-error` になった。ただし run.log には 30分分の FPS 実験ログが残り、terminal は runner 運用側の失敗であって game crash ではない。成果物 `scratch/relay_artifacts/fps_input_diag_gate_1/run.log` までコピー済み。

run.log tail 証拠:
- 最後の perf/vblank: `vblank=44900`, `eeCycle=220696925100`, `heapEnd=0x1fcb180`。
- 最後の perf: `vsync=44908 guest_vps=15.3 host_fps=9.0`。
- `[r013:capture]` は未観測。DIAG_STOP profile のため terminal capture ではなく 30分 timeout で終了。

observability counts:
- `input-diag:sio2_cmd_write` = 32
- `input-diag:sio2_command_start` = 64
- `input-diag:sio2_process` = 64
- `input-diag:sio2_ctrl_start` = 32
- `input-diag:sio2_irq_queue` = 32
- `input-diag:sio2_dma` = 0
- `input-diag:pad_port_open` = 0
- `input-diag:pad2_socket_open` = 0
- `input-diag:module` = 0
- `padman` / `xpadman` / `scePad2` / `padread` 系 log = 0

判断:
- IOP SIO2 の command queue write、pad poll packet (`mode=0x01`, `command=0x42`, port 0/1、length=5)、ctrl start、IRQ17 queue は FPS 実験系統で明確に観測された。
- ch11/ch12 SIO2 DMA、`padman` / `xpadman` load、`scePadPortOpen`、`scePad2CreateSocket` は vblank 44900 まで未観測。
- observability gate の初期条件は「SIO2 command / IRQ / DMA が現れる」であり、command / IRQ17 が観測されたので Fixer full stack 前に B1/B2 の単一原因実験を優先する。
- B2 の log gate は完了。次に B1 相当の既存 jump-in candidate / wrapper 経路の単点実験を main line 側で進める。Fixer SIO2 full stack 移植は保留。

運用作業:
- remote runner の file lock 原因はローカル watcher が remote run.log を読み取り中に remote runner が append した可能性が高い。次 run では watcher を短く保つ、または remote run.log を別ファイルにする、あるいは watcher の log delta 取得後に remote runner 完了を待つ。profiles.json 側は `timeoutMinutes=30` で問題はないが、30分ちょうどで runner 完了処理が競合した。
