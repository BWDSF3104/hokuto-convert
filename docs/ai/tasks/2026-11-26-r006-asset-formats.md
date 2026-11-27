# R006 アセット形式の調査

**Status**: 完了
**Date**: 2026-11-26
**Next Action**: 次: EE 側 749 entry 要求経路を特定する。CDVD search file 経路は確認済みだが、hk_i.idx 索引 entry を asset 要求へ変換する table / lookup と、その供給元（schema 表 / FILEIO / fileXio 風 RPC / Dbc_Manager wrapper）を特定する

## 意図 / 背景

高画質化（REQ-007/008）とアニメーション復元（MVP）に必要な素材の形式を特定し、抽出経路と再エンコード経路を決める。既存 OSS を先に調査して不要な独自実装を避ける。

## 調査結果 / 変更内容

### 確定（PSRetrox の状態・機能）

- 原本は `joacolns/psretrox`（作者 Joaquín Lucas Nieto）。**作者自身が「数ヶ月前から paused / not currently under active development」と明言**。コミット 12・報道時点で進捗約 8%。fork 多数（KesshouRyuu/cualquiercosa327 等）。
- 公称機能: ISO からのファイル抽出、`.MB` `.MH` `.BD` `.BH` `.PSS` `SLUS_XXX` 等の PS2 形式処理、`.vag` 音声の mp3/wav 変換、3D モデル処理、Capstone による逆アセンブル、C への再コンパイル、"Retrox Engine"。
- 判定: **メイン基盤には採用しない**（開発停止・完成度低）。ISO9660 走査・VAG 音声変換・TIM2 扱いなどの**一部処理の参照実装としてのみ評価**する。ライセンスは LICENSE.md 同梱（種類未取得）。

### 確定（PS2 素材の一般形式・本タイトルへの適用は未検証）

| 種別 | 一般形式 | 高画質化での扱い |
|---|---|---|
| 画像/テクスチャ | GS テクスチャ形式（PSM 系）、TIM2 等 | 抽出 → AI 超解像 → GS 形式へ再エンコード。元画像との対応表必須 |
| 音声 | VAG / PS-ADPCM（SPU2 経由） | 抽出して標準形式へ変換し SDL3 Audio で再生 |
| 動画 | PSS（PS2 動画） | DVD 特典・演出で使われている可能性（未確認） |
| モデル/2D | 独自アーカイブ（`.MB/.MH` 等が他タイトルで知られる） | **本タイトルが使用するかは未確認** |

### 実測（ISO 受領後・2026-11-26）

- 主要アーカイブ: `/data/hk_i.idx`（6,688 bytes）と `/data/hk_b.bin`（611,346,432 bytes）。
- `hk_i.idx` は `FARC` magic、version `1`、category count `18`、参照先ファイル名 `hk_b.bin` を持つ索引。
- `hk_b.bin` の先頭は `PALH` magic。内部に `Hokuto for Atomiswave. ARC System Works co.` 文字列が複数現れる。
- 索引カテゴリと観測件数:
  - `GICH`: 385 件。ヘッダ内訳は `PALH` 171、`TEXH` 11、`FARC` 192、`VAGP` 11。
  - `GIBG`: 72 件。`PALH` 37、`FARC` 35。
  - `GICP`: 146 件。`FARC` 74、`PALH` 72。
  - `GIOT`: 4 件。`FARC` 3、`PALH` 1。
  - `GIFT`: 2 件。`FARC` 2。
  - `GISY`: 4 件。`0xfdff0000` 2、`SDRV` 1、`SMLT` 1。
  - `GIS2`: 92 件。`PALH` 47、`FARC` 45。
  - `GIBM`: 21 件。entry 1..20 は contiguous signed 16-bit 配列で、entry 0 は GIBM 領域全体を覆う large entry。
  - `GIVC`: 20 件。`FARC` 11、`VAGP` 9。
  - `GISE`: 3 件。`VAGP` 2、`FARC` 1。
  - `GIOB`、`GICN`、`GIBU`、`GIS1`、`GIIT`、`GIMS`、`GIEF`、`GIET` は索引上の件数 0。
- 外部参照: ResHax の同タイトル BIN/IDX 依頼スレッドと、UniPyX commit `fe78d9165756c161b4a5438fe166ede540ae1f9f` に「Hokuto No Ken IDX+BIN」抽出ロジックが追加されている。UniPyX のロジックは `FARC` 索引からカテゴリ別 offset/size を読み、`hk_b.bin` から `PALH` / `TEXH` / `FARC` 等を判別する。
- 素材名: 索引にはカテゴリタグのみがあり、ファイル名らしき文字列は `hk_b.bin` 参照名以外には観測できない。ResHax の回答でも「there aren't any more filenames than folder names」とされている。

### 実測（ペイロードヘッダ・2026-11-26）

- `docs\ai\tmp\hk_asset_payload.py` で `hk_i.idx` 経由のサンプル先頭 256 bytes を取得し、`scratch\hk_asset_payload_report.txt` に保存した。
- `PALH`:
  - 先頭 4 bytes `PALH`、続く u32 がヘッダ/テーブルサイズらしき値。例: `0x000001a0`、`0x00000040`、`0x000005b0`。
  - 次の u32 は多くのサンプルで `1`。
  - 0x40 付近に `Hokuto for Atomiswave. ARC System Works co.` 文字列が繰り返し現れる。パレットデータ本体とは別にメタ/署名領域がある可能性が高い。
- nested `FARC`:
  - 先頭 4 bytes `FARC`、version `1`、category count、skip。例: `count=3 skip=3`、`count=2 skip=2`、`count=1 skip=108`。
  - 直後に category offset 配列があり、各 child は 4-byte tag + u32 offset + u32 size + u32 flags のように見える。
  - 観測 child tag: `GIRP`、`GIRT`、`GIRA`、`GISV`。`GIRP` は palette 系、`GIRT` は texture 系、`GIRA` は animation/alpha? 系、`GISV` は sound/voice 系の候補だが未確定。
  - nested FARC 内にも `null` 文字列や `Hokuto for Atomiswave...` 文字列が現れる。
- `VAGp`:
  - 先頭 4 bytes `VAGp`。PS2 VAG/SPU2 音声ヘッダと整合する。
  - サンプルにファイル名らしき文字列が埋め込まれている: `KN_APP_00_04.wav`、`click.aif`。
  - 音声素材はカテゴリ `GIVC`、`GISE`、一部 `GICH` に存在。
- `SDRV`:
  - 先頭 4 bytes `SDRV`。例: `fields=['0x00010002', '0x00009060']`。
  - 内部に `GM`、`2000,(C)SEGA ENTERPRISES`、`2000.07.11:Y.Kas...` 等の文字列があり、SEGA 側音声/データメタの可能性が高い。
- `SMLT`:
  - 先頭 4 bytes `SMLT`。例: `fields=['0x00000002', '0x00000006']`。
  - 内部に `SPSR` tag が複数現れ、サンプルごとに offset/size/flags のような 16-byte 構造が見える。
- `0xfdff0000`:
  - `GISY` の一部で観測。直後に `GISY`、`GISE`、`GIFT` などの tag と index が並ぶ索引テーブルに見える。
  - 圧縮データというより、カテゴリ内サブ索引またはリソーステーブルの可能性が高い。
- `GIBM`:
  - 先頭 4 bytes が `00000000`、`00000d00`、`0000ffff` 等のデータが中心。
  - 16-bit signed のような値が連続し、モデル/アニメーション/テーブルデータの可能性が高い。現時点では形式未確定。
  - `docs\ai\tmp\hk_gibm_structure.py` の ISO file 読み直しで、entry 1..20 は signed 16-bit 配列として滑らかな曲線・delta・zero run を持つ。値域は多くが `±30888` 前後、一部 `±32765` 前後。
  - ELF 側に `GIBM"V` 型テーブルがあり、entry index と asset id `0x2711`〜`0x2726`、subtype `0x2256` (`"V`)、`u32=4` を確認。vector/motion 系 asset の可能性が高いが、frame/field 構造は未確定。
  - `docs\ai\tmp\hk_gibm_mapping.py` で、ELF テーブル 25 件のうち unique asset id が 21 件、index の `GIBM` entry も 21 件であることを確認。unique first occurrence を index entry 0..20 へ順に対応させる暫定仮説を作成: `0x2724 -> entry0`, `0x2711 -> entry1`, `0x2712 -> entry2`, ..., `0x2721 -> entry17`, `0x2723 -> entry18`, `0x2725 -> entry19`, `0x2726 -> entry20`。重複 id `0x2719`, `0x2721`, `0x2723`, `0x2724` と missing `0x2722` の意味は未確定。
  - `docs\ai\tmp\hk_gibm_stride4.py` で stride 4/8/16/32/64/128/256/512/1024 の same 数を測定。stride 4 は stride 16 前後より多いが frame 境界と断定できるほど高くない。entry 1..20 の size はすべて 512 bytes の倍数で、entry 1 の size は 512 * 17408。512-byte block 単位の可能性はあるが、frame/field 構造は未確定。
  - `docs\ai\tmp\hk_elf_gibm_table_hexdump.py` で ELF `GIBM"V` テーブル 25 件の 16-byte record を hexdump した。record shape は `u16 entry_index`, `u16 asset_id`, `4-byte tag GIBM`, `u16 subtype 0x5622`, `u16 zero`, `u32 count=4`。entry_index は 0..24 だが asset_id は `0x2724`, `0x2711`..`0x2721`, duplicate `0x2719`/`0x2721`/`0x2723`/`0x2724`, missing `0x2722` を含む。
  - 現在の解釈: ELF テーブルの 25 行は index entry 21 件そのものではなく、同一 asset id を複数回参照する table row の可能性が高い。`count=4` は各 asset 内の subtable/frame/field 数候補だが、payload 側の 4 分割は未確認。
  - `docs\ai\tmp\hk_gibm_entry0_stride512.py` で entry 0 先頭 4096 bytes を stride 512 bytes と stride 256 bytes で分割した。stride 256 bytes では `0,0,-3,-30,...` の後に `987,1034,...`、`0,1,9,3,...` の後に `202,210,...` のように negative/positive 128-short block が交互に並ぶ sample がある。256-byte block が channel/frame boundary である可能性が上がったが、header 有無と field 意味は未確定。
  - `docs\ai\tmp\hk_gibm_block_stats.py` で entry 1..20 の最大 4 MiB sample について stride 64/128/256/512 shorts の block 先頭 zero 数と sign changes を集計した。結果は `scratch\hk_gibm_block_stats.txt`。entry 6/7/19/20 では block 先頭 zero が相対的に多いが、entry 1..5/9..18 では stride 128/256/512 の block 先頭 zero が少ない。stride 256-byte boundary を全 entry で支持する決定的証拠にはならなかった。
  - `docs\ai\tmp\hk_gibm_zeroheavy_heads.py` で zero-heavy entry 6/7/19/20 の先頭 1024 bytes を hexdump した。entry 6 は `0x0b628800` と `0x0b628a00` で 512-byte 周期に近い類似 curve block が観測される。entry 7 は先頭に zero/small integer の table のような領域があり、その後 signed curve へ移る。entry 19/20 は先頭 zero run が大きく、header/padding 候補。

### GIBM entry6/7 512-byte block 解析（2026-11-26）

- `docs\ai\tmp\hk_gibm_entry7_6_blocks.py` で entry 6/7 の先頭 16 個の 512-byte block を signed 16-bit 配列として解析し、`scratch\hk_gibm_entry7_6_blocks.txt` に保存した。
- entry 6 の block 0/1、2/3、4/5、6/7、8/9、10/11、12/13、14/15 はそれぞれ類似する。隣接 pair 内の `prev_mean_abs_diff` は `2.66`〜`5.30`、`prev_max_abs_diff` は `10`〜`15`。pair 間は `prev_mean_abs_diff` が `306.54`〜`2424.65`、`prev_max_abs_diff` が `636`〜`8013` で大きく異なる。
- entry 6 size は `1572864 = 512 * 3072 = 1024 * 1536`。512-byte block 単独よりも、2 個の 512-byte block を組にした 1024-byte pair が frame/channel の候補として強い。
- entry 7 の block 0/1 は先頭に small integer/flag 領域を持ち、block 内で `first_abs_gt_100` が byte offset `0x00b6` に現れる。block 2 以降は先頭から signed curve が始まる。entry 7 size は `1048576 = 512 * 2048 = 1024 * 1024`。
- entry 7 の先頭 0x900 shorts では、`0x0000`〜`0x00a0` に `0`, `1`, `3`, `-1`, `-2`, `-3`, `-5`, `-6` などの small table/flag 候補があり、`0x00a6` 以降で curve へ移る。`0x0200`〜`0x02a0` にも同様の small table/flag 候補があり、`0x02a4` 以降で curve へ移る。`0x0400` 以降は raw curve として読める。
- 現在の解釈: GIBM entry の layout は asset ごとに異なる可能性が高い。entry 6 は 1024-byte pair が意味単位である可能性が上がった。entry 7 は先頭 0x400 bytes 付近に header/table prefix があり、その後 raw curve へ続く候補。ELF テーブルの `count=4` は entry 7 の small table 分割または entry 6 の pair/frame 属性の候補だが、payload 側で 4 分割を直接確認できていない。
- 次の検証: entry 6 の pair 内 2 blocks が left/right/channel なのか frame 補間なのかを調べる。entry 7 の header prefix を 4-byte/16-byte record に分割し、ELF `count=4` と対応するか確認する。runtime 変更は不要。

### GIBM entry7 header record 分割（2026-11-26）

- `docs\ai\tmp\hk_gibm_entry7_header_records.py` で entry 7 の先頭 0x400 bytes を 4 x 256-byte record と 16 x 64-byte record に分割し、entry 6 の先頭 0x400 bytes も 4 x 256-byte record で比較した。結果は `scratch\hk_gibm_entry7_header_records.txt`。
- entry 7 の 4 x 256-byte 分割では、record 0 と record 2 に small integer/flag 領域があり、`first_abs_gt_100` が record 内 byte offset `0x00b6` に現れる。record 1 と record 3 は先頭から signed curve として読める。
- entry 7 の 16 x 64-byte 分割では、record 0/1/2 と record 8/9/10 が small integer/flag 中心で、record 3 以降と record 11 以降が signed curve 中心。header prefix は 64-byte record 単位ではなく、約 0xb6 bytes 付近で raw curve へ移る。
- entry 6 の 4 x 256-byte 分割では、record 0 と record 2 がほぼ同じ先頭値を持ち、record 1 と record 3 が raw curve として続く。entry 6 の 1024-byte pair 内にも 256-byte record 単位の類似が見える。
- 現在の解釈: ELF `count=4` と entry payload の 4 分割を直接対応させる決定的証拠は得られなかった。entry 7 の header prefix は 4-byte/16-byte record ではなく、約 0xb6 bytes の small table/flag prefix として扱う方が妥当。entry 6 は 1024-byte pair 候補がさらに支持されたが、pair 内 2 blocks の意味は未確定。
- 次の検証: payload 静的解析だけでは frame/channel 意味を確定しにくい。次は R004 warning 分類で残った dynamic entry 候補、特に `sub_00104548` の `jr $a0` と high-count JALR functions を runtime 変更なしで docs/static 評価し、GIBM asset を実際に参照するコード経路を探す。

### R006 asset dynamic entry / CD invalid path docs/static 評価（2026-11-26）

- `docs\ai\tmp\hk_elf_gibm_table_vaddr.py` で `GIBM"V` table の file offset `0x001e3f10` / `0x001e40a0` を PT_LOAD で vaddr 変換した。合格: `scratch\hk_elf_gibm_table_vaddr.txt` に table start `0x002e3e90`、table end `0x002e4020` を保存。
- `docs\ai\tmp\hk_elf_gibm_table_refs.py` で ELF 内の word reference と `lui/addiu` pair を scan した。合格: `scratch\hk_elf_gibm_table_refs.txt` に `0x0027f254` の `lui $v1,0x2e` / `addiu $v1,0x4020` が `0x002e4020` を作る 1 件だけを保存。
- generated code `sub_0027F1F0` は `0x27f254` で `0x2e4020` を `$gp-0x7AB4` へ保存し、`$gp-0x7AB8` に allocation/init した object への参照を持つ。`sub_0027F070` / `sub_0027F100` は `$gp-0x7AB8` と `$gp-0x7AB4` を読み、`($a1 & 0xFF) * 8` を table end へ加算して adjacent 8-byte pair table から値を取り出す。したがって `GIBM"V` table は orphan data ではなく、motion/asset dispatch 側の静的参照を持つ。
- adjacent pair table at `0x2e4020` sample: `(0x00000000,0x00001190)`, `(0x00001800,0x000022c0)`, `(0x00004000,0x00000090)`, `(0x00004800,0x00000090)`, `(0x00005000,0x00000090)`, `(0x00005800,0x00000090)`, `(0x00006000,0x000022c0)`, `(0x00008800,0x00000090)`, `(0x00009000,0x000012c0)`, `(0x0000a800,0x00000090)`, `(0x0000b000,0x00000640)`, `(0x0000b800,0x00000740)`, `(0x0000c000,0x00000cf0)`, `(0x0000d000,0x00000f00)`, `(0x0000e000,0x00000cb0)`, `(0x0000f000,0x00000ac0)`, `(0x00010000,0x00000c50)`, `(0x00011000,0x00000f30)`, `(0x00012000,0x00001800)`, `(0x00013800,0x000006c0)`, `(0x00014000,0x00000b60)`, `(0x00015000,0x00000e40)`, `(0x00016000,0x00001210)`, `(0x00017800,0x00000090)`, `(0x00018000,0x00002560)`, `(0x0001a800,0x00000780)`, `(0x0001b000,0x000005a0)`, `(0x0001b800,0x00000880)`。
- CD invalid path blocker は現行 runtime では asset filename mapping blocker ではなくなった。現行 runner log `scratch\ps2EntryRunner_run25.txt` では `\MODULES\MODULE.PAK;1` が `lsn=0x100000 size=0x41ef0 sectors=0x84` で成功し、`\DATA\HK_I.IDX;1` が `lsn=0x100085 size=0x1a20 sectors=0x4` で成功し、invalid `0xFF` guest path は `\DATA\HK_B.BIN;1` へ置換されて `lsn=0x10008a size=0x24706800 sectors=0x48e0d` で成功する。
- 旧 log `scratch\ps2EntryRunner_run.txt` の `\MODULES\MODULE.PAK;1` 失敗は、現行 executable `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` (2026-11-26 13:21) と現行 extracted layout に対しては stale と判断する。
- `docs\ai\tmp\hk_elf_after_gibm_table_wide.py` で adjacent pair table を `0x002e4020` から 128 entries 分 dump した。結果は `scratch\hk_elf_after_gibm_table_wide.txt`。`sub_0027F070` の `($a1 & 0xFF) * 8` はこの 128-entry pair table を参照する。
- `docs\ai\tmp\hk_elf_gibm_pair_mapping.py` で `GIBM"V` record table の asset id low byte を adjacent pair table index として対応させた。結果は `scratch\hk_elf_gibm_pair_mapping.txt`。例: `0x2711 -> pair_idx=0x11 -> (0x00011000,0x00000f30)`, `0x2726 -> pair_idx=0x26 -> (0x00028000,0x00000610)`。
- pair table の size 値は `hk_b.bin` の `GIBM` entry size と一致しない。例: `GIBM` entry 6 size `1572864` に対し `0x2716 -> pair_idx=0x16 -> (0x00016000,0x00001210)`。したがって adjacent pair table は `hk_b.bin` GIBM entry size 表ではなく、別領域の offset/size または runtime record 初期化用の候補である。
- `docs\ai\tmp\hk_module_pak_gibm_scan.py` で `scratch\extracted\modules\module.pak` を scan したが `GIBM` / `GIBV` tag は 0 件。`V"` byte sequence は 17 件観測されたが、asset tag table と断定できる形ではなかった。結果は `scratch\hk_module_pak_gibm_scan.txt`。
- `docs\ai\tmp\hk_module_pak_pair_offsets.py` で adjacent pair table の offset と `offset+0x30` を `module.pak` 上で dump した。結果は `scratch\hk_module_pak_pair_offsets.txt`。pair offset 先頭は MIPS code/data のような byte 列が多く、`0x0001b030` 付近には `cdvd_st_driver` 文字列が観測される。`docs\ai\tmp\hk_module_pak_header.py` の header dump では `module.pak` は ELF で、module name に `sio2man` を持つ。したがって adjacent pair table は `hk_b.bin` GIBM entry size 表というより、module/code/data 領域の offset/size 候補として扱う方が妥当。
- `sub_0027EFA0` 経由の `sub_0027F070` caller 例では `$a1=0x9` のような small index が渡される。したがって adjacent pair table は GIBM asset id 専用表ではなく、128-entry の general index table であり、`GIBM"V` record table は asset id low byte をその general index へ変換する表として扱う方が妥当。
- 残る asset blocker: `GIBM"V` record table と adjacent pair table の意味、および adjacent pair table から `hk_b.bin` の `GIBM` entry 21 件への対応は未確定。CD 側は runtime stub の `0xFF` path substitution workaround として扱い、素材名対応表とは分離する。

### R006 GIBM pair table consumer chain docs/static 評価（2026-11-26）

- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` の grep/read で、`sub_0027EFA0` 経由の adjacent pair table consumer chain を追跡した。`sub_0027EFA0` は最初に `func_1B41C0` を呼び、`func_1B41C0` は `1` を返すため、後続の `sub_0027F070` 系 path が実質選択される。
- `sub_0027EFA0` の caller 例 `0x129520` では `func_1B5EC0` 経由で得た値を保存した後、`sub_0027EFA0` へ `$a0=0`, `$a1=9` を渡す。pair index `9` は `(0x0000a800,0x00000090)` に対応し、`pair+0x30 = 0x0000a830` となる。
- `0x10A7B0u|0x10a7b0u` を generated code で検索したが、line `38483` の 1 件だけで `sub_0010A7B0` 相当の function boundary は見つからない。したがって `pair+0x30` を callback vaddr と断定はできない。
- `sub_0027F070` は `$a1 & 0xFF` を pair index として使い、object cursor at `object+0x38`、14-entry object array、cursor modulo `14` で object を選ぶ。`sub_0027F380` は `func_27E990` へ tail call し、`func_27E990` label path は `$a2=1` に上書きして `func_29CE70` を呼ぶ。
- `func_29CE70` は semaphore/record manager 候補。record base は `0x3652B0 + gp[-0x78E0]*124` 候補で、`$a1` を `record+0x18` へ保存し、`ReferSemaStatus` と `SignalSema` を呼ぶ。`0x52B0` grep は 29 件見つかり、多くは `0x29bae8..0x29dc28` 付近で record base として使われている。
- `lw          \$[a-z0-9]+, 0x18\(\$` grep は 100 件見つかり、`func_29CE70` record `+0x18` の consumer を docs/static だけで追跡し切ることはできなかった。
- `sub_0029D000` は table `0x3645D0` を 36 entries / stride `0x14` で検索し、byte `+0x13 == 1`、byte `+0 == $a0`、word `+4 == $a1` を満たす entry を index+1 で返す。`sub_0029D060` は semaphore release/cleanup 候補で、status `6`、`record+0xC = $a0-1`、source table zeroing、`ReferSemaStatus` / `SignalSema` を扱う。
- `func_29D1F0` は semaphore request table 初期化候補。table `0x3645D0` へ byte `+0 = $a0`、word `+4 = $a1`、byte `+0x13 = 1` を書き、record `0x3652B0` へ status `5`、`+0xC = $s1`、`+0x10 = low byte $a0` を書き、`ReferSemaStatus` を呼ぶ。
- `sub_0029BBE0` は status `0x1B` を書き、`+0x10 = $a0`、`+0xC = $a1` を保存するが、`+0x18` ではない。
- `sub_0027F8E0` は async semaphore request 候補。`func_29D000` を `$a0=$a2`, `$a1=$a3` で呼び、結果を `func_27F5B0` へ渡す。`func_27F5B0` は `func_29C340` へ tail call し、`func_29C340` は gp `-0x78D4` semaphore id と table `0x364A70` を使う semaphore manager 候補。
- `sub_0027F8E0` caller 例 `0x123120` では `func_1B2250` へ `$a0=($v0|0x4947)`, `$a1=0x3a98`, `$a2=$s0` を渡して `$v0` を得た後、`sub_0027F8E0` へ `$a0=$s0`, `$a1=$v0`, `$a2=1`, `$a3=0` を渡す。`0x4947` は little-endian `GI`-like tag 候補だが、asset mapping との直接対応は未確認。
- `sub_0029BA70` は thread manager 候補。`func_102760` を呼び、結果を gp `-0x7D90` へ保存する。`func_102760` は `$v1=0x40` の syscall wrapper で、CreateSema 候補。その後 `func_102570` へ gp `-0x7DA4` を渡し、`func_102560` へ stack pointer を渡す。`func_102560` は `$v1=0x20` の syscall wrapper で、CreateThread 候補。最後に `func_1038A0` StartThread wrapper を呼ぶ。
- `sub_0029BA70` の StartThread 直前 stack-field 候補は `sp+0x44 = 0x2ad7b0`, `sp+0x48 = 0x3873f0`, `sp+0x50 = gp`, `sp+0x54 = 4`。
- `sub_0027F3D0` は `0x27f3d0` で `$a0=1`, `$a1=0` を設定して `func_29D1F0` へ tail J する薄い wrapper と確認。`sub_0027F1F0` は `func_11F210` に `$a0=0x3C`, `$a1=0x20` を渡して object を確保し、`func_11EB30` で初期化し、gp `-0x7AB8` へ保存する。その後 `sub_0027F3D0` を 14 回呼び、返り値 `$v0` を object の `+0`, `+4`, ..., `+0x34` へ順に書き、object size `0x3C` の末尾付近に cursor 領域を残す。
- `func_29D1F0` は table `0x3645D0` を 36 entries / stride `0x14` で scan し、byte `+0x13 == 0` の空き entry を探して `$a0` を byte `+0`, `$a1` を word `+4`, zero を word `+8` / byte `+0x12`, `1` を byte `+0x13` へ書き、空き index+1 を返す。空きが無い場合は 0 を返す。
- `func_29D1F0` は同時に record base `0x3652B0 + gp[-0x78E0]*124` へ status `5`, `+0xC = 空き index`, `+0x10 = low byte $a0`, `+0x74 = 0`, `+0x78 = 0` を書き、gp `-0x78EC` / gp `-0x78E0` の ring counter を更新し、`ReferSemaStatus` と `SignalSema` を呼ぶ。
- したがって `sub_0027F1F0` の 14-entry object array は adjacent pair table の asset entry 配列というより、`func_29D1F0` が確保した semaphore request index 配列として説明できる。`sub_0027F3D0` 経由の初期化は asset loader 候補ではなく semaphore request 初期化候補。
- 現在の解釈: adjacent pair table `0x2e4020` の consumer chain は `sub_0027EFA0` / `sub_0027F070` / `sub_0027F380` / `func_27E990` / `func_29CE70` / `sub_0029D000` / `sub_0029D060` / `func_29D1F0` / `sub_0029BA70` へ渡り、semaphore/thread manager 候補として説明できる。現時点では `hk_b.bin` GIBM entry 21 件への直接 asset mapping を支持する証拠にはなっていない。
- 次の docs/static 検証: `sub_0027F3D0`、`func_29CE70` record `+0x18` consumer、`0x3645D0` / `0x364A70` / `0x3652B0` record の asset loader 接続候補を追跡する。runtime 変更は不要。

### R006 record +0x18 consumer 候補 docs/static 評価（2026-11-26）

- `docs\ai\tmp\r006_record_18_consumers.py` と `scratch\r006_record_18_consumers.txt` で、`0x52B0` と `0x18($` を同じ function 内に持つ候補を抽出した。結果は `sub_00292250`, `sub_0029B640`, `sub_0029CE70` の 3 件だけ。`sub_00292250` の `0x18($sp)` は stack 相対で record base ではない。`sub_0029B640` は request table の `+0x18` を zero で初期化し、`sub_0029CE70` は `$a1` を record `+0x18` へ書く。
- `sub_0029B640` は semaphore/thread manager 初期化候補。gp `-0x7900`, `-0x78FC`, `-0x78F8`, `-0x78D0`, `-0x78CC`, `-0x78C8`, `-0x78E4`, `-0x78E0`, `-0x78D8`, `-0x78D4` を zero にし、`func_106650`, `func_10AC90`, `func_105448`, `func_29DD30`, `func_29DE78` を呼び、table `0x3645D0` の entry fields を zero で初期化する。初期化対象には `+0x18` も含まれる。caller は `0x27e868` の `func_29B640` 呼び出し。
- `sub_0029D590` と `sub_0029D6A0` は record initializer 候補。record pointer を `$a0` として受け、`sub_0029D6A0` は status `2`, `+0xC = 0x3649C4`, `+0x10 = 0x3649D0`, `+0x14 = 0x3649D4`, `+0x18 = 0x3649D8`, `+0x74 = 0`, `+0x78 = 0` を書く。`sub_0029D590` は status `3`, `+0xC = 0x364914`, `+0x10 = 0x364920`, `+0x14 = 0x364924`, `+0x18 = 0x364928` を書く。したがって record `+0x18` は global request fields から初期化される。
- `sub_0029D3A0` は record status update helper 候補。`func_29D6A0` と `func_29D590` を呼んで record fields を設定し、gp `-0x7DA0` semaphore に対して `ReferSemaStatus` / `SignalSema` を扱うが、`record+0x18` を直接 read する箇所は見つからなかった。
- `sub_0029DAF0` は worker loop 候補。gp `-0x7DA0` で WaitSema し、gp `-0x78DC == 1` を確認し、record base `0x365230` 付近の `record+0x74` / `record+0x78` を読み、`record+0x78` を source address、`record+0x74` を size として `0x3673B8` へ copy する。さらに `record+0xC` size `0x54` を `0x367360` へ、`record+0x60` size `0x14` を `0x367340` へ copy し、`func_106830` を呼ぶ。gp `-0x7D80`, `-0x7D9C`, `-0x7D7C` を SignalSema し、gp `-0x78E4 == gp -0x78E0` まで loop する。この loop は `record+0x18` を直接 read しない。
- `sub_00299570` は table copy / WaitSema 候補。`0x364980` から `0x364A00` へ 64-byte entry を ldl/ldr で copy し、その中に `0x18($a2)` を `0x18($a1)` へ写す処理を含む。その後 `0x364A00 + $a0*4` の status を確認し、`0x364A40` semaphore で WaitSema し、`0x364280` へ `$s2` を書く。これは `func_29CE70` record の直接 consumer ではないが、request table 側でも `+0x18` が copy されることを示す。
- 現在の結論: `func_29CE70` record `+0x18` の直接 consumer は docs/static だけでは特定できていない。初期化・copy・semaphore 管理の証拠は増えたが、`hk_b.bin` GIBM asset loader へ直結する consumer はまだ見つかっていない。
- `sub_00299570` の direct caller は `sub_0029A808` の `0x29a814` 呼び出しだけ。`sub_0029A808` は `sub_00299570` の返り値 `$v0` を `$a3` へ受け、negative なら error code `0x334` 相当を扱い、positive なら `0x364A48` 付近の table へ `$a3` と status `1` を書く。`sub_0029A808` 自体の direct caller は generated code 内に見つからず、indirect / thread entry 候補。
- `0x364980`, `0x364A00`, `0x364928`, `0x3649D8` を absolute address で grep すると、generated code 内では read しか見つからない。`0x364928` / `0x3649D8` は `sub_0029D590` / `sub_0029D6A0` の record initializer が読み、`0x364980` は `sub_00299570` の 64-byte table copy source として読まれる。absolute write は見つからないため、producer は data initialization、memcpy 経由、または indirect pointer 経由の可能性が高い。
- `ps2recomp_out_skip` 側では `sub_0029A808` の caller が `sub_0029A3C8` / `sub_0029A4A0` / `sub_0029A570` に存在する。これらは `0x364A48 + index*0x334` の game/request table entry status `+4` を確認し、status が 0 のとき `sub_0029A808` を呼ぶ wrapper 候補。`sub_0029A3C8` の caller は `sub_002988D0` の `0x298984`。
- `sub_00299570` は `func_103058` 候補で `0x364980` -> `0x364A00` の 64-byte copy を行い、`0x364A00 + $a0*4` status が 1 でなければ `-0xC` を返す。status が 1 なら `0x364A40` semaphore を待ち、`$a0` を `0x360280` へ書き、`func_106830` 候補を呼ぶ。成功時は `0x364A04` の値を返す。
- `sub_0029A808` は `sub_00299570` の返り値 `$v0` を `$a3` として保持し、negative なら error code `0x334` 相当を扱い、positive なら `0x364A48 + $s0*0x334 + 0xC` へ `$a3`、`+4` へ `1` を書く。つまり `0x364A48` table の entry handle/status 更新候補。
- `ps2recomp_out_analyzer_jump_tables` 現行出力では `sub_0029A3C8` / `sub_0029A4A0` / `sub_0029A570` が `scePad2Read` / `scePad2GetButtonProfile` / `scePad2GetState` stub へ置換されている。`ps2recomp_out_skip` 側の実コードでは request table wrapper として生成されており、generated-code 間の不一致がある。詳細は `docs/ai/known-issues/KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md`。
- `ps2recomp_out_skip` 側で `0x364A48` table producer 候補を抽出した。`sub_0029A1C0` は `0x364A48` から 16 entries / stride `0x334` の `+0`, `+4`, `+8`, `+C` を 0 で初期化し、cleanup 側では entry `+0` が 0 なら skip、それ以外で `sub_0029A370` を呼ぶ。`sub_0029A370` は entry `+0`, `+4`, `+C` を 0 に戻す。
- `sub_0029A268` は `func_299380` 候補で request を submit し、返り値 index に対して `0x364A48 + index*0x334 + 0x10` へ `$s1` を書き、`sub_0029A790` 候補を呼ぶ。`sub_0029A790` は entry `+0x10` の object pointer を読み、object 先頭 byte、`+1`, `+2`, `+3`, `+4`, `+0x7C` を 0 にし、`func_11A700` 候補を呼ぶ。
- `sub_00299380` は `0x2E70F0` flag を確認し、`0x364A40` semaphore を待ち、request fields を `0x360280`, `0x360284`, `0x360288`, `0x36028C`, `0x360290`, `0x3602A8`, `0x3602AC` へ書き、`func_106830` 候補を呼ぶ。`sub_00299570` の `0x364980` -> `0x364A00` copy とは別経路の request submit 候補。
- 次の docs/static 検証: `sub_00299380` / `sub_00299570` の返り値 index が `0x364A48` table handle として asset loader へ渡るかを判定し、`0x364980` / `0x364A00` / `0x364928` / `0x3649D8` の absolute writer または indirect writer を docs/static で追跡する。runtime 変更は不要。

### R006 SIF RPC async IO 経路の docs/static 特定（2026-11-26）

- `docs\ai\tmp\r006_dump_func_disasm.py` で generated code の disasm comment だけに関数単位で命令列を抽出し、`scratch\r006_dump_func_disasm.txt` に保存した。`docs\ai\tmp\r006_callers.py` で `jal func_X` / `j func_X` を逆引きし、`scratch\r006_callers.txt` に保存した。
- 住所表記の訂正: 上記 bullet の `0x364980` / `0x364A00` / `0x364A40` / `0x364A48` / `0x364280` は誤記。`sub_00299570` / `sub_00299380` / `sub_0029A1C0` の `lui $reg, 0x36` + `addiu $reg, 0x980 / 0xA00 / 0xA40 / 0xA48 / 0x280` から実際のアドレスは `0x360980` / `0x360A00` / `0x360A40` / `0x360A48` / `0x360280`。`0x364914` / `0x364920` / `0x364928` / `0x3649C4` / `0x3649D0` / `0x3649D8` / `0x3645D0` / `0x3652B0` は `lui 0x36` + `0x49xx` / `0x45D0` / `0x52B0` 相対で生成されるため 0x364xxx / 0x365xxx のまま正しい。
- `sub_00299570` の `func_103058(0x360980, 0x360A00)` は copy ではない。`func_103058` は `mfc0 Status` → `func_10C9A0`（`di` / `sync.p`）→ `func_102FB0` に 64-byte 丸め（`& 0xFFFFC0`）した範囲を渡す → `func_10C9F0`（`ei`）の critical/cache 補助候補。64-byte の `0x360980 -> 0x360A00` move は `sub_00299570` 内の `ldl/ldr/sdl/sdr` 列そのもの。
- `sub_00299570` は `0x360A00 + index*4` の status が 1 でなければ `-0xC` を返す。status 1 なら `0x360A40` semaphore を WaitSema し、index を `0x360280` へ書き、`func_106830` を `$a0=0x360180`, `$a1=0x80011303`, `$a2=0`, `$a3=0x360280`, `$t0=0x90`, `$t1=0x360280`, `$t2=0x90`, `$t3=0` で呼ぶ。失敗時は `func_29A198(0x2F8E80)` 相当のログ経路を経て 0 を返し、成功時は SignalSema 後に `0x360A00 + index*4 + 4` の値を返す。
- `func_106830` は `sceSifCallRpc` 候補。`func_106070` 経由で得た rpc 構造に send/recv buffer・size・gp を書き、`func_105C30($a0=0x8000000A, $a1=rpc, $a2=0x40, $t0=call id, $t1=sendbuf, $t3=recvbuf)` を呼び、`func_102760` CreateSema / `func_102770` DeleteSema / `func_1027A0` WaitSema を使い、失敗時に `func_106118` cleanup を呼ぶ。client id は `sub_00299380` が `0x80011301`、`sub_00299570` が `0x80011303`。rpc handle 候補は `0x360180`。
- `sub_00299380` は request object から 0x90-byte packet を `0x360280` へ組み立てる。object `+0` を `0x360280`、`+4/+8/+C/+10` を `0x360284..0x360290`、object `+0x14..0x23` の 16 bytes を `0x360294..0x3602A3` へ copy し、`$a1` を `0x3602A8`、`$a2` を `0x3602AC` へ書く。前提として `0x2E70F0` flag を確認し、`0x360A40` を WaitSema する。
- `sub_0029A268` は async read submit 候補。dest が 64-byte 境界（`$a1 & 0x3F == 0`）でなければ `func_105448(0x2F9028)` 相当のエラー経路で -1。stack へ object `+0/+4/+8/+C` と `+0x10..0x1F` を並べ、`+0 |= 1`、`+4 = 1` にしてから `func_299380(request, dest, dest+0x80)` を呼ぶ。handle >= 0 なら `0x360A48 + handle*0x334 + 0x10 = dest` を書き、`func_29A790` が entry `+0x10` の object 先頭 byte、`+1/+2/+3/+4/+0x7C` を 0 にして `func_11A700` を呼ぶ。
- `sub_0029A1C0` は `0x360A48` の 16 entries / stride `0x334` の `+0/+4/+8/+C` を 0 で初期化し `0x2E7108 = 1` を書く。同じ function 内の別 block は entry `+0` が 0 なら skip、それ以外で `func_29A370` を呼ぶ cleanup loop。
- `0x364914` / `0x364918` / `0x364920+idx` / `0x364940+idx` / `0x364968+idx` / `0x364988+idx` / `0x3648FC` / `0x364904` / `0x364910` の producer は `sub_0029B4A0`。`0x3649C4` / `0x3649C8` / `0x3649D0+idx` / `0x3649F0+idx` / `0x364A18+idx` / `0x364A38+idx` / `0x364900` の producer は `sub_0029B340`。absolute write が無い理由はこの 2 関数が `lui 0x36` + 相対 store で書くため。
- 両者は `$a0 & 0xFF` 型分岐を持つ bump allocator + 8-entry pending queue。`sub_0029B4A0` は cursor `0x364910` を `(cursor + size + 0x7FF) & ~0x7FF` で 0x800 丸めして更新し、`cursor + size >= 0xBE001` で -1 を返す。type 4 は `0x364914` へ address、type 3 は `0x364918` へ size、type 2 は array `0x364968` / `0x364988`（counter `0x3649B2`）、type 1 は array `0x364920` / `0x364940`（counter `0x3649B0`）、default は `0x3648FC` / `0x364904`。`sub_0029B340` は size を 16-byte 丸めし、type 4 → `0x3649C4`、type 3 → `0x3649C8`、type 2 → array `0x364A18` / `0x364A38`（counter `0x364A62`）、type 1 → array `0x3649D0` / `0x3649F0`（counter `0x364A60`）、default → `0x364900` / `0x364904`。
- したがって `sub_0029D590` が record `+0x18` へ書く `0x364928` は `sub_0029B4A0` type1 queue の entry 2、`sub_0029D6A0` が record `+0x18` へ書く `0x3649D8` は `sub_0029B340` type1 queue の entry 2 であり、`record+0x18` は allocator queue 値であって asset id でも GIBM entry index でもない。
- `sub_0027F780` は adjacent pair table consumer と同じ 0x27Fxxx family の allocator pool 初期化。`func_29B340` を type1 (size 0, buffer 0xA8000)、type2 (0xA8000, 0x20000)、(0xC8000, 0x20000)、(0xE8000, 0x20000)、(0xF0000, 0x8000)、type3 (0xF8000, 0x28000)、(0x120000, 0x28000)、(0x148000, 0x50000) で 8 回、`func_29B4A0` を type2 0x20000 x2、0x8000 x2、type3 0x28000 x2 で 6 回、`func_29B170` を (1, 0, 0xA8000) と (3, 0, 0x50000) で呼び、`func_29D3A0` と gp `-0x7AB0` / `-0x7AAC` zero で締める。caller は `sub_0027F9B0` の `0x27f9f0`。
- `sub_00298B60(category, entry)` が async asset read submit 候補。entry block base は `0x35D700 + (category + entry) * 656 + 0x14`。request object = block `+0x270`、dest buffer 候補 = `0x35FC80 + (category + entry) * 640`、handle 保存 = block `+0x4C`、status = block `+0x40` / `+0x48`、gate flag = block `+0x54`（0 なら submit しない）。`func_29A268(block+0x270, dest)` を呼ぶ。caller は `sub_00298C10` の `0x298ca4`（category 0..1, entry 0）。
- `sub_002988D0(category, entry)` は完了 poll 候補。block `+0x54 != 1` なら return。`func_29A570(block+0x4C)` の返り値を block `+0x38` へ書き、返り値 1 のとき `func_29A3C8(handle, 0x35FD90 + (category+entry)*640)` と `func_29A4A0(handle, buffer+0x2680)` を呼ぶ。その後 buffer 先頭 u32 を presence bitmask として 32 周し、bit が立った index だけ `0x2E70C0 + index` の byte を `func_29A6B0` 経由で block `+index` へ書き、最後に `func_11A548(block+0x14, ..., 0x20)` で 0x20 bytes を copy して block `+0x3C` を 0 に戻す。caller は `sub_002988D0` を呼ぶ上位の request table wrapper 経由。
- `sub_00298C10` は IO 初期化/フラッシュ候補。`func_298FC8` が 1 になるまで待ち、`func_29A1C0` が 1 になるまで待ち、category 0..1 で `func_298EE0` / `func_298D60` を呼び、`0x35D70C` / `0x35D710` を 0 にし、`func_298CD0` を呼び、category 0..1 で `func_298B60(cat, 0)` を呼ぶ。
- 現在の解釈: 0x299xxx / 0x29Axxx / 0x29Bxxx family は EE 側 SIF RPC async IO subsystem として説明できる。adjacent pair table `0x2e4020` の consumer chain はこの IO/allocator 側へ接続するため、pair table を `hk_b.bin` GIBM entry size 表と同一視する仮説は支持されない。asset 単位の読み出しは entry block table `0x35D700` + RPC request packet `0x360280` + IOP 側 handler（cid `0x80011301` / `0x80011303`）側で決まる。
- 次の docs/static 検証: `sub_002988D0` の caller を辿って (category, entry) が `hk_i.idx` の 18 category / 749 entry と対応するかを確認する。request packet `0x360280` の field 意味（flags / LBA / sector count / dest）と `0x2E70C0` byte table の意味を docs/static で確定する。runtime 変更は不要。

### R006 RPC 初期化・entry block 布局・module IRX 表の docs/static 特定（2026-11-26）

- `sub_00298FC8` は RPC 初期化候補。`0x2E70F0` flag が 1 なら即 return。`func_105EA8(0)` 後に `0x360A40 = 0`。
- `func_106650($a0=rpc queue struct, $a1=id, $a2=0)` を `0x360180 / 0x80011300`、`0x3601D0 / 0x8001131C`、`0x3601F8 + k*0x28 / 0x8001131E + k`（k=0..1）で呼ぶ。`sceSifSetRpcQueue(struct*, server_id)` 候補。各呼び出し後に queue struct `+0x24` が 0 でなければ retry loop へ戻る。
- 完了後 `func_102760` CreateSema を `{init=1, max=0x7F}` で呼び、sema id を `0x360A40` へ保存。`0x360A00..0x360A3C` の 16 words を 0 でクリアし、`func_299310(0x360980)` を呼んで `0x2E70F0 = 1` を立てる。
- `sub_00299268` は RPC 終了候補。flag 0 なら return、flag を 0 にし、`0x360A40 >= 0` なら `func_102770` DeleteSema。
- `sub_002992B0` は RPC 1 候補。`func_106830($a0=0x360180, $a1=0x80011305, $a2=0, $a3=0x360280, $t0=0x90, $t1=0x360280, $t2=0x90, $t3=0)` を呼び、成功時 `*(0x360284)` を返す。
- `func_106830` の引数順は libsd `sceSifCallRpc(rpc*, cid, flags, sendbuf, sendsize, recvbuf, recvsize, sifcmd_arg, notified)` と一致。使用 client id は `0x80011301`（`sub_00299380`）、`0x80011303`（`sub_00299570`）、`0x80011305`（`sub_002992B0`）。`func_105C30` は `func_105AF8` へ引数を並べ替えて渡す薄い wrapper。
- `func_11A548($a0=dst, $a1=src, $a2=len)` は memcpy 候補（16/8/1 byte copy loop、返り値 dst）。
- entry block base は `0x35D700 + (category + entry) * 656`。`sub_00298D60(category, entry)` による layout:
  - `+0x54 / +0x58 / +0x5C = 0`、`+0x60 = -1`（handle）
  - `+0x64..+0xE3` = `func_298A70` 経由で `0x2E6FC0` から 0x80 bytes copy
  - `+0xE4 + i*12`（i=0..31）に 12-byte record。`sub_00298AC0(cat, entry, i, 0xF, 3)` は base `0x35D7E4` に `u16 = 0xF`、`0x35D7E6` に `u16 = 3`、`0x35D7E8` に `u32 = 0`、`0x35D7EC` に `u32 = 0` を書く
  - `+0x264..+0x26B = 5F 20` x4、`+0x26C..+0x277 = FF 00` x6
  - `+0x284` = request object（`+0 = 2`、`+4 = 0`、`+8 = entry`、`+0xC = 0`、`+0x10 = 0`）
- `sub_00298EE0(category, entry)` は `func_11A548(block+0x14, 0x2E70C0, 0x20)` で 32-byte template を copy し、`block+0x34 = 0`、`block+0x38 = -1`、`block+0x3C..+0x44 = 0`、`block+0x4C = 0`、`block+0x50 = 0` を書く。
- `sub_002988D0` 末尾の `func_11A548(block+0x14, 0x366E40 + (cat+ent)*640, 0x20)` は、読み出し完了後の 32-byte 結果を entry block へ書き戻す方向の copy。
- caller 範囲の実測: `func_298B60` / `func_2988D0` / `func_298D60` / `func_298EE0` の caller は `sub_00298C10` と `sub_00298890` だけ。両者とも `category 0..1`・`entry 0` のみを使用する。したがって `0x35D700` table は `hk_i.idx` の 18 category / 749 entry 対応表ではない。前 bullet の「(category, entry) ↔ hk_i.idx 18 category」検証候補は否証された。
- module.pak の IRX 分割表は runtime 実測で確定: `scratch\ps2EntryRunner_run26.txt` の `sceSifSetDma:DESC` が `src=0x39b100 size=0x1470`、`src=0x39c570 size=0x3d30`、`src=0x3a02a0 size=0x2c20` を使用。`0x39c570 - 0x39b100 = 0x1470`、`0x3a02a0 - 0x39b100 = 0x51a0` は `scratch\hk_module_pak_elf_offsets.txt` の ELF offset `0x1470` / `0x51a0` と一致。adjacent pair table `0x2e4020` の値（`0x1800`、`0x4000`、`0x11000` 等）はこの IRX 表とも一致せず、pair table の意味は未解決のまま。
- 現在の解釈: EE 側 RPC 層（queue `0x360180` / `0x3601D0` / `0x3601F8`、sema `0x360A40`、packet `0x360280`、status 16 words `0x360A00`）と entry block table `0x35D700` の構造は確定できた。`hk_i.idx` の 749 entry を RPC 要求へ変換する経路は未特定。runtime 変更は行っていない。
- 次の docs/static 検証: `hk_i.idx` の category/entry を読むコード経路（`sceCdSearchFile` 周辺と `0x35D700` 以外の asset 索引 table）を特定する。request packet `0x360280` の 0x90-byte field 意味を IOP 側 handler（module.pak 内 IRX）と照合する。

### 実測（全 entry magic 集計・2026-11-26）

- `docs\ai\tmp\hk_asset_magic_scan.py` で索引 749 entry の先頭 4 bytes を集計した。
- entry magic: `FARC` 363、`PALH` 328、`VAGp` 22、`TEXH` 11、`SDRV` 1、`SMLT` 1、その他 0x00 系/未知 23。
- nested `FARC` の child tag 集計: `GIRT` 339、`GIRP` 338、`GIRA` 337、`GIDC` 189、`GIDS` 159、`GIDK` 38、`GISE` 38、`GISV` 23、`GIPS` 19、`GIEC` 19、`GPCP` 1、`GPCG` 1。
- nested `FARC` header shape 上位: `count=3 skip=3` 136、`count=5 skip=4` 86、`count=5 skip=5` 54、`count=4 skip=4` 30。
- nested `FARC` の child entry は category offset 配列の先にある tag 位置へ移動し、`tag + u32 offset + u32 size + u32 flags` のように読める。`GIRP` / `GIRT` / `GIRA` がほぼ同数で、palette / texture / animation 系の候補。`GIDC` / `GIDS` / `GIDK` はデータ/モデル/キー系の候補。
- child entry の payload 先頭にも tag があり、`tag + u32 count + entries` のサブテーブルになっている sample を確認。例: `GIRP count=2`、`GIRT count=2`、`GIRA count=2`、`GIDC count=3`、`GIPS count=1`、`GIDS count=1`、`GISE count=1`。
- child tag 別の size 分布: `GIRT` 339 件 (24-656 bytes)、`GIRP` 338 件 (16-32 bytes)、`GIRA` 337 件 (24-656 bytes)、`GIDC` 189 件 (24-40 bytes)、`GIDS` 159 件 (16-24 bytes)、`GIDK` 38 件 (24 bytes)、`GISE` 38 件 (16-24 bytes)、`GISV` 23 件 (64-952 bytes)。
- child flags は観測範囲ですべて `0x00000000`。
- child payload のサブテーブルは `tag + u32 count + (count + 1) 個の u32 offset/u32 size pair` として読める sample が大半。例: `GIRT count=1 pairs=2` 319 件、`GIRA count=1 pairs=2` 317 件、`GIRP count=1 pairs=2` 308 件、`GIDC count=1 pairs=2` 170 件、`GIDS count=0 pairs=1` 86 件、`GIDS count=1 pairs=2` 73 件、`GIDK count=1 pairs=2` 38 件、`GISE count=0 pairs=1` 28 件、`GIEC count=0 pairs=1` 19 件。
- 複数素材を持つ sample: `GIRP/GIRT/GIRA count=2 pairs=3` 各 19 件、`GIDC count=3 pairs=4` 19 件。`GISV` は `count=75..117 pairs=76..118` が多く、音声/ボイス索引の可能性が高い。
- pair 末尾は terminator/予約領域の可能性が高いが、意味は未確定。
- `docs\ai\tmp\hk_nested_farc_data_samples.py` で subtable pair の offset を parent `FARC` entry の data offset から解決し、`scratch\hk_nested_farc_data_samples.txt` に data body sample を保存した。
- `GIRT` の offset `0x00000800` は nested `FARC` を指し、その中に `GIRP` / `GIRT` / `GIRA` / `GIDC` / `GIDS` の child table がある sample を確認。
- `GIRA` / `GIDC` / `GIDS` / `GISE` の offset は raw data を指し、`GIRA` は 16-bit 相当の連続データ、`GIDC` / `GIDS` / `GISE` はテーブルまたは圧縮/索引データのような混在データに見える。
- `GIRP` の subtable pair offset `0x00000000` は parent `FARC` header 自体を指す sample が多く、`GIRP` の offset/size pair は palette 本体の位置ではなく別意味（親 FARC 参照、または palette table の base）である可能性が高い。
- `GIPS` の data body には `SPSR` に似た tag と 16-bit 相当の値が混在し、sprite/palette/animation parameter 系の候補。

### GIRP subtable pair の解釈候補（2026-11-26）

- nested FARC child payload の subtable pair は、必ずしも別々の data body を指すとは限らない。同一 offset に対して size だけ異なる pair が多い。
- `docs\ai\tmp\hk_nested_farc_pair_sizes.py` で全 nested FARC child の pair を集計した。結果は `scratch\hk_nested_farc_pair_sizes_report.txt`。
- `TAG_PAIR0_PARENT_EQ` は 0 件。pair0 の size は category table の parent entry size と一致しない。
- `GIRP` の pair0 は多くの sample で `offset=0x00000000 size=0x800`。pair1 は `0x40`、`0x90`、`0x1a0`、`0x240` など小さい値。
- `GIRP` の pair0 - pair1 の差は `1984` が最多。これは `0x800 - 0x40` に対応し、fixed block と used/header size の対である可能性が高い。
- `GIRT` の pair0 は多くの sample で `offset=0x00000800`。size は `0x800`、`0x4000`、`0x440000` など素材ごとに大きく、pair1 は同じ offset でより小さい size。
- `GIRA` / `GIDC` / `GIDS` / `GISE` でも同一 offset の size 違いが観測され、allocated/used または full/payload の対である可能性が高い。
- `GIDK` / `GIEC` / `GISE` の count=0 sample は offset/size が 0 で、optional/empty table として扱える。
- 現在の解釈: `GIRP` は palette 本体というより、parent `FARC` の先頭 block に対する pointer/table である可能性が高い。`GIRT` は offset `0x800` 以降の texture/nested data block を指す。
- `docs\ai\tmp\hk_girp_header_hexdump.py` で `GIRP` pair0 の先頭 256 bytes を確認。`offset=0x00000000 size=0x800` は parent `FARC` header、category offset 配列、child entry table を含む先頭 block を指す。
- `docs\ai\tmp\hk_nested_girp_follow.py` で parent `GIRT` pair0 の nested `FARC` を追跡。nested `FARC` でも `GIRP` は `offset=0x00000000 size=0x800`、`GIRT` は `offset=0x00000800`、`GIRA` は `offset=0x00001000`、`GIDC` は `offset=0x00001800` のように 0x800 単位 block を指す。
- これらの block の多くは先頭が `FARC` であり、block 自体が入れ子 container になっている。
- したがって `GIRP` の parent header 参照は palette 実データではなく、container/header block の参照として説明できる。
- 次の検証: `GIRT` / `GIRA` / `GIDC` / `GIDS` の block を再帰的に追跡し、`FARC` でない payload または `PALH` / `TEXH` / `VAGp` magic が現れる最深 block を特定する。

### nested FARC payload magic 集計（2026-11-26）

- `docs\ai\tmp\hk_nested_farc_payload_magic.py` で top-level `FARC` entry 80 件から depth 4 まで child pair を追跡し、leaf magic を集計した。結果は `scratch\hk_nested_farc_payload_magic.txt`。
- leaf magic: `FARC` 2668、`PALH` 36、`TEXH` 26、未知 data 多数。
- tag 別 leaf: `GIRP` は `FARC` 882、`GIRT` は `FARC` 832。`GIRA` は `FARC` 434 に加え `PALH` 16、`TEXH` 10。`GIDC` は `FARC` 368 に加え `PALH` 20、`TEXH` 16。
- 現在の解釈: `GIRP` / `GIRT` は container block 参照が中心。実 asset payload は `GIRA` / `GIDC` の deeper block で `PALH` / `TEXH` として現れる。
- sample path: `top72/GIRT/GIRP/GIDC` depth 2 で `PALH`、`top102/GIRP/GIRP/GIDC` depth 2 で `TEXH`。
- 次の検証: `GIRA` / `GIDC` leaf の `PALH` / `TEXH` block を解析し、palette/texture header field と data body を確定する。

### PALH / TEXH leaf header 観測（2026-11-26）

- `docs\ai\tmp\hk_palh_texh_samples.py` で nested `FARC` 経由の `PALH` / `TEXH` leaf を dump した。結果は `scratch\hk_palh_texh_samples.txt`。
- `PALH` sample: magic `PALH`、field1 `0x000001a0`、field2 `1`、field3 `5`、offset 配列 `0x24`、`0x70`、`0xbc`、`0x108`、`0x154`。offset `0x24` 以降に `01 01 20 00 ...` と色らしき byte 列が並ぶ。
- `TEXH` sample: magic `TEXH`、field1 `0x003034f0`、field2 `0x00010004`、field3 `0x00000203`、field4 `0x002d27b0`、field5 `0x00030d40`、field6 `0x00000800`。0x20 以降に `0x82c`、`0x904`、`0x9dc` のように一定間隔の offset 配列が続く。
- 現在の解釈: `PALH` は palette table header、`TEXH` は texture/animation frame offset table の候補。`GIDC` / `GIRA` leaf が実 asset payload を保持する。
- `docs\ai\tmp\hk_palh_texh_parse.py` で `PALH` header を解析。合格: `PALH` は header_size `0x1a0`、field2 `1`、palette count `5`、offset 配列 `0x24` / `0x70` / `0xbc` / `0x108` / `0x154`。各 palette entry は size `76`、entry header `0x00200101 0x00000000 <data_offset>`、16 個の u32 color を持つ。
- `TEXH` sample では field1 `0x003034f0` / `0x003b4410`、field2 `0x00010004`、field3 `0x00000203` / `0x0000021e`、field4 `0x002d27b0` / `0x00380160`、field5 `0x00030d40` / `0x000342b0`、field6 `0x00000800`。0x20 以降に frame/page offset 候補の u32 配列が並び、diff は `0x118`〜`0x1f8` 中心。
- 現在の解釈: `PALH` は 5 palette × 16 color の palette table。`TEXH` は frame/page offset table の候補だが、field3 が offset 数と一致するかは未確定。
- `docs\ai\tmp\hk_texh_offsets_count.py` で `TEXH` offset 配列を全長追跡。合格: sample1 `field3=0x203` に対し `offset_count=515`、sample2 `field3=0x21e` に対し `offset_count=542`。
- `TEXH` の offset 配列は 0x20 から始まり、first offset は `0x20 + field3 * 4` と一致。offset は `TEXH` block 内の frame offset として説明できる。
- `field1 = field4 + field5` が両 sample で成立。候補: `field4` data offset、`field5` frame data size、`field1` total size。`field6=0x800` は frame/page block size 候補。
- `docs\ai\tmp\hk_texh_frame_headers.py` で `TEXH` frame offset 先頭を dump。合格: `scratch\hk_texh_frame_headers.txt` に frame header fields と expected_size を保存。
- `TEXH` frame header 候補: field0 は `0x00060000` / `0x00080000` / `0x000a0000` / `0x000c0000` / `0x000f0000` のように要素数候補 + flags、field1 は `0x01600140` / `0x014001a0` のように packed size/coordinate 候補。frame size は offset diff `0x0d8`〜`0x2f8` で、header 内 field0 とは直接一致しない。
- `docs\ai\tmp\hk_texh_frame_data.py` で `TEXH` frame data を追跡。合格: frame header field5 = data size、field7 = data offset。data region は `TEXH` field5 から始まり、frame ごとに data_size だけ連続する。
- frame data 先頭は例 `70 00 00 00 08 00 40 00 40 00 40 00 40 00 00 00` で、frame data 内 header/vertex/page 候補。nibble は 0..f 全域。
- 次の検証: frame data 内 header の u32 配列を解析し、vertex count/stride/palette index を推定する。

### deeper nested FARC asset magic（2026-11-26）

- `docs\ai\tmp\hk_nested_farc_audio_magic.py` で top-level `FARC` 363 件、depth 6 まで追跡した。結果は `scratch\hk_nested_farc_audio_magic.txt`。
- leaf magic: `FARC` 8774、`PALH` 607、`TEXH` 86、`VAGp` 23、`414e4d48` 60。`SDRV` / `SMLT` はこの範囲で 0。
- tag 別 leaf: `GIRT` leaf に `PALH` 510、`GIRA` leaf に `TEXH` 40 / `PALH` 40 / `414e4d48` 54、`GIDC` leaf に `PALH` 57 / `TEXH` 40、`GISV` leaf に `VAGp` 15。
- `VAGp` sample: `top384/GIRT` abs `0x03887800` size `1081344` / `1080432`。
- 現在の解釈: `GIRT` は palette/audio container 参照を含む。`GIRA` は texture/animation/palette payload、`GIDC` は palette/texture payload、`GISV` は audio payload の候補。
- `docs\ai\tmp\hk_vagp_header.py` で `VAGp` header を dump。合格: magic `VAGp`、version `0x04000000`、0x20 に filename `magma.aif`、0x40 以降に ADPCM らしい block data。
- `docs\ai\tmp\hk_vagp_names.py` で `VAGp` filename を収集。合格: `magma.aif`, `JG_ATK1_00.wav`, `RI_APP_JG_12_01.`, `RI_ATK1_00.wav`, `MY_ATK1_03.wav`, `MY_ATK2_00.wav` を保存。
- 現在の解釈: `GISV` leaf は `.wav` / `.aif` 名を持つ audio asset。`VAGp` header は PS2 VAG 系 audio header 候補。
- `docs\ai\tmp\hk_vagp_be_parse.py` で `VAGp` header を big-endian 解析。合格: 全 sample version `4`、sample_rate `11025`、0x20 name field。`0x0C data_size` は asset 全体サイズではなく、loop/data 部分候補。例: `JG_ATK1_00.wav` size 3152、data_size `0x690`。
- 既知 PS2 VAG レイアウトでは 0x04 version、0x0C data size、0x10 sample rate、0x20 name、ADPCM data は 0x30 以降。本 game の `VAGp` は version 4 / 11025 Hz でこの形に近い。
- `docs\ai\tmp\hk_vagp_adpcm_blocks.py` / `docs\ai\tmp\hk_vagp_adpcm_flags.py` で ADPCM block を解析。合格: 16-byte zero lead-in 後、0x40 から PS-ADPCM block 列が始まる。block byte0 shift/filter、byte1 flags を確認。
- `data_size` は 0x30 lead-in を含む ADPCM 区切り長候補。例: `JG_ATK1_00.wav` data_size `0x690` 付近に end flags `0x01` / `0x07` と ASCII copyright `Hokuto for Atomiswave. ARC System Works co.` が続く。
- `magma.aif` では data_size `0x27d0` 後に次の `VAGp` header `pow_aura.aif` が現れ、1 asset 内に複数 VAG が連結されている。
- `docs\ai\tmp\hk_vagp_concat_headers.py` で `VAGp` asset 内の連結 header を走査。合格: `magma.aif` asset に `magma.aif` / `pow_aura.aif` / `ichigeki.aif`、`JG_ATK1_00.wav` asset に `JG_ATK1_00.wav` / `JG_ATK1_01B.wav`、`RI_APP_JG_12_01.` asset に `RI_APP_JG_12_01.` / `RI_APP_KN_13.wav`、`RI_ATK1_00.wav` asset に `RI_ATK1_00.wav` / `RI_ATK1_03.wav`、`MY_ATK1_03.wav` asset に `MY_ATK1_03.wav` / `MY_ATK1_05B.wav`、`MY_ATK2_00.wav` asset に `MY_ATK2_00.wav` / `MY_ATK2_01A.wav` を保存。
- 現在の解釈: `VAGp` asset は 1 header ではなく複数 VAG sample を連結した container 候補。sample 間は 0x800 境界または data_size 後の次 header 境界。
- `docs\ai\tmp\hk_vagp_all_assets.py` で nested FARC 内 `VAGp` leaf を sample 走査。合格: `scratch\hk_vagp_all_assets.txt` に 6 unique VAGp container / 13 VAG header を保存。
- 現在の解釈: `VAGp` container は `GISV` 系と `GIRT` 系に現れ、小 asset では次 header が `0x800` 境界、大きい asset では data_size 後の次 header 境界に並ぶ。
- `docs\ai\tmp\hk_scan_vagp_all.py` で `hk_b.bin` 全体を scan して `VAGp` header を抽出。初版は chunk overlap 分だけ file position が進む bug があり、scan 出力 offset が chunk index ごとに `0x40` ずつずれていた。`docs\ai\tmp\hk_check_start.py` / `docs\ai\tmp\hk_check_chunk2.py` で seek/read base を確認し、scan loop に `f.seek(pos)` を追加して修正。合格: 修正後の `scratch\hk_scan_vagp_all.txt` に file_size `611346432`、headers `2187`、sample_rate `11025` の audio header 一覧を保存。
- 修正 scan の代表 offset: `ryuugeki.aif` は `0x00364000`、`eiseikou.aif` は `0x00365800`、`hiei.aif` は `0x00366800`。初版 scan 出力の `0x00363f40` 等は copyright 文字列位置であり、実際の `VAGp` header ではなかった。
- `docs\ai\tmp\hk_scan_vagp_all_summary.py` で prefix/ext を集計。合格: 修正後の `scratch\hk_scan_vagp_all_summary.txt` に `JG_ATK2=78`、`SZ_ATK2=78`、`RI_ATK2=76`、`HT_ATK2=68`、`TK_ATK2=66`、`KN_APP=38`、`wav=1686`、`aif=196`、`wa=182` を保存。
- 現在の解釈: audio asset は `hk_b.bin` 全体に 2187 個の `VAGp` header として存在し、キャラ略称 + `APP` / `ATK1` / `ATK2` / `WDL` / `DMG` / `DEA` / `GRD` / `ETC` などの命名規則を持つ。name field は 32 bytes 制限で `wa` / `w` / 無拡張に切れている sample がある。
- `docs\ai\tmp\hk_vagp_top_category_map.py` で `VAGp` header を top-level FARC category range に対応付け。合格: 修正後の 2187 headers すべて対応し、`GICH=1087`、`GIVC=966`、`GISE=134`、`unmapped=0` を保存。`GIBM` はこの audio header 対応では 0。
- 現在の解釈: audio sample は top-level `GICH` / `GIVC` / `GISE` の large entry 内に nested FARC 経由で配置される。`GISV` は nested child tag であり top category 名ではない。
- `docs\ai\tmp\hk_audio_category_tags.py` で `GICH` / `GIVC` / `GISE` の nested FARC child tag を sample 集計。合格: `scratch\hk_audio_category_tags.txt` に entries 408、visited 1397、child tag 分布を保存。
- 集計: `GICH` child tags `GIRP=1075` / `GIRT=922` / `GIRA=921` / `GIDC=792` / `GIDS=780` / `GIDK=150` / `GISE=150` / `GIPS=76` / `GIEC=75` / `GISV=66`; `GIVC` child `GISV=31`; `GISE` child `GISV=3`。
- leaf sample: `GIVC` で `GISV:VAGp=87`、`GISV:FARC=62`。`GICH` の VAG header 対応は多いが、leaf magic 集計では非 ASCII magic が多く、完全な audio container 分類には magic hex 化と deeper traversal が必要。
- `docs\ai\tmp\hk_gich_vagp_leaf_map.py` で `GICH` の deeper leaf sample を収集し、`VAGp` header を leaf range に対応付けようとした。結果: `scratch\hk_gich_vagp_leaf_map.txt` に entries 385、visited 1352、leaves 14542、headers 2187、unmapped 2137 を保存。
- 現在の解釈: deeper leaf mapping は sample では不完全。`GIRA` / `GIDS` / `GISE` などの large leaf 内に audio sample が含まれる例はあるが、pair limit と visited により全 `VAGp` を leaf 単位で確定できない。top-level category 対応は安定している。
- `docs\ai\tmp\hk_vagp_prefix_by_category.py` で top entry 単位 prefix 集計。合格: 修正後の `scratch\hk_vagp_prefix_by_category.txt` に 2187 headers の category/prefix 集計を保存。
- 集計: `GICH` と `GIVC` にキャラ別 audio が対応。例: `GICH:0:20:0x00472800/1250816` total 108 prefixes `KN_ATK2=29` etc; `GIVC:16:2:0x23b49000/1250816` total 108 same KN。`GICH:0:60:0x00b30000/2030080` RO, `GIVC:16:4:0x23c7b000/2030080` RO。`GICH:0:96:0x0111a800/787968` TK, `GIVC:16:6:0x23e6b800/787968` TK。`GICH:0:133:0x016bc000/1195520` JG, `GIVC:16:8:0x23f2c800/1195520` JG。`GICH:0:175:0x01c39800/1102848` SN, `GIVC:16:10:0x24051000/1102848` SN。`GICH:0:217:0x02138800/982016` RI, `GIVC:16:12:0x2415f000/982016` RI。`GICH:0:258:0x0264c800/1286144` YD/KO/DA, `GIVC:16:14:0x2424f800/1286144` same。`GICH:0:301:0x02bf8800/1012224` SZ, `GIVC:16:16:0x2438a000/1012224` SZ。`GICH:0:332:0x03263000/1134592` HT, `GIVC:16:18:0x24482000/1134592` HT。`GICH:0:361:0x036bc000/541696` MY, `GIVC:16:0:0x23b48800/11352064` MY plus misc。
- `GISE:17:1:0x2461c000/659456` total 126 prefixes `aa=18`, `NA2_NAME=10`, `dash1=4`, `dash2=4`, `dash3=4`, `click=1`, `decide1=1`, `coin=1`, `bonus=1`, `swing1=1` など UI/system audio。
- 現在の解釈: `GICH` と `GIVC` はキャラ audio の重複/ミラー候補。`GISE` は UI/system audio。命名規則は `<キャラ略称>_<カテゴリ>_<番号>`。カテゴリ `APP` / `ATK1` / `ATK2` / `WDL` / `DMG` / `DEA` / `GRD` / `ETC` / `SUB`。
- `docs\ai\tmp\hk_vagp_gich_givc_compare.py` で `GICH` と `GIVC` の entry size 単位 sample 集合を比較。合格: 修正後の `scratch\hk_vagp_gich_givc_compare.txt` に一致率と差分 sample を保存。
- 比較結果: 共通 entry size で intersection が完全一致。例: `size=2030080` GICH 111 / GIVC 111 / intersection 111、`size=1286144` 117 / 117 / 117、`size=1250816` 108 / 108 / 108、`size=1195520` 97 / 97 / 97、`size=1134592` 86 / 86 / 86、`size=1102848` 85 / 85 / 85、`size=1012224` 91 / 91 / 91、`size=982016` 112 / 112 / 112、`size=787968` 84 / 84 / 84。
- 現在の解釈: 修正済み offset では `GICH` と `GIVC` のキャラ audio sample 集合は entry size 単位で完全一致。
- `docs\ai\tmp\hk_vagp_gich_givc_hash.py` で `GICH` / `GIVC` 共通 sample 名の ADPCM data hash を比較。合格: 修正後の `scratch\hk_vagp_gich_givc_hash.txt` に common_groups 966、identical 966、different 0 を保存。
- `docs\ai\tmp\hk_vagp_same_name_header_diff.py` で同一 sample 名の header を比較。合格: `scratch\hk_vagp_same_name_header_diff.txt` に GICH/GIVC の version、data_size、sample_rate、name、0x30 lead-in、0x40 ADPCM block 先頭が一致する例を保存。例: `KN_APP_00_04.wav` は GICH `0x00472800` と GIVC `0x23b49000` で header/data 先頭が同一。
- 現在の解釈: `GICH` / `GIVC` の共通 audio sample は byte 複製候補。以前の hash 不一致は scan offset drift による誤測だった。
- `docs\ai\tmp\hk_vagp_boundary_align30.py` で修正済み scan の次 header 境界を `data_size` の base を 0x30 として分類。合格: `scratch\hk_vagp_boundary_align30.txt` に `align200_30=1929`、`align800_30=181`、`exact30=44`、`other=32` を保存。
- `docs\ai\tmp\hk_vagp_data_size_endflags_sample.py` で `data_size` 終端付近の ADPCM flags を sample 確認。合格: `scratch\hk_vagp_data_size_endflags_sample.txt` に 80 sample で `off + 0x30 + data_size` の直前 2 blocks が flags `0x01` / `0x07` になる例を保存。例: `ryuugeki.aif` data_end30 `0x00365660` 直前 flags `0x00365640:01`, `0x00365650:07`。
- 現在の解釈: `data_size` は 0x30 の 16-byte zero lead-in を含む ADPCM 区切り長。ADPCM block 本体は 0x40 から始まり、実 ADPCM 長は `data_size - 0x10` 候補。終端は flags `0x01` / `0x07` の block まで。
- 現在の解釈: 同一 container 内の次 `VAGp` header は通常 `round_up(off + 0x30 + data_size, 0x200)` に並ぶ。一部は `0x800` 境界へ丸められる。
- `docs\ai\tmp\hk_vagp_boundary_other.py` で境界規則に当てはまらない 32 件を列挙。合格: `scratch\hk_vagp_boundary_other.txt` に container 遷移候補と例外 sample を保存。例: `RN_KN_01_01.wav` から `KN_APP_00_04.wav` への large gap、`ichigeki.aif` から GIVC 側 `0x23b49000` への large gap。
- `docs\ai\tmp\hk_vagp_boundary_other_mapped.py` で境界例外 32 件を top-level entry に対応付け。合格: `scratch\hk_vagp_boundary_other_mapped.txt` に 32 件すべてが異なる top-level entry 境界であることを保存。同一 entry 内の境界例外は 0 件。
- 現在の解釈: `VAGp` container 内の次 header 境界規則は同一 top-level entry 内で成立し、例外 32 件は top-level entry 遷移。audio container 抽出は top-level entry 単位で切ればよい。
- `docs\ai\tmp\hk_gibm_samples.py` で `GIBM` entry 21 件の先頭 256 bytes を dump。合格: `scratch\hk_gibm_samples.txt` に `GIBM` sample を保存。`GIBM` は `FARC` / `PALH` / `TEXH` / `VAGp` magic を持たず、16-bit signed/small delta のような連続値が中心。例: `00 00 fd ff e2 ff ...`、`00 00 0d 00 1b 00 ...`。
- `docs\ai\tmp\hk_gibm_entries.py` で `GIBM` entry 21 件の offset/size を列挙。合格: `scratch\hk_gibm_entries.txt` に entry 0 が `0x07608800` から `0x23b48800` まで GIBM 領域全体を覆い、entry 1..20 が `0x07608800` から `0x20848800` まで連続することを保存。
- `docs\ai\tmp\hk_gibm_structure.py` で entry 1..20 を signed 16-bit 配列として統計。合格: `scratch\hk_gibm_structure.txt` に zero 数、small 数、min/max、first values、zero gap、stride same を保存。entry 1..20 は滑らかな曲線・delta・zero run を持つ。値域は多くが `±30888` 前後、一部 `±32765` 前後。
- `docs\ai\tmp\hk_elf_tag_strings.py` / `docs\ai\tmp\hk_elf_gibm_table_parsed.py` で ELF 内の `GIBM"V` 型テーブルを解析。合格: `scratch\hk_elf_gibm_table_parsed.txt` に entry index 0..24、asset id `0x2711`〜`0x2726`、subtype `0x2256` (`"V`)、`u32=4` を保存。
- `docs\ai\tmp\hk_gibm_frames.py` で entry 1/2/10/20 の zero run と stride 256 zero 相関を確認。合格: `scratch\hk_gibm_frames.txt` に zero run 数と sample を保存。entry 1/10 は末尾付近に大きな zero run があり、entry 20 は先頭に 39085 個の zero run がある。stride 256 zero 相関はあるが、frame 区切りとは確定できない。
- `docs\ai\tmp\hk_top15_entries.py` で top-level `GIBM` entry の child count を確認。合格: `scratch\hk_top15_entries.txt` に `n=21` と entry 0..20 の offset/size を保存。
- `docs\ai\tmp\hk_gibm_mapping.py` で ELF `GIBM"V` テーブル 25 件、unique asset id 21 件、index entry 21 件を対応比較。合格: `scratch\hk_gibm_mapping.txt` に unique first occurrence と index entry 0..20 の暫定対応を保存。重複 id と missing `0x2722` は未確定。
- `docs\ai\tmp\hk_gibm_stride4.py` で entry 1/2/10/20 の stride 4/8/16/32/64/128/256/512/1024 same 数と groups4 を確認。合格: `scratch\hk_gibm_stride4.txt` に stride 4 same 数と 4 shorts group sample を保存。stride 4 は frame 境界候補として stride 16 より高いが確定には弱い。entry size がすべて 512 bytes の倍数であることを確認。
- `docs\ai\tmp\hk_elf_gibm_table_hexdump.py` で ELF `GIBM"V` テーブル 25 件を hexdump。合格: `scratch\hk_elf_gibm_table_hexdump.txt` に 16-byte record shape と duplicate/missing asset id を保存。失敗点: `count=4` の payload 内意味は未確認。
- `docs\ai\tmp\hk_gibm_entry0_stride512.py` で entry 0 先頭 4096 bytes を stride 512/256 bytes で dump。合格: `scratch\hk_gibm_entry0_stride512.txt` に block 先頭 8 shorts を保存。失敗点: 256-byte block が frame/channel boundary である最終確認は未実施。
- `docs\ai\tmp\hk_gibm_block_stats.py` で entry 1..20 の最大 4 MiB sample の stride 64/128/256/512 shorts を集計。合格: `scratch\hk_gibm_block_stats.txt` に block 数、first_zero、sign_changes を保存。失敗点: 全 entry で frame boundary を支持する stride は決定的でない。
- `docs\ai\tmp\hk_gibm_zeroheavy_heads.py` で entry 6/7/19/20 の先頭 1024 bytes を hexdump。合格: `scratch\hk_gibm_zeroheavy_heads.txt` に zero-heavy entry の先頭 sample を保存。失敗点: header/table 候補の意味は未確定。
- `docs\ai\tmp\hk_gibm_entry7_6_blocks.py` で entry 6/7 の先頭 16 個の 512-byte block を signed 16-bit として解析。合格: `scratch\hk_gibm_entry7_6_blocks.txt` に entry 6 の 1024-byte pair 類似、entry 7 の先頭 header/table prefix、block 内 `first_abs_gt_100` 位置を保存。失敗点: pair/header の意味は未確定。
- `docs\ai\tmp\hk_gibm_entry7_header_records.py` で entry 7 先頭 0x400 bytes を 4 x 256-byte / 16 x 64-byte に分割し、entry 6 先頭 0x400 bytes も比較。合格: `scratch\hk_gibm_entry7_header_records.txt` に entry 7 の約 0xb6-byte header prefix と entry 6 の 256-byte record 類似を保存。失敗点: ELF `count=4` と payload 4 分割の直接対応は未確定。
- 現在の解釈: `GIBM` は audio ではなく、ELF 型テーブルの subtype `"V` と signed 16-bit 配列の形状から vector/motion/curve 系 asset の可能性が高い。frame/field 構造は未確定。
- `docs\ai\tmp\hk_vagp_top_category_full.py` で 2187 headers の full category mapping を生成。合格: `scratch\hk_vagp_top_category_full.txt` に全 mapping を保存。`GISE` は 134 headers、`GIBM` は 0 headers。
- `GISE` sample: `GISE:17:1:0x2461c000/659456` に 126 headers、`GISE:17:0:0x2461c000/960512` に 8 headers。名前は `click.aif`、`decide1.aif`、`aa.aif`、`coin.aif`、`bonus.aif`、`swing1.aif`、`hit1.aif`、`guard1.aif`、`dash1.aif`、`boost.aif`、`pow_aura.aif`、`aura_max.aif`、`NA2_NUM00.wav`、`NA2_NAME_KN.wav`、`OP_NASE_VolUp2.w` など UI/system audio。
- 現在の解釈: `GISE` は UI/system audio container。`GIBM` には修正済み `VAGp` scan で audio header が対応しない。`GIBM` は audio 以外のデータ形式として扱うべき。
- 次の検証: `GIBM` の frame/field 構造を確定する。具体的には entry 内の zero run/stride 256・frame header 候補・asset id `0x2711`〜`0x2726` と index entry の対応を調べる。

### リード（未確認・調査価値あり）

- PS2Recomp 側に **GIFtag**（PS2 の画像タグコンテナ）解析の修正コミットがある（#384・2026-10-23「treat FLG=3 like IMAGE everywhere a GIFtag is parsed」）。本タイトルの画像が GIFtag 系であれば、PS2Recomp 経路で既存の扱いを流用できる可能性がある。**未確認**
- ArcSys の 2D 格闘は独自アーカイブ形式を使う傾向（一般論）。本タイトルのアーカイブ形式は ISO 実測まで不明。
- 独自圧縮形式の有無（仕様書の未確定事項）は未解決。

### hk_i.idx 索引レイアウトと hk_b.bin 配置規則の確定（2026-11-27）

- 正典: `docs/ai/reference/hk-idx-container-layout.md`。恒久ツール: `tools/analysis/r006/hk_idx_structure.py`（検証レポートと全 749 entry TSV を出力）。
- 索引レイアウト（実測で確定）: `0x00 "FARC"` / `0x04 version=1` / `0x08 category_count=18` / `0x0C payload 総数=749` / `0x10 u32[18]` descriptor ポインタ（`0x70..0x180`・stride 0x10）/ `0x58 "hk_b.bin"` + NUL（`0x58..0x6F` は 0）。
- descriptor = `{ char tag[4]; u32 block_off; u32 block_size; u32 zero }`。`block_size == 16 + entry_count*8` が 18 カテゴリ全てで成立。block は `0x190..0x1a18` に隙間なく連続。索引末尾 `0x1a18..0x1a20` に `{0,0}` 終端レコード 1 件。
- category block = `{ tag; u32 entry_count; u32 region_start; u32 region_span; {u32 data_offset; u32 data_size} × entry_count }`。`region_start/region_span` は hk_b.bin 上のそのカテゴリ領域。全カテゴリ領域が hk_b.bin を先頭から末尾まで覆い、最終終端 `0x24706800` はファイルサイズ 611,346,432 と一致。
- entry 配置規則（確定）: 次 entry 開始 = `align_up(data_offset + data_size, 0x800)`。全カテゴリで 0x800 境界以外へのギャップは 0 件（`gap_rule.other = 0`）。カテゴリ領域終端も 0x800 境界で、最終 entry 終端との差 0x520〜0x750 は末尾パディング。
- カテゴリ領域（hk_b.bin）: `GICH 0..0x3896800` / `GIBG 0x3896800..0x4c0e800` / `GICP 0x4c0e800..0x6211000` / `GIOT 0x6211000..0x73c2800` / `GIFT 0x73c2800..0x7483800` / `GISY 0x7483800..0x74b0800` / `GIS2 0x74b0800..0x7608800` / `GIBM 0x7608800..0x23b48800` / `GIVC 0x23b48800..0x2461c000` / `GISE 0x2461c000..0x24706800`。空カテゴリ 8 件（GIOB / GICN / GIBU / GIS1 / GIIT / GIMS / GIEF / GIET）は `region_start=0`・`span=0`。
- entry_count 合計 749 はヘッダ宣言値と一致。GIBM は 21 entry で領域 `0x1c540000`（474 MB 級）を占める。
- 未確定（本工程で埋めない）: アセット ID と (category, entry) の対応、カテゴリタグの意味、圧縮の有無、nested FARC child の field 意味、索引 749 entry を RPC 要求へ変換する EE 側経路。
- 前工程までの仮説の訂正: `hk_i.idx` の category を `0x10` 表から `{tag, count, records}` block として読んでいた解釈は不正確で、実際は `0x10` 表は 16-byte descriptor 表へのポインタ。旧 `tools/analysis/r006/hk_asset_index.py` は descriptor 表を block と取り違えて records を読んでいる（今後の参照は `hk_idx_structure.py` を正典とする）。

### nested FARC と payload magic の全件検証（2026-11-27）

- `hk_b.bin` を scratch へ抽出（611,346,432 bytes = 0x24706800。索引の最終領域終端と一致）。恒久ツール `tools/analysis/r006/hk_extract_bin.py`。pycdlib の `PyCdlibIO` は seek / read の状態管理に不具合があり、ISO 直読みではなく抽出ファイルに対して読む運用へ変更した。
- nested FARC は payload 内 361 件（GICH 192 / GICP 73 / GIS2 46 / GIBG 36 / GIVC 10 / GIOT 2 / GIFT 1 / GISE 1）。上位索引と同一レイアウト（ptr 表 + 16-byte descriptor + category block）であることを **361/361 で検証**（ptr 表なし候補は 0/361）。`tools/analysis/r006/hk_nested_farc_parse.py`。
- nested FARC の entry 先頭は索引のみで payload 本体を含まない（例 GICH[20] @0x5a4000 size 0x220 が指す子領域は 0x800..0x333800）。**子領域 offset は親カテゴリ領域開始からの相対**で、全 361 件の全 descriptor の `region_start+region_span` 最大値が親 span 以内に収まる（逸脱 0 件）。`absolute(child) = parent_region_start + child_region_start`。検証 `docs/ai/tmp/hk_nested_relative_check.py`。
- 観測 child tag: `GIRP` / `GIRT` / `GIRA` / `GIDC` / `GIPS` / `GIDK` / `GIDS` / `GISE` / `GIEC`。小 FARC では GIRP/GIRT/GIRA/GIDC + 空 GIDS の 4+1 構成が頻出。意味の割当は未確定。
- 全 749 entry の magic 集計（`tools/analysis/r006/hk_payload_survey.py`）: `FARC` 361（0x70..0x560・512 非倍数）、`PALH` 327（0x800..0x4b8800・全 512 倍数）、`VAGp` 24、`TEXH` 12（0x28800..0xf26000）、magic 無し 20（GIBM 21 件中 20 件・0x100000..0x3300000）、`SOSB` 1（新規）、`SDRV` 1、`SMLT` 1、`0xfdff0000` 1。
- category 別内訳の実測確定: GICH = FARC 192 / PALH 170 / VAGp 12 / TEXH 11、GICP = FARC 73 / PALH 73、GIS2 = PALH 46 / FARC 46、GIBG = PALH 36 / FARC 36、GIVC = FARC 10 / VAGp 10、GISY = 0xfdff0000 / SDRV / SMLT / SOSB。
- 正典へ転記: `docs/ai/reference/hk-idx-container-layout.md` §7 nested FARC・§8 payload magic 集計。

- 2026-11-27 nested FARC / payload 検証:
  - `python tools\analysis\r006\hk_extract_bin.py --iso "D:\ISO Files\PS2\HOKUTONOKEN.ISO" --out scratch\extracted\hk_b.bin` → `size=611346432 expected=0x24706800 match=True`
  - `python tools\analysis\r006\hk_payload_survey.py --bin scratch\extracted\hk_b.bin` → `entries=749`。出力 `scratch\hk_payload_survey.txt` / `scratch\hk_payload_survey.tsv`
  - `python tools\analysis\r006\hk_nested_farc_parse.py --bin scratch\extracted\hk_b.bin --samples 6` → `nested FARC tried=361 H1_valid=361 H2_valid=0`。出力 `scratch\hk_nested_farc_parse.txt`
  - `python docs\ai\tmp\hk_nested_relative_check.py` → `nested_farc_total=361`・全カテゴリ `fits_within_parent=farc`・`violations=0`。出力 `scratch\hk_nested_relative_check.txt`

### PALH / TEXH leaf header の共通規則（2026-11-27・意味論は未確定）

- 署名 `Hokuto for Atomiswave. ARC System Works co.` の開始位置 = header `w1`（offset 0x04 の u32）。PALH / TEXH 全 339 件で **324 件一致・不一致 0 件**（15 件は 0x800 窓内に署名なし）。
- PALH 最頻 shape: `w1=0x40 / w2=1 / w3=1 / w4=0x14 / w5=0x00100101 / w7=0x20`（208 件）。大型では `w3` に対応する offset 列（stride 0x48）が続く（例 `w1=0x1a0`・`w3=5` → `0x70, 0xbc, 0x108, 0x154`）。
- PALH の `0x20..0x3F` に 16 個の u16（単調 ramp または一定値）。小型 entry は `0x40` 以降が署名文字列の繰り返しで埋まる。
- TEXH 12 件は header 固定値が全件同一（`w2=0x00010004`・`w3=3`・`w8=0x2c`・`w15=0xffffffff`）。`w1 - w4 == w5`（例 0x2e840 - 0x2e280 = 0x5c0）。`w12` の u16 pair は (640, 800) または (640, 1024)。`w11` 下位 u16 は 25 / 30 / 35。
- 未確定: palette 色形式、TEXH の pixel format・寸法・stride・swizzle、GIRP / GIRT / GIRA / GIDC と PALH / TEXH の対応。推測で仕様化していない。

- 2026-11-27 PALH / TEXH 検証:
  - `python tools\analysis\r006\hk_palh_texh_fields.py --bin scratch\extracted\hk_b.bin --window 2048` → `PALH/TEXH signature placement rule: sig==w1=324, sig_absent=15`（不一致 0）。出力 `scratch\hk_palh_texh_fields.txt`
  - `python docs\ai\tmp\hk_texh_headers.py` → TEXH 12 件の header words / u16 / 候補 (w,h,bits)。出力 `scratch\hk_texh_headers.txt`
  - `python docs\ai\tmp\hk_palh_small_dump.py` → 小型 PALH の hexdump。出力 `scratch\hk_palh_small_dump.txt`

### ELF 側 asset component schema 表の発見（2026-11-27）

- ELF `.data` vaddr `0x002c8e00` 以降（file off `0x001c8e80`）に 16-byte record の schema 群: `{u32 slot, u32 tag, u32 sub, u32 param}`。tag は `GIRP` / `GIRT` / `GIPS` / `GIRA` / `GIEC` / `GIDC` / `GISE` / `GIDS`（LE u32）。
- record は group 単位で並び、全 group が `slot=3, tag=0` と `slot=0x0d, tag=0` の 2 record で終端する。
- group 例: `0x2c8e00` = GIRP(sub0,param8) / GIRT / GIPS / GIRA(0) / GIRA(1) / GIEC / GIDC(0) / GIDC(1) / GIDC(2) / GISE、`0x2c8ec0` = GIDS / GIRP / GIRT / GIRA(0) / GIRA(1) / GIEC / GIDC、`0x2c8f50` = GIRP(param4) / GIRT / GIRA。
- nested FARC の child tag 集合（GIRP / GIRT / GIRA / GIDC / GIPS / GIDS / GIEC / GISE）と一致する。slot が nested FARC の descriptor 配列位置に対応する候補として未確認。
- 未確定: group ↔ アセット ID / category-entry 対応、`param` と `slot` の意味。対応は断定していない。

- 2026-11-27 ELF asset schema 表:
  - `python tools\analysis\r006\hk_elf_ref_lookup.py --find GIRT --find GIRP --find GIRA --find GIDC --find PALH --find TEXH` → `GIRT count=13` / `GIRP count=9` が vaddr `0x002c8e04..0x002c9274` の連続領域に集中。出力 `scratch\hk_elf_asset_tags_find.txt`
  - `python docs\ai\tmp\hk_elf_asset_tag_table.py` → vaddr `0x002c8e00..0x002c9300` の 16-byte record hexdump。出力 `scratch\hk_elf_asset_tag_table.txt`

- schema group ポインタ表: vaddr `0x2c92b0` に 14 個の u32 ポインタ（`0x2c8df0 .. 0x2c9260`）+ `0,0` 終端。各ポインタは schema group 先頭。component 数は 1〜7 で、(1,2,5) 型が最頻。`param` に 4 / 32 を持つ group がある。
- dispatch 表候補: vaddr `0x2c92f0` に 13 個の u32 ポインタ（`0x1443b0, 0x143e10, 0x143c60, 0x143a00, 0x143960, 0x143860, 0x143780, 0x1436a0, 0x1435c0, 0x1434d0, 0x1433e0, 0x143300, 0x143260`）+ 0 終端。全て code 領域を指す → asset kind 別 handler 候補。
- 併せて `0x2c9330` に `EFF_` / `000` 文字列 word を観測（意味未確定）。
- 未確定: 14 group ↔ 13 handler 対応、kind 番号と category / nested FARC の対応。次工程は code `0x143260..0x1443b0` の命令列解析。

- 2026-11-27 schema / dispatch 表:
  - `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x2c8e00 --vaddr 0x2c8ec0 --vaddr 0x2c8f50 --vaddr 0x2c8fa0` → `0x2c8ec0/0x2c8f50/0x2c8fa0` への aligned 参照が vaddr `0x2c92b4..0x2c92bc`（ポインタ表）。出力 `scratch\hk_elf_schema_refs.txt`
  - `python docs\ai\tmp\hk_elf_schema_ptr_table.py` → `0x2c92b0` の 14 group pointer と `0x2c92f0` の 13 code pointer を列挙。出力 `scratch\hk_elf_schema_ptr_table.txt`（component 表示の tag フィールドは slot を表示する不具合があった。tag 自体は `scratch\hk_elf_asset_tag_table.txt` の hexdump で確認済み）

### 13 handler 候補の正体と async IO 経路への接続（2026-11-27）

- 13 ポインタの住所は生成コード上の関数開始ではなく **上位関数内部の label**。`0x143260` / `0x143300` は `sub_001430B0` 内部、`0x1433e0` は `sub_001433A0` 内部。jump table 経由の分岐先として emit されている（KI-20261126-12 と同一系の境界分割）。
- enclosing `sub_001430B0` の callee 12 件: `0x11A548`(memcpy 候補) / `0x1201A0` / `0x1433A0` / `0x1473D0` / `0x147660` / `0x1B1C50` / `0x1B22A0` / `0x1B24F0` / `0x1B2550` / **`0x27F8E0`** / `0x2815C0` / `0x281710`。
- `0x27F8E0` は前工程で async semaphore request 経路（`func_29D000` → `func_27F5B0` → `func_29C340`）と特定済みの関数。asset kind 処理が async IO 要求を呼ぶ観測として接続した。
- `sub_001433A0` の callee 7 件: `0x1201A0` / `0x143480` / `0x147660` 他。
- 恒久ツール追加: `tools/analysis/r006/function_callees.py`（生成コードから住所の callee 集合を抽出。関数開始でなく label 住所も扱える）。

- 2026-11-27 handler 候補解析: `python tools\analysis\r006\function_callees.py --addr 0x143260 --addr 0x143300 --addr 0x1433e0 --addr 0x1434d0 --addr 0x1435c0 --addr 0x1436a0 --addr 0x143780 --addr 0x143860 --addr 0x143960 --addr 0x143a00 --addr 0x143c60 --addr 0x143e10 --addr 0x1443b0` → 全住所が「label inside 上位関数」と判定。出力 `scratch\r006_handler_callees.txt`

### nested FARC child tag → payload magic の対応を確定（2026-11-27）

- 実測: `GIRP→PALH` / `GIRT→TEXH` / `GIRA→ANMH` / `GIDC→COLH` / `GIPS→GIPS` / `GIDS→SCRT` / `GISE→VAGp`。`GIDK` / `GIEC` は span 0 の空 child として観測。
- child 実体は `absolute = parent_region_start + child_region_start`（§7 の規則で参照成功）。
- GIRP（PALH）は subtable offset 列 stride 0x48（72 bytes）× `w3` 件。GIRT（TEXH）は offset 列 stride 0x178（376 bytes）。GIDC（COLH）は stride 4 の offset 列。GIPS は (index, 0) 対の列。
- schema group の slot 値（GIDS=0, GIRP=1, GIRT=2, GIPS=4, GIRA=5/6, GIEC=7, GIDC=8/9/0x0a, GISE=0x0c）と child tag が一致する。対応の断定には lookup 経路の証明が必要で、未確定として記録。
- 未確定: PALH 72-byte subtable の色数・色形式、GIRT stride 376 の意味（frame / tile）、pixel format・swizzle、COLH / ANMH / SCRT の field 意味。

- 2026-11-27 child payload 実体: `python tools\analysis\r006\hk_child_payload_dump.py --bin scratch\extracted\hk_b.bin --samples 5 --bytes 64` → GIRP=PALH / GIRT=TEXH / GIRA=ANMH / GIDC=COLH / GIPS=GIPS / GIDS=SCRT / GISE=VAGp を観測。出力 `scratch\hk_child_payload_dump.txt`

### PALH subtable の実測（2026-11-27）

- subtable 間隔は **0x4C（76 bytes）**（`0x70 → 0xbc → 0x108 → 0x154`。0x48 ではない）。
- 1 record の実測形: `{ u32 0x00200101; u32 0; u32 running; u16 × 32 }`。`running` は record 間で 0x7c → 0xc8 → 0x114 → 0x160 と 0x4C 刻みで増加（件数ではなくオフセット/サイズ累乗候補）。
- 末尾 64 bytes = u16 32 個。値域は 0x8000 台〜0xffff（例 `ffff 8842 9ce7 94a5 6bad 0094 ...`）。色エンコード（5-5-5 / 5-5-5-1 / luminance）は未確定。
- 小型 PALH（`w1=0x40`・`w3=1`）では subtable offset 列が header 内 `0x14` にあり、`0x20..0x3F` に u16 16 個の ramp が入る。

### schema 表が EE 側 RPC async IO family から参照されていることを確認（2026-11-27）

- `lui 0x2d` + 負即値検索で `0x2c92b0` への参照を特定: `0x1431c4`（`sub_001430B0` 内）、`0x14465c`、`0x29ee1c`、`0x29f2ac`、`0x29f604`、`0x2a0144`。`0x2c8e00` への参照は `0x299218`。
- `sub_0029EBD0`（label `0x29edf0`）が 4 個の schema 表ポインタ `0x2c92b0 / 0x2c92c0 / 0x2c92d0 / 0x2c92e0` を生成（`lui 0x30` + `addiu -0x6D50/-0x6D40/-0x6D30/-0x6D20`）。
- 同じ block で global `0x3924A0` を読み、`sltiu < 0xB` で範囲検査 → `(idx<<2) + 0x2c9310` → `jr`。`0x2c9310` は 13-code pointer 表（`0x2c92f0`）の index 8..12 で、取り得る値は `0x1435c0 / 0x1434d0 / 0x1433e0 / 0x143300 / 0x143260`（index 5..10 は 0）。
- `sub_0029EBD0` の callee 21 件は全て `0x29Exxx` / `0x29Fxxx` / `0x2A0xxx` / `0x2A2xxx` 系（SIF RPC async IO family）。
- 未確定: global `0x3924A0` の書き込み元（kind index の供給元）、14 group と 5 handler の対応関係。

- 2026-11-27 schema 表参照側の特定: `rg -n "0x6D50|0x7200" scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/ps2_recompiled_functions.cpp | rg -n addiu` → 参照 7 箇所。`python tools\analysis\r006\function_callees.py --addr 0x29edf0` → enclosing `sub_0029EBD0`・callee 21 件。出力 `scratch\r006_29edf0.txt`

### TEXH データ分布の実測と offset 列 stride の訂正（2026-11-27）

- TEXH の offset 列 stride は **0x158（344 bytes）**（`0x8a0 → 0x9f8 → 0xb50 → 0xca8 → 0xe00`）。以前記録した 0x178 は u16 表示からの誤読。
- 別の TEXH（`0x42b000`）では `0x20` 以降が offset 列ではなく header field（`0x2c, 0x364, 0x57c, ...`）。offset 列の有無・開始位置は entry ごとに異なる。
- TEXH payload 先頭データは small u16 値と `0xffffffff` sentinel を含む record 列として観測（`00 00 0a 00 1d 01 78 00 ... ff ff ff ff ...`）。4bpp nibble 分布は 0 支配的（253/512・291/512）、distinct byte 34〜38。
- global `0x3924A0` は `sub_0029EBD0` 領域内でのみ初期化（`0x29ec10` で 0）と更新（`0x29ee78 / 0x29eea8 / 0x29eec0 / 0x29eeec`）される**巡回カーソル**と判定。アセット ID でも kind 固定値でもない。
- pixel storage 形式（bpp・swizzle・mipmap）は未確定のまま。PALH ramp の u16 値列（`0x8000, 0x8423, 0x8c66, 0x9069, 0x9cee, 0xa954, ... 0xffff`）も観測したがエンコードは未確定。

- 2026-11-27 TEXH データ分布: `python docs\ai\tmp\hk_texh_data_probe.py` → TEXH 2 件の header words / offset 列 / nibble 分布。出力 `scratch\hk_texh_data_probe.txt`
- 2026-11-27 global `0x3924A0` の書き込み範囲: `rg -n "0x3924A0u|24A0\(" scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/ps2_recompiled_functions.cpp` → 参照は `0x29ec10`（zero 初期化）と `0x29ee6c..0x29ef10`（read/update）のみ。

### IOP 側 RPC サーバ image の特定（2026-11-27）

- `modules_module.pak` は ELF（entry `0x3c4`、PT_LOAD `off=0xa0 vaddr=0 filesz=0xc40`）で `sifman` / `sifcmd` / `SIFDMA` / `sceSifSetDma` / `cdvdman` / `cdvdstm` / `sio2man` / `loadcore` / `modload` / `thbase` を含む → EE が `sceSifSetDma` で送る IRX pack。
- `modules_ioprp310.img` は非 ELF（size `0x43f51`）で `IOP_SIF_manager` / `IOP_SIF_rpc_interface` / `FILEIO` / `FILEIO_service` / `File_Manager` / `PsIIfileio` / `CDVDFSV` / `CDVDMAN` / `CdSearchFile` / `LOADFILE` / `LoadFile` / `LoadModuleByEE` / `LOADCORE` / `MODLOAD` を含む → libsd 系の IOP RPC サーバ image（FILEIO / LOADFILE / CD 系）。
- EE 側 id（`0x80011300/1C/1E+k`、`0x80011301/03/05`）の即値一致は両ファイルで 0 件。登録値は実行時合成と推定されるが未確認。
- 未確定: CID ↔ サービス対応、packet `0x360280` field と FILEIO 引数の対応、IOP 側 handler 住所。

- 2026-11-27 IOP 側走査: `python tools\analysis\r006\iop_rpc_cid_scan.py --target scratch\extracted\modules_module.pak --target scratch\extracted\modules_ioprp310.img` → CID 即値 0 件。`module.pak` は ELF・IRX 名一覧、`ioprp310.img` は非 ELF・FILEIO/LOADFILE 系文字列。出力 `scratch\r006_iop_rpc_cid_scan.txt`

### request packet `0x360280` の field 仕様を命令列で確定（2026-11-27）

- `sub_00299380($a0=request object, $a1=dest, $a2=dest+0x80)` が packet へ書く順序を実測: `+0x00←object+0x00`、`+0x04←object+0x04`、`+0x08←object+0x08`（entry index）、`+0x0C←object+0x0C`、`+0x10←object+0x10`、`+0x14..0x23←object+0x14..0x23`（lbu/sb の byte copy loop）、`+0x28←$a1`（dest）、`+0x2C←$a2`（dest+0x80）。
- RPC 呼び出しは send / recv とも 0x90 (144) bytes で同一バッファを両用に使用。cid は `0x80011301` / `0x80011303` / `0x80011305`。前提として flag `0x2E70F0` と semaphore `0x360A40`。
- `+0x00` の kind 値（1 / 2）の意味、16-byte block の内容（名前列か LBA/size か）、IOP 側の解釈は未確定。

- 2026-11-27 packet field 仕様: `sub_00299380` の生成コード（`ps2_recompiled_functions.cpp` 定義行 2071136、命令 `0x2993c8..0x299408` と `0x299410..` の byte copy loop）を直接読んで field 対応を確定。packet への WRITE32 トレース（`ps2TraceGuestWrite(... 0x360280u / 0x360284u / 0x360288u / 0x36028Cu / 0x360290u / 0x3602A8u / 0x3602ACu ...)`）が対応の根拠。

### TEXH コンテナ構造を ELF 側再配置コードと突合して確定（2026-11-27）

- 全 12 TEXH entry を `tools/analysis/r006/hk_texh_records.py` で走査し、header・section 表・block 配置の規則を確定（出力 `scratch\hk_texh_records.txt`、集計 `entries=12, sig==w1=12, w4+w5==w1=12, tableA_count==count=12, gaps=0, blocks=501, last_block_end==sig=12, w4==sig-w5=12`）。
- ELF 側に TEXH の **in-place 再配置**処理を発見: `sub_0025F230`（`0x25f230..0x25f340`、生成コードで `lui 0x4858` + `ori 0x4554` = `"TEXH"`）。この関数が構造の正しさを裏付ける:
  - `lh 0x8` が 4 であること、`lhu 0xA` の bit0 が 1 であること（処理後に bit15 をセット＝再設定済み marker）
  - `lw 0xC` = **section 数**（GICH 系 3、GIOT[3] 1）で、`0x20` から u32 相対 offset 表を読み **絶対 pointer へ書き換える**
  - 各 section record は `{u16 flags; u16 entry 数}` で、entry 表は **record+0x18・stride 0x20**
- これにより header field が確定: `w2 = {u16 format=4; u16 flags=1}`、`w3 = section 数`、`w4 = block data 総 length`、`w5 = block data 開始`、`w1 = 終端 = 署名位置`、`w9 / w10 = section 2 / 3 record 位置`、header `0x2e` の u16 = entry 数（§8 の count と一致）。
- entry（32 byte）= `{tag(0x00066020 / 0x00066822); block_off; block_off_dup; block_size; 0xffffffff; flags; u16 x0,y0,x1,y1}`。rect は 501 件中 500 件で **128×128**（section 3 の 1 件だけ 256×256）。section 1 の格子は **5 列 × ceil(count/5) 行・原点 (43,8)**（12/12 で同一）。
- block 内部 = `[16-byte header][1024-byte CLUT = 256 × {b,g,r,a}][index data]`。CLUT は同一 section 内で全 block 一致（section 1: 24/24、GIOT[3]: 18/18）、section 間で相違。index data 長は **501/501 で 16 byte の倍数**。
- 棄却: index data を 2-byte `{index,count}` RLE として pixel 総数を rect 面積 16384 と比較 → **501/501 で不一致**。block header 固定部は `1,8,128,128,128`（501/501）で、`A`/`B`/`X` の意味は未確定。
- ELF 側 `sub_0025F500`（`0x25f500..0x25f930`、`lui 0x484C` + `ori 0x4150` = `"PALH"`）は on-disk 解析でなく **メモリ上 PALH object（32 byte）の構築**。on-disk PALH の field 解析関数は未特定。

### EE 側 channel table 0x35D700 / slot table 0x360A48 の命令列確定（2026-11-27）

- 呼び出し連鎖: `sub_00298320 → sub_00298C10 → sub_00298D60(kind,entry) / sub_00298B60(kind,entry) → sub_0029A268(record+0x284, dest) → sub_00299380`（§13 packet）`+ sub_0029A790(slot)`。完了側は `sub_002988D0 → func_29A570 / func_29A3C8 / func_29A4A0 / func_29A6B0`。
- channel record base `0x35D700`・要素 **656 byte**（`x*5 → *8 → +x → *16`）。`sub_00298D60` が `record+0x54=0 / +0x58=0 / +0x5C=0 / +0x60=-1`、request object（`record+0x284`）に `+0=2`、`+4=(kind==1)`、`+8=entry`、`+0xC=0`、`+0x10=0` を書き、`0x35D7E0 + (kind+entry)*656 + i*12`（i=0..0x1F）へ `{u32 0; u16 0xF; u16 3; u32 0}` を作り、`func_11A548(record+0x64, 0x2E6FC0, 0x80)` で 128-byte template をコピー。
- `sub_00298B60` の dest = `0x35D700 + (kind+entry)*640 + 0x2580`、`sub_002988D0` の受取先 = 同 `+ 0x2690`。`record+0x4C` = slot id、`record+0x14..0x33` = 32-byte byte 配列、`0x2E70C0` = 32-byte 変換表。
- `sub_0029A268` は **dest の 64-byte 境界**を要求（`andi 0x3F`）。成功時 slot record **`0x360A48 + 0x334*slot`**（820 byte）の `+0=1`、`+0x10=dest`。
- `sub_0029A3C8` は `func_29A860` が返す info の **`+2`（u8 長さ）を length、`+0x1C` を payload 先頭**として `func_11A548`（memcpy）で dest へコピー → **RPC 応答 payload は info 内 inline 格納・長さ u8**。
- `sub_00298C10` のループは kind 0..1・entry 0 のみ = この表は 749 entry の要求表ではない（§14 の未確定事項として維持）。

## Verification

- 2026-11-27 `python tools\analysis\r006\hk_idx_structure.py --out scratch\hk_idx_structure.txt --tsv scratch\hk_idx_entries.tsv` → 18 カテゴリ全て `size_check=OK`、`gap_rule.other=0`、`total_entries=749` / `match=True`。出力 `scratch\hk_idx_structure.txt`・`scratch\hk_idx_entries.tsv`。
- 索引の生 word 確認: `python docs\ai\tmp\hk_idx_raw_dump.py` → `scratch\hk_idx_raw_dump.txt`、`python docs\ai\tmp\hk_idx_block_words.py` → `scratch\hk_idx_block_words.txt`（GISE / GIBM / GIOT / GICH block の word 配置から `{tag, count, region, entries}` 構造を特定）。

- `joacolns/psretrox`（および fork）の README で「paused / not under active development」と機能一覧を確認。報道（gamersky 2025-04）で進捗約 8% を確認。
- `docs\ai\tmp\pycdlib_probe.py` で ISO 内ファイル一覧とサイズを取得。
- `docs\ai\tmp\asset_probe.py` で主要ファイルの先頭 64 bytes を取得し、`FARC` / `PALH` / `RESET` / ELF / ICO を確認。
- `docs\ai\tmp\hk_asset_index.py` で `hk_i.idx` のカテゴリ索引と `hk_b.bin` のヘッダ分類を集計し、`scratch\hk_asset_index_report.txt` に保存。
- `reshax.com/topic/19255-ps2-hokuto-no-ken-shinpan-no-sousousei-kengou-retsuden-hk_bbin-hk_iidx` と `github.com/smiRaphi/UniPyX/commit/fe78d9165756c161b4a5438fe166ede540ae1f9f` を取得し、既存抽出ロジックを確認。
- `docs\ai\tmp\hk_asset_payload.py` でサンプルペイロード先頭 256 bytes を取得し、`scratch\hk_asset_payload_report.txt` に保存。合格: `PALH`、nested `FARC`、`VAGp`、`SDRV`、`SMLT`、`0xfdff0000`、`GIBM` の先頭構造を観測。
- `docs\ai\tmp\hk_asset_magic_scan.py` で索引 749 entry の magic と nested FARC child tag を集計し、`scratch\hk_asset_magic_scan_report.txt` に保存。合格: `FARC` 363、`PALH` 328、`VAGp` 22、`TEXH` 11、nested child `GIRT` 339 / `GIRP` 338 / `GIRA` 337 / `GIDC` 189 / `GIDS` 159 を確認。
- `docs\ai\tmp\hk_nested_farc_children.py` で nested FARC child entry の tag/size/flags を集計し、`scratch\hk_nested_farc_children_report.txt` に保存。合格: `GIRT` 339、`GIRP` 338、`GIRA` 337、`GIDC` 189、`GIDS` 159、flags すべて 0 を確認。
- `docs\ai\tmp\hk_nested_farc_child_samples.py` で child payload sample を dump し、`scratch\hk_nested_farc_child_samples.txt` に保存。合格: child payload 先頭に `tag + count` のサブテーブルがある sample を確認。
- `docs\ai\tmp\hk_nested_farc_subtables.py` で child payload のサブテーブル形状を集計し、`scratch\hk_nested_farc_subtables_report.txt` に保存。合格: 大半が `count + 1` 個の offset/size pair 構造であることを確認。
- `docs\ai\tmp\hk_nested_farc_data_samples.py` で subtable pair の data body sample を取得し、`scratch\hk_nested_farc_data_samples.txt` に保存。合格: `GIRT` が nested `FARC` を指す sample、`GIRA` / `GIDC` / `GIDS` / `GISE` が raw data を指す sample、`GIRP` が parent `FARC` header を指す sample を確認。
- `docs\ai\tmp\hk_nested_farc_pair_sizes.py` で nested FARC child subtable pair の size 関係を全 sample で集計。合格: `scratch\hk_nested_farc_pair_sizes_report.txt` に `TAG_PAIR0_PARENT_EQ=0`、`GIRP pair0=0x800` 多数、`GIRP pair0-pair1 diff=1984` 最多、`GIRT pair0 offset=0x800` 多数を保存。
- `docs\ai\tmp\hk_girp_header_hexdump.py` で `GIRP` pair0/pair1 の先頭 hexdump を取得。合格: `scratch\hk_girp_header_hexdump.txt` に `GIRP` pair0 が parent `FARC` header/table block を指す sample を保存。
- `docs\ai\tmp\hk_nested_girp_follow.py` で parent `GIRT` pair0 の nested `FARC` を追跡。合格: `scratch\hk_nested_girp_follow.txt` に nested `FARC` の `GIRP` offset 0、`GIRT` offset 0x800、`GIRA` offset 0x1000、`GIDC` offset 0x1800 構造を保存。
- `docs\ai\tmp\hk_nested_farc_payload_magic.py` で top-level `FARC` entry 80 件から depth 4 まで child pair を追跡。合格: `scratch\hk_nested_farc_payload_magic.txt` に `GIRA` / `GIDC` leaf の `PALH` / `TEXH` sample path を保存。
- `docs\ai\tmp\hk_palh_texh_samples.py` で nested `FARC` 経由の `PALH` / `TEXH` leaf を dump。合格: `scratch\hk_palh_texh_samples.txt` に `PALH` header/offset/color 列と `TEXH` header/offset 配列を保存。
- `docs\ai\tmp\hk_palh_texh_parse.py` で `PALH` / `TEXH` header を解析。合格: `scratch\hk_palh_texh_parse.txt` に `PALH` 5 palette × 16 color と `TEXH` offset/diff 配列を保存。
- `docs\ai\tmp\hk_texh_offsets_count.py` で `TEXH` offset 配列長を検証。合格: `scratch\hk_texh_offsets_count.txt` に `field3` と offset count の一致、`field1 = field4 + field5` を保存。
- `docs\ai\tmp\hk_texh_frame_headers.py` で `TEXH` frame header を dump。合格: `scratch\hk_texh_frame_headers.txt` に frame header fields と expected_size を保存。
- `docs\ai\tmp\hk_texh_frame_data.py` で `TEXH` frame data を追跡。合格: `scratch\hk_texh_frame_data.txt` に frame header field5/field7 と data hexdump を保存。
- `docs\ai\tmp\hk_nested_farc_audio_magic.py` で top-level `FARC` 363 件、depth 6 まで追跡。合格: `scratch\hk_nested_farc_audio_magic.txt` に `VAGp` sample path と tag 別 leaf magic を保存。
- `docs\ai\tmp\hk_vagp_header.py` で `VAGp` header を dump。合格: `scratch\hk_vagp_header.txt` に `VAGp` header fields と filename を保存。
- `docs\ai\tmp\hk_vagp_names.py` で `VAGp` filename を収集。合格: `scratch\hk_vagp_names.txt` に audio asset 名を保存。
- `docs\ai\tmp\hk_vagp_be_parse.py` で `VAGp` header を big-endian 解析。合格: `scratch\hk_vagp_be_parse.txt` に version 4 / sample_rate 11025 / data_size 候補を保存。
- `docs\ai\tmp\hk_vagp_adpcm_blocks.py` / `docs\ai\tmp\hk_vagp_adpcm_flags.py` で ADPCM block flags を解析。合格: `scratch\hk_vagp_adpcm_blocks.txt` と `scratch\hk_vagp_adpcm_flags.txt` に block flags と連結 header/copyright を保存。
- `docs\ai\tmp\hk_vagp_concat_headers.py` で `VAGp` asset 内の連結 header を走査。合格: `scratch\hk_vagp_concat_headers.txt` に audio sample 名と header 境界を保存。
- `docs\ai\tmp\hk_vagp_all_assets.py` で nested FARC 内 `VAGp` leaf を sample 走査。合格: `scratch\hk_vagp_all_assets.txt` に 6 unique VAGp container / 13 VAG header を保存。
- `docs\ai\tmp\hk_scan_vagp_all.py` / `docs\ai\tmp\hk_scan_vagp_all_summary.py` で `hk_b.bin` 全体の `VAGp` header を抽出・集計。合格: 修正後の `scratch\hk_scan_vagp_all.txt` と `scratch\hk_scan_vagp_all_summary.txt` に 2187 headers と prefix/ext 集計を保存。
- `docs\ai\tmp\hk_check_start.py` / `docs\ai\tmp\hk_check_chunk.py` / `docs\ai\tmp\hk_check_chunk2.py` で scan offset drift の原因を確認。合格: `scratch\hk_check_start.txt`、`scratch\hk_check_chunk.txt`、`scratch\hk_check_chunk2.txt` に seek/read base と chunk 内 actual `VAGp` 位置を保存。
- `docs\ai\tmp\hk_vagp_top_category_map.py` で `VAGp` header を top-level FARC category range に対応付け。合格: 修正後の `scratch\hk_vagp_top_category_map.txt` に 2187 headers の category 対応 `GICH=1087` / `GIVC=966` / `GISE=134` / `unmapped=0` を保存。
- `docs\ai\tmp\hk_audio_category_tags.py` で `GICH` / `GIVC` / `GISE` の nested FARC child tag を sample 集計。合格: `scratch\hk_audio_category_tags.txt` に child tag 分布を保存。
- `docs\ai\tmp\hk_gich_vagp_leaf_map.py` で `GICH` deeper leaf sample と `VAGp` leaf 対応を収集。合格: `scratch\hk_gich_vagp_leaf_map.txt` に sample 結果と unmapped 数を保存。
- `docs\ai\tmp\hk_vagp_prefix_by_category.py` で top entry 単位 prefix 集計。合格: 修正後の `scratch\hk_vagp_prefix_by_category.txt` に category/prefix 集計を保存。
- `docs\ai\tmp\hk_vagp_gich_givc_compare.py` で `GICH` / `GIVC` entry size 単位 sample 集合を比較。合格: 修正後の `scratch\hk_vagp_gich_givc_compare.txt` に intersection 完全一致を保存。
- `docs\ai\tmp\hk_vagp_gich_givc_hash.py` で `GICH` / `GIVC` 共通 sample 名の ADPCM data hash を比較。合格: 修正後の `scratch\hk_vagp_gich_givc_hash.txt` に common_groups 966、identical 966、different 0 を保存。
- `docs\ai\tmp\hk_vagp_same_name_header_diff.py` で同一 sample 名の header を比較。合格: `scratch\hk_vagp_same_name_header_diff.txt` に GICH/GIVC header/data 先頭一致例を保存。
- `docs\ai\tmp\hk_vagp_boundary_align30.py` / `docs\ai\tmp\hk_vagp_boundary_other.py` で `VAGp` 次 header 境界を分類。合格: `scratch\hk_vagp_boundary_align30.txt` に `align200_30=1929` / `align800_30=181` / `exact30=44` / `other=32`、`scratch\hk_vagp_boundary_other.txt` に例外 32 件を保存。
- `docs\ai\tmp\hk_vagp_data_size_endflags_sample.py` で `data_size` 終端付近の ADPCM flags を sample 確認。合格: `scratch\hk_vagp_data_size_endflags_sample.txt` に 80 sample で `off + 0x30 + data_size` 直前 flags `0x01` / `0x07` を保存。
- `docs\ai\tmp\hk_vagp_top_category_full.py` で 2187 headers の full category mapping を生成。合格: `scratch\hk_vagp_top_category_full.txt` に全 mapping と `GISE=134` / `GIBM=0` を保存。
- `docs\ai\tmp\hk_vagp_boundary_other_mapped.py` で境界例外 32 件を top-level entry に対応付け。合格: `scratch\hk_vagp_boundary_other_mapped.txt` に 32 件すべてが top-level entry 遷移であることを保存。
- `docs\ai\tmp\hk_gibm_samples.py` で `GIBM` entry 21 件の先頭 256 bytes を dump。合格: `scratch\hk_gibm_samples.txt` に `GIBM` が audio magic を持たない raw data 候補であることを保存。
- `docs\ai\tmp\hk_gibm_entries.py` / `docs\ai\tmp\hk_gibm_structure.py` で `GIBM` entry 1..20 を ISO file 経由で signed 16-bit 配列として解析。合格: `scratch\hk_gibm_entries.txt` と `scratch\hk_gibm_structure.txt` に contiguous offsets/sizes と zero/stride/curve 統計を保存。
- `docs\ai\tmp\hk_elf_tag_strings.py` / `docs\ai\tmp\hk_elf_gibm_table_parsed.py` で ELF 内 `GIBM"V` 型テーブルを解析。合格: `scratch\hk_elf_gibm_table_parsed.txt` に asset id `0x2711`〜`0x2726`、subtype `0x2256` (`"V`)、`u32=4` を保存。
- `docs\ai\tmp\hk_gibm_frames.py` で entry 1/2/10/20 の zero run/stride 256 相関を確認。合格: `scratch\hk_gibm_frames.txt` に zero run 数、run sample、stride 256 zero 相関を保存。
- `docs\ai\tmp\r006_dump_func_disasm.py` で generated code から対象関数の disasm comment 列を抽出。合格: `scratch\r006_dump_func_disasm.txt` に `sub_00299380` / `sub_00299570` / `sub_0029A1C0` / `sub_0029A268` / `sub_0029A790` / `sub_0029A808` / `sub_0029B340` / `sub_0029B4A0` / `sub_00106830` / `sub_00103058` / `sub_0010C9A0` / `sub_0010C9F0` / `sub_0027F780` / `sub_00298B60` / `sub_002988D0` / `sub_00298C10` / `sub_0029A3C8` の命令列を保存。
- `docs\ai\tmp\r006_callers.py` で `jal func_X` / `j func_X` を逆引き。合格: `scratch\r006_callers.txt` に `func_299380` caller 1 件、`func_299570` caller 1 件、`func_29A268` caller 1 件、`func_29A808` caller 4 件、`func_29B340` caller 8 件、`func_29B4A0` caller 6 件、`func_298B60` caller 1 件、`func_27F780` caller 1 件を保存。
- `rg "FAST_WRITE32\(0x3649|FAST_WRITE32\(0x364A"` で `ps2recomp_out_skip` 内の folded write を検索。合格: 0x3649xx への write は `sub_0029B340` / `sub_0029B4A0` の `0x364900` / `0x364904` だけと確認。失敗点: 0x360980 / 0x360A00 への absolute write は generated code に存在しない（staging 側は allocator 側の queue 配下のため）。
- `docs\ai\tmp\r006_dump_func_disasm.py` で `sub_00298FC8` / `sub_00299268` / `sub_002992B0` / `sub_00298D60` / `sub_00298EE0` / `sub_00298CD0` / `sub_00298A70` / `sub_00298AC0` / `sub_00298890` / `sub_0011A548` / `sub_00105C30` の命令列を抽出。合格: `scratch\r006_dump_func_disasm.txt` に RPC 初期化・終了・memcpy・entry block 構築の命令列を保存。
- `docs\ai\tmp\r006_callers.py` で `func_2988D0` caller 1 件（`sub_00298890`）、`func_298B60` / `func_298D60` / `func_298EE0` / `func_298CD0` / `func_298FC8` caller 各 1 件（`sub_00298C10`）を確定。合格: `scratch\r006_callers.txt` に category 0..1・entry 0 のみを使用する呼び出し元を保存。
- `ps2EntryRunner.exe` を `background_process` で実行し `scratch\ps2EntryRunner_run26.txt` に保存。合格: `sceCdSearchFile:ok` 8 件、`[IOP] loaded IRX` 11 件、`sceSifSetDma:DESC` の `src=0x39b100 size=0x1470` / `src=0x39c570 size=0x3d30` / `src=0x3a02a0 size=0x2c20` を module.pak ELF offset と照合一致。失敗点: guest は tick 12840 まで `sub_001CDD40` から抜けられず、`gsw=0` / `vif=0` のまま。
- 2026-11-27 TEXH 全件検証: `python tools\analysis\r006\hk_texh_records.py --out scratch\hk_texh_records.txt` → `entries=12, sig==w1=12, w4+w5==w1=12, tableA_count==count=12, w9==tableA_end=11, w10==tableB_end=11, w5==first_block_off=11, gaps=0, blocks=501, last_block_end==sig=12, w4==sig-w5=12`。GIOT[3] は header 形状が異なり 3 項目だけ不一致（section 1 が無く entry 表 19 件）。
- 2026-11-27 TEXH block 内部: 同一 tool の `clut_identical` / `index_len%16` / `clut low3==0` / `alpha values` 集計 → 全 entry で `index_len%16 = {0: n}`（501/501）、CLUT 一致は section 内のみ（GICH[16] 24/41、GIOT[3] 18/18）、**CLUT alpha は 12/12 entry で `{0x00, 0x80}` のみ**、色 byte の low3==0 割合 59〜69%（5-bit 展開でない）。
- 2026-11-27 RLE 仮説の棄却: `python docs\ai\tmp\hk_texh_rle_test.py` → `blocks=501 sum==area (index,count)=0 (count,index)=0`。
- 2026-11-27 ELF 側 root cause 検索: `rg "lui .*0x4858|ori .*0x4554|lui .*0x484c|ori .*0x4150"` → `0x25f260`（TEXH）と `0x25f564`（PALH）。`python tools\analysis\r006\hk_elf_ref_lookup.py --find TEXH --find PALH --findhex 0x48584554 --findhex 0x484c4150` → ELF 内 string / data 出現 0 件（magic は命令即値でのみ存在）。
- 2026-11-27 disasm: `python tools\analysis\r006_dump_func_disasm.py sub_0025F230 sub_0025F500` → `scratch\r006_dump_func_disasm.txt`（TEXH 再配置と PALH object 構築の命令列）。`sub_00298D60 / sub_00298AC0 / sub_00298A70 / sub_002984E0 / sub_0029A3C8 / sub_0029A570 / sub_0029A4A0 / sub_002988D0 / sub_00298320` の命令列も同 tool で取得。
- 2026-11-27 逆引き: `python tools\analysis\r006_callers.py 298C10 29A790 29A1C0 298EE0 298D60 298CD0 298FC8 29A570` → `func_298c10` caller 1 件（`sub_00298320`）、`func_29a790` caller 2 件（`sub_0029A268` / `sub_0029A570`）、`func_29a570` caller 2 件（`sub_002988D0` / `sub_0029A4A0`）。
- 2026-11-27 TEXH accessor 逆引き: `python tools\analysis\r006_callers.py 25F230 25FEB0 25F500` → `func_25f230` caller 6 件（`sub_00143930` / `sub_00143D70` / `sub_00145170`×2 / `sub_001454E0` / `sub_001456A0`）。`python tools\analysis\r006_dump_func_disasm.py sub_0025EDD0 sub_0025EE70 sub_0025EED0 sub_0025EF60 sub_0025FEB0` → `sub_0025EF60` が `base+0x20`・stride 4 の section 表を bit15 で相対/絶対判定する命令列を確認（合格）。
- 2026-11-27 TEXH loader / callback 経路: `python tools\analysis\r006_dump_func_disasm.py sub_00145170 sub_00263270 sub_001454E0` → `sub_00145170` が `func_263270` へ `t2 = 0x1454E0`（callback）を渡す（`lui 0x14` + `addiu 0x54E0`）、`sub_00263270` が global `0x314AE4` の command struct へ引数を配置、`sub_001454E0` が `func_1CB270` / `func_1CAC20` を 2 組呼ぶことを確認（合格・命令列は `scratch\r006_dump_func_disasm.txt`）。
- 2026-11-27 PALH 色エンコード全件実測: `python tools\analysis\r006\hk_palh_palette_decode.py --show 3 --out scratch\hk_palh_palette_decode.txt` → `entries=327, sig==w1=324, subtables=63, subtable_running==offset+12=63, subtable_word1==0=52, colors_total=2016, colors_bit15_set=2016, colors_gray_555=318, entries_with_subtable=25, entries_no_subtable=302`。合格: 全色で bit15=1、5:5:5 分割で灰色一致が 15.8%（無作為期待 0.1%）、subtable の 3 番目 u32 が color 配列 offset（record+0x0C）。
- 2026-11-27 GS upload 候補の追跡: `python tools\analysis\r006_dump_func_disasm.py sub_001CB270 sub_001CAC20 sub_00149F30` → `sub_001CB270` は global `gp-0x7E80` の getter、`sub_001CAC20` は `gp-0x7BC0` の表から index で object を取り `func_149FC0` へ tail call、`func_149FC0` は `sub_00149F30` 内 label（548-byte record 表の flag bit0x2 / bit0x10 操作）で **GS PSM 指定ではない**ことを確認（仮説棄却）。
- 2026-11-27 TEXH 実行時 texture record 展開: `python tools\analysis\r006_dump_func_disasm.py sub_0025EFA0 sub_0025EF30 sub_00264780 sub_002647D0 sub_00264C10 sub_00290CB0 sub_00290F60` → `sub_00290CB0` が global `0x322B80` の 64-byte record（index = entry+0x10、stride 64）へ `+0x0C = log2(w>>1)`、`+0x10 = log2(h>>1)`、`+0x22 = entry+0x14`、`+0x24 = entry+0x16`、`+0x1C = entry+0x04`、`+0x34 = (tag&0x10)?4:8`、`+0x3C = f(block+0x0E)` を書き込むことを確認。`sub_00290F60` は `floor(log2(a0>>1))` のループ（合格）。entry の `+0x14/+0x16` = width/height と確定（reference §9B）。
- 2026-11-27 index data 寸法分布: `python tools\analysis\r006\hk_texh_records.py --out scratch\hk_texh_records.txt` の `index_len tableA/B/C` → table A mean 658〜816（max 2016）、table B mean 5519〜6448（max 14432）、table C 33872〜46560。合格: `+0x34` を bpp と読む解釈は table B/C が table A より 7〜8 倍大きいことで矛盾（reference §9B.1）。raw 8bpp / 4bpp 格納仮説は 3 table すべてで棄却。
- 2026-11-27 TEXH decoder 特定: `python tools\analysis\r006_dump_func_disasm.py sub_002903F0 sub_00290600` → `sub_002903F0` が期待展開サイズ `ceil(w*h/16)*16`（128×128 → 16384）を計算し `record+0x3C == 2` で `func_290600` / 否则 `func_290880` を呼んで返り値と比較、`sub_00290600` は 16-bit window bit reader・byte token reader・4-bit nibble reader を持ち `distance=(token>>6)+1 / length=(token&0x3F)+2` の LZ copy と 4-bit literal（一部 `ori 0x10`）で展開することを確認（合格・reference §9C）。
- 2026-11-27 decoder 入口設定の解読: 同一 dump の `0x290618..0x290688` → `lhu 0x2(a0)` が 0 なら cursor base `a0+0x10`、非 0 なら `a0+0x410`（**0x410 = 16 + 1024 = header + 256-entry CLUT**）。`t6 = base`（制御 bit）、`t4 = base + u16[6]`（4-bit literal）、`t5 = base + u16[0]`（LZ token）と確認し、block header の `u16[0]` / `u16[6]` が index data 内 sub-stream 開始 offset であることを特定（合格・reference §9C.1）。
- 2026-11-27 decoder 分岐の再読: cursor base は 3 変種（`a0+0x10` / `a0+0x50` / `a0+0x410`）。`beql(0x29062c)` と `b(0x290634)` の分岐先はいずれも `0x290658`（base `0x410`）と読め、`a0+0x50` 分岐の到達経路は未特定。観測 501 block は `u16[1]=1`・`u16[2]=8` で base `0x410` を通る（reference §9C.1）。
- 2026-11-27 TEXH decoder byte 精度再現: `python tools\analysis\r006_dump_func_disasm.py sub_002903F0 sub_00290600 sub_00290880` → `scratch\r006_dump_func_disasm.txt`。制御 bit reader の mask は `lui 0x8000` 由来の `0x80000000`（32-bit LE word の bit31..0）であり、旧「16-bit window mask `0x8000`」は誤読。byte reader は 32-bit LE word から下位 byte ずつ 4 byte 消費する。`python tools\analysis\r006\hk_texh_decoder.py --out scratch\hk_texh_decoder_all.txt` → `blocks=501, selector_3=305, decode290600_exact_end=305, decode290880_exact_end=196, decode290600_ctrl_le_B=305, decode290600_lit_le_A=305, decode290600_tok_le_idx=305, decode290880_ctrl_le_A=196, decode290880_byte_le_idx=196`。合格: 全 TEXH block が `func_290600` / `func_290880` の命令列どおりで期待サイズちょうどに到達し、sub-stream 境界内に収まる。

### RPC CID 対応表の確定と CID 値の訂正（2026-11-27）

- `rg "ori .*0x13[0-9A-Fa-f][0-9A-Fa-f]\b"` で生成コード内の CID 構築を列挙。**すべて `lui $a1, 0x8000` + `ori $a1, 0x13xx`**（直接確認: `0x299050/0x299058` = 0x1300、`0x2990f0/0x2990f8` = 0x131C、`0x299434/0x299444` = 0x1301、`0x299664/0x299674` = 0x1303）。
- したがって **CID は `0x800013xx` 系**であり、従来資料の `0x80011300 / 0x80011301 / 0x80011303 / 0x80011305 / 0x8001131C / 0x8001131E` は誤り。§12・§13・§13B の記述を訂正し、対応表を §13C として追加。
- 登録側 `func_106650`（caller 14 件）: `sub_00298FC8` が `0x80001300`（`a0 = s1+0x180`）・`0x8000131C`（`a0 = s1+0x1D0`）・計算値（`$s3` に `ori 0x131E`）で 3 回登録。
- 呼び出し側 `func_106830`（caller 68 件）: asset IO family での cid は `0x80001301 / 1302 / 1303 / 1304 / 1305 / 1315 / 1316 / 1317 / 1318 / 1319 / 131A / 131C / 131D / 1363`。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --findhex 0x80011300 --findhex 0x80011301 --findhex 0x80011303 --findhex 0x80011305 --findhex 0x8001131C --findhex 0x8001131E` → 全 0 件（CID は命令即値でのみ構築）。合格。
- 2026-11-27 RPC wrapper の命令列: `python tools\analysis\r006_dump_func_disasm.py sub_00106650 sub_00106830` → `sub_00106650` は client struct へ server id を保存し `func_105C30(0x80000009, ...)` を呼ぶ `sceSifBindRpc` 候補、`sub_00106830` は rpc_number / send / recv / size を rpc struct へ保存し `func_105C30(0x8000000A, ...)` を呼ぶ `sceSifCallRpc` 候補。したがって `0x80001300 / 131C / 131E+k` は server id、`0x80001301...` は rpc_number として整理（合格）。
- 2026-11-27 IOP 側 RPC 登録: `python tools\analysis\r006\iop_rpc_cid_scan.py --target scratch\extracted\modules_module.pak --target scratch\extracted\modules_ioprp310.img --out scratch\r006_iop_rpc_cid_scan.txt` → `module.pak` raw off `0x32fc` で `sid=0x80001300` / handler `0x1c88` / buffer `0x2f08` / queue `0x2d80`、raw off `0x3394` で `sid=0x8000131C` / handler `0x1bcc` / buffer `0x2f98` / queue `0x2d98`、raw off `0x3438` で `sid=0x8000131E+index` / server data table `0x2e70` stride 68 / queue table `0x2db0` stride 24 / buffer table `0x3428` stride 144 / handler `0x1b70` を確認。`ioprp310.img` には raw data `0x80001300` 1 件（off `0x1e23`）。合格。
- 2026-11-27 IOP rpc_number jump table: `python tools\analysis\r006\module_pak_rpc_map.py --out scratch\module_pak_rpc_map.txt` → handler `0x1c88` が `rpc_number - 0x80001301` index の jump table（vaddr `0x2560`）へ分岐し、`0x80001301/02/03/04/15/16/17/18/19/1A/1D/63` が内部 handler へ到達、`0x80001305..14/1B/1C/1E..62` は `0x1d80` error 候補。内部 handler の packet field 読み書き（例: `0x8000131A` は packet+0/+4 を読み packet+8/+12 を渡し packet+140 へ書く）を命令列で確認。合格。
- 2026-11-27 IOP module 名と import wrapper: `docs\ai\tmp\r006_module_pak_sections.py` / `docs\ai\tmp\r006_module_pak_iopmod_dump.py` → RPC 登録がある module off `0x1470` は `.iopmod` 名 `Dbc_Manager`、`.data` 名 `PsIIdbcman  3100`。`0x1730` / `0x1768` / `0x17a0` / `0x17d8` / `0x1848` / `0x18cc` は import resolver `0xecc` 経由で service index `0..5` を呼ぶ wrapper。FILEIO/LOADFILE import 名は未確定。合格（module 名と wrapper 構造）。
- 2026-11-27 Dbc_Manager dispatch 構造の訂正: `docs\ai\tmp\r006_module_pak_import_disasm.py` / `docs\ai\tmp\r006_module_pak_import_disasm2.py` → `0xecc` は `0x27c0 + socket*40` の status を確認し、`0x27cc + socket*40 + index*4` の function pointer を返す socket 毎の device dispatch。`0x1730` / `0x1768` / `0x17a0` / `0x17d8` / `0x1848` / `0x18cc` は operation index `0..5` wrapper。合格（import 名は未確定）。
- 2026-11-27 IOP RPC jump table の target / internal handler 対応訂正: `python tools\analysis\r006\module_pak_rpc_map.py --out scratch\module_pak_rpc_map.txt` → `0x80001318` は target `0x1d38` → internal `0x1aac`、`0x80001319` は target `0x1d48` → internal `0x1af8`、`0x8000131A` は target `0x1d58` → internal `0x1b34`。旧 §13D の `1318 -> 0x1a7c` / `1319 -> 0x1aac` / `131A -> 0x1af8` は jump target と internal call の取り違え。合格。
- 2026-11-27 EE 側 RPC wrapper の packet field 意味: `docs\ai\tmp\r006_extract_rpc_callers.py` → `scratch\r006_rpc_callers_disasm.txt`、`python tools\analysis\r006_dump_func_disasm.py sub_0029A070 sub_0029A570 sub_0029A808 sub_0029A8C8 sub_0029A930` → `scratch\r006_dump_func_disasm.txt`。`0x8000131A` は packet+0 socket / +4 arg / +8 length、reply data packet+0xC、result packet+0x8C。`0x80001319` は send data packet+0xC、`0x80001318` は send data packet+0x10 / recv data packet+0x90 / result packet+0x110。合格（asset read/write family の field 対応）。
- 2026-11-27 外部 corroboration: PS2Recomp 系 DBCMAN 解析資料が `0x80001300` main server、jump table `0x2560`、`0x80001363` version、`0x80001304` status table、`0x80001301` socket creation、`0x80001302` delete、`0x80001303` socket→device、`0x8000131C` socket server、`0x8000131E/F` 0x90-byte variant としており、`module.pak` 実測と一致。合格（外部整合）。
- 2026-11-27 sub-stream offset 規則の全 block 検証: `python tools\analysis\r006\hk_texh_records.py --out scratch\hk_texh_records.txt` → `u16[0] <= index_len` 501/501、`u16[6] < u16[0]` 485/501（table A 325/325・table C 12/12・table B 148/164）。例外 16 件は `u16[6] == 128` 固定の section 2 block。合格（section 1 と section 3 で規則成立、section 2 は配置が異なると記録）。
- 2026-11-27 EE 側 FILEIO / iopheap / loadfile bind: `docs\ai\tmp\r006_extract_fileio_rpc.py` → `scratch\r006_fileio_rpc_disasm.txt`、`python tools\analysis\r006_callers.py func_107770 func_10AB98 func_10B0E8` → `scratch\r006_callers.txt`。`sub_00107770` は `0x80000001`、`sub_0010AB98` は `0x80000003`、`sub_0010B0E8` は `0x80000006` を bind。fileXio 風 rpc_number `6/8/9/0x10/0x12/0x15` を観測。合格（library 名は候補）。
- 2026-11-27 CDVD search file 経路: `scratch\ps2EntryRunner_run35_dltrace.txt` で `pc=0x29af70` の return 地点から `\DATA\HK_I.IDX;1` と `\DATA\HK_B.BIN;1` search を確認。生成コードでは `sub_0029AED0` 内の `jal func_10F238` 直後。`sub_0010F238` は server id `0x80000597` を bind し、`sub_002A2220` は search file 後の size から sector 数を計算して `func_110180` 経由で read する。合格（HK_I / HK_B の CDVD 読み込み経路）。
- 2026-11-27 索引から payload 取得までの抽出経路: `python tools\analysis\r006\hk_payload_survey.py --out scratch\hk_payload_survey.txt --tsv scratch\hk_payload_survey.tsv` → `entries=749`。`hk_extract_bin.py` → `hk_idx_structure.py` → `hk_payload_survey.py` の順で全 entry の offset / size / magic を再現。合格（R006 抽出範囲完了）。
- 未実施: TEXH index data の符号化（decoder 関数未特定）、on-disk PALH を解析する ELF 側関数、GIRT / GIRP payload の pixel / palette 形式、音声・動画の完全変換、GIBM 形式特定、素材名対応表。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（ISO 実測完了まで保留）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
