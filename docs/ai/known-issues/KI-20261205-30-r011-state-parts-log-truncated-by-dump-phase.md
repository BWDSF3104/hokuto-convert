# KI-20261205-30: r011 state-parts 行が r013 dump-phase ログと混線することがある

**Status**: 未解決・非 blocker
**Date**: 2026-12-05

## Symptom

`fps_input_stage0_baseline_4` の remote run log で `[r011:state-parts] vblank=8000` 行が次のように切れて混線した。

```text
ram=0x907cc4[r013:dump-phase] rdram_done
```

同一 run の `[r011:state-hash] vblank=8000` 行には完全な `ram=0x907cc4b09490ad21` が出ていた。

## Impact

`tools/analysis/r011_state_hash_compare.py` は `[r011:state-parts]` の hex 値も読むため、混線した baseline log を scenario log と直接比較すると `parts_ram` だけ vblank=8000 で first diff が出た。これは guest state の非決定ではなく、ログ出力の混線 artifact。

## Evidence

- `scratch\fps_input_stage0_baseline4_relay_run.log` line 7524:
  - `ram=0x907cc4[r013:dump-phase] rdram_done`
- `scratch\fps_input_stage0_scenario4_relay_run.log` line 7528:
  - `ram=0x907cc4b09490ad21`
- 生ログ比較:
  - `FIRST_DIFF field=parts_ram vblank=8000`
- sanitized copy 比較:
  - `verdict=DETERMINISTIC fields_first_diff={}`

## Workaround

- state compare 用には `[r011:state-hash]` 行を優先する。
- `[r011:state-parts]` を使う場合は、行末尾の `[r013:dump-phase]` 混線を除去した sanitized copy を作ってから比較する。
- 今回の sanitized copy 作成スクリプト: `docs\ai\tmp\sanitize_r011_compare_logs.py`

## Future fix candidate

- `docs/ai/tmp/sanitize_r011_compare_logs.py` のような ad-hoc 除去ではなく、`tools/analysis/r011_state_hash_compare.py` 側で混線ログを無視または repair する。
- runtime 側では `[r013:dump-phase]` 出力が `[r011:state-parts]` の同一 line 内へ混入しないよう output atomicity を確認する。
