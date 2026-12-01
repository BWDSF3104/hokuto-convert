# Decision: Review適用の基準sourceはクラッシュ調査側vendor copyを使う

**Date**: 2026-12-01
**Status**: 有効
**Supersedes**: なし。ただし Review Stage3以降の作業対象 source を `scratch/vendor_review/PS2Recomp` へ限定する運用を追加する。

## 背景

単一 pointer を1件ずつ追加する R004 candidate loop は run 1回が `30分〜37分` かかり、terminal blocker も1件ずつしか前進していない。Review の Ghidra 境界再コンパイルや診断回収拡張は dispatch / generated code の扱いを大きく変えるため、現行のクラッシュ調査側 vendor を直接上書きしながら進めると regression 判断が難しくなる。

ユーザーが、Review内容の適用は方式変更が大きいことを理由に、旧来方式でクラッシュ調査に使っていたソースをコピーし、それを Review 適用のベースにすることを明示的に指示した。

## 決定

1. Review Stage3 Ghidra 境界再コンパイル以降の作業対象は、クラッシュ調査側 vendor のコピーである `scratch/vendor_review/PS2Recomp` を基準 source として使う。
2. 既存の `scratch/vendor/PS2Recomp` は、旧来 candidate loop の参照・比較・必要時の rollback 用に保持する。
3. Review版が安全基準を満たすまで、Reviewでの変更を `scratch/vendor/PS2Recomp` へ直接反映しない。
4. Review版のビルド・生成物・実行検証は、既存 crash 側 build tree と分離する。既定候補:
   - buildDir: `scratch/build/PS2Recomp_review`
   - analyzer / recompile output: `scratch/recomp_ghidra_map_out_review/`
5. Review版を main dispatch tree へ昇格する判断には、次を必須とする:
   - audit / selftest PASS
   - state compare `DETERMINISTIC`
   - heap / callback stack margin が既存 crash 側以下に悪化しない
   - screen-observation で画面崩れや異常な scheduler 停止がない
   - local candidate loop への支障が確認される

## コピー実施

```text
robocopy "scratch\vendor\PS2Recomp" "scratch\vendor_review\PS2Recomp" /E /XD ".git" "build" "CMakeFiles" ".vs" /COPY:DAT /DCOPY:T /NFL /NDL /NJH /NJS /NP
```

結果:

- destination: `scratch/vendor_review/PS2Recomp`
- `robocopy_exit=1`
- file count: `332`
- total bytes: `125442886`
- `ps2xRuntime/src/runner/generated`: 存在
- `ps2xRuntime/src/runner/register_functions.cpp`: 存在

## 関連

- `docs/ai/decisions/2026-12-01-external-review-batch-dispatch-implementation.md`
- `docs/ai/reference/r004-dispatch-candidate-loop.md`
- `docs/ai/tasks/2026-11-30-parallel-crash-safe-investigation.md`
