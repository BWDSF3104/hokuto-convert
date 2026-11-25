# KI-20261126-06: PS2Recomp 生成出力の worker queue 内部エラー

**Status**: Open
**Date**: 2026-11-26
**Related**: `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`

## 症状

`scratch\ps2recomp_hokuto_skip2.toml` で `output_worker_threads = 4` を指定して `ps2_recomp.exe` を実行すると、解析自体は完了したが生成出力段階で次が発生した:

```text
[error] output - Internal error: combined output completion queue is missing index 5580
```

同じ TOML で `output_worker_threads = 1` に変更すると正常完了し、Unhandled instructions `0`、errors `0` になった。

## 再現コマンド

```powershell
& scratch/build/PS2Recomp/ps2xRecomp/Release/ps2_recomp.exe scratch/ps2recomp_hokuto_skip2.toml
```

失敗時の TOML 設定:

```toml
single_file_output = true
output_worker_threads = 4
skip = [
  "sub_002C7D80",
  "sub_002EF348",
  "sub_002EEC88",
  "sub_002EE290",
  "sub_002C4BE0",
  "sub_002C5A18",
  "sub_002C49F0",
  "sub_002EF308",
]
```

## 回避

- `output_worker_threads = 1` を使う。
- 生成物: `scratch\ps2recomp_out_skip2\ps2_recompiled_functions.cpp` 等が正常生成された。

## 影響

- 大規模 ELF の生成出力を並列 worker で行う場合、PS2Recomp 側の queue 処理に不安定箇所がある可能性がある。
- 本プロジェクトのビルド計画では、まず worker 1 で生成し、必要なら worker 数を上げる検証を別途行う。
