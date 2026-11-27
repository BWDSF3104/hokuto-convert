# Rule: PCSX2 は CPU-only・長時間ビルドは待機しない

**Status**: 有効（恒久ルール・ユーザー指示由来）

## PCSX2

- ローカルエージェントが GPU を占有するため、調査で PCSX2 を使う場合は **GPU アクセラレーション・ハードウェアレンダリングを有効にしない**。CPU / software レンダリングで動作させる。
- PCSX2 の導入とバージョン記録は R005 / R009 の実測時に行い、`docs/ai/tasks/` の該当タスクと `docs/TEST_STRATEGY.md` へ記録する。

## 長時間ビルド・runner 実行

- foreground で待機しない。長時間ビルドと runner 実行は `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1` の `start` で独立起動し、監視で待機しない。短時間コマンドに限り `background_process` を使える。
- 完了確認は `bg-build-notify` プラグインが状態ファイルを監視し、ビルドが終端状態になった起動セッションへ `[bg-build-notify]` で始まる合成メッセージを差し込む方式を使う。エージェントは完了を能動的に確認しに行かない。ビルド完了確認のためだけに `schedule_wakeup`、cron、定期 `status` 確認は使わない。runner の tick 監視など、継続監視で意味がある場合は `schedule_wakeup` を使える。
- `[bg-build-notify]` を受け取ったら完了イベントとして扱い、メッセージ内の `state:` とログ末尾を確認し、加えて成果物の更新日時とサイズを自分で確認する。完了判定は次を併せて確認する。成果物の存在だけでは成功としない:
  1. プロセス終了と終了コード
  2. ビルドログ末尾
  3. 成果物の更新日時とサイズ
- `state:` の意味:
  - `exit:0`: 正常終了
  - `exit:<0以外>`: 失敗。ログ末尾を読んで原因を切り分ける
  - `launch-failed`: 起動自体に失敗
  - `stopped`: そのセッション以外から停止された。中断として扱い、理由なく勝手に再起動しない
  - `stale`: プロセスが状態を書かずに消えた。ログ末尾を確認する
  - `lost`: 状態ファイル自体が消失した
  - `timeout-running`: 45分経過の中間通知。完了ではない。ポーリングや状態確認はせず、現在の作業を続ける
- 自分で `background_build.ps1 stop` したビルドは通知が抑制される。停止したターン内で結果を処理する。
- Kilo 再起動で監視が消えた場合の例外として、セッション開始時点で前回のビルドが走っていたはずなら `status` を1回だけ確認して状態を把握する。
- 待機中はビルドと独立した読み取り中心の作業（静的解析・既存資料照合・記録）を進める。ビルド対象ソース・生成物・build directory を同時に変更・削除しない。
- 高頻度ポーリングと同じログの繰り返し確認をしない。

## 実コマンド（現行）

長時間ビルドは共通 launcher で起動し、エージェント側は起動直後に別の作業へ進む。

```text
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug> -Command "cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" status <slug> -OutputDir scratch
```

runner 実行も同じ launcher で独立起動できる。

```text
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug> -Command "& 'scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe' 'scratch\extracted\SLPM_666.60'" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" stop <slug> -OutputDir scratch
```

- `status` は通常使わない。プラグイン監視が消えた場合のフォールバックとしてのみ使う。
- 成果物: `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe`
- 許容される既存警告: `LNK4006`（raylib / user32 重複定義）、`LNK4088`（/FORCE によるイメージ生成）
- runner はセッション終了前に `background_build.ps1` の `stop` で停止する

## 関連

- `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md`（判断の記録）
- `docs/ai/rules/ps2recomp-scratch-and-diagnostics.md`
- `docs/TEST_STRATEGY.md` §「Phase 別の検証コマンド」
