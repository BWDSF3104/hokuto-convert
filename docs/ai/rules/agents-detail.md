# AGENTS.md から移設した詳細（2026-12-26 整理）

AGENTS.md は入口と恒久事項だけに絞り、詳細はここへ移した。内容は移設時点の原文のまま。

### 必須住所と G1 定数

- 必須住所表（gp・ELF segment・game allocator 制御 block／関数・dlmalloc state／関数・sbrk cursor・syscall wrapper・record manager・移植側 heap 上限・初期化順序）: `docs/ai/reference/mandatory-addresses.md`（2026-12-18 本ファイルから移設・内容同一）。
- G1 heap / callback stack 定数（正典）: `kGuestHeapHardLimit = 0x02000000`・`kDefaultGuestHeapEnd = 0x02000000`・`kAsyncCallbackStackFloorLimit = 0x01F00000` — 旧値 `0x01F00000` の heap 終端記述は superseded。数値の単一算出元: `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md`（要求終端・不足量・上限での余裕は同 decision へのみ置く）。技術根拠: `docs/ai/reference/guest-heap-allocator-layout.md`。run 単位の watermark margin や guard 実験 flag は task / backlog 側の状態記録で管理する。

### 候補リストと推奨の判断（記録規律）

- **候補リストの並び順は推奨を意味しない**。最初に書かれている候補が推奨というわけではない。並び順は列挙にすぎず、優先度・推奨として読んではいけない。
- **「推奨」は記録に明示的に「推奨」と書かれているものだけ**。候補はあくまで候補であり、推奨・非推奨の区別は記録に明記する。明記がなければ推奨は存在しないものと扱う。
- **候補を「本命」「推奨」と呼ぶには根拠（証拠・比較・トレードオフ）を記録に示すこと**。根拠なしに候補を推奨として扱わない。
- **判断待ちの候補は「自己判断で実装しない」と明記し、ユーザー判断を仰ぐ**。候補の並び順だけで判断しない。
- （由来: 2026-12-10 に列挙先頭の候補を本命と読み違え — 訂正済み。本節は再発防止の恒久ルール。）

### R004 dispatch candidate loop の恒久運用

- 状況によって変わる blocker / run status / candidate 数 / 直近 audit 値は本ファイルへ転記しない。現在作業は current-task、未解決は backlog、candidate loop 詳細は §「続行手順」の正典参照。
- local PC はクラッシュ / dispatch 調査と candidate loop だけ。FPS 調査は local runner 禁止で、必ず `.114` remote job で処理する（例外: 新規性能調査 perf-investigation（2026-12-15）のみ `.104` local — ユーザー決定・詳細 `docs/ai/decisions/2026-12-15-perf-investigation-location-dot104.md`）。クラッシュ側と FPS 側は並行で進め、`.114` を待機させない。local `ps2EntryRunner.exe` は同時に 1 本だけ。
- 速度判定 / GGPO 確認 / 本番形式 run の既定 exe = `scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe`（VS 2022 Release + LTCG/AVX2/fp:fast・正典 wrapper `tools/build/vs_main_release_ltcg.ps1`・= .114 unified-buildonly recipe・2026-12-14 ユーザー指示）。jump-in 単点サイクルは従来どおり ninja dev LTO OFF ツリー（`scratch/build/PS2Recomp_unified_dev_noltcg_ninja`）— **dev exe は性能比較禁止**（2026-12-01 rule・online wrapper の release-exe gate が dev/Custom/no-LTCG exe を `-DevExe` 明示なしで開始前ブロック）。`scratch/build/PS2Recomp`（旧 VS ツリー）と `PS2Recomp_release_pdb` は legacy。build 素性 = `build-manifests/` + `tools/build/source_manifest.py`（exe 隣 sidecar manifest・run header は `tools/run/run_log_header.ps1`）。
- dispatch / GS の作業場所: `scratch/vendor_unified` に統一（統合前の「FPS source / クラッシュ側分離」方針はツリー統合により廃止）。dispatch 改善は R004 candidate evidence overlay 限定で、静的 / Ghidra 候補の一括 apply は禁止。当面は hybrid static + runtime register。
- candidate runner fast env は local dispatch candidate loop 既定として heap / sched / state diag のみ。PERF_LOG / GS_STATS / full diagnostic は FPS・GS・heap 原因解析の個別 run だけ。
- hybrid batch 評価は registration correctness / execution confirmation / runtime stability を分離する。DETERMINISTIC は candidate が実際に呼ばれた保証ではない。当面は A 候補 1 件を基本にし、B/C 候補は同一 dispatch 系統の根拠があるときだけ 1〜3 件添える。
- 実行中 runner / build を理由なく停止しない。完了判定は status だけでなく log 末尾と成果物の更新日時・サイズを併せて見る。
- **ビルドの完了を同期で待たない**: `background_build.ps1 start` で起動したら、その場でターンを終えるか無依存の作業に進む — blocking wait（`Wait-Process`・`Start-Sleep`）と `.status` ポーリングは禁止。通知待ちの間に進める並行作業の具体例: Memory Bank の記録・Status 更新、ログとコードの解析、次工程の脚本・計測準備、ドキュメント整合維持、ツール/プラグイン保守（stale 通知対策など）、ビルドと競合しない reference 読解。ビルド対象ソース・生成物・build directory は変更・削除しない。完了は `bg-build-notify` の通知で受け、通知の state（exit:0）・elapsed・ログパスを確認し、exe の更新時刻・サイズとログ末尾で完了を実確認してから次工程へ進む。
- 低 FPS 制約: GS raster 律速が主因候補。GS 実処理・DMA/GIF/VIF・frame buffer 診断を無効化して FPS を稼ぐ方針は取らない。
- FPS 線は決着済み（歴史的方針）。FPS 作業を再開する際は `docs/ai/decisions/2026-12-01-main-gs-diagnostics-step1-nonimpedance-validation.md` と `docs/ai/reference/ps2-performance-baseline.md` の main integration admission 規則（nonimpedance gate 等）に従う。
- Snapshot 運用: `scratch/vendor_unified` を編集元、main snapshot を正典とし、snapshot 出力先だけへ恒久物を置かない。Runner watch 正典 rule: `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`。WinDbg が必要な場合は `docs/ai/reference/windbg-ps2recomp-crash-analysis.md`。
- 長時間ジョブ投入は turn を保持せず、local は terminal `.status` / milestone / `bg-build-notify` / ntfy で拾う。normal／remote とも自動切り離し既定（2026-12-23: 専用フォルダ `\Kilo\BackgroundBuild\` の on-demand スケジュールタスク・完了後自動削除・起動出力に待機指示を提示。remote 非 `-Detached` の同期待ちポーリング経路は廃止、`-Detached` は互換のみ。詳細: `docs/ai/reference/job-launch-detach-impact-2026-12-23.md`）。`background_build.ps1 start`（-Command で remote launcher を包む）形を正典として維持する。同期は build 系統 profile でジョブ（worker）側が自動実施、run-only は非同期。`-SyncVendorFps` 引数は実スクリプトに存在しない（2026-12-10 訂正）。wakeup は想定最大＋余裕の保険を 1 本だけ持つ。FPS gate run は通知原則の例外: run 中に remote status/log を能動確認し、前回壁の通過証跡と perf サンプル十分がそろった時点で remote stop する。
- ntfy はランナー開始時と画面確認依頼時に `kilo-ntfy-send` を Priority 3 で明示的に使う。自動送信や重複抑制ロジックを build / remote スクリプトへ組み込まない。ランナースクリプト内のntfyは既定で送らず、明示的に有効化した場合だけ送る（2026-12-25 ユーザー決定）。詳細 topic 解決順序は R004 正典参照。

### jump-in 欠落系統の標準手順（要点）

単点サイクル手順／env 固定 5 変数／前進判定／候補状態表の正典は `docs/ai/reference/r004-jump-in-gap-loop.md`。

- 止点の分類が先: 未登録 target への self-jump spin / semaphore wait / loop に分類してから修正に入る（根拠は採取ダンプ diff と `[guest-branch:missing-target]` ログ）。候補の列挙は静的にまとめてよい。優先順位は runtime 証拠 > refs 多数 > 隣接登録行。
- テーブル追加は常に 1 件ずつ（1 件追加 → 増分ビルド → 検証 run）。後退したら 1 件取り消し、棄却理由を候補状態表へ記録して次へ進む。一括再生成・一括登録は禁止 — 例外は return stub 型のみ（形状条件・退行時の二分探索: `docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md`）。
- 判断ゲート: jump-in 登録のテーブル行追加は本タスク範囲内で 1 件ごとのユーザー判断を不要。それ以外（wait 機構・IOP 側・入力・FPS 変更など）は単点変更案として報告しユーザー判断を仰ぐ。

### 正典コマンド

```text
# jump-in cycle incremental build
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug>_build -Command "pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch

# full env capture runner for main jump-in cycle
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug>_run -Command 'pwsh -NoProfile -File tools/analysis/r004/main_run_capture_fullenv.ps1 -DumpDir scratch/<dump_dir>' -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch

# FPS remote submit (launch only; do not hold turn — background_build.ps1 start 等で即座に制御が戻る形に包み、
# launcher を agent フォアグラウンドで直呼びしない（2026-12-05 事例）。下行は -Command で包む内部コマンド。
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug <slug> -Profile <profile> -Detached

# harvest / state compare / audit / apply
python tools/r004/r004_harvest_run_targets.py --log scratch/<slug>_run.log --out scratch/r004_candidates_<slug>.txt --generated-dir scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated --register scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp
python tools/analysis/r011_state_hash_compare.py scratch/<prev>_run.log scratch/<slug>_run.log
python tools/r004/audit_register_symbols.py --candidate scratch/r004_candidates_<slug>.txt
python tools/r004/pipeline/r004_apply_dispatch_entries_v2.py scratch/r004_candidates_<slug>.txt --apply
python tools/analysis/agents_pointer_check.py

# heavy build (Strata stop/build/restore automatic; never stop Strata manually)
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_heavy.ps1" start <slug>_build -Command "<build command>" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch

# Strata 隔離 run（build+run 統合入口・三層構成: heavy_build_run + ps2_build + launch_runner）
# 詳細: docs/ai/rules/script-toolification-rule.md。-ConfigName は明示必須（worker 文脈の auto-detect 不可 reliance）。
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\heavy_build_run.ps1" -Slug <slug> -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -ConfigName <strata config 名> -SkipBuild -RunnerScript tools/run/launch_runner.ps1 -RunnerArgumentsJson '<json>'
```

## 静的解析環境（補足）

- 導入済み（バージョン・置き場所詳細は reference）: Ghidra + Eclipse Temurin JDK + ghidra-emotionengine-reloaded。置き場所は `S:\AppS\Ghidra_PS2`（プロジェクト外）。使い方・実測制約・MCP 判断は `docs/ai/reference/ghidra-ee-environment.md` 1 本。
- 対象 ELF（`scratch/extracted/SLPM_666.60`）は読み取り専用。Ghidra の解析結果・プロジェクト・報告は Ghidra 側置き場に置き、リポジトリへコミットしない。
- 既存 PS2Recomp 環境と生成 C++ は Ghidra 側から変更しない。Ghidra は補完であり置換ではない。
- Ghidra の出力は推定として扱い、命令・アドレス・参照関係との照合を経てから確定扱いにする。特に syscall 名・関数境界・decompiler の変数名は単独で正解としない。
- **脚本管理**: 使い捨ては `docs/ai/tmp/`、長期利用スクリプト（ジョブ投入・投入前検証・画面確認ゲート・再生成等）は `tools/` 配下の正規置き場＋自動テスト。tmp脚本を長期利用し続けない。ジョブ投入前機械検証（パス長・必要ファイル・ビルド環境・ソース一覧・脚本パース・生成物と手書きコードの同一コミット由来）でfail-fast。画面確認はメニュー・バトル中・最終フレーム＋ロールバック前後を既定とし、checksum一致だけで正常としない。

