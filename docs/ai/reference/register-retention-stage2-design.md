# レジスタ保持 stage 2 変換設計（2026-12-22・exclusive 実測待ち）

## 前提

- stage 1（`sub_00261470`・judge `gpr_shadow_judge_cf561e1`・step p50 3,985µs）で shadow 保持の有効性は実証済み。stage 2 は同じ変換を 1 関数ずつ追加する。
- 優先順位は exclusive 実測（`PS2X_PERF_PC_TIME`＋EXCL・`stage2-perfc-114`）が先。形状のみで変換しない。実測で上位が入れ替われば順位は実測に従う。
- 変換・監査・ゲートの骨格は stage 1 と同一: `docs/ai/tmp/apply_gpr_shadow.py`（CFG backward liveness・direct call 前に live-out mask で spill・return 前に full spill・dispatch/checkpoint は pc のみで spill 不要）＋ `audit_shadow_spill.py`（violations=0 必須）＋ `transform_precheck.py`／`smoke_compile_part.ps1`。

## 候補の静的プロファイル（stage 1 生成物・`stage2_static_profile.py`）

| 優先 | 関数 | part | lines | labels | GPR reads | writes | direct | dispatchGuestBranch | runtime_calls | 備考 |
|---|------|------|------:|-------:|----------:|-------:|-------:|--------------------:|--------------:|------|
| 1 | `sub_001F6290_0x1f6290` | 008 | 321 | 10 | 61 | 27 | 9 | 1 | 19 | 小さい・spill 点が少ない。変換の試作に向く |
| 2 | `sub_0021D6F0_0x21d6f0` | 009 | 3,695 | 393 | 532 | 226 | 41 | 6 | 88 | 大きい。1 関数ずつで spill 監査が効く |
| 3 | `sub_001F7AD0_0x1f7ad0` | 008 | 6,252 | 220 | 1,063 | 565 | 144 | 54 | 342 | direct 144・dispatch 54。spill 点が多く効果も見込み大 |
| — | `sub_001E3480_0x1e3480` | 007 | 217 | 8 | 29 | 11 | 4 | 1 | 9 | share 高いが GPR アクセスが少なく見込み小 |
| — | `sub_002920A0_0x2920a0` | 014 | 126 | 3 | 17 | 7 | 0 | 1 | 1 | GPR アクセスが少なく見込み小 |

（exclusive share は §6.114: `sub_001F6290` 3.39%・`sub_0021D6F0` 1.47%・`sub_001F7AD0` 3.65%・`sub_001E3480` 6.34%・`sub_002920A0` 5.67%。優先順位は exclusive×reads 基準。）

## spill 条件（stage 1 と同一・関数ごとに再計算）

- shadow 保持集合: 関数内で `GPR_*` を読む GPR（stage 1 では read-heavy 判定）。
- spill: direct call（`sub_*_0x*` の直接呼び出し）の直前に、CFG live-out 集合の mask で `Ps2ShadowSpill`。return 前に full spill（mask `0xFFFFFFFE`）。
- spill 不要: `dispatchGuestBranch`／`eeCheckpointDue`（pc のみを扱う）。
- liveness は線形近似ではなく CFG（ブロック後方伝搬）で計算する（stage 1 教訓: 線形近似は total で 15% ずれ、per-kind では大きく外れる）。

## 変換手順（1 関数ずつ）

1. `stage2-perfc-114` で exclusive を実測し、対象関数の share を確認（上位でなければ次候補へ）。
2. `apply_gpr_shadow.py` を対象関数名・part で実行（現行版は `sub_00261470` 固定のため、関数名・入力 part を引数化してから使う。shadow helper は `ps2_runtime_macros.h` に既存）。
3. `audit_shadow_spill.py` で violations=0 を確認。
4. `transform_precheck.py` → `smoke_compile_part.ps1` → dev precheck（`background_build.ps1` 経由）。
5. judge ビルド → harness（delta/full）→ battle 成立ゲート → 2-seat 決定論 → step p50/p95 を stage 1 基準（3,993/3,992µs）と同レシピ比較。悪化したら 1 関数分を切り戻す。
6. 合格したら次の関数へ。stage 2 の複数関数変換は一度に 1 関数ずつ（batch 適用禁止）。

## 次点群の静的形状（§6.113 形状ランキング・exclusive 未測）

| 関数 | part | lines | labels | GPR reads | writes | direct | dispatch | runtime_calls | 評価 |
|------|------|------:|-------:|----------:|-------:|-------:|---------:|--------------:|------|
| `sub_002ACB20_0x2acb20` | 015 | 14,991 | 13 | 4,009 | 1,854 | 0 | 1 | 14 | direct 0 のため spill 点が return のみ。exclusive が高ければ最有力 |
| `sub_00104548_0x104548` | 000 | 7,736 | 838 | 1,303 | 633 | 7 | 24 | 74 | dispatch 24 件で spill 不要条件の検証が要る |
| `sub_00296820_0x296820` | 014 | 3,464 | 55 | 871 | 176 | 6 | 1 | 24 | direct 少・読み多 |
| `sub_0026E3D0_0x26e3d0` | 012 | 5,813 | 180 | 824 | 131 | 10 | 1 | 21 | 読み多・direct 中 |
| `sub_00294C60_0x294c60` | 014 | 2,270 | 24 | 656 | 386 | 10 | 1 | 25 |  |
| `sub_00294250_0x294250` | 014 | 2,316 | 26 | 654 | 383 | 10 | 1 | 25 |  |
| `sub_0028DAA0_0x28daa0` | 014 | 1,916 | 42 | 616 | 240 | 0 | 3 | 12 | direct 0 |

**exclusive 実測の対象順**: 1) `sub_001F6290`・`sub_0021D6F0`（§6.114 exclusive×reads 1・2 位）2) `sub_002ACB20`・`sub_0028DAA0`（direct 0 の spill-free 候補）3) `sub_00296820`／`sub_0026E3D0`／`sub_00294C60`／`sub_00294250`。変換は実測で上位だった 1 関数ずつ。

## 未決事項

- `apply_gpr_shadow.py` の関数名引数化（現行は `sub_00261470` ハードコード）。stage 2 着手前に実施する小変更。
- `sub_001F7AD0` のような direct 144 件の関数では spill/reload のオーバーヘッドが効く可能性があり、実測で spill 頻度を確認してから判断する。
