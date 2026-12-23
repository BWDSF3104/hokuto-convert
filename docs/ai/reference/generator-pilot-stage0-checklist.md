# 生成器 pilot 段 0（対象関数集合の段階追加仕組み）の実装前チェックリスト（2026-12-23・**実装済み・空集合検証未通過**（task §6.185・2026-12-23・nested `ee3187b`・タグ `stage0-implemented`（`5411a3e`）））

`generator-pilot-workplan.md` の段 0。対象関数集合の仕組みを実装する前のチェックリスト。完了条件は「対象集合が空のとき全量再生成の差分が 0 件」である。

## 変更ファイル（実ソース照合済み・2026-12-23）

- `scratch/vendor_unified/PS2Recomp/ps2xRecomp/include/ps2recomp/types.h:187`: `RecompilerConfig`（`:176`）に `std::vector<std::string> shadowTargetFunctions` を追加（`skipFunctions` と同型・既定は空）。
- `scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/config_manager.cpp:98-105`／`:298`: TOML キー `shadowTargets` の読み書き（`loadConfig` の general 優先・data フォールバック、`saveConfig` の `general["shadowTargets"]`）。
- `scratch/vendor_unified/PS2Recomp/ps2xRecomp/include/ps2recomp/code_generator.h:62` 付近／`:69` 付近: `CodeGenerator` に `setShadowTargetFunctions`・`isShadowTarget(functionName)` と `m_shadowTargets`（`unordered_set`）。
- `scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/code_generator.cpp:285`: `generateFunction` の先頭で `isShadowTarget` を 1 か所だけ評価し、発行ループは変更しない。
- `scratch/vendor_unified/PS2Recomp/ps2xRecomp/include/ps2recomp/Emitters/function_emitter.h:16-22`: `setShadowTarget(bool)` と `m_shadowTarget`（発行は不変・記録のみ）。
- `scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/ps2_recompiler.cpp:905`／`:1051-1052`: `shadowTargets` の selector 解析・重複／未知 ID は throw（fail-closed）、`setShadowTargetFunctions` を接続。

疑似 diff は `generator-pilot-stage0-pseudo-diff.md`（実ソース照合済み・**適用済み**（task §6.185））。

## 検証コマンド（空対象時差分 0 の確認手順）

1. 生成器をビルドして全量再生成する（同一入力 ELF・`config.toml` に `shadowTargets` を書かない）。
2. 再生成先と現行 live を `python tools/analysis/generated_equiv_gate.py <再生成先> scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated` で検査する。ハードゲート違反 0 件・count drift 0 が合格。
3. 手順 1〜2 を **連続 2 回**繰り返し、両回とも差分 0 を確認する。
4. smoke compile（空対象時）: `pwsh -NoProfile -File docs/ai/tmp/smoke_compile_part.ps1 -Part 007`。
5. dev precheck: `background_build.ps1 start gen_stage0_devprecheck -Command "pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build"`（開始メッセージの指示どおり status は 1 回だけ確認し、完了は通知で受ける）。
6. judge 枠は差分 0 確認用に 1 回のみ使う（`unified-release-ltcg-judge-114`）。
7. 設定の fail-closed を確認する: 重複・未知 ID の `shadowTargets` でエラー終了すること。

## 合格条件（段 0 強化・外部レビュー反映）

- **空対象時は旧発行経路を完全維持する**: 対象関数集合が空のとき、全量再生成の出力が現行 live（後段変換適用済み）と `generated_equiv_gate.py` のハードゲートで一致する（差分 0 件・count drift 0）。**連続 2 回の再現**を確認する（同一入力 ELF から 2 回再生成し、両回とも差分 0 件であること）。
- **設定は fail-closed**: 存在しない関数 ID・重複・読み込み失敗はエラーとして処理し、既定は空集合。設定ファイルの読み込みに失敗した場合は現行発行のまま継続せずエラー終了する。
- **1 パス目は読み取り専用**: 対象関数集合の判定は読み取り専用で行い、旧発行状態を変更しない（発行モードの切り替えは 2 パス目以降）。
- `config_manager` の `shadowTargets` 読み書きが `skipFunctions` と同型に動作すること（設定ファイルに `shadowTargets = ["sub_001D64B0_0x1d64b0"]` を書くと `RecompilerConfig.shadowTargetFunctions` に格納される）。
- 生成器変更が `ps2xRecomp` の他機能に波及しないこと（`ps2xRecomp` のビルドが通る）。

## 注意

- 段 0 のみでは生成物は変わらないため、judge 枠は差分 0 の確認用に 1 回だけ使う（`generator-pilot-workplan.md` の段 0）。
- 対象関数集合の設定は env 変数ではなく設定ファイル（`config.toml`）で管理する（`generator-pilot-undefined-decisions.md` の既定案）。

## 検証結果（2026-12-23・帰属確定・受入基準訂正後 PASS・judge 待ち）

- dev precheck `stage0_recomp_precheck`: **exit:0**（unity オブジェクト生成＋リンク）。
- 全量再生成: 出力一式は書き出されるが、レポート区切り記号の直後で `rc=-1073741819`（0xC0000005）で終了し `Recompilation completed successfully` に到達しない。完全復元したベースライン `3cca0f8` でも 3 回連続で再現したため、段 0 非起因の既存・非決定的なクラッシュと判定（原因未特定・疑い: `RecompilerReporter::printSummary`／`PS2Recompiler` 終了処理）。nested HEAD は段 0 版へ復元済み（`ee3187b`）。
- 等価性ゲート（段 0 最終再生成物を `docs/ai/tmp/split_parts.py` で 17 パートに分割し `tools/analysis/generated_equiv_gate.py` で検査）: functions 5599=5599・noinline 1767=1767・checkpoint_due 34808=34808 は一致するが、cases **67312 vs 68251（−939）**・direct_calls **+1**・未説明差分 **166 件**（再入ケース欠落が多数）で **FAIL**。段 0 起因か genproof 設定（`docs/ai/tmp/genproof_config.toml`・単一ファイル出力・`output_worker_threads=1`）対 live 生成設定の差かは未判定。
- **差分帰属確定（2026-12-23 再開セッション）**: 同一設定（`genproof_config.toml`・出力先のみ変更）でベースライン `3cca0f8` と段 0 版（`ee3187b`）を両方全量再生成したところ、combined／header／register／stubs は **SHA256 バイト同一**（`ps2_recompiled_functions.cpp` = `F2C65921…`）で、split 後の等価性ゲートも **PASS**（全デルタ 0）。両者とも live に対しては同一の FAIL（cases −939・direct_calls +1・未説明差分 166 件）になるため、live 比較の差分は段 0 非起因。
- live 設定への寄せ: live 生成設定は `tools/analysis/config/ps2recomp_analyzer_skip.toml`（`entry_points` 含む）であることを特定（欠落ケース `0x1018d8u` 等がヒントと一致）。段 0 版で同設定（出力先のみ変更）で再生成した結果は live に対して cases −940・未説明差分 163 件で依然 FAIL だが、これは設定差ではなく生成器世代差（live は 12/22 17:49 の中間 HEAD 生成物）と判定する。段 0 受入基準は「同一設定でベースラインとバイト同一」に訂正する（live ゲートはベースラインでも落ちるため段 0 の合格判定には使えない）。
- **連続 2 回**: live 設定（analyzer_skip）で段 0 版を 2 回再生成し、両回とも combined の SHA256 が同一（`D1FE7F6E65F7327630D84DA547FD28EBDD6B075CB33F52EBB57DCBABC302764D`・117,160,443 bytes）。
- smoke compile: `stage0_smoke_007`（part_007）**exit:0 PASS**。
- judge: `stage0_judge_114`（`unified-release-ltcg-judge-114`・.114 ホストゲート PASS: CPU 1%・録画なし・空き 26,701MB・次回録画 402 分後）投入済み・完了待ち。judge PASS 後に段 1 へ進む。
