# depth 予算表（現行値・2026-12-23・live `5d362f5f…`）

**depth の定義（2026-12-23・2 回目のレビュー反映）**: D は rollback 深度。
実 GGPO では復元後に D フレームの再実行＋現在のフレーム 1 回＝ `(D+1) × (step + save)`
に load を加える。harness burst は load ＋ D 回の再実行のみを計測する
（`main.cpp:595-613`）ため、harness burst p50 とモデルは `(step + save)` 1 回分だけ違う。
> **現状注記（2026-12-24 外部レビュー対応・コード実査）**: `(D+1)` の
> 前提は未検証。harness は load ＋ D 回の `(step + save)` を計測
> （`main.cpp:605-610`・save 込み）・GGPO の `onAdvanceFrame` は
> 1 step／advance で D 回の再実行＋各 advance 後の save に対応する。
> 両者とも計測対象の step+save 回数は D 回で一致する見込みであり、
> 1 回分の差はコード上確認できない（GGPO core の advance 呼び出し
> 回数の実測待ち）。harness の anchor 間隔は `kAnchor=32` 固定
> （`main.cpp:525`）で、GGPO 既定（base_interval 60・BASE_DELTA ON
> で anchor `min(60*2,32)=32`）の anchor 間隔と一致する。差分は
> baseDiff 交互保存（GGPO のみ）・ring 128 vs 64・harness delta
> load が全 delta で remainder を復元する点（GGPO は
> FINAL_REMAINDER で中間 delta を省略）にある。
正典モデル: (a) `(D+1) × (step + save) ≤ 16,670µs`（load 除外）／
(b) `load + (D+1) × (step + save) ≤ 16,670µs`（load 包含）。
算出: `python docs/ai/tmp/depth_recalc.py`。

## 現行値

| 項目 | 値 | 出典 |
|------|----|------|
| step p50 | **4,183µs（superseded・2026-12-24）** | `unify-fixed-verify-114` 由来の指標（§6.132 未確認）。`PS2X_STEP_TIMING_WINDOW` 実測（`load_decomp_verify_on_r2`・nested `c8bfb94`）で forward step p50 は **202／203µs**（n=3,001／seat・StateLoadAt 後のシミュレーション区間）。4,183µs は per-frame step ではない別指標と判定（`load-decomp-verdict-template.md` 項目 8）。depth 予算表の STEP 換算は未検証の基準値として扱う |
| save（加重） | 194µs（delta 96.0／full 3,233・remainder 83.0） | iop delta ON・§6.171 save-breakdown（`iopSubsystem` 53→37.5µs/save） |
| load p50 | 3,900µs（3,923/3,894） | page-diff 再測 Off・§6.155（On は load 悪化＋決定論崩壊で既定 OFF） |

## depth 到達に必要な step 上限（µs・save 194／load 3,900）

| D | model (a) step ≤ | model (b) step ≤ | 現行 step 4,183 からの削減量 (a) | 削減量 (b) |
|---:|---:|---:|---:|---:|
| 1 | 8,141 | 6,191 | —（現行で収まる） | — |
| 2 | 5,363 | 4,063 | — | −120 |
| 3 | 3,974 | 2,998 | −209 | −1,185 |
| 4 | **3,140** | **2,360** | **−1,043** | **−1,823** |
| 5 | 2,584 | 1,934 | −1,599 | −2,249 |
| 6 | 2,187 | 1,630 | −1,996 | −2,553 |
| 7 | 1,890 | 1,402 | −2,293 | −2,781 |
| 8 | 1,658 | 1,225 | −2,525 | −2,958 |

## depth 1/2/4/8 到達表（現行値・step 4,183／save 194／load 3,900）

| D | model (a) 合計µs | (a) 余裕µs | model (b) 合計µs | (b) 余裕µs |
|---:|---:|---:|---:|---:|
| 1 | 8,754 | +7,916 | 12,654 | +4,016 |
| 2 | 13,131 | +3,539 | 17,031 | −361 |
| 4 | 21,885 | −5,215 | 25,785 | −9,115 |
| 8 | 39,393 | −22,723 | 43,293 | −26,623 |

- model (a) では depth 1–2 が現行で到達、depth 4 から不足。model (b) では depth 1 のみ到達（depth 2 は −361µs）。
- 余裕は `16,670 − 合計`。負値が削減必要量（step 削減換算は上表の step 上限を参照）。
- save 1µs の削減は depth 4 の合計で 5µs 相当（step 1µs と等価）。残差の主因は step。

## full save 頻度の分離（レビュー反映）

`main.cpp:529-541` の `rbSave`: delta モード（`rbDelta=1`）では `f % 32 == 0` の
フレームだけ full save、それ以外は delta save。full モード（`rbDelta=0`）は
全フレーム full save。save 加重 194µs は delta 支配の近似であり、**delta のみ**／
**full 1 回を含む最悪 burst** を分離して報告する。depth 4 の最悪 burst は
anchor フレームを含む区間では full save 1 回（3,233µs）を加算する。

## depth 4／8 までの残差（現行値）

| 目標 | model (a) step 上限 | 残差削減量 | model (b) step 上限 | 残差削減量 |
|---:|---:|---:|---:|---:|
| depth 4 | 3,140µs | −1,043µs（−24.9%） | 2,360µs | −1,823µs（−43.6%） |
| depth 8 | 1,658µs | −2,525µs（−60.4%） | 1,225µs | −2,958µs（−70.7%） |

- depth 4 の model (a) 達成には step 約 25% 削減、model (b) 達成には step 約 44% 削減が必要。depth 8 は stage 2・pc-shadow・インライン化の積み上げでも届かない見込みのため、load 削減（帰属分析次第）と組み合わせる前提とする。

## depth 2 残差の分解閾値（2026-12-24・baseskip 結果反映）

### 既定化後の load 実測（2026-12-24・`finalremainder_verify`・両 env 有効）

- load avg: seat1 **3,396µs**／seat2 **3,303µs**（ON r2 の 4,402／4,070µs 比
  -1,006／-767µs・決定論 mismatch=0／3,002）。
- **depth 2 残差は解消**: load 3,539µs（解消閾値）を下回った。
  model (b) depth 2 合計は 3,396 + 3×(4,183 + 194) ≒ 16,545µs（seat1・
  STEP 4,183µs は superseded のため参考値）／seat2 は 16,452µs で
  16,670µs 以内。ただし step 実測 p50 ~200µs を使うと depth 2 合計は
  ~4,200µs で余裕が大きい（STEP 4,183µs の出所が未確認のため、
  予算表の STEP 換算は未検証の基準値として扱う）。
- **depth 4 の次の支配項**: load（~3,350µs）と rdram memcpy（~2,900µs・
  load の支配項）・step（実測 ~200µs のため支配的でない）。
  depth 4 model (b) は load 3,350 + 5×(step + 194) で、
  STEP 4,183µs を使うと ~25,535µs（-8,865µs 不足）、
  実測 step ~200µs を使うと ~5,320µs で十分収まる。
  したがって depth 4 の実質的支配項は **load の rdram memcpy** であり、
  次候補は rdram dirty 部分復元（監査前提・`rdram-dirty-audit-report.md`）。
  FINAL_REMAINDER 既定化後の残差評価は step の真値確定（§6.132 出所の
  確認）が前提であることを明記する。

- baseskip（`PS2X_LOAD_BASE_SKIP`・nested `330b308`・既定 OFF）は harness delta/full とも
  PASS だが寄与は ±1% 以内／片側のみ改善で **0 寄与として扱う**（保持・既定 OFF・
  §6.186）。depth 2 残差 -361µs への寄与は無い。
- model (b) depth 2: load ≤ **3,539µs**（3,900 − 361・load の -9.26%）で残差解消。
  load の内訳（2026-12-24・GPU モード前提に訂正・実測は `load-decomp-verify-114` で確定待ち）:
  rdram memcpy ~2,819µs（72%）／**remainder ~548µs（IOP restore 主因）**／
  gsVram／iopRam memcpy は GPU モードで save 側 clear により復元側がスキップされ
  **~0µs**（`ps2_runtime.cpp:6939/6947`・`iop-restore-audit.md`）。
- 項目別の解消条件（単独で埋まる項目は rdram memcpy のみ）:
  - rdram memcpy: **-361µs（-12.8%）** で解消。
  - IOP restore（remainder 主体）: **-361µs（remainder の -65.9%）** で解消
    （内訳実測が前提・`IopMemory::m_ram` 全量コピー 2MB＋owned 2MB が支配の見込み）。
  - gsVram／iopRam memcpy: GPU モードでは既に 0µs のため削減余地なし
    （CPU backend では gsVram 4MB のみが対象・既定 GPU 前提では不採用）。
  - rdram memcpy + IOP restore: -361µs（各 -6.4%／-6.4% 相当の組み合わせで解消）。
- したがって「残差解消」とは、分解実測で load が 3,539µs 以下に落ちたことを指す。
  個別項目の削減主張は実測値の併記が前提で、推定値のまま主張しない。

### IOP restore 内訳の上限（実測前・2026-12-24）

`IopMemory::restoreState`（`iop_memory.cpp:195`）の上限見積もり（11.3 GB/s 外挿）:
`m_ram` 全量コピー 2MB ≒ 178µs、`owned` 全量コピー 2MB ≒ 178µs
（`skipOwned` 時は 0）、7 サブシステムの構造体代入＋ modules／pending ベクタ再構築
は数十 µs 以下。合計の上限は ~400µs 前後で `remainder` ~548µs と整合する。
実測前の言い得る上限は「IOP restore 全体が 361µs を超える場合のみ単独で残差を
埋められる」まで。verify 実測で切り分ける方法: `PS2X_LOAD_DECOMP` の
`remainder avg_us`（全体）→ IOP 区間の追加計装（診断のみ・未実装）で
`memory`／サブシステム／ベクタ再構築に分離する。
- iop delta 既定 ON 判定 PASS（§6.174・nested `e69dd7d`）。既定 OFF のままなら save 加重は約 327µs に戻り、depth 4 model (a) 残差は −1,176µs となる（戻しは env `PS2X_IOP_DELTA=0`）。

## 候補ごとの寄与見積もり（depth 4・現行）

| 候補 | 対象指標 | 効果見積もり | depth 4 合計への寄与 | 状態 |
|---|---|---|---|---|
| stage 2 変換（`sub_00239440`／`sub_001F7AD0`） | step | exclusive 6.8–14.8%・影化で数 % | −100〜−400µs（推定） | `sub_00239440` 投入・judge 進行中（aggregate `571073bd…`）・`sub_001F7AD0` は再構築義務あり |
| stage 2 予備（`sub_001E3480`／`sub_002920A0`） | step | 本体小・exclusive 高 | 数 µs | 投入準備完了 |
| pc-shadow（`sub_0015DB10` 等） | step | 静的消去 13,643 アクセス（sync 比率 44.3%） | 未実測・step −1〜−3% 推定 | 全 5 件 staging 済み・投入待ち |
| direct-call インライン化（8 leaf） | step | 呼び出し除去のみ（全呼び出し元 shadow 未変換） | −100〜−400µs（推定） | 投入順最終確定・1 件目効果確認が前提 |
| scheduler delta | save | −1〜−3µs/save | −5〜−15µs | 準備完了・天井が低い |
| load 診断 probe | load | 帰属分析のみ（実装なし） | 0（診断） | 準備完了・適用は judge 後 |
| `vuInterpreter` dirty ゲート | save | −10〜−23µs | −50〜−115µs | 保留（バトル中 dirty 常時 true の見込み） |
| `PS2X_PAGE_DIFF_BASE` | load | load 悪化＋決定論崩壊（§6.155） | 不採用 | 既定 OFF 維持 |

- 既に確定した寄与: iop delta（save 加重 327→194µs・depth 4 合計 −665µs・既定 ON 判定 PASS §6.174・env 未設定 save-breakdown で saveDelta 102/103µs・`iopSubsystem` 41/40µs を再確認）。stage 2 採用 3 件（`sub_0021D6F0`/`sub_0028DAA0`/`sub_0023C8A0`）は harness burst 等価で step 改善は未測定（0 寄与として扱う）。

## 歴史的数値（superseded・参照用）

- stage 1 judge: step p50 4,020µs（4,028/4,019）・save 320µs・load 4,800µs（rollback probe）。
- fixed2 検証値: step 4,183µs・save 327µs・load 3,900µs（iop delta OFF）。
- `sub_001F6290` 影化は step 4,183→10,340µs と悪化させ棄却（§6.161）。spill 監査 PASS だけでは採用しない。
