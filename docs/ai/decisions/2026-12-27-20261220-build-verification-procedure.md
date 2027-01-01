# 20日build成果物確認手順（完了通知後にすぐ実行）

**Slug**: `hist_20261220_release_ltcg_build_114`（profile `hist-20261220-build-114`）
**WorkRoot**: `C:\Build\HokutoConvert_20261220`

## 確認項目（終了コードだけでは完了としない）

1. ログ末尾とstatus: `scratch\hist_20261220_release_ltcg_build_114_run.log` の末尾・exit/buildExitを確認する。
2. exe: `\\192.168.2.114\Build\HokutoConvert_20261220\scratch\build\PS2Recomp_20261220_release_ltcg\ps2xRuntime\Release\ps2EntryRunner.exe` の更新日時・サイズ・SHA256を実物確認する。
3. sidecar/manifest: 同階層 `ps2EntryRunner.manifest.json` と `build-manifests\hist_20261220_release_ltcg_build_114.json` の存在・exe hash一致を確認する。
4. source: manifestのsource commitが `d09ce14586feb7961c9bb6892fa23443ac5690d7`、generated_partsが17件でhash一致することを確認する。
5. profile: 正本／live `check_relay_profiles.py` でMATCH（192件）を確認する。
6. exe条件: `python tools/build/check_run_exe.py -ExePath <exe>` で `RELEASE_OK` を確認する。dev exeは使わない。

## 次手

- 6項目を満たしたら `hist-20261220-ggpo-both-off-114`（`PS2X_IOP_RAM_PAGE_DIFF=0`・`PS2X_SPU2_RAM_SAVE_SKIP=0`）を投入する。満たさない場合は投入せず、ログ末尾から原因を特定する。
