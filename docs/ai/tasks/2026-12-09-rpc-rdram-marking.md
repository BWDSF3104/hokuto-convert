# §14.4 marking follow-up: rpcCopyRdram/rpcZeroRdram＋RPC.cpp 構造体書きの rdram dirty marking 実装

**Status**: 完了
**Date**: 2026-12-09
**Next Action**: build 走行中（rpc_marking_build・pid 9568）→ DELTA＋D1/D2/D4 検証 → vendor 同期＋commit/push

## 意図 / 背景

ユーザー指示: 設計書 §14.4 に文書化された marking follow-up を実施する。rpcCopyRdram/rpcZeroRdram（実名 `rpcCopyToRdram`）＋RPC.cpp 構造体フィールド書き（SifRpcClientData/ServerData/DataQueue）の rdram dirty marking のみ。

- 背景: これらの RPC rdram 書き込み path は marking 外 → delta save がページを脱落しうる → production 戦闘窓（SIF RPC アクティブ）で GGPO rollback 破損のリスク。§14.4（ggpo-rollback-design.md:757）が follow-up として文書化（現行 demo B→N 窓では未発火・divergent=0）。
- 範囲外: GGPO 本体／D3・P2-b（サブシステム巻き戻し）／P1-a（延期）／P1-b・P1-c／jump-in／v1.1 per-vblank hook／PCSX2 実測。主線はメインセッション自身で実施（サブエージェント委任なし）。ランナーは .104 同時 1 本。

## 調査結果 / 変更内容

- **marking API**: `ps2MarkRdramDirty(uint32_t offset, uint32_t size)`（ps2_memory.h:88）— **境界ラップなし**（`last=(offset+size-1)>>12`・offset+size が PS2_RAM_SIZE 超で bitmap 越界）→ 呼び出し側クランプ必須（LibC.cpp の `room` パターン踏襲）。
- **スコープ確認**: `getMemPtr`（ps2_memory.h:186）＋ `ps2_runtime.h:30` が `runtime/ps2_memory.h` を include → Runtime.h（既に ps2TraceGuestRangeWrite=ps2_runtime.h:325 使用）＋RPC.cpp（getMemPtr 直接使用）の両方から ps2MarkRdramDirty＋PS2_RAM_SIZE（constexpr uint32_t・ps2_memory.h:27）到達可能。
- **Runtime.h**（編集元 scratch ツリー）: `rpcCopyToRdram`（:10）＋`rpcZeroRdram`（:46）のバイトループ直前に境界クランプ付き `ps2MarkRdramDirty(dst, min(clampedSize, room))` 追加（+12 行・純加算）。
- **RPC.cpp**: helper `markSifStructDirty(ptr, size)`（クランプ集約・anonymous namespace）＋ **call 13／サイト群 12**:
  - SifBindRpc: client（clientPtr）
  - SifCallRpc: client（clientPtr）＋server（serverPtr）
  - SifRegisterRpc: sd（sdPtr）＋queue（qd）＋cur（curPtr・ループ）＋cd（entry.first）
  - SifSetRpcQueue: qd（qdPtr）＋cur（curPtr・ループ）
  - SifRemoveRpcQueue: cur（curPtr・ループ）
  - SifRemoveRpc: qd（qdPtr）＋sd（sdPtr）［早期統合・branch1/loop 両方カバー］＋cur（curPtr・ループ）
  - SifBindRpc dummy server（:423-424 memset/sid）は **rpcAllocServerAddr→rpcZeroRdram でカバー済み**（同一呼び出し・slot が zero 時に marking・stride ≥ struct 不変）→ 個別 marking 省略。
- **網羅完結性**: grep 59 .match の構造体全フィールド代入が marking 対象。nested `client->hdr.*` は client 構造体範囲 marking で網羅。SifCallRpc finishCall（:685-854）は rpcCopy/ZeroRdram（Runtime.h marking）＋host map（g_rpc_clients＝rdram 外・debug event）のみで構造体直書きなし。
- 純加算: RPC.cpp +33 行 / -0 行・Runtime.h +12 行 / -0 行。編集元 scratch、検証後 vendor/unified へ同期。

## Verification

rpc_marking_build（incremental 12 ステップ・exit 0・36秒・exe 59,993,600 B・mtime 10:47:54・errors/warnings 0・C4819 0）＋ `ggpo_gap_verify.ps1` 全 8 セクション:

| 確認項目 | 結果 |
|---|---|
| DELTA completeness | **PASS** — complete=1・**divergent_pages=0**・live==recon=0xd2954ef982bfb723・dirty_pages=**370**（baseline 369 ＋1）・delta_avg=597.97µs ≤ budget 1667µs |
| D1（3×600） | **PASS** — drift=0・hash が baseline と byte 同一（ram=0xd2954ef982bfb723・eeCycle=2949179400） |
| D4（100×100） | **PASS** — drift=0・hash が baseline と byte 同一（ram=0x3a1f300ee7ee1cc0・eeCycle=491529900） |
| D2 | **DETERMINISTIC ×2** — 全 29 フィールド一致・fields_first_diff={} |
| 他セクション | STEP/D3/TIMING exit=0・OVERHEAD ratio=0.9775（≈0） |

- **結論: DELTA completeness PASS 維持（regression なし）・D1/D2/D4 determinism 維持**。
- dirty_pages +1（369→370）は RPC 書き込み path（pool／構造体）が marking で捕獲された結果 — marking が設計どおり機能。recon==live（completeness 維持）。delta_avg 551.66→597.97µs（＋1 ページ＋marking オブヘッド・budget 1667µs 以内）。
- **D3 は FAIL のまま（残留・P2-b）** — 本次 marking は D3（サブシステム巻き戻し）には関与しない・範囲外（ユーザー指示）。
- d2_c 記録 artifact: vblank=1200 の第12チェックポイント（d2_a/b は 11）— common_vblanks=11 一致・verdict DETERMINISTIC（記録バリエーション・determinism 回帰ではない。D1/D4 hash 同一）。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除 — `task_manager end` で完了済み（2026-12-09・Status 完了マーク同時）。
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合） — 該当なし（解決済み KI なし。本次 marking は予防的・demo divergent=0 のため tracked KI ではない）。
- [x] `backlog.md` の完了項目を削除（該当する場合） — 該当なし（backlog 関連項目なし）。
