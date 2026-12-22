# レジスタ保持の生成器変更準備（段階導入・ホット関数限定）

正典: `docs/ai/reference/register-retention-design.md`（設計案・CFG liveness 判定 §6.106）。本書は生成器変更の実装案・準備であり、実装は judge ビルド完了後の次工程。既定 OFF の env ゲートで段階導入する。

## 対象範囲（段階 1）

- 第 1 対象: `sub_00261470_0x261470`（exclusive 49.0%・読み過多・runtime 呼出 85 件）。
- 第 2 対象: `0x261690`／`0x2617f0` は同一関数内の resume エントリ（対象外・第 1 対象に含まれる）。`sub_001E3480`／`sub_001F6290` は第 2 段階候補。
- ホット関数限定は generator の allowlist（関数名集合）で制御し、env `PS2X_GPR_SHADOW=1` が無ければ生成物は現行と同一になる（生成時判定＋実行時ゲートの二重防御: 生成物に shadow コードを出さない）。

## 生成器変更案（`function_emitter.cpp`）

1. **プロローグ／resume case 直後**: 関数入口と `switch (ctx->pc)` の各 case 直後に shadow ロードを挿入（`ps2ShadowLoad(ctx)` 相当: 上位レジスタ r2〜r31 をローカル配列 `uint64_t shadow[32]`／`__m128i vshadow[32]` へコピー）。
2. **GPR マクロの shadow 参照化**: 対象関数内では `GPR_VEC(ctx, r)` → `vshadow[r]`、`GPR_U32/S32/U64/S64` → `shadow[r]` の low64 抽出、`SET_GPR_*` → shadow への書き込み（`SET_GPR_VEC` は `vshadow[r] = _mm_set_epi64x(hi, lo)` 等価変換）。`Ps2SetGprLow64` の read-modify-write はローカル配列で再現。
3. **spill 点**: CFG live-out 集合（`cfg_liveness_261470.py` の出力）に基づき、ctx 読取の他 runtime 呼出直前に `ps2ShadowSpill(ctx, mask)` を emit。`dispatchGuestBranch`／`eeCheckpointDue`／直接呼び出しの前後には spill しない。関数出口・停止要求チェック直前にも全 dirty レジスタを書き戻す。
4. **FP 保持**: `ctx->f[]` は対象外（GPR のみ）。`sub_00261470` の FP 行 595 件は現行どおり `ctx->f` へアクセス。

## `ps2_runtime_macros.h` の shadow 版ヘルパ案

```cpp
// Draft only (not yet in nested sources). Shadow locals live in the
// generated function frame; helpers operate on them without touching ctx.
struct Ps2ShadowState {
    uint64_t lo[32];      // low 64 bits of each GPR
    uint64_t hi[32];      // high 64 bits (for SET_GPR_VEC full-vector writes)
};
inline void ps2ShadowLoad(R5900Context *ctx, Ps2ShadowState &s) { ... }
inline void ps2ShadowSpill(R5900Context *ctx, Ps2ShadowState &s, uint32_t mask) { ... }
```

- `ps2ShadowLoad` は入口／resume case で全レジスタを ctx からロード。
- `ps2ShadowSpill` は mask ビットのレジスタだけ ctx へ書き戻す（dirty 追跡は mask で十分: 書き込み側は mask を立て、spill 後にクリア）。
- 書き込みマクロは shadow へ書き、mask ビットを立てる。

## 検証手順（段階ごと）

1. 生成差分から `audit_shadow_spill.py` で spill 完備を機械確認（現行雛形で selftest 済み）。
2. dev precheck（増分・compile-only 相当）→ .114 judge ビルド。
3. 決定論ゲート: 同レシピ（無入力・StateLoadAt 4400・target 8500）で seat 間 mismatch=0（基準: §6.103）。
4. step p50/p95 を既定 `d3641cfe`（p50 7,078/7,086µs・p95 9,729/9,661µs）と同条件で比較。効果 0.1ms 未満なら保留して生成器変更を戻す。
