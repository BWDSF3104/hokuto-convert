# Rule: リモートビルド投入前にローカルで挙動検証する

**Status**: 有効（恒久ルール・ユーザー指示 2026-12-08「修正前コードでビルドしてしまうミスを二度としない対策をして」）

## 事故記録（2026-12-08・par4_diag_build）

- 診断計装 `captureAllThreadStacks`（StackWalk64/dbghelp 版）が stall dump をハングさせた（`all_thread_stacks.txt` 0 bytes・watchdog hard exit 93）。
- ローカル**コンパイルゲート（構文）は合格**していたが、**挙動検証（dump を発火させるローカル run）の前にリモートビルド（.114 par4_diag_build）を投入**した。.114 は投入時点（11:31）のバグ入りソースを同期し、バグ入りコードで完了（12:11:49）。
- ハングはその後ローカル観測 run（observe_baseline_1・12:10）で発覚。context-only 版に修正し observe_baseline_2（dump 完走）で検証してから par4b_diag_build を再投入。
- 無駄: .114 LTCG フルビルド 1 回（~36 分）＋再投入。

## ルール

1. **ランタイム／診断コードの変更は、コンパイル（構文ゲート）だけの検証でリモートビルドを投入しない。** 投入前に、**変更したコード経路を実行するローカル挙動テスト run**（dump コードなら dump を発火させる run、入力コードなら入力シナリオ run 等）を実行し、合格（ハング／クラッシュ無し・期待出力）を確認してから投入する。
2. **リモートビルド投入後にソースを変更した場合、そのビルドは stale。** 修正＋ローカル挙動検証完成后に再投入する（stale ビルドの成果物を使わない・runner 投入しない）。
3. ローカル検証（run slug・結果）をリモートビルド投入と併せて記録する（タスクファイル／報告）。

## 適用状況（current・2026-12-08）

- **par4b_diag_build**: 修正版（context-only）を observe_baseline_2（dump 完走）でローカル検証**してから**投入。本ルール遵守。
- par4_diag_build: 本ルール確立前の投入・バグ入りで完了 → 無効化・par4b に置き換え済み。

## 関連

- `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`（ビルド監視・待機しない）
- `docs/ai/tasks/2026-12-05-main-wall-sema-pump-scheduler-diag.md`（診断計装・par4b の記録）