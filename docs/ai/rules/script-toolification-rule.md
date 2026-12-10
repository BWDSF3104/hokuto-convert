# スクリプト ツール化ルール（正典）

出所: ユーザー指示 2026-12-10（「ツール化の原則はヘビーだけの話ではない」— すべてのスクリプト・ツールに適用）。

## 原則

1. **ツール化**: スクリプトは正規ツールとして作り込む（パラメータ・エラー処理・ドキュメントを整える）使用前に完成させる。tmp（`docs/ai/tmp/`）に置いたまま使用しない。
2. **配置**: 用途・種類に応じた正規の置き場に配置する（プロジェクト固有ツール → プロジェクト `tools/` 配下、共通運用ツール → `Common_Operations/scripts/` 等）。tmp に残さない。
3. **汎用性**: 特定の用途に特化しない汎用的な形にする。用途固有の内容（セッションのパラメータ・exe パス・peer・ログ接頭辞等）は直書きせず、パラメータとして渡せる形にする。
4. **今後の適用**: 今後のスクリプト作成・整理すべてに上記を適用する。

## 既存 tmp スクリプトの扱い

- `docs/ai/tmp/` の既存診断スクリプトは gitignore 対象のスクラッチである。再使用する場合、このルールに従ってツール化・正規配置してから使う。
- 一括のツール化は別タスクとする（再使用前都度でも可。いずれも「tmp のまま使用しない」は即時適用）。

## 反映状況（2026-12-10）

- 統合ヘビー実行（Common_Operations・汎用オーケストレータ）: `scripts/heavy_build_run.ps1` — Strata 停止→（任意ビルド）→ラン→Strata 復旧。Strata ロジックは `background_build_heavy.ps1` の `start` 委任で再利用（書き直さない）。ビルド/ランナースクリプトのパスと引数 JSON（単一経路・hashtable は `pwsh -File` 越えで壊れるため使わない）はパラメータ受け。`-ConfigName` は明示必須（scheduled-task worker 文脈での auto-detect スキャン失敗への対策）。
- プロジェクトビルドツール: `HokutoConvert/tools/build/ps2_build.ps1` — 汎用 cmake/ninja ラッパー（Mode build/configure・BuildDir/SourceDir/Target/Parallel/Defines パラメータ）。
- プロジェクトランナースクリプト: `HokutoConvert/tools/run/launch_runner.ps1` — 汎用ランチャー（ExePath/Arguments/Environment/TimeoutMs/LogPrefix/WorkingDirectory/LogDirectory パラメータ・exit コード伝播）。
- 旧 `HokutoConvert/tools/ggpo/ggpo_live_seat1_launcher.ps1` は削除（GGPO 特化のため上記三層構成へ置換）。
- GGPO ライブ seat の harness（`tools/ggpo/ggpo_session_live_seat.ps1`）は .114 relay profile が参照するため据え置き（プロジェクト固有の GGPO 検証資産。汎用ツールの置き換える対象ではない）。