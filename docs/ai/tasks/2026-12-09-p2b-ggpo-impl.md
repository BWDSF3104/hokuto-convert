# P2b subsystem save/restore + GGPO integration (D3 resolution + rollback)

**Status**: 進行中
**Date**: 2026-12-09
**Next Action**: Stage 1 検証完了 (D1/D2/D4/STEP/DELTA PASS・D3 は仍 FAIL drift=3・B側ハッシュ baseline 一致 → RPC/SIF/audio 非乖離源): Stage 2 = VU state save/restore (VU1State + interpreter pipeline + m_vu0 確認) 実装 → D3 再検証 → 仍 NG なら IOP/mpeg

## 意図 / 背景

ユーザー決定（2026-12-09 11:55）: GGPO 実装を進める（P2-b を含む）。以前の g3 タスクの「P1-b/P1-c/P2-b 範囲外・GGPO 実装禁止」は superseded（current-task.tsv 行17・g3 タスクファイル更新済み）。

**目的**:
1. **P2-b**: サブシステム save/restore を実装し loadState がホストサブシステム状態を巻き戻せるようにして D3（mid-run save→restore→再実行一致）を解消。D3 は現状 FAIL（drift=3）: Branch B の resume run（600→660）がサブシステム（IOP CPU/scheduler・VU interpreter 内部・RPC/SIF ホスト・audio）を N+K 状態まで前進させるが、loadState は captured 状態（rdram/CPU/transient）のみ復元しサブシステムを巻き戻せない → 再実行が 60 フレーム先行状態から始まる → ram/ctx/sched 乖離（eeCycle 同一＝状態内容の乖離・タイミングではない）。設計書 §13.3 ギャップ表・§14.4:771。
2. **GGPO 統合**: frame-delay 2（§12.4）の rollback オンライン対戦。P2-b 依存（lossless rollback にサブシステム巻き戻しが必須）。

**段階進めの根拠**: 調査で IOP 部分は ps2xIOP 全体の完全エミュレータ状態 save/restore（IopEmulator::Impl = CPU/kernel/memory/CDVD/RPC/SPU2/SIO2 + HLE import 10モジュール + module manager・数週間規模 possibility）と判明。RPC/SIF/audio は単純（グローバル/POD・State.h/SIF.cpp/Audio.cpp）、VU は中程度（VU1State + パイプライン）。よって RPC/SIF/audio → VU → IOP（必要時）の順に進め、各段階で D3 を実行し完全 IOP 作業が実際に必要か経験的に判定する。

**完了条件**: D3 PASS + D1/D2/D4 determinism 維持 + rollback 動作検証 + 設計書/タスクファイル記録 + commit/push。

## 調査結果 / 変更内容

### Stage 1（RPC/SIF/audio）実装 2026-12-09

**変更ファイル（scratch/vendor_unified/PS2Recomp）**:
- `ps2xRuntime/include/runtime/ps2_subsystem_state.h`（新規）: `ps2_subsystem_state` namespace に POD ミラー構造体（RpcServerSnapshot/RpcClientSnapshot/RpcHostSnapshot、SifCmdHandlerSnapshot/SifHostSnapshot、AudioVoiceSnapshot/AudioBlockSnapshot/AudioStubSnapshot）+ `ps2_syscalls::captureRpcHostState/restoreRpcHostState`、`ps2_stubs::captureSifHostState/restoreSifHostState`、`ps2_stubs::captureAudioStubState/restoreAudioStubState` 宣言。デバッグ専用状態（SifRpcDebugEvent = `const char* op` 含む、SIF reg ログカウンタ）は意図的に除外。
- `Kernel/Syscalls/RPC.cpp`: capture/restore 定義（`resetRpcState` 直後・`ps2_syscalls` 内）。`g_rpc_mutex` 下で g_rpc_servers/clients（map コピー）+ nextId/packetIndex/serverIndex/activeQueue/initialized。
- `Kernel/Stubs/SIF.cpp`: capture/restore 定義（`resetSifState` 直後・`ps2_stubs` 内）。`g_sifDmaTransferMutex`（nextDmaTransferId）+ `g_sifCmdStateMutex`（regs/sregs/cmdHandlers/cmdBuffer/sysCmdBuffer/cmdInitialized）を resetSifState と同じ分割でロック。
- `Kernel/Stubs/Audio.cpp`: capture/restore 定義（`resetAudioStubState` 直後・`ps2_stubs` 内）。`g_audio_stub_mutex` 下で initialized + voiceTransfers[2] + blockTransfers[2] 要素コピー。
- `include/ps2_runtime.h`: `runtime/ps2_subsystem_state.h` include、GameState に `rpc`/`sif`/`audio` フィールド、`PS2_GAME_STATE_FIELDS` に `X(rpc) X(sif) X(audio)`、`SaveStatePartsHash` に `subsystem` 成分追加。
- `src/lib/ps2_runtime.cpp`: `saveStateRemainder` で captureRpcHostState/captureSifHostState/captureAudioStubState、`restoreStateExceptRdram` で restoreRpcHostState/restoreSifHostState/restoreAudioStubState、`computeSaveStatePartsHash` に subsystem 成分（map はソートキー順ハッシュ・audio は POD FNV）+ aggregate への fold、`[r011:state-parts]` に `saveSub=` 追加（EeScheduler.cpp）。
- `tools/analysis/r011_state_hash_compare.py`: `parts_savesub` の解釈ヒント追加。

**設計判断**:
- スナップショット型を独立ヘッダに置いた理由: ps2_runtime.h は ps2_syscalls.h/ps2_stubs.h/State.h を included しておらず（循環依存リスク）、GameState がコピー可能で stayed よリ POD ミラーが必要。capture/restore 定義は所有サブシステム TU に置き、匿名 namespace のグローバルへ non-qualified lookup で到達（3 ファイルとも匿名 namespace は reset 関数の手前で閉じてあり、capture/restore は直接 `ps2_syscalls`/`ps2_stubs` 直下 = 外部リンケージ確認済み）。
- parts hash: `[r011:state-hash]` の sched= は parts hash を fold しないため D1/D4 ハッシュ値は不変。`save=`（aggregate）のみ変化。DELTA は rdram dirty ページベースで不変想定。
- coverage check: `ggpo_hash_coverage_check.py` PASS（43 fields − 3 output = 40 = X-macro 40）。

**Build**: `p2b_stage1_build`（pid=18700、2026-12-09 11:42 頃開始、ログ `scratch/p2b_stage1_build.log`）。ps2_runtime.h 変更のためフルリビルド見込み（~13分）。ビルド前 exe: 2026-12-09 10:47:54 / 59,993,600 bytes。

**次の検証（ビルド完了後）**: D3（drift 減少＝PASS 判定）→ D1/D2/D4 維持確認 → DELTA（dirty_pages/delta_avg 不変確認）→ 新ベースライン記録 → scratch→vendor 同期 + commit/push。

## Verification

### Stage 1 検証 2026-12-09 12:55-12:58 JST（p2b_stage1_build exit:0・13分3秒・exe 12:54:48 / 60,011,008 bytes 実確認）

| 検査 | 結果 | 備考 |
|---|---|---|
| D1 (3×600) | **PASS** drift=0 | ハッシュ baseline と同一 |
| D2 (3 process×1000) | **DETERMINISTIC** ×2 | 新 `parts_savesub` 含む全成分一致 |
| D3 (3×600→660) | **FAIL** drift=3 | **B 側ハッシュが baseline（Stage 1 前）と完全一致**（A/B 両側・eeCycle 0xc15cff3c） |
| D4 (100×100) | **PASS** drift=0 | |
| STEP (3×100) | **PASS** drift=0 | |
| DELTA | **PASS** complete=1 divergent=0 dirty_pages=370 | delta_avg 565.36µs（baseline 597.97µs・noise 範囲） |
| coverage check | **PASS** | 43−3=40 = X-macro 40 |
| OVERHEAD | ratio 1.0239 | dirty tracking 2%・健全 |

**D3 未解消の解釈**: Branch B は loadState 後、GameState に無いサブシステム（VU interpreter・IOP emulator・mpeg stub）を 660 状態のまま再実行する。RPC/SIF/audio の巻き戻しは B 側ハッシュを変えなかった = 600-660 セグメント（MADRUSH 戦闘）では these subsystems が乖離源ではない（非活動 or 600/660 で等価）。**乖離源は VU および/または IOP（+mpeg stub 候補）**。

**Stage 2 へ**: VU state（VU1State レジスタ + interpreter パイプライン + m_vu0 確認）の save/restore 実装 → D3 再検証。仍 NG なら IOP/mpeg へ。GGPO rollback 的にも VU state は必須（VU1 madrush 使用確認済み #393）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
