# PCSX2 CPU-only 動作と長時間ビルドの background 実行

**Date**: 2026-11-26
**Status**: 採用（2026-11-27 に長時間ビルドの正典起動を `Common_Operations/scripts/background_build.ps1` へ更新）
**Related**: `AGENTS.md`, `docs/ai/known-issues/KI-20261126-07-ps2entryrunner-boot-reaches-tick-130.md`, `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`, `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`

## 決定

- PCSX2 を調査に使う場合は、GPU アクセラレーションやハードウェアレンダリングを有効にしない。CPU/software レンダリングで動作させる。
- PS2Recomp や `ps2EntryRunner` の再ビルド、runner 実行のような長時間コマンドは foreground で待たず、`S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1` の `start` で独立起動する。ビルド待機が目的にならないよう、起動後は別の作業へ進む。完了確認は後で `status`、ログファイル、成果物の更新日時/サイズで行う。
- ユーザーが示した「やり方の指示」は、その場限りではなく `docs/ai/decisions/` に記録し、`AGENTS.md` から導線化する。

## 背景

- ローカルエージェントが GPU を占有しているため、PCSX2 の GPU 描画やハードウェアアクセラレーションを有効にしたまま調査すると競合する。
- `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner` は生成コードが大きく、通常の shell timeout で切れる可能性がある。
- `ps2EntryRunner.exe` の実行も boot 到達後に長時間継続するため、ログ保存と background 実行が必要。

## 運用

### PCSX2

- PCSX2 を導入・実行する際は、GS renderer を software/CPU 側へ寄せる。
- GPU plugin、hardware acceleration、GPU 依存のプラグインを有効にしない。
- PCSX2-MCP や GUI 経由で起動する場合も、CPU-only 設定を先に確認してから使う。
- PCSX2 が未導入の段階では、この決定は導入時の必須条件として扱う。

### 長時間ビルド・実行

- 長時間ビルドは `background_build.ps1 start` で開始し、エージェントは他の調査を続ける。例:

```text
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug> -Command "cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch
```

- `background_build.ps1 status <slug> -OutputDir scratch` で `running`, `exit:0`, `exit:<code>`, `launch-failed`, `stale` を区別する。ビルド完了まで foreground で待たない。
- runner 実行も同じ launcher で起動する。例:

```text
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug> -Command "& 'scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe' 'scratch\extracted\SLPM_666.60'" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch
```

- `background_process` は短時間コマンドまたは ready 検知が必要な場合に限定する。長時間ビルドの正典起動は `background_build.ps1` に統一する。
- PowerShell の `&`、`nohup`、`disown` などで自前 background 化しない。

## 影響

- `AGENTS.md` に PCSX2 CPU-only と background 再ビルドの導線を追加する。
- 今後の R004 診断・R005 PCSX2 比較・R009 状態保存検証では、GPU 競合を避けるため PCSX2 の CPU-only 設定を前提にする。
- 長時間ビルドの待ち時間は `background_process` で扱い、shell timeout を失敗として扱わない。
