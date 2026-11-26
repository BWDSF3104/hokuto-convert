# KI-20261126-11: osdsrc payload の copy base を考慮しない J target が 0x741E8 として生成される

**Status**: Open
**Date**: 2026-11-26
**Related**: `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`, `scratch/ps2recomp_out_analyzer_jump_tables/ps2_recompiled_functions.cpp`, `scratch/hk_elf_2c5268.txt`, `scratch/hk_elf_741e8.txt`

## 症状

`sub_002C5250` 内の `0x2c5268` にある `jal func_0741E8` は、PS2Recomp 生成コードでは absolute target `0x000741e8` として出力される。しかし extracted ELF の PT_LOAD / allocated sections に `0x741E8` は存在せず、raw little-endian match も 0 件である。

## 静的証拠

- `docs\ai\tmp\hk_elf_2c5268.py` の出力: raw instruction `0x0c01d07a`, target index `0x01d07a`, absolute target `0x000741e8`。
- `docs\ai\tmp\hk_elf_741e8.py` の出力: `target not found in PT_LOAD or allocated sections`, `raw_le_target_matches=0`。
- `sub_0010CD80` は startup chain から呼ばれ、`setup(0x5a, 0x10ccd0)` -> `Copy(0x80074000, 0x2c5250, 0x7a8)` -> `FlushCache` -> `setup(0x5b, 0x80074000)` -> `GetEntryAddress(0xffffc402)` -> `setup(0xffffc402, entry)` を行う libosd patch loader 候補である。
- `0x2c5250 + 0x7a8 = 0x2c59f8` であり、copy 対象は `sub_002C5250` payload 本体そのもの。
- payload 内 `InitSystemConfig` 候補 `0x2c5438` は `0x2c5250` からの offset `0x1e8`。copy 後は `0x800741e8` になるべきだが、PS2Recomp は original ELF address `0x2c5268` から J target を計算するため `0x000741e8` になる。
- `docs\ai\tmp\hk_elf_osdsrc_j_targets.py` の scan では payload 内 direct J/JAL は 2 件だけ。`0x2c5268` -> original `0x000741e8` / runtime `0x800741e8` / local `0x2c5438`、`0x2c57f4` -> original `0x000743c8` / runtime `0x800743c8` / local `0x2c5618`。

## 影響

- `func_0741E8` は game ELF 内関数ではなく、embedded osdsrc payload copy 後の内部関数候補である。
- 現行 PS2Recomp の静的解析は payload copy base `0x80074000` を考慮しないため、payload 内の direct J target が runtime address と一致しない可能性がある。
- これは `sub_002C5250` の dynamic entry 未解決、`func_0741E8` 未定義、patch area function pointer 初期値未確認と関連する。

## 候補

- embedded payload region を copy base `0x80074000` へ remap して再解析する方針を docs/static で設計する。
- payload 内 J target を `runtime address = copy base + (original address - payload base)` で解決する候補を評価する。
- runtime syscall override へ直接反映する案は、実装開始指示があるまで保留する。

## 次の検証

- `sub_002C5250` payload 内の全 direct JAL/J target を抽出し、`0x2c5250` 基準の offset から `0x80074000` 基準へ変換したときに generated function / patch area address と一致するか確認する。
- `sub_0010CD80` 呼び出し条件 `sub_0010CD18` の返り値が、public `PatchIsNeeded()` 相当かどうかを docs/static で確認する。
- `0x80074780` table 初期値が copy 後の `0x2c59d0` 相当 table から来るかを静的に確認する。 -> 確認済み: `docs\ai\tmp\hk_elf_osdsrc_patch_area_initial_values.py` が `0x80074780` entry0..4 を `0x4a/0x80074138`, `0x4b/0x80074088`, `0x6e/0x80074350`, `0x6f/0x800742a8`, `0xffffc402/0x80074498` として保存した。
