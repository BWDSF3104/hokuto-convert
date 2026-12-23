# materialize 境界棚卸し（生成器レベル pilot の前段・2026-12-23・調査のみ）

現行 live（`c2020f65…`）の生成コード（17 parts・5,599 関数）で、ローカル保持（GPR 常駐＋`pc_local`）を解除して ctx へ書き戻す必要がある境界の出現箇所と、spill/reload 挿入点の案を実ソースから棚卸ししたもの。計数: `docs/ai/tmp/boundary_inventory.py`。

## 境界ごとの出現箇所

| 境界 | 出現箇所（生成コード） | 関数数 | 挿入点の案 |
|---|---|---:|---|
| 外部 call（`runtime->*`・純クエリ除く） | `handleSyscall` 167・`handleBreak` 44・`Store32` 9・`Load32` 23・`Load8` 7・`SignalException` 4・`clearLLBit` 4・`handleTrap` 1・`vu0StartMicroProgram` 1（計 260 箇所） | 104 | 呼び出し前に `ctx->pc = pc_local`＋**全量 spill**、呼び出し後に `pc_local = ctx->pc`＋全量 reload（`handleSyscall` 等の handler は `ctx->r[]` を読む（`ps2_runtime.cpp:3255` の `getRegU32(ctx, 3)` 等）ため、live-out のみでは不十分。後段変換の `apply_gpr_shadow.py` は direct call のみ spill する既存ギャップであり、生成器設計では全量 spill で解消する） |
| dispatch | `runtime->dispatchGuestBranch` 7,334 箇所 | 5,261 | 呼び出し前に `ctx->pc = pc_local`＋live-out spill（dispatch 後の再入は entry switch で `pc_local` を初期化するため、後 reload は不要） |
| interrupt | 生成コードに独立した interrupt 境界はない。`cop0_translator.cpp:155,157` は `ctx->cop0_status` の IE ビット操作のみ。割り込み処理は `eeCheckpointDue`（safe point）でゲストを止め、host 側の scheduler が処理する | — | `eeCheckpointDue` の return 経路（下記「停止」）で materialize すれば十分 |
| 再入 | entry `switch (ctx->pc)` 4,359 箇所（1 関数 1 箇所） | 4,359 | switch 終了直後に `pc_local = ctx->pc` で初期化。ラベル直後には `Ps2ShadowLoad` ガード（`shadowLoaded` フラグで 1 回だけ実ロード） |
| save/load | 生成コード内に境界はない。save/load は host 側でゲストが safe point（関数 return・dispatch）で停止した状態の ctx スナップショット | — | 関数 return・dispatch で materialize していれば ctx は常に正本。save/load 専用の挿入点は不要 |
| 停止 | `runtime->isStopRequested()`／`ctx->pc == 0u` チェック 34,808 箇所（`eeCheckpointDue` の `if (...) { return; }` 形式を含む） | 3,877 | return 前に `ctx->pc = pc_local`＋全量 spill（`return` の直前に挿入） |
| checkpoint（safe point） | `eeCheckpointDue` 37,097 箇所 | 4,027 | 純クエリのため pc 同期は不要。return 経路のみで materialize（`{ return; }` インライン形は行頭に同期を挿入） |
| direct call（連結対象） | 生成関数への直接呼び出し 35,053 箇所 | — | 構成 C の連結対象: callee の命令列を展開し、callee の return を `goto done;` に置換。callee の境界（外部 call・dispatch・return）は callee 側の materialize を維持 |

## 挿入点の設計原則

- **GPR 常駐**: `shadow[32]` を関数ローカルに保持し、direct call 前に live-out マスクで spill、呼び出し後全量 reload、return 前に全量 spill（`apply_gpr_shadow.py` と同一規則）。
- **PC ローカル**: `pc_local` を関数ローカルに保持し、entry switch 終了直後に初期化。外部 call・dispatch・return の直前に `ctx->pc = pc_local`、外部 call・dispatch の直後に `pc_local = ctx->pc`（`apply_pc_shadow.py` と同一規則）。
- **連結（構成 C）**: 対象領域内の direct call のみ展開する。callee の命令列はラベルを名前空間化し、callee の return は `goto done;` に置換する（`inline_leaf.py` と同一規則）。callee の境界は materialize を維持する。
- **純クエリ例外**: `eeCheckpointDue`／`isStopRequested` は pc を読まないため同期不要。`isStopRequested()` の条件式内の `ctx->pc == 0u` は `pc_local` に置換する。

## 既存実装との対応

- 上記の規則は後段変換（`apply_gpr_shadow.py`／`apply_pc_shadow.py`／`inline_leaf.py`）で既に実装・実証済み。生成器レベルでは `function_emitter.cpp`（2 パス化・`shadow[32]`／`pc_local` の宣言・ラベル直後の load ガード）と `control_flow_emitter.cpp`（direct call 前 spill／後 reload・pc 同期・インライン化）に組み込む（`generator-inventory-design.md`）。
- 境界の出現箇所は生成器側で直接数えられるため、後段変換のテキスト置換による漏れ検出（`audit_shadow_spill.py`）は不要になる。
