# フレーム単位 step p50 プローブ レシピ（2026-12-23・実装済み・測定待ち）

実装状況（2026-12-24）: nested `c8bfb94` で実装完了（`PS2X_STEP_TIMING_WINDOW`・
forward は `_stepWindowTiming`、resim は `_stepWindowResimTiming` に分離記録・
`[ggpo:timing] step_window`／`step_window_resim` 行）。投入用は
`docs/ai/tmp/load_decomp_verify_114.ps1`（`4400-8500`・summary に step_window 行を収集・
vendor `c8bfb94` 強制）。コンパイル確認は `load_decomp_judge_114` の judge に委ねる。

背景: `docs/ai/reference/frame-step-measurement-design.md` の定義問題を解消するための
具体レシピ。depth 予算表の STEP=4,183µs（`unify-fixed-verify-114` 由来・§6.132 未確認）
と現行 `[ggpo:timing] step` p50 204µs（Stage 4 pilot verify）の関係は未確定。

## 現行計測の実態（コード実査・2026-12-23）

- `_stepTiming`（`ggpo_session.h:196` の `OpTiming`・全サンプル保持）は 2 箇所で記録される:
  forward `ggpo_session.cpp:923`（`advance_frame` 側）と resim `ggpo_session.cpp:1745`
  （`resimMode` 側）。両者を 1 つのヒストグラムに混ぜている。
- 計測対象は `_runtime.step(fi)` のみ（peer 待ち・save・checksum は窓外）で、フレーム単位。
- 欠点は (a) メニュー／ブートフレームを含む全区間の p50 であり、(b) forward／resim が区別できない。
  204µs はメニュー支配の値であり、バトル区間の step とは別物である（`inBattle=1` とも整合しない）。

## プローブ設計（診断のみ・既定 OFF・決定論に無影響）

`PS2X_STEP_TIMING_WINDOW=<startFrame>-<endFrame>`（cached bool／未設定時は現行挙動と同一）を追加し:

1. `fi.frameNumber` が窓内の forward 呼び出し（`ggpo_session.cpp:923`）だけを
   別途 `OpTiming _stepWindowTiming` に記録する。resim 呼び出しは別カウンタ
   `_stepResimWindowTiming` に分離する（混在させない）。
2. `printTimingSummary` に `[ggpo:timing] step_window`（forward）と
   `[ggpo:timing] step_window_resim` の 2 行を追加する。窓未設定時は行を出さない。
3. 計測コードは `steady_clock` のみで、ゲーム状態には一切触れない（観測専用）。

## 投入レシピ（judge 後・.114・2-seat verify と同条件）

1. judge（`unified-release-ltcg-judge-114`・manifest 照合済み）の exe で
   `unify_verify_114.ps1` 相当（StateLoadAt 4400・target 8,500 frames・`PS2X_STEP_TIMING_WINDOW=4400-8500`）
   を投入する。`inBattle=1`（両 seat）を必須条件とする。
2. 記録: `step_window` の n／p50／p95 と `step_window_resim` の n／p50／p95、
   および同 run の harness burst（delta/full）p50 を併記する。
3. 判定（事前固定）:
   - `step_window` p50 が 4,183µs の ±10% 内 → depth 予算表 STEP を検証済みとして確定。
   - 1,000µs 未満 → 予算表の STEP は別指標（例: 全体平均への誤帰属）であり、
     depth 予算表を実測値で訂正し、4,183µs は superseded とする。
   - 中間値 → 出典 §6.132 の抽出方法を recall_search で確認してから再判定する。
4. harness burst が主指標であることは変わらない（`frame-step-measurement-design.md` §確定レシピ 1）。
   step p50 は depth 予算表の校正用であり、burst との単純加算で置き換えない。

## 制約

- .104 新規投入禁止中は .114 のみ。プローブ実装は診断範囲で自律実施可だが、
  judge 投入前に dev precheck（compile-only）を通すこと。
- プローブ ON/OFF で決定論（checksum mismatch=0／3,002 frames）が崩れたら即時 OFF 復帰。
