# PS2X_LOAD_BASE_SKIP 寄与判定表（2026-12-23）

実装: nested `330b308`（既定 OFF・世代判定）。judge: `load_baseskip_judge_114_r2`
（manifest OK・vendor `330b308`・generated `11a334f2…`・exe 58,820,608B）。
判定手順: `baseskip-post-judge-runbook.md`。

## ほぼ 0 寄与の見込みの根拠（実装実査）

発火条件（`ps2_runtime.cpp` `loadState`）:

```cpp
baseSkip = load_base_skip::enabled() && m_hasLastFullLoad &&
           in.rdramSaveGeneration == g_ps2RdramWriteGeneration &&
           g_ps2RdramWriteGeneration == m_lastFullLoadGeneration;
```

- `in.rdramSaveGeneration` は base キャプチャ時点の世代、`m_lastFullLoadGeneration`
  は直近 full load 後の世代。両者が現在の世代と一致するのは、
  **base キャプチャ以降に guest/host 書き込み（`ps2MarkRdramDirty`）も復元
  （`loadState`／`loadStateDelta`／`loadStateBaseDiff`）も一切無い**場合のみ。
- harness（`rb-harness-114`）は load の直後に D フレームの step を実行し、
  step は rdram を書き換えるため、同一 base の再ロードが書き込み無しで
  連続することは通常の burst ループでは発生しない。
- delta モードでは loadState（full）自体が稀（anchor 32 フレーム毎）。
- したがって harness delta/full とも基準（Stage 4 pilot・同 generated
  `11a334f2…`・`PS2X_LOAD_BASE_SKIP` 未設定）と同等でも「機構無害・寄与未実証」
  が期待値であり、load p50 3,900µs の削減には寄与しない。
- 発火率の実測は `PS2X_LOAD_DECOMP` の `baseSkip n / loadState n`
  （`load-decomp-probe.md`・nested `80bc3f0`）で取得する。

## 判定表（harness 結果が出たら即断）

| 条件 | 判定 | 次手 |
|---|---|---|
| 必須ゲート FAIL（`pass=false`／`first_mismatch_frame != -1`／`load_failed=true`／count < 8） | 不採用・即時 OFF 復帰（既定 OFF のまま） | 発火の誤判定を疑って帰属調査（性能主張なし） |
| ゲート PASS かつ delta d1・d8 双方 2% 以上改善 | 採用候補 | 2-seat verify → 既定化は別途ユーザー判断 |
| ゲート PASS かつ改善 1% 未満・片側のみ・full のみ改善 | 保持・既定 OFF 維持 | 寄与なし扱い・load 次候補へ |
| ゲート PASS かつ基準と同等（±1% 以内） | 機構無害・寄与未実証（期待値） | `baseSkip n / loadState n` の実測で発火率を確認・次候補へ |
| ゲート PASS かつ p95 が基準比 +100 µs 超で悪化 | 不採用 | OFF 復帰・原因分類 |
| ゲート PASS かつ delta d1・d8 双方 2% 以上悪化 | 不採用（回帰） | OFF 復帰・原因分類 |

基準値: delta d1 7,418.3µs／d8 17,008.9µs、full d1 5,381.9µs／d8 32,802.8µs
（Stage 4 pilot・`pilot_1018c0_harness_delta`／`full`・同 judge generated）。

## 記録様式

task ファイル §6.185 に slug・manifest 実値・JSON 全 depth（count/p50/p95）・
基準比・`[load-decomp]` の `baseSkip n / loadState n` を併記する。
改善があっても発火率の実測が無い限り「base skip が効いた」と帰属しない。
