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
- **修正（2026-12-23・2 回目のレビュー反映）**: Net Benefit は
  `exclusive × 削減可能割合 − materialize 回数 × materialize 単価 − call 回数 × call 単価 − spill コスト`
  まで含める。ゲート名称は単関数／複数関数／cluster で分ける
  （単関数ゲート・複数関数ゲート・cluster ゲート）。
- 測定: `tools/analysis/gate_judgment.py`（harness perfc の `pc_excl_top` →
  静的列補完 → 適格判定＋ゲート）。適格条件: `dispatch_safe`・blocks ≥ 100・
  direct call edge ≥ 50・spill 比率 < 10%。
- 2026-12-23 の実測（Frames 1200 perfc）: 適格上位 2 件合計 97.1µs → **STOP**
  （task §6.184）。単関数 pilot は STOP を維持する。
- **修正（2026-12-23・レビュー反映）**: 400µs 未満の即停止は単独では強すぎる。
  exclusive は候補選定用であり、動的コスト（materialize 頻度・spill・コードサイズ・
  命令キャッシュ）と関数境界削減見込みを確認してから適用する。
  100µs 未満の中止判断は対象範囲を十分実装した後に、信頼区間上限で判断する。

### 1.2 境界状態一致（materialize 境界）

materialize 境界（return／dispatch／stop／interrupt／direct call／外部 call）で
ctx 状態が正しく戻ることを、境界意味論分類 A/B/C ごとに検証する
（`boundary-semantics-classification.md`）。A/B/C だけでは不足するため、
**例外・debug・state hash・host callback・save/load・HI/LO・FPU を観測者・変更者
として網羅し、正本状態の不変条件、state inventory、boundary matrix、
完全状態比較（GPR 全 128bit）を必須化する**（レビュー反映）。

| 分類 | 境界 | 検証方法 |
|---|---|---|
| A: materialize 不要 | `isStopRequested`（atomic 読み取りのみ）、`eeCheckpointDue`（scheduler のみ）、`pc_local` 比較、perf サンプリング | 境界で ctx への書き込みが発生しないこと（生成コードの目視＋差分検査）。状態一致は構造的に保証 |
| B: 実行時分岐で materialize | `eeCheckpointDue` の戻り値、`Load*`／`Store*` の例外パス（pc のみ） | 境界コードパスを踏んだ場合のみ materialize されること（生成コードの目視＋harness の決定論ゲート） |
| C: 常に materialize | `handleSyscall`／`handleBreak`／`handleTrap`／`SignalException`／`clearLLBit`／`vu0StartMicroProgram`／`dispatchGuestBranch` | 境界前後で `ctx->r[]` と `ctx->pc` が一致すること（生成コードの目視＋harness delta/full の決定論ゲート＋2-seat verify の mismatch=0） |

HI/LO と FPU は常駐化の対象外（ctx のまま）。外部 `runtime->*` 呼び出しの前後では
必ず spill／reload する（`runtime_call_gap_check.py` の結果を根拠に、生成器側でも
全外部 call で spill する）。

**3 層検証（2026-12-23・2 回目のレビュー反映）**:

1. 静的検査: 生成コードの目視＋差分検査（境界ごとの materialize 発行を確認）。
2. 境界単体: 境界ごとに同期記録を取る（C 分類は境界ごとの同期記録、
   B 分類の例外パスは `SignalException` の書き込み全経路を確認する）。
3. 統合: harness delta/full の決定論ゲート＋2-seat verify の mismatch=0。

**正本状態の不変条件**: ctx は境界でのみ正本。実行中はローカル値（SSA 値化）が
正本であり、境界で materialize した後の ctx が次境界までの観測者（例外・debug・
state hash・host callback・save/load）に一致すること。state inventory は
GPR 全 128bit（32 レジスタ × 4bit の live 集合）を含む完全状態比較で検証する。

### 1.3 性能

- step p50 で **400〜500µs 以上削減**（または **10% 以上**）。
- p95 悪化なし。
- depth 4／8 の burst でも同方向（改善）。
- 再測で再現すること。
- **中止条件**: 100µs 未満の改善、p95／burst 悪化、spill 相殺（shadow の利得が
  spill/reload で相殺される）。
- **修正（2026-12-23・レビュー反映）**: 400〜500µs 削減は pilot 成功基準であって
  目標達成ではない。**pilot 継続／pilot 成功／目標達成（depth 4・8 実測 burst が
  16.67ms）／既定化を分離する**。p50 の単純加算で burst p50 を推定しない
  （burst 全体を直接計測し、p95／p99 と期限超過率で判定する。A/A 測定でばらつきを把握）。
  100µs 中止は対象範囲を十分実装した後に、信頼区間上限で判断する。
  **GPR 常駐の定義**: 物理レジスタ保持ではなくローカル値・SSA 値化。
  生成コードで ctx アクセス削減と新規 spill を確認する。
- **修正（2026-12-23・2 回目のレビュー反映）**: 「400〜500µs **または** 10%」の
  曖昧さを解消する。pilot 成功は **絶対値 400µs 以上削減**を必須とし、10% は
  参考表示のみとする（現行 step 4,183µs では 10% = 418µs で絶対値と同水準）。
  p95 悪化なしは数値化する: 構成 B/C の p95 が構成 A の p95 を **100µs を超えて**
  上回れば不合格（100µs 以内のばらつきは A/A 測定で評価して判定する）。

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
