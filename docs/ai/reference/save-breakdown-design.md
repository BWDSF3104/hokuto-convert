# save 内訳分解設計（約 2.7ms の正体特定・2026-12-22）

## 計測の正体（訂正・§6.114）

- `[ggpo:timing] save`（p50 ~2,710µs）は `onSaveGameState` の計測範囲＝**save + checksum**（`ggpo_session.cpp` L1163 コメント）。ObsChecksum 有効時は毎フレーム rdram 32MB の FNV ハッシュが支配的で、saveState 本体ではない。
- 本番 saveState の実測（`PS2X_SAVE_PROFILE`・`alloc_off` run）: **saveDelta 平均 223µs**（dirty 平均 113 + remainder 平均 110）／**saveFull 平均 3,327µs**。anchor 32 なら加重平均 ~320µs。depth 算定は SAVE=320µs を使う（`depth_recalc.py` 更新済み）。

## remainder セクション内訳（`[save-prof] remainder sections us/save`・alloc_off）

| セクション | µs/save | 備考 |
|---|---:|---|
| iopSubsystem | 49 | 最大。IOP エミュレータ全体の captureState |
| vuInterpreter | 23 | VU0/VU1 実行状態 |
| codeRegions | 14 | `PS2X_CODEREGION_DELTA` で dirty 時のみ |
| transient | 0 | |
| rpcSifAudio | 4 | |
| vuCodeData | 5 | |
| ioRegisters | 2 | scratchpad 2 |
| gsRegs / eeTimers / tlb / rngCpuHeap / iopRam / gsVram | 0 | iopRam・gsVram は clear 済み（dead buffer／GPU backend） |

## 実測更新（fixed2 judge・§6.135・2026-12-22）

| 項目 | 実測値 |
|---|---|
| saveFull | n≈95.5・avg 3,881.5µs |
| saveDelta | n≈2,919.5・avg 210.5µs（dirty 92.5＋remainder 117.0） |
| remainder 内訳 | `iopSubsystem` 53（50.0%）・`vuInterpreter` 29（27.4%）・`scheduler` 10・`vuCodeData` 6・`rpcSifAudio` 4・`scratchpad` 2・`ioRegisters` 2・他 0（合計 106.0µs/save） |
| 加重 save | ≈327µs（予算 320µs と整合） |

上表（§6.114 alloc_off・49/23µs）からの変化: `iopSubsystem` 49→53・`vuInterpreter` 23→29・`scheduler` が 10 に計上。優先順位は変わらない（1. page-diff・2. iopSubsystem delta 化・3. vuInterpreter dirty ゲート）。

## 削減候補の優先順位表（効果見積もり＋harness ゲート条件）

「save 約 2.7ms」は checksum 込みの計測値であり、本番 saveState の実効は delta 223µs／full 3,327µs。優先順位は絶対効果（burst 寄与）基準。すべての実装は harness（delta/full 両モード）＋ battle 成立ゲート＋同レシピ `PS2X_SAVE_PROFILE` 比較を合格条件とする。

| # | 候補 | 現状コスト | 効果見積もり | ゲート条件 | 優先理由 |
|---|------|-----------|-------------|-----------|---------|
| 1 | page-diff base（`PS2X_PAGE_DIFF_BASE`）の save 側 | full 3,327µs（32MB `assign` が大半） | full 平均 −~2.9ms（dirty ページのみ・dirty fraction 0.0355）／加重 −~90µs/save＋load 側効果 | page-diff 再測（load n≥100・base n≥30・seat mismatch=0）を先に合格。ON は env 既定 OFF 維持 | 絶対効果最大。load と save の両面に効くため再測を前提に最優先 |
| 2 | iopSubsystem の delta 化 | remainder 最大 49µs/save（owned bitmap 除外は delta のみ実施済み） | delta −20〜−40µs、full −200〜−300µs | harness 両モード＋`PS2X_SAVE_PROFILE` 同レシピ（delta/full 平均の改善を確認） | remainder の最大項で、delta エントリに即効く |
| 3 | vuInterpreter の dirty ゲート | 23µs/save | −10〜−23µs/save | harness 両モード＋`PS2X_SAVE_PROFILE` 同レシピ | codeRegions と同型の dirty フラグ方式で実装リスク低 |
| 4 | checksum の計測分離 | 性能効果なし（`[ggpo:timing] save` が save+checksum 計測） | 報告の誤解釈防止のみ | 観測のみ・決定論影響なし（harness 不要） | ゼロリスク・随時可。性能候補の前後で実施してよい |

## 寄与順（depth 4 合計への寄与・§6.135 実測基準）

| 寄与順 | 候補 | 対象 | 効果見積もり | depth 4 合計への寄与 |
|---:|---|---|---|---:|
| 1 | page-diff base | load＋saveFull | load −~2.7ms 期待（未証明）／full −~2.9ms | model (b) のみ・load 側で支配的 |
| 2 | `iopSubsystem` delta 化 | save（remainder 53µs/save） | delta −20〜−40µs | −100〜−200µs |
| 3 | `vuInterpreter` dirty ゲート | save（remainder 29µs/save） | −10〜−23µs | −50〜−115µs |
| 4 | checksum の計測分離 | 報告のみ | 性能効果なし | 0 |

page-diff は §6.155 の再測で load p50 悪化＋決定論崩壊が判明し、既定 OFF 維持に決着済み（候補 1 は不採用）。以下は iop delta 以外の候補の変更範囲と合格基準。

### iop delta 以外の候補（変更範囲・合格基準）

| 候補 | 変更範囲 | 効果見積もり | 合格基準 |
|---|---|---|---|
| `vuInterpreter` dirty ゲート | `ps2_vu1.h`／`ps2_vu1_core.cpp` 等 4 ファイル・`PS2X_VU_DELTA` 既定 OFF | −10〜−23µs/save | harness 両モード PASS・battle 成立・決定論 mismatch=0・`save-breakdown-114` 同レシピ改善（設計: `vu-interpreter-dirty-gate-draft.md`） |
| `scheduler` delta 化 | `m_eeScheduler->saveState` 呼び出し箇所・scheduler の dirty フラグ | −5〜−10µs/save（remainder 10µs/save） | 同上（効果が小さいため iop/vu 後に優先度低） |
| `vuCodeData`／`rpcSifAudio` | 各 capture 関数への dirty ゲート | 合計 −10µs/save 以下 | 同上（効果が小さいため最後） |
| `scratchpad`／`ioRegisters` | 各 capture 関数 | 合計 −4µs/save | 効果が小さいため見送り候補 |
| checksum の計測分離 | `[ggpo:timing] save` の計測範囲を save 本体と checksum に分離 | 性能効果なし（報告の誤解釈防止） | 観測のみ・決定論影響なし |

- anchor（`PS2X_GGPO_BASE_INTERVAL` 既定 60／anchor 32）間隔の変更は save 削減そのものではなく load 頻度とのトレードオフのため候補表に含めない（load 側で別途評価）。
- 候補 1 の効果は load 側の再測（`pagediff-remeasure-off-114`／`-on-114`）が先行条件。save 側だけ先行実装しない。

## 計測点設計（確定・2026-12-22）

| env | 値 | 出力 | 用途 |
|-----|----|------|------|
| `PS2X_SAVE_PROFILE` | `1` | 終了時に 1 回 `[save-prof]` ダンプ（saveDelta/saveFull 平均・dirty/remainder 内訳・remainder sections us/save） | delta/full 平均とセクション別内訳 |
| `PS2X_REMAINDER_PROF` | `200` | 先頭 200 回のセクション別 footprint＋変更バイト数（`ps2_runtime.cpp` の remainder probe） | 変更バイト数で dirty ゲートの見込みを判定 |
| `PS2X_ONLINE_INPUT_LOG` | `1` | 入力ログ | レシピ再現性 |

- 投入脚本: `docs/ai/tmp/save_breakdown_114.ps1`（2 seat・mash・StateLoadAt 4400・target 8500・manifest flagcheck チェック・`[save-prof]` 収集）＋ relay profile `save-breakdown-114`。`[save-prof]` のダンプは終了時の 1 回切りで、run 中の計測には使わない。
- **合格基準**（変更前後・同レシピ・judge exe のみ）: (a) harness（delta/full 両モード）PASS、(b) battle 成立ゲート PASS、(c) 2-seat mismatch=0、(d) 対象候補の内訳が改善（saveDelta 平均または saveFull 平均・対象セクション us/save のいずれかで測定可能な改善）。(d) の改善が測定不能な場合は実装を進めない。
- 実装は harness ゲート条件を満たしてから。優先順位表は上記（page-diff base → iopSubsystem delta 化 → vuInterpreter dirty ゲート → checksum 分離）。
