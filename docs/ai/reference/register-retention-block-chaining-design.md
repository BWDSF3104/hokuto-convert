# guest レジスタのホスト側保持＋block chaining 一体設計

正典: 構造改善主線の設計調査（task 2026-12-19 §6.79-2/3・§6.82-B）。実装未着手・着手条件は ETW によるメモリ往復支配の実証（§6.82-A）。本書は調査記録であり、既定 ON 化・mainline 統合の判断を含まない。

## 現行構造の実態（コード実査・2026-12-21）

- `R5900Context.r[32]` は `__m128i`（32×16B・`ps2_runtime.h:69`）。`GPR_VEC`（`ps2_runtime_macros.h:1104`）は reg 0 なら `_mm_setzero_si128()`、それ以外は `ctx->r[reg]` のメモリ読込を毎回発行する。スカラ書き込みは `Ps2SetGprLow64`（read-modify-write の `_mm_move_sd`）を経由し、1 アクセス = メモリ往復＋部分書込み。
- 生成コード（live parts・pre-Phase-3 nolabelhit 基準・`docs/ai/tmp/reg_retention_static.py` 実測）: 関数 5,629・label 82,050・goto 110,599・GPR マクロアクセス 711,564 箇所。`runtime->` 呼出を含まない純粋関数は 352 件（6.3%）のみ。
- アクセス集中: r0 $zero 127,737（hardwired・保持対象外）、r2 $v0 114,491、r29 $sp 79,168、r3 $v1 69,088、r4 $a0 61,098、r31 $ra 54,197、r16 39,603、r5 35,940、r17 30,387。caller-saved 引数／戻り値と callee-saved 上位が支配的。
- 関数シグネチャは `void f(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime)`・入口は `switch (ctx->pc)` の resume ディスパッチ（`function_emitter.cpp:148-160`）。内部分岐は `goto label_`。

## 一体設計

### 1. block chaining（前提条件）

関数内の `goto label_` を静的後継優先順位（fall-through 優先・後方分岐のみ goto 維持）で直線化し、ブロック境界でのみ分岐する。直線化が liveness の長さを延ばし、レジスタ保持の効果を最大化する前提条件。resume 入口（`switch (ctx->pc)` の case）は goto 維持。単独効果は 0.1〜0.3ms/step 程度と推定（goto は予測可能で安価）。

### 2. レジスタ保持（block 単位）

関数単位ではなく**基本ブロック単位**で liveness 解析し、ブロック内のホット GPR をホストローカル（スカラ shadow `uint64_t`＋ベクタ shadow `__m128i`）に保持し、GPR マクロをローカル参照へ書き換える。純粋関数のみ 6.3% のため、ブロック単位が必須。

- spill 境界: (a) 関数入退、(b) `dispatchGuestBranch`／直接呼出、(c) ctx を読む runtime 呼出（syscall／stub／MMIO／checkpoint・Phase 6 の `bodyReadsPc` トークン走査を ctx 読者／書者判定へ拡張）、(d) 遅延スロット、(e) 例外。
- $zero は hardwired で保持しない（現行 `GPR_VEC` の reg 0 分岐と等価）。64bit 符号拡張セマンティクスは `Ps2SetGprLow64` と等価なローカル操作で再現する。
- 着手順: まず runtime 呼出を含まない純粋ブロックのスカラ保持 → ベクタ保持 → chaining の順。liveness 解析の入力は generator の既存 `ConstantRegisterState` 追跡パターンを流用可能。
- COP1（`f[32]` float 配列）は別フェーズ。GPR 保持と混ぜない。

### 3. リスクと等価性検証

spill 漏れ・checkpoint／例外時の ctx 陳腐化が主リスク。検証は (i) spill 規則の静的監査スクリプト（生成差分から「ctx 読取点直前の spill 完備」を機械確認）、(ii) 決定論ゲート（judge・同レシピ基準 mismatch=0）、(iii) pc 等価性監査（Phase 6 と同型）。

## 効果の前提

期待 0.5〜1.5ms/step は未実証の仮説。ETW（§6.82-A）でメモリ往復が step の何割を占めるかが出るまで着手しない。往復支配が確認されなければ本設計は後回しにし、block chaining 単独（0.1〜0.3ms）に縮小する。
