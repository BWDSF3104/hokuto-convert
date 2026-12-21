# レジスタ保持設計案（liveness 前倒し結果からの落とし込み）

正典: `docs/ai/reference/register-retention-block-chaining-design.md`（一体設計・前提条件）を補う実装設計案。task 2026-12-19 §6.99（PERF_PC_TIME 帰属）・§6.100（load dirty ゲート）。実装開始・設計確定は判断点。本書は調査・設計材料であり、既定化・mainline 統合の判断を含まない。

## 帰属の前提（§6.99 実測・vendor `2f7e79b`／generated `d3641cfe`）

- dispatch 機構は sample あたり 80.1ns で支配的でない。step の支配は guest 処理そのもの。
- exclusive の約 72% が `0x261xxx` クラスタ（`sub_00261470_0x261470` の resume エントリ `0x261490` 49.0%・`0x261690` 13.3%・`0x2617f0` 9.9%）に集中。
- `0x2920a0`（`sub_002920A0`）は 80,330 samples の高頻度・短処理（127 行・GPR 読み 8／書き 7）。コストは入口 overhead で、保持より直接呼び出し・入口軽量化の対象。

## `sub_00261470` の実態（静的解析・`docs/ai/tmp/analyze_function.py`）

- 4,723 行・86 labels・102 goto（distinct 目標 86・ホットループ無し）・FP 行 595（noinline 妥当）。
- GPR: 読み 946／書き 434（読み過多）。上位読み: r29 $sp 232・r16 136・r20 118・r18 64・r3 56・r2 56・r19 48・r4 43。書きは r3 56・r31 42・r16 42・r18 40・r4 36・r19 30・r5 30・r29 28。
- runtime 呼出 85 件（`eeCheckpointDue` 42・`dispatchGuestBranch` 15・他 28）。直接呼び出しは `sub_0026DA60`／`sub_00262750` のみ（各 14 回）。
- 判定: **レジスタ保持が効く**（読み過多の小集合レジスタが runtime 呼出を跨いで生きている）。**block chaining の効果は限定的**（goto が散在しホットループ無し・直線化の長さ延長効果は小さい）。

## liveness 前倒し結果（`docs/ai/tmp/call_liveness_analysis.py`・生成 parts 全体）

- GPR アクセス 583,751・runtime 呼出 79,508。call 後 window で「次 write 前の read」＝call 前値の live-across: `eeCheckpointDue` 0.34/call・`dispatchGuestBranch` 1.19/call・他 runtime 3.02/call。
- 他 runtime の live-across は r29 $sp 30,179・r16 18,552・r2 17,936・r17 15,963 支配（syscall/stub は $sp・callee-saved を触る）。
- 留保: 線形順序のみで goto 経路は未考慮（過大／過小の方向は未確定）。詰め方は §「検証」参照。

## 設計案

### shadow 保持するレジスタ集合

- 対象: GPR r1〜r31（$zero は hardwired・除外）。実効的には読み頻度の高い r2/r3/r4/r5/r16〜r21/r29/r31 が支配的（全体アクセス上位: r2 114,491・r29 79,168・r3 69,088・r4 61,098・r31 54,197）。
- 保持形式: スカラ shadow `uint64_t`（low64 書き込みは `Ps2SetGprLow64` と等価な read-modify-write をローカルで再現）＋ベクタ shadow `__m128i`（`GPR_VEC` 全体読み）。関数入口で shadow を ctx からロード、出口で dirty レジスタだけ書き戻す。

### spill 条件

- **spill 必須**: GPR を読む他 runtime 呼出（syscall／stub／MMIO）の直前（shadow → ctx 全 dirty 書き戻し）。`$sp`・callee-saved は他呼出が触るため特に必須。
- **spill 不要**: `dispatchGuestBranch`／`eeCheckpointDue`（pc のみ読む）・直接呼び出し（callee は shadow を共有しないため、直接呼び出しの前後で spill は不要 — callee は自前の shadow を入口でロードする）。
- **例外**: 関数入退・checkpoint 復帰（`switch (ctx->pc)` の case 入口で shadow 再ロード）・例外／停止要求チェック。
- Phase 6 の `bodyReadsPc` トークン走査を ctx 読者／書者判定へ拡張し、runtime 呼出の分類を機械化する。

### 生成器変更範囲

- `function_emitter.cpp`: 関数プロローグ／resume case 直後に shadow ロード、出口・spill 点に書き戻しを挿入。GPR マクロを shadow 参照へ書き換える変換は generator 内（後処理 transform ではない）で実装し、再生成で一貫させる。
- `ps2_runtime_macros.h`: shadow 版の `GPR_VEC`／`SET_GPR_*` ヘルパを追加（既存マクロは非保持経路として残す）。
- 対象はまず `sub_00261470` 系のホット関数群から段階導入し、決定論ゲートを毎段階通す。

### 決定論ゲート条件

- judge・同レシピ（無入力・StateLoadAt 4400・target 8500）で seat 間 checksum mismatch=0（基準: §6.99 の perfc run・§6.103 の default verify）。
- spill 規則の静的監査スクリプト（生成差分から「ctx 読取点直前の spill 完備」を機械確認）。
- 性能判定は step p50/p95（M0 基準: 既定 `d3641cfe`・p50 7,078/7,086µs・p95 9,729/9,661µs・§6.103）との比較。効果が 0.1ms 未満なら保留。

## 検証（留保の詰め方・実施済み）

- `sub_00261470` 限定 CFG backward liveness（`docs/ai/tmp/cfg_liveness_261470.py`・87 blocks・146 edges）: live-across 合計 CFG 772 vs 線形 656（**差 15.0%・20% 未満**）→ **全体規模の見積もりは線形で十分**。
- ただし呼出種別内訳は CFG のみが正確: `eeCheckpointDue` は CFG 346 vs 線形 60（線形は連続 call 間の短い window で過小評価）、`other` は CFG 232 vs 線形 428（線形は goto で到達不能な read を含む過大評価）、`dispatchGuestBranch` は 194 vs 168。**spill 点の設計は CFG 版を標準**とし、線形版は全体規模の概算に限定する。
- 実測裏付け: `PS2X_PERF_PC_TIME` の `0x261490` exclusive 49.0% は shadow 保持の上限見積もりの母数として使う（保持が消せるのはメモリ往復分のみで、演算そのものは残る）。
