# iop delta 既定 ON 判定分岐（2026-12-23）

現状: 適用・precheck・nested commit `e69dd7d`・dev precheck PASS（48 秒）済み。judge `iop_delta_default_on_judge`（`unified-release-ltcg-judge-114`）進行中。変更は `ps2xIOP/src/iop_subsystem.cpp` のみ・generated `5d362f5f…` 不変。

## 判定基準

- judge manifest: vendor `e69dd7d`・generated `5d362f5fc09ba2b3c7c5f54a2f2fa83d8f09261460a3e2a9030e3d1a28a47f43`・flagcheck PASS・exe 更新日時/サイズ確認（exit 0 だけでなくログ末尾・成果物併せて）。
- harness delta/full（**env 未設定**・既定 ON を実測）: exit 0・1200 frames・`first_mismatch_frame=-1`・`load_failed=false`・全 depth サンプリング。d1/d8 p50 を既定 OFF judge（d1 7,424.5µs・d8 16,823.8µs／full d1 5,278.2µs・d8 32,463.5µs）と同等以上に悪化していれば FAIL 扱い。
- verify（`iop-delta-default-on-verify-114`・env 未設定）: 両 seat `inBattle=1`・決定論 mismatch=0／3,002 frames。
- save-breakdown（`iop-delta-default-on-save-breakdown-114`・env 未設定）: `iopSubsystem` us/save が既定 OFF 実測（53µs/save）より低下していることを確認。

## PASS 分岐

```powershell
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug iop_delta_default_on_harness -Profile rb-harness-114 -Detached
#    -> 完了後 rb_harness_judge_delta1.json: pass=true・mismatch -1・load_failed=false を確認
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug iop_delta_default_on_harness_full -Profile rb-harness-full-114 -Detached
#    -> 同様に rb_harness_judge_delta0.json を確認
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug iop_delta_default_on_verify -Profile iop-delta-default-on-verify-114 -Detached
#    -> seat err log を .114 から取得し verify_battle_established.py / checksum_seat_compare.py で判定
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug iop_delta_default_on_save_breakdown -Profile iop-delta-default-on-save-breakdown-114 -Detached
#    -> PASS なら次点 sub_00239440 を投入する（stage2-239440-verdict-branch.md の投入コマンド列）。
```

## FAIL 分岐（harness・verify・step のいずれか）

即時戻し（exe 差し替えなし・次 run から適用）:

```powershell
# 全 run に PS2X_IOP_DELTA=0 を設定すると従来挙動へ bit-identical に戻る（env だけの戻し・commit 不要）。
```

恒久戻し（nested commit の取り消し）:

```powershell
git -C scratch/vendor_unified/PS2Recomp revert --no-edit e69dd7d
git -C scratch/vendor_unified/PS2Recomp log --oneline -2
#    -> dev precheck -> unified-release-ltcg-judge-114（vendor HEAD は revert commit・generated は 5d362f5f… のまま）
#    -> harness delta/full（env 未設定）で step 復旧を確認し、棄却理由を task ファイルに記録する。
# 次は sub_00239440 へ（既定 ON 棄却は stage 2 投入を止めない。generated は不変のため staging_239440_next はそのまま使える）。
```

## 判定記録

- 判定結果は task ファイルに §6.17x として記録し commit+push する。
- 既定 ON の最終確認は朝のユーザー判断待ち（暫定判断）。FAIL の場合は即時戻し（env `=0`）を優先し、恒久戻しは朝の判断後に行う。
