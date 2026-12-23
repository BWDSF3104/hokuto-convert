# state inventory（正本状態のフィールド単位定義・2026-12-23・設計のみ）

生成器ローカライズ（`generator-full-localization-design.md`）の境界検証に必須。
ctx は境界でのみ正本。実行中はローカル値（SSA 値化）が正本。

## GPR（32 レジスタ）

- 32 レジスタ × 128bit の部分書き込みを許す。レジスタ単位の live 集合のみでなく、
  128bit 単位（hi/lo 部分書き込みを含む）で状態を定義する。
- `r0` は常に 0。書き込みは破棄される。
- 境界で materialize する対象は `ctx->r[]` 全体（128bit 単位の live 集合で判定）。

## PC

- `ctx->pc` は境界でのみ正本。実行中は `pc_local` が正本。
- delay slot: 分岐命令の delay slot は分岐先の `pc` 遷移とともに materialize する。
  delay slot の実行中は `pc_local` が delay slot のアドレスを保持する。

## HI/LO

- 常駐化の対象外（ctx のまま）。境界で materialize する対象ではないが、
  state inventory には含め、境界前後で一致することを検証する。

## FPU / FCR31

- 常駐化の対象外（ctx のまま）。FCR31 のフラグ（除算・丸めモード等）は
  境界で materialize する対象ではないが、state inventory には含める。

## COP0

- 常駐化の対象外（ctx のまま）。COP0 のレジスタは境界で materialize する
  対象ではないが、state inventory には含める。

## LL/SC

- `ctx->llbit` は境界で materialize する対象。LL/SC の成功・失敗は
  `clearLLBit`（C 分類）で処理する。

## メモリ / MMIO

- rdram／scratchpad／MMIO は境界でのみ正本。実行中のメモリ書き込みは
  ローカル値（SSA 値化）として保持し、境界で materialize する。
- save/load の境界で ctx が正本（`saveState`／`loadState` の境界）。

## VU

- VU のレジスタ／マイクロプログラム状態は常駐化の対象外（ctx のまま）。
  `vu0StartMicroProgram` は C 分類（常に materialize）。

## 完全状態比較

- 境界前後で GPR 全 128bit（32 レジスタ × 4bit の live 集合）を含む
  完全状態比較を行う。partial な比較（GPR のみ・pc のみ）は不可。
