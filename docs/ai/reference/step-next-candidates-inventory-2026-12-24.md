# step 側次候補棚卸し（2026-12-24・.104 並行作業・新規実装なし）

対象: FINAL_REMAINDER 既定化後の回帰ゲート実測（judge `81a52f9`・
`rb-harness-finalremainder-*`）の depth 8 残差と full 側の重さの支配項を
既存記録から整理し、生成器ローカル化の展開候補と期待効果を残す。
生成器ローカル化の展開（複数関数適用・適格条件緩和・既定化）は
いずれも**判断点**であり、本記録では実装しない。

## 1. 実測ベースライン（回帰ゲート・2026-12-24）

| モード | d1 p50 | d2 p50 | d4 p50 | d8 p50 |
|---|---|---|---|---|
| delta | 7,421.3µs | 9,519.4µs | 12,565.6µs | **16,949.5µs** |
| full | 5,275.7µs | 9,976.7µs | **17,723.5µs** | **32,839µs** |

- ゲート: delta/full とも `pass=true`・`first_mismatch_frame=-1`・
  `load_failed=false`・全 depth count ≥ 8（§6.187）。
- harness burst は `load + D 回の再実行` のみで `(step + save)` 1 回分
  （現フレーム）と save を含まない（`depth-budget-table.md`・
  `main.cpp:595-613`）。実 GGPO は `(D+1) × (step + save) + load`。
- **depth 8 delta 残差: 16,949.5 − 16,670 ≒ 280µs 超過**（harness 換算）。
- step の実測は `PS2X_STEP_TIMING_WINDOW` で forward p50 202／203µs
  （`load_decomp_verify_on_r2`・n=3,001／seat）。予算表の STEP 4,183µs は
  superseded・未検証の基準値として扱う。**step は実測上支配的でない**。

## 2. 支配項の整理

### delta（d8 残差 280µs）

| 項 | 規模 | 根拠 |
|---|---|---|
| load の rdram memcpy | ~2,900µs（load ~3,350µs の支配項） | `depth-budget-table.md` §63・`load-decomp` 分解 |
| step（再実行 D 回） | ~200µs × D（実測 p50） | `PS2X_STEP_TIMING_WINDOW` 202／203µs |
| save（delta） | 96.0µs／回（加重 194µs・delta 支配） | §6.171 save-breakdown |

- delta d8 の 280µs 残差は load 側（rdram memcpy）削減で埋まる規模であり、
  step 削減だけでは天井が低い。rdram dirty 部分復元（`rdram-dirty-audit-report.md`）
  が主候補で、dirty 率 30% 未満なら memcpy 削減は最大 ~2,030µs
  （§4 推定・probe 実測待ち）。step 側は補助的寄与に限る。

### full（d4 17,724µs／d8 32,839µs）

- full モードは全フレーム full save（3,233µs／回・`main.cpp:529-541`）。
  full 側の重さは **full save × D が支配** であり、step（~200µs）や
  load は二次的。full 側の改善は full save 自体の削減（delta save 化・
  full save 内訳の削減）以外には効かない。
- full d8 32,839µs は delta d8 の約 2 倍。full モードは通常運用の
  既定経路ではないが、harness full ゲートの決定論確認（mismatch=0）
  には必須。性能目標は delta 経路に対するもの。

## 3. 生成器ローカル化の展開候補と期待効果

| 候補 | 規模・根拠 | 期待効果（既存記録ベース） | 状態 |
|---|---|---|---|
| `sub_00152F30` 単独影化 | exclusive 93.0µs・part_002・適格 2 件中最大（`stage5-next-candidates-prep.md`） | ゲートの 50% 上限で **理論天井 ~48µs**。d8 残差 280µs に対して単独では埋まらない。機構・等価性の実証価値が主 | .104 staging 構築中（`staging_152f30_next`・preconvert 検証待ち）。live 適用・judge は pagediff-dirty judge 完了後 |
| `sub_00140BB0` 単独影化 | exclusive 3.2µs | 天井 ~1.6µs。性能寄与なし。対象として選定する意味は薄い | 未着手 |
| pc-shadow 展開（`sub_0015DB10` 13.9%・`sub_00283BF0` 12.3%・`sub_00143930` 38.7%・`sub_0016EAD0` 15.3%） | PC share の予備証拠のみ・関数単位の exclusive-share ゲート未通過 | 未実測・step −1〜−3% 推定（`depth-budget-table.md` 候補表）。ゲート未通過のため候補確定ではない | 全 5 件 staging 済み・投入待ち |
| 適格条件緩和（`sub_001234D0` 373.4µs・blocks 23／spill 40.4%・`sub_00122F10` 336.3µs・blocks 24／spill 28.2%） | exclusive 支配はここに偏在するが blocks／spill 比率で不適格 | 緩和すれば天井 ~186／168µs まで上がるが、spill 比率が高い分だけ境界コストも大きい（未実測） | **判断点**（閾値の根拠再評価が必要・設計判断） |
| 複数関数同時適用 | 単関数天井を回避する方向 | 未実測。1 件ずつの judge 通過が前提（設計書 §3） | **判断点** |
| stage 2 採用 3 件（`sub_0021D6F0`／`sub_0028DAA0`／`sub_0023C8A0`） | 投入済み | harness burst 等価で 0 寄与として扱う（未測定） | 投入済み・再評価しない |

- Stage 4 pilot（`sub_001018C0` 影化）は機構有効・寄与未測定
  （harness delta d1 −106.1／d8 −75.3µs・fixed2 比・ノイズ範囲）。
  影化単体では数十 µs オーダーの寄与が現実的であり、depth 8 残差の
  280µs を step 側だけで埋める見積もりはない。
- 段 5 exclusive-share ゲートは STOP（適格合計 96.1µs < 400µs・
  `gate_judgment.py`・§6.184）。400µs 基準は単関数影化では理論上不可能。

## 4. 結論・次手

- **支配項は load（rdram memcpy）・full 側は full save**。step 側の
  展開は残差の補助的削減に留まる。主線は rdram dirty 部分復元
  （probe 実測待ち・実装可否はユーザー判断）。
- `sub_00152F30` 単独は staging＋preconvert＋smoke まで .104 で完結させ、
  live 適用・judge・harness delta/full は pagediff-dirty judge の完了後
  に投入する（既存の判定基準: 必須ゲート PASS＋p95 悪化 >100µs は不合格）。
- 適格条件緩和・複数関数同時適用・既定化は判断点としてユーザーへ
  提示する。実装は判断まで入れない。
