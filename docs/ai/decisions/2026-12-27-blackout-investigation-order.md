# 黒化切り分けの調査順序と無効run判定

**Date**: 2026-12-27  
**Decision**: 20日分は取得済みとして扱い、新規取得しない。18日分が不合格ならさらに前の時期へ遡り、GGPOが正常だった時点を特定するまで続ける。

## Reason

- オペレーションミスと本当の不合格を混同しないため。
- 正常だった時点を特定することが、黒化の開始点と欠落段を切り分ける前提になるため。

## Conditions before judging failure

- 対象source、exe、入力、capture条件、build完了、runner到達フレーム、成果物生成を実物で検証する。
- 条件不成立のrunは `invalid_run` として記録し、不合格としない。
- 条件を直して再取得する。実画像の判定はメインセッションで直接行い、サブエージェントを使わない。

## Impact

- 20日は `singles/demo=normal`、`GGPO battle route final frame=pure black/FAIL` をユーザー指定の取得済み結果として保持する。
- 18日以降の結果が条件不成立なら、不合格へ進まず `invalid_run` と条件修正を記録する。
- 114build待ちの間は計測に影響しない調査・記録・準備だけを自律的に行い、sleep・ポーリング・同期待ちは行わない。

## Provisional recommendation

- まず18日のbuild/evidenceを完了させ、その結果が有効なら現行・20日との実画像比較を行う。無効なら条件を修正して再取得し、有効な不合格が確定した場合だけさらに前のsourceへ遡る。

## 並行運用とPortBase検証（2026-12-27）

- 通常運転は、.114を非performance・非heavy recordingの空き資源で複数同時投入可能とする。.104は固有条件と短い反復のみ、heavyは最終手段とする。計測と競合する作業は並行に入れない。
- `single` modeは `tools/run/ggpo_battle_evidence_run.ps1:240-266` で `PS2X_LOCAL_PLAY=1` 等をlaunch_runnerへ渡し、`PS2X_GGPO_PORT` / `PS2X_GGPO_PEER` を設定しない。PortBaseはmanifestの記録項目のみである。
- `ggpo_2seat` modeは `tools/run/online_seat_launch.ps1:137-153` で seat1=(PortBase, PortBase+1)、seat2=逆とし、`ggpo_battle_evidence_run.ps1:273-279` でUDP/TCP占有とfirewallを検査する。
- .114の `netstat`（2026-12-27 01:40〜01:46 JST）では25500/25501のUDP/TCP endpointはなく、firewall `25500` は `GGPO Runner UDP 25500-25501 Inbound` でOK。
- PortBaseだけを `25502` / `25504` / `25506` / `25600` / `25602` / `26600` に変える案は、全候補で `check_ggpo_firewall.ps1` が `MISSING`となりlaunch blocked。理由は、Private/UDPの明示port ruleとscoped RemoteAddressがないため。firewall変更は明示承認なしに行わない。
- したがって現時点では「PortBaseだけ分けて並行」はcanonical gate不成立。しかしsingleがポート未使用でありnetstatも未使用を示しているため、同じ25500での同時実行はポート面では可能。投入前にはGGPOのport precheckとactive measurement/resource gateを再確認する。
- 120秒のdry-runはtimeoutで、probe directoryは作成されていなかった。結果は未確認とし、再実行しない。
- 当初はpktmon/netstat_sampleのcommand lineを計測競合とみたが、tasklistでpktmon/pwsh/ps2EntryRunnerの実際のprocessは検出されず、測定実行中とは断定できない。host gateは2026-12-27 01:50:24 JSTで `state=PASS`（cpu=1、recording=False、free_mem_mb=26378）。GGPO evidence dirが存在しないことを確認後、同じPortBase=25500で `hist_20261218_ggpo_evidence_114` を `state=queued` に投入し、watcher `bgp_2b342fa80001Q2pZfATy20226z` とstarted ntfyを確認した。単一runner待ちの制約は解除し、今後はport/firewall gateと計測競合を個別に確認して並行投入を既定とする。

## 別workRoot・別PortBaseの並行投入（2026-12-27 補足）

- 既存の `hist_20261218_single_evidence_114` と `hist_20261218_ggpo_evidence_114` はどちらも `exit=1`・`runExit=1` で終了。run.logで `Get-GitHead` の `fatal: not a git repository` が原因を確認し、既存evidenceは上書きせず保持する。
- 新slugは `hist_20261218_single_parallel_114` / `hist_20261218_ggpo_parallel_114`、新workRootは `C:\Build\HokutoConvert_20261218_single_parallel` / `C:\Build\HokutoConvert_20261218_ggpo_parallel`、evidenceはそれぞれ新slug直下に分離する。
- PortBaseは single=25600、GGPO=25500とする。singleはruntimeでポート未使用のため、この設定差で別PortBaseを満たし、GGPOは既存の25500-25501 ruleでpreflight可能な構成にする。入力・capture・target_framesは現行値を維持する。
- 新profile `hist-20261218-single-parallel-114` / `hist-20261218-ggpo-parallel-114` を正典 `tools/build/profiles/relay-profiles.json` とlive `C:\Build\relay\profiles.json` に追加し、両JSONのparseを確認済み。
- workRoot複製はdetached robocopy `bgp_2b346454c001MU8Wza50U4ZqbY` / `bgp_2b3464b46001m1r0gnJXqtkwl3` で進行中。copy完了後に `.git` metadataを別rootへ設定し、HEAD=`76b0c8042987c2694fe5fd5f9b4b39fb5f8a155d`、必要ファイル・exe hash・generated partsを検証してから新profileを投入する。

## 104/114の配分（2026-12-27）

- `.104` はCPU=23%、`.114` は `state=PASS`・cpu=12（2026-12-27 02:00〜02:01 JST）で、両マシンとも runner配分可能と判断。singleを `.104`、GGPOを `.114` に1runずつ配分する。
- 元のorchestratorはSSH配列呼び出しの不具合で `prepare_failed` となり、新jobは投入していなかった。一時スクリプトのSSH呼び出しを修正し、構文を再検証済み。
- local single orchestrator `bgp_2b352b6180011sVQtDCAFqwlNl`：local robocopy `bgp_2b34f2640001M7JrzICoGT2t3j` の完了を待ち、exe/input/generated parts・git HEADを検証し、`launch_job.ps1 -DryRun` を通してから `background_build.ps1 start` で `.104` のsingleを投入する。evidenceは新slug `hist_20261218_single_parallel_114`、PortBase=25600。
- remote GGPO orchestrator `bgp_2b34f7733001bWC1FHNztyFDvb`：GGPO workRootのcopy/git検証と `.114` host gateを確認し、`hist_20261218_ggpo_parallel_114` / `hist-20261218-ggpo-parallel-114` を投入してwatcherを起動する。PortBase=25500。
- 旧single/GGPOの失敗evidenceは保持し、新job dirが未作成であることを確認済み。両オーケストレーターの結果とrun完了通知を待ち、15枚・manifest・summary・contact sheetを照合する。

## 配分変更と104 firewall（2026-12-27）

- 最新指示に従い、singleを `.114`、GGPOを `.104` に変更する。18日exe・入力・capture・target_framesは同一、workRoot/evidenceは完全分離とする。
- `.104` の `check_ggpo_firewall.ps1 -PortBase 25500` は `OK`で、`GGPO Runner UDP 25500-25501 Inbound` が既に登録済み。25500/25501のUDP/TCP endpointも未使用のため、新規firewall登録は行わない。Radmin VPN=Publicのnoteはloopback 2seatには影響しない。
- 旧 remote GGPO `hist_20261218_ggpo_parallel_114` は `exit=1`・visual gate `FAIL`（failures=43、black captures）で終了し、evidenceは保持する。local single orchestratorは `local_cpu_busy=64` で失敗し、本single jobは投入されていない。
- 新しいdetached orchestratorは、remote single `bgp_2b355a47f001XoU4QqchH0Soxn` と local GGPO `bgp_2b356797c001HU3AzRuCUx4PcA`。local GGPOはcopy PID `8020` を待ち、firewall・exe/input・git HEAD・evidence未使用を検証してから `launch_job.ps1` で投入する。
- 両runの完了通知後に、各15枚・manifest明示欄・summary・contact sheetをメインセッションで直接照合し、判定する。

## 114 firewall登録とpreflight（2026-12-27）

- `.104` の実ruleを確認：`HokutoConvert GGPO UDP 25500-25515` / `HokutoConvert GGPO TCP 25500-25515` はいずれも Enabled=Yes、Direction=In、Action=Allow、LocalPort=25500-25515。Profiles=Domain,Private,Public、RemoteIP=Any。
- `.114` に同名ruleは既に存在したが、RemoteIP=Anyで alternate PortBaseの正規preflightは `Profile excludes Private` で失敗。指定どおりUDP/TCPのruleを `Enabled=True`・Inbound Allow・`Profile=Private`・`RemoteIP=LocalSubnet`・LocalPort=25500-25515へ更新した（重複作成・削除はなし）。
- 更新結果はUDP/TCP各1 ruleで `Updated 1 rule(s)`。最終属性は Enabled=Yes、Direction=In、Profiles=Private、RemoteIP=LocalSubnet、Protocol=UDP/TCP、LocalPort=25500-25515、Action=Allow。
- `.114` preflight：`PortBase=25500` は `GGPO Runner UDP 25500-25501 Inbound` と `HokutoConvert GGPO UDP 25500-25515` でOK、`PortBase=25510` は `HokutoConvert GGPO UDP 25500-25515` でOK。登録スクリプトは `docs/ai/tmp/set_114_ggpo_firewall.ps1`、deploy先は `C:\Build\relay\docs_ai_tmp\set_114_ggpo_firewall.ps1`。
- 現行配分は remote single `hist_20261218_single_parallel_114`（`state=done`・`exit=0`・`runExit=0`）と local GGPO `hist_20261218_ggpo_parallel_104` の準備継続。local GGPO orchestrator=`bgp_2b356797c001HU3AzRuCUx4PcA`、現行local CPU=27%で空き。両方のevidence完了後に画像・manifest・summary・contact sheetを直接判定する。

## 遡り候補の準備（取得は未実施）

- `artifact_index.py` の照合では `7bb9c78`、`bbcc266`、`vs2pv_rematch` は該当レコードなし、`12-15`=0件、`12-16`=10件。scratchは索引化のみとし、再帰棚卸しは行っていない。
- 12-15 HEADは `7bb9c78800c84ba6de19652b3cb24d9f1f2778d2`（2026-12-15 21:09:10 +09）で、`current-task.tsv` とperf taskの2ファイルのみのdocs commit。`bbcc266` は `bbcc26623487769cc9f0cdcc7fa931c4b57ef5bd`（2026-12-15 16:48:08 +09）で、`ggpo_session.cpp` の2ファイル同期commitでありcommit object。exe identityはHEADから推定せず、sidecar/manifestでSHA・size・flagcheckを照合する。
- 12-16 rematchは、target=22000、StateLoadAt=4400、v2 asset `scratch/runs/vs2p/asset_4400_vs2p_p2.bin`、rematch入力 `vs2p_rematch_p1/p2.txt` が既知。既存画像はf4500/f6000/f16000/f20000でf22000は未取得。取得時は新規schema 2 evidence dir、共通15 frames、最終フレームとmanifest/summary/contact sheetを必須とする。
- 12-15取得前チェックは、exact source/tree、exe hash/size/sidecar/flagcheck、入力、target/capture、port/firewall、host gateを実物で確定する。現時点ではrunしない。

## プロジェクト側で確認できる残件

- `known-issues/KI-20261128-17-r004-title-low-fps-input-unconfirmed.md:174-177,203-205`：ds2u_d/padman不在、dbcmanの毎フレームDMA不在、scePad2CreateSocket未呼出の矛盾。推奨は、新runやコード変更をせず、0x29a200の真性、pad buffer所在、IOP停止点、id=4/5帰属を対象限定の静的解析で確認すること。モジュール規模の修正は判断待ちとする。
- `known-issues/KI-20261217-50-silent-state-divergence-desync-backstop-gap.md:21-23,62-64`：scene遷移なしのsilent desyncと中間比較未実装。推奨は、既存ログと設計の照合で検出範囲を確定し、修正は別判断とする。
