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

## 4. 既知の限界

- skip は「base キャプチャ以降に書き込み／復元が一切無く、直近 full load の世代と一致」の場合のみ発火する。harness の通常パターン（save→load の繰り返し）では発火しない可能性がある。その場合は burst が基準と同等でも判定は「機構無害・寄与未実証」であり、次候補の設計へ進む。
- `PS2X_LOAD_BASE_SKIP` は既定 OFF。既定化は別途ユーザー判断。
