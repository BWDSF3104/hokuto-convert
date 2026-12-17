# semantic state mapping（アドレス↔意味対応表・主線2 Step 3-4 記録先）

**Status**: Step 3 初期（目星・推測は「推測」と明記・確定は Step 4 動的安全認後）
**Date**: 2026-12-17 作成
**出典**: task `2026-12-17-semantic-state-extraction-probe.md`（主線2）＋generated ソース静的解析

## 既知 fact（恒久住所・AGENTS.md 正典）

| アドレス／PC | 意味 | 備考 |
|---|---|---|
| 0x30bfc1 | scene enum（quad・stride 0x10・scene==2 が battle 窓） | host 側 runner 直読（main.cpp:784-793）・guest コード内に絶対アドレス参照なし |
| 0x2FC4C0（gp-0x7BB0） | record manager（record 236 bytes・sub_001CE6D0(idx)=pool+idx*236・link +0x5E/+0x60/+0x62） | guest は gp 相対アクセス・絶対アドレス参照なし |
| 0x3088D0 | ゲーム allocator 制御 block（end 0x3088D4 等） | generated part_000:126908/127099 で参照（FAST_READ32） |
| 0x2C7ED8 | dlmalloc state（top=[0x2C81E0]） | guest コード内参照は次ターンマップ |

## Step 3 エントリ（generated ソース静的解析・推測は「推測」と明記・候補変動自体を証拠にしない）

| PC／シンボル | dispatch share | 観測パターン | 意味（確定／推測） |
|---|---|---|---|
| 0x2920a0＝sub_002920A0 | 14.6% | 引数 2 件の float@+0x4 主比較＋int@+0x0 副比較→ -1/0/1 返却（part_014:55930-56039） | **推測**: 順序付け／選択ユーティリティ（per-frame 並べ替え・優先選択）。未確定 |
| 0x292d10＝sub_00292D10 | 8.1% | trunc(a0/16) 算術＋0x30000000 OR 合成＋`lw gp-0x797C`→`sd` 64bit 書込→`+0x10` bump・`sw` 戻し（part_014:59154-59247・小関数） | **推測**: バンプポインタ・スタック push ユーティリティ（gp-0x797C＝cursor・per-frame 16byte slot 積）。gp 相対 cursor は record manager（gp-0x7BB0）と同アクセス様式。未確定 |
| 0x293d10＝sub_00293D10 | 6.6% | float 定数 16.0（0x41800000）で引数 float 2件 scale→cvt.w.s truncate→slti 0x4001（16385）比較＋0x3FFF（16383）clamp（part_014:63195-63289〜） | **推測**: float 座標→14bit 固定小数点変換（clamp 0..16383）。**位置系状態の有力候補**（per-frame per-object 座標変換頻度）。未確定 |

### 絶対アドレス参照（generated 内・guest コードから直接参照する rdram アドレス）

| アドレス | 参照元関数 | 観測 | 意味（推測） |
|---|---|---|---|
| 0x309A00 | sub_0028BA20（part_014:20510〜）・sub_0028BB50（20898〜） | FAST_READ32 単一 dword（20612/20780/21036/21073） | **推測**: 単一カウンタ／フラグ値（フレームカウンタか状態フラグ）。未確定 |
| 0x2E67D0-0x2E67F4 | sub_0028BC10（21151〜） | float 配列 8+ 件 FAST_READ32（21208-21283） | **推測**: per-object float 座標／パラメータ配列consumer（位置系有力候補）。未確定 |
| 0x2E64A0/0x2E64A4/0x2E6524/0x2E6528＋0x3159xx 書込 | 行 ~2256 の関数（境界未マップ） | FAST_READ32 4件＋ps2TraceGuestWrite 0x3159xx（2256-2343） | **推測**: ペア構造体読出＋別領域書込。関数境界は未マップ（次ターン） |
| 0x3088D0 | part_000:126908/127099 | FAST_READ32（allocator 制御 block・AGENTS.md 既知 fact） | 既知 fact（allocator 制御 block）。参照関数の境界は未マップ |

## 未解決（Step 3-4 残）

- 他ホット PC（0x25bc20／0x290f30／0x297c60／0x26da60 等）の本体サンプル＋意味推測。
- 行 ~2256 関数（0x2E64A0 系参照）の境界マップ・0x3088D0 参照関数の境界マップ。
- dirty 集中領域 0x1fef000（heap 終端近傍・38%）の書き込み元関数特定。
- Step 2 シナリオ候補（S1/S2/S3/S6 有効・S4/S5 保留＋再設計）との動的照合＝Step 4（推測は推測と明記したまま確定へ昇格）。