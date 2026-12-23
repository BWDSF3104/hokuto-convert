# Rule: PCSX2 は CPU-only・長時間ビルドは待機しない

**Status**: 有効（恒久ルール・ユーザー指示由来）

## PCSX2

- ローカルエージェントが GPU を占有するため、調査で PCSX2 を使う場合は **GPU アクセラレーション・ハードウェアレンダリングを有効にしない**。CPU / software レンダリングで動作させる。
- PCSX2 の導入とバージョン記録は R005 / R009 の実測時に行い、`docs/ai/tasks/` の該当タスクと `docs/TEST_STRATEGY.md` へ記録する。

## 長時間ビルド・runner 実行

- foreground で待機しない。長時間ビルドと runner 実行は `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1` の `start` で独立起動し、監視で待機しない。`start` は専用フォルダ `\Kilo\BackgroundBuild\` の on-demand スケジュールタスクとして自動切り離し、完了後に自動削除される（2026-12-23）。起動出力の `next:` 行に待機指示（完了は通知で受ける／並行作業へ／スリープ・ポーリング禁止）が提示される。短時間コマンドに限り `background_process` を使える。
- 完了確認は `bg-build-notify` プラグインが状態ファイルを監視し、ビルドが終端状態になった起動セッションへ `[bg-build-notify]` で始まる合成メッセージを差し込む方式を使う。エージェントは完了を能動的に確認しに行かない。ビルド完了確認のためだけに `schedule_wakeup`、cron、定期 `status` 確認は使わない。
- 継続監視（runner の tick 監視など）は `background_build.ps1 start` 前に OutputDir へ `<slug>.watch.json` を置き、プラグイン通知で受け取る。ログで判断できる監視に `schedule_wakeup` は使わない。`schedule_wakeup` はプラグインで検知できない外部サービスの状態変化などにだけ使う。
- `[bg-build-notify]` を受け取ったら完了イベントとして扱い、メッセージ内の `state:` とログ末尾を確認し、加えて成果物の更新日時とサイズを自分で確認する。完了判定は次を併せて確認する。成果物の存在だけでは成功としない:
  1. プロセス終了と終了コード
  2. ビルドログ末尾
  3. 成果物の更新日時とサイズ
- `state:` の意味:
  - `exit:0`: 正常終了
  - `exit:<0以外>`: 失敗。ログ末尾を読んで原因を切り分ける
  - `launch-failed`: 起動自体に失敗
  - `stopped`: そのセッション以外から停止された。中断として扱い、理由なく勝手に再起動しない
  - `stale`: プロセスが状態を書かずに消えた場合、またはログが長期停止（既定 2 時間・v2.6 から log-stall 判定）して死亡／pid 再利用と判断された場合。通知に証拠（ログ停止時間・pid 状態）を含む。**stale 通知後は状態ファイルがクリーンアップされ監視から外れる — この job の完了通知は今後届かない**。成果物が必要ならログ末尾と成果物を手動で確認する
  - `lost`: 状態ファイル自体が消失した
  - `timeout-running`: 45分経過の中間通知。完了ではない。ポーリングや状態確認はせず、現在の作業を続ける
- 継続監視 `<slug>.watch.json` の現行テンプレ:
  - GS raster 律速で `[run:tick]` が sparse になる遷移域では、tick 停滞だけでは本物のハングと区別できない。run88・89・90 で `progress-stalled` が連続誤発火した。
  - 次回以降に生成する runner 用 watch.json は、`progress-stalled` だけは無効化し、ログ完全停止だけを検知する。プラグイン自体は変更しない。
  - tick target あり:
    `{ "preset": "ps2tick", "logStallSeconds": 300, "progress": { "target": <目標tick>, "stallSeconds": null } }`
  - 目標 tick が無い run:
    `{ "preset": "ps2tick", "logStallSeconds": 300, "progress": { "stallSeconds": null } }`
  - `progress.stallSeconds: null` はプリセット `ps2tick` の `stallSeconds=180` を打ち消し、`progress-stalled` だけを無効化する。`progress.target` 到達通知と終端メッセージへの `progress:` 併記は従来通り使う。
  - `logStallSeconds: 300` はログが 5 分間完全に更新されなかった場合のみ `log-stalled` として検知する。
  - 自動停止方式では必要な通知は `pattern-matched`（`missing-target`／`s1tbl`／`collect-complete`）と終端通知で足りる。
  - `ps2tick` は `tick=(\d+)` を抽出するが、上記により正常な sparse tick を progress-stalled として扱わない。
  - 追加監視は `patterns` に正規表現を書く。
- 継続監視で追加で届く通知:
  - `progress-target-reached`: 進捗が目標値に到達。プラグインはプロセスを止めていない。止めて集計へ進むかは自分で判断する。
  - `progress-stalled`: 進捗値が一定時間進んでいない。現行 runner watch テンプレでは `stallSeconds: null` により無効化。既存の古い watch.json で届いた場合は GS sparse tick の誤発火候補として扱い、単独で停止判断にしない。
  - `pattern-matched`: `<slug>.watch.json` の `patterns` に書いた正規表現の行が出現した。`label:` と一致行が通知に含まれる。
  - `log-stalled`: プロセス生存中にログが一定時間更新されていない。現行 runner watch テンプレでは 300 秒で検知する。
- 進捗を設定したビルドでは、終端通知と `timeout-running` 通知に最新の `progress:` が併記される。
- 複数ビルドを同時起動した場合は `name:` でどのビルドの通知かを区別する。`<slug>.notify-done` は二重通知防止マーカーであり触らない。プラグイン自体は変更対象外。
- プラグイン監視はプラグイン配置後に起動（再起動）された Kilo セッションだけで有効。再起動前に起動されたビルドは監視されない。ビルド自体は独立プロセスとして継続し、状態ファイルとログは残る。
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

runner 実行も同じ launcher で独立起動できる。tick 監視を使う run では、`start` 前に `scratch\<slug>.watch.json` を作成してから起動する。

```json
{
  "preset": "ps2tick",
  "logStallSeconds": 300,
  "progress": {
    "target": 30000,
    "stallSeconds": null
  }
}
```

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
