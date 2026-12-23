# rdram dirty 部分復元 監査レポート（2026-12-24・実装前・実装可否はユーザー判断）

実装コードは入れない（ユーザー指示）。本書は監査項目 1–5 の結果と
実装可否の判断材料（結論・根拠・リスク・期待効果）である。

## 1. 書き込み経路の網羅確認（完了）

全書き込み経路を実ソースで列挙した（`rdram-write-path-audit.md`・
本節は補強）:

| 経路 | 経由 | `ps2MarkRdramDirty` |
|---|---|---|
| 生成コードの直接 store | `runtime->Store8/16/32/64/128` → `PS2Memory::write*`（`ps2_runtime.cpp:4267` 等） | 各 write 関数直後で記録 |
| DMA（scratchpad↔rdram） | `ps2_memory.cpp:1903` | 記録（1906） |
| IPU 出力 | `ps2_memory.cpp:2225` | 記録（2228） |
| IOP host／guestCalloc／runtime ハンドラ | `ps2_iop_host.cpp`／`ps2_runtime.cpp:3788/3936/4449/4478/4500` | 記録 |
| VIF／GIF | 読み取りのみ（書き込み先は VU メモリ／GS） | 対象外 |
| 外部 DLL（pcsx2gs） | GS VRAM のみ（rdram には書かない） | 対象外 |
| save／load コピー | 復元側は `resetRdramDirtyTracking` で再基準化 | 対象外 |

**漏れは確認されなかった。** `ps2MarkRdramDirty` を通らない rdram 書き込みは
存在しない（直接書き込みは上表の経路のみ）。

## 2. PAGE_DIFF_BASE 失敗要因と新設計の回避

- 記録側は網羅されているため「取りこぼし」説は不成立（`page-diff-base-failure-audit.md`）。
- 未確定の要因: anchor 寿命管理（base-union bitmap の収集時クリアと
  full base／full load での再基準化のタイミング）か、`PS2X_RDRAM_DIRTY=0`
  併用時の早期 return（`ps2_memory.h:117`）による base bitmap 記録の飛び。
- 新設計での回避: 書き込み記録は既存のまま使い、anchor 寿命の実測診断
  （base-diff 適用後の live と saved の差分診断）を先行すること。
  ただしこの診断は未実装のため、**回避は未確定**。
  `PS2X_RDRAM_DIRTY=0` との併用禁止を実装条件に追加する。

## 3. dirty 完全性契約との整合と追加観測・記録コスト見積もり（2026-12-24・項目1・2の結果を踏まえた深掘り）

契約（`load-dirty-completeness-contract.md`）の 3 要素と項目1・2の結果の
対応は次のとおり。

| 契約要素 | 項目1・2の結果 | 整合判定 |
|---|---|---|
| 差分基準＝anchor（直前の full save）からの変更ページ集合 | base-union bitmap `g_ps2RdramDirtyBitmapBase` が full base save 時に再基準化され（`ps2_runtime.cpp:6912-6916`）、baseDiff save 時に消費される（`:6885-6888`） | 機構は整合。ただし full load での再基準化は `g_ps2PageDiffBaseTracking` のときのみ（`:7296-7299`／`:7341-7344`）＝anchor 寿命は「full load が anchor を置換する」前提に依存 |
| 書き込み経路網羅性監査 | 項目1 完了（`rdram-write-path-audit.md`）: 全 rdram 書き込みが `ps2MarkRdramDirty` を通る・漏れなし | 充足 |
| anchor 寿命／所有権の確定 | 未確定のまま。full load での base bitmap 再基準化が `PS2X_PAGE_DIFF_BASE` 時のみであること、delta save（`saveStateDelta` `:7591-7606`）は delta bitmap のみ消費し base bitmap には触らないこと、を実査で確認したが、「load 後に base-diff anchor がどの save まで有効か」の実測診断は未実施 | **未充足（先行条件）**。契約判定基準「anchor の寿命／所有権が確定しない場合は実装しない」に該当 |
| 完全性の根拠は監査＋anchor 寿命の確定（sanity check 不可） | 項目2: PAGE_DIFF_BASE 失敗は記録側の取りこぼしではなく anchor 寿命側の未確定要因の疑い | 整合（失敗要因の分類と契約の根拠指定が一致） |

### 追加観測（契約充足に必要なもの・未実装分）

- **anchor 寿命診断（診断のみ・既定 OFF）**: full load（rollback 復元）直後の
  base bitmap と、その後の baseDiff save が適用するページ集合の対応を
  memcmp で照合する differ ページ計数。既存の `load-base-diff-probe`
  （`ps2_runtime.cpp:7280-7305`）の memcmp 区間が雛形。**未実装**。
  これにより「load 後も base-union bitmap が旧 anchor のまま残る」ことが
  決定論崩壊（§6.155・frame 266 から持続的乖離）の要因か否かが判定できる。
- **probe の過大推定バイアス（実査で判明・判定に必須）**:
  `PS2X_PAGE_DIFF_DIRTY_PROBE`（nested `0b68d84`・presence・既定 OFF）は
  full-base **save** 時にのみ計数＋再基準化する（`:6903-6916`）が、full
  **load** での再基準化は probe 単独では行われない（`:7296`／`:7341` は
  `g_ps2PageDiffBaseTracking` のみ）。したがって probe が測る union は
  「直前の full-base save 以降の guest 書き込み」であり、生産設定
  （`PS2X_PAGE_DIFF_BASE` 有効）では「直前の full load 以降」になる。
  すなわち **probe の dirty 率は生産値の上限（保守側）** であり、probe が
  30% 未満なら生産値も 30% 未満と断定できるが、30% 以上でも不採用判定
  にはならない（anchor 寿命診断で interval を区別する必要がある）。
  probe 自体の計数は非破壊読み取り（`noteFullBase` は計数のみ・
  `:6903-6910`）で復元挙動には影響しない。

### 記録コスト見積もり（実査ベース）

- **base bitmap 記録**（`ps2_memory.h:144-151`）: 書き込み 1 件ごとに
  `g_ps2PageDiffBaseTracking || g_ps2PageDiffDirtyProbe` の bool OR 1 回
  ＋（有効時）触れたページだけへの byte store 1 回／ページ。delta bitmap
  と同じページ範囲の重複走査であり、追加メモリは静的 8,192B
  （`PS2_RAM_DIRTY_PAGE_COUNT`）。割当・ロック・時刻読み取りなし。
  OFF 時は bool チェックのみ。**常時コストは無視できるオーダー**。
- **probe の計数**（`:6903-6916`）: full-base save のみで 8,192 ページの
  スキャン＋memset。32MB の `out.rdram.assign`（`:6918`）の前段に位置し、
  相対コストは無視できる。出力はカウンタ 2 本のみ
  （`ggpo_session.cpp:1924` の `[page-diff-dirty]` 1 行）。
- **実装本体の常時コスト**（未実装・見積もり）: load 側はページ単位
  memcpy ループ（dirty ページ数 × 4,096B）＋ bitmap スキャン 8,192B。
  save 側は既存 baseDiff 収集と同じ 8,192B スキャン。dirty 率が低いほど
  memcpy は減るが、スキャン自体は dirty 率に依存しない定数コスト。
  **注意**: `PS2X_RDRAM_DIRTY=0`（`ps2_memory.cpp:25-29`）は
  `ps2MarkRdramDirty` の冒頭で早期 return するため、delta bitmap と
  base bitmap の両方を止める。実装条件として併用禁止とする（項目2）。
- 結論: 契約充足に必要な追加観測は anchor 寿命診断 1 本のみで、記録
  コストは診断 ON のみ。常時コストはページ単位コピーのループと
  8,192B スキャンに限る。

## 4. 期待効果（probe 実測後に確定・現時点の推定と判定式のみ・2026-12-24）

dirty 率の実測は未実施のため、ここでは推定と判定式だけを記録し、
効果を主張しない。確定は probe 実測（`PS2X_PAGE_DIFF_DIRTY_PROBE`・
nested `0b68d84`）後に行う。

### 推定（根拠・未実測）

- `rdramMemcpy` avg 3,045／2,896µs（`load_decomp_verify_on_r2`）。
  FINAL_REMAINDER 既定化後の load avg は 3,396／3,303µs
  （`finalremainder_verify`）で depth 2 残差は解消済み。depth 4 の
  支配項は load の rdram memcpy（~2,900µs）。
- `delta pages avg` は 3 ページ（512 ページ中・0.6%）で、base 間
  （32 フレーム間）の union は delta 間隔の約 32 倍の書き込みを集める
  ため、30% 未満の閾値は満たす可能性が高い。ただし union はページ単位
  で重複カウントしないため「32 倍」は上限見積もりであり、**未実測の
  ため主張しない**。
- probe は生産値の上限を測る（§3「probe の過大推定バイアス」）。
  probe 率 < 30% なら生産値も < 30% と断定できる。

### 判定式（depth 4 予算に対する寄与・事前固定）

```
T_load_new = T_load - T_rdramMemcpy × (1 - dirty_rate) + T_page_loop
T_page_loop ≒ 8192B スキャン + dirty_pages × 4096B memcpy（dirty 率に依存）
depth 4 model (b) 残差 = 16,670 - (T_load_new + 5 × (step + save))
```

- 判定: `dirty_rate`（probe 実測・上限値）が **30% 未満** かつ
  `T_load_new < T_load`（ON vs OFF の load p50 比較で確認）なら
  実装可否をユーザー判断へ。30% 以上なら probe が上限値のため
  **不採用判定にはしない** — anchor 寿命診断で interval を区別した
  上で生産 interval の dirty 率を再測する。
- 参考値: dirty 率 30% なら memcpy 削減は最大で
  2,900 × 0.7 ≒ 2,030µs（ページループコスト控除前）。depth 4 model (b)
  の残差（STEP 4,183µs 換算で −8,865µs・`depth-budget-table.md`）は
  単独では埋まらないが、実測 step ~200µs を使うと depth 4 は既に
  収まるため、寄与の意義は load の実測支配項の削減そのものに限る。
  STEP 換算の残差は未検証の基準値として扱う。
- probe 投入は自律範囲（既定 OFF・診断のみ）。投入・判定は
  `finalremainder_default_judge` の回帰ゲート判定後。

## 5. 実装する場合の設計概要・検証・戻し方（項目1・2の結果を踏まえる・実装コードは入れない・2026-12-24）

### 設計概要（項目1・2の結果を前提条件として組み込む）

- **新 env `PS2X_LOAD_DELTA_PAGES`**（既定 OFF・cached bool・presence
  判定は probe と同方式）。既存 `PS2X_PAGE_DIFF_BASE` は再利用しない
  （既定 OFF のまま・判定表 6 項目中 3 項目 FAIL のまま）。
- save 側: base-union bitmap `g_ps2RdramDirtyBitmapBase` を使い、
  dirty ページだけを `rdramDirtyPages`／`rdramDirtyData` に保持する
  （既存 baseDiff 収集 `:6883-6893` と同じ形）。
- load 側: 保持された dirty ページだけを rdram に上書きし、
  `restoreStateExceptRdram` は現行どおり実行する。
- **フォールバック（項目2の失敗要因への直接対応）**: anchor が無い、
  dirty ページ集合が空でないのに bitmap の寿命が切れている疑いがある
  （full load 後で再基準化されていない）場合は全量 memcpy へ
  フォールバックし、発火頻度を計数する。フォールバック未実装の
  ままの実装は禁止（結論節）。
- **anchor 寿命の明示化**: full load での base bitmap 再基準化を
  `PS2X_LOAD_DELTA_PAGES` 有効時にも行う（現行は
  `g_ps2PageDiffBaseTracking` のみ・`:7296`／`:7341`）。これにより
  probe の過大推定バイアス（§3）を生産側で解消する。
- **併用禁止**: `PS2X_RDRAM_DIRTY=0` との併用は禁止
  （`ps2MarkRdramDirty` の早期 return で base bitmap 記録も止まる・
  §3）。`PS2X_PAGE_DIFF_BASE` との併用も禁止（bitmap の二重消費を
  防ぐため）。
- **前提条件（全て満たすまで実装しない）**: (1) 書き込み網羅監査
  完了＝項目1 で充足、(2) anchor 寿命診断の実施＝**未実施**、
  (3) probe 実測で dirty 率 < 30%（上限値）＝**未実施**。
  項目1 だけでは実装を開始できない。

### 検証方法（固定順）

1. dev precheck（compile-only・`ninja_main_dev_noltcg.ps1 -Mode build`）
   → judge（manifest 照合: vendor／generated／exe サイズ・mtime）。
2. harness delta/full（必須ゲート: `pass=true`・
   `first_mismatch_frame=-1`・`load_failed=false`・全 depth count ≥ 8）。
3. 2-seat verify（checksum mismatch=0／3,002 frames）。
4. `pagediff-remeasure-off-114`／`-on-114` と同レシピで load p50・base avg
   の ON vs OFF 比較（§4 の判定式で判定）。
5. 決定論不一致は即時 OFF 復帰。既定化は別途ユーザー判断。

### 戻し方

- `PS2X_LOAD_DELTA_PAGES=0`（既定 OFF なので env 未設定で即時復帰）。
  フォールバックは常時有効で、anchor が無い場合は自動的に全量
  memcpy へ戻るため、挙動の切り戻しは env 1 つで完結する。

## 結論（判断材料）

- **結論**: 書き込み記録は網羅されており、dirty 部分復元の前提は成立する。
  一方、PAGE_DIFF_BASE の失敗要因は anchor 寿命管理側に未確定の要因が
  残り、回避診断（実測）が先行条件。**実装可否はユーザー判断**。
- **根拠**: 監査項目 1（網羅）・2（失敗要因未確定）・3（契約充足に
  必要なのは診断 probe のみ）・4（dirty 率未実測・閾値 30% 未満の可能性は高い）。
- **リスク**: 決定論崩壊（前例 §6.155・18,236 件の mismatch）。
  フォールバック未実装のままの実装は禁止。
- **期待効果（depth 4 予算向け再評価・2026-12-24）**: FINAL_REMAINDER
  既定化で load は 3,539µs を下回り depth 2 残差は解消済み。
  depth 4 の支配項は rdram memcpy（~2,900µs・load の支配項）で、
  dirty 率が 30% 未満なら削減は -2,000µs 超の見込み
  （depth 4 model (b) の残差を単独で大きく縮小する）。
  dirty 率の実測（診断 probe）が実装判断の前提であり、未実測のまま
  期待効果を主張しない。
