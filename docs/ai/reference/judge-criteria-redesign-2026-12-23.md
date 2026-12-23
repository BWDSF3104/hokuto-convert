# judge 判断基準の新方針への設計（2026-12-23・設計のみ・未着手）

主戦略の切り替え（`decisions/2026-12-23-strategy-pivot-localized-state.md`）に
合わせ、judge の判断基準を生成器レベル pilot（ctx は境界・実行中は正本のローカル化）に
適した内容へ設計し直す。旧基準（battle 成立・決定論 mismatch=0・step p50 比較中心）の
まま pilot を判定しない。**本ファイルは設計であり、実装着手は判断点として報告する。**

## 1. 判定項目

### 1.1 exclusive share ゲート（先行ゲート）

- 対象関数の合計 exclusive time が **400µs 未満**なら pilot 停止（400µs 削減は
  理論上不可能）。
- 削減可能割合 50% の仮定では合計 **800〜1,000µs** が必要。
- 評価式: `Net Benefit = exclusive time × 削減可能割合 − materialize コスト − call コスト`。
  Net Benefit が正でない構成は不合格。
- 測定: `tools/analysis/gate_judgment.py`（harness perfc の `pc_excl_top` →
  静的列補完 → 適格判定＋ゲート）。適格条件: `dispatch_safe`・blocks ≥ 100・
  direct call edge ≥ 50・spill 比率 < 10%。
- 2026-12-23 の実測（Frames 1200 perfc）: 適格上位 2 件合計 97.1µs → **STOP**
  （task §6.184）。本基準は次回以降の pilot 候補選定にも適用する。

### 1.2 境界状態一致（materialize 境界）

materialize 境界（return／dispatch／stop／interrupt／direct call／外部 call）で
ctx 状態が正しく戻ることを、境界意味論分類 A/B/C ごとに検証する
（`boundary-semantics-classification.md`）:

| 分類 | 境界 | 検証方法 |
|---|---|---|
| A: materialize 不要 | `isStopRequested`（atomic 読み取りのみ）、`eeCheckpointDue`（scheduler のみ）、`pc_local` 比較、perf サンプリング | 境界で ctx への書き込みが発生しないこと（生成コードの目視＋差分検査）。状態一致は構造的に保証 |
| B: 実行時分岐で materialize | `eeCheckpointDue` の戻り値、`Load*`／`Store*` の例外パス（pc のみ） | 境界コードパスを踏んだ場合のみ materialize されること（生成コードの目視＋harness の決定論ゲート） |
| C: 常に materialize | `handleSyscall`／`handleBreak`／`handleTrap`／`SignalException`／`clearLLBit`／`vu0StartMicroProgram`／`dispatchGuestBranch` | 境界前後で `ctx->r[]` と `ctx->pc` が一致すること（生成コードの目視＋harness delta/full の決定論ゲート＋2-seat verify の mismatch=0） |

HI/LO と FPU は常駐化の対象外（ctx のまま）。外部 `runtime->*` 呼び出しの前後では
必ず spill／reload する（`runtime_call_gap_check.py` の結果を根拠に、生成器側でも
全外部 call で spill する）。

### 1.3 性能

- step p50 で **400〜500µs 以上削減**（または **10% 以上**）。
- p95 悪化なし。
- depth 4／8 の burst でも同方向（改善）。
- 再測で再現すること。
- **中止条件**: 100µs 未満の改善、p95／burst 悪化、spill 相殺（shadow の利得が
  spill/reload で相殺される）。

### 1.4 測定契約

- 理論モデル（§6.81）と harness 実測の計測範囲を統一する（`measurement-contract-addendum.md`）。
  harness burst は `load + depth × (step + save)` を計測する。
- full save を含む burst と含まない burst を分離する（`rbSave`: delta モードでは
  32 の倍数フレームのみ full save、full モードは全フレーム full save）。
- A／B を同条件で交互測定し、p50 差のばらつきも評価する。
- B 構成は 2 関数を個別に測定してから合成する（1 件ずつ投入・判定し、両方の効果を
  確認してから C 構成へ進む）。

### 1.5 等価性・決定論・battle 成立（維持条件）

- `generated_equiv_gate.py` のハードゲート（関数集合・stub 集合・re-entry case・
  noinline 数）＋ count drift の明示理由で差分を記録する。
- harness delta/full PASS・2-seat verify mismatch=0・battle 成立は維持条件。
- **これら単独では合格にしない**。1.1〜1.4 の判定を併せて満たすことが合格条件。

### 1.6 変更種類別の重さ

| 種類 | 確認の重さ |
|---|---|
| 計測・診断系（probe・既定 OFF） | 軽い確認（パース確認・dev precheck・judge・決定論ゲート） |
| 生成物切替・既定化・pilot 判定 | 本 judge（1.1〜1.5 の全項目） |

## 2. 既存 judge 手順との差分

| 項目 | 旧基準 | 新基準 |
|---|---|---|
| 先行ゲート | なし（battle 成立から判定） | exclusive share ゲート（400µs 未満は pilot 停止） |
| 境界状態 | 暗黙に決定論ゲートで担保 | A/B/C 分類ごとの明示検証（1.2） |
| 性能判定 | step p50 比較中心 | p50＋p95＋depth 4/8 burst＋再測再現（1.3） |
| 測定範囲 | harness burst を step と混同 | load 含む burst とモデルの置き換えを明示（1.4） |
| save 分離 | 加重平均で単価化 | full save 含む／含まない burst の分離（1.4） |
| 合格の根拠 | battle 成立・mismatch=0・p50 改善 | 1.1〜1.4 を併せて満たすこと。等価性・決定論・battle は維持条件のみ |
| 測定分離 | 1 件ずつ投入（後段変換と同じ） | B 構成は 2 関数個別測定してから合成 |

## 3. 着手条件

- exclusive share ゲートが PASS すること（2026-12-23 時点では STOP）。
- 段 0 の作業分解（`generator-pilot-stage0-workplan.md`）が完了していること。
- **実装着手は判断点として報告する**（本設計文書の作成をもって実装に入らない）。
