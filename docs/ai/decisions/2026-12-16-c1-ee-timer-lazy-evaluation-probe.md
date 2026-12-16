# C1 真 batching: advanceEeTimers 遅延評価 probe 設計（2026-12-16・ユーザー承認項目1）

> **superseded（処遇）**: 本 file の「probe は既定化候補にしない・`PS2X_EE_TIMER_LAZY` 既定OFF・P1a drift 0 検証は moot」処遇は **`docs/ai/decisions/2026-12-16-c1-adoption-default-on.md`（2026-12-16 ユーザー adoption 決定）により supersede** された。決定論ゲートは Build 2 flush 機構（mask=31）で通過済み・既定ON adopted・P1a 検証は due 復活。乖離原因・probe 設計の経緯記録は本 file が依然正典。

承認範囲は項目1（C1 方向性＝真の batching）のみ。probe は env ゲート既定OFF。既定化は今回の承認範囲外（別判断）。他の判断待ち項目（周期checksum照合・NAT・post-combat独立検出・current-task.tsv手追加・probe計装保存/除去・hk_b.bin・.114 SSH）は未裁定のため本設計・実装に含めない。

## 背景・現状

- `PS2Memory::advanceEeTimers(eeCycles)`（ps2_memory.cpp:447）は 1 call で (a) IPU advance（`m_ipu.advance`＋`serviceIpuDma`）、(b) GIF FQC mask clear、(c) EE timer 4 本の counter 進行＋compare/overflow 割当（interruptMask 返却）を実行する。
- 呼び出しは `EeScheduler::advanceGuestCycles`（EeScheduler.cpp:1718）で dispatch/transfer 毎＝**~36,500 calls/frame**。各 call は tiny elapsed（最小 1 cycle）。
- 粒度変更（kGuestDispatchCycles）は calls を減らさない（call 数は guest の dispatch/transfer/backwards-edge 数で決定・機構解析済み 2026-12-15）。したがって真の削減は「1 call あたりの作業を減らす」 batching（遅延評価）でしかない。
- EE timer IRQ の dispatch 点は `processPendingEvents`（EeScheduler.cpp:3300）で、`m_pendingEeTimerInterrupts` を consume して `dispatchIrq(false, 9+timer)` する。つまり **IRQ は元々 checkpoint（processPendingEvents）で batch dispatch される**。advanceEeTimers は mask を set するだけ。

## 遅延評価の仕組み

- `advanceGuestCycles` では `advanceEeTimers` を呼ばず、経過 cycles を `m_pendingEeTimerCycles` に蓄積するだけにする。
- flush 点で `advanceEeTimers(m_pendingEeTimerCycles)` を実行し、返却 mask を `m_pendingEeTimerInterrupts` に OR して `m_pendingEeTimerCycles = 0` にする。
- 主 flush 点は `processPendingEvents` の冒頭（`m_pendingEeTimerInterrupts` 読み出しの直前）。これにより IRQ の dispatch 点と mask の値は従来と同一に保てる。

## ISR timing を変えない条件

1. flush は `processPendingEvents` の `m_pendingEeTimerInterrupts` 読み出し・dispatchIrq の**直前**に行う。mask は checkpoint で consume されるので、flush をここでやれば dispatch 点は不変。
2. checkpoint（processPendingEvents を呼ぶ頻度＝timeslice/checkpoint 境界）は従来 unchanged にする。flush を checkpoint より後ろに回すと IRQ が 1 checkpoint 以上遅れ ISR timing が変わる。
3. scheduler の sleep/deadline 計算（`cyclesUntilNextEeTimerInterrupt`・EeScheduler.cpp:3934）は flush 済 timer 状態から計算する。stale 状態だと deadline が過大になり checkpoint を跨いで IRQ を取りこぼすため、deadline 計算の参照点は flush を挟まない。
4. 条件 1〜3 を満たす限り、EE timer IRQ の発火 frame/set は probe OFF と同一。

## 遅延評価を強制的に flush しなければならないイベント

- `processPendingEvents`（checkpoint・IRQ dispatch 直前）。主 flush 点。
- state save の直前（serialize する timer 状態を最新化。stale を保存しない）。
- EE timer レジスタ（count/compare/mode）の guest MMIO read（stale count を guest に見せない）。
- step/frame 境界・shutdown・reset（run 末尾の未 flush 分を捨てる／resetEeTimers と整合）。

## state save/restore・rollback との相互作用

- **save**: flush してから serialize。否則 restore 側が stale timer を受領し、復元後の進行がずれる。
- **restore**: 復元後 `m_pendingEeTimerCycles = 0` にリセット。復元済み timer に蓄積分を二重加算しないため。
- **rollback**: GGPO rollback は state 復元＋再実行。save 前 flush＋restore 時 pending=0 により、rollback 後の timer 進行は従来と同一になる。
- 決定論ゲート（online 2seat・state hash・checksum）で rollback 整合を確認する。

## 決定論が壊れる経路（probe で検出・記録すべきもの）

- guest が flush 間に MMIO read で stale timer count を読む（read-flush 省略時）。→ read-flush が必要。実装では read-flush を省いた場合を既知の決定論破壊経路として記録。
- deadline/sleep が stale timer から計算し checkpoint を遅らせ IRQ が遅れる（条件 3 違反）。
- save/restore が pending を持ち越す（restore 時リセット漏れ）→ 二重加算。
- IPU/GIF advance の batching により GIF FQC clear・IPU DMA が checkpoint 間に stale になる。guest が IPU/GIF 状態を checkpoint 間に読んだ場合の挙動変化。probe では許容し、決定論ゲートで検出する。

## probe 実装（env `PS2X_EE_TIMER_LAZY=1`・既定OFF）

- `EeScheduler` に `m_pendingEeTimerCycles`（uint64・初期0）と cached bool `m_eeTimerLazy` を追加。
- `advanceGuestCycles`: lazy 時 `advanceEeTimers` を呼ばず `m_pendingEeTimerCycles += elapsed` のみ。timer mask 由来の `m_checkpointPending` set はスキップ（checkpoint は processPendingEvents 側が設定）。
- `processPendingEvents` 冒頭: lazy かつ pending≠0 なら flush（mask OR・pending=0）。
- 既定OFF では `if (m_eeTimerLazy)` 分岐 1 本のみで従来挙動 unchanged（蓄積も flush もせず従来どおり毎 call advanceEeTimers）。

## 検証計画

- **決定論ゲート**: online 2seat battle 区間。probe OFF 基準との比較・entry drift 0・checksum rate 1.0・entry gate MATCH。不通過時は既定化候補にせず原因・再現条件を記録。
- **性能A/B**: 同一 exe・同一 build 設定・同一 host・同一 env（probe ON/OFF のみ差）・同一到達区間。報告: advanceEeTimers calls/frame・時間・step 時間・end-to-end steady。目標 ~1.3ms/frame（~14%）削減に対する到達度を明示。probe dev exe の数値を判定 Release LTCG の数値として扱わない。
- **P1a**: ゲート通過・採用候補の場合のみ drift 0 検証を併記（既定化は行わずユーザー判断待ちとして報告）。

## C1 で目標（~1.3ms/frame・~14%）に届かなかった場合の次候補（既存計測から・新規heavy計測なし）

- **候補1: advanceEeTimers 内 IPU advance＋GIF FQC clear の追加 batching**。36,501 calls/frame の各 call が IPU advance（`m_ipu.advance`＋`serviceIpuDma`）＋GIF FQC clear を毎回実行。C1 の遅延評価は timer loop を batch するが IPU/GIF は flush 点でのみ batch。次 candidate として IPU/GIF をさらに遅延／間引く。見込み削減: calls 比例の IPU/GIF 時間（timer loop と同等オーダー・~0.5-1ms/frame 見込み）。決定論リスク: **中**（IPU DMA/GIF FQC timing が flush 点依存になり guest 読取とずれる経路あり・決定論ゲートで検出）。
- **候補2: saveState/rollback（GGPO save）スコープ縮小**。per-frame save は rollback 必須・dirty marking 917us/frame は online delta-save 必須で縮小不可。見込み削減: 限定的。決定論リスク: **高**（rollback 整合に直結）。非推奨。
- **候補3: dirty tracking（marking）917us/frame**。online では必須（delta-save）・シングル限定 OFF は online に効かない。削減不可。
- **結論**: 唯一の現実的な残削減は候補1（IPU/GIF batching・決定論リスク中・ゲート必須）。候補2/3 は online では削減不可または高リスクのため非推奨。

## ゲート結果（2026-12-16 09:00 JST・c1_gate_1・**FAIL**）

**実行**: Release LTCG 判定 exe（c1_lazy_1_build 成果物・manifest `9ae05839dcd3cd99`・flagcheck PASS）で probe OFF 基準→ON を逐次 run（VS2P 2seat・csSync ON・asset_4400_vs2p_p2.bin LOAD 4400・mash・target 22000・両 run `PS2X_SAVE_PROFILE=1`・`docs/ai/tmp/c1_gate_run_both.ps1`）。wall: OFF 258s／ON 236s。ログ: `scratch\c1gate_{off,on}_seat{1,2}_err.log`。

**run 内決定論（各自 seat1 vs seat2）**: 両 run **PASS** — OFF: drift=0・rate=1.0000（common=16496・diff=0）・gate MATCH `0x15adf9999b186a51`。ON: drift=0・rate=1.0000（common=16496）・gate MATCH `0xd6d1716f2f2e07e7`。

**cross-run（OFF vs ON・`c1_crossrun_checksum_compare.py`）**: **FAIL** — seat1/seat2 とも common=16496・matched=0・**rate=0.000000**（frame=0 から全点乖離: off=`9cd0f3401e7e5322` on=`8dd231895f4c7024`）。entry frame は両 run とも 5505（同一）。gate hash は OFF=`0x15adf9999b186a51`／ON=`0xd6d1716f2f2e07e7`（相違）。

**対照（probe 起因の確定根拠）**: OFF run の gate hash `0x15adf9999b186a51` はSAVE_PROFILE 有無の異なる過去 run（vs2pv_scenetrace）と**同一** → 本構成は cross-run 再現可能（SAVE_PROFILE は state に影響なし）。乖離は **probe ON でのみ発生** → probe が guest state を非透明に変更している。

**実装確認（破壊経路の同定）**: probe 実装の flush 点は `processPendingEvents` 冒頭（EeScheduler.cpp:3325-3330）＋蓄積（1734-1738）＋reset 2箇所（496/836）のみ。**EE timer MMIO read での read-flush は未実装**（grep で確認）。これは本設計文書 §「決定論が壊れる経路」が事前に列挙した既知経路（「guest が flush 間に MMIO read で stale timer count を読む（read-flush 省略時）。→ read-flush が必要」）と一致。設計が許容と明記した IPU/GIF stale（§同・「probe では許容し、決定論ゲートで検出する」）も候補。乖離が timer count read 由来か IPU/GIF 由来かの切り分けは未実施（推測と明記・要追跡検証）。

**性能A/B（参考・gate FAIL のため採用不可）**:

| 指標 | probe OFF | probe ON | 差 |
|---|---|---|---|
| advanceEeTimers calls（run 全体） | 751,817,642 | 2,537,131 | **-99.66%** |
| advanceEeTimers calls/save（battle・calls_per_save） | 38,343 | 137 | **-99.6%** |
| advanceEeTimers avg_ns/call（total・ipu/gif/loop） | 61（25/17/19） | 156（66/35/54） | ×2.56（call 減で単価増） |
| advanceEeTimers 時間推算（calls×avg_ns） | ~45.9s | ~0.40s | **-99.1%（~2.06ms/frame→~0.02ms/frame・22000 frame 正規化）** |
| advanceGuestCycles calls（対照・不変のはず） | 751,817,642 | 753,040,947 | +0.16%（実質不変・batching は timer 側のみ） |
| wall（22000 frame・2seat） | 258s（~11.7ms/frame） | 236s（~10.7ms/frame） | **-8.5%（~1.0ms/frame）** |
| saveDelta avg_us / saveFull avg_us | 1068 / 4132 | 1108 / 4321 | +40 / +189（probe 多少の save コスト増） |

- 解釈: **batching 効果自体は実在し・カウンタレベルでは目標（~1.3ms/frame）を大きく超過**（推算 ~2.06ms/frame 削減）。ただし wall 実測削減は ~1.0ms/frame で目標未達 — 原因候補: (a) 2seat 同期ペーシング（wall は peer 律速で host 計算削減が 1:1 反映されない）、(b) SAVE_PROFILE=1 による save overhead 両run共通（絶対値 inflate・比較は内部整合）、(c) avg_ns 推算のoverstate。counter 推算と wall のギャップは精密分解未実施（推測）。
- **決定論 FAIL のため数値はいずれも採用不可（参考記録）**。

**処遇（設計文档 §検証計画・ユーザー指示準拠）**:
- probe は**既定化候補にしない**。`PS2X_EE_TIMER_LAZY` は既定OFFのまま（env opt-in のみ・package は env OFF）。
- **P1a drift 0 検証は moot**（ゲート不通過→採用候補になし）。
- 再現条件: 上記「実行」項どおり（exe manifest・run 構成・ツール・ログパス）。
- 次候補の扱い: 候補1（IPU/GIF batching）は**同じ決定論リスク類**（flush 点依存の stale 状態を guest が読む経路）。本次の FAIL は「timer batching でさえ read-flush なしでは state 非透明」を実証したため、候補1 も read-flush＋IPU/GIF 状態同期を flush 対象に included しないと同型 FAIL が予測される（that inclusion は削減効果を食うため、**C1 系統の真相念はユーザー判断**・自己判断で進めない）。候補2/3 は従来どおり非推奨。