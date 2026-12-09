# runner / job 投入・commit の再発防止ルール（M1-M9 対策・ユーザー決定 2026-12-09 20:05 JST）

ミス全面報告: `docs/ai/reports/2026-12-09-session-mistake-report.md`（M1-M9）。本ルールは今後の job 投入・runner 実行・commit の都度確認する恒久規則。

## M1: runner exe は build dir 内でしか実行しない

- 退避コピーは build dir 内に別名で置く（`ps2EntryRunner_<purpose>.exe` 等）。
- 実行前に neighbor DLL（GGPO.dll・SDL2.dll・ffmpeg 等）が exe と同じディレクトリにあるか確認する。なければ起動しない。
- 起動タイムアウトを設ける: ログが出ないまま 60 秒経ったら強制停止して調査する（12 分放置しない）。
- 正典ポインタ: プロジェクト AGENTS.md「local `ps2EntryRunner.exe` は同時に 1 本だけ」／`docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`。

## M2: job はスクリプトファイル経由

- job は必ず `docs/ai/tmp/*.ps1` スクリプトファイル＋`-File` 経由。inline コード（`-Command` に埋めた env/コード）は使わない。
- 正典ポインタ: global AGENTS.md「インラインコード実行禁止（言語無関係）」／プロジェクト AGENTS.md「正典コマンド」節。

## M3: 長時間 job は到達性確認＋早期進捗確認

- 投入前に target 窓に到達できるか確認する。auto-op が要る窓なら、付けずに投入しない。
- 投入後 1-2 分以内に進捗を確認する（ログ増分・CPU）。ログが停滞していたら早期に停止する。
- 正典ポインタ: プロジェクト AGENTS.md「長時間ジョブ投入は turn を保持せず…」「wakeup は想定最大＋余裕の保険を 1 本だけ持つ」。

## M4: 未解消 gap を抱えた経路の commit は gate default OFF

- 未解消の gap（KI 引用可）を抱えた経路を commit する場合、gate default OFF を原則とする。KI 引用を commit message に明記するのを併せて行う。
- 適用例: GGPO delta save gate（KI-20261209-42 boot window marking gap・battle 窓未検証）は `PS2X_GGPO_DELTA=1` のときのみ ON（2026-12-09 切替）。

## M9: job スクリプトのリダイレクト先ログは job slug と別名

- job slug（wrapper 所有の job log）と同名のファイルを使わない（例: `_run.log` を付ける）。ハンドル競合で 1 秒失敗する（M9 事例）。

## M5-M8（小規模）

- gate 系分岐は「gate OFF = 旧動作」不変条件をコメントで明示（M5）。
- 仮説ベースの修正は「仮説検証用」か「正当な欠落修正」かを commit message と KI で区別（M6）。
- 完全性検証は書き込み集中 window（boot 初期化・scene 遷移）を優先（M7）。
- ツールオプション（`rg -r` 等）と edit oldString は実行前に再確認（M8）。