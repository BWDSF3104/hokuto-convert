# 投入前検証（prelaunch verification）恒常手順

由来: 2026-12-21 の連続失敗（Phase 3+4 timing 版 transform のビルド不可・PGO `/PROFILE` の LNK4056・stale CMakeCache・トレーニング exe パス誤り）。ビルド／run の投入前に、以下を必ず実施する。確認はログ末尾と終了コードだけでなく、成果物の更新日時・サイズ・manifest 整合まで行う（AGENTS.md「ビルドの完了を同期で待たない」節と併用）。

機械検証の自動化（パス長・必要ファイル・ビルド環境・ソース一覧・脚本パース・同一コミット由来）と脚本の置き場／テスト規則は `docs/ai/rules/script-management-and-prelaunch-check.md`（恒常ルール・`tools/build/prelaunch_check.ps1`）。本ファイルの手動確認項目と併用する。

## ビルド投入前（.114 remote / .104 local 共通）

1. **nested クリーン確認**: `git -C scratch/vendor_unified/PS2Recomp status --short --untracked-files=no` が空であること（tracked 変更なし）。生成 parts は gitignore 対象のため、差し替え時は生成ハッシュを明示記録する。
2. **生成 parts の素性確認**: `python docs/ai/tmp/local_gen_hash.py <generated_dir>` で aggregate_sha256 を取り、投入 slug の記録（タスクファイル）と一致させる。transform 適用後は `check_transform_vs_table.py`（timing 版はパターン不一致のため件数で代替: `eeCheckpointDue(8u)` 件数と変換件数の一致）で検証する。
3. **フラグ実効値の確認**: ビルド脚本の `-LinkerFlagsRelease`／プロファイルの `configureCommand` に、意図したフラグが含まれ、かつ誤った形（例: PGO の `/PROFILE:<path>`・旧 Performance Tools 用で引数なし）がないこと。PGO は gen=`/GENPROFILE:PGD=<file>.pgd`・use=`/USEPROFILE:<file>.pgc` のみ。
4. **stale CMakeCache の回避**: `-Mode build` は `CMakeCache.txt` 存在時は configure をスキップする。フラグ変更時はビルドディレクトリを除去してから投入するか、明示的に `-Mode configure` を先行させる。
5. **.114 ゲート**: `background_build_remote.ps1 -Detached` の precheck-114 が PASS であること（録画稼働時は投入しない・.104 フォールバックを検討）。

## run 投入前

1. **exe パス実在確認**: スクリプト内の `-ExePath` が実在ファイルで、manifest（`ps2EntryRunner.manifest.json`）の `vendor.head`・`generated.aggregate_sha256`・`exe.size`／`mtime` と一致すること（`docs/ai/tmp/perf_*_run.ps1` の manifest 照合パターンを踏襲）。
2. **レシピ固定**: 比較 arm は同一レシピ（入力スクリプト・`StateLoadAt`・`TargetFrames`・env）でなければ比較しない（§6.83: レシピ差が frame-2 乖離の単一原因だった）。
3. **並行ビルド禁止**: perf run 中は .104 で重いビルド（dev precheck 等）を並行しない（`baseline_remeasure_3` の異常 run は並行 precheck の汚染と判定・§6.84）。

## 完了確認

終了コードだけで済ませず、ログ末尾＋成果物の更新日時・サイズ＋manifest（vendor head・generated hash・flagcheck）まで確認してから次工程へ進む。失敗時は remote build.log（`\\192.168.2.114\Build\jobs\<slug>\build.log`）の `error C`／`error LNK` を実査してから再投入する。
