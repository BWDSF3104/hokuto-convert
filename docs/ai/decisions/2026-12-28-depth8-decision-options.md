# depth>=8 判断事項（設計変更・記録のみ・実施しない）

**Date**: 2026-12-28

## 確定した事実

- depth>=8 は `GGPO_MAX_PREDICTION_FRAMES (8)` の構造的上限で、depth 最大 7。FrameDelay 8/9・hold 8/9 のいずれでも post-session depth は 7 で定着した（live P2P・loopback とも）。
- depth>=4 は live P2P で充足済み（seat2 post-session depth 4–7）。
- 追加投入・予測上限の設定変更は実施しない（設計変更に当たる判断事項）。

## 選択肢

### 案 A: 予測上限を上げて depth 8 を取る

- 中身: `GGPO_MAX_PREDICTION_FRAMES` を 9 以上に変更し、depth 8 の厳密 bracket を取る。
- 根拠: gate の depth>=8 基準を現状のまま維持できる。depth 8 は予測 1 フレーム分の追加のみで、rollback 機構自体は既に depth 7 まで動作実績がある。
- リスク: 予測上限の変更は GGPO の予測・復元挙動全体に影響する設計変更。既存の決定論ゲート・rollback 検証（depth 1/2/4/8 の harness）が再検証が必要。既定化・性能主張は gate 通過まで行わない。
- 戻し方: 定数は単一箇所（`ggpo_session.cpp`）で env/定数化されており、元に戻すだけで復旧可能。変更は scratch 隔離で検証し、mainline 統合は別途判断。

### 案 B: gate 基準を depth 7 bracket + depth>=4 充足へ見直す

- 中身: `visual_gate_check.ps1` の depth>=8 必須条件を「depth 7 の厳密 bracket + depth>=4 充足」に置き換える。
- 根拠: depth 7 は予測上限の最大値であり、現行設定の上限そのもの。depth>=4 は live P2P で既に充足しており、depth 7 bracket は r12/r13/r14 で実証済み。
- リスク: gate 基準の緩和は「合格の定義そのものの変更」であり、既存 evidence の合格判定が変わる。depth 8 を取る設計変更を将来行う場合は基準を再び厳格化する必要がある。
- 戻し方: gate の閾数は単一箇所の定数で、元に戻すだけで復旧可能。テスト（`test_visual_gate_depth_conditions.ps1`）を併せて戻す。

## 止まるもの（各案で何が残るか）

- **案 A（予測上限を上げる）**: 既定化・性能主張更新は gate 通過まで止まる。決定論ゲート・rollback harness（depth 1/2/4/8）の再検証が必須で、mainline 統合は別途判断。depth 8 の厳密 bracket が取れるまでは「合格」と言えない。
- **案 B（gate 基準見直し）**: 既存 evidence の合格判定が変わるため、過去の FAIL/PASS 記録の再評価が必要。将来案 A を行う場合は基準を再厳格化する。既定化・性能主張は gate（新基準）通過まで止まる。
- **いずれの案でも**: `PS2X_LOAD_DELTA_PAGES` の既定 ON は別判断（現状 OFF 維持・ON は既定条件で遅い）。dev 黒化の mainline 統合も別判断。depth>=8 の追加投入・予測上限の設定変更は実施しない（記録のみ）。

## 現在状態（2026-12-29）

- r10 判定 FAIL: post-session depth seat1 全て 1・seat2 最大 3。VS2P gate 追加済み（`aff994e9`）。
- FrameDelay 8 判定 run（r11）FAIL: seat1 rollback 0・seat2 post-session depth 1 のみ。
- live P2P（r12/r13/r14）: depth>=4 充足・depth 7 で定着（hold 8/9・FrameDelay 8/9 のいずれでも上限）。r15 capture run で depth 7 bracket の capture が全て揃い、提示用 evidence を用意済み。
- dev 黒化: 要因は最適化レベル（/O2 のみで描画・GIF 送信量が Release と一致）。gif_bytes の崩れは 1 送信あたりサイズの崩れ（平均 241 B 対 227 KB）。候補は guest DMA タグ生成・スタック破壊・SPU2/vsync ずれ（3 番目は未確認）。
- 高速化候補: IOP restore 計装・spu2.ram skip probe は実装済み（nested HEAD）。dev exe では対戦入り spin のため対戦フェーズ計測不可。計装入り Release LTCG ビルド（`prof-release-ltcg-build-114`）を .114 で投入中。判定基準は 100µs 以上の改善。

## 推奨

- **案 B を推奨する**（理由: depth 7 は現行設定の上限であり、depth>=4 と depth 7 bracket は既に実証済み。案 A は設計変更＋全ゲート再検証が必要で、depth 8 の追加価値は限定的）。ただし gate 基準の変更は「判断そのもの」であり、都度ユーザー判断とする。実施は本記録のみとし、mainline 統合・既定化・性能主張更新は行わない。
