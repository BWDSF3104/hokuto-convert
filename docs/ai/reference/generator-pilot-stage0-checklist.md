# 生成器 pilot 段 0（対象関数集合の段階追加仕組み）の実装前チェックリスト（2026-12-23・実装前・未着手）

`generator-pilot-workplan.md` の段 0。対象関数集合の仕組みを実装する前のチェックリスト。完了条件は「対象集合が空のとき全量再生成の差分が 0 件」である。

## 変更ファイル

- `scratch/vendor_unified/PS2Recomp/ps2xRecomp/include/ps2recomp/types.h`: `RecompilerConfig` に `std::vector<std::string> shadowTargetFunctions` を追加（`skipFunctions` と同型・`types.h:187` の隣）。
- `scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/config_manager.cpp`: TOML キー `shadowTargets` の読み書き（`loadConfig` の `:100` 付近・`saveConfig` の `:298` 付近）。
- `scratch/vendor_unified/PS2Recomp/ps2xRecomp/include/ps2recomp/code_generator.h`: `CodeGenerator` に対象関数集合の参照（`isShadowTarget(functionName)` のヘルパー）。
- `scratch/vendor_unified/PS2Recomp/ps2xRecomp/src/lib/code_generator.cpp`: 設定から対象関数集合を保持し、発行時に `isShadowTarget` を参照できるようにする。

## 検証コマンド

```powershell
# 1. 既定（対象集合が空）の全量再生成で差分 0 を確認する
#    （生成器ビルド -> 再生成 -> 現行 live との差分検査）
python tools/analysis/generated_equiv_gate.py <再生成先> scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated
#    -> ハードゲート違反 0 件・count drift 0 を確認する。
# 2. smoke compile（対象集合が空のとき）
pwsh -NoProfile -File docs/ai/tmp/smoke_compile_part.ps1 -Part 007
# 3. dev precheck
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start gen_stage0_devprecheck -Command "pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch
```

## 合格条件（段 0 強化・外部レビュー反映）

- **空対象時は旧発行経路を完全維持する**: 対象関数集合が空のとき、全量再生成の出力が現行 live（後段変換適用済み）と `generated_equiv_gate.py` のハードゲートで一致する（差分 0 件・count drift 0）。**連続 2 回の再現**を確認する（同一入力 ELF から 2 回再生成し、両回とも差分 0 件であること）。
- **設定は fail-closed**: 存在しない関数 ID・重複・読み込み失敗はエラーとして処理し、既定は空集合。設定ファイルの読み込みに失敗した場合は現行発行のまま継続せずエラー終了する。
- **1 パス目は読み取り専用**: 対象関数集合の判定は読み取り専用で行い、旧発行状態を変更しない（発行モードの切り替えは 2 パス目以降）。
- `config_manager` の `shadowTargets` 読み書きが `skipFunctions` と同型に動作すること（設定ファイルに `shadowTargets = ["sub_001D64B0_0x1d64b0"]` を書くと `RecompilerConfig.shadowTargetFunctions` に格納される）。
- 生成器変更が `ps2xRecomp` の他機能に波及しないこと（`ps2xRecomp` のビルドが通る）。

## 注意

- 段 0 のみでは生成物は変わらないため、judge 枠は差分 0 の確認用に 1 回だけ使う（`generator-pilot-workplan.md` の段 0）。
- 対象関数集合の設定は env 変数ではなく設定ファイル（`config.toml`）で管理する（`generator-pilot-undefined-decisions.md` の既定案）。
