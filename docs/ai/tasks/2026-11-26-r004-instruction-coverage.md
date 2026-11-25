# R004 命令対応率の測定

**Status**: 進行中
**Date**: 2026-11-26
**Next Action**: PS2Recomp を vendor/build し、本 ELF 用の TOML を作って ps2_recomp の decode 失敗を opcode 別に集計する

## 意図 / 背景

PS2Recomp が本タイトルの ELF をどの程度翻訳できるかを、デコード可能率だけでなく**意味論の正確さ**と**実行到達**まで含めて測定する。「再コンパイルできること」と「ゲームが正常動作すること」を分離して判定する。

## 調査結果 / 変更内容

### 測定は 3 層に分ける（判定基準の確定）

| 層 | 測定内容 | 測定方法 | 合格基準（暫定） |
|---|---|---|---|
| L1 翻訳 | decode 失敗・Unhandled instructions | `ps2_recomp` を ELF に対して実行し出力を計数・opcode 別に集計 | decode 失敗 0（他タイトル実証で達成例あり） |
| L2 意味論 | 翻訳結果の値が PS2 と一致するか | 命令単位の回帰テスト（PS2Recomp 同梱 `ps2x_tests` ＋ 追加テスト）で不一致を列挙 | 不一致 0。既知の不一致（下表）は修正済みであること |
| L3 実行 | ブートして対戦画面に到達するか | `ps2xRuntime` で起動し PCSX2 とフレーム比較 | 対戦 1 試合を完走 |

**「命令対応表」は L1 だけでなく L2 の不一致を含む表として作成する**（decode できるが誤値の命令が実測で確認されているため）。

### 確定（PS2Recomp 側の既知の L2 不一致・2026-11 時点の open issue）

- `PSLLH/PSRLH/PSRAH` shift 16-31（#434）／`PADDUH/PSUBUH`・`PABSW/PABSH`・`PSLLVW/PSRLVW/PSRAVW`（#397）／`PROT3W`（#435）
- VU0 macro-mode `VRNEXT/VRGET/VRINIT/VRXOR`（#439）／VU1 interpreter の vf0 タイミング（#393）
- `BC0T/BC0TL` 常に不成立・`BC0FL/BC0TL` delay slot 無条件実行
- 過去修正例: MMI2 の `PMADDH/PHMADH/PMSUBH/PHMSBH` opcode 誤写（#194・2026-08 に修正）→ **修正が進行中であり、使うコミット時点の網羅性は固定できない**

### 参考実測値（他タイトル・issue #351）

- 4.89MB retail ELF・18,876 関数・**decode 失敗 0**・生成 7.31M 行（生成 51 秒）・MSVC unity ビルド 28.6 分・guest 実行到達
- 教訓: L1 は達成例あり。L3 は stub 134 設定（適用 133）＋ runtime の GS/VU 未完成が壁。生成コードの巨大さ（7.31M 行）はビルド時間・メモリ負荷として本プロジェクトにも乗る（`low_memory_mode` は単一出力 worker になる制約あり）

### 暫定実測（Capstone・2026-11-26）

- 対象: `/SLPM_666.60` の executable PT_LOAD。offset `128`、vaddr `0x00100000`、filesz `2,081,664`、語数 `520,416`。
- Capstone MIPS32 little-endian での語単位試行: decoded `436,060`、invalid `84,356`。invalid にはデータ領域・R5900 独自命令・Capstone 未対応命令が混在するため、この値を PS2Recomp の decode 失敗率と同一視しない。
- 上位 mnemonic: `nop` 61,671、`addiu` 55,611、`jal` 35,433、`lui` 29,261、`lw` 25,146、`sw` 22,226、`mtc1` 18,477、`lwc1` 14,379、`swc1` 12,565、`b` 11,325。
- 主要 primary opcode: `0x00` 148,260、`0x09` 55,611、`0x11` 46,731（COP1）、`0x03` 35,433（jal）、`0x0f` 29,866、`0x23` 25,146（lw）、`0x2b` 22,226（sw）、`0x1e` 10,447、`0x1f` 10,422、`0x37` 9,023、`0x3f` 7,641。
- COP1 系は `mtc1` 18,477、`lwc1` 14,379、`swc1` 12,565、`cvt.s.w` 4,310、`add.s` 3,902、`sub.s` 2,616、`mul.s` 2,125、`div.s` 1,619 など多く、FPU 依存が高い。
- `syscall` 348、`swc2` 508、`lwc2` 474 が観測され、VU0/COP2 関連または独自 COP2 使用の可能性を示す。
- `0x1e` / `0x1f` の大量出現は R5900 独自命令（MMI/VU0 macro 系）の可能性が高いが、Capstone の mnemonic だけでは確定できない。PS2Recomp の decode 結果で確定する。

### 本タイトル特有の不確実性（未実測）

- ArcSys 2D 格闘はスプライト大量描画・alpha 合成・演出多用 → GS 命令依存が高く、GS 性能が「very bad」とされる現状の runtime では L3 が最難関と予測（**未実測**）
- VU0/VU1 の使用量（キャラ描画・エフェクト）未知 → R003 の命令集計で確定

## Verification

- `docs\ai\tmp\elf_disasm.py` で Capstone による暫定命令集計を実施し、`scratch\elf_disasm_report.txt` に保存。
- 未実施: PS2Recomp 実ビルド、本 ELF 用 TOML 生成、`ps2_recomp` の decode 失敗計数、`ps2x_tests` 実行。実施時は次を実行して表化する:
  1. `cmake -S . -B build` ＋ `ps2_recomp <exported>.toml` の stdout/stderr を `research/ps2recomp/` へ保存
  2. Unhandled instructions を opcode 別に集計 → `docs/RECOMPATIBILITY.md` の命令対応表へ反映
  3. `ps2x_tests` を実行し失敗命令を列挙（テストは repo root 外実行で失敗する報告あり #351 指摘。root で実行する）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（実測完了まで保留）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
