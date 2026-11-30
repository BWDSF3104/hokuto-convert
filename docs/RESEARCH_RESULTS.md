# RESEARCH RESULTS — R001〜R010 統合結果と方式選定（2026-11-26）

本ファイルは調査フェーズ（Phase 00〜05）の統合結果。詳細と根拠は `docs/ai/tasks/2026-11-26-r001..r010-*.md`。**確定**（一次情報で確認）と**未確定**（推測・未実測）を分離して記載する。

## 0. 現状の結論（1 行）

ユーザー提供 ISO のハッシュが redump と一致し、通常版/廉価版は同一ディスク内容として扱える。PS2Recomp の L1 翻訳は本 ELF で decode failures 0、8 関数除外後 unhandled 0 を確認。MSVC 互換最小パッチで L2 `ps2x_tests` 523/523 合格、L3 は `ps2EntryRunner` が ELF load・entry 実行・IOP module.pak 読み込み・GS 初期化・`\DATA\HK_I.IDX;1` 検索成功まで到達。実験パッチで invalid 0xFF path と `cdvdman:84` を解消し tick 130 まで frame upload 継続、run22 では callback stack overlap 候補による saved `$ra=0x6` 破損を観測。PS2Tek/Play! 参照で `SetupThread(stack=-1)` の main stack が RAM 上位の予約領域として扱われることを確認し、runtime の exclusion 方向が main stack 使用領域 `[0x1FE0000,0x1FF0000)` を保護していない候補に絞った。run24 の exclusion 実験では `EeScheduler` 停止は 0 件で tick 10680 まで boot loop が継続し、残存 `guest-branch Return target=0x0` へ問題が移った。決定論性は未完成。**暫定主軸は方式 B（再コンパイル＋GS/音声/入力自作置換）、フォールバック C、追加候補 D。次は方式 B の control-flow 手動解決、残存 Return target=0x0 解析、R006 asset semantics 確定、GGPO 決定論性検証に進む。**

## 1. R001 PS2Recomp 適合性

| 層 | 判定 | 根拠 |
|---|---|---|
| 翻訳（decode） | 実用的（他タイトルで decode 失敗 0 の実績） | issue #351（MoH Vanguard: 18,876 関数・7.31M 行・ビルド 0 error・guest 実行到達） |
| 命令の正確さ | **未十分** | open issue #434/#397/#435/#439/#393/#391 系（MMI・VU・分岐の誤値） |
| ハードウェア/ランタイム | **未完成** | Wiki「runtime is currently the most underdeveloped part」・「performance is very bad for VU and GS」 |
| 決定論性 | **現状不可**（修正前提） | #440/#406（乱数 stub）・#441（EE スケジューラ） |
| 本タイトル固有 | 未確定 | ISO 未受領（R004 で実測） |

ライセンス GPL-3.0・C++20・CMake 3.20+・MSVC 中心。推奨手順は Ghidra + `ExportPS2Functions.java` → TOML。アドレスバインドはビルド間で移植不可。

## 2. R002/R003 ディスク・ELF（公開基準値）

- redump disc 44595: SLPM 66660 と SLPM 66941 を**同一エントリ・同一トラックハッシュ**で管理。SHA-1 `a0392092a456a9c1a6373ae174138c48dcb471ca`・MD5 `8c53697acc3b0e63ed055938be85649b`・CRC-32 `a77eedb6`・2,251,360 sectors・EXE date 2007-01-22・Version 1.00。
- 通常版は特典ディスク同梱（disc 45917）。国内運用解説「ベスト版との違いはおまけディスクの有無のみ」が補強。
- → **両バージョンの差分判定は、ユーザー ISO のハッシュ照合 1 手でほぼ確定する**（不一致時のみ差分解析）。
- 実測: ISO パス `D:\ISO Files\PS2\HOKUTONOKEN.ISO`。SHA-1/MD5/CRC-32/sectors/size は redump と一致。
- 実測: 実行ファイル `/SLPM_666.60`（2,082,224 bytes）、ELF32 LE MIPS EXEC、entry `0x00100008`、flags `0x20924000`、PT_LOAD 1 個（RWX）と空 PT_LOAD 1 個。明確な `.symtab` / `.strtab` は観測できず stripped 前提。
- 実測: SCE ライブラリ参照 `PsIIlibgraph3100`、`PsIIlibdma`、`PsIIlibkernl3100`、`PsIIlibcdvd`、`PsIIlibmc`、`PsIIlibdbc`、`PsIIlibpad2`。IOP 起動参照 `cdrom0:\MODULES\IOPRP310.IMG;1`。
- 実測: PS2Recomp は `5582` functions、`0` symbols、`8` sections、`0` relocations を抽出。

## 3. R004 命令対応率

測定は 3 層（L1 decode／L2 意味論一致／L3 実行到達）。**「命令対応表」は decode 失敗だけでなく誤値を含む表にする**（decode できるが誤値の命令が実測で確認されているため）。

- L1 実測: PS2Recomp 全関数実行で decode failures `0`、Unhandled instructions `8015`、Warnings `204`、Errors `8015`。
- L1 実測: 上位 7 関数（データ混入/境界誤認候補）を除外すると unhandled `1`。さらに `sub_002EF308` を除外すると unhandled `0`、decode failures `0`、warnings `192`、errors `0`。
- 残課題: 192 件の `unresolved JR/JALR` を `jump_tables` / `entry_points` / `patches` で解決できるか評価する。
- Capstone 暫定集計: COP0 `3,369`、COP1 `46,731`、COP2 `748`、MMI `444`。PS2Recomp 定数で primary を読み替えた値。

## 4. R005 PCSX2 連携

PCSX2 組み込み Debugger（R5900/R3000 レイアウト・Memory Search・breakpoint・MIPS ディスアセンブル）で観測は成立する → 「内部メモリを無条件に読める」前提は不要。既存の **PCSX2-MCP**（AI 操作ブリッジ）を先に評価し不足だけ自作補完。候補アドレス（体力 `0x0035FC9C` 系・北斗七星ゲージ `0x00AAED58` 系）は**公開チート由来の未検証リード**。

## 5. R006 アセット

PSRetrox（`joacolns/psretrox`）は**作者明言で開発停止・進捗約 8%**。メイン基盤にしない。ISO9660 走査・VAG 音声変換などの参照実装のみ評価。PS2 一般形式（VAG/PS-ADPCM・TIM2・GS テクスチャ・PSS）は既知だが**本タイトルの形式は ISO 実測で部分的に確定**。

- 実測: `/data/hk_i.idx` は `FARC` version 1、category count 18、参照先 `hk_b.bin` の索引。
- 実測: `hk_b.bin` 内ヘッダに `PALH`、nested `FARC`、`VAGp`、`SDRV`、`SMLT`、`0xfdff0000`、`GIBM` 系データを確認。
- 実測: nested FARC の tag leaf で `GIRP` / `GIRT` は container/header block 参照中心、`GIRA` / `GIDC` は `PALH` / `TEXH` を含む payload 中心、`GISV` は `VAGp` を含む audio payload 中心。
- 実測（2026-11-27 全 327 entry）: `PALH` の色は **u16 の 1:5:5:5（bit15 = 1 + 5-bit × 3）**。検出した全 2016 色で bit15 が 2016/2016、5-bit 分割で各 field が 0..31・distinct 32、3 field 一致の灰色が 318/2016（無作為なら 0.1%）。subtable record は stride `0x4C` で `{u32 tag=0x00200101; u32 word1; u32 color_array_offset; u16 color[32]}`、**`color_array_offset == record 位置 + 0x0C`（63/63）**。entry 分類は署名が `0x40` に始まる small 208 件・`0x40` から u16 色対が並ぶ 83 件・subtable 持ち 25 件・その他 11 件。5-bit の R/G/B 並び順は未確定（旧「16 個の u32 color」は同一 64 byte の別読みとして置換）。
- 実測（2026-11-27 訂正・旧「`field3` = frame count・offset 配列 `0x20 + field3*4`」は棄却）: `TEXH` は header `0x40` + **section 数（`0x0C` の u32、GICH 系 3 件）の相対 offset 表（`0x20` から）**で、各 section は `{u16 flags; u16 entry 数}` + **record+0x18・stride 0x20 の entry 表**。entry = `{tag 0x00066020/0x00066822; block_off; block_off_dup; block_size; 0xffffffff; flags; rect u16×4}` で **rect は 501 件中 500 件が 128×128**。header `0x08` の u16 = 4・`0x0A` の bit0 = 1 を ELF 側 `sub_0025F230`（`0x25f230`）が要求し、同関数が相対 offset を絶対 pointer へ in-place 変換する（＝構造の裏付け）。
- 実測: `TEXH` block = `[16-byte header][1024-byte CLUT = 256 × {c0,c1,c2,alpha}][index data]`。CLUT alpha は 12/12 entry で `{0x00, 0x80}` のみ。**index data は 4-bit 値の LZ77 系圧縮**で、decoder は `func_290600`（selector 3 / texture record `+0x3C == 2`）/ `func_290880`（selector 1 以外）。展開後サイズは `ceil(w*h/16)*16`（128×128 → 16384 byte、1 px = 1 byte）。`func_290600` は制御 bit stream `[0,B)`、4-bit literal `[B,A)`、byte token `[A,index_len)` を使い、制御 bit `0` で 4-bit literal（一部 `ori 0x10`）、`1 1` で `distance=(token>>6)+1`・`length=(token&0x3F)+2` の copy、`1 0` で `distance=token1+1`・`length=token2+3` の copy（`distance=1,length=3` が終端）を行う。`func_290880` は raw byte literal、2-byte copy、1-byte copy、zero-run を持つ。全 501 block で byte 精度再現に成功（305 件 `func_290600`、196 件 `func_290880`、すべて期待サイズちょうどで終端 marker 到達）。entry の `+0x14/+0x16` = width/height（`sub_00290CB0` が global `0x322B80` の 64-byte record へ `log2(w>>1)` / `log2(h>>1)` 等を書き込む）。参照: `docs/ai/reference/hk-idx-container-layout.md` §9・§9B・§9C。
- 実測: `VAGp` は big-endian header、version 4、sample rate 11025、0x20 に filename、0x40 以降に PS-ADPCM block。1 asset 内に複数 VAG sample が連結される container 候補。sample 間は小 asset で `0x800` 境界、大きい asset で data_size 後の次 header 境界。
- 実測: 修正済み scan で `hk_b.bin` 内の `VAGp` header 2187 個を列挙。top category 対応は `GICH=1087` / `GIVC=966` / `GISE=134`。`GICH` / `GIVC` の共通 audio sample 966 件は header と 0x40 以降 data が byte 一致。
- 実測: `VAGp` の `data_size` は 0x30 lead-in を含む ADPCM 区切り長で、終端直前 flags は `0x01` / `0x07`。次 header は通常 `round_up(off + 0x30 + data_size, 0x200)` に並ぶ。一部は `0x800` 境界へ丸められる。境界例外 32 件はすべて top-level entry 遷移で、同一 entry 内の例外は 0 件。
- 実測: `GISE` は UI/system audio container で `click.aif`、`hit1.aif`、`dash1.aif`、`NA2_NAME_KN.wav` などを含む。`GIBM` には `VAGp` audio header が対応せず、entry 1..20 は signed 16-bit 配列で、滑らかな曲線・delta・zero run を含む。
- 実測: ELF 側に `GIBM"V` 型テーブルがあり、entry index と asset id `0x2711`〜`0x2726`、subtype `0x2256` (`"V`)、`u32=4` を確認。テーブル 25 件の unique asset id 21 件と index の `GIBM` entry 21 件が数として一致し、unique first occurrence を entry 0..20 へ順に対応させる暫定仮説を得た。`GIBM` は vector/motion 系 asset の可能性が高いが、frame/field 構造は未確定。
- 未確定: `GIBM` の frame/field 構造、`414e4d48` magic の意味、`SDRV` / `SMLT` の本タイトル内位置、素材 ID とキャラ/ステージ/効果の対応表、audio/texture の完全抽出仕様。

## 6. R007 アーケード版（Atomiswave）

- AC 版は ATOMISWAVE（SH-4 ベース・2005-12-06 稼働・開発 Arc System Works）。**R5900 と命令体系が異なるため実行コードの直接流用は不可**。
- **Dreamcast 版は存在確認できず**（仕様書のスレッド URL は破損で到達不能）。
- MAME は `fotns` を ROM セットに持つが**動作しない**。実用的な AC 版エミュレーターは **Demul**。
- キャラ 10 名・システム（北斗七星ゲージ/死兆星/一撃必殺奥義/ブースト/オーラ）は AC/PS2 共通。PS2 版はヒストリー・サバイバル・トレーニングモードを追加。
- **未確定**: コード・アセットの共通性、移植でのフレームデータ変更、Demul の精度。

## 7. R008 既存高解像度改造

romhacking hack **#6903 v2**（2022-07-07・Felixthecat1970）: native progressive scan 有効化・インターレース無効・**内部解像度 640×448 → 640×480**（表示領域拡大）・アンチエイリアス無効・PS4 向け port。対象は redump と同一 SHA1（両 Serial）。プログレッシブ出力の実機前提。
→ **既定の内部解像度は 640×448**。高画質化は「内部座標系固定」と「可視領域変化」の分離が必須（REQ-007 の設計制約）。

## 8. R009 GGPO 適合性

GGPO（pond3r/ggpo・MIT）の 3 条件 = 完全決定論／状態の完全カプセル化とシリアライズ／無描画 1 フレーム step。RNG は seed 一致＋**状態を保存**。game state と non-game state を分離。演出系は「発生した」状態だけ保持する手法が標準。**エミュレーター統合の前例（FinalBurn Alpha）あり**。
PS2Recomp 経路の blocker は KI-20261126-02 に列挙。Phase 08 の 5 試験（R009 定義）が GGPO 実装の前提。

## 9. R010 方式比較と暫定案

| 基準 | A | B（暫定主軸） | C（フォールバック） | D（追加候補） |
|---|---|---|---|---|
| 原作挙動一致 | 高 | 高 | 中（バグ挙動が再現困難） | 最高 |
| 対戦再現可能性 | 中 | 中〜高 | 高 | 高 |
| 実装工数 | 大 | 大〜中 | 大 | 中 |
| 高画質化自由度 | 中 | 高 | 最高 | 中 |
| ロールバック適合 | 低〜中 | 中 | 高 | 低〜中 |
| 保守性 | 中 | 中 | 高 | 低 |

ゲート: G1 decode 0＋ブート／G2 対戦 1 試合完走＋PCSX2 一致／G3 決定論性 5 試験／G4 PCSX2 状態保存の一致性。**G1・G2 不合格なら C 主軸**。**D は仕様書 A/B/C に無い追加候補のため採用にユーザー承認が必要**。

## 10. 未確定事項（仕様の §15 対応）

| 項目 | 状態 |
|---|---|
| PS2Recomp の対象ゲーム対応率 | L1 decode failures 0。8 関数除外後 unhandled 0。L2 `ps2x_tests` 523/523。L3 は boot/IOP/GS/CD 検索到達。**旧 blocker の heap 確保失敗 / record manager 未生成は解消**（2026-11-28 run91 で record manager pool `0xac88e0` の successor walk が進み `vsync=11523` まで到達。`sub_001CDD40` の循環は未観測）。解消手段は移植側上限 `0x02000000` + async callback stack floor `0x01F00000`（案 B 相当）。原因の技術的根拠（ゲスト dlmalloc `malloc` `0x119CB8` / `sys_alloc` `0x119A60` が `ps2_stubs::malloc_r` / `malloc_extend_top` へ差し替えられゲスト `sbrk` / `EndOfHeap` が走らない）は残ったまま。住所正典 `docs/ai/reference/guest-heap-allocator-layout.md` §10、原因資料 `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md`。現行 blocker は R004 dynamic dispatch の未登録 handler（手順正典 `docs/ai/reference/r004-dispatch-candidate-loop.md`）。`guest-branch Return target=0x0`（KI-20261126-08）は callback / syscall stub の正常 sentinel として解決済みで blocker ではない |
| ISO 内独自圧縮形式 | `FARC` version 1 索引と nested `FARC` を確認。索引レイアウトと hk_b.bin の entry 配置規則（0x800 パディング）は確定（`docs/ai/reference/hk-idx-container-layout.md`）。圧縮の有無は未確定 |
| PS2 版と AC 版のコード／データ共通性 | 未検証（Demul 比較必要） |
| 素材抽出可能性 | **索引経由の全 749 entry の offset / size が確定し、抽出規則は再現可能**（`tools/analysis/r006/hk_idx_structure.py`）。payload 形式の内訳（GIBM・nested FARC child の field 意味）とアセット ID 対応は未確定 |
| ゲーム状態の完全保存可能性 | 原理的には可の兆し（runtime が状態を明示保持）だが未検証 |
| GGPO 導入時の改修量 | 未見積り（KI-20261126-02 の修正量に依存） |
| 高画質化 AI モデル | 未選定（Phase 07） |
| 最終描画方式（D3D11 等） | 未確定（GS 置換層の実装方式と同時確定） |

## 11. 次の実行に必要なもの

1. **R010 heap blocker は解消済み（2026-11-28）。** 移植側上限 `0x02000000` と async callback stack floor `0x01F00000` の分離（案 B 相当）が現行 runner に反映され、record manager が生成された。残課題は (a) run91 以降の heap 終端 / callback stack の実測 margin と guard（現行は検出専用。抑止 flag `PS2X_GUEST_HEAP_GUARD=1`）の方針判断、(b) ゲスト dlmalloc スタブ化そのものの是非（`KI-20261127-15`）。数値の単一算出元は `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` の検証値。住所正典: `docs/ai/reference/guest-heap-allocator-layout.md` §10。
2. **R004 dispatch candidate loop が現行の前進経路。** 手順正典 `docs/ai/reference/r004-dispatch-candidate-loop.md`。静的候補抽出（`tools/r004/r004_static_dispatch_candidates.py`）で switch 内 command pointer の未登録境界 917 件を candidates 化済み（apply 前）。2026-11-30 以降も dynamic harvest を継続中。最新 blocker と candidate 状態は `docs/ai/current-task.tsv` / `docs/ai/backlog.md` / `docs/ai/reference/r004-dispatch-candidate-loop.md` を参照。
3. 決定論性の実装棚卸しは `docs/RECOMPATIBILITY.md` §「決定論性: 実時間・乱数・スレッドの実装棚卸し」に確定・未確定を分離済み。D1〜D3 の実測（state hash による run 間比較）と状態保存機構の設計が Phase 08 前に必要。
4. R004 の 192 件 `unresolved JR/JALR` と除外候補 8 関数の境界を解析し、PS2Recomp TOML の `jump_tables` / `entry_points` / `patches` で正規化できるか確定する。
5. R003 の Ghidra/Capstone 解析で SCE 呼び出し・syscall 番号・関数境界を確定する。PS2Recomp 生成コードの `handleSyscall` 168 件はすべて code `0x0000` で出力されており、静的復元は未解決（ps2sdk 照合で sema/SIF/event flag 群は確定済み。未解決は `-0x54` のみ）。
6. R006: 索引・コンテナ層、**TEXH コンテナ（section 表・entry 表・block = header+256 CLUT+圧縮 index data）とその decoder `func_290600` / `func_290880`（4-bit 値の LZ77 系・展開後 `ceil(w*h/16)*16` byte・全 501 block で byte 精度再現済み）**、**PALH 色形式 u16 1:5:5:5（bit15=1）**、**EE 側 channel table `0x35D700`（656 B）と slot table `0x360A48`（820 B）**、request packet `0x360280` の field 仕様まで確定（`docs/ai/reference/hk-idx-container-layout.md` §9・§9A・§9B・§9C・§13・§13A）。残りは (a) PALH/TEXH の R/G/B 並び順と展開済み index 列の GS 配置（swizzle / PSM）、(b) asset ID ↔ (category, entry) 対応の証明、(c) request packet `+0x00` kind 値と 16-byte block の意味、(d) `Dbc_Manager` の socket 毎 device operation index 0..5 の API 対応（IOP 側 server 登録、rpc_number jump table、packet field 読み書き、EE 側 RPC wrapper の packet field 意味は `module.pak` と生成コードで確認済み。EE 側 FILEIO / iopheap / loadfile bind `0x80000001` / `0x80000003` / `0x80000006`、fileXio 風 rpc_number 候補、および HK_I.IDX / HK_B.BIN の CDVD search file 経路 `0x80000597` も確認済み）、(e) GIBM 21 entry の consumer 経路（静的解析は限界に到達、runtime 観測が必要）。TEXH 圧縮の byte 精度再現は `tools/analysis/r006/hk_texh_decoder.py` で解決済み。索引から payload 取得までの抽出経路は `hk_extract_bin.py` → `hk_idx_structure.py` → `hk_payload_survey.py` で全 749 entry に対して再現済みであり、R006 の抽出範囲は完了扱い。runtime asset ID lookup の供給元は残課題として known issue 側に分離する。
7. PCSX2 の導入（バージョン記録）→ R005/R009 の実測。
8. 方式 D の可否判断（PCSX2 状態保存試験）と、採用するかの承認。
9. Phase 06 以降の**実装開始指示**（現状は未受領）。
