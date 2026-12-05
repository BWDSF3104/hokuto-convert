# KI-20261205-32: host RPC 固定プールがゲーム arena と重複し descriptor が上書きされる

**Status**: 未解決・非 blocker
**Date**: 2026-12-05

## Symptom

host 側の中核固定プール（`ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/State.h:245-260`）:

- packet pool `0x1F00000`（64KB・packet 64B）
- server pool `0x1F10000`（64KB・stride 0x80・512 slot）
- TLS pool `0x1F20000`（64KB）
- bootmode pool `0x1F30000`（4KB）

いずれもゲーム側 24MB arena `[0x8CB140, 0x1FCB140)`（gp_watch: allocator `3088d0=0x8cb140` / `3088d4=0x1fcb140` / `3088d8=0x1700000`）の内側にある。ゲーム側 allocator（func_11F210）はこの領域を自領域として割り当てて書き込むため、host プール内容与えに上書きが入る。

## Evidence

- r018 wall（`apply_2165f0_fullenv_run` 終端・vblank=166348・`scratch/r018_stall_dump_main_fullenv_2165f0`）: server descriptor `0x1F10200`（slot 4・bound client 0x3873C0 の `client->server`）の sid/func/buf/cfunc/cbuf/size2 がゲームデータで上書き済み（sid=0x3B01120A / func=0x47044009 / buf=0xBBB15F05 / cfunc=0x000101FF / cbuf=0x9BAAABB1 / size2=0x18888887）。
- 一方 host 書き込みフィールド（size=0x58 / client=0x3873C0 / rpc_number=0x1A）は無傷 — host が毎 SifCallRpc で書き直すため。
- r024 wall（退行 run 終端・vblank=12430）では同一 descriptor が無傷（sid=0x01010101 / func=0）→ 上書きはゲーム実行中（vblank 12430 と 166348 の間）に発生。
- 検出経路: §35 の dispatch 接続確認（主タスクファイル `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md` その35 副次発見）。

## Impact

- RPC dispatch への実影響は**なし**: SifCallRpc / IopRpcBridge::handleRpc は host 側 `g_rpc_clients` / `g_rpc_servers` と IOP bridge の `m_servers[sid]`（sid=0x1010101・function=0x00056734）を使用し、guest descriptor の sid/func を参照しない。かつ `serverDispatchPolicy=Suppress`（bridge 処理済み）により不正 func の EE 側 dispatch も防がれる。r018 wall 時点で RPC 1265 件完了・allocFailCount=0・全 queue drained。
- ただし packet pool（RPC パケットデータ）・TLS pool（スレッドローカルストレージ）・bootmode pool も同じく arena 内 → 潜在的上書きリスク。観測された破損はないが、RPC / TLS 挙動の微妙な破損の原因になりうる。

## Workaround

- なし（破損未観測）。RPC / TLS 関連の異常挙動を調査する際、プール領域（0x1F00000-0x1F31000）の上書きを疑う。

## Future fix candidate

- host 固定プールをゲーム arena 外へ移すか、host heap 側（`allocateGuestBlockLocked`）で予約する。プールアドレスの変更は SifBindRpc / SifCallRpc / packet 確保の全経路に影響するため、別検証（state hash 比較 + RPC 完走確認）を要する。実装は別タスク。