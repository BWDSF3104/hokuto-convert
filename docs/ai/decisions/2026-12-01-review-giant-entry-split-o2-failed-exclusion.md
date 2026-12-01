# Review巨大関数 entry switch split `/O2` 検証結果と exclusion方針

**作成**: 2026-12-01 16:43 JST
**関連**: `docs/ai/decisions/2026-12-01-review-giant-od-split-hybrid-policy.md`

## 検証対象

- original giant source: `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated/FUN_001cc430_0x1cc430.cpp`
- split experiment source: `scratch/review_giant_split/FUN_001cc430_split.cpp`
- transformation: original first `switch (ctx->pc)` の `200,486` case を `49` 個の `4096`-case nested switch へ分割。
- compile test: isolated `/O2`, `docs/ai/tmp/run_review_split_o2_test.ps1`, background id `bgp_23072f61c001vmRObR9WdDNCp2`。

## 実測

### split `/O2` test

- `16:12:53` cl PID `13484` 開始。
- `16:28` 時点:
  - CPU `927.47s`
  - WorkingSet `4.07 GB`
  - Private `10.24 GB`
  - obj未生成
- `16:38` 時点:
  - CPU `1677.56s`
  - WorkingSet `1.77 GB`
  - Private `1.84 GB`
  - obj `0` bytes @ `16:35:28`
- `16:43` 時点:
  - CPU `2018.52s`
  - WorkingSet `2.81 GB`
  - Private `4.37 GB`
  - obj `0` bytes
- cl PID `13484` と wrapper を停止した。

## 判定

- entry switchだけを4096-caseへ分割しても、`FUN_001cc430` 全体を1つの C++ translation unitとして残す限り MSVCのメモリ/最適化問題は解消しない。
- 分割実験は成功と見なさない。
- Review hybrid評価を先に進めるなら、`FUN_001cc430` を「完全に同じ意味で1ファイル编译可能にする」より先に、以下を優先する:
  1. `FUN_001cc430` をReview buildから除外したrunnerを作り、candidate供給に必要な最小function subsetを特定する。
  2. 除外 runnerが起動・diagnostic candidate供給を維持できるなら、Review evidenceでは巨大関数本体を不要と判断する。
  3. 除外が成立しない場合のみ、label/block単位で関数分割・translation unit分割・外部 dispatcher化を検討する。

## 禁止

- 巨大 sourceをそのまま main crash vendorやReview runnerに投入すること。
- entry switch chunkを「解決済み」として Review buildへ適用すること。
- 巨大関数本体の再compileに無期限待機すること。

## 次の実働

- Review treeでは、まず `FUN_001cc430` exclusion build experimentを scratch で行う。
- FPS側は host pacing gate `fps_remote_gate_host_fps_1000_1` を remote vendor_fps で実施中。これは Review giant解決とは分離している。
