# MSVC /source-charset:utf-8 ビルド設定追加（C4819 警告解消）

**Status**: 完了
**Date**: 2026-12-09
**Next Action**: 検証完了 — vendor 同期＋commit/push へ

## 意図 / 背景

ユーザー指示: C4819 警告の解消は、ソースへの BOM 追加ではなくビルド設定への `/source-charset:utf-8` 追加による。

- `ps2_runtime.cpp`/`ps2_runtime.h`/`ps2_memory.cpp` 等は UTF-8（BOM なし）でコメント内に非 ASCII 文字を含む。
- MSVC は BOM なしファイルをシステム既定（cp932）として読み、UTF-8 バイト列が無効なため C4819 が毎ビルド発生。
- 非 ASCII はコメント内のみ → 生成バイナリへの影響なし → 警告はノイズ。
- 範囲外: ソースファイルへの BOM 追加・コメント内容変更。GGPO ギャップ解消作業は `8a05fab` 完了済み（その区切りで実施）。

## 調査結果 / 変更内容

- `CMakeLists.txt` 最上位（`project(PS2RetroX)` / `set(CMAKE_EXPORT_COMPILE_COMMANDS ON)` の直後）に `if(MSVC) add_compile_options(/source-charset:utf-8) endif()` を追加。全サブディレクトリ／全 target（ps2xRuntime ＋ プロジェクト全体）へ継承適用。
- 編集元は scratch ツリー（`scratch/vendor_unified/PS2Recomp/CMakeLists.txt`）、`vendor/unified/PS2Recomp/CMakeLists.txt` へ同期（diff は当該ブロック +7 のみ）。
- 既存 MSVC フラグとの関係: ps2EntryRunner `/FS /bigobj`、hokuto_launcher `/FS`、third_party pcsx2-gs `/utf-8`（= `source-charset:utf-8` ＋ `execution-charset:utf-8`）。新フラグは source-charset が `/utf-8` と同一値で競合なし。
- `/source-charset:utf-8` はソース文字の解釈（コメント／文字列リテラル）のみ affects し、コード生成は変えない。

## Verification

charset build（full rebuild 339 ステップ・exit 0・13分17秒・`scratch/msvc_charset_build.log`）＋ `ggpo_gap_verify.ps1` 全 8 セクション:

| 確認項目 | 結果 |
|---|---|
| C4819 | **0**（new）vs 59（build2）/ 7（build3）→ **消滅** ✓ |
| exe size | **59,992,064 B・baseline と同一**（codegen/レイアウト不変）✓・mtime 10:14:51 更新 |
| build errors | 0 ✓ |
| D1（3×600） | **PASS・drift=0・hash が baseline と byte 同一**（`ram=0xd2954ef982bfb723 ctx=0x7860e7f73d2f7049 sched=0x79f468e0c446b2b0 rng=0x1`・eeCycle=2949179400）✓ |
| D4（100×100） | **PASS・drift=0・hash が baseline と byte 同一**（`ram=0x3a1f300ee7ee1cc0 ctx=0x53945e9e9c337bf sched=0x38bd68d38b7ab17a rng=0x1`・eeCycle=491529900）✓ |
| D2 | **DETERMINISTIC ×2**（gg_d2_a/b/c・全 29 フィールド parts_save*/tctx/sextra/rng 含む一致・fields_first_diff={}）✓ |
| 他セクション | DELTA/D3/STEP/TIMING exit=0・OVERHEAD ratio=0.9734（marking ≈0） |

- 結論: **D1/D2/D4 の determinism 無影響・バイナリ動作不変**（D1/D4 hash 一致＝codegen 不変を実証・exe size 同一）。
- コマンド: `background_build.ps1 start msvc_charset_build -Command "ninja_main_dev_noltcg.ps1 -Mode build -Parallel 4"` → `ggpo_gap_verify.ps1`。
- baseline ログ保存済み（`scratch/ggpo_gap_{d1,d3,d4,delta,step,timing}_baseline.log`）。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除 — `task_manager end` で完了済み（2026-12-09）。
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合） — 該当なし（解決済み KI なし。C4819 はビルドノイズ警告で tracked KI ではない）。
- [x] `backlog.md` の完了項目を削除（該当する場合） — 該当なし（backlog 関連項目なし）。
