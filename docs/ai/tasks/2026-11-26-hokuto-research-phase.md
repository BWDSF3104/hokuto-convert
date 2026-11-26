# 調査フェーズ R001〜R010 実施と実装方式選定

**Status**: 進行中
**Date**: 2026-11-26
**Next Action**: R010 heap 失敗は直接原因確定（ゲスト dlmalloc malloc/sys_alloc のホストスタブ化。KI-20261127-15 / decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md）。修正案 A/B/C はユーザー判断待ちで実行しない。KI-20261126-08 は Return target=0x0 の正常 sentinel として解決済みで blocker ではない。現行の能動工程は R006: EE 側 RPC 要求発行から IOP 側処理・hk_i.idx / FARC 実データ取得・payload 解釈までの経路解析（GIBM 構造、PALH/TEXH 仕様）。R004 jump table / dynamic entry と R003 -0x54 は docs/static で継続。実装は明示的な開始指示まで行わない

## 意図 / 背景

開発仕様書 v0.1 の §12「最初の調査タスク R001〜R010」を実行可能なタスクへ分解し、調査完了後に本実装の方式を確定するフェーズ。本フェーズは Phase 00〜05 に対応し、**Phase 06 以降の本実装はユーザーの明示的な実装開始指示まで進めない**。

## 調査結果 / 変更内容

### タスク分解と実施状態

| ID | タスクファイル | 状態 | ISO 依存 |
|---|---|---|---|
| R001 | `2026-11-26-r001-ps2recomp-survey.md` | 完了 | 一部（実測は R004） |
| R002 | `2026-11-26-r002-iso-analysis.md` | 完了（ISO 実測） | 必須 |
| R003 | `2026-11-26-r003-elf-analysis.md` | 進行中（ELF 実測・syscall 未解決） | 必須 |
| R004 | `2026-11-26-r004-instruction-coverage.md` | 進行中（L1 完了・L2/L3 未実施） | 必須 |
| R005 | `2026-11-26-r005-pcsx2-debug-bridge.md` | 完了（設計） | 実測は必須 |
| R006 | `2026-11-26-r006-asset-formats.md` | 進行中（FARC/PALH/TEXH/VAGp sample 解析済み） | 必須 |
| R007 | `2026-11-26-r007-atomiswave-comparison.md` | 完了（文献） | 不要 |
| R008 | `2026-11-26-r008-hd-patch-analysis.md` | 完了（公開情報） | 不要 |
| R009 | `2026-11-26-r009-ggpo-determinism.md` | 完了（要件・リスク） | 試験は必須 |
| R010 | `2026-11-26-r010-architecture-decision.md` | 進行中（暫定案確定） | 最終確定に必須 |

### フェーズ横断の主要結論（詳細は `docs/RESEARCH_RESULTS.md`）

1. 対象ゲームは実在し、通常版 SLPM-66660・廉価版 SLPM-66941 は **redump 上で同一ディスクハッシュ**（SHA-1 `a0392092a456a9c1a6373ae174138c48dcb471ca`・EXE date 2007-01-22・Version 1.00）。ユーザー ISO のハッシュ照合で差分判定の大半が決まる。
2. PS2Recomp は実在・活発・GPL-3.0。命令翻訳（R5900/MMI/VU0）は他タイトルで decode 失敗 0 の実績があるが、**runtime と GS/VU が未完成**で、決定論性を壊す既知バグ（乱数 stub・SIMD シフト・VU 意味論・EE スケジューラ）が open 状態。
3. GGPO は MIT で利用可・要件は明確（決定論・状態の完全シリアライズ・無描画 1 フレーム step）。**エミュレーターへの統合前例（FinalBurn Alpha）あり**。
4. 暫定方式は **B（再コンパイル＋GS/音声/入力自作置換）**、フォールバック C、追加候補 D（PCSX2 上ロールバック）。分岐は G1〜G4 の客観ゲートで判定する。
5. 本タイトルは内部解像度 **640×448 既定**（640×480 化改造が存在）。高画質化設計は「内部座標系固定」と「可視領域変化」を分離する必要がある。

### ブロッキング事項（ユーザーアクションが必要）

- ISO パスは受領済み。`D:\ISO Files\PS2\HOKUTONOKEN.ISO` の SHA-1/MD5/CRC-32/sectors/size が redump と一致。
- PCSX2 の導入有無・バージョン未確認。
- 方式 D（PCSX2 上ロールバック）は仕様書 A/B/C に無い追加候補。**採用にはユーザー承認が必要**。

## Verification

- 各 R タスクファイルの Verification セクションに根拠（取得した一次情報 URL・未実施項目）を記録済み。
- ISO 実測系: R002 完了、R003 一部完了、R004 L1 完了、R006 FARC/PALH/TEXH/VAGp sample 解析完了。
- 未完了: R003 SCE call/syscall 番号、R004 L2/L3 と unresolved JR/JALR 解決、R006 完全抽出仕様、PCSX2 実環境（R005/R009）、パッチファイル実測（R008）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（方式確定まで保留）
- [x] `known-issues/KI-20261126-01/02/03` を作成
- [x] `decisions/2026-11-26-research-phase-iso-gated.md`・`decisions/2026-11-26-provisional-architecture-b-with-gates.md` を作成
