# Decision: GS Step1診断のmain crash vendor反映は非干渉と判断

作成日: 2026-12-01

## 判断

FPS側 `scratch/vendor_fps` から main crash vendor `scratch/vendor` へ反映した GS Step1診断のみは、クラッシュ調査側の state / terminal / heap に非干渉と判断する。Step2 bounds-based batching は引き続き main反映禁止。

## 根拠

- `main_gs_diag_build`:
  - `exit:0`, elapsed `33秒`
  - exe `57,108,480` bytes @ `2026-12-01 14:25:43`

- `main_gs_diag_1_run`:
  - `exit:0`, elapsed `38分48秒`
  - log `1,455,075` bytes @ `15:13:20`
  - terminal:
    - `[r004:diag] scheduler-collect-complete reports=1 last_pc=0x1fb5f0`
    - `Game thread returned. PC=0x1fb5f0 RA=0x280f38`
  - heap:
    - `heapEnd=0x1fcb180`
    - `callbackTop=0x1fd4000`
    - `minGap=0x10e80`
    - `worstGap=0x8e80`
    - `allocFailCount=0`
    - `guardHits=0`

- state compare:
  - command: `python tools/analysis/r011_state_hash_compare.py scratch/diag127_fast_1fb770_run.log scratch/main_gs_diag_1_run.log`
  - result: `DETERMINISTIC`
  - common vblank `100..30700`
  - `fields_first_diff={}`

- candidate harvest:
  - command: `python tools/r004/r004_harvest_run_targets.py --log scratch/main_gs_diag_1_run.log --out scratch/r004_candidates_main_gs_diag_1.txt --generated-dir scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated --register scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp`
  - result: `candidate_count=1`, `verdict_counts={'REGISTER_BLOCK_ENTRY': 1}`
  - candidate: `0x1fb5f0`
  - audit: `NOT_REGISTERED / verdict=FAIL`. これは意図的に main crash vendorへ未applyの候補であり、diagnostics runによる regressionではない。

## GS診断から得た観測

- main crash vendor側の現行 GS では alone reasonがほぼ `reads_depth` に集中している。
  - 例: `alone_reasons frame_depth=0 reads_frame=0 reads_depth=... self_alias=0`
  - 例: `z_modes zte0=0 no_access=多数 read_only=0 write_only=0 read_write=0`
- これは main vendorに Step2 bounds batchingが入っていないため、depth条件で単独処理へ落ちる現状を示す診断データとして使える。

## 影響

- GS Step1診断は main crash sideに残す。
- Step2 bounds batchingは FPS隔離側でのみ検証を続け、visual/nonimpedance gateが揃うまで mainへ入れない。
- 次のクラッシュ側 candidate行動は `0x1fb5f0` を単独applyしない方針を維持する。Review hybrid / grouped evaluation側で扱う。

## 関連

- `docs/ai/decisions/2026-12-01-import-fps-gs-diagnostics-step1-main-vendor.md`
- `docs/ai/decisions/2026-11-30-fps-result-crash-analysis-nonimpedance-gate.md`
- `docs/ai/reference/ps2-performance-baseline.md`
- `docs/ai/reference/r004-dispatch-candidate-loop.md`
