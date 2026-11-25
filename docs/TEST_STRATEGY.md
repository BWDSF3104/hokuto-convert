# TEST STRATEGY — 検証戦略

原則: **ビルド成功だけで完了扱いしない。テストを省略したり失敗を隠したりしない。** 各 Phase は客観的な完了条件とテスト結果を要求する。

## Phase 別の検証コマンド（本プロジェクト）

| Phase | 検証 | 完了条件 |
|---|---|---|
| 01 ISO 解析 | `python tools/iso-analyzer/analyze.py <iso>` | ハッシュが redump 公称値と一致、または差分が説明可能 |
| 02 PS2Recomp | `cmake -S vendor/PS2Recomp -B build` → `ps2_recomp <toml>` → `ctest` | decode 失敗 0（G1 前半）・ビルド 0 error・`ps2x_tests` 失敗一覧 |
| 03 動作比較 | `python tools/differential-tester/compare.py` | PCSX2 と再コンパイル版のフレーム比較で一致（G1 後半・G2） |
| 04 アセット | `python tools/asset-extractor/extract.py <iso>` | 抽出素材の一覧化と形式判定。原作素材は無変換 |
| 06 対戦実装 | `cmake --build build` ＋ `ctest`（GoogleTest） | 対戦 1 試合完走・入力再現テスト |
| 07 高画質 | `python tools/upscale/verify.py` | 対応表整合・形状変化検出・失敗素材の原作復帰 |
| 08 決定論 | `ctest -R determinism` | **5 試験全合格（G3）** |
| 09 ロールバック | `ctest -R rollback` ＋ローカル 2 プロセス試験 | desync 0 |
| 10 オンライン | 2 PC 実測 | 指定 RTT 範囲で desync 0・入力遅延許容内 |
| 11 回帰 | `ctest`（unit/determinism/rollback/gameplay/regression 全 suite） | 全 suite 合格 |

## 決定論性 5 試験（Phase 08 ゲート・G3）

| ID | 試験 | 合格条件 |
|---|---|---|
| D1 | 同一初期状態＋同一入力列で 600 フレーム進行（同一プロセス内 3 回） | 最終状態ハッシュ一致 |
| D2 | 同一条件で**別プロセス**・**別マシン**で各 3 回 | 状態ハッシュ一致（マシン間決定論性） |
| D3 | 途中状態を保存→復元→同一入力で再実行 | 保存時点以降の状態ハッシュ一致 |
| D4 | 保存→復元を 100 回繰り返す | 漂移 0（RNG・タイマ・カウンタ漏れの検出） |
| D5 | 描画・音声無効の headless で 1 フレーム step | 正常 step・状態が描画実行時と一致（二重実行防止） |

**いずれか未合格のままオンライン対戦の本実装へ進まない。**

## ロールバック試験（Phase 09）

- R1: ローカル 2 プロセス・RTT 0 ms・予測誤り 0 → desync 0
- R2: 意図的な入力遅延（+100/+200 ms）と予測誤り発生下で rollback 発生 → 最終状態一致
- R3: rollback 中に演出（パーティクル・SE）が誤予測で再生された場合、presentation 層のみでキャンセルされ simulation 状態に影響しない
- R4: 予測上限到達時に GGPO が停止を報告し、ゲームが guessed 入力で進行しない

## 差分テスト（原作との比較）

- 基準: PCSX2（Debugger 経由でキャラ状態をフレーム単位採取）
- 比較: 同一入力列（リプレイファイル）を PCSX2 と移植版へ与え、状態系列（座標・体力・星・ゲージ）を比較
- 一致率と最初の divergence フレームを報告。**不一致は「原作のバグ挙動」の可能性もあるため、自動で失敗扱いせず分類する**

## 状態ハッシュ

- 対象: guest RAM 全域・CPU context・RNG 状態・演出イベントカウンタ
- 保存漏れ検出: 保存→復元→1 フレーム進行でハッシュが保存時点の期待値と異なる箇所を差分表示

## 記録

成功時は `docs/ai/tasks/` の該当タスクファイル Verification セクションにコマンド・結果・経過時間を記録する。失敗は `known-issues/` へ（タスクを止める blocker は本ルール対象外）。
