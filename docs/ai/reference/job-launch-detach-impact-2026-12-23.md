# ジョブ起動方式変更の影響確認（自動切り離し＋待機指示メッセージ）

作成: 2026-12-23（影響確認のみ・実装未実施）
対象: `background_build.ps1`（normal）／`background_build_remote.ps1`（remote）／`background_build_heavy.ps1`＋`heavy_build_run.ps1`（heavy）
ブランチ: `experiment/r010-callback-stack-isolation`（main は変更しない）

変更案（未承認・未実装）: フォアグラウンドで起動されても開始用スクリプトが自動的にバックグラウンドへ切り離して即戻る形にし、出力メッセージで待機のやり方（完了は通知で受ける／待たずに並行作業へ進む／スリープ・ポーリング禁止）をその都度提示する。

「スリープ禁止」の解釈（本確認での扱い）: 呼び出し側（エージェント）が `Start-Sleep`／`Wait-Process`／`background_process monitor` で待機することを禁じる指示とする。worker 内部のポーリング用 `Start-Sleep`（remote の `PollSeconds`、heavy の idle 判定）は別物であり、本確認では既存仕様として区別する。OS 自体のスリープ設定は対象外で、未確認・未変更。

## 1. 記載の洗い出し（バックグラウンド／切り離し／待機禁止／並行作業）

### プロジェクト側（HokutoConvert）

| 箇所 | 既存記載の要旨 |
|---|---|
| `AGENTS.md:82` | ビルド完了は同期で待たない。`background_build.ps1 start` 後はターン終了か無依存作業へ。`Wait-Process`・`Start-Sleep`・`.status` ポーリング禁止。完了は `bg-build-notify` 通知で受け、state/elapsed/ログパス＋exe 更新日時・サイズ＋ログ末尾で実確認。 |
| `AGENTS.md:86` | 長時間ジョブは turn を保持しない。local は `.status`/milestone/`bg-build-notify`/ntfy、remote は detached launcher 既定。**launcher 自体を agent のフォアグラウンドで直呼びしない**（2026-12-05: 親残留で turn 約2分ブロック）。wakeup は想定最大＋余裕の保険を1本だけ。FPS gate run のみ能動確認の例外。 |
| `AGENTS.md:99` | ビルドはすべて `background_build.ps1 start` 経由（増分・短時間問わず）。フォアグラウンド直呼び禁止（2026-12-11: シェルタイムアウトで半完成状態に）。 |
| `AGENTS.md:110-117` | 正典コマンド例: normal/run は `background_build.ps1 start`、remote は `-Command` で包む内部コマンドとして `background_build_remote.ps1 -Detached`。 |
| `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md:12-14` | foreground で待機しない。`background_build.ps1 start` で独立起動。完了は `bg-build-notify`、完了確認のためだけに `schedule_wakeup`/cron/定期 `status` 不使用。watch は start 前に `<slug>.watch.json`。 |
| `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md:26,48-50` | `timeout-running` は完了ではない（ポーリングせず続行）。Kilo 再起動時のみ `status` 1回。待機中は読み取り中心の並行作業、高頻度ポーリング禁止。 |
| `docs/ai/rules/dot114-first-parallel-work.md:6,15` | 投入後は完了通知待ちの待機にしない、並行作業を具体的に進める。投入経路は `background_build.ps1 start` で remote を包む形のみ（フォアグラウンド直呼び禁止）。 |
| `docs/ai/rules/procedure-safety-checklist.md:20-32` | §2a 長時間コマンドは同期待ちしない、切り離し＋通知で再開、フォアグラウンド直呼び禁止。§2b 待ち時間は `todowrite` を消化、指示待ちで止まらない、計測 run 中は CPU 競合回避。 |
| `docs/ai/rules/compile-check-scope-rule.md:6` | compile check も blocking wait 禁止、background＋通知で受け並行作業。 |
| `docs/ai/decisions/2026-12-03-background-process-start-detached-launch.md` | remote 投入は `-Detached` 既定へ是正。launcher は `Start-Process` で同スクリプト子を起こし stdout/stderr を `scratch\detached\` へリダイレクト、即 exit。完了は status/milestone/`bg-build-notify`/ntfy。 |
| `docs/ai/decisions/2026-11-30-wakeup-notification-first.md` | wakeup は通知ファースト、polling 用は最小限・保険として長めの1本。完了確定時は残 wakeup を cancel。 |
| `docs/ai/reference/dot114-relay-build-usage.md:29-30` | 正典形は `background_build.ps1 start` で remote を包む、launcher 直呼び禁止。長時間/重量は `-Detached`（outer 即 exit・inner が同期→投入→ポーリング→通知）。 |
| `docs/ai/known-issues/KI-20261203-23-background-process-start-detached-launch.md` | `-Detached` 導入経緯。`Start-Process -Wait` 計測で launcher 1.46 秒を実測（※これは測定用に親が待った計測であり、親終了後の子生存の証明ではない）。 |
| `tools/rollback_gate/README.md:38` | harness 正典形も `background_build.ps1 start` で remote `-Detached` を包む形。 |
| `.kilo/command/gap-work.md:9` | `schedule_wakeup` や polling で完了を待機しない。 |

### Common_Operations 側

| 箇所 | 既存記載の要旨 |
|---|---|
| `docs/ai/decisions/2026-11-26-build-monitor-parallel-work.md:75-85` | `background_build.ps1` 追加の根拠: session lifetime から切り離すため。`Start-Process powershell.exe -EncodedCommand` で独立プロセス、短時間で返す。`start` は `state=started` を返し完了を待たない。 |
| `docs/ai/decisions/2026-12-06-remote-notify-completion-propagation.md:17,29` | **既知の残ギャップ**: submit ラッパーの `-Detached` 即時 exit 契約は未達（ラッパーは watcher 終了まで生存し `.status` が遷移する）。即時 exit にはハンドル継承の断ち切りが必要（別 issue）。差分 echo 滞留による通知欠落も同文書で是正済み。 |
| `docs/ai/tasks/2026-12-01-heavy-worker-launch-fix.md:18-28` | heavy worker が起動直後に無言で消えた実測2件（SSH 経由・Kilo セッション経由）。旧 `Start-Process` 子は起動元セッションのプロセスツリー／ジョブ片付けに巻き込まれる可能性が高いと記録。 |
| `reports/2026-12-01-heavy-worker-launch-fix-report.md:24,51` | 対策として on-demand Task Scheduler `Kilo-Background-Build-Heavy-Worker`（`Start-ScheduledTask`）へ移行。worker は起動元 PowerShell の直接子ではなく、起動元ターン終了後も `cycle_end` まで継続した。 |
| `docs/ai/tasks/2026-11-30-hokuto-run-relay-interactive.md:11,19-22` | .114 側 `receive-build.ps1` は run 付き profile を `LogonType Interactive`、build-only は `S4U` で scheduled task `BuildRelay-<slug>` を登録する設計。 |

## 2. 開始用スクリプト群の現行挙動

### 2.1 normal: `scripts/background_build.ps1`（`start`）

- 起動: `Start-Process -FilePath pwsh.exe/powershell.exe -EncodedCommand <inner> -WindowStyle Hidden -PassThru`（:443-446）。stdout/stderr リダイレクトは行わず、inner 側でコマンド出力は `*> '<log>'`（:404-405）に書き、`exit:<code>` を `.status` に書く。
- 戻り方: `state=started pid=...` を `Write-Output` して `exit 0`（:454-455）。完了待ちなし（同期待ちの経路なし）。
- 出力メッセージ: 上記1行のみ。待機方法・並行作業・スリープ/ポーリング禁止の案内はない。
- 親終了後の生存: **未保証**。子は親の直接子プロセスであり、Windows では通常親終了だけでは殺されないが、SSH/Kilo セッションのジョブオブジェクト片付けによる巻き添えは heavy 旧方式で実測済み（§1 Common_Operations）。起動直後の生存確認もない（`Start-Process` が返した時点で成功扱い）。`stop` は記録 pid を止める前提。

### 2.2 remote: `scripts/background_build_remote.ps1`

- `-Detached` 時: precheck（`Assert-Host114Safe`）→ `Start-DetachedRun`（:937-945）。`Start-Process pwsh.exe -File ... -WindowStyle Hidden -RedirectStandardOutput/.stderr scratch\detached\<slug>.<stamp>.{stdout,stderr}.log -PassThru`（:916-923）で子を起こし、`detached_child_pid=` 等を出して即 `exit 0`（:930-933）。
- 非 `-Detached` 時: **同期待ちの経路が存在する**。`ssh` 呼び出しとポーリングループ（`Start-Sleep -Seconds $PollSeconds` :1027, :1139）で remote `queued→building→running→done` を待ち、成果物帰送まで親が生存する。フォアグラウンド直呼びはこの経路に入るため turn がブロックする（AGENTS.md:86 の事例）。
- 出力メッセージ: `detached_child_pid=`／`detached_stdout=`／`detached_stderr=` のみ。待機方法の案内はない。
- 親終了後の生存: local watcher 子の生存は **未証明**。リダイレクトでパイプ保持は断ち切られているが、子は直接子プロセスである。remote ジョブ本体は別途 .114 側 scheduled task（`BuildRelay-<slug>`、Interactive/S4U）として登録されるため、**SSH セッション終了が remote ジョブ本体を殺す経路はない**（forced command `start` は登録して即返る設計、§1）。ただし local watcher が死ぬと終端 `.status` 書き込みと `bg-build-notify` 伝播が止まり、回収が wakeup/手動頼みになる（2026-12-06 欠陥の構造と同型）。また §1 の通り submit ラッパー（`background_build.ps1 start` で包んだ outer）の即時 exit 契約は未達で、outer は watcher 終了まで `.status=running` のまま残る。

### 2.3 heavy: `scripts/background_build_heavy.ps1`＋`heavy_build_run.ps1`

- heavy `start`: worker pointer を `queued` に書いてから `Start-HeavyWorkerScheduledTask` → `Ensure-HeavyWorkerScheduledTask`（on-demand task `Kilo-Background-Build-Heavy-Worker`、Interactive・`MultipleInstances IgnoreNew`・実行時間制限なし :323-336）→ `Start-ScheduledTask`（:362-365）。その後最大 `HeavyWorkerLaunchCheckSeconds` 秒、1秒間隔で `stage=worker_running`／task Running を確認し、失敗時は `.status=exit:1`・`abort_reason=worker_launch_failed` にする（:1622-1652）。成功時は `state=started ... worker_task=...` を出して `exit 0`（:1660-1661）。
- 親終了後の生存: **3経路で最も強い**。worker は Task Scheduler 経由で起動され、親 PowerShell の直接子ではない。実測で起動元ターン終了後も継続（§1）。ただし `start` 呼び出し中（最大15秒の生存確認ウィンドウ）に親が殺されれば、pointer 書き込み前に終わる場合はジョブ自体が立たない。worker task の `MultipleInstances IgnoreNew` は単一 worker 前提で、同時 heavy 投入は弾かれる。
- `heavy_build_run.ps1`: 3層オーケストレータ。`background_build_heavy.ps1 start` を `& pwsh -File` で呼び、終了コードをそのまま返す（:210-211）。heavy の `start` 自体が即戻るため、heavy_build_run のフォアグラウンド呼び出しは heavy の `start` 完了（生存確認ウィンドウ含む）まで待つが、cycle 完了は待たない。案内メッセージは `heavy-build-run: slug=...` 等の情報行のみ（:201-203）。

## 3. 親シェル・SSH 終了後の生存（追加項目の結論）

| 経路 | 親シェル終了 | SSH セッション終了 | 根拠・限界 |
|---|---|---|---|
| normal | **未保証**（直接子プロセス・生存確認なし） | 該当なし（local） | heavy 旧 `Start-Process` 方式で巻き添え実績あり。normal が同型のため同リスクを否定できない。 |
| remote `-Detached`（local watcher） | **未証明**（直接子・パイプは切断済み） | SSH は watcher 内の短命呼び出しのみ。watcher 生存が前提。 | KI-23 の 1.46 秒計測は親が待った測定。親即殺テストは未実施。 |
| remote ジョブ本体（.114） | 該当なし | **生存する設計** | `receive-build.ps1` が scheduled task を登録して即返る（Interactive/S4U）。live 実測は本確認では未実施（.114 への接触は計測ジョブ競合回避のため見送り）。 |
| heavy worker | **生存実証済み** | **生存実証済み** | Task Scheduler 経由。2026-12-01 dummy 検証（起動元 idle 後も `cycle_end` まで継続）。 |
| heavy `start` 呼び出し自体 | 生存確認ウィンドウ（最大15秒）中の親殺しは未対策 | 同上 | pointer 書き込み前終了時はジョブ未成立。 |

単なる子プロセス起動（`Start-Process`）では不十分な可能性は **heavy の実績で裏付け済み**である。したがって自動切り離しを normal／remote にも適用する場合は、少なくとも heavy と同等の「親から独立した起動」（on-demand Task Scheduler）か、同等以上の生存実証（§5 の親即殺テスト）を要件にすべきである。`Start-Process` のまま生存確認だけ追加する案は、heavy 旧方式が生存確認なしで失敗した経緯から、生存確認が「検知」しかせず「防止」にはならない点に注意する。

## 4. 変更前後の対応表（変更案を入れた場合）

| # | 項目 | 現行 | 変更後（案） | 影響する記載・スクリプト |
|---|---|---|---|---|
| 1 | normal の起動 | `Start-Process` 直接子、案内なし | 自動切り離し（候補: slug 単位 on-demand scheduled task／`Start-Process`＋生存確認の強化案は §3 の理由で非推奨）＋案内メッセージ | `background_build.ps1`；`AGENTS.md:99`（`background_build.ps1 start` 経由必須は維持されるか、自動切り離しによりフォアグラウンド直呼びの禁止根拠が変わる） |
| 2 | remote の起動 | `-Detached` 明示時のみ即戻り、非 `-Detached` は同期待ち | `-Detached` を既定化するか、フォアグラウンド検知で自動切り離し＋案内 | `background_build_remote.ps1`；`AGENTS.md:86,117`；`dot114-relay-build-usage.md:29-30`；`tools/rollback_gate/README.md:38` |
| 3 | heavy の起動 | 既に scheduled task、案内なし | 起動方式は維持、案内メッセージのみ追加（生存確認ウィンドウ中の親殺し対策は別途判断） | `background_build_heavy.ps1`；`heavy_build_run.ps1` |
| 4 | 待機指示 | ルール文書に分散記載、起動出力にはない | 起動出力に毎回「完了は通知で受ける／待たずに並行作業へ／スリープ・ポーリング禁止」を提示 | 全 start 出力；`pcsx2-cpu-only-and-build-monitoring.md:12-14`；`procedure-safety-checklist.md:20-32` |
| 5 | 通知 | `bg-build-notify`（状態ファイル監視）＋ntfy started/finished | 通知機構は維持。自動切り離しにより outer の即時 exit 契約（2026-12-06 未達分）の解消要否を判断 | `background_build.ps1` inner 終端処理；`background_build_remote.ps1` 終端書き込み；プラグイン自体は変更しない方針維持 |
| 6 | wakeup | 保険として想定最大＋余裕で1本（AGENTS.md:86）、完了確認専用は禁止（rule:13） | 自動切り離し＋通知が確実化すれば wakeup は「通知欠落時の保険」に明確化。通知欠落時のみ使う旨を明記 | `AGENTS.md:86`；`2026-11-30-wakeup-notification-first.md`；`gap-work.md:9` |
| 7 | `status`／`stop` 互換性 | `.status`/`.pid`/`.log`/`.meta` 契約、pid 記録で停止 | scheduled task 化すると `.pid` の意味（worker pid か task か）が変わる。`stop` は task 停止＋pid 停止の二段化要 | `background_build.ps1`／`background_build_heavy.ps1` の `status`／`stop`；`2026-12-06` Compatibility 節 |
| 8 | 並行作業 | 待機中に `todowrite` 消化（procedure-safety-checklist §2b） | 案内メッセージに並行作業への誘導を明記（内容はジョブ種別で変わらない） | `procedure-safety-checklist.md:26-32` |
| 9 | global AGENTS.md | 「長時間ビルドは `background_build.ps1 start` で起動し、その場でターンを終えるか無依存作業へ」 | 文言の実質変更は不要見込み。自動切り離しにより「start 経由必須」の根拠が「即戻り保証」に移る点を注記 | global `AGENTS.md`（`C:\Users\fujim\.config\kilo\AGENTS.md`・write-protected・明示承認なしに変更不可） |
| 10 | FPS gate run 例外 | run 中に remote status/log を能動確認して remote stop（AGENTS.md:86） | 例外は維持。自動切り離しと無関係な能動確認である旨を明記 | `AGENTS.md:86` |

## 5. リスクと検証方法

### リスク

1. **切り離し失敗**: scheduled task 登録に管理者権限・Interactive ログインセッションが必要な場合、未ログイン状態では起動できない。`Start-Process` 方式はこの制約がない。→ 登録失敗時は `launch-failed` 終端＋理由記録（heavy の既存パターン）を必須化し、フォールバックで子プロセス起動に自動降格しない（静かな降格は生存保証を壊す）。
2. **子プロセス死亡**: 直接子方式では親終了・セッション片付けで死ぬ実績あり（heavy 旧方式）。生存確認は検知のみで防止にならない。→ §3 の通り scheduled task 方式を基準にし、死亡時は即 `exit:1` 終端（`running` のまま放置しない）。
3. **通知欠落**: local watcher 死亡・差分 echo 滞留・outer の即時 exit 未達により `bg-build-notify` が届かない経路が既知。自動切り離しで outer が即戻っても、watcher が死ねば終端 `.status` が書かれない。→ 終端書き込み責任を watcher に一本化し、死亡検知（log-stall／stale）を通知側で拾う既存仕組みを維持。wakeup は欠落保険に限定。
4. **既存呼び出し方との互換性**: `.status`/`.log`/`.meta`/`.watch.json` 形式、`.pid` の意味、`status`／`stop` の挙動、exit code（`launch-failed`=3 等）、`-Detached` の冪等性。slug 単位 task 化すると task 名衝突・残留 task の掃除・`MultipleInstances` ポリシーの再設計が必要。`background_build.ps1 start` を包む現行正典形を壊さないこと。
5. **重複起動**: scheduled task の `IgnoreNew` は heavy の単一 worker 前提。normal の複数同時起動（現行は pid 生存確認で拒否）への移行時に二重起動防止を slug 単位で再実装しないと、同一 slug の二重投入が可能になる。

### 検証方法（実装後に実施・本確認では未実施）

親終了後の生存を実証する手順（normal／remote／heavy 各経路で実施）:

1. **ダミージョブ**: normal は `ping -n 21 127.0.0.1`、remote は `selftest-run-only`（runCommand=ping 12 回相当）、heavy は `ping -n 21 127.0.0.1` の dummy cycle。計測ジョブと競合しないよう、実行中ジョブが無い時間帯にのみ実施し、Strata 停止を伴う heavy は単独実施。
2. **親即殺**: 別シェルから `start` を実行した直後に親 PowerShell プロセスを終了させる（heavy は `start` の生存確認ウィンドウ中にもう1回実施）。SSH 経路は、.114 へ SSH で heavy dummy を起動した直後に SSH セッションを切断する。
3. **生存確認**: 10秒後に `.pid` のプロセス生存、`.status=running` 継続を確認（heavy は `stage=worker_running` と task `Running`）。
4. **完了通知**: `bg-build-notify` の終端通知（`state: exit:0`）と ntfy finished 記録の到達を確認。`.status` が `exit:0`、ログ末尾、成果物（dummy ならログのみ）で完了を実確認。
5. **失敗注入**: task 登録を意図的に失敗させた場合に `launch-failed` 終端＋理由記録になること、worker 起動直後の死亡時に `exit:1`＋`worker_launch_failed` 相当になることを確認。
6. **回帰**: 現行正典形（`background_build.ps1 start` で remote `-Detached` を包む形）で1回投入し、`.status`/`.meta`/`.log` 形式と `stop` 挙動が変わっていないことを確認。`python -m pytest tests/ -v` および `smoke_safe_rmdir.ps1` は Common_Operations 側の変更時の正典検証（スクリプト変更時は `py_compile`/パース確認を含む高速事前チェックを先行）。

## 6. 実装前の未決事項（ユーザー判断）

- 切り離し方式: on-demand scheduled task（heavy 同型・推奨候補）か、`Start-Process`＋生存確認のみか。§3 の実績から scheduled task を推奨するが、task 管理の複雑さ（残留・掃除・Interactive 制約）と引き換えである。
- remote の `-Detached`: 既定化するか、呼び出し元のフォアグラウンド検知で自動切り離しするか（検知方法自体の信頼性要検証）。
- global `AGENTS.md` の注記追加は write-protected のため別途承認が必要。
- 本変更は Common_Operations のスクリプト本体に触れるため、実装時は `docs/ai/tmp` へのパース確認・高速事前チェック→本 build の手順と、experiment ブランチでのみ commit/push（main は変更しない）とする。

## 検証（本影響確認）

- 読み取り中心の静的確認のみ。計測ジョブには一切触れていない。`background_build.ps1`／`background_build_remote.ps1`／`background_build_heavy.ps1`／`heavy_build_run.ps1` の起動・戻り・出力箇所をコードで確認し、heavy 旧方式の巻き添え実績は `2026-12-01-heavy-worker-launch-fix` 系列の記録で裏付けた。スクリプト変更・ジョブ投入は未実施。

## 実装結果（2026-12-23・影響確認どおり実施）

- 専用フォルダ: `\Kilo\BackgroundBuild\`。現存タスク確認（2026-12-23 読み取り）: ルート直下 39件、`\llm\` 6件、`Kilo*` は 2件のみ（`Kilo-Background-Build-Heavy-Worker`・`KiloWiFiMonitorLogger`、いずれも恒常タスクで移行せず残置）。既存 per-job タスクは 0件のため移行作業なし。専用フォルダは初回ジョブ作成時に生成（確認時点 count=0）。
- normal: `Start-Process` 直接子を廃止し per-slug スケジュールタスクへ。起動直後の Running 確認、失敗時 `launch-failed`、`.pid` は worker が自身を記録。
- remote: launcher／worker 分離。非 `-Detached` 同期待ちポーリング経路を廃止し、自動切り離し既定化（`-Detached` は互換のみ）。タスク action の WorkingDirectory を正典作業場に固定（milestone の所在を保証）。
- 残留確認: `scripts/background_build_task_inventory.ps1`（既定読み取り専用、`-Cleanup` は対応 `.status` 終端状態の非 Running タスク、または `.status` が無い最終実行から 10 分以上経過した Ready タスクを削除）。
- 親即殺テストと高速事前チェックの結果は「実装結果（追記）」節に記録。

## 実装結果（追記）

- 親即殺テスト（normal）: `parent_kill_normal_1`（ping -n 21）を起動直後に親シェルを強制終了し、worker は `exit:0`・21/21 で完走（通知も受領）。高速事前チェック: 変更 4 スクリプトのパース確認すべて `parse_ok`。
- 自動削除: worker 側の削除はスケジュールタスク action 由来プロセスのトークンでアクセス拒否になる実測のため、次回 `start` 時の launcher sweep（Ready かつ対応 `.status` 終端状態のみ削除）で自動掃除する方式に確定した。sweep 検証: `sweep_test_2` 投入時に `sweep_test_1`（exit:0）のタスクが自動削除され、新規タスクのみ残った。残留確認は `background_build_task_inventory.ps1`（`-Cleanup` 対応）。
- 専用フォルダ: `\Kilo\BackgroundBuild\`。確認時点の既存タスクはルート直下 39件／`\llm\` 6件、`Kilo*` 2件（恒常タスク `Kilo-Background-Build-Heavy-Worker`・`KiloWiFiMonitorLogger` は移行せず残置）。既存 per-job タスク 0件のため移行なし。デバッグ用タスクは全件削除済み（最終確認 count=0）。
- 親即殺テスト（remote）: `parent_kill_remote_2`（`selftest-run-only`）を起動直後に親シェル強制終了し、worker は `_run` exit:0・run.log 回収・完了通知まで到達。初回投入では worker の作業フォルダ既定（System32）により milestone が外れたため、タスク action の WorkingDirectory を正典作業場に固定し第2回で解消した。
- 開始メッセージ: 3経路とも `ジョブ開始: <名前>（<種別>）` 形式のエージェント向けブロックに統一（まず status を1回だけ確認／実行中なら通知待ちで並行作業へ／禁止: スリープ・ポーリング・status の繰り返し確認・完了待ちループ／完了時はログ末尾と成果物の日時・サイズを確認して判定し次の投入へ／ログ・status のパス）。heavy は別形式（`ジョブ受付`／受付登録を1回だけ確認／heavy 中は並行作業を行わずターンを終えて完了通知を待つ）。
- 完了通知の修正（2026-12-23・global config `c41a722`・bg-build-notify v2.7）: 終端通知済み（ledger 記録済み）なのに `.status` 消去後に `lost` が重複届く問題を、ledger チェックで抑止。通知文面は launcher のみ完了かジョブ本体完了かを区別し、次手は命令形で明示する。実効には Kilo サーバー再起動が必要（プラグインは起動時に読み込み）。
