# load 診断 probe 測定手順・判定基準（2026-12-23）

背景: `PS2X_PAGE_DIFF_BASE` は load p50 悪化＋決定論崩壊で既定 OFF 決着（§6.155）。代替方式は挙動不変の診断 probe `PS2X_LOAD_BASE_DIFF_PROBE` に限定した（`load-reduction-alternative-design.md`）。本手順は probe 適用後の測定・判定を固定する。

## 準備状態（2026-12-23・適用前）

- `docs/ai/tmp/check_load_base_diff_probe_anchor.py`（read-only・anchor 1 件・include・再baseline 存在確認）: PASS。
- 挙動不変の修正済み: probe 分岐でも `resetRdramDirtyTracking()` と page-diff base bitmap の再baseline を従来どおり実行する（当初案は両方を飛ばしていたため修正）。
- 測定ラッパー `docs/ai/tmp/load_base_diff_probe_114.ps1`（probe 行 ≥30/seat を fail-fast・summary 集計）と profile `load-base-diff-probe-114`（live 146 件目）まで準備・.114 へ配置済み（SHA256 照合）。適用は pc-shadow pilot judge 判定後。

## 適用

1. `docs/ai/tmp/apply_load_base_diff_probe.py` を実行（`ps2_runtime.cpp` の `loadState` full 経路に memcmp 観測のみ追加・`restoreStateExceptRdram` は従来どおり）。
2. `git -C scratch/vendor_unified/PS2Recomp diff --name-only HEAD` で `ps2_runtime.cpp` のみであることを確認し、nested commit。
3. dev precheck（`ninja_main_dev_noltcg.ps1 -Mode build`）→ judge（`unified-release-ltcg-judge-114`・manifest 確認）。

## 測定

- レシピ: `pagediff-remeasure-off-114` と同レシピ（2-seat・alternating scripts・StateLoadAt 4400・target 24000・`PS2X_LOAD_BASE_DIFF_PROBE=1`・`PS2X_PAGE_DIFF_BASE=0`）。専用 profile `load-base-diff-probe-114` とラッパー `load_base_diff_probe_114.ps1` は準備済み。
- 収集: `[load-base-diff-probe]` ログ行（pages=8192・differ・fraction・memcmp_us・memcpy_us）を seat 別に集計。base n≥30／seat を確保する。
- 決定論は probe 不在時の同レシピ verify で担保する（probe は read-only・書き込みは従来どおり全量 memcpy）。

## 判定基準

| 相違率（differ/pages の平均） | 判定 |
|---|---|
| ≥ 90% | page 単位の部分上書きは原理的に無効と確定。load 削減は delta チェーン側に集中し、base load の部分上書きは追跡しない。 |
| 50〜90% | 部分上書きの理論利得はあるが、live==直前 base の不変条件がないため実装しない。相違ページが「直近 delta 適用で書き換えられたページ集合」と一致するか別途検証するまで保留。 |
| < 50% | 上記検証（相違ページ集合の帰属分析）を実施し、帰属が特定できて初めて部分上書きの設計に入る。 |

- memcmp_us が memcpy_us と同オーダー以上なら、比較コスト自体が利得を食い潰すため、相違率にかかわらず部分上書きは不採用とする。
- 測定結果は `load-reduction-alternative-design.md` と task ファイルに記録する。既定化は別途ユーザー判断。

## 戻し

- probe は `PS2X_LOAD_BASE_DIFF_PROBE` 未設定（既定 OFF）で無効。測定終了後は env を外すだけで挙動は適用前と同一。
- 恒久戻し: 適用 commit を revert し、dev precheck → judge → harness 両モードで再検証する（生成物は不変のため force-rebuild は不要）。
