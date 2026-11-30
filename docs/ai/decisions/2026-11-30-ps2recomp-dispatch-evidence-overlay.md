# PS2Recomp dispatch evidence overlay

**Date**: 2026-11-30
**Status**: 現行運用のうち静的/Ghidra一括apply禁止条のみ supersede
**Superseded by**: `docs/ai/decisions/2026-12-01-external-review-batch-dispatch-implementation.md`

## 決定

PS2Recomp dispatch 解決方式の改善調査は、クラッシュ調査の R004 candidate loop を **candidate evidence overlay** として効率化する用途に限定する。現行の個別 apply / audit を置き換える mainline dispatch 変更ではない。

## 運用方針

- 実行観測済みの runtime target は従来どおり A 候補として採用する。
- 静的 pointer scan、Ghidra 関数境界、generated code の `case` / `label` / dense table register 状態は、候補の順位付けと batch 可否の判定材料として使う。
- 静的候補・Ghidra 候補だけから generated code を大量 apply することは禁止する。
- 実行観測なしの `case/label` あり・register 無し候補も、handler table 証拠または同一 dispatch 系統の証拠がなければ原則保留する。
- runtime JIT / interpreter fallback は現段階では対象外。当面は static recompile による generated entry 增加と runtime register 補強の hybrid を優先する。

## 現行 candidate loop への反映

1. harvest 後は通常どおり candidate file を作る。
2. candidate file の各 candidate に対して静的 scan / Ghidra / generated code 側の証拠を付与する。
3. 証拠が次を満たす candidate だけ batch 候補にする:
   - `confirmed_by_runtime_target=True`、または
   - handler table dump の runtime value として実測されている、または
   - 実行 blocker と同一 dispatch 系統で命令境界・generated range・return RA が整合する。
4. apply 後は raw audit / combined audit PASS を必須とし、`DETERMINISTIC` だけを実行確認と混同しない。

## 実測

- 現行 blocker `0x001F8590` は runtime harvest で `confirmed_by_runtime_target=True`。
- 同じアドレスは静的 pointer scan にも `case=False label=False registered=False` で存在した。
- apply 後は generated `part_008` に `case 0x1f8590u` / `label_1f8590` があり、`register_functions.cpp` の dense table line にも `// 0x1f8590` が入っている。
- これは静的 scan が blocker を事前に見つけていた証拠だが、静的 scan 単独で全件 apply できる証拠ではない。

## 関連

- `docs/ai/tasks/2026-11-30-ps2recomp-dispatch-resolution-improvement.md`
- `docs/ai/reference/r004-dispatch-candidate-loop.md`
