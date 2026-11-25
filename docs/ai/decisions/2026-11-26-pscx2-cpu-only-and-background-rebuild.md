# PCSX2 CPU-only 動作と長時間ビルドの background 実行

**Date**: 2026-11-26
**Status**: 採用
**Related**: `AGENTS.md`, `docs/ai/known-issues/KI-20261126-07-ps2entryrunner-boot-reaches-tick-130.md`, `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`

## 決定

- PCSX2 を調査に使う場合は、GPU アクセラレーションやハードウェアレンダリングを有効にしない。CPU/software レンダリングで動作させる。
- PS2Recomp や `ps2EntryRunner` の再ビルド、runner 実行のような長時間コマンドは foreground で待たず、Kilo の `background_process` で実行する。ビルド待機が目的にならないよう、通常は `start` で開始し、監視で止まらない。完了確認は後で `status` / `logs` / ログファイルで行う。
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

- 長時間ビルドは `background_process` の `start` で開始し、エージェントは他の調査を続ける。例:

```powershell
cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner > scratch\build_ps2EntryRunner.log 2>&1
```

- `monitor` は「ビルドが終わるまで待つ」目的では使わない。待機時間を作らない。完了確認は `status` / `logs` / `scratch\build_ps2EntryRunner.log` を後で見る。

- runner 実行はログを一意なファイルへ保存する。例:

```powershell
& "S:\Documents\Kilo_Commons\HokutoConvert\scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe" "S:\Documents\Kilo_Commons\HokutoConvert\scratch\extracted\SLPM_666.60" > scratch\ps2EntryRunner_runNN.txt 2>&1
```

- server や watcher として常駐させる場合だけ `start` を使う。ビルドやテストのように終了するコマンドは `monitor` を優先する。
- PowerShell の `&`、`nohup`、`disown` などで自前 background 化しない。

## 影響

- `AGENTS.md` に PCSX2 CPU-only と background 再ビルドの導線を追加する。
- 今後の R004 診断・R005 PCSX2 比較・R009 状態保存検証では、GPU 競合を避けるため PCSX2 の CPU-only 設定を前提にする。
- 長時間ビルドの待ち時間は `background_process` で扱い、shell timeout を失敗として扱わない。
