# GGPO 経路のエミュレータ基準非効率実装 棚卸し（2026-12-24・並行作業・実装なし）

主線（rdram dirty 実装・`PS2X_LOAD_DELTA_PAGES`）を止めない並行作業。
範囲: save／load／step の各経路で、状態全体を丸ごとコピー・走査・
再構築している箇所、毎フレーム無条件に実行している処理、差分化／
省略が可能な箇所を列挙する。**実測値のみを載せ、実測がない項目は
「未実測」と明記する**（推測値で埋めない）。実装は本棚卸しの範囲では
行わない。次に着手すべき候補は §4 の判断材料として残す。

## 1. 実測ベースライン

| 経路 | 実測値 | 出典 |
|---|---|---|
| load avg（FINAL_REMAINDER 既定 ON） | seat1 3,396µs／seat2 3,303µs | `finalremainder_verify`（§6.187） |
| load 分解: rdramMemcpy | ~2,900µs（72%） | `load-decomp` 分解・`depth-budget-table.md` §63 |
| load 分解: remainder | ~548µs（IOP restore 主因） | 同上・`iop-restore-audit.md` |
| load 分解: gsVram／iopRam memcpy | GPU モードで ~0µs（save 側 clear で復元側スキップ） | `ps2_runtime.cpp:6939/6947`・`iop-restore-audit.md` |
| load 分解: delta ページコピー | pages avg ~3 ページ（512 ページ中） | `load_decomp_verify_on_r2` |
| step p50（forward） | 202／203µs（n=3,001／seat） | `PS2X_STEP_TIMING_WINDOW`・`load-decomp-verify` |
| step p50（resim） | 210／196µs | `anchor_diag_verify` summary（step_window_resim） |
| save delta avg | 210.5µs（dirty 92.5＋remainder 117.0） | `save-breakdown-design.md` §6.114 系 |
| save full avg | 3,327〜3,881.5µs（32MB `assign` が大半） | 同上 |
| save 加重（delta 支配） | ≈327µs（iop delta 既定 ON 後は 194µs） | `depth-budget-table.md` |
| save remainder 内訳 | iopSubsystem 53µs（50%）・vuInterpreter 29µs（27.4%）・scheduler 10µs・vuCodeData 6µs | `save-breakdown-design.md` |
| harness burst（delta） | d1 7,396.4／d2 9,758.7／d4 12,318.6／d8 17,131.5µs | `baseline_harness_delta`（2026-12-24） |
| harness burst（full） | d1 5,275.7／d4 17,723.5／d8 32,839µs | `finalremainder_default_harness_full` |

STEP 4,183µs（予算表の旧値）は superseded・未検証の基準値として扱う。

## 2. 経路別棚卸し

### 2.1 load

| # | 箇所 | 実測値 | 割合（load 3,385µs 対比） | 差分化／省略の可能性 | 状態 |
|---|---|---|---|---|---|
| L1 | `loadState` の rdram 全量 memcpy（32MB） | ~2,900µs | ~86% | dirty ページのみ上書き（`PS2X_LOAD_DELTA_PAGES`・dirty 率 1.54%） | **実装中**（本主線） |
| L2 | `restoreStateExceptRdram` の IOP restore（`IopMemory::m_ram` 2MB 全量コピー＋owned 2MB） | remainder ~548µs の主因（上限見積もり ~400µs 前後・区間計測未実施＝**実測なし**） | ~16% | IOP RAM の dirty ゲート／page-diff 適用率向上・二重コピー（`PS2Runtime` 側 iopRam memcpy と `IopMemory::m_ram`）の 1 回削除で最大 ~178µs 削減の見込み（上限・未実測） | 未実施（`iop-restore-reduction-design.md` あり） |
| L3 | gsVram（4MB）／iopRam（2MB）memcpy | GPU モード ~0µs（スキップ済み） | ~0% | 対処済み | **対処済み**（GPU モードスキップ・`ps2_runtime.cpp:6939/6947`） |
| L4 | `loadStateDelta`／`loadStateBaseDiff` の dirty ページコピー | pages avg ~3 ページ・`pages avg_us` は load-decomp で計測済みだが本棚卸しでは値未転記＝**未実測** | 小 | 既に差分化済み | 対処済み（差分経路） |
| L5 | `PS2X_LOAD_BASE_SKIP`（同一 base 再ロードの全量 memcpy 省略） | harness 判定 ±1% 以内／片側のみ改善＝寄与なし | ~0% | 発火頻度が低く寄与なし | 保持・既定 OFF（§6.186） |
| L6 | remainder の毎回全量 restore（scheduler／vuInterpreter 等） | save 側 remainder 117µs/save の対称 restore コストは**未実測** | 未実測 | 差分化（remainder delta）は実測 net≈0・非既定化済み | **対処済み（非既定化判定）**（2026-12-17） |

### 2.2 save

| # | 箇所 | 実測値 | 割合（加重 save 194µs 対比） | 差分化／省略の可能性 | 状態 |
|---|---|---|---|---|---|
| S1 | full base save の rdram 全量 `assign`（32MB） | 3,327〜3,881.5µs／回・加重寄与は full 間隔（毎 32 フレーム）で ~110µs／フレーム相当 | 加重の過半 | baseDiff 化（`PS2X_PAGE_DIFF_BASE` は決定論崩壊で不採用）／`PS2X_LOAD_DELTA_PAGES` の baseDiff save（実装中） | **実装中**（dirty ページのみ保持） |
| S2 | delta save の dirty ページ収集（8,192 ページ走査） | dirty 92.5µs／save | ~48%（加重） | ページ単位走査は dirty 率に依存しない定数コスト。ビットマップ走査の高速化は**未実測** | 差分化済み・走査コストは残存 |
| S3 | remainder の iopSubsystem（53µs／save） | 53µs／save（50%） | 加重 ~17% | owned bitmap 除外は delta のみ実施済み。iop delta 既定 ON で save 加重 327→194µs | **対処済み**（iop delta 既定 ON・§6.174） |
| S4 | remainder の vuInterpreter（29µs／save） | 29µs／save（27.4%） | 加重 ~9% | dirty ゲート（バトル中 dirty 常時 true の見込みで効果限定的） | 未実施・効果限定的の見込み（`depth-budget-table.md`） |
| S5 | remainder の scheduler／vuCodeData 等 | scheduler 10µs・vuCodeData 6µs／save | 小 | 差分化は**未実測** | 未実施 |
| S6 | checksum（save 計測範囲に含まれる） | save p50 ~2,710µs は save＋checksum 込み・本番 saveState の実効は別値（delta 210.5µs） | 計測範囲依存 | DEFERRED（GGPO core が通常モードで未消費）・周期 checksum N=10 は候補 | **対処済み**（DEFERRED・非既定化は別判断） |

### 2.3 step

| # | 箇所 | 実測値 | 割合（step p50 ~200µs 対比） | 差分化／省略の可能性 | 状態 |
|---|---|---|---|---|---|
| T1 | 生成コードの GPR アクセス（ctx 経由の materialize） | exclusive 上位: `sub_001234D0` 373.4µs・`sub_00122F10` 336.3µs／frame（perfc 測定・step p50 200µs とは別指標） | 未実測（step p50 との換算未実施） | 生成器ローカル化（shadow／pc-shadow）・適格条件緩和は判断点 | 部分対処済み（stage 2 採用 3 件は harness 等価で 0 寄与扱い）・`sub_00152F30` 単独は性能寄与 0 と判定（§6.190） |
| T2 | dispatch／transfer（guest 関数間転送） | step 内訳分解は旧指標（4,183µs 世代）由来・現行 step p50 200µs に対する内訳は**未実測** | 未実測 | インライン化（8 leaf）は**未実測** | 未実施 |
| T3 | IOP フラッシュ／GS 転送 | 旧分解: transfer+GS 0.709ms・iopFlush 0.369ms（4,183µs 世代・superseded） | 未実測 | C1 既定 ON で iopFlush 機構は改善済み（`Build 2 flush`・wall 0.95±0.16ms/F） | **対処済み**（C1 既定 ON・§6.174 系） |
| T4 | 毎フレーム無条件の診断／計測フック | OFF 時は cached bool の分岐 1 回のみ（load-decomp／probe 群の設計通り） | ~0% | 対処済み（env ゲート既定 OFF） | **対処済み** |

## 3. 対処済み一覧（重複作業防止）

- FINAL_REMAINDER／IOP_FINAL 既定 ON（nested `81a52f9`・回帰ゲート delta/full 両 PASS・§6.187）。
- iop delta 既定 ON（save 加重 327→194µs・§6.174）。
- C1（iopFlush 機構 mask=31）既定 ON・決定論ゲート PASS。
- gsVram／iopRam の GPU モードスキップ（復元側 ~0µs）。
- remainder delta 非既定化（実測 net≈0・2026-12-17 決定）。
- `PS2X_LOAD_BASE_SKIP` 保持・既定 OFF・寄与なし扱い（§6.186）。
- checksum DEFERRED（GGPO core が通常モードで未消費）。
- stage 2 採用 3 件（harness 等価で 0 寄与として扱う）・`sub_00152F30` 単独影化（性能寄与 0・§6.190）。

## 4. 残項目の優先順位（期待削減量の大きい順）

| 順位 | 項目 | 期待削減量（実測ベース） | 前提条件 | リスク |
|---|---|---|---|---|
| 1 | L1 rdram dirty 部分復元（`PS2X_LOAD_DELTA_PAGES`） | ~2,800µs／load（dirty 率 1.54%・純削減確定見込み） | 前提条件 3 件全て充足済み・実装中 | 決定論崩壊（§6.155 前例）— load 時再基準化＋フォールバックで対処・検証は §5 固定順 |
| 2 | L2 IOP restore の差分化／二重コピー削除 | 上限 ~178µs／load（実測なし・`iop-restore-audit.md`） | 区間計測（診断のみ）で `remainder avg_us` の内訳を確定すること | IOP 状態の絶対復元前提との整合・決定論ゲート必須 |
| 3 | S1 full base save の間隔延長（10→60） | 0.15〜0.22ms／frame（`perf-candidates-beyond-c1.md` 見積り・**未実測**） | full 間隔延長時の rollback チェーン長・決定論の影響評価 | チェーン長延長による load コスト増加とのトレードオフ |
| 4 | S4 vuInterpreter dirty ゲート | −10〜−23µs／save（見積り・**未実測**） | バトル中 dirty 常時 true の見込みで効果限定的 | 効果限定的の可能性が高い |
| 5 | T2 direct-call インライン化（8 leaf） | −100〜−400µs（推定・**未実測**） | 1 件目効果確認が前提・全呼び出し元 shadow 未変換 | 生成器変更の回帰リスク |
| 6 | T1 適格条件緩和（`sub_001234D0`／`sub_00122F10`） | 天井 ~186／168µs（ゲート 50% 上限換算・**未実測**） | 閾値の根拠再評価（設計判断点） | spill 比率が高い分だけ境界コストも大きい |

- **次に着手すべき候補は L1（実装中）→ L2（IOP restore の区間計測先行）**
  の順。L2 は実装前に診断計測で内訳を確定すること（実測なしで
  削減を主張しない）。S3/T3 以降は天井が低く、主線（load 削減）の
  寄与に比べ優先度が低い。
- 既定化は全項目とも検証結果を報告してから別途判断する。

## 5. 2026-12-24 追記（実測の確定と残未実測の明記）

- L1 `PS2X_LOAD_DELTA_PAGES` は実装完了・nested `6d76415`・
  `delta_pages_judge` 投入済み（検証待ち）。dirty 率 1.54／1.57%・
  anchor 平均寿命 31.1／31.0 save・stale load 96% は
  `rdram-dirty-audit-report.md` §4.3 に確定。純削減の実測値は
  judge 通過後の harness で初めて確定する（現時点は見込み
  ~2,800µs／load のみ）。
- FINAL_REMAINDER 既定 ON の harness burst 実測は
  `finalremainder_default_harness_delta`／`_full`（タスク §6.187・
  delta d8 16,949.5µs／full d8 32,839µs・両 PASS・mismatch −1）。
- `sub_00152F30` 影化単独は性能寄与 0 と判定（タスク §6.190・
  再測 delta d8 17,677.1µs／full d8 34,112.6µs）。T1 の残適格
  候補（`sub_001234D0`／`sub_00122F10`）は未実測のまま。
- L2 IOP restore の区間計測（`remainder avg_us` 内訳確定）は
  未実施。L4 の `pages avg_us` 値は load-decomp 計測済みだが
  本棚卸しへの転記は未実施。T2 の step 内訳分解（現行
  step p50 ~200µs 対比）は未実測。S1 の full 間隔延長効果は
  未実測（見積りのみ）。
- 対処済み追加: `ggpo_session.cpp:1345-1351` の通常モードでは
  checksum hash をスキップ（`*checksum=0`・GGPO core 未消費）・
  `PS2X_NAT_LOG` は presence 判定（`ggpo_session.cpp:722`）。
