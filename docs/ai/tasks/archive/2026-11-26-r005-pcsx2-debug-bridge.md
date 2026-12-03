# R005 PCSX2 デバッグ連携の設計

**Status**: 完了
**Date**: 2026-11-26
**Next Action**: PCSX2 と PCSX2-MCP の実環境導入可否を確認し、観測項目の固定

## 意図 / 背景

原作解析の基準環境は PCSX2。仕様書の前提どおり「PCSX2 の内部メモリを外部から無条件に読める」と仮定せず、公式に利用可能なデバッガー機能・連携インターフェースを調査して連携アダプター（`tools/pcsx2-bridge`）の設計を確定する。

## 調査結果 / 変更内容

### 確定（PCSX2 公式ドキュメント pcsx2.net/docs/advanced/debugger/）

- PCSX2 組み込み Debugger あり。レイアウトは既定で `R5900` と `R3000` の 2 つ（EE と IOP を個別に追える）。
- Memory Search あり（値からのアドレス検索＝体力・ゲージ等の観測点探索に使用可）。breakpoint・レジスタ表示・MIPS ディスアセンブリも UI 経由で利用可。
- したがって「外部から無条件に読める」前提は不要。観測は debugger 経由で成立する。

### 確定（既存の AI 連携ブリッジ）

- `hkmodd/PCSX2-MCP` / `michaaels/PCSX2-MCP`: PCSX2 デバッガーを Model Context Protocol 経由で操作する既存ブリッジ。breakpoint 設定・レジスタ読取・MIPS ディスアセンブル・メモリ検査を AI エージェントから行える。pre-built 配布あり。
- 採用判断: 自前ブリッジを最初から作らず、PCSX2-MCP を先に評価して不足分だけ `tools/pcsx2-bridge` で補う（既存 OSS を先に調査する方針に適合）。ライセンス・保守状態・PCSX2 現行版との互換は未取得（未確認）。

### 原作挙動観測のための項目固定（設計）

| 観測 | 手段 | 状態 |
|---|---|---|
| フレーム単位の入力記録 | PCSX2 pad 入力＋外部記録（自前） | 設計のみ |
| キャラ座標・体力・北斗七星ゲージ | debugger Memory Search でアドレス確定 → 毎フレーム採取 | アドレス未確定 |
| メモリ変化の追跡 | breakpoint + memory read | 設計のみ |
| 技・攻撃処理の関数候補 | 観測点への書き込み元を breakpoint で逆追跡 → ELF 関数へ対応付け | 設計のみ |
| フレーム画像比較 | GS 出力のフレームキャプチャ（`tools/frame-capture`） | 未実装 |

### 未検証のリード（確定扱いしない）

- 公開チートコード由来の候補アドレス: 体力 `0x0035FC9C` 系、北斗七星ゲージ `0x00AAED58` 系（JPPM/チート解説サイト由来）。**実測で確認するまで未確定**。バージョン（通常版/廉価版）で変わる可能性あり。
- PCSX2 の save state（.p2s）から同一入力列で再実行した場合に状態が一致するか（R009 の試験対象）。未検証。
- 本タイトルの PCSX2 動作状況: 国内 wiki の動作報告は「◎」（良好）。PCSX2 公式互換性データベースでの現行版評価は未取得。

## Verification

- 公式ドキュメント `pcsx2.net/docs/advanced/debugger/` を取得し、Debugger のレイアウト（R5900/R3000）と Memory Search の存在を確認。
- `PCSX2-MCP` の存在と機能説明を GitHub 検索で確認（2 リポジトリ）。
- 未実施: PCSX2 実環境での起動・デバッグ操作・アドレス実測（ISO 未受領）。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除（task_manager end 済み）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
