# ロールバック要件検証 実行チェックリスト（build 完了後にそのまま実行・実行はビルド後）

**Date**: 2026-12-16。前提: C1 決定論ゲート＋性能A/B 完了後（c1-gate-perf-ab-exec-prep.md）。記録先は各項目の「記録」欄。
正典: tasks/2026-12-15-rollback-req-data-layout.md（A1/A2/A3・B データ実経路）／decisions/2026-12-16-periodic-checksum-n10-design.md。

## C0. 前提（gate）

- [ ] C1 決定論ゲート PASS（drift 0・rate 1.0・gate MATCH・probe ON==OFF 基準一致）。記録: c1 gate run log＋本チェックリスト冒頭。
- [ ] 性能A/B 記録（advanceEeTimers calls/time・step・end-to-end・目標差）。記録: c1-gate-perf-ab-exec-prep.md テンプレート。

## A1. 周期 checksum N=10（実装は性能検証後・今夜は設計のみ確定）

- 手順: N=10 高速hash（xxHash64/rolling）を両 seat が計算し `[checksum:N]` 行を log；オフライン突合。desync は log+flag のみ（自動 rollback しない）。
- 判定: 両 seat hash 系列が battle 区間で一致（rate 1.0）。乖離検出時は cause 切り分け（rollback artifact vs real gap）。
- 記録: decisions/2026-12-16-periodic-checksum-n10-design.md＋run log。
- 注: 実装未（性能検証後）。今夜は設計のみ。

## A2. mid-run save-load

- 手順: online 2seat battle 区間で PS2X_STATE_DUMP_AT=<frame> で save、別 process/seat で PS2X_STATE_LOAD_AT で load し、load 後 frame の state hash が save 前と一致するか確認。
- 判定: save→load 後 entry/state hash 一致（drift 0）。不一致は save/restore スコープ欠落（D3 系）。
- 記録: rollback-req task file＋run log（state hash 比較）。

## A3. rollback 深度測定

- 手順: GGPO rollback 発生時（code=1005 frames_ahead）の rollback 深度（何 frame 戻ったか）と step バーストを測定。savevucode/parts の揺れ vs rdram 系 core field 一致を Track B 証拠として確認。
- 判定: rollback 深度が state-ring 深度（~10 frame）以内・burst が許容内。incremental LTCG 既定化の再開条件（Track B 証拠）を満たすか。
- 記録: rollback-req task file＋perf run log。

## B. hk_b.bin 配置（設計のみ・削除/移動は承認後）

- [ ] settings.ini `[data]` 設計は decisions/2026-12-16-hk_b-bin-placement-design-draft.md に記録済み。C++ 必須チェックは今夜行わない（パッケージ側存在チェック exit 4 で十分・確定）。
- [ ] 副本統合・削除は配置設計承認後にまとめて（kilo-safe-remove・可逆）。今夜は削除・移動しない。

## 完了条件

- C0 PASS＋A2/A3 記録済みで「rollback 要件検証 実行済み」。A1 は設計のみ（実装は性能検証後）として完了扱う。
- すべて完了か＋残る判断待ち（A1 実装時期・hk_b 副本統合）を推奨付きで報告。