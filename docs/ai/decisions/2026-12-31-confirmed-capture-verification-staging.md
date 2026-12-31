# confirmed-capture 修正の負例テストと検証段取り（2026-12-31）

**Date**: 2026-12-31

## 仮説と変えた条件

- 仮説: capture を確定ステップのみにすれば seat2-reference の色数乖離が消える。
- 変えた条件: capture 発火条件のみ（`ps2_runtime.cpp` の capture block に `buttons2 != 0xFFFF` 条件を追加、nested commit `51f5751`）。gate 基準・capture フレーム・シナリオ・入力は不変。

## 負例テスト（用意済み）

- 所在: `tools/run/tests/test_visual_gate_check.ps1`（最終実行 ALL PASS）。
- 黒化 final frame → FAIL、参照欠落（no reference dir）→ FAIL、壊れた参照（dark-gray / divergent）→ FAIL、capture hash 改竄 → FAIL、menu capture 欠落 → FAIL、zero captures → FAIL、loop_end_frames 欠落 → FAIL、rollback log 欠落 → FAIL。
- confirmed-capture 修正は capture 側の変更のみで gate 側は不変のため、これらの負例は従来どおり FAIL になる。

## 検証段取り（自律消化）

1. `release-ltcg-confirmed-capture-114` ビルド完了を確認（`check_run_exe`・hash 記録）。
2. 参照取り直し（最新 exe・同一シナリオ）→ `evidence/vs2p_latest_ref/`。
3. 再判定 run（同一 exe・同一シナリオ）→ `evidence/vs2p_latest_114/`、gate を新参照で判定。
4. 両 seat の capture をメインセッションで直接読み、サムネイル一覧を用意する。
5. PASS ならタグ付き commit + 画像提示。FAIL なら新しいデータで機構分析に戻る（同じ条件の盲目的な再 run をしない）。
