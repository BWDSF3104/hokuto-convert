# RECOMPATIBILITY — PS2Recomp 適合性評価

一次情報と実測計画。詳細は `docs/ai/tasks/2026-11-26-r001-ps2recomp-survey.md`・`2026-11-26-r004-instruction-coverage.md`。

## 対象プロジェクト

| 項目 | 値 |
|---|---|
| リポジトリ | `github.com/ran-j/PS2Recomp`（GPL-3.0・C++） |
| 状態 | 活発。Release v0.1〜v0.4（pre-release・2026-04-05）。2026-11 時点で open issue 58 / open PR 174 |
| 要件 | CMake 3.20+・C++20（MSVC 中心にテスト）・SSE4/AVX |
| 使うコミット SHA | 調査環境は **`ccc1655f4fe015b1615eb1a5d63e15acf6d69561`（2026-11-24 の `main`）に固定**。再現手順と patch レコード: `docs/ai/reference/ps2recomp-scratch-environment.md`。採用決定時に上流を再評価して差し替える |

## 命令対応表（測定は 3 層）

| 層 | 内容 | 測定方法 | 現状 |
|---|---|---|---|
| L1 decode | 翻訳可否 | `ps2_recomp` 出力の Unhandled instructions / decode failures を opcode 別に集計 | 本タイトル実測: decode failures `0`。全関数処理で Unhandled instructions `8015`。7 関数除外後は Unhandled instructions `1`、warnings `192`（unresolved JR/JALR） |
| L2 意味論 | 翻訳結果の値の正しさ | `ps2x_tests` ＋追加回帰テスト（PCSX2 比較） | **既知の不一致あり**（下表） |
| L3 実行 | ブート〜対戦完走 | `ps2xRuntime` で起動し PCSX2 とフレーム比較 | 未測定 |

### L2 既知の不一致（open issue・2026-11 時点）

| 命令/領域 | 問題 | Issue |
|---|---|---|
| `PSLLH/PSRLH/PSRAH` | shift 16-31 が `sa[3:0]` 扱い（SSE は 0 / sign fill） | #434 |
| `PADDUH/PSUBUH`・`PABSW/PABSH`・`PSLLVW/PSRLVW/PSRAVW` | 誤値 | #397 |
| `PROT3W` | 誤翻訳 | #435 |
| VU0 macro `VRNEXT/VRGET/VRINIT/VRXOR` | R レジスタ意味論未実装（VRNEXT が ft を書かない） | #439 |
| VU1 interpreter | 同ペアの下位命令が上位命令の vf0 書き込みを見る | #393 |
| `BC0T/BC0TL`・`BC0FL/BC0TL` | 常に不成立／delay slot 無条件実行 | Issues 一覧 |
| `rand()` / `srand()` | 15bit（newlib は 31bit）／host `std::rand` 使用で seed 消失 | #440・#406 |
| EeScheduler | 同優先度スレッドを time-slice（EE kernel はしない） | #441 |
| MMI2（`PMADDH/PHMADH/PMSUBH/PHMSBH`） | opcode 誤写 → 2026-08 修正済み（#194）。**修正進行中なので SHA 固定が必須** | #194 |

### 本タイトル L1 実測（2026-11-26）

| 設定 | Functions | decode failures | Unhandled instructions | Warnings | 備考 |
|---|---:|---:|---:|---:|---|
| 全関数 | 5582 | 0 | 8015 | 204 | `scratch\ps2recomp_stdout.txt` |
| 7 関数除外 | 5582（recompiled 5575 / skipped 7） | 0 | 1 | 192 | `scratch\ps2recomp_stdout_skip.txt` |
| 8 関数除外・worker 1 | 5582（recompiled 5574 / skipped 8） | 0 | 0 | 192 | `scratch\ps2recomp_stdout_skip2.txt` |

- 除外対象: `sub_002C7D80`、`sub_002EF348`、`sub_002EEC88`、`sub_002EE290`、`sub_002C4BE0`、`sub_002C5A18`、`sub_002C49F0`。Unhandled の大半がここに集中し、データ混入または関数境界誤認の可能性が高い。
- 除外後の唯一の unhandled: `sub_002EF308 addr=0x2ef33c - Unhandled COP0 instruction format: 0x1C raw=0x43800000`。`sub_002EF308` を追加除外すると unhandled は 0 になった。raw は IEEE754 float `128.0` 相当で、データ混入の可能性が高い。
- 除外後の warning はすべて `unresolved JR/JALR` の control-flow fallback 昇格。jump table / indirect call 解決が次の課題。
- `output_worker_threads = 4` では combined output completion queue の内部エラーが再現し、`output_worker_threads = 1` で解消した。

## ハードウェア/ランタイムの成熟度（公式申告）

- 「runtime is currently the most underdeveloped part of the project. Expect to implement/fix syscalls and stubs per-game」
- 「performance is very bad for VU and GS」「hardware emulation is partial with many paths stubbed」
- runtime が保持する状態: 32MB RDRAM・16KB scratchpad・EE I/O・BIOS window・GS register・VU memory window・`R5900Context`（`__m128i r[32]`・PC・HI/LO・HI1/LO1・SA・COP0・COP1・VU0 マクロ状態）・関数 dispatch table
- `ps2xIOP`: R3000A IRX 実行・仮想 IOP kernel・generic HLE fallback

## 移植性の制約

- `handler@0xADDRESS` はその ELF ビルドの関数開始位置である必要。**ゲーム/リージョン/ビルド間で移植不可**。handler 名は `PS2_SYSCALL_LIST` / `PS2_STUB_LIST` に存在必須。
- 生成コードは巨大（Vanguard で 7.31M 行・ビルド 28.6 分）。`low_memory_mode` は単一出力 worker になる（`output_worker_threads` が無効化される）。
- `ps2x_tests` は repo root 外実行で失敗する（相対パス解決）。root で実行する。
- 設定した stub が関数境界外だと**警告なしで無視**される（#351 指摘）。設定の逆チェック（全 stub が適用されたか）を自前で行う。

## 本タイトル向けの未測定項目（ISO 受領後に実施）

1. ELF の decode 失敗数（opcode 別内訳） → 実施済み。decode failures `0`、Unhandled instructions は全関数 `8015` / 7 関数除外後 `1`
2. 関数数・生成行数・ビルド時間 → 関数数 `5582`、生成 `.cpp` 113,089,673 bytes。MSVC ビルド時間未測定
3. SCE 呼び出しの出現一覧（`sceGs*`/`sceGsKit*`/`sceSif*`/`sceCd*`/`sceSpu2*`/`scePad*`）→ ゲーム固有スタブ必要量
4. VU0/VU1 使用量（本作は 2D 描画中心。VU 依存の大きさが方式 B の成否を左右する）
5. ブート到達と対戦 1 試合完走（G1/G2）
