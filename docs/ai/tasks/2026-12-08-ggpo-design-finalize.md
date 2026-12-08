# GGPO 設計最終化（残項目・計測は run 空きに計画）

**Status**: 進行中
**Date**: 2026-12-08
**Next Action**: 計測項目は run 空きに計画: FPU/VU 丸め単独 harness・入力 PCSX2 計測（manual セッション要）・frame-delay 調整（実装後）。設計最終化は記録済み

## 意図 / 背景

ユーザー指示（2026-12-08）: 優先順位変更 — GGPO 設計の最終化を優先し、jump-in 調査のランナー待ち時間に進行する。jump-in 調査は継続・run は直列化（local runner 同時 1 本）。計測を要しない部分（文書化・方針決定）は待ち時間に進め、計測を要する部分は run の空きに合わせて計画。設計正典: `docs/ai/reference/ggpo-rollback-design.md`。実装は禁止（G3 決定論通過＋ユーザーの明示指示待ち）。v1.1 per-vblank フックは不実施。

## 調査結果 / 変更内容

**設計書最終化（2026-12-08・9 箇所編集）**:
- **§12.1 要確定 3 最終化**: ① GS コマンド進行 = guest 可視コマンドインターフェース状態（FIFO position/status）＋DMA queue/VIF 保存・GS worker thread 内部進行 = presentation 非保存（GS thread RDRAM 非参照・§6.4・復元時は worker をインターフェース状態から再開）② guest dlmalloc host stub = host 側状態保存／復元しない・guest 可視 heap 状態（RAM 制御 block＋RAM 内容）保存／復元・save 後 host 割当はリーク（bounded・許容）③ VU0 マイクロプログラムメモリ = boot 読込定数・save point 一回保存・VU0 マクロ／レジスタ = per-frame cop2 コンテキスト。検証手段 = desync 検出＋実測（§10）。
- **§12.4 frame delay**: 初期値 1 確定（既存根拠維持）＋調整実測プロトコル追加（rollback 実装後に 0/1/2 ごとに rollback 幅・断裂可視性・反応性を計測して選択・実装前計測不可）。
- **§12.6 原作入力 gameplay 挙動**: 実測プロトコル最終化（計測項目 4 件・PCSX2 manual セッション要る旨・静的予備特定 = Sio2Man syscall handler のバッファ構造）・gameplay 値は実測待ちのまま（枠組み §7.1/§7.2 確定）。
- **§6.3 ＋ status 浮動小数丸め**: 実測プロトコル最終化（単独テスト harness・runner 競合なし・IEEE754 単精度参照命令セット比較＋コンパイラ FP フラグ確認・不一致時固定小数点化／FPU 再現）→ 計測待ち。
- **浮動小数丸め 静的チェック（2026-12-08・run 不要）**: runner build の CMakeLists に /fp・fast-math・/fp:contract・FMA 関連フラグなし（PS2Recomp 全 CMakeLists grep の hit は third_party pcsx2gs_ref の /fp:contract のみ）→ MSVC 既定 /fp:precise（fast-math なし・contraction なし）→ **compiler 由来の IEEE754 乖離は静的に除外**。残る論点: PS2 FPU/VU の丸め semantics vs IEEE754 単精度（参照計測要: PCSX2/実機または仕様）＋動的管理 harness（単独・runner 競合なし）。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
