# 引き継ぎ文: 生成器 pilot 段 0 の空集合検証（2026-12-23）

## 1. 目的

PS2Recomp 生成器のローカライズ（ctx を境界インターフェースに残し、実行時状態をローカル／SSA 値化する）で、ロールバック深度 4〜8 を 16.67 ms 予算内に収める。現行の唯一の主線は生成器 pilot 段 0（対象関数集合の仕組みのみ・発行経路不変）の空集合検証であり、段 0 が「空集合で差分 0・連続 2 回」を満たすまで段 1 へ進まない。単関数・cluster pilot は停止済み。

## 2. 背景

- 2026-12-23 戦略切り替え（`docs/ai/decisions/2026-12-23-strategy-pivot-localized-state.md`・ユーザー指示）: post-transform 蓄積を撤回し、主線を「load 診断 probe → hot cluster 再測定 → 生成器レベル pilot」に変更。ctx は境界インターフェースとして維持し、状態は実行中のみローカライズして境界で実体化する。
- 2026-12-23 14:55 ユーザー指示（msg-queue `20261223-145538-stage0-start-autonomous-20261223.md`）: 「段0実装を開始すること。以後は判断待ちにならない限り、検証で問題なければ自律的に進めること。」段 0 の実装承認はこの指示。
- 2026-12-23 ユーザー指示（恒常・`AGENTS.md`「自律運用」）: 指示待ちで止まらない／ジョブ完了後は記録・判定・次の投入まで自律／診断 run・調査・実測は確認なしに自律／止まるのは真の判断点のみ（mainline 統合・設計確定・アーキテクチャ／範囲／性能予算変更・モジュール規模の新規実装・稼働中ツール再起動・ツール新規インストール）／報告は 1 回で次に進めるだけ完全にする。
- 2026-12-23 ユーザー指示: スリープ禁止（呼び出し側の `Start-Sleep`／`Wait-Process`／`.status` ポーリング／完了待ちループを禁止。開始メッセージで強制）。
- 2026-12-23 ユーザー指示（ジョブログ通知の lost 重複修正）: 15:41・15:51 の両ジョブで完了前に `lost` が届いた指摘。修正は global config 側まで実施済みだが稼働中サーバ未ロードで、未配送エントリが残っている（§4・§7 参照）。
- 2026-12-23 の前段: harness mismatch の対照切り分け（§6.183・両者とも `first_mismatch_frame=3683` で既存乖離と確定）、harness 終端への dump probe 追加（nested `3cca0f8`）、Frames 1200 perfc で exclusive share ゲート判定 STOP（§6.184・適格 2 件合計 97.1µs＜400µs）。

## 3. 決定済み事項

後で覆すと事故になるものは「覆すな」と明記する。

- **単関数 pilot は STOP、cluster pilot は却下、全面移行の一括実施は禁止**（task §6.184・`docs/ai/reference/cluster-investigation-verdict.md`・2026-12-23）。覆すな。段 0 の空集合検証が通るまで段 1 以降も開始しない。
- **判定基準は新 judge 基準のみ**（`docs/ai/reference/judge-criteria-redesign-2026-12-23.md`・2026-12-23・2 回レビュー反映済み）: exclusive-share ゲート（400µs 停止・50% 仮定で 800〜1,000µs）、Net Benefit（exclusive × reducible fraction − materialize 回数 × 単価 − call 回数 × 単価 − spill コスト）、境界 A/B/C の 3 層検証（静的・境界単体・統合）、pilot 成功は step p50 絶対 −400µs 以上（10% は参考のみ）・p95 悪化 >100µs は失敗・depth 4/8 burst は直接実測（p50 加算禁止）。等価性・決定論・battle 成立は維持条件であって合格の十分条件ではない。測定 probe は軽量チェック、生成物切替・既定化・pilot 判定はフル judge。
- **depth モデルは (D+1) 式**（2026-12-23・第 2 回レビューで復元）: (a) `(D+1) × (step + save) ≤ 16,670µs`（load 除外）／(b) `load + (D+1) × (step + save) ≤ 16,670µs`（load 含む）。D はロールバック深度（D 回の再実行＋現フレーム）。harness burst は `load + D × (step + save)` を測るためモデル接続は 1 段ずれる。覆すな。
- **現行実測**（live 生成物 `c2020f65…`・judge 世代）: step p50 4,183µs・save ~194µs（iop delta 既定 ON）・load p50 3,900µs。depth 4 残差: model (a) −1,043µs／model (b) −1,823µs。depth 8 不足 2,525〜2,958µs（`docs/ai/reference/depth-budget-table.md`）。
- **load 削減の scan 型部分上書きは却下**（§6.179）。残る経路は save 側 dirty リスト＋健全性チェック＋全量フォールバック（`PS2X_LOAD_DELTA_PAGES`・既定 OFF・未実装）。完全性証明（`docs/ai/reference/load-dirty-completeness-contract.md`）が先。
- **iop delta 既定 ON**（§6.174・2026-12-23 確定）／**unify 既定化**（生成物差し替え不要）。**remainder delta は非既定化**（2026-12-17・`decisions/2026-12-17-remainder-delta-not-default.md`・既定 OFF 維持）。**PGO は投入しない**（BLOCKED・§6.94・再検証しない）／**ETW は BLOCKED**（`wevtrace.dll` 不在）／**frame-7109 乖離機構は未解決**（§6.106）。
- **GS バックエンドは GPU 既定・CPU フォールバック禁止**（2026-12-11・GPU 初期化失敗時はエラー終了）。**ジョブログ投入は自動切り離し既定**（専用フォルダ `\Kilo\BackgroundBuild\` の on-demand スケジュールタスク・完了後自動削除・2026-12-23 実施済み）。**ビルドは `background_build.ps1 start` 経由のみ**（フォアグラウンド直呼び禁止・増分・短時間含む）。**ゲストコード／runtime 変更は env ゲート（既定 OFF）・決定論ゲート・ソース管理（commit+push 同時・ソース必須）の条件付きで許容**（2026-12-17 方針転換）。**main ブランチ・`vendor/unified`（凍結）・`vendor/new-ggpo`（マイルストーン時のみ同期）は変更しない**。**nested repo `scratch/vendor_unified/PS2Recomp` はローカルコミットのみ・push 禁止**。
- **却下した案（再提案防止）**: 単関数 pilot（exclusive 97.1µs＜400µs・§6.184）／cluster pilot（top-5 の SCC は全て size 1・内 cluster エッジ 87 本中 2 本のみ・`cluster-investigation-verdict.md`）／scan 型部分上書き load（§6.179）／`sub_001F6290` 再投入（§6.161）／`sub_001E3480` GPR 影化（不適）／post-transform 蓄積（戦略切り替えで撤回）／NAT 中継サーバ方式（ホールパンチ STUN＋MQTT RoomId 交換が本軸・2026-12-17）。

## 4. 現状

### 完了・検証済み（証拠付き）

- harness mismatch 対照切り分け（§6.183）: `harness_perfc`（Frames 4000・perfc）も対照 `harness_long`（Frames 4000・perfc 無し）も `first_mismatch_frame=3683`・`load_failed=false`・exit 1 で同一 → probe 起因ではなく既存乖離と確定。
- harness dump probe: nested `3cca0f8`（`ps2xRuntime/src/main.cpp` の `PS2X_RB_HARNESS` 終端に env ゲート付き `ps2FrameProf::dumpPerfPcTime()`）→ judge `harness_dump_judge_114` PASS（buildExit=0・14:14:12 JST）→ Frames 1200 perfc（`rb-harness-perfc1200-114`・slug `harness_perfc1200_114`）pass=true・first_mismatch_frame=−1・`pc_excl_top` ダンプ取得。
- exclusive share ゲート判定 STOP（§6.184）: 適格関数 2 件のみ（`sub_00152F30` 93.9µs/frame・`sub_00140BB0` 3.2µs/frame）合計 **97.1µs＜400µs**。`tools/analysis/gate_judgment.py`（静的列は生成コードから自動補完・spills は trial 変換・max live は liveness 見積り）。
- cluster 調査（`cluster-investigation-verdict.md`・commit `8461425f`）: pilot 却下確定。
- judge 基準再設計（commits `4d0cf9cb`・`07688742`・2 回レビュー反映）／depth モデル (D+1) 式復元／`measurement-contract-addendum.md`・`generator-pilot-stage0-workplan.md`・`load-attribution-prep.md`（commit `47757d4d`）／load 設計 `load-reduction-design.md`＋`generator-full-localization-design.md`（commit `f84cba30`）／状態台帳 `state-inventory.md`・`boundary-matrix.md`・`load-dirty-completeness-contract.md`（commit `984dd23e`）。
- load 書き込み経路監査（`load-write-path-audit.md`・commit `394019af`）: 全 runtime 書き込み経路で `ps2MarkRdramDirty` を確認（guest store マクロ `ps2_runtime_macros.h:509/528/552/576`・DMA `ps2_runtime.cpp:3788`・メモリコピー `:3936`・host 側ハンドラ `:4449/4485/4500`・ゼロ初期化 `:4478`）。`saveStateDelta`（`:7344-7365`）が dirty リストを生成。**残課題: VU／MMIO 経路が guest store マクロ経由で記録されることの生成コード側再確認**（未実施）。
- ジョブログ自動切り離し（Common_Operations `d32c73c`・`c1dfbe3`・HokutoConvert `5697c8de`・`d9908d6b`）: parent-kill テスト実証済み（normal `parent_kill_normal_1` exit:0・remote `parent_kill_remote_2` exit:0）。heavy 受付メッセージは「並行作業禁止・ターン終了」のみ（heavy 実施済み・`c1dfbe3`）。
- 段 0 実装（task §6.185・nested `c8b52ea`→`7d33636`→`5411a3e`・タグ `stage0-implemented`・現行 nested HEAD `ee3187b`・dev precheck `stage0_recomp_precheck` exit:0）: 変更 8 ファイル — `types.h`／`config_manager.cpp`／`code_generator.h`／`code_generator.cpp`／`Emitters/function_emitter.h`／`function_emitter.cpp`／`ps2_recompiler.h`／`ps2_recompiler.cpp`（TOML `shadowTargets`・fail-closed・`generateFunction` 先頭で 1 か所だけ評価・発行不変）。

### 進行中・未通過（実施したが未確認／失敗）

- **段 0 空集合検証は未通過**（task §6.185・`docs/ai/reference/generator-pilot-stage0-checklist.md` の「検証結果」節）:
  - 全量再生成は出力一式を書き出すが、レポート区切り記号の直後で **`rc=-1073741819`（0xC0000005）** で終了し `Recompilation completed successfully` に到達しない。完全復元したベースライン `3cca0f8` でも 3 回連続で再現したため、**段 0 非起因の既存・非決定的なクラッシュ**と判定。原因未特定（疑い: `RecompilerReporter::printSummary`／`PS2Recompiler` 終了処理）。**同じ二分探索を繰り返さないこと**。
  - 段 0 最終再生成物を `docs/ai/tmp/split_parts.py` で 17 パートに分割（`scratch/genproof_split_1/`）し `tools/analysis/generated_equiv_gate.py` で検査した結果: functions 5599=5599・noinline 1767=1767・checkpoint_due 34808=34808 は一致するが、cases **67312 vs 68251（−939）**・direct_calls **+1**・未説明差分 **166 件**（再入ケース欠落が多数。例: `sub_001018C0` の case `0x1018d8u` は live にあり再生成物に無い）で **FAIL**。段 0 起因か、genproof 設定（`docs/ai/tmp/genproof_config.toml`・単一ファイル出力・`output_worker_threads=1`・skip リスト）対 live 生成設定の差かは**未判定**。調査中の手がかり: 再入エントリ伝播（`ps2_recompiler.cpp:1269` `discoverAdditionalEntryPoints()` → `:2209` `setResumeEntryTargets`・`:1288` `generateOutput()`・worker の `CodeGenerator` コピー `:1515`/`:1737`）。
- **通知 `lost` 重複**: global config `C:\Users\fujim\.config\kilo\plugin\bg-build-notify.js`（commit `c41a722`・`d149c48`・2 回連続欠落検知で `lost` を出す方式・終端 claim 済みなら `lost` 抑制）まで実施済みだが、**稼働中サーバは再起動していないため未ロード**。未配送エントリ `C:\Users\fujim\.config\kilo\msg-queue\pending\20261223-160008-notify-lost-fix2-20261223.md`（宛先: 旧セッション `ses_d80875f8affe0zDvYBrwwW1sca`・15:41／15:51 の両ジョブで完了前に `lost` が届いた指摘・2026-12-23 16:00）は `msg-queue.log` 上「detected」のみで配送記録が無い。**`d149c48` の修正で十分か・実ジョブで started／finished のみ届くかは未確認**。
- `tools/build/profiles/relay-profiles.json` の `rb-harness-long-114`／`rb-harness-perfc1200-114` profile 追加は本引き継ぎの保全コミット（`1b75dd6`）で初めてコミットされた。

### 未着手

- 段 1 以降の生成器ローカライズ（段 0 差分 0・連続 2 回・smoke compile・judge が通るまで保留）。
- load 削減実装（`PS2X_LOAD_DELTA_PAGES`・dirty 完全性証明待ち）。VU／MMIO 生成コード側の再確認も未実施。
- 旧主線の残課題（`docs/ai/current-task.tsv` の他行・`docs/ai/backlog.md` P0〜P2）は本主線の外。`current-task.tsv` の本タスク行は本引き継ぎで更新済み（`1b75dd6`）。

## 5. 成果物と正典

- 保全コミット（本引き継ぎ前・push 済み）: `1b75dd6550c01f55ad3130a8af908986c816959c`（ブランチ `experiment/r010-callback-stack-isolation`・5 ファイル）。
- **書き戻した各ファイルと内容（1 行ずつ）**:
  - `docs/ai/tasks/2026-12-19-native-first-audit-replan-step-reduction.md`: §6.185（段 0 実装 8 ファイル・nested commit／タグ／dev precheck PASS・再生成クラッシュと二分探索・等価性ゲート FAIL の数値・差分帰属未判定・未配送 msg-queue エントリ・次手）を追加。
  - `docs/ai/backlog.md`: P1 新主線行を現状へ更新（段 0 未通過・§6.184 STOP・judge 基準・load 完全性待ち・depth 現状）。
  - `docs/ai/current-task.tsv`: 本タスク行の status／next_action を `task_manager update` で更新（段 0 差分帰属確定が次手）。
  - `docs/ai/reference/generator-pilot-stage0-checklist.md`: 冒頭ステータスを「実装済み・空集合検証未通過」へ訂正し「検証結果（2026-12-23・未通過）」節を追加。
  - `tools/build/profiles/relay-profiles.json`: `rb-harness-long-114`／`rb-harness-perfc1200-114` profile 追加（§6.183／§6.184 で使用・未コミット分を保全コミットで確定）。
- 主要正典: `docs/ai/reference/judge-criteria-redesign-2026-12-23.md`（判定基準）／`docs/ai/reference/depth-budget-table.md`（depth モデル・残差）／`docs/ai/reference/generator-pilot-stage0-pseudo-diff.md`（段 0 疑似 diff・実ソース照合済み）／`docs/ai/reference/generator-pilot-stage0-workplan.md`（段 0 分解）／`docs/ai/reference/generator-full-localization-design.md`（生成器全体の段階設計）／`docs/ai/reference/boundary-semantics-classification.md`（境界 A/B/C）／`docs/ai/reference/state-inventory.md`・`boundary-matrix.md`／`docs/ai/reference/load-reduction-design.md`・`load-dirty-completeness-contract.md`・`load-write-path-audit.md`／`docs/ai/reference/cluster-investigation-verdict.md`／`docs/ai/reference/gate-failure-alternatives.md`／`docs/ai/reference/job-launch-detach-impact-2026-12-23.md`（切り離し影響確認）／`docs/ai/decisions/2026-12-23-strategy-pivot-localized-state.md`／`docs/ai/reference/rollback-harness-depth-procedure.md`。
- ジョブ・生成物: judge `harness_dump_judge_114`（nested `3cca0f8`・PASS）／perfc1200 `harness_perfc1200_114`（`rb-harness-perfc1200-114`・pass=true・first_mismatch_frame=−1）／`stage0_recomp_precheck`（exit:0）／`stage0_final_build`・`stage0_bisect5_build`（クラッシュ再現・`scratch/*.log`）／分割出力 `scratch/genproof_split_1/`（17 パート）／現行 live 生成物 `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated/`（aggregate `c2020f65…`）。
- nested repo: `scratch/vendor_unified/PS2Recomp/.git`・現行 HEAD `ee3187b`（段 0 版へ復元）・タグ `stage0-implemented`（`5411a3e`）・ベースライン `3cca0f8`・checkpoint チェーン `175a4d9`→`6c0254b`→`69c8a1f`→`6e4782b`→`ee3187b`。
- 通知プラグイン: global config `C:\Users\fujim\.config\kilo\plugin\bg-build-notify.js`（v2.7・commits `c41a722`・`d149c48`）・`tests/bg-build-notify.test.mjs`。

## 6. 判断待ち

- **ユーザー判断待ちはなし**。段 1 への進行は判断待ちではなく検証未達（段 0 差分 0 が条件）であり、通れば自律運用の範囲で進める。段 0 の差分が段 0 起因で修正不能な場合のみ真の判断点となる（その場合、その項目だけ停止し、他項目は並行継続）。
- 未配送 msg-queue エントリ `20261223-160008-notify-lost-fix2-20261223.md` は判断待ちではなく作業指示であり、§7 の最初の行動として引き継ぐ。
- 既存の dormant な判断待ち（本主線外・`docs/ai/current-task.tsv` の `2026-12-16-perf-shortfall-candidates` 行）: 候補 #1／N=30 の既定化。推奨は「現時点で既定化しない」（理由は同行に記載）だが、新主線が主軸のため本セッションでは扱わない。

## 7. 次手順

1. 未配送エントリ `C:\Users\fujim\.config\kilo\msg-queue\pending\20261223-160008-notify-lost-fix2-20261223.md` を読む。`d149c48`（2 回連続欠落検知）で十分か判断し、実ジョブで started／finished のみ届くことを実証する（プラグイン再ロードにはサーバ再起動が要るため、再起動が必要な場合は判断点として報告するまで段 0 作業は止めない）。
2. 段 0 再生成の差分帰属を確定する: 同一設定（同一 ELF・同一 `config.toml`・`shadowTargets` 未記載）でベースライン `3cca0f8` 版と段 0 版（`ee3187b`）の両方を全量再生成し、両方を `docs/ai/tmp/split_parts.py` で分割して `tools/analysis/generated_equiv_gate.py` で live と比較する。ベースラインでも cases −939 が出れば genproof 設定差、段 0 のみなら段 0 起因。
3. 段 0 起因なら修正して、連続 2 回の再生成で差分 0 を確認する。genproof 設定差なら genproof 設定を live 生成設定へ寄せて再検証する。クラッシュ（`rc=-1073741819`）は段 0 非起因として扱い、二分探索を繰り返さない。
4. 差分 0・連続 2 回を確認したら smoke compile（`pwsh -NoProfile -File docs/ai/tmp/smoke_compile_part.ps1 -Part 007`）と judge（`unified-release-ltcg-judge-114`・差分 0 確認用 1 回）を実施し、段 1 へ自律的に進む（`docs/ai/reference/generator-pilot-stage0-workplan.md` の分解に従う）。
5. 並行作業（段 0 検証と競合しない範囲）: `docs/ai/reference/load-write-path-audit.md` の残課題 — VU／MMIO 経由書き込みが guest store マクロ経由で `ps2MarkRdramDirty` に記録されることの生成コード側再確認。

## 8. 制約・注意

- **実行環境**: .104（192.168.2.104・本端末）＝ local runner・実コントローラ。 .114（192.168.2.114）＝別マシンのヘッドレス relay／build 検証用（録画機でもある）。**録画プロセス（EpgDataCap_Bon・Amatsukaze・x264*・x265*）には絶対に触らない**。HokutoConvert は投入前ホストゲート PASS 時のみ（詳細 `docs/ai/reference/dot114-relay-build-usage.md`）。
- **ジョブログ投入**: `background_build.ps1 start`／`background_build_remote.ps1` のみ。開始メッセージの指示どおり status は 1 回だけ確認し、完了は通知で受ける。**スリープ禁止**: `Start-Sleep`／`Wait-Process`／`.status` ポーリング／完了待ちループは禁止。heavy ジョブは受付確認 1 回のみで並行作業禁止・ターン終了。計測 run 中は CPU 競合を避け、計測に触れない作業に限る。重いビルドの前には高速事前チェック（C++ は対象 TU の compile-only・スクリプトはパース確認）を必ず通す。
- **コード変更**: インラインコード実行禁止（`python -c` 等）。スクリプトは `docs/ai/tmp/`（gitignore 対象）か `tools/` にファイルとして書き出す。ソースコメントは英語。ファイル削除は `kilo-safe-remove`／`kilo-safe-rmdir`（`Remove-Item`／`del` 禁止）。`current-task.tsv` は `task_manager` 経由のみ（直接編集禁止）。新規ソース追加時は `git status --short`／`git check-ignore -v` で追跡可否を確認し、ignored なら negation rule を追加する。
- **承認範囲**: 段 0（空集合・仕組みのみ）の実装と検証は承認済み。自律的に進められるのは診断 run・調査・実測まで。**未承認**: 単関数／cluster pilot・全面移行・段 1 以降の本実装（段 0 差分 0 通過が条件）・既定化（都度判断）・main ブランチ／`vendor/unified`／`vendor/new-ggpo` への変更・稼働中ツールの再起動・ツール新規インストール。ゲストコード／runtime 変更は env ゲート（既定 OFF）・決定論ゲート・ソース管理条件（commit+push 同時・ソース必須・理由／差分／決定論影響／切り戻し記録）のみ許容。
- **教訓**: stale object の再利用で復旧 judge が変換版のまま relink されなかった事例（`stage2_1f6290_revert_judge`〜3）がある — judge 前は force-rebuild profile で stale object を削除する。`pc_excl` は dispatch／direct call の 1-of-61 サンプリングで guest 実行全体の exclusive を過少計測し得る。生成器の再生成クラッシュ（`rc=-1073741819`）はベースラインでも再現する非決定的な既存問題であり、段 0 の回帰ではない。未配送 msg-queue エントリは `msg-queue.log` の「detected」のみで配送記録が無い場合がある — 配送済みとみなさず、ファイル残存とログを両方確認する。
- **未確認**: 段 0 再生成の差分帰属（段 0 起因か genproof 設定差か）／再生成クラッシュの原因／通知プラグイン修正の実効性（稼働中サーバ未ロード）／VU・MMIO 経路の生成コード側 dirty 記録。

## 9. 出自

- 元セッション: タイトル未確認・ID `ses_d80875f8affe0zDvYBrwwW1sca`（`C:\Users\fujim\.config\kilo\msg-queue\msg-queue.log` の配送先記録から確認）。
- 引き継ぎ日時: 2026-12-23（JST）・precheck 実施時点の main HEAD `394019afb8f9783f5d16676a95b729697b00b646`（保全コミット後 `1b75dd6`）。
- プロジェクト絶対パス: `S:\Documents\Kilo_Commons\HokutoConvert`
- 引き継ぎ理由: 段 0 の空集合検証が未通過の状態で作業を継続するため、正典へ漏れなく書き戻し済みの前提で新規セッションへ移行する。実行中ジョブは無し（precheck・`background_process list`・全 `.status` 終端確認済み）。
