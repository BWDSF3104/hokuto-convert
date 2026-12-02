# Ninja ジェネレータによるビルド系統の新設とベンチマーク 報告（2026-12-02）

- タスク: `docs/ai/tasks/2026-12-02-ninja-build-line.md`
- ブランチ: `experiment/r010-callback-stack-isolation`
- 対象ビルドディレクトリ: `scratch/build/PS2Recomp_review_dev_noltcg_ninja`（VS 系統 `scratch/build/PS2Recomp_review_dev_noltcg` は未変更）

## 完了状況

6/6 項目完了。ただし項目5の計測の一部（同時 cl 数・ピークメモリ）は build_3 本番では未測定で、ユーザー承認済みの確定方針どおり build_3 実績を正式値とし、内訳の一部は停止済み build4 の部分サンプルとして区別して記録する。

| 項目 | 結果 |
|---|---|
| 1 保全コミット | 完了（ad31d67 ほか） |
| 2 Ninja の用意と起動方法 | 完了（VS BuildTools 同梱 ninja を使用、wrapper 2 本を git 追跡で恒久化） |
| 3 Ninja 系統の新設 | 完了（同一構成・増分再開可能な build tree） |
| 4 等価性 | 完了（run4 で PASS、下記） |
| 5 ベンチマーク | 完了（正式値は build_3 実績。cl 数・メモリは build4 部分サンプル併記） |
| 6 報告 | 本ファイル（commit・push 実施） |

## Ninja の配置場所と起動方法

- ninja.exe は Visual Studio Build Tools 同梱品を使用（公式リリースの追加取得は不要と判断）。
  実パス: `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe`
- MSVC 環境初期化は両 wrapper 内で行う。恒久スクリプト（git 追跡）:
  - configure: `tools/analysis/r004/ninja_review_dev_noltcg_configure.ps1`
    - `Launch-VsDevShell.ps1 -Arch amd64` を適用後、`cmake -S scratch/vendor_review/PS2Recomp -B scratch/build/PS2Recomp_review_dev_noltcg_ninja -G Ninja` を実行。
    - 単一構成ジェネレータのため `-DCMAKE_BUILD_TYPE=Custom` とフラグを明示指定: `/O2 /Ob2 /DNDEBUG`、`/INCREMENTAL:NO`、`PS2X_ENABLE_LTO=OFF`、`PS2X_ENABLE_RUNNER_UNITY_BUILD=ON`（batch 32）ほか現行開発ビルド構成。
  - build/probe/run: `tools/analysis/r004/ninja_review_dev_noltcg.ps1`
    - `cmd.exe /c "call vcvars64.bat && cmake --build <BuildDir> --target ps2EntryRunner --parallel <N>"`（既定 N=8）。
    - `-Mode probe`（`PS2X_BOOT_PROBE`）・`-Mode run`（`PS2X_CALLBACK_STACK_DIAG=1`・`PS2X_R004_DIAG_STOP=1`）。EXE 実体は `<BuildDir>/ps2xRuntime/ps2EntryRunner.exe`（パス修正は commit 817f363）。
- heavy 起動の実例（build_3 のログ先頭に記録された起動コマンド）:
  `pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start ninja_review_dev_noltcg_build_3 -Command "pwsh -NoProfile -File tools/analysis/r004/ninja_review_dev_noltcg.ps1 -Mode build -Parallel 8" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch`

## 等価性確認の結果

- build_3: exit:0 → `ps2EntryRunner.exe` 99,109,376 bytes（`scratch/build/PS2Recomp_review_dev_noltcg_ninja/ps2xRuntime/`、更新 2026-12-02 13:56:58）。
- 起動プローブ: ELF load・entry `0x100008`・IRX load まで到達（run3/run4 ログで確認）。
- run3（build 直後の通し実行）: exit:0、tick=2 で停止、terminal blocker `0x11F570`（`[r004:diag] scheduler-collect-complete last_pc=0x11f570`）、`Game thread returned. PC=0x11f570 RA=0x120220`、`sp=0x1fefe40`、`gp=0x304070`。
- run4（修正済み wrapper 経由・build_3 既存 EXE の通し実行1回・等価性確認の正式実施）: bg-build-notify `exit:0`・elapsed 3秒。terminal blocker・pc/ra/sp/gp・`[r010:heap-callback-summary]`（heapLimit=0x2000000 / callbackTop=0x1fdc000）まで run3 と同一。EXE の更新日時・サイズが無変更のまま（再ビルドなしを実測確認）。
- VS 系統除外ビルド基準（`reports/2026-12-01-review-noltcg-exclusion-report.md`）との比較: terminal blocker `0x11F570`、vblank=2 停止、pc/ra/sp/gp 一致。差異なし。
- 判定: 等価性は PASS。判定は状態フィールド（exit code・`scheduler-collect-complete` の last_pc・terminal blocker・pc/ra/sp/gp・heap summary）で行った。run4 と run3 のログ行差分 70 行は IOP モジュール読み込みログ（`[SIF module]` / `[ps2xIOP]`）の行順入れ替わりだけであり、スレッド競合による出力順序の揺れである（ユーザー確認済みの切り分け）。行単位の完全一致は等価性の条件にしない。run1/run2 の失敗は wrapper の EXE パス不一致のみ（commit 817f363 で解消済み）で、ビルド成果物の問題ではない。

## ベンチマーク結果と Visual Studio 系統との比較

正式値（build_3、ユーザー承認済みの確定方針によりこの実績を採用）:

- 総所要: cycle_start 2026-12-02 11:56:21 → exit:0 13:57:56 = 2時間01分35秒。7148 ターゲットのフルビルド（`[1/7148] Creating directories for 'ffmpeg_external'` から、第三方 DLL 配置 13:57 までを含む）。
- 並列数: `-Parallel 8`（ログ先頭の起動コマンドに記録）。
- コンパイル相の個別所要: 未確認（Ninja のログにタイムスタンプが無く、ビルドログから相分離できない。成果物タイムラインからは imgui.lib 11:57:50・ps2_runtime.lib 11:58:22 → EXE link 13:56:58 の順序のみ確認）。
- 同時 cl 数・ピークメモリ（build_3 本番）: 未測定。
  参考（停止済み build4 の部分サンプル・同一 wrapper/構成・`sample_build_processes.ps1`・10秒間隔 14:06:07〜15:17:34、ビルドは 14:20 停止時点で `[2568/7148]` まで）: 同時 cl ピーク 8・cl 合計メモリピーク 2055.1 MB・単一 cl ピーク 1038.8 MB。

比較（同一構成の除外ビルド）:

| 系統 | 重サイクル | 備考 |
|---|---|---|
| Visual Studio（MSBuild・cl 直列1個） | 5時間04分17秒（2026-12-01 22:19:29 → 2026-12-02 03:22:37） | 基準 |
| Ninja build_3 | 2時間01分35秒 | 上記 |

Ninja は VS 基準の約40%（約2.5倍速）。

補足（確認事項の区別）:
- `PS2X_ENABLE_SCCACHE` は ON だが sccache は未インストール（`where.exe sccache` が空）。コンパイラランチャーは使われていない（ビルドログに cl 直接起動が観測）。build_3 の構成・フラグは現行開発ビルドと一致するよう configure wrapper で明示設定済み（項目3の構成記録および configure スクリプトで確認）。

## Stage 3 項目5へこの Ninja 系統を使ってよいかの所見

使ってよい。推奨する。判断材料:

1. 等価性: 停止地点（terminal blocker・レジスタ・heap summary）が VS 系統除外ビルド基準と完全一致。ビルド系統 differences は挙動に現れていない。
2. 速度: フルサイクルが VS 基準の約40%。grouped 適用後の増分ビルドはさらに短縮が見込まれる（混在 build tree の既存 .obj を増分で再利用でき、実測で Ninja は build4 の部分成果物から増分再開可能な状態を維持している）。
3. 恒久化済み: configure/build wrapper が git 追跡で再利用可能。既存 VS 系統・既存プロファイルには一切手を入れていない（新設は別枠追加の規約どおり）。
4. 注意点: 次回以降の heavy ビルドでは metrics sampler を並走させ、同時 cl 数・ピークメモリを本番実績として直接取るべき（build_3 では未測定）。比較ゲートが想定外の落ち方をした場合は、同じ分割ソースを VS 系統で1回だけクロスチェックして原因を切り分ける方針（ユーザー承認済み）を守る。

## 経緯の記録

- `ninja_review_dev_noltcg_build4`（metrics 採集目的の再ビルド）は 2026-12-02 14:20 のユーザー判断で停止（notify-done `stopped`・失敗ではない）。以後のベンチマーク正式値は build_3 実績とし、build4 のサンプルデータは上の参考値としてのみ使用した。
- `scratch/build/PS2Recomp_review_dev_noltcg_ninja` には build_3 の完成 EXE と build4 の部分コンパイル成果物が混在したまま保全している（削除禁止・増分再開可能）。
