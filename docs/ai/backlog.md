# Backlog

## P0 (Critical)

- [ ] ユーザーの ISO パス受領 → R002/R003/R004/R006 の実測（ハッシュ照合 → 構造解析 → ELF 解析 → 命令対応表 → アセット形式一覧）。参照: `docs/ai/reference/external-input-paths.md`
- [ ] PCSX2 の導入とバージョン記録 → R005 のアドレス実測・R009 の状態保存一致性試験（G4）
- [ ] 方式 D（PCSX2 上ロールバック）を評価対象に含めるかのユーザー承認。参照: `decisions/2026-11-26-provisional-architecture-b-with-gates.md`

## P1 (High Priority)

- [ ] Dustloop「Hokuto No Ken Wiki」のフレームデータ・ヒットボックス取得可否と網羅性の確認（GAME_MECHANICS の数値確定）
- [ ] romhacking hack #6903 v2 の実パッチファイルと作者ブログを取得し、変更箇所の実測値を確定（R008 未完部分）
- [ ] PS2Recomp をビルドし `ps2x_tests` の失敗命令一覧を取得（ISO 不要の部分だけ先に行える）
- [ ] コマンド入力の資料間不一致（グレイヴシュート）を実機/PS2 版で確定

## P2 (Normal Priority)

- [ ] 仕様書記載の assemblergames 開発者スレッドの再検索（URL 破損。`known-issues/KI-20261126-01`）
- [ ] Demul 導入とアーケード版（Atomiswave）の動作確認 → PS2 版との差分観測手順の確定（R007 未完部分）
- [ ] PCSX2-MCP のライセンス・保守状態・現行 PCSX2 との互換確認
- [ ] PSRetrox の LICENSE.md の種類確認（参照実装利用の可否判断）
- [ ] 高画質化 AI 超解像モデルの候補比較（Phase 07 用。GPU 負荷含む）
