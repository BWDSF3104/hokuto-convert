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

## 9. TEXH コンテナ仕様（2026-11-27 実測 + ELF 側再配置コードで確定）

実測: `tools/analysis/r006/hk_texh_records.py` → `scratch/hk_texh_records.txt`（全 12 TEXH entry）、`tools/analysis/r006/hk_texh_structure.py` → `scratch/hk_texh_structure.txt`。ELF 側の裏付け: `sub_0025F230`（`0x25f230..0x25f340`）が `"TEXH"`（`lui 0x4858` + `ori 0x4554`）を確認して **section 相対 offset を絶対 pointer へ in-place 変換**する。生成コード検索: `rg "lui .*0x4858"` → `0x25f260`。

### 9.1 header（0x40 byte）

| offset | 内容 | 実測 |
|---|---|---|
| `0x00` | magic `"TEXH"` = `0x48584554` | 12/12 |
| `0x04` | `w1` = block data 終端 = 署名文字列の開始位置 | 12/12 で `sig == w1` |
| `0x08` | u16 format = `4` | `sub_0025F230` が `lh 0x8` の値が 4 でない構造を拒否 |
| `0x0A` | u16 flags（bit0 = 1 必須、bit15 = 再設定済み marker） | 同関数が `bit0` を検査し、処理後に `ori 0x8000` を書き込む |
| `0x0C` | u32 **section 数**（GICH 系 = 3、GIOT[3] = 1） | 同関数のループ回数 |
| `0x10` | `w4` = block data 総 length | 12/12 で `w4 == sig - w5` |
| `0x14` | `w5` = block data 開始 offset | 11/12 で最初の block の off と一致（GIOT[3] は header 形状が異なる） |
| `0x20..` | section 数個の u32 **相対 offset 表**（stride 0x4、実行時に絶対 pointer へ書換） | `0x2c, 0x364, 0x57c`（GICH[16]） |
| 末尾 | `0xffffffff` sentinel | 12/12 |

- `w4 + w5 == w1` が 12/12 で成立 → **`w1` は block data の終端位置**（署名はその直後）。
- `w9` = section 2 record の位置 = `0x44 + 0x20 * count`（11/12）、`w10` = section 3 record の位置 = section 2 終端（11/12）。

### 9.2 section record と entry 表

section 数だけある record（各 0x18 byte 目から sub-table）。record 先頭 = `{u16 flags; u16 entry 数}`、sub-table は **stride 0x20（32 byte）**。

| section | record 位置 | entry 数 | record tag | 備考 |
|---|---|---|---|---|
| 1 | `0x2c` | `count`（header `0x2e` の u16 = §8 の entry 数と一致） | `0x00066020` | 12/12 で entry 数 == `count` |
| 2 | `0x2c + 0x20*count + 0x18`（= `w9`） | 12〜16 | `0x00066822` | |
| 3 | section 2 終端（= `w10`） | 1 | `0x00066822` | 12/12 で 1 件 |

entry（32 byte）:

```c
struct texh_entry {           // 32 bytes
    uint32_t tag;             // 0x00066020 (section1) / 0x00066822 (section2,3)
    uint32_t block_off;       // TEXH base からの相対（実行時に絶対 pointer 化され得る）
    uint32_t block_off_dup;   // block_off と同値（全 501 entry で一致）
    uint32_t block_size;
    uint32_t sentinel;        // 0xffffffff（実行時は +0x10 / +0x12 へ再計算値が書かれる）
    uint16_t w, h;            // rect 寸法（x1-x0 == w、y1-y0 == h。128×128 が 500/501 件）
    uint16_t x0, y0, x1, y1;  // 配置 rect
};
```

- **rect は全 entry で `x1-x0 == y1-y0 == 0x80`（128×128）**（section 3 の 1 件のみ 256×256）。
- section 1 の rect 格子: **5 列 × ceil(count/5) 行、cell 128×128、原点 (43,8)** — 12/12 entry で同一（x = 43,171,299,427,555,683 / y = 8,136,264,…）。
- section 2 の rect 格子: 4 列が主、原点は entry により (0,0) または (24,9) など。**格子と header の (640,800)/(640,1024) の関係は未確定**。
- block 配置: 全 501 block を offset 順に並べた**隣接ギャップ 0 件**、**最終 block の終端 == 署名位置 12/12**。

### 9.3 block 内部（501 block 実測）

```
[16-byte header][1024-byte CLUT][index data]
```

- CLUT = **256 件 × 4 byte `{u8 c0, u8 c1, u8 c2, u8 alpha}`**。**alpha は 12/12 entry で `{0x00, 0x80}` のみ**（例: alpha 0 が 41 件・0x80 が 10711 件）。色 byte の下位 3 bit が 0 の割合は 59〜69% で、**5-bit 値から展開した表ではない**（8-bit 直指定）。同一 section 内の全 block で CLUT が一致（section 1: 24/24、GIOT[3]: 18/18）。section 間では異なる（section 1 先頭 `00000080 22367480` / section 2 先頭 `01010180 05050580`）。**c0/c1/c2 の R/G/B 順は未確定**。
- block header（u16 × 8）:
  - section 1: `[A, 1, 8, 128, 128, 128, B, 3]`
  - section 2 / 3: `[X, 1, 8, 128, 128, 128, 128, X]`
  - 固定部 `1, 8, 128, 128, 128` は 501/501 で一致。**`u16[0]` (=A) と `u16[6]` (=B) は index data 内の sub-stream 開始 offset**（§9C.1）。`u16[7]` は decoder 選択に使う selector（`3 → 2`、`1 → 0`、その他 → 1）。
- **index data 長は常に 16 byte の倍数**（501/501）。
- index data の中身は nibble 偏り（section 1 例は `0xaa` が支配的、section 2 例は `0x55` が支配的）→ 背景 index を持つ 4-bit 系データの候補。**ただし 2-byte `{index,count}` RLE 假设は 501/501 で pixel 総数が rect 面積 16384 と一致せず棄却**。

### 9.4 未確定（推測で埋めない）

- index data の符号化（圧縮か、tile 実寸法、swizzle 有無）。次の観測: block header の `1,8,128,128,128` を読む **decoder 関数**の特定（`sub_0025F230` 系の呼び出し元、`func_25FEB0` 周辺）。
- header `A` / `B` / `X` の意味、section 1 格子原点 (43,8) と header (640,800) の関係。
- PALH（327 件）の on-disk ヘッダ field 意味。ELF 側 `sub_0025F500`（`0x25f500..0x25f930`）は on-disk 解析ではなく **メモリ上の PALH object（32 byte: `"PALH"`, u16 count=1 @0x08, flags @0x0A, u32 1 @0x0C, self-ptr @0x10, u8 type @0x14, u8 2 @0x15, u16 @0x16/0x18/0x1A, data-ptr @0x1C）を構築する**処理であり、on-disk PALH の field 対応は未確定。
- PALH の ramp（`0x20..0x3F` の u16 16 個）と subtable（stride 0x4C record `{0x00200101, 0, running, u16×32}`）の色形式。


### 9.5 TEXH accessor 群と handler 接続（2026-11-27 命令列で確定）

`tools/analysis/r006_callers.py 25F230 25FEB0 25F500` → `scratch/r006_callers.txt`。disasm: `tools/analysis/r006_dump_func_disasm.py sub_0025EDD0 sub_0025EE70 sub_0025EED0 sub_0025EF60 sub_0025FEB0`。

- `func_25F230`（§9.1 の再設定）の caller: `sub_00143930`（`0x143a4c`）、`sub_00143D70`（`0x143db8`）、`sub_00145170`（`0x145258` と `0x1452e4` の 2 回）、`sub_001454E0`（`0x145518`）、`sub_001456A0`（`0x1456e8`）。**§10 の 13-code pointer 表が指す `0x143260..0x1443b0` 領域と同じ asset handler family**（`0x143930` / `0x143D70` は表の指す範囲内）。
- `sub_00145170` は TEXH asset の loader: `lhu 0x6($a0)` と `lh 0xC($a0)`（asset record の u16 / u16）を読み、`func_25EDD0` → `func_25F230` → `func_25EF60` / `func_25EE70` / `func_25EED0` / `func_25FB90` / `func_263270` を呼ぶ。
- **`sub_0025EF60(base, section_index)`**: `u16 @base+0x0A` の bit15（`0x8000`）が立っていれば `*(u32*)(base+0x20 + idx*4)` をそのまま返し、立っていなければ `*(u32*)(base+0x20 + idx*4) + base` を返す → **section 表は base+0x20・stride 4・未再設定時は base 相対**（§9.1 を命令レベルで確認）。
- **`sub_0025EED0`** は entry を返す helper（`func_25EF30` 経由）で、`lhu 0x10(entry)` が `0xFFFF` でない場合に `func_264780(entry)` を呼ぶ → §9.2 entry の `+0x10` sentinel（u32 `0xffffffff`）と整合。
- `sub_0025FEB0(obj, idx)` は `*(u32*)(obj+0x10 + idx*4)` を返す**メモリ上 object** の accessor（`sub_0025F500` が構築する 32-byte object 側。on-disk 配置ではない）。

### 9.6 TEXH → GS upload の command path（2026-11-27 命令列で確認）

- `sub_00145170`（`0x145170..0x1454e0`）: TEXH container を `func_25EDD0` / `func_25F230` で再設定後、`func_120190` / `func_1201A0` / `func_145FC0` で **32 byte アライン済みの作業バッファ**（`(*(s2+4)+0x20)` を 0x1F で丸め）を確保し、`func_263270` を呼ぶ。
  - 引数: `a0 = $a0(v0)`、`a1 = $s1`（バッファ）、`a2 = $s6 - $s0`（size）、`a3 = lh 0x20($s3)`、`t0 = $s2`（TEXH base）、**`t2 = 0x1454E0`（block 処理 callback 関数ポインタ）**、`t3 = lhu 0x6($s5) | ((lh 0xC($s5) & 1) << 16)`。
- `sub_00263270`（`0x263270..0x2632e0`）は global **`0x314AE4`**（`lui 0x31` + `addiu 0x4AE4`）の command struct へ `a0→+4`、`v0|0x8000→+0`、`a1→+8`、`a2→+0xC`、`a3→+0x1C`、`t0→+0x18`、`t3→+0x28`、`t2→+0x2C`、`0→+0x10(u16)`、`0→+0x20/+0x24`、`sp[0]→+0x14` を書き込む **GS / transfer 要求の setup**。struct 先頭の bit `0x8000` は `lw 0x0($t4)` の bit 検査で排他制御されている。
- callback `sub_001454E0`（`0x1454e0..0x1456a0`）: `func_25F230`（再設定）→ `func_25EFA0` → `func_147660` / `func_145E60` / `func_145E90` → **`func_1CB270` と `func_1CAC20` を 2 組**（GS texture upload 候補）→ `func_1B2550` / `func_1467B0` / `func_145E10` / `func_1B2430`。**pixel format を確定するには `func_1CB270` / `func_1CAC20` の命令列（GS PSM 指定）を見る**。
- `sub_00145170` 内 `0x1452f0..0x145314`: `lw 0x0($s3)` の値で分岐（`< 0xA` / `< 0x755D` / `< 0x7573`）→ asset kind / id 範囲分岐の候補（意味未確定）。

## 9A. PALH palette 色エンコード（2026-11-27 全 327 entry 実測で確定）

`tools/analysis/r006/hk_palh_palette_decode.py` → `scratch/hk_palh_palette_decode.txt`。

集計: `entries=327, sig==w1=324, subtables=63, subtable_running==offset+12=63, subtable_word1==0=52, colors_total=2016, colors_bit15_set=2016, colors_gray_555=318, entries_with_subtable=25, entries_no_subtable=302`。

### 確定

- **PALH の色は u16 の 1:5:5:5**（bit15 = 1、続く 5-bit × 3 が各チャンネル）。根拠:
  - 検出した全 2016 色（63 subtable × 32）で **bit15 が 2016/2016 で 1**。
  - 5-bit 分割すると各フィールドが 0..31 全域・distinct 32。
  - **3 個の 5-bit フィールドが完全一致する「灰色」が 318/2016（15.8%）**。15-bit 値を無作為と見なした場合の期待値 0.1% を大きく超え、5:5:5 分割が実構造であることを統計的に支持（GICH[0] の列は (2,2,2)(5,5,5)(7,7,7)(11,11,11)… の灰色 ramp、GICH[41] は (19,0,0)(23,3,0)(27,11,0)(31,15,0)(31,19,7)… の ramp）。
  - `0x8000` = 黒、`0xffff` = 白が複数 entry で先頭/終端に出現。
- **subtable record（stride 0x4C・63 件）**: `{u32 tag=0x00200101; u32 word1; u32 color_array_offset; u16 color[32]}`。**`color_array_offset == record 位置 + 0x0C`（63/63）**。`word1 == 0` は 52/63。
- entry 分類（0x40 の word）: **署名文字列が 0x40 に始まる small entry 208 件**、**0x40 から u16 色対が並ぶ entry 83 件**（両 half とも bit15 set）、`0x00200101` subtable を持つ entry 25 件、その他 11 件。
- 5-bit フィールドの **R/G/B の並び順（bit14..10 が R か B か）は未確定**。TEXH 側 CLUT（4 byte `{b,g,r,a}` 候補）との byte 順も含め、実描画または GS レジスタ仕様での確認が必要。

### 未確定

- subtable 数と palette 数、`word1`（非 0 の 11 件）の意味、色配列の長さ（32 超の列があるか）。
- PALH と nested FARC child `GIRP` / `GIDC` の対応（§11 の tag→magic 対応は実測済みだが、どの palette がどの texture に対応するかは未確定）。

## 9B. TEXH entry の実行時 texture record 展開（2026-11-27 命令列で確定）

`tools/analysis/r006_dump_func_disasm.py sub_0025EFA0 sub_0025EF30 sub_00264780 sub_002647D0 sub_00264C10 sub_00290CB0 sub_00290F60` → `scratch/r006_dump_func_disasm.txt`。

- `sub_0025EFA0(containerA, containerB)`: B の `lw 0xC`（section 数）で反復し、`func_25EF60(B, s)` → section record、`lh 0x2(record)` → entry 数で反復、`func_25EF30(B, s, i)` と `func_25EF30(A, s, i)` を `func_2647D0(entryA, entryB)` へ渡す。**同一 index の entry を A 側へコピーする**（`sub_002647D0` は `+0x00` u32、`+0x0C` u32、`+0x10..0x1E` u16 × 8 を転写し、`+0x04` / `+0x08` の block pointer を写さない）。
- `sub_0025EED0` は `lhu 0x10(entry) != 0xFFFF` の場合に `func_264780(entry)` を呼ぶ → **`+0x10` が未計算 sentinel のままなら展開する**という意味。
- `sub_00264780(entry)`: `func_264C10()`（pool `0x30CEAC` からの確保）→ `entry+0x12`、`func_1241C0(0x30CEAC, entry+0x12)` の `+0x04` → `entry+0x10`、`func_290CB0(entry)`。
- **`sub_00290CB0(entry)`** が global **`0x322B80`（`lui 0x32` + `addiu 0x2B80`）の 64-byte record 表**（index = `entry+0x10`、`sll 6`）を埋める:

| record offset | 供給元 | 意味 |
|---|---|---|
| `+0x00` | `sd $zero`（block pointer が 0 の場合 memset 0x40） | block 無しは zero |
| `+0x08` | `ceil(ceil(w/128)*128 / 64)`（0 のとき 2） | GS 64 px 列数 |
| `+0x0C` | `func_290F60(w)` = **floor(log2(w >> 1))** | GS log2 寸法 |
| `+0x10` | `func_290F60(h)` = **floor(log2(h >> 1))** | GS log2 寸法 |
| `+0x14`, `+0x28` | `-1` | 未使用/初期値 |
| `+0x18`, `+0x26`, `+0x3E` | `0` | 初期値 |
| `+0x1C` | `entry+0x04`（block 絶対 pointer） | block 位置 |
| `+0x20` | `(tag >> 16) & 0xF == 6 ? 0 : 1` | tag 上位 nibble 由来の mode（観測 tag は全て 6 → 0） |
| `+0x22` | `entry+0x14`（u16） | **width** |
| `+0x24` | `entry+0x16`（u16） | **height** |
| `+0x2C` | `ceil(ceil(w/128)*128 * ceil(h/64)*64` を 128 単位へ丸め `+0x400` を 256 単位で丸め | GS buffer 要求量 |
| `+0x34` | `(tag & 0x10) == 0 ? 8 : 4` | **bpp 候補**（tag `0x00066020` → 8、`0x00066822` → 4） |
| `+0x36` | `lhu 0x2(block)`（section 1 では 1） | block header 由来 |
| `+0x3C` | `lhu 0xE(block)`: 3 → 2、1 → 0、その他 → 1 | **block header u16[7] 由来の format selector**（section 1 は 3 → 2、section 2/3 は大きい値 → 1） |

- したがって **entry の `+0x14` / `+0x16` は (width, height)** であり、rect の `x1-x0` / `y1-y0` と一致する（§9.2 の "flags" 呼称は廃止）。
- `+0x34` の 8 / 4 は bpp の候補として有力だが、**GS PSM 値または texture quality の可能性を排除していない**。block index data 実測（section 1 最大 1888 byte / section 2 最大 12512 byte、128×128 の raw 8bpp = 16384・4bpp = 8192）はどちらも raw ではなく、**index data は圧縮または部分格納**であることが code 側の寸法計算と併せて示唆される。

### 9B.1 index data 寸法の実測分布（2026-11-27・`hk_texh_records.py` の `index_len tableA/B/C`）

| table | tag | `+0x34` | n | min | max | mean | 1 px あたり（128×128 = 16384 px / 256×256 = 65536 px） |
|---|---|---|---|---|---|---|---|
| A | `0x00066020` | 8 | 20〜35 | 192 | 2016 | 658〜816 | 0.040〜0.050 byte/px |
| B | `0x00066822` | 4 | 14〜16 | 160 | 14432 | 5519〜6448 | 0.34〜0.39 byte/px |
| C | `0x00066822`（rect 256×256） | 4 | 1 | 33872 | 46560 | 33872〜46560 | 0.52〜0.71 byte/px |

- **`+0x34` を bpp と読む解釈は実測と矛盾する**: 値が 4 の table B/C の index data が、値が 8 の table A より 7〜8 倍大きい。したがって `+0x34` は bpp ではなく **PSM / quality / transfer mode の selector** として扱うのが妥当（確定はしていない）。
- table C の 0.52〜0.71 byte/px は 4bpp raw（0.5 byte/px）に近く、table B はその 0.67 倍、table A は 0.09 倍。**同一 codec で内容の圧縮率が大きく変わる**（または table A が sparse 格納）ことを示す。raw 格納の仮説は 3 table すべてで棄却。

## 9C. TEXH block decoder と展開後サイズ（2026-11-27 byte 精度再現まで確定）

`tools/analysis/r006_dump_func_disasm.py sub_002903F0 sub_00290600 sub_00290880` → `scratch/r006_dump_func_disasm.txt`。
再現検証: `python tools/analysis/r006/hk_texh_decoder.py` → `scratch/hk_texh_decoder_all.txt`。

### 展開と呼び出し（`sub_002903F0`）

- 64-byte texture record（`$s3`）を読み、`record+0x28 == -1`・`record+0x20 == 0`・`record+0x3C == 0` を検査。
- 期待展開サイズは `record+0x34` で分岐する。観測 TEXH tag（`0x00066020` / `0x00066822`）は bit `0x10` を持たず、`sub_00290CB0` は `record+0x34 = 8` を書く。この場合の期待サイズは `s0 = ceil(w * h / 16) * 16`（`mult` → `addiu 0xF` → `sra 4` → `sll 4`）。128×128 → **16384 byte**、256×256 → **65536 byte**。
- `record+0x34 == 4` の分岐も命令列に存在し、その場合は `floor(w * h / 2)` を 16 byte 単位へ丸める計算になる。ただし観測 TEXH block では `record+0x34 = 8` の例のみ再現済み。
- `record+0x3C == 2` なら `func_290600(block, dst, 2)`、`record+0x3C == 0` なら raw copy 候補、それ以外なら `func_290880(block, dst, 2)` を呼ぶ。返り値（書き出し byte 数）を `s0` と比較し、不一致なら `func_105448(0x2FF8AA0)`（`lui 0x30` + `addiu -0x7560`）のエラーメッセージ経路。
- `sub_00290CB0` の selector 変換: block header `+0x0E` が `3` なら `record+0x3C = 2`、`1` なら `record+0x3C = 0`、それ以外なら `record+0x3C = 1` 相当。したがって観測 TEXH では **selector 3 → `func_290600`**、**selector 1 以外 → `func_290880`**、**selector 1 → raw copy 候補**である。

### 9C.1 index data の sub-stream 構造（確定）

`sub_00290600` / `sub_00290880` の観測経路では cursor base は `block + 0x410` である。`0x410 = 16 + 1024` = block header + 256-entry CLUT。index data 開始を 0 とすると:

- `func_290600`（selector 3）:
  - 制御 bit stream: `[0, B)`。`B = block header u16[6]`。
  - 4-bit literal stream: `[B, A)`。`A = block header u16[0]`。
  - LZ byte token stream: `[A, index_len)`。
- `func_290880`（selector 1 以外）:
  - 制御 bit stream: `[0, A)`。観測経路では `B` は byte stream 開始に使わない。
  - byte stream（raw literal / copy token / zero-run length）: `[A, index_len)`。
- 全 501 block の再現終了位置は上記 region 内に収まった: `func_290600` で `ctrl_pos <= B`・`lit_pos <= A`・`token_pos <= index_len` が 305/305、`func_290880` で `ctrl_pos <= A`・`byte_pos <= index_len` が 196/196。

### 9C.2 `func_290600` の byte 精度アルゴリズム（確定）

- 制御 bit reader: `lw` で 32-bit LE word を読み、mask は `lui 0x8000` 由来の **`0x80000000`**。bit 31 から bit 0 まで 1 bit ずつ消費し、32 bit 使い切ったら次の 4 byte を読む。
- 4-bit literal reader: `lw` で 32-bit LE word を読み、下位 nibble から 4 bit ずつ 8 個消費する。
- byte token reader: `lw` で 32-bit LE word を読み、下位 byte から 4 byte ずつ消費する。
- 各操作の分岐:
  1. 制御 bit 1 が `0`: 次の制御 bit 2 と 4-bit literal `n` を読む。出力 byte は `n`（制御 bit 2 が 0）または `n | 0x10`（制御 bit 2 が 1）。
  2. 制御 bit 1 が `1`、制御 bit 2 が `1`: byte token `t` を 1 個読む。`distance = (t >> 6) + 1`、`length = (t & 0x3F) + 2`。展開済み出力の `dst - distance` から `length` byte を forward copy する。
  3. 制御 bit 1 が `1`、制御 bit 2 が `0`: byte token `t1`, `t2` を 2 個読む。`distance = t1 + 1`、`length = t2 + 3`。`distance == 1 && length == 3` なら終端。そうでなければ forward copy する。
- 返り値は `dst` へ書き出した byte 数。終端 marker は 3 の 2 番目の分岐でのみ観測される。

### 9C.3 `func_290880` の byte 精度アルゴリズム（確定）

- 制御 bit reader は `func_290600` と同じ（32-bit LE word、bit 31..0）。
- byte reader は 32-bit LE word から下位 byte ずつ 4 byte 消費する。
- 各操作の分岐:
  1. 制御 bit 1 が `0`: byte stream から 1 byte を raw literal として出力する。
  2. 制御 bit 1 が `1`、制御 bit 2 が `0`: byte token `t1`, `t2` を 2 個読む。`distance = t1 + 1`、`length = t2 + 3`。`distance == 1 && length == 3` なら終端。そうでなければ forward copy する。
  3. 制御 bit 1 が `1`、制御 bit 2 が `1`、制御 bit 3 が `0`: byte token `t` を 1 個読む。`distance = (t >> 6) + 1`、`length = (t & 0x3F) + 2`。forward copy する。
  4. 制御 bit 1 が `1`、制御 bit 2 が `1`、制御 bit 3 が `1`: byte token `t` を 1 個読む。`t & 0x80` が 0 なら `length = t + 2`、1 なら `length = ((t & 0x7F) + 0x10) << 3`。出力位置が 4 byte 境界になるまで 0 を書き、残り length 分を 4-byte 単位と端数 byte 単位で 0 埋めする。
- 返り値は `dst` へ書き出した byte 数。終端 marker は 2 の分岐でのみ観測される。

### 9C.4 全 entry 再現結果（2026-11-27 実測）

`python tools/analysis/r006/hk_texh_decoder.py` の summary:

- TEXH block 総数: **501**
- selector 3（`func_290600`）: **305/305** が期待サイズちょうどで終端 marker 到達
- selector 1 以外（`func_290880`）: **196/196** が期待サイズちょうどで終端 marker 到達
- sub-stream 境界内: `func_290600` の 3 reader すべて 305/305、`func_290880` の 2 reader すべて 196/196
- したがって TEXH index data の byte 精度抽出は runtime 観測なしで再現可能。展開済み index 列は 1 byte/px で、値域は `func_290600` の literal 起点では `0x00..0x1F`（copy で過去値を複製）になる。

### 9C.5 残る未確定

- `ori 0x10` を立てる literal の意味（2 値组の区別か、CLUT index の上位フラグか）。
- 展開済み 1 byte/px 列の GS 配置（swizzle / PSM）と `record+0x08`（64 px 列数）・`record+0x2C`（buffer 要求量）の関係。
- selector 1 の raw copy 候補の詳細（観測 TEXH block では selector 1 は 0 件）。
- cursor base `0x10` / `0x50` 分岐の到達経路（観測 501 block はすべて `0x410`）。

## 10. ELF 側の asset component schema 表（2026-11-27 実測）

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
- EE 側の `func_106650` は `sceSifBindRpc(client, server_id, mode)` 候補、`func_106830` は `sceSifCallRpc(client, rpc_number, mode, send, ssize, recv, rsize, end_func, end_param)` 候補である。したがって `0x80001300 / 0x8000131C / 0x8000131E+k` は **bind する IOP RPC server id**、`0x80001301 / 1303 / 1305 / 1315..131D / 1363` は **その server に対する rpc_number（function number）** として扱うのが命令列と整合する。
- `modules_module.pak` 内に `lui 0x8000` + `ori 0x13xx` の IOP 側 RPC 登録命令列を実測。登録 code は module off `0x1470` の ELF（`.iopmod` 名 `Dbc_Manager`、`.data` 名 `PsIIdbcman  3100`）にある:
  - raw off `0x32fc`: `sid=0x80001300`, server data `0x2de0`, handler `0x1c88`, buffer `0x2f08`, queue `0x2d80`。
  - raw off `0x3394`: `sid=0x8000131C`, server data `0x2e28`, handler `0x1bcc`, buffer `0x2f98`, queue `0x2d98`。
  - raw off `0x3438`: `sid=0x8000131E + index` の動的登録。server data table base `0x2e70`・stride 68、queue table base `0x2db0`・stride 24、buffer table base `0x3428`・stride 144、共通 handler `0x1b70`。
- `Dbc_Manager` 内部の `0x1730` / `0x1768` / `0x17a0` / `0x17d8` / `0x1848` / `0x18cc` は、socket index を key に device operation table `0x27c0`（stride 40）の function pointer index `0..5` を参照する薄い wrapper である。`0xecc` は loadcore import resolver ではなく、socket 毎の device dispatch として観測できた。FILEIO / LOADFILE への対応はこの段階では未確定。
- `modules_ioprp310.img` には raw data として `0x80001300` が 1 件（file off `0x1e23`）あるが、命令列 pair は 0 件。この image は FILEIO / LOADFILE / CD 系 libsd image であり、ゲーム独自 server id の登録は `module.pak` 側で確認できた。
- 未確定: rpc_number 値と handler 内部の function 番号 switch の 1:1 対応、request packet `0x360280`（0x90 bytes）の field が IOP handler 側でどの引数として解釈されるか。次は `module.pak` の handler `0x1c88` / `0x1bcc` / `0x1b70` 内部と EE 側 packet field の照合。

- **アセット ID と (category, entry index) の対応**。索引は ID を持たず、ELF 側の `GIBM"V` テーブル（asset id `0x2711`..`0x2726`）と GIBM entry 21 件の対応は件数一致以上の根拠が無い（`docs/ai/tasks/archive/2026-11-26-r006-asset-formats.md` §R006 asset dynamic entry）。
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

- RPC 呼び出しは `func_106830($a0=rpc handle 0x360180, $a1=cid, $a2=0, $a3=0x360280, $t0=0x90, $t1=0x360280, $t2=0x90, $t3=0)` → **send / recv とも 0x90 (144) bytes**、同一バッファを send・recv 両方に使用。cid は `0x80001301`（`sub_00299380` 経由）、`0x80001303`（`sub_00299570` 経由）、`0x80001305`（`sub_002992B0` 経由）＝**§13C の表で訂正**（旧記述 `0x80011301` 系は誤り）。
- 前提として `0x2E70F0` flag（RPC 初期化完了）を確認し、`0x360A40` semaphore を WaitSema する。
- 未確定: `+0x00` の kind 値（1 / 2）の意味、`+0x14..0x23` の 16 bytes が名前列か LBA/size 組か、IOP 側がこの 144-byte packet をどう解釈するか。

## 13A. EE 側 channel table `0x35D700` と slot table `0x360A48`（2026-11-27 命令列で確定）

生成コード（`scratch/ps2recomp_out_skip/ps2_recompiled_functions.cpp`）の命令列。逆引き: `tools/analysis/r006_callers.py` → `scratch/r006_callers.txt`。disasm: `tools/analysis/r006_dump_func_disasm.py <func...>` → `scratch/r006_dump_func_disasm.txt`。

### 呼び出し連鎖（実測）

```
sub_00298320 (0x298320)
  └ func_298C10  sub_00298C10 (0x298c10)
       ├ func_298FC8 / func_29A1C0 / func_298EE0 / func_298D60   (i = 0..1)
       ├ func_298CD0
       └ func_298B60  sub_00298B60 (kind, entry)   (kind = 0..1, entry = 0)
            └ func_29A268 (record+0x284, dest)
                 ├ func_299380  → §13 の 144-byte packet を構築
                 └ func_29A790  (slot)
```

`sub_002988D0`（完了側）は `func_29A570` / `func_29A3C8` / `func_29A4A0` / `func_29A6B0` を呼ぶ。

### channel record table（base `0x35D700`・要素 656 byte）

- アドレス計算は `x*5 → *8 → +x → *16` = **x*656**（656 = 41*16）で、`kind` と `entry` の両項が同じ 656 を掛ける → 実効 index は `kind + entry`。
- `sub_00298D60(kind, entry)`（初期化）:
  - `record+0x54 = 0`（state）、`+0x58 = 0`、`+0x5C = 0`、`+0x60 = -1`
  - **request object は `record+0x284`**（`sub_00298B60` は `record+0x54` 基準で `+0x270` を加算して `record+0x284` を渡す）
  - `obj+0 = 2`、`obj+4 = (kind == 1 ? 1 : 0)`、`obj+8 = entry`、`obj+0xC = 0`、`obj+0x10 = 0`
  - `sub_00298AC0(kind, entry, i, 0xF)` を i = 0..0x1F: **`0x35D7E0 + (kind+entry)*656 + i*12`** に `{u32 0; u16 0xF; u16 3; u32 0}`（32 件 × 12 byte 表）
  - `sub_00298A70(kind, entry, 0x2E6FC0)` → `func_11A548`（memcpy）で **`record+0x64` へ 128 byte の template** をコピー
  - `record+0x218 = 0xFF`、`+0x219 = 0`、`+0x21A = 0xFF` …（6 byte 刻みで 12 件）
- `sub_00298B60(kind, entry)`（発行）: `record+0x54 != 0` なら `record+0x14` を返す。そうでなければ
  `sub_0029A268(record+0x284, 0x35D700 + (kind+entry)*640 + 0x2580)` を呼び、結果を `record+0x4C`（slot id）へ保存、成功時 `record+0x40 = record+0x48 = 1`、負値で `0x298bc0` へ再試行。
- `sub_002988D0(kind, entry)`（完了）: `record+0x54 == 1` を要求。`func_29A570(record+0x4C)` の結果を `record+0x38` へ保存。
  - 結果 == 1 → `func_29A3C8(record+0x4C, 0x35D700 + (kind+entry)*640 + 0x2690)` で payload を受け取り
  - それ以外 → `0x35D700 + (kind+entry)*640 + 0x2680` の u32 bitmask（`func_29A4A0` 経由）と **32 byte 表 `0x2E70C0`** を使い、ビット i に対し `func_29A6B0(..., 0x35D700+(kind+entry)*640+0x2690, i)` の返り byte を `record+0x14+i` へ書く（i = 0..0x1F）。ビット無しは `memcpy(record+0x14, 0x2E70C0, 32)`。
  - `record+0x14..0x33` は 32 byte の byte 配列、`record+0x3C` は一時フラグ。

### slot record table（base `0x360A48`・要素 820 byte = 0x334）

- `sub_0029A268(reqobj, dest)`:
  - `dest` は **64 byte 境界必須**（`andi 0x3F` が 0 でなければ `func_105448(0x2FFF9028)` のエラー経路で -1）
  - reqobj から `{+0, +4, +8, +0xC}` と `+0x10..0x1F` の 16 byte をスタックへコピー（reqobj が NULL なら `{kind|1, 1, 0, 0, 0…}`）
  - `func_299380(stack, dest, dest+0x80)`（§13 の packet 構築）
  - 成功時 slot = 返り値、**`0x360A48 + 0x334*slot`** の `+0 = 1`、`+0x10 = dest`
  - `func_29A790(slot)` を呼ぶ
- `sub_0029A3C8(slot, dest)`（受取）: slot record `+0 == 0` なら -1。`func_29A808(slot)` → `func_29A860(slot)` が info ptr を返し、
  **`func_11A548(dest, info+0x1C, byte at info+2)`** = payload が `info+0x1C` に inline で格納され **長さが info+2 の u8** であることを示す。続けて `func_29A990(info+size, 0x360A5C + 0x334*slot)`。
- semaphore `0x360A40` は slot record table の直前（§13 の前提）にある。

### 未確定

- `kind`（0 / 1）と `entry` の意味。`sub_00298C10` のループは `kind = 0..1`・`entry = 0` のみで、**749 entry をこの表経由では発行していない**（§14）。
- `0x2E6FC0` の 128-byte template と `0x2E70C0` の 32-byte 表の内容・意味。
- `record+0xE0` の 32 × 12-byte 表（`0xF` / `3`）と `record+0x264/0x265`・`+0x26C/0x26D`（`sub_002984E0` が読む byte ペア）の意味。

## 13B. EE → IOP → payload の経路図（2026-11-27 確定分のみ）

### EE 側 channel / RPC（§13A・§13 の命令列で確定）

```
sub_00298320 (0x298320)
  └ func_298C10  sub_00298C10        : channel 初期化（kind 0..1・entry 0）
       ├ func_298D60(kind, entry)    : record 初期化  base 0x35D700・要素 656 B
       │     ├ request object = record+0x284  {+0=2, +4=(kind==1), +8=entry, +0xC=0, +0x10=0}
       │     ├ 32 × 12 B 表 @ 0x35D7E0 + (kind+entry)*656 + i*12
       │     └ memcpy(record+0x64, 0x2E6FC0, 0x80)
       └ func_298B60(kind, entry)    : 要求発行
             └ func_29A268(record+0x284, 0x35D700 + (kind+entry)*640 + 0x2580)
                   ├ func_299380      : 144-byte packet @ 0x360280（§13）
                   ├ func_106830      : RPC send 0x90 / recv 0x90・cid 0x80001301（§13C）
                   └ slot record @ 0x360A48 + 0x334*slot  {+0=1, +0x10=dest}

sub_002988D0(kind, entry)            : 完了側
  ├ func_29A570(record+0x4C)         : 完了判定 → record+0x38
  └ func_29A3C8(record+0x4C, 0x35D700 + (kind+entry)*640 + 0x2690)
        └ func_29A860 → memcpy(dest, info+0x1C, u8 info+2)   : payload は info 内 inline
```

**この図の空白（未確定）**: 749 entry（hk_i.idx の category / entry）を要求へ変換する経路。`0x35D700` 表は kind 0..1・entry 0 のみで使用。cid `0x800013xx`（§13C）と IOP 側 FILEIO / LOADFILE サービスの対応（§12: IOP 画像内に CID 即値 0 件）。

### asset 側（§1〜§9C で確定）

```
hk_i.idx (FARC v1)
  header: FARC / version 1 / category_count 18 / total entry 749 / hk_b.bin 参照 @0x58
  descriptor 表 @0x10 (18 件・stride 0x10) → {tag, block_off, block_size, 0}
  block @block_off: {tag, count, region_start, region_span, {data_offset, data_size} × count}
      block_size == 16 + count*8（18/18）
  ↓ hk_b.bin（entry 配置は align_up(off+size, 0x800)。ギャップ 0 件）
  payload magic: FARC 361 / PALH 327 / VAGp 24 / TEXH 12 / magic 無し 20 (GIBM) / SOSB・SDRV・SMLT・0xfdff0000
  nested FARC child tag → magic: GIRP→PALH・GIRT→TEXH・GIRA→ANMH・GIDC→COLH・GIPS→GIPS・GIDS→SCRT・GISE→VAGp
  ↓ TEXH container（§9）
  header 0x40 {magic, block data 終端=署名位置, u16 format=4, u16 flags, section 数}
    + section 表 @0x20（stride 4・相対 offset）→ section record {u16 flags; u16 entry 数}
    + entry 表 @section+0x18（stride 0x20）: {tag, block_off, block_off_dup, block_size,
                                             0xffffffff, u16 w, u16 h, u16 x0,y0,x1,y1}
  ↓ block（§9.3・§9C）
  [16 B header {u16[0]=index data 内 offset A, 1, 8, 128, 128, 128, u16[6]=offset B, u16[7]=selector}]
  [1024 B CLUT = 256 × {c0,c1,c2,alpha∈{0x00,0x80}}]
  [圧縮 index data: 制御 bit @0 / 4-bit literal @B / LZ byte token @A]
  ↓ sub_0025F230（相対 offset → 絶対 ptr）→ sub_002903F0 → func_290600 / func_290880
  展開後 = ceil(w*h/16)*16 byte（1 px = 1 byte index）+ 256-entry CLUT
  ↓ texture record @0x322B80（64 B）{log2(w>>1), log2(h>>1), block ptr, w, h, selector …}
```

**asset 側の空白（未確定）**: 展開済み index 列の GS 配置（swizzle / PSM）、PALH/TEXH の R/G/B 順、GIBM 21 entry の consumer 経路、asset ID ↔ (category, entry) 対応。TEXH 圧縮の byte 精度再現は §9C で確定済み。

## 13C. RPC server id / rpc_number と呼び出し元の対応表（2026-11-27 命令列で確定・CID 値を訂正）

値はすべて `lui $a1, 0x8000` + `ori $a1, 0x13xx` で構築される（直接確認: `0x299050/0x299058`、`0x2990f0/0x2990f8`、`0x299434/0x299444`、`0x299664/0x299674`）。**従来資料の `0x80011300 / 0x80011301 / 0x80011303 / 0x80011305 / 0x8001131C / 0x8001131E` は誤りで、正しくは `0x800013xx` 系**。ELF の data 内にこれらの即値は存在しない（`hk_elf_ref_lookup.py --findhex` で 0 件）＝命令即値でのみ構築。

`func_106650` の命令列は `sceSifBindRpc(client, server_id, mode)` 候補、`func_106830` の命令列は `sceSifCallRpc(client, rpc_number, mode, send, ssize, recv, rsize, end_func, end_param)` 候補である。下表の `bind` 値は server id、`call` 値は rpc_number として扱う。

| 値 | 構築箇所 | 呼び出し元 | 種別 |
|---|---|---|---|
| `0x80001300` | `0x299050`+`0x299058` | `sub_00298FC8` → `func_106650`（`0x29905c`） | bind server id（`a0 = s1+0x180`） |
| `0x8000131C` | `0x2990f0`+`0x2990f8` | `sub_00298FC8` → `func_106650`（`0x2990fc`） | bind server id（`a0 = s1+0x1D0`） |
| 計算値（`$s3` に `ori 0x131E` @`0x299124`） | `0x299168`（`addu $a1, $s2, $s3`） | `sub_00298FC8` → `func_106650`（`0x29916c`） | bind server id（index 付き） |
| `0x80001363` | `0x298f94` | `sub_00298F70` → `func_106830`（`0x298fa8`） | rpc_number |
| `0x80001305` | `0x2992d4` | `sub_002992B0` → `func_106830` | rpc_number |
| `0x80001304` | `0x29932c` | `sub_00299310` → `func_106830` | rpc_number |
| `0x80001301` | `0x299434`+`0x299444` | `sub_00299380` → `func_106830`（`0x299458`） | rpc_number（§13 の 144-byte packet・client `0x360180`） |
| `0x80001302` | `0x299504` | `sub_002994B0` → `func_106830` | rpc_number |
| `0x80001303` | `0x299664`+`0x299674` | `sub_00299570` → `func_106830` | rpc_number |
| `0x80001315` / `0x80001316` / `0x80001317` | `0x29981c` / `0x2998cc` / `0x29997c` | `sub_00299570` 内 | rpc_number |
| `0x8000131D` | `0x299a30` | `sub_00299570` 内 | rpc_number |
| `0x80001318` / `0x80001319` | `0x299b6c` / `0x299ce4` | `sub_00299570` 内 | rpc_number |
| `0x8000131C` / `0x8000131A` | `0x29a00c` / `0x29a0cc` | `sub_00299570` / `sub_0029A070` | rpc_number |

- `func_106650`（bind 候補）の caller は 14 件: `sub_00107770`、`sub_0010AB98`、`sub_0010B0E8`、`sub_0010F238`、`sub_0010F558`、`sub_0010F858`、`sub_0010FA60`、`sub_0010FD48`、`sub_0010FF60`、`sub_001105C0`、`sub_00298FC8`（3 件）、`sub_0029B640`。
- `func_106830`（call 候補）の caller は 68 件。上表は `0x298xxx..0x29Axxx` の asset IO family 分のみ。
- **rpc_number → IOP handler 内部 switch と packet field 対応は §13D で確定**。server 登録は `module.pak` の `Dbc_Manager` (`PsIIdbcman`) にある。残る未確定は import resolver `0xecc` が解決する service index `0..5` の import 名と、packet field の意味（fd / offset / size / buffer pointer / mode）。

## 13D. IOP 側 rpc_number jump table と packet field 対応（2026-11-27 実測）

`python tools/analysis/r006/module_pak_rpc_map.py --out scratch/module_pak_rpc_map.txt`。対象は `module.pak` 内 module off `0x1470`、PT_LOAD raw `0x1510` / vaddr `0`。

- server `0x80001300` の handler `0x1c88` は `rpc_number - 0x80001301` を index とする jump table（vaddr `0x2560`、99 entries）へ分岐する。`0x1d80` は error/unsupported 候補。
- 観測された有効 rpc_number と内部 handler:

| rpc_number | jump target | 内部 call | packet field 観測 |
|---|---:|---:|---|
| `0x80001301` | `0x1cd8` | `0x1940` | `packet+40` / `packet+44` を読み、結果を `packet+36` へ書く |
| `0x80001302` | `0x1ce8` | `0x1978` | `packet+0` を読み、結果を `packet+4` へ書く |
| `0x80001303` | `0x1cf8` | `0x19ac` | `packet+0` を読み、結果を `packet+4` へ書く |
| `0x80001304` | `0x1cc8` | `0x1c28` | `packet+4` を読み、結果を `packet+0` へ書く |
| `0x80001315` | `0x1d08` | `0x19e0` | `packet+0` を読み、結果を `packet+4` へ書く |
| `0x80001316` | `0x1d18` | `0x1a14` | `packet+0` を読み、結果を `packet+4` へ書く |
| `0x80001317` | `0x1d28` | `0x1a48` | `packet+0` を読み、結果を `packet+4` へ書く |
| `0x80001318` | `0x1d38` | `0x1aac` | `packet+0` / `packet+4` を読み、`packet+8` / `packet+12` / `packet+16` / `packet+144` を引数へ渡し、結果を `packet+272` へ書く |
| `0x80001319` | `0x1d48` | `0x1af8` | `packet+0` / `packet+4` を読み、`packet+8` / `packet+12` を引数へ渡し、結果を `packet+140` へ書く |
| `0x8000131A` | `0x1d58` | `0x1b34` | `packet+0` / `packet+4` を読み、`packet+8` / `packet+12` を引数へ渡し、結果を `packet+140` へ書く |
| `0x8000131D` | `0x1d78` | `0x1a7c` | `packet+8` を引数へ渡し、結果を `packet+4` へ書く |
| `0x80001363` | `0x1d68` | `0x1c5c` | `0x8f8` を呼び、結果を `packet+0` へ書く |

- server `0x8000131E+index` の共通 handler `0x1b70` は 144-byte packet を扱い、`packet+0` / `packet+4` を読み、`packet+8` / `packet+12` を引数へ渡して `0x7d0` を呼び、結果を `packet+140` へ書く。これは EE 側 `sub_00299380` が作る 144-byte request packet の field 配置と一致する。
- 残る未確定: `Dbc_Manager` の device dispatch `0xecc` が参照する socket 毎の operation table `0x27c0`（stride 40）の operation index `0..5` の import 名（FILEIO / LOADFILE / CDVD / SIFDMA 等）。`0x1730` / `0x1768` / `0x17a0` / `0x17d8` / `0x1848` / `0x18cc` は operation index `0..5` を呼ぶ薄い wrapper である。
- 外部 corroboration: PS2Recomp 系 DBCMAN 解析資料は、`0x80001300` を DBCMAN main server、jump table base `0x2560`、`0x80001363` version、`0x80001304` status table、`0x80001301` socket creation、`0x80001302` delete、`0x80001303` socket→device、`0x8000131C` socket server、`0x8000131E/F` を 0x90-byte buffer variant としており、今回の `module.pak` 実測と一致する。

## 13E. EE 側 RPC wrapper の packet field 意味（2026-11-27 命令列で確定）

生成コード `scratch/ps2recomp_out_skip/ps2_recompiled_functions.cpp` の `0x299570..0x29a198` 付近。抽出: `docs/ai/tmp/r006_extract_rpc_callers.py` → `scratch/r006_rpc_callers_disasm.txt`。

| rpc_number | EE wrapper | packet field 意味 |
|---|---|---|
| `0x80001303` | `sub_00299570` / `sub_0029A808` | `packet+0 = socket`、reply `packet+4` を slot record `+0xC` へ保存（socket→device） |
| `0x80001315` / `0x80001316` / `0x80001317` | `sub_00299570` 内 | `packet+0 = socket`、reply `packet+4` を返す（socket status / open / close 候補） |
| `0x8000131D` | `sub_00299570` 内 | `packet+0 = socket`、`packet+8 = 2`、`packet+0x10` / `packet+0x14` に arg、reply `packet+4`（ioctl 候補） |
| `0x80001318` | `sub_00299570` 内 | `packet+0 = socket`、`packet+4 = arg`、`packet+8 = send length`、`packet+0xC = recv length`、send data `packet+0x10..`、recv data `packet+0x90..`、result `packet+0x110` |
| `0x80001319` | `sub_00299570` 内 | `packet+0 = socket`、`packet+4 = arg`、`packet+8 = send length`、send data `packet+0xC..`、result `packet+0x8C`（write 候補） |
| `0x8000131A` | `sub_0029A070` | `packet+0 = socket`、`packet+4 = arg`、`packet+8 = recv length`、recv data `packet+0xC..`、result `packet+0x8C`（read 候補） |
| `0x8000131C` | `sub_00299570` 内 | `packet+0 = socket`、`packet+4 = arg`、`packet+8 = send length`、send data `packet+0xC..`、send/recv `0x490`、mode 1（MC2 socket server variant） |
| `0x8000131E+index` | `sub_00299570` 内 dynamic | client table `0x3601F8 + index*0x28`、packet table `0x360800 + index*0xC0`、send/recv `0x90`、mode 1 |

- `sub_0029A570` は slot record `0x360A48 + 0x334*slot` を使い、必要なら `sub_0029A808`（`0x80001303`）で device を結び、`sub_0029A070`（`0x8000131A` read）で payload を読む。
- `sub_0029A3C8` / `sub_0029A4A0` は slot record の info ptr（`+0x10` が指す buffer）から inline payload（`info+0x1C`、長さ `info+2` u8）を受け取る経路である。
- 未確定: これらの wrapper を 749 entry（category / entry）へ接続する schema 表・asset ID lookup。

## 13F. EE 側 FILEIO / fileXio 系 RPC client bind と command 候補（2026-11-27）

生成コード `scratch/ps2recomp_out_skip/ps2_recompiled_functions.cpp` の `0x107770..0x10ab98` 付近。抽出: `docs/ai/tmp/r006_extract_fileio_rpc.py` → `scratch/r006_fileio_rpc_disasm.txt`、caller 逆引き: `python tools\analysis\r006_callers.py func_107770 func_10AB98 func_10B0E8` → `scratch/r006_callers.txt`。

- `sub_00107770` は `func_106650` 経由で RPC server id `0x80000001` を bind する（`0x107820` `lui $a1,0x8000` / `0x107828` `ori $a1,0x1`）。ps2sdk の `fioInit()` は FILEIO server id `0x80000001` を bind するため、この bind は FILEIO client 候補。
- `sub_0010AB98` は `0x80000003` を bind する（`0x10abd8` / `0x10abe0`）。ps2sdk の `SifInitIopHeap()` は iopheap server id `0x80000003` を bind するため、iopheap client 候補。
- `sub_0010B0E8` は `0x80000006` を bind する（`0x10b110` / `0x10b118`）。ps2sdk の `SifLoadFileInit()` は loadfile server id `0x80000006` を bind するため、loadfile client 候補。
- `sub_001070D8` は `func_106830`（`sceSifCallRpc` 候補）の retry wrapper である。`sub_00108D58` はこの wrapper を使い、`0x300000-0xE00` に 0x400-byte path buffer を用意して RPC を送る。
- `sub_00108D58` 内の local wrapper から観測される rpc_number: `6`, `8`, `9`, `0x10`, `0x12`, `0x15`。ps2sdk `FILEXIO_CMDS` では `6=GETDIR`, `8=COPYFILE`, `9=OPEN`, `0x10=GETSTAT`, `0x12=FORMAT`, `0x15=RENAME` に対応する。ただし bind している server id は FILEIO の `0x80000001` であり、ps2sdk の fileXio は `FILEXIO_IRX 0x0b0b0b00` を bind する。したがってこれは「fileXio 風の command 番号を使う FILEIO server 経路」の候補であり、library 名は未確定。
- `sub_00107A08` には rpc_number `0xFE` / `0xFD` の call がある。これは ps2sdk FILEIO / FILEXIO 列挙値には対応しない。custom command 候補。
- 749 entry への接続: まだ未確定。`fileXioOpen` 候補 rpc_number `9` は観測したが、その local wrapper を asset ID / category / entry から呼ぶ caller は特定できていない。

## 13G. CDVD search file / read 経路と HK_I.IDX 読み込み（2026-11-27 実行ログで確認）

実行ログ `scratch/ps2EntryRunner_run35_dltrace.txt` に `sceCdSearchFile` の return pc `0x29af70` で `\DATA\HK_I.IDX;1` と `\DATA\HK_B.BIN;1` が観測された。生成コードでは `0x29af70` は `sub_0029AED0` 内の `jal func_10F238` 直後である。

- `sub_0010F238` は CDVD search file RPC client 候補。`0x10f300` で `lui $a1,0x8000` / `ori $a1,0x597` により server id `0x80000597` を bind する。ps2sdk `libcdvd` の `CD_SERVER_SEARCHFILE` は `0x80000597` である。
- `sub_0010F238` は path を `0x304780` へ 0x100 byte 以内でコピーし、packet size `0x12C`、recv size `4` で `func_106830` を呼ぶ。返り値は 32-byte file record として caller へ返す。
- `sub_002A2220` は generic CD file loader 候補。`func_10FF60`（DiskReady 候補）→ `func_10F238`（search file）→ file size `stack+0x44` から sector count `(size+0x7FF)>>11` を計算 → `func_29E2E0` で buffer 確保 → `func_110180` で CD read RPC 候補を呼ぶ。結果 buffer / size を global `0x392494` / `0x392498` へ保存する。
- `sub_0029AED0` は path を `func_11C330` 経由で CD search packet へ組み立て、`func_10FF60` 後に `func_10F238` を呼ぶ。実行ログの HK_I.IDX / HK_B.BIN search はこの関数内 `0x29af68` の call である。
- `sub_002980B0` は `sub_0029AED0` を path `0x2F8CE0`（`\MODULES\MODULE.PAK;1`）で呼ぶ。別の caller `sub_0014A2E0` / `sub_001CAEE0` 系は runtime 側 buffer や caller 指定 path を使うため、HK_I.IDX 呼び出しの path 供給元は caller ごとに異なる。
- `0x4352` 即値検索で得た FARC magic 候補 13 箇所は、実際には `mtc1` で float register へ送る float 定数（例 `0x43520000`）であり、`FARC` tag 比較ではなかった。この検索は false positive として扱う。

## 14. 確定していない事項

- **アセット ID と (category, entry index) の対応**。索引は ID を持たず、ELF 側 `GIBM"V` テーブル（asset id `0x2711`..`0x2726`）と GIBM entry 21 件の対応は件数一致以上の根拠が無い。
- **カテゴリタグの意味**（`GICH` / `GIBG` / `GICP` / `GIS2` 等）。空カテゴリ 8 件（GIOB / GICN / GIBU / GIS1 / GIIT / GIMS / GIEF / GIET）の用途。
- **圧縮の有無**。`data_size` と payload magic の関係、0x800 パディングが圧縮ブロック境界かアラインメントのみかは未確定。
- **PALH の 5-bit フィールドの R/G/B 並び順**と palette 数・色配列長（色形式そのものは u16 1:5:5:5・bit15=1 で確定、§9A）。on-disk PALH を解析する ELF 側関数は未特定（`sub_0025F500` はメモリ上 object 構築側）。
- **TEXH index data の byte 精度再現は完了**（§9C）。`func_290600`（selector 3）と `func_290880`（selector 1 以外）の制御 bit 順、3 リーダの消費順、終端 marker、sub-stream 境界を全 501 block で再現した。残る TEXH 未確定は `ori 0x10` literal の意味、selector 1 raw path、cursor base `0x10` / `0x50` 分岐、展開済み index 列の GS 配置。
- **COLH / ANMH / SCRT / GIPS の field 意味**。
- **EE 側が 749 entry をどの経路で要求するか**。entry block table `0x35D700` は §13A の命令列で **kind 0..1・entry 0 のみの channel 表**であることを確認（749 entry 対応表ではない）。schema 表は `sub_0029EBD0` 系（RPC async IO family）から参照されるが、kind index の供給元は未特定。HK_I.IDX / HK_B.BIN の CDVD search file 経路は §13G で確認済みだが、索引 entry を asset 要求へ変換する table / lookup は未特定。
- **CID 数値と IOP サービスの完全対応**。EE 側 bind として `0x80000001`（FILEIO 候補）/ `0x80000003`（iopheap 候補）/ `0x80000006`（loadfile 候補）は確認済み（§13F）。`Dbc_Manager` socket 毎 device operation index `0..5` の import 名、request packet `0x360280` の field 仕様、IOP 側 handler 住所は未確定。

## 16. R006 完了範囲: 索引から payload 取得までの再現経路（2026-11-27）

以下の経路で、全 749 entry の payload を抽出できることを恒久ツールで再確認した。

1. `tools/analysis/r006/hk_extract_bin.py` で ISO から `/data/hk_b.bin` を `scratch/extracted/hk_b.bin` へ抽出する。実行ログでは EE 側が `\DATA\HK_B.BIN;1` を CDVD search file 経由で参照する（§13G）。
2. `tools/analysis/r006/hk_idx_structure.py` で `scratch/extracted/data_hk_i.idx` を解析し、category descriptor と entry table を確定する。結果は `scratch/hk_idx_structure.txt` と `scratch/hk_idx_entries.tsv` に出る。
3. `tools/analysis/r006/hk_payload_survey.py` で索引の `(data_offset, size)` を `scratch/extracted/hk_b.bin` へ適用し、全 749 entry の magic / header words / size 分布を `scratch/hk_payload_survey.txt` と `scratch/hk_payload_survey.tsv` へ出力する。実行結果: `entries=749`。
4. 画像系 payload の抽出仕様:
   - PALH: 色形式は `u16 1:5:5:5`・bit15=1。subtable record は stride `0x4C`、`{u32 0x00200101; u32 word1; u32 color_array_offset; u16 color[32]}` で、`color_array_offset == record + 0x0C` が 63/63。
   - TEXH: header `0x40`、section 表 `0x20`・stride 4、entry 表 `record+0x18`・stride `0x20`、block は `[16-byte header][1024-byte CLUT][index data]`。`tools/analysis/r006/hk_texh_decoder.py` は全 501 block で `func_290600` / `func_290880` の byte 精度再現に成功している。
5. GIBM: 索引上の 21 entry・region span `0x1c540000`・各 entry size が 0x800 境界で確定済み。ただし ELF 側 `GIBM"V` asset id テーブルとの対応と consumer 経路は runtime 観測が必要であり、静的解析では確定できない。

この完了範囲は「索引から payload 取得」までである。EE 側の asset ID / category / entry lookup がどの runtime table から供給されるかは §14 の残課題として残す。

## 15. 関連

- `docs/ai/tasks/archive/2026-11-26-r006-asset-formats.md`（payload ヘッダ観測・GIBM 解析経緯）
- `docs/ai/reference/hokuto-data-sources.md`（出典）
- `docs/ai/reference/external-input-paths.md`（ISO パス・抽出物の置き場）
- `docs/ai/known-issues/KI-20261126-04-hokuto-asset-filenames-missing.md`（ファイル名が存在しない問題）
