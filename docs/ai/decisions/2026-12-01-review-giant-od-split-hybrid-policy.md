# Review巨大関数 `/Od` isolated検証と split/hybrid方針

**作成**: 2026-12-01 16:01 JST
**ステータス**: 判断方針

## 目的

Review Ghidra hybrid buildで巨大 source `FUN_001cc430_0x1cc430.cpp` がビルドを止め続けている。既存の `docs/ai/decisions/2026-12-01-review-giant-function-monitoring-and-od-test.md` の sample1/sample2監視方針を引き継ぎ、`/Od` isolated検証から次に進むべき手を確定する。

## 実測

### Review main build

- Review wrapper `review_ghidra_map_runner_build_1` は `15:49` JST で `stopped` にした。
- child `cl.exe` PID `11204` は `09:52:27` 開始、`15:45` 時点で CPU `22422.47`。
- `15:45` 時点:
  - WorkingSet `1.930 GB`
  - PrivateMemory `8.777 GB`
  - build logは `10:49:40` の `83,092` bytesで停止
  - `FUN_001cc430_0x1cc430.obj` は `0` bytes @ `10:50:02`
  - `ps2EntryRunner.exe` 未生成
- 判定: CPUは進むが成果物進行がない。巨大 source単体 translation unitの最適化として無期限待ちはしない。

### Isolated `/Od` test

- 使用ファイル:
  - source: `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated/FUN_001cc430_0x1cc430.cpp`
  - source size: `62,574,371` bytes
  - response: `scratch/review_od_test/FUN_001cc430_one_source.rsp`
  - intended obj: `scratch/review_od_test/FUN_001cc430_0x1cc430_od.obj`
- 実行: `docs/ai/tmp/run_review_od_test.ps1`
- `vcvars` 読み込み後に `CL.exe @rsp /nologo /Od /c` を実行。
- cl PID `16736` は `15:35:21` 開始。
- `16:01` JST 時点で:
  - CPU `1429.95s`
  - WorkingSet `4.384 GB`
  - PrivateMemory `9.461 GB`
  - obj未生成
  - 出力は C4653 PCH options warningのみ。
- 処理を継続させる理由が薄いため `16:01` JST で wrapperと cl PID `16736` を停止した。停止時 CPU `1461.50s`。

## Giant source structure audit

Analyzed scratch source `scratch/vendor_review/PS2Recomp/ps2xRuntime/src/runner/generated/FUN_001cc430_0x1cc430.cpp`:

- byte size: `62,574,371`
- line count: `1,616,652`
- function comment address range: `0x1cc430 - 0x2900c7`
- `switch`: `40`
- `case`: `200,965`
- label definitions: `200,487`
- first switch at line `21`: `switch (ctx->pc)`
- remaining `39` switches are `switch (jumpTarget)`
- largest gap between switches: line `1270413` to `1418723`, gap `148,310` lines
- smallest gap: line `1484055` to `1484508`, gap `453` lines
- no direct `FUN_xxxxxx` call lines matched by the generated-call pattern used by the audit.

Interpretation: this is not merely one ordinary function body. It contains a very large number of target-switch branches and label blocks. MSVC must build an enormous control-flow problem in one translation unit. Splitting along the existing `switch (jumpTarget)` boundaries is the natural first feasibility probe, but the semantic boundary must be validated before rewriting Review code.

## 解釈

- `/Od` でも `FUN_001cc430` は24分以上で objを出さず、メモリも約9 GBを保持した。
- 問題は `/O2` 最適化だけではない。巨大 generated functiontranslation unit自体がMSVCにとって処理不能に近い。
- `/MP` は translation unit単位並列なので、この1ファイルを分割しない限り救われない。
- Review hybrid評価を進めるなら、巨大 `FUN_001cc430` をそのまま1 translation unitとしてビルド対象にしない方針が必要。

## 採用する次方針

### 1. Giant split候補評価

`FUN_001cc430` を意味単位で分割できるか評価する。候補:

- Ghidra auditで確認した internal start候補を境界にする。
- dispatch targetや switch-like分岐を小さな関数へ切る。
- 分割後は `register_functions.cpp` の `= FUN_001cc430` 参照を split helperへ置き換える。
- 生成済み巨大 source自体は保持し、Review buildでは split sourceだけを使う。

### 2. Giant exclusion候補評価

`FUN_001cc430` がR004 dispatch evidence取得に必須かを分離する。必須でないなら:

- Review buildで `FUN_001cc430` を除外する。
- 参照先には diagnostic sentinelまたはstubを置き、その診断出力から candidate供給が成立するか見る。
- main crash treeへは持ち込まない。

### 3. 優先順位

まず split feasibility調査を優先する。Exclusionはsplitが短期で成立しない場合、または `FUN_001cc430` 自体がcandidate loopに不要だと確認できた場合のみ採用する。

## 禁止

- Review main vendorや main crash vendorへの巨大 source一括適用。
- 根拠のないheap容量変更やdispatch forced registration。
- `/Od` を使ったまま無期限待機。
- 巨大 sourceをそのまま `CL.exe` で処理し続ける反復。

## 関連

- `docs/ai/decisions/2026-12-01-review-giant-function-monitoring-and-od-test.md`
- `scratch/review_od_test/FUN_001cc430_one_source.rsp`
- `scratch/review_ghidra_map_runner_build_1.log`
- `scratch/build/PS2Recomp_review/ps2xRuntime/ps2EntryRunner.dir/Release/FUN_001cc430_0x1cc430.obj`
