# VS 2P キャラ選択からスタートの検証（展望項目）

**Status**: 進行中（深夜監視モード・自律継続）
**Date**: 2026-12-16
**Backlog**: GGPO オンライン stage 残課題関連
**Next Action**: VS 2P キャラ選択からの開始検証→試合終了検知→キャラ選択復帰→連続対戦の検証

## 意図 / 背景

ユーザー指示（2026-12-16 深夜監視モード）: 展望項目として「vs2Pキャラ選択からスタート」を進める。

### 背景

1. **VS 2P 経路の到達は実測済**（追加46・2026-12-14）:
   - f3200/f3400 メニューハイライト＝VS 2P（DOWN@3000 の P0 注入がメニュー方向移動として機能）
   - P2（port 1）カーソル操作成立（RAOH→SHIN→REI と P2 方向入力に同期して変化）
   - per-port 独立性確認（1P は KENSHIRO のまま不変・P2 入力は青グリッドのみ動かす）

2. **キャラ選択同期 frame-tagged 再設計は実装・検証済**（追加72・2026-12-15）:
   - Release LTCG 検証 PASS（3条件すべて drift 0・checksum rate 1.0・entry-gate MATCH）
   - 旧 csSync ordering 方式の drift（aligned 724f / 無入力 86f / 非対称 1474f）が frame-tagged 方式で 0 に解消
   - entry-gate: blackout 解除（battle entry）で両 seat hash 交換→MATCH→GGPO 開始

3. **試合終了後の挙動は未検証**:
   - 設計書（ggpo-battle-integration-design.md §7.3）: rematch は新規 session（§128「rematch は新規 session」）
   - 実測（ggpo-hid-controller-test.md）: 「試合終了後自動停止CPU戦」観察—online runner は scene/match/CPU 遷移を日志しない・logs から確認不能
   - post-match 遷移は START 30000/45000 で発火（mc_battle_verify_1・vblank 1100 以降 [MC] ゼロ）

### 検証項目

1. **VS 2P キャラ選択から開始できるか**:
   - 入力同期・frame-tagged 同期・battle entry gate が成立するか
   - drift・checksum 一致で確認

2. **試合終了後の動き**:
   - 試合終了（勝敗確定・試合終了画面・次画面遷移）の検知方法
   - その時点の状態を記録

3. **キャラ選択復帰**:
   - 試合終了検知後に、再度キャラ選択時の動作へ戻せるか
   - 戻す場合の再同期手順と drift・checksum 一致を確認

4. **連続対戦**:
   - キャラ選択→試合→キャラ選択→試合で2試合目以降も成立するか

5. **阻害要因と代替案**:
   - 戻せない場合の阻害要因と代替案（再起動要求、snapshot 再LOAD等）と根拠を記録

### 完了条件

- 「試合終了検知→キャラ選択動作へ復帰」を含める

## 調査結果 / 変更内容

（調査中・記録は後述の「調査結果」節に追記）

## 条件

- 採取・検証は判断待ちにせず自律的に進める
- 主線の測定・build を汚染しない範囲とし、CPU競合を入れる作業は主線の待ちが終わるまで保持
- 同時に検証可能な内容は、.114 事前確認（CPU使用率・録画中でないこと）とソース同一性確認のうえで .114 も使用
- 既定挙動の変更、削除、外部接続の実実施、システム設定変更は行わない
- 実装の既定化は検証PASSと承認後
- Strata は停止しない
- 変更前に現状態をコミットして保全し、対象ファイルだけ明示ステージ
- commit と push は同時、ソース必須
- ドキュメント整合チェックを完了条件に含め、正典入口（AGENTS／backlog／current-task.tsv／todo／reference／runbook／decisions）を検索して同じ作業で整合
- 直せない既知不整合は必要な承認と一緒に報告
- 報告に「完了した件数／総数」と「すべて完了したかどうか」を表示
- 判断待ちには推奨と理由・経緯・条件・数値を付ける

## 調査結果

（後述）

## Verification

（後述）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）