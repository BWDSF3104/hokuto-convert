# PS2Recomp dispatch 改善の追加調査

**Status**: 進行中（diag106 candidate 0x1ff3e0 runtime confirmed、diag107 build実行中、remote diag104 queued）
**Next Action**: diag107 final PCでterminal blocker進行とFPS窓変化を判定。0x1ff3d0/0x1fb000/0x1fa030はruntime evidence待ち。
**Date**: 2026-11-30
**Origin**: remote received
**Source**: 2026-11-30-ps2recomp-dispatch-additional-investigation.md
**Received**: 2026-11-30

Source: https://chatgpt.com/s/t_6b0d1a3597b48191978224c8bbe24149

## Summary

すでに実施中・準備済みの調査を除くと、残るのは主に実行時に未登録PCを自動的に処理する仕組みの新規開発。

## 除外するもの

- Ghidraの関数マップとPS2Recompの比較: 実施済み
- 静的pointer scanによる880候補の抽出: 実施済み
- 候補の証拠分類・順位付け: 実装済み
- runtime観測に基づく個別登録: R004で継続中
- Ghidra mapを使ったscratch再コンパイル: 既存タスクに予定済み
- PS2Recomp・PCSX2の方式比較: 基礎調査済み

## 新規に取り組むべき項目

1. 実行可能コード全体のentryを網羅的に生成する
   - 実行時に発見した候補だけを登録するのではなく、ELFの実行可能領域を解析し、有効な基本ブロック開始位置を事前に網羅して生成する方式。
   - Ghidra関数入口だけでなく、関数内部の基本ブロックも対象。
   - 既存のPS2Recomp静的生成方式を維持でき、JIT導入前に試す価値がある。
   - ただし生成量とビルド時間が大幅に増える可能性があるため、小規模実証が必要。

2. 実行時の共通PC解決機構を新設する
   - `hasFunction()` と `lookupFunction()` を分離して使う構造を改め、全実行経路共通の `resolveExecutionTarget(PC)` を検討する。
   - 静的生成済みコード、動的生成済みキャッシュ、未生成の有効コード、無効PCを分離する。
   - EE Scheduler、JALR/JR、割り込み、DMA、VSync callback、非同期 callback で共通化する。

3. 未登録PCのインタープリターfallback
   - 静的entry生成で拾えなかった有効PCをその場で解釈実行する方式。
   - R5900レジスタ、分岐遅延スロット、例外、HI/LO、128bitレジスタなどの意味論を再現する必要がある。
   - 未対応命令を黙って通さず正確に検出できる設計が必要。

4. 実行時JITとコードキャッシュ
   - 未登録PC到達時にゲスト命令からホストコードを生成し、キャッシュする方式。
   - インタープリターは低頻度・未対応部分のfallbackに限定し、頻出ブロックはJIT化する。
   - 現行PS2RecompのC++ソース出力方式をそのまま実行時JITへ転用するのは難しい。LLVM ORC等、または独自ホストコード生成器が必要。

5. 動的コードのキャッシュ無効化
   - 実行中コードのロード・変更を追跡し、該当JITキャッシュを無効化する仕組み。
   - JIT実装と同時に設計すべきで、後付けでは危険。

## 推奨優先順位

1. 実行可能コード全体のentry網羅生成
2. 共通PC解決機構の設計・実装
3. インタープリターfallback
4. 動的JIT・コードキャッシュ
5. JITキャッシュ無効化・整合性管理

## Local investigation direction

- 現行 candidate loop の補助として「entry網羅生成」がどれだけ有効かを scratch で小規模評価する。
- mainline vendor / runtime / JIT 実装は行わず、まず生成候補数、重複数、ビルド時間、実行時未登録PC解消率を測る。

## 調査進捗（2026-11-30 runner待機中）

- 静的 entry candidate の全件数は `880`、現行 scratch register 反映後の未登録 audit 件数は `870`。
- 全 870 件を一括 entry 化すると generated edits / register table lines が大幅増加し、wrong prologue 登録やビルド時間増大のリスクが高い。
- 代わりに、runtime confirmed blocker と同一 block / 同一 dispatch lineage の small batch が有効かを測る。
- 実施例: `0x239e50` blocker の同一 block `0x239440-0x23a860` 内で region ranker が出した `0x23a780`, `0x23a810`, `0x23a1e0`, `0x23a410`, `0x23a850` の 5 件を scratch apply し、raw audit PASS。
- 現行 `diag97_fast_239e50_run` にはこの batch を反映しない。次 build で runtime blocker 数・scheduler 到達 PC・ビルド時間差を見る。
- 次の評価基準:
  - `harvest candidate_count` が runtime confirmed 1 件から増えるか減るか。
  - `last_pc` が前回より後方へ進むか。
  - `DETERMINISTIC` が保たれるか。
  - boot probe 4段階が PASSするか。
  - fast build 時間が有意に増えないか。

## 調査進捗（2026-11-30 diag101 / remote diag99 回収後）

- `diag101` 最終 PC は `0x1ff9a0`。`0x246780` 等の同一 block batch より、`0x1faaff0` block 内の `0x1ff990` / `0x1ff950` / `0x1fb000` 等が高い。
- `diag101` candidate は runtime confirmed `A` 1 件のみ。同一 family の静的候補は scheduler handle probe には現れるが runtime confirmed ではないため一括 apply しない。
- remote `relay_run_fps_diag99` は remote profile 内では `relay_run_fps_2` と state compare `DETERMINISTIC`。しかし local fast chain とは scheduler vblank100 段階から分岐するため、remote FPS は remote profile内の比較に限定する。
- remote diag99 最終 PC は `0x1ffb70` で、remote build 反映時点は local diag98/diag99 chain相当。remote diag101 を candidate `0x1ff9a0` 適用後の current scratch で送信済み。次 remote run で remote profile内の FPS 推移を測る。

## 静的 review: 0x1ff9a0 同一 block の次候補

- `diag101` final scheduler handle probe:
  - `s4primary_hnd[0x68+0x0]=0x1ff9a0` (runtime confirmed, apply済み)
  - `+0x4=0x1ff990` (static candidate, 未登録, 生成コードは `jr $ra` 入口)
  - `+0x8=0x1ff950` (static candidate, 未登録, direct callees `0x122cd0` / `0x20d340` 登録済み)
  - `+0xc=0x1ff920` (generated case/labelあり、register済み)
- `0x1fb000`:
  - static candidate 未登録。
  - direct callees `0x122cd0`, `0x20d340`, `0x205a00`, `0x124ca0`, `0x280e50`, `0x204410`, `0x26da60`, `0x26d890` は登録済み。
  - region rankerでは同一 block高順位だが、runtime confirmedではないため個別apply保留。
- state compare evidence:
  - diag98 vs diag101 deterministic。candidate apply後のterminal blocker移動はあるが、sampled `vblank100..13600` 状態は不変。
  - したがって候補 apply がFPS窓へ効いたかどうかは terminal blocker進行とは独立に、次runで `vblank` 進行が13600以降へ続くかを見るまで判定できない。

## 静的示唆から runtime昇格した例

- `diag101` scheduler handle probeで `+4=0x1ff990` を示唆。
- `diag102` final blockerは `0x1ff990` になり、harvest/evidenceで `classification=A` / `runtime_confirmed=True` へ昇格。
- これにより、同一 object handler table上の次スタブ候補を scheduler handle probeから推定できる可能性が強まった。ただし applyは runtime confirmed後の個別反映を維持する。
- `diag103` final blockerは `0x1ff950`。静的reviewで示唆していた `0x1ff950` が runtime confirmed Aへ昇格した。
- 進行順: `0x1ff9a0` -> `0x1ff990` -> `0x1ff950`。同一 object handler table上の候補が scheduler handle probe順に runtime確認されている。

## diag104 runtime昇格と次候補

- `diag104` final blockerは `0x1ff5a0`。harvest/evidenceで `classification=A` / `runtime_confirmed=True` へ昇格。
- 進行順は `0x1ff9a0` -> `0x1ff990` -> `0x1ff950` -> `0x1ff5a0`。
- `diag104` scheduler handle probeでは primary object `0xab1adc` の handler table `+0x68` に `0x1ff5a0`, `0x1ff4a0`, `0x1ff3e0`, `0x1ff3d0` が Read OK。
- `0x1ff4a0`, `0x1ff3e0`, `0x1ff3d0` は静的候補として強いが、`diag105` final PCまたは runtime target evidenceが出るまで applyしない。
- `0x1fb000` は static high候補として残るが、diag104 runtime chainでは `0x1ff5a0` が選ばれた。次runで `0x1ff4a0` 系が進まない場合は再評価する。

## diag105 runtime昇格と次候補

- `diag105` final blockerは `0x1ff4a0`。harvest/evidenceで `classification=A` / `runtime_confirmed=True` へ昇格。
- 進行順は `0x1ff9a0` -> `0x1ff990` -> `0x1ff950` -> `0x1ff5a0` -> `0x1ff4a0`。
- `0x1ff4a0` direct callees `0x122cd0`, `0x20d340`, `0x20d260`, `0x20cdd0`, `0x28eb00`, `0x20cdc0`, `0x1b6010` は登録済み。
- `diag105` scheduler handle probeでは primary object `0x68` fieldが `0x0` / `POINTER_ZERO`。次候補は静的 table probe だけでは確定できず、diag106 final PC evidenceが必要。
- static候補 `0x1ff3e0`, `0x1ff3d0`, `0x1fb000` は保持するが、applyは runtime confirmed 後の個別反映に限る。

## runner待機中の static candidate ranker（diag106向け）

- 出力: `scratch/r004_region_candidate_rank_1ff4a0.txt`
- target range: `0x1fa000-0x200220`
- anchor: `0x1ff4a0`
- runtime evidence files: diag102/diag103/diag104/diag105
- unregistered top候補:
  - `0x1ff3e0`: anchor距離 `0xc0`, Ghidra overlapあり。generated direct callees `0x122cd0`, `0x20d340`, `0x20d290`, `0x205c90` register済み。
  - `0x1fa030`: anchor距離 `0x30`, Ghidra overlapあり。generated direct callees `0x122cd0` register済み。
  - `0x1ff370`, `0x1ff310`, `0x1ff2d0`, `0x1fa1f0`: 同一 block内の距離候補。
  - `0x1ff3d0`: anchor距離 `0xd0`, Ghidra overlapなし、generated codeは `jr $ra` 入口。
- 意味: diag106 実行中に「次に apply する候補」を待つだけで無駄にしないため、候補順だけ事前に準備する。applyは diag106 runtime confirmed 候補に限定する。

## diag106 runtime昇格と次候補

- `diag106` final blockerは `0x1ff3e0`。harvest/evidenceで `classification=A` / `runtime_confirmed=True` へ昇格。
- 進行順は `0x1ff9a0` -> `0x1ff990` -> `0x1ff950` -> `0x1ff5a0` -> `0x1ff4a0` -> `0x1ff3e0`。
- runner待機中の static ranker top候補 `0x1ff3e0` が runtime confirmed になった。
- `0x1ff3e0` direct callees `0x122cd0`, `0x20d340`, `0x20d290`, `0x205c90`, `0x20bb30` は登録済み。
- 次候補の静的最有力は `0x1ff3d0`。`0x1ff3d0` は generated code上 `jr $ra` 入口のleaf候補。applyは runtime evidence待ち。
- `0x1fa030`, `0x1ff370`, `0x1ff310`, `0x1ff2d0`, `0x1fa1f0`, `0x1fb000` は候補池に残すが、terminal blockerが同一 object handler table系統から外れない限り一括applyしない。
