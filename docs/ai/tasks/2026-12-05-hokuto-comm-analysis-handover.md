# リモートタスク：通信処理本体の完了条件解析の引き継ぎと残件実施

**Status**: 進行中
**Date**: 2026-12-05
**Origin**: remote received
**Source**: 2026-12-05-hokuto-comm-analysis-handover.md
**Received**: 2026-12-05

受領プロジェクト： HokutoConvert（フォルダ： `S:\Documents\Kilo_Commons\HokutoConvert`）

受領は次の形で、受領プロジェクトを --root で明示して行うこと：
`task_manager --root "S:\Documents\Kilo_Commons\HokutoConvert" receive --file "2026-12-05-hokuto-comm-analysis-handover.md"`

## 目的

通信処理本体の完了条件解析（主タスクファイル `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md`）を引き継ぎ、残件である §35 分を静的解析で実施し、結果を記録する。前任の作業では §35 の調査が途中で終わっており、§35 の記録はまだ存在しない。調査の途中経過は引き継がれていないため、§35 は最初から追うこと。あわせて、ユーザー判断済みの追加2件（入力線の次手の実施、ヒープ案B の正式採用の記録）も本タスクで実施する。実施内容は全5件である。

作業開始前にプロジェクトの `AGENTS.md` と主タスクファイルの §34 までを通読し、`docs/ai/current-task.tsv` の next_action を確認すること。本タスクの作業範囲は、§35 の静的解析と記録（主タスクファイルへの §35 追記と `docs/ai/current-task.tsv` の next_action 更新）、入力線の判断済み単点案の実施、ヒープ案B の決定記録への明記に限る。上記以外の実装変更が必要と判断した場合は、変更案を主タスクファイルに記録するところまでとし、実施は別タスクとする。

## 現在地（§34 までで確定済みの事実）

- 現在の壁：デモ再生後に通信処理の完了待ちで停止する。良い経路の run では pc=0x1e1a70、dma/gif は 53310 で凍結。thread2 の WaitSema(id=4)、thread4 の WaitSema(id=10) が絡む。
- status table の layout：entry base `0x3645D0`、stride 20 bytes。gate フィールドは BC=+0x00、C0=+0x04、C4=+0x08、CE=+0x12、CF=+0x13。request producer 側の絶対形は `0x3645BC + statusIndex * 20` 等で、statusIndex=1 の gate base は `0x3645D0`（dump の idx=01 に対応）。
- gate の初期 set path は静的に確定済み：activation loop は `sub_0029D060_0x29d060` 内の jump-in entry `0x29D1F0`（登録済み）。CF=0 の entry だけに BC=$a0、C0=$a1、C4=0、CE=0、CF=1 を書く。同じ path は RPC consume entry（`0x3652B0 + gp-0x78E0 * 124`）へ offset0=5、offset12=s1、offset16=low byte($a0) を書き、ReferSemaStatus 系の handshake へ進む。
- activation wrappers：`sub_0027F3C0`（$a0=3 で BC=3）、`sub_0027F3D0`（BC=1, C0=0）、`sub_0027F570`（caller の $a0/$a1 をそのまま使用）。
- request init 入口：`sub_00123020` の `0x1230EC` → `sub_0027F9B0` → 初回のみ `sub_00280B80` と `sub_0027F1F0` を呼ぶ。`sub_0027F1F0` は `sub_0027F3D0` を14回呼ぶため、request init 初回に BC=1 activation が実行される candidate は確定的。
- clear 側：`sub_0029D060` の通常入口は1件指定で全 gate を 0 にし、RPC queue へ command 6 相当の cancel を投入する。
- dump 整合：`scratch/status_gate_fields_r024.txt` で idx=01 以降は bc=01|02|03、cf=01 で、activation path の設計と矛盾しない。
- 最新 commit は `b798058`（status table gate 初期 set path の記録）。

## 実施内容（§35 として記録する3件）

1. **gp-0x78DC の active writer の特定**：generated direct writer としては `0x29DBF4` の clear（`sw $zero, -0x78DC($gp)`）しか確認できていない。indirect / library / host RPC queue 経由の set path を追跡し、guest RAM の gp-0x78DC へ 1 を立てる主体を特定する。host 側 `Kernel/Syscalls/RPC.cpp` の host 変数 `g_rpc_active_queue` 管理との関係も確認する。
2. **0x364510 の writer の特定**：生成コード `ps2_recompiled_functions_part_014.cpp:107627` の read しか確認できていない。direct writer を特定する。あわせて、status helper が 0x364510 非 0 時に `GetOtherData(0x364520, gp-0x78CC, 0x364490, 132)` 経路へ入る条件（確定済み）と、0x364510 が 0 の場合の経路との関係を確認する。
3. **RPC consume command 0x18 / request status 0x11 と IOP handler `0x00056734` の dispatch 接続の静的確定**：あわせて、現行 wall で request producer `sub_0029C340_0x29c340` がどの statusIndex で gate を通過し、どの request entry として消費されたかの対応づけ（status table 値と request produce/consume index の mapping）を整理する。

背景として、この停止の型（WaitSema で止まる、pump が回り続ける、status が遷移しない、決定的）は、IOP 側の完了が EE に届いていない失敗クラス（RPC server 不在、no-op/定数 stub、DMA 完了 callback 喪失、同期 RPC の順序競合）と一致する。EE 側 stub の戻り値と IOP 側実装の照合、完了 callback の発火経路の確認を意識すること。status `0x11` はゲーム側ライブラリ固有値であり、意味はゲームの逆アセンブルから読むこと。prio 1 スレッドについては、そのスレッド自体の状態（READY か WAIT か）を先に確認すること。

## 引き継ぎ時点の確定事項（§34 以降・主タスクファイル未記録）

以下は前任作業で確認済みだが、主タスクファイルにはまだ記録されていない。再調査は不要であり、§35 の前提として扱うこと。§35 へ記録する際に、これらの確定事項もあわせて取り込むこと。

- `gp = 0x304070`。`gp-0x78DC = 0x2FC794` の generated 直接アクセスは read `0x29DB1C` と clear `0x29DBF4` のみで、non-zero の直接 writer は未発見。
- `gp-0x78CC = 0x2FC7A4` の writer は特定済み：`sub_0029B640_0x29b640` が `0x29B724` で non-zero set、`0x29B698` で clear。read は status helper `sub_0029D9B0_0x29d9b0` の `0x29DA78` ほか。
- 完了経路 `sub_0029DAF0_0x29daf0` が gp-0x78DC を read/clear する。RPC consume table base は `0x3652B0`、stride 124、write cursor は gp-0x78E0、read cursor は gp-0x78E4。
- RPC consume command の writer は特定済み：command 7 = `sub_0029CE70`、2 = `sub_0029D6A0`、3 = `sub_0029D590`、0x16 = `sub_0029C060`、0x17 = `sub_0029BF40`、0x18 = `sub_0029BE20`。0x18 の writer `sub_0029BE20` は entry offset 0 へ 0x18、offset 4 へ 2、offset 8 へ gp-0x78EC の値を書き、gp-0x78E0 と gp-0x78EC（mod 0x7FFF）を進める。呼び出し元は `0x27EDE4` と `0x27EF24` で、RPC wrapper `sub_0027EDC0_0x27edc0` / `sub_0027EF10_0x27ef10` の内側とみられる。
- request status `0x11` の writer は `sub_0029C4C0_0x29c4c0`（request entry offset 0 へ 0x11）。request table base は `0x364A70 + gp-0x78D4 * 124`。producer `sub_0029C340_0x29c340` は gate byte（`0x3645CF` / `0x3645BC` + idx * 20）を確認して `sub_0029C4C0` を呼ぶが、RPC enqueue 経路 `sub_0027EDC0` を直接は呼ばない。
- status helper `sub_0029D9B0_0x29d9b0` の分岐は確定済み：gp-0x78C4 を進め、`func_106A30`（sceSifCheckStatRpc）で `0x364520` を確認し、`0x364510 == 0` なら copy/status-clear 経路（`func_11A548` 候補、dest `0x364540`、src `0x364490`、size 132）、非 0 なら `func_106388`（sceSifGetOtherData、引数 `0x364520`, gp-0x78CC, `0x364490`, 132）へ進む。
- host stub の対応は確定済み：`sub_00106388` = sceSifGetOtherData、`sub_00106A30` = sceSifCheckStatRpc、`sub_00106A70` = sceSifSetRpcQueue、`sub_00106B08` = sceSifRegisterRpc、`sub_00106BD8` = sceSifRemoveRpc、`sub_00106C70` = sceSifRemoveRpcQueue、`sub_00106650` = sceSifBindRpc。
- host 側の挙動も確認済み：SifCheckStatRpc は client 登録がなければ 0、あれば busy なら 1 を返す。sceSifGetOtherData は a1 を IOP source、a2 を EE destination としてコピーし、`PS2IopTransport::notifyTransfer`（GetOtherData）を呼ぶ。IOP 側 dispatch は `iop_rpc.cpp` の登録（server.function = gpr[6]、sid = gpr[5]、buffer = gpr[7]）に基づき、`IopRpcBridge::handleRpc` が `executeGuestFunction(server.function, ...)` を呼ぶ形である。
- 重要な未確定点：generated の consume command `0x18` が host の `RpcRequest.function = rpcNum = 0x18` と同一であることは未確認であり、ゲーム側の queue 値である可能性がある。この区別を §35 の実施内容3で確定させること。
- RPC client 初期化経路：`sub_0027EF40_0x27ef40` が gp-0x7ACC = 0 のときに client state を初期化し（gp-0x7ACC = 1、gp-0x7ABC への書き込み、gp-0x7AC8 = 0、gp-0x7AC0 = 0、`sub_0029C1C0` の呼び出し）、`sub_0027F9B0_0x27f9b0` の `0x27F9F8` から呼ばれる。
- `sub_0029B0D0_0x29b0d0` は status type/param による status-table lookup helper である。

## §35 の次の手順

1. `ps2_recompiled_functions_part_013.cpp` の `sub_0027EDC0`、`sub_0027EF10`、`sub_0027EE10`、`sub_0027EF40` の本体を通読し、`sub_0029BE20` / `sub_0029BF40` / `sub_0029C1C0` 呼び出しの前後条件と状態更新を確定する。
2. `sub_0027F9B0` の `0x27F9F8`（`jal func_27EF40`）周辺を通読し、request 初期化と RPC client 初期化の接続を確定する。
3. `func_27EDC0` の generated 呼び出し元を、request table（`0x364A70`、gp-0x78D4）と status table（`0x3645BC`、`0x3645CF`）に関わる文脈で検索し、status `0x11` の request が consume command `0x18` を実際に投入するかを確定する。
4. `sub_0029C1C0`、`sub_0029B640`、`sub_0029DD30`、`sub_0029DE78` を通読し、RPC bind/init の副作用と、gp-0x78DC / `0x364510` への indirect write の可能性を確定する。
5. host 側 `RPC.cpp`、`SIF.cpp`、`iop_rpc.cpp` と transport コードを検索し、gp-0x78DC / `0x364510` / RPC queue state を更新しうる guest RAM 書き込みを確定する。
6. 前任作業は手順1〜5の読み取り・検索の途中まで進んでいたが、新規の確定事項は記録されていない。上記の確定事項を前提に、手順の残りから再開すること。

## 制約（§35 の実施にあたって）

- `scratch/status_gate_fields_r024.txt` は既存の dump を再利用し、同じ status/gate fields の再取得は行わない。
- `docs/ai/current-task.tsv` は直接編集せず、`task_manager` 経由で更新する。
- 本タスクの §35 分は静的解析のみとし、新規の run / build / dump は行わない。

## 追加の実施内容（ユーザー判断済み）

4. **入力線の次手 (a) の実施**：タスクファイル `docs/ai/tasks/2026-12-04-input-line-controller-114.md` の記録に基づき、pad2 socket open / libpad 初期化の呼び出し経路へ観測点を入れ、Stage 0 の run（target-vblank 8000）で初期化がどこまで進むかを記録する。Stage 0 では baseline / scenario ともに pad consumer 痕跡が 0 件（`[input-diag:sio2_ctrl_start]` のみ 32 件）で、libpad 初期化の痕跡も出ていないことが確認済みである。結果は同タスクファイルへ記録する。本件はユーザー判断済みの単点案であり、target-vblank の延長は本タスクの範囲に含まない。
5. **ヒープ案B の正式採用の記録**：ヒープ案B を正式採用として確定し、その旨を `docs/ai/decisions/` の決定記録へ明記する。G1 恒久定数（`kGuestHeapHardLimit = 0x02000000`、`kAsyncCallbackStackFloorLimit = 0x01F00000`、`kDefaultGuestHeapEnd = 0x02000000`）の正典は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` であり、数値の変更は行わない。

## 実施条件（必須）

1. 変更前に現状態をコミットして保全すること。
2. 変更対象ファイルの差分が必要分のみで、内容が正しいことを確認すること。
3. 報告には「完了した件数／総数」と「すべて完了したかどうか」を表示すること。
4. 実施完了したら、報告ファイルを HokutoConvert の `reports/` へ作成し、push まで行うこと。報告ファイル名は `2026-12-05-hokuto-comm-analysis-handover-report.md` とする。

コミット／プッシュは自己判断で実行してよい。
