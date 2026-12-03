# R001 PS2Recomp の機能・制約調査

**Status**: 完了
**Date**: 2026-11-26
**Next Action**: ISO 入手後に ELF 対象の命令対応率を実測（R004 連携）

## 意図 / 背景

ネイティブ化の第一候補である PS2Recomp（ran-j/PS2Recomp）の機能・制約・成熟度を、本プロジェクトの目的（対戦部分の再現・高画質化・ロールバック対戦）に照らして評価する。再コンパイル可否・ゲーム正常動作・GGPO 対応は別々に判定する。

## 調査結果 / 変更内容

### 確定（一次情報: GitHub README / Wiki / Issues / Releases）

| 項目 | 内容 |
|---|---|
| 実体 | `ran-j/PS2Recomp`。PlayStation 2 Static Recompiler & Runtime。GPL-3.0・C++・約3.8k stars。Release v0.1〜v0.4（v0.4 は pre-release・2026-04-05）。2026-11 時点で open issue 58 / open PR 174 と開発は活発 |
| 構成 | `ps2xAnalyzer`（ELF 走査→TOML: stubs/skip/instruction patches）、`ps2xRecomp`（TOML+ELF→R5900 デコード→C++ 生成）、`ps2xRuntime`（guest memory・関数登録・syscall dispatch・HW stub）、`ps2xIOP`（R3000A IRX 実行・仮想 IOP kernel・HLE fallback） |
| 命令対応 | MIPS R5900、PS2 固有 MMI、VU0 マクロモード。VU1 は interpreter あり（バグ報告あり）。生成は 1命令=1 C++ 文（`addiu $r4,$r4,0x20` → `ctx->r4 = ADD32(ctx->r4, 0X20);`） |
| ビルド要件 | CMake 3.20+、C++20（MSVC 中心にテスト）、一部 vector path に SSE4/AVX。Windows 第一優先（Android/Vita 用ディレクトリは併存） |
| 推奨手順 | 製品版/stripped ELF は Ghidra + `ps2xRecomp/tools/ghidra/ExportPS2Functions.java` → TOML/CSV → `ps2_recomp config.toml`。`ps2xAnalyzer` は quick triage 用 |
| Runtime が持つ状態 | 32MB RDRAM・16KB scratchpad・EE I/O・BIOS window・GS register・VU memory window、`R5900Context`（`__m128i r[32]`・PC・HI/LO・HI1/LO1・SA・COP0・COP1・VU0 マクロ状態）、関数 dispatch table |
| 自己申告の未完成領域 | Wiki: 「runtime is currently the most underdeveloped part of the project. Expect to implement/fix syscalls and stubs per-game」。README/カタログ: 「performance is very bad for VU and GS」「hardware emulation is partial with many paths stubbed」 |
| 移植性の制約 | `handler@0xADDRESS` はその ELF ビルドの関数開始位置である必要があり、ゲーム・リージョン・ビルドをまたいで移植不可。handler 名は `PS2_SYSCALL_LIST` / `PS2_STUB_LIST` に存在必須 |

### 実証データ（他タイトルでの bring-up 報告・issue #351・2026-10-17）

MoH Vanguard（SLUS-21597・4.89MB retail ELF・ELF シンボル 0）で、18,876 関数を再コンパイル、**undecoded instructions 0**、生成 18,878 .cpp / 7.31M 行（生成 約51秒）、MSVC unity ビルド 0 errors（28.6分）、`ps2EntryRunner` が ELF をロードして guest 実行に到達（call/return 均衡の trace）。
→ **命令デコードと C++ 化自体は実用的。ボトルネックは runtime とハードウェア代替**（この案件でも stub 134 設定・適用 133）。

### ロールバック（決定論性）に直結する未解決 issue（2026-10〜11 時点）

| Issue | 内容 | 本プロジェクトへの影響 |
|---|---|---|
| #440 | `rand()` stub が newlib の 31bit ではなく 15bit を返す → パーティクルが1点に潰れる | 乱数状態が原作と一致しない＝ロールバックで desync |
| #406 | `rand`/`srand` stub が host `std::rand` を使用 → guest seed 消失・RAND_MAX 変化 | 乱数状態を save/load に含めても再現不能 |
| #441 | `EeScheduler` が同優先度スレッドを time-slice する（EE kernel はしない）→ ICO がハング | EE のマルチタスク/タイマー順序が原作と異なる |
| #439 | VU0 macro-mode `VRNEXT/VRGET/VRINIT/VRXOR` の R レジスタ意味論未実装 | 演出・パーティクルの再現性 |
| #434 | `PSLLH/PSRLH/PSRAH` の shift 16-31 が `sa[3:0]` 扱い（SSE は 0 / sign fill） | ホスト SIMD セマンティクス混入＝非決定要因 |
| #397 | `PADDUH/PSUBUH`、`PABSW/PABSH`、`PSLLVW/PSRLVW/PSRAVW` が誤値 | MMI 命令の正確性 |
| #435 | `PROT3W` 翻訳誤り | 同上 |
| #393 | VU1 interpreter: 同ペアの下位命令が上位命令の vf0 書き込みを見てしまう | VU1 のパイプライン意味論 |
| （一覧） | `BC0T/BC0TL` が常に不成立、`BC0FL/BC0TL` が delay slot を無条件実行 | 分岐誤り＝ゲーム進行のズレ |

### 判定（3層を分離）

1. **再コンパイルできるか**: 他タイトル実証では可能（decode 0 失敗・ビルド 0 error）。本タイトルは R004 で実測するまで未確定。
2. **ゲームが正常動作するか**: 未確定。GS/VU 性能と syscall/stub のゲーム固有実装が必須。ArcSys 2D 格闘は GS 描画（スプライト大量描画・alpha）と VU 依存が高く、stub 必要量は中〜大と推測（未実測）。
3. **GGPO 対応できるか**: 現状の runtime では不可。乱数・SIMD シフト・VU・スケジューラの意味論差が決定論性を壊す。修正前提。状態保存の原理的余地はある（runtime が guest memory と CPU context を明示的に保持する設計）。

## Verification

- 一次情報への到達: `github.com/ran-j/PS2Recomp` README・Wiki `Ps2xRuntime`・Issues 一覧（#351/#393/#397/#406/#434/#435/#439/#440/#441）・Releases（v0.4）を web 取得して引用。
- 未確認点: 本タイトル ELF に対する decode 率・stub 必要量・実行速度・描画再現性（R004/R002 待ち）。PS2Recomp の VU1/GS 実装量の実コード読解は未実施。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（task_manager end 済み）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
