# pilot B 構成の発行コード例（2026-12-23・疑似コード・未実装）

題材: `sub_001D64B0_0x1d64b0`（part_007・現行 live `c2020f65…`・`ps2_recompiled_functions_part_007.cpp:25940`）。現行コードの抜粋（行 25945-26276）を B 構成の発行コードに置き換えた形を示す。materialize 境界での spill/reload 挿入位置を明示する。

## 関数ヘッダ・entry switch

```cpp
__declspec(noinline) void sub_001D64B0_0x1d64b0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_001D64B0_0x1d64b0");
#endif
    __m128i shadow[32];
    bool shadowLoaded = false;
    uint32_t pc_local = 0;

    switch (ctx->pc) {                    // 再入境界: ctx->pc を読むのは entry のみ
        case 0x1d64c8u: goto label_1d64c8;
        ...
        default: break;
    }
    // --- materialize 境界: 再入 ---
    pc_local = ctx->pc;
    Ps2ShadowLoad(ctx, shadow, &shadowLoaded, 0xFFFFFFFFu);
    pc_local = 0x1d64b0u;                 // 現行 ctx->pc = function.start を pc_local 化
    ...
label_1d64b8:
    // --- materialize 境界: ラベル ---
    Ps2ShadowLoad(ctx, shadow, &shadowLoaded, 0xFFFFFFFFu);
    pc_local = 0x1d64b8u;
    WRITE128(ADD32(SHADOW_GPR_U32(shadow, 29), 16), SHADOW_GPR_VEC(shadow, 16));
    // 0x1d64bc: daddu $s0, $a0, $zero
    SHADOW_SET_GPR_U64(shadow, 16, (uint64_t)SHADOW_GPR_U64(shadow, 4) + (uint64_t)SHADOW_GPR_U64(shadow, 0));
```

## direct call 境界（`sub_0026DA60` 呼び出し・現行行 26259-26276）

```cpp
    // 0x1d64c0: jal func_26DA60
    pc_local = 0x1D64C0u;
    SHADOW_SET_GPR_U32(shadow, 31, 0x1D64C8u);
    pc_local = 0x1D64C4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x1D64C0u;           // host が読むフィールドは ctx のまま
    // 0x1d64c4: swc1 $f20, 0x0($sp) (Delay Slot)
    { float f = ctx->f[20]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(SHADOW_GPR_U32(shadow, 29), 0), bits); }
    ctx->in_delay_slot = false;
    pc_local = 0x26DA60u;
    {
        if (runtime->eeCheckpointDue(8u)) { ctx->pc = pc_local; Ps2ShadowSpill(ctx, shadow, &shadowLoaded, 0xFFFFFFFFu); return; }
        // --- materialize 境界: direct call ---
        ctx->pc = pc_local;
        Ps2ShadowSpill(ctx, shadow, &shadowLoaded, <liveOutMask>);
        sub_0026DA60_0x26da60(rdram, ctx, runtime);
        pc_local = ctx->pc;
        Ps2ShadowLoad(ctx, shadow, &shadowLoaded, 0xFFFFFFFFu);
        // --- 境界後: post-call 規律 ---
        if (runtime->isStopRequested() || pc_local == 0u) { ctx->pc = pc_local; Ps2ShadowSpill(ctx, shadow, &shadowLoaded, 0xFFFFFFFFu); return; }
        if (pc_local == 0x26DA60u) { pc_local = 0x1D64C8u; }
        if (pc_local != 0x1D64C8u) { ctx->pc = pc_local; Ps2ShadowSpill(ctx, shadow, &shadowLoaded, 0xFFFFFFFFu); return; }
    }
    pc_local = 0x1D64C8u;
label_1d64c8:
    // --- materialize 境界: ラベル ---
    Ps2ShadowLoad(ctx, shadow, &shadowLoaded, 0xFFFFFFFFu);
    pc_local = 0x1d64c8u;
    SHADOW_SET_GPR_S32(shadow, 5, (int32_t)READ32(ADD32(SHADOW_GPR_U32(shadow, 16), 4)));
```

## 挿入位置の原則

- **direct call 前**: `ctx->pc = pc_local`＋live-out マスクで spill。**呼び出し後**: `pc_local = ctx->pc`＋全量 reload。
- **return 前**: `ctx->pc = pc_local`＋全量 spill（`{ return; }` インライン形は行頭に同期を挿入）。
- **dispatch 前**: `ctx->pc = pc_local`＋spill。後 reload は不要（再入は entry switch で `pc_local` 初期化）。
- **外部 call（`runtime->*`・純クエリ除く）前**: `ctx->pc = pc_local`＋live-out spill、呼び出し後 `pc_local = ctx->pc`＋全量 reload。
- **ラベル直後**: `Ps2ShadowLoad` ガード（初回のみ実ロード）。`pc_local` はラベル命令の pc store で設定する。
- **純クエリ**（`eeCheckpointDue`／`isStopRequested`）は pc 同期不要。条件式内の `ctx->pc == 0u` は `pc_local` に置換する。
- **関数末尾の fallthrough pc**: `ctx->pc = pc_local` へ materialize（次フレームの dispatch が ctx を読む）。
