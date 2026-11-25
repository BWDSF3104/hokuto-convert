# PS2Recomp の決定論性を壊す既知バグ（ロールバックの実装 blocker 候補）

**Date**: 2026-11-26
**症状**: GGPO が要求する「同一状態＋同一入力で 1 フレーム進行が全プレイヤーで一致」を、PS2Recomp 現行版が次の理由で満たさない（2026-11 時点 open issue）。
- `rand()` stub が newlib の 31bit ではなく 15bit を返す（#440・パーティクルが 1 点に潰れる）
- `rand`/`srand` stub が host `std::rand` を使用し guest seed が消失・RAND_MAX が変わる（#406）
- `EeScheduler` が同優先度スレッドを time-slice（EE kernel はしない）（#441）
- VU0 macro-mode `VRNEXT/VRGET/VRINIT/VRXOR` の R レジスタ意味論未実装（#439）
- `PSLLH/PSRLH/PSRAH` の shift 16-31 が SSE のマスク挙動に依存（#434）
- `PADDUH/PSUBUH`・`PABSW/PABSH`・`PSLLVW/PSRLVW/PSRAVW` 誤値（#397）、`PROT3W` 誤翻訳（#435）
- VU1 interpreter の上位/下位命令の vf0 タイミング（#393）、`BC0T/BC0TL` 常に不成立・`BC0FL/BC0TL` delay slot 無条件実行
**原因**: 静的再コンパイルでホスト（x86 SIMD・host libc）のセマンティクスを guest の代わりに使っている箇所がある。PS2 固有の丸め・ビット幅・パイプライン・スケジューリング順序の再現が未完了。
**影響**: 方式 B/A を採用した場合、ロールバックで desync（両プレイヤーの状態分岐）が発生する。Phase 08 ゲート（G3）の直接 blocker。
**修正方針**:
1. 乱数は guest 側 newlib 互換の独自実装に置換し、RNG 状態を save/load に含める。
2. 問題命令をスカラー実装へ置換し、命令単位の一致テスト（PS2 実測 or PCSX2 比較）を `tests/determinism/` に追加。
3. 浮動小数の丸め不一致は Phase 02 で実測（未検証）。不一致が広範囲なら方式 C への切替を検討。
4. 修正は upstream へ PR 出し（fork 管理ではなく上流追随）し、使うコミット SHA を `docs/RECOMPATIBILITY.md` に固定。
