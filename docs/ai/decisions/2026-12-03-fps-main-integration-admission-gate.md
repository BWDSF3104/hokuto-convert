# 2026-12-03 FPS 改善の main 統合前提と gate 不通過時の切り分け方針（その8）

**ステータス**: 適用中
**関連**: `docs/ai/decisions/2026-12-03-fps-runner-notification-exception.md`、`docs/ai/decisions/2026-12-03-fps-perf-window-comparison-design.md`、`docs/ai/decisions/2026-11-30-fps-source-separation-external-review-v3.md`、`docs/ai/decisions/2026-11-30-fps-result-crash-analysis-nonimpedance-gate.md`

## 指示（2026-12-03・その8）

その7（DriveReview v3 FPS 側適用の完遂）への補足方針として、次を決定した。

1. FPS 改善の `scratch/vendor_fps` 分離は、安全に評価するための一時的な措置であり、最終形は main dispatch tree `scratch/vendor` への統合である。分離したまま完結させる前提で計画を閉じない。理由は、ゲームとして成立する FPS が本線側に必要であることと、低 FPS がランナー実行時間を通じて調査サイクル全体の効率を下げていること。
2. `pure speed control run` と state / audit の nonimpedance gate は、FPS 側採用の判定ではなく、main 統合の admission として扱う。
3. nonimpedance gate（state hash の `DETERMINISTIC` 判定）が不通過の場合、Step2 を丸ごと不採用にしない。Step2 を構成する小変更ごとに A/B 比較を行い、次を測る。
   - state hash が基準 run と一致するか。
   - demo 区間の `host_avg` への寄与。
4. 決定論を壊している小変更が特定でき、その FPS 寄与が小さい場合は、その小変更だけを落とした形で Step2 の残りを統合候補とする。
5. 切り分けの結果、どの小変更が原因か、および各小変更の FPS 寄与数値を報告に含める。
6. 最初の state diff が sched / RAM の早い時点に出ている場合は、原因が個別の小変更ではなく batch 化に伴う GS 完了タイミングのずれである可能性がある。その場合は小変更単位では解消しないため、その旨を切り分け結果として明示し、統合可否の判断材料として報告する。

## 適用範囲

- DriveReview v3 Step1 / Step2 / Step3 の FPS 側検証列。
- 現在の `scratch/vendor_fps` 側 `QueuePrimitive` bounds-based 置換を含む Step2 評価。
- main dispatch tree への反映判断。この決定自体は main 側ファイル変更を許可するものではなく、統合可否の判断材料と検証手順を定める。

## 実装上の扱い

- `fps_v3_pure_speed_control_1` の結果は、FPS 側のみで完結させるための control ではなく、main 統合可否を判断するための admission 材料として扱う。
- `fps_full_rebase_gate_2` の state / audit 結果は nonimpedance gate 前進の材料だが、pure speed 結果なしでは main 統合を確定しない。
- nonimpedance gate 不通過時は、Step2 全体を reject せず、小変更単位で次を候補とする。
  - 空 bounds の早期 return。
  - depth read/write span 分離。
  - primitive bounds ベースの page span 化。
  - 必要に応じて GS upload / batch flush 完了タイミングだけを変える候補。
- A/B 比較は同じ基準 run に対し、変更単位の追加・除去で次を記録する。
  - state hash 比較: `DETERMINISTIC` / `NON_DETERMINISTIC` と最初の diff 区間（sched / RAM / CPU / ctx / gpr）。
  - FPS 比較: `demo:9000-13700` を主窓として `host_avg`、必要なら `low`、`high`、`untracked/s`、`upload/s`、`transfer/s`、`flush_transfer/s`。

## 判断ゲート

- main 統合候補と見なすのは、次を満たす場合のみ。
  - nonimpedance gate を通過する。
  - pure speed control で wall time または demo 区間 host_avg に意味ある改善が確認できる。
  - 視覚・安全 gate が維持される。
- nonimpedance gate 不通過時は、上記 A/B 分割の結果が出るまで Step2 全体の不採用を確定しない。分割で原因が個別小変更でなく batch 化に伴う GS 完了タイミングのずれと特定できた場合は、その旨と統合可否への影響を報告する。
