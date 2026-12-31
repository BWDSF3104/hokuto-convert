# capture 予測/確定の機構分析（2026-12-31・数値で裏が取れた機構）

**Date**: 2026-12-31

## 残存 FAIL の分布（再判定 2 回目・62 件）

- すべて `seat2-reference`（色数乖離中心）。seat1 は 0 件、depth4/depth7 strict bracket は PASS。
- 例: seat2 f8300 参照 colors=928 vs judge 4295（比率 4.63）、f8393 参照 4193 vs judge 916（0.22）。mean_lum 差は最大 7.91、black_ratio 差は最大 0.0082 で許容内。

## 数値で裏が取れた機構

- pre-battle フレーム（f1000〜f6000）は両 run で統計が完全一致（lum/black/colors が 0.00 差）。描画差ではない。
- capture は `PS2Runtime::step()` の vsyncTick 境界で発火する。forward stepping 中は remote input が未到達（`in1=0xFFFF`・予測）でも capture される。
- seat2 の rollback は run 間で異なる（judge 448 件・ref 471 件、depth パターンも同一フレームで異なる）。re-simulation が tick を再踏むのは `loaded..lastSaved` の範囲のみで、capture 済み tick がその範囲外なら上書きされない。
- seat1 は rollback 0 件で seat log パターンが両 run で同一（局所入力が即確定）→ 失敗ゼロ。
- 結論: capture が予測状態を凍結し、re-simulation で上書きされないことが残存 FAIL の機構。表示欠陥ではない。

## 修正

- `ps2_runtime.cpp` の capture block に確認済みステップ条件を追加: 2 プレイヤ時 `buttons2 != 0xFFFF`（remote input 確定）のみ capture。予測ステップでは発火せず、re-simulation の確定ステップで発火する（nested commit `51f5751`）。
- gate 基準は変更しない（黒化・参照欠落・乖離の FAIL は従来どおり）。
