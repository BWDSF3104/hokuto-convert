# GPR liveness 解析の設計（生成器レベル・2026-12-23・設計のみ・未着手）

生成器がレジスタの保持期間（live range）をどう判定するか、判定不能ケースの安全側フォールバック、単体検証の方法を文書化する。現行の後段変換（`docs/ai/tmp/apply_gpr_shadow.py`）の挙動を生成器側に移植する設計。

## 判定方法（後段変換と同一規則）

1. **ブロック分割**: 生成コードのラベル（`label_<address>`）境界で基本ブロックに分割する。entry `switch (ctx->pc)` 終了直後のブロックも 1 ブロックとする。
2. **使用／定義の収集**: 各ブロックで `GPR_*`／`SET_GPR_*`／`SHADOW_*` の読み出し（use）と書き込み（def）を静的に収集する。`ctx->pc` の読み書きは対象外（pc は `pc_local` で別管理）。
3. **後方伝播**: 各ブロックについて `live_out = ∪ live_in(後続ブロック) − def(ブロック)`、`live_in = use(ブロック) ∪ (live_out − def(ブロック))` を固定点まで繰り返す。後続ブロックは `goto label_*`・fallthrough・entry switch の case 遷移で定義する。
4. **spill 判定**: direct call の前は live-out マスク（呼び出し後に読まれるレジスタ集合）で `Ps2ShadowSpill`、呼び出し後は全量 `Ps2ShadowLoad`（callee が任意のレジスタを書き換え得るため）。`return` の前は全量 spill（mask `0xFFFFFFFE`・レジスタ 0 は常に 0）。
5. **load ガード**: entry switch 終了直後と各ラベル直後に `Ps2ShadowLoad` ガードを発行し、`shadowLoaded` フラグで初回のみ実ロードする。

## 判定不能ケースの安全側フォールバック

- **動的アドレス・未知の副作用**: `runtime->*` 呼び出し（`handleSyscall` 等）の前後では、レジスタの live 範囲を判定できないものとして全量 spill／全量 reload を発行する。`handleSyscall` は `getRegU32(ctx, 3)`・`ctx->r[]` を読むため、live-out のみでは不十分である。後段変換の `apply_gpr_shadow.py` は direct call のみ spill する既存ギャップであり、生成器設計では全量 spill で解消する（`materialize-boundary-inventory.md` と一致）。
- **マクロ展開の不透明性**: `READ*`／`WRITE*`（dynamic）を含む命令はレジスタ使用の判定が不透明な場合があるため、その命令を含むブロックの live-in を「全レジスタ live」とみなす（安全側）。
- **判定不能な命令**: use/def が特定できない命令は def=全レジスタ・use=全レジスタとして扱う（spill が増える方向に倒す）。
- **フォールバックの原則**: 判定に疑義がある場合は必ず spill 側に倒す。漏れた spill は決定論崩壊につながるが、余分な spill は性能低下のみであり、性能は harness 実測で判定する。

## 単体検証の方法

1. **既存変換との差分比較**: 生成器側 liveness の live-out マスクを、`apply_gpr_shadow.py` が後段変換で発行した spill マスク（採用済みの stage 2 関数 5 件）と照合し、同一のマスクが出ることを確認する。差分が出た場合は生成器側を修正する（後段変換を正とする。`audit_shadow_spill.py` はマスク自体を出力しないため、照合対象は変換発行結果とする）。
2. **spill 監査の移植**: `audit_shadow_spill.py` の規則（violations=0 が合格）を生成器側の発行結果に対してそのまま実行できることを確認する。
3. **等価性ゲート**: `generated_equiv_gate.py` のハードゲート（関数集合・stub 集合・re-entry case・noinline 数）＋ count drift の明示理由で差分を記録する（`generator-inventory-design.md` §3）。
4. **決定論**: 対象関数集合を 1 件ずつ追加し、各追加で harness delta/full → 2-seat verify（mismatch=0）を通す。

## 生成器側の実装箇所

- `function_emitter.cpp`: 命令 body を先に収集し liveness を計算してから発行する 2 パス化（現行は命令ループで直接 `ss` に書くストリーミング発行）。
- `control_flow_emitter.cpp`: direct call 前の live-out spill／後 reload の発行。
- Translator／Helper 12 ファイル: `GPR_*`／`SET_GPR_*` の発行先をモードで切り替える（`ctx` → `shadow`・マクロ名 `SHADOW_*`）。
