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

## Step 3 初期エントリ（generated ソース静的解析・推測明記）

| PC／シンボル | dispatch share | 観測パターン | 意味（確定／推測） |
|---|---|---|---|
| 0x2920a0＝sub_002920A0 | 14.6% | 引数 2 件の float@+0x4 主比較＋int@+0x0 副比較→ -1/0/1 返却（part_014:55930-56039） | **推測**: 順序付け／選択ユーティリティ（per-frame 並べ替え・優先選択）。未確定 |
| 0x292d10＝sub_00292D10 | 8.1% | 本体未サンプル（part_014:59154〜・大関数） | 未解析（次ターン） |
| 0x293d10＝sub_00293D10 | 6.6% | 本体未サンプル（part_014:63195〜・大関数） | 未解析（次ターン） |

## 未解決（Step 3-4 残）

- sub_00292D10／sub_00293D10 他ホット PC の本体サンプル＋意味推測。
- 0x3088D0 参照関数の境界マップ（allocator 系統の呼び出し文脈）。
- dirty 集中領域 0x1fef000（heap 終端近傍・38%）の書き込み元関数特定。
- Step 2 シナリオ候補（S1/S2/S3/S6 有効・S4/S5 再設計保留）との動的照合＝Step 4。