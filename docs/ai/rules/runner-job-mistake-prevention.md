# runner / job 投入・commit の再発防止ルール（M1-M9 対策・ユーザー決定 2026-12-09 20:05 JST）

ミス全面報告: `docs/ai/reports/2026-12-09-session-mistake-report.md`（M1-M9）。本ルールは今後の job 投入・runner 実行・commit の都度確認する恒久規則。

## M1: runner exe は build dir 内でしか実行しない

- 退避コピーは build dir 内に別名で置く（`ps2EntryRunner_<purpose>.exe` 等）。
- 実行前に neighbor DLL（GGPO.dll・SDL2.dll・ffmpeg 等）が exe と同じディレクトリにあるか確認する。なければ起動しない。
- 起動タイムアウトを設ける: ログが出ないまま 60 秒経ったら強制停止して調査する（12 分放置しない）。
- 正典ポインタ: プロジェクト AGENTS.md「local `ps2EntryRunner.exe` は同時に 1 本だけ」／`docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`。

## M2: job は正規ツール・正規入口経由

- ローカル job は `tools/run/launch_job.ps1` を入口とし、内側スクリプトは `tools/` 配下の正規ツールのみ。`docs/ai/tmp/` の runner script を新規作成・使用しない。
- `tools/run/launch_runner.ps1` は正規の generic launcher で、パラメータを直接指定して使用可。run ごとに tmp ラッパーを作らない。
- inline コード（`-Command` に埋めた env/コード）は使わない。
- 正典ポインタ: global AGENTS.md「インラインコード実行禁止（言語無関係）」／`docs/ai/rules/script-toolification-rule.md`／`docs/ai/rules/script-management-and-prelaunch-check.md`。

## M2a: job monitoring ntfy と runner ntfy の分離（2026-12-25 ユーザー決定）

- ランナー開始時の強いユーザー宛て通知（Priority 3）は既定オフ。オプションは「通知する」側の明示 `-NotifyUser` で、付けたときだけ送る。`-Ntfy` は互換エイリアス。
- `-NoNtfy` は「通知しない」側の運用オプションにせず、互換で受け付ける場合も必須にはしない。毎回付ける運用は残さない。正のオプションと `NoNtfy` を両方指定したときは `NoNtfy` が優先する。
- `background_build.ps1` の `job started`／`job finished`（Priority 1）は監視用job通知である。オプションの有無にかかわらず常時送信し、決して無効化してはならない。
- `tools/run/launch_job.ps1` は `-NotifyUser`（または互換の `-Ntfy`）を明示指定した場合に限り、内側スクリプトが対応する正のオプションを宣言していれば転送する。`-NoNtfy` は監視通知には転送しない。
- 次回投入は `-NotifyUser`／`-Ntfy`／`-NoNtfy` なしで行い、強い通知が出ないこと、`<job-log>.ntfy` に `event=job_started` と `event=job_finished` の `ntfy_sent=` が残ることを確認する。slug/pid/log/通知証跡を記録し、未達・`ntfy_send_failed` は送信失敗として原因を特定し、握り潰さない。
- セッション側の `bg-build-notify` と ntfy の delivery は別経路。現行 run の結果解析は `bg-build-notify` を継続する。

## M3: 長時間 job は到達性確認＋早期進捗確認

- 投入前に target 窓に到達できるか確認する。auto-op が要る窓なら、付けずに投入しない。
- 投入後 1-2 分以内に進捗を確認する（ログ増分・CPU）。ログが停滞していたら早期に停止する。
- 正典ポインタ: プロジェクト AGENTS.md「長時間ジョブ投入は turn を保持せず…」「wakeup は想定最大＋余裕の保険を 1 本だけ持つ」。

## M4: 未解消 gap を抱えた経路の commit は gate default OFF

- 未解消の gap（KI 引用可）を抱えた経路を commit する場合、gate default OFF を原則とする。KI 引用を commit message に明記するのを併せて行う。**一般原則は有効（2026-12-15 も維持）**。
- 適用例（歴史的・**2026-12-11 に supersede 済**）: GGPO delta save gate（KI-20261209-42 boot window marking gap・battle 窓未検証）は 2026-12-09 の default-OFF hold で `PS2X_GGPO_DELTA=1` のときのみ ON としていた → **2026-12-11 delta gate ON 決定**（iso11 PASS・KI-42 boot window 解決済み・`docs/ai/decisions/2026-12-11-ggpo-delta-gate-on.md`・ユーザー事前承認済み）により supersede: 現行 default は **ON**（`PS2X_GGPO_DELTA` 未設定または ≠"0" で有効・`="0"` の明示的 opt-out でのみ無効化）。残 caveat（battle 窓 marking 完全性未検証・desync 検出 §7.6 がバックストップ）は同決定文書参照。

## M9: job スクリプトのリダイレクト先ログは job slug と別名

- job slug（wrapper 所有の job log）と同名のファイルを使わない（例: `_run.log` を付ける）。ハンドル競合で 1 秒失敗する（M9 事例）。

## M5-M8（小規模）

- gate 系分岐は「gate OFF = 旧動作」不変条件をコメントで明示（M5）。
- 仮説ベースの修正は「仮説検証用」か「正当な欠落修正」かを commit message と KI で区別（M6）。
- 完全性検証は書き込み集中 window（boot 初期化・scene 遷移）を優先（M7）。
- ツールオプション（`rg -r` 等）と edit oldString は実行前に再確認（M8）。

## M10: 2026-12-26 18:25 JST 104控え解除・投入条件

- 104（本端末）へ新規ジョブを投入してよい。実行系は.114（サーバ／リモート）優先だが、104固有の条件が必要な場合と短い反復は104で実施してよい。
- 同一exe/envの無条件再投入はしない。静的解析で得た証拠に基づく条件変更を伴うrunのみ実施する。
- .114への投入と調査・記録は通常どおり進める。
- 作業1のruntime証跡が必要な場合は、上記条件変更を伴う104診断runを投入してよい。
- 作業2の生成器修正は設計案の提示までとし、mainlineへは入れない（変更なし）。
- M2aの通知ルールは通常どおり適用する。
- 2026-12-26のユーザー指示により、前回の104新規ジョブ控えは解除した。