# vuInterpreter dirty ゲート設計（設計のみ・未実装）

対象: save 内訳で 3 番目に大きい `vuInterpreter`（fixed2 judge 実測 29µs/save・remainder の 27.4%・§6.135）。`codeRegions` と同型の dirty フラグ方式で実装する。`iopSubsystem` delta 化（`iop-subsystem-delta-draft.md`）の後に着手する。実装は本案の承認後・1 PR 単位。

## 現行

- `ps2_runtime.cpp` `captureRemainderState`: `m_vu0.captureState(out.vu0Interpreter)`／`m_vu1.captureState(out.vu1Interpreter)` を毎回全量キャプチャ（`remDelta` ゲートなし）。
- `PS2X_CODEREGION_DELTA` は codeRegions に対して dirty 時のみキャプチャする同型の先行例。

## 差分案（delta エントリ限定）

1. **dirty フラグ**: VU0/VU1 インタプリタの実行状態（レジスタ・マイクロコードカウンタ等）に dirty フラグを追加し、変更があったフレームのみに立てる。delta エントリでは dirty のときのみキャプチャし、変更なしの delta では live 状態を継承（`remDeltaMask` の新規 bit で記録）。
2. **ゲート**: 新 env `PS2X_VU_DELTA`（既定 OFF・cached bool）。ON のときのみ delta エントリで dirty 経路を使う。OFF は現行挙動と bit 一致。full/base は従来どおり全保持（anchor）。
3. **安全性**: dirty フラグは保存・復元しない（load 時にクリア）。restore は anchor から再構築してから delta を適用する既存モデルを維持。

## 変更範囲（ファイル単位）

| ファイル | 変更内容 |
|---|---|
| `ps2xRuntime/src/lib/ps2_runtime.cpp` | `captureRemainderState` の VU キャプチャに `PS2X_VU_DELTA` ゲート・`remDeltaMask` の新規 bit 記録 |
| `ps2xRuntime/include/ps2_runtime.h` | `remDeltaMask` の bit 定義 |
| `ps2xRuntime/include/runtime/ps2_vu1.h` | `VU1Interpreter` に dirty フラグ・`captureState` の dirty 経路 |
| `ps2xRuntime/src/lib/vu/ps2_vu1_core.cpp`（＋`ps2_vu1_upper.cpp`／`ps2_vu1_lower.cpp`） | 実行状態変更時の dirty ビット設定 |

VU0/VU1 ともに `VU1Interpreter`（`ps2_vu1.h`）を共用するため、dirty フラグは 1 箇所の実装で両方に効く。

生成物（`generated/`）は変更しない。

## precheck 一覧（実装投入前）

| # | precheck | 手段 | 合格基準 |
|---|---|---|---|
| 1 | 生成物不変 | `python docs/ai/tmp/compute_aggregate.py scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated` | `f2bc5729…` と一致 |
| 2 | 変更範囲の限定 | `git diff --stat` | 上記 3 ファイルのみ |
| 3 | dev precheck | `background_build.ps1 start` → `ninja_main_dev_noltcg.ps1 -Mode build` | exit 0 |
| 4 | env 既定 OFF | コードレビュー＋未設定時動作確認 | 現行挙動と bit 一致 |

## 検証条件

- harness 両モード PASS（`rb-harness-114`／`rb-harness-full-114`・1200 frames・mismatch −1）。
- battle 成立ゲート PASS・同レシピ judge 間 `checksum_seat_compare` mismatch=0・`PS2X_VU_DELTA` OFF/ON 両方で。
- `save-breakdown-114` 同レシピ比較で delta 平均の改善を確認（現行 delta 210.5µs・remainder 117.0µs・`vuInterpreter` 29µs/save を基準）。
- 効果見積もり: −10〜−23µs/save（`save-breakdown-design.md` の優先順位表 #3）。

## 具体化評価（2026-12-23 深夜・未実装のまま保留）

- `VU1Interpreter::captureState`（`ps2_vu1_core.cpp` L104）は単一の `StateSnapshot` 構造体コピー（`out.state = m_state` 等・数十フィールド）。29µs/save は構造体コピー自体ではなく、キャプチャ前後のプロファイリング境界・`out = StateSnapshot{}` のゼロ化を含む区間計測の可能性が高い。
- VU はバトル中ほぼ毎フレーム実行されるため、`run()`／`resume()`／`execute()` 入口で dirty を立てる方式では dirty が常時 true になり、スキップ発火率がほぼ 0 になると評価する。iop delta（kernel/rpc 等はフレーム内変更が稀）と異なり、効果が見込めない。
- 保留判定: iop delta と stage 2 次点候補の実測が終わるまで着手しない。着手する場合はまず `StateSnapshot` の実サイズと capture 内訳を計測し、29µs の支配項がコピー本体であることを確認すること。
