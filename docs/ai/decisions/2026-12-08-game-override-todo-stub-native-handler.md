# 未実装 TODO stub の恒久修正方針: game_overrides ネイティブハンドラ（semantics 復元）

**Date**: 2026-12-08
**Status**: 採用（sub_002C49F0 で初適用・検証済み）
**関連 task**: `docs/ai/tasks/2026-12-05-main-wall-sema-pump-scheduler-diag.md`（アーケード結末クラッシュ修正 section）

## 背景

PS2Recomp が「未実装」として TODO stub（`ps2_stubs::TODO_NAMED` → `throw std::runtime_error`）を生成した guest 関数に実行が到達すると、ランタイムは `Unimplemented PS2 stub called: <name>` でハードストップする。`docs/RECOMPATIBILITY.md` の除外リスト（`sub_002C7D80` / `sub_002EF348` / `sub_002EEC88` / `sub_002EE290` / `sub_002C4BE0` / `sub_002C5A18` / `sub_002C49F0` 等）に集中し、「データ混入または関数境界誤認の可能性が高い」とされた。

アーケード結末（vblank ~55100）で `sub_002C49F0`（0x2c49f0）が到達しクラッシュ（ユーザー実機プレイ・$a0=0x0）。missing-target 24078件はいずれも graceful（`jr $ra`）で非致命だが、TODO stub は throw するため致命。

## 決定

TODO stub を恒久修正する方針として **案A: semantics 復元＋game_overrides ネイティブハンドラ** を採用した。

1. **semantics 復元**: ELF（little-endian）から対象アドレスの命令列をデコードし、関数の実際の挙動を特定する。`sub_002C49F0` は純粋な配列アクセス関数 `return 0x002EE110 + index*12`（index=$a0・12バイト stride・base は第1 PT_LOAD segment 内の file-backed 初期化データ）と判明した。デコードは `docs/ai/tmp/disasm_todo.py`、データ領域検証は `docs/ai/tmp/check_2ee110_region.py`。
2. **ネイティブハンドラ実装**: `RecompiledFunction` 署名（`void(uint8_t* rdram, R5900Context* ctx, PS2Runtime* runtime)`）でネイティブ関数を書き、guest 命令列と等価な結果（$v0 計算＋`ctx->pc = $ra`）を生む。レジスタ_access は `GPR_U32` / `SET_GPR_S32` / `ADD32` / `SLL32`（`ps2_runtime_macros.h`）、`getRegU32`（`ps2_runtime.h`）を使い、リーコンパイル済み命令列と同一規約（addu/sll は 32bit 演算＋SET_GPR_S32）に従う。
3. **game_overrides で bind**: `PS2_REGISTER_GAME_OVERRIDE(name, elfName, entry, crc32, apply)` で descriptor を登録し、apply 内で `runtime.replaceFunction(<addr>, <handler>)` を呼ぶ。`applyMatching` は loadELF 中（`ps2_runtime.cpp:1368`）に elfName/entry/crc32 で照合して apply する。関数テーブルは静的初期化（`GeneratedFunctionTableInitializer`）で埋まるため、loadELF 時点で replaceFunction は安全（順序依存なし）。

**生成 guest コード／ELF／IRX は編集しない**（R004 dispatch candidate overlay 限定・静的候補一括 apply 禁止の制約を遵守）。jump-in 登録（`register_functions.cpp` + generated case/label）が「未登録 address への遷移」対策であるのに対し、本方針は「登録済みだが TODO stub の関数」の恒久修正であり、機構が異なる。

## リンク保証（重要な実装制約）

`ps2_runtime` は STATIC ライブラリで `--whole-archive` なしリンク。したがって **自己登録 static initializer だけの新規オブジェクトはリンカに drop され、AutoRegister が実行されない**。確実な bind のため、新規 file（`src/lib/game_overrides_hokuto.cpp`）は `ps2_runtime` ライブラリではなく **ps2EntryRunner 実行ファイルへ直接 `target_sources` 追加**する（`ps2_debug_panel.cpp` の前例に従う）。＋`SKIP_UNITY_BUILD_INCLUSION TRUE` で unity batch を回避し決定論的にする。

elfName 照合には実行時 ELF の basename を使う（本例 `SLPM_666.60`・launcher.ini `elf=scratch/extracted/SLPM_666.60`）。entry/crc32 は 0（スキップ）でよいが、別 ELF（廉価版 SLPM-66941 等）ではアドレスが異なるため照合条件の再検討が必要。

## 検証

- build: ninja dev LTO OFF 増分・exit:0・exe 58,782,720 B @ 2026-12-08 02:02:41。
- boot probe（`PS2X_BOOT_PROBE=after-loadelf`）: `[game_overrides] applying 'hokuto-slpm-666.60-sub002C49F0'` → `[game_overrides:hokuto] sub_002C49F0 replaceFunction(0x2c49f0) -> ok` → `[game_overrides] applied 1 matching override(s).` → entry 0x100008。override bind ＋ replaceFunction 成功を実確認。
- アーケード結末クラッシュの解消本体はユーザープレイ検証待ち（vblank ~55100 到達が必要・自動検証不可）。

## 残課題

他 7 TODO stub（0x2c4be0 / 0x2c5a18 / 0x2c7d80 / 0x2ee290 / 0xeec88 / 0x2ef308 / 0x2ef348）は未処理。到達すれば同型クラッシュの可能性。ただし `sub_002C49F0` と異なり単純 accessor では無いものがあり（0x2c4be0: `lui $v0,0x8007`＋ポインタ walk 系）、1件ずつ semantics 復元＋別判断が必要。先回り適用は禁止（各 stub の意味・caller 文脈を個別確認）。

## 採用しなかった代替

- **案B**: rabbitizer 側の TODO を追って対象だけ再コンパイル（generated 再生成）。生成コード編集になり制約（generated 非編集）に抵触・影響範囲が広い。
- **案C**: 先送り。結末クラッシュが解消せずユーザープレイを阻害するため不採用。