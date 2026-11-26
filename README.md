# HokutoConvert

PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』（SLPM-66660 / 廉価版 SLPM-66941）の対戦部分を Windows ネイティブアプリとして再現し、ロールバックオンライン対戦まで実現するための調査・開発プロジェクト。

## 現在の状態（2026-11-26）

**調査フェーズ（Phase 00〜05）進行中**。実装コードは存在しない。Phase 06 以降はユーザーの明示的な実装開始指示まで進めない。

- 完了: R001（PS2Recomp 適合性）・R002（ISO 実測）・R005（PCSX2 連携設計）・R007（アーケード版比較）・R008（既存高解像度改造）・R009（GGPO 決定論性評価）
- 進行中: R003（ELF 実測・syscall 未解決）・R004（L1 完了・L2/L3 部分進行・callback stack 隔離実験で `EeScheduler` 停止は解消候補、残存 `Return target=0x0` を解析中）・R006（FARC/PALH/TEXH/VAGp sample 解析済み・修正済み scan で 2187 VAGp headers、GICH/GIVC audio 一致、GISE UI/system audio、VAGp data_size/0x200 境界規則、GIBM は ELF 上の `GIBM"V` 型テーブル、signed 16-bit 配列候補、unique asset id 21 件と index entry 21 件の暫定対応まで確認・完全抽出仕様未確定）・R010（暫定案確定・最終確定前）
- ISO: `D:\ISO Files\PS2\HOKUTONOKEN.ISO` を受領済み。redump ハッシュ一致を確認済み。
- 方式: 暫定 B（再コンパイル＋GS/音声/入力自作置換）／フォールバック C／追加候補 D（承認待ち）

## 読み順

1. `docs/PROJECT_SPEC.md` — 開発仕様書 v0.1（正典）
2. `docs/RESEARCH_RESULTS.md` — R001〜R010 の統合結果と方式選定
3. `docs/BASIC_DESIGN.md` — 基本設計書 v0.1（調査継続中・方式未確定）
4. `docs/ARCHITECTURE.md`・`docs/RECOMPATIBILITY.md`・`docs/GAME_MECHANICS.md`・`docs/GRAPHICS.md`・`docs/NETWORK.md`・`docs/TEST_STRATEGY.md`
5. `docs/ai/` — Memory Bank（タスク・判断・既知問題・常設参照）

## 入力データ

原作 ISO・PS2 BIOS・抽出素材はリポジトリに含めない。ユーザー指定のローカルパスから読み込む（`external/` は gitignore 対象）。redump 公称ハッシュなどの基準値は `docs/ai/reference/external-input-paths.md`。

## 法的注意

著作権・商標・ゲーム素材の利用許諾は技術的実現性とは別に扱う。公開・配布前に権利関係を確認する。本リポジトリに原作データ・原作実行コードの派生物（再コンパイル生成 C++）は置かない。
