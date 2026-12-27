# 朝報告用 暫定判断・根拠整理（2026-12-28）

**Date**: 2026-12-28
**Decision**: 朝報告で提示する暫定判断と根拠を整理する。判断待ちは残さず、推奨と理由を既定で付ける。

## 確定事項（証拠付き）

1. **18日 `76b0c804` 表示正常** — reacquire2（single／GGPO）で session・inBattle・rollback・画像を確認。
2. **20日 `d09ce14` 黒化は regen 生成物** — regen 生成物 build は全 capture 純黒・live 生成物 build は表示正常（両レバー OFF／ON とも）。
3. **現行 `ef3a601` 表示正常** — r3（exe `703AD9AB…975A0B5`・生成物 live 出自 diffs=0）で session f5501・inBattle=1・17 capture 両 seat・gate PASS・checkpoint 登録・verify・promotion PASS（commit `01a0c148`）。
4. **hot-cluster pilot 停止** — 現行再測定で exclusive share top 2 合計約 27µs/frame（ゲート 400µs 未達）。guest 関数 pilot では −400µs/frame は理論上成立しない。
5. **load が支配項** — load p50 ~3,900µs・memcpy_us mean 2,819µs が大半。load probe 診断（`load_base_diff_probe_current`）実行中。

## 暫定判断（推奨と理由）

1. **主線は load 削減（`PS2X_LOAD_DELTA_PAGES`）** — 理由: load が step の約 93% を占め、dirty リスト完全性契約は充足済み。実装計画は `decisions/2026-12-28-load-delta-pages-implementation-plan.md`。
2. **generator pilot は再開しない** — 理由: exclusive share ゲート不成立＋段 0 以降の実測寄与が −106µs（d1）に留まる。再開条件（ゲート充足＋段 0 解消）を満たすまで保留。
3. **混入 commit は保持** — 理由: remote に既に含まれており除去には force push が要る。net 差分なしのため現状保持が安全。
4. **既定化・性能主張は checkpoint 済み evidence のみ** — 理由: r3 が promotion PASS 済み。既定化自体は別途ユーザー判断。

## 次手

1. load probe 診断完了後、`summary.txt` を `aggregate_load_probe.py` で集計し、相違ページの帰属分析（直近の書き換えページ集合との一致確認）へ進む。
2. 帰属分析が一致すれば `PS2X_LOAD_DELTA_PAGES` 実装（dev precheck → judge → harness 両モード → 2-seat verify → load 実測）。

## 追記（2026-12-28）

- 投入入口・gate・promotion の網羅監査は `decisions/2026-12-28-entry-and-gate-coverage-audit.md` に記録。生成物 live 出自の入口検証（`-RequireLiveGenerated`）を追加した。
- scratch 現況（10,214 エントリ）は `decisions/2026-12-28-scratch-current-state.md` に記録。削除は未実施。
- r3 checkpoint の有効範囲は表示正常・session・inBattle・depth <= 2 bracket に限定。depth 4・8 の直前直後 bracket は r4（FrameDelay 8・密 capture）で取得中。詳細: `decisions/2026-12-28-r3-bracket-strictness-scope-correction.md`。
- load probe 現行結果: fraction mean 4.5%（全件 < 50%）・memcmp >= memcpy は走査型のみ不採用。帰属は differ ⊆ dirty リストで成立。`PS2X_LOAD_DELTA_PAGES` は実装済み（検証のみ残る）。詳細: `decisions/2026-12-28-load-probe-current-attribution.md`。
