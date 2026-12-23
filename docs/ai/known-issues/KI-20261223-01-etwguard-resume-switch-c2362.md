# KI-20261223-01: 生成コードの etwGuard 宣言が resume switch に飛ばされ C2362

**Status**: Open
**Date**: 2026-12-23
**Related**: `scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/function_emitter.cpp`（resume switch 162-172 行、etwGuard 宣言 189 行）、`docs/ai/tasks/2026-12-19-native-first-audit-replan-step-reduction.md` §6.185（段 1-3）

## 症状

`function_emitter.cpp` は内部分岐ターゲットを持つ関数の冒頭に `switch (ctx->pc) { case ...: goto label_...; }` を置き、その後で `const ps2Etw::FunctionGuard etwGuard(...)` を宣言する。goto は初期化を飛び越えるため、MSVC が C2362（初期化が goto によってスキップされる）を大量に報告し、genproof 再生成物の part_000 がコンパイルできない（実測: C2362 101 件以上、すべて etwGuard）。

## 影響

- genproof 再生成物はテキスト比較のみで、コンパイル確認ができない（ライブ generated ツリーは ETW phase 2 導入前の生成物で etwGuard を含まないため現行ビルドは無影響）。
- 段 3 スモークは tmp コピーでのみ etwGuard 宣言を関数冒頭へ移動して PASS した（生成器本体は未変更）。

## 修正案（判断待ち）

- etwGuard 宣言を resume switch より前に移動する。生成物バイトは全関数で変わるため、段 0 のバイト同一性証明の基準を再取得する必要がある。
- 代替: resume エントリ用にラベル側でガードを再構築する（複雑・推奨しない）。
