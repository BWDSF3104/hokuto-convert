# 18日専用114ビルド・実画像evidence

**Status**: 進行中（r15 P2P capture: depth7 bracket capture全揃い・提示evidence用意済み。depth>=4充足・depth7定着・depth>=8は構造的上限で判断事項（052e4e7e・2026-12-28-depth8-decision-options）。frame32修正は両モード再検証済み（528910a1）。dev黒化: 最適化レベルが要因（/O2のみで描画復旧・d7da723b）・spin絞り込み候補3件記録（f23647f8）。LOAD_DELTA_PAGES既定OFF維持（647d77e1）。計装入りRelease LTCGビルド投入中）
**Date**: 2026-12-27
**Next Action**: prof_release_ltcg_build_114完了通知を受けたらexeを.104へコピーしIOP restore／spu2.ram測定を実行（判定基準100µs）。depth>=8はMAX_PREDICTION_FRAMES変更かgate基準見直しのユーザー判断待ち

## 意図 / 背景

- 18日exact source `76b0c8042987c2694fe5fd5f9b4b39fb5f8a155d`（tag `checkpoint/old-format-ggpo-20261218`）を、現行・20日と完全に分離して `.114`でビルドし、同一条件のシングル／GGPO 2シート実画像evidenceを比較する。
- ユーザー承認: 18日専用 `workRoot=C:\Build\HokutoConvert_20261218` と専用relay profileを新設し、正典更新・限定commit/push後に投入する。既存成果物と既存profileは変更しない。
- commit対象は今回のprofile新設と本タスクの記録更新のみ。既存の無関係なworking-tree差分はcommitしない。
- 投入後はbuild完了通知を受けて、capture条件・入力・`target_frames=14000`・15 framesを現行分と同じ条件でシングル／GGPO 2シートへ適用する。manifestにmode・judgment・source commit/date・exe・conditionsを明示し、フォルダ直下に `summary.txt` と `contact_sheet.png` を置く。
- 合格基準はタイトル・対戦・最終フレームの正常/異常を現行分と同じ条件の実画像で比較できること。メインセッションで画像を直接Readし、サブエージェントは使わない。
- 長時間処理はdetached起動し完了通知で受ける。sleep・ポーリング・同期待ちでターンを保持しない。104 heavyは最終手段。質問ツールは使えない。

## 調査結果 / 変更内容

- `.114`事前確認: active relay jobs=0、`disk_C_free_GB=1462.7`、`encoding_procs=0`、host gate `state=PASS`、profile_count=179、canonical/live `MATCH`。
- 既存profile正本には無関係な `d09ce14-visual-114` の未コミット差分があるため、通常の `git add` は使わず、HEADを基準に今回のprofile新設だけをcommit対象へ分離する。
- 新規タスク記録: `docs/ai/tasks/2026-12-27-hist-20261218-remote-evidence.md`。旧タスクの過去記録は現状維持し、今回の最新指示は本ファイルに固定する。

## 確定した調査順序（2026-12-27）

- 詳細は `docs/ai/decisions/2026-12-27-blackout-investigation-order.md` に記録。
- 20日はユーザー指定どおり取得済みとして扱い、新規取得しない（single/demo normal、GGPO battle route final frame pure black/FAIL）。
- 18日が有効な不合格ならさらに前の時期へ遡り、GGPO正常時点を特定するまで続ける。条件不成立runは `invalid_run` とし、不合格と混同しない。

## Verification

- stagingはdetached `bgp_2b2e6eef7001C1VbJ3HLO8VrSr`（pid=17236）で `stage_complete` を確認。18日sourceの755ファイル aggregate=`a9b839029fd84139b287064945c90a8296c366a379190ed9394c328662fefd2f`、tools=405ファイル aggregate=`2fcf67c6a8b629803df9cfb10e40b946a99666b586ecb74513dbb45edbde1b59` でlocal/remote一致。generated parts=17、ggpo_nat/registerファイルも存在。
- 入力のSHA256はISO=`322544c84a62dfb442683ae841688e33042c5af8fed1c1284e0c9e1932faad9a`、GS DLL=`2e1f3d20cb1c20cdf61d6c7281671fc624510b32cb7bb7eb0828cd0827669446`、state=`10b085e0dc913696a0d94089fcfed714f95cd6b879e470dd29178e5e7d099e15`、p1=`51621e46326f28fb30313b29974098d92f330d26adf39e87766ed218e25cff18`、p2=`b0b658964d30ecc9b132db1de4c787aa9a210b375a6efe8af1b4003dd928afd2` で一致。
- 専用profile `hist-20261218-build-114`、`hist-20261218-single-114`、`hist-20261218-ggpo-114` を追加し、profile_count=182、canonical/live SHA256=`a3f92497216f44b52583fb7e68fb415350c0aab96427bdb16c2b9d5d89562355` で `MATCH`。既存profile定義は変更せず、backupを各正本の末尾 `.bak-hist-20261218-20261227` に保存。
- commit用profileはHEAD基準の `docs/ai/tmp/relay-profiles-commit.json` に分離済みで、無関係な `d09ce14-visual-114` を含まない。commit `9d72c7cf862687e8ed3f23fea4934bdc51f0f5f1` は3ファイルのみ。push時に既存のローカルcommit `90b36d87`・`424591d2` もancestryに含まれたため記録し、これ以上pushは行わない。
- 直前host gateは `2026-12-27T00:18:40.6851778+09:00` で `state=PASS`。現行treeのsyncを避け、専用workRootへ直接 `start hist_20261218_release_ltcg_build_114 hist-20261218-build-114` を投入し `accepted ... state=queued`。started ntfyは送信済み。detached watcherは `Kilo-Background-Build-Remote-hist_20261218_release_ltcg_build_114`。build完了・exe・evidenceは未確認。
- 16日 `vs2pv_rematch` は、18日が有効な不合格時の前時期候補として実画像・ログ・manifestを照合済み。target=22000、state-load frame=4400（`scratch/runs/vs2p/asset_4400_vs2p_p2.bin`）、初回 battle entry=5505 hash `0x15adf9999b186a51`、battle end=20425、2回目 battle entry=21303 hash `0x661f2ad873583b9a`、loop end=22000 `inBattle=1`。
- メインセッションで `scratch/runs/vs2pv_rematch_seat1/capture_f4500.png`（PLAYER SELECT正常）、`capture_f6000.png`（battle正常）、`capture_f16000.png`（KENSHIRO vs RAOH / Counter Hit正常）、`capture_f20000.png`（1WIN / PLAYER SELECT / STAGE SELECT正常）を直接Read。f22000のcaptureはなく、最終フレームの正常性は未検証。
- run系manifestは `5aa7bfb2c4a7523f`（`build-manifests/vs2p_rddump_1.json`）。main head=`f8db63d2509886522b392ce5473eb75bd42b1fc9`（dirty=true、diff_sha256=`81ff6c53c61f6ab8458f8f9b01c8804e5e09525c3dd834c9cc76cb593274350f`）、vendor head=`b72b31460c50abc348e3eac5bf04627e64fdcc0e`、exe SHA256=`43e98fdab8c25651548ac3c689f8b74fd667bb6b6c67abdc1f4de1a58dbea4f6`、size=`60084736`、flagcheck=PASS。dirty diffを含んだhistorical identityのまま保持する。
- `vs2pv_fight` は実画像・ログはあるがexact exe identityが未確認のため、primary fallbackは上記rematchを優先する。
- 18日buildは `state=done`・`buildExit=0`・`exit=0`（`2026-12-27T01:00:46.1961513+09:00`）。log 842-846行で `manifest_id=692661446f274859`、`class=release_ltcg`、`ltcg_mode=full`、`flagcheck=PASS`、build exit 0 を確認。
- remote exe・sidecar・repo manifestを照合：exe SHA256=`ba9ad4b360a9b7cd18a43ec75b3f40dde57c18009ac97870bd3abbeca50104ce`、size=`57314304`、mtime=`2026-12-27T01:00:40.685131`。`tools/build/check_run_exe.py`は `RELEASE_OK`。
- 旧 `hist_20261218_single_evidence_114` / `hist-20261218-single-114` をdirect SSHで投入し、watcher `bgp_2b32af8d7001Zz3EyW54E1TtMt` とstarted ntfyを確認。旧GGPOも同じPortBaseで投入したが、後のrun.logで両方とも `exit=1` を確認したため、これ以上 reuseしない。
- 混入commit `90b36d87`・`424591d2` のレビュー結果は `docs/ai/decisions/2026-12-27-mixed-commit-90b36d87-424591d2-review.md` に記録し、初回記録はcommit `1ca072ac`、後続目録の更新はcommit `85120004`。除去は後続作業として `backlog.md` に残し、現時点では除去・pushは実施しない。
- scratchは索引化のみとし、棚卸し・削除は表示復旧確認の後に限定する。既存evidenceは書き換えない。20日は新規取得せず、long-running処理は完了通知で受ける。
- 並行運用・PortBase検証と遡り候補準備は `docs/ai/decisions/2026-12-27-blackout-investigation-order.md` に記録。別PortBaseは全候補でfirewall `MISSING`。同じ25500はsingleがポート未使用・netstatも未使用で、host gate PASS後にGGPOも `hist_20261218_ggpo_evidence_114` として `state=queued` に投入した。watcher=`bgp_2b342fa80001Q2pZfATy20226z`、started ntfy送信済み。
- 当初懸念したpktmon/netstat_sampleは、tasklistで実際のpktmon/pwsh/ps2EntryRunner processが検出されず、測定実行中とは断定できない。120秒のdry-runはtimeoutでprobe directoryは作成されず、結果未確認。再実行していない。
- 既存single/GGPO runは `exit=1`・`runExit=1`。run.logの `Get-GitHead` fatal（workRootがgit repoでない）のため失敗し、既存evidenceは保持する。新たに別workRoot・別evidence・別PortBase（single=25600、GGPO=25500）のprofileを正典/liveへ追加し、JSON検証済み。workRoot複製はdetached robocopy `bgp_2b346454c001MU8Wza50U4ZqbY` / `bgp_2b3464b46001m1r0gnJXqtkwl3`で進行中。
- copy・git metadata・検証・新run投入・watcher起動をdetached orchestrator `bgp_2b34a6152001nmdXclIMx1kP0W` に委譲したが、SSH配列呼び出しの不具合で準備失敗し、新jobは投入されていない。一時スクリプトを修正し、構文再検証済み。
- 最新指示により配分を `single=.114`、`GGPO=.104` に変更。`.104` のPortBase=25500はfirewall preflight OKで既存ruleを使用し、新規登録は不要。portも未使用。
- 旧 remote GGPO `hist_20261218_ggpo_parallel_114` は `exit=1`・failures=43で終了しevidenceを保持。local single orchestratorは `local_cpu_busy=64` で失敗し本single jobは未投入。
- 新しいdetached orchestratorは remote single `bgp_2b355a47f001XoU4QqchH0Soxn`、local GGPO `bgp_2b356797c001HU3AzRuCUx4PcA`。local GGPO copy PID=`8020`。手動のsleep・ポーリング・同期待ちは行わない。
- `.114` の `HokutoConvert GGPO UDP/TCP 25500-25515` を Enabled=True・Inbound Allow・Private・LocalSubnetへ更新し、`PortBase=25500` と `25510` のpreflightはともにOK。`.104` の同名ruleは既存のまま保持。remote single `hist_20261218_single_parallel_114` は `exit=0`・`runExit=0`。local GGPO orchestrator=`bgp_2b356797c001HU3AzRuCUx4PcA` は既存ログで `local_ggpo_error=local_cpu_busy=61` により終了し、`docs/ai/tmp/finish_local_ggpo_result.json` もなく投入されていない。local copy logは15018 files・FAILED=0、orchestratorはfirewall OKまで進行。
- single evidenceの `manifest.json`・`summary.txt`・`contact_sheet.png` とseat1の期待15 PNGを確認済み。manifestは `judgment=pending`・`awaiting-image-review`、run_summaryは `PENDING_IMAGE_REVIEW`。15 capturesの同じhash/sizeはメタデータ上の観察で、画像判定はGGPOと揃ってから直接Readする。
- 12-15/12-16の遡り条件・分離先と混入commit除去手順を `docs/ai/decisions/2026-12-27-blackout-investigation-order.md` と `2026-12-27-mixed-commit-90b36d87-424591d2-review.md` に記録。12-16 rematchをprimary、12-15 item2 v3をsecondaryとする推奨を記録したが、新規run・除去・pushは実施していない。
- 索引は `2026-12-27T01:07:48.7342211+09:00`・295 recordsで、remote single完了 `02:12:01` より古い。bounded regenerationは301 recordsで6つのscratch directoryが追加されているが、actual jobはcompletion wrapperを通らないため自動更新は効いていない。remote evidenceはindex root外。
- 12-16 rematchのexact input hash・suffix・asset hash・historical capture listを確定。f22000は過去capture listになく、current evidence wrapperは `frame >= TargetFrames` をrejectする。current exe pathはhistorical hashと不一致のため、exact binary復元まで投入不可。candidate Aはtarget=22100・15 frames ending 22000の別slug計画。
- singleの15 capturesはcapture logとファイルはそろっているが、`launch-runner result=failure exit= fail_at=runner` とwrapper PASSの矛盾、inBattle=0、INPUT_LOG不在があるため、actual exit code/input/routeを確認するまでvalid PASSとせず、未解決ならinvalid_runで再取得する。
- 追加照合: remote の `tools/run/launch_runner.ps1` も local canonical と同じ `WaitForExit()`→`ExitCode` 実装だが、`run.log` は blank exit のまま。`run_summary.json` の seat `exit=0` は wrapper の `$LASTEXITCODE` で、runner actual exit code を確定しない。`single_env.json` は P1=file/P2=env、err logは `inBattle=0` と反復 `sceCdSearchFile failed`。現状は invalid_run 候補のまま。コード修正には別途実装開始判断が必要。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）

## Completion-hook Verification

- `python -m pytest tools/analysis/tests/test_artifact_index.py -v`: 6 passed。external evidence copyとdestination overwrite refusalを含む。
- `pwsh -NoProfile -File tools/run/tests/test_launch_job.ps1`: `RESULT=ALL PASS`。
- `pwsh -NoProfile -File tools/run/tests/test_ggpo_battle_evidence_run.ps1`: `RESULT=ALL PASS`。
- `pwsh -NoProfile -File tests/smoke_artifact_index_completion.ps1`（Common_Operations）: `artifact index completion smoke PASS`。
- `python -m pytest tests/ -v`（Common_Operations）: 129 passed。
- PowerShell parse: `refresh_artifact_index.ps1`、`run_with_artifact_index.ps1`、`launch_job.ps1`、Common_Operationsの4 scripts、.114 `receive-build.ps1`、`ssh-dispatch.ps1` の9ファイルでPASS。
- isolated fixtureで生成workerコードを実行: inner exit=0/7をstatusへ保持、index failure=9をworker exitへ反映。index生成・mtime・records=0を確認。
- local direct non-wrapper evidence launchは `-IndexRoot` 無しで拒否。remote direct `start` と未登録のremote `start-with-index` も拒否され、未使用slugのjob dirは作成されなかった。`start-with-index` はdispatcher→receiverのvalidationへ到達することを確認。
- 未実施: GGPO完了後のreal evidence copyとcanonical index最終再生成。`start-with-index` の実job submitは detached launcherを起動したが、accepted/run完了は未確認。既存 `tests/smoke_job_common.ps1` はguidance line countの既存assertionで失敗（expected 7、actual 14）。

## 2026-12-27 再取得投入

- ユーザー指示により singleを `invalid_run` として別evidenceへ再取得し、GGPOも併行投入する。新slugは `hist_20261218_single_reacquire_114` / `hist_20261218_ggpo_reacquire_114`で、既存evidenceは保持する。
- `launch_runner.ps1` にprocess handleキャッシュと null ExitCode時の fail-closedを追加。canonicalと両remote workRootへ反映済み。exit 0/7の実伝播と既存testsはPASS。source/exe/input/capture/target_framesは同一、条件差はこのスクリプト修正のみ。
- .104 CPU=67%のため両runを.114へ配分。GGPOはPortBase=25502（firewall OK）、singleは25600。新profileはcanonical/liveで186件・MATCH。
- detached launcher `bgp_2b45cd95f001pxtYjVWU0XBYn4` / `bgp_2b45cdfbb001Qp2BPWmlFBa4Oe` を起動し、両方で `precheck-114: PASS` を確認。accepted/run完了・evidence finalize・索引再生成・画像判定は未実施。
- 2026-12-27 06:59 JSTのrun結果: singleは `launch-runner result=success exit=0`・`run exit: 0`、run_summaryは `PASS`だが `scene-trace frame=0 enum=0 inBattle=0`、loop end `inBattle=0`、反復 `sceCdSearchFile failed` が残る。GGPOは両seat exit=0だが `session_established=0`・`session_frame=0`・`ggpo_event_1003=0`・`inBattle=0`・rollback=0で、run_summary/gateは `FAIL`・failures=43。
- メインセッションで両contact sheetと代表captureを直接Readし、全フレームが黒であることを確認した。metadataだけでなく画像でも不合格を確認したが、対戦セッション/ルートが不成立のため、どちらも有効な不合格ではなく `invalid_run` とする。旧114 GGPOのevidenceとは混ぜない。
- `refresh_artifact_index.ps1` はUNCを `Microsoft.PowerShell.Core\FileSystem::` で修飾してrobocopyへ渡し、exit=16となった。コードは変更せずraw UNCでcopyを実行し、single=24 files・GGPO=48 files・FAILED=0で完了。両contact_sheetのremote/local SHA256も一致した。
- `docs/ai/artifact-index.jsonl` を再生成し、records=303（evidence=57、scratch_directories=246）、両new slugのquery count=1、LastWriteTime=`2026/12/27 7:19:57 JST` を確認した。local `evidence/<new slug>` も作成済みで、既存evidenceは保持している。
- `refresh_artifact_index.ps1` のUNC扱いは未修正。推奨は、将来の自動化復旧にはUNCをrawパスで扱う単点修正を別途承認し、runはCD registry・対戦route・GGPO session確立を確認してから条件修正を承認すること。同条件の再投入や18日以降への遡りは行わない。
