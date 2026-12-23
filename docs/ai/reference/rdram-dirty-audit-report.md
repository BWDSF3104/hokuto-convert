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

## 3. dirty 完全性契約との整合と観測・記録コスト

- 契約（`load-dirty-completeness-contract.md`）の差分基準（anchor からの
  変更ページ集合）・書き込み網羅監査・anchor 寿命／所有権は、監査で
  書き込み網羅と anchor 管理の実在を確認したが、anchor 寿命の実測診断は
  未実施。契約を満たすために追加で必要な観測は:
  - base-diff 適用後の差分診断（診断のみ・既定 OFF・memcmp による
    differ ページ計数）。記録コストは診断 ON のみで、常時コストはゼロ。
  - 既存の `ps2MarkRdramDirty` の base bitmap 記録は既に常時実行
    （`g_ps2PageDiffBaseTracking` ON のとき）で、追加コストは無し。
- したがって契約充足のための追加コストは診断 probe のみで、実装本体の
  常時オーバーヘッドはページ単位コピーのループのみ。

## 4. 期待効果の見積もり

- `rdramMemcpy` avg 3,045／2,896µs（`load_decomp_verify_on_r2`）。
  depth 2 解消には -361µs（-12.8%）が必要。
- dirty 率の実測は未実施。根拠ある推定: `delta pages avg` は 3 ページ
  （512 ページ中・0.6%）で、base 間（32 フレーム間）の union は
  delta 間隔の約 32 倍の書き込みを集めるため、30% 未満の閾値は
  満たす可能性が高いが、**未実測のため主張しない**。
- 診断 probe 計画（自律範囲・既定 OFF）: `PS2X_PAGE_DIFF_DIRTY_PROBE` で
  base-diff save 時に dirty ページ率を計数し、30% 未満の閾値判定を
  実測で確定する。probe 自体の投入は自律範囲。

## 5. 実装する場合の設計概要・検証・戻し方

- 設計: `PS2X_PAGE_DIFF_BASE` の再利用ではなく新 env
  `PS2X_LOAD_DELTA_PAGES`（既定 OFF・cached bool）で、base-diff save は
  既存の `g_ps2RdramDirtyBitmapBase` を使い、load は既存
  `loadStateBaseDiff` 相当の dirty ページだけを上書きする。
  anchor が無い／bitmap 寿命切れ時は全量 memcpy へフォールバックし、
  発火頻度を計測する。
- 検証: dev precheck（compile-only）→ judge（manifest 照合）→ harness
  delta/full（必須ゲート: `pass=true`・`first_mismatch_frame=-1`）→
  2-seat verify（checksum mismatch=0／3,002 frames）→
  `pagediff-remeasure-off-114`／`-on-114` と同レシピで load p50・base avg
  の ON vs OFF 比較。OFF 時性能影響は env 未設定で現行挙動と bit 一致
  （分岐 1 回のみ）。
- 戻し方: `PS2X_LOAD_DELTA_PAGES=0`（既定 OFF なので env 未設定で即時復帰）。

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
