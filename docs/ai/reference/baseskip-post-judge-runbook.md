# PS2X_LOAD_BASE_SKIP judge 後 投入 runbook（2026-12-23）

対象: nested `330b308`（既定 OFF・世代判定で同一 base 再ロードの全量 memcpy 省略）。
judge slug: `load_baseskip_judge_114_r2`（profile `unified-release-ltcg-judge-114`・precheck PASS・19:53 JST 投入）。
初回 `load_baseskip_judge_114` は未コミット reporter 修正で vendor clean gate 拒否（exit 1・19:48・build.log 実査済み）。
reporter 修正は `docs/ai/tmp/reporter_valuecopy_defensive_fix.patch` へ退避済み（未検証・未コミット）。

## 1. judge 完了確認（終了コードだけでは判定しない）

1. 通知受領後、リモート status を実査する:
   `\\192.168.2.114\Build\jobs\load_baseskip_judge_114_r2\.status`（`state=done`・`buildExit=0`・`runExit=0`）と `build.log` 末尾。
2. manifest 照合（`docs/ai/tmp/verify_remote_manifest.ps1`・UNC 用）:

   ```powershell
   pwsh -NoProfile -File docs/ai/tmp/verify_remote_manifest.ps1 -ExePath '\\192.168.2.114\Build\HokutoConvert\scratch\build\PS2Recomp_unified_release_ltcg_114\ps2xRuntime\Release\ps2EntryRunner.exe' -ExpectedVendor 330b308 -ExpectedGenerated 11a334f2a4a490ace456eceb07785c3ae66914309bf2e786250146fd0061db55
   ```

   期待: vendor `330b308*`・generated `11a334f2…`・exe 実サイズと manifest 一致・flagcheck pass・mtime が judge 投入後。
3. 不一致・flagcheck FAIL・mtime が旧 exe の場合は harness を投入せず、build.log の `error C`／`error LNK` を実査して原因を特定する。

## 2. harness 投入（順序固定・直列）

delta を先に、PASS 確認後に full。いずれも `-Detached`・完了は通知待ち（ポーリング禁止）。

```powershell
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug load_baseskip_harness_delta -Profile rb-harness-baseskip-delta-114 -Detached
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug load_baseskip_harness_full -Profile rb-harness-baseskip-full-114 -Detached
```

- 両プロファイルとも `run_rb_harness_114.ps1 -Frames 1200 -Delta 1|0 -Tag baseskip -BaseSkip`（`PS2X_LOAD_BASE_SKIP=1`・depths `1,2,4,8`・every 32）。
- 出力: `scratch\rb_harness_baseskip_delta1.json`／`scratch\rb_harness_baseskip_delta0.json`（.114・`relay_artifacts` へ帰送）。

## 3. 判定基準

- 必須ゲート（両モード）: `pass=true`・`first_mismatch_frame=-1`・`load_failed=false`・全 depth count ≥ 8。
  - いずれかが崩れたら即時 OFF 復帰扱い（既定 OFF のまま）とし、base skip 発火の誤判定を疑って帰属調査へ（性能主張なし）。
- 性能比較（基準は Stage 4 pilot の同 judge generated `11a334f2…`・`PS2X_LOAD_BASE_SKIP` 未設定）:

  | モード | 基準 d1 p50 | 基準 d8 p50 | 改善条件 |
  |---|---|---|---|
  | delta | 7,418.3 µs | 17,008.9 µs | d1・d8 とも改善（2% 未満でも記録・採用判定は下記） |
  | full | 5,381.9 µs | 32,802.8 µs | d1・d8 とも改善 |

- 採用判定: 必須ゲート PASS かつ delta d1・d8 双方 2% 以上改善（Stage 4 pilot と同基準）で「採用候補」。1% 未満・片側のみ改善・full のみ改善は「保持・既定 OFF 維持」。p95 が基準比 +100 µs 超で悪化する場合は不採用（judge-criteria-redesign-2026-12-23）。
- 記録: task ファイル §6.185 に slug・manifest 実値・JSON 全 depth（count/p50/p95）・基準比を併記する。期待外の改善があっても、発火頻度（skip 回数）の計測が無い限り「base skip が効いた」と帰属しない。

## 3.5 新規プロファイル／脚本追加時の投入前 precheck（2026-12-24・実害あり）

初回 `load_decomp_verify_on`（2026-12-24 03:08 JST）が runExit=-196608 で失敗した
原因: `background_build_remote.ps1` は `runOnly` プロファイルで `Invoke-Sync` を
飛ばす（`if ($SyncOnly -or -not $runOnly)`）ため、新規追加した
`docs/ai/tmp/load_decomp_verify_114.ps1` が .114 に存在せず、さらに
`\\192.168.2.114\Build\relay\profiles.json` が canonical より 2 プロファイル
古かった（163 vs 165・`check_relay_profiles.py` DRIFT）。タスクは
「did not reach Running within 15 seconds」→ worker 直接実行で
「unknown profile」→ 同期後も脚本欠落、と 3 段階で表面化した。

投入前に機械的に確認する項目（新規プロファイル／新規脚本の追加時）:

1. `python tools/build/check_relay_profiles.py` → `MATCH`（canonical 165 プロファイルと
   live の SHA256 一致）。DRIFT なら canonical を live へ `Copy-Item` して再実行し
   `MATCH` を確認する。
2. `runOnly` プロファイルなら、まず `-SyncOnly` ジョブを投入し、完了後に
   `\\192.168.2.114\Build\HokutoConvert\docs\ai\tmp\<script>.ps1` の実在を
   `Get-Item`＋SHA256 一致で確認する。**`docs/` は `Invoke-Sync` の対象外**
   （対象は `.` 非再帰／`scratch\vendor_unified`／`vendor\unified`／
   `scratch\extracted`／`runner_sources`／`runner_config`／`tools` のみ）で、
   `-SyncOnly` だけでは脚本は届かない。`docs/ai/tmp/` の脚本は手動で
   `Copy-Item` し、ハッシュ一致を確認する。
3. 脚本の vendor チェック（`StartsWith`）が現行 nested HEAD と一致していること。
4. 投入後は 1 回だけ status を確認し、タスクが `Running` に達しない場合は
   worker を直接実行して実エラー（unknown profile／脚本欠落）を確認する。

## 3.6 verify 脚本の恒常配置（2026-12-24・実施済み）

案比較: (A) `docs/` を sync 対象に追加 — 不可（`docs/` 6.1GB・`docs/ai/tmp/`
6.1GB・4738 ファイルで毎回 robocopy する）。(B) 脚本＋入力を `tools/`
（sync 対象・2.2MB・345 ファイル）へ移す — **採用**。(C) 投入時 precheck で
ハッシュ照合自動化 — (B) と併用可だが単独では手動コピーの運用が残るため補助。
実施: `load_decomp_verify_114.ps1`／`load_decomp_verify_off_114.ps1` と
`vs2p_mash_p1/p2.txt` を `tools/rollback_gate/` へ移し、プロファイルの
`runCommand` を tools 配置に更新（canonical publish で MATCH 確認）。
`docs/ai/tmp/` の旧コピーは残置（gitignored・参照用）。

## 4. judge が通常より長く building の場合の確認手順

通常は投入から数十分で `state=done` になる。`state=building` が 1 時間を超えたら
通知待ちのままにせず、以下を 1 回だけ確認する（ポーリングしない）:

1. リモート状態: `\\192.168.2.114\Build\jobs\<slug>\.status`（`state`／`pid`／`detail`／
   `updated`）と `build.log` の最終行・更新時刻。`build.log` が 10 分以上
   更新されていなければ stale の疑いがあるため、pid の生存を確認する。
2. 成果物: `scratch\build\PS2Recomp_unified_release_ltcg_114\ps2xRuntime\Release\`
   の `ps2EntryRunner.exe` の更新日時・サイズが投入前に戻っていないこと。
3. ホストゲート: 録画プロセス稼働中でも judge（build）自体は投入済みのまま
   進む。`build.log` が進んでいれば待機し、止まっている場合のみ
   `background_build_remote.ps1` の再投入を検討する（投入済みジョブの二重投入は禁止）。
4. 完了判定は従来どおり §1（`.status` の `state=done`＋manifest 照合）で行う。
   終了コードだけでは判定しない。

## 5. 既知の限界

- skip は「base キャプチャ以降に書き込み／復元が一切無く、直近 full load の世代と一致」の場合のみ発火する。harness の通常パターン（save→load の繰り返し）では発火しない可能性がある。その場合は burst が基準と同等でも判定は「機構無害・寄与未実証」であり、次候補の設計へ進む。
- `PS2X_LOAD_BASE_SKIP` は既定 OFF。既定化は別途ユーザー判断。
