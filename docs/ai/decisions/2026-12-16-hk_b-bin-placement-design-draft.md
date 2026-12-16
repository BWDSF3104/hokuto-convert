# hk_b.bin 配置設計ドラフト（ユーザー承認用・削除・移動は未実施）

**Date**: 2026-12-16 **Status**: ドラフト（承認待ち）。副本の統合・削除は配置設計承認後にまとめて実施（ユーザー承認済み方針）。今夜は副本を削除・移動しない（パッケージへコピーは可）。

**2026-12-16 更新（パッケージ化済）**: package_online.ps1 が `runner_config/settings.ini`（[data] hk_b/require_hk_b ＋ [nat] mode=off・BOM-less・runner の検索パス runner_config/settings.ini 基準に配置）とパッケージ側必須データチェック（`data\hk_b.bin` 不在なら exit 4）を実装。runner 側 C++ 必須チェックは**未実装のまま（設計のみ・下表の推奨維持: 今夜は設計のみ）**。副本の統合・削除は未実施（承認待ち）。

## 現状

- ゲームは `data/hk_b.bin` を読取（guest `\DATA\HK_B.BIN`→cdRoot/data/・CD  syscall 経由）。
- 4 副本が存在し SHA256 content 同一（dup 整理 content 安全・2026-12-16 実測）。実経路は `scratch/extracted/data/hk_b.bin`。
- 副本一覧（実経路・整合は既確認）: `scratch/extracted/data/hk_b.bin`（正）、および pkg_verify／旧 dist 配下の副本。

## settings.ini [data]（設計）

`runner_config/settings.ini`（env>file>default・ps2_settings）に `[data]` セクションを追加（設計案・実装は性能検証後または別ゲート）:
```
[data]
hk_b = data\hk_b.bin
require_hk_b = 1
```
- `hk_b`: 必須データの相対パス（exe 基準・パッケージ内は `data\hk_b.bin`）。
- `require_hk_b`: 1 で起動時必須チェックを有効化。

## パッケージ内配置

- `scratch/dist/<OutName>/data/hk_b.bin`（＋ modules\・icon\・mc0\・mc1\ のフル extracted ツリーを exe 隣に配置）。フラット単独は IOP module load で stall する歴史的既知（pkg_verify 2026-12-11）。
- package_online.ps1 は extracted ツリーをrecurse コピーし `data\hk_b.bin` を同梱（既存動作）。

## 起動時必須データチェック（設計）

- runner 起動時（runtime.initialize前）に `require_hk_b=1` かつ `hk_b` パスが存在しなければ**エラー終了**（stall ではなく明示エラー・ログに不足パス）。
- 現行は未実装（stall で顕在化）。実装は C++ 変更を要するため再ビルドを伴う→スケジュール影響は §副本統合と合わせて判断。

## 副本統合・削除手順（承認後・未実施）

1. 正を `scratch/extracted/data/hk_b.bin` に確定（既確認）。
2. 他の副本は `kilo-safe-remove`（ゴミ箱・可逆）で削除。`Remove-Item` 不可。
3. 削除後、pkg_verify（パッケージ run）で stall しないことを再確認。
4. 削除は配置設計承認＋必須データチェック実装（または stall 既知の受け入れ）の後にまとめて実施。

## 判断待ち

- 必須データチェックの C++ 実装を今夜行うか（再ビルド ~40min・スケジュール圧迫）else 設計のみで次イテレーションか。**推奨: 今夜は設計のみ**（ tonight の外部接続は既存 stall 既知の extracted ツリー配置で成立するため・チェック実装は不要）。