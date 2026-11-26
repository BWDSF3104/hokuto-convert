# osdsrc payload copy base を考慮した静的解析方針

**Date**: 2026-11-26
**Related**: `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`, `docs/ai/known-issues/KI-20261126-11-osdsrc-payload-copy-base-j-target.md`, `scratch/hk_elf_osdsrc_j_targets.txt`

## 決定

- `sub_002C5250` 領域 `0x2c5250..0x2c59f8` を、game ELF 内の通常 code/data としてではなく、実行時に `0x80074000` へ copy される embedded `osdsrc` payload として docs/static で扱う。
- payload 内の direct J/JAL target は、original ELF address から生成された `0x000741e8` / `0x000743c8` のまま解決せず、copy base `0x80074000` を用いた runtime target `0x800741e8` / `0x800743c8` へ変換する候補として記録する。
- ただしこの方針は docs/static 上の解釈方針であり、PS2Recomp / runtime への実装反映は実装開始指示があるまで行わない。

## 根拠

- startup chain: `0x1001e8` -> `sub_0010CC58` -> `sub_0010CD80`。
- `sub_0010CD80` は `setup(0x5a, 0x10ccd0)` -> `Copy(0x80074000, 0x2c5250, 0x7a8)` -> `FlushCache(0/2)` -> `setup(0x5b, 0x80074000)` -> `GetEntryAddress(0xffffc402)` -> `setup(0xffffc402, entry)` の候補列を持つ。
- `0x2c5250 + 0x7a8 = 0x2c59f8` であり、copy 対象は `sub_002C5250` payload 本体そのもの。
- `docs\ai\tmp\hk_elf_osdsrc_j_targets.py` の scan で payload 内 direct J/JAL は 2 件だけ:
  - `0x2c5268`: original target `0x000741e8`, runtime target `0x800741e8`, local `0x2c5438` (`InitSystemConfig` 候補)。
  - `0x2c57f4`: original target `0x000743c8`, runtime target `0x800743c8`, local `0x2c5618` (`SoftPeripheralEEReset` 候補)。

## 影響

- `func_0741E8` / `func_0743C8` の generated function 不在は、embedded payload copy base を考慮しない静的解析の副作用として説明できる。
- `sub_002C5250` の high-memory function pointer dispatch は、copy 後の patch area `0x80074000..0x800747a8` を参照する payload 内 helper として整合する。
- runtime syscall override へ直接反映する案は、この docs/static 方針だけでは採用しない。

## 次の検証

- payload 内 indirect JALR target が copy 後 `0x80074000..0x800747a8` 内の function pointer を指すかを docs/static で分類する。
- `0x80074780` table 初期値が copy 後の `0x2c59d0` 相当 table から来るかを静的に確認する。
- copy base remap を PS2Recomp 側で表現できるか、既存 jump table / function remap 設定で代替可能かを docs/static で評価する。実装は行わない。
