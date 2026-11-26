# hk_i.idx / hk_b.bin コンテナレイアウト（R006 正典）

**確定日**: 2026-11-27
**状態**: 索引レイアウト・entry 配置規則は実測で確定。payload 形式（GIBM 等）の意味論は本ファイルでは扱わない。
**対象**: `scratch/extracted/data_hk_i.idx`（6,688 bytes）・`hk_b.bin`（611,346,432 bytes = 0x24706800。ISO 内 `/data/hk_b.bin`。リポジトリに置かない）
**検証ツール**: `tools/analysis/r006/hk_idx_structure.py`（再実行手順は §6）

## 1. hk_i.idx ヘッダ

| offset | 型 | 値・意味 |
|---|---|---|
| `0x00` | char[4] | `FARC` |
| `0x04` | u32 | version = `1` |
| `0x08` | u32 | category_count = `18` |
| `0x0C` | u32 | payload entry 総数 = `749`（後述の category count 合計と一致を実測） |
| `0x10` | u32[18] | category descriptor への索引内 offset（`0x70, 0x80, ... 0x180`・stride 0x10） |
| `0x58` | char[] | 参照先ファイル名 `hk_b.bin` + NUL。`0x58..0x6F` は 0 パディング |

## 2. category descriptor 表（`0x70` から 18 件・stride 0x10）

```c
struct farc_category_descriptor {   // 16 bytes
    char tag[4];      // GICH / GIOB / ...
    uint32_t block_off;   // hk_i.idx 内の category block offset
    uint32_t block_size;  // block の byte 数 = 16 + entry_count * 8
    uint32_t zero;        // 全 18 件で 0 を実測
};
```

- `block_size == 16 + entry_count * 8` が 18 カテゴリ全てで成立（ツールで `size_check=OK`）。
- block は `block_off` 昇順で **隙間なく連続**（`0x190` から `0x1a18` まで gap 0）。
- 索引末尾 `0x1a18..0x1a20` に `{0, 0}` の 8 バイト終端レコードが 1 件ある（どの block にも属さない）。

## 3. category block

```c
struct farc_category_block {
    char     tag[4];          // descriptor の tag と同一（実測一致）
    uint32_t entry_count;
    uint32_t region_start;    // hk_b.bin 上のこのカテゴリ領域の開始 offset
    uint32_t region_span;     // 領域 byte 数
    struct { uint32_t data_offset; uint32_t data_size; } entries[entry_count];
};
```

- `entries[i].data_offset` / `data_size` は **hk_b.bin 内の byte offset / byte 数**。
- `region_start + region_span` は次カテゴリの `region_start` と一致（空カテゴリは `region_start = 0`・`span = 0` で領域を占めない）。
- 全カテゴリの領域は hk_b.bin を先頭から末尾まで隙間なく覆う。最終領域終端 `0x24706800` は hk_b.bin のファイルサイズと一致。

## 4. 18 カテゴリと hk_b.bin 領域（実測）

| # | tag | entry_count | hk_b.bin 領域 | span |
|---|---|---|---|---|
| 0 | `GICH` | 385 | `0x00000000 .. 0x03896800` | 0x3896800 |
| 1 | `GIOB` | 0 | （空） | 0 |
| 2 | `GIBG` | 72 | `0x03896800 .. 0x04c0e800` | 0x1378000 |
| 3 | `GICP` | 146 | `0x04c0e800 .. 0x06211000` | 0x1602800 |
| 4 | `GIOT` | 4 | `0x06211000 .. 0x073c2800` | 0x11b1800 |
| 5 | `GIFT` | 2 | `0x073c2800 .. 0x07483800` | 0xc1000 |
| 6 | `GICN` | 0 | （空） | 0 |
| 7 | `GIBU` | 0 | （空） | 0 |
| 8 | `GISY` | 4 | `0x07483800 .. 0x074b0800` | 0x2d000 |
| 9 | `GIS2` | 92 | `0x074b0800 .. 0x07608800` | 0x158000 |
| 10 | `GIS1` | 0 | （空） | 0 |
| 11 | `GIIT` | 0 | （空） | 0 |
| 12 | `GIMS` | 0 | （空） | 0 |
| 13 | `GIEF` | 0 | （空） | 0 |
| 14 | `GIET` | 0 | （空） | 0 |
| 15 | `GIBM` | 21 | `0x07608800 .. 0x23b48800` | 0x1c540000 |
| 16 | `GIVC` | 20 | `0x23b48800 .. 0x2461c000` | 0xad3800 |
| 17 | `GISE` | 3 | `0x2461c000 .. 0x24706800` | 0xea800 |

entry_count 合計 = 749 = ヘッダ `0x0C` の宣言値と一致。

## 5. entry 配置のパディング規則（確定）

カテゴリ内で entry は `entries[0]` から順に並び、次 entry の開始は **前 entry の終端を 0x800（2048 bytes）切り上げ**した位置である。

- 全カテゴリで `gap_rule` の `other = 0`、つまり 0x800 境界以外へのギャップは 1 件も無い（`exact`＝隙間なし、`2048`＝0x800 丸め）。
- 例: `GIBG` entry6 以降は全て `delta = 0x750`（前終端 0x…8b0 → 0x…9000 ではなく 0x…6000 へ 0x800 丸め）。`GICG` 系では `delta` が 0x700 台に分布するが、全て次位 0x800 境界へ一致する。
- カテゴリ領域終端（`region_start + region_span`）も 0x800 境界。最終 entry の終端と領域終端の差（`END_GAP`）は 0x750 / 0x520 などで、これは末尾の 0x800 パディングである。

抽出規則:

```
payload(entry) = hk_b.bin[ data_offset : data_offset + data_size ]
次 entry 開始  = align_up(data_offset + data_size, 0x800)
```

- `data_size` はパディングを含まない payload 実長。
- 圧縮の有無はこの規則では決定していない（`data_size` と payload magic の関係は §7）。

## 6. 再実行手順

```
python tools/analysis/r006/hk_idx_structure.py --out scratch/hk_idx_structure.txt --tsv scratch/hk_idx_entries.tsv
```

- 出力: 構造検証レポート（`size_check` / `gap_rule` / `region_end_check`）と全 749 entry の TSV（`category_index`・`category_tag`・`record_index`・`data_offset`・`size`）。
- payload magic 照合を行う場合（hk_b.bin を ISO から取り出したファイルを引数で渡す。ISO 直読みはしない）:

```
python tools/analysis/r006/hk_idx_structure.py --bin scratch/extracted/hk_b.bin --out scratch/hk_idx_structure.txt --tsv scratch/hk_idx_entries.tsv
```

- 索引の生 word 確認: `docs/ai/tmp/hk_idx_raw_dump.py`・`docs/ai/tmp/hk_idx_block_words.py`（使い捨て・archive 対象）。

## 7. nested FARC（2026-11-27 確定）

hk_b.bin の payload には `FARC` magic を持つ **サブ索引** が 361 件ある（GICH 192 / GICP 73 / GIS2 46 / GIBG 36 / GIVC 10 / GIOT 2 / GIFT 1 / GISE 1）。

- **上位索引と同一レイアウト**であることを 361 件全てで検証した（候補 H1 = ptr 表 + descriptor 表 + category block が 361/361 で成立、ptr 表なし候補 H2 は 0/361）。検証: `tools/analysis/r006/hk_nested_farc_parse.py`。
- nested FARC の entry 先頭は `FARC` 索引だけで、payload 本体はその場には無い（例: GICH[20] @`0x5a4000` size `0x220` が指す子領域は `0x800..0x333800`）。
- **子領域の offset は親カテゴリ領域の開始からの相対**。全 361 件について、全 descriptor の `region_start + region_span` の最大値が親カテゴリの `region_span` 以内に収まる（逸脱 0 件）。検証: `docs/ai/tmp/hk_nested_relative_check.py` → `scratch/hk_nested_relative_check.txt`。
  ```
  absolute(child) = parent_region_start + child_region_start
  ```
- nested FARC の descriptor 配置は `0x10` から stride 0x10、block は descriptor 表直後（例: 5 descriptor なら block は `0x80` 開始）。上位索引と同じ `block_size = 16 + count*8` が成立。
- 観測された child tag（GICH[20] の例）: `GIRP` / `GIRT` / `GIRA` / `GIDC` / `GIPS` / `GIDK` / `GIDS` / `GISE` / `GIEC`。小サイズ FARC では `GIRP` / `GIRT` / `GIRA` / `GIDC`（+ 空 `GIDS`）の 4+1 構成が頻出。
- child tag の意味（palette / texture / animation 等の割当）は未確定。

## 8. payload magic 集計（全 749 entry 実測）

`tools/analysis/r006/hk_payload_survey.py` → `scratch/hk_payload_survey.txt` / `scratch/hk_payload_survey.tsv`。

| magic | 件数 | size 範囲 | 512 倍数 | 16 倍数 |
|---|---|---|---|---|
| `FARC`（nested 索引） | 361 | 0x70 .. 0x560 | 否 | 可 |
| `PALH` | 327 | 0x800 .. 0x4b8800 | 可 | 可 |
| `VAGp` | 24 | 0xf000 .. 0x1efa00 | 可 | 可 |
| `TEXH` | 12 | 0x28800 .. 0xf26000 | 可 | 可 |
| magic 無し（GIBM 21 件のうち 20 件） | 20 | 0x100000 .. 0x3300000 | 可 | 可 |
| `SOSB`（新規観測） | 1 | 0x1fae0 | 否 | 可 |
| `SDRV` | 1 | 0x9060 | 否 | 可 |
| `SMLT` | 1 | 0xe0 | 否 | 可 |
| `0xfdff0000` | 1 | 0x2ed0 | 否 | 可 |

- category 別の内訳（実測）: `GICH` FARC 192 / PALH 170 / VAGp 12 / TEXH 11、`GICP` FARC 73 / PALH 73、`GIS2` PALH 46 / FARC 46、`GIBG` PALH 36 / FARC 36、`GIVC` FARC 10 / VAGp 10、`GIBM` は 21 件中 20 件が magic 無し（先頭 4 bytes がデータ）、`GISY` は `0xfdff0000` / `SDRV` / `SMLT` / `SOSB` の 4 件。
- `GIBM` の 1 件（entry 0）を除き全 entry size が 512 の倍数。`FARC` 索引 entry だけが 512 非倍数。

## 9. PALH / TEXH leaf header（2026-11-27 実測。意味論は未確定）

`tools/analysis/r006/hk_palh_texh_fields.py` → `scratch/hk_palh_texh_fields.txt`。TEXH 12 件の header 比較: `docs/ai/tmp/hk_texh_headers.py` → `scratch/hk_texh_headers.txt`。小型 PALH の hexdump: `docs/ai/tmp/hk_palh_small_dump.py` → `scratch/hk_palh_small_dump.txt`。

### 確定した共通規則

- **署名文字列 `Hokuto for Atomiswave. ARC System Works co.` の開始位置 = header word `w1`（offset 0x04 の u32）**。PALH / TEXH 全 339 件のうち **324 件で一致**、15 件は 0x800 byte 窓内に署名なし、**不一致は 0 件**。
- PALH（327 件）の最頻 header shape: `w0="PALH"`, `w1=0x40`, `w2=1`, `w3=1`, `w4=0x14`, `w5=0x00100101`, `w6=flags`, `w7=0x20`。大型では `w3` が subtable 数に見えた offset 列が続く（例 `w1=0x1a0`・`w3=5` で `0x70, 0xbc, 0x108, 0x154`・stride 0x48）。
- PALH の `0x20..0x3F` に 16 個の u16 値（単調増加 ramp または一定値）が観測される。小型 entry では `0x40` 以降は署名文字列の繰り返しで埋まっている（payload 実体は header + 小さな ramp + 埋め草）。
- TEXH（12 件）は header 固定値が全件同一: `w2=0x00010004`、`w3=3`、`w8=0x2c`、`w15=0xffffffff`。`w1` と `w4` の差は `w5` と一致（例: `w1=0x2e840`・`w4=0x2e280`・`w5=0x5c0`）。`w12` の下位 u16 / 上位 u16 は `(0x280, 0x320)` = (640, 800) または `(0x280, 0x400)` = (640, 1024)。`w11` の下位 u16 は 25 / 30 / 35。`w9` / `w10` は header 内 offset 候補（例 868 / 1404）。

### 未確定（推測で埋めない）

- PALH の ramp が palette なのか gradient なのか、色形式（16-bit RGBA / GS PSM 対応）は未確定。
- TEXH の (640, 800) / (640, 1024) が画像寸法なのか表示解像度なのか、`w5` が行 stride なのか、pixel format（4/8/16/24/32 bpp）・swizzle 有無は未確定。payload size と整合する (width, height, bits) 候補は複数あり、単独決定できない（`hk_palh_texh_fields.py` の候補一覧に記録）。
- nested FARC child tag `GIRP` / `GIRT` / `GIRA` / `GIDC` / `GIPS` / `GIDK` / `GIDS` / `GIEC` の意味と、PALH / TEXH との対応は未確定。

## 10. ELF 側の asset component schema 表（2026-11-27 実測）

ELF `SLPM_666.60` の `.data`（vaddr `0x002c8e00` 以降、file off `0x001c8e80`）に **16-byte record の schema 群**がある。hexdump: `docs/ai/tmp/hk_elf_asset_tag_table.py` → `scratch/hk_elf_asset_tag_table.txt`。tag 文字列位置の検索: `tools/analysis/r006/hk_elf_ref_lookup.py --find GIRT` → `scratch/hk_elf_asset_tags_find.txt`（`GIRT` 13 件・`GIRP` 9 件が連続領域に集中）。

```c
struct asset_component_slot {   // 16 bytes
    uint32_t slot;      // 0,1,2,4,5,6,7,8,9,0x0a,0x0c ...（component 位置）
    uint32_t tag;       // 'GIRP' / 'GIRT' / 'GIPS' / 'GIRA' / 'GIEC' / 'GIDC' / 'GISE' / 'GIDS'（LE u32）
    uint32_t sub;       // 0 / 1 / 2（同一 tag の区別）
    uint32_t param;     // 0 または small count（例 GIRP で 8 / 4）
};
```

- record は **group 単位**で並ぶ。group は `slot=3, tag=0` と `slot=0x0d, tag=0` の 2 record で終端する（観測全 group で一致）。
- 観測 group 例:
  - `0x2c8e00`: (1,GIRP,0,8) (2,GIRT,0,0) (4,GIPS,0,0) (5,GIRA,0,0) (6,GIRA,1,0) (7,GIEC,0,0) (8,GIDC,0,0) (9,GIDC,1,0) (0x0a,GIDC,2,0) (0x0c,GISE,0,0) + 終端 2
  - `0x2c8ec0`: (0,GIDS,0,0) (1,GIRP,0,0) (2,GIRT,0,0) (5,GIRA,0,0) (6,GIRA,1,0) (7,GIEC,0,0) (8,GIDC,0,0) + 終端 2
  - `0x2c8f50`: (1,GIRP,0,4) (2,GIRT,0,0) (5,GIRA,0,0) + 終端 2
  - `0x2c8fa0`: (1,GIRP,0,0) (2,GIRT,0,0) (5,GIRA,0,0) + 終端 2
- **nested FARC の child tag 集合と一致する**（`GIRP` / `GIRT` / `GIRA` / `GIDC` / `GIPS` / `GIDS` / `GIEC` / `GISE`）。slot 番号は nested FARC descriptor 配列の位置に対応する候補（未確認）。
- 未確定: group とアセット ID / hk_i.idx の category-entry の対応、`param` の意味、`slot` の意味（nested FARC の descriptor index と一致するか）。**対応を断定していない**。

### schema group ポインタ表と dispatch 表（2026-11-27 実測）

`docs/ai/tmp/hk_elf_schema_ptr_table.py` → `scratch/hk_elf_schema_ptr_table.txt`。

- vaddr `0x002c92b0` に **14 個の u32 ポインタ**（`0x2c8df0, 0x2c8ec0, 0x2c8f50, 0x2c8fa0, 0x2c8ff0, 0x2c9050, 0x2c90a0, 0x2c90d0, 0x2c9110, 0x2c9160, 0x2c91b0, 0x2c91d0, 0x2c9220, 0x2c9260`）があり、続けて `0, 0` で終端する。各ポインタは §10 の schema group 先頭を指す。
- 各 group の component 数（slot 値で確認）: `0x2c8ec0`=7（0,1,2,5,6,7,8）、`0x2c8f50`=3（1,2,5・param 4）、`0x2c8fa0`=3、`0x2c8ff0`=4（0,1,2,5）、`0x2c9050`=3（param 4）、`0x2c90a0`=1（2）、`0x2c90d0`=2（2,5）、`0x2c9110`=3、`0x2c9160`=3（param 32）、`0x2c91b0`=1（slot 0x0b）、`0x2c9220`=3（param 4）、`0x2c91d0`=3（0,2,5）、`0x2c9220`/`0x2c9260` 系は (1,2,5) 型。
- vaddr `0x002c92f0` に **13 個の u32 ポインタ**（`0x1443b0, 0x143e10, 0x143c60, 0x143a00, 0x143960, 0x143860, 0x143780, 0x1436a0, 0x1435c0, 0x1434d0, 0x1433e0, 0x143300, 0x143260`）があり、`0, 0, 0` で終端する。全て code 領域（`0x143260..0x1443b0`）を指す。**asset kind 別の handler 候補**。
- 同じく `0x002c9330` に `0x5f464645`（`EFF_`）と `0x00303030`（`000`）の文字列 word が観測される（意味未確定）。
- 未確定: 14 group と 13 handler の対応、kind 番号と hk_i.idx category / nested FARC の対応、handler の実際の役割。code 側 `0x143260..0x1443b0` の命令列解析が次の工程。

### 13 handler 候補の正体（2026-11-27 実測）

`tools/analysis/r006/function_callees.py` → `scratch/r006_handler_callees.txt`。

- 13 ポインタの住所（`0x143260` 他）は **生成コード上の関数開始ではなく、より大きな関数内部の label** である。例: `0x143260` / `0x143300` は `sub_001430B0` 内部の label、`0x1433e0` は `sub_001433A0` 内部の label。jump table 経由の分岐先として生成されている（`docs/ai/known-issues/KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md` の現象と同一系）。
-  enclosing `sub_001430B0` の callee 集合（distinct 12）: `0x11A548`（memcpy 候補）、`0x1201A0`、`0x1433A0`、`0x1473D0`、`0x147660`、`0x1B1C50`、`0x1B22A0`、`0x1B24F0`、`0x1B2550`、**`0x27F8E0`**、`0x2815C0`、`0x281710`。
- `0x27F8E0` は R006 前工程で async semaphore request 経路（`func_29D000` → `func_27F5B0` → `func_29C340`）として特定済みの関数。**asset kind 処理が async IO 要求経路を呼ぶ**ことを示す観測。
- `sub_001433A0` の callee: `0x1201A0`、`0x143480`、`0x147660` 他 7 件。
- 未確定: kind 番号と group の 1:1 対応、jump table 誤分割が pointer 表の住所選択と一致するか（KI-20261126-12 の影響で生成コードの境界が実物とズレている可能性がある）。

### schema 表を使う側の実測（2026-11-27・EE 側 RPC async IO family）

検索: `lui 0x2d` + 負即値（`0x2c92b0 = 0x2d0000 - 0x6d50`、`0x2c8e00 = 0x2d0000 - 0x7200`）で生成コードを走査。`tools/analysis/r006/function_callees.py` → `scratch/r006_29edf0.txt`。

- `0x2c92b0` への参照箇所: `0x1431c4`（`sub_001430B0` 内）、`0x14465c`、`0x29ee1c`、`0x29f2ac`、`0x29f604`、`0x2a0144`。
- `0x2c8e00`（schema group 先頭）への参照: `0x299218`。
- `sub_0029EBD0`（label `0x29edf0`）が **4 個の schema 表ポインタ**を作る: `lui 0x30` + `addiu -0x6D50 / -0x6D40 / -0x6D30 / -0x6D20` → `0x2c92b0`、`0x2c92c0`、`0x2c92d0`、`0x2c92e0`（14 個 group pointer 表の先頭 4 件）。
- 同じ block で **global `0x3924A0`** を `lui 0x39` + `lw 0x24A0($v0)` で読み、`sltiu $at, $a1, 0xB`（< 11）で範囲検査し、`(idx << 2) + 0x2c9310` からコードアドレスを読んで `jr` する。`0x2c9310` は §10 の 13-code pointer 表（`0x2c92f0` 開始）の **index 8..12** にあたり、取り得る値は `0x1435c0`、`0x1434d0`、`0x1433e0`、`0x143300`、`0x143260`（index 5..10 は 0）。
- `sub_0029EBD0` の callee は 21 件で、全て `0x29Exxx` / `0x29Fxxx` / `0x2A0xxx` / `0x2A2xxx` 系（R006 で SIF RPC async IO family として特定済みの範囲）。
- したがって **schema 表は EE 側の RPC async IO family 側から参照されている**ことが観測で確認できた。kind index の供給元（global `0x3924A0`）がどこで設定されるかは未確定。

## 11. nested FARC child tag → payload magic（2026-11-27 実測で確定）

`tools/analysis/r006/hk_child_payload_dump.py` → `scratch/hk_child_payload_dump.txt`。child 実体は `absolute = parent_region_start + child_region_start` にある（§7 の規則で参照できた）。

| child tag | payload magic | 観測 |
|---|---|---|
| `GIRP` | `PALH` | palette 候補 |
| `GIRT` | `TEXH` | texture 候補 |
| `GIRA` | `ANMH` | animation 候補 |
| `GIDC` | `COLH` | color 候補 |
| `GIPS` | `GIPS`（tag 自体が magic） | 索引/テーブル候補 |
| `GIDS` | `SCRT` | script/scene 候補 |
| `GISE` | `VAGp` | 音声（PS2 VAG/SPU2 ヘッダと整合。`ryuugeki.aif` 名前が埋める例あり） |
| `GIDK` / `GIEC` | （span 0 の空 child として観測） | 未使用候補 |

- 例（GICH nested FARC @`0x5a4000`・parent_region=`0x00000000`）: GIRP rel 0 span 0x800 / GIRT rel 0x800 span 0x333000 / GIRA rel 0x333800 span 0x11800 / GIDC rel 0x345000 span 0x2800 / GIPS rel 0x347800 span 0x1800 / GIDS rel 0x349000 span 0x1b000 / GISE rel 0x364000 span 0x22800。
- GIRP（PALH）header 例: `w1=0x1a0`、`w3=5`、subtable offset 列 `0x70, 0xbc, 0x108, 0x154`（**stride 0x4C = 76 bytes**）。
- PALH subtable（76 bytes）の実測形: `{ u32 0x00200101; u32 0; u32 running; 32 × u16 }`。`running` は subtable 間で 0x7c → 0xc8 → 0x114 → 0x160 と **0x4C 刻みで増加**（件数ではなくオフセット/サイズの累乗候補）。末尾 64 bytes = u16 32 個で、値域は 0x8000 台〜0xffff（例: `ffff 8842 9ce7 94a5 ...`）。**色エンコード（5-5-5 / 5-5-5-1 / luminance）は未確定**。
- 小型 PALH（`w1=0x40`・`w3=1`）では subtable offset 列が header 内 `0x14` に置かれ、`0x20..0x3F` に u16 16 個の ramp が入る（§9 の観測と整合）。
- GIRT（TEXH）header 例: `w1=0x332b60`、`w2=0x00010004`、`w3=0x220`、`w4=0x2febe0`、`w5=0x33f80`、続けて **stride 0x158（344 bytes）の u32 offset 列**（`0x8a0, 0x9f8, 0xb50, 0xca8, 0xe00, 0xf58, 0x10b0, 0x1208, 0x1360, 0x14b8, ...`）。別の TEXH 例（`0x42b000`）では `0x20` 以降が offset 列ではなく header field（`0x2c, 0x364, 0x57c, ...`）であり、**offset 列の有無・開始位置は entry ごとに異なる**。
- TEXH payload の先頭データ（`0x800` の例では +0x8a0、`0x42b000` の例では +0x2c）は **small u16 値と `0xffffffff` sentinel を含む record 列**として観測される（例 `00 00 0a 00 1d 01 78 00 ... ff ff ff ff ...`）。4bpp nibble 分布は 0 が支配的（253/512・291/512）、distinct byte 34〜38。**pixel storage 形式（4/8/16/24/32 bpp・swizzle・mipmap）は未確定**。
- GIDC（COLH）header 例: `w1=0x1110`、`w3=0x220`、続けて stride 4 の offset 列（`0x890, 0x894, 0x898, ...`）。
- GIPS は `w1=0x1110`・`w3=0x220` の後に `(index, 0)` 対の列（0,0 / 1,0 / 2,0 ...）。
- GIDS（SCRT）header 例: `w1=0x1aa10`、`w2=3`、`w3=0x3390`。

### まだ未確定

- PALH の 72-byte subtable の中身（色数・色形式）。GIRT の stride 376 が frame 単位か tile 単位か、pixel format と swizzle 有無。COLH / ANMH / SCRT の field 意味。
- child tag と §10 の schema group `slot` 値の対応（GIRP=slot 1、GIRT=slot 2、GIRA=slot 5/6、GIDC=slot 8/9/0x0a、GISE=slot 0x0c、GIPS=slot 4、GIDS=slot 0、GIEC=slot 7 と一致するが、**対応の断定には lookup 経路の証明が必要**）。

## 12. IOP 側 RPC サーバ image の特定（2026-11-27 実測）

`tools/analysis/r006/iop_rpc_cid_scan.py` → `scratch/r006_iop_rpc_cid_scan.txt`。

- `scratch/extracted/modules_module.pak`: ELF（entry `0x3c4`、PT_LOAD `off=0xa0 vaddr=0x0 filesz=0xc40`）。含む IRX / 文字列: `sifman`、`sifcmd`、`SIFDMA`、`sceSifSetDma`、`cdvdman`、`cdvdstm`、`PsIIcdvdstm`、`sio2man`、`SIO2MAN`、`sio2d`、`loadcore`、`modload`、`thbase`、`unloaded`。**EE が `sceSifSetDma` で IOP へ送る IRX pack**（run26 の DESC 3 分割 `0x1470 / 0x3d30 / 0x2c20` と対応）。
- `scratch/extracted/modules_ioprp310.img`: ELF ではない（size `0x43f51`）。含む文字列: `IOP_SIF_manager`、`IOP_SIF_rpc_interface`、`FILEIO`、`FILEIO_service`、`File_Manager`、`Fileio`、`PsIIfileio`、`CDVDFSV`、`CDVDMAN`、`CdSearchFile`、`CD_cachefile`、`Cachefile`、`LOADFILE`、`LoadFile`、`Moldule_File_loader`、`LoadModuleByEE`、`LOADCORE`、`MODLOAD`、`PsIIloadcore3100`。**libsd 系の IOP RPC サーバ image（FILEIO / LOADFILE / CD 系サービス）**であることが文字列で確認できた。
- EE 側で観測した id（server queue `0x80011300 / 0x8001131C / 0x8001131E+k`、client call `0x80011301 / 0x80011303 / 0x80011305`）の **即値一致は両ファイルとも 0 件**。登録値は実行時に構成される（lui/ori 合成または定数テーブル）ため、即値検索では特定できない。
- 未確定: CID 数値と FILEIO / LOADFILE サービスの 1:1 対応、request packet `0x360280`（0x90 bytes）の field が FILEIO の which/引数列と一致するか、IOP 側の handler 住所。次は `ioprp310.img` のヘッダ形式特定と、EE 側 packet 生成（`sub_00299380`）の field 意味の対応取り。

- **アセット ID と (category, entry index) の対応**。索引は ID を持たず、ELF 側の `GIBM"V` テーブル（asset id `0x2711`..`0x2726`）と GIBM entry 21 件の対応は件数一致以上の根拠が無い（`docs/ai/tasks/2026-11-26-r006-asset-formats.md` §R006 asset dynamic entry）。
- **カテゴリタグの意味**。`GICH` / `GIBG` / `GICP` / `GIS2` などが何を指すかは命令列側で未確定。空カテゴリ 8 件の用途も未確定。
- **圧縮の有無**。`data_size` と payload magic の関係、0x800 パディングが圧縮ブロック境界かアラインメントのみかは未確定。
- **nested FARC の child 配置規則**（`GIRP` / `GIRT` / `GIRA` / `GISV` の offset/size/flags の意味）は未確定。
- **EE 側が索引をどの経路で要求するか**（`hk_i.idx` の category/entry を RPC 要求へ変換するコード経路）は未特定。entry block table `0x35D700` は category 0..1・entry 0 のみで使用されており、この 749 entry 対応表ではないことを実測で確認済み。

## 13. EE 側 request packet `0x360280` の field 仕様（2026-11-27 命令列で確定）

`sub_00299380($a0 = request object, $a1 = dest, $a2 = dest+0x80)` が packet base `0x360280`（`lui 0x36` + `addiu 0x280`）へ書く順序を実測（生成コード `0x2993c8..0x299408`、byte copy loop `0x299410..`）。

| packet offset | 供給元 | 観測された値 |
|---|---|---|
| `+0x00` | `object+0x00` | `sub_0029A268` は `|= 1`、`sub_00298D60` 系の request object は `2` |
| `+0x04` | `object+0x04` | `sub_0029A268` は `1`、request object 初期値 `0` |
| `+0x08` | `object+0x08` | entry index（`sub_00298D60` が `+8 = entry` を書く） |
| `+0x0C` | `object+0x0C` | 初期値 `0` |
| `+0x10` | `object+0x10` | 初期値 `0` |
| `+0x14..0x23` | `object+0x14..0x23` を 1 バイトずつ copy（`lbu`/`sb` loop） | 16 bytes の name / param block |
| `+0x28` | 引数 `$a1` | dest buffer（`0x35FC80 + (category+entry)*640` 候補） |
| `+0x2C` | 引数 `$a2` | `dest + 0x80`（`sub_0029A268` が渡す） |

- RPC 呼び出しは `func_106830($a0=rpc handle 0x360180, $a1=cid, $a2=0, $a3=0x360280, $t0=0x90, $t1=0x360280, $t2=0x90, $t3=0)` → **send / recv とも 0x90 (144) bytes**、同一バッファを send・recv 両方に使用。cid は `0x80011301`（`sub_00299380` 経由）、`0x80011303`（`sub_00299570` 経由）、`0x80011305`（`sub_002992B0` 経由）。
- 前提として `0x2E70F0` flag（RPC 初期化完了）を確認し、`0x360A40` semaphore を WaitSema する。
- 未確定: `+0x00` の kind 値（1 / 2）の意味、`+0x14..0x23` の 16 bytes が名前列か LBA/size 組か、IOP 側がこの 144-byte packet をどう解釈するか。

## 14. 確定していない事項

- **アセット ID と (category, entry index) の対応**。索引は ID を持たず、ELF 側 `GIBM"V` テーブル（asset id `0x2711`..`0x2726`）と GIBM entry 21 件の対応は件数一致以上の根拠が無い。
- **カテゴリタグの意味**（`GICH` / `GIBG` / `GICP` / `GIS2` 等）。空カテゴリ 8 件（GIOB / GICN / GIBU / GIS1 / GIIT / GIMS / GIEF / GIET）の用途。
- **圧縮の有無**。`data_size` と payload magic の関係、0x800 パディングが圧縮ブロック境界かアラインメントのみかは未確定。
- **PALH の色エンコード**（subtable 末尾 u16 32 個、小型 entry の ramp 16 個）。
- **TEXH / GIRT の pixel storage 形式**（bpp・swizzle・mipmap・寸法・stride 0x158 の意味）。
- **COLH / ANMH / SCRT / GIPS の field 意味**。
- **EE 側が 749 entry をどの経路で要求するか**。entry block table `0x35D700` は category 0..1・entry 0 のみで使用（749 entry 対応表ではないことを実測で確認済み）。schema 表は `sub_0029EBD0` 系（RPC async IO family）から参照されるが、kind index の供給元は未特定。
- **CID 数値と IOP サービス（FILEIO / LOADFILE）の対応**、request packet `0x360280` の field 仕様、IOP 側 handler 住所。

## 15. 関連

- `docs/ai/tasks/2026-11-26-r006-asset-formats.md`（payload ヘッダ観測・GIBM 解析経緯）
- `docs/ai/reference/hokuto-data-sources.md`（出典）
- `docs/ai/reference/external-input-paths.md`（ISO パス・抽出物の置き場）
- `docs/ai/known-issues/KI-20261126-04-hokuto-asset-filenames-missing.md`（ファイル名が存在しない問題）
