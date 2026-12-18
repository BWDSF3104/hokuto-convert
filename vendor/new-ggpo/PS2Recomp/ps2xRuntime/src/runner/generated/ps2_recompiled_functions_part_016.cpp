#include <stdexcept>
#include <ps2_recompiled_functions.h>

#include "ps2_runtime_macros.h"
#include "ps2_runtime.h"
#include <ps2_recompiled_stubs.h>
#include "ps2_syscalls.h"
#include "ps2_stubs.h"
#ifdef _DEBUG
#include "ps2_log.h"
#endif

// Function: sub_00100008
// Address: 0x100008 - 0x100218
void sub_002C1CF0_0x2c1cf0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C1CF0_0x2c1cf0");
#endif

    switch (ctx->pc) {
        case 0x2c1d64u: goto label_2c1d64;
        case 0x2c1da0u: goto label_2c1da0;
        case 0x2c1ddcu: goto label_2c1ddc;
        case 0x2c1e2cu: goto label_2c1e2c;
        case 0x2c1e5cu: goto label_2c1e5c;
        case 0x2c1e98u: goto label_2c1e98;
        case 0x2c1ea0u: goto label_2c1ea0;
        default: break;
    }

    ctx->pc = 0x2c1cf0u;

    // 0x2c1cf0: 0x27bdffc0  addiu       $sp, $sp, -0x40
    ctx->pc = 0x2c1cf0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967232));
    // 0x2c1cf4: 0xffbf0030  sd          $ra, 0x30($sp)
    ctx->pc = 0x2c1cf4u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 48), GPR_U64(ctx, 31));
    // 0x2c1cf8: 0x7fb10020  sq          $s1, 0x20($sp)
    ctx->pc = 0x2c1cf8u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 32), GPR_VEC(ctx, 17));
    // 0x2c1cfc: 0x7fb00010  sq          $s0, 0x10($sp)
    ctx->pc = 0x2c1cfcu;
    WRITE128(ADD32(GPR_U32(ctx, 29), 16), GPR_VEC(ctx, 16));
    // 0x2c1d00: 0x80882d  daddu       $s1, $a0, $zero
    ctx->pc = 0x2c1d00u;
    SET_GPR_U64(ctx, 17, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c1d04: 0xe7b40000  swc1        $f20, 0x0($sp)
    ctx->pc = 0x2c1d04u;
    { float f = ctx->f[20]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 0), bits); }
    // 0x2c1d08: 0x8c8300e0  lw          $v1, 0xE0($a0)
    ctx->pc = 0x2c1d08u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 224)));
    // 0x2c1d0c: 0x8c700000  lw          $s0, 0x0($v1)
    ctx->pc = 0x2c1d0cu;
    SET_GPR_S32(ctx, 16, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 0)));
    // 0x2c1d10: 0x26020001  addiu       $v0, $s0, 0x1
    ctx->pc = 0x2c1d10u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 16), 1));
    // 0x2c1d14: 0x2a010005  slti        $at, $s0, 0x5
    ctx->pc = 0x2c1d14u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)5) ? 1 : 0);
    // 0x2c1d18: 0x10200030  beqz        $at, . + 4 + (0x30 << 2)
    ctx->pc = 0x2C1D18u;
    {
        const bool branch_taken_0x2c1d18 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C1D1Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C1D18u;
        // 0x2c1d1c: 0xac620000  sw          $v0, 0x0($v1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 3), 0), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c1d18) {
            ctx->pc = 0x2C1DDCu;
            goto label_2c1ddc;
        }
    }
    ctx->pc = 0x2C1D20u;
    // 0x2c1d20: 0x101880  sll         $v1, $s0, 2
    ctx->pc = 0x2c1d20u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 16), 2));
    // 0x2c1d24: 0x3c026666  lui         $v0, 0x6666
    ctx->pc = 0x2c1d24u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)26214 << 16));
    // 0x2c1d28: 0x701821  addu        $v1, $v1, $s0
    ctx->pc = 0x2c1d28u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 3), GPR_U32(ctx, 16)));
    // 0x2c1d2c: 0x34426667  ori         $v0, $v0, 0x6667
    ctx->pc = 0x2c1d2cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)26215);
    // 0x2c1d30: 0x31940  sll         $v1, $v1, 5
    ctx->pc = 0x2c1d30u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 3), 5));
    // 0x2c1d34: 0x430018  mult        $zero, $v0, $v1
    ctx->pc = 0x2c1d34u;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 3); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c1d38: 0x1010  mfhi        $v0
    ctx->pc = 0x2c1d38u;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c1d3c: 0x31fc2  srl         $v1, $v1, 31
    ctx->pc = 0x2c1d3cu;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 3), 31));
    // 0x2c1d40: 0x21043  sra         $v0, $v0, 1
    ctx->pc = 0x2c1d40u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 1));
    // 0x2c1d44: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c1d44u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c1d48: 0x286200a0  slti        $v0, $v1, 0xA0
    ctx->pc = 0x2c1d48u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)160) ? 1 : 0);
    // 0x2c1d4c: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C1D4Cu;
    {
        const bool branch_taken_0x2c1d4c = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c1d4c) {
            ctx->pc = 0x2C1D50u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C1D4Cu;
            // 0x2c1d50: 0x306500ff  andi        $a1, $v1, 0xFF (Delay Slot)
            SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C1D5Cu;
            goto label_2c1d5c;
        }
    }
    ctx->pc = 0x2C1D54u;
    // 0x2c1d54: 0x240300a0  addiu       $v1, $zero, 0xA0
    ctx->pc = 0x2c1d54u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 160));
    // 0x2c1d58: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c1d58u;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
label_2c1d5c:
    // 0x2c1d5c: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C1D5Cu;
    SET_GPR_U32(ctx, 31, 0x2C1D64u);
    ctx->pc = 0x2C1D60u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C1D5Cu;
    // 0x2c1d60: 0x220202d  daddu       $a0, $s1, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 17) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C1D5Cu, 0x2C1D64u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C1D64u;
label_2c1d64:
    // 0x2c1d64: 0x44900000  mtc1        $s0, $f0
    ctx->pc = 0x2c1d64u;
    { uint32_t bits = GPR_U32(ctx, 16); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c1d68: 0x3c024040  lui         $v0, 0x4040
    ctx->pc = 0x2c1d68u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)16448 << 16));
    // 0x2c1d6c: 0x46800020  cvt.s.w     $f0, $f0
    ctx->pc = 0x2c1d6cu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[0] = FPU_CVT_S_W(tmp); }
    // 0x2c1d70: 0x220202d  daddu       $a0, $s1, $zero
    ctx->pc = 0x2c1d70u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 17) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c1d74: 0x44821000  mtc1        $v0, $f2
    ctx->pc = 0x2c1d74u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[2], &bits, sizeof(bits)); }
    // 0x2c1d78: 0x0  nop
    ctx->pc = 0x2c1d78u;
    // NOP
    // 0x2c1d7c: 0x46001042  mul.s       $f1, $f2, $f0
    ctx->pc = 0x2c1d7cu;
    ctx->f[1] = FPU_MUL_S(ctx->f[2], ctx->f[0]);
    // 0x2c1d80: 0x3c0240a0  lui         $v0, 0x40A0
    ctx->pc = 0x2c1d80u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)16544 << 16));
    // 0x2c1d84: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c1d84u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c1d88: 0x0  nop
    ctx->pc = 0x2c1d88u;
    // NOP
    // 0x2c1d8c: 0x46000803  div.s       $f0, $f1, $f0
    ctx->pc = 0x2c1d8cu;
    { if (ctx->f[0] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[0] = FPU_DIV_S(ctx->f[1], ctx->f[0]); }
    // 0x2c1d90: 0x46001501  sub.s       $f20, $f2, $f0
    ctx->pc = 0x2c1d90u;
    ctx->f[20] = FPU_SUB_S(ctx->f[2], ctx->f[0]);
    // 0x2c1d94: 0x4600a306  mov.s       $f12, $f20
    ctx->pc = 0x2c1d94u;
    ctx->f[12] = FPU_MOV_S(ctx->f[20]);
    // 0x2c1d98: 0xc07334c  jal         func_1CCD30
    ctx->pc = 0x2C1D98u;
    SET_GPR_U32(ctx, 31, 0x2C1DA0u);
    ctx->pc = 0x2C1D9Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C1D98u;
    // 0x2c1d9c: 0x4600a346  mov.s       $f13, $f20 (Delay Slot)
    ctx->f[13] = FPU_MOV_S(ctx->f[20]);
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCD30u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCD30u, 0x2C1D98u, 0x2C1DA0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C1DA0u;
label_2c1da0:
    // 0x2c1da0: 0x3c024280  lui         $v0, 0x4280
    ctx->pc = 0x2c1da0u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17024 << 16));
    // 0x2c1da4: 0x3c0343a0  lui         $v1, 0x43A0
    ctx->pc = 0x2c1da4u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17312 << 16));
    // 0x2c1da8: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c1da8u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c1dac: 0x0  nop
    ctx->pc = 0x2c1dacu;
    // NOP
    // 0x2c1db0: 0x46140042  mul.s       $f1, $f0, $f20
    ctx->pc = 0x2c1db0u;
    ctx->f[1] = FPU_MUL_S(ctx->f[0], ctx->f[20]);
    // 0x2c1db4: 0x3c024370  lui         $v0, 0x4370
    ctx->pc = 0x2c1db4u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17264 << 16));
    // 0x2c1db8: 0x44830000  mtc1        $v1, $f0
    ctx->pc = 0x2c1db8u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c1dbc: 0x0  nop
    ctx->pc = 0x2c1dbcu;
    // NOP
    // 0x2c1dc0: 0x46010001  sub.s       $f0, $f0, $f1
    ctx->pc = 0x2c1dc0u;
    ctx->f[0] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c1dc4: 0xe620002c  swc1        $f0, 0x2C($s1)
    ctx->pc = 0x2c1dc4u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 44), bits); }
    // 0x2c1dc8: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c1dc8u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c1dcc: 0x0  nop
    ctx->pc = 0x2c1dccu;
    // NOP
    // 0x2c1dd0: 0x46010001  sub.s       $f0, $f0, $f1
    ctx->pc = 0x2c1dd0u;
    ctx->f[0] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c1dd4: 0x10000032  b           . + 4 + (0x32 << 2)
    ctx->pc = 0x2C1DD4u;
    {
        const bool branch_taken_0x2c1dd4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C1DD8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C1DD4u;
        // 0x2c1dd8: 0xe6200030  swc1        $f0, 0x30($s1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 48), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c1dd4) {
            ctx->pc = 0x2C1EA0u;
            goto label_2c1ea0;
        }
    }
    ctx->pc = 0x2C1DDCu;
label_2c1ddc:
    // 0x2c1ddc: 0x2a01001e  slti        $at, $s0, 0x1E
    ctx->pc = 0x2c1ddcu;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)30) ? 1 : 0);
    // 0x2c1de0: 0x1020002d  beqz        $at, . + 4 + (0x2D << 2)
    ctx->pc = 0x2C1DE0u;
    {
        const bool branch_taken_0x2c1de0 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c1de0) {
            ctx->pc = 0x2C1E98u;
            goto label_2c1e98;
        }
    }
    ctx->pc = 0x2C1DE8u;
    // 0x2c1de8: 0x101880  sll         $v1, $s0, 2
    ctx->pc = 0x2c1de8u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 16), 2));
    // 0x2c1dec: 0x3c026666  lui         $v0, 0x6666
    ctx->pc = 0x2c1decu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)26214 << 16));
    // 0x2c1df0: 0x701821  addu        $v1, $v1, $s0
    ctx->pc = 0x2c1df0u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 3), GPR_U32(ctx, 16)));
    // 0x2c1df4: 0x34426667  ori         $v0, $v0, 0x6667
    ctx->pc = 0x2c1df4u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)26215);
    // 0x2c1df8: 0x31940  sll         $v1, $v1, 5
    ctx->pc = 0x2c1df8u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 3), 5));
    // 0x2c1dfc: 0x430018  mult        $zero, $v0, $v1
    ctx->pc = 0x2c1dfcu;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 3); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c1e00: 0x1010  mfhi        $v0
    ctx->pc = 0x2c1e00u;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c1e04: 0x31fc2  srl         $v1, $v1, 31
    ctx->pc = 0x2c1e04u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 3), 31));
    // 0x2c1e08: 0x21043  sra         $v0, $v0, 1
    ctx->pc = 0x2c1e08u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 1));
    // 0x2c1e0c: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c1e0cu;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c1e10: 0x286200a0  slti        $v0, $v1, 0xA0
    ctx->pc = 0x2c1e10u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)160) ? 1 : 0);
    // 0x2c1e14: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C1E14u;
    {
        const bool branch_taken_0x2c1e14 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c1e14) {
            ctx->pc = 0x2C1E18u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C1E14u;
            // 0x2c1e18: 0x306500ff  andi        $a1, $v1, 0xFF (Delay Slot)
            SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C1E24u;
            goto label_2c1e24;
        }
    }
    ctx->pc = 0x2C1E1Cu;
    // 0x2c1e1c: 0x240300a0  addiu       $v1, $zero, 0xA0
    ctx->pc = 0x2c1e1cu;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 160));
    // 0x2c1e20: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c1e20u;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
label_2c1e24:
    // 0x2c1e24: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C1E24u;
    SET_GPR_U32(ctx, 31, 0x2C1E2Cu);
    ctx->pc = 0x2C1E28u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C1E24u;
    // 0x2c1e28: 0x220202d  daddu       $a0, $s1, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 17) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C1E24u, 0x2C1E2Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C1E2Cu;
label_2c1e2c:
    // 0x2c1e2c: 0x2603fffb  addiu       $v1, $s0, -0x5
    ctx->pc = 0x2c1e2cu;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 16), 4294967291));
    // 0x2c1e30: 0x3c0241c8  lui         $v0, 0x41C8
    ctx->pc = 0x2c1e30u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)16840 << 16));
    // 0x2c1e34: 0x44830000  mtc1        $v1, $f0
    ctx->pc = 0x2c1e34u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c1e38: 0x220202d  daddu       $a0, $s1, $zero
    ctx->pc = 0x2c1e38u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 17) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c1e3c: 0x46800060  cvt.s.w     $f1, $f0
    ctx->pc = 0x2c1e3cu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[1] = FPU_CVT_S_W(tmp); }
    // 0x2c1e40: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c1e40u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c1e44: 0x0  nop
    ctx->pc = 0x2c1e44u;
    // NOP
    // 0x2c1e48: 0x46000d03  div.s       $f20, $f1, $f0
    ctx->pc = 0x2c1e48u;
    { if (ctx->f[0] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[20] = FPU_DIV_S(ctx->f[1], ctx->f[0]); }
    // 0x2c1e4c: 0x0  nop
    ctx->pc = 0x2c1e4cu;
    // NOP
    // 0x2c1e50: 0x4600a306  mov.s       $f12, $f20
    ctx->pc = 0x2c1e50u;
    ctx->f[12] = FPU_MOV_S(ctx->f[20]);
    // 0x2c1e54: 0xc07334c  jal         func_1CCD30
    ctx->pc = 0x2C1E54u;
    SET_GPR_U32(ctx, 31, 0x2C1E5Cu);
    ctx->pc = 0x2C1E58u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C1E54u;
    // 0x2c1e58: 0x4600a346  mov.s       $f13, $f20 (Delay Slot)
    ctx->f[13] = FPU_MOV_S(ctx->f[20]);
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCD30u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCD30u, 0x2C1E54u, 0x2C1E5Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C1E5Cu;
label_2c1e5c:
    // 0x2c1e5c: 0x3c024280  lui         $v0, 0x4280
    ctx->pc = 0x2c1e5cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17024 << 16));
    // 0x2c1e60: 0x3c0343a0  lui         $v1, 0x43A0
    ctx->pc = 0x2c1e60u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17312 << 16));
    // 0x2c1e64: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c1e64u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c1e68: 0x0  nop
    ctx->pc = 0x2c1e68u;
    // NOP
    // 0x2c1e6c: 0x46140042  mul.s       $f1, $f0, $f20
    ctx->pc = 0x2c1e6cu;
    ctx->f[1] = FPU_MUL_S(ctx->f[0], ctx->f[20]);
    // 0x2c1e70: 0x3c024370  lui         $v0, 0x4370
    ctx->pc = 0x2c1e70u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17264 << 16));
    // 0x2c1e74: 0x44830000  mtc1        $v1, $f0
    ctx->pc = 0x2c1e74u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c1e78: 0x0  nop
    ctx->pc = 0x2c1e78u;
    // NOP
    // 0x2c1e7c: 0x46010001  sub.s       $f0, $f0, $f1
    ctx->pc = 0x2c1e7cu;
    ctx->f[0] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c1e80: 0xe620002c  swc1        $f0, 0x2C($s1)
    ctx->pc = 0x2c1e80u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 44), bits); }
    // 0x2c1e84: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c1e84u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c1e88: 0x0  nop
    ctx->pc = 0x2c1e88u;
    // NOP
    // 0x2c1e8c: 0x46010001  sub.s       $f0, $f0, $f1
    ctx->pc = 0x2c1e8cu;
    ctx->f[0] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c1e90: 0x10000003  b           . + 4 + (0x3 << 2)
    ctx->pc = 0x2C1E90u;
    {
        const bool branch_taken_0x2c1e90 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C1E94u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C1E90u;
        // 0x2c1e94: 0xe6200030  swc1        $f0, 0x30($s1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 48), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c1e90) {
            ctx->pc = 0x2C1EA0u;
            goto label_2c1ea0;
        }
    }
    ctx->pc = 0x2C1E98u;
label_2c1e98:
    // 0x2c1e98: 0xc073a00  jal         func_1CE800
    ctx->pc = 0x2C1E98u;
    SET_GPR_U32(ctx, 31, 0x2C1EA0u);
    ctx->pc = 0x1CE800u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE800u, 0x2C1E98u, 0x2C1EA0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C1EA0u;
label_2c1ea0:
    // 0x2c1ea0: 0xdfbf0030  ld          $ra, 0x30($sp)
    ctx->pc = 0x2c1ea0u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 48)));
    // 0x2c1ea4: 0xc7b40000  lwc1        $f20, 0x0($sp)
    ctx->pc = 0x2c1ea4u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 29), 0)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[20] = f; }
    // 0x2c1ea8: 0x7bb10020  lq          $s1, 0x20($sp)
    ctx->pc = 0x2c1ea8u;
    SET_GPR_VEC(ctx, 17, READ128(ADD32(GPR_U32(ctx, 29), 32)));
    // 0x2c1eac: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c1eacu;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c1eb0: 0x7bb00010  lq          $s0, 0x10($sp)
    ctx->pc = 0x2c1eb0u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c1eb4: 0x3e00008  jr          $ra
    ctx->pc = 0x2C1EB4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C1EB8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C1EB4u;
        // 0x2c1eb8: 0x27bd0040  addiu       $sp, $sp, 0x40 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 64));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C1EB4u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C1EBCu;
    // 0x2c1ebc: 0x0  nop
    ctx->pc = 0x2c1ebcu;
    // NOP
    ctx->pc = 0x2c1ec0u;
}


// Function: sub_002C1EC0
// Address: 0x2c1ec0 - 0x2c22f0
void sub_002C1EC0_0x2c1ec0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C1EC0_0x2c1ec0");
#endif

    switch (ctx->pc) {
        case 0x2c1f40u: goto label_2c1f40;
        case 0x2c1f4cu: goto label_2c1f4c;
        case 0x2c1f54u: goto label_2c1f54;
        case 0x2c1fccu: goto label_2c1fcc;
        case 0x2c1fd4u: goto label_2c1fd4;
        case 0x2c1fe8u: goto label_2c1fe8;
        case 0x2c1ff0u: goto label_2c1ff0;
        case 0x2c2048u: goto label_2c2048;
        case 0x2c2050u: goto label_2c2050;
        case 0x2c2058u: goto label_2c2058;
        case 0x2c207cu: goto label_2c207c;
        case 0x2c20e8u: goto label_2c20e8;
        case 0x2c20f0u: goto label_2c20f0;
        case 0x2c2104u: goto label_2c2104;
        case 0x2c210cu: goto label_2c210c;
        case 0x2c2164u: goto label_2c2164;
        case 0x2c216cu: goto label_2c216c;
        case 0x2c2174u: goto label_2c2174;
        case 0x2c2184u: goto label_2c2184;
        case 0x2c21d8u: goto label_2c21d8;
        case 0x2c21e0u: goto label_2c21e0;
        case 0x2c21f4u: goto label_2c21f4;
        case 0x2c21fcu: goto label_2c21fc;
        case 0x2c2254u: goto label_2c2254;
        case 0x2c225cu: goto label_2c225c;
        case 0x2c2264u: goto label_2c2264;
        case 0x2c2298u: goto label_2c2298;
        case 0x2c22b8u: goto label_2c22b8;
        case 0x2c22c4u: goto label_2c22c4;
        case 0x2c22ccu: goto label_2c22cc;
        case 0x2c22d4u: goto label_2c22d4;
        default: break;
    }

    ctx->pc = 0x2c1ec0u;

    // 0x2c1ec0: 0x27bdffc0  addiu       $sp, $sp, -0x40
    ctx->pc = 0x2c1ec0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967232));
    // 0x2c1ec4: 0x2402003c  addiu       $v0, $zero, 0x3C
    ctx->pc = 0x2c1ec4u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 60));
    // 0x2c1ec8: 0xffbf0030  sd          $ra, 0x30($sp)
    ctx->pc = 0x2c1ec8u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 48), GPR_U64(ctx, 31));
    // 0x2c1ecc: 0x7fb20020  sq          $s2, 0x20($sp)
    ctx->pc = 0x2c1eccu;
    WRITE128(ADD32(GPR_U32(ctx, 29), 32), GPR_VEC(ctx, 18));
    // 0x2c1ed0: 0x7fb10010  sq          $s1, 0x10($sp)
    ctx->pc = 0x2c1ed0u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 16), GPR_VEC(ctx, 17));
    // 0x2c1ed4: 0x80902d  daddu       $s2, $a0, $zero
    ctx->pc = 0x2c1ed4u;
    SET_GPR_U64(ctx, 18, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c1ed8: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c1ed8u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c1edc: 0x8c9000e0  lw          $s0, 0xE0($a0)
    ctx->pc = 0x2c1edcu;
    SET_GPR_S32(ctx, 16, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 224)));
    // 0x2c1ee0: 0x8e050000  lw          $a1, 0x0($s0)
    ctx->pc = 0x2c1ee0u;
    SET_GPR_S32(ctx, 5, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 0)));
    // 0x2c1ee4: 0x24a30001  addiu       $v1, $a1, 0x1
    ctx->pc = 0x2c1ee4u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 5), 1));
    // 0x2c1ee8: 0x14620005  bne         $v1, $v0, . + 4 + (0x5 << 2)
    ctx->pc = 0x2C1EE8u;
    {
        const bool branch_taken_0x2c1ee8 = (GPR_U64(ctx, 3) != GPR_U64(ctx, 2));
        ctx->pc = 0x2C1EECu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C1EE8u;
        // 0x2c1eec: 0xae030000  sw          $v1, 0x0($s0) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 16), 0), GPR_U32(ctx, 3));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c1ee8) {
            ctx->pc = 0x2C1F00u;
            goto label_2c1f00;
        }
    }
    ctx->pc = 0x2C1EF0u;
    // 0x2c1ef0: 0x8e020004  lw          $v0, 0x4($s0)
    ctx->pc = 0x2c1ef0u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 4)));
    // 0x2c1ef4: 0x24420001  addiu       $v0, $v0, 0x1
    ctx->pc = 0x2c1ef4u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c1ef8: 0xae020004  sw          $v0, 0x4($s0)
    ctx->pc = 0x2c1ef8u;
    WRITE32(ADD32(GPR_U32(ctx, 16), 4), GPR_U32(ctx, 2));
    // 0x2c1efc: 0xae000000  sw          $zero, 0x0($s0)
    ctx->pc = 0x2c1efcu;
    WRITE32(ADD32(GPR_U32(ctx, 16), 0), GPR_U32(ctx, 0));
label_2c1f00:
    // 0x2c1f00: 0x8e040004  lw          $a0, 0x4($s0)
    ctx->pc = 0x2c1f00u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 4)));
    // 0x2c1f04: 0x2882001a  slti        $v0, $a0, 0x1A
    ctx->pc = 0x2c1f04u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)26) ? 1 : 0);
    // 0x2c1f08: 0x544000f3  bnel        $v0, $zero, . + 4 + (0xF3 << 2)
    ctx->pc = 0x2C1F08u;
    {
        const bool branch_taken_0x2c1f08 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c1f08) {
            ctx->pc = 0x2C1F0Cu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C1F08u;
            // 0x2c1f0c: 0xdfbf0030  ld          $ra, 0x30($sp) (Delay Slot)
            SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 48)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C22D8u;
            goto label_2c22d8;
        }
    }
    ctx->pc = 0x2C1F10u;
    // 0x2c1f10: 0x2402001a  addiu       $v0, $zero, 0x1A
    ctx->pc = 0x2c1f10u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 26));
    // 0x2c1f14: 0x5482000f  bnel        $a0, $v0, . + 4 + (0xF << 2)
    ctx->pc = 0x2C1F14u;
    {
        const bool branch_taken_0x2c1f14 = (GPR_U64(ctx, 4) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c1f14) {
            ctx->pc = 0x2C1F18u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C1F14u;
            // 0x2c1f18: 0x28810122  slti        $at, $a0, 0x122 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)290) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C1F54u;
            goto label_2c1f54;
        }
    }
    ctx->pc = 0x2C1F1Cu;
    // 0x2c1f1c: 0x2402001e  addiu       $v0, $zero, 0x1E
    ctx->pc = 0x2c1f1cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 30));
    // 0x2c1f20: 0x14a200ec  bne         $a1, $v0, . + 4 + (0xEC << 2)
    ctx->pc = 0x2C1F20u;
    {
        const bool branch_taken_0x2c1f20 = (GPR_U64(ctx, 5) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c1f20) {
            ctx->pc = 0x2C22D4u;
            goto label_2c22d4;
        }
    }
    ctx->pc = 0x2C1F28u;
    // 0x2c1f28: 0xae00000c  sw          $zero, 0xC($s0)
    ctx->pc = 0x2c1f28u;
    WRITE32(ADD32(GPR_U32(ctx, 16), 12), GPR_U32(ctx, 0));
    // 0x2c1f2c: 0x240202d  daddu       $a0, $s2, $zero
    ctx->pc = 0x2c1f2cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c1f30: 0xae000008  sw          $zero, 0x8($s0)
    ctx->pc = 0x2c1f30u;
    WRITE32(ADD32(GPR_U32(ctx, 16), 8), GPR_U32(ctx, 0));
    // 0x2c1f34: 0x8e06000c  lw          $a2, 0xC($s0)
    ctx->pc = 0x2c1f34u;
    SET_GPR_S32(ctx, 6, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 12)));
    // 0x2c1f38: 0xc049448  jal         func_125120
    ctx->pc = 0x2C1F38u;
    SET_GPR_U32(ctx, 31, 0x2C1F40u);
    ctx->pc = 0x2C1F3Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C1F38u;
    // 0x2c1f3c: 0x24050016  addiu       $a1, $zero, 0x16 (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 22));
    ctx->in_delay_slot = false;
    ctx->pc = 0x125120u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x125120u, 0x2C1F38u, 0x2C1F40u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C1F40u;
label_2c1f40:
    // 0x2c1f40: 0x240202d  daddu       $a0, $s2, $zero
    ctx->pc = 0x2c1f40u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c1f44: 0xc0732f4  jal         func_1CCBD0
    ctx->pc = 0x2C1F44u;
    SET_GPR_U32(ctx, 31, 0x2C1F4Cu);
    ctx->pc = 0x2C1F48u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C1F44u;
    // 0x2c1f48: 0x24050025  addiu       $a1, $zero, 0x25 (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 37));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBD0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBD0u, 0x2C1F44u, 0x2C1F4Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C1F4Cu;
label_2c1f4c:
    // 0x2c1f4c: 0x100000e1  b           . + 4 + (0xE1 << 2)
    ctx->pc = 0x2C1F4Cu;
    {
        const bool branch_taken_0x2c1f4c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c1f4c) {
            ctx->pc = 0x2C22D4u;
            goto label_2c22d4;
        }
    }
    ctx->pc = 0x2C1F54u;
label_2c1f54:
    // 0x2c1f54: 0x502000dd  beql        $at, $zero, . + 4 + (0xDD << 2)
    ctx->pc = 0x2C1F54u;
    {
        const bool branch_taken_0x2c1f54 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c1f54) {
            ctx->pc = 0x2C1F58u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C1F54u;
            // 0x2c1f58: 0x240202d  daddu       $a0, $s2, $zero (Delay Slot)
            SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C22CCu;
            goto label_2c22cc;
        }
    }
    ctx->pc = 0x2C1F5Cu;
    // 0x2c1f5c: 0x8e03000c  lw          $v1, 0xC($s0)
    ctx->pc = 0x2c1f5cu;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 12)));
    // 0x2c1f60: 0x10600004  beqz        $v1, . + 4 + (0x4 << 2)
    ctx->pc = 0x2C1F60u;
    {
        const bool branch_taken_0x2c1f60 = (GPR_U64(ctx, 3) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C1F64u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C1F60u;
        // 0x2c1f64: 0x882d  daddu       $s1, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 17, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c1f60) {
            ctx->pc = 0x2C1F74u;
            goto label_2c1f74;
        }
    }
    ctx->pc = 0x2C1F68u;
    // 0x2c1f68: 0x24020030  addiu       $v0, $zero, 0x30
    ctx->pc = 0x2c1f68u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 48));
    // 0x2c1f6c: 0x54620043  bnel        $v1, $v0, . + 4 + (0x43 << 2)
    ctx->pc = 0x2C1F6Cu;
    {
        const bool branch_taken_0x2c1f6c = (GPR_U64(ctx, 3) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c1f6c) {
            ctx->pc = 0x2C1F70u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C1F6Cu;
            // 0x2c1f70: 0x24020040  addiu       $v0, $zero, 0x40 (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 64));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C207Cu;
            goto label_2c207c;
        }
    }
    ctx->pc = 0x2C1F74u;
label_2c1f74:
    // 0x2c1f74: 0x8e040008  lw          $a0, 0x8($s0)
    ctx->pc = 0x2c1f74u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 8)));
    // 0x2c1f78: 0x2881001e  slti        $at, $a0, 0x1E
    ctx->pc = 0x2c1f78u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)30) ? 1 : 0);
    // 0x2c1f7c: 0x50200015  beql        $at, $zero, . + 4 + (0x15 << 2)
    ctx->pc = 0x2C1F7Cu;
    {
        const bool branch_taken_0x2c1f7c = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c1f7c) {
            ctx->pc = 0x2C1F80u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C1F7Cu;
            // 0x2c1f80: 0x288100b4  slti        $at, $a0, 0xB4 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)180) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C1FD4u;
            goto label_2c1fd4;
        }
    }
    ctx->pc = 0x2C1F84u;
    // 0x2c1f84: 0x41a00  sll         $v1, $a0, 8
    ctx->pc = 0x2c1f84u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 4), 8));
    // 0x2c1f88: 0x3c028888  lui         $v0, 0x8888
    ctx->pc = 0x2c1f88u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)34952 << 16));
    // 0x2c1f8c: 0x642023  subu        $a0, $v1, $a0
    ctx->pc = 0x2c1f8cu;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c1f90: 0x34428889  ori         $v0, $v0, 0x8889
    ctx->pc = 0x2c1f90u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)34953);
    // 0x2c1f94: 0x440018  mult        $zero, $v0, $a0
    ctx->pc = 0x2c1f94u;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 4); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c1f98: 0x41fc2  srl         $v1, $a0, 31
    ctx->pc = 0x2c1f98u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 4), 31));
    // 0x2c1f9c: 0x0  nop
    ctx->pc = 0x2c1f9cu;
    // NOP
    // 0x2c1fa0: 0x1010  mfhi        $v0
    ctx->pc = 0x2c1fa0u;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c1fa4: 0x441021  addu        $v0, $v0, $a0
    ctx->pc = 0x2c1fa4u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 4)));
    // 0x2c1fa8: 0x21103  sra         $v0, $v0, 4
    ctx->pc = 0x2c1fa8u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 4));
    // 0x2c1fac: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c1facu;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c1fb0: 0x28620100  slti        $v0, $v1, 0x100
    ctx->pc = 0x2c1fb0u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)256) ? 1 : 0);
    // 0x2c1fb4: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C1FB4u;
    {
        const bool branch_taken_0x2c1fb4 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c1fb4) {
            ctx->pc = 0x2C1FB8u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C1FB4u;
            // 0x2c1fb8: 0x306500ff  andi        $a1, $v1, 0xFF (Delay Slot)
            SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C1FC4u;
            goto label_2c1fc4;
        }
    }
    ctx->pc = 0x2C1FBCu;
    // 0x2c1fbc: 0x240300ff  addiu       $v1, $zero, 0xFF
    ctx->pc = 0x2c1fbcu;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    // 0x2c1fc0: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c1fc0u;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
label_2c1fc4:
    // 0x2c1fc4: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C1FC4u;
    SET_GPR_U32(ctx, 31, 0x2C1FCCu);
    ctx->pc = 0x2C1FC8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C1FC4u;
    // 0x2c1fc8: 0x240202d  daddu       $a0, $s2, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C1FC4u, 0x2C1FCCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C1FCCu;
label_2c1fcc:
    // 0x2c1fcc: 0x10000028  b           . + 4 + (0x28 << 2)
    ctx->pc = 0x2C1FCCu;
    {
        const bool branch_taken_0x2c1fcc = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C1FD0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C1FCCu;
        // 0x2c1fd0: 0x8e020008  lw          $v0, 0x8($s0) (Delay Slot)
        SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 8)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c1fcc) {
            ctx->pc = 0x2C2070u;
            goto label_2c2070;
        }
    }
    ctx->pc = 0x2C1FD4u;
label_2c1fd4:
    // 0x2c1fd4: 0x50200006  beql        $at, $zero, . + 4 + (0x6 << 2)
    ctx->pc = 0x2C1FD4u;
    {
        const bool branch_taken_0x2c1fd4 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c1fd4) {
            ctx->pc = 0x2C1FD8u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C1FD4u;
            // 0x2c1fd8: 0x288100d2  slti        $at, $a0, 0xD2 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)210) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C1FF0u;
            goto label_2c1ff0;
        }
    }
    ctx->pc = 0x2C1FDCu;
    // 0x2c1fdc: 0x240202d  daddu       $a0, $s2, $zero
    ctx->pc = 0x2c1fdcu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c1fe0: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C1FE0u;
    SET_GPR_U32(ctx, 31, 0x2C1FE8u);
    ctx->pc = 0x2C1FE4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C1FE0u;
    // 0x2c1fe4: 0x240500ff  addiu       $a1, $zero, 0xFF (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C1FE0u, 0x2C1FE8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C1FE8u;
label_2c1fe8:
    // 0x2c1fe8: 0x10000020  b           . + 4 + (0x20 << 2)
    ctx->pc = 0x2C1FE8u;
    {
        const bool branch_taken_0x2c1fe8 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c1fe8) {
            ctx->pc = 0x2C206Cu;
            goto label_2c206c;
        }
    }
    ctx->pc = 0x2C1FF0u;
label_2c1ff0:
    // 0x2c1ff0: 0x50200017  beql        $at, $zero, . + 4 + (0x17 << 2)
    ctx->pc = 0x2C1FF0u;
    {
        const bool branch_taken_0x2c1ff0 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c1ff0) {
            ctx->pc = 0x2C1FF4u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C1FF0u;
            // 0x2c1ff4: 0x240202d  daddu       $a0, $s2, $zero (Delay Slot)
            SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2050u;
            goto label_2c2050;
        }
    }
    ctx->pc = 0x2C1FF8u;
    // 0x2c1ff8: 0x240300d2  addiu       $v1, $zero, 0xD2
    ctx->pc = 0x2c1ff8u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 210));
    // 0x2c1ffc: 0x3c028888  lui         $v0, 0x8888
    ctx->pc = 0x2c1ffcu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)34952 << 16));
    // 0x2c2000: 0x642023  subu        $a0, $v1, $a0
    ctx->pc = 0x2c2000u;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c2004: 0x34428889  ori         $v0, $v0, 0x8889
    ctx->pc = 0x2c2004u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)34953);
    // 0x2c2008: 0x41a00  sll         $v1, $a0, 8
    ctx->pc = 0x2c2008u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 4), 8));
    // 0x2c200c: 0x642023  subu        $a0, $v1, $a0
    ctx->pc = 0x2c200cu;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c2010: 0x440018  mult        $zero, $v0, $a0
    ctx->pc = 0x2c2010u;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 4); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c2014: 0x41fc2  srl         $v1, $a0, 31
    ctx->pc = 0x2c2014u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 4), 31));
    // 0x2c2018: 0x0  nop
    ctx->pc = 0x2c2018u;
    // NOP
    // 0x2c201c: 0x1010  mfhi        $v0
    ctx->pc = 0x2c201cu;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c2020: 0x441021  addu        $v0, $v0, $a0
    ctx->pc = 0x2c2020u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 4)));
    // 0x2c2024: 0x21103  sra         $v0, $v0, 4
    ctx->pc = 0x2c2024u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 4));
    // 0x2c2028: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c2028u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c202c: 0x28620100  slti        $v0, $v1, 0x100
    ctx->pc = 0x2c202cu;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)256) ? 1 : 0);
    // 0x2c2030: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C2030u;
    {
        const bool branch_taken_0x2c2030 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c2030) {
            ctx->pc = 0x2C2034u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2030u;
            // 0x2c2034: 0x306500ff  andi        $a1, $v1, 0xFF (Delay Slot)
            SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2040u;
            goto label_2c2040;
        }
    }
    ctx->pc = 0x2C2038u;
    // 0x2c2038: 0x240300ff  addiu       $v1, $zero, 0xFF
    ctx->pc = 0x2c2038u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    // 0x2c203c: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c203cu;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
label_2c2040:
    // 0x2c2040: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C2040u;
    SET_GPR_U32(ctx, 31, 0x2C2048u);
    ctx->pc = 0x2C2044u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2040u;
    // 0x2c2044: 0x240202d  daddu       $a0, $s2, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C2040u, 0x2C2048u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2048u;
label_2c2048:
    // 0x2c2048: 0x10000008  b           . + 4 + (0x8 << 2)
    ctx->pc = 0x2C2048u;
    {
        const bool branch_taken_0x2c2048 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2048) {
            ctx->pc = 0x2C206Cu;
            goto label_2c206c;
        }
    }
    ctx->pc = 0x2C2050u;
label_2c2050:
    // 0x2c2050: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C2050u;
    SET_GPR_U32(ctx, 31, 0x2C2058u);
    ctx->pc = 0x2C2054u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2050u;
    // 0x2c2054: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C2050u, 0x2C2058u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2058u;
label_2c2058:
    // 0x2c2058: 0x8e030008  lw          $v1, 0x8($s0)
    ctx->pc = 0x2c2058u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 8)));
    // 0x2c205c: 0x240200f0  addiu       $v0, $zero, 0xF0
    ctx->pc = 0x2c205cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 240));
    // 0x2c2060: 0x14620002  bne         $v1, $v0, . + 4 + (0x2 << 2)
    ctx->pc = 0x2C2060u;
    {
        const bool branch_taken_0x2c2060 = (GPR_U64(ctx, 3) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c2060) {
            ctx->pc = 0x2C206Cu;
            goto label_2c206c;
        }
    }
    ctx->pc = 0x2C2068u;
    // 0x2c2068: 0x24110001  addiu       $s1, $zero, 0x1
    ctx->pc = 0x2c2068u;
    SET_GPR_S32(ctx, 17, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
label_2c206c:
    // 0x2c206c: 0x8e020008  lw          $v0, 0x8($s0)
    ctx->pc = 0x2c206cu;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 8)));
label_2c2070:
    // 0x2c2070: 0x24420001  addiu       $v0, $v0, 0x1
    ctx->pc = 0x2c2070u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c2074: 0x10000083  b           . + 4 + (0x83 << 2)
    ctx->pc = 0x2C2074u;
    {
        const bool branch_taken_0x2c2074 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C2078u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2074u;
        // 0x2c2078: 0xae020008  sw          $v0, 0x8($s0) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 16), 8), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2074) {
            ctx->pc = 0x2C2284u;
            goto label_2c2284;
        }
    }
    ctx->pc = 0x2C207Cu;
label_2c207c:
    // 0x2c207c: 0x54620041  bnel        $v1, $v0, . + 4 + (0x41 << 2)
    ctx->pc = 0x2C207Cu;
    {
        const bool branch_taken_0x2c207c = (GPR_U64(ctx, 3) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c207c) {
            ctx->pc = 0x2C2080u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C207Cu;
            // 0x2c2080: 0x8e040008  lw          $a0, 0x8($s0) (Delay Slot)
            SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 8)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2184u;
            goto label_2c2184;
        }
    }
    ctx->pc = 0x2C2084u;
    // 0x2c2084: 0x2882011c  slti        $v0, $a0, 0x11C
    ctx->pc = 0x2c2084u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)284) ? 1 : 0);
    // 0x2c2088: 0x1440007e  bnez        $v0, . + 4 + (0x7E << 2)
    ctx->pc = 0x2C2088u;
    {
        const bool branch_taken_0x2c2088 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c2088) {
            ctx->pc = 0x2C2284u;
            goto label_2c2284;
        }
    }
    ctx->pc = 0x2C2090u;
    // 0x2c2090: 0x8e040008  lw          $a0, 0x8($s0)
    ctx->pc = 0x2c2090u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 8)));
    // 0x2c2094: 0x2881003c  slti        $at, $a0, 0x3C
    ctx->pc = 0x2c2094u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)60) ? 1 : 0);
    // 0x2c2098: 0x50200015  beql        $at, $zero, . + 4 + (0x15 << 2)
    ctx->pc = 0x2C2098u;
    {
        const bool branch_taken_0x2c2098 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2098) {
            ctx->pc = 0x2C209Cu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2098u;
            // 0x2c209c: 0x2881012c  slti        $at, $a0, 0x12C (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)300) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C20F0u;
            goto label_2c20f0;
        }
    }
    ctx->pc = 0x2C20A0u;
    // 0x2c20a0: 0x41a00  sll         $v1, $a0, 8
    ctx->pc = 0x2c20a0u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 4), 8));
    // 0x2c20a4: 0x3c028888  lui         $v0, 0x8888
    ctx->pc = 0x2c20a4u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)34952 << 16));
    // 0x2c20a8: 0x642023  subu        $a0, $v1, $a0
    ctx->pc = 0x2c20a8u;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c20ac: 0x34428889  ori         $v0, $v0, 0x8889
    ctx->pc = 0x2c20acu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)34953);
    // 0x2c20b0: 0x440018  mult        $zero, $v0, $a0
    ctx->pc = 0x2c20b0u;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 4); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c20b4: 0x41fc2  srl         $v1, $a0, 31
    ctx->pc = 0x2c20b4u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 4), 31));
    // 0x2c20b8: 0x0  nop
    ctx->pc = 0x2c20b8u;
    // NOP
    // 0x2c20bc: 0x1010  mfhi        $v0
    ctx->pc = 0x2c20bcu;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c20c0: 0x441021  addu        $v0, $v0, $a0
    ctx->pc = 0x2c20c0u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 4)));
    // 0x2c20c4: 0x21143  sra         $v0, $v0, 5
    ctx->pc = 0x2c20c4u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 5));
    // 0x2c20c8: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c20c8u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c20cc: 0x28620100  slti        $v0, $v1, 0x100
    ctx->pc = 0x2c20ccu;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)256) ? 1 : 0);
    // 0x2c20d0: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C20D0u;
    {
        const bool branch_taken_0x2c20d0 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c20d0) {
            ctx->pc = 0x2C20D4u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C20D0u;
            // 0x2c20d4: 0x306500ff  andi        $a1, $v1, 0xFF (Delay Slot)
            SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C20E0u;
            goto label_2c20e0;
        }
    }
    ctx->pc = 0x2C20D8u;
    // 0x2c20d8: 0x240300ff  addiu       $v1, $zero, 0xFF
    ctx->pc = 0x2c20d8u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    // 0x2c20dc: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c20dcu;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
label_2c20e0:
    // 0x2c20e0: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C20E0u;
    SET_GPR_U32(ctx, 31, 0x2C20E8u);
    ctx->pc = 0x2C20E4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C20E0u;
    // 0x2c20e4: 0x240202d  daddu       $a0, $s2, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C20E0u, 0x2C20E8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C20E8u;
label_2c20e8:
    // 0x2c20e8: 0x10000023  b           . + 4 + (0x23 << 2)
    ctx->pc = 0x2C20E8u;
    {
        const bool branch_taken_0x2c20e8 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C20ECu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C20E8u;
        // 0x2c20ec: 0x8e020008  lw          $v0, 0x8($s0) (Delay Slot)
        SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 8)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c20e8) {
            ctx->pc = 0x2C2178u;
            goto label_2c2178;
        }
    }
    ctx->pc = 0x2C20F0u;
label_2c20f0:
    // 0x2c20f0: 0x50200006  beql        $at, $zero, . + 4 + (0x6 << 2)
    ctx->pc = 0x2C20F0u;
    {
        const bool branch_taken_0x2c20f0 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c20f0) {
            ctx->pc = 0x2C20F4u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C20F0u;
            // 0x2c20f4: 0x28810168  slti        $at, $a0, 0x168 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)360) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C210Cu;
            goto label_2c210c;
        }
    }
    ctx->pc = 0x2C20F8u;
    // 0x2c20f8: 0x240202d  daddu       $a0, $s2, $zero
    ctx->pc = 0x2c20f8u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c20fc: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C20FCu;
    SET_GPR_U32(ctx, 31, 0x2C2104u);
    ctx->pc = 0x2C2100u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C20FCu;
    // 0x2c2100: 0x240500ff  addiu       $a1, $zero, 0xFF (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C20FCu, 0x2C2104u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2104u;
label_2c2104:
    // 0x2c2104: 0x1000001b  b           . + 4 + (0x1B << 2)
    ctx->pc = 0x2C2104u;
    {
        const bool branch_taken_0x2c2104 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2104) {
            ctx->pc = 0x2C2174u;
            goto label_2c2174;
        }
    }
    ctx->pc = 0x2C210Cu;
label_2c210c:
    // 0x2c210c: 0x50200017  beql        $at, $zero, . + 4 + (0x17 << 2)
    ctx->pc = 0x2C210Cu;
    {
        const bool branch_taken_0x2c210c = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c210c) {
            ctx->pc = 0x2C2110u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C210Cu;
            // 0x2c2110: 0x240202d  daddu       $a0, $s2, $zero (Delay Slot)
            SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C216Cu;
            goto label_2c216c;
        }
    }
    ctx->pc = 0x2C2114u;
    // 0x2c2114: 0x24030168  addiu       $v1, $zero, 0x168
    ctx->pc = 0x2c2114u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 360));
    // 0x2c2118: 0x3c028888  lui         $v0, 0x8888
    ctx->pc = 0x2c2118u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)34952 << 16));
    // 0x2c211c: 0x642023  subu        $a0, $v1, $a0
    ctx->pc = 0x2c211cu;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c2120: 0x34428889  ori         $v0, $v0, 0x8889
    ctx->pc = 0x2c2120u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)34953);
    // 0x2c2124: 0x41a00  sll         $v1, $a0, 8
    ctx->pc = 0x2c2124u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 4), 8));
    // 0x2c2128: 0x642023  subu        $a0, $v1, $a0
    ctx->pc = 0x2c2128u;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c212c: 0x440018  mult        $zero, $v0, $a0
    ctx->pc = 0x2c212cu;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 4); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c2130: 0x41fc2  srl         $v1, $a0, 31
    ctx->pc = 0x2c2130u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 4), 31));
    // 0x2c2134: 0x0  nop
    ctx->pc = 0x2c2134u;
    // NOP
    // 0x2c2138: 0x1010  mfhi        $v0
    ctx->pc = 0x2c2138u;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c213c: 0x441021  addu        $v0, $v0, $a0
    ctx->pc = 0x2c213cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 4)));
    // 0x2c2140: 0x21143  sra         $v0, $v0, 5
    ctx->pc = 0x2c2140u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 5));
    // 0x2c2144: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c2144u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c2148: 0x28620100  slti        $v0, $v1, 0x100
    ctx->pc = 0x2c2148u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)256) ? 1 : 0);
    // 0x2c214c: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C214Cu;
    {
        const bool branch_taken_0x2c214c = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c214c) {
            ctx->pc = 0x2C2150u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C214Cu;
            // 0x2c2150: 0x306500ff  andi        $a1, $v1, 0xFF (Delay Slot)
            SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C215Cu;
            goto label_2c215c;
        }
    }
    ctx->pc = 0x2C2154u;
    // 0x2c2154: 0x240300ff  addiu       $v1, $zero, 0xFF
    ctx->pc = 0x2c2154u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    // 0x2c2158: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c2158u;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
label_2c215c:
    // 0x2c215c: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C215Cu;
    SET_GPR_U32(ctx, 31, 0x2C2164u);
    ctx->pc = 0x2C2160u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C215Cu;
    // 0x2c2160: 0x240202d  daddu       $a0, $s2, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C215Cu, 0x2C2164u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2164u;
label_2c2164:
    // 0x2c2164: 0x10000003  b           . + 4 + (0x3 << 2)
    ctx->pc = 0x2C2164u;
    {
        const bool branch_taken_0x2c2164 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2164) {
            ctx->pc = 0x2C2174u;
            goto label_2c2174;
        }
    }
    ctx->pc = 0x2C216Cu;
label_2c216c:
    // 0x2c216c: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C216Cu;
    SET_GPR_U32(ctx, 31, 0x2C2174u);
    ctx->pc = 0x2C2170u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C216Cu;
    // 0x2c2170: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C216Cu, 0x2C2174u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2174u;
label_2c2174:
    // 0x2c2174: 0x8e020008  lw          $v0, 0x8($s0)
    ctx->pc = 0x2c2174u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 8)));
label_2c2178:
    // 0x2c2178: 0x24420001  addiu       $v0, $v0, 0x1
    ctx->pc = 0x2c2178u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c217c: 0x10000041  b           . + 4 + (0x41 << 2)
    ctx->pc = 0x2C217Cu;
    {
        const bool branch_taken_0x2c217c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C2180u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C217Cu;
        // 0x2c2180: 0xae020008  sw          $v0, 0x8($s0) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 16), 8), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c217c) {
            ctx->pc = 0x2C2284u;
            goto label_2c2284;
        }
    }
    ctx->pc = 0x2C2184u;
label_2c2184:
    // 0x2c2184: 0x2881001e  slti        $at, $a0, 0x1E
    ctx->pc = 0x2c2184u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)30) ? 1 : 0);
    // 0x2c2188: 0x50200015  beql        $at, $zero, . + 4 + (0x15 << 2)
    ctx->pc = 0x2C2188u;
    {
        const bool branch_taken_0x2c2188 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2188) {
            ctx->pc = 0x2C218Cu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2188u;
            // 0x2c218c: 0x28810096  slti        $at, $a0, 0x96 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)150) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C21E0u;
            goto label_2c21e0;
        }
    }
    ctx->pc = 0x2C2190u;
    // 0x2c2190: 0x41a00  sll         $v1, $a0, 8
    ctx->pc = 0x2c2190u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 4), 8));
    // 0x2c2194: 0x3c028888  lui         $v0, 0x8888
    ctx->pc = 0x2c2194u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)34952 << 16));
    // 0x2c2198: 0x642023  subu        $a0, $v1, $a0
    ctx->pc = 0x2c2198u;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c219c: 0x34428889  ori         $v0, $v0, 0x8889
    ctx->pc = 0x2c219cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)34953);
    // 0x2c21a0: 0x440018  mult        $zero, $v0, $a0
    ctx->pc = 0x2c21a0u;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 4); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c21a4: 0x41fc2  srl         $v1, $a0, 31
    ctx->pc = 0x2c21a4u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 4), 31));
    // 0x2c21a8: 0x0  nop
    ctx->pc = 0x2c21a8u;
    // NOP
    // 0x2c21ac: 0x1010  mfhi        $v0
    ctx->pc = 0x2c21acu;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c21b0: 0x441021  addu        $v0, $v0, $a0
    ctx->pc = 0x2c21b0u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 4)));
    // 0x2c21b4: 0x21103  sra         $v0, $v0, 4
    ctx->pc = 0x2c21b4u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 4));
    // 0x2c21b8: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c21b8u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c21bc: 0x28620100  slti        $v0, $v1, 0x100
    ctx->pc = 0x2c21bcu;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)256) ? 1 : 0);
    // 0x2c21c0: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C21C0u;
    {
        const bool branch_taken_0x2c21c0 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c21c0) {
            ctx->pc = 0x2C21C4u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C21C0u;
            // 0x2c21c4: 0x306500ff  andi        $a1, $v1, 0xFF (Delay Slot)
            SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C21D0u;
            goto label_2c21d0;
        }
    }
    ctx->pc = 0x2C21C8u;
    // 0x2c21c8: 0x240300ff  addiu       $v1, $zero, 0xFF
    ctx->pc = 0x2c21c8u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    // 0x2c21cc: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c21ccu;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
label_2c21d0:
    // 0x2c21d0: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C21D0u;
    SET_GPR_U32(ctx, 31, 0x2C21D8u);
    ctx->pc = 0x2C21D4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C21D0u;
    // 0x2c21d4: 0x240202d  daddu       $a0, $s2, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C21D0u, 0x2C21D8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C21D8u;
label_2c21d8:
    // 0x2c21d8: 0x10000028  b           . + 4 + (0x28 << 2)
    ctx->pc = 0x2C21D8u;
    {
        const bool branch_taken_0x2c21d8 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C21DCu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C21D8u;
        // 0x2c21dc: 0x8e020008  lw          $v0, 0x8($s0) (Delay Slot)
        SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 8)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c21d8) {
            ctx->pc = 0x2C227Cu;
            goto label_2c227c;
        }
    }
    ctx->pc = 0x2C21E0u;
label_2c21e0:
    // 0x2c21e0: 0x50200006  beql        $at, $zero, . + 4 + (0x6 << 2)
    ctx->pc = 0x2C21E0u;
    {
        const bool branch_taken_0x2c21e0 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c21e0) {
            ctx->pc = 0x2C21E4u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C21E0u;
            // 0x2c21e4: 0x288100b4  slti        $at, $a0, 0xB4 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 4) < (int64_t)(int32_t)180) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C21FCu;
            goto label_2c21fc;
        }
    }
    ctx->pc = 0x2C21E8u;
    // 0x2c21e8: 0x240202d  daddu       $a0, $s2, $zero
    ctx->pc = 0x2c21e8u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c21ec: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C21ECu;
    SET_GPR_U32(ctx, 31, 0x2C21F4u);
    ctx->pc = 0x2C21F0u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C21ECu;
    // 0x2c21f0: 0x240500ff  addiu       $a1, $zero, 0xFF (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C21ECu, 0x2C21F4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C21F4u;
label_2c21f4:
    // 0x2c21f4: 0x10000020  b           . + 4 + (0x20 << 2)
    ctx->pc = 0x2C21F4u;
    {
        const bool branch_taken_0x2c21f4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c21f4) {
            ctx->pc = 0x2C2278u;
            goto label_2c2278;
        }
    }
    ctx->pc = 0x2C21FCu;
label_2c21fc:
    // 0x2c21fc: 0x50200017  beql        $at, $zero, . + 4 + (0x17 << 2)
    ctx->pc = 0x2C21FCu;
    {
        const bool branch_taken_0x2c21fc = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c21fc) {
            ctx->pc = 0x2C2200u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C21FCu;
            // 0x2c2200: 0x240202d  daddu       $a0, $s2, $zero (Delay Slot)
            SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C225Cu;
            goto label_2c225c;
        }
    }
    ctx->pc = 0x2C2204u;
    // 0x2c2204: 0x240300b4  addiu       $v1, $zero, 0xB4
    ctx->pc = 0x2c2204u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 180));
    // 0x2c2208: 0x3c028888  lui         $v0, 0x8888
    ctx->pc = 0x2c2208u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)34952 << 16));
    // 0x2c220c: 0x642023  subu        $a0, $v1, $a0
    ctx->pc = 0x2c220cu;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c2210: 0x34428889  ori         $v0, $v0, 0x8889
    ctx->pc = 0x2c2210u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)34953);
    // 0x2c2214: 0x41a00  sll         $v1, $a0, 8
    ctx->pc = 0x2c2214u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 4), 8));
    // 0x2c2218: 0x642023  subu        $a0, $v1, $a0
    ctx->pc = 0x2c2218u;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c221c: 0x440018  mult        $zero, $v0, $a0
    ctx->pc = 0x2c221cu;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 4); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c2220: 0x41fc2  srl         $v1, $a0, 31
    ctx->pc = 0x2c2220u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 4), 31));
    // 0x2c2224: 0x0  nop
    ctx->pc = 0x2c2224u;
    // NOP
    // 0x2c2228: 0x1010  mfhi        $v0
    ctx->pc = 0x2c2228u;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c222c: 0x441021  addu        $v0, $v0, $a0
    ctx->pc = 0x2c222cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 4)));
    // 0x2c2230: 0x21103  sra         $v0, $v0, 4
    ctx->pc = 0x2c2230u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 4));
    // 0x2c2234: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c2234u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c2238: 0x28620100  slti        $v0, $v1, 0x100
    ctx->pc = 0x2c2238u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)256) ? 1 : 0);
    // 0x2c223c: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C223Cu;
    {
        const bool branch_taken_0x2c223c = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c223c) {
            ctx->pc = 0x2C2240u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C223Cu;
            // 0x2c2240: 0x306500ff  andi        $a1, $v1, 0xFF (Delay Slot)
            SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C224Cu;
            goto label_2c224c;
        }
    }
    ctx->pc = 0x2C2244u;
    // 0x2c2244: 0x240300ff  addiu       $v1, $zero, 0xFF
    ctx->pc = 0x2c2244u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    // 0x2c2248: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c2248u;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
label_2c224c:
    // 0x2c224c: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C224Cu;
    SET_GPR_U32(ctx, 31, 0x2C2254u);
    ctx->pc = 0x2C2250u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C224Cu;
    // 0x2c2250: 0x240202d  daddu       $a0, $s2, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C224Cu, 0x2C2254u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2254u;
label_2c2254:
    // 0x2c2254: 0x10000008  b           . + 4 + (0x8 << 2)
    ctx->pc = 0x2C2254u;
    {
        const bool branch_taken_0x2c2254 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2254) {
            ctx->pc = 0x2C2278u;
            goto label_2c2278;
        }
    }
    ctx->pc = 0x2C225Cu;
label_2c225c:
    // 0x2c225c: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C225Cu;
    SET_GPR_U32(ctx, 31, 0x2C2264u);
    ctx->pc = 0x2C2260u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C225Cu;
    // 0x2c2260: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C225Cu, 0x2C2264u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2264u;
label_2c2264:
    // 0x2c2264: 0x8e030008  lw          $v1, 0x8($s0)
    ctx->pc = 0x2c2264u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 8)));
    // 0x2c2268: 0x240200d2  addiu       $v0, $zero, 0xD2
    ctx->pc = 0x2c2268u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 210));
    // 0x2c226c: 0x14620002  bne         $v1, $v0, . + 4 + (0x2 << 2)
    ctx->pc = 0x2C226Cu;
    {
        const bool branch_taken_0x2c226c = (GPR_U64(ctx, 3) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c226c) {
            ctx->pc = 0x2C2278u;
            goto label_2c2278;
        }
    }
    ctx->pc = 0x2C2274u;
    // 0x2c2274: 0x24110001  addiu       $s1, $zero, 0x1
    ctx->pc = 0x2c2274u;
    SET_GPR_S32(ctx, 17, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
label_2c2278:
    // 0x2c2278: 0x8e020008  lw          $v0, 0x8($s0)
    ctx->pc = 0x2c2278u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 8)));
label_2c227c:
    // 0x2c227c: 0x24420001  addiu       $v0, $v0, 0x1
    ctx->pc = 0x2c227cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c2280: 0xae020008  sw          $v0, 0x8($s0)
    ctx->pc = 0x2c2280u;
    WRITE32(ADD32(GPR_U32(ctx, 16), 8), GPR_U32(ctx, 2));
label_2c2284:
    // 0x2c2284: 0x12200013  beqz        $s1, . + 4 + (0x13 << 2)
    ctx->pc = 0x2C2284u;
    {
        const bool branch_taken_0x2c2284 = (GPR_U64(ctx, 17) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2284) {
            ctx->pc = 0x2C22D4u;
            goto label_2c22d4;
        }
    }
    ctx->pc = 0x2C228Cu;
    // 0x2c228c: 0x240202d  daddu       $a0, $s2, $zero
    ctx->pc = 0x2c228cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2290: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C2290u;
    SET_GPR_U32(ctx, 31, 0x2C2298u);
    ctx->pc = 0x2C2294u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2290u;
    // 0x2c2294: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C2290u, 0x2C2298u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2298u;
label_2c2298:
    // 0x2c2298: 0x8e02000c  lw          $v0, 0xC($s0)
    ctx->pc = 0x2c2298u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 12)));
    // 0x2c229c: 0x240202d  daddu       $a0, $s2, $zero
    ctx->pc = 0x2c229cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c22a0: 0x24420001  addiu       $v0, $v0, 0x1
    ctx->pc = 0x2c22a0u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c22a4: 0xae02000c  sw          $v0, 0xC($s0)
    ctx->pc = 0x2c22a4u;
    WRITE32(ADD32(GPR_U32(ctx, 16), 12), GPR_U32(ctx, 2));
    // 0x2c22a8: 0xae000008  sw          $zero, 0x8($s0)
    ctx->pc = 0x2c22a8u;
    WRITE32(ADD32(GPR_U32(ctx, 16), 8), GPR_U32(ctx, 0));
    // 0x2c22ac: 0x8e06000c  lw          $a2, 0xC($s0)
    ctx->pc = 0x2c22acu;
    SET_GPR_S32(ctx, 6, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 12)));
    // 0x2c22b0: 0xc049448  jal         func_125120
    ctx->pc = 0x2C22B0u;
    SET_GPR_U32(ctx, 31, 0x2C22B8u);
    ctx->pc = 0x2C22B4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C22B0u;
    // 0x2c22b4: 0x24050016  addiu       $a1, $zero, 0x16 (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 22));
    ctx->in_delay_slot = false;
    ctx->pc = 0x125120u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x125120u, 0x2C22B0u, 0x2C22B8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C22B8u;
label_2c22b8:
    // 0x2c22b8: 0x240202d  daddu       $a0, $s2, $zero
    ctx->pc = 0x2c22b8u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c22bc: 0xc0732f4  jal         func_1CCBD0
    ctx->pc = 0x2C22BCu;
    SET_GPR_U32(ctx, 31, 0x2C22C4u);
    ctx->pc = 0x2C22C0u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C22BCu;
    // 0x2c22c0: 0x24050025  addiu       $a1, $zero, 0x25 (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 37));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBD0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBD0u, 0x2C22BCu, 0x2C22C4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C22C4u;
label_2c22c4:
    // 0x2c22c4: 0x10000003  b           . + 4 + (0x3 << 2)
    ctx->pc = 0x2C22C4u;
    {
        const bool branch_taken_0x2c22c4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c22c4) {
            ctx->pc = 0x2C22D4u;
            goto label_2c22d4;
        }
    }
    ctx->pc = 0x2C22CCu;
label_2c22cc:
    // 0x2c22cc: 0xc073a00  jal         func_1CE800
    ctx->pc = 0x2C22CCu;
    SET_GPR_U32(ctx, 31, 0x2C22D4u);
    ctx->pc = 0x1CE800u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE800u, 0x2C22CCu, 0x2C22D4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C22D4u;
label_2c22d4:
    // 0x2c22d4: 0xdfbf0030  ld          $ra, 0x30($sp)
    ctx->pc = 0x2c22d4u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 48)));
label_2c22d8:
    // 0x2c22d8: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c22d8u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c22dc: 0x7bb20020  lq          $s2, 0x20($sp)
    ctx->pc = 0x2c22dcu;
    SET_GPR_VEC(ctx, 18, READ128(ADD32(GPR_U32(ctx, 29), 32)));
    // 0x2c22e0: 0x7bb10010  lq          $s1, 0x10($sp)
    ctx->pc = 0x2c22e0u;
    SET_GPR_VEC(ctx, 17, READ128(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c22e4: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c22e4u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c22e8: 0x3e00008  jr          $ra
    ctx->pc = 0x2C22E8u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C22ECu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C22E8u;
        // 0x2c22ec: 0x27bd0040  addiu       $sp, $sp, 0x40 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 64));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C22E8u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C22F0u;
}


// Function: sub_002C22F0
// Address: 0x2c22f0 - 0x2c2390
void sub_002C22F0_0x2c22f0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C22F0_0x2c22f0");
#endif

    switch (ctx->pc) {
        case 0x2c230cu: goto label_2c230c;
        case 0x2c233cu: goto label_2c233c;
        case 0x2c236cu: goto label_2c236c;
        case 0x2c237cu: goto label_2c237c;
        default: break;
    }

    ctx->pc = 0x2c22f0u;

    // 0x2c22f0: 0x27bdff60  addiu       $sp, $sp, -0xA0
    ctx->pc = 0x2c22f0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967136));
    // 0x2c22f4: 0x80482d  daddu       $t1, $a0, $zero
    ctx->pc = 0x2c22f4u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c22f8: 0x3c06002f  lui         $a2, 0x2F
    ctx->pc = 0x2c22f8u;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)47 << 16));
    // 0x2c22fc: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c22fcu;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c2300: 0x24c6e040  addiu       $a2, $a2, -0x1FC0
    ctx->pc = 0x2c2300u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4294959168));
    // 0x2c2304: 0x27a50050  addiu       $a1, $sp, 0x50
    ctx->pc = 0x2c2304u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 80));
    // 0x2c2308: 0x24040013  addiu       $a0, $zero, 0x13
    ctx->pc = 0x2c2308u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 19));
label_2c230c:
    // 0x2c230c: 0x84c30000  lh          $v1, 0x0($a2)
    ctx->pc = 0x2c230cu;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 0)));
    // 0x2c2310: 0x2484ffff  addiu       $a0, $a0, -0x1
    ctx->pc = 0x2c2310u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 4294967295));
    // 0x2c2314: 0x84c20002  lh          $v0, 0x2($a2)
    ctx->pc = 0x2c2314u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 2)));
    // 0x2c2318: 0xa4a30000  sh          $v1, 0x0($a1)
    ctx->pc = 0x2c2318u;
    WRITE16(ADD32(GPR_U32(ctx, 5), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c231c: 0xa4a20002  sh          $v0, 0x2($a1)
    ctx->pc = 0x2c231cu;
    WRITE16(ADD32(GPR_U32(ctx, 5), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c2320: 0x24c60004  addiu       $a2, $a2, 0x4
    ctx->pc = 0x2c2320u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
    // 0x2c2324: 0x1c80fff9  bgtz        $a0, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C2324u;
    {
        const bool branch_taken_0x2c2324 = (GPR_S64(ctx, 4) > 0);
        ctx->pc = 0x2C2328u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2324u;
        // 0x2c2328: 0x24a50004  addiu       $a1, $a1, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2324) {
            ctx->pc = 0x2C230Cu;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c230c;
        }
    }
    ctx->pc = 0x2C232Cu;
    // 0x2c232c: 0x3c06002f  lui         $a2, 0x2F
    ctx->pc = 0x2c232cu;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)47 << 16));
    // 0x2c2330: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c2330u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c2334: 0x24c6e090  addiu       $a2, $a2, -0x1F70
    ctx->pc = 0x2c2334u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4294959248));
    // 0x2c2338: 0x2404000d  addiu       $a0, $zero, 0xD
    ctx->pc = 0x2c2338u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 13));
label_2c233c:
    // 0x2c233c: 0x84c30000  lh          $v1, 0x0($a2)
    ctx->pc = 0x2c233cu;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 0)));
    // 0x2c2340: 0x2484ffff  addiu       $a0, $a0, -0x1
    ctx->pc = 0x2c2340u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 4294967295));
    // 0x2c2344: 0x84c20002  lh          $v0, 0x2($a2)
    ctx->pc = 0x2c2344u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 2)));
    // 0x2c2348: 0xa4a30000  sh          $v1, 0x0($a1)
    ctx->pc = 0x2c2348u;
    WRITE16(ADD32(GPR_U32(ctx, 5), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c234c: 0xa4a20002  sh          $v0, 0x2($a1)
    ctx->pc = 0x2c234cu;
    WRITE16(ADD32(GPR_U32(ctx, 5), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c2350: 0x24c60004  addiu       $a2, $a2, 0x4
    ctx->pc = 0x2c2350u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
    // 0x2c2354: 0x1c80fff9  bgtz        $a0, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C2354u;
    {
        const bool branch_taken_0x2c2354 = (GPR_S64(ctx, 4) > 0);
        ctx->pc = 0x2C2358u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2354u;
        // 0x2c2358: 0x24a50004  addiu       $a1, $a1, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2354) {
            ctx->pc = 0x2C233Cu;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c233c;
        }
    }
    ctx->pc = 0x2C235Cu;
    // 0x2c235c: 0x120202d  daddu       $a0, $t1, $zero
    ctx->pc = 0x2c235cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 9) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2360: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c2360u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c2364: 0xc0b05a4  jal         func_2C1690
    ctx->pc = 0x2C2364u;
    SET_GPR_U32(ctx, 31, 0x2C236Cu);
    ctx->pc = 0x2C2368u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2364u;
    // 0x2c2368: 0x2406000d  addiu       $a2, $zero, 0xD (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 13));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1690u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1690u, 0x2C2364u, 0x2C236Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C236Cu;
label_2c236c:
    // 0x2c236c: 0x120202d  daddu       $a0, $t1, $zero
    ctx->pc = 0x2c236cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 9) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2370: 0x27a50050  addiu       $a1, $sp, 0x50
    ctx->pc = 0x2c2370u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 80));
    // 0x2c2374: 0xc0b05cc  jal         func_2C1730
    ctx->pc = 0x2C2374u;
    SET_GPR_U32(ctx, 31, 0x2C237Cu);
    ctx->pc = 0x2C2378u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2374u;
    // 0x2c2378: 0x24060012  addiu       $a2, $zero, 0x12 (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 18));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1730u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1730u, 0x2C2374u, 0x2C237Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C237Cu;
label_2c237c:
    // 0x2c237c: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c237cu;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c2380: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c2380u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2384: 0x3e00008  jr          $ra
    ctx->pc = 0x2C2384u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C2388u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2384u;
        // 0x2c2388: 0x27bd00a0  addiu       $sp, $sp, 0xA0 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 160));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C2384u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C238Cu;
    // 0x2c238c: 0x0  nop
    ctx->pc = 0x2c238cu;
    // NOP
    ctx->pc = 0x2c2390u;
}


// Function: sub_002C2390
// Address: 0x2c2390 - 0x2c2420
void sub_002C2390_0x2c2390(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C2390_0x2c2390");
#endif

    switch (ctx->pc) {
        case 0x2c23acu: goto label_2c23ac;
        case 0x2c23dcu: goto label_2c23dc;
        case 0x2c240cu: goto label_2c240c;
        case 0x2c241cu: goto label_2c241c;
        default: break;
    }

    ctx->pc = 0x2c2390u;

    // 0x2c2390: 0x27bdff60  addiu       $sp, $sp, -0xA0
    ctx->pc = 0x2c2390u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967136));
    // 0x2c2394: 0x80482d  daddu       $t1, $a0, $zero
    ctx->pc = 0x2c2394u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2398: 0x3c06002f  lui         $a2, 0x2F
    ctx->pc = 0x2c2398u;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)47 << 16));
    // 0x2c239c: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c239cu;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c23a0: 0x24c6dfb0  addiu       $a2, $a2, -0x2050
    ctx->pc = 0x2c23a0u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4294959024));
    // 0x2c23a4: 0x27a50050  addiu       $a1, $sp, 0x50
    ctx->pc = 0x2c23a4u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 80));
    // 0x2c23a8: 0x24040011  addiu       $a0, $zero, 0x11
    ctx->pc = 0x2c23a8u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 17));
label_2c23ac:
    // 0x2c23ac: 0x84c30000  lh          $v1, 0x0($a2)
    ctx->pc = 0x2c23acu;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 0)));
    // 0x2c23b0: 0x2484ffff  addiu       $a0, $a0, -0x1
    ctx->pc = 0x2c23b0u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 4294967295));
    // 0x2c23b4: 0x84c20002  lh          $v0, 0x2($a2)
    ctx->pc = 0x2c23b4u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 2)));
    // 0x2c23b8: 0xa4a30000  sh          $v1, 0x0($a1)
    ctx->pc = 0x2c23b8u;
    WRITE16(ADD32(GPR_U32(ctx, 5), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c23bc: 0xa4a20002  sh          $v0, 0x2($a1)
    ctx->pc = 0x2c23bcu;
    WRITE16(ADD32(GPR_U32(ctx, 5), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c23c0: 0x24c60004  addiu       $a2, $a2, 0x4
    ctx->pc = 0x2c23c0u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
    // 0x2c23c4: 0x1c80fff9  bgtz        $a0, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C23C4u;
    {
        const bool branch_taken_0x2c23c4 = (GPR_S64(ctx, 4) > 0);
        ctx->pc = 0x2C23C8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C23C4u;
        // 0x2c23c8: 0x24a50004  addiu       $a1, $a1, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c23c4) {
            ctx->pc = 0x2C23ACu;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c23ac;
        }
    }
    ctx->pc = 0x2C23CCu;
    // 0x2c23cc: 0x3c06002f  lui         $a2, 0x2F
    ctx->pc = 0x2c23ccu;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)47 << 16));
    // 0x2c23d0: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c23d0u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c23d4: 0x24c6e000  addiu       $a2, $a2, -0x2000
    ctx->pc = 0x2c23d4u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4294959104));
    // 0x2c23d8: 0x2404000e  addiu       $a0, $zero, 0xE
    ctx->pc = 0x2c23d8u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 14));
label_2c23dc:
    // 0x2c23dc: 0x84c30000  lh          $v1, 0x0($a2)
    ctx->pc = 0x2c23dcu;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 0)));
    // 0x2c23e0: 0x2484ffff  addiu       $a0, $a0, -0x1
    ctx->pc = 0x2c23e0u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 4294967295));
    // 0x2c23e4: 0x84c20002  lh          $v0, 0x2($a2)
    ctx->pc = 0x2c23e4u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 2)));
    // 0x2c23e8: 0xa4a30000  sh          $v1, 0x0($a1)
    ctx->pc = 0x2c23e8u;
    WRITE16(ADD32(GPR_U32(ctx, 5), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c23ec: 0xa4a20002  sh          $v0, 0x2($a1)
    ctx->pc = 0x2c23ecu;
    WRITE16(ADD32(GPR_U32(ctx, 5), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c23f0: 0x24c60004  addiu       $a2, $a2, 0x4
    ctx->pc = 0x2c23f0u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
    // 0x2c23f4: 0x1c80fff9  bgtz        $a0, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C23F4u;
    {
        const bool branch_taken_0x2c23f4 = (GPR_S64(ctx, 4) > 0);
        ctx->pc = 0x2C23F8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C23F4u;
        // 0x2c23f8: 0x24a50004  addiu       $a1, $a1, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c23f4) {
            ctx->pc = 0x2C23DCu;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c23dc;
        }
    }
    ctx->pc = 0x2C23FCu;
    // 0x2c23fc: 0x120202d  daddu       $a0, $t1, $zero
    ctx->pc = 0x2c23fcu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 9) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2400: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c2400u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c2404: 0xc0b05a4  jal         func_2C1690
    ctx->pc = 0x2C2404u;
    SET_GPR_U32(ctx, 31, 0x2C240Cu);
    ctx->pc = 0x2C2408u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2404u;
    // 0x2c2408: 0x2406000e  addiu       $a2, $zero, 0xE (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 14));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1690u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1690u, 0x2C2404u, 0x2C240Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C240Cu;
label_2c240c:
    // 0x2c240c: 0x120202d  daddu       $a0, $t1, $zero
    ctx->pc = 0x2c240cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 9) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2410: 0x27a50050  addiu       $a1, $sp, 0x50
    ctx->pc = 0x2c2410u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 80));
    // 0x2c2414: 0xc0b05cc  jal         func_2C1730
    ctx->pc = 0x2C2414u;
    SET_GPR_U32(ctx, 31, 0x2C241Cu);
    ctx->pc = 0x2C2418u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2414u;
    // 0x2c2418: 0x24060010  addiu       $a2, $zero, 0x10 (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 16));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1730u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1730u, 0x2C2414u, 0x2C241Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C241Cu;
label_2c241c:
    // 0x2c241c: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c241cu;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    ctx->pc = 0x2c2420u;
}


// Function: sub_002C2420
// Address: 0x2c2420 - 0x2c2430
void sub_002C2420_0x2c2420(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C2420_0x2c2420");
#endif

    ctx->pc = 0x2c2420u;

    // 0x2c2420: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c2420u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2424: 0x3e00008  jr          $ra
    ctx->pc = 0x2C2424u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C2428u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2424u;
        // 0x2c2428: 0x27bd00a0  addiu       $sp, $sp, 0xA0 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 160));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C2424u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C242Cu;
    // 0x2c242c: 0x0  nop
    ctx->pc = 0x2c242cu;
    // NOP
    ctx->pc = 0x2c2430u;
}


// Function: sub_002C2430
// Address: 0x2c2430 - 0x2c24d0
void sub_002C2430_0x2c2430(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C2430_0x2c2430");
#endif

    switch (ctx->pc) {
        case 0x2c244cu: goto label_2c244c;
        case 0x2c247cu: goto label_2c247c;
        case 0x2c24acu: goto label_2c24ac;
        case 0x2c24bcu: goto label_2c24bc;
        default: break;
    }

    ctx->pc = 0x2c2430u;

    // 0x2c2430: 0x27bdff70  addiu       $sp, $sp, -0x90
    ctx->pc = 0x2c2430u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967152));
    // 0x2c2434: 0x80482d  daddu       $t1, $a0, $zero
    ctx->pc = 0x2c2434u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2438: 0x3c06002f  lui         $a2, 0x2F
    ctx->pc = 0x2c2438u;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)47 << 16));
    // 0x2c243c: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c243cu;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c2440: 0x24c6df30  addiu       $a2, $a2, -0x20D0
    ctx->pc = 0x2c2440u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4294958896));
    // 0x2c2444: 0x27a50050  addiu       $a1, $sp, 0x50
    ctx->pc = 0x2c2444u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 80));
    // 0x2c2448: 0x24040010  addiu       $a0, $zero, 0x10
    ctx->pc = 0x2c2448u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 16));
label_2c244c:
    // 0x2c244c: 0x84c30000  lh          $v1, 0x0($a2)
    ctx->pc = 0x2c244cu;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 0)));
    // 0x2c2450: 0x2484ffff  addiu       $a0, $a0, -0x1
    ctx->pc = 0x2c2450u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 4294967295));
    // 0x2c2454: 0x84c20002  lh          $v0, 0x2($a2)
    ctx->pc = 0x2c2454u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 2)));
    // 0x2c2458: 0xa4a30000  sh          $v1, 0x0($a1)
    ctx->pc = 0x2c2458u;
    WRITE16(ADD32(GPR_U32(ctx, 5), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c245c: 0xa4a20002  sh          $v0, 0x2($a1)
    ctx->pc = 0x2c245cu;
    WRITE16(ADD32(GPR_U32(ctx, 5), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c2460: 0x24c60004  addiu       $a2, $a2, 0x4
    ctx->pc = 0x2c2460u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
    // 0x2c2464: 0x1c80fff9  bgtz        $a0, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C2464u;
    {
        const bool branch_taken_0x2c2464 = (GPR_S64(ctx, 4) > 0);
        ctx->pc = 0x2C2468u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2464u;
        // 0x2c2468: 0x24a50004  addiu       $a1, $a1, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2464) {
            ctx->pc = 0x2C244Cu;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c244c;
        }
    }
    ctx->pc = 0x2C246Cu;
    // 0x2c246c: 0x3c06002f  lui         $a2, 0x2F
    ctx->pc = 0x2c246cu;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)47 << 16));
    // 0x2c2470: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c2470u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c2474: 0x24c6df70  addiu       $a2, $a2, -0x2090
    ctx->pc = 0x2c2474u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4294958960));
    // 0x2c2478: 0x2404000d  addiu       $a0, $zero, 0xD
    ctx->pc = 0x2c2478u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 13));
label_2c247c:
    // 0x2c247c: 0x84c30000  lh          $v1, 0x0($a2)
    ctx->pc = 0x2c247cu;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 0)));
    // 0x2c2480: 0x2484ffff  addiu       $a0, $a0, -0x1
    ctx->pc = 0x2c2480u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 4294967295));
    // 0x2c2484: 0x84c20002  lh          $v0, 0x2($a2)
    ctx->pc = 0x2c2484u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 2)));
    // 0x2c2488: 0xa4a30000  sh          $v1, 0x0($a1)
    ctx->pc = 0x2c2488u;
    WRITE16(ADD32(GPR_U32(ctx, 5), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c248c: 0xa4a20002  sh          $v0, 0x2($a1)
    ctx->pc = 0x2c248cu;
    WRITE16(ADD32(GPR_U32(ctx, 5), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c2490: 0x24c60004  addiu       $a2, $a2, 0x4
    ctx->pc = 0x2c2490u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
    // 0x2c2494: 0x1c80fff9  bgtz        $a0, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C2494u;
    {
        const bool branch_taken_0x2c2494 = (GPR_S64(ctx, 4) > 0);
        ctx->pc = 0x2C2498u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2494u;
        // 0x2c2498: 0x24a50004  addiu       $a1, $a1, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2494) {
            ctx->pc = 0x2C247Cu;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c247c;
        }
    }
    ctx->pc = 0x2C249Cu;
    // 0x2c249c: 0x120202d  daddu       $a0, $t1, $zero
    ctx->pc = 0x2c249cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 9) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c24a0: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c24a0u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c24a4: 0xc0b05b8  jal         func_2C16E0
    ctx->pc = 0x2C24A4u;
    SET_GPR_U32(ctx, 31, 0x2C24ACu);
    ctx->pc = 0x2C24A8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C24A4u;
    // 0x2c24a8: 0x2406000d  addiu       $a2, $zero, 0xD (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 13));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C16E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C16E0u, 0x2C24A4u, 0x2C24ACu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C24ACu;
label_2c24ac:
    // 0x2c24ac: 0x120202d  daddu       $a0, $t1, $zero
    ctx->pc = 0x2c24acu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 9) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c24b0: 0x27a50050  addiu       $a1, $sp, 0x50
    ctx->pc = 0x2c24b0u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 80));
    // 0x2c24b4: 0xc0b05cc  jal         func_2C1730
    ctx->pc = 0x2C24B4u;
    SET_GPR_U32(ctx, 31, 0x2C24BCu);
    ctx->pc = 0x2C24B8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C24B4u;
    // 0x2c24b8: 0x2406000f  addiu       $a2, $zero, 0xF (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 15));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1730u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1730u, 0x2C24B4u, 0x2C24BCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C24BCu;
label_2c24bc:
    // 0x2c24bc: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c24bcu;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c24c0: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c24c0u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c24c4: 0x3e00008  jr          $ra
    ctx->pc = 0x2C24C4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C24C8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C24C4u;
        // 0x2c24c8: 0x27bd0090  addiu       $sp, $sp, 0x90 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 144));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C24C4u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C24CCu;
    // 0x2c24cc: 0x0  nop
    ctx->pc = 0x2c24ccu;
    // NOP
    ctx->pc = 0x2c24d0u;
}


// Function: sub_002C24D0
// Address: 0x2c24d0 - 0x2c2570
void sub_002C24D0_0x2c24d0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C24D0_0x2c24d0");
#endif

    switch (ctx->pc) {
        case 0x2c24ecu: goto label_2c24ec;
        case 0x2c251cu: goto label_2c251c;
        case 0x2c254cu: goto label_2c254c;
        case 0x2c255cu: goto label_2c255c;
        default: break;
    }

    ctx->pc = 0x2c24d0u;

    // 0x2c24d0: 0x27bdff80  addiu       $sp, $sp, -0x80
    ctx->pc = 0x2c24d0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967168));
    // 0x2c24d4: 0x80482d  daddu       $t1, $a0, $zero
    ctx->pc = 0x2c24d4u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c24d8: 0x3c06002f  lui         $a2, 0x2F
    ctx->pc = 0x2c24d8u;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)47 << 16));
    // 0x2c24dc: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c24dcu;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c24e0: 0x24c6dec0  addiu       $a2, $a2, -0x2140
    ctx->pc = 0x2c24e0u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4294958784));
    // 0x2c24e4: 0x27a50040  addiu       $a1, $sp, 0x40
    ctx->pc = 0x2c24e4u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 64));
    // 0x2c24e8: 0x24040010  addiu       $a0, $zero, 0x10
    ctx->pc = 0x2c24e8u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 16));
label_2c24ec:
    // 0x2c24ec: 0x84c30000  lh          $v1, 0x0($a2)
    ctx->pc = 0x2c24ecu;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 0)));
    // 0x2c24f0: 0x2484ffff  addiu       $a0, $a0, -0x1
    ctx->pc = 0x2c24f0u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 4294967295));
    // 0x2c24f4: 0x84c20002  lh          $v0, 0x2($a2)
    ctx->pc = 0x2c24f4u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 2)));
    // 0x2c24f8: 0xa4a30000  sh          $v1, 0x0($a1)
    ctx->pc = 0x2c24f8u;
    WRITE16(ADD32(GPR_U32(ctx, 5), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c24fc: 0xa4a20002  sh          $v0, 0x2($a1)
    ctx->pc = 0x2c24fcu;
    WRITE16(ADD32(GPR_U32(ctx, 5), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c2500: 0x24c60004  addiu       $a2, $a2, 0x4
    ctx->pc = 0x2c2500u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
    // 0x2c2504: 0x1c80fff9  bgtz        $a0, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C2504u;
    {
        const bool branch_taken_0x2c2504 = (GPR_S64(ctx, 4) > 0);
        ctx->pc = 0x2C2508u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2504u;
        // 0x2c2508: 0x24a50004  addiu       $a1, $a1, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2504) {
            ctx->pc = 0x2C24ECu;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c24ec;
        }
    }
    ctx->pc = 0x2C250Cu;
    // 0x2c250c: 0x3c06002f  lui         $a2, 0x2F
    ctx->pc = 0x2c250cu;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)47 << 16));
    // 0x2c2510: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c2510u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c2514: 0x24c6df00  addiu       $a2, $a2, -0x2100
    ctx->pc = 0x2c2514u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4294958848));
    // 0x2c2518: 0x24040009  addiu       $a0, $zero, 0x9
    ctx->pc = 0x2c2518u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 9));
label_2c251c:
    // 0x2c251c: 0x84c30000  lh          $v1, 0x0($a2)
    ctx->pc = 0x2c251cu;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 0)));
    // 0x2c2520: 0x2484ffff  addiu       $a0, $a0, -0x1
    ctx->pc = 0x2c2520u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 4294967295));
    // 0x2c2524: 0x84c20002  lh          $v0, 0x2($a2)
    ctx->pc = 0x2c2524u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 6), 2)));
    // 0x2c2528: 0xa4a30000  sh          $v1, 0x0($a1)
    ctx->pc = 0x2c2528u;
    WRITE16(ADD32(GPR_U32(ctx, 5), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c252c: 0xa4a20002  sh          $v0, 0x2($a1)
    ctx->pc = 0x2c252cu;
    WRITE16(ADD32(GPR_U32(ctx, 5), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c2530: 0x24c60004  addiu       $a2, $a2, 0x4
    ctx->pc = 0x2c2530u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
    // 0x2c2534: 0x1c80fff9  bgtz        $a0, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C2534u;
    {
        const bool branch_taken_0x2c2534 = (GPR_S64(ctx, 4) > 0);
        ctx->pc = 0x2C2538u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2534u;
        // 0x2c2538: 0x24a50004  addiu       $a1, $a1, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2534) {
            ctx->pc = 0x2C251Cu;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c251c;
        }
    }
    ctx->pc = 0x2C253Cu;
    // 0x2c253c: 0x120202d  daddu       $a0, $t1, $zero
    ctx->pc = 0x2c253cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 9) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2540: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c2540u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c2544: 0xc0b05b8  jal         func_2C16E0
    ctx->pc = 0x2C2544u;
    SET_GPR_U32(ctx, 31, 0x2C254Cu);
    ctx->pc = 0x2C2548u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2544u;
    // 0x2c2548: 0x24060009  addiu       $a2, $zero, 0x9 (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 9));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C16E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C16E0u, 0x2C2544u, 0x2C254Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C254Cu;
label_2c254c:
    // 0x2c254c: 0x120202d  daddu       $a0, $t1, $zero
    ctx->pc = 0x2c254cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 9) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2550: 0x27a50040  addiu       $a1, $sp, 0x40
    ctx->pc = 0x2c2550u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 64));
    // 0x2c2554: 0xc0b05cc  jal         func_2C1730
    ctx->pc = 0x2C2554u;
    SET_GPR_U32(ctx, 31, 0x2C255Cu);
    ctx->pc = 0x2C2558u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2554u;
    // 0x2c2558: 0x2406000f  addiu       $a2, $zero, 0xF (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 15));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1730u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1730u, 0x2C2554u, 0x2C255Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C255Cu;
label_2c255c:
    // 0x2c255c: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c255cu;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c2560: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c2560u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2564: 0x3e00008  jr          $ra
    ctx->pc = 0x2C2564u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C2568u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2564u;
        // 0x2c2568: 0x27bd0080  addiu       $sp, $sp, 0x80 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 128));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C2564u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C256Cu;
    // 0x2c256c: 0x0  nop
    ctx->pc = 0x2c256cu;
    // NOP
    ctx->pc = 0x2c2570u;
}


// Function: sub_002C2570
// Address: 0x2c2570 - 0x2c25d0
void sub_002C2570_0x2c2570(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C2570_0x2c2570");
#endif

    switch (ctx->pc) {
        case 0x2c2588u: goto label_2c2588;
        case 0x2c25b4u: goto label_2c25b4;
        default: break;
    }

    ctx->pc = 0x2c2570u;

    // 0x2c2570: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c2570u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
    // 0x2c2574: 0x3c07002f  lui         $a3, 0x2F
    ctx->pc = 0x2c2574u;
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)47 << 16));
    // 0x2c2578: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c2578u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c257c: 0x24e7deb0  addiu       $a3, $a3, -0x2150
    ctx->pc = 0x2c257cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4294958768));
    // 0x2c2580: 0x27a60010  addiu       $a2, $sp, 0x10
    ctx->pc = 0x2c2580u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c2584: 0x24050004  addiu       $a1, $zero, 0x4
    ctx->pc = 0x2c2584u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 4));
label_2c2588:
    // 0x2c2588: 0x84e30000  lh          $v1, 0x0($a3)
    ctx->pc = 0x2c2588u;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 0)));
    // 0x2c258c: 0x24a5ffff  addiu       $a1, $a1, -0x1
    ctx->pc = 0x2c258cu;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4294967295));
    // 0x2c2590: 0x84e20002  lh          $v0, 0x2($a3)
    ctx->pc = 0x2c2590u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 2)));
    // 0x2c2594: 0xa4c30000  sh          $v1, 0x0($a2)
    ctx->pc = 0x2c2594u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c2598: 0xa4c20002  sh          $v0, 0x2($a2)
    ctx->pc = 0x2c2598u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c259c: 0x24e70004  addiu       $a3, $a3, 0x4
    ctx->pc = 0x2c259cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4));
    // 0x2c25a0: 0x1ca0fff9  bgtz        $a1, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C25A0u;
    {
        const bool branch_taken_0x2c25a0 = (GPR_S64(ctx, 5) > 0);
        ctx->pc = 0x2C25A4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C25A0u;
        // 0x2c25a4: 0x24c60004  addiu       $a2, $a2, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c25a0) {
            ctx->pc = 0x2C2588u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c2588;
        }
    }
    ctx->pc = 0x2C25A8u;
    // 0x2c25a8: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c25a8u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c25ac: 0xc0b05cc  jal         func_2C1730
    ctx->pc = 0x2C25ACu;
    SET_GPR_U32(ctx, 31, 0x2C25B4u);
    ctx->pc = 0x2C25B0u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C25ACu;
    // 0x2c25b0: 0x24060003  addiu       $a2, $zero, 0x3 (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 3));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1730u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1730u, 0x2C25ACu, 0x2C25B4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C25B4u;
label_2c25b4:
    // 0x2c25b4: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c25b4u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c25b8: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c25b8u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c25bc: 0x3e00008  jr          $ra
    ctx->pc = 0x2C25BCu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C25C0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C25BCu;
        // 0x2c25c0: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C25BCu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C25C4u;
    // 0x2c25c4: 0x0  nop
    ctx->pc = 0x2c25c4u;
    // NOP
    // 0x2c25c8: 0x0  nop
    ctx->pc = 0x2c25c8u;
    // NOP
    // 0x2c25cc: 0x0  nop
    ctx->pc = 0x2c25ccu;
    // NOP
    ctx->pc = 0x2c25d0u;
}


// Function: sub_002C25D0
// Address: 0x2c25d0 - 0x2c2630
void sub_002C25D0_0x2c25d0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C25D0_0x2c25d0");
#endif

    switch (ctx->pc) {
        case 0x2c25e8u: goto label_2c25e8;
        case 0x2c2614u: goto label_2c2614;
        default: break;
    }

    ctx->pc = 0x2c25d0u;

    // 0x2c25d0: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c25d0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
    // 0x2c25d4: 0x3c07002f  lui         $a3, 0x2F
    ctx->pc = 0x2c25d4u;
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)47 << 16));
    // 0x2c25d8: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c25d8u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c25dc: 0x24e7dea0  addiu       $a3, $a3, -0x2160
    ctx->pc = 0x2c25dcu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4294958752));
    // 0x2c25e0: 0x27a60010  addiu       $a2, $sp, 0x10
    ctx->pc = 0x2c25e0u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c25e4: 0x24050004  addiu       $a1, $zero, 0x4
    ctx->pc = 0x2c25e4u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 4));
label_2c25e8:
    // 0x2c25e8: 0x84e30000  lh          $v1, 0x0($a3)
    ctx->pc = 0x2c25e8u;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 0)));
    // 0x2c25ec: 0x24a5ffff  addiu       $a1, $a1, -0x1
    ctx->pc = 0x2c25ecu;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4294967295));
    // 0x2c25f0: 0x84e20002  lh          $v0, 0x2($a3)
    ctx->pc = 0x2c25f0u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 2)));
    // 0x2c25f4: 0xa4c30000  sh          $v1, 0x0($a2)
    ctx->pc = 0x2c25f4u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c25f8: 0xa4c20002  sh          $v0, 0x2($a2)
    ctx->pc = 0x2c25f8u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c25fc: 0x24e70004  addiu       $a3, $a3, 0x4
    ctx->pc = 0x2c25fcu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4));
    // 0x2c2600: 0x1ca0fff9  bgtz        $a1, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C2600u;
    {
        const bool branch_taken_0x2c2600 = (GPR_S64(ctx, 5) > 0);
        ctx->pc = 0x2C2604u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2600u;
        // 0x2c2604: 0x24c60004  addiu       $a2, $a2, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2600) {
            ctx->pc = 0x2C25E8u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c25e8;
        }
    }
    ctx->pc = 0x2C2608u;
    // 0x2c2608: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c2608u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c260c: 0xc0b05cc  jal         func_2C1730
    ctx->pc = 0x2C260Cu;
    SET_GPR_U32(ctx, 31, 0x2C2614u);
    ctx->pc = 0x2C2610u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C260Cu;
    // 0x2c2610: 0x24060003  addiu       $a2, $zero, 0x3 (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 3));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1730u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1730u, 0x2C260Cu, 0x2C2614u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2614u;
label_2c2614:
    // 0x2c2614: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c2614u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c2618: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c2618u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c261c: 0x3e00008  jr          $ra
    ctx->pc = 0x2C261Cu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C2620u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C261Cu;
        // 0x2c2620: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C261Cu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C2624u;
    // 0x2c2624: 0x0  nop
    ctx->pc = 0x2c2624u;
    // NOP
    // 0x2c2628: 0x0  nop
    ctx->pc = 0x2c2628u;
    // NOP
    // 0x2c262c: 0x0  nop
    ctx->pc = 0x2c262cu;
    // NOP
    ctx->pc = 0x2c2630u;
}


// Function: sub_002C2630
// Address: 0x2c2630 - 0x2c2690
void sub_002C2630_0x2c2630(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C2630_0x2c2630");
#endif

    switch (ctx->pc) {
        case 0x2c2648u: goto label_2c2648;
        case 0x2c2674u: goto label_2c2674;
        default: break;
    }

    ctx->pc = 0x2c2630u;

    // 0x2c2630: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c2630u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
    // 0x2c2634: 0x3c07002f  lui         $a3, 0x2F
    ctx->pc = 0x2c2634u;
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)47 << 16));
    // 0x2c2638: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c2638u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c263c: 0x24e7de90  addiu       $a3, $a3, -0x2170
    ctx->pc = 0x2c263cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4294958736));
    // 0x2c2640: 0x27a60010  addiu       $a2, $sp, 0x10
    ctx->pc = 0x2c2640u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c2644: 0x24050004  addiu       $a1, $zero, 0x4
    ctx->pc = 0x2c2644u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 4));
label_2c2648:
    // 0x2c2648: 0x84e30000  lh          $v1, 0x0($a3)
    ctx->pc = 0x2c2648u;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 0)));
    // 0x2c264c: 0x24a5ffff  addiu       $a1, $a1, -0x1
    ctx->pc = 0x2c264cu;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4294967295));
    // 0x2c2650: 0x84e20002  lh          $v0, 0x2($a3)
    ctx->pc = 0x2c2650u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 2)));
    // 0x2c2654: 0xa4c30000  sh          $v1, 0x0($a2)
    ctx->pc = 0x2c2654u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c2658: 0xa4c20002  sh          $v0, 0x2($a2)
    ctx->pc = 0x2c2658u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c265c: 0x24e70004  addiu       $a3, $a3, 0x4
    ctx->pc = 0x2c265cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4));
    // 0x2c2660: 0x1ca0fff9  bgtz        $a1, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C2660u;
    {
        const bool branch_taken_0x2c2660 = (GPR_S64(ctx, 5) > 0);
        ctx->pc = 0x2C2664u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2660u;
        // 0x2c2664: 0x24c60004  addiu       $a2, $a2, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2660) {
            ctx->pc = 0x2C2648u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c2648;
        }
    }
    ctx->pc = 0x2C2668u;
    // 0x2c2668: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c2668u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c266c: 0xc0b05cc  jal         func_2C1730
    ctx->pc = 0x2C266Cu;
    SET_GPR_U32(ctx, 31, 0x2C2674u);
    ctx->pc = 0x2C2670u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C266Cu;
    // 0x2c2670: 0x24060003  addiu       $a2, $zero, 0x3 (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 3));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1730u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1730u, 0x2C266Cu, 0x2C2674u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2674u;
label_2c2674:
    // 0x2c2674: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c2674u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c2678: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c2678u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c267c: 0x3e00008  jr          $ra
    ctx->pc = 0x2C267Cu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C2680u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C267Cu;
        // 0x2c2680: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C267Cu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C2684u;
    // 0x2c2684: 0x0  nop
    ctx->pc = 0x2c2684u;
    // NOP
    // 0x2c2688: 0x0  nop
    ctx->pc = 0x2c2688u;
    // NOP
    // 0x2c268c: 0x0  nop
    ctx->pc = 0x2c268cu;
    // NOP
    ctx->pc = 0x2c2690u;
}


// Function: sub_002C2690
// Address: 0x2c2690 - 0x2c26f0
void sub_002C2690_0x2c2690(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C2690_0x2c2690");
#endif

    switch (ctx->pc) {
        case 0x2c26a8u: goto label_2c26a8;
        case 0x2c26d4u: goto label_2c26d4;
        default: break;
    }

    ctx->pc = 0x2c2690u;

    // 0x2c2690: 0x27bdffa0  addiu       $sp, $sp, -0x60
    ctx->pc = 0x2c2690u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967200));
    // 0x2c2694: 0x3c07002f  lui         $a3, 0x2F
    ctx->pc = 0x2c2694u;
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)47 << 16));
    // 0x2c2698: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c2698u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c269c: 0x24e7de40  addiu       $a3, $a3, -0x21C0
    ctx->pc = 0x2c269cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4294958656));
    // 0x2c26a0: 0x27a60010  addiu       $a2, $sp, 0x10
    ctx->pc = 0x2c26a0u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c26a4: 0x24050012  addiu       $a1, $zero, 0x12
    ctx->pc = 0x2c26a4u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 18));
label_2c26a8:
    // 0x2c26a8: 0x84e30000  lh          $v1, 0x0($a3)
    ctx->pc = 0x2c26a8u;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 0)));
    // 0x2c26ac: 0x24a5ffff  addiu       $a1, $a1, -0x1
    ctx->pc = 0x2c26acu;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4294967295));
    // 0x2c26b0: 0x84e20002  lh          $v0, 0x2($a3)
    ctx->pc = 0x2c26b0u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 2)));
    // 0x2c26b4: 0xa4c30000  sh          $v1, 0x0($a2)
    ctx->pc = 0x2c26b4u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c26b8: 0xa4c20002  sh          $v0, 0x2($a2)
    ctx->pc = 0x2c26b8u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c26bc: 0x24e70004  addiu       $a3, $a3, 0x4
    ctx->pc = 0x2c26bcu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4));
    // 0x2c26c0: 0x1ca0fff9  bgtz        $a1, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C26C0u;
    {
        const bool branch_taken_0x2c26c0 = (GPR_S64(ctx, 5) > 0);
        ctx->pc = 0x2C26C4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C26C0u;
        // 0x2c26c4: 0x24c60004  addiu       $a2, $a2, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c26c0) {
            ctx->pc = 0x2C26A8u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c26a8;
        }
    }
    ctx->pc = 0x2C26C8u;
    // 0x2c26c8: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c26c8u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c26cc: 0xc0b05cc  jal         func_2C1730
    ctx->pc = 0x2C26CCu;
    SET_GPR_U32(ctx, 31, 0x2C26D4u);
    ctx->pc = 0x2C26D0u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C26CCu;
    // 0x2c26d0: 0x24060011  addiu       $a2, $zero, 0x11 (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 17));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1730u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1730u, 0x2C26CCu, 0x2C26D4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C26D4u;
label_2c26d4:
    // 0x2c26d4: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c26d4u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c26d8: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c26d8u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c26dc: 0x3e00008  jr          $ra
    ctx->pc = 0x2C26DCu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C26E0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C26DCu;
        // 0x2c26e0: 0x27bd0060  addiu       $sp, $sp, 0x60 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 96));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C26DCu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C26E4u;
    // 0x2c26e4: 0x0  nop
    ctx->pc = 0x2c26e4u;
    // NOP
    // 0x2c26e8: 0x0  nop
    ctx->pc = 0x2c26e8u;
    // NOP
    // 0x2c26ec: 0x0  nop
    ctx->pc = 0x2c26ecu;
    // NOP
    ctx->pc = 0x2c26f0u;
}


// Function: sub_002C26F0
// Address: 0x2c26f0 - 0x2c2750
void sub_002C26F0_0x2c26f0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C26F0_0x2c26f0");
#endif

    switch (ctx->pc) {
        case 0x2c2708u: goto label_2c2708;
        case 0x2c2734u: goto label_2c2734;
        default: break;
    }

    ctx->pc = 0x2c26f0u;

    // 0x2c26f0: 0x27bdff90  addiu       $sp, $sp, -0x70
    ctx->pc = 0x2c26f0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967184));
    // 0x2c26f4: 0x3c07002f  lui         $a3, 0x2F
    ctx->pc = 0x2c26f4u;
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)47 << 16));
    // 0x2c26f8: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c26f8u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c26fc: 0x24e7dde0  addiu       $a3, $a3, -0x2220
    ctx->pc = 0x2c26fcu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4294958560));
    // 0x2c2700: 0x27a60010  addiu       $a2, $sp, 0x10
    ctx->pc = 0x2c2700u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c2704: 0x24050016  addiu       $a1, $zero, 0x16
    ctx->pc = 0x2c2704u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 22));
label_2c2708:
    // 0x2c2708: 0x84e30000  lh          $v1, 0x0($a3)
    ctx->pc = 0x2c2708u;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 0)));
    // 0x2c270c: 0x24a5ffff  addiu       $a1, $a1, -0x1
    ctx->pc = 0x2c270cu;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4294967295));
    // 0x2c2710: 0x84e20002  lh          $v0, 0x2($a3)
    ctx->pc = 0x2c2710u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 2)));
    // 0x2c2714: 0xa4c30000  sh          $v1, 0x0($a2)
    ctx->pc = 0x2c2714u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c2718: 0xa4c20002  sh          $v0, 0x2($a2)
    ctx->pc = 0x2c2718u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c271c: 0x24e70004  addiu       $a3, $a3, 0x4
    ctx->pc = 0x2c271cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4));
    // 0x2c2720: 0x1ca0fff9  bgtz        $a1, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C2720u;
    {
        const bool branch_taken_0x2c2720 = (GPR_S64(ctx, 5) > 0);
        ctx->pc = 0x2C2724u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2720u;
        // 0x2c2724: 0x24c60004  addiu       $a2, $a2, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2720) {
            ctx->pc = 0x2C2708u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c2708;
        }
    }
    ctx->pc = 0x2C2728u;
    // 0x2c2728: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c2728u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c272c: 0xc0b05cc  jal         func_2C1730
    ctx->pc = 0x2C272Cu;
    SET_GPR_U32(ctx, 31, 0x2C2734u);
    ctx->pc = 0x2C2730u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C272Cu;
    // 0x2c2730: 0x24060015  addiu       $a2, $zero, 0x15 (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 21));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1730u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1730u, 0x2C272Cu, 0x2C2734u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2734u;
label_2c2734:
    // 0x2c2734: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c2734u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c2738: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c2738u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c273c: 0x3e00008  jr          $ra
    ctx->pc = 0x2C273Cu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C2740u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C273Cu;
        // 0x2c2740: 0x27bd0070  addiu       $sp, $sp, 0x70 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 112));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C273Cu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C2744u;
    // 0x2c2744: 0x0  nop
    ctx->pc = 0x2c2744u;
    // NOP
    // 0x2c2748: 0x0  nop
    ctx->pc = 0x2c2748u;
    // NOP
    // 0x2c274c: 0x0  nop
    ctx->pc = 0x2c274cu;
    // NOP
    ctx->pc = 0x2c2750u;
}


// Function: sub_002C2750
// Address: 0x2c2750 - 0x2c27b0
void sub_002C2750_0x2c2750(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C2750_0x2c2750");
#endif

    switch (ctx->pc) {
        case 0x2c2768u: goto label_2c2768;
        case 0x2c2794u: goto label_2c2794;
        default: break;
    }

    ctx->pc = 0x2c2750u;

    // 0x2c2750: 0x27bdffb0  addiu       $sp, $sp, -0x50
    ctx->pc = 0x2c2750u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967216));
    // 0x2c2754: 0x3c07002f  lui         $a3, 0x2F
    ctx->pc = 0x2c2754u;
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)47 << 16));
    // 0x2c2758: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c2758u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c275c: 0x24e7dda0  addiu       $a3, $a3, -0x2260
    ctx->pc = 0x2c275cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4294958496));
    // 0x2c2760: 0x27a60010  addiu       $a2, $sp, 0x10
    ctx->pc = 0x2c2760u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c2764: 0x2405000f  addiu       $a1, $zero, 0xF
    ctx->pc = 0x2c2764u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 15));
label_2c2768:
    // 0x2c2768: 0x84e30000  lh          $v1, 0x0($a3)
    ctx->pc = 0x2c2768u;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 0)));
    // 0x2c276c: 0x24a5ffff  addiu       $a1, $a1, -0x1
    ctx->pc = 0x2c276cu;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4294967295));
    // 0x2c2770: 0x84e20002  lh          $v0, 0x2($a3)
    ctx->pc = 0x2c2770u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 2)));
    // 0x2c2774: 0xa4c30000  sh          $v1, 0x0($a2)
    ctx->pc = 0x2c2774u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c2778: 0xa4c20002  sh          $v0, 0x2($a2)
    ctx->pc = 0x2c2778u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c277c: 0x24e70004  addiu       $a3, $a3, 0x4
    ctx->pc = 0x2c277cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4));
    // 0x2c2780: 0x1ca0fff9  bgtz        $a1, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C2780u;
    {
        const bool branch_taken_0x2c2780 = (GPR_S64(ctx, 5) > 0);
        ctx->pc = 0x2C2784u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2780u;
        // 0x2c2784: 0x24c60004  addiu       $a2, $a2, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2780) {
            ctx->pc = 0x2C2768u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c2768;
        }
    }
    ctx->pc = 0x2C2788u;
    // 0x2c2788: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c2788u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c278c: 0xc0b05cc  jal         func_2C1730
    ctx->pc = 0x2C278Cu;
    SET_GPR_U32(ctx, 31, 0x2C2794u);
    ctx->pc = 0x2C2790u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C278Cu;
    // 0x2c2790: 0x2406000e  addiu       $a2, $zero, 0xE (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 14));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1730u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1730u, 0x2C278Cu, 0x2C2794u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2794u;
label_2c2794:
    // 0x2c2794: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c2794u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c2798: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c2798u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c279c: 0x3e00008  jr          $ra
    ctx->pc = 0x2C279Cu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C27A0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C279Cu;
        // 0x2c27a0: 0x27bd0050  addiu       $sp, $sp, 0x50 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 80));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C279Cu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C27A4u;
    // 0x2c27a4: 0x0  nop
    ctx->pc = 0x2c27a4u;
    // NOP
    // 0x2c27a8: 0x0  nop
    ctx->pc = 0x2c27a8u;
    // NOP
    // 0x2c27ac: 0x0  nop
    ctx->pc = 0x2c27acu;
    // NOP
    ctx->pc = 0x2c27b0u;
}


// Function: sub_002C27B0
// Address: 0x2c27b0 - 0x2c2810
void sub_002C27B0_0x2c27b0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C27B0_0x2c27b0");
#endif

    switch (ctx->pc) {
        case 0x2c27c8u: goto label_2c27c8;
        case 0x2c27f4u: goto label_2c27f4;
        default: break;
    }

    ctx->pc = 0x2c27b0u;

    // 0x2c27b0: 0x27bdff80  addiu       $sp, $sp, -0x80
    ctx->pc = 0x2c27b0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967168));
    // 0x2c27b4: 0x3c07002f  lui         $a3, 0x2F
    ctx->pc = 0x2c27b4u;
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)47 << 16));
    // 0x2c27b8: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c27b8u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c27bc: 0x24e7dd30  addiu       $a3, $a3, -0x22D0
    ctx->pc = 0x2c27bcu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4294958384));
    // 0x2c27c0: 0x27a60010  addiu       $a2, $sp, 0x10
    ctx->pc = 0x2c27c0u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c27c4: 0x2405001c  addiu       $a1, $zero, 0x1C
    ctx->pc = 0x2c27c4u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 28));
label_2c27c8:
    // 0x2c27c8: 0x84e30000  lh          $v1, 0x0($a3)
    ctx->pc = 0x2c27c8u;
    SET_GPR_S32(ctx, 3, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 0)));
    // 0x2c27cc: 0x24a5ffff  addiu       $a1, $a1, -0x1
    ctx->pc = 0x2c27ccu;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4294967295));
    // 0x2c27d0: 0x84e20002  lh          $v0, 0x2($a3)
    ctx->pc = 0x2c27d0u;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 7), 2)));
    // 0x2c27d4: 0xa4c30000  sh          $v1, 0x0($a2)
    ctx->pc = 0x2c27d4u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c27d8: 0xa4c20002  sh          $v0, 0x2($a2)
    ctx->pc = 0x2c27d8u;
    WRITE16(ADD32(GPR_U32(ctx, 6), 2), (uint16_t)GPR_U32(ctx, 2));
    // 0x2c27dc: 0x24e70004  addiu       $a3, $a3, 0x4
    ctx->pc = 0x2c27dcu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 4));
    // 0x2c27e0: 0x1ca0fff9  bgtz        $a1, . + 4 + (-0x7 << 2)
    ctx->pc = 0x2C27E0u;
    {
        const bool branch_taken_0x2c27e0 = (GPR_S64(ctx, 5) > 0);
        ctx->pc = 0x2C27E4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C27E0u;
        // 0x2c27e4: 0x24c60004  addiu       $a2, $a2, 0x4 (Delay Slot)
        SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c27e0) {
            ctx->pc = 0x2C27C8u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c27c8;
        }
    }
    ctx->pc = 0x2C27E8u;
    // 0x2c27e8: 0x27a50010  addiu       $a1, $sp, 0x10
    ctx->pc = 0x2c27e8u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
    // 0x2c27ec: 0xc0b05cc  jal         func_2C1730
    ctx->pc = 0x2C27ECu;
    SET_GPR_U32(ctx, 31, 0x2C27F4u);
    ctx->pc = 0x2C27F0u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C27ECu;
    // 0x2c27f0: 0x2406001b  addiu       $a2, $zero, 0x1B (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 27));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C1730u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C1730u, 0x2C27ECu, 0x2C27F4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C27F4u;
label_2c27f4:
    // 0x2c27f4: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c27f4u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c27f8: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c27f8u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c27fc: 0x3e00008  jr          $ra
    ctx->pc = 0x2C27FCu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C2800u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C27FCu;
        // 0x2c2800: 0x27bd0080  addiu       $sp, $sp, 0x80 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 128));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C27FCu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C2804u;
    // 0x2c2804: 0x0  nop
    ctx->pc = 0x2c2804u;
    // NOP
    // 0x2c2808: 0x0  nop
    ctx->pc = 0x2c2808u;
    // NOP
    // 0x2c280c: 0x0  nop
    ctx->pc = 0x2c280cu;
    // NOP
    ctx->pc = 0x2c2810u;
}


// Function: sub_002C2810
// Address: 0x2c2810 - 0x2c2a10
void sub_002C2810_0x2c2810(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C2810_0x2c2810");
#endif

    switch (ctx->pc) {
        case 0x2c2850u: goto label_2c2850;
        case 0x2c2864u: goto label_2c2864;
        case 0x2c28b4u: goto label_2c28b4;
        case 0x2c2900u: goto label_2c2900;
        case 0x2c2970u: goto label_2c2970;
        case 0x2c29d4u: goto label_2c29d4;
        case 0x2c29e8u: goto label_2c29e8;
        case 0x2c29f0u: goto label_2c29f0;
        case 0x2c29f8u: goto label_2c29f8;
        default: break;
    }

    ctx->pc = 0x2c2810u;

    // 0x2c2810: 0x27bdffd0  addiu       $sp, $sp, -0x30
    ctx->pc = 0x2c2810u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967248));
    // 0x2c2814: 0xffbf0020  sd          $ra, 0x20($sp)
    ctx->pc = 0x2c2814u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 32), GPR_U64(ctx, 31));
    // 0x2c2818: 0x7fb10010  sq          $s1, 0x10($sp)
    ctx->pc = 0x2c2818u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 16), GPR_VEC(ctx, 17));
    // 0x2c281c: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c281cu;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c2820: 0x80882d  daddu       $s1, $a0, $zero
    ctx->pc = 0x2c2820u;
    SET_GPR_U64(ctx, 17, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2824: 0x8c8300e0  lw          $v1, 0xE0($a0)
    ctx->pc = 0x2c2824u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 224)));
    // 0x2c2828: 0x8c620000  lw          $v0, 0x0($v1)
    ctx->pc = 0x2c2828u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 0)));
    // 0x2c282c: 0x2843c  dsll32      $s0, $v0, 16
    ctx->pc = 0x2c282cu;
    SET_GPR_U64(ctx, 16, GPR_U64(ctx, 2) << (32 + 16));
    // 0x2c2830: 0x24420001  addiu       $v0, $v0, 0x1
    ctx->pc = 0x2c2830u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c2834: 0x10843f  dsra32      $s0, $s0, 16
    ctx->pc = 0x2c2834u;
    SET_GPR_S64(ctx, 16, GPR_S64(ctx, 16) >> (32 + 16));
    // 0x2c2838: 0x16000005  bnez        $s0, . + 4 + (0x5 << 2)
    ctx->pc = 0x2C2838u;
    {
        const bool branch_taken_0x2c2838 = (GPR_U64(ctx, 16) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C283Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2838u;
        // 0x2c283c: 0xac620000  sw          $v0, 0x0($v1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 3), 0), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2838) {
            ctx->pc = 0x2C2850u;
            goto label_2c2850;
        }
    }
    ctx->pc = 0x2C2840u;
    // 0x2c2840: 0xae20002c  sw          $zero, 0x2C($s1)
    ctx->pc = 0x2c2840u;
    WRITE32(ADD32(GPR_U32(ctx, 17), 44), GPR_U32(ctx, 0));
    // 0x2c2844: 0x3c02c3f1  lui         $v0, 0xC3F1
    ctx->pc = 0x2c2844u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)50161 << 16));
    // 0x2c2848: 0x1000006b  b           . + 4 + (0x6B << 2)
    ctx->pc = 0x2C2848u;
    {
        const bool branch_taken_0x2c2848 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C284Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2848u;
        // 0x2c284c: 0xae220030  sw          $v0, 0x30($s1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 17), 48), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2848) {
            ctx->pc = 0x2C29F8u;
            goto label_2c29f8;
        }
    }
    ctx->pc = 0x2C2850u;
label_2c2850:
    // 0x2c2850: 0x2a010384  slti        $at, $s0, 0x384
    ctx->pc = 0x2c2850u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)900) ? 1 : 0);
    // 0x2c2854: 0x50200017  beql        $at, $zero, . + 4 + (0x17 << 2)
    ctx->pc = 0x2C2854u;
    {
        const bool branch_taken_0x2c2854 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2854) {
            ctx->pc = 0x2C2858u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2854u;
            // 0x2c2858: 0x2a0104b1  slti        $at, $s0, 0x4B1 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)1201) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C28B4u;
            goto label_2c28b4;
        }
    }
    ctx->pc = 0x2C285Cu;
    // 0x2c285c: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C285Cu;
    SET_GPR_U32(ctx, 31, 0x2C2864u);
    ctx->pc = 0x2C2860u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C285Cu;
    // 0x2c2860: 0x240500ff  addiu       $a1, $zero, 0xFF (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C285Cu, 0x2C2864u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2864u;
label_2c2864:
    // 0x2c2864: 0x44900000  mtc1        $s0, $f0
    ctx->pc = 0x2c2864u;
    { uint32_t bits = GPR_U32(ctx, 16); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2868: 0x3c02433c  lui         $v0, 0x433C
    ctx->pc = 0x2c2868u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17212 << 16));
    // 0x2c286c: 0x46800020  cvt.s.w     $f0, $f0
    ctx->pc = 0x2c286cu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[0] = FPU_CVT_S_W(tmp); }
    // 0x2c2870: 0x3c044461  lui         $a0, 0x4461
    ctx->pc = 0x2c2870u;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)17505 << 16));
    // 0x2c2874: 0x3c034346  lui         $v1, 0x4346
    ctx->pc = 0x2c2874u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17222 << 16));
    // 0x2c2878: 0x44820800  mtc1        $v0, $f1
    ctx->pc = 0x2c2878u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c287c: 0x0  nop
    ctx->pc = 0x2c287cu;
    // NOP
    // 0x2c2880: 0x46000842  mul.s       $f1, $f1, $f0
    ctx->pc = 0x2c2880u;
    ctx->f[1] = FPU_MUL_S(ctx->f[1], ctx->f[0]);
    // 0x2c2884: 0x3c02c3f1  lui         $v0, 0xC3F1
    ctx->pc = 0x2c2884u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)50161 << 16));
    // 0x2c2888: 0x44840000  mtc1        $a0, $f0
    ctx->pc = 0x2c2888u;
    { uint32_t bits = GPR_U32(ctx, 4); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c288c: 0x0  nop
    ctx->pc = 0x2c288cu;
    // NOP
    // 0x2c2890: 0x46000843  div.s       $f1, $f1, $f0
    ctx->pc = 0x2c2890u;
    { if (ctx->f[0] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[1], ctx->f[0]); }
    // 0x2c2894: 0x44830000  mtc1        $v1, $f0
    ctx->pc = 0x2c2894u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2898: 0x0  nop
    ctx->pc = 0x2c2898u;
    // NOP
    // 0x2c289c: 0x46010041  sub.s       $f1, $f0, $f1
    ctx->pc = 0x2c289cu;
    ctx->f[1] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c28a0: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c28a0u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c28a4: 0x0  nop
    ctx->pc = 0x2c28a4u;
    // NOP
    // 0x2c28a8: 0x46010001  sub.s       $f0, $f0, $f1
    ctx->pc = 0x2c28a8u;
    ctx->f[0] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c28ac: 0x10000052  b           . + 4 + (0x52 << 2)
    ctx->pc = 0x2C28ACu;
    {
        const bool branch_taken_0x2c28ac = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C28B0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C28ACu;
        // 0x2c28b0: 0xe6200030  swc1        $f0, 0x30($s1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 48), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c28ac) {
            ctx->pc = 0x2C29F8u;
            goto label_2c29f8;
        }
    }
    ctx->pc = 0x2C28B4u;
label_2c28b4:
    // 0x2c28b4: 0x50200012  beql        $at, $zero, . + 4 + (0x12 << 2)
    ctx->pc = 0x2C28B4u;
    {
        const bool branch_taken_0x2c28b4 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c28b4) {
            ctx->pc = 0x2C28B8u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C28B4u;
            // 0x2c28b8: 0x2a0111d1  slti        $at, $s0, 0x11D1 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)4561) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2900u;
            goto label_2c2900;
        }
    }
    ctx->pc = 0x2C28BCu;
    // 0x2c28bc: 0x2602fc7c  addiu       $v0, $s0, -0x384
    ctx->pc = 0x2c28bcu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 16), 4294966396));
    // 0x2c28c0: 0x3c0442a0  lui         $a0, 0x42A0
    ctx->pc = 0x2c28c0u;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)17056 << 16));
    // 0x2c28c4: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c28c4u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c28c8: 0x3c034396  lui         $v1, 0x4396
    ctx->pc = 0x2c28c8u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17302 << 16));
    // 0x2c28cc: 0x46800060  cvt.s.w     $f1, $f0
    ctx->pc = 0x2c28ccu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[1] = FPU_CVT_S_W(tmp); }
    // 0x2c28d0: 0x3c02c3f6  lui         $v0, 0xC3F6
    ctx->pc = 0x2c28d0u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)50166 << 16));
    // 0x2c28d4: 0x44840000  mtc1        $a0, $f0
    ctx->pc = 0x2c28d4u;
    { uint32_t bits = GPR_U32(ctx, 4); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c28d8: 0x0  nop
    ctx->pc = 0x2c28d8u;
    // NOP
    // 0x2c28dc: 0x46010042  mul.s       $f1, $f0, $f1
    ctx->pc = 0x2c28dcu;
    ctx->f[1] = FPU_MUL_S(ctx->f[0], ctx->f[1]);
    // 0x2c28e0: 0x44830000  mtc1        $v1, $f0
    ctx->pc = 0x2c28e0u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c28e4: 0x0  nop
    ctx->pc = 0x2c28e4u;
    // NOP
    // 0x2c28e8: 0x46000843  div.s       $f1, $f1, $f0
    ctx->pc = 0x2c28e8u;
    { if (ctx->f[0] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[1], ctx->f[0]); }
    // 0x2c28ec: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c28ecu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c28f0: 0x0  nop
    ctx->pc = 0x2c28f0u;
    // NOP
    // 0x2c28f4: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c28f4u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c28f8: 0x1000003f  b           . + 4 + (0x3F << 2)
    ctx->pc = 0x2C28F8u;
    {
        const bool branch_taken_0x2c28f8 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C28FCu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C28F8u;
        // 0x2c28fc: 0xe6200030  swc1        $f0, 0x30($s1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 48), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c28f8) {
            ctx->pc = 0x2C29F8u;
            goto label_2c29f8;
        }
    }
    ctx->pc = 0x2C2900u;
label_2c2900:
    // 0x2c2900: 0x5020001b  beql        $at, $zero, . + 4 + (0x1B << 2)
    ctx->pc = 0x2C2900u;
    {
        const bool branch_taken_0x2c2900 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2900) {
            ctx->pc = 0x2C2904u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2900u;
            // 0x2c2904: 0x2a011249  slti        $at, $s0, 0x1249 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)4681) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2970u;
            goto label_2c2970;
        }
    }
    ctx->pc = 0x2C2908u;
    // 0x2c2908: 0x2602fb50  addiu       $v0, $s0, -0x4B0
    ctx->pc = 0x2c2908u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 16), 4294966096));
    // 0x2c290c: 0x3c0443d0  lui         $a0, 0x43D0
    ctx->pc = 0x2c290cu;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)17360 << 16));
    // 0x2c2910: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2910u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2914: 0x3c034552  lui         $v1, 0x4552
    ctx->pc = 0x2c2914u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17746 << 16));
    // 0x2c2918: 0x46800060  cvt.s.w     $f1, $f0
    ctx->pc = 0x2c2918u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[1] = FPU_CVT_S_W(tmp); }
    // 0x2c291c: 0x3c02c3ce  lui         $v0, 0xC3CE
    ctx->pc = 0x2c291cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)50126 << 16));
    // 0x2c2920: 0x44840000  mtc1        $a0, $f0
    ctx->pc = 0x2c2920u;
    { uint32_t bits = GPR_U32(ctx, 4); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2924: 0x0  nop
    ctx->pc = 0x2c2924u;
    // NOP
    // 0x2c2928: 0x46010042  mul.s       $f1, $f0, $f1
    ctx->pc = 0x2c2928u;
    ctx->f[1] = FPU_MUL_S(ctx->f[0], ctx->f[1]);
    // 0x2c292c: 0x44830000  mtc1        $v1, $f0
    ctx->pc = 0x2c292cu;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2930: 0x0  nop
    ctx->pc = 0x2c2930u;
    // NOP
    // 0x2c2934: 0x46000843  div.s       $f1, $f1, $f0
    ctx->pc = 0x2c2934u;
    { if (ctx->f[0] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[1], ctx->f[0]); }
    // 0x2c2938: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2938u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c293c: 0x0  nop
    ctx->pc = 0x2c293cu;
    // NOP
    // 0x2c2940: 0x46010040  add.s       $f1, $f0, $f1
    ctx->pc = 0x2c2940u;
    ctx->f[1] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c2944: 0x44800000  mtc1        $zero, $f0
    ctx->pc = 0x2c2944u;
    { uint32_t bits = GPR_U32(ctx, 0); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2948: 0x0  nop
    ctx->pc = 0x2c2948u;
    // NOP
    // 0x2c294c: 0x46000836  c.le.s      $f1, $f0
    ctx->pc = 0x2c294cu;
    ctx->fcr31 = (FPU_C_OLE_S(ctx->f[1], ctx->f[0])) ? (ctx->fcr31 | 0x800000) : (ctx->fcr31 & ~0x800000);
    // 0x2c2950: 0x45010002  bc1t        . + 4 + (0x2 << 2)
    ctx->pc = 0x2C2950u;
    {
        const bool branch_taken_0x2c2950 = ((ctx->fcr31 & 0x800000));
        ctx->pc = 0x2C2954u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2950u;
        // 0x2c2954: 0xe6210030  swc1        $f1, 0x30($s1) (Delay Slot)
        { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 48), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2950) {
            ctx->pc = 0x2C295Cu;
            goto label_2c295c;
        }
    }
    ctx->pc = 0x2C2958u;
    // 0x2c2958: 0xe6200030  swc1        $f0, 0x30($s1)
    ctx->pc = 0x2c2958u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 48), bits); }
label_2c295c:
    // 0x2c295c: 0x240211d0  addiu       $v0, $zero, 0x11D0
    ctx->pc = 0x2c295cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 4560));
    // 0x2c2960: 0x56020026  bnel        $s0, $v0, . + 4 + (0x26 << 2)
    ctx->pc = 0x2C2960u;
    {
        const bool branch_taken_0x2c2960 = (GPR_U64(ctx, 16) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c2960) {
            ctx->pc = 0x2C2964u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2960u;
            // 0x2c2964: 0xdfbf0020  ld          $ra, 0x20($sp) (Delay Slot)
            SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 32)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C29FCu;
            goto label_2c29fc;
        }
    }
    ctx->pc = 0x2C2968u;
    // 0x2c2968: 0x10000023  b           . + 4 + (0x23 << 2)
    ctx->pc = 0x2C2968u;
    {
        const bool branch_taken_0x2c2968 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C296Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2968u;
        // 0x2c296c: 0xae200030  sw          $zero, 0x30($s1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 17), 48), GPR_U32(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2968) {
            ctx->pc = 0x2C29F8u;
            goto label_2c29f8;
        }
    }
    ctx->pc = 0x2C2970u;
label_2c2970:
    // 0x2c2970: 0x14200021  bnez        $at, . + 4 + (0x21 << 2)
    ctx->pc = 0x2C2970u;
    {
        const bool branch_taken_0x2c2970 = (GPR_U64(ctx, 1) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c2970) {
            ctx->pc = 0x2C29F8u;
            goto label_2c29f8;
        }
    }
    ctx->pc = 0x2C2978u;
    // 0x2c2978: 0x2a0112c1  slti        $at, $s0, 0x12C1
    ctx->pc = 0x2c2978u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)4801) ? 1 : 0);
    // 0x2c297c: 0x1020001c  beqz        $at, . + 4 + (0x1C << 2)
    ctx->pc = 0x2C297Cu;
    {
        const bool branch_taken_0x2c297c = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c297c) {
            ctx->pc = 0x2C29F0u;
            goto label_2c29f0;
        }
    }
    ctx->pc = 0x2C2984u;
    // 0x2c2984: 0x240312c0  addiu       $v1, $zero, 0x12C0
    ctx->pc = 0x2c2984u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 4800));
    // 0x2c2988: 0x3c028888  lui         $v0, 0x8888
    ctx->pc = 0x2c2988u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)34952 << 16));
    // 0x2c298c: 0x702023  subu        $a0, $v1, $s0
    ctx->pc = 0x2c298cu;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 16)));
    // 0x2c2990: 0x34428889  ori         $v0, $v0, 0x8889
    ctx->pc = 0x2c2990u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)34953);
    // 0x2c2994: 0x41a00  sll         $v1, $a0, 8
    ctx->pc = 0x2c2994u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 4), 8));
    // 0x2c2998: 0x642023  subu        $a0, $v1, $a0
    ctx->pc = 0x2c2998u;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c299c: 0x440018  mult        $zero, $v0, $a0
    ctx->pc = 0x2c299cu;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 4); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c29a0: 0x41fc2  srl         $v1, $a0, 31
    ctx->pc = 0x2c29a0u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 4), 31));
    // 0x2c29a4: 0x0  nop
    ctx->pc = 0x2c29a4u;
    // NOP
    // 0x2c29a8: 0x1010  mfhi        $v0
    ctx->pc = 0x2c29a8u;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c29ac: 0x441021  addu        $v0, $v0, $a0
    ctx->pc = 0x2c29acu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 4)));
    // 0x2c29b0: 0x21183  sra         $v0, $v0, 6
    ctx->pc = 0x2c29b0u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 6));
    // 0x2c29b4: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c29b4u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c29b8: 0x28620100  slti        $v0, $v1, 0x100
    ctx->pc = 0x2c29b8u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)256) ? 1 : 0);
    // 0x2c29bc: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C29BCu;
    {
        const bool branch_taken_0x2c29bc = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c29bc) {
            ctx->pc = 0x2C29C0u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C29BCu;
            // 0x2c29c0: 0x306500ff  andi        $a1, $v1, 0xFF (Delay Slot)
            SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C29CCu;
            goto label_2c29cc;
        }
    }
    ctx->pc = 0x2C29C4u;
    // 0x2c29c4: 0x240300ff  addiu       $v1, $zero, 0xFF
    ctx->pc = 0x2c29c4u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    // 0x2c29c8: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c29c8u;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
label_2c29cc:
    // 0x2c29cc: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C29CCu;
    SET_GPR_U32(ctx, 31, 0x2C29D4u);
    ctx->pc = 0x2C29D0u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C29CCu;
    // 0x2c29d0: 0x220202d  daddu       $a0, $s1, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 17) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C29CCu, 0x2C29D4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C29D4u;
label_2c29d4:
    // 0x2c29d4: 0x240212c0  addiu       $v0, $zero, 0x12C0
    ctx->pc = 0x2c29d4u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 4800));
    // 0x2c29d8: 0x16020007  bne         $s0, $v0, . + 4 + (0x7 << 2)
    ctx->pc = 0x2C29D8u;
    {
        const bool branch_taken_0x2c29d8 = (GPR_U64(ctx, 16) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c29d8) {
            ctx->pc = 0x2C29F8u;
            goto label_2c29f8;
        }
    }
    ctx->pc = 0x2C29E0u;
    // 0x2c29e0: 0xc073a00  jal         func_1CE800
    ctx->pc = 0x2C29E0u;
    SET_GPR_U32(ctx, 31, 0x2C29E8u);
    ctx->pc = 0x2C29E4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C29E0u;
    // 0x2c29e4: 0x220202d  daddu       $a0, $s1, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 17) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CE800u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE800u, 0x2C29E0u, 0x2C29E8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C29E8u;
label_2c29e8:
    // 0x2c29e8: 0x10000003  b           . + 4 + (0x3 << 2)
    ctx->pc = 0x2C29E8u;
    {
        const bool branch_taken_0x2c29e8 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c29e8) {
            ctx->pc = 0x2C29F8u;
            goto label_2c29f8;
        }
    }
    ctx->pc = 0x2C29F0u;
label_2c29f0:
    // 0x2c29f0: 0xc073a00  jal         func_1CE800
    ctx->pc = 0x2C29F0u;
    SET_GPR_U32(ctx, 31, 0x2C29F8u);
    ctx->pc = 0x1CE800u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE800u, 0x2C29F0u, 0x2C29F8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C29F8u;
label_2c29f8:
    // 0x2c29f8: 0xdfbf0020  ld          $ra, 0x20($sp)
    ctx->pc = 0x2c29f8u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 32)));
label_2c29fc:
    // 0x2c29fc: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c29fcu;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2a00: 0x7bb10010  lq          $s1, 0x10($sp)
    ctx->pc = 0x2c2a00u;
    SET_GPR_VEC(ctx, 17, READ128(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c2a04: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c2a04u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c2a08: 0x3e00008  jr          $ra
    ctx->pc = 0x2C2A08u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C2A0Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2A08u;
        // 0x2c2a0c: 0x27bd0030  addiu       $sp, $sp, 0x30 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 48));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C2A08u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C2A10u;
}


// Function: sub_002C2A10
// Address: 0x2c2a10 - 0x2c2de0
void sub_002C2A10_0x2c2a10(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C2A10_0x2c2a10");
#endif

    switch (ctx->pc) {
        case 0x2c2a54u: goto label_2c2a54;
        case 0x2c2aa4u: goto label_2c2aa4;
        case 0x2c2b20u: goto label_2c2b20;
        case 0x2c2b74u: goto label_2c2b74;
        case 0x2c2bf8u: goto label_2c2bf8;
        case 0x2c2c08u: goto label_2c2c08;
        case 0x2c2c54u: goto label_2c2c54;
        case 0x2c2cdcu: goto label_2c2cdc;
        case 0x2c2d4cu: goto label_2c2d4c;
        case 0x2c2d54u: goto label_2c2d54;
        case 0x2c2dacu: goto label_2c2dac;
        case 0x2c2db4u: goto label_2c2db4;
        case 0x2c2dbcu: goto label_2c2dbc;
        default: break;
    }

    ctx->pc = 0x2c2a10u;

    // 0x2c2a10: 0x27bdffc0  addiu       $sp, $sp, -0x40
    ctx->pc = 0x2c2a10u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967232));
    // 0x2c2a14: 0xffbf0030  sd          $ra, 0x30($sp)
    ctx->pc = 0x2c2a14u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 48), GPR_U64(ctx, 31));
    // 0x2c2a18: 0x7fb20020  sq          $s2, 0x20($sp)
    ctx->pc = 0x2c2a18u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 32), GPR_VEC(ctx, 18));
    // 0x2c2a1c: 0x7fb10010  sq          $s1, 0x10($sp)
    ctx->pc = 0x2c2a1cu;
    WRITE128(ADD32(GPR_U32(ctx, 29), 16), GPR_VEC(ctx, 17));
    // 0x2c2a20: 0x80902d  daddu       $s2, $a0, $zero
    ctx->pc = 0x2c2a20u;
    SET_GPR_U64(ctx, 18, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2a24: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c2a24u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c2a28: 0x8c8300e0  lw          $v1, 0xE0($a0)
    ctx->pc = 0x2c2a28u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 224)));
    // 0x2c2a2c: 0x8c620000  lw          $v0, 0x0($v1)
    ctx->pc = 0x2c2a2cu;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 0)));
    // 0x2c2a30: 0x28c3c  dsll32      $s1, $v0, 16
    ctx->pc = 0x2c2a30u;
    SET_GPR_U64(ctx, 17, GPR_U64(ctx, 2) << (32 + 16));
    // 0x2c2a34: 0x24420001  addiu       $v0, $v0, 0x1
    ctx->pc = 0x2c2a34u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c2a38: 0x118c3f  dsra32      $s1, $s1, 16
    ctx->pc = 0x2c2a38u;
    SET_GPR_S64(ctx, 17, GPR_S64(ctx, 17) >> (32 + 16));
    // 0x2c2a3c: 0x16200005  bnez        $s1, . + 4 + (0x5 << 2)
    ctx->pc = 0x2C2A3Cu;
    {
        const bool branch_taken_0x2c2a3c = (GPR_U64(ctx, 17) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C2A40u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2A3Cu;
        // 0x2c2a40: 0xac620000  sw          $v0, 0x0($v1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 3), 0), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2a3c) {
            ctx->pc = 0x2C2A54u;
            goto label_2c2a54;
        }
    }
    ctx->pc = 0x2C2A44u;
    // 0x2c2a44: 0xae40002c  sw          $zero, 0x2C($s2)
    ctx->pc = 0x2c2a44u;
    WRITE32(ADD32(GPR_U32(ctx, 18), 44), GPR_U32(ctx, 0));
    // 0x2c2a48: 0x3c02c3f1  lui         $v0, 0xC3F1
    ctx->pc = 0x2c2a48u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)50161 << 16));
    // 0x2c2a4c: 0x100000db  b           . + 4 + (0xDB << 2)
    ctx->pc = 0x2C2A4Cu;
    {
        const bool branch_taken_0x2c2a4c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C2A50u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2A4Cu;
        // 0x2c2a50: 0xae420030  sw          $v0, 0x30($s2) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 18), 48), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2a4c) {
            ctx->pc = 0x2C2DBCu;
            goto label_2c2dbc;
        }
    }
    ctx->pc = 0x2C2A54u;
label_2c2a54:
    // 0x2c2a54: 0x2a210384  slti        $at, $s1, 0x384
    ctx->pc = 0x2c2a54u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 17) < (int64_t)(int32_t)900) ? 1 : 0);
    // 0x2c2a58: 0x50200031  beql        $at, $zero, . + 4 + (0x31 << 2)
    ctx->pc = 0x2C2A58u;
    {
        const bool branch_taken_0x2c2a58 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2a58) {
            ctx->pc = 0x2C2A5Cu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2A58u;
            // 0x2c2a5c: 0x2a2104b1  slti        $at, $s1, 0x4B1 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 17) < (int64_t)(int32_t)1201) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2B20u;
            goto label_2c2b20;
        }
    }
    ctx->pc = 0x2C2A60u;
    // 0x2c2a60: 0x44911000  mtc1        $s1, $f2
    ctx->pc = 0x2c2a60u;
    { uint32_t bits = GPR_U32(ctx, 17); std::memcpy(&ctx->f[2], &bits, sizeof(bits)); }
    // 0x2c2a64: 0x3c023ecc  lui         $v0, 0x3ECC
    ctx->pc = 0x2c2a64u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)16076 << 16));
    // 0x2c2a68: 0x468010a0  cvt.s.w     $f2, $f2
    ctx->pc = 0x2c2a68u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[2], sizeof(tmp)); ctx->f[2] = FPU_CVT_S_W(tmp); }
    // 0x2c2a6c: 0x3445cccd  ori         $a1, $v0, 0xCCCD
    ctx->pc = 0x2c2a6cu;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)52429);
    // 0x2c2a70: 0x3c034461  lui         $v1, 0x4461
    ctx->pc = 0x2c2a70u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17505 << 16));
    // 0x2c2a74: 0x3c023fc0  lui         $v0, 0x3FC0
    ctx->pc = 0x2c2a74u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)16320 << 16));
    // 0x2c2a78: 0x44851800  mtc1        $a1, $f3
    ctx->pc = 0x2c2a78u;
    { uint32_t bits = GPR_U32(ctx, 5); std::memcpy(&ctx->f[3], &bits, sizeof(bits)); }
    // 0x2c2a7c: 0x0  nop
    ctx->pc = 0x2c2a7cu;
    // NOP
    // 0x2c2a80: 0x46021882  mul.s       $f2, $f3, $f2
    ctx->pc = 0x2c2a80u;
    ctx->f[2] = FPU_MUL_S(ctx->f[3], ctx->f[2]);
    // 0x2c2a84: 0x44830800  mtc1        $v1, $f1
    ctx->pc = 0x2c2a84u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c2a88: 0x0  nop
    ctx->pc = 0x2c2a88u;
    // NOP
    // 0x2c2a8c: 0x46011043  div.s       $f1, $f2, $f1
    ctx->pc = 0x2c2a8cu;
    { if (ctx->f[1] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[2], ctx->f[1]); }
    // 0x2c2a90: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2a90u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2a94: 0x0  nop
    ctx->pc = 0x2c2a94u;
    // NOP
    // 0x2c2a98: 0x46010301  sub.s       $f12, $f0, $f1
    ctx->pc = 0x2c2a98u;
    ctx->f[12] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c2a9c: 0xc07334c  jal         func_1CCD30
    ctx->pc = 0x2C2A9Cu;
    SET_GPR_U32(ctx, 31, 0x2C2AA4u);
    ctx->pc = 0x2C2AA0u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2A9Cu;
    // 0x2c2aa0: 0x46006346  mov.s       $f13, $f12 (Delay Slot)
    ctx->f[13] = FPU_MOV_S(ctx->f[12]);
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCD30u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCD30u, 0x2C2A9Cu, 0x2C2AA4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2AA4u;
label_2c2aa4:
    // 0x2c2aa4: 0x24020384  addiu       $v0, $zero, 0x384
    ctx->pc = 0x2c2aa4u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 900));
    // 0x2c2aa8: 0x3c054461  lui         $a1, 0x4461
    ctx->pc = 0x2c2aa8u;
    SET_GPR_S32(ctx, 5, (int32_t)((uint32_t)17505 << 16));
    // 0x2c2aac: 0x511023  subu        $v0, $v0, $s1
    ctx->pc = 0x2c2aacu;
    SET_GPR_S32(ctx, 2, (int32_t)SUB32(GPR_U32(ctx, 2), GPR_U32(ctx, 17)));
    // 0x2c2ab0: 0x3c064300  lui         $a2, 0x4300
    ctx->pc = 0x2c2ab0u;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)17152 << 16));
    // 0x2c2ab4: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2ab4u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2ab8: 0x3c04c200  lui         $a0, 0xC200
    ctx->pc = 0x2c2ab8u;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)49664 << 16));
    // 0x2c2abc: 0x46800060  cvt.s.w     $f1, $f0
    ctx->pc = 0x2c2abcu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[1] = FPU_CVT_S_W(tmp); }
    // 0x2c2ac0: 0x3c03433c  lui         $v1, 0x433C
    ctx->pc = 0x2c2ac0u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17212 << 16));
    // 0x2c2ac4: 0x3c02c42a  lui         $v0, 0xC42A
    ctx->pc = 0x2c2ac4u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)50218 << 16));
    // 0x2c2ac8: 0x44860000  mtc1        $a2, $f0
    ctx->pc = 0x2c2ac8u;
    { uint32_t bits = GPR_U32(ctx, 6); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2acc: 0x0  nop
    ctx->pc = 0x2c2accu;
    // NOP
    // 0x2c2ad0: 0x46010002  mul.s       $f0, $f0, $f1
    ctx->pc = 0x2c2ad0u;
    ctx->f[0] = FPU_MUL_S(ctx->f[0], ctx->f[1]);
    // 0x2c2ad4: 0x44851000  mtc1        $a1, $f2
    ctx->pc = 0x2c2ad4u;
    { uint32_t bits = GPR_U32(ctx, 5); std::memcpy(&ctx->f[2], &bits, sizeof(bits)); }
    // 0x2c2ad8: 0x0  nop
    ctx->pc = 0x2c2ad8u;
    // NOP
    // 0x2c2adc: 0x46020043  div.s       $f1, $f0, $f2
    ctx->pc = 0x2c2adcu;
    { if (ctx->f[2] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[0], ctx->f[2]); }
    // 0x2c2ae0: 0x44840000  mtc1        $a0, $f0
    ctx->pc = 0x2c2ae0u;
    { uint32_t bits = GPR_U32(ctx, 4); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2ae4: 0x0  nop
    ctx->pc = 0x2c2ae4u;
    // NOP
    // 0x2c2ae8: 0x46010001  sub.s       $f0, $f0, $f1
    ctx->pc = 0x2c2ae8u;
    ctx->f[0] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c2aec: 0xe640002c  swc1        $f0, 0x2C($s2)
    ctx->pc = 0x2c2aecu;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 18), 44), bits); }
    // 0x2c2af0: 0x44910000  mtc1        $s1, $f0
    ctx->pc = 0x2c2af0u;
    { uint32_t bits = GPR_U32(ctx, 17); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2af4: 0x0  nop
    ctx->pc = 0x2c2af4u;
    // NOP
    // 0x2c2af8: 0x46800020  cvt.s.w     $f0, $f0
    ctx->pc = 0x2c2af8u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[0] = FPU_CVT_S_W(tmp); }
    // 0x2c2afc: 0x44830800  mtc1        $v1, $f1
    ctx->pc = 0x2c2afcu;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c2b00: 0x0  nop
    ctx->pc = 0x2c2b00u;
    // NOP
    // 0x2c2b04: 0x46000802  mul.s       $f0, $f1, $f0
    ctx->pc = 0x2c2b04u;
    ctx->f[0] = FPU_MUL_S(ctx->f[1], ctx->f[0]);
    // 0x2c2b08: 0x46020043  div.s       $f1, $f0, $f2
    ctx->pc = 0x2c2b08u;
    { if (ctx->f[2] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[0], ctx->f[2]); }
    // 0x2c2b0c: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2b0cu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2b10: 0x0  nop
    ctx->pc = 0x2c2b10u;
    // NOP
    // 0x2c2b14: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c2b14u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c2b18: 0x100000a8  b           . + 4 + (0xA8 << 2)
    ctx->pc = 0x2C2B18u;
    {
        const bool branch_taken_0x2c2b18 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C2B1Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2B18u;
        // 0x2c2b1c: 0xe6400030  swc1        $f0, 0x30($s2) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 18), 48), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2b18) {
            ctx->pc = 0x2C2DBCu;
            goto label_2c2dbc;
        }
    }
    ctx->pc = 0x2C2B20u;
label_2c2b20:
    // 0x2c2b20: 0x50200039  beql        $at, $zero, . + 4 + (0x39 << 2)
    ctx->pc = 0x2C2B20u;
    {
        const bool branch_taken_0x2c2b20 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2b20) {
            ctx->pc = 0x2C2B24u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2B20u;
            // 0x2c2b24: 0x2a21102c  slti        $at, $s1, 0x102C (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 17) < (int64_t)(int32_t)4140) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2C08u;
            goto label_2c2c08;
        }
    }
    ctx->pc = 0x2C2B28u;
    // 0x2c2b28: 0x2630fc7c  addiu       $s0, $s1, -0x384
    ctx->pc = 0x2c2b28u;
    SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 17), 4294966396));
    // 0x2c2b2c: 0x3c023dcc  lui         $v0, 0x3DCC
    ctx->pc = 0x2c2b2cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)15820 << 16));
    // 0x2c2b30: 0x44901000  mtc1        $s0, $f2
    ctx->pc = 0x2c2b30u;
    { uint32_t bits = GPR_U32(ctx, 16); std::memcpy(&ctx->f[2], &bits, sizeof(bits)); }
    // 0x2c2b34: 0x3442cccd  ori         $v0, $v0, 0xCCCD
    ctx->pc = 0x2c2b34u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)52429);
    // 0x2c2b38: 0x468010a0  cvt.s.w     $f2, $f2
    ctx->pc = 0x2c2b38u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[2], sizeof(tmp)); ctx->f[2] = FPU_CVT_S_W(tmp); }
    // 0x2c2b3c: 0x3c034396  lui         $v1, 0x4396
    ctx->pc = 0x2c2b3cu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17302 << 16));
    // 0x2c2b40: 0x44821800  mtc1        $v0, $f3
    ctx->pc = 0x2c2b40u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[3], &bits, sizeof(bits)); }
    // 0x2c2b44: 0x0  nop
    ctx->pc = 0x2c2b44u;
    // NOP
    // 0x2c2b48: 0x46021882  mul.s       $f2, $f3, $f2
    ctx->pc = 0x2c2b48u;
    ctx->f[2] = FPU_MUL_S(ctx->f[3], ctx->f[2]);
    // 0x2c2b4c: 0x3c023f8c  lui         $v0, 0x3F8C
    ctx->pc = 0x2c2b4cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)16268 << 16));
    // 0x2c2b50: 0x3442cccd  ori         $v0, $v0, 0xCCCD
    ctx->pc = 0x2c2b50u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)52429);
    // 0x2c2b54: 0x44830800  mtc1        $v1, $f1
    ctx->pc = 0x2c2b54u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c2b58: 0x0  nop
    ctx->pc = 0x2c2b58u;
    // NOP
    // 0x2c2b5c: 0x46011043  div.s       $f1, $f2, $f1
    ctx->pc = 0x2c2b5cu;
    { if (ctx->f[1] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[2], ctx->f[1]); }
    // 0x2c2b60: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2b60u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2b64: 0x0  nop
    ctx->pc = 0x2c2b64u;
    // NOP
    // 0x2c2b68: 0x46010301  sub.s       $f12, $f0, $f1
    ctx->pc = 0x2c2b68u;
    ctx->f[12] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c2b6c: 0xc07334c  jal         func_1CCD30
    ctx->pc = 0x2C2B6Cu;
    SET_GPR_U32(ctx, 31, 0x2C2B74u);
    ctx->pc = 0x2C2B70u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2B6Cu;
    // 0x2c2b70: 0x46006346  mov.s       $f13, $f12 (Delay Slot)
    ctx->f[13] = FPU_MOV_S(ctx->f[12]);
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCD30u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCD30u, 0x2C2B6Cu, 0x2C2B74u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2B74u;
label_2c2b74:
    // 0x2c2b74: 0x240704b0  addiu       $a3, $zero, 0x4B0
    ctx->pc = 0x2c2b74u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 1200));
    // 0x2c2b78: 0x3c054200  lui         $a1, 0x4200
    ctx->pc = 0x2c2b78u;
    SET_GPR_S32(ctx, 5, (int32_t)((uint32_t)16896 << 16));
    // 0x2c2b7c: 0xf13023  subu        $a2, $a3, $s1
    ctx->pc = 0x2c2b7cu;
    SET_GPR_S32(ctx, 6, (int32_t)SUB32(GPR_U32(ctx, 7), GPR_U32(ctx, 17)));
    // 0x2c2b80: 0x3c044396  lui         $a0, 0x4396
    ctx->pc = 0x2c2b80u;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)17302 << 16));
    // 0x2c2b84: 0x44860800  mtc1        $a2, $f1
    ctx->pc = 0x2c2b84u;
    { uint32_t bits = GPR_U32(ctx, 6); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c2b88: 0x3c0342a0  lui         $v1, 0x42A0
    ctx->pc = 0x2c2b88u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17056 << 16));
    // 0x2c2b8c: 0x468008a0  cvt.s.w     $f2, $f1
    ctx->pc = 0x2c2b8cu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[1], sizeof(tmp)); ctx->f[2] = FPU_CVT_S_W(tmp); }
    // 0x2c2b90: 0x3c02c3f6  lui         $v0, 0xC3F6
    ctx->pc = 0x2c2b90u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)50166 << 16));
    // 0x2c2b94: 0x44850800  mtc1        $a1, $f1
    ctx->pc = 0x2c2b94u;
    { uint32_t bits = GPR_U32(ctx, 5); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c2b98: 0x0  nop
    ctx->pc = 0x2c2b98u;
    // NOP
    // 0x2c2b9c: 0x46020842  mul.s       $f1, $f1, $f2
    ctx->pc = 0x2c2b9cu;
    ctx->f[1] = FPU_MUL_S(ctx->f[1], ctx->f[2]);
    // 0x2c2ba0: 0x44841000  mtc1        $a0, $f2
    ctx->pc = 0x2c2ba0u;
    { uint32_t bits = GPR_U32(ctx, 4); std::memcpy(&ctx->f[2], &bits, sizeof(bits)); }
    // 0x2c2ba4: 0x0  nop
    ctx->pc = 0x2c2ba4u;
    // NOP
    // 0x2c2ba8: 0x46020843  div.s       $f1, $f1, $f2
    ctx->pc = 0x2c2ba8u;
    { if (ctx->f[2] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[1], ctx->f[2]); }
    // 0x2c2bac: 0x44900000  mtc1        $s0, $f0
    ctx->pc = 0x2c2bacu;
    { uint32_t bits = GPR_U32(ctx, 16); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2bb0: 0x0  nop
    ctx->pc = 0x2c2bb0u;
    // NOP
    // 0x2c2bb4: 0x46000847  neg.s       $f1, $f1
    ctx->pc = 0x2c2bb4u;
    ctx->f[1] = FPU_NEG_S(ctx->f[1]);
    // 0x2c2bb8: 0xe641002c  swc1        $f1, 0x2C($s2)
    ctx->pc = 0x2c2bb8u;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 18), 44), bits); }
    // 0x2c2bbc: 0x46800020  cvt.s.w     $f0, $f0
    ctx->pc = 0x2c2bbcu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[0] = FPU_CVT_S_W(tmp); }
    // 0x2c2bc0: 0x44830800  mtc1        $v1, $f1
    ctx->pc = 0x2c2bc0u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c2bc4: 0x0  nop
    ctx->pc = 0x2c2bc4u;
    // NOP
    // 0x2c2bc8: 0x46000802  mul.s       $f0, $f1, $f0
    ctx->pc = 0x2c2bc8u;
    ctx->f[0] = FPU_MUL_S(ctx->f[1], ctx->f[0]);
    // 0x2c2bcc: 0x46020043  div.s       $f1, $f0, $f2
    ctx->pc = 0x2c2bccu;
    { if (ctx->f[2] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[0], ctx->f[2]); }
    // 0x2c2bd0: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2bd0u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2bd4: 0x0  nop
    ctx->pc = 0x2c2bd4u;
    // NOP
    // 0x2c2bd8: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c2bd8u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c2bdc: 0x16270077  bne         $s1, $a3, . + 4 + (0x77 << 2)
    ctx->pc = 0x2C2BDCu;
    {
        const bool branch_taken_0x2c2bdc = (GPR_U64(ctx, 17) != GPR_U64(ctx, 7));
        ctx->pc = 0x2C2BE0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2BDCu;
        // 0x2c2be0: 0xe6400030  swc1        $f0, 0x30($s2) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 18), 48), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2bdc) {
            ctx->pc = 0x2C2DBCu;
            goto label_2c2dbc;
        }
    }
    ctx->pc = 0x2C2BE4u;
    // 0x2c2be4: 0x3c023f80  lui         $v0, 0x3F80
    ctx->pc = 0x2c2be4u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)16256 << 16));
    // 0x2c2be8: 0x240202d  daddu       $a0, $s2, $zero
    ctx->pc = 0x2c2be8u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2bec: 0x44826000  mtc1        $v0, $f12
    ctx->pc = 0x2c2becu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[12], &bits, sizeof(bits)); }
    // 0x2c2bf0: 0xc07334c  jal         func_1CCD30
    ctx->pc = 0x2C2BF0u;
    SET_GPR_U32(ctx, 31, 0x2C2BF8u);
    ctx->pc = 0x2C2BF4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2BF0u;
    // 0x2c2bf4: 0x46006346  mov.s       $f13, $f12 (Delay Slot)
    ctx->f[13] = FPU_MOV_S(ctx->f[12]);
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCD30u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCD30u, 0x2C2BF0u, 0x2C2BF8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2BF8u;
label_2c2bf8:
    // 0x2c2bf8: 0xae40002c  sw          $zero, 0x2C($s2)
    ctx->pc = 0x2c2bf8u;
    WRITE32(ADD32(GPR_U32(ctx, 18), 44), GPR_U32(ctx, 0));
    // 0x2c2bfc: 0x3c02c3ce  lui         $v0, 0xC3CE
    ctx->pc = 0x2c2bfcu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)50126 << 16));
    // 0x2c2c00: 0x1000006e  b           . + 4 + (0x6E << 2)
    ctx->pc = 0x2C2C00u;
    {
        const bool branch_taken_0x2c2c00 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C2C04u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2C00u;
        // 0x2c2c04: 0xae420030  sw          $v0, 0x30($s2) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 18), 48), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2c00) {
            ctx->pc = 0x2C2DBCu;
            goto label_2c2dbc;
        }
    }
    ctx->pc = 0x2C2C08u;
label_2c2c08:
    // 0x2c2c08: 0x50200012  beql        $at, $zero, . + 4 + (0x12 << 2)
    ctx->pc = 0x2C2C08u;
    {
        const bool branch_taken_0x2c2c08 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2c08) {
            ctx->pc = 0x2C2C0Cu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2C08u;
            // 0x2c2c0c: 0x2a211159  slti        $at, $s1, 0x1159 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 17) < (int64_t)(int32_t)4441) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2C54u;
            goto label_2c2c54;
        }
    }
    ctx->pc = 0x2C2C10u;
    // 0x2c2c10: 0x2622fb50  addiu       $v0, $s1, -0x4B0
    ctx->pc = 0x2c2c10u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 17), 4294966096));
    // 0x2c2c14: 0x3c0443d0  lui         $a0, 0x43D0
    ctx->pc = 0x2c2c14u;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)17360 << 16));
    // 0x2c2c18: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2c18u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2c1c: 0x3c034552  lui         $v1, 0x4552
    ctx->pc = 0x2c2c1cu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17746 << 16));
    // 0x2c2c20: 0x46800060  cvt.s.w     $f1, $f0
    ctx->pc = 0x2c2c20u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[1] = FPU_CVT_S_W(tmp); }
    // 0x2c2c24: 0x3c02c3ce  lui         $v0, 0xC3CE
    ctx->pc = 0x2c2c24u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)50126 << 16));
    // 0x2c2c28: 0x44840000  mtc1        $a0, $f0
    ctx->pc = 0x2c2c28u;
    { uint32_t bits = GPR_U32(ctx, 4); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2c2c: 0x0  nop
    ctx->pc = 0x2c2c2cu;
    // NOP
    // 0x2c2c30: 0x46010042  mul.s       $f1, $f0, $f1
    ctx->pc = 0x2c2c30u;
    ctx->f[1] = FPU_MUL_S(ctx->f[0], ctx->f[1]);
    // 0x2c2c34: 0x44830000  mtc1        $v1, $f0
    ctx->pc = 0x2c2c34u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2c38: 0x0  nop
    ctx->pc = 0x2c2c38u;
    // NOP
    // 0x2c2c3c: 0x46000843  div.s       $f1, $f1, $f0
    ctx->pc = 0x2c2c3cu;
    { if (ctx->f[0] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[1], ctx->f[0]); }
    // 0x2c2c40: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2c40u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2c44: 0x0  nop
    ctx->pc = 0x2c2c44u;
    // NOP
    // 0x2c2c48: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c2c48u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c2c4c: 0x1000005b  b           . + 4 + (0x5B << 2)
    ctx->pc = 0x2C2C4Cu;
    {
        const bool branch_taken_0x2c2c4c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C2C50u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2C4Cu;
        // 0x2c2c50: 0xe6400030  swc1        $f0, 0x30($s2) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 18), 48), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2c4c) {
            ctx->pc = 0x2C2DBCu;
            goto label_2c2dbc;
        }
    }
    ctx->pc = 0x2C2C54u;
label_2c2c54:
    // 0x2c2c54: 0x5020003f  beql        $at, $zero, . + 4 + (0x3F << 2)
    ctx->pc = 0x2C2C54u;
    {
        const bool branch_taken_0x2c2c54 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2c54) {
            ctx->pc = 0x2C2C58u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2C54u;
            // 0x2c2c58: 0x2a2111d1  slti        $at, $s1, 0x11D1 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 17) < (int64_t)(int32_t)4561) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2D54u;
            goto label_2c2d54;
        }
    }
    ctx->pc = 0x2C2C5Cu;
    // 0x2c2c5c: 0x2622fb50  addiu       $v0, $s1, -0x4B0
    ctx->pc = 0x2c2c5cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 17), 4294966096));
    // 0x2c2c60: 0x24031158  addiu       $v1, $zero, 0x1158
    ctx->pc = 0x2c2c60u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 4440));
    // 0x2c2c64: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2c64u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2c68: 0x712023  subu        $a0, $v1, $s1
    ctx->pc = 0x2c2c68u;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 17)));
    // 0x2c2c6c: 0x46800060  cvt.s.w     $f1, $f0
    ctx->pc = 0x2c2c6cu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[1] = FPU_CVT_S_W(tmp); }
    // 0x2c2c70: 0x3c0743d0  lui         $a3, 0x43D0
    ctx->pc = 0x2c2c70u;
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)17360 << 16));
    // 0x2c2c74: 0x3c021b4e  lui         $v0, 0x1B4E
    ctx->pc = 0x2c2c74u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)6990 << 16));
    // 0x2c2c78: 0x41a00  sll         $v1, $a0, 8
    ctx->pc = 0x2c2c78u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 4), 8));
    // 0x2c2c7c: 0x3c064552  lui         $a2, 0x4552
    ctx->pc = 0x2c2c7cu;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)17746 << 16));
    // 0x2c2c80: 0x344281b5  ori         $v0, $v0, 0x81B5
    ctx->pc = 0x2c2c80u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)33205);
    // 0x2c2c84: 0x641823  subu        $v1, $v1, $a0
    ctx->pc = 0x2c2c84u;
    SET_GPR_S32(ctx, 3, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c2c88: 0x3c05c3ce  lui         $a1, 0xC3CE
    ctx->pc = 0x2c2c88u;
    SET_GPR_S32(ctx, 5, (int32_t)((uint32_t)50126 << 16));
    // 0x2c2c8c: 0x430018  mult        $zero, $v0, $v1
    ctx->pc = 0x2c2c8cu;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 3); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c2c90: 0x44870000  mtc1        $a3, $f0
    ctx->pc = 0x2c2c90u;
    { uint32_t bits = GPR_U32(ctx, 7); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2c94: 0x0  nop
    ctx->pc = 0x2c2c94u;
    // NOP
    // 0x2c2c98: 0x46010042  mul.s       $f1, $f0, $f1
    ctx->pc = 0x2c2c98u;
    ctx->f[1] = FPU_MUL_S(ctx->f[0], ctx->f[1]);
    // 0x2c2c9c: 0x1010  mfhi        $v0
    ctx->pc = 0x2c2c9cu;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c2ca0: 0x31fc2  srl         $v1, $v1, 31
    ctx->pc = 0x2c2ca0u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 3), 31));
    // 0x2c2ca4: 0x21143  sra         $v0, $v0, 5
    ctx->pc = 0x2c2ca4u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 5));
    // 0x2c2ca8: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c2ca8u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c2cac: 0x44860000  mtc1        $a2, $f0
    ctx->pc = 0x2c2cacu;
    { uint32_t bits = GPR_U32(ctx, 6); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2cb0: 0x28620100  slti        $v0, $v1, 0x100
    ctx->pc = 0x2c2cb0u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)256) ? 1 : 0);
    // 0x2c2cb4: 0x46000843  div.s       $f1, $f1, $f0
    ctx->pc = 0x2c2cb4u;
    { if (ctx->f[0] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[1], ctx->f[0]); }
    // 0x2c2cb8: 0x44850000  mtc1        $a1, $f0
    ctx->pc = 0x2c2cb8u;
    { uint32_t bits = GPR_U32(ctx, 5); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2cbc: 0x0  nop
    ctx->pc = 0x2c2cbcu;
    // NOP
    // 0x2c2cc0: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c2cc0u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c2cc4: 0x14400002  bnez        $v0, . + 4 + (0x2 << 2)
    ctx->pc = 0x2C2CC4u;
    {
        const bool branch_taken_0x2c2cc4 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C2CC8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2CC4u;
        // 0x2c2cc8: 0xe6400030  swc1        $f0, 0x30($s2) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 18), 48), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2cc4) {
            ctx->pc = 0x2C2CD0u;
            goto label_2c2cd0;
        }
    }
    ctx->pc = 0x2C2CCCu;
    // 0x2c2ccc: 0x240300ff  addiu       $v1, $zero, 0xFF
    ctx->pc = 0x2c2cccu;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
label_2c2cd0:
    // 0x2c2cd0: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c2cd0u;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
    // 0x2c2cd4: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C2CD4u;
    SET_GPR_U32(ctx, 31, 0x2C2CDCu);
    ctx->pc = 0x2C2CD8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2CD4u;
    // 0x2c2cd8: 0x240202d  daddu       $a0, $s2, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C2CD4u, 0x2C2CDCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2CDCu;
label_2c2cdc:
    // 0x2c2cdc: 0x8f8487d8  lw          $a0, -0x7828($gp)
    ctx->pc = 0x2c2cdcu;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c2ce0: 0x50800015  beql        $a0, $zero, . + 4 + (0x15 << 2)
    ctx->pc = 0x2C2CE0u;
    {
        const bool branch_taken_0x2c2ce0 = (GPR_U64(ctx, 4) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2ce0) {
            ctx->pc = 0x2C2CE4u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2CE0u;
            // 0x2c2ce4: 0x24021158  addiu       $v0, $zero, 0x1158 (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 4440));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2D38u;
            goto label_2c2d38;
        }
    }
    ctx->pc = 0x2C2CE8u;
    // 0x2c2ce8: 0x2a2110a4  slti        $at, $s1, 0x10A4
    ctx->pc = 0x2c2ce8u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 17) < (int64_t)(int32_t)4260) ? 1 : 0);
    // 0x2c2cec: 0x10200011  beqz        $at, . + 4 + (0x11 << 2)
    ctx->pc = 0x2C2CECu;
    {
        const bool branch_taken_0x2c2cec = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2cec) {
            ctx->pc = 0x2C2D34u;
            goto label_2c2d34;
        }
    }
    ctx->pc = 0x2C2CF4u;
    // 0x2c2cf4: 0x2622efd4  addiu       $v0, $s1, -0x102C
    ctx->pc = 0x2c2cf4u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 17), 4294963156));
    // 0x2c2cf8: 0x3c0342e0  lui         $v1, 0x42E0
    ctx->pc = 0x2c2cf8u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17120 << 16));
    // 0x2c2cfc: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2cfcu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2d00: 0x0  nop
    ctx->pc = 0x2c2d00u;
    // NOP
    // 0x2c2d04: 0x46800060  cvt.s.w     $f1, $f0
    ctx->pc = 0x2c2d04u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[1] = FPU_CVT_S_W(tmp); }
    // 0x2c2d08: 0x3c0242f0  lui         $v0, 0x42F0
    ctx->pc = 0x2c2d08u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17136 << 16));
    // 0x2c2d0c: 0x44830000  mtc1        $v1, $f0
    ctx->pc = 0x2c2d0cu;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2d10: 0x0  nop
    ctx->pc = 0x2c2d10u;
    // NOP
    // 0x2c2d14: 0x46010042  mul.s       $f1, $f0, $f1
    ctx->pc = 0x2c2d14u;
    ctx->f[1] = FPU_MUL_S(ctx->f[0], ctx->f[1]);
    // 0x2c2d18: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2d18u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2d1c: 0x0  nop
    ctx->pc = 0x2c2d1cu;
    // NOP
    // 0x2c2d20: 0x46000803  div.s       $f0, $f1, $f0
    ctx->pc = 0x2c2d20u;
    { if (ctx->f[0] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[0] = FPU_DIV_S(ctx->f[1], ctx->f[0]); }
    // 0x2c2d24: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c2d24u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c2d28: 0x44020000  mfc1        $v0, $f0
    ctx->pc = 0x2c2d28u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 2, bits); }
    // 0x2c2d2c: 0x0  nop
    ctx->pc = 0x2c2d2cu;
    // NOP
    // 0x2c2d30: 0xac820070  sw          $v0, 0x70($a0)
    ctx->pc = 0x2c2d30u;
    WRITE32(ADD32(GPR_U32(ctx, 4), 112), GPR_U32(ctx, 2));
label_2c2d34:
    // 0x2c2d34: 0x24021158  addiu       $v0, $zero, 0x1158
    ctx->pc = 0x2c2d34u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 4440));
label_2c2d38:
    // 0x2c2d38: 0x56220021  bnel        $s1, $v0, . + 4 + (0x21 << 2)
    ctx->pc = 0x2C2D38u;
    {
        const bool branch_taken_0x2c2d38 = (GPR_U64(ctx, 17) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c2d38) {
            ctx->pc = 0x2C2D3Cu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2D38u;
            // 0x2c2d3c: 0xdfbf0030  ld          $ra, 0x30($sp) (Delay Slot)
            SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 48)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2DC0u;
            goto label_2c2dc0;
        }
    }
    ctx->pc = 0x2C2D40u;
    // 0x2c2d40: 0x240202d  daddu       $a0, $s2, $zero
    ctx->pc = 0x2c2d40u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2d44: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C2D44u;
    SET_GPR_U32(ctx, 31, 0x2C2D4Cu);
    ctx->pc = 0x2C2D48u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2D44u;
    // 0x2c2d48: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C2D44u, 0x2C2D4Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2D4Cu;
label_2c2d4c:
    // 0x2c2d4c: 0x1000001b  b           . + 4 + (0x1B << 2)
    ctx->pc = 0x2C2D4Cu;
    {
        const bool branch_taken_0x2c2d4c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2d4c) {
            ctx->pc = 0x2C2DBCu;
            goto label_2c2dbc;
        }
    }
    ctx->pc = 0x2C2D54u;
label_2c2d54:
    // 0x2c2d54: 0x10200017  beqz        $at, . + 4 + (0x17 << 2)
    ctx->pc = 0x2C2D54u;
    {
        const bool branch_taken_0x2c2d54 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2d54) {
            ctx->pc = 0x2C2DB4u;
            goto label_2c2db4;
        }
    }
    ctx->pc = 0x2C2D5Cu;
    // 0x2c2d5c: 0x2622fb50  addiu       $v0, $s1, -0x4B0
    ctx->pc = 0x2c2d5cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 17), 4294966096));
    // 0x2c2d60: 0x3c0643d0  lui         $a2, 0x43D0
    ctx->pc = 0x2c2d60u;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)17360 << 16));
    // 0x2c2d64: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2d64u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2d68: 0x3c054552  lui         $a1, 0x4552
    ctx->pc = 0x2c2d68u;
    SET_GPR_S32(ctx, 5, (int32_t)((uint32_t)17746 << 16));
    // 0x2c2d6c: 0x46800060  cvt.s.w     $f1, $f0
    ctx->pc = 0x2c2d6cu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[1] = FPU_CVT_S_W(tmp); }
    // 0x2c2d70: 0x3c03c3ce  lui         $v1, 0xC3CE
    ctx->pc = 0x2c2d70u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)50126 << 16));
    // 0x2c2d74: 0x240211d0  addiu       $v0, $zero, 0x11D0
    ctx->pc = 0x2c2d74u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 4560));
    // 0x2c2d78: 0x44860000  mtc1        $a2, $f0
    ctx->pc = 0x2c2d78u;
    { uint32_t bits = GPR_U32(ctx, 6); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2d7c: 0x0  nop
    ctx->pc = 0x2c2d7cu;
    // NOP
    // 0x2c2d80: 0x46010042  mul.s       $f1, $f0, $f1
    ctx->pc = 0x2c2d80u;
    ctx->f[1] = FPU_MUL_S(ctx->f[0], ctx->f[1]);
    // 0x2c2d84: 0x44850000  mtc1        $a1, $f0
    ctx->pc = 0x2c2d84u;
    { uint32_t bits = GPR_U32(ctx, 5); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2d88: 0x0  nop
    ctx->pc = 0x2c2d88u;
    // NOP
    // 0x2c2d8c: 0x46000843  div.s       $f1, $f1, $f0
    ctx->pc = 0x2c2d8cu;
    { if (ctx->f[0] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[1], ctx->f[0]); }
    // 0x2c2d90: 0x44830000  mtc1        $v1, $f0
    ctx->pc = 0x2c2d90u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2d94: 0x0  nop
    ctx->pc = 0x2c2d94u;
    // NOP
    // 0x2c2d98: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c2d98u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c2d9c: 0x16220007  bne         $s1, $v0, . + 4 + (0x7 << 2)
    ctx->pc = 0x2C2D9Cu;
    {
        const bool branch_taken_0x2c2d9c = (GPR_U64(ctx, 17) != GPR_U64(ctx, 2));
        ctx->pc = 0x2C2DA0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2D9Cu;
        // 0x2c2da0: 0xe6400030  swc1        $f0, 0x30($s2) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 18), 48), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2d9c) {
            ctx->pc = 0x2C2DBCu;
            goto label_2c2dbc;
        }
    }
    ctx->pc = 0x2C2DA4u;
    // 0x2c2da4: 0xc073a00  jal         func_1CE800
    ctx->pc = 0x2C2DA4u;
    SET_GPR_U32(ctx, 31, 0x2C2DACu);
    ctx->pc = 0x1CE800u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE800u, 0x2C2DA4u, 0x2C2DACu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2DACu;
label_2c2dac:
    // 0x2c2dac: 0x10000003  b           . + 4 + (0x3 << 2)
    ctx->pc = 0x2C2DACu;
    {
        const bool branch_taken_0x2c2dac = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2dac) {
            ctx->pc = 0x2C2DBCu;
            goto label_2c2dbc;
        }
    }
    ctx->pc = 0x2C2DB4u;
label_2c2db4:
    // 0x2c2db4: 0xc073a00  jal         func_1CE800
    ctx->pc = 0x2C2DB4u;
    SET_GPR_U32(ctx, 31, 0x2C2DBCu);
    ctx->pc = 0x1CE800u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE800u, 0x2C2DB4u, 0x2C2DBCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2DBCu;
label_2c2dbc:
    // 0x2c2dbc: 0xdfbf0030  ld          $ra, 0x30($sp)
    ctx->pc = 0x2c2dbcu;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 48)));
label_2c2dc0:
    // 0x2c2dc0: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c2dc0u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2dc4: 0x7bb20020  lq          $s2, 0x20($sp)
    ctx->pc = 0x2c2dc4u;
    SET_GPR_VEC(ctx, 18, READ128(ADD32(GPR_U32(ctx, 29), 32)));
    // 0x2c2dc8: 0x7bb10010  lq          $s1, 0x10($sp)
    ctx->pc = 0x2c2dc8u;
    SET_GPR_VEC(ctx, 17, READ128(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c2dcc: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c2dccu;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c2dd0: 0x3e00008  jr          $ra
    ctx->pc = 0x2C2DD0u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C2DD4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2DD0u;
        // 0x2c2dd4: 0x27bd0040  addiu       $sp, $sp, 0x40 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 64));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C2DD0u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C2DD8u;
    // 0x2c2dd8: 0x0  nop
    ctx->pc = 0x2c2dd8u;
    // NOP
    // 0x2c2ddc: 0x0  nop
    ctx->pc = 0x2c2ddcu;
    // NOP
    ctx->pc = 0x2c2de0u;
}


// Function: sub_002C2DE0
// Address: 0x2c2de0 - 0x2c2f90
void sub_002C2DE0_0x2c2de0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C2DE0_0x2c2de0");
#endif

    switch (ctx->pc) {
        case 0x2c2e44u: goto label_2c2e44;
        case 0x2c2e4cu: goto label_2c2e4c;
        case 0x2c2e98u: goto label_2c2e98;
        case 0x2c2eacu: goto label_2c2eac;
        case 0x2c2eb4u: goto label_2c2eb4;
        case 0x2c2ebcu: goto label_2c2ebc;
        case 0x2c2f14u: goto label_2c2f14;
        default: break;
    }

    ctx->pc = 0x2c2de0u;

    // 0x2c2de0: 0x27bdffd0  addiu       $sp, $sp, -0x30
    ctx->pc = 0x2c2de0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967248));
    // 0x2c2de4: 0xffbf0020  sd          $ra, 0x20($sp)
    ctx->pc = 0x2c2de4u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 32), GPR_U64(ctx, 31));
    // 0x2c2de8: 0x7fb10010  sq          $s1, 0x10($sp)
    ctx->pc = 0x2c2de8u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 16), GPR_VEC(ctx, 17));
    // 0x2c2dec: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c2decu;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c2df0: 0x80882d  daddu       $s1, $a0, $zero
    ctx->pc = 0x2c2df0u;
    SET_GPR_U64(ctx, 17, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2df4: 0x8c8300e0  lw          $v1, 0xE0($a0)
    ctx->pc = 0x2c2df4u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 224)));
    // 0x2c2df8: 0x8c620000  lw          $v0, 0x0($v1)
    ctx->pc = 0x2c2df8u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 0)));
    // 0x2c2dfc: 0x2843c  dsll32      $s0, $v0, 16
    ctx->pc = 0x2c2dfcu;
    SET_GPR_U64(ctx, 16, GPR_U64(ctx, 2) << (32 + 16));
    // 0x2c2e00: 0x24420001  addiu       $v0, $v0, 0x1
    ctx->pc = 0x2c2e00u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c2e04: 0x10843f  dsra32      $s0, $s0, 16
    ctx->pc = 0x2c2e04u;
    SET_GPR_S64(ctx, 16, GPR_S64(ctx, 16) >> (32 + 16));
    // 0x2c2e08: 0x16000010  bnez        $s0, . + 4 + (0x10 << 2)
    ctx->pc = 0x2C2E08u;
    {
        const bool branch_taken_0x2c2e08 = (GPR_U64(ctx, 16) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C2E0Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2E08u;
        // 0x2c2e0c: 0xac620000  sw          $v0, 0x0($v1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 3), 0), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2e08) {
            ctx->pc = 0x2C2E4Cu;
            goto label_2c2e4c;
        }
    }
    ctx->pc = 0x2C2E10u;
    // 0x2c2e10: 0xc622002c  lwc1        $f2, 0x2C($s1)
    ctx->pc = 0x2c2e10u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 17), 44)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[2] = f; }
    // 0x2c2e14: 0x3c024320  lui         $v0, 0x4320
    ctx->pc = 0x2c2e14u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17184 << 16));
    // 0x2c2e18: 0x44820800  mtc1        $v0, $f1
    ctx->pc = 0x2c2e18u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c2e1c: 0x240500ff  addiu       $a1, $zero, 0xFF
    ctx->pc = 0x2c2e1cu;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    // 0x2c2e20: 0x3c024280  lui         $v0, 0x4280
    ctx->pc = 0x2c2e20u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17024 << 16));
    // 0x2c2e24: 0x46011041  sub.s       $f1, $f2, $f1
    ctx->pc = 0x2c2e24u;
    ctx->f[1] = FPU_SUB_S(ctx->f[2], ctx->f[1]);
    // 0x2c2e28: 0xe621002c  swc1        $f1, 0x2C($s1)
    ctx->pc = 0x2c2e28u;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 44), bits); }
    // 0x2c2e2c: 0xc6210030  lwc1        $f1, 0x30($s1)
    ctx->pc = 0x2c2e2cu;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 17), 48)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c2e30: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2e30u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2e34: 0x0  nop
    ctx->pc = 0x2c2e34u;
    // NOP
    // 0x2c2e38: 0x46000801  sub.s       $f0, $f1, $f0
    ctx->pc = 0x2c2e38u;
    ctx->f[0] = FPU_SUB_S(ctx->f[1], ctx->f[0]);
    // 0x2c2e3c: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C2E3Cu;
    SET_GPR_U32(ctx, 31, 0x2C2E44u);
    ctx->pc = 0x2C2E40u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2E3Cu;
    // 0x2c2e40: 0xe6200030  swc1        $f0, 0x30($s1) (Delay Slot)
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 48), bits); }
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C2E3Cu, 0x2C2E44u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2E44u;
label_2c2e44:
    // 0x2c2e44: 0x1000001d  b           . + 4 + (0x1D << 2)
    ctx->pc = 0x2C2E44u;
    {
        const bool branch_taken_0x2c2e44 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2e44) {
            ctx->pc = 0x2C2EBCu;
            goto label_2c2ebc;
        }
    }
    ctx->pc = 0x2C2E4Cu;
label_2c2e4c:
    // 0x2c2e4c: 0x2a010385  slti        $at, $s0, 0x385
    ctx->pc = 0x2c2e4cu;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)901) ? 1 : 0);
    // 0x2c2e50: 0x1420001a  bnez        $at, . + 4 + (0x1A << 2)
    ctx->pc = 0x2C2E50u;
    {
        const bool branch_taken_0x2c2e50 = (GPR_U64(ctx, 1) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c2e50) {
            ctx->pc = 0x2C2EBCu;
            goto label_2c2ebc;
        }
    }
    ctx->pc = 0x2C2E58u;
    // 0x2c2e58: 0x2a0104b1  slti        $at, $s0, 0x4B1
    ctx->pc = 0x2c2e58u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)1201) ? 1 : 0);
    // 0x2c2e5c: 0x10200015  beqz        $at, . + 4 + (0x15 << 2)
    ctx->pc = 0x2C2E5Cu;
    {
        const bool branch_taken_0x2c2e5c = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2e5c) {
            ctx->pc = 0x2C2EB4u;
            goto label_2c2eb4;
        }
    }
    ctx->pc = 0x2C2E64u;
    // 0x2c2e64: 0x240304b0  addiu       $v1, $zero, 0x4B0
    ctx->pc = 0x2c2e64u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 1200));
    // 0x2c2e68: 0x3c021b4e  lui         $v0, 0x1B4E
    ctx->pc = 0x2c2e68u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)6990 << 16));
    // 0x2c2e6c: 0x702823  subu        $a1, $v1, $s0
    ctx->pc = 0x2c2e6cu;
    SET_GPR_S32(ctx, 5, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 16)));
    // 0x2c2e70: 0x344281b5  ori         $v0, $v0, 0x81B5
    ctx->pc = 0x2c2e70u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)33205);
    // 0x2c2e74: 0x51a00  sll         $v1, $a1, 8
    ctx->pc = 0x2c2e74u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 5), 8));
    // 0x2c2e78: 0x651823  subu        $v1, $v1, $a1
    ctx->pc = 0x2c2e78u;
    SET_GPR_S32(ctx, 3, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 5)));
    // 0x2c2e7c: 0x430018  mult        $zero, $v0, $v1
    ctx->pc = 0x2c2e7cu;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 3); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c2e80: 0x1010  mfhi        $v0
    ctx->pc = 0x2c2e80u;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c2e84: 0x31fc2  srl         $v1, $v1, 31
    ctx->pc = 0x2c2e84u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 3), 31));
    // 0x2c2e88: 0x21143  sra         $v0, $v0, 5
    ctx->pc = 0x2c2e88u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 5));
    // 0x2c2e8c: 0x431021  addu        $v0, $v0, $v1
    ctx->pc = 0x2c2e8cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c2e90: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C2E90u;
    SET_GPR_U32(ctx, 31, 0x2C2E98u);
    ctx->pc = 0x2C2E94u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2E90u;
    // 0x2c2e94: 0x304500ff  andi        $a1, $v0, 0xFF (Delay Slot)
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)255);
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C2E90u, 0x2C2E98u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2E98u;
label_2c2e98:
    // 0x2c2e98: 0x240204b0  addiu       $v0, $zero, 0x4B0
    ctx->pc = 0x2c2e98u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 1200));
    // 0x2c2e9c: 0x16020007  bne         $s0, $v0, . + 4 + (0x7 << 2)
    ctx->pc = 0x2C2E9Cu;
    {
        const bool branch_taken_0x2c2e9c = (GPR_U64(ctx, 16) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c2e9c) {
            ctx->pc = 0x2C2EBCu;
            goto label_2c2ebc;
        }
    }
    ctx->pc = 0x2C2EA4u;
    // 0x2c2ea4: 0xc073a00  jal         func_1CE800
    ctx->pc = 0x2C2EA4u;
    SET_GPR_U32(ctx, 31, 0x2C2EACu);
    ctx->pc = 0x2C2EA8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2EA4u;
    // 0x2c2ea8: 0x220202d  daddu       $a0, $s1, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 17) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CE800u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE800u, 0x2C2EA4u, 0x2C2EACu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2EACu;
label_2c2eac:
    // 0x2c2eac: 0x10000003  b           . + 4 + (0x3 << 2)
    ctx->pc = 0x2C2EACu;
    {
        const bool branch_taken_0x2c2eac = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2eac) {
            ctx->pc = 0x2C2EBCu;
            goto label_2c2ebc;
        }
    }
    ctx->pc = 0x2C2EB4u;
label_2c2eb4:
    // 0x2c2eb4: 0xc073a00  jal         func_1CE800
    ctx->pc = 0x2C2EB4u;
    SET_GPR_U32(ctx, 31, 0x2C2EBCu);
    ctx->pc = 0x1CE800u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE800u, 0x2C2EB4u, 0x2C2EBCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2EBCu;
label_2c2ebc:
    // 0x2c2ebc: 0x5a00002e  blezl       $s0, . + 4 + (0x2E << 2)
    ctx->pc = 0x2C2EBCu;
    {
        const bool branch_taken_0x2c2ebc = (GPR_S64(ctx, 16) <= 0);
        if (branch_taken_0x2c2ebc) {
            ctx->pc = 0x2C2EC0u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2EBCu;
            // 0x2c2ec0: 0xdfbf0020  ld          $ra, 0x20($sp) (Delay Slot)
            SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 32)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C2F78u;
            goto label_2c2f78;
        }
    }
    ctx->pc = 0x2C2EC4u;
    // 0x2c2ec4: 0x2a0104b0  slti        $at, $s0, 0x4B0
    ctx->pc = 0x2c2ec4u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)1200) ? 1 : 0);
    // 0x2c2ec8: 0x1020002a  beqz        $at, . + 4 + (0x2A << 2)
    ctx->pc = 0x2C2EC8u;
    {
        const bool branch_taken_0x2c2ec8 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2ec8) {
            ctx->pc = 0x2C2F74u;
            goto label_2c2f74;
        }
    }
    ctx->pc = 0x2C2ED0u;
    // 0x2c2ed0: 0x44901000  mtc1        $s0, $f2
    ctx->pc = 0x2c2ed0u;
    { uint32_t bits = GPR_U32(ctx, 16); std::memcpy(&ctx->f[2], &bits, sizeof(bits)); }
    // 0x2c2ed4: 0x3c023f00  lui         $v0, 0x3F00
    ctx->pc = 0x2c2ed4u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)16128 << 16));
    // 0x2c2ed8: 0x468010a0  cvt.s.w     $f2, $f2
    ctx->pc = 0x2c2ed8u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[2], sizeof(tmp)); ctx->f[2] = FPU_CVT_S_W(tmp); }
    // 0x2c2edc: 0x3c034496  lui         $v1, 0x4496
    ctx->pc = 0x2c2edcu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17558 << 16));
    // 0x2c2ee0: 0x220202d  daddu       $a0, $s1, $zero
    ctx->pc = 0x2c2ee0u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 17) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2ee4: 0x44821800  mtc1        $v0, $f3
    ctx->pc = 0x2c2ee4u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[3], &bits, sizeof(bits)); }
    // 0x2c2ee8: 0x0  nop
    ctx->pc = 0x2c2ee8u;
    // NOP
    // 0x2c2eec: 0x46021882  mul.s       $f2, $f3, $f2
    ctx->pc = 0x2c2eecu;
    ctx->f[2] = FPU_MUL_S(ctx->f[3], ctx->f[2]);
    // 0x2c2ef0: 0x3c023fc0  lui         $v0, 0x3FC0
    ctx->pc = 0x2c2ef0u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)16320 << 16));
    // 0x2c2ef4: 0x44830800  mtc1        $v1, $f1
    ctx->pc = 0x2c2ef4u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c2ef8: 0x0  nop
    ctx->pc = 0x2c2ef8u;
    // NOP
    // 0x2c2efc: 0x46011043  div.s       $f1, $f2, $f1
    ctx->pc = 0x2c2efcu;
    { if (ctx->f[1] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[2], ctx->f[1]); }
    // 0x2c2f00: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2f00u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2f04: 0x0  nop
    ctx->pc = 0x2c2f04u;
    // NOP
    // 0x2c2f08: 0x46010301  sub.s       $f12, $f0, $f1
    ctx->pc = 0x2c2f08u;
    ctx->f[12] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c2f0c: 0xc07334c  jal         func_1CCD30
    ctx->pc = 0x2C2F0Cu;
    SET_GPR_U32(ctx, 31, 0x2C2F14u);
    ctx->pc = 0x2C2F10u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C2F0Cu;
    // 0x2c2f10: 0x46006346  mov.s       $f13, $f12 (Delay Slot)
    ctx->f[13] = FPU_MOV_S(ctx->f[12]);
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCD30u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCD30u, 0x2C2F0Cu, 0x2C2F14u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C2F14u;
label_2c2f14:
    // 0x2c2f14: 0x240304b0  addiu       $v1, $zero, 0x4B0
    ctx->pc = 0x2c2f14u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 1200));
    // 0x2c2f18: 0x3c024320  lui         $v0, 0x4320
    ctx->pc = 0x2c2f18u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17184 << 16));
    // 0x2c2f1c: 0x702823  subu        $a1, $v1, $s0
    ctx->pc = 0x2c2f1cu;
    SET_GPR_S32(ctx, 5, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 16)));
    // 0x2c2f20: 0x3c044496  lui         $a0, 0x4496
    ctx->pc = 0x2c2f20u;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)17558 << 16));
    // 0x2c2f24: 0x44850000  mtc1        $a1, $f0
    ctx->pc = 0x2c2f24u;
    { uint32_t bits = GPR_U32(ctx, 5); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2f28: 0x3c034280  lui         $v1, 0x4280
    ctx->pc = 0x2c2f28u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17024 << 16));
    // 0x2c2f2c: 0x468000a0  cvt.s.w     $f2, $f0
    ctx->pc = 0x2c2f2cu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[2] = FPU_CVT_S_W(tmp); }
    // 0x2c2f30: 0x44820800  mtc1        $v0, $f1
    ctx->pc = 0x2c2f30u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c2f34: 0x0  nop
    ctx->pc = 0x2c2f34u;
    // NOP
    // 0x2c2f38: 0x46020802  mul.s       $f0, $f1, $f2
    ctx->pc = 0x2c2f38u;
    ctx->f[0] = FPU_MUL_S(ctx->f[1], ctx->f[2]);
    // 0x2c2f3c: 0x3c0242e0  lui         $v0, 0x42E0
    ctx->pc = 0x2c2f3cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17120 << 16));
    // 0x2c2f40: 0x44840800  mtc1        $a0, $f1
    ctx->pc = 0x2c2f40u;
    { uint32_t bits = GPR_U32(ctx, 4); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c2f44: 0x0  nop
    ctx->pc = 0x2c2f44u;
    // NOP
    // 0x2c2f48: 0x46010003  div.s       $f0, $f0, $f1
    ctx->pc = 0x2c2f48u;
    { if (ctx->f[1] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[0] = FPU_DIV_S(ctx->f[0], ctx->f[1]); }
    // 0x2c2f4c: 0x46000007  neg.s       $f0, $f0
    ctx->pc = 0x2c2f4cu;
    ctx->f[0] = FPU_NEG_S(ctx->f[0]);
    // 0x2c2f50: 0xe620002c  swc1        $f0, 0x2C($s1)
    ctx->pc = 0x2c2f50u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 44), bits); }
    // 0x2c2f54: 0x44830000  mtc1        $v1, $f0
    ctx->pc = 0x2c2f54u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2f58: 0x0  nop
    ctx->pc = 0x2c2f58u;
    // NOP
    // 0x2c2f5c: 0x46020002  mul.s       $f0, $f0, $f2
    ctx->pc = 0x2c2f5cu;
    ctx->f[0] = FPU_MUL_S(ctx->f[0], ctx->f[2]);
    // 0x2c2f60: 0x46010043  div.s       $f1, $f0, $f1
    ctx->pc = 0x2c2f60u;
    { if (ctx->f[1] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[0], ctx->f[1]); }
    // 0x2c2f64: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2f64u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2f68: 0x0  nop
    ctx->pc = 0x2c2f68u;
    // NOP
    // 0x2c2f6c: 0x46010001  sub.s       $f0, $f0, $f1
    ctx->pc = 0x2c2f6cu;
    ctx->f[0] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c2f70: 0xe6200030  swc1        $f0, 0x30($s1)
    ctx->pc = 0x2c2f70u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 48), bits); }
label_2c2f74:
    // 0x2c2f74: 0xdfbf0020  ld          $ra, 0x20($sp)
    ctx->pc = 0x2c2f74u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 32)));
label_2c2f78:
    // 0x2c2f78: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c2f78u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2f7c: 0x7bb10010  lq          $s1, 0x10($sp)
    ctx->pc = 0x2c2f7cu;
    SET_GPR_VEC(ctx, 17, READ128(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c2f80: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c2f80u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c2f84: 0x3e00008  jr          $ra
    ctx->pc = 0x2C2F84u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C2F88u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2F84u;
        // 0x2c2f88: 0x27bd0030  addiu       $sp, $sp, 0x30 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 48));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C2F84u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C2F8Cu;
    // 0x2c2f8c: 0x0  nop
    ctx->pc = 0x2c2f8cu;
    // NOP
    ctx->pc = 0x2c2f90u;
}


// Function: sub_002C2F90
// Address: 0x2c2f90 - 0x2c3170
void sub_002C2F90_0x2c2f90(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C2F90_0x2c2f90");
#endif

    switch (ctx->pc) {
        case 0x2c2ff0u: goto label_2c2ff0;
        case 0x2c3028u: goto label_2c3028;
        case 0x2c3030u: goto label_2c3030;
        case 0x2c3078u: goto label_2c3078;
        case 0x2c308cu: goto label_2c308c;
        case 0x2c3094u: goto label_2c3094;
        case 0x2c309cu: goto label_2c309c;
        case 0x2c30f4u: goto label_2c30f4;
        default: break;
    }

    ctx->pc = 0x2c2f90u;

    // 0x2c2f90: 0x27bdffd0  addiu       $sp, $sp, -0x30
    ctx->pc = 0x2c2f90u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967248));
    // 0x2c2f94: 0xffbf0020  sd          $ra, 0x20($sp)
    ctx->pc = 0x2c2f94u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 32), GPR_U64(ctx, 31));
    // 0x2c2f98: 0x7fb10010  sq          $s1, 0x10($sp)
    ctx->pc = 0x2c2f98u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 16), GPR_VEC(ctx, 17));
    // 0x2c2f9c: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c2f9cu;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c2fa0: 0x80882d  daddu       $s1, $a0, $zero
    ctx->pc = 0x2c2fa0u;
    SET_GPR_U64(ctx, 17, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c2fa4: 0x8c8300e0  lw          $v1, 0xE0($a0)
    ctx->pc = 0x2c2fa4u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 224)));
    // 0x2c2fa8: 0x8c620000  lw          $v0, 0x0($v1)
    ctx->pc = 0x2c2fa8u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 0)));
    // 0x2c2fac: 0x2843c  dsll32      $s0, $v0, 16
    ctx->pc = 0x2c2facu;
    SET_GPR_U64(ctx, 16, GPR_U64(ctx, 2) << (32 + 16));
    // 0x2c2fb0: 0x24420001  addiu       $v0, $v0, 0x1
    ctx->pc = 0x2c2fb0u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c2fb4: 0x10843f  dsra32      $s0, $s0, 16
    ctx->pc = 0x2c2fb4u;
    SET_GPR_S64(ctx, 16, GPR_S64(ctx, 16) >> (32 + 16));
    // 0x2c2fb8: 0x1600000d  bnez        $s0, . + 4 + (0xD << 2)
    ctx->pc = 0x2C2FB8u;
    {
        const bool branch_taken_0x2c2fb8 = (GPR_U64(ctx, 16) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C2FBCu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2FB8u;
        // 0x2c2fbc: 0xac620000  sw          $v0, 0x0($v1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 3), 0), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2fb8) {
            ctx->pc = 0x2C2FF0u;
            goto label_2c2ff0;
        }
    }
    ctx->pc = 0x2C2FC0u;
    // 0x2c2fc0: 0xc622002c  lwc1        $f2, 0x2C($s1)
    ctx->pc = 0x2c2fc0u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 17), 44)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[2] = f; }
    // 0x2c2fc4: 0x3c024320  lui         $v0, 0x4320
    ctx->pc = 0x2c2fc4u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17184 << 16));
    // 0x2c2fc8: 0x44820800  mtc1        $v0, $f1
    ctx->pc = 0x2c2fc8u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c2fcc: 0x3c024280  lui         $v0, 0x4280
    ctx->pc = 0x2c2fccu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17024 << 16));
    // 0x2c2fd0: 0x46011041  sub.s       $f1, $f2, $f1
    ctx->pc = 0x2c2fd0u;
    ctx->f[1] = FPU_SUB_S(ctx->f[2], ctx->f[1]);
    // 0x2c2fd4: 0xe621002c  swc1        $f1, 0x2C($s1)
    ctx->pc = 0x2c2fd4u;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 44), bits); }
    // 0x2c2fd8: 0xc6210030  lwc1        $f1, 0x30($s1)
    ctx->pc = 0x2c2fd8u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 17), 48)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c2fdc: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c2fdcu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c2fe0: 0x0  nop
    ctx->pc = 0x2c2fe0u;
    // NOP
    // 0x2c2fe4: 0x46000801  sub.s       $f0, $f1, $f0
    ctx->pc = 0x2c2fe4u;
    ctx->f[0] = FPU_SUB_S(ctx->f[1], ctx->f[0]);
    // 0x2c2fe8: 0x1000002c  b           . + 4 + (0x2C << 2)
    ctx->pc = 0x2C2FE8u;
    {
        const bool branch_taken_0x2c2fe8 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C2FECu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C2FE8u;
        // 0x2c2fec: 0xe6200030  swc1        $f0, 0x30($s1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 48), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c2fe8) {
            ctx->pc = 0x2C309Cu;
            goto label_2c309c;
        }
    }
    ctx->pc = 0x2C2FF0u;
label_2c2ff0:
    // 0x2c2ff0: 0x2a01012d  slti        $at, $s0, 0x12D
    ctx->pc = 0x2c2ff0u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)301) ? 1 : 0);
    // 0x2c2ff4: 0x5020000e  beql        $at, $zero, . + 4 + (0xE << 2)
    ctx->pc = 0x2C2FF4u;
    {
        const bool branch_taken_0x2c2ff4 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c2ff4) {
            ctx->pc = 0x2C2FF8u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C2FF4u;
            // 0x2c2ff8: 0x2a020384  slti        $v0, $s0, 0x384 (Delay Slot)
            SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)900) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3030u;
            goto label_2c3030;
        }
    }
    ctx->pc = 0x2C2FFCu;
    // 0x2c2ffc: 0x101a00  sll         $v1, $s0, 8
    ctx->pc = 0x2c2ffcu;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 16), 8));
    // 0x2c3000: 0x3c021b4e  lui         $v0, 0x1B4E
    ctx->pc = 0x2c3000u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)6990 << 16));
    // 0x2c3004: 0x701823  subu        $v1, $v1, $s0
    ctx->pc = 0x2c3004u;
    SET_GPR_S32(ctx, 3, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 16)));
    // 0x2c3008: 0x344281b5  ori         $v0, $v0, 0x81B5
    ctx->pc = 0x2c3008u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)33205);
    // 0x2c300c: 0x430018  mult        $zero, $v0, $v1
    ctx->pc = 0x2c300cu;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 3); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c3010: 0x1010  mfhi        $v0
    ctx->pc = 0x2c3010u;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c3014: 0x31fc2  srl         $v1, $v1, 31
    ctx->pc = 0x2c3014u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 3), 31));
    // 0x2c3018: 0x21143  sra         $v0, $v0, 5
    ctx->pc = 0x2c3018u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 5));
    // 0x2c301c: 0x431021  addu        $v0, $v0, $v1
    ctx->pc = 0x2c301cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c3020: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C3020u;
    SET_GPR_U32(ctx, 31, 0x2C3028u);
    ctx->pc = 0x2C3024u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3020u;
    // 0x2c3024: 0x304500ff  andi        $a1, $v0, 0xFF (Delay Slot)
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)255);
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C3020u, 0x2C3028u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3028u;
label_2c3028:
    // 0x2c3028: 0x1000001c  b           . + 4 + (0x1C << 2)
    ctx->pc = 0x2C3028u;
    {
        const bool branch_taken_0x2c3028 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3028) {
            ctx->pc = 0x2C309Cu;
            goto label_2c309c;
        }
    }
    ctx->pc = 0x2C3030u;
label_2c3030:
    // 0x2c3030: 0x1440001a  bnez        $v0, . + 4 + (0x1A << 2)
    ctx->pc = 0x2C3030u;
    {
        const bool branch_taken_0x2c3030 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c3030) {
            ctx->pc = 0x2C309Cu;
            goto label_2c309c;
        }
    }
    ctx->pc = 0x2C3038u;
    // 0x2c3038: 0x2a0104b1  slti        $at, $s0, 0x4B1
    ctx->pc = 0x2c3038u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)1201) ? 1 : 0);
    // 0x2c303c: 0x10200015  beqz        $at, . + 4 + (0x15 << 2)
    ctx->pc = 0x2C303Cu;
    {
        const bool branch_taken_0x2c303c = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c303c) {
            ctx->pc = 0x2C3094u;
            goto label_2c3094;
        }
    }
    ctx->pc = 0x2C3044u;
    // 0x2c3044: 0x240304b0  addiu       $v1, $zero, 0x4B0
    ctx->pc = 0x2c3044u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 1200));
    // 0x2c3048: 0x3c021b4e  lui         $v0, 0x1B4E
    ctx->pc = 0x2c3048u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)6990 << 16));
    // 0x2c304c: 0x702823  subu        $a1, $v1, $s0
    ctx->pc = 0x2c304cu;
    SET_GPR_S32(ctx, 5, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 16)));
    // 0x2c3050: 0x344281b5  ori         $v0, $v0, 0x81B5
    ctx->pc = 0x2c3050u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)33205);
    // 0x2c3054: 0x51a00  sll         $v1, $a1, 8
    ctx->pc = 0x2c3054u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 5), 8));
    // 0x2c3058: 0x651823  subu        $v1, $v1, $a1
    ctx->pc = 0x2c3058u;
    SET_GPR_S32(ctx, 3, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 5)));
    // 0x2c305c: 0x430018  mult        $zero, $v0, $v1
    ctx->pc = 0x2c305cu;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 3); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c3060: 0x1010  mfhi        $v0
    ctx->pc = 0x2c3060u;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c3064: 0x31fc2  srl         $v1, $v1, 31
    ctx->pc = 0x2c3064u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 3), 31));
    // 0x2c3068: 0x21143  sra         $v0, $v0, 5
    ctx->pc = 0x2c3068u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 5));
    // 0x2c306c: 0x431021  addu        $v0, $v0, $v1
    ctx->pc = 0x2c306cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c3070: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C3070u;
    SET_GPR_U32(ctx, 31, 0x2C3078u);
    ctx->pc = 0x2C3074u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3070u;
    // 0x2c3074: 0x304500ff  andi        $a1, $v0, 0xFF (Delay Slot)
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)255);
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C3070u, 0x2C3078u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3078u;
label_2c3078:
    // 0x2c3078: 0x240204b0  addiu       $v0, $zero, 0x4B0
    ctx->pc = 0x2c3078u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 1200));
    // 0x2c307c: 0x16020007  bne         $s0, $v0, . + 4 + (0x7 << 2)
    ctx->pc = 0x2C307Cu;
    {
        const bool branch_taken_0x2c307c = (GPR_U64(ctx, 16) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c307c) {
            ctx->pc = 0x2C309Cu;
            goto label_2c309c;
        }
    }
    ctx->pc = 0x2C3084u;
    // 0x2c3084: 0xc073a00  jal         func_1CE800
    ctx->pc = 0x2C3084u;
    SET_GPR_U32(ctx, 31, 0x2C308Cu);
    ctx->pc = 0x2C3088u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3084u;
    // 0x2c3088: 0x220202d  daddu       $a0, $s1, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 17) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CE800u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE800u, 0x2C3084u, 0x2C308Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C308Cu;
label_2c308c:
    // 0x2c308c: 0x10000003  b           . + 4 + (0x3 << 2)
    ctx->pc = 0x2C308Cu;
    {
        const bool branch_taken_0x2c308c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c308c) {
            ctx->pc = 0x2C309Cu;
            goto label_2c309c;
        }
    }
    ctx->pc = 0x2C3094u;
label_2c3094:
    // 0x2c3094: 0xc073a00  jal         func_1CE800
    ctx->pc = 0x2C3094u;
    SET_GPR_U32(ctx, 31, 0x2C309Cu);
    ctx->pc = 0x1CE800u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE800u, 0x2C3094u, 0x2C309Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C309Cu;
label_2c309c:
    // 0x2c309c: 0x5a00002e  blezl       $s0, . + 4 + (0x2E << 2)
    ctx->pc = 0x2C309Cu;
    {
        const bool branch_taken_0x2c309c = (GPR_S64(ctx, 16) <= 0);
        if (branch_taken_0x2c309c) {
            ctx->pc = 0x2C30A0u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C309Cu;
            // 0x2c30a0: 0xdfbf0020  ld          $ra, 0x20($sp) (Delay Slot)
            SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 32)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3158u;
            goto label_2c3158;
        }
    }
    ctx->pc = 0x2C30A4u;
    // 0x2c30a4: 0x2a0104b0  slti        $at, $s0, 0x4B0
    ctx->pc = 0x2c30a4u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)1200) ? 1 : 0);
    // 0x2c30a8: 0x1020002a  beqz        $at, . + 4 + (0x2A << 2)
    ctx->pc = 0x2C30A8u;
    {
        const bool branch_taken_0x2c30a8 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c30a8) {
            ctx->pc = 0x2C3154u;
            goto label_2c3154;
        }
    }
    ctx->pc = 0x2C30B0u;
    // 0x2c30b0: 0x44901000  mtc1        $s0, $f2
    ctx->pc = 0x2c30b0u;
    { uint32_t bits = GPR_U32(ctx, 16); std::memcpy(&ctx->f[2], &bits, sizeof(bits)); }
    // 0x2c30b4: 0x3c023f00  lui         $v0, 0x3F00
    ctx->pc = 0x2c30b4u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)16128 << 16));
    // 0x2c30b8: 0x468010a0  cvt.s.w     $f2, $f2
    ctx->pc = 0x2c30b8u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[2], sizeof(tmp)); ctx->f[2] = FPU_CVT_S_W(tmp); }
    // 0x2c30bc: 0x3c034496  lui         $v1, 0x4496
    ctx->pc = 0x2c30bcu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17558 << 16));
    // 0x2c30c0: 0x220202d  daddu       $a0, $s1, $zero
    ctx->pc = 0x2c30c0u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 17) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c30c4: 0x44821800  mtc1        $v0, $f3
    ctx->pc = 0x2c30c4u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[3], &bits, sizeof(bits)); }
    // 0x2c30c8: 0x0  nop
    ctx->pc = 0x2c30c8u;
    // NOP
    // 0x2c30cc: 0x46021882  mul.s       $f2, $f3, $f2
    ctx->pc = 0x2c30ccu;
    ctx->f[2] = FPU_MUL_S(ctx->f[3], ctx->f[2]);
    // 0x2c30d0: 0x3c023fc0  lui         $v0, 0x3FC0
    ctx->pc = 0x2c30d0u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)16320 << 16));
    // 0x2c30d4: 0x44830800  mtc1        $v1, $f1
    ctx->pc = 0x2c30d4u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c30d8: 0x0  nop
    ctx->pc = 0x2c30d8u;
    // NOP
    // 0x2c30dc: 0x46011043  div.s       $f1, $f2, $f1
    ctx->pc = 0x2c30dcu;
    { if (ctx->f[1] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[2], ctx->f[1]); }
    // 0x2c30e0: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c30e0u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c30e4: 0x0  nop
    ctx->pc = 0x2c30e4u;
    // NOP
    // 0x2c30e8: 0x46010301  sub.s       $f12, $f0, $f1
    ctx->pc = 0x2c30e8u;
    ctx->f[12] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c30ec: 0xc07334c  jal         func_1CCD30
    ctx->pc = 0x2C30ECu;
    SET_GPR_U32(ctx, 31, 0x2C30F4u);
    ctx->pc = 0x2C30F0u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C30ECu;
    // 0x2c30f0: 0x46006346  mov.s       $f13, $f12 (Delay Slot)
    ctx->f[13] = FPU_MOV_S(ctx->f[12]);
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCD30u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCD30u, 0x2C30ECu, 0x2C30F4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C30F4u;
label_2c30f4:
    // 0x2c30f4: 0x240304b0  addiu       $v1, $zero, 0x4B0
    ctx->pc = 0x2c30f4u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 1200));
    // 0x2c30f8: 0x3c024320  lui         $v0, 0x4320
    ctx->pc = 0x2c30f8u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17184 << 16));
    // 0x2c30fc: 0x702823  subu        $a1, $v1, $s0
    ctx->pc = 0x2c30fcu;
    SET_GPR_S32(ctx, 5, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 16)));
    // 0x2c3100: 0x3c044496  lui         $a0, 0x4496
    ctx->pc = 0x2c3100u;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)17558 << 16));
    // 0x2c3104: 0x44850000  mtc1        $a1, $f0
    ctx->pc = 0x2c3104u;
    { uint32_t bits = GPR_U32(ctx, 5); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3108: 0x3c034280  lui         $v1, 0x4280
    ctx->pc = 0x2c3108u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17024 << 16));
    // 0x2c310c: 0x468000a0  cvt.s.w     $f2, $f0
    ctx->pc = 0x2c310cu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[2] = FPU_CVT_S_W(tmp); }
    // 0x2c3110: 0x44820800  mtc1        $v0, $f1
    ctx->pc = 0x2c3110u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c3114: 0x0  nop
    ctx->pc = 0x2c3114u;
    // NOP
    // 0x2c3118: 0x46020802  mul.s       $f0, $f1, $f2
    ctx->pc = 0x2c3118u;
    ctx->f[0] = FPU_MUL_S(ctx->f[1], ctx->f[2]);
    // 0x2c311c: 0x3c0242e0  lui         $v0, 0x42E0
    ctx->pc = 0x2c311cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17120 << 16));
    // 0x2c3120: 0x44840800  mtc1        $a0, $f1
    ctx->pc = 0x2c3120u;
    { uint32_t bits = GPR_U32(ctx, 4); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c3124: 0x0  nop
    ctx->pc = 0x2c3124u;
    // NOP
    // 0x2c3128: 0x46010003  div.s       $f0, $f0, $f1
    ctx->pc = 0x2c3128u;
    { if (ctx->f[1] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[0] = FPU_DIV_S(ctx->f[0], ctx->f[1]); }
    // 0x2c312c: 0x46000007  neg.s       $f0, $f0
    ctx->pc = 0x2c312cu;
    ctx->f[0] = FPU_NEG_S(ctx->f[0]);
    // 0x2c3130: 0xe620002c  swc1        $f0, 0x2C($s1)
    ctx->pc = 0x2c3130u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 44), bits); }
    // 0x2c3134: 0x44830000  mtc1        $v1, $f0
    ctx->pc = 0x2c3134u;
    { uint32_t bits = GPR_U32(ctx, 3); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3138: 0x0  nop
    ctx->pc = 0x2c3138u;
    // NOP
    // 0x2c313c: 0x46020002  mul.s       $f0, $f0, $f2
    ctx->pc = 0x2c313cu;
    ctx->f[0] = FPU_MUL_S(ctx->f[0], ctx->f[2]);
    // 0x2c3140: 0x46010043  div.s       $f1, $f0, $f1
    ctx->pc = 0x2c3140u;
    { if (ctx->f[1] == 0.0f) ctx->fcr31 |= 0x100000; /* DZ flag */ ctx->f[1] = FPU_DIV_S(ctx->f[0], ctx->f[1]); }
    // 0x2c3144: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3144u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3148: 0x0  nop
    ctx->pc = 0x2c3148u;
    // NOP
    // 0x2c314c: 0x46010001  sub.s       $f0, $f0, $f1
    ctx->pc = 0x2c314cu;
    ctx->f[0] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c3150: 0xe6200030  swc1        $f0, 0x30($s1)
    ctx->pc = 0x2c3150u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 17), 48), bits); }
label_2c3154:
    // 0x2c3154: 0xdfbf0020  ld          $ra, 0x20($sp)
    ctx->pc = 0x2c3154u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 32)));
label_2c3158:
    // 0x2c3158: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c3158u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c315c: 0x7bb10010  lq          $s1, 0x10($sp)
    ctx->pc = 0x2c315cu;
    SET_GPR_VEC(ctx, 17, READ128(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c3160: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c3160u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c3164: 0x3e00008  jr          $ra
    ctx->pc = 0x2C3164u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C3168u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3164u;
        // 0x2c3168: 0x27bd0030  addiu       $sp, $sp, 0x30 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 48));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C3164u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C316Cu;
    // 0x2c316c: 0x0  nop
    ctx->pc = 0x2c316cu;
    // NOP
    ctx->pc = 0x2c3170u;
}


// Function: sub_002C3170
// Address: 0x2c3170 - 0x2c3330
void sub_002C3170_0x2c3170(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C3170_0x2c3170");
#endif

    switch (ctx->pc) {
        case 0x2c31e0u: goto label_2c31e0;
        case 0x2c31e8u: goto label_2c31e8;
        case 0x2c3290u: goto label_2c3290;
        case 0x2c329cu: goto label_2c329c;
        case 0x2c32a8u: goto label_2c32a8;
        case 0x2c32b0u: goto label_2c32b0;
        case 0x2c3308u: goto label_2c3308;
        case 0x2c3310u: goto label_2c3310;
        case 0x2c3318u: goto label_2c3318;
        default: break;
    }

    ctx->pc = 0x2c3170u;

    // 0x2c3170: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c3170u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
    // 0x2c3174: 0xffbf0010  sd          $ra, 0x10($sp)
    ctx->pc = 0x2c3174u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 16), GPR_U64(ctx, 31));
    // 0x2c3178: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c3178u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c317c: 0x8c8300e0  lw          $v1, 0xE0($a0)
    ctx->pc = 0x2c317cu;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 224)));
    // 0x2c3180: 0x80802d  daddu       $s0, $a0, $zero
    ctx->pc = 0x2c3180u;
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3184: 0x8c650000  lw          $a1, 0x0($v1)
    ctx->pc = 0x2c3184u;
    SET_GPR_S32(ctx, 5, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 0)));
    // 0x2c3188: 0x24a20001  addiu       $v0, $a1, 0x1
    ctx->pc = 0x2c3188u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 5), 1));
    // 0x2c318c: 0x28a1003c  slti        $at, $a1, 0x3C
    ctx->pc = 0x2c318cu;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 5) < (int64_t)(int32_t)60) ? 1 : 0);
    // 0x2c3190: 0x10200015  beqz        $at, . + 4 + (0x15 << 2)
    ctx->pc = 0x2C3190u;
    {
        const bool branch_taken_0x2c3190 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3194u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3190u;
        // 0x2c3194: 0xac620000  sw          $v0, 0x0($v1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 3), 0), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3190) {
            ctx->pc = 0x2C31E8u;
            goto label_2c31e8;
        }
    }
    ctx->pc = 0x2C3198u;
    // 0x2c3198: 0x51a00  sll         $v1, $a1, 8
    ctx->pc = 0x2c3198u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 5), 8));
    // 0x2c319c: 0x3c028888  lui         $v0, 0x8888
    ctx->pc = 0x2c319cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)34952 << 16));
    // 0x2c31a0: 0x652023  subu        $a0, $v1, $a1
    ctx->pc = 0x2c31a0u;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 5)));
    // 0x2c31a4: 0x34428889  ori         $v0, $v0, 0x8889
    ctx->pc = 0x2c31a4u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)34953);
    // 0x2c31a8: 0x440018  mult        $zero, $v0, $a0
    ctx->pc = 0x2c31a8u;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 4); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c31ac: 0x41fc2  srl         $v1, $a0, 31
    ctx->pc = 0x2c31acu;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 4), 31));
    // 0x2c31b0: 0x0  nop
    ctx->pc = 0x2c31b0u;
    // NOP
    // 0x2c31b4: 0x1010  mfhi        $v0
    ctx->pc = 0x2c31b4u;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c31b8: 0x441021  addu        $v0, $v0, $a0
    ctx->pc = 0x2c31b8u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 4)));
    // 0x2c31bc: 0x21143  sra         $v0, $v0, 5
    ctx->pc = 0x2c31bcu;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 5));
    // 0x2c31c0: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c31c0u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c31c4: 0x28620100  slti        $v0, $v1, 0x100
    ctx->pc = 0x2c31c4u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)256) ? 1 : 0);
    // 0x2c31c8: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C31C8u;
    {
        const bool branch_taken_0x2c31c8 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c31c8) {
            ctx->pc = 0x2C31CCu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C31C8u;
            // 0x2c31cc: 0x306500ff  andi        $a1, $v1, 0xFF (Delay Slot)
            SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C31D8u;
            goto label_2c31d8;
        }
    }
    ctx->pc = 0x2C31D0u;
    // 0x2c31d0: 0x240300ff  addiu       $v1, $zero, 0xFF
    ctx->pc = 0x2c31d0u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    // 0x2c31d4: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c31d4u;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
label_2c31d8:
    // 0x2c31d8: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C31D8u;
    SET_GPR_U32(ctx, 31, 0x2C31E0u);
    ctx->pc = 0x2C31DCu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C31D8u;
    // 0x2c31dc: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C31D8u, 0x2C31E0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C31E0u;
label_2c31e0:
    // 0x2c31e0: 0x1000004e  b           . + 4 + (0x4E << 2)
    ctx->pc = 0x2C31E0u;
    {
        const bool branch_taken_0x2c31e0 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C31E4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C31E0u;
        // 0x2c31e4: 0xdfbf0010  ld          $ra, 0x10($sp) (Delay Slot)
        SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c31e0) {
            ctx->pc = 0x2C331Cu;
            goto label_2c331c;
        }
    }
    ctx->pc = 0x2C31E8u;
label_2c31e8:
    // 0x2c31e8: 0x28a10294  slti        $at, $a1, 0x294
    ctx->pc = 0x2c31e8u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 5) < (int64_t)(int32_t)660) ? 1 : 0);
    // 0x2c31ec: 0x50200030  beql        $at, $zero, . + 4 + (0x30 << 2)
    ctx->pc = 0x2C31ECu;
    {
        const bool branch_taken_0x2c31ec = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c31ec) {
            ctx->pc = 0x2C31F0u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C31ECu;
            // 0x2c31f0: 0x28a10348  slti        $at, $a1, 0x348 (Delay Slot)
            SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 5) < (int64_t)(int32_t)840) ? 1 : 0);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C32B0u;
            goto label_2c32b0;
        }
    }
    ctx->pc = 0x2C31F4u;
    // 0x2c31f4: 0x240200b4  addiu       $v0, $zero, 0xB4
    ctx->pc = 0x2c31f4u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 180));
    // 0x2c31f8: 0x50a2001d  beql        $a1, $v0, . + 4 + (0x1D << 2)
    ctx->pc = 0x2C31F8u;
    {
        const bool branch_taken_0x2c31f8 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c31f8) {
            ctx->pc = 0x2C31FCu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C31F8u;
            // 0x2c31fc: 0x8c62000c  lw          $v0, 0xC($v1) (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 12)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3270u;
            goto label_2c3270;
        }
    }
    ctx->pc = 0x2C3200u;
    // 0x2c3200: 0x240200b7  addiu       $v0, $zero, 0xB7
    ctx->pc = 0x2c3200u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 183));
    // 0x2c3204: 0x10a20019  beq         $a1, $v0, . + 4 + (0x19 << 2)
    ctx->pc = 0x2C3204u;
    {
        const bool branch_taken_0x2c3204 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c3204) {
            ctx->pc = 0x2C326Cu;
            goto label_2c326c;
        }
    }
    ctx->pc = 0x2C320Cu;
    // 0x2c320c: 0x240200d2  addiu       $v0, $zero, 0xD2
    ctx->pc = 0x2c320cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 210));
    // 0x2c3210: 0x10a20016  beq         $a1, $v0, . + 4 + (0x16 << 2)
    ctx->pc = 0x2C3210u;
    {
        const bool branch_taken_0x2c3210 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c3210) {
            ctx->pc = 0x2C326Cu;
            goto label_2c326c;
        }
    }
    ctx->pc = 0x2C3218u;
    // 0x2c3218: 0x240200d5  addiu       $v0, $zero, 0xD5
    ctx->pc = 0x2c3218u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 213));
    // 0x2c321c: 0x10a20013  beq         $a1, $v0, . + 4 + (0x13 << 2)
    ctx->pc = 0x2C321Cu;
    {
        const bool branch_taken_0x2c321c = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c321c) {
            ctx->pc = 0x2C326Cu;
            goto label_2c326c;
        }
    }
    ctx->pc = 0x2C3224u;
    // 0x2c3224: 0x240201e0  addiu       $v0, $zero, 0x1E0
    ctx->pc = 0x2c3224u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 480));
    // 0x2c3228: 0x10a20010  beq         $a1, $v0, . + 4 + (0x10 << 2)
    ctx->pc = 0x2C3228u;
    {
        const bool branch_taken_0x2c3228 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c3228) {
            ctx->pc = 0x2C326Cu;
            goto label_2c326c;
        }
    }
    ctx->pc = 0x2C3230u;
    // 0x2c3230: 0x240201e3  addiu       $v0, $zero, 0x1E3
    ctx->pc = 0x2c3230u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 483));
    // 0x2c3234: 0x10a2000d  beq         $a1, $v0, . + 4 + (0xD << 2)
    ctx->pc = 0x2C3234u;
    {
        const bool branch_taken_0x2c3234 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c3234) {
            ctx->pc = 0x2C326Cu;
            goto label_2c326c;
        }
    }
    ctx->pc = 0x2C323Cu;
    // 0x2c323c: 0x240201fe  addiu       $v0, $zero, 0x1FE
    ctx->pc = 0x2c323cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 510));
    // 0x2c3240: 0x10a2000a  beq         $a1, $v0, . + 4 + (0xA << 2)
    ctx->pc = 0x2C3240u;
    {
        const bool branch_taken_0x2c3240 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c3240) {
            ctx->pc = 0x2C326Cu;
            goto label_2c326c;
        }
    }
    ctx->pc = 0x2C3248u;
    // 0x2c3248: 0x2402020b  addiu       $v0, $zero, 0x20B
    ctx->pc = 0x2c3248u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 523));
    // 0x2c324c: 0x10a20007  beq         $a1, $v0, . + 4 + (0x7 << 2)
    ctx->pc = 0x2C324Cu;
    {
        const bool branch_taken_0x2c324c = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c324c) {
            ctx->pc = 0x2C326Cu;
            goto label_2c326c;
        }
    }
    ctx->pc = 0x2C3254u;
    // 0x2c3254: 0x24020258  addiu       $v0, $zero, 0x258
    ctx->pc = 0x2c3254u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 600));
    // 0x2c3258: 0x10a20004  beq         $a1, $v0, . + 4 + (0x4 << 2)
    ctx->pc = 0x2C3258u;
    {
        const bool branch_taken_0x2c3258 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c3258) {
            ctx->pc = 0x2C326Cu;
            goto label_2c326c;
        }
    }
    ctx->pc = 0x2C3260u;
    // 0x2c3260: 0x2402025b  addiu       $v0, $zero, 0x25B
    ctx->pc = 0x2c3260u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 603));
    // 0x2c3264: 0x54a2000e  bnel        $a1, $v0, . + 4 + (0xE << 2)
    ctx->pc = 0x2C3264u;
    {
        const bool branch_taken_0x2c3264 = (GPR_U64(ctx, 5) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c3264) {
            ctx->pc = 0x2C3268u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C3264u;
            // 0x2c3268: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
            SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C32A0u;
            goto label_2c32a0;
        }
    }
    ctx->pc = 0x2C326Cu;
label_2c326c:
    // 0x2c326c: 0x8c62000c  lw          $v0, 0xC($v1)
    ctx->pc = 0x2c326cu;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 12)));
label_2c3270:
    // 0x2c3270: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C3270u;
    {
        const bool branch_taken_0x2c3270 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c3270) {
            ctx->pc = 0x2C3274u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C3270u;
            // 0x2c3274: 0xac60000c  sw          $zero, 0xC($v1) (Delay Slot)
            WRITE32(ADD32(GPR_U32(ctx, 3), 12), GPR_U32(ctx, 0));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3280u;
            goto label_2c3280;
        }
    }
    ctx->pc = 0x2C3278u;
    // 0x2c3278: 0x24020001  addiu       $v0, $zero, 0x1
    ctx->pc = 0x2c3278u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c327c: 0xac62000c  sw          $v0, 0xC($v1)
    ctx->pc = 0x2c327cu;
    WRITE32(ADD32(GPR_U32(ctx, 3), 12), GPR_U32(ctx, 2));
label_2c3280:
    // 0x2c3280: 0x8c66000c  lw          $a2, 0xC($v1)
    ctx->pc = 0x2c3280u;
    SET_GPR_S32(ctx, 6, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 12)));
    // 0x2c3284: 0x200202d  daddu       $a0, $s0, $zero
    ctx->pc = 0x2c3284u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3288: 0xc049448  jal         func_125120
    ctx->pc = 0x2C3288u;
    SET_GPR_U32(ctx, 31, 0x2C3290u);
    ctx->pc = 0x2C328Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3288u;
    // 0x2c328c: 0x2405001a  addiu       $a1, $zero, 0x1A (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 26));
    ctx->in_delay_slot = false;
    ctx->pc = 0x125120u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x125120u, 0x2C3288u, 0x2C3290u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3290u;
label_2c3290:
    // 0x2c3290: 0x200202d  daddu       $a0, $s0, $zero
    ctx->pc = 0x2c3290u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3294: 0xc0732f4  jal         func_1CCBD0
    ctx->pc = 0x2C3294u;
    SET_GPR_U32(ctx, 31, 0x2C329Cu);
    ctx->pc = 0x2C3298u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3294u;
    // 0x2c3298: 0x24050027  addiu       $a1, $zero, 0x27 (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 39));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBD0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBD0u, 0x2C3294u, 0x2C329Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C329Cu;
label_2c329c:
    // 0x2c329c: 0x200202d  daddu       $a0, $s0, $zero
    ctx->pc = 0x2c329cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
label_2c32a0:
    // 0x2c32a0: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C32A0u;
    SET_GPR_U32(ctx, 31, 0x2C32A8u);
    ctx->pc = 0x2C32A4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C32A0u;
    // 0x2c32a4: 0x240500ff  addiu       $a1, $zero, 0xFF (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C32A0u, 0x2C32A8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C32A8u;
label_2c32a8:
    // 0x2c32a8: 0x1000001b  b           . + 4 + (0x1B << 2)
    ctx->pc = 0x2C32A8u;
    {
        const bool branch_taken_0x2c32a8 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c32a8) {
            ctx->pc = 0x2C3318u;
            goto label_2c3318;
        }
    }
    ctx->pc = 0x2C32B0u;
label_2c32b0:
    // 0x2c32b0: 0x10200017  beqz        $at, . + 4 + (0x17 << 2)
    ctx->pc = 0x2C32B0u;
    {
        const bool branch_taken_0x2c32b0 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c32b0) {
            ctx->pc = 0x2C3310u;
            goto label_2c3310;
        }
    }
    ctx->pc = 0x2C32B8u;
    // 0x2c32b8: 0x24030348  addiu       $v1, $zero, 0x348
    ctx->pc = 0x2c32b8u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 840));
    // 0x2c32bc: 0x3c028888  lui         $v0, 0x8888
    ctx->pc = 0x2c32bcu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)34952 << 16));
    // 0x2c32c0: 0x652023  subu        $a0, $v1, $a1
    ctx->pc = 0x2c32c0u;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 5)));
    // 0x2c32c4: 0x34428889  ori         $v0, $v0, 0x8889
    ctx->pc = 0x2c32c4u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)34953);
    // 0x2c32c8: 0x41a00  sll         $v1, $a0, 8
    ctx->pc = 0x2c32c8u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 4), 8));
    // 0x2c32cc: 0x642023  subu        $a0, $v1, $a0
    ctx->pc = 0x2c32ccu;
    SET_GPR_S32(ctx, 4, (int32_t)SUB32(GPR_U32(ctx, 3), GPR_U32(ctx, 4)));
    // 0x2c32d0: 0x440018  mult        $zero, $v0, $a0
    ctx->pc = 0x2c32d0u;
    { int64_t result = (int64_t)GPR_S32(ctx, 2) * (int64_t)GPR_S32(ctx, 4); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); }
    // 0x2c32d4: 0x41fc2  srl         $v1, $a0, 31
    ctx->pc = 0x2c32d4u;
    SET_GPR_S32(ctx, 3, (int32_t)SRL32(GPR_U32(ctx, 4), 31));
    // 0x2c32d8: 0x0  nop
    ctx->pc = 0x2c32d8u;
    // NOP
    // 0x2c32dc: 0x1010  mfhi        $v0
    ctx->pc = 0x2c32dcu;
    SET_GPR_U64(ctx, 2, ctx->hi);
    // 0x2c32e0: 0x441021  addu        $v0, $v0, $a0
    ctx->pc = 0x2c32e0u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 4)));
    // 0x2c32e4: 0x21143  sra         $v0, $v0, 5
    ctx->pc = 0x2c32e4u;
    SET_GPR_S32(ctx, 2, SRA32(GPR_S32(ctx, 2), 5));
    // 0x2c32e8: 0x431821  addu        $v1, $v0, $v1
    ctx->pc = 0x2c32e8u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c32ec: 0x28620100  slti        $v0, $v1, 0x100
    ctx->pc = 0x2c32ecu;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 3) < (int64_t)(int32_t)256) ? 1 : 0);
    // 0x2c32f0: 0x54400003  bnel        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C32F0u;
    {
        const bool branch_taken_0x2c32f0 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c32f0) {
            ctx->pc = 0x2C32F4u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C32F0u;
            // 0x2c32f4: 0x306500ff  andi        $a1, $v1, 0xFF (Delay Slot)
            SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3300u;
            goto label_2c3300;
        }
    }
    ctx->pc = 0x2C32F8u;
    // 0x2c32f8: 0x240300ff  addiu       $v1, $zero, 0xFF
    ctx->pc = 0x2c32f8u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    // 0x2c32fc: 0x306500ff  andi        $a1, $v1, 0xFF
    ctx->pc = 0x2c32fcu;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)255);
label_2c3300:
    // 0x2c3300: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C3300u;
    SET_GPR_U32(ctx, 31, 0x2C3308u);
    ctx->pc = 0x2C3304u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3300u;
    // 0x2c3304: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C3300u, 0x2C3308u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3308u;
label_2c3308:
    // 0x2c3308: 0x10000003  b           . + 4 + (0x3 << 2)
    ctx->pc = 0x2C3308u;
    {
        const bool branch_taken_0x2c3308 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3308) {
            ctx->pc = 0x2C3318u;
            goto label_2c3318;
        }
    }
    ctx->pc = 0x2C3310u;
label_2c3310:
    // 0x2c3310: 0xc073a00  jal         func_1CE800
    ctx->pc = 0x2C3310u;
    SET_GPR_U32(ctx, 31, 0x2C3318u);
    ctx->pc = 0x1CE800u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE800u, 0x2C3310u, 0x2C3318u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3318u;
label_2c3318:
    // 0x2c3318: 0xdfbf0010  ld          $ra, 0x10($sp)
    ctx->pc = 0x2c3318u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
label_2c331c:
    // 0x2c331c: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c331cu;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3320: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c3320u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c3324: 0x3e00008  jr          $ra
    ctx->pc = 0x2C3324u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C3328u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3324u;
        // 0x2c3328: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C3324u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C332Cu;
    // 0x2c332c: 0x0  nop
    ctx->pc = 0x2c332cu;
    // NOP
    ctx->pc = 0x2c3330u;
}


// Function: sub_002C3330
// Address: 0x2c3330 - 0x2c34e0
void sub_002C3330_0x2c3330(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C3330_0x2c3330");
#endif

    switch (ctx->pc) {
        case 0x2c3428u: goto label_2c3428;
        case 0x2c3498u: goto label_2c3498;
        default: break;
    }

    ctx->pc = 0x2c3330u;

    // 0x2c3330: 0x27bdffc0  addiu       $sp, $sp, -0x40
    ctx->pc = 0x2c3330u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967232));
    // 0x2c3334: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c3334u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c3338: 0xc460dcf0  lwc1        $f0, -0x2310($v1)
    ctx->pc = 0x2c3338u;
    { uint32_t bits = FAST_READ32(0x2EDCF0u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[0] = f; }
    // 0x2c333c: 0x3c04002f  lui         $a0, 0x2F
    ctx->pc = 0x2c333cu;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)47 << 16));
    // 0x2c3340: 0xc481dcf4  lwc1        $f1, -0x230C($a0)
    ctx->pc = 0x2c3340u;
    { uint32_t bits = FAST_READ32(0x2EDCF4u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3344: 0x3c06002f  lui         $a2, 0x2F
    ctx->pc = 0x2c3344u;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)47 << 16));
    // 0x2c3348: 0x27a50020  addiu       $a1, $sp, 0x20
    ctx->pc = 0x2c3348u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
    // 0x2c334c: 0x382d  daddu       $a3, $zero, $zero
    ctx->pc = 0x2c334cu;
    SET_GPR_U64(ctx, 7, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3350: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c3350u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c3354: 0x402d  daddu       $t0, $zero, $zero
    ctx->pc = 0x2c3354u;
    SET_GPR_U64(ctx, 8, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3358: 0xc462dcf8  lwc1        $f2, -0x2308($v1)
    ctx->pc = 0x2c3358u;
    { uint32_t bits = FAST_READ32(0x2EDCF8u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[2] = f; }
    // 0x2c335c: 0x3c04002f  lui         $a0, 0x2F
    ctx->pc = 0x2c335cu;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)47 << 16));
    // 0x2c3360: 0xe7a00020  swc1        $f0, 0x20($sp)
    ctx->pc = 0x2c3360u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 32), bits); }
    // 0x2c3364: 0xe7a10024  swc1        $f1, 0x24($sp)
    ctx->pc = 0x2c3364u;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 36), bits); }
    // 0x2c3368: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c3368u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c336c: 0xc480dcfc  lwc1        $f0, -0x2304($a0)
    ctx->pc = 0x2c336cu;
    { uint32_t bits = FAST_READ32(0x2EDCFCu); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[0] = f; }
    // 0x2c3370: 0xc461dd00  lwc1        $f1, -0x2300($v1)
    ctx->pc = 0x2c3370u;
    { uint32_t bits = FAST_READ32(0x2EDD00u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3374: 0xe7a20028  swc1        $f2, 0x28($sp)
    ctx->pc = 0x2c3374u;
    { float f = ctx->f[2]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 40), bits); }
    // 0x2c3378: 0xe7a0002c  swc1        $f0, 0x2C($sp)
    ctx->pc = 0x2c3378u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 44), bits); }
    // 0x2c337c: 0x27a40000  addiu       $a0, $sp, 0x0
    ctx->pc = 0x2c337cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 29), 0));
    // 0x2c3380: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c3380u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c3384: 0xc460dd04  lwc1        $f0, -0x22FC($v1)
    ctx->pc = 0x2c3384u;
    { uint32_t bits = FAST_READ32(0x2EDD04u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[0] = f; }
    // 0x2c3388: 0xe7a10030  swc1        $f1, 0x30($sp)
    ctx->pc = 0x2c3388u;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 48), bits); }
    // 0x2c338c: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c338cu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c3390: 0xc461dd08  lwc1        $f1, -0x22F8($v1)
    ctx->pc = 0x2c3390u;
    { uint32_t bits = FAST_READ32(0x2EDD08u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3394: 0xe7a00034  swc1        $f0, 0x34($sp)
    ctx->pc = 0x2c3394u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 52), bits); }
    // 0x2c3398: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c3398u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c339c: 0xc460dd0c  lwc1        $f0, -0x22F4($v1)
    ctx->pc = 0x2c339cu;
    { uint32_t bits = FAST_READ32(0x2EDD0Cu); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[0] = f; }
    // 0x2c33a0: 0xe7a10038  swc1        $f1, 0x38($sp)
    ctx->pc = 0x2c33a0u;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 56), bits); }
    // 0x2c33a4: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c33a4u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c33a8: 0xc461dd10  lwc1        $f1, -0x22F0($v1)
    ctx->pc = 0x2c33a8u;
    { uint32_t bits = FAST_READ32(0x2EDD10u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c33ac: 0xe7a0003c  swc1        $f0, 0x3C($sp)
    ctx->pc = 0x2c33acu;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 60), bits); }
    // 0x2c33b0: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c33b0u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c33b4: 0xc460dd14  lwc1        $f0, -0x22EC($v1)
    ctx->pc = 0x2c33b4u;
    { uint32_t bits = FAST_READ32(0x2EDD14u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[0] = f; }
    // 0x2c33b8: 0xe7a10000  swc1        $f1, 0x0($sp)
    ctx->pc = 0x2c33b8u;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 0), bits); }
    // 0x2c33bc: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c33bcu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c33c0: 0xc461dd18  lwc1        $f1, -0x22E8($v1)
    ctx->pc = 0x2c33c0u;
    { uint32_t bits = FAST_READ32(0x2EDD18u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c33c4: 0xe7a00004  swc1        $f0, 0x4($sp)
    ctx->pc = 0x2c33c4u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 4), bits); }
    // 0x2c33c8: 0xc4c0dd1c  lwc1        $f0, -0x22E4($a2)
    ctx->pc = 0x2c33c8u;
    { uint32_t bits = FAST_READ32(0x2EDD1Cu); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[0] = f; }
    // 0x2c33cc: 0xe7a10008  swc1        $f1, 0x8($sp)
    ctx->pc = 0x2c33ccu;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 8), bits); }
    // 0x2c33d0: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c33d0u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c33d4: 0xc461dd20  lwc1        $f1, -0x22E0($v1)
    ctx->pc = 0x2c33d4u;
    { uint32_t bits = FAST_READ32(0x2EDD20u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c33d8: 0xe7a0000c  swc1        $f0, 0xC($sp)
    ctx->pc = 0x2c33d8u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 12), bits); }
    // 0x2c33dc: 0x3c06002f  lui         $a2, 0x2F
    ctx->pc = 0x2c33dcu;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)47 << 16));
    // 0x2c33e0: 0xc4c0dd24  lwc1        $f0, -0x22DC($a2)
    ctx->pc = 0x2c33e0u;
    { uint32_t bits = FAST_READ32(0x2EDD24u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[0] = f; }
    // 0x2c33e4: 0xe7a10010  swc1        $f1, 0x10($sp)
    ctx->pc = 0x2c33e4u;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 16), bits); }
    // 0x2c33e8: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c33e8u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c33ec: 0xc461dd28  lwc1        $f1, -0x22D8($v1)
    ctx->pc = 0x2c33ecu;
    { uint32_t bits = FAST_READ32(0x2EDD28u); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c33f0: 0xe7a00014  swc1        $f0, 0x14($sp)
    ctx->pc = 0x2c33f0u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 20), bits); }
    // 0x2c33f4: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c33f4u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c33f8: 0x3c03002f  lui         $v1, 0x2F
    ctx->pc = 0x2c33f8u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)47 << 16));
    // 0x2c33fc: 0xc460dd2c  lwc1        $f0, -0x22D4($v1)
    ctx->pc = 0x2c33fcu;
    { uint32_t bits = FAST_READ32(0x2EDD2Cu); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[0] = f; }
    // 0x2c3400: 0xe7a10018  swc1        $f1, 0x18($sp)
    ctx->pc = 0x2c3400u;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 24), bits); }
    // 0x2c3404: 0xe7a0001c  swc1        $f0, 0x1C($sp)
    ctx->pc = 0x2c3404u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 28), bits); }
    // 0x2c3408: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3408u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c340c: 0x3c0b002c  lui         $t3, 0x2C
    ctx->pc = 0x2c340cu;
    SET_GPR_S32(ctx, 11, (int32_t)((uint32_t)44 << 16));
    // 0x2c3410: 0x3c0d002c  lui         $t5, 0x2C
    ctx->pc = 0x2c3410u;
    SET_GPR_S32(ctx, 13, (int32_t)((uint32_t)44 << 16));
    // 0x2c3414: 0x24030011  addiu       $v1, $zero, 0x11
    ctx->pc = 0x2c3414u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 17));
    // 0x2c3418: 0x240c0001  addiu       $t4, $zero, 0x1
    ctx->pc = 0x2c3418u;
    SET_GPR_S32(ctx, 12, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c341c: 0x254a2570  addiu       $t2, $t2, 0x2570
    ctx->pc = 0x2c341cu;
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 9584));
    // 0x2c3420: 0x256b25d0  addiu       $t3, $t3, 0x25D0
    ctx->pc = 0x2c3420u;
    SET_GPR_S32(ctx, 11, (int32_t)ADD32(GPR_U32(ctx, 11), 9680));
    // 0x2c3424: 0x25ad2630  addiu       $t5, $t5, 0x2630
    ctx->pc = 0x2c3424u;
    SET_GPR_S32(ctx, 13, (int32_t)ADD32(GPR_U32(ctx, 13), 9776));
label_2c3428:
    // 0x2c3428: 0x8f8987d8  lw          $t1, -0x7828($gp)
    ctx->pc = 0x2c3428u;
    SET_GPR_S32(ctx, 9, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c342c: 0x1264821  addu        $t1, $t1, $a2
    ctx->pc = 0x2c342cu;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 9), GPR_U32(ctx, 6)));
    // 0x2c3430: 0x252e0074  addiu       $t6, $t1, 0x74
    ctx->pc = 0x2c3430u;
    SET_GPR_S32(ctx, 14, (int32_t)ADD32(GPR_U32(ctx, 9), 116));
    // 0x2c3434: 0x85290074  lh          $t1, 0x74($t1)
    ctx->pc = 0x2c3434u;
    SET_GPR_S32(ctx, 9, (int16_t)READ16(ADD32(GPR_U32(ctx, 9), 116)));
    // 0x2c3438: 0x1520001f  bnez        $t1, . + 4 + (0x1F << 2)
    ctx->pc = 0x2C3438u;
    {
        const bool branch_taken_0x2c3438 = (GPR_U64(ctx, 9) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c3438) {
            ctx->pc = 0x2C34B8u;
            goto label_2c34b8;
        }
    }
    ctx->pc = 0x2C3440u;
    // 0x2c3440: 0xa5c30000  sh          $v1, 0x0($t6)
    ctx->pc = 0x2c3440u;
    WRITE16(ADD32(GPR_U32(ctx, 14), 0), (uint16_t)GPR_U32(ctx, 3));
    // 0x2c3444: 0x8f8987d8  lw          $t1, -0x7828($gp)
    ctx->pc = 0x2c3444u;
    SET_GPR_S32(ctx, 9, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3448: 0x8cae0000  lw          $t6, 0x0($a1)
    ctx->pc = 0x2c3448u;
    SET_GPR_S32(ctx, 14, (int32_t)READ32(ADD32(GPR_U32(ctx, 5), 0)));
    // 0x2c344c: 0x8c8f0000  lw          $t7, 0x0($a0)
    ctx->pc = 0x2c344cu;
    SET_GPR_S32(ctx, 15, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 0)));
    // 0x2c3450: 0x1264821  addu        $t1, $t1, $a2
    ctx->pc = 0x2c3450u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 9), GPR_U32(ctx, 6)));
    // 0x2c3454: 0xad2e0078  sw          $t6, 0x78($t1)
    ctx->pc = 0x2c3454u;
    WRITE32(ADD32(GPR_U32(ctx, 9), 120), GPR_U32(ctx, 14));
    // 0x2c3458: 0x8f8987d8  lw          $t1, -0x7828($gp)
    ctx->pc = 0x2c3458u;
    SET_GPR_S32(ctx, 9, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c345c: 0xf702b  sltu        $t6, $zero, $t7
    ctx->pc = 0x2c345cu;
    SET_GPR_U64(ctx, 14, ((uint64_t)GPR_U64(ctx, 0) < (uint64_t)GPR_U64(ctx, 15)) ? 1 : 0);
    // 0x2c3460: 0x1264821  addu        $t1, $t1, $a2
    ctx->pc = 0x2c3460u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 9), GPR_U32(ctx, 6)));
    // 0x2c3464: 0x15e00006  bnez        $t7, . + 4 + (0x6 << 2)
    ctx->pc = 0x2C3464u;
    {
        const bool branch_taken_0x2c3464 = (GPR_U64(ctx, 15) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C3468u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3464u;
        // 0x2c3468: 0xa52e0076  sh          $t6, 0x76($t1) (Delay Slot)
        WRITE16(ADD32(GPR_U32(ctx, 9), 118), (uint16_t)GPR_U32(ctx, 14));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3464) {
            ctx->pc = 0x2C3480u;
            goto label_2c3480;
        }
    }
    ctx->pc = 0x2C346Cu;
    // 0x2c346c: 0x8f8987d8  lw          $t1, -0x7828($gp)
    ctx->pc = 0x2c346cu;
    SET_GPR_S32(ctx, 9, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3470: 0x1264821  addu        $t1, $t1, $a2
    ctx->pc = 0x2c3470u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 9), GPR_U32(ctx, 6)));
    // 0x2c3474: 0x1000000c  b           . + 4 + (0xC << 2)
    ctx->pc = 0x2C3474u;
    {
        const bool branch_taken_0x2c3474 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3478u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3474u;
        // 0x2c3478: 0xad2d007c  sw          $t5, 0x7C($t1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 9), 124), GPR_U32(ctx, 13));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3474) {
            ctx->pc = 0x2C34A8u;
            goto label_2c34a8;
        }
    }
    ctx->pc = 0x2C347Cu;
    // 0x2c347c: 0x0  nop
    ctx->pc = 0x2c347cu;
    // NOP
label_2c3480:
    // 0x2c3480: 0x15ec0005  bne         $t7, $t4, . + 4 + (0x5 << 2)
    ctx->pc = 0x2C3480u;
    {
        const bool branch_taken_0x2c3480 = (GPR_U64(ctx, 15) != GPR_U64(ctx, 12));
        if (branch_taken_0x2c3480) {
            ctx->pc = 0x2C3498u;
            goto label_2c3498;
        }
    }
    ctx->pc = 0x2C3488u;
    // 0x2c3488: 0x8f8987d8  lw          $t1, -0x7828($gp)
    ctx->pc = 0x2c3488u;
    SET_GPR_S32(ctx, 9, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c348c: 0x1264821  addu        $t1, $t1, $a2
    ctx->pc = 0x2c348cu;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 9), GPR_U32(ctx, 6)));
    // 0x2c3490: 0x10000005  b           . + 4 + (0x5 << 2)
    ctx->pc = 0x2C3490u;
    {
        const bool branch_taken_0x2c3490 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3494u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3490u;
        // 0x2c3494: 0xad2b007c  sw          $t3, 0x7C($t1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 9), 124), GPR_U32(ctx, 11));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3490) {
            ctx->pc = 0x2C34A8u;
            goto label_2c34a8;
        }
    }
    ctx->pc = 0x2C3498u;
label_2c3498:
    // 0x2c3498: 0x8f8987d8  lw          $t1, -0x7828($gp)
    ctx->pc = 0x2c3498u;
    SET_GPR_S32(ctx, 9, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c349c: 0x1264821  addu        $t1, $t1, $a2
    ctx->pc = 0x2c349cu;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 9), GPR_U32(ctx, 6)));
    // 0x2c34a0: 0xad2a007c  sw          $t2, 0x7C($t1)
    ctx->pc = 0x2c34a0u;
    WRITE32(ADD32(GPR_U32(ctx, 9), 124), GPR_U32(ctx, 10));
    // 0x2c34a4: 0x0  nop
    ctx->pc = 0x2c34a4u;
    // NOP
label_2c34a8:
    // 0x2c34a8: 0x24a50004  addiu       $a1, $a1, 0x4
    ctx->pc = 0x2c34a8u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4));
    // 0x2c34ac: 0x24840004  addiu       $a0, $a0, 0x4
    ctx->pc = 0x2c34acu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 4));
    // 0x2c34b0: 0x24e70001  addiu       $a3, $a3, 0x1
    ctx->pc = 0x2c34b0u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 1));
    // 0x2c34b4: 0x0  nop
    ctx->pc = 0x2c34b4u;
    // NOP
label_2c34b8:
    // 0x2c34b8: 0x28e10008  slti        $at, $a3, 0x8
    ctx->pc = 0x2c34b8u;
    SET_GPR_U64(ctx, 1, ((int64_t)GPR_S64(ctx, 7) < (int64_t)(int32_t)8) ? 1 : 0);
    // 0x2c34bc: 0x10200006  beqz        $at, . + 4 + (0x6 << 2)
    ctx->pc = 0x2C34BCu;
    {
        const bool branch_taken_0x2c34bc = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c34bc) {
            ctx->pc = 0x2C34D8u;
            goto label_2c34d8;
        }
    }
    ctx->pc = 0x2C34C4u;
    // 0x2c34c4: 0x25080001  addiu       $t0, $t0, 0x1
    ctx->pc = 0x2c34c4u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 8), 1));
    // 0x2c34c8: 0x29090080  slti        $t1, $t0, 0x80
    ctx->pc = 0x2c34c8u;
    SET_GPR_U64(ctx, 9, ((int64_t)GPR_S64(ctx, 8) < (int64_t)(int32_t)128) ? 1 : 0);
    // 0x2c34cc: 0x1520ffd6  bnez        $t1, . + 4 + (-0x2A << 2)
    ctx->pc = 0x2C34CCu;
    {
        const bool branch_taken_0x2c34cc = (GPR_U64(ctx, 9) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C34D0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C34CCu;
        // 0x2c34d0: 0x24c6000c  addiu       $a2, $a2, 0xC (Delay Slot)
        SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 12));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c34cc) {
            ctx->pc = 0x2C3428u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c3428;
        }
    }
    ctx->pc = 0x2C34D4u;
    // 0x2c34d4: 0x0  nop
    ctx->pc = 0x2c34d4u;
    // NOP
label_2c34d8:
    // 0x2c34d8: 0x3e00008  jr          $ra
    ctx->pc = 0x2C34D8u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C34DCu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C34D8u;
        // 0x2c34dc: 0x27bd0040  addiu       $sp, $sp, 0x40 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 64));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C34D8u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C34E0u;
}


// Function: sub_002C34E0
// Address: 0x2c34e0 - 0x2c3540
void sub_002C34E0_0x2c34e0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C34E0_0x2c34e0");
#endif

    switch (ctx->pc) {
        case 0x2c350cu: goto label_2c350c;
        case 0x2c3530u: goto label_2c3530;
        default: break;
    }

    ctx->pc = 0x2c34e0u;

    // 0x2c34e0: 0x27bdfff0  addiu       $sp, $sp, -0x10
    ctx->pc = 0x2c34e0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967280));
    // 0x2c34e4: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c34e4u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c34e8: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c34e8u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c34ec: 0x24040010  addiu       $a0, $zero, 0x10
    ctx->pc = 0x2c34ecu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 16));
    // 0x2c34f0: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c34f0u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c34f4: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c34f4u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c34f8: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c34f8u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c34fc: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c34fcu;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c3500: 0x24090020  addiu       $t1, $zero, 0x20
    ctx->pc = 0x2c3500u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 32));
    // 0x2c3504: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3504u;
    SET_GPR_U32(ctx, 31, 0x2C350Cu);
    ctx->pc = 0x2C3508u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3504u;
    // 0x2c3508: 0x254a26f0  addiu       $t2, $t2, 0x26F0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 9968));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3504u, 0x2C350Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C350Cu;
label_2c350c:
    // 0x2c350c: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c350cu;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3510: 0x24040010  addiu       $a0, $zero, 0x10
    ctx->pc = 0x2c3510u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 16));
    // 0x2c3514: 0x24050001  addiu       $a1, $zero, 0x1
    ctx->pc = 0x2c3514u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c3518: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3518u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c351c: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c351cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3520: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c3520u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c3524: 0x24090020  addiu       $t1, $zero, 0x20
    ctx->pc = 0x2c3524u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 32));
    // 0x2c3528: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3528u;
    SET_GPR_U32(ctx, 31, 0x2C3530u);
    ctx->pc = 0x2C352Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3528u;
    // 0x2c352c: 0x254a2690  addiu       $t2, $t2, 0x2690 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 9872));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3528u, 0x2C3530u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3530u;
label_2c3530:
    // 0x2c3530: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c3530u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c3534: 0x3e00008  jr          $ra
    ctx->pc = 0x2C3534u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C3538u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3534u;
        // 0x2c3538: 0x27bd0010  addiu       $sp, $sp, 0x10 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C3534u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C353Cu;
    // 0x2c353c: 0x0  nop
    ctx->pc = 0x2c353cu;
    // NOP
    ctx->pc = 0x2c3540u;
}


// Function: sub_002C3540
// Address: 0x2c3540 - 0x2c35a0
void sub_002C3540_0x2c3540(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C3540_0x2c3540");
#endif

    switch (ctx->pc) {
        case 0x2c356cu: goto label_2c356c;
        case 0x2c3590u: goto label_2c3590;
        default: break;
    }

    ctx->pc = 0x2c3540u;

    // 0x2c3540: 0x27bdfff0  addiu       $sp, $sp, -0x10
    ctx->pc = 0x2c3540u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967280));
    // 0x2c3544: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3544u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3548: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c3548u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c354c: 0x2404000f  addiu       $a0, $zero, 0xF
    ctx->pc = 0x2c354cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 15));
    // 0x2c3550: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3550u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3554: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3554u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3558: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3558u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c355c: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c355cu;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c3560: 0x24090020  addiu       $t1, $zero, 0x20
    ctx->pc = 0x2c3560u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 32));
    // 0x2c3564: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3564u;
    SET_GPR_U32(ctx, 31, 0x2C356Cu);
    ctx->pc = 0x2C3568u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3564u;
    // 0x2c3568: 0x254a27b0  addiu       $t2, $t2, 0x27B0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 10160));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3564u, 0x2C356Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C356Cu;
label_2c356c:
    // 0x2c356c: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c356cu;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3570: 0x2404000f  addiu       $a0, $zero, 0xF
    ctx->pc = 0x2c3570u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 15));
    // 0x2c3574: 0x24050001  addiu       $a1, $zero, 0x1
    ctx->pc = 0x2c3574u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c3578: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3578u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c357c: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c357cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3580: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c3580u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c3584: 0x24090020  addiu       $t1, $zero, 0x20
    ctx->pc = 0x2c3584u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 32));
    // 0x2c3588: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3588u;
    SET_GPR_U32(ctx, 31, 0x2C3590u);
    ctx->pc = 0x2C358Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3588u;
    // 0x2c358c: 0x254a2750  addiu       $t2, $t2, 0x2750 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 10064));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3588u, 0x2C3590u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3590u;
label_2c3590:
    // 0x2c3590: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c3590u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c3594: 0x3e00008  jr          $ra
    ctx->pc = 0x2C3594u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C3598u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3594u;
        // 0x2c3598: 0x27bd0010  addiu       $sp, $sp, 0x10 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C3594u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C359Cu;
    // 0x2c359c: 0x0  nop
    ctx->pc = 0x2c359cu;
    // NOP
    ctx->pc = 0x2c35a0u;
}


// Function: sub_002C35A0
// Address: 0x2c35a0 - 0x2c36a0
void sub_002C35A0_0x2c35a0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C35A0_0x2c35a0");
#endif

    switch (ctx->pc) {
        case 0x2c3604u: goto label_2c3604;
        case 0x2c3618u: goto label_2c3618;
        case 0x2c3624u: goto label_2c3624;
        case 0x2c363cu: goto label_2c363c;
        case 0x2c3650u: goto label_2c3650;
        case 0x2c365cu: goto label_2c365c;
        case 0x2c3668u: goto label_2c3668;
        case 0x2c3670u: goto label_2c3670;
        default: break;
    }

    ctx->pc = 0x2c35a0u;

    // 0x2c35a0: 0x27bdffa0  addiu       $sp, $sp, -0x60
    ctx->pc = 0x2c35a0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967200));
    // 0x2c35a4: 0x44860000  mtc1        $a2, $f0
    ctx->pc = 0x2c35a4u;
    { uint32_t bits = GPR_U32(ctx, 6); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c35a8: 0xffbf0050  sd          $ra, 0x50($sp)
    ctx->pc = 0x2c35a8u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 80), GPR_U64(ctx, 31));
    // 0x2c35ac: 0x46800320  cvt.s.w     $f12, $f0
    ctx->pc = 0x2c35acu;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[12] = FPU_CVT_S_W(tmp); }
    // 0x2c35b0: 0x7fb40040  sq          $s4, 0x40($sp)
    ctx->pc = 0x2c35b0u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 64), GPR_VEC(ctx, 20));
    // 0x2c35b4: 0x7fb30030  sq          $s3, 0x30($sp)
    ctx->pc = 0x2c35b4u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 48), GPR_VEC(ctx, 19));
    // 0x2c35b8: 0x80a02d  daddu       $s4, $a0, $zero
    ctx->pc = 0x2c35b8u;
    SET_GPR_U64(ctx, 20, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c35bc: 0x7fb20020  sq          $s2, 0x20($sp)
    ctx->pc = 0x2c35bcu;
    WRITE128(ADD32(GPR_U32(ctx, 29), 32), GPR_VEC(ctx, 18));
    // 0x2c35c0: 0xa0982d  daddu       $s3, $a1, $zero
    ctx->pc = 0x2c35c0u;
    SET_GPR_U64(ctx, 19, (uint64_t)GPR_U64(ctx, 5) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c35c4: 0x7fb10010  sq          $s1, 0x10($sp)
    ctx->pc = 0x2c35c4u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 16), GPR_VEC(ctx, 17));
    // 0x2c35c8: 0x120902d  daddu       $s2, $t1, $zero
    ctx->pc = 0x2c35c8u;
    SET_GPR_U64(ctx, 18, (uint64_t)GPR_U64(ctx, 9) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c35cc: 0x140882d  daddu       $s1, $t2, $zero
    ctx->pc = 0x2c35ccu;
    SET_GPR_U64(ctx, 17, (uint64_t)GPR_U64(ctx, 10) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c35d0: 0x240476c2  addiu       $a0, $zero, 0x76C2
    ctx->pc = 0x2c35d0u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 30402));
    // 0x2c35d4: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c35d4u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c35d8: 0x2406ffff  addiu       $a2, $zero, -0x1
    ctx->pc = 0x2c35d8u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967295));
    // 0x2c35dc: 0x44870000  mtc1        $a3, $f0
    ctx->pc = 0x2c35dcu;
    { uint32_t bits = GPR_U32(ctx, 7); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c35e0: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c35e0u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c35e4: 0x46800360  cvt.s.w     $f13, $f0
    ctx->pc = 0x2c35e4u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[13] = FPU_CVT_S_W(tmp); }
    // 0x2c35e8: 0x143c3c  dsll32      $a3, $s4, 16
    ctx->pc = 0x2c35e8u;
    SET_GPR_U64(ctx, 7, GPR_U64(ctx, 20) << (32 + 16));
    // 0x2c35ec: 0x73c3f  dsra32      $a3, $a3, 16
    ctx->pc = 0x2c35ecu;
    SET_GPR_S64(ctx, 7, GPR_S64(ctx, 7) >> (32 + 16));
    // 0x2c35f0: 0x44880000  mtc1        $t0, $f0
    ctx->pc = 0x2c35f0u;
    { uint32_t bits = GPR_U32(ctx, 8); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c35f4: 0x0  nop
    ctx->pc = 0x2c35f4u;
    // NOP
    // 0x2c35f8: 0x468003a0  cvt.s.w     $f14, $f0
    ctx->pc = 0x2c35f8u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[0], sizeof(tmp)); ctx->f[14] = FPU_CVT_S_W(tmp); }
    // 0x2c35fc: 0xc0738b4  jal         func_1CE2D0
    ctx->pc = 0x2C35FCu;
    SET_GPR_U32(ctx, 31, 0x2C3604u);
    ctx->pc = 0x2C3600u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C35FCu;
    // 0x2c3600: 0x2408001d  addiu       $t0, $zero, 0x1D (Delay Slot)
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 29));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CE2D0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE2D0u, 0x2C35FCu, 0x2C3604u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3604u;
label_2c3604:
    // 0x2c3604: 0x40802d  daddu       $s0, $v0, $zero
    ctx->pc = 0x2c3604u;
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3608: 0x260302d  daddu       $a2, $s3, $zero
    ctx->pc = 0x2c3608u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 19) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c360c: 0x200202d  daddu       $a0, $s0, $zero
    ctx->pc = 0x2c360cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3610: 0xc049448  jal         func_125120
    ctx->pc = 0x2C3610u;
    SET_GPR_U32(ctx, 31, 0x2C3618u);
    ctx->pc = 0x2C3614u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3610u;
    // 0x2c3614: 0x280282d  daddu       $a1, $s4, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 20) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x125120u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x125120u, 0x2C3610u, 0x2C3618u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3618u;
label_2c3618:
    // 0x2c3618: 0x8e0400bc  lw          $a0, 0xBC($s0)
    ctx->pc = 0x2c3618u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 188)));
    // 0x2c361c: 0xc098358  jal         func_260D60
    ctx->pc = 0x2C361Cu;
    SET_GPR_U32(ctx, 31, 0x2C3624u);
    ctx->pc = 0x2C3620u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C361Cu;
    // 0x2c3620: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x260D60u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x260D60u, 0x2C361Cu, 0x2C3624u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3624u;
label_2c3624:
    // 0x2c3624: 0x2a82000f  slti        $v0, $s4, 0xF
    ctx->pc = 0x2c3624u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 20) < (int64_t)(int32_t)15) ? 1 : 0);
    // 0x2c3628: 0x14400004  bnez        $v0, . + 4 + (0x4 << 2)
    ctx->pc = 0x2C3628u;
    {
        const bool branch_taken_0x2c3628 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c3628) {
            ctx->pc = 0x2C363Cu;
            goto label_2c363c;
        }
    }
    ctx->pc = 0x2C3630u;
    // 0x2c3630: 0x200202d  daddu       $a0, $s0, $zero
    ctx->pc = 0x2c3630u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3634: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C3634u;
    SET_GPR_U32(ctx, 31, 0x2C363Cu);
    ctx->pc = 0x2C3638u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3634u;
    // 0x2c3638: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C3634u, 0x2C363Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C363Cu;
label_2c363c:
    // 0x2c363c: 0x6420008  bltzl       $s2, . + 4 + (0x8 << 2)
    ctx->pc = 0x2C363Cu;
    {
        const bool branch_taken_0x2c363c = (GPR_S64(ctx, 18) < 0);
        if (branch_taken_0x2c363c) {
            ctx->pc = 0x2C3640u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C363Cu;
            // 0x2c3640: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
            SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3660u;
            goto label_2c3660;
        }
    }
    ctx->pc = 0x2C3644u;
    // 0x2c3644: 0x200202d  daddu       $a0, $s0, $zero
    ctx->pc = 0x2c3644u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3648: 0xc0732f4  jal         func_1CCBD0
    ctx->pc = 0x2C3648u;
    SET_GPR_U32(ctx, 31, 0x2C3650u);
    ctx->pc = 0x2C364Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3648u;
    // 0x2c364c: 0x240282d  daddu       $a1, $s2, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBD0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBD0u, 0x2C3648u, 0x2C3650u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3650u;
label_2c3650:
    // 0x2c3650: 0x240282d  daddu       $a1, $s2, $zero
    ctx->pc = 0x2c3650u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3654: 0xc073320  jal         func_1CCC80
    ctx->pc = 0x2C3654u;
    SET_GPR_U32(ctx, 31, 0x2C365Cu);
    ctx->pc = 0x2C3658u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3654u;
    // 0x2c3658: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCC80u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCC80u, 0x2C3654u, 0x2C365Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C365Cu;
label_2c365c:
    // 0x2c365c: 0x200202d  daddu       $a0, $s0, $zero
    ctx->pc = 0x2c365cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
label_2c3660:
    // 0x2c3660: 0xc0733f4  jal         func_1CCFD0
    ctx->pc = 0x2C3660u;
    SET_GPR_U32(ctx, 31, 0x2C3668u);
    ctx->pc = 0x2C3664u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3660u;
    // 0x2c3664: 0x24050001  addiu       $a1, $zero, 0x1 (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCFD0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCFD0u, 0x2C3660u, 0x2C3668u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3668u;
label_2c3668:
    // 0x2c3668: 0xc048dc4  jal         func_123710
    ctx->pc = 0x2C3668u;
    SET_GPR_U32(ctx, 31, 0x2C3670u);
    ctx->pc = 0x2C366Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3668u;
    // 0x2c366c: 0xae1100d4  sw          $s1, 0xD4($s0) (Delay Slot)
    WRITE32(ADD32(GPR_U32(ctx, 16), 212), GPR_U32(ctx, 17));
    ctx->in_delay_slot = false;
    ctx->pc = 0x123710u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x123710u, 0x2C3668u, 0x2C3670u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3670u;
label_2c3670:
    // 0x2c3670: 0xae0200e0  sw          $v0, 0xE0($s0)
    ctx->pc = 0x2c3670u;
    WRITE32(ADD32(GPR_U32(ctx, 16), 224), GPR_U32(ctx, 2));
    // 0x2c3674: 0x200102d  daddu       $v0, $s0, $zero
    ctx->pc = 0x2c3674u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3678: 0xdfbf0050  ld          $ra, 0x50($sp)
    ctx->pc = 0x2c3678u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 80)));
    // 0x2c367c: 0x7bb40040  lq          $s4, 0x40($sp)
    ctx->pc = 0x2c367cu;
    SET_GPR_VEC(ctx, 20, READ128(ADD32(GPR_U32(ctx, 29), 64)));
    // 0x2c3680: 0x7bb30030  lq          $s3, 0x30($sp)
    ctx->pc = 0x2c3680u;
    SET_GPR_VEC(ctx, 19, READ128(ADD32(GPR_U32(ctx, 29), 48)));
    // 0x2c3684: 0x7bb20020  lq          $s2, 0x20($sp)
    ctx->pc = 0x2c3684u;
    SET_GPR_VEC(ctx, 18, READ128(ADD32(GPR_U32(ctx, 29), 32)));
    // 0x2c3688: 0x7bb10010  lq          $s1, 0x10($sp)
    ctx->pc = 0x2c3688u;
    SET_GPR_VEC(ctx, 17, READ128(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c368c: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c368cu;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c3690: 0x3e00008  jr          $ra
    ctx->pc = 0x2C3690u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C3694u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3690u;
        // 0x2c3694: 0x27bd0060  addiu       $sp, $sp, 0x60 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 96));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C3690u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C3698u;
    // 0x2c3698: 0x0  nop
    ctx->pc = 0x2c3698u;
    // NOP
    // 0x2c369c: 0x0  nop
    ctx->pc = 0x2c369cu;
    // NOP
    ctx->pc = 0x2c36a0u;
}


// Function: sub_002C36A0
// Address: 0x2c36a0 - 0x2c3770
void sub_002C36A0_0x2c36a0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C36A0_0x2c36a0");
#endif

    switch (ctx->pc) {
        case 0x2c36b0u: goto label_2c36b0;
        case 0x2c3744u: goto label_2c3744;
        default: break;
    }

    ctx->pc = 0x2c36a0u;

    // 0x2c36a0: 0x27bdffd0  addiu       $sp, $sp, -0x30
    ctx->pc = 0x2c36a0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967248));
    // 0x2c36a4: 0xffbf0010  sd          $ra, 0x10($sp)
    ctx->pc = 0x2c36a4u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 16), GPR_U64(ctx, 31));
    // 0x2c36a8: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c36a8u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c36ac: 0x802d  daddu       $s0, $zero, $zero
    ctx->pc = 0x2c36acu;
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
label_2c36b0:
    // 0x2c36b0: 0x1600000f  bnez        $s0, . + 4 + (0xF << 2)
    ctx->pc = 0x2C36B0u;
    {
        const bool branch_taken_0x2c36b0 = (GPR_U64(ctx, 16) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c36b0) {
            ctx->pc = 0x2C36F0u;
            goto label_2c36f0;
        }
    }
    ctx->pc = 0x2C36B8u;
    // 0x2c36b8: 0x8f8487d8  lw          $a0, -0x7828($gp)
    ctx->pc = 0x2c36b8u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c36bc: 0x3c0242e0  lui         $v0, 0x42E0
    ctx->pc = 0x2c36bcu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17120 << 16));
    // 0x2c36c0: 0xafa00020  sw          $zero, 0x20($sp)
    ctx->pc = 0x2c36c0u;
    WRITE32(ADD32(GPR_U32(ctx, 29), 32), GPR_U32(ctx, 0));
    // 0x2c36c4: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c36c4u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c36c8: 0x3c034420  lui         $v1, 0x4420
    ctx->pc = 0x2c36c8u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17440 << 16));
    // 0x2c36cc: 0xc4810070  lwc1        $f1, 0x70($a0)
    ctx->pc = 0x2c36ccu;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 4), 112)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c36d0: 0x46800860  cvt.s.w     $f1, $f1
    ctx->pc = 0x2c36d0u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[1], sizeof(tmp)); ctx->f[1] = FPU_CVT_S_W(tmp); }
    // 0x2c36d4: 0xafa30028  sw          $v1, 0x28($sp)
    ctx->pc = 0x2c36d4u;
    WRITE32(ADD32(GPR_U32(ctx, 29), 40), GPR_U32(ctx, 3));
    // 0x2c36d8: 0x46010001  sub.s       $f0, $f0, $f1
    ctx->pc = 0x2c36d8u;
    ctx->f[0] = FPU_SUB_S(ctx->f[0], ctx->f[1]);
    // 0x2c36dc: 0xe7a0002c  swc1        $f0, 0x2C($sp)
    ctx->pc = 0x2c36dcu;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 44), bits); }
    // 0x2c36e0: 0x46000807  neg.s       $f0, $f1
    ctx->pc = 0x2c36e0u;
    ctx->f[0] = FPU_NEG_S(ctx->f[1]);
    // 0x2c36e4: 0x10000010  b           . + 4 + (0x10 << 2)
    ctx->pc = 0x2C36E4u;
    {
        const bool branch_taken_0x2c36e4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C36E8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C36E4u;
        // 0x2c36e8: 0xe7a00024  swc1        $f0, 0x24($sp) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 36), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c36e4) {
            ctx->pc = 0x2C3728u;
            goto label_2c3728;
        }
    }
    ctx->pc = 0x2C36ECu;
    // 0x2c36ec: 0x0  nop
    ctx->pc = 0x2c36ecu;
    // NOP
label_2c36f0:
    // 0x2c36f0: 0x8f8487d8  lw          $a0, -0x7828($gp)
    ctx->pc = 0x2c36f0u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c36f4: 0xafa00020  sw          $zero, 0x20($sp)
    ctx->pc = 0x2c36f4u;
    WRITE32(ADD32(GPR_U32(ctx, 29), 32), GPR_U32(ctx, 0));
    // 0x2c36f8: 0x3c0243b8  lui         $v0, 0x43B8
    ctx->pc = 0x2c36f8u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17336 << 16));
    // 0x2c36fc: 0x44820800  mtc1        $v0, $f1
    ctx->pc = 0x2c36fcu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c3700: 0x3c034420  lui         $v1, 0x4420
    ctx->pc = 0x2c3700u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)17440 << 16));
    // 0x2c3704: 0xc4820070  lwc1        $f2, 0x70($a0)
    ctx->pc = 0x2c3704u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 4), 112)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[2] = f; }
    // 0x2c3708: 0x3c0242e0  lui         $v0, 0x42E0
    ctx->pc = 0x2c3708u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17120 << 16));
    // 0x2c370c: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c370cu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3710: 0x468010a0  cvt.s.w     $f2, $f2
    ctx->pc = 0x2c3710u;
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[2], sizeof(tmp)); ctx->f[2] = FPU_CVT_S_W(tmp); }
    // 0x2c3714: 0xafa30028  sw          $v1, 0x28($sp)
    ctx->pc = 0x2c3714u;
    WRITE32(ADD32(GPR_U32(ctx, 29), 40), GPR_U32(ctx, 3));
    // 0x2c3718: 0x46020840  add.s       $f1, $f1, $f2
    ctx->pc = 0x2c3718u;
    ctx->f[1] = FPU_ADD_S(ctx->f[1], ctx->f[2]);
    // 0x2c371c: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c371cu;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3720: 0xe7a10024  swc1        $f1, 0x24($sp)
    ctx->pc = 0x2c3720u;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 36), bits); }
    // 0x2c3724: 0xe7a0002c  swc1        $f0, 0x2C($sp)
    ctx->pc = 0x2c3724u;
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 29), 44), bits); }
label_2c3728:
    // 0x2c3728: 0x3c02461c  lui         $v0, 0x461C
    ctx->pc = 0x2c3728u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17948 << 16));
    // 0x2c372c: 0x34424000  ori         $v0, $v0, 0x4000
    ctx->pc = 0x2c372cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)16384);
    // 0x2c3730: 0x27a40020  addiu       $a0, $sp, 0x20
    ctx->pc = 0x2c3730u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
    // 0x2c3734: 0x44826000  mtc1        $v0, $f12
    ctx->pc = 0x2c3734u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[12], &bits, sizeof(bits)); }
    // 0x2c3738: 0x3c05ff00  lui         $a1, 0xFF00
    ctx->pc = 0x2c3738u;
    SET_GPR_S32(ctx, 5, (int32_t)((uint32_t)65280 << 16));
    // 0x2c373c: 0xc098250  jal         func_260940
    ctx->pc = 0x2C373Cu;
    SET_GPR_U32(ctx, 31, 0x2C3744u);
    ctx->pc = 0x2C3740u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C373Cu;
    // 0x2c3740: 0x24060010  addiu       $a2, $zero, 0x10 (Delay Slot)
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 16));
    ctx->in_delay_slot = false;
    ctx->pc = 0x260940u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x260940u, 0x2C373Cu, 0x2C3744u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3744u;
label_2c3744:
    // 0x2c3744: 0x26100001  addiu       $s0, $s0, 0x1
    ctx->pc = 0x2c3744u;
    SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 16), 1));
    // 0x2c3748: 0x2a030002  slti        $v1, $s0, 0x2
    ctx->pc = 0x2c3748u;
    SET_GPR_U64(ctx, 3, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)2) ? 1 : 0);
    // 0x2c374c: 0x1460ffd8  bnez        $v1, . + 4 + (-0x28 << 2)
    ctx->pc = 0x2C374Cu;
    {
        const bool branch_taken_0x2c374c = (GPR_U64(ctx, 3) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c374c) {
            ctx->pc = 0x2C36B0u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c36b0;
        }
    }
    ctx->pc = 0x2C3754u;
    // 0x2c3754: 0xdfbf0010  ld          $ra, 0x10($sp)
    ctx->pc = 0x2c3754u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c3758: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c3758u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c375c: 0x3e00008  jr          $ra
    ctx->pc = 0x2C375Cu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C3760u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C375Cu;
        // 0x2c3760: 0x27bd0030  addiu       $sp, $sp, 0x30 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 48));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C375Cu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C3764u;
    // 0x2c3764: 0x0  nop
    ctx->pc = 0x2c3764u;
    // NOP
    // 0x2c3768: 0x0  nop
    ctx->pc = 0x2c3768u;
    // NOP
    // 0x2c376c: 0x0  nop
    ctx->pc = 0x2c376cu;
    // NOP
    ctx->pc = 0x2c3770u;
}


// Function: sub_002C3770
// Address: 0x2c3770 - 0x2c4440
void sub_002C3770_0x2c3770(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C3770_0x2c3770");
#endif

    switch (ctx->pc) {
        case 0x2c39dcu: goto label_2c39dc;
        case 0x2c39fcu: goto label_2c39fc;
        case 0x2c3a08u: goto label_2c3a08;
        case 0x2c3a10u: goto label_2c3a10;
        case 0x2c3a30u: goto label_2c3a30;
        case 0x2c3a3cu: goto label_2c3a3c;
        case 0x2c3a44u: goto label_2c3a44;
        case 0x2c3a7cu: goto label_2c3a7c;
        case 0x2c3aa0u: goto label_2c3aa0;
        case 0x2c3aa8u: goto label_2c3aa8;
        case 0x2c3ab0u: goto label_2c3ab0;
        case 0x2c3ab8u: goto label_2c3ab8;
        case 0x2c3adcu: goto label_2c3adc;
        case 0x2c3ae4u: goto label_2c3ae4;
        case 0x2c3b1cu: goto label_2c3b1c;
        case 0x2c3b38u: goto label_2c3b38;
        case 0x2c3b40u: goto label_2c3b40;
        case 0x2c3b48u: goto label_2c3b48;
        case 0x2c3b50u: goto label_2c3b50;
        case 0x2c3b58u: goto label_2c3b58;
        case 0x2c3b90u: goto label_2c3b90;
        case 0x2c3bacu: goto label_2c3bac;
        case 0x2c3bb4u: goto label_2c3bb4;
        case 0x2c3bbcu: goto label_2c3bbc;
        case 0x2c3bdcu: goto label_2c3bdc;
        case 0x2c3be4u: goto label_2c3be4;
        case 0x2c3becu: goto label_2c3bec;
        case 0x2c3c2cu: goto label_2c3c2c;
        case 0x2c3c48u: goto label_2c3c48;
        case 0x2c3c50u: goto label_2c3c50;
        case 0x2c3c58u: goto label_2c3c58;
        case 0x2c3c60u: goto label_2c3c60;
        case 0x2c3c68u: goto label_2c3c68;
        case 0x2c3ca0u: goto label_2c3ca0;
        case 0x2c3cbcu: goto label_2c3cbc;
        case 0x2c3cc4u: goto label_2c3cc4;
        case 0x2c3cccu: goto label_2c3ccc;
        case 0x2c3d04u: goto label_2c3d04;
        case 0x2c3d20u: goto label_2c3d20;
        case 0x2c3d28u: goto label_2c3d28;
        case 0x2c3d30u: goto label_2c3d30;
        case 0x2c3d50u: goto label_2c3d50;
        case 0x2c3d58u: goto label_2c3d58;
        case 0x2c3d60u: goto label_2c3d60;
        case 0x2c3d68u: goto label_2c3d68;
        case 0x2c3da0u: goto label_2c3da0;
        case 0x2c3dbcu: goto label_2c3dbc;
        case 0x2c3dc4u: goto label_2c3dc4;
        case 0x2c3dccu: goto label_2c3dcc;
        case 0x2c3dd4u: goto label_2c3dd4;
        case 0x2c3ddcu: goto label_2c3ddc;
        case 0x2c3e14u: goto label_2c3e14;
        case 0x2c3e30u: goto label_2c3e30;
        case 0x2c3e38u: goto label_2c3e38;
        case 0x2c3e58u: goto label_2c3e58;
        case 0x2c3e60u: goto label_2c3e60;
        case 0x2c3e68u: goto label_2c3e68;
        case 0x2c3e70u: goto label_2c3e70;
        case 0x2c3ea8u: goto label_2c3ea8;
        case 0x2c3ec4u: goto label_2c3ec4;
        case 0x2c3ee8u: goto label_2c3ee8;
        case 0x2c3ef0u: goto label_2c3ef0;
        case 0x2c3ef8u: goto label_2c3ef8;
        case 0x2c3f38u: goto label_2c3f38;
        case 0x2c3f54u: goto label_2c3f54;
        case 0x2c3f74u: goto label_2c3f74;
        case 0x2c3f7cu: goto label_2c3f7c;
        case 0x2c3f84u: goto label_2c3f84;
        case 0x2c3f8cu: goto label_2c3f8c;
        case 0x2c3f94u: goto label_2c3f94;
        case 0x2c3f9cu: goto label_2c3f9c;
        case 0x2c3fa4u: goto label_2c3fa4;
        case 0x2c3facu: goto label_2c3fac;
        case 0x2c3fe4u: goto label_2c3fe4;
        case 0x2c4000u: goto label_2c4000;
        case 0x2c4008u: goto label_2c4008;
        case 0x2c4048u: goto label_2c4048;
        case 0x2c4064u: goto label_2c4064;
        case 0x2c409cu: goto label_2c409c;
        case 0x2c40b8u: goto label_2c40b8;
        case 0x2c40c0u: goto label_2c40c0;
        case 0x2c40c8u: goto label_2c40c8;
        case 0x2c40d0u: goto label_2c40d0;
        case 0x2c40d8u: goto label_2c40d8;
        case 0x2c4110u: goto label_2c4110;
        case 0x2c4168u: goto label_2c4168;
        case 0x2c4184u: goto label_2c4184;
        case 0x2c418cu: goto label_2c418c;
        case 0x2c4194u: goto label_2c4194;
        case 0x2c419cu: goto label_2c419c;
        case 0x2c41a4u: goto label_2c41a4;
        case 0x2c41acu: goto label_2c41ac;
        case 0x2c41b4u: goto label_2c41b4;
        case 0x2c41d4u: goto label_2c41d4;
        case 0x2c41dcu: goto label_2c41dc;
        case 0x2c41e4u: goto label_2c41e4;
        case 0x2c41ecu: goto label_2c41ec;
        case 0x2c41f4u: goto label_2c41f4;
        case 0x2c41fcu: goto label_2c41fc;
        case 0x2c421cu: goto label_2c421c;
        case 0x2c4224u: goto label_2c4224;
        case 0x2c422cu: goto label_2c422c;
        case 0x2c4278u: goto label_2c4278;
        case 0x2c4298u: goto label_2c4298;
        case 0x2c42a0u: goto label_2c42a0;
        case 0x2c42c0u: goto label_2c42c0;
        case 0x2c42e4u: goto label_2c42e4;
        case 0x2c42ecu: goto label_2c42ec;
        case 0x2c430cu: goto label_2c430c;
        case 0x2c4314u: goto label_2c4314;
        case 0x2c4334u: goto label_2c4334;
        case 0x2c433cu: goto label_2c433c;
        case 0x2c4358u: goto label_2c4358;
        case 0x2c437cu: goto label_2c437c;
        case 0x2c4384u: goto label_2c4384;
        case 0x2c43d0u: goto label_2c43d0;
        default: break;
    }

    ctx->pc = 0x2c3770u;

    // 0x2c3770: 0x27bdffc0  addiu       $sp, $sp, -0x40
    ctx->pc = 0x2c3770u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967232));
    // 0x2c3774: 0xffbf0030  sd          $ra, 0x30($sp)
    ctx->pc = 0x2c3774u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 48), GPR_U64(ctx, 31));
    // 0x2c3778: 0x7fb20020  sq          $s2, 0x20($sp)
    ctx->pc = 0x2c3778u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 32), GPR_VEC(ctx, 18));
    // 0x2c377c: 0x7fb10010  sq          $s1, 0x10($sp)
    ctx->pc = 0x2c377cu;
    WRITE128(ADD32(GPR_U32(ctx, 29), 16), GPR_VEC(ctx, 17));
    // 0x2c3780: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c3780u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c3784: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3784u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3788: 0x8c650008  lw          $a1, 0x8($v1)
    ctx->pc = 0x2c3788u;
    SET_GPR_S32(ctx, 5, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 8)));
    // 0x2c378c: 0x8c62000c  lw          $v0, 0xC($v1)
    ctx->pc = 0x2c378cu;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 12)));
    // 0x2c3790: 0x14a002a6  bnez        $a1, . + 4 + (0x2A6 << 2)
    ctx->pc = 0x2C3790u;
    {
        const bool branch_taken_0x2c3790 = (GPR_U64(ctx, 5) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C3794u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3790u;
        // 0x2c3794: 0x902d  daddu       $s2, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 18, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3790) {
            ctx->pc = 0x2C422Cu;
            goto label_2c422c;
        }
    }
    ctx->pc = 0x2C3798u;
    // 0x2c3798: 0x24040122  addiu       $a0, $zero, 0x122
    ctx->pc = 0x2c3798u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 290));
    // 0x2c379c: 0x504402f7  beql        $v0, $a0, . + 4 + (0x2F7 << 2)
    ctx->pc = 0x2C379Cu;
    {
        const bool branch_taken_0x2c379c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c379c) {
            ctx->pc = 0x2C37A0u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C379Cu;
            // 0x2c37a0: 0x24120001  addiu       $s2, $zero, 0x1 (Delay Slot)
            SET_GPR_S32(ctx, 18, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C37A4u;
    // 0x2c37a4: 0x240400ff  addiu       $a0, $zero, 0xFF
    ctx->pc = 0x2c37a4u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 255));
    // 0x2c37a8: 0x50440294  beql        $v0, $a0, . + 4 + (0x294 << 2)
    ctx->pc = 0x2C37A8u;
    {
        const bool branch_taken_0x2c37a8 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c37a8) {
            ctx->pc = 0x2C37ACu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C37A8u;
            // 0x2c37ac: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C41FCu;
            goto label_2c41fc;
        }
    }
    ctx->pc = 0x2C37B0u;
    // 0x2c37b0: 0x240400fa  addiu       $a0, $zero, 0xFA
    ctx->pc = 0x2c37b0u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 250));
    // 0x2c37b4: 0x1044028d  beq         $v0, $a0, . + 4 + (0x28D << 2)
    ctx->pc = 0x2C37B4u;
    {
        const bool branch_taken_0x2c37b4 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c37b4) {
            ctx->pc = 0x2C41ECu;
            goto label_2c41ec;
        }
    }
    ctx->pc = 0x2C37BCu;
    // 0x2c37bc: 0x240400f0  addiu       $a0, $zero, 0xF0
    ctx->pc = 0x2c37bcu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 240));
    // 0x2c37c0: 0x10440286  beq         $v0, $a0, . + 4 + (0x286 << 2)
    ctx->pc = 0x2C37C0u;
    {
        const bool branch_taken_0x2c37c0 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c37c0) {
            ctx->pc = 0x2C41DCu;
            goto label_2c41dc;
        }
    }
    ctx->pc = 0x2C37C8u;
    // 0x2c37c8: 0x240400e6  addiu       $a0, $zero, 0xE6
    ctx->pc = 0x2c37c8u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 230));
    // 0x2c37cc: 0x10440283  beq         $v0, $a0, . + 4 + (0x283 << 2)
    ctx->pc = 0x2C37CCu;
    {
        const bool branch_taken_0x2c37cc = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c37cc) {
            ctx->pc = 0x2C41DCu;
            goto label_2c41dc;
        }
    }
    ctx->pc = 0x2C37D4u;
    // 0x2c37d4: 0x240400e1  addiu       $a0, $zero, 0xE1
    ctx->pc = 0x2c37d4u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 225));
    // 0x2c37d8: 0x50440276  beql        $v0, $a0, . + 4 + (0x276 << 2)
    ctx->pc = 0x2C37D8u;
    {
        const bool branch_taken_0x2c37d8 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c37d8) {
            ctx->pc = 0x2C37DCu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C37D8u;
            // 0x2c37dc: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C41B4u;
            goto label_2c41b4;
        }
    }
    ctx->pc = 0x2C37E0u;
    // 0x2c37e0: 0x240400dc  addiu       $a0, $zero, 0xDC
    ctx->pc = 0x2c37e0u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 220));
    // 0x2c37e4: 0x1044026f  beq         $v0, $a0, . + 4 + (0x26F << 2)
    ctx->pc = 0x2C37E4u;
    {
        const bool branch_taken_0x2c37e4 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c37e4) {
            ctx->pc = 0x2C41A4u;
            goto label_2c41a4;
        }
    }
    ctx->pc = 0x2C37ECu;
    // 0x2c37ec: 0x240400cd  addiu       $a0, $zero, 0xCD
    ctx->pc = 0x2c37ecu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 205));
    // 0x2c37f0: 0x10440268  beq         $v0, $a0, . + 4 + (0x268 << 2)
    ctx->pc = 0x2C37F0u;
    {
        const bool branch_taken_0x2c37f0 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c37f0) {
            ctx->pc = 0x2C4194u;
            goto label_2c4194;
        }
    }
    ctx->pc = 0x2C37F8u;
    // 0x2c37f8: 0x240400ca  addiu       $a0, $zero, 0xCA
    ctx->pc = 0x2c37f8u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 202));
    // 0x2c37fc: 0x10440261  beq         $v0, $a0, . + 4 + (0x261 << 2)
    ctx->pc = 0x2C37FCu;
    {
        const bool branch_taken_0x2c37fc = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c37fc) {
            ctx->pc = 0x2C4184u;
            goto label_2c4184;
        }
    }
    ctx->pc = 0x2C3804u;
    // 0x2c3804: 0x240400c8  addiu       $a0, $zero, 0xC8
    ctx->pc = 0x2c3804u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 200));
    // 0x2c3808: 0x50440233  beql        $v0, $a0, . + 4 + (0x233 << 2)
    ctx->pc = 0x2C3808u;
    {
        const bool branch_taken_0x2c3808 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3808) {
            ctx->pc = 0x2C380Cu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C3808u;
            // 0x2c380c: 0x3c0246ea  lui         $v0, 0x46EA (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C40D8u;
            goto label_2c40d8;
        }
    }
    ctx->pc = 0x2C3810u;
    // 0x2c3810: 0x240400c4  addiu       $a0, $zero, 0xC4
    ctx->pc = 0x2c3810u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 196));
    // 0x2c3814: 0x1044022c  beq         $v0, $a0, . + 4 + (0x22C << 2)
    ctx->pc = 0x2C3814u;
    {
        const bool branch_taken_0x2c3814 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3814) {
            ctx->pc = 0x2C40C8u;
            goto label_2c40c8;
        }
    }
    ctx->pc = 0x2C381Cu;
    // 0x2c381c: 0x240400be  addiu       $a0, $zero, 0xBE
    ctx->pc = 0x2c381cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 190));
    // 0x2c3820: 0x10440225  beq         $v0, $a0, . + 4 + (0x225 << 2)
    ctx->pc = 0x2C3820u;
    {
        const bool branch_taken_0x2c3820 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3820) {
            ctx->pc = 0x2C40B8u;
            goto label_2c40b8;
        }
    }
    ctx->pc = 0x2C3828u;
    // 0x2c3828: 0x240400b9  addiu       $a0, $zero, 0xB9
    ctx->pc = 0x2c3828u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 185));
    // 0x2c382c: 0x5044020d  beql        $v0, $a0, . + 4 + (0x20D << 2)
    ctx->pc = 0x2C382Cu;
    {
        const bool branch_taken_0x2c382c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c382c) {
            ctx->pc = 0x2C3830u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C382Cu;
            // 0x2c3830: 0x3c0246ea  lui         $v0, 0x46EA (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C4064u;
            goto label_2c4064;
        }
    }
    ctx->pc = 0x2C3834u;
    // 0x2c3834: 0x240400aa  addiu       $a0, $zero, 0xAA
    ctx->pc = 0x2c3834u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 170));
    // 0x2c3838: 0x104401f1  beq         $v0, $a0, . + 4 + (0x1F1 << 2)
    ctx->pc = 0x2C3838u;
    {
        const bool branch_taken_0x2c3838 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3838) {
            ctx->pc = 0x2C4000u;
            goto label_2c4000;
        }
    }
    ctx->pc = 0x2C3840u;
    // 0x2c3840: 0x2404009b  addiu       $a0, $zero, 0x9B
    ctx->pc = 0x2c3840u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 155));
    // 0x2c3844: 0x504401d9  beql        $v0, $a0, . + 4 + (0x1D9 << 2)
    ctx->pc = 0x2C3844u;
    {
        const bool branch_taken_0x2c3844 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3844) {
            ctx->pc = 0x2C3848u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C3844u;
            // 0x2c3848: 0x3c0246ea  lui         $v0, 0x46EA (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3FACu;
            goto label_2c3fac;
        }
    }
    ctx->pc = 0x2C384Cu;
    // 0x2c384c: 0x2404009a  addiu       $a0, $zero, 0x9A
    ctx->pc = 0x2c384cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 154));
    // 0x2c3850: 0x104401d2  beq         $v0, $a0, . + 4 + (0x1D2 << 2)
    ctx->pc = 0x2C3850u;
    {
        const bool branch_taken_0x2c3850 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3850) {
            ctx->pc = 0x2C3F9Cu;
            goto label_2c3f9c;
        }
    }
    ctx->pc = 0x2C3858u;
    // 0x2c3858: 0x24040099  addiu       $a0, $zero, 0x99
    ctx->pc = 0x2c3858u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 153));
    // 0x2c385c: 0x104401cb  beq         $v0, $a0, . + 4 + (0x1CB << 2)
    ctx->pc = 0x2C385Cu;
    {
        const bool branch_taken_0x2c385c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c385c) {
            ctx->pc = 0x2C3F8Cu;
            goto label_2c3f8c;
        }
    }
    ctx->pc = 0x2C3864u;
    // 0x2c3864: 0x24040094  addiu       $a0, $zero, 0x94
    ctx->pc = 0x2c3864u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 148));
    // 0x2c3868: 0x104401c4  beq         $v0, $a0, . + 4 + (0x1C4 << 2)
    ctx->pc = 0x2C3868u;
    {
        const bool branch_taken_0x2c3868 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3868) {
            ctx->pc = 0x2C3F7Cu;
            goto label_2c3f7c;
        }
    }
    ctx->pc = 0x2C3870u;
    // 0x2c3870: 0x2404008e  addiu       $a0, $zero, 0x8E
    ctx->pc = 0x2c3870u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 142));
    // 0x2c3874: 0x504401b7  beql        $v0, $a0, . + 4 + (0x1B7 << 2)
    ctx->pc = 0x2C3874u;
    {
        const bool branch_taken_0x2c3874 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3874) {
            ctx->pc = 0x2C3878u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C3874u;
            // 0x2c3878: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3F54u;
            goto label_2c3f54;
        }
    }
    ctx->pc = 0x2C387Cu;
    // 0x2c387c: 0x2404008c  addiu       $a0, $zero, 0x8C
    ctx->pc = 0x2c387cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 140));
    // 0x2c3880: 0x1044019b  beq         $v0, $a0, . + 4 + (0x19B << 2)
    ctx->pc = 0x2C3880u;
    {
        const bool branch_taken_0x2c3880 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3880) {
            ctx->pc = 0x2C3EF0u;
            goto label_2c3ef0;
        }
    }
    ctx->pc = 0x2C3888u;
    // 0x2c3888: 0x24040086  addiu       $a0, $zero, 0x86
    ctx->pc = 0x2c3888u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 134));
    // 0x2c388c: 0x1044018d  beq         $v0, $a0, . + 4 + (0x18D << 2)
    ctx->pc = 0x2C388Cu;
    {
        const bool branch_taken_0x2c388c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c388c) {
            ctx->pc = 0x2C3EC4u;
            goto label_2c3ec4;
        }
    }
    ctx->pc = 0x2C3894u;
    // 0x2c3894: 0x24040083  addiu       $a0, $zero, 0x83
    ctx->pc = 0x2c3894u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 131));
    // 0x2c3898: 0x1044018a  beq         $v0, $a0, . + 4 + (0x18A << 2)
    ctx->pc = 0x2C3898u;
    {
        const bool branch_taken_0x2c3898 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3898) {
            ctx->pc = 0x2C3EC4u;
            goto label_2c3ec4;
        }
    }
    ctx->pc = 0x2C38A0u;
    // 0x2c38a0: 0x2404007d  addiu       $a0, $zero, 0x7D
    ctx->pc = 0x2c38a0u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 125));
    // 0x2c38a4: 0x50440172  beql        $v0, $a0, . + 4 + (0x172 << 2)
    ctx->pc = 0x2C38A4u;
    {
        const bool branch_taken_0x2c38a4 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c38a4) {
            ctx->pc = 0x2C38A8u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C38A4u;
            // 0x2c38a8: 0x3c0246ea  lui         $v0, 0x46EA (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3E70u;
            goto label_2c3e70;
        }
    }
    ctx->pc = 0x2C38ACu;
    // 0x2c38ac: 0x24040078  addiu       $a0, $zero, 0x78
    ctx->pc = 0x2c38acu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 120));
    // 0x2c38b0: 0x1044016b  beq         $v0, $a0, . + 4 + (0x16B << 2)
    ctx->pc = 0x2C38B0u;
    {
        const bool branch_taken_0x2c38b0 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c38b0) {
            ctx->pc = 0x2C3E60u;
            goto label_2c3e60;
        }
    }
    ctx->pc = 0x2C38B8u;
    // 0x2c38b8: 0x24040074  addiu       $a0, $zero, 0x74
    ctx->pc = 0x2c38b8u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 116));
    // 0x2c38bc: 0x5044015e  beql        $v0, $a0, . + 4 + (0x15E << 2)
    ctx->pc = 0x2C38BCu;
    {
        const bool branch_taken_0x2c38bc = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c38bc) {
            ctx->pc = 0x2C38C0u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C38BCu;
            // 0x2c38c0: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3E38u;
            goto label_2c3e38;
        }
    }
    ctx->pc = 0x2C38C4u;
    // 0x2c38c4: 0x2404006e  addiu       $a0, $zero, 0x6E
    ctx->pc = 0x2c38c4u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 110));
    // 0x2c38c8: 0x50440144  beql        $v0, $a0, . + 4 + (0x144 << 2)
    ctx->pc = 0x2C38C8u;
    {
        const bool branch_taken_0x2c38c8 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c38c8) {
            ctx->pc = 0x2C38CCu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C38C8u;
            // 0x2c38cc: 0x3c0246ea  lui         $v0, 0x46EA (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3DDCu;
            goto label_2c3ddc;
        }
    }
    ctx->pc = 0x2C38D0u;
    // 0x2c38d0: 0x24040069  addiu       $a0, $zero, 0x69
    ctx->pc = 0x2c38d0u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 105));
    // 0x2c38d4: 0x1044013d  beq         $v0, $a0, . + 4 + (0x13D << 2)
    ctx->pc = 0x2C38D4u;
    {
        const bool branch_taken_0x2c38d4 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c38d4) {
            ctx->pc = 0x2C3DCCu;
            goto label_2c3dcc;
        }
    }
    ctx->pc = 0x2C38DCu;
    // 0x2c38dc: 0x24040064  addiu       $a0, $zero, 0x64
    ctx->pc = 0x2c38dcu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 100));
    // 0x2c38e0: 0x10440136  beq         $v0, $a0, . + 4 + (0x136 << 2)
    ctx->pc = 0x2C38E0u;
    {
        const bool branch_taken_0x2c38e0 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c38e0) {
            ctx->pc = 0x2C3DBCu;
            goto label_2c3dbc;
        }
    }
    ctx->pc = 0x2C38E8u;
    // 0x2c38e8: 0x2404005f  addiu       $a0, $zero, 0x5F
    ctx->pc = 0x2c38e8u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 95));
    // 0x2c38ec: 0x5044011e  beql        $v0, $a0, . + 4 + (0x11E << 2)
    ctx->pc = 0x2C38ECu;
    {
        const bool branch_taken_0x2c38ec = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c38ec) {
            ctx->pc = 0x2C38F0u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C38ECu;
            // 0x2c38f0: 0x3c0246ea  lui         $v0, 0x46EA (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3D68u;
            goto label_2c3d68;
        }
    }
    ctx->pc = 0x2C38F4u;
    // 0x2c38f4: 0x2404005a  addiu       $a0, $zero, 0x5A
    ctx->pc = 0x2c38f4u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 90));
    // 0x2c38f8: 0x10440117  beq         $v0, $a0, . + 4 + (0x117 << 2)
    ctx->pc = 0x2C38F8u;
    {
        const bool branch_taken_0x2c38f8 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c38f8) {
            ctx->pc = 0x2C3D58u;
            goto label_2c3d58;
        }
    }
    ctx->pc = 0x2C3900u;
    // 0x2c3900: 0x24040058  addiu       $a0, $zero, 0x58
    ctx->pc = 0x2c3900u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 88));
    // 0x2c3904: 0x5044010a  beql        $v0, $a0, . + 4 + (0x10A << 2)
    ctx->pc = 0x2C3904u;
    {
        const bool branch_taken_0x2c3904 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3904) {
            ctx->pc = 0x2C3908u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C3904u;
            // 0x2c3908: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3D30u;
            goto label_2c3d30;
        }
    }
    ctx->pc = 0x2C390Cu;
    // 0x2c390c: 0x24040053  addiu       $a0, $zero, 0x53
    ctx->pc = 0x2c390cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 83));
    // 0x2c3910: 0x10440103  beq         $v0, $a0, . + 4 + (0x103 << 2)
    ctx->pc = 0x2C3910u;
    {
        const bool branch_taken_0x2c3910 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3910) {
            ctx->pc = 0x2C3D20u;
            goto label_2c3d20;
        }
    }
    ctx->pc = 0x2C3918u;
    // 0x2c3918: 0x24040050  addiu       $a0, $zero, 0x50
    ctx->pc = 0x2c3918u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 80));
    // 0x2c391c: 0x504400eb  beql        $v0, $a0, . + 4 + (0xEB << 2)
    ctx->pc = 0x2C391Cu;
    {
        const bool branch_taken_0x2c391c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c391c) {
            ctx->pc = 0x2C3920u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C391Cu;
            // 0x2c3920: 0x3c0246ea  lui         $v0, 0x46EA (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3CCCu;
            goto label_2c3ccc;
        }
    }
    ctx->pc = 0x2C3924u;
    // 0x2c3924: 0x24040046  addiu       $a0, $zero, 0x46
    ctx->pc = 0x2c3924u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 70));
    // 0x2c3928: 0x104400e4  beq         $v0, $a0, . + 4 + (0xE4 << 2)
    ctx->pc = 0x2C3928u;
    {
        const bool branch_taken_0x2c3928 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3928) {
            ctx->pc = 0x2C3CBCu;
            goto label_2c3cbc;
        }
    }
    ctx->pc = 0x2C3930u;
    // 0x2c3930: 0x24040041  addiu       $a0, $zero, 0x41
    ctx->pc = 0x2c3930u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 65));
    // 0x2c3934: 0x504400cc  beql        $v0, $a0, . + 4 + (0xCC << 2)
    ctx->pc = 0x2C3934u;
    {
        const bool branch_taken_0x2c3934 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3934) {
            ctx->pc = 0x2C3938u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C3934u;
            // 0x2c3938: 0x3c0246ea  lui         $v0, 0x46EA (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3C68u;
            goto label_2c3c68;
        }
    }
    ctx->pc = 0x2C393Cu;
    // 0x2c393c: 0x2404003c  addiu       $a0, $zero, 0x3C
    ctx->pc = 0x2c393cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 60));
    // 0x2c3940: 0x104400c5  beq         $v0, $a0, . + 4 + (0xC5 << 2)
    ctx->pc = 0x2C3940u;
    {
        const bool branch_taken_0x2c3940 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3940) {
            ctx->pc = 0x2C3C58u;
            goto label_2c3c58;
        }
    }
    ctx->pc = 0x2C3948u;
    // 0x2c3948: 0x24040037  addiu       $a0, $zero, 0x37
    ctx->pc = 0x2c3948u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 55));
    // 0x2c394c: 0x104400be  beq         $v0, $a0, . + 4 + (0xBE << 2)
    ctx->pc = 0x2C394Cu;
    {
        const bool branch_taken_0x2c394c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c394c) {
            ctx->pc = 0x2C3C48u;
            goto label_2c3c48;
        }
    }
    ctx->pc = 0x2C3954u;
    // 0x2c3954: 0x24040032  addiu       $a0, $zero, 0x32
    ctx->pc = 0x2c3954u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 50));
    // 0x2c3958: 0x104400a2  beq         $v0, $a0, . + 4 + (0xA2 << 2)
    ctx->pc = 0x2C3958u;
    {
        const bool branch_taken_0x2c3958 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3958) {
            ctx->pc = 0x2C3BE4u;
            goto label_2c3be4;
        }
    }
    ctx->pc = 0x2C3960u;
    // 0x2c3960: 0x24040030  addiu       $a0, $zero, 0x30
    ctx->pc = 0x2c3960u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 48));
    // 0x2c3964: 0x50440095  beql        $v0, $a0, . + 4 + (0x95 << 2)
    ctx->pc = 0x2C3964u;
    {
        const bool branch_taken_0x2c3964 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3964) {
            ctx->pc = 0x2C3968u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C3964u;
            // 0x2c3968: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3BBCu;
            goto label_2c3bbc;
        }
    }
    ctx->pc = 0x2C396Cu;
    // 0x2c396c: 0x24040024  addiu       $a0, $zero, 0x24
    ctx->pc = 0x2c396cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 36));
    // 0x2c3970: 0x1044008e  beq         $v0, $a0, . + 4 + (0x8E << 2)
    ctx->pc = 0x2C3970u;
    {
        const bool branch_taken_0x2c3970 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3970) {
            ctx->pc = 0x2C3BACu;
            goto label_2c3bac;
        }
    }
    ctx->pc = 0x2C3978u;
    // 0x2c3978: 0x24040023  addiu       $a0, $zero, 0x23
    ctx->pc = 0x2c3978u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 35));
    // 0x2c397c: 0x50440076  beql        $v0, $a0, . + 4 + (0x76 << 2)
    ctx->pc = 0x2C397Cu;
    {
        const bool branch_taken_0x2c397c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c397c) {
            ctx->pc = 0x2C3980u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C397Cu;
            // 0x2c3980: 0x3c0246ea  lui         $v0, 0x46EA (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3B58u;
            goto label_2c3b58;
        }
    }
    ctx->pc = 0x2C3984u;
    // 0x2c3984: 0x2404001e  addiu       $a0, $zero, 0x1E
    ctx->pc = 0x2c3984u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 30));
    // 0x2c3988: 0x1044006f  beq         $v0, $a0, . + 4 + (0x6F << 2)
    ctx->pc = 0x2C3988u;
    {
        const bool branch_taken_0x2c3988 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3988) {
            ctx->pc = 0x2C3B48u;
            goto label_2c3b48;
        }
    }
    ctx->pc = 0x2C3990u;
    // 0x2c3990: 0x24040019  addiu       $a0, $zero, 0x19
    ctx->pc = 0x2c3990u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 25));
    // 0x2c3994: 0x10440068  beq         $v0, $a0, . + 4 + (0x68 << 2)
    ctx->pc = 0x2C3994u;
    {
        const bool branch_taken_0x2c3994 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c3994) {
            ctx->pc = 0x2C3B38u;
            goto label_2c3b38;
        }
    }
    ctx->pc = 0x2C399Cu;
    // 0x2c399c: 0x24040014  addiu       $a0, $zero, 0x14
    ctx->pc = 0x2c399cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 20));
    // 0x2c39a0: 0x50440050  beql        $v0, $a0, . + 4 + (0x50 << 2)
    ctx->pc = 0x2C39A0u;
    {
        const bool branch_taken_0x2c39a0 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c39a0) {
            ctx->pc = 0x2C39A4u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C39A0u;
            // 0x2c39a4: 0x3c0246ea  lui         $v0, 0x46EA (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3AE4u;
            goto label_2c3ae4;
        }
    }
    ctx->pc = 0x2C39A8u;
    // 0x2c39a8: 0x2404000a  addiu       $a0, $zero, 0xA
    ctx->pc = 0x2c39a8u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 10));
    // 0x2c39ac: 0x10440040  beq         $v0, $a0, . + 4 + (0x40 << 2)
    ctx->pc = 0x2C39ACu;
    {
        const bool branch_taken_0x2c39ac = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c39ac) {
            ctx->pc = 0x2C3AB0u;
            goto label_2c3ab0;
        }
    }
    ctx->pc = 0x2C39B4u;
    // 0x2c39b4: 0x24040005  addiu       $a0, $zero, 0x5
    ctx->pc = 0x2c39b4u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 5));
    // 0x2c39b8: 0x50440022  beql        $v0, $a0, . + 4 + (0x22 << 2)
    ctx->pc = 0x2C39B8u;
    {
        const bool branch_taken_0x2c39b8 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c39b8) {
            ctx->pc = 0x2C39BCu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C39B8u;
            // 0x2c39bc: 0x3c0246ea  lui         $v0, 0x46EA (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3A44u;
            goto label_2c3a44;
        }
    }
    ctx->pc = 0x2C39C0u;
    // 0x2c39c0: 0x24030002  addiu       $v1, $zero, 0x2
    ctx->pc = 0x2c39c0u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 2));
    // 0x2c39c4: 0x50430012  beql        $v0, $v1, . + 4 + (0x12 << 2)
    ctx->pc = 0x2C39C4u;
    {
        const bool branch_taken_0x2c39c4 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 3));
        if (branch_taken_0x2c39c4) {
            ctx->pc = 0x2C39C8u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C39C4u;
            // 0x2c39c8: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C3A10u;
            goto label_2c3a10;
        }
    }
    ctx->pc = 0x2C39CCu;
    // 0x2c39cc: 0x50400003  beql        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C39CCu;
    {
        const bool branch_taken_0x2c39cc = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c39cc) {
            ctx->pc = 0x2C39D0u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C39CCu;
            // 0x2c39d0: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C39DCu;
            goto label_2c39dc;
        }
    }
    ctx->pc = 0x2C39D4u;
    // 0x2c39d4: 0x1000026a  b           . + 4 + (0x26A << 2)
    ctx->pc = 0x2C39D4u;
    {
        const bool branch_taken_0x2c39d4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C39D8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C39D4u;
        // 0x2c39d8: 0x882d  daddu       $s1, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 17, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c39d4) {
            ctx->pc = 0x2C4380u;
            goto label_2c4380;
        }
    }
    ctx->pc = 0x2C39DCu;
label_2c39dc:
    // 0x2c39dc: 0x24040016  addiu       $a0, $zero, 0x16
    ctx->pc = 0x2c39dcu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 22));
    // 0x2c39e0: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c39e0u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c39e4: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c39e4u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c39e8: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c39e8u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c39ec: 0x24083a98  addiu       $t0, $zero, 0x3A98
    ctx->pc = 0x2c39ecu;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 15000));
    // 0x2c39f0: 0x24090025  addiu       $t1, $zero, 0x25
    ctx->pc = 0x2c39f0u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 37));
    // 0x2c39f4: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C39F4u;
    SET_GPR_U32(ctx, 31, 0x2C39FCu);
    ctx->pc = 0x2C39F8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C39F4u;
    // 0x2c39f8: 0x254a1ec0  addiu       $t2, $t2, 0x1EC0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 7872));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C39F4u, 0x2C39FCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C39FCu;
label_2c39fc:
    // 0x2c39fc: 0x40202d  daddu       $a0, $v0, $zero
    ctx->pc = 0x2c39fcu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3a00: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C3A00u;
    SET_GPR_U32(ctx, 31, 0x2C3A08u);
    ctx->pc = 0x2C3A04u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3A00u;
    // 0x2c3a04: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C3A00u, 0x2C3A08u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3A08u;
label_2c3a08:
    // 0x2c3a08: 0x1000025c  b           . + 4 + (0x25C << 2)
    ctx->pc = 0x2C3A08u;
    {
        const bool branch_taken_0x2c3a08 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3a08) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3A10u;
label_2c3a10:
    // 0x2c3a10: 0x2404001a  addiu       $a0, $zero, 0x1A
    ctx->pc = 0x2c3a10u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 26));
    // 0x2c3a14: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3a14u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3a18: 0x240600c0  addiu       $a2, $zero, 0xC0
    ctx->pc = 0x2c3a18u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 192));
    // 0x2c3a1c: 0x240700e0  addiu       $a3, $zero, 0xE0
    ctx->pc = 0x2c3a1cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 224));
    // 0x2c3a20: 0x24083a98  addiu       $t0, $zero, 0x3A98
    ctx->pc = 0x2c3a20u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 15000));
    // 0x2c3a24: 0x24090027  addiu       $t1, $zero, 0x27
    ctx->pc = 0x2c3a24u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 39));
    // 0x2c3a28: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3A28u;
    SET_GPR_U32(ctx, 31, 0x2C3A30u);
    ctx->pc = 0x2C3A2Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3A28u;
    // 0x2c3a2c: 0x254a3170  addiu       $t2, $t2, 0x3170 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 12656));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3A28u, 0x2C3A30u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3A30u;
label_2c3a30:
    // 0x2c3a30: 0x40202d  daddu       $a0, $v0, $zero
    ctx->pc = 0x2c3a30u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3a34: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C3A34u;
    SET_GPR_U32(ctx, 31, 0x2C3A3Cu);
    ctx->pc = 0x2C3A38u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3A34u;
    // 0x2c3a38: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C3A34u, 0x2C3A3Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3A3Cu;
label_2c3a3c:
    // 0x2c3a3c: 0x1000024f  b           . + 4 + (0x24F << 2)
    ctx->pc = 0x2C3A3Cu;
    {
        const bool branch_taken_0x2c3a3c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3a3c) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3A44u;
label_2c3a44:
    // 0x2c3a44: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3a44u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3a48: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c3a48u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c3a4c: 0x202d  daddu       $a0, $zero, $zero
    ctx->pc = 0x2c3a4cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3a50: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3a50u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3a54: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3a54u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3a58: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3a58u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3a5c: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3a5cu;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3a60: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3a60u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3a64: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c3a64u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3a68: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c3a68u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3a6c: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c3a6cu;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c3a70: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c3a70u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c3a74: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3A74u;
    SET_GPR_U32(ctx, 31, 0x2C3A7Cu);
    ctx->pc = 0x2C3A78u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3A74u;
    // 0x2c3a78: 0x254a2f90  addiu       $t2, $t2, 0x2F90 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 12176));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3A74u, 0x2C3A7Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3A7Cu;
label_2c3a7c:
    // 0x2c3a7c: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3a7cu;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3a80: 0x40202d  daddu       $a0, $v0, $zero
    ctx->pc = 0x2c3a80u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3a84: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c3a84u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c3a88: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3a88u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3a8c: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3a8cu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3a90: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3a90u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3a94: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c3a94u;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c3a98: 0xc0732ec  jal         func_1CCBB0
    ctx->pc = 0x2C3A98u;
    SET_GPR_U32(ctx, 31, 0x2C3AA0u);
    ctx->pc = 0x2C3A9Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3A98u;
    // 0x2c3a9c: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CCBB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CCBB0u, 0x2C3A98u, 0x2C3AA0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3AA0u;
label_2c3aa0:
    // 0x2c3aa0: 0xc0b0ccc  jal         func_2C3330
    ctx->pc = 0x2C3AA0u;
    SET_GPR_U32(ctx, 31, 0x2C3AA8u);
    ctx->pc = 0x2C3330u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3330u, 0x2C3AA0u, 0x2C3AA8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3AA8u;
label_2c3aa8:
    // 0x2c3aa8: 0x10000234  b           . + 4 + (0x234 << 2)
    ctx->pc = 0x2C3AA8u;
    {
        const bool branch_taken_0x2c3aa8 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3aa8) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3AB0u;
label_2c3ab0:
    // 0x2c3ab0: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C3AB0u;
    SET_GPR_U32(ctx, 31, 0x2C3AB8u);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C3AB0u, 0x2C3AB8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3AB8u;
label_2c3ab8:
    // 0x2c3ab8: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3ab8u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3abc: 0x24040013  addiu       $a0, $zero, 0x13
    ctx->pc = 0x2c3abcu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 19));
    // 0x2c3ac0: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3ac0u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3ac4: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3ac4u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3ac8: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3ac8u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3acc: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c3accu;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c3ad0: 0x24090026  addiu       $t1, $zero, 0x26
    ctx->pc = 0x2c3ad0u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 38));
    // 0x2c3ad4: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3AD4u;
    SET_GPR_U32(ctx, 31, 0x2C3ADCu);
    ctx->pc = 0x2C3AD8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3AD4u;
    // 0x2c3ad8: 0x254a2430  addiu       $t2, $t2, 0x2430 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 9264));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3AD4u, 0x2C3ADCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3ADCu;
label_2c3adc:
    // 0x2c3adc: 0x10000227  b           . + 4 + (0x227 << 2)
    ctx->pc = 0x2C3ADCu;
    {
        const bool branch_taken_0x2c3adc = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3adc) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3AE4u;
label_2c3ae4:
    // 0x2c3ae4: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3ae4u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3ae8: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c3ae8u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c3aec: 0x24040001  addiu       $a0, $zero, 0x1
    ctx->pc = 0x2c3aecu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c3af0: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3af0u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3af4: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3af4u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3af8: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3af8u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3afc: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3afcu;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3b00: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3b00u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3b04: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c3b04u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3b08: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c3b08u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3b0c: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c3b0cu;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c3b10: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c3b10u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c3b14: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3B14u;
    SET_GPR_U32(ctx, 31, 0x2C3B1Cu);
    ctx->pc = 0x2C3B18u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3B14u;
    // 0x2c3b18: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3B14u, 0x2C3B1Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3B1Cu;
label_2c3b1c:
    // 0x2c3b1c: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3b1cu;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3b20: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c3b20u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c3b24: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3b24u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3b28: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3b28u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3b2c: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c3b2cu;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c3b30: 0x10000212  b           . + 4 + (0x212 << 2)
    ctx->pc = 0x2C3B30u;
    {
        const bool branch_taken_0x2c3b30 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3B34u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3B30u;
        // 0x2c3b34: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3b30) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3B38u;
label_2c3b38:
    // 0x2c3b38: 0xc0b0ccc  jal         func_2C3330
    ctx->pc = 0x2C3B38u;
    SET_GPR_U32(ctx, 31, 0x2C3B40u);
    ctx->pc = 0x2C3330u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3330u, 0x2C3B38u, 0x2C3B40u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3B40u;
label_2c3b40:
    // 0x2c3b40: 0x1000020e  b           . + 4 + (0x20E << 2)
    ctx->pc = 0x2C3B40u;
    {
        const bool branch_taken_0x2c3b40 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3b40) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3B48u;
label_2c3b48:
    // 0x2c3b48: 0xc0b0d50  jal         func_2C3540
    ctx->pc = 0x2C3B48u;
    SET_GPR_U32(ctx, 31, 0x2C3B50u);
    ctx->pc = 0x2C3540u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3540u, 0x2C3B48u, 0x2C3B50u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3B50u;
label_2c3b50:
    // 0x2c3b50: 0x1000020a  b           . + 4 + (0x20A << 2)
    ctx->pc = 0x2C3B50u;
    {
        const bool branch_taken_0x2c3b50 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3b50) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3B58u;
label_2c3b58:
    // 0x2c3b58: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3b58u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3b5c: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c3b5cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c3b60: 0x24040002  addiu       $a0, $zero, 0x2
    ctx->pc = 0x2c3b60u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 2));
    // 0x2c3b64: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3b64u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3b68: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3b68u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3b6c: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3b6cu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3b70: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3b70u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3b74: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3b74u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3b78: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c3b78u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3b7c: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c3b7cu;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3b80: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c3b80u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c3b84: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c3b84u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c3b88: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3B88u;
    SET_GPR_U32(ctx, 31, 0x2C3B90u);
    ctx->pc = 0x2C3B8Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3B88u;
    // 0x2c3b8c: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3B88u, 0x2C3B90u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3B90u;
label_2c3b90:
    // 0x2c3b90: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3b90u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3b94: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c3b94u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c3b98: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3b98u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3b9c: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3b9cu;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3ba0: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c3ba0u;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c3ba4: 0x100001f5  b           . + 4 + (0x1F5 << 2)
    ctx->pc = 0x2C3BA4u;
    {
        const bool branch_taken_0x2c3ba4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3BA8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3BA4u;
        // 0x2c3ba8: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3ba4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3BACu;
label_2c3bac:
    // 0x2c3bac: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C3BACu;
    SET_GPR_U32(ctx, 31, 0x2C3BB4u);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C3BACu, 0x2C3BB4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3BB4u;
label_2c3bb4:
    // 0x2c3bb4: 0x100001f1  b           . + 4 + (0x1F1 << 2)
    ctx->pc = 0x2C3BB4u;
    {
        const bool branch_taken_0x2c3bb4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3bb4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3BBCu;
label_2c3bbc:
    // 0x2c3bbc: 0x24040014  addiu       $a0, $zero, 0x14
    ctx->pc = 0x2c3bbcu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 20));
    // 0x2c3bc0: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3bc0u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3bc4: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3bc4u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3bc8: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3bc8u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3bcc: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c3bccu;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c3bd0: 0x24090026  addiu       $t1, $zero, 0x26
    ctx->pc = 0x2c3bd0u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 38));
    // 0x2c3bd4: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3BD4u;
    SET_GPR_U32(ctx, 31, 0x2C3BDCu);
    ctx->pc = 0x2C3BD8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3BD4u;
    // 0x2c3bd8: 0x254a2390  addiu       $t2, $t2, 0x2390 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 9104));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3BD4u, 0x2C3BDCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3BDCu;
label_2c3bdc:
    // 0x2c3bdc: 0x100001e7  b           . + 4 + (0x1E7 << 2)
    ctx->pc = 0x2C3BDCu;
    {
        const bool branch_taken_0x2c3bdc = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3bdc) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3BE4u;
label_2c3be4:
    // 0x2c3be4: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C3BE4u;
    SET_GPR_U32(ctx, 31, 0x2C3BECu);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C3BE4u, 0x2C3BECu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3BECu;
label_2c3bec:
    // 0x2c3bec: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3becu;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3bf0: 0x3c0246ea  lui         $v0, 0x46EA
    ctx->pc = 0x2c3bf0u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
    // 0x2c3bf4: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c3bf4u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c3bf8: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3bf8u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3bfc: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3bfcu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3c00: 0x24040003  addiu       $a0, $zero, 0x3
    ctx->pc = 0x2c3c00u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 3));
    // 0x2c3c04: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3c04u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3c08: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3c08u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3c0c: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3c0cu;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3c10: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3c10u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3c14: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c3c14u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3c18: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c3c18u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3c1c: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c3c1cu;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c3c20: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c3c20u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c3c24: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3C24u;
    SET_GPR_U32(ctx, 31, 0x2C3C2Cu);
    ctx->pc = 0x2C3C28u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3C24u;
    // 0x2c3c28: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3C24u, 0x2C3C2Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3C2Cu;
label_2c3c2c:
    // 0x2c3c2c: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3c2cu;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3c30: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c3c30u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c3c34: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3c34u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3c38: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3c38u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3c3c: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c3c3cu;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c3c40: 0x100001ce  b           . + 4 + (0x1CE << 2)
    ctx->pc = 0x2C3C40u;
    {
        const bool branch_taken_0x2c3c40 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3C44u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3C40u;
        // 0x2c3c44: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3c40) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3C48u;
label_2c3c48:
    // 0x2c3c48: 0xc0b0ccc  jal         func_2C3330
    ctx->pc = 0x2C3C48u;
    SET_GPR_U32(ctx, 31, 0x2C3C50u);
    ctx->pc = 0x2C3330u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3330u, 0x2C3C48u, 0x2C3C50u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3C50u;
label_2c3c50:
    // 0x2c3c50: 0x100001ca  b           . + 4 + (0x1CA << 2)
    ctx->pc = 0x2C3C50u;
    {
        const bool branch_taken_0x2c3c50 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3c50) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3C58u;
label_2c3c58:
    // 0x2c3c58: 0xc0b0d50  jal         func_2C3540
    ctx->pc = 0x2C3C58u;
    SET_GPR_U32(ctx, 31, 0x2C3C60u);
    ctx->pc = 0x2C3540u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3540u, 0x2C3C58u, 0x2C3C60u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3C60u;
label_2c3c60:
    // 0x2c3c60: 0x100001c6  b           . + 4 + (0x1C6 << 2)
    ctx->pc = 0x2C3C60u;
    {
        const bool branch_taken_0x2c3c60 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3c60) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3C68u;
label_2c3c68:
    // 0x2c3c68: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3c68u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3c6c: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c3c6cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c3c70: 0x24040004  addiu       $a0, $zero, 0x4
    ctx->pc = 0x2c3c70u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 4));
    // 0x2c3c74: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3c74u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3c78: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3c78u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3c7c: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3c7cu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3c80: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3c80u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3c84: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3c84u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3c88: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c3c88u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3c8c: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c3c8cu;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3c90: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c3c90u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c3c94: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c3c94u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c3c98: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3C98u;
    SET_GPR_U32(ctx, 31, 0x2C3CA0u);
    ctx->pc = 0x2C3C9Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3C98u;
    // 0x2c3c9c: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3C98u, 0x2C3CA0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3CA0u;
label_2c3ca0:
    // 0x2c3ca0: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3ca0u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3ca4: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c3ca4u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c3ca8: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3ca8u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3cac: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3cacu;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3cb0: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c3cb0u;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c3cb4: 0x100001b1  b           . + 4 + (0x1B1 << 2)
    ctx->pc = 0x2C3CB4u;
    {
        const bool branch_taken_0x2c3cb4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3CB8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3CB4u;
        // 0x2c3cb8: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3cb4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3CBCu;
label_2c3cbc:
    // 0x2c3cbc: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C3CBCu;
    SET_GPR_U32(ctx, 31, 0x2C3CC4u);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C3CBCu, 0x2C3CC4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3CC4u;
label_2c3cc4:
    // 0x2c3cc4: 0x100001ad  b           . + 4 + (0x1AD << 2)
    ctx->pc = 0x2C3CC4u;
    {
        const bool branch_taken_0x2c3cc4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3cc4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3CCCu;
label_2c3ccc:
    // 0x2c3ccc: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3cccu;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3cd0: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c3cd0u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c3cd4: 0x24040005  addiu       $a0, $zero, 0x5
    ctx->pc = 0x2c3cd4u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 5));
    // 0x2c3cd8: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3cd8u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3cdc: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3cdcu;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3ce0: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3ce0u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3ce4: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3ce4u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3ce8: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3ce8u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3cec: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c3cecu;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3cf0: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c3cf0u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3cf4: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c3cf4u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c3cf8: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c3cf8u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c3cfc: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3CFCu;
    SET_GPR_U32(ctx, 31, 0x2C3D04u);
    ctx->pc = 0x2C3D00u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3CFCu;
    // 0x2c3d00: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3CFCu, 0x2C3D04u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3D04u;
label_2c3d04:
    // 0x2c3d04: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3d04u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3d08: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c3d08u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c3d0c: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3d0cu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3d10: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3d10u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3d14: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c3d14u;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c3d18: 0x10000198  b           . + 4 + (0x198 << 2)
    ctx->pc = 0x2C3D18u;
    {
        const bool branch_taken_0x2c3d18 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3D1Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3D18u;
        // 0x2c3d1c: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3d18) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3D20u;
label_2c3d20:
    // 0x2c3d20: 0xc0b0ccc  jal         func_2C3330
    ctx->pc = 0x2C3D20u;
    SET_GPR_U32(ctx, 31, 0x2C3D28u);
    ctx->pc = 0x2C3330u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3330u, 0x2C3D20u, 0x2C3D28u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3D28u;
label_2c3d28:
    // 0x2c3d28: 0x10000194  b           . + 4 + (0x194 << 2)
    ctx->pc = 0x2C3D28u;
    {
        const bool branch_taken_0x2c3d28 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3d28) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3D30u;
label_2c3d30:
    // 0x2c3d30: 0x24040013  addiu       $a0, $zero, 0x13
    ctx->pc = 0x2c3d30u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 19));
    // 0x2c3d34: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3d34u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3d38: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3d38u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3d3c: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3d3cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3d40: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c3d40u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c3d44: 0x24090026  addiu       $t1, $zero, 0x26
    ctx->pc = 0x2c3d44u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 38));
    // 0x2c3d48: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3D48u;
    SET_GPR_U32(ctx, 31, 0x2C3D50u);
    ctx->pc = 0x2C3D4Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3D48u;
    // 0x2c3d4c: 0x254a2430  addiu       $t2, $t2, 0x2430 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 9264));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3D48u, 0x2C3D50u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3D50u;
label_2c3d50:
    // 0x2c3d50: 0x1000018a  b           . + 4 + (0x18A << 2)
    ctx->pc = 0x2C3D50u;
    {
        const bool branch_taken_0x2c3d50 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3d50) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3D58u;
label_2c3d58:
    // 0x2c3d58: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C3D58u;
    SET_GPR_U32(ctx, 31, 0x2C3D60u);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C3D58u, 0x2C3D60u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3D60u;
label_2c3d60:
    // 0x2c3d60: 0x10000186  b           . + 4 + (0x186 << 2)
    ctx->pc = 0x2C3D60u;
    {
        const bool branch_taken_0x2c3d60 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3d60) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3D68u;
label_2c3d68:
    // 0x2c3d68: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3d68u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3d6c: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c3d6cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c3d70: 0x24040006  addiu       $a0, $zero, 0x6
    ctx->pc = 0x2c3d70u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 6));
    // 0x2c3d74: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3d74u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3d78: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3d78u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3d7c: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3d7cu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3d80: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3d80u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3d84: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3d84u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3d88: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c3d88u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3d8c: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c3d8cu;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3d90: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c3d90u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c3d94: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c3d94u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c3d98: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3D98u;
    SET_GPR_U32(ctx, 31, 0x2C3DA0u);
    ctx->pc = 0x2C3D9Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3D98u;
    // 0x2c3d9c: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3D98u, 0x2C3DA0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3DA0u;
label_2c3da0:
    // 0x2c3da0: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3da0u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3da4: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c3da4u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c3da8: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3da8u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3dac: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3dacu;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3db0: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c3db0u;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c3db4: 0x10000171  b           . + 4 + (0x171 << 2)
    ctx->pc = 0x2C3DB4u;
    {
        const bool branch_taken_0x2c3db4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3DB8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3DB4u;
        // 0x2c3db8: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3db4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3DBCu;
label_2c3dbc:
    // 0x2c3dbc: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C3DBCu;
    SET_GPR_U32(ctx, 31, 0x2C3DC4u);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C3DBCu, 0x2C3DC4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3DC4u;
label_2c3dc4:
    // 0x2c3dc4: 0x1000016d  b           . + 4 + (0x16D << 2)
    ctx->pc = 0x2C3DC4u;
    {
        const bool branch_taken_0x2c3dc4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3dc4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3DCCu;
label_2c3dcc:
    // 0x2c3dcc: 0xc0b0ccc  jal         func_2C3330
    ctx->pc = 0x2C3DCCu;
    SET_GPR_U32(ctx, 31, 0x2C3DD4u);
    ctx->pc = 0x2C3330u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3330u, 0x2C3DCCu, 0x2C3DD4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3DD4u;
label_2c3dd4:
    // 0x2c3dd4: 0x10000169  b           . + 4 + (0x169 << 2)
    ctx->pc = 0x2C3DD4u;
    {
        const bool branch_taken_0x2c3dd4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3dd4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3DDCu;
label_2c3ddc:
    // 0x2c3ddc: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3ddcu;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3de0: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c3de0u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c3de4: 0x24040007  addiu       $a0, $zero, 0x7
    ctx->pc = 0x2c3de4u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 7));
    // 0x2c3de8: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3de8u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3dec: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3decu;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3df0: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3df0u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3df4: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3df4u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3df8: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3df8u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3dfc: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c3dfcu;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3e00: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c3e00u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3e04: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c3e04u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c3e08: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c3e08u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c3e0c: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3E0Cu;
    SET_GPR_U32(ctx, 31, 0x2C3E14u);
    ctx->pc = 0x2C3E10u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3E0Cu;
    // 0x2c3e10: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3E0Cu, 0x2C3E14u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3E14u;
label_2c3e14:
    // 0x2c3e14: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3e14u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3e18: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c3e18u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c3e1c: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3e1cu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3e20: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3e20u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3e24: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c3e24u;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c3e28: 0xc0b0d50  jal         func_2C3540
    ctx->pc = 0x2C3E28u;
    SET_GPR_U32(ctx, 31, 0x2C3E30u);
    ctx->pc = 0x2C3E2Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3E28u;
    // 0x2c3e2c: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
    { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C3540u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3540u, 0x2C3E28u, 0x2C3E30u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3E30u;
label_2c3e30:
    // 0x2c3e30: 0x10000152  b           . + 4 + (0x152 << 2)
    ctx->pc = 0x2C3E30u;
    {
        const bool branch_taken_0x2c3e30 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3e30) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3E38u;
label_2c3e38:
    // 0x2c3e38: 0x24040014  addiu       $a0, $zero, 0x14
    ctx->pc = 0x2c3e38u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 20));
    // 0x2c3e3c: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3e3cu;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3e40: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3e40u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3e44: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3e44u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3e48: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c3e48u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c3e4c: 0x24090026  addiu       $t1, $zero, 0x26
    ctx->pc = 0x2c3e4cu;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 38));
    // 0x2c3e50: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3E50u;
    SET_GPR_U32(ctx, 31, 0x2C3E58u);
    ctx->pc = 0x2C3E54u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3E50u;
    // 0x2c3e54: 0x254a2390  addiu       $t2, $t2, 0x2390 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 9104));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3E50u, 0x2C3E58u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3E58u;
label_2c3e58:
    // 0x2c3e58: 0x10000148  b           . + 4 + (0x148 << 2)
    ctx->pc = 0x2C3E58u;
    {
        const bool branch_taken_0x2c3e58 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3e58) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3E60u;
label_2c3e60:
    // 0x2c3e60: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C3E60u;
    SET_GPR_U32(ctx, 31, 0x2C3E68u);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C3E60u, 0x2C3E68u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3E68u;
label_2c3e68:
    // 0x2c3e68: 0x10000144  b           . + 4 + (0x144 << 2)
    ctx->pc = 0x2C3E68u;
    {
        const bool branch_taken_0x2c3e68 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3e68) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3E70u;
label_2c3e70:
    // 0x2c3e70: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3e70u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3e74: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c3e74u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c3e78: 0x24040008  addiu       $a0, $zero, 0x8
    ctx->pc = 0x2c3e78u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 8));
    // 0x2c3e7c: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3e7cu;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3e80: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3e80u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3e84: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3e84u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3e88: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3e88u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3e8c: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3e8cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3e90: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c3e90u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3e94: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c3e94u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3e98: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c3e98u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c3e9c: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c3e9cu;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c3ea0: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3EA0u;
    SET_GPR_U32(ctx, 31, 0x2C3EA8u);
    ctx->pc = 0x2C3EA4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3EA0u;
    // 0x2c3ea4: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3EA0u, 0x2C3EA8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3EA8u;
label_2c3ea8:
    // 0x2c3ea8: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3ea8u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3eac: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c3eacu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c3eb0: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3eb0u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3eb4: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3eb4u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3eb8: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c3eb8u;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c3ebc: 0x1000012f  b           . + 4 + (0x12F << 2)
    ctx->pc = 0x2C3EBCu;
    {
        const bool branch_taken_0x2c3ebc = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3EC0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3EBCu;
        // 0x2c3ec0: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3ebc) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3EC4u;
label_2c3ec4:
    // 0x2c3ec4: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3ec4u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3ec8: 0x24040012  addiu       $a0, $zero, 0x12
    ctx->pc = 0x2c3ec8u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 18));
    // 0x2c3ecc: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3eccu;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3ed0: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3ed0u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3ed4: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3ed4u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3ed8: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c3ed8u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c3edc: 0x24090026  addiu       $t1, $zero, 0x26
    ctx->pc = 0x2c3edcu;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 38));
    // 0x2c3ee0: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3EE0u;
    SET_GPR_U32(ctx, 31, 0x2C3EE8u);
    ctx->pc = 0x2C3EE4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3EE0u;
    // 0x2c3ee4: 0x254a24d0  addiu       $t2, $t2, 0x24D0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 9424));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3EE0u, 0x2C3EE8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3EE8u;
label_2c3ee8:
    // 0x2c3ee8: 0x10000124  b           . + 4 + (0x124 << 2)
    ctx->pc = 0x2C3EE8u;
    {
        const bool branch_taken_0x2c3ee8 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3ee8) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3EF0u;
label_2c3ef0:
    // 0x2c3ef0: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C3EF0u;
    SET_GPR_U32(ctx, 31, 0x2C3EF8u);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C3EF0u, 0x2C3EF8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3EF8u;
label_2c3ef8:
    // 0x2c3ef8: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3ef8u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3efc: 0x3c0246ea  lui         $v0, 0x46EA
    ctx->pc = 0x2c3efcu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
    // 0x2c3f00: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c3f00u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c3f04: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3f04u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3f08: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3f08u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3f0c: 0x24040009  addiu       $a0, $zero, 0x9
    ctx->pc = 0x2c3f0cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 9));
    // 0x2c3f10: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3f10u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3f14: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3f14u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3f18: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3f18u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3f1c: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3f1cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3f20: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c3f20u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3f24: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c3f24u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3f28: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c3f28u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c3f2c: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c3f2cu;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c3f30: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3F30u;
    SET_GPR_U32(ctx, 31, 0x2C3F38u);
    ctx->pc = 0x2C3F34u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3F30u;
    // 0x2c3f34: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3F30u, 0x2C3F38u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3F38u;
label_2c3f38:
    // 0x2c3f38: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3f38u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3f3c: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c3f3cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c3f40: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3f40u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3f44: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3f44u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3f48: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c3f48u;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c3f4c: 0x1000010b  b           . + 4 + (0x10B << 2)
    ctx->pc = 0x2C3F4Cu;
    {
        const bool branch_taken_0x2c3f4c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3F50u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3F4Cu;
        // 0x2c3f50: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3f4c) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3F54u;
label_2c3f54:
    // 0x2c3f54: 0x24040012  addiu       $a0, $zero, 0x12
    ctx->pc = 0x2c3f54u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 18));
    // 0x2c3f58: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3f58u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3f5c: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3f5cu;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3f60: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3f60u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3f64: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c3f64u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c3f68: 0x24090026  addiu       $t1, $zero, 0x26
    ctx->pc = 0x2c3f68u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 38));
    // 0x2c3f6c: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3F6Cu;
    SET_GPR_U32(ctx, 31, 0x2C3F74u);
    ctx->pc = 0x2C3F70u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3F6Cu;
    // 0x2c3f70: 0x254a24d0  addiu       $t2, $t2, 0x24D0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 9424));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3F6Cu, 0x2C3F74u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3F74u;
label_2c3f74:
    // 0x2c3f74: 0x10000101  b           . + 4 + (0x101 << 2)
    ctx->pc = 0x2C3F74u;
    {
        const bool branch_taken_0x2c3f74 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3f74) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3F7Cu;
label_2c3f7c:
    // 0x2c3f7c: 0xc0b0d50  jal         func_2C3540
    ctx->pc = 0x2C3F7Cu;
    SET_GPR_U32(ctx, 31, 0x2C3F84u);
    ctx->pc = 0x2C3540u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3540u, 0x2C3F7Cu, 0x2C3F84u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3F84u;
label_2c3f84:
    // 0x2c3f84: 0x100000fd  b           . + 4 + (0xFD << 2)
    ctx->pc = 0x2C3F84u;
    {
        const bool branch_taken_0x2c3f84 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3f84) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3F8Cu;
label_2c3f8c:
    // 0x2c3f8c: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C3F8Cu;
    SET_GPR_U32(ctx, 31, 0x2C3F94u);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C3F8Cu, 0x2C3F94u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3F94u;
label_2c3f94:
    // 0x2c3f94: 0x100000f9  b           . + 4 + (0xF9 << 2)
    ctx->pc = 0x2C3F94u;
    {
        const bool branch_taken_0x2c3f94 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3f94) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3F9Cu;
label_2c3f9c:
    // 0x2c3f9c: 0xc0b0ccc  jal         func_2C3330
    ctx->pc = 0x2C3F9Cu;
    SET_GPR_U32(ctx, 31, 0x2C3FA4u);
    ctx->pc = 0x2C3330u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3330u, 0x2C3F9Cu, 0x2C3FA4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3FA4u;
label_2c3fa4:
    // 0x2c3fa4: 0x100000f5  b           . + 4 + (0xF5 << 2)
    ctx->pc = 0x2C3FA4u;
    {
        const bool branch_taken_0x2c3fa4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c3fa4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C3FACu;
label_2c3fac:
    // 0x2c3fac: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c3facu;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c3fb0: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c3fb0u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c3fb4: 0x2404000a  addiu       $a0, $zero, 0xA
    ctx->pc = 0x2c3fb4u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 10));
    // 0x2c3fb8: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3fb8u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3fbc: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c3fbcu;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3fc0: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3fc0u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3fc4: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c3fc4u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3fc8: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c3fc8u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c3fcc: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c3fccu;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c3fd0: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c3fd0u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c3fd4: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c3fd4u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c3fd8: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c3fd8u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c3fdc: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C3FDCu;
    SET_GPR_U32(ctx, 31, 0x2C3FE4u);
    ctx->pc = 0x2C3FE0u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C3FDCu;
    // 0x2c3fe0: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C3FDCu, 0x2C3FE4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C3FE4u;
label_2c3fe4:
    // 0x2c3fe4: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c3fe4u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c3fe8: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c3fe8u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c3fec: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c3fecu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c3ff0: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c3ff0u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c3ff4: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c3ff4u;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c3ff8: 0x100000e0  b           . + 4 + (0xE0 << 2)
    ctx->pc = 0x2C3FF8u;
    {
        const bool branch_taken_0x2c3ff8 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C3FFCu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C3FF8u;
        // 0x2c3ffc: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c3ff8) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C4000u;
label_2c4000:
    // 0x2c4000: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C4000u;
    SET_GPR_U32(ctx, 31, 0x2C4008u);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C4000u, 0x2C4008u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4008u;
label_2c4008:
    // 0x2c4008: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c4008u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c400c: 0x3c0246ea  lui         $v0, 0x46EA
    ctx->pc = 0x2c400cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
    // 0x2c4010: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c4010u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c4014: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c4014u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c4018: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c4018u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c401c: 0x2404000b  addiu       $a0, $zero, 0xB
    ctx->pc = 0x2c401cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 11));
    // 0x2c4020: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c4020u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c4024: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c4024u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4028: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c4028u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c402c: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c402cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c4030: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c4030u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4034: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c4034u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c4038: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c4038u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c403c: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c403cu;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c4040: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C4040u;
    SET_GPR_U32(ctx, 31, 0x2C4048u);
    ctx->pc = 0x2C4044u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4040u;
    // 0x2c4044: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C4040u, 0x2C4048u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4048u;
label_2c4048:
    // 0x2c4048: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c4048u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c404c: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c404cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c4050: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c4050u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c4054: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c4054u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c4058: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c4058u;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c405c: 0x100000c7  b           . + 4 + (0xC7 << 2)
    ctx->pc = 0x2C405Cu;
    {
        const bool branch_taken_0x2c405c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C4060u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C405Cu;
        // 0x2c4060: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c405c) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C4064u;
label_2c4064:
    // 0x2c4064: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c4064u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c4068: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c4068u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c406c: 0x2404000c  addiu       $a0, $zero, 0xC
    ctx->pc = 0x2c406cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 12));
    // 0x2c4070: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c4070u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c4074: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c4074u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4078: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c4078u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c407c: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c407cu;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4080: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c4080u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c4084: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c4084u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4088: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c4088u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c408c: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c408cu;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c4090: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c4090u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c4094: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C4094u;
    SET_GPR_U32(ctx, 31, 0x2C409Cu);
    ctx->pc = 0x2C4098u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4094u;
    // 0x2c4098: 0x254a2de0  addiu       $t2, $t2, 0x2DE0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 11744));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C4094u, 0x2C409Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C409Cu;
label_2c409c:
    // 0x2c409c: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c409cu;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c40a0: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c40a0u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c40a4: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c40a4u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c40a8: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c40a8u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c40ac: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c40acu;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c40b0: 0x100000b2  b           . + 4 + (0xB2 << 2)
    ctx->pc = 0x2C40B0u;
    {
        const bool branch_taken_0x2c40b0 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C40B4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C40B0u;
        // 0x2c40b4: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c40b0) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C40B8u;
label_2c40b8:
    // 0x2c40b8: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C40B8u;
    SET_GPR_U32(ctx, 31, 0x2C40C0u);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C40B8u, 0x2C40C0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C40C0u;
label_2c40c0:
    // 0x2c40c0: 0x100000ae  b           . + 4 + (0xAE << 2)
    ctx->pc = 0x2C40C0u;
    {
        const bool branch_taken_0x2c40c0 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c40c0) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C40C8u;
label_2c40c8:
    // 0x2c40c8: 0xc0b0d50  jal         func_2C3540
    ctx->pc = 0x2C40C8u;
    SET_GPR_U32(ctx, 31, 0x2C40D0u);
    ctx->pc = 0x2C3540u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3540u, 0x2C40C8u, 0x2C40D0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C40D0u;
label_2c40d0:
    // 0x2c40d0: 0x100000aa  b           . + 4 + (0xAA << 2)
    ctx->pc = 0x2C40D0u;
    {
        const bool branch_taken_0x2c40d0 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c40d0) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C40D8u;
label_2c40d8:
    // 0x2c40d8: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c40d8u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c40dc: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c40dcu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c40e0: 0x2404000d  addiu       $a0, $zero, 0xD
    ctx->pc = 0x2c40e0u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 13));
    // 0x2c40e4: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c40e4u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c40e8: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c40e8u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c40ec: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c40ecu;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c40f0: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c40f0u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c40f4: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c40f4u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c40f8: 0x482d  daddu       $t1, $zero, $zero
    ctx->pc = 0x2c40f8u;
    SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c40fc: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c40fcu;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c4100: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c4100u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c4104: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c4104u;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c4108: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C4108u;
    SET_GPR_U32(ctx, 31, 0x2C4110u);
    ctx->pc = 0x2C410Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4108u;
    // 0x2c410c: 0x254a2a10  addiu       $t2, $t2, 0x2A10 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 10768));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C4108u, 0x2C4110u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4110u;
label_2c4110:
    // 0x2c4110: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c4110u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c4114: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c4114u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c4118: 0x44820800  mtc1        $v0, $f1
    ctx->pc = 0x2c4118u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[1], &bits, sizeof(bits)); }
    // 0x2c411c: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c411cu;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c4120: 0x3c0246ea  lui         $v0, 0x46EA
    ctx->pc = 0x2c4120u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)18154 << 16));
    // 0x2c4124: 0x2404000e  addiu       $a0, $zero, 0xE
    ctx->pc = 0x2c4124u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 14));
    // 0x2c4128: 0xc4620018  lwc1        $f2, 0x18($v1)
    ctx->pc = 0x2c4128u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[2] = f; }
    // 0x2c412c: 0x34426000  ori         $v0, $v0, 0x6000
    ctx->pc = 0x2c412cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)24576);
    // 0x2c4130: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c4130u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c4134: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c4134u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4138: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c4138u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c413c: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c413cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c4140: 0x46011040  add.s       $f1, $f2, $f1
    ctx->pc = 0x2c4140u;
    ctx->f[1] = FPU_ADD_S(ctx->f[2], ctx->f[1]);
    // 0x2c4144: 0x24090010  addiu       $t1, $zero, 0x10
    ctx->pc = 0x2c4144u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 16));
    // 0x2c4148: 0xe4610018  swc1        $f1, 0x18($v1)
    ctx->pc = 0x2c4148u;
    { float f = ctx->f[1]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
    // 0x2c414c: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c414cu;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c4150: 0xc4410018  lwc1        $f1, 0x18($v0)
    ctx->pc = 0x2c4150u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 2), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c4154: 0x46010000  add.s       $f0, $f0, $f1
    ctx->pc = 0x2c4154u;
    ctx->f[0] = FPU_ADD_S(ctx->f[0], ctx->f[1]);
    // 0x2c4158: 0x46000024  .word       0x46000024                   # cvt.w.s     $f0, $f0 # 00000000 <InstrIdType: CPU_COP1_FPUS>
    ctx->pc = 0x2c4158u;
    { int32_t tmp = FPU_CVT_W_S(ctx->f[0]); std::memcpy(&ctx->f[0], &tmp, sizeof(tmp)); }
    // 0x2c415c: 0x44080000  mfc1        $t0, $f0
    ctx->pc = 0x2c415cu;
    { uint32_t bits; std::memcpy(&bits, &ctx->f[0], sizeof(bits)); SET_GPR_U32(ctx, 8, bits); }
    // 0x2c4160: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C4160u;
    SET_GPR_U32(ctx, 31, 0x2C4168u);
    ctx->pc = 0x2C4164u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4160u;
    // 0x2c4164: 0x254a2810  addiu       $t2, $t2, 0x2810 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 10256));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C4160u, 0x2C4168u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4168u;
label_2c4168:
    // 0x2c4168: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c4168u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c416c: 0x3c0242c8  lui         $v0, 0x42C8
    ctx->pc = 0x2c416cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)17096 << 16));
    // 0x2c4170: 0x44820000  mtc1        $v0, $f0
    ctx->pc = 0x2c4170u;
    { uint32_t bits = GPR_U32(ctx, 2); std::memcpy(&ctx->f[0], &bits, sizeof(bits)); }
    // 0x2c4174: 0xc4610018  lwc1        $f1, 0x18($v1)
    ctx->pc = 0x2c4174u;
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, 3), 24)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[1] = f; }
    // 0x2c4178: 0x46000800  add.s       $f0, $f1, $f0
    ctx->pc = 0x2c4178u;
    ctx->f[0] = FPU_ADD_S(ctx->f[1], ctx->f[0]);
    // 0x2c417c: 0x1000007f  b           . + 4 + (0x7F << 2)
    ctx->pc = 0x2C417Cu;
    {
        const bool branch_taken_0x2c417c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C4180u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C417Cu;
        // 0x2c4180: 0xe4600018  swc1        $f0, 0x18($v1) (Delay Slot)
        { float f = ctx->f[0]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, 3), 24), bits); }
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c417c) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C4184u;
label_2c4184:
    // 0x2c4184: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C4184u;
    SET_GPR_U32(ctx, 31, 0x2C418Cu);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C4184u, 0x2C418Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C418Cu;
label_2c418c:
    // 0x2c418c: 0x1000007b  b           . + 4 + (0x7B << 2)
    ctx->pc = 0x2C418Cu;
    {
        const bool branch_taken_0x2c418c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c418c) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C4194u;
label_2c4194:
    // 0x2c4194: 0xc0b0ccc  jal         func_2C3330
    ctx->pc = 0x2C4194u;
    SET_GPR_U32(ctx, 31, 0x2C419Cu);
    ctx->pc = 0x2C3330u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3330u, 0x2C4194u, 0x2C419Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C419Cu;
label_2c419c:
    // 0x2c419c: 0x10000077  b           . + 4 + (0x77 << 2)
    ctx->pc = 0x2C419Cu;
    {
        const bool branch_taken_0x2c419c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c419c) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C41A4u;
label_2c41a4:
    // 0x2c41a4: 0xc0b0d50  jal         func_2C3540
    ctx->pc = 0x2C41A4u;
    SET_GPR_U32(ctx, 31, 0x2C41ACu);
    ctx->pc = 0x2C3540u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3540u, 0x2C41A4u, 0x2C41ACu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C41ACu;
label_2c41ac:
    // 0x2c41ac: 0x10000073  b           . + 4 + (0x73 << 2)
    ctx->pc = 0x2C41ACu;
    {
        const bool branch_taken_0x2c41ac = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c41ac) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C41B4u;
label_2c41b4:
    // 0x2c41b4: 0x24040015  addiu       $a0, $zero, 0x15
    ctx->pc = 0x2c41b4u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 21));
    // 0x2c41b8: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c41b8u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c41bc: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c41bcu;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c41c0: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c41c0u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c41c4: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c41c4u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c41c8: 0x24090026  addiu       $t1, $zero, 0x26
    ctx->pc = 0x2c41c8u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 38));
    // 0x2c41cc: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C41CCu;
    SET_GPR_U32(ctx, 31, 0x2C41D4u);
    ctx->pc = 0x2C41D0u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C41CCu;
    // 0x2c41d0: 0x254a22f0  addiu       $t2, $t2, 0x22F0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 8944));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C41CCu, 0x2C41D4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C41D4u;
label_2c41d4:
    // 0x2c41d4: 0x10000069  b           . + 4 + (0x69 << 2)
    ctx->pc = 0x2C41D4u;
    {
        const bool branch_taken_0x2c41d4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c41d4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C41DCu;
label_2c41dc:
    // 0x2c41dc: 0xc0b0d38  jal         func_2C34E0
    ctx->pc = 0x2C41DCu;
    SET_GPR_U32(ctx, 31, 0x2C41E4u);
    ctx->pc = 0x2C34E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C34E0u, 0x2C41DCu, 0x2C41E4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C41E4u;
label_2c41e4:
    // 0x2c41e4: 0x10000065  b           . + 4 + (0x65 << 2)
    ctx->pc = 0x2C41E4u;
    {
        const bool branch_taken_0x2c41e4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c41e4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C41ECu;
label_2c41ec:
    // 0x2c41ec: 0xc0b0d50  jal         func_2C3540
    ctx->pc = 0x2C41ECu;
    SET_GPR_U32(ctx, 31, 0x2C41F4u);
    ctx->pc = 0x2C3540u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3540u, 0x2C41ECu, 0x2C41F4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C41F4u;
label_2c41f4:
    // 0x2c41f4: 0x10000061  b           . + 4 + (0x61 << 2)
    ctx->pc = 0x2C41F4u;
    {
        const bool branch_taken_0x2c41f4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c41f4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C41FCu;
label_2c41fc:
    // 0x2c41fc: 0x24040015  addiu       $a0, $zero, 0x15
    ctx->pc = 0x2c41fcu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 21));
    // 0x2c4200: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c4200u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4204: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c4204u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4208: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c4208u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c420c: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c420cu;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c4210: 0x24090026  addiu       $t1, $zero, 0x26
    ctx->pc = 0x2c4210u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 38));
    // 0x2c4214: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C4214u;
    SET_GPR_U32(ctx, 31, 0x2C421Cu);
    ctx->pc = 0x2C4218u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4214u;
    // 0x2c4218: 0x254a22f0  addiu       $t2, $t2, 0x22F0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 8944));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C4214u, 0x2C421Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C421Cu;
label_2c421c:
    // 0x2c421c: 0xc0b0ccc  jal         func_2C3330
    ctx->pc = 0x2C421Cu;
    SET_GPR_U32(ctx, 31, 0x2C4224u);
    ctx->pc = 0x2C3330u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3330u, 0x2C421Cu, 0x2C4224u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4224u;
label_2c4224:
    // 0x2c4224: 0x10000055  b           . + 4 + (0x55 << 2)
    ctx->pc = 0x2C4224u;
    {
        const bool branch_taken_0x2c4224 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4224) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C422Cu;
label_2c422c:
    // 0x2c422c: 0x2403001b  addiu       $v1, $zero, 0x1B
    ctx->pc = 0x2c422cu;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 27));
    // 0x2c4230: 0x14430052  bne         $v0, $v1, . + 4 + (0x52 << 2)
    ctx->pc = 0x2C4230u;
    {
        const bool branch_taken_0x2c4230 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 3));
        if (branch_taken_0x2c4230) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C4238u;
    // 0x2c4238: 0x24040019  addiu       $a0, $zero, 0x19
    ctx->pc = 0x2c4238u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 25));
    // 0x2c423c: 0x50a4003f  beql        $a1, $a0, . + 4 + (0x3F << 2)
    ctx->pc = 0x2C423Cu;
    {
        const bool branch_taken_0x2c423c = (GPR_U64(ctx, 5) == GPR_U64(ctx, 4));
        if (branch_taken_0x2c423c) {
            ctx->pc = 0x2C4240u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C423Cu;
            // 0x2c4240: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C433Cu;
            goto label_2c433c;
        }
    }
    ctx->pc = 0x2C4244u;
    // 0x2c4244: 0x24020015  addiu       $v0, $zero, 0x15
    ctx->pc = 0x2c4244u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 21));
    // 0x2c4248: 0x50a20032  beql        $a1, $v0, . + 4 + (0x32 << 2)
    ctx->pc = 0x2C4248u;
    {
        const bool branch_taken_0x2c4248 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c4248) {
            ctx->pc = 0x2C424Cu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C4248u;
            // 0x2c424c: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C4314u;
            goto label_2c4314;
        }
    }
    ctx->pc = 0x2C4250u;
    // 0x2c4250: 0x24020014  addiu       $v0, $zero, 0x14
    ctx->pc = 0x2c4250u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 20));
    // 0x2c4254: 0x50a20025  beql        $a1, $v0, . + 4 + (0x25 << 2)
    ctx->pc = 0x2C4254u;
    {
        const bool branch_taken_0x2c4254 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c4254) {
            ctx->pc = 0x2C4258u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C4254u;
            // 0x2c4258: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C42ECu;
            goto label_2c42ec;
        }
    }
    ctx->pc = 0x2C425Cu;
    // 0x2c425c: 0x24020005  addiu       $v0, $zero, 0x5
    ctx->pc = 0x2c425cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 5));
    // 0x2c4260: 0x50a2000f  beql        $a1, $v0, . + 4 + (0xF << 2)
    ctx->pc = 0x2C4260u;
    {
        const bool branch_taken_0x2c4260 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c4260) {
            ctx->pc = 0x2C4264u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C4260u;
            // 0x2c4264: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C42A0u;
            goto label_2c42a0;
        }
    }
    ctx->pc = 0x2C4268u;
    // 0x2c4268: 0x50a00003  beql        $a1, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C4268u;
    {
        const bool branch_taken_0x2c4268 = (GPR_U64(ctx, 5) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4268) {
            ctx->pc = 0x2C426Cu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C4268u;
            // 0x2c426c: 0x3c0a002c  lui         $t2, 0x2C (Delay Slot)
            SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C4278u;
            goto label_2c4278;
        }
    }
    ctx->pc = 0x2C4270u;
    // 0x2c4270: 0x10000042  b           . + 4 + (0x42 << 2)
    ctx->pc = 0x2C4270u;
    {
        const bool branch_taken_0x2c4270 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4270) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C4278u;
label_2c4278:
    // 0x2c4278: 0x24040017  addiu       $a0, $zero, 0x17
    ctx->pc = 0x2c4278u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 23));
    // 0x2c427c: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c427cu;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4280: 0x24060100  addiu       $a2, $zero, 0x100
    ctx->pc = 0x2c4280u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 256));
    // 0x2c4284: 0x240700b0  addiu       $a3, $zero, 0xB0
    ctx->pc = 0x2c4284u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 176));
    // 0x2c4288: 0x24083e80  addiu       $t0, $zero, 0x3E80
    ctx->pc = 0x2c4288u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 16000));
    // 0x2c428c: 0x24090022  addiu       $t1, $zero, 0x22
    ctx->pc = 0x2c428cu;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 34));
    // 0x2c4290: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C4290u;
    SET_GPR_U32(ctx, 31, 0x2C4298u);
    ctx->pc = 0x2C4294u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4290u;
    // 0x2c4294: 0x254a1cf0  addiu       $t2, $t2, 0x1CF0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 7408));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C4290u, 0x2C4298u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4298u;
label_2c4298:
    // 0x2c4298: 0x10000038  b           . + 4 + (0x38 << 2)
    ctx->pc = 0x2C4298u;
    {
        const bool branch_taken_0x2c4298 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4298) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C42A0u;
label_2c42a0:
    // 0x2c42a0: 0x24040017  addiu       $a0, $zero, 0x17
    ctx->pc = 0x2c42a0u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 23));
    // 0x2c42a4: 0x24050001  addiu       $a1, $zero, 0x1
    ctx->pc = 0x2c42a4u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c42a8: 0x24060100  addiu       $a2, $zero, 0x100
    ctx->pc = 0x2c42a8u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 256));
    // 0x2c42ac: 0x240700b0  addiu       $a3, $zero, 0xB0
    ctx->pc = 0x2c42acu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 176));
    // 0x2c42b0: 0x24083e80  addiu       $t0, $zero, 0x3E80
    ctx->pc = 0x2c42b0u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 16000));
    // 0x2c42b4: 0x24090022  addiu       $t1, $zero, 0x22
    ctx->pc = 0x2c42b4u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 34));
    // 0x2c42b8: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C42B8u;
    SET_GPR_U32(ctx, 31, 0x2C42C0u);
    ctx->pc = 0x2C42BCu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C42B8u;
    // 0x2c42bc: 0x254a1aa0  addiu       $t2, $t2, 0x1AA0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 6816));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C42B8u, 0x2C42C0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C42C0u;
label_2c42c0:
    // 0x2c42c0: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c42c0u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c42c4: 0x24040018  addiu       $a0, $zero, 0x18
    ctx->pc = 0x2c42c4u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 24));
    // 0x2c42c8: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c42c8u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c42cc: 0x24060100  addiu       $a2, $zero, 0x100
    ctx->pc = 0x2c42ccu;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 256));
    // 0x2c42d0: 0x240700b0  addiu       $a3, $zero, 0xB0
    ctx->pc = 0x2c42d0u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 176));
    // 0x2c42d4: 0x24083e80  addiu       $t0, $zero, 0x3E80
    ctx->pc = 0x2c42d4u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 16000));
    // 0x2c42d8: 0x24090023  addiu       $t1, $zero, 0x23
    ctx->pc = 0x2c42d8u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 35));
    // 0x2c42dc: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C42DCu;
    SET_GPR_U32(ctx, 31, 0x2C42E4u);
    ctx->pc = 0x2C42E0u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C42DCu;
    // 0x2c42e0: 0x254a19b0  addiu       $t2, $t2, 0x19B0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 6576));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C42DCu, 0x2C42E4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C42E4u;
label_2c42e4:
    // 0x2c42e4: 0x10000025  b           . + 4 + (0x25 << 2)
    ctx->pc = 0x2C42E4u;
    {
        const bool branch_taken_0x2c42e4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c42e4) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C42ECu;
label_2c42ec:
    // 0x2c42ec: 0x24040018  addiu       $a0, $zero, 0x18
    ctx->pc = 0x2c42ecu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 24));
    // 0x2c42f0: 0x24050007  addiu       $a1, $zero, 0x7
    ctx->pc = 0x2c42f0u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 7));
    // 0x2c42f4: 0x24060100  addiu       $a2, $zero, 0x100
    ctx->pc = 0x2c42f4u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 256));
    // 0x2c42f8: 0x240700b0  addiu       $a3, $zero, 0xB0
    ctx->pc = 0x2c42f8u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 176));
    // 0x2c42fc: 0x24083e80  addiu       $t0, $zero, 0x3E80
    ctx->pc = 0x2c42fcu;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 16000));
    // 0x2c4300: 0x24090023  addiu       $t1, $zero, 0x23
    ctx->pc = 0x2c4300u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 35));
    // 0x2c4304: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C4304u;
    SET_GPR_U32(ctx, 31, 0x2C430Cu);
    ctx->pc = 0x2C4308u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4304u;
    // 0x2c4308: 0x254a1920  addiu       $t2, $t2, 0x1920 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 6432));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C4304u, 0x2C430Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C430Cu;
label_2c430c:
    // 0x2c430c: 0x1000001b  b           . + 4 + (0x1B << 2)
    ctx->pc = 0x2C430Cu;
    {
        const bool branch_taken_0x2c430c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c430c) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C4314u;
label_2c4314:
    // 0x2c4314: 0x24040018  addiu       $a0, $zero, 0x18
    ctx->pc = 0x2c4314u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 24));
    // 0x2c4318: 0x24050007  addiu       $a1, $zero, 0x7
    ctx->pc = 0x2c4318u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 7));
    // 0x2c431c: 0x24060100  addiu       $a2, $zero, 0x100
    ctx->pc = 0x2c431cu;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 256));
    // 0x2c4320: 0x240700b0  addiu       $a3, $zero, 0xB0
    ctx->pc = 0x2c4320u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 176));
    // 0x2c4324: 0x24083e80  addiu       $t0, $zero, 0x3E80
    ctx->pc = 0x2c4324u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 16000));
    // 0x2c4328: 0x24090023  addiu       $t1, $zero, 0x23
    ctx->pc = 0x2c4328u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 35));
    // 0x2c432c: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C432Cu;
    SET_GPR_U32(ctx, 31, 0x2C4334u);
    ctx->pc = 0x2C4330u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C432Cu;
    // 0x2c4330: 0x254a1920  addiu       $t2, $t2, 0x1920 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 6432));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C432Cu, 0x2C4334u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4334u;
label_2c4334:
    // 0x2c4334: 0x10000011  b           . + 4 + (0x11 << 2)
    ctx->pc = 0x2C4334u;
    {
        const bool branch_taken_0x2c4334 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4334) {
            ctx->pc = 0x2C437Cu;
            goto label_2c437c;
        }
    }
    ctx->pc = 0x2C433Cu;
label_2c433c:
    // 0x2c433c: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c433cu;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4340: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c4340u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4344: 0x240700e0  addiu       $a3, $zero, 0xE0
    ctx->pc = 0x2c4344u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 224));
    // 0x2c4348: 0x24083e80  addiu       $t0, $zero, 0x3E80
    ctx->pc = 0x2c4348u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 16000));
    // 0x2c434c: 0x24090024  addiu       $t1, $zero, 0x24
    ctx->pc = 0x2c434cu;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 36));
    // 0x2c4350: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C4350u;
    SET_GPR_U32(ctx, 31, 0x2C4358u);
    ctx->pc = 0x2C4354u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4350u;
    // 0x2c4354: 0x254a18c0  addiu       $t2, $t2, 0x18C0 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 6336));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C4350u, 0x2C4358u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4358u;
label_2c4358:
    // 0x2c4358: 0x3c0a002c  lui         $t2, 0x2C
    ctx->pc = 0x2c4358u;
    SET_GPR_S32(ctx, 10, (int32_t)((uint32_t)44 << 16));
    // 0x2c435c: 0x24040019  addiu       $a0, $zero, 0x19
    ctx->pc = 0x2c435cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 25));
    // 0x2c4360: 0x24050001  addiu       $a1, $zero, 0x1
    ctx->pc = 0x2c4360u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c4364: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c4364u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4368: 0x240700e0  addiu       $a3, $zero, 0xE0
    ctx->pc = 0x2c4368u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 224));
    // 0x2c436c: 0x24083e80  addiu       $t0, $zero, 0x3E80
    ctx->pc = 0x2c436cu;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 16000));
    // 0x2c4370: 0x24090024  addiu       $t1, $zero, 0x24
    ctx->pc = 0x2c4370u;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 36));
    // 0x2c4374: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C4374u;
    SET_GPR_U32(ctx, 31, 0x2C437Cu);
    ctx->pc = 0x2C4378u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4374u;
    // 0x2c4378: 0x254a1860  addiu       $t2, $t2, 0x1860 (Delay Slot)
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 10), 6240));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C4374u, 0x2C437Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C437Cu;
label_2c437c:
    // 0x2c437c: 0x882d  daddu       $s1, $zero, $zero
    ctx->pc = 0x2c437cu;
    SET_GPR_U64(ctx, 17, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
label_2c4380:
    // 0x2c4380: 0x802d  daddu       $s0, $zero, $zero
    ctx->pc = 0x2c4380u;
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
label_2c4384:
    // 0x2c4384: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c4384u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c4388: 0x502021  addu        $a0, $v0, $s0
    ctx->pc = 0x2c4388u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 16)));
    // 0x2c438c: 0x84820074  lh          $v0, 0x74($a0)
    ctx->pc = 0x2c438cu;
    SET_GPR_S32(ctx, 2, (int16_t)READ16(ADD32(GPR_U32(ctx, 4), 116)));
    // 0x2c4390: 0x10400013  beqz        $v0, . + 4 + (0x13 << 2)
    ctx->pc = 0x2C4390u;
    {
        const bool branch_taken_0x2c4390 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4390) {
            ctx->pc = 0x2C43E0u;
            goto label_2c43e0;
        }
    }
    ctx->pc = 0x2C4398u;
    // 0x2c4398: 0x8c830078  lw          $v1, 0x78($a0)
    ctx->pc = 0x2c4398u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 120)));
    // 0x2c439c: 0x2462ffff  addiu       $v0, $v1, -0x1
    ctx->pc = 0x2c439cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 3), 4294967295));
    // 0x2c43a0: 0x1460000f  bnez        $v1, . + 4 + (0xF << 2)
    ctx->pc = 0x2C43A0u;
    {
        const bool branch_taken_0x2c43a0 = (GPR_U64(ctx, 3) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C43A4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C43A0u;
        // 0x2c43a4: 0xac820078  sw          $v0, 0x78($a0) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 4), 120), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c43a0) {
            ctx->pc = 0x2C43E0u;
            goto label_2c43e0;
        }
    }
    ctx->pc = 0x2C43A8u;
    // 0x2c43a8: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c43a8u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c43ac: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c43acu;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c43b0: 0x24070070  addiu       $a3, $zero, 0x70
    ctx->pc = 0x2c43b0u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 112));
    // 0x2c43b4: 0x24084e20  addiu       $t0, $zero, 0x4E20
    ctx->pc = 0x2c43b4u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 20000));
    // 0x2c43b8: 0x501021  addu        $v0, $v0, $s0
    ctx->pc = 0x2c43b8u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 16)));
    // 0x2c43bc: 0x84440074  lh          $a0, 0x74($v0)
    ctx->pc = 0x2c43bcu;
    SET_GPR_S32(ctx, 4, (int16_t)READ16(ADD32(GPR_U32(ctx, 2), 116)));
    // 0x2c43c0: 0x84450076  lh          $a1, 0x76($v0)
    ctx->pc = 0x2c43c0u;
    SET_GPR_S32(ctx, 5, (int16_t)READ16(ADD32(GPR_U32(ctx, 2), 118)));
    // 0x2c43c4: 0x8c4a007c  lw          $t2, 0x7C($v0)
    ctx->pc = 0x2c43c4u;
    SET_GPR_S32(ctx, 10, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 124)));
    // 0x2c43c8: 0xc0b0d68  jal         func_2C35A0
    ctx->pc = 0x2C43C8u;
    SET_GPR_U32(ctx, 31, 0x2C43D0u);
    ctx->pc = 0x2C43CCu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C43C8u;
    // 0x2c43cc: 0x24090021  addiu       $t1, $zero, 0x21 (Delay Slot)
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 33));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C35A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C35A0u, 0x2C43C8u, 0x2C43D0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C43D0u;
label_2c43d0:
    // 0x2c43d0: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c43d0u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c43d4: 0x501021  addu        $v0, $v0, $s0
    ctx->pc = 0x2c43d4u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 16)));
    // 0x2c43d8: 0xa4400074  sh          $zero, 0x74($v0)
    ctx->pc = 0x2c43d8u;
    WRITE16(ADD32(GPR_U32(ctx, 2), 116), (uint16_t)GPR_U32(ctx, 0));
    // 0x2c43dc: 0x0  nop
    ctx->pc = 0x2c43dcu;
    // NOP
label_2c43e0:
    // 0x2c43e0: 0x26310001  addiu       $s1, $s1, 0x1
    ctx->pc = 0x2c43e0u;
    SET_GPR_S32(ctx, 17, (int32_t)ADD32(GPR_U32(ctx, 17), 1));
    // 0x2c43e4: 0x2a220080  slti        $v0, $s1, 0x80
    ctx->pc = 0x2c43e4u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 17) < (int64_t)(int32_t)128) ? 1 : 0);
    // 0x2c43e8: 0x1440ffe6  bnez        $v0, . + 4 + (-0x1A << 2)
    ctx->pc = 0x2C43E8u;
    {
        const bool branch_taken_0x2c43e8 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C43ECu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C43E8u;
        // 0x2c43ec: 0x2610000c  addiu       $s0, $s0, 0xC (Delay Slot)
        SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 16), 12));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c43e8) {
            ctx->pc = 0x2C4384u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c4384;
        }
    }
    ctx->pc = 0x2C43F0u;
    // 0x2c43f0: 0x8f8487d8  lw          $a0, -0x7828($gp)
    ctx->pc = 0x2c43f0u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c43f4: 0x8c820008  lw          $v0, 0x8($a0)
    ctx->pc = 0x2c43f4u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 8)));
    // 0x2c43f8: 0x24430001  addiu       $v1, $v0, 0x1
    ctx->pc = 0x2c43f8u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c43fc: 0x2842003c  slti        $v0, $v0, 0x3C
    ctx->pc = 0x2c43fcu;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 2) < (int64_t)(int32_t)60) ? 1 : 0);
    // 0x2c4400: 0x14400007  bnez        $v0, . + 4 + (0x7 << 2)
    ctx->pc = 0x2C4400u;
    {
        const bool branch_taken_0x2c4400 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C4404u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C4400u;
        // 0x2c4404: 0xac830008  sw          $v1, 0x8($a0) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 4), 8), GPR_U32(ctx, 3));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c4400) {
            ctx->pc = 0x2C4420u;
            goto label_2c4420;
        }
    }
    ctx->pc = 0x2C4408u;
    // 0x2c4408: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c4408u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c440c: 0xac400008  sw          $zero, 0x8($v0)
    ctx->pc = 0x2c440cu;
    WRITE32(ADD32(GPR_U32(ctx, 2), 8), GPR_U32(ctx, 0));
    // 0x2c4410: 0x8f8387d8  lw          $v1, -0x7828($gp)
    ctx->pc = 0x2c4410u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c4414: 0x8c62000c  lw          $v0, 0xC($v1)
    ctx->pc = 0x2c4414u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 12)));
    // 0x2c4418: 0x24420001  addiu       $v0, $v0, 0x1
    ctx->pc = 0x2c4418u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c441c: 0xac62000c  sw          $v0, 0xC($v1)
    ctx->pc = 0x2c441cu;
    WRITE32(ADD32(GPR_U32(ctx, 3), 12), GPR_U32(ctx, 2));
label_2c4420:
    // 0x2c4420: 0x240102d  daddu       $v0, $s2, $zero
    ctx->pc = 0x2c4420u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 18) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4424: 0xdfbf0030  ld          $ra, 0x30($sp)
    ctx->pc = 0x2c4424u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 48)));
    // 0x2c4428: 0x7bb20020  lq          $s2, 0x20($sp)
    ctx->pc = 0x2c4428u;
    SET_GPR_VEC(ctx, 18, READ128(ADD32(GPR_U32(ctx, 29), 32)));
    // 0x2c442c: 0x7bb10010  lq          $s1, 0x10($sp)
    ctx->pc = 0x2c442cu;
    SET_GPR_VEC(ctx, 17, READ128(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c4430: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c4430u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c4434: 0x3e00008  jr          $ra
    ctx->pc = 0x2C4434u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C4438u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C4434u;
        // 0x2c4438: 0x27bd0040  addiu       $sp, $sp, 0x40 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 64));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C4434u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C443Cu;
    // 0x2c443c: 0x0  nop
    ctx->pc = 0x2c443cu;
    // NOP
    ctx->pc = 0x2c4440u;
}


// Function: sub_002C4440
// Address: 0x2c4440 - 0x2c4470
void sub_002C4440_0x2c4440(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C4440_0x2c4440");
#endif

    switch (ctx->pc) {
        case 0x2c4458u: goto label_2c4458;
        default: break;
    }

    ctx->pc = 0x2c4440u;

    // 0x2c4440: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c4440u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
    // 0x2c4444: 0xffbf0010  sd          $ra, 0x10($sp)
    ctx->pc = 0x2c4444u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 16), GPR_U64(ctx, 31));
    // 0x2c4448: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c4448u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c444c: 0x80802d  daddu       $s0, $a0, $zero
    ctx->pc = 0x2c444cu;
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4450: 0xc0a0690  jal         func_281A40
    ctx->pc = 0x2C4450u;
    SET_GPR_U32(ctx, 31, 0x2C4458u);
    ctx->pc = 0x2C4454u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4450u;
    // 0x2c4454: 0x2404000b  addiu       $a0, $zero, 0xB (Delay Slot)
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 11));
    ctx->in_delay_slot = false;
    ctx->pc = 0x281A40u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x281A40u, 0x2C4450u, 0x2C4458u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4458u;
label_2c4458:
    // 0x2c4458: 0x24030005  addiu       $v1, $zero, 0x5
    ctx->pc = 0x2c4458u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 5));
    // 0x2c445c: 0xae03000c  sw          $v1, 0xC($s0)
    ctx->pc = 0x2c445cu;
    WRITE32(ADD32(GPR_U32(ctx, 16), 12), GPR_U32(ctx, 3));
    // 0x2c4460: 0xdfbf0010  ld          $ra, 0x10($sp)
    ctx->pc = 0x2c4460u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c4464: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c4464u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c4468: 0x3e00008  jr          $ra
    ctx->pc = 0x2C4468u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C446Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C4468u;
        // 0x2c446c: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C4468u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C4470u;
}


// Function: sub_002C4470
// Address: 0x2c4470 - 0x2c44b0
void sub_002C4470_0x2c4470(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C4470_0x2c4470");
#endif

    switch (ctx->pc) {
        case 0x2c4484u: goto label_2c4484;
        case 0x2c448cu: goto label_2c448c;
        default: break;
    }

    ctx->pc = 0x2c4470u;

    // 0x2c4470: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c4470u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
    // 0x2c4474: 0xffbf0010  sd          $ra, 0x10($sp)
    ctx->pc = 0x2c4474u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 16), GPR_U64(ctx, 31));
    // 0x2c4478: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c4478u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c447c: 0xc0b0da8  jal         func_2C36A0
    ctx->pc = 0x2C447Cu;
    SET_GPR_U32(ctx, 31, 0x2C4484u);
    ctx->pc = 0x2C4480u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C447Cu;
    // 0x2c4480: 0x80802d  daddu       $s0, $a0, $zero (Delay Slot)
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C36A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C36A0u, 0x2C447Cu, 0x2C4484u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4484u;
label_2c4484:
    // 0x2c4484: 0xc047f78  jal         func_11FDE0
    ctx->pc = 0x2C4484u;
    SET_GPR_U32(ctx, 31, 0x2C448Cu);
    ctx->pc = 0x11FDE0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x11FDE0u, 0x2C4484u, 0x2C448Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C448Cu;
label_2c448c:
    // 0x2c448c: 0x50400004  beql        $v0, $zero, . + 4 + (0x4 << 2)
    ctx->pc = 0x2C448Cu;
    {
        const bool branch_taken_0x2c448c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c448c) {
            ctx->pc = 0x2C4490u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C448Cu;
            // 0x2c4490: 0xdfbf0010  ld          $ra, 0x10($sp) (Delay Slot)
            SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C44A0u;
            goto label_2c44a0;
        }
    }
    ctx->pc = 0x2C4494u;
    // 0x2c4494: 0x24030004  addiu       $v1, $zero, 0x4
    ctx->pc = 0x2c4494u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 4));
    // 0x2c4498: 0xae03000c  sw          $v1, 0xC($s0)
    ctx->pc = 0x2c4498u;
    WRITE32(ADD32(GPR_U32(ctx, 16), 12), GPR_U32(ctx, 3));
    // 0x2c449c: 0xdfbf0010  ld          $ra, 0x10($sp)
    ctx->pc = 0x2c449cu;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
label_2c44a0:
    // 0x2c44a0: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c44a0u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c44a4: 0x3e00008  jr          $ra
    ctx->pc = 0x2C44A4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C44A8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C44A4u;
        // 0x2c44a8: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C44A4u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C44ACu;
    // 0x2c44ac: 0x0  nop
    ctx->pc = 0x2c44acu;
    // NOP
    ctx->pc = 0x2c44b0u;
}


// Function: sub_002C44B0
// Address: 0x2c44b0 - 0x2c4570
void sub_002C44B0_0x2c44b0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C44B0_0x2c44b0");
#endif

    switch (ctx->pc) {
        case 0x2c44ccu: goto label_2c44cc;
        case 0x2c44d4u: goto label_2c44d4;
        case 0x2c44e8u: goto label_2c44e8;
        case 0x2c44f4u: goto label_2c44f4;
        case 0x2c44fcu: goto label_2c44fc;
        case 0x2c4508u: goto label_2c4508;
        case 0x2c4538u: goto label_2c4538;
        default: break;
    }

    ctx->pc = 0x2c44b0u;

    // 0x2c44b0: 0x27bdffc0  addiu       $sp, $sp, -0x40
    ctx->pc = 0x2c44b0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967232));
    // 0x2c44b4: 0xffbf0030  sd          $ra, 0x30($sp)
    ctx->pc = 0x2c44b4u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 48), GPR_U64(ctx, 31));
    // 0x2c44b8: 0x7fb20020  sq          $s2, 0x20($sp)
    ctx->pc = 0x2c44b8u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 32), GPR_VEC(ctx, 18));
    // 0x2c44bc: 0x7fb10010  sq          $s1, 0x10($sp)
    ctx->pc = 0x2c44bcu;
    WRITE128(ADD32(GPR_U32(ctx, 29), 16), GPR_VEC(ctx, 17));
    // 0x2c44c0: 0x80882d  daddu       $s1, $a0, $zero
    ctx->pc = 0x2c44c0u;
    SET_GPR_U64(ctx, 17, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c44c4: 0xc0b0da8  jal         func_2C36A0
    ctx->pc = 0x2C44C4u;
    SET_GPR_U32(ctx, 31, 0x2C44CCu);
    ctx->pc = 0x2C44C8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C44C4u;
    // 0x2c44c8: 0x7fb00000  sq          $s0, 0x0($sp) (Delay Slot)
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C36A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C36A0u, 0x2C44C4u, 0x2C44CCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C44CCu;
label_2c44cc:
    // 0x2c44cc: 0xc0b0ddc  jal         func_2C3770
    ctx->pc = 0x2C44CCu;
    SET_GPR_U32(ctx, 31, 0x2C44D4u);
    ctx->pc = 0x2C3770u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C3770u, 0x2C44CCu, 0x2C44D4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C44D4u;
label_2c44d4:
    // 0x2c44d4: 0x50400007  beql        $v0, $zero, . + 4 + (0x7 << 2)
    ctx->pc = 0x2C44D4u;
    {
        const bool branch_taken_0x2c44d4 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c44d4) {
            ctx->pc = 0x2C44D8u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C44D4u;
            // 0x2c44d8: 0x802d  daddu       $s0, $zero, $zero (Delay Slot)
            SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C44F4u;
            goto label_2c44f4;
        }
    }
    ctx->pc = 0x2C44DCu;
    // 0x2c44dc: 0x24040002  addiu       $a0, $zero, 0x2
    ctx->pc = 0x2c44dcu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 2));
    // 0x2c44e0: 0xc047fc0  jal         func_11FF00
    ctx->pc = 0x2C44E0u;
    SET_GPR_U32(ctx, 31, 0x2C44E8u);
    ctx->pc = 0x2C44E4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C44E0u;
    // 0x2c44e4: 0x24050001  addiu       $a1, $zero, 0x1 (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    ctx->in_delay_slot = false;
    ctx->pc = 0x11FF00u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x11FF00u, 0x2C44E0u, 0x2C44E8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C44E8u;
label_2c44e8:
    // 0x2c44e8: 0x24020003  addiu       $v0, $zero, 0x3
    ctx->pc = 0x2c44e8u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 3));
    // 0x2c44ec: 0xae22000c  sw          $v0, 0xC($s1)
    ctx->pc = 0x2c44ecu;
    WRITE32(ADD32(GPR_U32(ctx, 17), 12), GPR_U32(ctx, 2));
    // 0x2c44f0: 0x802d  daddu       $s0, $zero, $zero
    ctx->pc = 0x2c44f0u;
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
label_2c44f4:
    // 0x2c44f4: 0xc048b2c  jal         func_122CB0
    ctx->pc = 0x2C44F4u;
    SET_GPR_U32(ctx, 31, 0x2C44FCu);
    ctx->pc = 0x2C44F8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C44F4u;
    // 0x2c44f8: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x122CB0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x122CB0u, 0x2C44F4u, 0x2C44FCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C44FCu;
label_2c44fc:
    // 0x2c44fc: 0x40902d  daddu       $s2, $v0, $zero
    ctx->pc = 0x2c44fcu;
    SET_GPR_U64(ctx, 18, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4500: 0xc050a10  jal         func_142840
    ctx->pc = 0x2C4500u;
    SET_GPR_U32(ctx, 31, 0x2C4508u);
    ctx->pc = 0x2C4504u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4500u;
    // 0x2c4504: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x142840u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x142840u, 0x2C4500u, 0x2C4508u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4508u;
label_2c4508:
    // 0x2c4508: 0x1040000d  beqz        $v0, . + 4 + (0xD << 2)
    ctx->pc = 0x2C4508u;
    {
        const bool branch_taken_0x2c4508 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4508) {
            ctx->pc = 0x2C4540u;
            goto label_2c4540;
        }
    }
    ctx->pc = 0x2C4510u;
    // 0x2c4510: 0x8e43000c  lw          $v1, 0xC($s2)
    ctx->pc = 0x2c4510u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 18), 12)));
    // 0x2c4514: 0x306381f0  andi        $v1, $v1, 0x81F0
    ctx->pc = 0x2c4514u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & (uint64_t)(uint16_t)33264);
    // 0x2c4518: 0x10600009  beqz        $v1, . + 4 + (0x9 << 2)
    ctx->pc = 0x2C4518u;
    {
        const bool branch_taken_0x2c4518 = (GPR_U64(ctx, 3) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4518) {
            ctx->pc = 0x2C4540u;
            goto label_2c4540;
        }
    }
    ctx->pc = 0x2C4520u;
    // 0x2c4520: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c4520u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c4524: 0x24030001  addiu       $v1, $zero, 0x1
    ctx->pc = 0x2c4524u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c4528: 0x24040002  addiu       $a0, $zero, 0x2
    ctx->pc = 0x2c4528u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 2));
    // 0x2c452c: 0x2405001e  addiu       $a1, $zero, 0x1E
    ctx->pc = 0x2c452cu;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 30));
    // 0x2c4530: 0xc047fc0  jal         func_11FF00
    ctx->pc = 0x2C4530u;
    SET_GPR_U32(ctx, 31, 0x2C4538u);
    ctx->pc = 0x2C4534u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4530u;
    // 0x2c4534: 0xac43006c  sw          $v1, 0x6C($v0) (Delay Slot)
    WRITE32(ADD32(GPR_U32(ctx, 2), 108), GPR_U32(ctx, 3));
    ctx->in_delay_slot = false;
    ctx->pc = 0x11FF00u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x11FF00u, 0x2C4530u, 0x2C4538u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4538u;
label_2c4538:
    // 0x2c4538: 0x24030003  addiu       $v1, $zero, 0x3
    ctx->pc = 0x2c4538u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 3));
    // 0x2c453c: 0xae23000c  sw          $v1, 0xC($s1)
    ctx->pc = 0x2c453cu;
    WRITE32(ADD32(GPR_U32(ctx, 17), 12), GPR_U32(ctx, 3));
label_2c4540:
    // 0x2c4540: 0x26100001  addiu       $s0, $s0, 0x1
    ctx->pc = 0x2c4540u;
    SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 16), 1));
    // 0x2c4544: 0x2a030002  slti        $v1, $s0, 0x2
    ctx->pc = 0x2c4544u;
    SET_GPR_U64(ctx, 3, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)2) ? 1 : 0);
    // 0x2c4548: 0x1460ffea  bnez        $v1, . + 4 + (-0x16 << 2)
    ctx->pc = 0x2C4548u;
    {
        const bool branch_taken_0x2c4548 = (GPR_U64(ctx, 3) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c4548) {
            ctx->pc = 0x2C44F4u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c44f4;
        }
    }
    ctx->pc = 0x2C4550u;
    // 0x2c4550: 0xdfbf0030  ld          $ra, 0x30($sp)
    ctx->pc = 0x2c4550u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 48)));
    // 0x2c4554: 0x7bb20020  lq          $s2, 0x20($sp)
    ctx->pc = 0x2c4554u;
    SET_GPR_VEC(ctx, 18, READ128(ADD32(GPR_U32(ctx, 29), 32)));
    // 0x2c4558: 0x7bb10010  lq          $s1, 0x10($sp)
    ctx->pc = 0x2c4558u;
    SET_GPR_VEC(ctx, 17, READ128(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c455c: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c455cu;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c4560: 0x3e00008  jr          $ra
    ctx->pc = 0x2C4560u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C4564u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C4560u;
        // 0x2c4564: 0x27bd0040  addiu       $sp, $sp, 0x40 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 64));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C4560u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C4568u;
    // 0x2c4568: 0x0  nop
    ctx->pc = 0x2c4568u;
    // NOP
    // 0x2c456c: 0x0  nop
    ctx->pc = 0x2c456cu;
    // NOP
    ctx->pc = 0x2c4570u;
}


// Function: sub_002C4570
// Address: 0x2c4570 - 0x2c45e0
void sub_002C4570_0x2c4570(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C4570_0x2c4570");
#endif

    switch (ctx->pc) {
        case 0x2c4584u: goto label_2c4584;
        case 0x2c458cu: goto label_2c458c;
        case 0x2c45c0u: goto label_2c45c0;
        default: break;
    }

    ctx->pc = 0x2c4570u;

    // 0x2c4570: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c4570u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
    // 0x2c4574: 0xffbf0010  sd          $ra, 0x10($sp)
    ctx->pc = 0x2c4574u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 16), GPR_U64(ctx, 31));
    // 0x2c4578: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c4578u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c457c: 0xc0b0da8  jal         func_2C36A0
    ctx->pc = 0x2C457Cu;
    SET_GPR_U32(ctx, 31, 0x2C4584u);
    ctx->pc = 0x2C4580u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C457Cu;
    // 0x2c4580: 0x80802d  daddu       $s0, $a0, $zero (Delay Slot)
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C36A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C36A0u, 0x2C457Cu, 0x2C4584u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4584u;
label_2c4584:
    // 0x2c4584: 0xc047f78  jal         func_11FDE0
    ctx->pc = 0x2C4584u;
    SET_GPR_U32(ctx, 31, 0x2C458Cu);
    ctx->pc = 0x11FDE0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x11FDE0u, 0x2C4584u, 0x2C458Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C458Cu;
label_2c458c:
    // 0x2c458c: 0x5040000f  beql        $v0, $zero, . + 4 + (0xF << 2)
    ctx->pc = 0x2C458Cu;
    {
        const bool branch_taken_0x2c458c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c458c) {
            ctx->pc = 0x2C4590u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C458Cu;
            // 0x2c4590: 0xdfbf0010  ld          $ra, 0x10($sp) (Delay Slot)
            SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C45CCu;
            goto label_2c45cc;
        }
    }
    ctx->pc = 0x2C4594u;
    // 0x2c4594: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c4594u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c4598: 0x202d  daddu       $a0, $zero, $zero
    ctx->pc = 0x2c4598u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c459c: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c459cu;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c45a0: 0xac400004  sw          $zero, 0x4($v0)
    ctx->pc = 0x2c45a0u;
    WRITE32(ADD32(GPR_U32(ctx, 2), 4), GPR_U32(ctx, 0));
    // 0x2c45a4: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c45a4u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c45a8: 0xac400008  sw          $zero, 0x8($v0)
    ctx->pc = 0x2c45a8u;
    WRITE32(ADD32(GPR_U32(ctx, 2), 8), GPR_U32(ctx, 0));
    // 0x2c45ac: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c45acu;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c45b0: 0xac40000c  sw          $zero, 0xC($v0)
    ctx->pc = 0x2c45b0u;
    WRITE32(ADD32(GPR_U32(ctx, 2), 12), GPR_U32(ctx, 0));
    // 0x2c45b4: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c45b4u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c45b8: 0xc047fc0  jal         func_11FF00
    ctx->pc = 0x2C45B8u;
    SET_GPR_U32(ctx, 31, 0x2C45C0u);
    ctx->pc = 0x2C45BCu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C45B8u;
    // 0x2c45bc: 0xac400018  sw          $zero, 0x18($v0) (Delay Slot)
    WRITE32(ADD32(GPR_U32(ctx, 2), 24), GPR_U32(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x11FF00u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x11FF00u, 0x2C45B8u, 0x2C45C0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C45C0u;
label_2c45c0:
    // 0x2c45c0: 0x24030002  addiu       $v1, $zero, 0x2
    ctx->pc = 0x2c45c0u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 2));
    // 0x2c45c4: 0xae03000c  sw          $v1, 0xC($s0)
    ctx->pc = 0x2c45c4u;
    WRITE32(ADD32(GPR_U32(ctx, 16), 12), GPR_U32(ctx, 3));
    // 0x2c45c8: 0xdfbf0010  ld          $ra, 0x10($sp)
    ctx->pc = 0x2c45c8u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
label_2c45cc:
    // 0x2c45cc: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c45ccu;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c45d0: 0x3e00008  jr          $ra
    ctx->pc = 0x2C45D0u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C45D4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C45D0u;
        // 0x2c45d4: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C45D0u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C45D8u;
    // 0x2c45d8: 0x0  nop
    ctx->pc = 0x2c45d8u;
    // NOP
    // 0x2c45dc: 0x0  nop
    ctx->pc = 0x2c45dcu;
    // NOP
    ctx->pc = 0x2c45e0u;
}


// Function: sub_002C45E0
// Address: 0x2c45e0 - 0x2c4620
void sub_002C45E0_0x2c45e0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C45E0_0x2c45e0");
#endif

    switch (ctx->pc) {
        case 0x2c45fcu: goto label_2c45fc;
        default: break;
    }

    ctx->pc = 0x2c45e0u;

    // 0x2c45e0: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c45e0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
    // 0x2c45e4: 0x2405001e  addiu       $a1, $zero, 0x1E
    ctx->pc = 0x2c45e4u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 30));
    // 0x2c45e8: 0xffbf0010  sd          $ra, 0x10($sp)
    ctx->pc = 0x2c45e8u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 16), GPR_U64(ctx, 31));
    // 0x2c45ec: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c45ecu;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c45f0: 0x80802d  daddu       $s0, $a0, $zero
    ctx->pc = 0x2c45f0u;
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c45f4: 0xc047fc0  jal         func_11FF00
    ctx->pc = 0x2C45F4u;
    SET_GPR_U32(ctx, 31, 0x2C45FCu);
    ctx->pc = 0x2C45F8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C45F4u;
    // 0x2c45f8: 0x24040001  addiu       $a0, $zero, 0x1 (Delay Slot)
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    ctx->in_delay_slot = false;
    ctx->pc = 0x11FF00u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x11FF00u, 0x2C45F4u, 0x2C45FCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C45FCu;
label_2c45fc:
    // 0x2c45fc: 0x24030001  addiu       $v1, $zero, 0x1
    ctx->pc = 0x2c45fcu;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c4600: 0xae03000c  sw          $v1, 0xC($s0)
    ctx->pc = 0x2c4600u;
    WRITE32(ADD32(GPR_U32(ctx, 16), 12), GPR_U32(ctx, 3));
    // 0x2c4604: 0xdfbf0010  ld          $ra, 0x10($sp)
    ctx->pc = 0x2c4604u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c4608: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c4608u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c460c: 0x3e00008  jr          $ra
    ctx->pc = 0x2C460Cu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C4610u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C460Cu;
        // 0x2c4610: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C460Cu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C4614u;
    // 0x2c4614: 0x0  nop
    ctx->pc = 0x2c4614u;
    // NOP
    // 0x2c4618: 0x0  nop
    ctx->pc = 0x2c4618u;
    // NOP
    // 0x2c461c: 0x0  nop
    ctx->pc = 0x2c461cu;
    // NOP
    ctx->pc = 0x2c4620u;
}


// Function: sub_002C4620
// Address: 0x2c4620 - 0x2c46f0
void sub_002C4620_0x2c4620(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C4620_0x2c4620");
#endif

    switch (ctx->pc) {
        case 0x2c4644u: goto label_2c4644;
        case 0x2c466cu: goto label_2c466c;
        case 0x2c4674u: goto label_2c4674;
        case 0x2c467cu: goto label_2c467c;
        case 0x2c4684u: goto label_2c4684;
        case 0x2c468cu: goto label_2c468c;
        case 0x2c4694u: goto label_2c4694;
        case 0x2c469cu: goto label_2c469c;
        case 0x2c46a4u: goto label_2c46a4;
        case 0x2c46acu: goto label_2c46ac;
        case 0x2c46b4u: goto label_2c46b4;
        case 0x2c46bcu: goto label_2c46bc;
        case 0x2c46c4u: goto label_2c46c4;
        default: break;
    }

    ctx->pc = 0x2c4620u;

    // 0x2c4620: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c4620u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
    // 0x2c4624: 0xffbf0010  sd          $ra, 0x10($sp)
    ctx->pc = 0x2c4624u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 16), GPR_U64(ctx, 31));
    // 0x2c4628: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c4628u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c462c: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c462cu;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c4630: 0x8c83000c  lw          $v1, 0xC($a0)
    ctx->pc = 0x2c4630u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 12)));
    // 0x2c4634: 0x14400003  bnez        $v0, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C4634u;
    {
        const bool branch_taken_0x2c4634 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C4638u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C4634u;
        // 0x2c4638: 0x802d  daddu       $s0, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c4634) {
            ctx->pc = 0x2C4644u;
            goto label_2c4644;
        }
    }
    ctx->pc = 0x2C463Cu;
    // 0x2c463c: 0x10000027  b           . + 4 + (0x27 << 2)
    ctx->pc = 0x2C463Cu;
    {
        const bool branch_taken_0x2c463c = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C4640u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C463Cu;
        // 0x2c4640: 0x102d  daddu       $v0, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c463c) {
            ctx->pc = 0x2C46DCu;
            goto label_2c46dc;
        }
    }
    ctx->pc = 0x2C4644u;
label_2c4644:
    // 0x2c4644: 0x2c610006  sltiu       $at, $v1, 0x6
    ctx->pc = 0x2c4644u;
    SET_GPR_U64(ctx, 1, ((uint64_t)GPR_U64(ctx, 3) < (uint64_t)(int64_t)(int32_t)6) ? 1 : 0);
    // 0x2c4648: 0x5020001f  beql        $at, $zero, . + 4 + (0x1F << 2)
    ctx->pc = 0x2C4648u;
    {
        const bool branch_taken_0x2c4648 = (GPR_U64(ctx, 1) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4648) {
            ctx->pc = 0x2C464Cu;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C4648u;
            // 0x2c464c: 0x24100001  addiu       $s0, $zero, 0x1 (Delay Slot)
            SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C46C8u;
            goto label_2c46c8;
        }
    }
    ctx->pc = 0x2C4650u;
    // 0x2c4650: 0x31080  sll         $v0, $v1, 2
    ctx->pc = 0x2c4650u;
    SET_GPR_S32(ctx, 2, (int32_t)SLL32(GPR_U32(ctx, 3), 2));
    // 0x2c4654: 0x3c030030  lui         $v1, 0x30
    ctx->pc = 0x2c4654u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)48 << 16));
    // 0x2c4658: 0x2463bf50  addiu       $v1, $v1, -0x40B0
    ctx->pc = 0x2c4658u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 3), 4294950736));
    // 0x2c465c: 0x431021  addu        $v0, $v0, $v1
    ctx->pc = 0x2c465cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 3)));
    // 0x2c4660: 0x8c420000  lw          $v0, 0x0($v0)
    ctx->pc = 0x2c4660u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 0)));
    // 0x2c4664: 0x400008  jr          $v0
    ctx->pc = 0x2C4664u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 2);
        ctx->pc = jumpTarget;
        switch (jumpTarget) {
            case 0x2C466Cu: goto label_2c466c;
            case 0x2C467Cu: goto label_2c467c;
            case 0x2C468Cu: goto label_2c468c;
            case 0x2C469Cu: goto label_2c469c;
            case 0x2C46ACu: goto label_2c46ac;
            case 0x2C46BCu: goto label_2c46bc;
            default: break;
        }
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C4664u, 0x0u, PS2Runtime::GuestBranchKind::IndirectJump, "JR")) {
            return;
        }
    }
    ctx->pc = 0x2C466Cu;
label_2c466c:
    // 0x2c466c: 0xc0b1178  jal         func_2C45E0
    ctx->pc = 0x2C466Cu;
    SET_GPR_U32(ctx, 31, 0x2C4674u);
    ctx->pc = 0x2C45E0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C45E0u, 0x2C466Cu, 0x2C4674u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4674u;
label_2c4674:
    // 0x2c4674: 0x10000015  b           . + 4 + (0x15 << 2)
    ctx->pc = 0x2C4674u;
    {
        const bool branch_taken_0x2c4674 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C4678u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C4674u;
        // 0x2c4678: 0x8f8487d8  lw          $a0, -0x7828($gp) (Delay Slot)
        SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c4674) {
            ctx->pc = 0x2C46CCu;
            goto label_2c46cc;
        }
    }
    ctx->pc = 0x2C467Cu;
label_2c467c:
    // 0x2c467c: 0xc0b115c  jal         func_2C4570
    ctx->pc = 0x2C467Cu;
    SET_GPR_U32(ctx, 31, 0x2C4684u);
    ctx->pc = 0x2C4570u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C4570u, 0x2C467Cu, 0x2C4684u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4684u;
label_2c4684:
    // 0x2c4684: 0x10000010  b           . + 4 + (0x10 << 2)
    ctx->pc = 0x2C4684u;
    {
        const bool branch_taken_0x2c4684 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4684) {
            ctx->pc = 0x2C46C8u;
            goto label_2c46c8;
        }
    }
    ctx->pc = 0x2C468Cu;
label_2c468c:
    // 0x2c468c: 0xc0b112c  jal         func_2C44B0
    ctx->pc = 0x2C468Cu;
    SET_GPR_U32(ctx, 31, 0x2C4694u);
    ctx->pc = 0x2C44B0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C44B0u, 0x2C468Cu, 0x2C4694u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4694u;
label_2c4694:
    // 0x2c4694: 0x1000000c  b           . + 4 + (0xC << 2)
    ctx->pc = 0x2C4694u;
    {
        const bool branch_taken_0x2c4694 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4694) {
            ctx->pc = 0x2C46C8u;
            goto label_2c46c8;
        }
    }
    ctx->pc = 0x2C469Cu;
label_2c469c:
    // 0x2c469c: 0xc0b111c  jal         func_2C4470
    ctx->pc = 0x2C469Cu;
    SET_GPR_U32(ctx, 31, 0x2C46A4u);
    ctx->pc = 0x2C4470u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C4470u, 0x2C469Cu, 0x2C46A4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C46A4u;
label_2c46a4:
    // 0x2c46a4: 0x10000008  b           . + 4 + (0x8 << 2)
    ctx->pc = 0x2C46A4u;
    {
        const bool branch_taken_0x2c46a4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c46a4) {
            ctx->pc = 0x2C46C8u;
            goto label_2c46c8;
        }
    }
    ctx->pc = 0x2C46ACu;
label_2c46ac:
    // 0x2c46ac: 0xc0b1110  jal         func_2C4440
    ctx->pc = 0x2C46ACu;
    SET_GPR_U32(ctx, 31, 0x2C46B4u);
    ctx->pc = 0x2C4440u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C4440u, 0x2C46ACu, 0x2C46B4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C46B4u;
label_2c46b4:
    // 0x2c46b4: 0x10000004  b           . + 4 + (0x4 << 2)
    ctx->pc = 0x2C46B4u;
    {
        const bool branch_taken_0x2c46b4 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c46b4) {
            ctx->pc = 0x2C46C8u;
            goto label_2c46c8;
        }
    }
    ctx->pc = 0x2C46BCu;
label_2c46bc:
    // 0x2c46bc: 0x10000002  b           . + 4 + (0x2 << 2)
    ctx->pc = 0x2C46BCu;
    {
        const bool branch_taken_0x2c46bc = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C46C0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C46BCu;
        // 0x2c46c0: 0x24100001  addiu       $s0, $zero, 0x1 (Delay Slot)
        SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c46bc) {
            ctx->pc = 0x2C46C8u;
            goto label_2c46c8;
        }
    }
    ctx->pc = 0x2C46C4u;
label_2c46c4:
    // 0x2c46c4: 0x24100001  addiu       $s0, $zero, 0x1
    ctx->pc = 0x2c46c4u;
    SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
label_2c46c8:
    // 0x2c46c8: 0x8f8487d8  lw          $a0, -0x7828($gp)
    ctx->pc = 0x2c46c8u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
label_2c46cc:
    // 0x2c46cc: 0x200102d  daddu       $v0, $s0, $zero
    ctx->pc = 0x2c46ccu;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c46d0: 0x8c830000  lw          $v1, 0x0($a0)
    ctx->pc = 0x2c46d0u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 0)));
    // 0x2c46d4: 0x24630001  addiu       $v1, $v1, 0x1
    ctx->pc = 0x2c46d4u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 3), 1));
    // 0x2c46d8: 0xac830000  sw          $v1, 0x0($a0)
    ctx->pc = 0x2c46d8u;
    WRITE32(ADD32(GPR_U32(ctx, 4), 0), GPR_U32(ctx, 3));
label_2c46dc:
    // 0x2c46dc: 0xdfbf0010  ld          $ra, 0x10($sp)
    ctx->pc = 0x2c46dcu;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c46e0: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c46e0u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c46e4: 0x3e00008  jr          $ra
    ctx->pc = 0x2C46E4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C46E8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C46E4u;
        // 0x2c46e8: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C46E4u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C46ECu;
    // 0x2c46ec: 0x0  nop
    ctx->pc = 0x2c46ecu;
    // NOP
    ctx->pc = 0x2c46f0u;
}


// Function: sub_002C46F0
// Address: 0x2c46f0 - 0x2c4720
void sub_002C46F0_0x2c46f0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C46F0_0x2c46f0");
#endif

    switch (ctx->pc) {
        case 0x2c470cu: goto label_2c470c;
        default: break;
    }

    ctx->pc = 0x2c46f0u;

    // 0x2c46f0: 0x27bdfff0  addiu       $sp, $sp, -0x10
    ctx->pc = 0x2c46f0u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967280));
    // 0x2c46f4: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c46f4u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c46f8: 0x8f8487d8  lw          $a0, -0x7828($gp)
    ctx->pc = 0x2c46f8u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c46fc: 0x50800005  beql        $a0, $zero, . + 4 + (0x5 << 2)
    ctx->pc = 0x2C46FCu;
    {
        const bool branch_taken_0x2c46fc = (GPR_U64(ctx, 4) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c46fc) {
            ctx->pc = 0x2C4700u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C46FCu;
            // 0x2c4700: 0xdfbf0000  ld          $ra, 0x0($sp) (Delay Slot)
            SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C4714u;
            goto label_2c4714;
        }
    }
    ctx->pc = 0x2C4704u;
    // 0x2c4704: 0xc047b80  jal         func_11EE00
    ctx->pc = 0x2C4704u;
    SET_GPR_U32(ctx, 31, 0x2C470Cu);
    ctx->pc = 0x11EE00u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x11EE00u, 0x2C4704u, 0x2C470Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C470Cu;
label_2c470c:
    // 0x2c470c: 0xaf8087d8  sw          $zero, -0x7828($gp)
    ctx->pc = 0x2c470cu;
    WRITE32(ADD32(GPR_U32(ctx, 28), 4294936536), GPR_U32(ctx, 0));
    // 0x2c4710: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c4710u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
label_2c4714:
    // 0x2c4714: 0x24020001  addiu       $v0, $zero, 0x1
    ctx->pc = 0x2c4714u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c4718: 0x3e00008  jr          $ra
    ctx->pc = 0x2C4718u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C471Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C4718u;
        // 0x2c471c: 0x27bd0010  addiu       $sp, $sp, 0x10 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C4718u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C4720u;
}


// Function: sub_002C4720
// Address: 0x2c4720 - 0x2c49f0
void sub_002C4720_0x2c4720(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C4720_0x2c4720");
#endif

    switch (ctx->pc) {
        case 0x2c4840u: goto label_2c4840;
        case 0x2c4800u: goto label_2c4800;
        case 0x2c4740u: goto label_2c4740;
        case 0x2c4750u: goto label_2c4750;
        case 0x2c4760u: goto label_2c4760;
        case 0x2c4770u: goto label_2c4770;
        case 0x2c4778u: goto label_2c4778;
        case 0x2c4780u: goto label_2c4780;
        case 0x2c478cu: goto label_2c478c;
        case 0x2c4794u: goto label_2c4794;
        case 0x2c479cu: goto label_2c479c;
        case 0x2c47b0u: goto label_2c47b0;
        case 0x2c47b8u: goto label_2c47b8;
        case 0x2c47c0u: goto label_2c47c0;
        case 0x2c47c8u: goto label_2c47c8;
        case 0x2c47d0u: goto label_2c47d0;
        case 0x2c47d8u: goto label_2c47d8;
        case 0x2c47e0u: goto label_2c47e0;
        case 0x2c4814u: goto label_2c4814;
        case 0x2c485cu: goto label_2c485c;
        case 0x2c487cu: goto label_2c487c;
        case 0x2c48b4u: goto label_2c48b4;
        case 0x2c48bcu: goto label_2c48bc;
        case 0x2c48c4u: goto label_2c48c4;
        case 0x2c48d0u: goto label_2c48d0;
        case 0x2c48d8u: goto label_2c48d8;
        case 0x2c48e0u: goto label_2c48e0;
        case 0x2c48e8u: goto label_2c48e8;
        case 0x2c48f0u: goto label_2c48f0;
        case 0x2c48f8u: goto label_2c48f8;
        case 0x2c4900u: goto label_2c4900;
        case 0x2c4908u: goto label_2c4908;
        case 0x2c4918u: goto label_2c4918;
        case 0x2c4920u: goto label_2c4920;
        case 0x2c4938u: goto label_2c4938;
        case 0x2c4948u: goto label_2c4948;
        case 0x2c4950u: goto label_2c4950;
        case 0x2c4970u: goto label_2c4970;
        case 0x2c4988u: goto label_2c4988;
        case 0x2c49a8u: goto label_2c49a8;
        case 0x2c49b0u: goto label_2c49b0;
        case 0x2c49b8u: goto label_2c49b8;
        case 0x2c49c0u: goto label_2c49c0;
        case 0x2c49c8u: goto label_2c49c8;
        default: break;
    }

    ctx->pc = 0x2c4720u;

label_2c4720:
    // 0x2c4720: 0x27bdfff0  addiu       $sp, $sp, -0x10
    ctx->pc = 0x2c4720u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967280));
    // 0x2c4724: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c4724u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
    // 0x2c4728: 0x8f8287d8  lw          $v0, -0x7828($gp)
    ctx->pc = 0x2c4728u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 28), 4294936536)));
    // 0x2c472c: 0x54400009  bnel        $v0, $zero, . + 4 + (0x9 << 2)
    ctx->pc = 0x2C472Cu;
    {
        const bool branch_taken_0x2c472c = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c472c) {
            ctx->pc = 0x2C4730u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C472Cu;
            // 0x2c4730: 0x102d  daddu       $v0, $zero, $zero (Delay Slot)
            SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C4754u;
            goto label_2c4754;
        }
    }
    ctx->pc = 0x2C4734u;
    // 0x2c4734: 0x24040680  addiu       $a0, $zero, 0x680
    ctx->pc = 0x2c4734u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 1664));
    // 0x2c4738: 0xc047c84  jal         func_11F210
    ctx->pc = 0x2C4738u;
    SET_GPR_U32(ctx, 31, 0x2C4740u);
    ctx->pc = 0x2C473Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4738u;
    // 0x2c473c: 0x24050004  addiu       $a1, $zero, 0x4 (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 4));
    ctx->in_delay_slot = false;
    ctx->pc = 0x11F210u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x11F210u, 0x2C4738u, 0x2C4740u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4740u;
label_2c4740:
    // 0x2c4740: 0xaf8287d8  sw          $v0, -0x7828($gp)
    ctx->pc = 0x2c4740u;
    WRITE32(ADD32(GPR_U32(ctx, 28), 4294936536), GPR_U32(ctx, 2));
    // 0x2c4744: 0x40202d  daddu       $a0, $v0, $zero
    ctx->pc = 0x2c4744u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4748: 0xc047acc  jal         func_11EB30
    ctx->pc = 0x2C4748u;
    SET_GPR_U32(ctx, 31, 0x2C4750u);
    ctx->pc = 0x2C474Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4748u;
    // 0x2c474c: 0x24050680  addiu       $a1, $zero, 0x680 (Delay Slot)
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 1664));
    ctx->in_delay_slot = false;
    ctx->pc = 0x11EB30u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x11EB30u, 0x2C4748u, 0x2C4750u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4750u;
label_2c4750:
    // 0x2c4750: 0x24020001  addiu       $v0, $zero, 0x1
    ctx->pc = 0x2c4750u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
label_2c4754:
    // 0x2c4754: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c4754u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c4758: 0x3e00008  jr          $ra
    ctx->pc = 0x2C4758u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C475Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C4758u;
        // 0x2c475c: 0x27bd0010  addiu       $sp, $sp, 0x10 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C4758u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C4760u;
label_2c4760:
    // 0x2c4760: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c4760u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
    // 0x2c4764: 0xffbf0010  sd          $ra, 0x10($sp)
    ctx->pc = 0x2c4764u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 16), GPR_U64(ctx, 31));
    // 0x2c4768: 0xc0b11bc  jal         func_2C46F0
    ctx->pc = 0x2C4768u;
    SET_GPR_U32(ctx, 31, 0x2C4770u);
    ctx->pc = 0x2C476Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4768u;
    // 0x2c476c: 0x7fb00000  sq          $s0, 0x0($sp) (Delay Slot)
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C46F0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C46F0u, 0x2C4768u, 0x2C4770u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4770u;
label_2c4770:
    // 0x2c4770: 0xc09fb70  jal         func_27EDC0
    ctx->pc = 0x2C4770u;
    SET_GPR_U32(ctx, 31, 0x2C4778u);
    ctx->pc = 0x27EDC0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x27EDC0u, 0x2C4770u, 0x2C4778u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4778u;
label_2c4778:
    // 0x2c4778: 0xc073980  jal         func_1CE600
    ctx->pc = 0x2C4778u;
    SET_GPR_U32(ctx, 31, 0x2C4780u);
    ctx->pc = 0x1CE600u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE600u, 0x2C4778u, 0x2C4780u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4780u;
label_2c4780:
    // 0x2c4780: 0x40802d  daddu       $s0, $v0, $zero
    ctx->pc = 0x2c4780u;
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4784: 0x12000008  beqz        $s0, . + 4 + (0x8 << 2)
    ctx->pc = 0x2C4784u;
    {
        const bool branch_taken_0x2c4784 = (GPR_U64(ctx, 16) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4784) {
            ctx->pc = 0x2C47A8u;
            goto label_2c47a8;
        }
    }
    ctx->pc = 0x2C478Cu;
label_2c478c:
    // 0x2c478c: 0xc0739b4  jal         func_1CE6D0
    ctx->pc = 0x2C478Cu;
    SET_GPR_U32(ctx, 31, 0x2C4794u);
    ctx->pc = 0x2C4790u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C478Cu;
    // 0x2c4790: 0x8e040000  lw          $a0, 0x0($s0) (Delay Slot)
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 0)));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CE6D0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE6D0u, 0x2C478Cu, 0x2C4794u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4794u;
label_2c4794:
    // 0x2c4794: 0xc073a44  jal         func_1CE910
    ctx->pc = 0x2C4794u;
    SET_GPR_U32(ctx, 31, 0x2C479Cu);
    ctx->pc = 0x2C4798u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4794u;
    // 0x2c4798: 0x40202d  daddu       $a0, $v0, $zero (Delay Slot)
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1CE910u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CE910u, 0x2C4794u, 0x2C479Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C479Cu;
label_2c479c:
    // 0x2c479c: 0x8e10000c  lw          $s0, 0xC($s0)
    ctx->pc = 0x2c479cu;
    SET_GPR_S32(ctx, 16, (int32_t)READ32(ADD32(GPR_U32(ctx, 16), 12)));
    // 0x2c47a0: 0x1600fffa  bnez        $s0, . + 4 + (-0x6 << 2)
    ctx->pc = 0x2C47A0u;
    {
        const bool branch_taken_0x2c47a0 = (GPR_U64(ctx, 16) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c47a0) {
            ctx->pc = 0x2C478Cu;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c478c;
        }
    }
    ctx->pc = 0x2C47A8u;
label_2c47a8:
    // 0x2c47a8: 0xc051c00  jal         func_147000
    ctx->pc = 0x2C47A8u;
    SET_GPR_U32(ctx, 31, 0x2C47B0u);
    ctx->pc = 0x147000u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x147000u, 0x2C47A8u, 0x2C47B0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C47B0u;
label_2c47b0:
    // 0x2c47b0: 0xc099830  jal         func_2660C0
    ctx->pc = 0x2C47B0u;
    SET_GPR_U32(ctx, 31, 0x2C47B8u);
    ctx->pc = 0x2660C0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2660C0u, 0x2C47B0u, 0x2C47B8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C47B8u;
label_2c47b8:
    // 0x2c47b8: 0xc099734  jal         func_265CD0
    ctx->pc = 0x2C47B8u;
    SET_GPR_U32(ctx, 31, 0x2C47C0u);
    ctx->pc = 0x265CD0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x265CD0u, 0x2C47B8u, 0x2C47C0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C47C0u;
label_2c47c0:
    // 0x2c47c0: 0xc099740  jal         func_265D00
    ctx->pc = 0x2C47C0u;
    SET_GPR_U32(ctx, 31, 0x2C47C8u);
    ctx->pc = 0x265D00u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x265D00u, 0x2C47C0u, 0x2C47C8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C47C8u;
label_2c47c8:
    // 0x2c47c8: 0xc047b34  jal         func_11ECD0
    ctx->pc = 0x2C47C8u;
    SET_GPR_U32(ctx, 31, 0x2C47D0u);
    ctx->pc = 0x11ECD0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x11ECD0u, 0x2C47C8u, 0x2C47D0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C47D0u;
label_2c47d0:
    // 0x2c47d0: 0xc099318  jal         func_264C60
    ctx->pc = 0x2C47D0u;
    SET_GPR_U32(ctx, 31, 0x2C47D8u);
    ctx->pc = 0x264C60u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x264C60u, 0x2C47D0u, 0x2C47D8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C47D8u;
label_2c47d8:
    // 0x2c47d8: 0xc048070  jal         func_1201C0
    ctx->pc = 0x2C47D8u;
    SET_GPR_U32(ctx, 31, 0x2C47E0u);
    ctx->pc = 0x2C47DCu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C47D8u;
    // 0x2c47dc: 0x24040001  addiu       $a0, $zero, 0x1 (Delay Slot)
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1201C0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1201C0u, 0x2C47D8u, 0x2C47E0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C47E0u;
label_2c47e0:
    // 0x2c47e0: 0xdfbf0010  ld          $ra, 0x10($sp)
    ctx->pc = 0x2c47e0u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c47e4: 0x24020001  addiu       $v0, $zero, 0x1
    ctx->pc = 0x2c47e4u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c47e8: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c47e8u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c47ec: 0x3e00008  jr          $ra
    ctx->pc = 0x2C47ECu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C47F0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C47ECu;
        // 0x2c47f0: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C47ECu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C47F4u;
    // 0x2c47f4: 0x0  nop
    ctx->pc = 0x2c47f4u;
    // NOP
    // 0x2c47f8: 0x0  nop
    ctx->pc = 0x2c47f8u;
    // NOP
    // 0x2c47fc: 0x0  nop
    ctx->pc = 0x2c47fcu;
    // NOP
label_2c4800:
    // 0x2c4800: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c4800u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
    // 0x2c4804: 0xffbf0010  sd          $ra, 0x10($sp)
    ctx->pc = 0x2c4804u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 16), GPR_U64(ctx, 31));
    // 0x2c4808: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c4808u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c480c: 0xc0b1188  jal         func_2C4620
    ctx->pc = 0x2C480Cu;
    SET_GPR_U32(ctx, 31, 0x2C4814u);
    ctx->pc = 0x2C4810u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C480Cu;
    // 0x2c4810: 0x802d  daddu       $s0, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C4620u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C4620u, 0x2C480Cu, 0x2C4814u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4814u;
label_2c4814:
    // 0x2c4814: 0x50400003  beql        $v0, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C4814u;
    {
        const bool branch_taken_0x2c4814 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4814) {
            ctx->pc = 0x2C4818u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C4814u;
            // 0x2c4818: 0x200102d  daddu       $v0, $s0, $zero (Delay Slot)
            SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C4824u;
            goto label_2c4824;
        }
    }
    ctx->pc = 0x2C481Cu;
    // 0x2c481c: 0x24100001  addiu       $s0, $zero, 0x1
    ctx->pc = 0x2c481cu;
    SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c4820: 0x200102d  daddu       $v0, $s0, $zero
    ctx->pc = 0x2c4820u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
label_2c4824:
    // 0x2c4824: 0xdfbf0010  ld          $ra, 0x10($sp)
    ctx->pc = 0x2c4824u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c4828: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c4828u;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c482c: 0x3e00008  jr          $ra
    ctx->pc = 0x2C482Cu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C4830u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C482Cu;
        // 0x2c4830: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C482Cu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C4834u;
    // 0x2c4834: 0x0  nop
    ctx->pc = 0x2c4834u;
    // NOP
    // 0x2c4838: 0x0  nop
    ctx->pc = 0x2c4838u;
    // NOP
    // 0x2c483c: 0x0  nop
    ctx->pc = 0x2c483cu;
    // NOP
label_2c4840:
    // 0x2c4840: 0x27bdffd0  addiu       $sp, $sp, -0x30
    ctx->pc = 0x2c4840u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967248));
    // 0x2c4844: 0xffbf0020  sd          $ra, 0x20($sp)
    ctx->pc = 0x2c4844u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 32), GPR_U64(ctx, 31));
    // 0x2c4848: 0x7fb10010  sq          $s1, 0x10($sp)
    ctx->pc = 0x2c4848u;
    WRITE128(ADD32(GPR_U32(ctx, 29), 16), GPR_VEC(ctx, 17));
    // 0x2c484c: 0x7fb00000  sq          $s0, 0x0($sp)
    ctx->pc = 0x2c484cu;
    WRITE128(ADD32(GPR_U32(ctx, 29), 0), GPR_VEC(ctx, 16));
    // 0x2c4850: 0x80882d  daddu       $s1, $a0, $zero
    ctx->pc = 0x2c4850u;
    SET_GPR_U64(ctx, 17, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4854: 0xc048050  jal         func_120140
    ctx->pc = 0x2C4854u;
    SET_GPR_U32(ctx, 31, 0x2C485Cu);
    ctx->pc = 0x2C4858u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4854u;
    // 0x2c4858: 0x802d  daddu       $s0, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x120140u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x120140u, 0x2C4854u, 0x2C485Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C485Cu;
label_2c485c:
    // 0x2c485c: 0x2404003c  addiu       $a0, $zero, 0x3C
    ctx->pc = 0x2c485cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 60));
    // 0x2c4860: 0x3c050030  lui         $a1, 0x30
    ctx->pc = 0x2c4860u;
    SET_GPR_S32(ctx, 5, (int32_t)((uint32_t)48 << 16));
    // 0x2c4864: 0x44001b  divu        $zero, $v0, $a0
    ctx->pc = 0x2c4864u;
    { uint32_t divisor = GPR_U32(ctx, 4); if (divisor != 0) { ctx->lo = (uint64_t)(int64_t)(int32_t)(GPR_U32(ctx, 2) / divisor); ctx->hi = (uint64_t)(int64_t)(int32_t)(GPR_U32(ctx, 2) % divisor); } else { ctx->lo = 0xFFFFFFFFFFFFFFFFull; ctx->hi = (uint64_t)(int64_t)(int32_t)GPR_U32(ctx,2); } }
    // 0x2c4868: 0x3c030001  lui         $v1, 0x1
    ctx->pc = 0x2c4868u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)1 << 16));
    // 0x2c486c: 0x24a5bf70  addiu       $a1, $a1, -0x4090
    ctx->pc = 0x2c486cu;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 4294950768));
    // 0x2c4870: 0x3010  mfhi        $a2
    ctx->pc = 0x2c4870u;
    SET_GPR_U64(ctx, 6, ctx->hi);
    // 0x2c4874: 0xc0a3e44  jal         func_28F910
    ctx->pc = 0x2C4874u;
    SET_GPR_U32(ctx, 31, 0x2C487Cu);
    ctx->pc = 0x2C4878u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4874u;
    // 0x2c4878: 0x34640002  ori         $a0, $v1, 0x2 (Delay Slot)
    SET_GPR_U64(ctx, 4, GPR_U64(ctx, 3) | (uint64_t)(uint16_t)2);
    ctx->in_delay_slot = false;
    ctx->pc = 0x28F910u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x28F910u, 0x2C4874u, 0x2C487Cu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C487Cu;
label_2c487c:
    // 0x2c487c: 0x8e230008  lw          $v1, 0x8($s1)
    ctx->pc = 0x2c487cu;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 17), 8)));
    // 0x2c4880: 0x24020003  addiu       $v0, $zero, 0x3
    ctx->pc = 0x2c4880u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 3));
    // 0x2c4884: 0x5062004a  beql        $v1, $v0, . + 4 + (0x4A << 2)
    ctx->pc = 0x2C4884u;
    {
        const bool branch_taken_0x2c4884 = (GPR_U64(ctx, 3) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c4884) {
            ctx->pc = 0x2C4888u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C4884u;
            // 0x2c4888: 0x24040018  addiu       $a0, $zero, 0x18 (Delay Slot)
            SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 24));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C49B0u;
            goto label_2c49b0;
        }
    }
    ctx->pc = 0x2C488Cu;
    // 0x2c488c: 0x24020002  addiu       $v0, $zero, 0x2
    ctx->pc = 0x2c488cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 2));
    // 0x2c4890: 0x5062002d  beql        $v1, $v0, . + 4 + (0x2D << 2)
    ctx->pc = 0x2C4890u;
    {
        const bool branch_taken_0x2c4890 = (GPR_U64(ctx, 3) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c4890) {
            ctx->pc = 0x2C4894u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C4890u;
            // 0x2c4894: 0x8e240014  lw          $a0, 0x14($s1) (Delay Slot)
            SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 17), 20)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C4948u;
            goto label_2c4948;
        }
    }
    ctx->pc = 0x2C4898u;
    // 0x2c4898: 0x24020001  addiu       $v0, $zero, 0x1
    ctx->pc = 0x2c4898u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c489c: 0x5062001e  beql        $v1, $v0, . + 4 + (0x1E << 2)
    ctx->pc = 0x2C489Cu;
    {
        const bool branch_taken_0x2c489c = (GPR_U64(ctx, 3) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c489c) {
            ctx->pc = 0x2C48A0u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C489Cu;
            // 0x2c48a0: 0x8e24000c  lw          $a0, 0xC($s1) (Delay Slot)
            SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 17), 12)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C4918u;
            goto label_2c4918;
        }
    }
    ctx->pc = 0x2C48A4u;
    // 0x2c48a4: 0x50600003  beql        $v1, $zero, . + 4 + (0x3 << 2)
    ctx->pc = 0x2C48A4u;
    {
        const bool branch_taken_0x2c48a4 = (GPR_U64(ctx, 3) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c48a4) {
            ctx->pc = 0x2C48A8u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C48A4u;
            // 0x2c48a8: 0x3c040004  lui         $a0, 0x4 (Delay Slot)
            SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)4 << 16));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C48B4u;
            goto label_2c48b4;
        }
    }
    ctx->pc = 0x2C48ACu;
    // 0x2c48ac: 0x10000049  b           . + 4 + (0x49 << 2)
    ctx->pc = 0x2C48ACu;
    {
        const bool branch_taken_0x2c48ac = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C48B0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C48ACu;
        // 0x2c48b0: 0x200102d  daddu       $v0, $s0, $zero (Delay Slot)
        SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c48ac) {
            ctx->pc = 0x2C49D4u;
            goto label_2c49d4;
        }
    }
    ctx->pc = 0x2C48B4u;
label_2c48b4:
    // 0x2c48b4: 0xc0993b0  jal         func_264EC0
    ctx->pc = 0x2C48B4u;
    SET_GPR_U32(ctx, 31, 0x2C48BCu);
    ctx->pc = 0x264EC0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x264EC0u, 0x2C48B4u, 0x2C48BCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C48BCu;
label_2c48bc:
    // 0x2c48bc: 0xc09b698  jal         func_26DA60
    ctx->pc = 0x2C48BCu;
    SET_GPR_U32(ctx, 31, 0x2C48C4u);
    ctx->pc = 0x26DA60u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x26DA60u, 0x2C48BCu, 0x2C48C4u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C48C4u;
label_2c48c4:
    // 0x2c48c4: 0x40202d  daddu       $a0, $v0, $zero
    ctx->pc = 0x2c48c4u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c48c8: 0xc09b6a0  jal         func_26DA80
    ctx->pc = 0x2C48C8u;
    SET_GPR_U32(ctx, 31, 0x2C48D0u);
    ctx->pc = 0x2C48CCu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C48C8u;
    // 0x2c48cc: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x26DA80u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x26DA80u, 0x2C48C8u, 0x2C48D0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C48D0u;
label_2c48d0:
    // 0x2c48d0: 0xc0b11c8  jal         func_2C4720
    ctx->pc = 0x2C48D0u;
    SET_GPR_U32(ctx, 31, 0x2C48D8u);
    ctx->pc = 0x2C4720u;
    goto label_2c4720;
    ctx->pc = 0x2C48D8u;
label_2c48d8:
    // 0x2c48d8: 0xc0992e0  jal         func_264B80
    ctx->pc = 0x2C48D8u;
    SET_GPR_U32(ctx, 31, 0x2C48E0u);
    ctx->pc = 0x264B80u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x264B80u, 0x2C48D8u, 0x2C48E0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C48E0u;
label_2c48e0:
    // 0x2c48e0: 0xc072de8  jal         func_1CB7A0
    ctx->pc = 0x2C48E0u;
    SET_GPR_U32(ctx, 31, 0x2C48E8u);
    ctx->pc = 0x1CB7A0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1CB7A0u, 0x2C48E0u, 0x2C48E8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C48E8u;
label_2c48e8:
    // 0x2c48e8: 0xc099318  jal         func_264C60
    ctx->pc = 0x2C48E8u;
    SET_GPR_U32(ctx, 31, 0x2C48F0u);
    ctx->pc = 0x264C60u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x264C60u, 0x2C48E8u, 0x2C48F0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C48F0u;
label_2c48f0:
    // 0x2c48f0: 0xc09973c  jal         func_265CF0
    ctx->pc = 0x2C48F0u;
    SET_GPR_U32(ctx, 31, 0x2C48F8u);
    ctx->pc = 0x265CF0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x265CF0u, 0x2C48F0u, 0x2C48F8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C48F8u;
label_2c48f8:
    // 0x2c48f8: 0xc097198  jal         func_25C660
    ctx->pc = 0x2C48F8u;
    SET_GPR_U32(ctx, 31, 0x2C4900u);
    ctx->pc = 0x25C660u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x25C660u, 0x2C48F8u, 0x2C4900u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4900u;
label_2c4900:
    // 0x2c4900: 0xc09715c  jal         func_25C570
    ctx->pc = 0x2C4900u;
    SET_GPR_U32(ctx, 31, 0x2C4908u);
    ctx->pc = 0x25C570u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x25C570u, 0x2C4900u, 0x2C4908u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4908u;
label_2c4908:
    // 0x2c4908: 0x24020001  addiu       $v0, $zero, 0x1
    ctx->pc = 0x2c4908u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    // 0x2c490c: 0xae220008  sw          $v0, 0x8($s1)
    ctx->pc = 0x2c490cu;
    WRITE32(ADD32(GPR_U32(ctx, 17), 8), GPR_U32(ctx, 2));
    // 0x2c4910: 0x1000002f  b           . + 4 + (0x2F << 2)
    ctx->pc = 0x2C4910u;
    {
        const bool branch_taken_0x2c4910 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C4914u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C4910u;
        // 0x2c4914: 0xae20000c  sw          $zero, 0xC($s1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 17), 12), GPR_U32(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c4910) {
            ctx->pc = 0x2C49D0u;
            goto label_2c49d0;
        }
    }
    ctx->pc = 0x2C4918u;
label_2c4918:
    // 0x2c4918: 0xc0b127c  jal         func_2C49F0
    ctx->pc = 0x2C4918u;
    SET_GPR_U32(ctx, 31, 0x2C4920u);
    ctx->pc = 0x2C49F0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C49F0u, 0x2C4918u, 0x2C4920u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4920u;
label_2c4920:
    // 0x2c4920: 0x8c440004  lw          $a0, 0x4($v0)
    ctx->pc = 0x2c4920u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 4)));
    // 0x2c4924: 0x302d  daddu       $a2, $zero, $zero
    ctx->pc = 0x2c4924u;
    SET_GPR_U64(ctx, 6, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    // 0x2c4928: 0x94450008  lhu         $a1, 0x8($v0)
    ctx->pc = 0x2c4928u;
    SET_GPR_ZE32(ctx, 5, (uint16_t)READ16(ADD32(GPR_U32(ctx, 2), 8)));
    // 0x2c492c: 0x24070003  addiu       $a3, $zero, 0x3
    ctx->pc = 0x2c492cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 3));
    // 0x2c4930: 0xc051134  jal         func_1444D0
    ctx->pc = 0x2C4930u;
    SET_GPR_U32(ctx, 31, 0x2C4938u);
    ctx->pc = 0x2C4934u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4930u;
    // 0x2c4934: 0x24080005  addiu       $t0, $zero, 0x5 (Delay Slot)
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 5));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1444D0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1444D0u, 0x2C4930u, 0x2C4938u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4938u;
label_2c4938:
    // 0x2c4938: 0xae220014  sw          $v0, 0x14($s1)
    ctx->pc = 0x2c4938u;
    WRITE32(ADD32(GPR_U32(ctx, 17), 20), GPR_U32(ctx, 2));
    // 0x2c493c: 0x24020002  addiu       $v0, $zero, 0x2
    ctx->pc = 0x2c493cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 2));
    // 0x2c4940: 0x10000023  b           . + 4 + (0x23 << 2)
    ctx->pc = 0x2C4940u;
    {
        const bool branch_taken_0x2c4940 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C4944u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C4940u;
        // 0x2c4944: 0xae220008  sw          $v0, 0x8($s1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 17), 8), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c4940) {
            ctx->pc = 0x2C49D0u;
            goto label_2c49d0;
        }
    }
    ctx->pc = 0x2C4948u;
label_2c4948:
    // 0x2c4948: 0xc051b1c  jal         func_146C70
    ctx->pc = 0x2C4948u;
    SET_GPR_U32(ctx, 31, 0x2C4950u);
    ctx->pc = 0x146C70u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x146C70u, 0x2C4948u, 0x2C4950u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4950u;
label_2c4950:
    // 0x2c4950: 0x1040001f  beqz        $v0, . + 4 + (0x1F << 2)
    ctx->pc = 0x2C4950u;
    {
        const bool branch_taken_0x2c4950 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c4950) {
            ctx->pc = 0x2C49D0u;
            goto label_2c49d0;
        }
    }
    ctx->pc = 0x2C4958u;
    // 0x2c4958: 0x8e240014  lw          $a0, 0x14($s1)
    ctx->pc = 0x2c4958u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 17), 20)));
    // 0x2c495c: 0x2402ffff  addiu       $v0, $zero, -0x1
    ctx->pc = 0x2c495cu;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967295));
    // 0x2c4960: 0x50820006  beql        $a0, $v0, . + 4 + (0x6 << 2)
    ctx->pc = 0x2C4960u;
    {
        const bool branch_taken_0x2c4960 = (GPR_U64(ctx, 4) == GPR_U64(ctx, 2));
        if (branch_taken_0x2c4960) {
            ctx->pc = 0x2C4964u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C4960u;
            // 0x2c4964: 0x8e22000c  lw          $v0, 0xC($s1) (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 17), 12)));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C497Cu;
            goto label_2c497c;
        }
    }
    ctx->pc = 0x2C4968u;
    // 0x2c4968: 0xc051b38  jal         func_146CE0
    ctx->pc = 0x2C4968u;
    SET_GPR_U32(ctx, 31, 0x2C4970u);
    ctx->pc = 0x146CE0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x146CE0u, 0x2C4968u, 0x2C4970u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4970u;
label_2c4970:
    // 0x2c4970: 0x2402ffff  addiu       $v0, $zero, -0x1
    ctx->pc = 0x2c4970u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967295));
    // 0x2c4974: 0xae220014  sw          $v0, 0x14($s1)
    ctx->pc = 0x2c4974u;
    WRITE32(ADD32(GPR_U32(ctx, 17), 20), GPR_U32(ctx, 2));
    // 0x2c4978: 0x8e22000c  lw          $v0, 0xC($s1)
    ctx->pc = 0x2c4978u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 17), 12)));
label_2c497c:
    // 0x2c497c: 0x24440001  addiu       $a0, $v0, 0x1
    ctx->pc = 0x2c497cu;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 2), 1));
    // 0x2c4980: 0xc0b127c  jal         func_2C49F0
    ctx->pc = 0x2C4980u;
    SET_GPR_U32(ctx, 31, 0x2C4988u);
    ctx->pc = 0x2C4984u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C4980u;
    // 0x2c4984: 0xae24000c  sw          $a0, 0xC($s1) (Delay Slot)
    WRITE32(ADD32(GPR_U32(ctx, 17), 12), GPR_U32(ctx, 4));
    ctx->in_delay_slot = false;
    ctx->pc = 0x2C49F0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x2C49F0u, 0x2C4980u, 0x2C4988u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C4988u;
label_2c4988:
    // 0x2c4988: 0x94430008  lhu         $v1, 0x8($v0)
    ctx->pc = 0x2c4988u;
    SET_GPR_ZE32(ctx, 3, (uint16_t)READ16(ADD32(GPR_U32(ctx, 2), 8)));
    // 0x2c498c: 0x3402ffff  ori         $v0, $zero, 0xFFFF
    ctx->pc = 0x2c498cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 0) | (uint64_t)(uint16_t)65535);
    // 0x2c4990: 0x54620005  bnel        $v1, $v0, . + 4 + (0x5 << 2)
    ctx->pc = 0x2C4990u;
    {
        const bool branch_taken_0x2c4990 = (GPR_U64(ctx, 3) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c4990) {
            ctx->pc = 0x2C4994u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C4990u;
            // 0x2c4994: 0x24020001  addiu       $v0, $zero, 0x1 (Delay Slot)
            SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C49A8u;
            goto label_2c49a8;
        }
    }
    ctx->pc = 0x2C4998u;
    // 0x2c4998: 0x24020003  addiu       $v0, $zero, 0x3
    ctx->pc = 0x2c4998u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 3));
    // 0x2c499c: 0xae220008  sw          $v0, 0x8($s1)
    ctx->pc = 0x2c499cu;
    WRITE32(ADD32(GPR_U32(ctx, 17), 8), GPR_U32(ctx, 2));
    // 0x2c49a0: 0x1000000b  b           . + 4 + (0xB << 2)
    ctx->pc = 0x2C49A0u;
    {
        const bool branch_taken_0x2c49a0 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C49A4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C49A0u;
        // 0x2c49a4: 0xae20000c  sw          $zero, 0xC($s1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 17), 12), GPR_U32(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c49a0) {
            ctx->pc = 0x2C49D0u;
            goto label_2c49d0;
        }
    }
    ctx->pc = 0x2C49A8u;
label_2c49a8:
    // 0x2c49a8: 0x10000009  b           . + 4 + (0x9 << 2)
    ctx->pc = 0x2C49A8u;
    {
        const bool branch_taken_0x2c49a8 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C49ACu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C49A8u;
        // 0x2c49ac: 0xae220008  sw          $v0, 0x8($s1) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 17), 8), GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c49a8) {
            ctx->pc = 0x2C49D0u;
            goto label_2c49d0;
        }
    }
    ctx->pc = 0x2C49B0u;
label_2c49b0:
    // 0x2c49b0: 0xc09fb84  jal         func_27EE10
    ctx->pc = 0x2C49B0u;
    SET_GPR_U32(ctx, 31, 0x2C49B8u);
    ctx->pc = 0x2C49B4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C49B0u;
    // 0x2c49b4: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x27EE10u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x27EE10u, 0x2C49B0u, 0x2C49B8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C49B8u;
label_2c49b8:
    // 0x2c49b8: 0xc048070  jal         func_1201C0
    ctx->pc = 0x2C49B8u;
    SET_GPR_U32(ctx, 31, 0x2C49C0u);
    ctx->pc = 0x2C49BCu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C49B8u;
    // 0x2c49bc: 0x24040001  addiu       $a0, $zero, 0x1 (Delay Slot)
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    ctx->in_delay_slot = false;
    ctx->pc = 0x1201C0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x1201C0u, 0x2C49B8u, 0x2C49C0u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C49C0u;
label_2c49c0:
    // 0x2c49c0: 0xc0482b8  jal         func_120AE0
    ctx->pc = 0x2C49C0u;
    SET_GPR_U32(ctx, 31, 0x2C49C8u);
    ctx->pc = 0x2C49C4u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C49C0u;
    // 0x2c49c4: 0x24040001  addiu       $a0, $zero, 0x1 (Delay Slot)
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
    ctx->in_delay_slot = false;
    ctx->pc = 0x120AE0u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x120AE0u, 0x2C49C0u, 0x2C49C8u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C49C8u;
label_2c49c8:
    // 0x2c49c8: 0xae20000c  sw          $zero, 0xC($s1)
    ctx->pc = 0x2c49c8u;
    WRITE32(ADD32(GPR_U32(ctx, 17), 12), GPR_U32(ctx, 0));
    // 0x2c49cc: 0x24100001  addiu       $s0, $zero, 0x1
    ctx->pc = 0x2c49ccu;
    SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
label_2c49d0:
    // 0x2c49d0: 0x200102d  daddu       $v0, $s0, $zero
    ctx->pc = 0x2c49d0u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
label_2c49d4:
    // 0x2c49d4: 0xdfbf0020  ld          $ra, 0x20($sp)
    ctx->pc = 0x2c49d4u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 32)));
    // 0x2c49d8: 0x7bb10010  lq          $s1, 0x10($sp)
    ctx->pc = 0x2c49d8u;
    SET_GPR_VEC(ctx, 17, READ128(ADD32(GPR_U32(ctx, 29), 16)));
    // 0x2c49dc: 0x7bb00000  lq          $s0, 0x0($sp)
    ctx->pc = 0x2c49dcu;
    SET_GPR_VEC(ctx, 16, READ128(ADD32(GPR_U32(ctx, 29), 0)));
    // 0x2c49e0: 0x3e00008  jr          $ra
    ctx->pc = 0x2C49E0u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C49E4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C49E0u;
        // 0x2c49e4: 0x27bd0030  addiu       $sp, $sp, 0x30 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 48));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C49E0u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C49E8u;
    // 0x2c49e8: 0x0  nop
    ctx->pc = 0x2c49e8u;
    // NOP
    // 0x2c49ec: 0x0  nop
    ctx->pc = 0x2c49ecu;
    // NOP
    ctx->pc = 0x2c49f0u;
}


void sub_002C49F0_0x2c49f0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef _DEBUG
    PS_LOG_ENTRY("sub_002C49F0_0x2c49f0");
#endif
    ctx->pc = getRegU32(ctx, 31);
    ps2_stubs::TODO_NAMED("sub_002C49F0", rdram, ctx, runtime); 
}

// Function: sub_002C4B04
// Address: 0x2c4b04 - 0x2c4be0
void sub_002C4B04_0x2c4b04(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C4B04_0x2c4b04");
#endif

    ctx->pc = 0x2c4b04u;

    // 0x2c4b04: 0x30303133  andi        $s0, $at, 0x3133
    ctx->pc = 0x2c4b04u;
    SET_GPR_U64(ctx, 16, GPR_U64(ctx, 1) & (uint64_t)(uint16_t)12595);
    // 0x2c4b08: 0x0  nop
    ctx->pc = 0x2c4b08u;
    // NOP
    // 0x2c4b0c: 0x39b100  .word       0x0039B100                   # sll         $s6, $t9, 4 # 00200000 <InstrIdType: CPU_SPECIAL>
    ctx->pc = 0x2c4b0cu;
    SET_GPR_S32(ctx, 22, (int32_t)SLL32(GPR_U32(ctx, 25), 4));
    // 0x2c4b10: 0x0  nop
    ctx->pc = 0x2c4b10u;
    // NOP
    // 0x2c4b14: 0x0  nop
    ctx->pc = 0x2c4b14u;
    // NOP
    // 0x2c4b18: 0x0  nop
    ctx->pc = 0x2c4b18u;
    // NOP
    // 0x2c4b1c: 0x0  nop
    ctx->pc = 0x2c4b1cu;
    // NOP
    // 0x2c4b20: 0x0  nop
    ctx->pc = 0x2c4b20u;
    // NOP
    // 0x2c4b24: 0x0  nop
    ctx->pc = 0x2c4b24u;
    // NOP
    // 0x2c4b28: 0x0  nop
    ctx->pc = 0x2c4b28u;
    // NOP
    // 0x2c4b2c: 0x0  nop
    ctx->pc = 0x2c4b2cu;
    // NOP
    // 0x2c4b30: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b30u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b34: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b34u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b38: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b38u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b3c: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b3cu;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b40: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b40u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b44: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b44u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b48: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b48u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b4c: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b4cu;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b50: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b50u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b54: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b54u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b58: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b58u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b5c: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b5cu;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b60: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b60u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b64: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b64u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b68: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b68u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b6c: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b6cu;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b70: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b70u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b74: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b74u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b78: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b78u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b7c: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b7cu;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b80: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b80u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b84: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b84u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b88: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b88u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b8c: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b8cu;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b90: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b90u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b94: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b94u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b98: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b98u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4b9c: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4b9cu;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4ba0: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4ba0u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4ba4: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4ba4u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4ba8: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4ba8u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4bac: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4bacu;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4bb0: 0x0  nop
    ctx->pc = 0x2c4bb0u;
    // NOP
    // 0x2c4bb4: 0x0  nop
    ctx->pc = 0x2c4bb4u;
    // NOP
    // 0x2c4bb8: 0x0  nop
    ctx->pc = 0x2c4bb8u;
    // NOP
    // 0x2c4bbc: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4bbcu;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4bc0: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4bc0u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4bc4: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4bc4u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4bc8: 0x2ee758  .word       0x002EE758                   # mult        $gp, $at, $t6 # 00000740 <InstrIdType: R5900_SPECIAL>
    ctx->pc = 0x2c4bc8u;
    { int64_t result = (int64_t)GPR_S32(ctx, 1) * (int64_t)GPR_S32(ctx, 14); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); SET_GPR_S32(ctx, 28, (int32_t)result); }
    // 0x2c4bcc: 0x0  nop
    ctx->pc = 0x2c4bccu;
    // NOP
    // 0x2c4bd0: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4bd0u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4bd4: 0x0  nop
    ctx->pc = 0x2c4bd4u;
    // NOP
    // 0x2c4bd8: 0xffffffff  sd          $ra, -0x1($ra)
    ctx->pc = 0x2c4bd8u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294967295), GPR_U64(ctx, 31));
    // 0x2c4bdc: 0x2ee970  tge         $at, $t6, 933
    ctx->pc = 0x2c4bdcu;
    if (GPR_S64(ctx, 1) >= GPR_S64(ctx, 14)) { runtime->handleTrap(rdram, ctx); }
    ctx->pc = 0x2c4be0u;
}


void sub_002C4BE0_0x2c4be0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef _DEBUG
    PS_LOG_ENTRY("sub_002C4BE0_0x2c4be0");
#endif
    ctx->pc = getRegU32(ctx, 31);
    ps2_stubs::TODO_NAMED("sub_002C4BE0", rdram, ctx, runtime); 
}

// Function: sub_002C5250
// Address: 0x2c5250 - 0x2c5a10
void sub_002C5250_0x2c5250(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C5250_0x2c5250");
#endif

    switch (ctx->pc) {
        case 0x2c5250u: goto label_2c5250;
        case 0x2c5254u: goto label_2c5254;
        case 0x2c5258u: goto label_2c5258;
        case 0x2c525cu: goto label_2c525c;
        case 0x2c5260u: goto label_2c5260;
        case 0x2c5264u: goto label_2c5264;
        case 0x2c5268u: goto label_2c5268;
        case 0x2c526cu: goto label_2c526c;
        case 0x2c5270u: goto label_2c5270;
        case 0x2c5274u: goto label_2c5274;
        case 0x2c5278u: goto label_2c5278;
        case 0x2c527cu: goto label_2c527c;
        case 0x2c5280u: goto label_2c5280;
        case 0x2c5284u: goto label_2c5284;
        case 0x2c5288u: goto label_2c5288;
        case 0x2c528cu: goto label_2c528c;
        case 0x2c5290u: goto label_2c5290;
        case 0x2c5294u: goto label_2c5294;
        case 0x2c5298u: goto label_2c5298;
        case 0x2c529cu: goto label_2c529c;
        case 0x2c52a0u: goto label_2c52a0;
        case 0x2c52a4u: goto label_2c52a4;
        case 0x2c52a8u: goto label_2c52a8;
        case 0x2c52acu: goto label_2c52ac;
        case 0x2c52b0u: goto label_2c52b0;
        case 0x2c52b4u: goto label_2c52b4;
        case 0x2c52b8u: goto label_2c52b8;
        case 0x2c52bcu: goto label_2c52bc;
        case 0x2c52c0u: goto label_2c52c0;
        case 0x2c52c4u: goto label_2c52c4;
        case 0x2c52c8u: goto label_2c52c8;
        case 0x2c52ccu: goto label_2c52cc;
        case 0x2c52d0u: goto label_2c52d0;
        case 0x2c52d4u: goto label_2c52d4;
        case 0x2c52d8u: goto label_2c52d8;
        case 0x2c52dcu: goto label_2c52dc;
        case 0x2c52e0u: goto label_2c52e0;
        case 0x2c52e4u: goto label_2c52e4;
        case 0x2c52e8u: goto label_2c52e8;
        case 0x2c52ecu: goto label_2c52ec;
        case 0x2c52f0u: goto label_2c52f0;
        case 0x2c52f4u: goto label_2c52f4;
        case 0x2c52f8u: goto label_2c52f8;
        case 0x2c52fcu: goto label_2c52fc;
        case 0x2c5300u: goto label_2c5300;
        case 0x2c5304u: goto label_2c5304;
        case 0x2c5308u: goto label_2c5308;
        case 0x2c530cu: goto label_2c530c;
        case 0x2c5310u: goto label_2c5310;
        case 0x2c5314u: goto label_2c5314;
        case 0x2c5318u: goto label_2c5318;
        case 0x2c531cu: goto label_2c531c;
        case 0x2c5320u: goto label_2c5320;
        case 0x2c5324u: goto label_2c5324;
        case 0x2c5328u: goto label_2c5328;
        case 0x2c532cu: goto label_2c532c;
        case 0x2c5330u: goto label_2c5330;
        case 0x2c5334u: goto label_2c5334;
        case 0x2c5338u: goto label_2c5338;
        case 0x2c533cu: goto label_2c533c;
        case 0x2c5340u: goto label_2c5340;
        case 0x2c5344u: goto label_2c5344;
        case 0x2c5348u: goto label_2c5348;
        case 0x2c534cu: goto label_2c534c;
        case 0x2c5350u: goto label_2c5350;
        case 0x2c5354u: goto label_2c5354;
        case 0x2c5358u: goto label_2c5358;
        case 0x2c535cu: goto label_2c535c;
        case 0x2c5360u: goto label_2c5360;
        case 0x2c5364u: goto label_2c5364;
        case 0x2c5368u: goto label_2c5368;
        case 0x2c536cu: goto label_2c536c;
        case 0x2c5370u: goto label_2c5370;
        case 0x2c5374u: goto label_2c5374;
        case 0x2c5378u: goto label_2c5378;
        case 0x2c537cu: goto label_2c537c;
        case 0x2c5380u: goto label_2c5380;
        case 0x2c5384u: goto label_2c5384;
        case 0x2c5388u: goto label_2c5388;
        case 0x2c538cu: goto label_2c538c;
        case 0x2c5390u: goto label_2c5390;
        case 0x2c5394u: goto label_2c5394;
        case 0x2c5398u: goto label_2c5398;
        case 0x2c539cu: goto label_2c539c;
        case 0x2c53a0u: goto label_2c53a0;
        case 0x2c53a4u: goto label_2c53a4;
        case 0x2c53a8u: goto label_2c53a8;
        case 0x2c53acu: goto label_2c53ac;
        case 0x2c53b0u: goto label_2c53b0;
        case 0x2c53b4u: goto label_2c53b4;
        case 0x2c53b8u: goto label_2c53b8;
        case 0x2c53bcu: goto label_2c53bc;
        case 0x2c53c0u: goto label_2c53c0;
        case 0x2c53c4u: goto label_2c53c4;
        case 0x2c53c8u: goto label_2c53c8;
        case 0x2c53ccu: goto label_2c53cc;
        case 0x2c53d0u: goto label_2c53d0;
        case 0x2c53d4u: goto label_2c53d4;
        case 0x2c53d8u: goto label_2c53d8;
        case 0x2c53dcu: goto label_2c53dc;
        case 0x2c53e0u: goto label_2c53e0;
        case 0x2c53e4u: goto label_2c53e4;
        case 0x2c53e8u: goto label_2c53e8;
        case 0x2c53ecu: goto label_2c53ec;
        case 0x2c53f0u: goto label_2c53f0;
        case 0x2c53f4u: goto label_2c53f4;
        case 0x2c53f8u: goto label_2c53f8;
        case 0x2c53fcu: goto label_2c53fc;
        case 0x2c5400u: goto label_2c5400;
        case 0x2c5404u: goto label_2c5404;
        case 0x2c5408u: goto label_2c5408;
        case 0x2c540cu: goto label_2c540c;
        case 0x2c5410u: goto label_2c5410;
        case 0x2c5414u: goto label_2c5414;
        case 0x2c5418u: goto label_2c5418;
        case 0x2c541cu: goto label_2c541c;
        case 0x2c5420u: goto label_2c5420;
        case 0x2c5424u: goto label_2c5424;
        case 0x2c5428u: goto label_2c5428;
        case 0x2c542cu: goto label_2c542c;
        case 0x2c5430u: goto label_2c5430;
        case 0x2c5434u: goto label_2c5434;
        case 0x2c5438u: goto label_2c5438;
        case 0x2c543cu: goto label_2c543c;
        case 0x2c5440u: goto label_2c5440;
        case 0x2c5444u: goto label_2c5444;
        case 0x2c5448u: goto label_2c5448;
        case 0x2c544cu: goto label_2c544c;
        case 0x2c5450u: goto label_2c5450;
        case 0x2c5454u: goto label_2c5454;
        case 0x2c5458u: goto label_2c5458;
        case 0x2c545cu: goto label_2c545c;
        case 0x2c5460u: goto label_2c5460;
        case 0x2c5464u: goto label_2c5464;
        case 0x2c5468u: goto label_2c5468;
        case 0x2c546cu: goto label_2c546c;
        case 0x2c5470u: goto label_2c5470;
        case 0x2c5474u: goto label_2c5474;
        case 0x2c5478u: goto label_2c5478;
        case 0x2c547cu: goto label_2c547c;
        case 0x2c5480u: goto label_2c5480;
        case 0x2c5484u: goto label_2c5484;
        case 0x2c5488u: goto label_2c5488;
        case 0x2c548cu: goto label_2c548c;
        case 0x2c5490u: goto label_2c5490;
        case 0x2c5494u: goto label_2c5494;
        case 0x2c5498u: goto label_2c5498;
        case 0x2c549cu: goto label_2c549c;
        case 0x2c54a0u: goto label_2c54a0;
        case 0x2c54a4u: goto label_2c54a4;
        case 0x2c54a8u: goto label_2c54a8;
        case 0x2c54acu: goto label_2c54ac;
        case 0x2c54b0u: goto label_2c54b0;
        case 0x2c54b4u: goto label_2c54b4;
        case 0x2c54b8u: goto label_2c54b8;
        case 0x2c54bcu: goto label_2c54bc;
        case 0x2c54c0u: goto label_2c54c0;
        case 0x2c54c4u: goto label_2c54c4;
        case 0x2c54c8u: goto label_2c54c8;
        case 0x2c54ccu: goto label_2c54cc;
        case 0x2c54d0u: goto label_2c54d0;
        case 0x2c54d4u: goto label_2c54d4;
        case 0x2c54d8u: goto label_2c54d8;
        case 0x2c54dcu: goto label_2c54dc;
        case 0x2c54e0u: goto label_2c54e0;
        case 0x2c54e4u: goto label_2c54e4;
        case 0x2c54e8u: goto label_2c54e8;
        case 0x2c54ecu: goto label_2c54ec;
        case 0x2c54f0u: goto label_2c54f0;
        case 0x2c54f4u: goto label_2c54f4;
        case 0x2c54f8u: goto label_2c54f8;
        case 0x2c54fcu: goto label_2c54fc;
        case 0x2c5500u: goto label_2c5500;
        case 0x2c5504u: goto label_2c5504;
        case 0x2c5508u: goto label_2c5508;
        case 0x2c550cu: goto label_2c550c;
        case 0x2c5510u: goto label_2c5510;
        case 0x2c5514u: goto label_2c5514;
        case 0x2c5518u: goto label_2c5518;
        case 0x2c551cu: goto label_2c551c;
        case 0x2c5520u: goto label_2c5520;
        case 0x2c5524u: goto label_2c5524;
        case 0x2c5528u: goto label_2c5528;
        case 0x2c552cu: goto label_2c552c;
        case 0x2c5530u: goto label_2c5530;
        case 0x2c5534u: goto label_2c5534;
        case 0x2c5538u: goto label_2c5538;
        case 0x2c553cu: goto label_2c553c;
        case 0x2c5540u: goto label_2c5540;
        case 0x2c5544u: goto label_2c5544;
        case 0x2c5548u: goto label_2c5548;
        case 0x2c554cu: goto label_2c554c;
        case 0x2c5550u: goto label_2c5550;
        case 0x2c5554u: goto label_2c5554;
        case 0x2c5558u: goto label_2c5558;
        case 0x2c555cu: goto label_2c555c;
        case 0x2c5560u: goto label_2c5560;
        case 0x2c5564u: goto label_2c5564;
        case 0x2c5568u: goto label_2c5568;
        case 0x2c556cu: goto label_2c556c;
        case 0x2c5570u: goto label_2c5570;
        case 0x2c5574u: goto label_2c5574;
        case 0x2c5578u: goto label_2c5578;
        case 0x2c557cu: goto label_2c557c;
        case 0x2c5580u: goto label_2c5580;
        case 0x2c5584u: goto label_2c5584;
        case 0x2c5588u: goto label_2c5588;
        case 0x2c558cu: goto label_2c558c;
        case 0x2c5590u: goto label_2c5590;
        case 0x2c5594u: goto label_2c5594;
        case 0x2c5598u: goto label_2c5598;
        case 0x2c559cu: goto label_2c559c;
        case 0x2c55a0u: goto label_2c55a0;
        case 0x2c55a4u: goto label_2c55a4;
        case 0x2c55a8u: goto label_2c55a8;
        case 0x2c55acu: goto label_2c55ac;
        case 0x2c55b0u: goto label_2c55b0;
        case 0x2c55b4u: goto label_2c55b4;
        case 0x2c55b8u: goto label_2c55b8;
        case 0x2c55bcu: goto label_2c55bc;
        case 0x2c55c0u: goto label_2c55c0;
        case 0x2c55c4u: goto label_2c55c4;
        case 0x2c55c8u: goto label_2c55c8;
        case 0x2c55ccu: goto label_2c55cc;
        case 0x2c55d0u: goto label_2c55d0;
        case 0x2c55d4u: goto label_2c55d4;
        case 0x2c55d8u: goto label_2c55d8;
        case 0x2c55dcu: goto label_2c55dc;
        case 0x2c55e0u: goto label_2c55e0;
        case 0x2c55e4u: goto label_2c55e4;
        case 0x2c55e8u: goto label_2c55e8;
        case 0x2c55ecu: goto label_2c55ec;
        case 0x2c55f0u: goto label_2c55f0;
        case 0x2c55f4u: goto label_2c55f4;
        case 0x2c55f8u: goto label_2c55f8;
        case 0x2c55fcu: goto label_2c55fc;
        case 0x2c5600u: goto label_2c5600;
        case 0x2c5604u: goto label_2c5604;
        case 0x2c5608u: goto label_2c5608;
        case 0x2c560cu: goto label_2c560c;
        case 0x2c5610u: goto label_2c5610;
        case 0x2c5614u: goto label_2c5614;
        case 0x2c5618u: goto label_2c5618;
        case 0x2c561cu: goto label_2c561c;
        case 0x2c5620u: goto label_2c5620;
        case 0x2c5624u: goto label_2c5624;
        case 0x2c5628u: goto label_2c5628;
        case 0x2c562cu: goto label_2c562c;
        case 0x2c5630u: goto label_2c5630;
        case 0x2c5634u: goto label_2c5634;
        case 0x2c5638u: goto label_2c5638;
        case 0x2c563cu: goto label_2c563c;
        case 0x2c5640u: goto label_2c5640;
        case 0x2c5644u: goto label_2c5644;
        case 0x2c5648u: goto label_2c5648;
        case 0x2c564cu: goto label_2c564c;
        case 0x2c5650u: goto label_2c5650;
        case 0x2c5654u: goto label_2c5654;
        case 0x2c5658u: goto label_2c5658;
        case 0x2c565cu: goto label_2c565c;
        case 0x2c5660u: goto label_2c5660;
        case 0x2c5664u: goto label_2c5664;
        case 0x2c5668u: goto label_2c5668;
        case 0x2c566cu: goto label_2c566c;
        case 0x2c5670u: goto label_2c5670;
        case 0x2c5674u: goto label_2c5674;
        case 0x2c5678u: goto label_2c5678;
        case 0x2c567cu: goto label_2c567c;
        case 0x2c5680u: goto label_2c5680;
        case 0x2c5684u: goto label_2c5684;
        case 0x2c5688u: goto label_2c5688;
        case 0x2c568cu: goto label_2c568c;
        case 0x2c5690u: goto label_2c5690;
        case 0x2c5694u: goto label_2c5694;
        case 0x2c5698u: goto label_2c5698;
        case 0x2c569cu: goto label_2c569c;
        case 0x2c56a0u: goto label_2c56a0;
        case 0x2c56a4u: goto label_2c56a4;
        case 0x2c56a8u: goto label_2c56a8;
        case 0x2c56acu: goto label_2c56ac;
        case 0x2c56b0u: goto label_2c56b0;
        case 0x2c56b4u: goto label_2c56b4;
        case 0x2c56b8u: goto label_2c56b8;
        case 0x2c56bcu: goto label_2c56bc;
        case 0x2c56c0u: goto label_2c56c0;
        case 0x2c56c4u: goto label_2c56c4;
        case 0x2c56c8u: goto label_2c56c8;
        case 0x2c56ccu: goto label_2c56cc;
        case 0x2c56d0u: goto label_2c56d0;
        case 0x2c56d4u: goto label_2c56d4;
        case 0x2c56d8u: goto label_2c56d8;
        case 0x2c56dcu: goto label_2c56dc;
        case 0x2c56e0u: goto label_2c56e0;
        case 0x2c56e4u: goto label_2c56e4;
        case 0x2c56e8u: goto label_2c56e8;
        case 0x2c56ecu: goto label_2c56ec;
        case 0x2c56f0u: goto label_2c56f0;
        case 0x2c56f4u: goto label_2c56f4;
        case 0x2c56f8u: goto label_2c56f8;
        case 0x2c56fcu: goto label_2c56fc;
        case 0x2c5700u: goto label_2c5700;
        case 0x2c5704u: goto label_2c5704;
        case 0x2c5708u: goto label_2c5708;
        case 0x2c570cu: goto label_2c570c;
        case 0x2c5710u: goto label_2c5710;
        case 0x2c5714u: goto label_2c5714;
        case 0x2c5718u: goto label_2c5718;
        case 0x2c571cu: goto label_2c571c;
        case 0x2c5720u: goto label_2c5720;
        case 0x2c5724u: goto label_2c5724;
        case 0x2c5728u: goto label_2c5728;
        case 0x2c572cu: goto label_2c572c;
        case 0x2c5730u: goto label_2c5730;
        case 0x2c5734u: goto label_2c5734;
        case 0x2c5738u: goto label_2c5738;
        case 0x2c573cu: goto label_2c573c;
        case 0x2c5740u: goto label_2c5740;
        case 0x2c5744u: goto label_2c5744;
        case 0x2c5748u: goto label_2c5748;
        case 0x2c574cu: goto label_2c574c;
        case 0x2c5750u: goto label_2c5750;
        case 0x2c5754u: goto label_2c5754;
        case 0x2c5758u: goto label_2c5758;
        case 0x2c575cu: goto label_2c575c;
        case 0x2c5760u: goto label_2c5760;
        case 0x2c5764u: goto label_2c5764;
        case 0x2c5768u: goto label_2c5768;
        case 0x2c576cu: goto label_2c576c;
        case 0x2c5770u: goto label_2c5770;
        case 0x2c5774u: goto label_2c5774;
        case 0x2c5778u: goto label_2c5778;
        case 0x2c577cu: goto label_2c577c;
        case 0x2c5780u: goto label_2c5780;
        case 0x2c5784u: goto label_2c5784;
        case 0x2c5788u: goto label_2c5788;
        case 0x2c578cu: goto label_2c578c;
        case 0x2c5790u: goto label_2c5790;
        case 0x2c5794u: goto label_2c5794;
        case 0x2c5798u: goto label_2c5798;
        case 0x2c579cu: goto label_2c579c;
        case 0x2c57a0u: goto label_2c57a0;
        case 0x2c57a4u: goto label_2c57a4;
        case 0x2c57a8u: goto label_2c57a8;
        case 0x2c57acu: goto label_2c57ac;
        case 0x2c57b0u: goto label_2c57b0;
        case 0x2c57b4u: goto label_2c57b4;
        case 0x2c57b8u: goto label_2c57b8;
        case 0x2c57bcu: goto label_2c57bc;
        case 0x2c57c0u: goto label_2c57c0;
        case 0x2c57c4u: goto label_2c57c4;
        case 0x2c57c8u: goto label_2c57c8;
        case 0x2c57ccu: goto label_2c57cc;
        case 0x2c57d0u: goto label_2c57d0;
        case 0x2c57d4u: goto label_2c57d4;
        case 0x2c57d8u: goto label_2c57d8;
        case 0x2c57dcu: goto label_2c57dc;
        case 0x2c57e0u: goto label_2c57e0;
        case 0x2c57e4u: goto label_2c57e4;
        case 0x2c57e8u: goto label_2c57e8;
        case 0x2c57ecu: goto label_2c57ec;
        case 0x2c57f0u: goto label_2c57f0;
        case 0x2c57f4u: goto label_2c57f4;
        case 0x2c57f8u: goto label_2c57f8;
        case 0x2c57fcu: goto label_2c57fc;
        case 0x2c5800u: goto label_2c5800;
        case 0x2c5804u: goto label_2c5804;
        case 0x2c5808u: goto label_2c5808;
        case 0x2c580cu: goto label_2c580c;
        case 0x2c5810u: goto label_2c5810;
        case 0x2c5814u: goto label_2c5814;
        case 0x2c5818u: goto label_2c5818;
        case 0x2c581cu: goto label_2c581c;
        case 0x2c5820u: goto label_2c5820;
        case 0x2c5824u: goto label_2c5824;
        case 0x2c5828u: goto label_2c5828;
        case 0x2c582cu: goto label_2c582c;
        case 0x2c5830u: goto label_2c5830;
        case 0x2c5834u: goto label_2c5834;
        case 0x2c5838u: goto label_2c5838;
        case 0x2c583cu: goto label_2c583c;
        case 0x2c5840u: goto label_2c5840;
        case 0x2c5844u: goto label_2c5844;
        case 0x2c5848u: goto label_2c5848;
        case 0x2c584cu: goto label_2c584c;
        case 0x2c5850u: goto label_2c5850;
        case 0x2c5854u: goto label_2c5854;
        case 0x2c5858u: goto label_2c5858;
        case 0x2c585cu: goto label_2c585c;
        case 0x2c5860u: goto label_2c5860;
        case 0x2c5864u: goto label_2c5864;
        case 0x2c5868u: goto label_2c5868;
        case 0x2c586cu: goto label_2c586c;
        case 0x2c5870u: goto label_2c5870;
        case 0x2c5874u: goto label_2c5874;
        case 0x2c5878u: goto label_2c5878;
        case 0x2c587cu: goto label_2c587c;
        case 0x2c5880u: goto label_2c5880;
        case 0x2c5884u: goto label_2c5884;
        case 0x2c5888u: goto label_2c5888;
        case 0x2c588cu: goto label_2c588c;
        case 0x2c5890u: goto label_2c5890;
        case 0x2c5894u: goto label_2c5894;
        case 0x2c5898u: goto label_2c5898;
        case 0x2c589cu: goto label_2c589c;
        case 0x2c58a0u: goto label_2c58a0;
        case 0x2c58a4u: goto label_2c58a4;
        case 0x2c58a8u: goto label_2c58a8;
        case 0x2c58acu: goto label_2c58ac;
        case 0x2c58b0u: goto label_2c58b0;
        case 0x2c58b4u: goto label_2c58b4;
        case 0x2c58b8u: goto label_2c58b8;
        case 0x2c58bcu: goto label_2c58bc;
        case 0x2c58c0u: goto label_2c58c0;
        case 0x2c58c4u: goto label_2c58c4;
        case 0x2c58c8u: goto label_2c58c8;
        case 0x2c58ccu: goto label_2c58cc;
        case 0x2c58d0u: goto label_2c58d0;
        case 0x2c58d4u: goto label_2c58d4;
        case 0x2c58d8u: goto label_2c58d8;
        case 0x2c58dcu: goto label_2c58dc;
        case 0x2c58e0u: goto label_2c58e0;
        case 0x2c58e4u: goto label_2c58e4;
        case 0x2c58e8u: goto label_2c58e8;
        case 0x2c58ecu: goto label_2c58ec;
        case 0x2c58f0u: goto label_2c58f0;
        case 0x2c58f4u: goto label_2c58f4;
        case 0x2c58f8u: goto label_2c58f8;
        case 0x2c58fcu: goto label_2c58fc;
        case 0x2c5900u: goto label_2c5900;
        case 0x2c5904u: goto label_2c5904;
        case 0x2c5908u: goto label_2c5908;
        case 0x2c590cu: goto label_2c590c;
        case 0x2c5910u: goto label_2c5910;
        case 0x2c5914u: goto label_2c5914;
        case 0x2c5918u: goto label_2c5918;
        case 0x2c591cu: goto label_2c591c;
        case 0x2c5920u: goto label_2c5920;
        case 0x2c5924u: goto label_2c5924;
        case 0x2c5928u: goto label_2c5928;
        case 0x2c592cu: goto label_2c592c;
        case 0x2c5930u: goto label_2c5930;
        case 0x2c5934u: goto label_2c5934;
        case 0x2c5938u: goto label_2c5938;
        case 0x2c593cu: goto label_2c593c;
        case 0x2c5940u: goto label_2c5940;
        case 0x2c5944u: goto label_2c5944;
        case 0x2c5948u: goto label_2c5948;
        case 0x2c594cu: goto label_2c594c;
        case 0x2c5950u: goto label_2c5950;
        case 0x2c5954u: goto label_2c5954;
        case 0x2c5958u: goto label_2c5958;
        case 0x2c595cu: goto label_2c595c;
        case 0x2c5960u: goto label_2c5960;
        case 0x2c5964u: goto label_2c5964;
        case 0x2c5968u: goto label_2c5968;
        case 0x2c596cu: goto label_2c596c;
        case 0x2c5970u: goto label_2c5970;
        case 0x2c5974u: goto label_2c5974;
        case 0x2c5978u: goto label_2c5978;
        case 0x2c597cu: goto label_2c597c;
        case 0x2c5980u: goto label_2c5980;
        case 0x2c5984u: goto label_2c5984;
        case 0x2c5988u: goto label_2c5988;
        case 0x2c598cu: goto label_2c598c;
        case 0x2c5990u: goto label_2c5990;
        case 0x2c5994u: goto label_2c5994;
        case 0x2c5998u: goto label_2c5998;
        case 0x2c599cu: goto label_2c599c;
        case 0x2c59a0u: goto label_2c59a0;
        case 0x2c59a4u: goto label_2c59a4;
        case 0x2c59a8u: goto label_2c59a8;
        case 0x2c59acu: goto label_2c59ac;
        case 0x2c59b0u: goto label_2c59b0;
        case 0x2c59b4u: goto label_2c59b4;
        case 0x2c59b8u: goto label_2c59b8;
        case 0x2c59bcu: goto label_2c59bc;
        case 0x2c59c0u: goto label_2c59c0;
        case 0x2c59c4u: goto label_2c59c4;
        case 0x2c59c8u: goto label_2c59c8;
        case 0x2c59ccu: goto label_2c59cc;
        case 0x2c59d0u: goto label_2c59d0;
        case 0x2c59d4u: goto label_2c59d4;
        case 0x2c59d8u: goto label_2c59d8;
        case 0x2c59dcu: goto label_2c59dc;
        case 0x2c59e0u: goto label_2c59e0;
        case 0x2c59e4u: goto label_2c59e4;
        case 0x2c59e8u: goto label_2c59e8;
        case 0x2c59ecu: goto label_2c59ec;
        case 0x2c59f0u: goto label_2c59f0;
        case 0x2c59f4u: goto label_2c59f4;
        case 0x2c59f8u: goto label_2c59f8;
        case 0x2c59fcu: goto label_2c59fc;
        case 0x2c5a00u: goto label_2c5a00;
        case 0x2c5a04u: goto label_2c5a04;
        case 0x2c5a08u: goto label_2c5a08;
        case 0x2c5a0cu: goto label_2c5a0c;
        default: break;
    }

    ctx->pc = 0x2c5250u;

label_2c5250:
    // 0x2c5250: 0x27bdffe0  addiu       $sp, $sp, -0x20
    ctx->pc = 0x2c5250u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967264));
label_2c5254:
    // 0x2c5254: 0x24050026  addiu       $a1, $zero, 0x26
    ctx->pc = 0x2c5254u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 38));
label_2c5258:
    // 0x2c5258: 0xffb00000  sd          $s0, 0x0($sp)
    ctx->pc = 0x2c5258u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 16));
label_2c525c:
    // 0x2c525c: 0x80802d  daddu       $s0, $a0, $zero
    ctx->pc = 0x2c525cu;
    SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
label_2c5260:
    // 0x2c5260: 0xffbf0010  sd          $ra, 0x10($sp)
    ctx->pc = 0x2c5260u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 16), GPR_U64(ctx, 31));
label_2c5264:
    // 0x2c5264: 0x3c048007  lui         $a0, 0x8007
    ctx->pc = 0x2c5264u;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)32775 << 16));
label_2c5268:
    // 0x2c5268: 0xc01d07a  jal         func_0741E8
label_2c526c:
    if (ctx->pc == 0x2C526Cu) {
        ctx->pc = 0x2C526Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5268u;
        // 0x2c526c: 0x24844700  addiu       $a0, $a0, 0x4700 (Delay Slot)
        SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 18176));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5270u;
        goto label_2c5270;
    }
    ctx->pc = 0x2C5268u;
    SET_GPR_U32(ctx, 31, 0x2C5270u);
    ctx->pc = 0x2C526Cu;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C5268u;
    // 0x2c526c: 0x24844700  addiu       $a0, $a0, 0x4700 (Delay Slot)
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 18176));
    ctx->in_delay_slot = false;
    ctx->pc = 0x741E8u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x741E8u, 0x2C5268u, 0x2C5270u, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C5270u;
label_2c5270:
    // 0x2c5270: 0x3c028007  lui         $v0, 0x8007
    ctx->pc = 0x2c5270u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)32775 << 16));
label_2c5274:
    // 0x2c5274: 0x3c05ffff  lui         $a1, 0xFFFF
    ctx->pc = 0x2c5274u;
    SET_GPR_S32(ctx, 5, (int32_t)((uint32_t)65535 << 16));
label_2c5278:
    // 0x2c5278: 0x3c0603ff  lui         $a2, 0x3FF
    ctx->pc = 0x2c5278u;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)1023 << 16));
label_2c527c:
    // 0x2c527c: 0x3c070c00  lui         $a3, 0xC00
    ctx->pc = 0x2c527cu;
    SET_GPR_S32(ctx, 7, (int32_t)((uint32_t)3072 << 16));
label_2c5280:
    // 0x2c5280: 0x24434780  addiu       $v1, $v0, 0x4780
    ctx->pc = 0x2c5280u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 2), 18304));
label_2c5284:
    // 0x2c5284: 0x202d  daddu       $a0, $zero, $zero
    ctx->pc = 0x2c5284u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
label_2c5288:
    // 0x2c5288: 0x34a5c402  ori         $a1, $a1, 0xC402
    ctx->pc = 0x2c5288u;
    SET_GPR_U64(ctx, 5, GPR_U64(ctx, 5) | (uint64_t)(uint16_t)50178);
label_2c528c:
    // 0x2c528c: 0x34c6ffff  ori         $a2, $a2, 0xFFFF
    ctx->pc = 0x2c528cu;
    SET_GPR_U64(ctx, 6, GPR_U64(ctx, 6) | (uint64_t)(uint16_t)65535);
label_2c5290:
    // 0x2c5290: 0x8c620000  lw          $v0, 0x0($v1)
    ctx->pc = 0x2c5290u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 0)));
label_2c5294:
    // 0x2c5294: 0x56020007  bnel        $s0, $v0, . + 4 + (0x7 << 2)
label_2c5298:
    if (ctx->pc == 0x2C5298u) {
        ctx->pc = 0x2C5298u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5294u;
        // 0x2c5298: 0x24840001  addiu       $a0, $a0, 0x1 (Delay Slot)
        SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 1));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C529Cu;
        goto label_2c529c;
    }
    ctx->pc = 0x2C5294u;
    {
        const bool branch_taken_0x2c5294 = (GPR_U64(ctx, 16) != GPR_U64(ctx, 2));
        if (branch_taken_0x2c5294) {
            ctx->pc = 0x2C5298u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C5294u;
            // 0x2c5298: 0x24840001  addiu       $a0, $a0, 0x1 (Delay Slot)
            SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 4), 1));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C52B4u;
            goto label_2c52b4;
        }
    }
    ctx->pc = 0x2C529Cu;
label_2c529c:
    // 0x2c529c: 0x16050009  bne         $s0, $a1, . + 4 + (0x9 << 2)
label_2c52a0:
    if (ctx->pc == 0x2C52A0u) {
        ctx->pc = 0x2C52A0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C529Cu;
        // 0x2c52a0: 0x8c620004  lw          $v0, 0x4($v1) (Delay Slot)
        SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 4)));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C52A4u;
        goto label_2c52a4;
    }
    ctx->pc = 0x2C529Cu;
    {
        const bool branch_taken_0x2c529c = (GPR_U64(ctx, 16) != GPR_U64(ctx, 5));
        ctx->pc = 0x2C52A0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C529Cu;
        // 0x2c52a0: 0x8c620004  lw          $v0, 0x4($v1) (Delay Slot)
        SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 4)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c529c) {
            ctx->pc = 0x2C52C4u;
            goto label_2c52c4;
        }
    }
    ctx->pc = 0x2C52A4u;
label_2c52a4:
    // 0x2c52a4: 0x21082  srl         $v0, $v0, 2
    ctx->pc = 0x2c52a4u;
    SET_GPR_S32(ctx, 2, (int32_t)SRL32(GPR_U32(ctx, 2), 2));
label_2c52a8:
    // 0x2c52a8: 0x461024  and         $v0, $v0, $a2
    ctx->pc = 0x2c52a8u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & GPR_U64(ctx, 6));
label_2c52ac:
    // 0x2c52ac: 0x10000005  b           . + 4 + (0x5 << 2)
label_2c52b0:
    if (ctx->pc == 0x2C52B0u) {
        ctx->pc = 0x2C52B0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C52ACu;
        // 0x2c52b0: 0x471025  or          $v0, $v0, $a3 (Delay Slot)
        SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | GPR_U64(ctx, 7));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C52B4u;
        goto label_2c52b4;
    }
    ctx->pc = 0x2C52ACu;
    {
        const bool branch_taken_0x2c52ac = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C52B0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C52ACu;
        // 0x2c52b0: 0x471025  or          $v0, $v0, $a3 (Delay Slot)
        SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | GPR_U64(ctx, 7));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c52ac) {
            ctx->pc = 0x2C52C4u;
            goto label_2c52c4;
        }
    }
    ctx->pc = 0x2C52B4u;
label_2c52b4:
    // 0x2c52b4: 0x2c820005  sltiu       $v0, $a0, 0x5
    ctx->pc = 0x2c52b4u;
    SET_GPR_U64(ctx, 2, ((uint64_t)GPR_U64(ctx, 4) < (uint64_t)(int64_t)(int32_t)5) ? 1 : 0);
label_2c52b8:
    // 0x2c52b8: 0x1440fff5  bnez        $v0, . + 4 + (-0xB << 2)
label_2c52bc:
    if (ctx->pc == 0x2C52BCu) {
        ctx->pc = 0x2C52BCu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C52B8u;
        // 0x2c52bc: 0x24630008  addiu       $v1, $v1, 0x8 (Delay Slot)
        SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 3), 8));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C52C0u;
        goto label_2c52c0;
    }
    ctx->pc = 0x2C52B8u;
    {
        const bool branch_taken_0x2c52b8 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C52BCu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C52B8u;
        // 0x2c52bc: 0x24630008  addiu       $v1, $v1, 0x8 (Delay Slot)
        SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 3), 8));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c52b8) {
            ctx->pc = 0x2C5290u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c5290;
        }
    }
    ctx->pc = 0x2C52C0u;
label_2c52c0:
    // 0x2c52c0: 0x102d  daddu       $v0, $zero, $zero
    ctx->pc = 0x2c52c0u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
label_2c52c4:
    // 0x2c52c4: 0xdfbf0010  ld          $ra, 0x10($sp)
    ctx->pc = 0x2c52c4u;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 16)));
label_2c52c8:
    // 0x2c52c8: 0xdfb00000  ld          $s0, 0x0($sp)
    ctx->pc = 0x2c52c8u;
    SET_GPR_U64(ctx, 16, READ64(ADD32(GPR_U32(ctx, 29), 0)));
label_2c52cc:
    // 0x2c52cc: 0x3e00008  jr          $ra
label_2c52d0:
    if (ctx->pc == 0x2C52D0u) {
        ctx->pc = 0x2C52D0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C52CCu;
        // 0x2c52d0: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C52D4u;
        goto label_2c52d4;
    }
    ctx->pc = 0x2C52CCu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C52D0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C52CCu;
        // 0x2c52d0: 0x27bd0020  addiu       $sp, $sp, 0x20 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 32));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C52CCu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C52D4u;
label_2c52d4:
    // 0x2c52d4: 0x0  nop
    ctx->pc = 0x2c52d4u;
    // NOP
label_2c52d8:
    // 0x2c52d8: 0x3c058007  lui         $a1, 0x8007
    ctx->pc = 0x2c52d8u;
    SET_GPR_S32(ctx, 5, (int32_t)((uint32_t)32775 << 16));
label_2c52dc:
    // 0x2c52dc: 0x8c830000  lw          $v1, 0x0($a0)
    ctx->pc = 0x2c52dcu;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 0)));
label_2c52e0:
    // 0x2c52e0: 0x8ca247a8  lw          $v0, 0x47A8($a1)
    ctx->pc = 0x2c52e0u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 5), 18344)));
label_2c52e4:
    // 0x2c52e4: 0x2406fffe  addiu       $a2, $zero, -0x2
    ctx->pc = 0x2c52e4u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967294));
label_2c52e8:
    // 0x2c52e8: 0x661824  and         $v1, $v1, $a2
    ctx->pc = 0x2c52e8u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 6));
label_2c52ec:
    // 0x2c52ec: 0x2407fff9  addiu       $a3, $zero, -0x7
    ctx->pc = 0x2c52ecu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967289));
label_2c52f0:
    // 0x2c52f0: 0x30420001  andi        $v0, $v0, 0x1
    ctx->pc = 0x2c52f0u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)1);
label_2c52f4:
    // 0x2c52f4: 0x2408fff7  addiu       $t0, $zero, -0x9
    ctx->pc = 0x2c52f4u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967287));
label_2c52f8:
    // 0x2c52f8: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c52f8u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c52fc:
    // 0x2c52fc: 0x2409ffef  addiu       $t1, $zero, -0x11
    ctx->pc = 0x2c52fcu;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967279));
label_2c5300:
    // 0x2c5300: 0xac830000  sw          $v1, 0x0($a0)
    ctx->pc = 0x2c5300u;
    WRITE32(ADD32(GPR_U32(ctx, 4), 0), GPR_U32(ctx, 3));
label_2c5304:
    // 0x2c5304: 0x240ae01f  addiu       $t2, $zero, -0x1FE1
    ctx->pc = 0x2c5304u;
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 0), 4294959135));
label_2c5308:
    // 0x2c5308: 0x671824  and         $v1, $v1, $a3
    ctx->pc = 0x2c5308u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 7));
label_2c530c:
    // 0x2c530c: 0x3c06ffff  lui         $a2, 0xFFFF
    ctx->pc = 0x2c530cu;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)65535 << 16));
label_2c5310:
    // 0x2c5310: 0x8ca247a8  lw          $v0, 0x47A8($a1)
    ctx->pc = 0x2c5310u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 5), 18344)));
label_2c5314:
    // 0x2c5314: 0x34c61fff  ori         $a2, $a2, 0x1FFF
    ctx->pc = 0x2c5314u;
    SET_GPR_U64(ctx, 6, GPR_U64(ctx, 6) | (uint64_t)(uint16_t)8191);
label_2c5318:
    // 0x2c5318: 0x24a747a8  addiu       $a3, $a1, 0x47A8
    ctx->pc = 0x2c5318u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 5), 18344));
label_2c531c:
    // 0x2c531c: 0x30420006  andi        $v0, $v0, 0x6
    ctx->pc = 0x2c531cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)6);
label_2c5320:
    // 0x2c5320: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c5320u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c5324:
    // 0x2c5324: 0xac830000  sw          $v1, 0x0($a0)
    ctx->pc = 0x2c5324u;
    WRITE32(ADD32(GPR_U32(ctx, 4), 0), GPR_U32(ctx, 3));
label_2c5328:
    // 0x2c5328: 0x681824  and         $v1, $v1, $t0
    ctx->pc = 0x2c5328u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 8));
label_2c532c:
    // 0x2c532c: 0x8ca247a8  lw          $v0, 0x47A8($a1)
    ctx->pc = 0x2c532cu;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 5), 18344)));
label_2c5330:
    // 0x2c5330: 0x30420008  andi        $v0, $v0, 0x8
    ctx->pc = 0x2c5330u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)8);
label_2c5334:
    // 0x2c5334: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c5334u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c5338:
    // 0x2c5338: 0xac830000  sw          $v1, 0x0($a0)
    ctx->pc = 0x2c5338u;
    WRITE32(ADD32(GPR_U32(ctx, 4), 0), GPR_U32(ctx, 3));
label_2c533c:
    // 0x2c533c: 0x691824  and         $v1, $v1, $t1
    ctx->pc = 0x2c533cu;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 9));
label_2c5340:
    // 0x2c5340: 0x8ca247a8  lw          $v0, 0x47A8($a1)
    ctx->pc = 0x2c5340u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 5), 18344)));
label_2c5344:
    // 0x2c5344: 0x30420010  andi        $v0, $v0, 0x10
    ctx->pc = 0x2c5344u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)16);
label_2c5348:
    // 0x2c5348: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c5348u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c534c:
    // 0x2c534c: 0xac830000  sw          $v1, 0x0($a0)
    ctx->pc = 0x2c534cu;
    WRITE32(ADD32(GPR_U32(ctx, 4), 0), GPR_U32(ctx, 3));
label_2c5350:
    // 0x2c5350: 0x6a1824  and         $v1, $v1, $t2
    ctx->pc = 0x2c5350u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 10));
label_2c5354:
    // 0x2c5354: 0x8ca247a8  lw          $v0, 0x47A8($a1)
    ctx->pc = 0x2c5354u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 5), 18344)));
label_2c5358:
    // 0x2c5358: 0x30421fe0  andi        $v0, $v0, 0x1FE0
    ctx->pc = 0x2c5358u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)8160);
label_2c535c:
    // 0x2c535c: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c535cu;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c5360:
    // 0x2c5360: 0xac830000  sw          $v1, 0x0($a0)
    ctx->pc = 0x2c5360u;
    WRITE32(ADD32(GPR_U32(ctx, 4), 0), GPR_U32(ctx, 3));
label_2c5364:
    // 0x2c5364: 0x661824  and         $v1, $v1, $a2
    ctx->pc = 0x2c5364u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 6));
label_2c5368:
    // 0x2c5368: 0x8ca247a8  lw          $v0, 0x47A8($a1)
    ctx->pc = 0x2c5368u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 5), 18344)));
label_2c536c:
    // 0x2c536c: 0x3042e000  andi        $v0, $v0, 0xE000
    ctx->pc = 0x2c536cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)57344);
label_2c5370:
    // 0x2c5370: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c5370u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c5374:
    // 0x2c5374: 0xac830000  sw          $v1, 0x0($a0)
    ctx->pc = 0x2c5374u;
    WRITE32(ADD32(GPR_U32(ctx, 4), 0), GPR_U32(ctx, 3));
label_2c5378:
    // 0x2c5378: 0x94e20002  lhu         $v0, 0x2($a3)
    ctx->pc = 0x2c5378u;
    SET_GPR_ZE32(ctx, 2, (uint16_t)READ16(ADD32(GPR_U32(ctx, 7), 2)));
label_2c537c:
    // 0x2c537c: 0x3e00008  jr          $ra
label_2c5380:
    if (ctx->pc == 0x2C5380u) {
        ctx->pc = 0x2C5380u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C537Cu;
        // 0x2c5380: 0xa4820002  sh          $v0, 0x2($a0) (Delay Slot)
        WRITE16(ADD32(GPR_U32(ctx, 4), 2), (uint16_t)GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5384u;
        goto label_2c5384;
    }
    ctx->pc = 0x2C537Cu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C5380u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C537Cu;
        // 0x2c5380: 0xa4820002  sh          $v0, 0x2($a0) (Delay Slot)
        WRITE16(ADD32(GPR_U32(ctx, 4), 2), (uint16_t)GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C537Cu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C5384u;
label_2c5384:
    // 0x2c5384: 0x0  nop
    ctx->pc = 0x2c5384u;
    // NOP
label_2c5388:
    // 0x2c5388: 0x3c058007  lui         $a1, 0x8007
    ctx->pc = 0x2c5388u;
    SET_GPR_S32(ctx, 5, (int32_t)((uint32_t)32775 << 16));
label_2c538c:
    // 0x2c538c: 0x8c820000  lw          $v0, 0x0($a0)
    ctx->pc = 0x2c538cu;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 0)));
label_2c5390:
    // 0x2c5390: 0x8ca347a8  lw          $v1, 0x47A8($a1)
    ctx->pc = 0x2c5390u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 5), 18344)));
label_2c5394:
    // 0x2c5394: 0x2406fffe  addiu       $a2, $zero, -0x2
    ctx->pc = 0x2c5394u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967294));
label_2c5398:
    // 0x2c5398: 0x30420001  andi        $v0, $v0, 0x1
    ctx->pc = 0x2c5398u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)1);
label_2c539c:
    // 0x2c539c: 0x2407fff9  addiu       $a3, $zero, -0x7
    ctx->pc = 0x2c539cu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967289));
label_2c53a0:
    // 0x2c53a0: 0x661824  and         $v1, $v1, $a2
    ctx->pc = 0x2c53a0u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 6));
label_2c53a4:
    // 0x2c53a4: 0x2408fff7  addiu       $t0, $zero, -0x9
    ctx->pc = 0x2c53a4u;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967287));
label_2c53a8:
    // 0x2c53a8: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c53a8u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c53ac:
    // 0x2c53ac: 0x2409ffef  addiu       $t1, $zero, -0x11
    ctx->pc = 0x2c53acu;
    SET_GPR_S32(ctx, 9, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967279));
label_2c53b0:
    // 0x2c53b0: 0xaca347a8  sw          $v1, 0x47A8($a1)
    ctx->pc = 0x2c53b0u;
    WRITE32(ADD32(GPR_U32(ctx, 5), 18344), GPR_U32(ctx, 3));
label_2c53b4:
    // 0x2c53b4: 0x240ae01f  addiu       $t2, $zero, -0x1FE1
    ctx->pc = 0x2c53b4u;
    SET_GPR_S32(ctx, 10, (int32_t)ADD32(GPR_U32(ctx, 0), 4294959135));
label_2c53b8:
    // 0x2c53b8: 0x671824  and         $v1, $v1, $a3
    ctx->pc = 0x2c53b8u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 7));
label_2c53bc:
    // 0x2c53bc: 0x3c06ffff  lui         $a2, 0xFFFF
    ctx->pc = 0x2c53bcu;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)65535 << 16));
label_2c53c0:
    // 0x2c53c0: 0x8c820000  lw          $v0, 0x0($a0)
    ctx->pc = 0x2c53c0u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 0)));
label_2c53c4:
    // 0x2c53c4: 0x34c61fff  ori         $a2, $a2, 0x1FFF
    ctx->pc = 0x2c53c4u;
    SET_GPR_U64(ctx, 6, GPR_U64(ctx, 6) | (uint64_t)(uint16_t)8191);
label_2c53c8:
    // 0x2c53c8: 0x24a747a8  addiu       $a3, $a1, 0x47A8
    ctx->pc = 0x2c53c8u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 5), 18344));
label_2c53cc:
    // 0x2c53cc: 0x30420006  andi        $v0, $v0, 0x6
    ctx->pc = 0x2c53ccu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)6);
label_2c53d0:
    // 0x2c53d0: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c53d0u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c53d4:
    // 0x2c53d4: 0xaca347a8  sw          $v1, 0x47A8($a1)
    ctx->pc = 0x2c53d4u;
    WRITE32(ADD32(GPR_U32(ctx, 5), 18344), GPR_U32(ctx, 3));
label_2c53d8:
    // 0x2c53d8: 0x681824  and         $v1, $v1, $t0
    ctx->pc = 0x2c53d8u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 8));
label_2c53dc:
    // 0x2c53dc: 0x8c820000  lw          $v0, 0x0($a0)
    ctx->pc = 0x2c53dcu;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 0)));
label_2c53e0:
    // 0x2c53e0: 0x30420008  andi        $v0, $v0, 0x8
    ctx->pc = 0x2c53e0u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)8);
label_2c53e4:
    // 0x2c53e4: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c53e4u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c53e8:
    // 0x2c53e8: 0xaca347a8  sw          $v1, 0x47A8($a1)
    ctx->pc = 0x2c53e8u;
    WRITE32(ADD32(GPR_U32(ctx, 5), 18344), GPR_U32(ctx, 3));
label_2c53ec:
    // 0x2c53ec: 0x691824  and         $v1, $v1, $t1
    ctx->pc = 0x2c53ecu;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 9));
label_2c53f0:
    // 0x2c53f0: 0x8c820000  lw          $v0, 0x0($a0)
    ctx->pc = 0x2c53f0u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 0)));
label_2c53f4:
    // 0x2c53f4: 0x30420010  andi        $v0, $v0, 0x10
    ctx->pc = 0x2c53f4u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)16);
label_2c53f8:
    // 0x2c53f8: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c53f8u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c53fc:
    // 0x2c53fc: 0xaca347a8  sw          $v1, 0x47A8($a1)
    ctx->pc = 0x2c53fcu;
    WRITE32(ADD32(GPR_U32(ctx, 5), 18344), GPR_U32(ctx, 3));
label_2c5400:
    // 0x2c5400: 0x6a1824  and         $v1, $v1, $t2
    ctx->pc = 0x2c5400u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 10));
label_2c5404:
    // 0x2c5404: 0x8c820000  lw          $v0, 0x0($a0)
    ctx->pc = 0x2c5404u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 0)));
label_2c5408:
    // 0x2c5408: 0x30421fe0  andi        $v0, $v0, 0x1FE0
    ctx->pc = 0x2c5408u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)8160);
label_2c540c:
    // 0x2c540c: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c540cu;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c5410:
    // 0x2c5410: 0xaca347a8  sw          $v1, 0x47A8($a1)
    ctx->pc = 0x2c5410u;
    WRITE32(ADD32(GPR_U32(ctx, 5), 18344), GPR_U32(ctx, 3));
label_2c5414:
    // 0x2c5414: 0x661824  and         $v1, $v1, $a2
    ctx->pc = 0x2c5414u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) & GPR_U64(ctx, 6));
label_2c5418:
    // 0x2c5418: 0x8c820000  lw          $v0, 0x0($a0)
    ctx->pc = 0x2c5418u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 4), 0)));
label_2c541c:
    // 0x2c541c: 0x3042e000  andi        $v0, $v0, 0xE000
    ctx->pc = 0x2c541cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)57344);
label_2c5420:
    // 0x2c5420: 0x621825  or          $v1, $v1, $v0
    ctx->pc = 0x2c5420u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | GPR_U64(ctx, 2));
label_2c5424:
    // 0x2c5424: 0xaca347a8  sw          $v1, 0x47A8($a1)
    ctx->pc = 0x2c5424u;
    WRITE32(ADD32(GPR_U32(ctx, 5), 18344), GPR_U32(ctx, 3));
label_2c5428:
    // 0x2c5428: 0x94820002  lhu         $v0, 0x2($a0)
    ctx->pc = 0x2c5428u;
    SET_GPR_ZE32(ctx, 2, (uint16_t)READ16(ADD32(GPR_U32(ctx, 4), 2)));
label_2c542c:
    // 0x2c542c: 0x3e00008  jr          $ra
label_2c5430:
    if (ctx->pc == 0x2C5430u) {
        ctx->pc = 0x2C5430u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C542Cu;
        // 0x2c5430: 0xa4e20002  sh          $v0, 0x2($a3) (Delay Slot)
        WRITE16(ADD32(GPR_U32(ctx, 7), 2), (uint16_t)GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5434u;
        goto label_2c5434;
    }
    ctx->pc = 0x2C542Cu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C5430u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C542Cu;
        // 0x2c5430: 0xa4e20002  sh          $v0, 0x2($a3) (Delay Slot)
        WRITE16(ADD32(GPR_U32(ctx, 7), 2), (uint16_t)GPR_U32(ctx, 2));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C542Cu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C5434u;
label_2c5434:
    // 0x2c5434: 0x0  nop
    ctx->pc = 0x2c5434u;
    // NOP
label_2c5438:
    // 0x2c5438: 0x3c06bc00  lui         $a2, 0xBC00
    ctx->pc = 0x2c5438u;
    SET_GPR_S32(ctx, 6, (int32_t)((uint32_t)48128 << 16));
label_2c543c:
    // 0x2c543c: 0x8cc603c0  lw          $a2, 0x3C0($a2)
    ctx->pc = 0x2c543cu;
    SET_GPR_S32(ctx, 6, (int32_t)READ32(ADD32(GPR_U32(ctx, 6), 960)));
label_2c5440:
    // 0x2c5440: 0x10c00011  beqz        $a2, . + 4 + (0x11 << 2)
label_2c5444:
    if (ctx->pc == 0x2C5444u) {
        ctx->pc = 0x2C5444u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5440u;
        // 0x2c5444: 0x3c088007  lui         $t0, 0x8007 (Delay Slot)
        SET_GPR_S32(ctx, 8, (int32_t)((uint32_t)32775 << 16));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5448u;
        goto label_2c5448;
    }
    ctx->pc = 0x2C5440u;
    {
        const bool branch_taken_0x2c5440 = (GPR_U64(ctx, 6) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C5444u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5440u;
        // 0x2c5444: 0x3c088007  lui         $t0, 0x8007 (Delay Slot)
        SET_GPR_S32(ctx, 8, (int32_t)((uint32_t)32775 << 16));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c5440) {
            ctx->pc = 0x2C5488u;
            goto label_2c5488;
        }
    }
    ctx->pc = 0x2C5448u;
label_2c5448:
    // 0x2c5448: 0x3c02bc00  lui         $v0, 0xBC00
    ctx->pc = 0x2c5448u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)48128 << 16));
label_2c544c:
    // 0x2c544c: 0xc23021  addu        $a2, $a2, $v0
    ctx->pc = 0x2c544cu;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), GPR_U32(ctx, 2)));
label_2c5450:
    // 0x2c5450: 0x25074700  addiu       $a3, $t0, 0x4700
    ctx->pc = 0x2c5450u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 8), 18176));
label_2c5454:
    // 0x2c5454: 0x24c6000f  addiu       $a2, $a2, 0xF
    ctx->pc = 0x2c5454u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 15));
label_2c5458:
    // 0x2c5458: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c5458u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
label_2c545c:
    // 0x2c545c: 0x0  nop
    ctx->pc = 0x2c545cu;
    // NOP
label_2c5460:
    // 0x2c5460: 0xc51021  addu        $v0, $a2, $a1
    ctx->pc = 0x2c5460u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 6), GPR_U32(ctx, 5)));
label_2c5464:
    // 0x2c5464: 0xe52021  addu        $a0, $a3, $a1
    ctx->pc = 0x2c5464u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 7), GPR_U32(ctx, 5)));
label_2c5468:
    // 0x2c5468: 0x90430000  lbu         $v1, 0x0($v0)
    ctx->pc = 0x2c5468u;
    SET_GPR_ZE32(ctx, 3, (uint8_t)READ8(ADD32(GPR_U32(ctx, 2), 0)));
label_2c546c:
    // 0x2c546c: 0x24a50001  addiu       $a1, $a1, 0x1
    ctx->pc = 0x2c546cu;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), 1));
label_2c5470:
    // 0x2c5470: 0x28a20026  slti        $v0, $a1, 0x26
    ctx->pc = 0x2c5470u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 5) < (int64_t)(int32_t)38) ? 1 : 0);
label_2c5474:
    // 0x2c5474: 0xa0830000  sb          $v1, 0x0($a0)
    ctx->pc = 0x2c5474u;
    WRITE8(ADD32(GPR_U32(ctx, 4), 0), (uint8_t)GPR_U32(ctx, 3));
label_2c5478:
    // 0x2c5478: 0x1440fff9  bnez        $v0, . + 4 + (-0x7 << 2)
label_2c547c:
    if (ctx->pc == 0x2C547Cu) {
        ctx->pc = 0x2C5480u;
        goto label_2c5480;
    }
    ctx->pc = 0x2C5478u;
    {
        const bool branch_taken_0x2c5478 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c5478) {
            ctx->pc = 0x2C5460u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c5460;
        }
    }
    ctx->pc = 0x2C5480u;
label_2c5480:
    // 0x2c5480: 0x10000002  b           . + 4 + (0x2 << 2)
label_2c5484:
    if (ctx->pc == 0x2C5484u) {
        ctx->pc = 0x2C5484u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5480u;
        // 0x2c5484: 0xdd034700  ld          $v1, 0x4700($t0) (Delay Slot)
        SET_GPR_U64(ctx, 3, READ64(ADD32(GPR_U32(ctx, 8), 18176)));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5488u;
        goto label_2c5488;
    }
    ctx->pc = 0x2C5480u;
    {
        const bool branch_taken_0x2c5480 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C5484u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5480u;
        // 0x2c5484: 0xdd034700  ld          $v1, 0x4700($t0) (Delay Slot)
        SET_GPR_U64(ctx, 3, READ64(ADD32(GPR_U32(ctx, 8), 18176)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c5480) {
            ctx->pc = 0x2C548Cu;
            goto label_2c548c;
        }
    }
    ctx->pc = 0x2C5488u;
label_2c5488:
    // 0x2c5488: 0xdd034700  ld          $v1, 0x4700($t0)
    ctx->pc = 0x2c5488u;
    SET_GPR_U64(ctx, 3, READ64(ADD32(GPR_U32(ctx, 8), 18176)));
label_2c548c:
    // 0x2c548c: 0x316b8  dsll        $v0, $v1, 26
    ctx->pc = 0x2c548cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 3) << 26);
label_2c5490:
    // 0x2c5490: 0x2103f  dsra32      $v0, $v0, 0
    ctx->pc = 0x2c5490u;
    SET_GPR_S64(ctx, 2, GPR_S64(ctx, 2) >> (32 + 0));
label_2c5494:
    // 0x2c5494: 0x30420007  andi        $v0, $v0, 0x7
    ctx->pc = 0x2c5494u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)7);
label_2c5498:
    // 0x2c5498: 0x14400015  bnez        $v0, . + 4 + (0x15 << 2)
label_2c549c:
    if (ctx->pc == 0x2C549Cu) {
        ctx->pc = 0x2C54A0u;
        goto label_2c54a0;
    }
    ctx->pc = 0x2C5498u;
    {
        const bool branch_taken_0x2c5498 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c5498) {
            ctx->pc = 0x2C54F0u;
            goto label_2c54f0;
        }
    }
    ctx->pc = 0x2C54A0u;
label_2c54a0:
    // 0x2c54a0: 0x2402feff  addiu       $v0, $zero, -0x101
    ctx->pc = 0x2c54a0u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 4294967039));
label_2c54a4:
    // 0x2c54a4: 0x21438  dsll        $v0, $v0, 16
    ctx->pc = 0x2c54a4u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) << 16);
label_2c54a8:
    // 0x2c54a8: 0x3442ffff  ori         $v0, $v0, 0xFFFF
    ctx->pc = 0x2c54a8u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)65535);
label_2c54ac:
    // 0x2c54ac: 0x21438  dsll        $v0, $v0, 16
    ctx->pc = 0x2c54acu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) << 16);
label_2c54b0:
    // 0x2c54b0: 0x3442ffff  ori         $v0, $v0, 0xFFFF
    ctx->pc = 0x2c54b0u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)65535);
label_2c54b4:
    // 0x2c54b4: 0x2404f3ff  addiu       $a0, $zero, -0xC01
    ctx->pc = 0x2c54b4u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 4294964223));
label_2c54b8:
    // 0x2c54b8: 0x42438  dsll        $a0, $a0, 16
    ctx->pc = 0x2c54b8u;
    SET_GPR_U64(ctx, 4, GPR_U64(ctx, 4) << 16);
label_2c54bc:
    // 0x2c54bc: 0x3484ffff  ori         $a0, $a0, 0xFFFF
    ctx->pc = 0x2c54bcu;
    SET_GPR_U64(ctx, 4, GPR_U64(ctx, 4) | (uint64_t)(uint16_t)65535);
label_2c54c0:
    // 0x2c54c0: 0x42438  dsll        $a0, $a0, 16
    ctx->pc = 0x2c54c0u;
    SET_GPR_U64(ctx, 4, GPR_U64(ctx, 4) << 16);
label_2c54c4:
    // 0x2c54c4: 0x3484ffff  ori         $a0, $a0, 0xFFFF
    ctx->pc = 0x2c54c4u;
    SET_GPR_U64(ctx, 4, GPR_U64(ctx, 4) | (uint64_t)(uint16_t)65535);
label_2c54c8:
    // 0x2c54c8: 0x621024  and         $v0, $v1, $v0
    ctx->pc = 0x2c54c8u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 3) & GPR_U64(ctx, 2));
label_2c54cc:
    // 0x2c54cc: 0x3c03ffff  lui         $v1, 0xFFFF
    ctx->pc = 0x2c54ccu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)65535 << 16));
label_2c54d0:
    // 0x2c54d0: 0x34630fff  ori         $v1, $v1, 0xFFF
    ctx->pc = 0x2c54d0u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | (uint64_t)(uint16_t)4095);
label_2c54d4:
    // 0x2c54d4: 0x31c38  dsll        $v1, $v1, 16
    ctx->pc = 0x2c54d4u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) << 16);
label_2c54d8:
    // 0x2c54d8: 0x3463ffff  ori         $v1, $v1, 0xFFFF
    ctx->pc = 0x2c54d8u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | (uint64_t)(uint16_t)65535);
label_2c54dc:
    // 0x2c54dc: 0x31c38  dsll        $v1, $v1, 16
    ctx->pc = 0x2c54dcu;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) << 16);
label_2c54e0:
    // 0x2c54e0: 0x3463ffff  ori         $v1, $v1, 0xFFFF
    ctx->pc = 0x2c54e0u;
    SET_GPR_U64(ctx, 3, GPR_U64(ctx, 3) | (uint64_t)(uint16_t)65535);
label_2c54e4:
    // 0x2c54e4: 0x441024  and         $v0, $v0, $a0
    ctx->pc = 0x2c54e4u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & GPR_U64(ctx, 4));
label_2c54e8:
    // 0x2c54e8: 0x431024  and         $v0, $v0, $v1
    ctx->pc = 0x2c54e8u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & GPR_U64(ctx, 3));
label_2c54ec:
    // 0x2c54ec: 0xfd024700  sd          $v0, 0x4700($t0)
    ctx->pc = 0x2c54ecu;
    WRITE64(ADD32(GPR_U32(ctx, 8), 18176), GPR_U64(ctx, 2));
label_2c54f0:
    // 0x2c54f0: 0x3e00008  jr          $ra
label_2c54f4:
    if (ctx->pc == 0x2C54F4u) {
        ctx->pc = 0x2C54F8u;
        goto label_2c54f8;
    }
    ctx->pc = 0x2C54F0u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C54F0u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C54F8u;
label_2c54f8:
    // 0x2c54f8: 0xa63821  addu        $a3, $a1, $a2
    ctx->pc = 0x2c54f8u;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 5), GPR_U32(ctx, 6)));
label_2c54fc:
    // 0x2c54fc: 0x2ce20081  sltiu       $v0, $a3, 0x81
    ctx->pc = 0x2c54fcu;
    SET_GPR_U64(ctx, 2, ((uint64_t)GPR_U64(ctx, 7) < (uint64_t)(int64_t)(int32_t)129) ? 1 : 0);
label_2c5500:
    // 0x2c5500: 0x14400008  bnez        $v0, . + 4 + (0x8 << 2)
label_2c5504:
    if (ctx->pc == 0x2C5504u) {
        ctx->pc = 0x2C5504u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5500u;
        // 0x2c5504: 0x80502d  daddu       $t2, $a0, $zero (Delay Slot)
        SET_GPR_U64(ctx, 10, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5508u;
        goto label_2c5508;
    }
    ctx->pc = 0x2C5500u;
    {
        const bool branch_taken_0x2c5500 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C5504u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5500u;
        // 0x2c5504: 0x80502d  daddu       $t2, $a0, $zero (Delay Slot)
        SET_GPR_U64(ctx, 10, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c5500) {
            ctx->pc = 0x2C5524u;
            goto label_2c5524;
        }
    }
    ctx->pc = 0x2C5508u;
label_2c5508:
    // 0x2c5508: 0x2cc20080  sltiu       $v0, $a2, 0x80
    ctx->pc = 0x2c5508u;
    SET_GPR_U64(ctx, 2, ((uint64_t)GPR_U64(ctx, 6) < (uint64_t)(int64_t)(int32_t)128) ? 1 : 0);
label_2c550c:
    // 0x2c550c: 0x10400003  beqz        $v0, . + 4 + (0x3 << 2)
label_2c5510:
    if (ctx->pc == 0x2C5510u) {
        ctx->pc = 0x2C5510u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C550Cu;
        // 0x2c5510: 0x24020080  addiu       $v0, $zero, 0x80 (Delay Slot)
        SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 128));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5514u;
        goto label_2c5514;
    }
    ctx->pc = 0x2C550Cu;
    {
        const bool branch_taken_0x2c550c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C5510u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C550Cu;
        // 0x2c5510: 0x24020080  addiu       $v0, $zero, 0x80 (Delay Slot)
        SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 128));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c550c) {
            ctx->pc = 0x2C551Cu;
            goto label_2c551c;
        }
    }
    ctx->pc = 0x2C5514u;
label_2c5514:
    // 0x2c5514: 0x10000003  b           . + 4 + (0x3 << 2)
label_2c5518:
    if (ctx->pc == 0x2C5518u) {
        ctx->pc = 0x2C5518u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5514u;
        // 0x2c5518: 0x462823  subu        $a1, $v0, $a2 (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)SUB32(GPR_U32(ctx, 2), GPR_U32(ctx, 6)));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C551Cu;
        goto label_2c551c;
    }
    ctx->pc = 0x2C5514u;
    {
        const bool branch_taken_0x2c5514 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C5518u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5514u;
        // 0x2c5518: 0x462823  subu        $a1, $v0, $a2 (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)SUB32(GPR_U32(ctx, 2), GPR_U32(ctx, 6)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c5514) {
            ctx->pc = 0x2C5524u;
            goto label_2c5524;
        }
    }
    ctx->pc = 0x2C551Cu;
label_2c551c:
    // 0x2c551c: 0x24060080  addiu       $a2, $zero, 0x80
    ctx->pc = 0x2c551cu;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 128));
label_2c5520:
    // 0x2c5520: 0x282d  daddu       $a1, $zero, $zero
    ctx->pc = 0x2c5520u;
    SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
label_2c5524:
    // 0x2c5524: 0xa62821  addu        $a1, $a1, $a2
    ctx->pc = 0x2c5524u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 5), GPR_U32(ctx, 6)));
label_2c5528:
    // 0x2c5528: 0xc5102b  sltu        $v0, $a2, $a1
    ctx->pc = 0x2c5528u;
    SET_GPR_U64(ctx, 2, ((uint64_t)GPR_U64(ctx, 6) < (uint64_t)GPR_U64(ctx, 5)) ? 1 : 0);
label_2c552c:
    // 0x2c552c: 0x1040000f  beqz        $v0, . + 4 + (0xF << 2)
label_2c5530:
    if (ctx->pc == 0x2C5530u) {
        ctx->pc = 0x2C5530u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C552Cu;
        // 0x2c5530: 0x402d  daddu       $t0, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 8, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5534u;
        goto label_2c5534;
    }
    ctx->pc = 0x2C552Cu;
    {
        const bool branch_taken_0x2c552c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C5530u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C552Cu;
        // 0x2c5530: 0x402d  daddu       $t0, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 8, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c552c) {
            ctx->pc = 0x2C556Cu;
            goto label_2c556c;
        }
    }
    ctx->pc = 0x2C5534u;
label_2c5534:
    // 0x2c5534: 0xa0382d  daddu       $a3, $a1, $zero
    ctx->pc = 0x2c5534u;
    SET_GPR_U64(ctx, 7, (uint64_t)GPR_U64(ctx, 5) + (uint64_t)GPR_U64(ctx, 0));
label_2c5538:
    // 0x2c5538: 0x3c098007  lui         $t1, 0x8007
    ctx->pc = 0x2c5538u;
    SET_GPR_S32(ctx, 9, (int32_t)((uint32_t)32775 << 16));
label_2c553c:
    // 0x2c553c: 0x3c058007  lui         $a1, 0x8007
    ctx->pc = 0x2c553cu;
    SET_GPR_S32(ctx, 5, (int32_t)((uint32_t)32775 << 16));
label_2c5540:
    // 0x2c5540: 0x24a247b0  addiu       $v0, $a1, 0x47B0
    ctx->pc = 0x2c5540u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 5), 18352));
label_2c5544:
    // 0x2c5544: 0x1482021  addu        $a0, $t2, $t0
    ctx->pc = 0x2c5544u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 10), GPR_U32(ctx, 8)));
label_2c5548:
    // 0x2c5548: 0xc21021  addu        $v0, $a2, $v0
    ctx->pc = 0x2c5548u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 6), GPR_U32(ctx, 2)));
label_2c554c:
    // 0x2c554c: 0x25080001  addiu       $t0, $t0, 0x1
    ctx->pc = 0x2c554cu;
    SET_GPR_S32(ctx, 8, (int32_t)ADD32(GPR_U32(ctx, 8), 1));
label_2c5550:
    // 0x2c5550: 0x90430000  lbu         $v1, 0x0($v0)
    ctx->pc = 0x2c5550u;
    SET_GPR_ZE32(ctx, 3, (uint8_t)READ8(ADD32(GPR_U32(ctx, 2), 0)));
label_2c5554:
    // 0x2c5554: 0x24c60001  addiu       $a2, $a2, 0x1
    ctx->pc = 0x2c5554u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 1));
label_2c5558:
    // 0x2c5558: 0xc7102b  sltu        $v0, $a2, $a3
    ctx->pc = 0x2c5558u;
    SET_GPR_U64(ctx, 2, ((uint64_t)GPR_U64(ctx, 6) < (uint64_t)GPR_U64(ctx, 7)) ? 1 : 0);
label_2c555c:
    // 0x2c555c: 0x1440fff8  bnez        $v0, . + 4 + (-0x8 << 2)
label_2c5560:
    if (ctx->pc == 0x2C5560u) {
        ctx->pc = 0x2C5560u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C555Cu;
        // 0x2c5560: 0xa0830000  sb          $v1, 0x0($a0) (Delay Slot)
        WRITE8(ADD32(GPR_U32(ctx, 4), 0), (uint8_t)GPR_U32(ctx, 3));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5564u;
        goto label_2c5564;
    }
    ctx->pc = 0x2C555Cu;
    {
        const bool branch_taken_0x2c555c = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C5560u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C555Cu;
        // 0x2c5560: 0xa0830000  sb          $v1, 0x0($a0) (Delay Slot)
        WRITE8(ADD32(GPR_U32(ctx, 4), 0), (uint8_t)GPR_U32(ctx, 3));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c555c) {
            ctx->pc = 0x2C5540u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c5540;
        }
    }
    ctx->pc = 0x2C5564u;
label_2c5564:
    // 0x2c5564: 0x10000003  b           . + 4 + (0x3 << 2)
label_2c5568:
    if (ctx->pc == 0x2C5568u) {
        ctx->pc = 0x2C5568u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5564u;
        // 0x2c5568: 0xdd234700  ld          $v1, 0x4700($t1) (Delay Slot)
        SET_GPR_U64(ctx, 3, READ64(ADD32(GPR_U32(ctx, 9), 18176)));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C556Cu;
        goto label_2c556c;
    }
    ctx->pc = 0x2C5564u;
    {
        const bool branch_taken_0x2c5564 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C5568u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5564u;
        // 0x2c5568: 0xdd234700  ld          $v1, 0x4700($t1) (Delay Slot)
        SET_GPR_U64(ctx, 3, READ64(ADD32(GPR_U32(ctx, 9), 18176)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c5564) {
            ctx->pc = 0x2C5574u;
            goto label_2c5574;
        }
    }
    ctx->pc = 0x2C556Cu;
label_2c556c:
    // 0x2c556c: 0x3c098007  lui         $t1, 0x8007
    ctx->pc = 0x2c556cu;
    SET_GPR_S32(ctx, 9, (int32_t)((uint32_t)32775 << 16));
label_2c5570:
    // 0x2c5570: 0xdd234700  ld          $v1, 0x4700($t1)
    ctx->pc = 0x2c5570u;
    SET_GPR_U64(ctx, 3, READ64(ADD32(GPR_U32(ctx, 9), 18176)));
label_2c5574:
    // 0x2c5574: 0x316b8  dsll        $v0, $v1, 26
    ctx->pc = 0x2c5574u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 3) << 26);
label_2c5578:
    // 0x2c5578: 0x2103f  dsra32      $v0, $v0, 0
    ctx->pc = 0x2c5578u;
    SET_GPR_S64(ctx, 2, GPR_S64(ctx, 2) >> (32 + 0));
label_2c557c:
    // 0x2c557c: 0x30420007  andi        $v0, $v0, 0x7
    ctx->pc = 0x2c557cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)7);
label_2c5580:
    // 0x2c5580: 0x14400003  bnez        $v0, . + 4 + (0x3 << 2)
label_2c5584:
    if (ctx->pc == 0x2C5584u) {
        ctx->pc = 0x2C5588u;
        goto label_2c5588;
    }
    ctx->pc = 0x2C5580u;
    {
        const bool branch_taken_0x2c5580 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        if (branch_taken_0x2c5580) {
            ctx->pc = 0x2C5590u;
            goto label_2c5590;
        }
    }
    ctx->pc = 0x2C5588u;
label_2c5588:
    // 0x2c5588: 0x3e00008  jr          $ra
label_2c558c:
    if (ctx->pc == 0x2C558Cu) {
        ctx->pc = 0x2C558Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5588u;
        // 0x2c558c: 0x102d  daddu       $v0, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5590u;
        goto label_2c5590;
    }
    ctx->pc = 0x2C5588u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C558Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5588u;
        // 0x2c558c: 0x102d  daddu       $v0, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C5588u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C5590u;
label_2c5590:
    // 0x2c5590: 0x3133e  dsrl32      $v0, $v1, 12
    ctx->pc = 0x2c5590u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 3) >> (32 + 12));
label_2c5594:
    // 0x2c5594: 0x3e00008  jr          $ra
label_2c5598:
    if (ctx->pc == 0x2C5598u) {
        ctx->pc = 0x2C5598u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5594u;
        // 0x2c5598: 0x3042000f  andi        $v0, $v0, 0xF (Delay Slot)
        SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)15);
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C559Cu;
        goto label_2c559c;
    }
    ctx->pc = 0x2C5594u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C5598u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5594u;
        // 0x2c5598: 0x3042000f  andi        $v0, $v0, 0xF (Delay Slot)
        SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)15);
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C5594u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C559Cu;
label_2c559c:
    // 0x2c559c: 0x0  nop
    ctx->pc = 0x2c559cu;
    // NOP
label_2c55a0:
    // 0x2c55a0: 0xa0182d  daddu       $v1, $a1, $zero
    ctx->pc = 0x2c55a0u;
    SET_GPR_U64(ctx, 3, (uint64_t)GPR_U64(ctx, 5) + (uint64_t)GPR_U64(ctx, 0));
label_2c55a4:
    // 0x2c55a4: 0x662821  addu        $a1, $v1, $a2
    ctx->pc = 0x2c55a4u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 3), GPR_U32(ctx, 6)));
label_2c55a8:
    // 0x2c55a8: 0x2ca20081  sltiu       $v0, $a1, 0x81
    ctx->pc = 0x2c55a8u;
    SET_GPR_U64(ctx, 2, ((uint64_t)GPR_U64(ctx, 5) < (uint64_t)(int64_t)(int32_t)129) ? 1 : 0);
label_2c55ac:
    // 0x2c55ac: 0x14400009  bnez        $v0, . + 4 + (0x9 << 2)
label_2c55b0:
    if (ctx->pc == 0x2C55B0u) {
        ctx->pc = 0x2C55B0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C55ACu;
        // 0x2c55b0: 0x80482d  daddu       $t1, $a0, $zero (Delay Slot)
        SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C55B4u;
        goto label_2c55b4;
    }
    ctx->pc = 0x2C55ACu;
    {
        const bool branch_taken_0x2c55ac = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C55B0u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C55ACu;
        // 0x2c55b0: 0x80482d  daddu       $t1, $a0, $zero (Delay Slot)
        SET_GPR_U64(ctx, 9, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c55ac) {
            ctx->pc = 0x2C55D4u;
            goto label_2c55d4;
        }
    }
    ctx->pc = 0x2C55B4u;
label_2c55b4:
    // 0x2c55b4: 0x2cc20080  sltiu       $v0, $a2, 0x80
    ctx->pc = 0x2c55b4u;
    SET_GPR_U64(ctx, 2, ((uint64_t)GPR_U64(ctx, 6) < (uint64_t)(int64_t)(int32_t)128) ? 1 : 0);
label_2c55b8:
    // 0x2c55b8: 0x10400003  beqz        $v0, . + 4 + (0x3 << 2)
label_2c55bc:
    if (ctx->pc == 0x2C55BCu) {
        ctx->pc = 0x2C55BCu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C55B8u;
        // 0x2c55bc: 0x24020080  addiu       $v0, $zero, 0x80 (Delay Slot)
        SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 128));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C55C0u;
        goto label_2c55c0;
    }
    ctx->pc = 0x2C55B8u;
    {
        const bool branch_taken_0x2c55b8 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C55BCu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C55B8u;
        // 0x2c55bc: 0x24020080  addiu       $v0, $zero, 0x80 (Delay Slot)
        SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 128));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c55b8) {
            ctx->pc = 0x2C55C8u;
            goto label_2c55c8;
        }
    }
    ctx->pc = 0x2C55C0u;
label_2c55c0:
    // 0x2c55c0: 0x10000003  b           . + 4 + (0x3 << 2)
label_2c55c4:
    if (ctx->pc == 0x2C55C4u) {
        ctx->pc = 0x2C55C4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C55C0u;
        // 0x2c55c4: 0x461823  subu        $v1, $v0, $a2 (Delay Slot)
        SET_GPR_S32(ctx, 3, (int32_t)SUB32(GPR_U32(ctx, 2), GPR_U32(ctx, 6)));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C55C8u;
        goto label_2c55c8;
    }
    ctx->pc = 0x2C55C0u;
    {
        const bool branch_taken_0x2c55c0 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C55C4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C55C0u;
        // 0x2c55c4: 0x461823  subu        $v1, $v0, $a2 (Delay Slot)
        SET_GPR_S32(ctx, 3, (int32_t)SUB32(GPR_U32(ctx, 2), GPR_U32(ctx, 6)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c55c0) {
            ctx->pc = 0x2C55D0u;
            goto label_2c55d0;
        }
    }
    ctx->pc = 0x2C55C8u;
label_2c55c8:
    // 0x2c55c8: 0x24060080  addiu       $a2, $zero, 0x80
    ctx->pc = 0x2c55c8u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 128));
label_2c55cc:
    // 0x2c55cc: 0x182d  daddu       $v1, $zero, $zero
    ctx->pc = 0x2c55ccu;
    SET_GPR_U64(ctx, 3, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
label_2c55d0:
    // 0x2c55d0: 0x662821  addu        $a1, $v1, $a2
    ctx->pc = 0x2c55d0u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 3), GPR_U32(ctx, 6)));
label_2c55d4:
    // 0x2c55d4: 0xc5102b  sltu        $v0, $a2, $a1
    ctx->pc = 0x2c55d4u;
    SET_GPR_U64(ctx, 2, ((uint64_t)GPR_U64(ctx, 6) < (uint64_t)GPR_U64(ctx, 5)) ? 1 : 0);
label_2c55d8:
    // 0x2c55d8: 0x1040000c  beqz        $v0, . + 4 + (0xC << 2)
label_2c55dc:
    if (ctx->pc == 0x2C55DCu) {
        ctx->pc = 0x2C55DCu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C55D8u;
        // 0x2c55dc: 0x382d  daddu       $a3, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 7, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C55E0u;
        goto label_2c55e0;
    }
    ctx->pc = 0x2C55D8u;
    {
        const bool branch_taken_0x2c55d8 = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C55DCu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C55D8u;
        // 0x2c55dc: 0x382d  daddu       $a3, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 7, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c55d8) {
            ctx->pc = 0x2C560Cu;
            goto label_2c560c;
        }
    }
    ctx->pc = 0x2C55E0u;
label_2c55e0:
    // 0x2c55e0: 0x3c088007  lui         $t0, 0x8007
    ctx->pc = 0x2c55e0u;
    SET_GPR_S32(ctx, 8, (int32_t)((uint32_t)32775 << 16));
label_2c55e4:
    // 0x2c55e4: 0x0  nop
    ctx->pc = 0x2c55e4u;
    // NOP
label_2c55e8:
    // 0x2c55e8: 0x1271021  addu        $v0, $t1, $a3
    ctx->pc = 0x2c55e8u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 9), GPR_U32(ctx, 7)));
label_2c55ec:
    // 0x2c55ec: 0x250347b0  addiu       $v1, $t0, 0x47B0
    ctx->pc = 0x2c55ecu;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 8), 18352));
label_2c55f0:
    // 0x2c55f0: 0xc31821  addu        $v1, $a2, $v1
    ctx->pc = 0x2c55f0u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 6), GPR_U32(ctx, 3)));
label_2c55f4:
    // 0x2c55f4: 0x90440000  lbu         $a0, 0x0($v0)
    ctx->pc = 0x2c55f4u;
    SET_GPR_ZE32(ctx, 4, (uint8_t)READ8(ADD32(GPR_U32(ctx, 2), 0)));
label_2c55f8:
    // 0x2c55f8: 0x24c60001  addiu       $a2, $a2, 0x1
    ctx->pc = 0x2c55f8u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 6), 1));
label_2c55fc:
    // 0x2c55fc: 0x24e70001  addiu       $a3, $a3, 0x1
    ctx->pc = 0x2c55fcu;
    SET_GPR_S32(ctx, 7, (int32_t)ADD32(GPR_U32(ctx, 7), 1));
label_2c5600:
    // 0x2c5600: 0xc5102b  sltu        $v0, $a2, $a1
    ctx->pc = 0x2c5600u;
    SET_GPR_U64(ctx, 2, ((uint64_t)GPR_U64(ctx, 6) < (uint64_t)GPR_U64(ctx, 5)) ? 1 : 0);
label_2c5604:
    // 0x2c5604: 0x1440fff8  bnez        $v0, . + 4 + (-0x8 << 2)
label_2c5608:
    if (ctx->pc == 0x2C5608u) {
        ctx->pc = 0x2C5608u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5604u;
        // 0x2c5608: 0xa0640000  sb          $a0, 0x0($v1) (Delay Slot)
        WRITE8(ADD32(GPR_U32(ctx, 3), 0), (uint8_t)GPR_U32(ctx, 4));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C560Cu;
        goto label_2c560c;
    }
    ctx->pc = 0x2C5604u;
    {
        const bool branch_taken_0x2c5604 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C5608u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5604u;
        // 0x2c5608: 0xa0640000  sb          $a0, 0x0($v1) (Delay Slot)
        WRITE8(ADD32(GPR_U32(ctx, 3), 0), (uint8_t)GPR_U32(ctx, 4));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c5604) {
            ctx->pc = 0x2C55E8u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c55e8;
        }
    }
    ctx->pc = 0x2C560Cu;
label_2c560c:
    // 0x2c560c: 0x3e00008  jr          $ra
label_2c5610:
    if (ctx->pc == 0x2C5610u) {
        ctx->pc = 0x2C5614u;
        goto label_2c5614;
    }
    ctx->pc = 0x2C560Cu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C560Cu, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C5614u;
label_2c5614:
    // 0x2c5614: 0x0  nop
    ctx->pc = 0x2c5614u;
    // NOP
label_2c5618:
    // 0x2c5618: 0x27bdfff0  addiu       $sp, $sp, -0x10
    ctx->pc = 0x2c5618u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967280));
label_2c561c:
    // 0x2c561c: 0x3c021000  lui         $v0, 0x1000
    ctx->pc = 0x2c561cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)4096 << 16));
label_2c5620:
    // 0x2c5620: 0xffbf0000  sd          $ra, 0x0($sp)
    ctx->pc = 0x2c5620u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 0), GPR_U64(ctx, 31));
label_2c5624:
    // 0x2c5624: 0x24030004  addiu       $v1, $zero, 0x4
    ctx->pc = 0x2c5624u;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 0), 4));
label_2c5628:
    // 0x2c5628: 0x3442f000  ori         $v0, $v0, 0xF000
    ctx->pc = 0x2c5628u;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)61440);
label_2c562c:
    // 0x2c562c: 0x3c041000  lui         $a0, 0x1000
    ctx->pc = 0x2c562cu;
    SET_GPR_S32(ctx, 4, (int32_t)((uint32_t)4096 << 16));
label_2c5630:
    // 0x2c5630: 0xac430000  sw          $v1, 0x0($v0)
    ctx->pc = 0x2c5630u;
    runtime->Store32(rdram, ctx, ADD32(GPR_U32(ctx, 2), 0), GPR_U32(ctx, 3)); // MMIO: 0x1000f000
label_2c5634:
    // 0x2c5634: 0x3484f000  ori         $a0, $a0, 0xF000
    ctx->pc = 0x2c5634u;
    SET_GPR_U64(ctx, 4, GPR_U64(ctx, 4) | (uint64_t)(uint16_t)61440);
label_2c5638:
    // 0x2c5638: 0x8c820000  lw          $v0, 0x0($a0)
    ctx->pc = 0x2c5638u;
    SET_GPR_S32(ctx, 2, (int32_t)runtime->Load32(rdram, ctx, ADD32(GPR_U32(ctx, 4), 0))); // MMIO: 0x1000f000
label_2c563c:
    // 0x2c563c: 0x30420004  andi        $v0, $v0, 0x4
    ctx->pc = 0x2c563cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) & (uint64_t)(uint16_t)4);
label_2c5640:
    // 0x2c5640: 0x0  nop
    ctx->pc = 0x2c5640u;
    // NOP
label_2c5644:
    // 0x2c5644: 0x0  nop
    ctx->pc = 0x2c5644u;
    // NOP
label_2c5648:
    // 0x2c5648: 0x0  nop
    ctx->pc = 0x2c5648u;
    // NOP
label_2c564c:
    // 0x2c564c: 0x1040fffa  beqz        $v0, . + 4 + (-0x6 << 2)
label_2c5650:
    if (ctx->pc == 0x2C5650u) {
        ctx->pc = 0x2C5654u;
        goto label_2c5654;
    }
    ctx->pc = 0x2C564Cu;
    {
        const bool branch_taken_0x2c564c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c564c) {
            ctx->pc = 0x2C5638u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c5638;
        }
    }
    ctx->pc = 0x2C5654u;
label_2c5654:
    // 0x2c5654: 0x3c021000  lui         $v0, 0x1000
    ctx->pc = 0x2c5654u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)4096 << 16));
label_2c5658:
    // 0x2c5658: 0x24040004  addiu       $a0, $zero, 0x4
    ctx->pc = 0x2c5658u;
    SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 4));
label_2c565c:
    // 0x2c565c: 0x3442f000  ori         $v0, $v0, 0xF000
    ctx->pc = 0x2c565cu;
    SET_GPR_U64(ctx, 2, GPR_U64(ctx, 2) | (uint64_t)(uint16_t)61440);
label_2c5660:
    // 0x2c5660: 0x3c038007  lui         $v1, 0x8007
    ctx->pc = 0x2c5660u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)32775 << 16));
label_2c5664:
    // 0x2c5664: 0xac440000  sw          $a0, 0x0($v0)
    ctx->pc = 0x2c5664u;
    runtime->Store32(rdram, ctx, ADD32(GPR_U32(ctx, 2), 0), GPR_U32(ctx, 4)); // MMIO: 0x1000f000
label_2c5668:
    // 0x2c5668: 0x8c624760  lw          $v0, 0x4760($v1)
    ctx->pc = 0x2c5668u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 18272)));
label_2c566c:
    // 0x2c566c: 0x40f809  jalr        $v0
label_2c5670:
    if (ctx->pc == 0x2C5670u) {
        ctx->pc = 0x2C5674u;
        goto label_2c5674;
    }
    ctx->pc = 0x2C566Cu;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 2);
        SET_GPR_U32(ctx, 31, 0x2C5674u);
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C566Cu, 0x2C5674u, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C5674u;
label_2c5674:
    // 0x2c5674: 0x3c028007  lui         $v0, 0x8007
    ctx->pc = 0x2c5674u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)32775 << 16));
label_2c5678:
    // 0x2c5678: 0x24050002  addiu       $a1, $zero, 0x2
    ctx->pc = 0x2c5678u;
    SET_GPR_S32(ctx, 5, (int32_t)ADD32(GPR_U32(ctx, 0), 2));
label_2c567c:
    // 0x2c567c: 0x8c434764  lw          $v1, 0x4764($v0)
    ctx->pc = 0x2c567cu;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 18276)));
label_2c5680:
    // 0x2c5680: 0x24060001  addiu       $a2, $zero, 0x1
    ctx->pc = 0x2c5680u;
    SET_GPR_S32(ctx, 6, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
label_2c5684:
    // 0x2c5684: 0x60f809  jalr        $v1
label_2c5688:
    if (ctx->pc == 0x2C5688u) {
        ctx->pc = 0x2C5688u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5684u;
        // 0x2c5688: 0x24040001  addiu       $a0, $zero, 0x1 (Delay Slot)
        SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C568Cu;
        goto label_2c568c;
    }
    ctx->pc = 0x2C5684u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 3);
        SET_GPR_U32(ctx, 31, 0x2C568Cu);
        ctx->pc = 0x2C5688u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5684u;
        // 0x2c5688: 0x24040001  addiu       $a0, $zero, 0x1 (Delay Slot)
        SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C5684u, 0x2C568Cu, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C568Cu;
label_2c568c:
    // 0x2c568c: 0x3c028007  lui         $v0, 0x8007
    ctx->pc = 0x2c568cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)32775 << 16));
label_2c5690:
    // 0x2c5690: 0x8c43474c  lw          $v1, 0x474C($v0)
    ctx->pc = 0x2c5690u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 18252)));
label_2c5694:
    // 0x2c5694: 0x60f809  jalr        $v1
label_2c5698:
    if (ctx->pc == 0x2C5698u) {
        ctx->pc = 0x2C5698u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5694u;
        // 0x2c5698: 0x3404dffd  ori         $a0, $zero, 0xDFFD (Delay Slot)
        SET_GPR_U64(ctx, 4, GPR_U64(ctx, 0) | (uint64_t)(uint16_t)57341);
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C569Cu;
        goto label_2c569c;
    }
    ctx->pc = 0x2C5694u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 3);
        SET_GPR_U32(ctx, 31, 0x2C569Cu);
        ctx->pc = 0x2C5698u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5694u;
        // 0x2c5698: 0x3404dffd  ori         $a0, $zero, 0xDFFD (Delay Slot)
        SET_GPR_U64(ctx, 4, GPR_U64(ctx, 0) | (uint64_t)(uint16_t)57341);
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C5694u, 0x2C569Cu, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C569Cu;
label_2c569c:
    // 0x2c569c: 0x3c028007  lui         $v0, 0x8007
    ctx->pc = 0x2c569cu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)32775 << 16));
label_2c56a0:
    // 0x2c56a0: 0x8c434750  lw          $v1, 0x4750($v0)
    ctx->pc = 0x2c56a0u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 18256)));
label_2c56a4:
    // 0x2c56a4: 0x60f809  jalr        $v1
label_2c56a8:
    if (ctx->pc == 0x2C56A8u) {
        ctx->pc = 0x2C56ACu;
        goto label_2c56ac;
    }
    ctx->pc = 0x2C56A4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 3);
        SET_GPR_U32(ctx, 31, 0x2C56ACu);
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C56A4u, 0x2C56ACu, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C56ACu;
label_2c56ac:
    // 0x2c56ac: 0x3c028007  lui         $v0, 0x8007
    ctx->pc = 0x2c56acu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)32775 << 16));
label_2c56b0:
    // 0x2c56b0: 0x8c43475c  lw          $v1, 0x475C($v0)
    ctx->pc = 0x2c56b0u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 18268)));
label_2c56b4:
    // 0x2c56b4: 0x60f809  jalr        $v1
label_2c56b8:
    if (ctx->pc == 0x2C56B8u) {
        ctx->pc = 0x2C56B8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C56B4u;
        // 0x2c56b8: 0x2404007f  addiu       $a0, $zero, 0x7F (Delay Slot)
        SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 127));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C56BCu;
        goto label_2c56bc;
    }
    ctx->pc = 0x2C56B4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 3);
        SET_GPR_U32(ctx, 31, 0x2C56BCu);
        ctx->pc = 0x2C56B8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C56B4u;
        // 0x2c56b8: 0x2404007f  addiu       $a0, $zero, 0x7F (Delay Slot)
        SET_GPR_S32(ctx, 4, (int32_t)ADD32(GPR_U32(ctx, 0), 127));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C56B4u, 0x2C56BCu, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C56BCu;
label_2c56bc:
    // 0x2c56bc: 0x3c028007  lui         $v0, 0x8007
    ctx->pc = 0x2c56bcu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)32775 << 16));
label_2c56c0:
    // 0x2c56c0: 0x8c434754  lw          $v1, 0x4754($v0)
    ctx->pc = 0x2c56c0u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 18260)));
label_2c56c4:
    // 0x2c56c4: 0x60f809  jalr        $v1
label_2c56c8:
    if (ctx->pc == 0x2C56C8u) {
        ctx->pc = 0x2C56CCu;
        goto label_2c56cc;
    }
    ctx->pc = 0x2C56C4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 3);
        SET_GPR_U32(ctx, 31, 0x2C56CCu);
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C56C4u, 0x2C56CCu, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C56CCu;
label_2c56cc:
    // 0x2c56cc: 0x3c028007  lui         $v0, 0x8007
    ctx->pc = 0x2c56ccu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)32775 << 16));
label_2c56d0:
    // 0x2c56d0: 0x8c434758  lw          $v1, 0x4758($v0)
    ctx->pc = 0x2c56d0u;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 18264)));
label_2c56d4:
    // 0x2c56d4: 0x60f809  jalr        $v1
label_2c56d8:
    if (ctx->pc == 0x2C56D8u) {
        ctx->pc = 0x2C56DCu;
        goto label_2c56dc;
    }
    ctx->pc = 0x2C56D4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 3);
        SET_GPR_U32(ctx, 31, 0x2C56DCu);
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C56D4u, 0x2C56DCu, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C56DCu;
label_2c56dc:
    // 0x2c56dc: 0xdfbf0000  ld          $ra, 0x0($sp)
    ctx->pc = 0x2c56dcu;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 0)));
label_2c56e0:
    // 0x2c56e0: 0x3e00008  jr          $ra
label_2c56e4:
    if (ctx->pc == 0x2C56E4u) {
        ctx->pc = 0x2C56E4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C56E0u;
        // 0x2c56e4: 0x27bd0010  addiu       $sp, $sp, 0x10 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C56E8u;
        goto label_2c56e8;
    }
    ctx->pc = 0x2C56E0u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C56E4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C56E0u;
        // 0x2c56e4: 0x27bd0010  addiu       $sp, $sp, 0x10 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 16));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C56E0u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C56E8u;
label_2c56e8:
    // 0x2c56e8: 0x27bdff50  addiu       $sp, $sp, -0xB0
    ctx->pc = 0x2c56e8u;
    SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 4294967120));
label_2c56ec:
    // 0x2c56ec: 0x3c028007  lui         $v0, 0x8007
    ctx->pc = 0x2c56ecu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)32775 << 16));
label_2c56f0:
    // 0x2c56f0: 0xffbe0090  sd          $fp, 0x90($sp)
    ctx->pc = 0x2c56f0u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 144), GPR_U64(ctx, 30));
label_2c56f4:
    // 0x2c56f4: 0x3c038007  lui         $v1, 0x8007
    ctx->pc = 0x2c56f4u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)32775 << 16));
label_2c56f8:
    // 0x2c56f8: 0xffb70080  sd          $s7, 0x80($sp)
    ctx->pc = 0x2c56f8u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 128), GPR_U64(ctx, 23));
label_2c56fc:
    // 0x2c56fc: 0x241e0010  addiu       $fp, $zero, 0x10
    ctx->pc = 0x2c56fcu;
    SET_GPR_S32(ctx, 30, (int32_t)ADD32(GPR_U32(ctx, 0), 16));
label_2c5700:
    // 0x2c5700: 0xffb60070  sd          $s6, 0x70($sp)
    ctx->pc = 0x2c5700u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 112), GPR_U64(ctx, 22));
label_2c5704:
    // 0x2c5704: 0x3c178007  lui         $s7, 0x8007
    ctx->pc = 0x2c5704u;
    SET_GPR_S32(ctx, 23, (int32_t)((uint32_t)32775 << 16));
label_2c5708:
    // 0x2c5708: 0xffb50060  sd          $s5, 0x60($sp)
    ctx->pc = 0x2c5708u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 96), GPR_U64(ctx, 21));
label_2c570c:
    // 0x2c570c: 0x3c168007  lui         $s6, 0x8007
    ctx->pc = 0x2c570cu;
    SET_GPR_S32(ctx, 22, (int32_t)((uint32_t)32775 << 16));
label_2c5710:
    // 0x2c5710: 0xffb40050  sd          $s4, 0x50($sp)
    ctx->pc = 0x2c5710u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 80), GPR_U64(ctx, 20));
label_2c5714:
    // 0x2c5714: 0x80a82d  daddu       $s5, $a0, $zero
    ctx->pc = 0x2c5714u;
    SET_GPR_U64(ctx, 21, (uint64_t)GPR_U64(ctx, 4) + (uint64_t)GPR_U64(ctx, 0));
label_2c5718:
    // 0x2c5718: 0xffb20030  sd          $s2, 0x30($sp)
    ctx->pc = 0x2c5718u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 48), GPR_U64(ctx, 18));
label_2c571c:
    // 0x2c571c: 0xc0a02d  daddu       $s4, $a2, $zero
    ctx->pc = 0x2c571cu;
    SET_GPR_U64(ctx, 20, (uint64_t)GPR_U64(ctx, 6) + (uint64_t)GPR_U64(ctx, 0));
label_2c5720:
    // 0x2c5720: 0xffb10020  sd          $s1, 0x20($sp)
    ctx->pc = 0x2c5720u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 32), GPR_U64(ctx, 17));
label_2c5724:
    // 0x2c5724: 0x3c128007  lui         $s2, 0x8007
    ctx->pc = 0x2c5724u;
    SET_GPR_S32(ctx, 18, (int32_t)((uint32_t)32775 << 16));
label_2c5728:
    // 0x2c5728: 0xffb00010  sd          $s0, 0x10($sp)
    ctx->pc = 0x2c5728u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 16), GPR_U64(ctx, 16));
label_2c572c:
    // 0x2c572c: 0x2411004c  addiu       $s1, $zero, 0x4C
    ctx->pc = 0x2c572cu;
    SET_GPR_S32(ctx, 17, (int32_t)ADD32(GPR_U32(ctx, 0), 76));
label_2c5730:
    // 0x2c5730: 0x8c484728  lw          $t0, 0x4728($v0)
    ctx->pc = 0x2c5730u;
    SET_GPR_S32(ctx, 8, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 18216)));
label_2c5734:
    // 0x2c5734: 0x24100001  addiu       $s0, $zero, 0x1
    ctx->pc = 0x2c5734u;
    SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 0), 1));
label_2c5738:
    // 0x2c5738: 0xffbf00a0  sd          $ra, 0xA0($sp)
    ctx->pc = 0x2c5738u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 160), GPR_U64(ctx, 31));
label_2c573c:
    // 0x2c573c: 0xafa50000  sw          $a1, 0x0($sp)
    ctx->pc = 0x2c573cu;
    WRITE32(ADD32(GPR_U32(ctx, 29), 0), GPR_U32(ctx, 5));
label_2c5740:
    // 0x2c5740: 0xffb30040  sd          $s3, 0x40($sp)
    ctx->pc = 0x2c5740u;
    WRITE64(ADD32(GPR_U32(ctx, 29), 64), GPR_U64(ctx, 19));
label_2c5744:
    // 0x2c5744: 0x8d130000  lw          $s3, 0x0($t0)
    ctx->pc = 0x2c5744u;
    SET_GPR_S32(ctx, 19, (int32_t)READ32(ADD32(GPR_U32(ctx, 8), 0)));
label_2c5748:
    // 0x2c5748: 0x8c624730  lw          $v0, 0x4730($v1)
    ctx->pc = 0x2c5748u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 18224)));
label_2c574c:
    // 0x2c574c: 0xafa70004  sw          $a3, 0x4($sp)
    ctx->pc = 0x2c574cu;
    WRITE32(ADD32(GPR_U32(ctx, 29), 4), GPR_U32(ctx, 7));
label_2c5750:
    // 0x2c5750: 0x40f809  jalr        $v0
label_2c5754:
    if (ctx->pc == 0x2C5754u) {
        ctx->pc = 0x2C5754u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5750u;
        // 0x2c5754: 0x260202d  daddu       $a0, $s3, $zero (Delay Slot)
        SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 19) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5758u;
        goto label_2c5758;
    }
    ctx->pc = 0x2C5750u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 2);
        SET_GPR_U32(ctx, 31, 0x2C5758u);
        ctx->pc = 0x2C5754u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5750u;
        // 0x2c5754: 0x260202d  daddu       $a0, $s3, $zero (Delay Slot)
        SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 19) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C5750u, 0x2C5758u, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C5758u;
label_2c5758:
    // 0x2c5758: 0x3c038007  lui         $v1, 0x8007
    ctx->pc = 0x2c5758u;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)32775 << 16));
label_2c575c:
    // 0x2c575c: 0x260202d  daddu       $a0, $s3, $zero
    ctx->pc = 0x2c575cu;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 19) + (uint64_t)GPR_U64(ctx, 0));
label_2c5760:
    // 0x2c5760: 0x8c624734  lw          $v0, 0x4734($v1)
    ctx->pc = 0x2c5760u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 18228)));
label_2c5764:
    // 0x2c5764: 0x40f809  jalr        $v0
label_2c5768:
    if (ctx->pc == 0x2C5768u) {
        ctx->pc = 0x2C5768u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5764u;
        // 0x2c5768: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C576Cu;
        goto label_2c576c;
    }
    ctx->pc = 0x2C5764u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 2);
        SET_GPR_U32(ctx, 31, 0x2C576Cu);
        ctx->pc = 0x2C5768u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5764u;
        // 0x2c5768: 0x282d  daddu       $a1, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 5, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C5764u, 0x2C576Cu, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C576Cu;
label_2c576c:
    // 0x2c576c: 0x0  nop
    ctx->pc = 0x2c576cu;
    // NOP
label_2c5770:
    // 0x2c5770: 0x8ec24748  lw          $v0, 0x4748($s6)
    ctx->pc = 0x2c5770u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 22), 18248)));
label_2c5774:
    // 0x2c5774: 0x2221021  addu        $v0, $s1, $v0
    ctx->pc = 0x2c5774u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 17), GPR_U32(ctx, 2)));
label_2c5778:
    // 0x2c5778: 0x8c420008  lw          $v0, 0x8($v0)
    ctx->pc = 0x2c5778u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 8)));
label_2c577c:
    // 0x2c577c: 0x50400010  beql        $v0, $zero, . + 4 + (0x10 << 2)
label_2c5780:
    if (ctx->pc == 0x2C5780u) {
        ctx->pc = 0x2C5780u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C577Cu;
        // 0x2c5780: 0x26100001  addiu       $s0, $s0, 0x1 (Delay Slot)
        SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 16), 1));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5784u;
        goto label_2c5784;
    }
    ctx->pc = 0x2C577Cu;
    {
        const bool branch_taken_0x2c577c = (GPR_U64(ctx, 2) == GPR_U64(ctx, 0));
        if (branch_taken_0x2c577c) {
            ctx->pc = 0x2C5780u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C577Cu;
            // 0x2c5780: 0x26100001  addiu       $s0, $s0, 0x1 (Delay Slot)
            SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 16), 1));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C57C0u;
            goto label_2c57c0;
        }
    }
    ctx->pc = 0x2C5784u;
label_2c5784:
    // 0x2c5784: 0x5213000e  beql        $s0, $s3, . + 4 + (0xE << 2)
label_2c5788:
    if (ctx->pc == 0x2C5788u) {
        ctx->pc = 0x2C5788u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5784u;
        // 0x2c5788: 0x26100001  addiu       $s0, $s0, 0x1 (Delay Slot)
        SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 16), 1));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C578Cu;
        goto label_2c578c;
    }
    ctx->pc = 0x2C5784u;
    {
        const bool branch_taken_0x2c5784 = (GPR_U64(ctx, 16) == GPR_U64(ctx, 19));
        if (branch_taken_0x2c5784) {
            ctx->pc = 0x2C5788u;
            ctx->in_delay_slot = true;
            ctx->branch_pc = 0x2C5784u;
            // 0x2c5788: 0x26100001  addiu       $s0, $s0, 0x1 (Delay Slot)
            SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 16), 1));
            ctx->in_delay_slot = false;
            ctx->pc = 0x2C57C0u;
            goto label_2c57c0;
        }
    }
    ctx->pc = 0x2C578Cu;
label_2c578c:
    // 0x2c578c: 0x145e0006  bne         $v0, $fp, . + 4 + (0x6 << 2)
label_2c5790:
    if (ctx->pc == 0x2C5790u) {
        ctx->pc = 0x2C5790u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C578Cu;
        // 0x2c5790: 0x8ee24744  lw          $v0, 0x4744($s7) (Delay Slot)
        SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 23), 18244)));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5794u;
        goto label_2c5794;
    }
    ctx->pc = 0x2C578Cu;
    {
        const bool branch_taken_0x2c578c = (GPR_U64(ctx, 2) != GPR_U64(ctx, 30));
        ctx->pc = 0x2C5790u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C578Cu;
        // 0x2c5790: 0x8ee24744  lw          $v0, 0x4744($s7) (Delay Slot)
        SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 23), 18244)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c578c) {
            ctx->pc = 0x2C57A8u;
            goto label_2c57a8;
        }
    }
    ctx->pc = 0x2C5794u;
label_2c5794:
    // 0x2c5794: 0x8e424740  lw          $v0, 0x4740($s2)
    ctx->pc = 0x2c5794u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 18), 18240)));
label_2c5798:
    // 0x2c5798: 0x40f809  jalr        $v0
label_2c579c:
    if (ctx->pc == 0x2C579Cu) {
        ctx->pc = 0x2C579Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5798u;
        // 0x2c579c: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
        SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C57A0u;
        goto label_2c57a0;
    }
    ctx->pc = 0x2C5798u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 2);
        SET_GPR_U32(ctx, 31, 0x2C57A0u);
        ctx->pc = 0x2C579Cu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5798u;
        // 0x2c579c: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
        SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C5798u, 0x2C57A0u, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C57A0u;
label_2c57a0:
    // 0x2c57a0: 0x10000007  b           . + 4 + (0x7 << 2)
label_2c57a4:
    if (ctx->pc == 0x2C57A4u) {
        ctx->pc = 0x2C57A4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C57A0u;
        // 0x2c57a4: 0x26100001  addiu       $s0, $s0, 0x1 (Delay Slot)
        SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 16), 1));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C57A8u;
        goto label_2c57a8;
    }
    ctx->pc = 0x2C57A0u;
    {
        const bool branch_taken_0x2c57a0 = (GPR_U64(ctx, 0) == GPR_U64(ctx, 0));
        ctx->pc = 0x2C57A4u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C57A0u;
        // 0x2c57a4: 0x26100001  addiu       $s0, $s0, 0x1 (Delay Slot)
        SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 16), 1));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c57a0) {
            ctx->pc = 0x2C57C0u;
            goto label_2c57c0;
        }
    }
    ctx->pc = 0x2C57A8u;
label_2c57a8:
    // 0x2c57a8: 0x40f809  jalr        $v0
label_2c57ac:
    if (ctx->pc == 0x2C57ACu) {
        ctx->pc = 0x2C57ACu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C57A8u;
        // 0x2c57ac: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
        SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C57B0u;
        goto label_2c57b0;
    }
    ctx->pc = 0x2C57A8u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 2);
        SET_GPR_U32(ctx, 31, 0x2C57B0u);
        ctx->pc = 0x2C57ACu;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C57A8u;
        // 0x2c57ac: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
        SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C57A8u, 0x2C57B0u, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C57B0u;
label_2c57b0:
    // 0x2c57b0: 0x8e424740  lw          $v0, 0x4740($s2)
    ctx->pc = 0x2c57b0u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 18), 18240)));
label_2c57b4:
    // 0x2c57b4: 0x40f809  jalr        $v0
label_2c57b8:
    if (ctx->pc == 0x2C57B8u) {
        ctx->pc = 0x2C57B8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C57B4u;
        // 0x2c57b8: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
        SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C57BCu;
        goto label_2c57bc;
    }
    ctx->pc = 0x2C57B4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 2);
        SET_GPR_U32(ctx, 31, 0x2C57BCu);
        ctx->pc = 0x2C57B8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C57B4u;
        // 0x2c57b8: 0x200202d  daddu       $a0, $s0, $zero (Delay Slot)
        SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 16) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C57B4u, 0x2C57BCu, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C57BCu;
label_2c57bc:
    // 0x2c57bc: 0x26100001  addiu       $s0, $s0, 0x1
    ctx->pc = 0x2c57bcu;
    SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 16), 1));
label_2c57c0:
    // 0x2c57c0: 0x2a020100  slti        $v0, $s0, 0x100
    ctx->pc = 0x2c57c0u;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 16) < (int64_t)(int32_t)256) ? 1 : 0);
label_2c57c4:
    // 0x2c57c4: 0x1440ffea  bnez        $v0, . + 4 + (-0x16 << 2)
label_2c57c8:
    if (ctx->pc == 0x2C57C8u) {
        ctx->pc = 0x2C57C8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C57C4u;
        // 0x2c57c8: 0x2631004c  addiu       $s1, $s1, 0x4C (Delay Slot)
        SET_GPR_S32(ctx, 17, (int32_t)ADD32(GPR_U32(ctx, 17), 76));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C57CCu;
        goto label_2c57cc;
    }
    ctx->pc = 0x2C57C4u;
    {
        const bool branch_taken_0x2c57c4 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C57C8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C57C4u;
        // 0x2c57c8: 0x2631004c  addiu       $s1, $s1, 0x4C (Delay Slot)
        SET_GPR_S32(ctx, 17, (int32_t)ADD32(GPR_U32(ctx, 17), 76));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c57c4) {
            ctx->pc = 0x2C5770u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c5770;
        }
    }
    ctx->pc = 0x2C57CCu;
label_2c57cc:
    // 0x2c57cc: 0x3c038007  lui         $v1, 0x8007
    ctx->pc = 0x2c57ccu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)32775 << 16));
label_2c57d0:
    // 0x2c57d0: 0x8c62473c  lw          $v0, 0x473C($v1)
    ctx->pc = 0x2c57d0u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 18236)));
label_2c57d4:
    // 0x2c57d4: 0x40f809  jalr        $v0
label_2c57d8:
    if (ctx->pc == 0x2C57D8u) {
        ctx->pc = 0x2C57D8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C57D4u;
        // 0x2c57d8: 0x802d  daddu       $s0, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C57DCu;
        goto label_2c57dc;
    }
    ctx->pc = 0x2C57D4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 2);
        SET_GPR_U32(ctx, 31, 0x2C57DCu);
        ctx->pc = 0x2C57D8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C57D4u;
        // 0x2c57d8: 0x802d  daddu       $s0, $zero, $zero (Delay Slot)
        SET_GPR_U64(ctx, 16, (uint64_t)GPR_U64(ctx, 0) + (uint64_t)GPR_U64(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C57D4u, 0x2C57DCu, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C57DCu;
label_2c57dc:
    // 0x2c57dc: 0x3c038007  lui         $v1, 0x8007
    ctx->pc = 0x2c57dcu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)32775 << 16));
label_2c57e0:
    // 0x2c57e0: 0x8c624738  lw          $v0, 0x4738($v1)
    ctx->pc = 0x2c57e0u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 18232)));
label_2c57e4:
    // 0x2c57e4: 0x40f809  jalr        $v0
label_2c57e8:
    if (ctx->pc == 0x2C57E8u) {
        ctx->pc = 0x2C57ECu;
        goto label_2c57ec;
    }
    ctx->pc = 0x2C57E4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 2);
        SET_GPR_U32(ctx, 31, 0x2C57ECu);
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C57E4u, 0x2C57ECu, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C57ECu;
label_2c57ec:
    // 0x2c57ec: 0x3c038007  lui         $v1, 0x8007
    ctx->pc = 0x2c57ecu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)32775 << 16));
label_2c57f0:
    // 0x2c57f0: 0x8c62472c  lw          $v0, 0x472C($v1)
    ctx->pc = 0x2c57f0u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 18220)));
label_2c57f4:
    // 0x2c57f4: 0xc01d0f2  jal         func_0743C8
label_2c57f8:
    if (ctx->pc == 0x2C57F8u) {
        ctx->pc = 0x2C57F8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C57F4u;
        // 0x2c57f8: 0xac400000  sw          $zero, 0x0($v0) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 2), 0), GPR_U32(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C57FCu;
        goto label_2c57fc;
    }
    ctx->pc = 0x2C57F4u;
    SET_GPR_U32(ctx, 31, 0x2C57FCu);
    ctx->pc = 0x2C57F8u;
    ctx->in_delay_slot = true;
    ctx->branch_pc = 0x2C57F4u;
    // 0x2c57f8: 0xac400000  sw          $zero, 0x0($v0) (Delay Slot)
    WRITE32(ADD32(GPR_U32(ctx, 2), 0), GPR_U32(ctx, 0));
    ctx->in_delay_slot = false;
    ctx->pc = 0x743C8u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x743C8u, 0x2C57F4u, 0x2C57FCu, PS2Runtime::GuestBranchKind::DirectCall, "JAL")) {
        return;
    }
    ctx->pc = 0x2C57FCu;
label_2c57fc:
    // 0x2c57fc: 0x3c028007  lui         $v0, 0x8007
    ctx->pc = 0x2c57fcu;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)32775 << 16));
label_2c5800:
    // 0x2c5800: 0x1a80000d  blez        $s4, . + 4 + (0xD << 2)
label_2c5804:
    if (ctx->pc == 0x2C5804u) {
        ctx->pc = 0x2C5804u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5800u;
        // 0x2c5804: 0x8c444778  lw          $a0, 0x4778($v0) (Delay Slot)
        SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 18296)));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5808u;
        goto label_2c5808;
    }
    ctx->pc = 0x2C5800u;
    {
        const bool branch_taken_0x2c5800 = (GPR_S64(ctx, 20) <= 0);
        ctx->pc = 0x2C5804u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5800u;
        // 0x2c5804: 0x8c444778  lw          $a0, 0x4778($v0) (Delay Slot)
        SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 18296)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c5800) {
            ctx->pc = 0x2C5838u;
            goto label_2c5838;
        }
    }
    ctx->pc = 0x2C5808u;
label_2c5808:
    // 0x2c5808: 0x3c118007  lui         $s1, 0x8007
    ctx->pc = 0x2c5808u;
    SET_GPR_S32(ctx, 17, (int32_t)((uint32_t)32775 << 16));
label_2c580c:
    // 0x2c580c: 0x8fa50004  lw          $a1, 0x4($sp)
    ctx->pc = 0x2c580cu;
    SET_GPR_S32(ctx, 5, (int32_t)READ32(ADD32(GPR_U32(ctx, 29), 4)));
label_2c5810:
    // 0x2c5810: 0x101880  sll         $v1, $s0, 2
    ctx->pc = 0x2c5810u;
    SET_GPR_S32(ctx, 3, (int32_t)SLL32(GPR_U32(ctx, 16), 2));
label_2c5814:
    // 0x2c5814: 0x8e224770  lw          $v0, 0x4770($s1)
    ctx->pc = 0x2c5814u;
    SET_GPR_S32(ctx, 2, (int32_t)READ32(ADD32(GPR_U32(ctx, 17), 18288)));
label_2c5818:
    // 0x2c5818: 0x26100001  addiu       $s0, $s0, 0x1
    ctx->pc = 0x2c5818u;
    SET_GPR_S32(ctx, 16, (int32_t)ADD32(GPR_U32(ctx, 16), 1));
label_2c581c:
    // 0x2c581c: 0x651821  addu        $v1, $v1, $a1
    ctx->pc = 0x2c581cu;
    SET_GPR_S32(ctx, 3, (int32_t)ADD32(GPR_U32(ctx, 3), GPR_U32(ctx, 5)));
label_2c5820:
    // 0x2c5820: 0x40f809  jalr        $v0
label_2c5824:
    if (ctx->pc == 0x2C5824u) {
        ctx->pc = 0x2C5824u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5820u;
        // 0x2c5824: 0x8c650000  lw          $a1, 0x0($v1) (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 0)));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5828u;
        goto label_2c5828;
    }
    ctx->pc = 0x2C5820u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 2);
        SET_GPR_U32(ctx, 31, 0x2C5828u);
        ctx->pc = 0x2C5824u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5820u;
        // 0x2c5824: 0x8c650000  lw          $a1, 0x0($v1) (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 0)));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C5820u, 0x2C5828u, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C5828u;
label_2c5828:
    // 0x2c5828: 0x40202d  daddu       $a0, $v0, $zero
    ctx->pc = 0x2c5828u;
    SET_GPR_U64(ctx, 4, (uint64_t)GPR_U64(ctx, 2) + (uint64_t)GPR_U64(ctx, 0));
label_2c582c:
    // 0x2c582c: 0x214102a  slt         $v0, $s0, $s4
    ctx->pc = 0x2c582cu;
    SET_GPR_U64(ctx, 2, ((int64_t)GPR_S64(ctx, 16) < (int64_t)GPR_S64(ctx, 20)) ? 1 : 0);
label_2c5830:
    // 0x2c5830: 0x1440fff7  bnez        $v0, . + 4 + (-0x9 << 2)
label_2c5834:
    if (ctx->pc == 0x2C5834u) {
        ctx->pc = 0x2C5834u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5830u;
        // 0x2c5834: 0x8fa50004  lw          $a1, 0x4($sp) (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)READ32(ADD32(GPR_U32(ctx, 29), 4)));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5838u;
        goto label_2c5838;
    }
    ctx->pc = 0x2C5830u;
    {
        const bool branch_taken_0x2c5830 = (GPR_U64(ctx, 2) != GPR_U64(ctx, 0));
        ctx->pc = 0x2C5834u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5830u;
        // 0x2c5834: 0x8fa50004  lw          $a1, 0x4($sp) (Delay Slot)
        SET_GPR_S32(ctx, 5, (int32_t)READ32(ADD32(GPR_U32(ctx, 29), 4)));
        ctx->in_delay_slot = false;
        if (branch_taken_0x2c5830) {
            ctx->pc = 0x2C5810u;
            if (runtime->eeCheckpointDue()) {
                return;
            }
            goto label_2c5810;
        }
    }
    ctx->pc = 0x2C5838u;
label_2c5838:
    // 0x2c5838: 0x2402004c  addiu       $v0, $zero, 0x4C
    ctx->pc = 0x2c5838u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 0), 76));
label_2c583c:
    // 0x2c583c: 0x3c038007  lui         $v1, 0x8007
    ctx->pc = 0x2c583cu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)32775 << 16));
label_2c5840:
    // 0x2c5840: 0x2621018  mult        $v0, $s3, $v0
    ctx->pc = 0x2c5840u;
    { int64_t result = (int64_t)GPR_S32(ctx, 19) * (int64_t)GPR_S32(ctx, 2); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); SET_GPR_S32(ctx, 2, (int32_t)result); }
label_2c5844:
    // 0x2c5844: 0x8ec54748  lw          $a1, 0x4748($s6)
    ctx->pc = 0x2c5844u;
    SET_GPR_S32(ctx, 5, (int32_t)READ32(ADD32(GPR_U32(ctx, 22), 18248)));
label_2c5848:
    // 0x2c5848: 0x8c644778  lw          $a0, 0x4778($v1)
    ctx->pc = 0x2c5848u;
    SET_GPR_S32(ctx, 4, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 18296)));
label_2c584c:
    // 0x2c584c: 0x3c038007  lui         $v1, 0x8007
    ctx->pc = 0x2c584cu;
    SET_GPR_S32(ctx, 3, (int32_t)((uint32_t)32775 << 16));
label_2c5850:
    // 0x2c5850: 0x8c66476c  lw          $a2, 0x476C($v1)
    ctx->pc = 0x2c5850u;
    SET_GPR_S32(ctx, 6, (int32_t)READ32(ADD32(GPR_U32(ctx, 3), 18284)));
label_2c5854:
    // 0x2c5854: 0x451021  addu        $v0, $v0, $a1
    ctx->pc = 0x2c5854u;
    SET_GPR_S32(ctx, 2, (int32_t)ADD32(GPR_U32(ctx, 2), GPR_U32(ctx, 5)));
label_2c5858:
    // 0x2c5858: 0xac440038  sw          $a0, 0x38($v0)
    ctx->pc = 0x2c5858u;
    WRITE32(ADD32(GPR_U32(ctx, 2), 56), GPR_U32(ctx, 4));
label_2c585c:
    // 0x2c585c: 0x8fa50000  lw          $a1, 0x0($sp)
    ctx->pc = 0x2c585cu;
    SET_GPR_S32(ctx, 5, (int32_t)READ32(ADD32(GPR_U32(ctx, 29), 0)));
label_2c5860:
    // 0x2c5860: 0xac540034  sw          $s4, 0x34($v0)
    ctx->pc = 0x2c5860u;
    WRITE32(ADD32(GPR_U32(ctx, 2), 52), GPR_U32(ctx, 20));
label_2c5864:
    // 0x2c5864: 0xac55000c  sw          $s5, 0xC($v0)
    ctx->pc = 0x2c5864u;
    WRITE32(ADD32(GPR_U32(ctx, 2), 12), GPR_U32(ctx, 21));
label_2c5868:
    // 0x2c5868: 0xac550030  sw          $s5, 0x30($v0)
    ctx->pc = 0x2c5868u;
    WRITE32(ADD32(GPR_U32(ctx, 2), 48), GPR_U32(ctx, 21));
label_2c586c:
    // 0x2c586c: 0xac450014  sw          $a1, 0x14($v0)
    ctx->pc = 0x2c586cu;
    WRITE32(ADD32(GPR_U32(ctx, 2), 20), GPR_U32(ctx, 5));
label_2c5870:
    // 0x2c5870: 0xa440001a  sh          $zero, 0x1A($v0)
    ctx->pc = 0x2c5870u;
    WRITE16(ADD32(GPR_U32(ctx, 2), 26), (uint16_t)GPR_U32(ctx, 0));
label_2c5874:
    // 0x2c5874: 0xa4400018  sh          $zero, 0x18($v0)
    ctx->pc = 0x2c5874u;
    WRITE16(ADD32(GPR_U32(ctx, 2), 24), (uint16_t)GPR_U32(ctx, 0));
label_2c5878:
    // 0x2c5878: 0xac400024  sw          $zero, 0x24($v0)
    ctx->pc = 0x2c5878u;
    WRITE32(ADD32(GPR_U32(ctx, 2), 36), GPR_U32(ctx, 0));
label_2c587c:
    // 0x2c587c: 0xac40001c  sw          $zero, 0x1C($v0)
    ctx->pc = 0x2c587cu;
    WRITE32(ADD32(GPR_U32(ctx, 2), 28), GPR_U32(ctx, 0));
label_2c5880:
    // 0x2c5880: 0xc0f809  jalr        $a2
label_2c5884:
    if (ctx->pc == 0x2C5884u) {
        ctx->pc = 0x2C5884u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5880u;
        // 0x2c5884: 0xac400020  sw          $zero, 0x20($v0) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 2), 32), GPR_U32(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C5888u;
        goto label_2c5888;
    }
    ctx->pc = 0x2C5880u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 6);
        SET_GPR_U32(ctx, 31, 0x2C5888u);
        ctx->pc = 0x2C5884u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C5880u;
        // 0x2c5884: 0xac400020  sw          $zero, 0x20($v0) (Delay Slot)
        WRITE32(ADD32(GPR_U32(ctx, 2), 32), GPR_U32(ctx, 0));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C5880u, 0x2C5888u, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C5888u;
label_2c5888:
    // 0x2c5888: 0x3c028007  lui         $v0, 0x8007
    ctx->pc = 0x2c5888u;
    SET_GPR_S32(ctx, 2, (int32_t)((uint32_t)32775 << 16));
label_2c588c:
    // 0x2c588c: 0x8c434768  lw          $v1, 0x4768($v0)
    ctx->pc = 0x2c588cu;
    SET_GPR_S32(ctx, 3, (int32_t)READ32(ADD32(GPR_U32(ctx, 2), 18280)));
label_2c5890:
    // 0x2c5890: 0x60f809  jalr        $v1
label_2c5894:
    if (ctx->pc == 0x2C5894u) {
        ctx->pc = 0x2C5898u;
        goto label_2c5898;
    }
    ctx->pc = 0x2C5890u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 3);
        SET_GPR_U32(ctx, 31, 0x2C5898u);
        ctx->pc = jumpTarget;
        if (!runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C5890u, 0x2C5898u, PS2Runtime::GuestBranchKind::IndirectCall, "JALR")) {
            return;
        }
    }
    ctx->pc = 0x2C5898u;
label_2c5898:
    // 0x2c5898: 0x2a0102d  daddu       $v0, $s5, $zero
    ctx->pc = 0x2c5898u;
    SET_GPR_U64(ctx, 2, (uint64_t)GPR_U64(ctx, 21) + (uint64_t)GPR_U64(ctx, 0));
label_2c589c:
    // 0x2c589c: 0xdfbf00a0  ld          $ra, 0xA0($sp)
    ctx->pc = 0x2c589cu;
    SET_GPR_U64(ctx, 31, READ64(ADD32(GPR_U32(ctx, 29), 160)));
label_2c58a0:
    // 0x2c58a0: 0xdfbe0090  ld          $fp, 0x90($sp)
    ctx->pc = 0x2c58a0u;
    SET_GPR_U64(ctx, 30, READ64(ADD32(GPR_U32(ctx, 29), 144)));
label_2c58a4:
    // 0x2c58a4: 0xdfb70080  ld          $s7, 0x80($sp)
    ctx->pc = 0x2c58a4u;
    SET_GPR_U64(ctx, 23, READ64(ADD32(GPR_U32(ctx, 29), 128)));
label_2c58a8:
    // 0x2c58a8: 0xdfb60070  ld          $s6, 0x70($sp)
    ctx->pc = 0x2c58a8u;
    SET_GPR_U64(ctx, 22, READ64(ADD32(GPR_U32(ctx, 29), 112)));
label_2c58ac:
    // 0x2c58ac: 0xdfb50060  ld          $s5, 0x60($sp)
    ctx->pc = 0x2c58acu;
    SET_GPR_U64(ctx, 21, READ64(ADD32(GPR_U32(ctx, 29), 96)));
label_2c58b0:
    // 0x2c58b0: 0xdfb40050  ld          $s4, 0x50($sp)
    ctx->pc = 0x2c58b0u;
    SET_GPR_U64(ctx, 20, READ64(ADD32(GPR_U32(ctx, 29), 80)));
label_2c58b4:
    // 0x2c58b4: 0xdfb30040  ld          $s3, 0x40($sp)
    ctx->pc = 0x2c58b4u;
    SET_GPR_U64(ctx, 19, READ64(ADD32(GPR_U32(ctx, 29), 64)));
label_2c58b8:
    // 0x2c58b8: 0xdfb20030  ld          $s2, 0x30($sp)
    ctx->pc = 0x2c58b8u;
    SET_GPR_U64(ctx, 18, READ64(ADD32(GPR_U32(ctx, 29), 48)));
label_2c58bc:
    // 0x2c58bc: 0xdfb10020  ld          $s1, 0x20($sp)
    ctx->pc = 0x2c58bcu;
    SET_GPR_U64(ctx, 17, READ64(ADD32(GPR_U32(ctx, 29), 32)));
label_2c58c0:
    // 0x2c58c0: 0xdfb00010  ld          $s0, 0x10($sp)
    ctx->pc = 0x2c58c0u;
    SET_GPR_U64(ctx, 16, READ64(ADD32(GPR_U32(ctx, 29), 16)));
label_2c58c4:
    // 0x2c58c4: 0x3e00008  jr          $ra
label_2c58c8:
    if (ctx->pc == 0x2C58C8u) {
        ctx->pc = 0x2C58C8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C58C4u;
        // 0x2c58c8: 0x27bd00b0  addiu       $sp, $sp, 0xB0 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 176));
        ctx->in_delay_slot = false;
        ctx->pc = 0x2C58CCu;
        goto label_2c58cc;
    }
    ctx->pc = 0x2C58C4u;
    {
        const uint32_t jumpTarget = GPR_U32(ctx, 31);
        ctx->pc = 0x2C58C8u;
        ctx->in_delay_slot = true;
        ctx->branch_pc = 0x2C58C4u;
        // 0x2c58c8: 0x27bd00b0  addiu       $sp, $sp, 0xB0 (Delay Slot)
        SET_GPR_S32(ctx, 29, (int32_t)ADD32(GPR_U32(ctx, 29), 176));
        ctx->in_delay_slot = false;
        ctx->pc = jumpTarget;
        #if defined(PS2X_STRICT_RETURN_DIAGNOSTICS) && PS2X_STRICT_RETURN_DIAGNOSTICS
        (void)runtime->dispatchGuestBranch(rdram, ctx, jumpTarget, 0x2C58C4u, 0u, PS2Runtime::GuestBranchKind::Return, "JR $ra");
        return;
        #else
        ctx->pc = jumpTarget;
        return;
        #endif
    }
    ctx->pc = 0x2C58CCu;
label_2c58cc:
    // 0x2c58cc: 0x0  nop
    ctx->pc = 0x2c58ccu;
    // NOP
label_2c58d0:
    // 0x2c58d0: 0x0  nop
    ctx->pc = 0x2c58d0u;
    // NOP
label_2c58d4:
    // 0x2c58d4: 0x0  nop
    ctx->pc = 0x2c58d4u;
    // NOP
label_2c58d8:
    // 0x2c58d8: 0x0  nop
    ctx->pc = 0x2c58d8u;
    // NOP
label_2c58dc:
    // 0x2c58dc: 0x0  nop
    ctx->pc = 0x2c58dcu;
    // NOP
label_2c58e0:
    // 0x2c58e0: 0x0  nop
    ctx->pc = 0x2c58e0u;
    // NOP
label_2c58e4:
    // 0x2c58e4: 0x0  nop
    ctx->pc = 0x2c58e4u;
    // NOP
label_2c58e8:
    // 0x2c58e8: 0x0  nop
    ctx->pc = 0x2c58e8u;
    // NOP
label_2c58ec:
    // 0x2c58ec: 0x0  nop
    ctx->pc = 0x2c58ecu;
    // NOP
label_2c58f0:
    // 0x2c58f0: 0x0  nop
    ctx->pc = 0x2c58f0u;
    // NOP
label_2c58f4:
    // 0x2c58f4: 0x0  nop
    ctx->pc = 0x2c58f4u;
    // NOP
label_2c58f8:
    // 0x2c58f8: 0x0  nop
    ctx->pc = 0x2c58f8u;
    // NOP
label_2c58fc:
    // 0x2c58fc: 0x0  nop
    ctx->pc = 0x2c58fcu;
    // NOP
label_2c5900:
    // 0x2c5900: 0x0  nop
    ctx->pc = 0x2c5900u;
    // NOP
label_2c5904:
    // 0x2c5904: 0x0  nop
    ctx->pc = 0x2c5904u;
    // NOP
label_2c5908:
    // 0x2c5908: 0x0  nop
    ctx->pc = 0x2c5908u;
    // NOP
label_2c590c:
    // 0x2c590c: 0x0  nop
    ctx->pc = 0x2c590cu;
    // NOP
label_2c5910:
    // 0x2c5910: 0x0  nop
    ctx->pc = 0x2c5910u;
    // NOP
label_2c5914:
    // 0x2c5914: 0x0  nop
    ctx->pc = 0x2c5914u;
    // NOP
label_2c5918:
    // 0x2c5918: 0x0  nop
    ctx->pc = 0x2c5918u;
    // NOP
label_2c591c:
    // 0x2c591c: 0x0  nop
    ctx->pc = 0x2c591cu;
    // NOP
label_2c5920:
    // 0x2c5920: 0x0  nop
    ctx->pc = 0x2c5920u;
    // NOP
label_2c5924:
    // 0x2c5924: 0x0  nop
    ctx->pc = 0x2c5924u;
    // NOP
label_2c5928:
    // 0x2c5928: 0x0  nop
    ctx->pc = 0x2c5928u;
    // NOP
label_2c592c:
    // 0x2c592c: 0x0  nop
    ctx->pc = 0x2c592cu;
    // NOP
label_2c5930:
    // 0x2c5930: 0x0  nop
    ctx->pc = 0x2c5930u;
    // NOP
label_2c5934:
    // 0x2c5934: 0x0  nop
    ctx->pc = 0x2c5934u;
    // NOP
label_2c5938:
    // 0x2c5938: 0x0  nop
    ctx->pc = 0x2c5938u;
    // NOP
label_2c593c:
    // 0x2c593c: 0x0  nop
    ctx->pc = 0x2c593cu;
    // NOP
label_2c5940:
    // 0x2c5940: 0x0  nop
    ctx->pc = 0x2c5940u;
    // NOP
label_2c5944:
    // 0x2c5944: 0x0  nop
    ctx->pc = 0x2c5944u;
    // NOP
label_2c5948:
    // 0x2c5948: 0x0  nop
    ctx->pc = 0x2c5948u;
    // NOP
label_2c594c:
    // 0x2c594c: 0x0  nop
    ctx->pc = 0x2c594cu;
    // NOP
label_2c5950:
    // 0x2c5950: 0x40  sll         $zero, $zero, 1
    ctx->pc = 0x2c5950u;
    
label_2c5954:
    // 0x2c5954: 0x0  nop
    ctx->pc = 0x2c5954u;
    // NOP
label_2c5958:
    // 0x2c5958: 0x0  nop
    ctx->pc = 0x2c5958u;
    // NOP
label_2c595c:
    // 0x2c595c: 0x0  nop
    ctx->pc = 0x2c595cu;
    // NOP
label_2c5960:
    // 0x2c5960: 0x0  nop
    ctx->pc = 0x2c5960u;
    // NOP
label_2c5964:
    // 0x2c5964: 0x0  nop
    ctx->pc = 0x2c5964u;
    // NOP
label_2c5968:
    // 0x2c5968: 0x0  nop
    ctx->pc = 0x2c5968u;
    // NOP
label_2c596c:
    // 0x2c596c: 0x0  nop
    ctx->pc = 0x2c596cu;
    // NOP
label_2c5970:
    // 0x2c5970: 0x0  nop
    ctx->pc = 0x2c5970u;
    // NOP
label_2c5974:
    // 0x2c5974: 0x0  nop
    ctx->pc = 0x2c5974u;
    // NOP
label_2c5978:
    // 0x2c5978: 0x800125ec  lb          $at, 0x25EC($zero)
    ctx->pc = 0x2c5978u;
    SET_GPR_S32(ctx, 1, (int8_t)FAST_READ8(0x25ECu));
label_2c597c:
    // 0x2c597c: 0x800125f4  lb          $at, 0x25F4($zero)
    ctx->pc = 0x2c597cu;
    SET_GPR_S32(ctx, 1, (int8_t)FAST_READ8(0x25F4u));
label_2c5980:
    // 0x2c5980: 0x80004970  lb          $zero, 0x4970($zero)
    ctx->pc = 0x2c5980u;
    SET_GPR_S32(ctx, 0, (int8_t)FAST_READ8(0x4970u));
label_2c5984:
    // 0x2c5984: 0x80004288  lb          $zero, 0x4288($zero)
    ctx->pc = 0x2c5984u;
    SET_GPR_S32(ctx, 0, (int8_t)FAST_READ8(0x4288u));
label_2c5988:
    // 0x2c5988: 0x800021b0  lb          $zero, 0x21B0($zero)
    ctx->pc = 0x2c5988u;
    SET_GPR_S32(ctx, 0, (int8_t)FAST_READ8(0x21B0u));
label_2c598c:
    // 0x2c598c: 0x80004e68  lb          $zero, 0x4E68($zero)
    ctx->pc = 0x2c598cu;
    SET_GPR_S32(ctx, 0, (int8_t)FAST_READ8(0x4E68u));
label_2c5990:
    // 0x2c5990: 0x80003f00  lb          $zero, 0x3F00($zero)
    ctx->pc = 0x2c5990u;
    SET_GPR_S32(ctx, 0, (int8_t)FAST_READ8(0x3F00u));
label_2c5994:
    // 0x2c5994: 0x80003e00  lb          $zero, 0x3E00($zero)
    ctx->pc = 0x2c5994u;
    SET_GPR_S32(ctx, 0, (int8_t)FAST_READ8(0x3E00u));
label_2c5998:
    // 0x2c5998: 0x80017400  lb          $at, 0x7400($zero)
    ctx->pc = 0x2c5998u;
    SET_GPR_S32(ctx, 1, (int8_t)FAST_READ8(0x7400u));
label_2c599c:
    // 0x2c599c: 0x8000b8d0  lb          $zero, -0x4730($zero)
    ctx->pc = 0x2c599cu;
    SET_GPR_S32(ctx, 0, (int8_t)runtime->Load8(rdram, ctx, 0xFFFFB8D0u));
label_2c59a0:
    // 0x2c59a0: 0x8000b900  lb          $zero, -0x4700($zero)
    ctx->pc = 0x2c59a0u;
    SET_GPR_S32(ctx, 0, (int8_t)runtime->Load8(rdram, ctx, 0xFFFFB900u));
label_2c59a4:
    // 0x2c59a4: 0x8000b7a8  lb          $zero, -0x4858($zero)
    ctx->pc = 0x2c59a4u;
    SET_GPR_S32(ctx, 0, (int8_t)runtime->Load8(rdram, ctx, 0xFFFFB7A8u));
label_2c59a8:
    // 0x2c59a8: 0x8000b840  lb          $zero, -0x47C0($zero)
    ctx->pc = 0x2c59a8u;
    SET_GPR_S32(ctx, 0, (int8_t)runtime->Load8(rdram, ctx, 0xFFFFB840u));
label_2c59ac:
    // 0x2c59ac: 0x8000ad68  lb          $zero, -0x5298($zero)
    ctx->pc = 0x2c59acu;
    SET_GPR_S32(ctx, 0, (int8_t)runtime->Load8(rdram, ctx, 0xFFFFAD68u));
label_2c59b0:
    // 0x2c59b0: 0x8000aa60  lb          $zero, -0x55A0($zero)
    ctx->pc = 0x2c59b0u;
    SET_GPR_S32(ctx, 0, (int8_t)runtime->Load8(rdram, ctx, 0xFFFFAA60u));
label_2c59b4:
    // 0x2c59b4: 0x8000a060  lb          $zero, -0x5FA0($zero)
    ctx->pc = 0x2c59b4u;
    SET_GPR_S32(ctx, 0, (int8_t)runtime->Load8(rdram, ctx, 0xFFFFA060u));
label_2c59b8:
    // 0x2c59b8: 0x80002a80  lb          $zero, 0x2A80($zero)
    ctx->pc = 0x2c59b8u;
    SET_GPR_S32(ctx, 0, (int8_t)FAST_READ8(0x2A80u));
label_2c59bc:
    // 0x2c59bc: 0x80002ac0  lb          $zero, 0x2AC0($zero)
    ctx->pc = 0x2c59bcu;
    SET_GPR_S32(ctx, 0, (int8_t)FAST_READ8(0x2AC0u));
label_2c59c0:
    // 0x2c59c0: 0x80005560  lb          $zero, 0x5560($zero)
    ctx->pc = 0x2c59c0u;
    SET_GPR_S32(ctx, 0, (int8_t)FAST_READ8(0x5560u));
label_2c59c4:
    // 0x2c59c4: 0x80012600  lb          $at, 0x2600($zero)
    ctx->pc = 0x2c59c4u;
    SET_GPR_S32(ctx, 1, (int8_t)FAST_READ8(0x2600u));
label_2c59c8:
    // 0x2c59c8: 0x80012608  lb          $at, 0x2608($zero)
    ctx->pc = 0x2c59c8u;
    SET_GPR_S32(ctx, 1, (int8_t)FAST_READ8(0x2608u));
label_2c59cc:
    // 0x2c59cc: 0x0  nop
    ctx->pc = 0x2c59ccu;
    // NOP
label_2c59d0:
    // 0x2c59d0: 0x4a  .word       0x0000004A                   # movz        $zero, $zero, $zero # 00000040 <InstrIdType: CPU_SPECIAL>
    ctx->pc = 0x2c59d0u;
    if (GPR_U64(ctx, 0) == 0) SET_GPR_VEC(ctx, 0, GPR_VEC(ctx, 0));
label_2c59d4:
    // 0x2c59d4: 0x80074138  lb          $a3, 0x4138($zero)
    ctx->pc = 0x2c59d4u;
    SET_GPR_S32(ctx, 7, (int8_t)FAST_READ8(0x4138u));
label_2c59d8:
    // 0x2c59d8: 0x4b  .word       0x0000004B                   # movn        $zero, $zero, $zero # 00000040 <InstrIdType: CPU_SPECIAL>
    ctx->pc = 0x2c59d8u;
    if (GPR_U64(ctx, 0) != 0) SET_GPR_VEC(ctx, 0, GPR_VEC(ctx, 0));
label_2c59dc:
    // 0x2c59dc: 0x80074088  lb          $a3, 0x4088($zero)
    ctx->pc = 0x2c59dcu;
    SET_GPR_S32(ctx, 7, (int8_t)FAST_READ8(0x4088u));
label_2c59e0:
    // 0x2c59e0: 0x6e  .word       0x0000006E                   # dsub        $zero, $zero, $zero # 00000040 <InstrIdType: CPU_SPECIAL>
    ctx->pc = 0x2c59e0u;
    { int64_t a = (int64_t)GPR_S64(ctx, 0); int64_t b = (int64_t)GPR_S64(ctx, 0); int64_t r = a - b; if (((a ^ b) < 0) && ((a ^ r) < 0)) runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW); else SET_GPR_S64(ctx, 0, r); }
label_2c59e4:
    // 0x2c59e4: 0x80074350  lb          $a3, 0x4350($zero)
    ctx->pc = 0x2c59e4u;
    SET_GPR_S32(ctx, 7, (int8_t)FAST_READ8(0x4350u));
label_2c59e8:
    // 0x2c59e8: 0x6f  .word       0x0000006F                   # dsubu       $zero, $zero, $zero # 00000040 <InstrIdType: CPU_SPECIAL>
    ctx->pc = 0x2c59e8u;
    SET_GPR_U64(ctx, 0, GPR_U64(ctx, 0) - GPR_U64(ctx, 0));
label_2c59ec:
    // 0x2c59ec: 0x800742a8  lb          $a3, 0x42A8($zero)
    ctx->pc = 0x2c59ecu;
    SET_GPR_S32(ctx, 7, (int8_t)FAST_READ8(0x42A8u));
label_2c59f0:
    // 0x2c59f0: 0xffffc402  sd          $ra, -0x3BFE($ra)
    ctx->pc = 0x2c59f0u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294951938), GPR_U64(ctx, 31));
label_2c59f4:
    // 0x2c59f4: 0x80074498  lb          $a3, 0x4498($zero)
    ctx->pc = 0x2c59f4u;
    SET_GPR_S32(ctx, 7, (int8_t)FAST_READ8(0x4498u));
label_2c59f8:
    // 0x2c59f8: 0x5a  .word       0x0000005A                   # div         $zero, $zero, $zero # 00000040 <InstrIdType: CPU_SPECIAL>
    ctx->pc = 0x2c59f8u;
    { int32_t divisor = GPR_S32(ctx, 0);    int32_t dividend = GPR_S32(ctx, 0);    if (divisor != 0) {        if (divisor == -1 && dividend == INT32_MIN) {            ctx->lo = (uint64_t)(int64_t)INT32_MIN; ctx->hi = 0;        } else {            ctx->lo = (uint64_t)(int64_t)(dividend / divisor);            ctx->hi = (uint64_t)(int64_t)(dividend % divisor);        }    } else {        ctx->lo = (dividend < 0) ? 1ull : 0xFFFFFFFFFFFFFFFFull; ctx->hi = (uint64_t)(int64_t)dividend;    } }
label_2c59fc:
    // 0x2c59fc: 0x10ccd0  .word       0x0010CCD0                   # mfhi        $t9 # 001004C0 <InstrIdType: CPU_SPECIAL>
    ctx->pc = 0x2c59fcu;
    SET_GPR_U64(ctx, 25, ctx->hi);
label_2c5a00:
    // 0x2c5a00: 0x5b  .word       0x0000005B                   # divu        $zero, $zero, $zero # 00000040 <InstrIdType: CPU_SPECIAL>
    ctx->pc = 0x2c5a00u;
    { uint32_t divisor = GPR_U32(ctx, 0); if (divisor != 0) { ctx->lo = (uint64_t)(int64_t)(int32_t)(GPR_U32(ctx, 0) / divisor); ctx->hi = (uint64_t)(int64_t)(int32_t)(GPR_U32(ctx, 0) % divisor); } else { ctx->lo = 0xFFFFFFFFFFFFFFFFull; ctx->hi = (uint64_t)(int64_t)(int32_t)GPR_U32(ctx,0); } }
label_2c5a04:
    // 0x2c5a04: 0x80074000  lb          $a3, 0x4000($zero)
    ctx->pc = 0x2c5a04u;
    SET_GPR_S32(ctx, 7, (int8_t)FAST_READ8(0x4000u));
label_2c5a08:
    // 0x2c5a08: 0xffffc402  sd          $ra, -0x3BFE($ra)
    ctx->pc = 0x2c5a08u;
    WRITE64(ADD32(GPR_U32(ctx, 31), 4294951938), GPR_U64(ctx, 31));
label_2c5a0c:
    // 0x2c5a0c: 0x0  nop
    ctx->pc = 0x2c5a0cu;
    // NOP
    ctx->pc = 0x2c5a10u;
}


// Function: sub_002C5A10
// Address: 0x2c5a10 - 0x2c5a18
void sub_002C5A10_0x2c5a10(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C5A10_0x2c5a10");
#endif

    ctx->pc = 0x2c5a10u;

    // 0x2c5a10: 0x5a  .word       0x0000005A                   # div         $zero, $zero, $zero # 00000040 <InstrIdType: CPU_SPECIAL>
    ctx->pc = 0x2c5a10u;
    { int32_t divisor = GPR_S32(ctx, 0);    int32_t dividend = GPR_S32(ctx, 0);    if (divisor != 0) {        if (divisor == -1 && dividend == INT32_MIN) {            ctx->lo = (uint64_t)(int64_t)INT32_MIN; ctx->hi = 0;        } else {            ctx->lo = (uint64_t)(int64_t)(dividend / divisor);            ctx->hi = (uint64_t)(int64_t)(dividend % divisor);        }    } else {        ctx->lo = (dividend < 0) ? 1ull : 0xFFFFFFFFFFFFFFFFull; ctx->hi = (uint64_t)(int64_t)dividend;    } }
    // 0x2c5a14: 0x10ce40  sll         $t9, $s0, 25
    ctx->pc = 0x2c5a14u;
    SET_GPR_S32(ctx, 25, (int32_t)SLL32(GPR_U32(ctx, 16), 25));
    ctx->pc = 0x2c5a18u;
}


void sub_002C5A18_0x2c5a18(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef _DEBUG
    PS_LOG_ENTRY("sub_002C5A18_0x2c5a18");
#endif
    ctx->pc = getRegU32(ctx, 31);
    ps2_stubs::TODO_NAMED("sub_002C5A18", rdram, ctx, runtime); 
}

// Function: sub_002C6280
// Address: 0x2c6280 - 0x2c6300
void sub_002C6280_0x2c6280(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C6280_0x2c6280");
#endif

    ctx->pc = 0x2c6280u;

    // 0x2c6280: 0x0  nop
    ctx->pc = 0x2c6280u;
    // NOP
    // 0x2c6284: 0x0  nop
    ctx->pc = 0x2c6284u;
    // NOP
    // 0x2c6288: 0x0  nop
    ctx->pc = 0x2c6288u;
    // NOP
    // 0x2c628c: 0x0  nop
    ctx->pc = 0x2c628cu;
    // NOP
    // 0x2c6290: 0x0  nop
    ctx->pc = 0x2c6290u;
    // NOP
    // 0x2c6294: 0x0  nop
    ctx->pc = 0x2c6294u;
    // NOP
    // 0x2c6298: 0x0  nop
    ctx->pc = 0x2c6298u;
    // NOP
    // 0x2c629c: 0x0  nop
    ctx->pc = 0x2c629cu;
    // NOP
    // 0x2c62a0: 0x0  nop
    ctx->pc = 0x2c62a0u;
    // NOP
    // 0x2c62a4: 0x0  nop
    ctx->pc = 0x2c62a4u;
    // NOP
    // 0x2c62a8: 0x0  nop
    ctx->pc = 0x2c62a8u;
    // NOP
    // 0x2c62ac: 0x0  nop
    ctx->pc = 0x2c62acu;
    // NOP
    // 0x2c62b0: 0x0  nop
    ctx->pc = 0x2c62b0u;
    // NOP
    // 0x2c62b4: 0x0  nop
    ctx->pc = 0x2c62b4u;
    // NOP
    // 0x2c62b8: 0x0  nop
    ctx->pc = 0x2c62b8u;
    // NOP
    // 0x2c62bc: 0x0  nop
    ctx->pc = 0x2c62bcu;
    // NOP
    // 0x2c62c0: 0x0  nop
    ctx->pc = 0x2c62c0u;
    // NOP
    // 0x2c62c4: 0x0  nop
    ctx->pc = 0x2c62c4u;
    // NOP
    // 0x2c62c8: 0x0  nop
    ctx->pc = 0x2c62c8u;
    // NOP
    // 0x2c62cc: 0x0  nop
    ctx->pc = 0x2c62ccu;
    // NOP
    // 0x2c62d0: 0x0  nop
    ctx->pc = 0x2c62d0u;
    // NOP
    // 0x2c62d4: 0x0  nop
    ctx->pc = 0x2c62d4u;
    // NOP
    // 0x2c62d8: 0x0  nop
    ctx->pc = 0x2c62d8u;
    // NOP
    // 0x2c62dc: 0x0  nop
    ctx->pc = 0x2c62dcu;
    // NOP
    // 0x2c62e0: 0x0  nop
    ctx->pc = 0x2c62e0u;
    // NOP
    // 0x2c62e4: 0x0  nop
    ctx->pc = 0x2c62e4u;
    // NOP
    // 0x2c62e8: 0x0  nop
    ctx->pc = 0x2c62e8u;
    // NOP
    // 0x2c62ec: 0x0  nop
    ctx->pc = 0x2c62ecu;
    // NOP
    // 0x2c62f0: 0x0  nop
    ctx->pc = 0x2c62f0u;
    // NOP
    // 0x2c62f4: 0x0  nop
    ctx->pc = 0x2c62f4u;
    // NOP
    // 0x2c62f8: 0x0  nop
    ctx->pc = 0x2c62f8u;
    // NOP
    // 0x2c62fc: 0x0  nop
    ctx->pc = 0x2c62fcu;
    // NOP
    ctx->pc = 0x2c6300u;
}


// Function: sub_002C6300
// Address: 0x2c6300 - 0x2c7300
void sub_002C6300_0x2c6300(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C6300_0x2c6300");
#endif

    ctx->pc = 0x2c6300u;

    // 0x2c6300: 0x0  nop
    ctx->pc = 0x2c6300u;
    // NOP
    // 0x2c6304: 0x0  nop
    ctx->pc = 0x2c6304u;
    // NOP
    // 0x2c6308: 0x0  nop
    ctx->pc = 0x2c6308u;
    // NOP
    // 0x2c630c: 0x0  nop
    ctx->pc = 0x2c630cu;
    // NOP
    // 0x2c6310: 0x0  nop
    ctx->pc = 0x2c6310u;
    // NOP
    // 0x2c6314: 0x0  nop
    ctx->pc = 0x2c6314u;
    // NOP
    // 0x2c6318: 0x0  nop
    ctx->pc = 0x2c6318u;
    // NOP
    // 0x2c631c: 0x0  nop
    ctx->pc = 0x2c631cu;
    // NOP
    // 0x2c6320: 0x0  nop
    ctx->pc = 0x2c6320u;
    // NOP
    // 0x2c6324: 0x0  nop
    ctx->pc = 0x2c6324u;
    // NOP
    // 0x2c6328: 0x0  nop
    ctx->pc = 0x2c6328u;
    // NOP
    // 0x2c632c: 0x0  nop
    ctx->pc = 0x2c632cu;
    // NOP
    // 0x2c6330: 0x0  nop
    ctx->pc = 0x2c6330u;
    // NOP
    // 0x2c6334: 0x0  nop
    ctx->pc = 0x2c6334u;
    // NOP
    // 0x2c6338: 0x0  nop
    ctx->pc = 0x2c6338u;
    // NOP
    // 0x2c633c: 0x0  nop
    ctx->pc = 0x2c633cu;
    // NOP
    // 0x2c6340: 0x0  nop
    ctx->pc = 0x2c6340u;
    // NOP
    // 0x2c6344: 0x0  nop
    ctx->pc = 0x2c6344u;
    // NOP
    // 0x2c6348: 0x0  nop
    ctx->pc = 0x2c6348u;
    // NOP
    // 0x2c634c: 0x0  nop
    ctx->pc = 0x2c634cu;
    // NOP
    // 0x2c6350: 0x0  nop
    ctx->pc = 0x2c6350u;
    // NOP
    // 0x2c6354: 0x0  nop
    ctx->pc = 0x2c6354u;
    // NOP
    // 0x2c6358: 0x0  nop
    ctx->pc = 0x2c6358u;
    // NOP
    // 0x2c635c: 0x0  nop
    ctx->pc = 0x2c635cu;
    // NOP
    // 0x2c6360: 0x0  nop
    ctx->pc = 0x2c6360u;
    // NOP
    // 0x2c6364: 0x0  nop
    ctx->pc = 0x2c6364u;
    // NOP
    // 0x2c6368: 0x0  nop
    ctx->pc = 0x2c6368u;
    // NOP
    // 0x2c636c: 0x0  nop
    ctx->pc = 0x2c636cu;
    // NOP
    // 0x2c6370: 0x0  nop
    ctx->pc = 0x2c6370u;
    // NOP
    // 0x2c6374: 0x0  nop
    ctx->pc = 0x2c6374u;
    // NOP
    // 0x2c6378: 0x0  nop
    ctx->pc = 0x2c6378u;
    // NOP
    // 0x2c637c: 0x0  nop
    ctx->pc = 0x2c637cu;
    // NOP
    // 0x2c6380: 0x0  nop
    ctx->pc = 0x2c6380u;
    // NOP
    // 0x2c6384: 0x0  nop
    ctx->pc = 0x2c6384u;
    // NOP
    // 0x2c6388: 0x0  nop
    ctx->pc = 0x2c6388u;
    // NOP
    // 0x2c638c: 0x0  nop
    ctx->pc = 0x2c638cu;
    // NOP
    // 0x2c6390: 0x0  nop
    ctx->pc = 0x2c6390u;
    // NOP
    // 0x2c6394: 0x0  nop
    ctx->pc = 0x2c6394u;
    // NOP
    // 0x2c6398: 0x0  nop
    ctx->pc = 0x2c6398u;
    // NOP
    // 0x2c639c: 0x0  nop
    ctx->pc = 0x2c639cu;
    // NOP
    // 0x2c63a0: 0x0  nop
    ctx->pc = 0x2c63a0u;
    // NOP
    // 0x2c63a4: 0x0  nop
    ctx->pc = 0x2c63a4u;
    // NOP
    // 0x2c63a8: 0x0  nop
    ctx->pc = 0x2c63a8u;
    // NOP
    // 0x2c63ac: 0x0  nop
    ctx->pc = 0x2c63acu;
    // NOP
    // 0x2c63b0: 0x0  nop
    ctx->pc = 0x2c63b0u;
    // NOP
    // 0x2c63b4: 0x0  nop
    ctx->pc = 0x2c63b4u;
    // NOP
    // 0x2c63b8: 0x0  nop
    ctx->pc = 0x2c63b8u;
    // NOP
    // 0x2c63bc: 0x0  nop
    ctx->pc = 0x2c63bcu;
    // NOP
    // 0x2c63c0: 0x0  nop
    ctx->pc = 0x2c63c0u;
    // NOP
    // 0x2c63c4: 0x0  nop
    ctx->pc = 0x2c63c4u;
    // NOP
    // 0x2c63c8: 0x0  nop
    ctx->pc = 0x2c63c8u;
    // NOP
    // 0x2c63cc: 0x0  nop
    ctx->pc = 0x2c63ccu;
    // NOP
    // 0x2c63d0: 0x0  nop
    ctx->pc = 0x2c63d0u;
    // NOP
    // 0x2c63d4: 0x0  nop
    ctx->pc = 0x2c63d4u;
    // NOP
    // 0x2c63d8: 0x0  nop
    ctx->pc = 0x2c63d8u;
    // NOP
    // 0x2c63dc: 0x0  nop
    ctx->pc = 0x2c63dcu;
    // NOP
    // 0x2c63e0: 0x0  nop
    ctx->pc = 0x2c63e0u;
    // NOP
    // 0x2c63e4: 0x0  nop
    ctx->pc = 0x2c63e4u;
    // NOP
    // 0x2c63e8: 0x0  nop
    ctx->pc = 0x2c63e8u;
    // NOP
    // 0x2c63ec: 0x0  nop
    ctx->pc = 0x2c63ecu;
    // NOP
    // 0x2c63f0: 0x0  nop
    ctx->pc = 0x2c63f0u;
    // NOP
    // 0x2c63f4: 0x0  nop
    ctx->pc = 0x2c63f4u;
    // NOP
    // 0x2c63f8: 0x0  nop
    ctx->pc = 0x2c63f8u;
    // NOP
    // 0x2c63fc: 0x0  nop
    ctx->pc = 0x2c63fcu;
    // NOP
    // 0x2c6400: 0x0  nop
    ctx->pc = 0x2c6400u;
    // NOP
    // 0x2c6404: 0x0  nop
    ctx->pc = 0x2c6404u;
    // NOP
    // 0x2c6408: 0x0  nop
    ctx->pc = 0x2c6408u;
    // NOP
    // 0x2c640c: 0x0  nop
    ctx->pc = 0x2c640cu;
    // NOP
    // 0x2c6410: 0x0  nop
    ctx->pc = 0x2c6410u;
    // NOP
    // 0x2c6414: 0x0  nop
    ctx->pc = 0x2c6414u;
    // NOP
    // 0x2c6418: 0x0  nop
    ctx->pc = 0x2c6418u;
    // NOP
    // 0x2c641c: 0x0  nop
    ctx->pc = 0x2c641cu;
    // NOP
    // 0x2c6420: 0x0  nop
    ctx->pc = 0x2c6420u;
    // NOP
    // 0x2c6424: 0x0  nop
    ctx->pc = 0x2c6424u;
    // NOP
    // 0x2c6428: 0x0  nop
    ctx->pc = 0x2c6428u;
    // NOP
    // 0x2c642c: 0x0  nop
    ctx->pc = 0x2c642cu;
    // NOP
    // 0x2c6430: 0x0  nop
    ctx->pc = 0x2c6430u;
    // NOP
    // 0x2c6434: 0x0  nop
    ctx->pc = 0x2c6434u;
    // NOP
    // 0x2c6438: 0x0  nop
    ctx->pc = 0x2c6438u;
    // NOP
    // 0x2c643c: 0x0  nop
    ctx->pc = 0x2c643cu;
    // NOP
    // 0x2c6440: 0x0  nop
    ctx->pc = 0x2c6440u;
    // NOP
    // 0x2c6444: 0x0  nop
    ctx->pc = 0x2c6444u;
    // NOP
    // 0x2c6448: 0x0  nop
    ctx->pc = 0x2c6448u;
    // NOP
    // 0x2c644c: 0x0  nop
    ctx->pc = 0x2c644cu;
    // NOP
    // 0x2c6450: 0x0  nop
    ctx->pc = 0x2c6450u;
    // NOP
    // 0x2c6454: 0x0  nop
    ctx->pc = 0x2c6454u;
    // NOP
    // 0x2c6458: 0x0  nop
    ctx->pc = 0x2c6458u;
    // NOP
    // 0x2c645c: 0x0  nop
    ctx->pc = 0x2c645cu;
    // NOP
    // 0x2c6460: 0x0  nop
    ctx->pc = 0x2c6460u;
    // NOP
    // 0x2c6464: 0x0  nop
    ctx->pc = 0x2c6464u;
    // NOP
    // 0x2c6468: 0x0  nop
    ctx->pc = 0x2c6468u;
    // NOP
    // 0x2c646c: 0x0  nop
    ctx->pc = 0x2c646cu;
    // NOP
    // 0x2c6470: 0x0  nop
    ctx->pc = 0x2c6470u;
    // NOP
    // 0x2c6474: 0x0  nop
    ctx->pc = 0x2c6474u;
    // NOP
    // 0x2c6478: 0x0  nop
    ctx->pc = 0x2c6478u;
    // NOP
    // 0x2c647c: 0x0  nop
    ctx->pc = 0x2c647cu;
    // NOP
    // 0x2c6480: 0x0  nop
    ctx->pc = 0x2c6480u;
    // NOP
    // 0x2c6484: 0x0  nop
    ctx->pc = 0x2c6484u;
    // NOP
    // 0x2c6488: 0x0  nop
    ctx->pc = 0x2c6488u;
    // NOP
    // 0x2c648c: 0x0  nop
    ctx->pc = 0x2c648cu;
    // NOP
    // 0x2c6490: 0x0  nop
    ctx->pc = 0x2c6490u;
    // NOP
    // 0x2c6494: 0x0  nop
    ctx->pc = 0x2c6494u;
    // NOP
    // 0x2c6498: 0x0  nop
    ctx->pc = 0x2c6498u;
    // NOP
    // 0x2c649c: 0x0  nop
    ctx->pc = 0x2c649cu;
    // NOP
    // 0x2c64a0: 0x0  nop
    ctx->pc = 0x2c64a0u;
    // NOP
    // 0x2c64a4: 0x0  nop
    ctx->pc = 0x2c64a4u;
    // NOP
    // 0x2c64a8: 0x0  nop
    ctx->pc = 0x2c64a8u;
    // NOP
    // 0x2c64ac: 0x0  nop
    ctx->pc = 0x2c64acu;
    // NOP
    // 0x2c64b0: 0x0  nop
    ctx->pc = 0x2c64b0u;
    // NOP
    // 0x2c64b4: 0x0  nop
    ctx->pc = 0x2c64b4u;
    // NOP
    // 0x2c64b8: 0x0  nop
    ctx->pc = 0x2c64b8u;
    // NOP
    // 0x2c64bc: 0x0  nop
    ctx->pc = 0x2c64bcu;
    // NOP
    // 0x2c64c0: 0x0  nop
    ctx->pc = 0x2c64c0u;
    // NOP
    // 0x2c64c4: 0x0  nop
    ctx->pc = 0x2c64c4u;
    // NOP
    // 0x2c64c8: 0x0  nop
    ctx->pc = 0x2c64c8u;
    // NOP
    // 0x2c64cc: 0x0  nop
    ctx->pc = 0x2c64ccu;
    // NOP
    // 0x2c64d0: 0x0  nop
    ctx->pc = 0x2c64d0u;
    // NOP
    // 0x2c64d4: 0x0  nop
    ctx->pc = 0x2c64d4u;
    // NOP
    // 0x2c64d8: 0x0  nop
    ctx->pc = 0x2c64d8u;
    // NOP
    // 0x2c64dc: 0x0  nop
    ctx->pc = 0x2c64dcu;
    // NOP
    // 0x2c64e0: 0x0  nop
    ctx->pc = 0x2c64e0u;
    // NOP
    // 0x2c64e4: 0x0  nop
    ctx->pc = 0x2c64e4u;
    // NOP
    // 0x2c64e8: 0x0  nop
    ctx->pc = 0x2c64e8u;
    // NOP
    // 0x2c64ec: 0x0  nop
    ctx->pc = 0x2c64ecu;
    // NOP
    // 0x2c64f0: 0x0  nop
    ctx->pc = 0x2c64f0u;
    // NOP
    // 0x2c64f4: 0x0  nop
    ctx->pc = 0x2c64f4u;
    // NOP
    // 0x2c64f8: 0x0  nop
    ctx->pc = 0x2c64f8u;
    // NOP
    // 0x2c64fc: 0x0  nop
    ctx->pc = 0x2c64fcu;
    // NOP
    // 0x2c6500: 0x0  nop
    ctx->pc = 0x2c6500u;
    // NOP
    // 0x2c6504: 0x0  nop
    ctx->pc = 0x2c6504u;
    // NOP
    // 0x2c6508: 0x0  nop
    ctx->pc = 0x2c6508u;
    // NOP
    // 0x2c650c: 0x0  nop
    ctx->pc = 0x2c650cu;
    // NOP
    // 0x2c6510: 0x0  nop
    ctx->pc = 0x2c6510u;
    // NOP
    // 0x2c6514: 0x0  nop
    ctx->pc = 0x2c6514u;
    // NOP
    // 0x2c6518: 0x0  nop
    ctx->pc = 0x2c6518u;
    // NOP
    // 0x2c651c: 0x0  nop
    ctx->pc = 0x2c651cu;
    // NOP
    // 0x2c6520: 0x0  nop
    ctx->pc = 0x2c6520u;
    // NOP
    // 0x2c6524: 0x0  nop
    ctx->pc = 0x2c6524u;
    // NOP
    // 0x2c6528: 0x0  nop
    ctx->pc = 0x2c6528u;
    // NOP
    // 0x2c652c: 0x0  nop
    ctx->pc = 0x2c652cu;
    // NOP
    // 0x2c6530: 0x0  nop
    ctx->pc = 0x2c6530u;
    // NOP
    // 0x2c6534: 0x0  nop
    ctx->pc = 0x2c6534u;
    // NOP
    // 0x2c6538: 0x0  nop
    ctx->pc = 0x2c6538u;
    // NOP
    // 0x2c653c: 0x0  nop
    ctx->pc = 0x2c653cu;
    // NOP
    // 0x2c6540: 0x0  nop
    ctx->pc = 0x2c6540u;
    // NOP
    // 0x2c6544: 0x0  nop
    ctx->pc = 0x2c6544u;
    // NOP
    // 0x2c6548: 0x0  nop
    ctx->pc = 0x2c6548u;
    // NOP
    // 0x2c654c: 0x0  nop
    ctx->pc = 0x2c654cu;
    // NOP
    // 0x2c6550: 0x0  nop
    ctx->pc = 0x2c6550u;
    // NOP
    // 0x2c6554: 0x0  nop
    ctx->pc = 0x2c6554u;
    // NOP
    // 0x2c6558: 0x0  nop
    ctx->pc = 0x2c6558u;
    // NOP
    // 0x2c655c: 0x0  nop
    ctx->pc = 0x2c655cu;
    // NOP
    // 0x2c6560: 0x0  nop
    ctx->pc = 0x2c6560u;
    // NOP
    // 0x2c6564: 0x0  nop
    ctx->pc = 0x2c6564u;
    // NOP
    // 0x2c6568: 0x0  nop
    ctx->pc = 0x2c6568u;
    // NOP
    // 0x2c656c: 0x0  nop
    ctx->pc = 0x2c656cu;
    // NOP
    // 0x2c6570: 0x0  nop
    ctx->pc = 0x2c6570u;
    // NOP
    // 0x2c6574: 0x0  nop
    ctx->pc = 0x2c6574u;
    // NOP
    // 0x2c6578: 0x0  nop
    ctx->pc = 0x2c6578u;
    // NOP
    // 0x2c657c: 0x0  nop
    ctx->pc = 0x2c657cu;
    // NOP
    // 0x2c6580: 0x0  nop
    ctx->pc = 0x2c6580u;
    // NOP
    // 0x2c6584: 0x0  nop
    ctx->pc = 0x2c6584u;
    // NOP
    // 0x2c6588: 0x0  nop
    ctx->pc = 0x2c6588u;
    // NOP
    // 0x2c658c: 0x0  nop
    ctx->pc = 0x2c658cu;
    // NOP
    // 0x2c6590: 0x0  nop
    ctx->pc = 0x2c6590u;
    // NOP
    // 0x2c6594: 0x0  nop
    ctx->pc = 0x2c6594u;
    // NOP
    // 0x2c6598: 0x0  nop
    ctx->pc = 0x2c6598u;
    // NOP
    // 0x2c659c: 0x0  nop
    ctx->pc = 0x2c659cu;
    // NOP
    // 0x2c65a0: 0x0  nop
    ctx->pc = 0x2c65a0u;
    // NOP
    // 0x2c65a4: 0x0  nop
    ctx->pc = 0x2c65a4u;
    // NOP
    // 0x2c65a8: 0x0  nop
    ctx->pc = 0x2c65a8u;
    // NOP
    // 0x2c65ac: 0x0  nop
    ctx->pc = 0x2c65acu;
    // NOP
    // 0x2c65b0: 0x0  nop
    ctx->pc = 0x2c65b0u;
    // NOP
    // 0x2c65b4: 0x0  nop
    ctx->pc = 0x2c65b4u;
    // NOP
    // 0x2c65b8: 0x0  nop
    ctx->pc = 0x2c65b8u;
    // NOP
    // 0x2c65bc: 0x0  nop
    ctx->pc = 0x2c65bcu;
    // NOP
    // 0x2c65c0: 0x0  nop
    ctx->pc = 0x2c65c0u;
    // NOP
    // 0x2c65c4: 0x0  nop
    ctx->pc = 0x2c65c4u;
    // NOP
    // 0x2c65c8: 0x0  nop
    ctx->pc = 0x2c65c8u;
    // NOP
    // 0x2c65cc: 0x0  nop
    ctx->pc = 0x2c65ccu;
    // NOP
    // 0x2c65d0: 0x0  nop
    ctx->pc = 0x2c65d0u;
    // NOP
    // 0x2c65d4: 0x0  nop
    ctx->pc = 0x2c65d4u;
    // NOP
    // 0x2c65d8: 0x0  nop
    ctx->pc = 0x2c65d8u;
    // NOP
    // 0x2c65dc: 0x0  nop
    ctx->pc = 0x2c65dcu;
    // NOP
    // 0x2c65e0: 0x0  nop
    ctx->pc = 0x2c65e0u;
    // NOP
    // 0x2c65e4: 0x0  nop
    ctx->pc = 0x2c65e4u;
    // NOP
    // 0x2c65e8: 0x0  nop
    ctx->pc = 0x2c65e8u;
    // NOP
    // 0x2c65ec: 0x0  nop
    ctx->pc = 0x2c65ecu;
    // NOP
    // 0x2c65f0: 0x0  nop
    ctx->pc = 0x2c65f0u;
    // NOP
    // 0x2c65f4: 0x0  nop
    ctx->pc = 0x2c65f4u;
    // NOP
    // 0x2c65f8: 0x0  nop
    ctx->pc = 0x2c65f8u;
    // NOP
    // 0x2c65fc: 0x0  nop
    ctx->pc = 0x2c65fcu;
    // NOP
    // 0x2c6600: 0x0  nop
    ctx->pc = 0x2c6600u;
    // NOP
    // 0x2c6604: 0x0  nop
    ctx->pc = 0x2c6604u;
    // NOP
    // 0x2c6608: 0x0  nop
    ctx->pc = 0x2c6608u;
    // NOP
    // 0x2c660c: 0x0  nop
    ctx->pc = 0x2c660cu;
    // NOP
    // 0x2c6610: 0x0  nop
    ctx->pc = 0x2c6610u;
    // NOP
    // 0x2c6614: 0x0  nop
    ctx->pc = 0x2c6614u;
    // NOP
    // 0x2c6618: 0x0  nop
    ctx->pc = 0x2c6618u;
    // NOP
    // 0x2c661c: 0x0  nop
    ctx->pc = 0x2c661cu;
    // NOP
    // 0x2c6620: 0x0  nop
    ctx->pc = 0x2c6620u;
    // NOP
    // 0x2c6624: 0x0  nop
    ctx->pc = 0x2c6624u;
    // NOP
    // 0x2c6628: 0x0  nop
    ctx->pc = 0x2c6628u;
    // NOP
    // 0x2c662c: 0x0  nop
    ctx->pc = 0x2c662cu;
    // NOP
    // 0x2c6630: 0x0  nop
    ctx->pc = 0x2c6630u;
    // NOP
    // 0x2c6634: 0x0  nop
    ctx->pc = 0x2c6634u;
    // NOP
    // 0x2c6638: 0x0  nop
    ctx->pc = 0x2c6638u;
    // NOP
    // 0x2c663c: 0x0  nop
    ctx->pc = 0x2c663cu;
    // NOP
    // 0x2c6640: 0x0  nop
    ctx->pc = 0x2c6640u;
    // NOP
    // 0x2c6644: 0x0  nop
    ctx->pc = 0x2c6644u;
    // NOP
    // 0x2c6648: 0x0  nop
    ctx->pc = 0x2c6648u;
    // NOP
    // 0x2c664c: 0x0  nop
    ctx->pc = 0x2c664cu;
    // NOP
    // 0x2c6650: 0x0  nop
    ctx->pc = 0x2c6650u;
    // NOP
    // 0x2c6654: 0x0  nop
    ctx->pc = 0x2c6654u;
    // NOP
    // 0x2c6658: 0x0  nop
    ctx->pc = 0x2c6658u;
    // NOP
    // 0x2c665c: 0x0  nop
    ctx->pc = 0x2c665cu;
    // NOP
    // 0x2c6660: 0x0  nop
    ctx->pc = 0x2c6660u;
    // NOP
    // 0x2c6664: 0x0  nop
    ctx->pc = 0x2c6664u;
    // NOP
    // 0x2c6668: 0x0  nop
    ctx->pc = 0x2c6668u;
    // NOP
    // 0x2c666c: 0x0  nop
    ctx->pc = 0x2c666cu;
    // NOP
    // 0x2c6670: 0x0  nop
    ctx->pc = 0x2c6670u;
    // NOP
    // 0x2c6674: 0x0  nop
    ctx->pc = 0x2c6674u;
    // NOP
    // 0x2c6678: 0x0  nop
    ctx->pc = 0x2c6678u;
    // NOP
    // 0x2c667c: 0x0  nop
    ctx->pc = 0x2c667cu;
    // NOP
    // 0x2c6680: 0x0  nop
    ctx->pc = 0x2c6680u;
    // NOP
    // 0x2c6684: 0x0  nop
    ctx->pc = 0x2c6684u;
    // NOP
    // 0x2c6688: 0x0  nop
    ctx->pc = 0x2c6688u;
    // NOP
    // 0x2c668c: 0x0  nop
    ctx->pc = 0x2c668cu;
    // NOP
    // 0x2c6690: 0x0  nop
    ctx->pc = 0x2c6690u;
    // NOP
    // 0x2c6694: 0x0  nop
    ctx->pc = 0x2c6694u;
    // NOP
    // 0x2c6698: 0x0  nop
    ctx->pc = 0x2c6698u;
    // NOP
    // 0x2c669c: 0x0  nop
    ctx->pc = 0x2c669cu;
    // NOP
    // 0x2c66a0: 0x0  nop
    ctx->pc = 0x2c66a0u;
    // NOP
    // 0x2c66a4: 0x0  nop
    ctx->pc = 0x2c66a4u;
    // NOP
    // 0x2c66a8: 0x0  nop
    ctx->pc = 0x2c66a8u;
    // NOP
    // 0x2c66ac: 0x0  nop
    ctx->pc = 0x2c66acu;
    // NOP
    // 0x2c66b0: 0x0  nop
    ctx->pc = 0x2c66b0u;
    // NOP
    // 0x2c66b4: 0x0  nop
    ctx->pc = 0x2c66b4u;
    // NOP
    // 0x2c66b8: 0x0  nop
    ctx->pc = 0x2c66b8u;
    // NOP
    // 0x2c66bc: 0x0  nop
    ctx->pc = 0x2c66bcu;
    // NOP
    // 0x2c66c0: 0x0  nop
    ctx->pc = 0x2c66c0u;
    // NOP
    // 0x2c66c4: 0x0  nop
    ctx->pc = 0x2c66c4u;
    // NOP
    // 0x2c66c8: 0x0  nop
    ctx->pc = 0x2c66c8u;
    // NOP
    // 0x2c66cc: 0x0  nop
    ctx->pc = 0x2c66ccu;
    // NOP
    // 0x2c66d0: 0x0  nop
    ctx->pc = 0x2c66d0u;
    // NOP
    // 0x2c66d4: 0x0  nop
    ctx->pc = 0x2c66d4u;
    // NOP
    // 0x2c66d8: 0x0  nop
    ctx->pc = 0x2c66d8u;
    // NOP
    // 0x2c66dc: 0x0  nop
    ctx->pc = 0x2c66dcu;
    // NOP
    // 0x2c66e0: 0x0  nop
    ctx->pc = 0x2c66e0u;
    // NOP
    // 0x2c66e4: 0x0  nop
    ctx->pc = 0x2c66e4u;
    // NOP
    // 0x2c66e8: 0x0  nop
    ctx->pc = 0x2c66e8u;
    // NOP
    // 0x2c66ec: 0x0  nop
    ctx->pc = 0x2c66ecu;
    // NOP
    // 0x2c66f0: 0x0  nop
    ctx->pc = 0x2c66f0u;
    // NOP
    // 0x2c66f4: 0x0  nop
    ctx->pc = 0x2c66f4u;
    // NOP
    // 0x2c66f8: 0x0  nop
    ctx->pc = 0x2c66f8u;
    // NOP
    // 0x2c66fc: 0x0  nop
    ctx->pc = 0x2c66fcu;
    // NOP
    // 0x2c6700: 0x0  nop
    ctx->pc = 0x2c6700u;
    // NOP
    // 0x2c6704: 0x0  nop
    ctx->pc = 0x2c6704u;
    // NOP
    // 0x2c6708: 0x0  nop
    ctx->pc = 0x2c6708u;
    // NOP
    // 0x2c670c: 0x0  nop
    ctx->pc = 0x2c670cu;
    // NOP
    // 0x2c6710: 0x0  nop
    ctx->pc = 0x2c6710u;
    // NOP
    // 0x2c6714: 0x0  nop
    ctx->pc = 0x2c6714u;
    // NOP
    // 0x2c6718: 0x0  nop
    ctx->pc = 0x2c6718u;
    // NOP
    // 0x2c671c: 0x0  nop
    ctx->pc = 0x2c671cu;
    // NOP
    // 0x2c6720: 0x0  nop
    ctx->pc = 0x2c6720u;
    // NOP
    // 0x2c6724: 0x0  nop
    ctx->pc = 0x2c6724u;
    // NOP
    // 0x2c6728: 0x0  nop
    ctx->pc = 0x2c6728u;
    // NOP
    // 0x2c672c: 0x0  nop
    ctx->pc = 0x2c672cu;
    // NOP
    // 0x2c6730: 0x0  nop
    ctx->pc = 0x2c6730u;
    // NOP
    // 0x2c6734: 0x0  nop
    ctx->pc = 0x2c6734u;
    // NOP
    // 0x2c6738: 0x0  nop
    ctx->pc = 0x2c6738u;
    // NOP
    // 0x2c673c: 0x0  nop
    ctx->pc = 0x2c673cu;
    // NOP
    // 0x2c6740: 0x0  nop
    ctx->pc = 0x2c6740u;
    // NOP
    // 0x2c6744: 0x0  nop
    ctx->pc = 0x2c6744u;
    // NOP
    // 0x2c6748: 0x0  nop
    ctx->pc = 0x2c6748u;
    // NOP
    // 0x2c674c: 0x0  nop
    ctx->pc = 0x2c674cu;
    // NOP
    // 0x2c6750: 0x0  nop
    ctx->pc = 0x2c6750u;
    // NOP
    // 0x2c6754: 0x0  nop
    ctx->pc = 0x2c6754u;
    // NOP
    // 0x2c6758: 0x0  nop
    ctx->pc = 0x2c6758u;
    // NOP
    // 0x2c675c: 0x0  nop
    ctx->pc = 0x2c675cu;
    // NOP
    // 0x2c6760: 0x0  nop
    ctx->pc = 0x2c6760u;
    // NOP
    // 0x2c6764: 0x0  nop
    ctx->pc = 0x2c6764u;
    // NOP
    // 0x2c6768: 0x0  nop
    ctx->pc = 0x2c6768u;
    // NOP
    // 0x2c676c: 0x0  nop
    ctx->pc = 0x2c676cu;
    // NOP
    // 0x2c6770: 0x0  nop
    ctx->pc = 0x2c6770u;
    // NOP
    // 0x2c6774: 0x0  nop
    ctx->pc = 0x2c6774u;
    // NOP
    // 0x2c6778: 0x0  nop
    ctx->pc = 0x2c6778u;
    // NOP
    // 0x2c677c: 0x0  nop
    ctx->pc = 0x2c677cu;
    // NOP
    // 0x2c6780: 0x0  nop
    ctx->pc = 0x2c6780u;
    // NOP
    // 0x2c6784: 0x0  nop
    ctx->pc = 0x2c6784u;
    // NOP
    // 0x2c6788: 0x0  nop
    ctx->pc = 0x2c6788u;
    // NOP
    // 0x2c678c: 0x0  nop
    ctx->pc = 0x2c678cu;
    // NOP
    // 0x2c6790: 0x0  nop
    ctx->pc = 0x2c6790u;
    // NOP
    // 0x2c6794: 0x0  nop
    ctx->pc = 0x2c6794u;
    // NOP
    // 0x2c6798: 0x0  nop
    ctx->pc = 0x2c6798u;
    // NOP
    // 0x2c679c: 0x0  nop
    ctx->pc = 0x2c679cu;
    // NOP
    // 0x2c67a0: 0x0  nop
    ctx->pc = 0x2c67a0u;
    // NOP
    // 0x2c67a4: 0x0  nop
    ctx->pc = 0x2c67a4u;
    // NOP
    // 0x2c67a8: 0x0  nop
    ctx->pc = 0x2c67a8u;
    // NOP
    // 0x2c67ac: 0x0  nop
    ctx->pc = 0x2c67acu;
    // NOP
    // 0x2c67b0: 0x0  nop
    ctx->pc = 0x2c67b0u;
    // NOP
    // 0x2c67b4: 0x0  nop
    ctx->pc = 0x2c67b4u;
    // NOP
    // 0x2c67b8: 0x0  nop
    ctx->pc = 0x2c67b8u;
    // NOP
    // 0x2c67bc: 0x0  nop
    ctx->pc = 0x2c67bcu;
    // NOP
    // 0x2c67c0: 0x0  nop
    ctx->pc = 0x2c67c0u;
    // NOP
    // 0x2c67c4: 0x0  nop
    ctx->pc = 0x2c67c4u;
    // NOP
    // 0x2c67c8: 0x0  nop
    ctx->pc = 0x2c67c8u;
    // NOP
    // 0x2c67cc: 0x0  nop
    ctx->pc = 0x2c67ccu;
    // NOP
    // 0x2c67d0: 0x0  nop
    ctx->pc = 0x2c67d0u;
    // NOP
    // 0x2c67d4: 0x0  nop
    ctx->pc = 0x2c67d4u;
    // NOP
    // 0x2c67d8: 0x0  nop
    ctx->pc = 0x2c67d8u;
    // NOP
    // 0x2c67dc: 0x0  nop
    ctx->pc = 0x2c67dcu;
    // NOP
    // 0x2c67e0: 0x0  nop
    ctx->pc = 0x2c67e0u;
    // NOP
    // 0x2c67e4: 0x0  nop
    ctx->pc = 0x2c67e4u;
    // NOP
    // 0x2c67e8: 0x0  nop
    ctx->pc = 0x2c67e8u;
    // NOP
    // 0x2c67ec: 0x0  nop
    ctx->pc = 0x2c67ecu;
    // NOP
    // 0x2c67f0: 0x0  nop
    ctx->pc = 0x2c67f0u;
    // NOP
    // 0x2c67f4: 0x0  nop
    ctx->pc = 0x2c67f4u;
    // NOP
    // 0x2c67f8: 0x0  nop
    ctx->pc = 0x2c67f8u;
    // NOP
    // 0x2c67fc: 0x0  nop
    ctx->pc = 0x2c67fcu;
    // NOP
    // 0x2c6800: 0x0  nop
    ctx->pc = 0x2c6800u;
    // NOP
    // 0x2c6804: 0x0  nop
    ctx->pc = 0x2c6804u;
    // NOP
    // 0x2c6808: 0x0  nop
    ctx->pc = 0x2c6808u;
    // NOP
    // 0x2c680c: 0x0  nop
    ctx->pc = 0x2c680cu;
    // NOP
    // 0x2c6810: 0x0  nop
    ctx->pc = 0x2c6810u;
    // NOP
    // 0x2c6814: 0x0  nop
    ctx->pc = 0x2c6814u;
    // NOP
    // 0x2c6818: 0x0  nop
    ctx->pc = 0x2c6818u;
    // NOP
    // 0x2c681c: 0x0  nop
    ctx->pc = 0x2c681cu;
    // NOP
    // 0x2c6820: 0x0  nop
    ctx->pc = 0x2c6820u;
    // NOP
    // 0x2c6824: 0x0  nop
    ctx->pc = 0x2c6824u;
    // NOP
    // 0x2c6828: 0x0  nop
    ctx->pc = 0x2c6828u;
    // NOP
    // 0x2c682c: 0x0  nop
    ctx->pc = 0x2c682cu;
    // NOP
    // 0x2c6830: 0x0  nop
    ctx->pc = 0x2c6830u;
    // NOP
    // 0x2c6834: 0x0  nop
    ctx->pc = 0x2c6834u;
    // NOP
    // 0x2c6838: 0x0  nop
    ctx->pc = 0x2c6838u;
    // NOP
    // 0x2c683c: 0x0  nop
    ctx->pc = 0x2c683cu;
    // NOP
    // 0x2c6840: 0x0  nop
    ctx->pc = 0x2c6840u;
    // NOP
    // 0x2c6844: 0x0  nop
    ctx->pc = 0x2c6844u;
    // NOP
    // 0x2c6848: 0x0  nop
    ctx->pc = 0x2c6848u;
    // NOP
    // 0x2c684c: 0x0  nop
    ctx->pc = 0x2c684cu;
    // NOP
    // 0x2c6850: 0x0  nop
    ctx->pc = 0x2c6850u;
    // NOP
    // 0x2c6854: 0x0  nop
    ctx->pc = 0x2c6854u;
    // NOP
    // 0x2c6858: 0x0  nop
    ctx->pc = 0x2c6858u;
    // NOP
    // 0x2c685c: 0x0  nop
    ctx->pc = 0x2c685cu;
    // NOP
    // 0x2c6860: 0x0  nop
    ctx->pc = 0x2c6860u;
    // NOP
    // 0x2c6864: 0x0  nop
    ctx->pc = 0x2c6864u;
    // NOP
    // 0x2c6868: 0x0  nop
    ctx->pc = 0x2c6868u;
    // NOP
    // 0x2c686c: 0x0  nop
    ctx->pc = 0x2c686cu;
    // NOP
    // 0x2c6870: 0x0  nop
    ctx->pc = 0x2c6870u;
    // NOP
    // 0x2c6874: 0x0  nop
    ctx->pc = 0x2c6874u;
    // NOP
    // 0x2c6878: 0x0  nop
    ctx->pc = 0x2c6878u;
    // NOP
    // 0x2c687c: 0x0  nop
    ctx->pc = 0x2c687cu;
    // NOP
    // 0x2c6880: 0x0  nop
    ctx->pc = 0x2c6880u;
    // NOP
    // 0x2c6884: 0x0  nop
    ctx->pc = 0x2c6884u;
    // NOP
    // 0x2c6888: 0x0  nop
    ctx->pc = 0x2c6888u;
    // NOP
    // 0x2c688c: 0x0  nop
    ctx->pc = 0x2c688cu;
    // NOP
    // 0x2c6890: 0x0  nop
    ctx->pc = 0x2c6890u;
    // NOP
    // 0x2c6894: 0x0  nop
    ctx->pc = 0x2c6894u;
    // NOP
    // 0x2c6898: 0x0  nop
    ctx->pc = 0x2c6898u;
    // NOP
    // 0x2c689c: 0x0  nop
    ctx->pc = 0x2c689cu;
    // NOP
    // 0x2c68a0: 0x0  nop
    ctx->pc = 0x2c68a0u;
    // NOP
    // 0x2c68a4: 0x0  nop
    ctx->pc = 0x2c68a4u;
    // NOP
    // 0x2c68a8: 0x0  nop
    ctx->pc = 0x2c68a8u;
    // NOP
    // 0x2c68ac: 0x0  nop
    ctx->pc = 0x2c68acu;
    // NOP
    // 0x2c68b0: 0x0  nop
    ctx->pc = 0x2c68b0u;
    // NOP
    // 0x2c68b4: 0x0  nop
    ctx->pc = 0x2c68b4u;
    // NOP
    // 0x2c68b8: 0x0  nop
    ctx->pc = 0x2c68b8u;
    // NOP
    // 0x2c68bc: 0x0  nop
    ctx->pc = 0x2c68bcu;
    // NOP
    // 0x2c68c0: 0x0  nop
    ctx->pc = 0x2c68c0u;
    // NOP
    // 0x2c68c4: 0x0  nop
    ctx->pc = 0x2c68c4u;
    // NOP
    // 0x2c68c8: 0x0  nop
    ctx->pc = 0x2c68c8u;
    // NOP
    // 0x2c68cc: 0x0  nop
    ctx->pc = 0x2c68ccu;
    // NOP
    // 0x2c68d0: 0x0  nop
    ctx->pc = 0x2c68d0u;
    // NOP
    // 0x2c68d4: 0x0  nop
    ctx->pc = 0x2c68d4u;
    // NOP
    // 0x2c68d8: 0x0  nop
    ctx->pc = 0x2c68d8u;
    // NOP
    // 0x2c68dc: 0x0  nop
    ctx->pc = 0x2c68dcu;
    // NOP
    // 0x2c68e0: 0x0  nop
    ctx->pc = 0x2c68e0u;
    // NOP
    // 0x2c68e4: 0x0  nop
    ctx->pc = 0x2c68e4u;
    // NOP
    // 0x2c68e8: 0x0  nop
    ctx->pc = 0x2c68e8u;
    // NOP
    // 0x2c68ec: 0x0  nop
    ctx->pc = 0x2c68ecu;
    // NOP
    // 0x2c68f0: 0x0  nop
    ctx->pc = 0x2c68f0u;
    // NOP
    // 0x2c68f4: 0x0  nop
    ctx->pc = 0x2c68f4u;
    // NOP
    // 0x2c68f8: 0x0  nop
    ctx->pc = 0x2c68f8u;
    // NOP
    // 0x2c68fc: 0x0  nop
    ctx->pc = 0x2c68fcu;
    // NOP
    // 0x2c6900: 0x0  nop
    ctx->pc = 0x2c6900u;
    // NOP
    // 0x2c6904: 0x0  nop
    ctx->pc = 0x2c6904u;
    // NOP
    // 0x2c6908: 0x0  nop
    ctx->pc = 0x2c6908u;
    // NOP
    // 0x2c690c: 0x0  nop
    ctx->pc = 0x2c690cu;
    // NOP
    // 0x2c6910: 0x0  nop
    ctx->pc = 0x2c6910u;
    // NOP
    // 0x2c6914: 0x0  nop
    ctx->pc = 0x2c6914u;
    // NOP
    // 0x2c6918: 0x0  nop
    ctx->pc = 0x2c6918u;
    // NOP
    // 0x2c691c: 0x0  nop
    ctx->pc = 0x2c691cu;
    // NOP
    // 0x2c6920: 0x0  nop
    ctx->pc = 0x2c6920u;
    // NOP
    // 0x2c6924: 0x0  nop
    ctx->pc = 0x2c6924u;
    // NOP
    // 0x2c6928: 0x0  nop
    ctx->pc = 0x2c6928u;
    // NOP
    // 0x2c692c: 0x0  nop
    ctx->pc = 0x2c692cu;
    // NOP
    // 0x2c6930: 0x0  nop
    ctx->pc = 0x2c6930u;
    // NOP
    // 0x2c6934: 0x0  nop
    ctx->pc = 0x2c6934u;
    // NOP
    // 0x2c6938: 0x0  nop
    ctx->pc = 0x2c6938u;
    // NOP
    // 0x2c693c: 0x0  nop
    ctx->pc = 0x2c693cu;
    // NOP
    // 0x2c6940: 0x0  nop
    ctx->pc = 0x2c6940u;
    // NOP
    // 0x2c6944: 0x0  nop
    ctx->pc = 0x2c6944u;
    // NOP
    // 0x2c6948: 0x0  nop
    ctx->pc = 0x2c6948u;
    // NOP
    // 0x2c694c: 0x0  nop
    ctx->pc = 0x2c694cu;
    // NOP
    // 0x2c6950: 0x0  nop
    ctx->pc = 0x2c6950u;
    // NOP
    // 0x2c6954: 0x0  nop
    ctx->pc = 0x2c6954u;
    // NOP
    // 0x2c6958: 0x0  nop
    ctx->pc = 0x2c6958u;
    // NOP
    // 0x2c695c: 0x0  nop
    ctx->pc = 0x2c695cu;
    // NOP
    // 0x2c6960: 0x0  nop
    ctx->pc = 0x2c6960u;
    // NOP
    // 0x2c6964: 0x0  nop
    ctx->pc = 0x2c6964u;
    // NOP
    // 0x2c6968: 0x0  nop
    ctx->pc = 0x2c6968u;
    // NOP
    // 0x2c696c: 0x0  nop
    ctx->pc = 0x2c696cu;
    // NOP
    // 0x2c6970: 0x0  nop
    ctx->pc = 0x2c6970u;
    // NOP
    // 0x2c6974: 0x0  nop
    ctx->pc = 0x2c6974u;
    // NOP
    // 0x2c6978: 0x0  nop
    ctx->pc = 0x2c6978u;
    // NOP
    // 0x2c697c: 0x0  nop
    ctx->pc = 0x2c697cu;
    // NOP
    // 0x2c6980: 0x0  nop
    ctx->pc = 0x2c6980u;
    // NOP
    // 0x2c6984: 0x0  nop
    ctx->pc = 0x2c6984u;
    // NOP
    // 0x2c6988: 0x0  nop
    ctx->pc = 0x2c6988u;
    // NOP
    // 0x2c698c: 0x0  nop
    ctx->pc = 0x2c698cu;
    // NOP
    // 0x2c6990: 0x0  nop
    ctx->pc = 0x2c6990u;
    // NOP
    // 0x2c6994: 0x0  nop
    ctx->pc = 0x2c6994u;
    // NOP
    // 0x2c6998: 0x0  nop
    ctx->pc = 0x2c6998u;
    // NOP
    // 0x2c699c: 0x0  nop
    ctx->pc = 0x2c699cu;
    // NOP
    // 0x2c69a0: 0x0  nop
    ctx->pc = 0x2c69a0u;
    // NOP
    // 0x2c69a4: 0x0  nop
    ctx->pc = 0x2c69a4u;
    // NOP
    // 0x2c69a8: 0x0  nop
    ctx->pc = 0x2c69a8u;
    // NOP
    // 0x2c69ac: 0x0  nop
    ctx->pc = 0x2c69acu;
    // NOP
    // 0x2c69b0: 0x0  nop
    ctx->pc = 0x2c69b0u;
    // NOP
    // 0x2c69b4: 0x0  nop
    ctx->pc = 0x2c69b4u;
    // NOP
    // 0x2c69b8: 0x0  nop
    ctx->pc = 0x2c69b8u;
    // NOP
    // 0x2c69bc: 0x0  nop
    ctx->pc = 0x2c69bcu;
    // NOP
    // 0x2c69c0: 0x0  nop
    ctx->pc = 0x2c69c0u;
    // NOP
    // 0x2c69c4: 0x0  nop
    ctx->pc = 0x2c69c4u;
    // NOP
    // 0x2c69c8: 0x0  nop
    ctx->pc = 0x2c69c8u;
    // NOP
    // 0x2c69cc: 0x0  nop
    ctx->pc = 0x2c69ccu;
    // NOP
    // 0x2c69d0: 0x0  nop
    ctx->pc = 0x2c69d0u;
    // NOP
    // 0x2c69d4: 0x0  nop
    ctx->pc = 0x2c69d4u;
    // NOP
    // 0x2c69d8: 0x0  nop
    ctx->pc = 0x2c69d8u;
    // NOP
    // 0x2c69dc: 0x0  nop
    ctx->pc = 0x2c69dcu;
    // NOP
    // 0x2c69e0: 0x0  nop
    ctx->pc = 0x2c69e0u;
    // NOP
    // 0x2c69e4: 0x0  nop
    ctx->pc = 0x2c69e4u;
    // NOP
    // 0x2c69e8: 0x0  nop
    ctx->pc = 0x2c69e8u;
    // NOP
    // 0x2c69ec: 0x0  nop
    ctx->pc = 0x2c69ecu;
    // NOP
    // 0x2c69f0: 0x0  nop
    ctx->pc = 0x2c69f0u;
    // NOP
    // 0x2c69f4: 0x0  nop
    ctx->pc = 0x2c69f4u;
    // NOP
    // 0x2c69f8: 0x0  nop
    ctx->pc = 0x2c69f8u;
    // NOP
    // 0x2c69fc: 0x0  nop
    ctx->pc = 0x2c69fcu;
    // NOP
    // 0x2c6a00: 0x0  nop
    ctx->pc = 0x2c6a00u;
    // NOP
    // 0x2c6a04: 0x0  nop
    ctx->pc = 0x2c6a04u;
    // NOP
    // 0x2c6a08: 0x0  nop
    ctx->pc = 0x2c6a08u;
    // NOP
    // 0x2c6a0c: 0x0  nop
    ctx->pc = 0x2c6a0cu;
    // NOP
    // 0x2c6a10: 0x0  nop
    ctx->pc = 0x2c6a10u;
    // NOP
    // 0x2c6a14: 0x0  nop
    ctx->pc = 0x2c6a14u;
    // NOP
    // 0x2c6a18: 0x0  nop
    ctx->pc = 0x2c6a18u;
    // NOP
    // 0x2c6a1c: 0x0  nop
    ctx->pc = 0x2c6a1cu;
    // NOP
    // 0x2c6a20: 0x0  nop
    ctx->pc = 0x2c6a20u;
    // NOP
    // 0x2c6a24: 0x0  nop
    ctx->pc = 0x2c6a24u;
    // NOP
    // 0x2c6a28: 0x0  nop
    ctx->pc = 0x2c6a28u;
    // NOP
    // 0x2c6a2c: 0x0  nop
    ctx->pc = 0x2c6a2cu;
    // NOP
    // 0x2c6a30: 0x0  nop
    ctx->pc = 0x2c6a30u;
    // NOP
    // 0x2c6a34: 0x0  nop
    ctx->pc = 0x2c6a34u;
    // NOP
    // 0x2c6a38: 0x0  nop
    ctx->pc = 0x2c6a38u;
    // NOP
    // 0x2c6a3c: 0x0  nop
    ctx->pc = 0x2c6a3cu;
    // NOP
    // 0x2c6a40: 0x0  nop
    ctx->pc = 0x2c6a40u;
    // NOP
    // 0x2c6a44: 0x0  nop
    ctx->pc = 0x2c6a44u;
    // NOP
    // 0x2c6a48: 0x0  nop
    ctx->pc = 0x2c6a48u;
    // NOP
    // 0x2c6a4c: 0x0  nop
    ctx->pc = 0x2c6a4cu;
    // NOP
    // 0x2c6a50: 0x0  nop
    ctx->pc = 0x2c6a50u;
    // NOP
    // 0x2c6a54: 0x0  nop
    ctx->pc = 0x2c6a54u;
    // NOP
    // 0x2c6a58: 0x0  nop
    ctx->pc = 0x2c6a58u;
    // NOP
    // 0x2c6a5c: 0x0  nop
    ctx->pc = 0x2c6a5cu;
    // NOP
    // 0x2c6a60: 0x0  nop
    ctx->pc = 0x2c6a60u;
    // NOP
    // 0x2c6a64: 0x0  nop
    ctx->pc = 0x2c6a64u;
    // NOP
    // 0x2c6a68: 0x0  nop
    ctx->pc = 0x2c6a68u;
    // NOP
    // 0x2c6a6c: 0x0  nop
    ctx->pc = 0x2c6a6cu;
    // NOP
    // 0x2c6a70: 0x0  nop
    ctx->pc = 0x2c6a70u;
    // NOP
    // 0x2c6a74: 0x0  nop
    ctx->pc = 0x2c6a74u;
    // NOP
    // 0x2c6a78: 0x0  nop
    ctx->pc = 0x2c6a78u;
    // NOP
    // 0x2c6a7c: 0x0  nop
    ctx->pc = 0x2c6a7cu;
    // NOP
    // 0x2c6a80: 0x0  nop
    ctx->pc = 0x2c6a80u;
    // NOP
    // 0x2c6a84: 0x0  nop
    ctx->pc = 0x2c6a84u;
    // NOP
    // 0x2c6a88: 0x0  nop
    ctx->pc = 0x2c6a88u;
    // NOP
    // 0x2c6a8c: 0x0  nop
    ctx->pc = 0x2c6a8cu;
    // NOP
    // 0x2c6a90: 0x0  nop
    ctx->pc = 0x2c6a90u;
    // NOP
    // 0x2c6a94: 0x0  nop
    ctx->pc = 0x2c6a94u;
    // NOP
    // 0x2c6a98: 0x0  nop
    ctx->pc = 0x2c6a98u;
    // NOP
    // 0x2c6a9c: 0x0  nop
    ctx->pc = 0x2c6a9cu;
    // NOP
    // 0x2c6aa0: 0x0  nop
    ctx->pc = 0x2c6aa0u;
    // NOP
    // 0x2c6aa4: 0x0  nop
    ctx->pc = 0x2c6aa4u;
    // NOP
    // 0x2c6aa8: 0x0  nop
    ctx->pc = 0x2c6aa8u;
    // NOP
    // 0x2c6aac: 0x0  nop
    ctx->pc = 0x2c6aacu;
    // NOP
    // 0x2c6ab0: 0x0  nop
    ctx->pc = 0x2c6ab0u;
    // NOP
    // 0x2c6ab4: 0x0  nop
    ctx->pc = 0x2c6ab4u;
    // NOP
    // 0x2c6ab8: 0x0  nop
    ctx->pc = 0x2c6ab8u;
    // NOP
    // 0x2c6abc: 0x0  nop
    ctx->pc = 0x2c6abcu;
    // NOP
    // 0x2c6ac0: 0x0  nop
    ctx->pc = 0x2c6ac0u;
    // NOP
    // 0x2c6ac4: 0x0  nop
    ctx->pc = 0x2c6ac4u;
    // NOP
    // 0x2c6ac8: 0x0  nop
    ctx->pc = 0x2c6ac8u;
    // NOP
    // 0x2c6acc: 0x0  nop
    ctx->pc = 0x2c6accu;
    // NOP
    // 0x2c6ad0: 0x0  nop
    ctx->pc = 0x2c6ad0u;
    // NOP
    // 0x2c6ad4: 0x0  nop
    ctx->pc = 0x2c6ad4u;
    // NOP
    // 0x2c6ad8: 0x0  nop
    ctx->pc = 0x2c6ad8u;
    // NOP
    // 0x2c6adc: 0x0  nop
    ctx->pc = 0x2c6adcu;
    // NOP
    // 0x2c6ae0: 0x0  nop
    ctx->pc = 0x2c6ae0u;
    // NOP
    // 0x2c6ae4: 0x0  nop
    ctx->pc = 0x2c6ae4u;
    // NOP
    // 0x2c6ae8: 0x0  nop
    ctx->pc = 0x2c6ae8u;
    // NOP
    // 0x2c6aec: 0x0  nop
    ctx->pc = 0x2c6aecu;
    // NOP
    // 0x2c6af0: 0x0  nop
    ctx->pc = 0x2c6af0u;
    // NOP
    // 0x2c6af4: 0x0  nop
    ctx->pc = 0x2c6af4u;
    // NOP
    // 0x2c6af8: 0x0  nop
    ctx->pc = 0x2c6af8u;
    // NOP
    // 0x2c6afc: 0x0  nop
    ctx->pc = 0x2c6afcu;
    // NOP
    // 0x2c6b00: 0x0  nop
    ctx->pc = 0x2c6b00u;
    // NOP
    // 0x2c6b04: 0x0  nop
    ctx->pc = 0x2c6b04u;
    // NOP
    // 0x2c6b08: 0x0  nop
    ctx->pc = 0x2c6b08u;
    // NOP
    // 0x2c6b0c: 0x0  nop
    ctx->pc = 0x2c6b0cu;
    // NOP
    // 0x2c6b10: 0x0  nop
    ctx->pc = 0x2c6b10u;
    // NOP
    // 0x2c6b14: 0x0  nop
    ctx->pc = 0x2c6b14u;
    // NOP
    // 0x2c6b18: 0x0  nop
    ctx->pc = 0x2c6b18u;
    // NOP
    // 0x2c6b1c: 0x0  nop
    ctx->pc = 0x2c6b1cu;
    // NOP
    // 0x2c6b20: 0x0  nop
    ctx->pc = 0x2c6b20u;
    // NOP
    // 0x2c6b24: 0x0  nop
    ctx->pc = 0x2c6b24u;
    // NOP
    // 0x2c6b28: 0x0  nop
    ctx->pc = 0x2c6b28u;
    // NOP
    // 0x2c6b2c: 0x0  nop
    ctx->pc = 0x2c6b2cu;
    // NOP
    // 0x2c6b30: 0x0  nop
    ctx->pc = 0x2c6b30u;
    // NOP
    // 0x2c6b34: 0x0  nop
    ctx->pc = 0x2c6b34u;
    // NOP
    // 0x2c6b38: 0x0  nop
    ctx->pc = 0x2c6b38u;
    // NOP
    // 0x2c6b3c: 0x0  nop
    ctx->pc = 0x2c6b3cu;
    // NOP
    // 0x2c6b40: 0x0  nop
    ctx->pc = 0x2c6b40u;
    // NOP
    // 0x2c6b44: 0x0  nop
    ctx->pc = 0x2c6b44u;
    // NOP
    // 0x2c6b48: 0x0  nop
    ctx->pc = 0x2c6b48u;
    // NOP
    // 0x2c6b4c: 0x0  nop
    ctx->pc = 0x2c6b4cu;
    // NOP
    // 0x2c6b50: 0x0  nop
    ctx->pc = 0x2c6b50u;
    // NOP
    // 0x2c6b54: 0x0  nop
    ctx->pc = 0x2c6b54u;
    // NOP
    // 0x2c6b58: 0x0  nop
    ctx->pc = 0x2c6b58u;
    // NOP
    // 0x2c6b5c: 0x0  nop
    ctx->pc = 0x2c6b5cu;
    // NOP
    // 0x2c6b60: 0x0  nop
    ctx->pc = 0x2c6b60u;
    // NOP
    // 0x2c6b64: 0x0  nop
    ctx->pc = 0x2c6b64u;
    // NOP
    // 0x2c6b68: 0x0  nop
    ctx->pc = 0x2c6b68u;
    // NOP
    // 0x2c6b6c: 0x0  nop
    ctx->pc = 0x2c6b6cu;
    // NOP
    // 0x2c6b70: 0x0  nop
    ctx->pc = 0x2c6b70u;
    // NOP
    // 0x2c6b74: 0x0  nop
    ctx->pc = 0x2c6b74u;
    // NOP
    // 0x2c6b78: 0x0  nop
    ctx->pc = 0x2c6b78u;
    // NOP
    // 0x2c6b7c: 0x0  nop
    ctx->pc = 0x2c6b7cu;
    // NOP
    // 0x2c6b80: 0x0  nop
    ctx->pc = 0x2c6b80u;
    // NOP
    // 0x2c6b84: 0x0  nop
    ctx->pc = 0x2c6b84u;
    // NOP
    // 0x2c6b88: 0x0  nop
    ctx->pc = 0x2c6b88u;
    // NOP
    // 0x2c6b8c: 0x0  nop
    ctx->pc = 0x2c6b8cu;
    // NOP
    // 0x2c6b90: 0x0  nop
    ctx->pc = 0x2c6b90u;
    // NOP
    // 0x2c6b94: 0x0  nop
    ctx->pc = 0x2c6b94u;
    // NOP
    // 0x2c6b98: 0x0  nop
    ctx->pc = 0x2c6b98u;
    // NOP
    // 0x2c6b9c: 0x0  nop
    ctx->pc = 0x2c6b9cu;
    // NOP
    // 0x2c6ba0: 0x0  nop
    ctx->pc = 0x2c6ba0u;
    // NOP
    // 0x2c6ba4: 0x0  nop
    ctx->pc = 0x2c6ba4u;
    // NOP
    // 0x2c6ba8: 0x0  nop
    ctx->pc = 0x2c6ba8u;
    // NOP
    // 0x2c6bac: 0x0  nop
    ctx->pc = 0x2c6bacu;
    // NOP
    // 0x2c6bb0: 0x0  nop
    ctx->pc = 0x2c6bb0u;
    // NOP
    // 0x2c6bb4: 0x0  nop
    ctx->pc = 0x2c6bb4u;
    // NOP
    // 0x2c6bb8: 0x0  nop
    ctx->pc = 0x2c6bb8u;
    // NOP
    // 0x2c6bbc: 0x0  nop
    ctx->pc = 0x2c6bbcu;
    // NOP
    // 0x2c6bc0: 0x0  nop
    ctx->pc = 0x2c6bc0u;
    // NOP
    // 0x2c6bc4: 0x0  nop
    ctx->pc = 0x2c6bc4u;
    // NOP
    // 0x2c6bc8: 0x0  nop
    ctx->pc = 0x2c6bc8u;
    // NOP
    // 0x2c6bcc: 0x0  nop
    ctx->pc = 0x2c6bccu;
    // NOP
    // 0x2c6bd0: 0x0  nop
    ctx->pc = 0x2c6bd0u;
    // NOP
    // 0x2c6bd4: 0x0  nop
    ctx->pc = 0x2c6bd4u;
    // NOP
    // 0x2c6bd8: 0x0  nop
    ctx->pc = 0x2c6bd8u;
    // NOP
    // 0x2c6bdc: 0x0  nop
    ctx->pc = 0x2c6bdcu;
    // NOP
    // 0x2c6be0: 0x0  nop
    ctx->pc = 0x2c6be0u;
    // NOP
    // 0x2c6be4: 0x0  nop
    ctx->pc = 0x2c6be4u;
    // NOP
    // 0x2c6be8: 0x0  nop
    ctx->pc = 0x2c6be8u;
    // NOP
    // 0x2c6bec: 0x0  nop
    ctx->pc = 0x2c6becu;
    // NOP
    // 0x2c6bf0: 0x0  nop
    ctx->pc = 0x2c6bf0u;
    // NOP
    // 0x2c6bf4: 0x0  nop
    ctx->pc = 0x2c6bf4u;
    // NOP
    // 0x2c6bf8: 0x0  nop
    ctx->pc = 0x2c6bf8u;
    // NOP
    // 0x2c6bfc: 0x0  nop
    ctx->pc = 0x2c6bfcu;
    // NOP
    // 0x2c6c00: 0x0  nop
    ctx->pc = 0x2c6c00u;
    // NOP
    // 0x2c6c04: 0x0  nop
    ctx->pc = 0x2c6c04u;
    // NOP
    // 0x2c6c08: 0x0  nop
    ctx->pc = 0x2c6c08u;
    // NOP
    // 0x2c6c0c: 0x0  nop
    ctx->pc = 0x2c6c0cu;
    // NOP
    // 0x2c6c10: 0x0  nop
    ctx->pc = 0x2c6c10u;
    // NOP
    // 0x2c6c14: 0x0  nop
    ctx->pc = 0x2c6c14u;
    // NOP
    // 0x2c6c18: 0x0  nop
    ctx->pc = 0x2c6c18u;
    // NOP
    // 0x2c6c1c: 0x0  nop
    ctx->pc = 0x2c6c1cu;
    // NOP
    // 0x2c6c20: 0x0  nop
    ctx->pc = 0x2c6c20u;
    // NOP
    // 0x2c6c24: 0x0  nop
    ctx->pc = 0x2c6c24u;
    // NOP
    // 0x2c6c28: 0x0  nop
    ctx->pc = 0x2c6c28u;
    // NOP
    // 0x2c6c2c: 0x0  nop
    ctx->pc = 0x2c6c2cu;
    // NOP
    // 0x2c6c30: 0x0  nop
    ctx->pc = 0x2c6c30u;
    // NOP
    // 0x2c6c34: 0x0  nop
    ctx->pc = 0x2c6c34u;
    // NOP
    // 0x2c6c38: 0x0  nop
    ctx->pc = 0x2c6c38u;
    // NOP
    // 0x2c6c3c: 0x0  nop
    ctx->pc = 0x2c6c3cu;
    // NOP
    // 0x2c6c40: 0x0  nop
    ctx->pc = 0x2c6c40u;
    // NOP
    // 0x2c6c44: 0x0  nop
    ctx->pc = 0x2c6c44u;
    // NOP
    // 0x2c6c48: 0x0  nop
    ctx->pc = 0x2c6c48u;
    // NOP
    // 0x2c6c4c: 0x0  nop
    ctx->pc = 0x2c6c4cu;
    // NOP
    // 0x2c6c50: 0x0  nop
    ctx->pc = 0x2c6c50u;
    // NOP
    // 0x2c6c54: 0x0  nop
    ctx->pc = 0x2c6c54u;
    // NOP
    // 0x2c6c58: 0x0  nop
    ctx->pc = 0x2c6c58u;
    // NOP
    // 0x2c6c5c: 0x0  nop
    ctx->pc = 0x2c6c5cu;
    // NOP
    // 0x2c6c60: 0x0  nop
    ctx->pc = 0x2c6c60u;
    // NOP
    // 0x2c6c64: 0x0  nop
    ctx->pc = 0x2c6c64u;
    // NOP
    // 0x2c6c68: 0x0  nop
    ctx->pc = 0x2c6c68u;
    // NOP
    // 0x2c6c6c: 0x0  nop
    ctx->pc = 0x2c6c6cu;
    // NOP
    // 0x2c6c70: 0x0  nop
    ctx->pc = 0x2c6c70u;
    // NOP
    // 0x2c6c74: 0x0  nop
    ctx->pc = 0x2c6c74u;
    // NOP
    // 0x2c6c78: 0x0  nop
    ctx->pc = 0x2c6c78u;
    // NOP
    // 0x2c6c7c: 0x0  nop
    ctx->pc = 0x2c6c7cu;
    // NOP
    // 0x2c6c80: 0x0  nop
    ctx->pc = 0x2c6c80u;
    // NOP
    // 0x2c6c84: 0x0  nop
    ctx->pc = 0x2c6c84u;
    // NOP
    // 0x2c6c88: 0x0  nop
    ctx->pc = 0x2c6c88u;
    // NOP
    // 0x2c6c8c: 0x0  nop
    ctx->pc = 0x2c6c8cu;
    // NOP
    // 0x2c6c90: 0x0  nop
    ctx->pc = 0x2c6c90u;
    // NOP
    // 0x2c6c94: 0x0  nop
    ctx->pc = 0x2c6c94u;
    // NOP
    // 0x2c6c98: 0x0  nop
    ctx->pc = 0x2c6c98u;
    // NOP
    // 0x2c6c9c: 0x0  nop
    ctx->pc = 0x2c6c9cu;
    // NOP
    // 0x2c6ca0: 0x0  nop
    ctx->pc = 0x2c6ca0u;
    // NOP
    // 0x2c6ca4: 0x0  nop
    ctx->pc = 0x2c6ca4u;
    // NOP
    // 0x2c6ca8: 0x0  nop
    ctx->pc = 0x2c6ca8u;
    // NOP
    // 0x2c6cac: 0x0  nop
    ctx->pc = 0x2c6cacu;
    // NOP
    // 0x2c6cb0: 0x0  nop
    ctx->pc = 0x2c6cb0u;
    // NOP
    // 0x2c6cb4: 0x0  nop
    ctx->pc = 0x2c6cb4u;
    // NOP
    // 0x2c6cb8: 0x0  nop
    ctx->pc = 0x2c6cb8u;
    // NOP
    // 0x2c6cbc: 0x0  nop
    ctx->pc = 0x2c6cbcu;
    // NOP
    // 0x2c6cc0: 0x0  nop
    ctx->pc = 0x2c6cc0u;
    // NOP
    // 0x2c6cc4: 0x0  nop
    ctx->pc = 0x2c6cc4u;
    // NOP
    // 0x2c6cc8: 0x0  nop
    ctx->pc = 0x2c6cc8u;
    // NOP
    // 0x2c6ccc: 0x0  nop
    ctx->pc = 0x2c6cccu;
    // NOP
    // 0x2c6cd0: 0x0  nop
    ctx->pc = 0x2c6cd0u;
    // NOP
    // 0x2c6cd4: 0x0  nop
    ctx->pc = 0x2c6cd4u;
    // NOP
    // 0x2c6cd8: 0x0  nop
    ctx->pc = 0x2c6cd8u;
    // NOP
    // 0x2c6cdc: 0x0  nop
    ctx->pc = 0x2c6cdcu;
    // NOP
    // 0x2c6ce0: 0x0  nop
    ctx->pc = 0x2c6ce0u;
    // NOP
    // 0x2c6ce4: 0x0  nop
    ctx->pc = 0x2c6ce4u;
    // NOP
    // 0x2c6ce8: 0x0  nop
    ctx->pc = 0x2c6ce8u;
    // NOP
    // 0x2c6cec: 0x0  nop
    ctx->pc = 0x2c6cecu;
    // NOP
    // 0x2c6cf0: 0x0  nop
    ctx->pc = 0x2c6cf0u;
    // NOP
    // 0x2c6cf4: 0x0  nop
    ctx->pc = 0x2c6cf4u;
    // NOP
    // 0x2c6cf8: 0x0  nop
    ctx->pc = 0x2c6cf8u;
    // NOP
    // 0x2c6cfc: 0x0  nop
    ctx->pc = 0x2c6cfcu;
    // NOP
    // 0x2c6d00: 0x0  nop
    ctx->pc = 0x2c6d00u;
    // NOP
    // 0x2c6d04: 0x0  nop
    ctx->pc = 0x2c6d04u;
    // NOP
    // 0x2c6d08: 0x0  nop
    ctx->pc = 0x2c6d08u;
    // NOP
    // 0x2c6d0c: 0x0  nop
    ctx->pc = 0x2c6d0cu;
    // NOP
    // 0x2c6d10: 0x0  nop
    ctx->pc = 0x2c6d10u;
    // NOP
    // 0x2c6d14: 0x0  nop
    ctx->pc = 0x2c6d14u;
    // NOP
    // 0x2c6d18: 0x0  nop
    ctx->pc = 0x2c6d18u;
    // NOP
    // 0x2c6d1c: 0x0  nop
    ctx->pc = 0x2c6d1cu;
    // NOP
    // 0x2c6d20: 0x0  nop
    ctx->pc = 0x2c6d20u;
    // NOP
    // 0x2c6d24: 0x0  nop
    ctx->pc = 0x2c6d24u;
    // NOP
    // 0x2c6d28: 0x0  nop
    ctx->pc = 0x2c6d28u;
    // NOP
    // 0x2c6d2c: 0x0  nop
    ctx->pc = 0x2c6d2cu;
    // NOP
    // 0x2c6d30: 0x0  nop
    ctx->pc = 0x2c6d30u;
    // NOP
    // 0x2c6d34: 0x0  nop
    ctx->pc = 0x2c6d34u;
    // NOP
    // 0x2c6d38: 0x0  nop
    ctx->pc = 0x2c6d38u;
    // NOP
    // 0x2c6d3c: 0x0  nop
    ctx->pc = 0x2c6d3cu;
    // NOP
    // 0x2c6d40: 0x0  nop
    ctx->pc = 0x2c6d40u;
    // NOP
    // 0x2c6d44: 0x0  nop
    ctx->pc = 0x2c6d44u;
    // NOP
    // 0x2c6d48: 0x0  nop
    ctx->pc = 0x2c6d48u;
    // NOP
    // 0x2c6d4c: 0x0  nop
    ctx->pc = 0x2c6d4cu;
    // NOP
    // 0x2c6d50: 0x0  nop
    ctx->pc = 0x2c6d50u;
    // NOP
    // 0x2c6d54: 0x0  nop
    ctx->pc = 0x2c6d54u;
    // NOP
    // 0x2c6d58: 0x0  nop
    ctx->pc = 0x2c6d58u;
    // NOP
    // 0x2c6d5c: 0x0  nop
    ctx->pc = 0x2c6d5cu;
    // NOP
    // 0x2c6d60: 0x0  nop
    ctx->pc = 0x2c6d60u;
    // NOP
    // 0x2c6d64: 0x0  nop
    ctx->pc = 0x2c6d64u;
    // NOP
    // 0x2c6d68: 0x0  nop
    ctx->pc = 0x2c6d68u;
    // NOP
    // 0x2c6d6c: 0x0  nop
    ctx->pc = 0x2c6d6cu;
    // NOP
    // 0x2c6d70: 0x0  nop
    ctx->pc = 0x2c6d70u;
    // NOP
    // 0x2c6d74: 0x0  nop
    ctx->pc = 0x2c6d74u;
    // NOP
    // 0x2c6d78: 0x0  nop
    ctx->pc = 0x2c6d78u;
    // NOP
    // 0x2c6d7c: 0x0  nop
    ctx->pc = 0x2c6d7cu;
    // NOP
    // 0x2c6d80: 0x0  nop
    ctx->pc = 0x2c6d80u;
    // NOP
    // 0x2c6d84: 0x0  nop
    ctx->pc = 0x2c6d84u;
    // NOP
    // 0x2c6d88: 0x0  nop
    ctx->pc = 0x2c6d88u;
    // NOP
    // 0x2c6d8c: 0x0  nop
    ctx->pc = 0x2c6d8cu;
    // NOP
    // 0x2c6d90: 0x0  nop
    ctx->pc = 0x2c6d90u;
    // NOP
    // 0x2c6d94: 0x0  nop
    ctx->pc = 0x2c6d94u;
    // NOP
    // 0x2c6d98: 0x0  nop
    ctx->pc = 0x2c6d98u;
    // NOP
    // 0x2c6d9c: 0x0  nop
    ctx->pc = 0x2c6d9cu;
    // NOP
    // 0x2c6da0: 0x0  nop
    ctx->pc = 0x2c6da0u;
    // NOP
    // 0x2c6da4: 0x0  nop
    ctx->pc = 0x2c6da4u;
    // NOP
    // 0x2c6da8: 0x0  nop
    ctx->pc = 0x2c6da8u;
    // NOP
    // 0x2c6dac: 0x0  nop
    ctx->pc = 0x2c6dacu;
    // NOP
    // 0x2c6db0: 0x0  nop
    ctx->pc = 0x2c6db0u;
    // NOP
    // 0x2c6db4: 0x0  nop
    ctx->pc = 0x2c6db4u;
    // NOP
    // 0x2c6db8: 0x0  nop
    ctx->pc = 0x2c6db8u;
    // NOP
    // 0x2c6dbc: 0x0  nop
    ctx->pc = 0x2c6dbcu;
    // NOP
    // 0x2c6dc0: 0x0  nop
    ctx->pc = 0x2c6dc0u;
    // NOP
    // 0x2c6dc4: 0x0  nop
    ctx->pc = 0x2c6dc4u;
    // NOP
    // 0x2c6dc8: 0x0  nop
    ctx->pc = 0x2c6dc8u;
    // NOP
    // 0x2c6dcc: 0x0  nop
    ctx->pc = 0x2c6dccu;
    // NOP
    // 0x2c6dd0: 0x0  nop
    ctx->pc = 0x2c6dd0u;
    // NOP
    // 0x2c6dd4: 0x0  nop
    ctx->pc = 0x2c6dd4u;
    // NOP
    // 0x2c6dd8: 0x0  nop
    ctx->pc = 0x2c6dd8u;
    // NOP
    // 0x2c6ddc: 0x0  nop
    ctx->pc = 0x2c6ddcu;
    // NOP
    // 0x2c6de0: 0x0  nop
    ctx->pc = 0x2c6de0u;
    // NOP
    // 0x2c6de4: 0x0  nop
    ctx->pc = 0x2c6de4u;
    // NOP
    // 0x2c6de8: 0x0  nop
    ctx->pc = 0x2c6de8u;
    // NOP
    // 0x2c6dec: 0x0  nop
    ctx->pc = 0x2c6decu;
    // NOP
    // 0x2c6df0: 0x0  nop
    ctx->pc = 0x2c6df0u;
    // NOP
    // 0x2c6df4: 0x0  nop
    ctx->pc = 0x2c6df4u;
    // NOP
    // 0x2c6df8: 0x0  nop
    ctx->pc = 0x2c6df8u;
    // NOP
    // 0x2c6dfc: 0x0  nop
    ctx->pc = 0x2c6dfcu;
    // NOP
    // 0x2c6e00: 0x0  nop
    ctx->pc = 0x2c6e00u;
    // NOP
    // 0x2c6e04: 0x0  nop
    ctx->pc = 0x2c6e04u;
    // NOP
    // 0x2c6e08: 0x0  nop
    ctx->pc = 0x2c6e08u;
    // NOP
    // 0x2c6e0c: 0x0  nop
    ctx->pc = 0x2c6e0cu;
    // NOP
    // 0x2c6e10: 0x0  nop
    ctx->pc = 0x2c6e10u;
    // NOP
    // 0x2c6e14: 0x0  nop
    ctx->pc = 0x2c6e14u;
    // NOP
    // 0x2c6e18: 0x0  nop
    ctx->pc = 0x2c6e18u;
    // NOP
    // 0x2c6e1c: 0x0  nop
    ctx->pc = 0x2c6e1cu;
    // NOP
    // 0x2c6e20: 0x0  nop
    ctx->pc = 0x2c6e20u;
    // NOP
    // 0x2c6e24: 0x0  nop
    ctx->pc = 0x2c6e24u;
    // NOP
    // 0x2c6e28: 0x0  nop
    ctx->pc = 0x2c6e28u;
    // NOP
    // 0x2c6e2c: 0x0  nop
    ctx->pc = 0x2c6e2cu;
    // NOP
    // 0x2c6e30: 0x0  nop
    ctx->pc = 0x2c6e30u;
    // NOP
    // 0x2c6e34: 0x0  nop
    ctx->pc = 0x2c6e34u;
    // NOP
    // 0x2c6e38: 0x0  nop
    ctx->pc = 0x2c6e38u;
    // NOP
    // 0x2c6e3c: 0x0  nop
    ctx->pc = 0x2c6e3cu;
    // NOP
    // 0x2c6e40: 0x0  nop
    ctx->pc = 0x2c6e40u;
    // NOP
    // 0x2c6e44: 0x0  nop
    ctx->pc = 0x2c6e44u;
    // NOP
    // 0x2c6e48: 0x0  nop
    ctx->pc = 0x2c6e48u;
    // NOP
    // 0x2c6e4c: 0x0  nop
    ctx->pc = 0x2c6e4cu;
    // NOP
    // 0x2c6e50: 0x0  nop
    ctx->pc = 0x2c6e50u;
    // NOP
    // 0x2c6e54: 0x0  nop
    ctx->pc = 0x2c6e54u;
    // NOP
    // 0x2c6e58: 0x0  nop
    ctx->pc = 0x2c6e58u;
    // NOP
    // 0x2c6e5c: 0x0  nop
    ctx->pc = 0x2c6e5cu;
    // NOP
    // 0x2c6e60: 0x0  nop
    ctx->pc = 0x2c6e60u;
    // NOP
    // 0x2c6e64: 0x0  nop
    ctx->pc = 0x2c6e64u;
    // NOP
    // 0x2c6e68: 0x0  nop
    ctx->pc = 0x2c6e68u;
    // NOP
    // 0x2c6e6c: 0x0  nop
    ctx->pc = 0x2c6e6cu;
    // NOP
    // 0x2c6e70: 0x0  nop
    ctx->pc = 0x2c6e70u;
    // NOP
    // 0x2c6e74: 0x0  nop
    ctx->pc = 0x2c6e74u;
    // NOP
    // 0x2c6e78: 0x0  nop
    ctx->pc = 0x2c6e78u;
    // NOP
    // 0x2c6e7c: 0x0  nop
    ctx->pc = 0x2c6e7cu;
    // NOP
    // 0x2c6e80: 0x0  nop
    ctx->pc = 0x2c6e80u;
    // NOP
    // 0x2c6e84: 0x0  nop
    ctx->pc = 0x2c6e84u;
    // NOP
    // 0x2c6e88: 0x0  nop
    ctx->pc = 0x2c6e88u;
    // NOP
    // 0x2c6e8c: 0x0  nop
    ctx->pc = 0x2c6e8cu;
    // NOP
    // 0x2c6e90: 0x0  nop
    ctx->pc = 0x2c6e90u;
    // NOP
    // 0x2c6e94: 0x0  nop
    ctx->pc = 0x2c6e94u;
    // NOP
    // 0x2c6e98: 0x0  nop
    ctx->pc = 0x2c6e98u;
    // NOP
    // 0x2c6e9c: 0x0  nop
    ctx->pc = 0x2c6e9cu;
    // NOP
    // 0x2c6ea0: 0x0  nop
    ctx->pc = 0x2c6ea0u;
    // NOP
    // 0x2c6ea4: 0x0  nop
    ctx->pc = 0x2c6ea4u;
    // NOP
    // 0x2c6ea8: 0x0  nop
    ctx->pc = 0x2c6ea8u;
    // NOP
    // 0x2c6eac: 0x0  nop
    ctx->pc = 0x2c6eacu;
    // NOP
    // 0x2c6eb0: 0x0  nop
    ctx->pc = 0x2c6eb0u;
    // NOP
    // 0x2c6eb4: 0x0  nop
    ctx->pc = 0x2c6eb4u;
    // NOP
    // 0x2c6eb8: 0x0  nop
    ctx->pc = 0x2c6eb8u;
    // NOP
    // 0x2c6ebc: 0x0  nop
    ctx->pc = 0x2c6ebcu;
    // NOP
    // 0x2c6ec0: 0x0  nop
    ctx->pc = 0x2c6ec0u;
    // NOP
    // 0x2c6ec4: 0x0  nop
    ctx->pc = 0x2c6ec4u;
    // NOP
    // 0x2c6ec8: 0x0  nop
    ctx->pc = 0x2c6ec8u;
    // NOP
    // 0x2c6ecc: 0x0  nop
    ctx->pc = 0x2c6eccu;
    // NOP
    // 0x2c6ed0: 0x0  nop
    ctx->pc = 0x2c6ed0u;
    // NOP
    // 0x2c6ed4: 0x0  nop
    ctx->pc = 0x2c6ed4u;
    // NOP
    // 0x2c6ed8: 0x0  nop
    ctx->pc = 0x2c6ed8u;
    // NOP
    // 0x2c6edc: 0x0  nop
    ctx->pc = 0x2c6edcu;
    // NOP
    // 0x2c6ee0: 0x0  nop
    ctx->pc = 0x2c6ee0u;
    // NOP
    // 0x2c6ee4: 0x0  nop
    ctx->pc = 0x2c6ee4u;
    // NOP
    // 0x2c6ee8: 0x0  nop
    ctx->pc = 0x2c6ee8u;
    // NOP
    // 0x2c6eec: 0x0  nop
    ctx->pc = 0x2c6eecu;
    // NOP
    // 0x2c6ef0: 0x0  nop
    ctx->pc = 0x2c6ef0u;
    // NOP
    // 0x2c6ef4: 0x0  nop
    ctx->pc = 0x2c6ef4u;
    // NOP
    // 0x2c6ef8: 0x0  nop
    ctx->pc = 0x2c6ef8u;
    // NOP
    // 0x2c6efc: 0x0  nop
    ctx->pc = 0x2c6efcu;
    // NOP
    // 0x2c6f00: 0x0  nop
    ctx->pc = 0x2c6f00u;
    // NOP
    // 0x2c6f04: 0x0  nop
    ctx->pc = 0x2c6f04u;
    // NOP
    // 0x2c6f08: 0x0  nop
    ctx->pc = 0x2c6f08u;
    // NOP
    // 0x2c6f0c: 0x0  nop
    ctx->pc = 0x2c6f0cu;
    // NOP
    // 0x2c6f10: 0x0  nop
    ctx->pc = 0x2c6f10u;
    // NOP
    // 0x2c6f14: 0x0  nop
    ctx->pc = 0x2c6f14u;
    // NOP
    // 0x2c6f18: 0x0  nop
    ctx->pc = 0x2c6f18u;
    // NOP
    // 0x2c6f1c: 0x0  nop
    ctx->pc = 0x2c6f1cu;
    // NOP
    // 0x2c6f20: 0x0  nop
    ctx->pc = 0x2c6f20u;
    // NOP
    // 0x2c6f24: 0x0  nop
    ctx->pc = 0x2c6f24u;
    // NOP
    // 0x2c6f28: 0x0  nop
    ctx->pc = 0x2c6f28u;
    // NOP
    // 0x2c6f2c: 0x0  nop
    ctx->pc = 0x2c6f2cu;
    // NOP
    // 0x2c6f30: 0x0  nop
    ctx->pc = 0x2c6f30u;
    // NOP
    // 0x2c6f34: 0x0  nop
    ctx->pc = 0x2c6f34u;
    // NOP
    // 0x2c6f38: 0x0  nop
    ctx->pc = 0x2c6f38u;
    // NOP
    // 0x2c6f3c: 0x0  nop
    ctx->pc = 0x2c6f3cu;
    // NOP
    // 0x2c6f40: 0x0  nop
    ctx->pc = 0x2c6f40u;
    // NOP
    // 0x2c6f44: 0x0  nop
    ctx->pc = 0x2c6f44u;
    // NOP
    // 0x2c6f48: 0x0  nop
    ctx->pc = 0x2c6f48u;
    // NOP
    // 0x2c6f4c: 0x0  nop
    ctx->pc = 0x2c6f4cu;
    // NOP
    // 0x2c6f50: 0x0  nop
    ctx->pc = 0x2c6f50u;
    // NOP
    // 0x2c6f54: 0x0  nop
    ctx->pc = 0x2c6f54u;
    // NOP
    // 0x2c6f58: 0x0  nop
    ctx->pc = 0x2c6f58u;
    // NOP
    // 0x2c6f5c: 0x0  nop
    ctx->pc = 0x2c6f5cu;
    // NOP
    // 0x2c6f60: 0x0  nop
    ctx->pc = 0x2c6f60u;
    // NOP
    // 0x2c6f64: 0x0  nop
    ctx->pc = 0x2c6f64u;
    // NOP
    // 0x2c6f68: 0x0  nop
    ctx->pc = 0x2c6f68u;
    // NOP
    // 0x2c6f6c: 0x0  nop
    ctx->pc = 0x2c6f6cu;
    // NOP
    // 0x2c6f70: 0x0  nop
    ctx->pc = 0x2c6f70u;
    // NOP
    // 0x2c6f74: 0x0  nop
    ctx->pc = 0x2c6f74u;
    // NOP
    // 0x2c6f78: 0x0  nop
    ctx->pc = 0x2c6f78u;
    // NOP
    // 0x2c6f7c: 0x0  nop
    ctx->pc = 0x2c6f7cu;
    // NOP
    // 0x2c6f80: 0x0  nop
    ctx->pc = 0x2c6f80u;
    // NOP
    // 0x2c6f84: 0x0  nop
    ctx->pc = 0x2c6f84u;
    // NOP
    // 0x2c6f88: 0x0  nop
    ctx->pc = 0x2c6f88u;
    // NOP
    // 0x2c6f8c: 0x0  nop
    ctx->pc = 0x2c6f8cu;
    // NOP
    // 0x2c6f90: 0x0  nop
    ctx->pc = 0x2c6f90u;
    // NOP
    // 0x2c6f94: 0x0  nop
    ctx->pc = 0x2c6f94u;
    // NOP
    // 0x2c6f98: 0x0  nop
    ctx->pc = 0x2c6f98u;
    // NOP
    // 0x2c6f9c: 0x0  nop
    ctx->pc = 0x2c6f9cu;
    // NOP
    // 0x2c6fa0: 0x0  nop
    ctx->pc = 0x2c6fa0u;
    // NOP
    // 0x2c6fa4: 0x0  nop
    ctx->pc = 0x2c6fa4u;
    // NOP
    // 0x2c6fa8: 0x0  nop
    ctx->pc = 0x2c6fa8u;
    // NOP
    // 0x2c6fac: 0x0  nop
    ctx->pc = 0x2c6facu;
    // NOP
    // 0x2c6fb0: 0x0  nop
    ctx->pc = 0x2c6fb0u;
    // NOP
    // 0x2c6fb4: 0x0  nop
    ctx->pc = 0x2c6fb4u;
    // NOP
    // 0x2c6fb8: 0x0  nop
    ctx->pc = 0x2c6fb8u;
    // NOP
    // 0x2c6fbc: 0x0  nop
    ctx->pc = 0x2c6fbcu;
    // NOP
    // 0x2c6fc0: 0x0  nop
    ctx->pc = 0x2c6fc0u;
    // NOP
    // 0x2c6fc4: 0x0  nop
    ctx->pc = 0x2c6fc4u;
    // NOP
    // 0x2c6fc8: 0x0  nop
    ctx->pc = 0x2c6fc8u;
    // NOP
    // 0x2c6fcc: 0x0  nop
    ctx->pc = 0x2c6fccu;
    // NOP
    // 0x2c6fd0: 0x0  nop
    ctx->pc = 0x2c6fd0u;
    // NOP
    // 0x2c6fd4: 0x0  nop
    ctx->pc = 0x2c6fd4u;
    // NOP
    // 0x2c6fd8: 0x0  nop
    ctx->pc = 0x2c6fd8u;
    // NOP
    // 0x2c6fdc: 0x0  nop
    ctx->pc = 0x2c6fdcu;
    // NOP
    // 0x2c6fe0: 0x0  nop
    ctx->pc = 0x2c6fe0u;
    // NOP
    // 0x2c6fe4: 0x0  nop
    ctx->pc = 0x2c6fe4u;
    // NOP
    // 0x2c6fe8: 0x0  nop
    ctx->pc = 0x2c6fe8u;
    // NOP
    // 0x2c6fec: 0x0  nop
    ctx->pc = 0x2c6fecu;
    // NOP
    // 0x2c6ff0: 0x0  nop
    ctx->pc = 0x2c6ff0u;
    // NOP
    // 0x2c6ff4: 0x0  nop
    ctx->pc = 0x2c6ff4u;
    // NOP
    // 0x2c6ff8: 0x0  nop
    ctx->pc = 0x2c6ff8u;
    // NOP
    // 0x2c6ffc: 0x0  nop
    ctx->pc = 0x2c6ffcu;
    // NOP
    // 0x2c7000: 0x0  nop
    ctx->pc = 0x2c7000u;
    // NOP
    // 0x2c7004: 0x0  nop
    ctx->pc = 0x2c7004u;
    // NOP
    // 0x2c7008: 0x0  nop
    ctx->pc = 0x2c7008u;
    // NOP
    // 0x2c700c: 0x0  nop
    ctx->pc = 0x2c700cu;
    // NOP
    // 0x2c7010: 0x0  nop
    ctx->pc = 0x2c7010u;
    // NOP
    // 0x2c7014: 0x0  nop
    ctx->pc = 0x2c7014u;
    // NOP
    // 0x2c7018: 0x0  nop
    ctx->pc = 0x2c7018u;
    // NOP
    // 0x2c701c: 0x0  nop
    ctx->pc = 0x2c701cu;
    // NOP
    // 0x2c7020: 0x0  nop
    ctx->pc = 0x2c7020u;
    // NOP
    // 0x2c7024: 0x0  nop
    ctx->pc = 0x2c7024u;
    // NOP
    // 0x2c7028: 0x0  nop
    ctx->pc = 0x2c7028u;
    // NOP
    // 0x2c702c: 0x0  nop
    ctx->pc = 0x2c702cu;
    // NOP
    // 0x2c7030: 0x0  nop
    ctx->pc = 0x2c7030u;
    // NOP
    // 0x2c7034: 0x0  nop
    ctx->pc = 0x2c7034u;
    // NOP
    // 0x2c7038: 0x0  nop
    ctx->pc = 0x2c7038u;
    // NOP
    // 0x2c703c: 0x0  nop
    ctx->pc = 0x2c703cu;
    // NOP
    // 0x2c7040: 0x0  nop
    ctx->pc = 0x2c7040u;
    // NOP
    // 0x2c7044: 0x0  nop
    ctx->pc = 0x2c7044u;
    // NOP
    // 0x2c7048: 0x0  nop
    ctx->pc = 0x2c7048u;
    // NOP
    // 0x2c704c: 0x0  nop
    ctx->pc = 0x2c704cu;
    // NOP
    // 0x2c7050: 0x0  nop
    ctx->pc = 0x2c7050u;
    // NOP
    // 0x2c7054: 0x0  nop
    ctx->pc = 0x2c7054u;
    // NOP
    // 0x2c7058: 0x0  nop
    ctx->pc = 0x2c7058u;
    // NOP
    // 0x2c705c: 0x0  nop
    ctx->pc = 0x2c705cu;
    // NOP
    // 0x2c7060: 0x0  nop
    ctx->pc = 0x2c7060u;
    // NOP
    // 0x2c7064: 0x0  nop
    ctx->pc = 0x2c7064u;
    // NOP
    // 0x2c7068: 0x0  nop
    ctx->pc = 0x2c7068u;
    // NOP
    // 0x2c706c: 0x0  nop
    ctx->pc = 0x2c706cu;
    // NOP
    // 0x2c7070: 0x0  nop
    ctx->pc = 0x2c7070u;
    // NOP
    // 0x2c7074: 0x0  nop
    ctx->pc = 0x2c7074u;
    // NOP
    // 0x2c7078: 0x0  nop
    ctx->pc = 0x2c7078u;
    // NOP
    // 0x2c707c: 0x0  nop
    ctx->pc = 0x2c707cu;
    // NOP
    // 0x2c7080: 0x0  nop
    ctx->pc = 0x2c7080u;
    // NOP
    // 0x2c7084: 0x0  nop
    ctx->pc = 0x2c7084u;
    // NOP
    // 0x2c7088: 0x0  nop
    ctx->pc = 0x2c7088u;
    // NOP
    // 0x2c708c: 0x0  nop
    ctx->pc = 0x2c708cu;
    // NOP
    // 0x2c7090: 0x0  nop
    ctx->pc = 0x2c7090u;
    // NOP
    // 0x2c7094: 0x0  nop
    ctx->pc = 0x2c7094u;
    // NOP
    // 0x2c7098: 0x0  nop
    ctx->pc = 0x2c7098u;
    // NOP
    // 0x2c709c: 0x0  nop
    ctx->pc = 0x2c709cu;
    // NOP
    // 0x2c70a0: 0x0  nop
    ctx->pc = 0x2c70a0u;
    // NOP
    // 0x2c70a4: 0x0  nop
    ctx->pc = 0x2c70a4u;
    // NOP
    // 0x2c70a8: 0x0  nop
    ctx->pc = 0x2c70a8u;
    // NOP
    // 0x2c70ac: 0x0  nop
    ctx->pc = 0x2c70acu;
    // NOP
    // 0x2c70b0: 0x0  nop
    ctx->pc = 0x2c70b0u;
    // NOP
    // 0x2c70b4: 0x0  nop
    ctx->pc = 0x2c70b4u;
    // NOP
    // 0x2c70b8: 0x0  nop
    ctx->pc = 0x2c70b8u;
    // NOP
    // 0x2c70bc: 0x0  nop
    ctx->pc = 0x2c70bcu;
    // NOP
    // 0x2c70c0: 0x0  nop
    ctx->pc = 0x2c70c0u;
    // NOP
    // 0x2c70c4: 0x0  nop
    ctx->pc = 0x2c70c4u;
    // NOP
    // 0x2c70c8: 0x0  nop
    ctx->pc = 0x2c70c8u;
    // NOP
    // 0x2c70cc: 0x0  nop
    ctx->pc = 0x2c70ccu;
    // NOP
    // 0x2c70d0: 0x0  nop
    ctx->pc = 0x2c70d0u;
    // NOP
    // 0x2c70d4: 0x0  nop
    ctx->pc = 0x2c70d4u;
    // NOP
    // 0x2c70d8: 0x0  nop
    ctx->pc = 0x2c70d8u;
    // NOP
    // 0x2c70dc: 0x0  nop
    ctx->pc = 0x2c70dcu;
    // NOP
    // 0x2c70e0: 0x0  nop
    ctx->pc = 0x2c70e0u;
    // NOP
    // 0x2c70e4: 0x0  nop
    ctx->pc = 0x2c70e4u;
    // NOP
    // 0x2c70e8: 0x0  nop
    ctx->pc = 0x2c70e8u;
    // NOP
    // 0x2c70ec: 0x0  nop
    ctx->pc = 0x2c70ecu;
    // NOP
    // 0x2c70f0: 0x0  nop
    ctx->pc = 0x2c70f0u;
    // NOP
    // 0x2c70f4: 0x0  nop
    ctx->pc = 0x2c70f4u;
    // NOP
    // 0x2c70f8: 0x0  nop
    ctx->pc = 0x2c70f8u;
    // NOP
    // 0x2c70fc: 0x0  nop
    ctx->pc = 0x2c70fcu;
    // NOP
    // 0x2c7100: 0x0  nop
    ctx->pc = 0x2c7100u;
    // NOP
    // 0x2c7104: 0x0  nop
    ctx->pc = 0x2c7104u;
    // NOP
    // 0x2c7108: 0x0  nop
    ctx->pc = 0x2c7108u;
    // NOP
    // 0x2c710c: 0x0  nop
    ctx->pc = 0x2c710cu;
    // NOP
    // 0x2c7110: 0x0  nop
    ctx->pc = 0x2c7110u;
    // NOP
    // 0x2c7114: 0x0  nop
    ctx->pc = 0x2c7114u;
    // NOP
    // 0x2c7118: 0x0  nop
    ctx->pc = 0x2c7118u;
    // NOP
    // 0x2c711c: 0x0  nop
    ctx->pc = 0x2c711cu;
    // NOP
    // 0x2c7120: 0x0  nop
    ctx->pc = 0x2c7120u;
    // NOP
    // 0x2c7124: 0x0  nop
    ctx->pc = 0x2c7124u;
    // NOP
    // 0x2c7128: 0x0  nop
    ctx->pc = 0x2c7128u;
    // NOP
    // 0x2c712c: 0x0  nop
    ctx->pc = 0x2c712cu;
    // NOP
    // 0x2c7130: 0x0  nop
    ctx->pc = 0x2c7130u;
    // NOP
    // 0x2c7134: 0x0  nop
    ctx->pc = 0x2c7134u;
    // NOP
    // 0x2c7138: 0x0  nop
    ctx->pc = 0x2c7138u;
    // NOP
    // 0x2c713c: 0x0  nop
    ctx->pc = 0x2c713cu;
    // NOP
    // 0x2c7140: 0x0  nop
    ctx->pc = 0x2c7140u;
    // NOP
    // 0x2c7144: 0x0  nop
    ctx->pc = 0x2c7144u;
    // NOP
    // 0x2c7148: 0x0  nop
    ctx->pc = 0x2c7148u;
    // NOP
    // 0x2c714c: 0x0  nop
    ctx->pc = 0x2c714cu;
    // NOP
    // 0x2c7150: 0x0  nop
    ctx->pc = 0x2c7150u;
    // NOP
    // 0x2c7154: 0x0  nop
    ctx->pc = 0x2c7154u;
    // NOP
    // 0x2c7158: 0x0  nop
    ctx->pc = 0x2c7158u;
    // NOP
    // 0x2c715c: 0x0  nop
    ctx->pc = 0x2c715cu;
    // NOP
    // 0x2c7160: 0x0  nop
    ctx->pc = 0x2c7160u;
    // NOP
    // 0x2c7164: 0x0  nop
    ctx->pc = 0x2c7164u;
    // NOP
    // 0x2c7168: 0x0  nop
    ctx->pc = 0x2c7168u;
    // NOP
    // 0x2c716c: 0x0  nop
    ctx->pc = 0x2c716cu;
    // NOP
    // 0x2c7170: 0x0  nop
    ctx->pc = 0x2c7170u;
    // NOP
    // 0x2c7174: 0x0  nop
    ctx->pc = 0x2c7174u;
    // NOP
    // 0x2c7178: 0x0  nop
    ctx->pc = 0x2c7178u;
    // NOP
    // 0x2c717c: 0x0  nop
    ctx->pc = 0x2c717cu;
    // NOP
    // 0x2c7180: 0x0  nop
    ctx->pc = 0x2c7180u;
    // NOP
    // 0x2c7184: 0x0  nop
    ctx->pc = 0x2c7184u;
    // NOP
    // 0x2c7188: 0x0  nop
    ctx->pc = 0x2c7188u;
    // NOP
    // 0x2c718c: 0x0  nop
    ctx->pc = 0x2c718cu;
    // NOP
    // 0x2c7190: 0x0  nop
    ctx->pc = 0x2c7190u;
    // NOP
    // 0x2c7194: 0x0  nop
    ctx->pc = 0x2c7194u;
    // NOP
    // 0x2c7198: 0x0  nop
    ctx->pc = 0x2c7198u;
    // NOP
    // 0x2c719c: 0x0  nop
    ctx->pc = 0x2c719cu;
    // NOP
    // 0x2c71a0: 0x0  nop
    ctx->pc = 0x2c71a0u;
    // NOP
    // 0x2c71a4: 0x0  nop
    ctx->pc = 0x2c71a4u;
    // NOP
    // 0x2c71a8: 0x0  nop
    ctx->pc = 0x2c71a8u;
    // NOP
    // 0x2c71ac: 0x0  nop
    ctx->pc = 0x2c71acu;
    // NOP
    // 0x2c71b0: 0x0  nop
    ctx->pc = 0x2c71b0u;
    // NOP
    // 0x2c71b4: 0x0  nop
    ctx->pc = 0x2c71b4u;
    // NOP
    // 0x2c71b8: 0x0  nop
    ctx->pc = 0x2c71b8u;
    // NOP
    // 0x2c71bc: 0x0  nop
    ctx->pc = 0x2c71bcu;
    // NOP
    // 0x2c71c0: 0x0  nop
    ctx->pc = 0x2c71c0u;
    // NOP
    // 0x2c71c4: 0x0  nop
    ctx->pc = 0x2c71c4u;
    // NOP
    // 0x2c71c8: 0x0  nop
    ctx->pc = 0x2c71c8u;
    // NOP
    // 0x2c71cc: 0x0  nop
    ctx->pc = 0x2c71ccu;
    // NOP
    // 0x2c71d0: 0x0  nop
    ctx->pc = 0x2c71d0u;
    // NOP
    // 0x2c71d4: 0x0  nop
    ctx->pc = 0x2c71d4u;
    // NOP
    // 0x2c71d8: 0x0  nop
    ctx->pc = 0x2c71d8u;
    // NOP
    // 0x2c71dc: 0x0  nop
    ctx->pc = 0x2c71dcu;
    // NOP
    // 0x2c71e0: 0x0  nop
    ctx->pc = 0x2c71e0u;
    // NOP
    // 0x2c71e4: 0x0  nop
    ctx->pc = 0x2c71e4u;
    // NOP
    // 0x2c71e8: 0x0  nop
    ctx->pc = 0x2c71e8u;
    // NOP
    // 0x2c71ec: 0x0  nop
    ctx->pc = 0x2c71ecu;
    // NOP
    // 0x2c71f0: 0x0  nop
    ctx->pc = 0x2c71f0u;
    // NOP
    // 0x2c71f4: 0x0  nop
    ctx->pc = 0x2c71f4u;
    // NOP
    // 0x2c71f8: 0x0  nop
    ctx->pc = 0x2c71f8u;
    // NOP
    // 0x2c71fc: 0x0  nop
    ctx->pc = 0x2c71fcu;
    // NOP
    // 0x2c7200: 0x0  nop
    ctx->pc = 0x2c7200u;
    // NOP
    // 0x2c7204: 0x0  nop
    ctx->pc = 0x2c7204u;
    // NOP
    // 0x2c7208: 0x0  nop
    ctx->pc = 0x2c7208u;
    // NOP
    // 0x2c720c: 0x0  nop
    ctx->pc = 0x2c720cu;
    // NOP
    // 0x2c7210: 0x0  nop
    ctx->pc = 0x2c7210u;
    // NOP
    // 0x2c7214: 0x0  nop
    ctx->pc = 0x2c7214u;
    // NOP
    // 0x2c7218: 0x0  nop
    ctx->pc = 0x2c7218u;
    // NOP
    // 0x2c721c: 0x0  nop
    ctx->pc = 0x2c721cu;
    // NOP
    // 0x2c7220: 0x0  nop
    ctx->pc = 0x2c7220u;
    // NOP
    // 0x2c7224: 0x0  nop
    ctx->pc = 0x2c7224u;
    // NOP
    // 0x2c7228: 0x0  nop
    ctx->pc = 0x2c7228u;
    // NOP
    // 0x2c722c: 0x0  nop
    ctx->pc = 0x2c722cu;
    // NOP
    // 0x2c7230: 0x0  nop
    ctx->pc = 0x2c7230u;
    // NOP
    // 0x2c7234: 0x0  nop
    ctx->pc = 0x2c7234u;
    // NOP
    // 0x2c7238: 0x0  nop
    ctx->pc = 0x2c7238u;
    // NOP
    // 0x2c723c: 0x0  nop
    ctx->pc = 0x2c723cu;
    // NOP
    // 0x2c7240: 0x0  nop
    ctx->pc = 0x2c7240u;
    // NOP
    // 0x2c7244: 0x0  nop
    ctx->pc = 0x2c7244u;
    // NOP
    // 0x2c7248: 0x0  nop
    ctx->pc = 0x2c7248u;
    // NOP
    // 0x2c724c: 0x0  nop
    ctx->pc = 0x2c724cu;
    // NOP
    // 0x2c7250: 0x0  nop
    ctx->pc = 0x2c7250u;
    // NOP
    // 0x2c7254: 0x0  nop
    ctx->pc = 0x2c7254u;
    // NOP
    // 0x2c7258: 0x0  nop
    ctx->pc = 0x2c7258u;
    // NOP
    // 0x2c725c: 0x0  nop
    ctx->pc = 0x2c725cu;
    // NOP
    // 0x2c7260: 0x0  nop
    ctx->pc = 0x2c7260u;
    // NOP
    // 0x2c7264: 0x0  nop
    ctx->pc = 0x2c7264u;
    // NOP
    // 0x2c7268: 0x0  nop
    ctx->pc = 0x2c7268u;
    // NOP
    // 0x2c726c: 0x0  nop
    ctx->pc = 0x2c726cu;
    // NOP
    // 0x2c7270: 0x0  nop
    ctx->pc = 0x2c7270u;
    // NOP
    // 0x2c7274: 0x0  nop
    ctx->pc = 0x2c7274u;
    // NOP
    // 0x2c7278: 0x0  nop
    ctx->pc = 0x2c7278u;
    // NOP
    // 0x2c727c: 0x0  nop
    ctx->pc = 0x2c727cu;
    // NOP
    // 0x2c7280: 0x0  nop
    ctx->pc = 0x2c7280u;
    // NOP
    // 0x2c7284: 0x0  nop
    ctx->pc = 0x2c7284u;
    // NOP
    // 0x2c7288: 0x0  nop
    ctx->pc = 0x2c7288u;
    // NOP
    // 0x2c728c: 0x0  nop
    ctx->pc = 0x2c728cu;
    // NOP
    // 0x2c7290: 0x0  nop
    ctx->pc = 0x2c7290u;
    // NOP
    // 0x2c7294: 0x0  nop
    ctx->pc = 0x2c7294u;
    // NOP
    // 0x2c7298: 0x0  nop
    ctx->pc = 0x2c7298u;
    // NOP
    // 0x2c729c: 0x0  nop
    ctx->pc = 0x2c729cu;
    // NOP
    // 0x2c72a0: 0x0  nop
    ctx->pc = 0x2c72a0u;
    // NOP
    // 0x2c72a4: 0x0  nop
    ctx->pc = 0x2c72a4u;
    // NOP
    // 0x2c72a8: 0x0  nop
    ctx->pc = 0x2c72a8u;
    // NOP
    // 0x2c72ac: 0x0  nop
    ctx->pc = 0x2c72acu;
    // NOP
    // 0x2c72b0: 0x0  nop
    ctx->pc = 0x2c72b0u;
    // NOP
    // 0x2c72b4: 0x0  nop
    ctx->pc = 0x2c72b4u;
    // NOP
    // 0x2c72b8: 0x0  nop
    ctx->pc = 0x2c72b8u;
    // NOP
    // 0x2c72bc: 0x0  nop
    ctx->pc = 0x2c72bcu;
    // NOP
    // 0x2c72c0: 0x0  nop
    ctx->pc = 0x2c72c0u;
    // NOP
    // 0x2c72c4: 0x0  nop
    ctx->pc = 0x2c72c4u;
    // NOP
    // 0x2c72c8: 0x0  nop
    ctx->pc = 0x2c72c8u;
    // NOP
    // 0x2c72cc: 0x0  nop
    ctx->pc = 0x2c72ccu;
    // NOP
    // 0x2c72d0: 0x0  nop
    ctx->pc = 0x2c72d0u;
    // NOP
    // 0x2c72d4: 0x0  nop
    ctx->pc = 0x2c72d4u;
    // NOP
    // 0x2c72d8: 0x0  nop
    ctx->pc = 0x2c72d8u;
    // NOP
    // 0x2c72dc: 0x0  nop
    ctx->pc = 0x2c72dcu;
    // NOP
    // 0x2c72e0: 0x0  nop
    ctx->pc = 0x2c72e0u;
    // NOP
    // 0x2c72e4: 0x0  nop
    ctx->pc = 0x2c72e4u;
    // NOP
    // 0x2c72e8: 0x0  nop
    ctx->pc = 0x2c72e8u;
    // NOP
    // 0x2c72ec: 0x0  nop
    ctx->pc = 0x2c72ecu;
    // NOP
    // 0x2c72f0: 0x0  nop
    ctx->pc = 0x2c72f0u;
    // NOP
    // 0x2c72f4: 0x0  nop
    ctx->pc = 0x2c72f4u;
    // NOP
    // 0x2c72f8: 0x0  nop
    ctx->pc = 0x2c72f8u;
    // NOP
    // 0x2c72fc: 0x0  nop
    ctx->pc = 0x2c72fcu;
    // NOP
    ctx->pc = 0x2c7300u;
}


// Function: sub_002C7300
// Address: 0x2c7300 - 0x2c73c0
void sub_002C7300_0x2c7300(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C7300_0x2c7300");
#endif

    ctx->pc = 0x2c7300u;

    // 0x2c7300: 0x0  nop
    ctx->pc = 0x2c7300u;
    // NOP
    // 0x2c7304: 0x0  nop
    ctx->pc = 0x2c7304u;
    // NOP
    // 0x2c7308: 0x0  nop
    ctx->pc = 0x2c7308u;
    // NOP
    // 0x2c730c: 0x0  nop
    ctx->pc = 0x2c730cu;
    // NOP
    // 0x2c7310: 0x0  nop
    ctx->pc = 0x2c7310u;
    // NOP
    // 0x2c7314: 0x0  nop
    ctx->pc = 0x2c7314u;
    // NOP
    // 0x2c7318: 0x0  nop
    ctx->pc = 0x2c7318u;
    // NOP
    // 0x2c731c: 0x0  nop
    ctx->pc = 0x2c731cu;
    // NOP
    // 0x2c7320: 0x0  nop
    ctx->pc = 0x2c7320u;
    // NOP
    // 0x2c7324: 0x0  nop
    ctx->pc = 0x2c7324u;
    // NOP
    // 0x2c7328: 0x0  nop
    ctx->pc = 0x2c7328u;
    // NOP
    // 0x2c732c: 0x0  nop
    ctx->pc = 0x2c732cu;
    // NOP
    // 0x2c7330: 0x0  nop
    ctx->pc = 0x2c7330u;
    // NOP
    // 0x2c7334: 0x0  nop
    ctx->pc = 0x2c7334u;
    // NOP
    // 0x2c7338: 0x0  nop
    ctx->pc = 0x2c7338u;
    // NOP
    // 0x2c733c: 0x0  nop
    ctx->pc = 0x2c733cu;
    // NOP
    // 0x2c7340: 0x0  nop
    ctx->pc = 0x2c7340u;
    // NOP
    // 0x2c7344: 0x0  nop
    ctx->pc = 0x2c7344u;
    // NOP
    // 0x2c7348: 0x0  nop
    ctx->pc = 0x2c7348u;
    // NOP
    // 0x2c734c: 0x0  nop
    ctx->pc = 0x2c734cu;
    // NOP
    // 0x2c7350: 0x0  nop
    ctx->pc = 0x2c7350u;
    // NOP
    // 0x2c7354: 0x0  nop
    ctx->pc = 0x2c7354u;
    // NOP
    // 0x2c7358: 0x0  nop
    ctx->pc = 0x2c7358u;
    // NOP
    // 0x2c735c: 0x0  nop
    ctx->pc = 0x2c735cu;
    // NOP
    // 0x2c7360: 0x0  nop
    ctx->pc = 0x2c7360u;
    // NOP
    // 0x2c7364: 0x0  nop
    ctx->pc = 0x2c7364u;
    // NOP
    // 0x2c7368: 0x0  nop
    ctx->pc = 0x2c7368u;
    // NOP
    // 0x2c736c: 0x0  nop
    ctx->pc = 0x2c736cu;
    // NOP
    // 0x2c7370: 0x0  nop
    ctx->pc = 0x2c7370u;
    // NOP
    // 0x2c7374: 0x0  nop
    ctx->pc = 0x2c7374u;
    // NOP
    // 0x2c7378: 0x0  nop
    ctx->pc = 0x2c7378u;
    // NOP
    // 0x2c737c: 0x0  nop
    ctx->pc = 0x2c737cu;
    // NOP
    // 0x2c7380: 0x0  nop
    ctx->pc = 0x2c7380u;
    // NOP
    // 0x2c7384: 0x0  nop
    ctx->pc = 0x2c7384u;
    // NOP
    // 0x2c7388: 0x0  nop
    ctx->pc = 0x2c7388u;
    // NOP
    // 0x2c738c: 0x0  nop
    ctx->pc = 0x2c738cu;
    // NOP
    // 0x2c7390: 0x0  nop
    ctx->pc = 0x2c7390u;
    // NOP
    // 0x2c7394: 0x0  nop
    ctx->pc = 0x2c7394u;
    // NOP
    // 0x2c7398: 0x0  nop
    ctx->pc = 0x2c7398u;
    // NOP
    // 0x2c739c: 0x0  nop
    ctx->pc = 0x2c739cu;
    // NOP
    // 0x2c73a0: 0x0  nop
    ctx->pc = 0x2c73a0u;
    // NOP
    // 0x2c73a4: 0x0  nop
    ctx->pc = 0x2c73a4u;
    // NOP
    // 0x2c73a8: 0x0  nop
    ctx->pc = 0x2c73a8u;
    // NOP
    // 0x2c73ac: 0x0  nop
    ctx->pc = 0x2c73acu;
    // NOP
    // 0x2c73b0: 0x0  nop
    ctx->pc = 0x2c73b0u;
    // NOP
    // 0x2c73b4: 0x0  nop
    ctx->pc = 0x2c73b4u;
    // NOP
    // 0x2c73b8: 0x0  nop
    ctx->pc = 0x2c73b8u;
    // NOP
    // 0x2c73bc: 0x0  nop
    ctx->pc = 0x2c73bcu;
    // NOP
    ctx->pc = 0x2c73c0u;
}


// Function: sub_002C73C0
// Address: 0x2c73c0 - 0x2c73d0
void sub_002C73C0_0x2c73c0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C73C0_0x2c73c0");
#endif

    ctx->pc = 0x2c73c0u;

    // 0x2c73c0: 0x0  nop
    ctx->pc = 0x2c73c0u;
    // NOP
    // 0x2c73c4: 0x0  nop
    ctx->pc = 0x2c73c4u;
    // NOP
    // 0x2c73c8: 0x0  nop
    ctx->pc = 0x2c73c8u;
    // NOP
    // 0x2c73cc: 0x0  nop
    ctx->pc = 0x2c73ccu;
    // NOP
    ctx->pc = 0x2c73d0u;
}


// Function: sub_002C73D0
// Address: 0x2c73d0 - 0x2c7400
void sub_002C73D0_0x2c73d0(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C73D0_0x2c73d0");
#endif

    ctx->pc = 0x2c73d0u;

    // 0x2c73d0: 0x0  nop
    ctx->pc = 0x2c73d0u;
    // NOP
    // 0x2c73d4: 0x0  nop
    ctx->pc = 0x2c73d4u;
    // NOP
    // 0x2c73d8: 0x0  nop
    ctx->pc = 0x2c73d8u;
    // NOP
    // 0x2c73dc: 0x0  nop
    ctx->pc = 0x2c73dcu;
    // NOP
    // 0x2c73e0: 0x0  nop
    ctx->pc = 0x2c73e0u;
    // NOP
    // 0x2c73e4: 0x0  nop
    ctx->pc = 0x2c73e4u;
    // NOP
    // 0x2c73e8: 0x0  nop
    ctx->pc = 0x2c73e8u;
    // NOP
    // 0x2c73ec: 0x0  nop
    ctx->pc = 0x2c73ecu;
    // NOP
    // 0x2c73f0: 0x0  nop
    ctx->pc = 0x2c73f0u;
    // NOP
    // 0x2c73f4: 0x0  nop
    ctx->pc = 0x2c73f4u;
    // NOP
    // 0x2c73f8: 0x0  nop
    ctx->pc = 0x2c73f8u;
    // NOP
    // 0x2c73fc: 0x0  nop
    ctx->pc = 0x2c73fcu;
    // NOP
    ctx->pc = 0x2c7400u;
}


// Function: sub_002C7400
// Address: 0x2c7400 - 0x2c7840
void sub_002C7400_0x2c7400(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C7400_0x2c7400");
#endif

    ctx->pc = 0x2c7400u;

    // 0x2c7400: 0x0  nop
    ctx->pc = 0x2c7400u;
    // NOP
    // 0x2c7404: 0x0  nop
    ctx->pc = 0x2c7404u;
    // NOP
    // 0x2c7408: 0x0  nop
    ctx->pc = 0x2c7408u;
    // NOP
    // 0x2c740c: 0x0  nop
    ctx->pc = 0x2c740cu;
    // NOP
    // 0x2c7410: 0x0  nop
    ctx->pc = 0x2c7410u;
    // NOP
    // 0x2c7414: 0x0  nop
    ctx->pc = 0x2c7414u;
    // NOP
    // 0x2c7418: 0x0  nop
    ctx->pc = 0x2c7418u;
    // NOP
    // 0x2c741c: 0x0  nop
    ctx->pc = 0x2c741cu;
    // NOP
    // 0x2c7420: 0x0  nop
    ctx->pc = 0x2c7420u;
    // NOP
    // 0x2c7424: 0x0  nop
    ctx->pc = 0x2c7424u;
    // NOP
    // 0x2c7428: 0x0  nop
    ctx->pc = 0x2c7428u;
    // NOP
    // 0x2c742c: 0x0  nop
    ctx->pc = 0x2c742cu;
    // NOP
    // 0x2c7430: 0x0  nop
    ctx->pc = 0x2c7430u;
    // NOP
    // 0x2c7434: 0x0  nop
    ctx->pc = 0x2c7434u;
    // NOP
    // 0x2c7438: 0x0  nop
    ctx->pc = 0x2c7438u;
    // NOP
    // 0x2c743c: 0x0  nop
    ctx->pc = 0x2c743cu;
    // NOP
    // 0x2c7440: 0x0  nop
    ctx->pc = 0x2c7440u;
    // NOP
    // 0x2c7444: 0x0  nop
    ctx->pc = 0x2c7444u;
    // NOP
    // 0x2c7448: 0x0  nop
    ctx->pc = 0x2c7448u;
    // NOP
    // 0x2c744c: 0x0  nop
    ctx->pc = 0x2c744cu;
    // NOP
    // 0x2c7450: 0x0  nop
    ctx->pc = 0x2c7450u;
    // NOP
    // 0x2c7454: 0x0  nop
    ctx->pc = 0x2c7454u;
    // NOP
    // 0x2c7458: 0x0  nop
    ctx->pc = 0x2c7458u;
    // NOP
    // 0x2c745c: 0x0  nop
    ctx->pc = 0x2c745cu;
    // NOP
    // 0x2c7460: 0x0  nop
    ctx->pc = 0x2c7460u;
    // NOP
    // 0x2c7464: 0x0  nop
    ctx->pc = 0x2c7464u;
    // NOP
    // 0x2c7468: 0x0  nop
    ctx->pc = 0x2c7468u;
    // NOP
    // 0x2c746c: 0x0  nop
    ctx->pc = 0x2c746cu;
    // NOP
    // 0x2c7470: 0x0  nop
    ctx->pc = 0x2c7470u;
    // NOP
    // 0x2c7474: 0x0  nop
    ctx->pc = 0x2c7474u;
    // NOP
    // 0x2c7478: 0x0  nop
    ctx->pc = 0x2c7478u;
    // NOP
    // 0x2c747c: 0x0  nop
    ctx->pc = 0x2c747cu;
    // NOP
    // 0x2c7480: 0x0  nop
    ctx->pc = 0x2c7480u;
    // NOP
    // 0x2c7484: 0x0  nop
    ctx->pc = 0x2c7484u;
    // NOP
    // 0x2c7488: 0x0  nop
    ctx->pc = 0x2c7488u;
    // NOP
    // 0x2c748c: 0x0  nop
    ctx->pc = 0x2c748cu;
    // NOP
    // 0x2c7490: 0x0  nop
    ctx->pc = 0x2c7490u;
    // NOP
    // 0x2c7494: 0x0  nop
    ctx->pc = 0x2c7494u;
    // NOP
    // 0x2c7498: 0x0  nop
    ctx->pc = 0x2c7498u;
    // NOP
    // 0x2c749c: 0x0  nop
    ctx->pc = 0x2c749cu;
    // NOP
    // 0x2c74a0: 0x0  nop
    ctx->pc = 0x2c74a0u;
    // NOP
    // 0x2c74a4: 0x0  nop
    ctx->pc = 0x2c74a4u;
    // NOP
    // 0x2c74a8: 0x0  nop
    ctx->pc = 0x2c74a8u;
    // NOP
    // 0x2c74ac: 0x0  nop
    ctx->pc = 0x2c74acu;
    // NOP
    // 0x2c74b0: 0x0  nop
    ctx->pc = 0x2c74b0u;
    // NOP
    // 0x2c74b4: 0x0  nop
    ctx->pc = 0x2c74b4u;
    // NOP
    // 0x2c74b8: 0x0  nop
    ctx->pc = 0x2c74b8u;
    // NOP
    // 0x2c74bc: 0x0  nop
    ctx->pc = 0x2c74bcu;
    // NOP
    // 0x2c74c0: 0x0  nop
    ctx->pc = 0x2c74c0u;
    // NOP
    // 0x2c74c4: 0x0  nop
    ctx->pc = 0x2c74c4u;
    // NOP
    // 0x2c74c8: 0x0  nop
    ctx->pc = 0x2c74c8u;
    // NOP
    // 0x2c74cc: 0x0  nop
    ctx->pc = 0x2c74ccu;
    // NOP
    // 0x2c74d0: 0x0  nop
    ctx->pc = 0x2c74d0u;
    // NOP
    // 0x2c74d4: 0x0  nop
    ctx->pc = 0x2c74d4u;
    // NOP
    // 0x2c74d8: 0x0  nop
    ctx->pc = 0x2c74d8u;
    // NOP
    // 0x2c74dc: 0x0  nop
    ctx->pc = 0x2c74dcu;
    // NOP
    // 0x2c74e0: 0x0  nop
    ctx->pc = 0x2c74e0u;
    // NOP
    // 0x2c74e4: 0x0  nop
    ctx->pc = 0x2c74e4u;
    // NOP
    // 0x2c74e8: 0x0  nop
    ctx->pc = 0x2c74e8u;
    // NOP
    // 0x2c74ec: 0x0  nop
    ctx->pc = 0x2c74ecu;
    // NOP
    // 0x2c74f0: 0x0  nop
    ctx->pc = 0x2c74f0u;
    // NOP
    // 0x2c74f4: 0x0  nop
    ctx->pc = 0x2c74f4u;
    // NOP
    // 0x2c74f8: 0x0  nop
    ctx->pc = 0x2c74f8u;
    // NOP
    // 0x2c74fc: 0x0  nop
    ctx->pc = 0x2c74fcu;
    // NOP
    // 0x2c7500: 0x0  nop
    ctx->pc = 0x2c7500u;
    // NOP
    // 0x2c7504: 0x0  nop
    ctx->pc = 0x2c7504u;
    // NOP
    // 0x2c7508: 0x0  nop
    ctx->pc = 0x2c7508u;
    // NOP
    // 0x2c750c: 0x0  nop
    ctx->pc = 0x2c750cu;
    // NOP
    // 0x2c7510: 0x0  nop
    ctx->pc = 0x2c7510u;
    // NOP
    // 0x2c7514: 0x0  nop
    ctx->pc = 0x2c7514u;
    // NOP
    // 0x2c7518: 0x0  nop
    ctx->pc = 0x2c7518u;
    // NOP
    // 0x2c751c: 0x0  nop
    ctx->pc = 0x2c751cu;
    // NOP
    // 0x2c7520: 0x0  nop
    ctx->pc = 0x2c7520u;
    // NOP
    // 0x2c7524: 0x0  nop
    ctx->pc = 0x2c7524u;
    // NOP
    // 0x2c7528: 0x0  nop
    ctx->pc = 0x2c7528u;
    // NOP
    // 0x2c752c: 0x0  nop
    ctx->pc = 0x2c752cu;
    // NOP
    // 0x2c7530: 0x0  nop
    ctx->pc = 0x2c7530u;
    // NOP
    // 0x2c7534: 0x0  nop
    ctx->pc = 0x2c7534u;
    // NOP
    // 0x2c7538: 0x0  nop
    ctx->pc = 0x2c7538u;
    // NOP
    // 0x2c753c: 0x0  nop
    ctx->pc = 0x2c753cu;
    // NOP
    // 0x2c7540: 0x0  nop
    ctx->pc = 0x2c7540u;
    // NOP
    // 0x2c7544: 0x0  nop
    ctx->pc = 0x2c7544u;
    // NOP
    // 0x2c7548: 0x0  nop
    ctx->pc = 0x2c7548u;
    // NOP
    // 0x2c754c: 0x0  nop
    ctx->pc = 0x2c754cu;
    // NOP
    // 0x2c7550: 0x0  nop
    ctx->pc = 0x2c7550u;
    // NOP
    // 0x2c7554: 0x0  nop
    ctx->pc = 0x2c7554u;
    // NOP
    // 0x2c7558: 0x0  nop
    ctx->pc = 0x2c7558u;
    // NOP
    // 0x2c755c: 0x0  nop
    ctx->pc = 0x2c755cu;
    // NOP
    // 0x2c7560: 0x0  nop
    ctx->pc = 0x2c7560u;
    // NOP
    // 0x2c7564: 0x0  nop
    ctx->pc = 0x2c7564u;
    // NOP
    // 0x2c7568: 0x0  nop
    ctx->pc = 0x2c7568u;
    // NOP
    // 0x2c756c: 0x0  nop
    ctx->pc = 0x2c756cu;
    // NOP
    // 0x2c7570: 0x0  nop
    ctx->pc = 0x2c7570u;
    // NOP
    // 0x2c7574: 0x0  nop
    ctx->pc = 0x2c7574u;
    // NOP
    // 0x2c7578: 0x0  nop
    ctx->pc = 0x2c7578u;
    // NOP
    // 0x2c757c: 0x0  nop
    ctx->pc = 0x2c757cu;
    // NOP
    // 0x2c7580: 0x0  nop
    ctx->pc = 0x2c7580u;
    // NOP
    // 0x2c7584: 0x0  nop
    ctx->pc = 0x2c7584u;
    // NOP
    // 0x2c7588: 0x0  nop
    ctx->pc = 0x2c7588u;
    // NOP
    // 0x2c758c: 0x0  nop
    ctx->pc = 0x2c758cu;
    // NOP
    // 0x2c7590: 0x0  nop
    ctx->pc = 0x2c7590u;
    // NOP
    // 0x2c7594: 0x0  nop
    ctx->pc = 0x2c7594u;
    // NOP
    // 0x2c7598: 0x0  nop
    ctx->pc = 0x2c7598u;
    // NOP
    // 0x2c759c: 0x0  nop
    ctx->pc = 0x2c759cu;
    // NOP
    // 0x2c75a0: 0x0  nop
    ctx->pc = 0x2c75a0u;
    // NOP
    // 0x2c75a4: 0x0  nop
    ctx->pc = 0x2c75a4u;
    // NOP
    // 0x2c75a8: 0x0  nop
    ctx->pc = 0x2c75a8u;
    // NOP
    // 0x2c75ac: 0x0  nop
    ctx->pc = 0x2c75acu;
    // NOP
    // 0x2c75b0: 0x0  nop
    ctx->pc = 0x2c75b0u;
    // NOP
    // 0x2c75b4: 0x0  nop
    ctx->pc = 0x2c75b4u;
    // NOP
    // 0x2c75b8: 0x0  nop
    ctx->pc = 0x2c75b8u;
    // NOP
    // 0x2c75bc: 0x0  nop
    ctx->pc = 0x2c75bcu;
    // NOP
    // 0x2c75c0: 0x0  nop
    ctx->pc = 0x2c75c0u;
    // NOP
    // 0x2c75c4: 0x0  nop
    ctx->pc = 0x2c75c4u;
    // NOP
    // 0x2c75c8: 0x0  nop
    ctx->pc = 0x2c75c8u;
    // NOP
    // 0x2c75cc: 0x0  nop
    ctx->pc = 0x2c75ccu;
    // NOP
    // 0x2c75d0: 0x0  nop
    ctx->pc = 0x2c75d0u;
    // NOP
    // 0x2c75d4: 0x0  nop
    ctx->pc = 0x2c75d4u;
    // NOP
    // 0x2c75d8: 0x0  nop
    ctx->pc = 0x2c75d8u;
    // NOP
    // 0x2c75dc: 0x0  nop
    ctx->pc = 0x2c75dcu;
    // NOP
    // 0x2c75e0: 0x0  nop
    ctx->pc = 0x2c75e0u;
    // NOP
    // 0x2c75e4: 0x0  nop
    ctx->pc = 0x2c75e4u;
    // NOP
    // 0x2c75e8: 0x0  nop
    ctx->pc = 0x2c75e8u;
    // NOP
    // 0x2c75ec: 0x0  nop
    ctx->pc = 0x2c75ecu;
    // NOP
    // 0x2c75f0: 0x0  nop
    ctx->pc = 0x2c75f0u;
    // NOP
    // 0x2c75f4: 0x0  nop
    ctx->pc = 0x2c75f4u;
    // NOP
    // 0x2c75f8: 0x0  nop
    ctx->pc = 0x2c75f8u;
    // NOP
    // 0x2c75fc: 0x0  nop
    ctx->pc = 0x2c75fcu;
    // NOP
    // 0x2c7600: 0x0  nop
    ctx->pc = 0x2c7600u;
    // NOP
    // 0x2c7604: 0x0  nop
    ctx->pc = 0x2c7604u;
    // NOP
    // 0x2c7608: 0x0  nop
    ctx->pc = 0x2c7608u;
    // NOP
    // 0x2c760c: 0x0  nop
    ctx->pc = 0x2c760cu;
    // NOP
    // 0x2c7610: 0x0  nop
    ctx->pc = 0x2c7610u;
    // NOP
    // 0x2c7614: 0x0  nop
    ctx->pc = 0x2c7614u;
    // NOP
    // 0x2c7618: 0x0  nop
    ctx->pc = 0x2c7618u;
    // NOP
    // 0x2c761c: 0x0  nop
    ctx->pc = 0x2c761cu;
    // NOP
    // 0x2c7620: 0x0  nop
    ctx->pc = 0x2c7620u;
    // NOP
    // 0x2c7624: 0x0  nop
    ctx->pc = 0x2c7624u;
    // NOP
    // 0x2c7628: 0x0  nop
    ctx->pc = 0x2c7628u;
    // NOP
    // 0x2c762c: 0x0  nop
    ctx->pc = 0x2c762cu;
    // NOP
    // 0x2c7630: 0x0  nop
    ctx->pc = 0x2c7630u;
    // NOP
    // 0x2c7634: 0x0  nop
    ctx->pc = 0x2c7634u;
    // NOP
    // 0x2c7638: 0x0  nop
    ctx->pc = 0x2c7638u;
    // NOP
    // 0x2c763c: 0x0  nop
    ctx->pc = 0x2c763cu;
    // NOP
    // 0x2c7640: 0x0  nop
    ctx->pc = 0x2c7640u;
    // NOP
    // 0x2c7644: 0x0  nop
    ctx->pc = 0x2c7644u;
    // NOP
    // 0x2c7648: 0x0  nop
    ctx->pc = 0x2c7648u;
    // NOP
    // 0x2c764c: 0x0  nop
    ctx->pc = 0x2c764cu;
    // NOP
    // 0x2c7650: 0x0  nop
    ctx->pc = 0x2c7650u;
    // NOP
    // 0x2c7654: 0x0  nop
    ctx->pc = 0x2c7654u;
    // NOP
    // 0x2c7658: 0x0  nop
    ctx->pc = 0x2c7658u;
    // NOP
    // 0x2c765c: 0x0  nop
    ctx->pc = 0x2c765cu;
    // NOP
    // 0x2c7660: 0x0  nop
    ctx->pc = 0x2c7660u;
    // NOP
    // 0x2c7664: 0x0  nop
    ctx->pc = 0x2c7664u;
    // NOP
    // 0x2c7668: 0x0  nop
    ctx->pc = 0x2c7668u;
    // NOP
    // 0x2c766c: 0x0  nop
    ctx->pc = 0x2c766cu;
    // NOP
    // 0x2c7670: 0x0  nop
    ctx->pc = 0x2c7670u;
    // NOP
    // 0x2c7674: 0x0  nop
    ctx->pc = 0x2c7674u;
    // NOP
    // 0x2c7678: 0x0  nop
    ctx->pc = 0x2c7678u;
    // NOP
    // 0x2c767c: 0x0  nop
    ctx->pc = 0x2c767cu;
    // NOP
    // 0x2c7680: 0x0  nop
    ctx->pc = 0x2c7680u;
    // NOP
    // 0x2c7684: 0x0  nop
    ctx->pc = 0x2c7684u;
    // NOP
    // 0x2c7688: 0x0  nop
    ctx->pc = 0x2c7688u;
    // NOP
    // 0x2c768c: 0x0  nop
    ctx->pc = 0x2c768cu;
    // NOP
    // 0x2c7690: 0x0  nop
    ctx->pc = 0x2c7690u;
    // NOP
    // 0x2c7694: 0x0  nop
    ctx->pc = 0x2c7694u;
    // NOP
    // 0x2c7698: 0x0  nop
    ctx->pc = 0x2c7698u;
    // NOP
    // 0x2c769c: 0x0  nop
    ctx->pc = 0x2c769cu;
    // NOP
    // 0x2c76a0: 0x0  nop
    ctx->pc = 0x2c76a0u;
    // NOP
    // 0x2c76a4: 0x0  nop
    ctx->pc = 0x2c76a4u;
    // NOP
    // 0x2c76a8: 0x0  nop
    ctx->pc = 0x2c76a8u;
    // NOP
    // 0x2c76ac: 0x0  nop
    ctx->pc = 0x2c76acu;
    // NOP
    // 0x2c76b0: 0x0  nop
    ctx->pc = 0x2c76b0u;
    // NOP
    // 0x2c76b4: 0x0  nop
    ctx->pc = 0x2c76b4u;
    // NOP
    // 0x2c76b8: 0x0  nop
    ctx->pc = 0x2c76b8u;
    // NOP
    // 0x2c76bc: 0x0  nop
    ctx->pc = 0x2c76bcu;
    // NOP
    // 0x2c76c0: 0x0  nop
    ctx->pc = 0x2c76c0u;
    // NOP
    // 0x2c76c4: 0x0  nop
    ctx->pc = 0x2c76c4u;
    // NOP
    // 0x2c76c8: 0x0  nop
    ctx->pc = 0x2c76c8u;
    // NOP
    // 0x2c76cc: 0x0  nop
    ctx->pc = 0x2c76ccu;
    // NOP
    // 0x2c76d0: 0x0  nop
    ctx->pc = 0x2c76d0u;
    // NOP
    // 0x2c76d4: 0x0  nop
    ctx->pc = 0x2c76d4u;
    // NOP
    // 0x2c76d8: 0x0  nop
    ctx->pc = 0x2c76d8u;
    // NOP
    // 0x2c76dc: 0x0  nop
    ctx->pc = 0x2c76dcu;
    // NOP
    // 0x2c76e0: 0x0  nop
    ctx->pc = 0x2c76e0u;
    // NOP
    // 0x2c76e4: 0x0  nop
    ctx->pc = 0x2c76e4u;
    // NOP
    // 0x2c76e8: 0x0  nop
    ctx->pc = 0x2c76e8u;
    // NOP
    // 0x2c76ec: 0x0  nop
    ctx->pc = 0x2c76ecu;
    // NOP
    // 0x2c76f0: 0x0  nop
    ctx->pc = 0x2c76f0u;
    // NOP
    // 0x2c76f4: 0x0  nop
    ctx->pc = 0x2c76f4u;
    // NOP
    // 0x2c76f8: 0x0  nop
    ctx->pc = 0x2c76f8u;
    // NOP
    // 0x2c76fc: 0x0  nop
    ctx->pc = 0x2c76fcu;
    // NOP
    // 0x2c7700: 0x0  nop
    ctx->pc = 0x2c7700u;
    // NOP
    // 0x2c7704: 0x0  nop
    ctx->pc = 0x2c7704u;
    // NOP
    // 0x2c7708: 0x0  nop
    ctx->pc = 0x2c7708u;
    // NOP
    // 0x2c770c: 0x0  nop
    ctx->pc = 0x2c770cu;
    // NOP
    // 0x2c7710: 0x0  nop
    ctx->pc = 0x2c7710u;
    // NOP
    // 0x2c7714: 0x0  nop
    ctx->pc = 0x2c7714u;
    // NOP
    // 0x2c7718: 0x0  nop
    ctx->pc = 0x2c7718u;
    // NOP
    // 0x2c771c: 0x0  nop
    ctx->pc = 0x2c771cu;
    // NOP
    // 0x2c7720: 0x0  nop
    ctx->pc = 0x2c7720u;
    // NOP
    // 0x2c7724: 0x0  nop
    ctx->pc = 0x2c7724u;
    // NOP
    // 0x2c7728: 0x0  nop
    ctx->pc = 0x2c7728u;
    // NOP
    // 0x2c772c: 0x0  nop
    ctx->pc = 0x2c772cu;
    // NOP
    // 0x2c7730: 0x0  nop
    ctx->pc = 0x2c7730u;
    // NOP
    // 0x2c7734: 0x0  nop
    ctx->pc = 0x2c7734u;
    // NOP
    // 0x2c7738: 0x0  nop
    ctx->pc = 0x2c7738u;
    // NOP
    // 0x2c773c: 0x0  nop
    ctx->pc = 0x2c773cu;
    // NOP
    // 0x2c7740: 0x0  nop
    ctx->pc = 0x2c7740u;
    // NOP
    // 0x2c7744: 0x0  nop
    ctx->pc = 0x2c7744u;
    // NOP
    // 0x2c7748: 0x0  nop
    ctx->pc = 0x2c7748u;
    // NOP
    // 0x2c774c: 0x0  nop
    ctx->pc = 0x2c774cu;
    // NOP
    // 0x2c7750: 0x0  nop
    ctx->pc = 0x2c7750u;
    // NOP
    // 0x2c7754: 0x0  nop
    ctx->pc = 0x2c7754u;
    // NOP
    // 0x2c7758: 0x0  nop
    ctx->pc = 0x2c7758u;
    // NOP
    // 0x2c775c: 0x0  nop
    ctx->pc = 0x2c775cu;
    // NOP
    // 0x2c7760: 0x0  nop
    ctx->pc = 0x2c7760u;
    // NOP
    // 0x2c7764: 0x0  nop
    ctx->pc = 0x2c7764u;
    // NOP
    // 0x2c7768: 0x0  nop
    ctx->pc = 0x2c7768u;
    // NOP
    // 0x2c776c: 0x0  nop
    ctx->pc = 0x2c776cu;
    // NOP
    // 0x2c7770: 0x0  nop
    ctx->pc = 0x2c7770u;
    // NOP
    // 0x2c7774: 0x0  nop
    ctx->pc = 0x2c7774u;
    // NOP
    // 0x2c7778: 0x0  nop
    ctx->pc = 0x2c7778u;
    // NOP
    // 0x2c777c: 0x0  nop
    ctx->pc = 0x2c777cu;
    // NOP
    // 0x2c7780: 0x0  nop
    ctx->pc = 0x2c7780u;
    // NOP
    // 0x2c7784: 0x0  nop
    ctx->pc = 0x2c7784u;
    // NOP
    // 0x2c7788: 0x0  nop
    ctx->pc = 0x2c7788u;
    // NOP
    // 0x2c778c: 0x0  nop
    ctx->pc = 0x2c778cu;
    // NOP
    // 0x2c7790: 0x0  nop
    ctx->pc = 0x2c7790u;
    // NOP
    // 0x2c7794: 0x0  nop
    ctx->pc = 0x2c7794u;
    // NOP
    // 0x2c7798: 0x0  nop
    ctx->pc = 0x2c7798u;
    // NOP
    // 0x2c779c: 0x0  nop
    ctx->pc = 0x2c779cu;
    // NOP
    // 0x2c77a0: 0x0  nop
    ctx->pc = 0x2c77a0u;
    // NOP
    // 0x2c77a4: 0x0  nop
    ctx->pc = 0x2c77a4u;
    // NOP
    // 0x2c77a8: 0x0  nop
    ctx->pc = 0x2c77a8u;
    // NOP
    // 0x2c77ac: 0x0  nop
    ctx->pc = 0x2c77acu;
    // NOP
    // 0x2c77b0: 0x0  nop
    ctx->pc = 0x2c77b0u;
    // NOP
    // 0x2c77b4: 0x0  nop
    ctx->pc = 0x2c77b4u;
    // NOP
    // 0x2c77b8: 0x0  nop
    ctx->pc = 0x2c77b8u;
    // NOP
    // 0x2c77bc: 0x0  nop
    ctx->pc = 0x2c77bcu;
    // NOP
    // 0x2c77c0: 0x0  nop
    ctx->pc = 0x2c77c0u;
    // NOP
    // 0x2c77c4: 0x0  nop
    ctx->pc = 0x2c77c4u;
    // NOP
    // 0x2c77c8: 0x0  nop
    ctx->pc = 0x2c77c8u;
    // NOP
    // 0x2c77cc: 0x0  nop
    ctx->pc = 0x2c77ccu;
    // NOP
    // 0x2c77d0: 0x0  nop
    ctx->pc = 0x2c77d0u;
    // NOP
    // 0x2c77d4: 0x0  nop
    ctx->pc = 0x2c77d4u;
    // NOP
    // 0x2c77d8: 0x0  nop
    ctx->pc = 0x2c77d8u;
    // NOP
    // 0x2c77dc: 0x0  nop
    ctx->pc = 0x2c77dcu;
    // NOP
    // 0x2c77e0: 0x0  nop
    ctx->pc = 0x2c77e0u;
    // NOP
    // 0x2c77e4: 0x0  nop
    ctx->pc = 0x2c77e4u;
    // NOP
    // 0x2c77e8: 0x0  nop
    ctx->pc = 0x2c77e8u;
    // NOP
    // 0x2c77ec: 0x0  nop
    ctx->pc = 0x2c77ecu;
    // NOP
    // 0x2c77f0: 0x0  nop
    ctx->pc = 0x2c77f0u;
    // NOP
    // 0x2c77f4: 0x0  nop
    ctx->pc = 0x2c77f4u;
    // NOP
    // 0x2c77f8: 0x0  nop
    ctx->pc = 0x2c77f8u;
    // NOP
    // 0x2c77fc: 0x0  nop
    ctx->pc = 0x2c77fcu;
    // NOP
    // 0x2c7800: 0x0  nop
    ctx->pc = 0x2c7800u;
    // NOP
    // 0x2c7804: 0x0  nop
    ctx->pc = 0x2c7804u;
    // NOP
    // 0x2c7808: 0x0  nop
    ctx->pc = 0x2c7808u;
    // NOP
    // 0x2c780c: 0x0  nop
    ctx->pc = 0x2c780cu;
    // NOP
    // 0x2c7810: 0x0  nop
    ctx->pc = 0x2c7810u;
    // NOP
    // 0x2c7814: 0x0  nop
    ctx->pc = 0x2c7814u;
    // NOP
    // 0x2c7818: 0x0  nop
    ctx->pc = 0x2c7818u;
    // NOP
    // 0x2c781c: 0x0  nop
    ctx->pc = 0x2c781cu;
    // NOP
    // 0x2c7820: 0x0  nop
    ctx->pc = 0x2c7820u;
    // NOP
    // 0x2c7824: 0x0  nop
    ctx->pc = 0x2c7824u;
    // NOP
    // 0x2c7828: 0x0  nop
    ctx->pc = 0x2c7828u;
    // NOP
    // 0x2c782c: 0x0  nop
    ctx->pc = 0x2c782cu;
    // NOP
    // 0x2c7830: 0x0  nop
    ctx->pc = 0x2c7830u;
    // NOP
    // 0x2c7834: 0x0  nop
    ctx->pc = 0x2c7834u;
    // NOP
    // 0x2c7838: 0x0  nop
    ctx->pc = 0x2c7838u;
    // NOP
    // 0x2c783c: 0x0  nop
    ctx->pc = 0x2c783cu;
    // NOP
    ctx->pc = 0x2c7840u;
}


// Function: sub_002C7840
// Address: 0x2c7840 - 0x2c7c80
void sub_002C7840_0x2c7840(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C7840_0x2c7840");
#endif

    ctx->pc = 0x2c7840u;

    // 0x2c7840: 0x0  nop
    ctx->pc = 0x2c7840u;
    // NOP
    // 0x2c7844: 0x0  nop
    ctx->pc = 0x2c7844u;
    // NOP
    // 0x2c7848: 0x0  nop
    ctx->pc = 0x2c7848u;
    // NOP
    // 0x2c784c: 0x0  nop
    ctx->pc = 0x2c784cu;
    // NOP
    // 0x2c7850: 0x0  nop
    ctx->pc = 0x2c7850u;
    // NOP
    // 0x2c7854: 0x0  nop
    ctx->pc = 0x2c7854u;
    // NOP
    // 0x2c7858: 0x0  nop
    ctx->pc = 0x2c7858u;
    // NOP
    // 0x2c785c: 0x0  nop
    ctx->pc = 0x2c785cu;
    // NOP
    // 0x2c7860: 0x0  nop
    ctx->pc = 0x2c7860u;
    // NOP
    // 0x2c7864: 0x0  nop
    ctx->pc = 0x2c7864u;
    // NOP
    // 0x2c7868: 0x0  nop
    ctx->pc = 0x2c7868u;
    // NOP
    // 0x2c786c: 0x0  nop
    ctx->pc = 0x2c786cu;
    // NOP
    // 0x2c7870: 0x0  nop
    ctx->pc = 0x2c7870u;
    // NOP
    // 0x2c7874: 0x0  nop
    ctx->pc = 0x2c7874u;
    // NOP
    // 0x2c7878: 0x0  nop
    ctx->pc = 0x2c7878u;
    // NOP
    // 0x2c787c: 0x0  nop
    ctx->pc = 0x2c787cu;
    // NOP
    // 0x2c7880: 0x0  nop
    ctx->pc = 0x2c7880u;
    // NOP
    // 0x2c7884: 0x0  nop
    ctx->pc = 0x2c7884u;
    // NOP
    // 0x2c7888: 0x0  nop
    ctx->pc = 0x2c7888u;
    // NOP
    // 0x2c788c: 0x0  nop
    ctx->pc = 0x2c788cu;
    // NOP
    // 0x2c7890: 0x0  nop
    ctx->pc = 0x2c7890u;
    // NOP
    // 0x2c7894: 0x0  nop
    ctx->pc = 0x2c7894u;
    // NOP
    // 0x2c7898: 0x0  nop
    ctx->pc = 0x2c7898u;
    // NOP
    // 0x2c789c: 0x0  nop
    ctx->pc = 0x2c789cu;
    // NOP
    // 0x2c78a0: 0x0  nop
    ctx->pc = 0x2c78a0u;
    // NOP
    // 0x2c78a4: 0x0  nop
    ctx->pc = 0x2c78a4u;
    // NOP
    // 0x2c78a8: 0x0  nop
    ctx->pc = 0x2c78a8u;
    // NOP
    // 0x2c78ac: 0x0  nop
    ctx->pc = 0x2c78acu;
    // NOP
    // 0x2c78b0: 0x0  nop
    ctx->pc = 0x2c78b0u;
    // NOP
    // 0x2c78b4: 0x0  nop
    ctx->pc = 0x2c78b4u;
    // NOP
    // 0x2c78b8: 0x0  nop
    ctx->pc = 0x2c78b8u;
    // NOP
    // 0x2c78bc: 0x0  nop
    ctx->pc = 0x2c78bcu;
    // NOP
    // 0x2c78c0: 0x0  nop
    ctx->pc = 0x2c78c0u;
    // NOP
    // 0x2c78c4: 0x0  nop
    ctx->pc = 0x2c78c4u;
    // NOP
    // 0x2c78c8: 0x0  nop
    ctx->pc = 0x2c78c8u;
    // NOP
    // 0x2c78cc: 0x0  nop
    ctx->pc = 0x2c78ccu;
    // NOP
    // 0x2c78d0: 0x0  nop
    ctx->pc = 0x2c78d0u;
    // NOP
    // 0x2c78d4: 0x0  nop
    ctx->pc = 0x2c78d4u;
    // NOP
    // 0x2c78d8: 0x0  nop
    ctx->pc = 0x2c78d8u;
    // NOP
    // 0x2c78dc: 0x0  nop
    ctx->pc = 0x2c78dcu;
    // NOP
    // 0x2c78e0: 0x0  nop
    ctx->pc = 0x2c78e0u;
    // NOP
    // 0x2c78e4: 0x0  nop
    ctx->pc = 0x2c78e4u;
    // NOP
    // 0x2c78e8: 0x0  nop
    ctx->pc = 0x2c78e8u;
    // NOP
    // 0x2c78ec: 0x0  nop
    ctx->pc = 0x2c78ecu;
    // NOP
    // 0x2c78f0: 0x0  nop
    ctx->pc = 0x2c78f0u;
    // NOP
    // 0x2c78f4: 0x0  nop
    ctx->pc = 0x2c78f4u;
    // NOP
    // 0x2c78f8: 0x0  nop
    ctx->pc = 0x2c78f8u;
    // NOP
    // 0x2c78fc: 0x0  nop
    ctx->pc = 0x2c78fcu;
    // NOP
    // 0x2c7900: 0x0  nop
    ctx->pc = 0x2c7900u;
    // NOP
    // 0x2c7904: 0x0  nop
    ctx->pc = 0x2c7904u;
    // NOP
    // 0x2c7908: 0x0  nop
    ctx->pc = 0x2c7908u;
    // NOP
    // 0x2c790c: 0x0  nop
    ctx->pc = 0x2c790cu;
    // NOP
    // 0x2c7910: 0x0  nop
    ctx->pc = 0x2c7910u;
    // NOP
    // 0x2c7914: 0x0  nop
    ctx->pc = 0x2c7914u;
    // NOP
    // 0x2c7918: 0x0  nop
    ctx->pc = 0x2c7918u;
    // NOP
    // 0x2c791c: 0x0  nop
    ctx->pc = 0x2c791cu;
    // NOP
    // 0x2c7920: 0x0  nop
    ctx->pc = 0x2c7920u;
    // NOP
    // 0x2c7924: 0x0  nop
    ctx->pc = 0x2c7924u;
    // NOP
    // 0x2c7928: 0x0  nop
    ctx->pc = 0x2c7928u;
    // NOP
    // 0x2c792c: 0x0  nop
    ctx->pc = 0x2c792cu;
    // NOP
    // 0x2c7930: 0x0  nop
    ctx->pc = 0x2c7930u;
    // NOP
    // 0x2c7934: 0x0  nop
    ctx->pc = 0x2c7934u;
    // NOP
    // 0x2c7938: 0x0  nop
    ctx->pc = 0x2c7938u;
    // NOP
    // 0x2c793c: 0x0  nop
    ctx->pc = 0x2c793cu;
    // NOP
    // 0x2c7940: 0x0  nop
    ctx->pc = 0x2c7940u;
    // NOP
    // 0x2c7944: 0x0  nop
    ctx->pc = 0x2c7944u;
    // NOP
    // 0x2c7948: 0x0  nop
    ctx->pc = 0x2c7948u;
    // NOP
    // 0x2c794c: 0x0  nop
    ctx->pc = 0x2c794cu;
    // NOP
    // 0x2c7950: 0x0  nop
    ctx->pc = 0x2c7950u;
    // NOP
    // 0x2c7954: 0x0  nop
    ctx->pc = 0x2c7954u;
    // NOP
    // 0x2c7958: 0x0  nop
    ctx->pc = 0x2c7958u;
    // NOP
    // 0x2c795c: 0x0  nop
    ctx->pc = 0x2c795cu;
    // NOP
    // 0x2c7960: 0x0  nop
    ctx->pc = 0x2c7960u;
    // NOP
    // 0x2c7964: 0x0  nop
    ctx->pc = 0x2c7964u;
    // NOP
    // 0x2c7968: 0x0  nop
    ctx->pc = 0x2c7968u;
    // NOP
    // 0x2c796c: 0x0  nop
    ctx->pc = 0x2c796cu;
    // NOP
    // 0x2c7970: 0x0  nop
    ctx->pc = 0x2c7970u;
    // NOP
    // 0x2c7974: 0x0  nop
    ctx->pc = 0x2c7974u;
    // NOP
    // 0x2c7978: 0x0  nop
    ctx->pc = 0x2c7978u;
    // NOP
    // 0x2c797c: 0x0  nop
    ctx->pc = 0x2c797cu;
    // NOP
    // 0x2c7980: 0x0  nop
    ctx->pc = 0x2c7980u;
    // NOP
    // 0x2c7984: 0x0  nop
    ctx->pc = 0x2c7984u;
    // NOP
    // 0x2c7988: 0x0  nop
    ctx->pc = 0x2c7988u;
    // NOP
    // 0x2c798c: 0x0  nop
    ctx->pc = 0x2c798cu;
    // NOP
    // 0x2c7990: 0x0  nop
    ctx->pc = 0x2c7990u;
    // NOP
    // 0x2c7994: 0x0  nop
    ctx->pc = 0x2c7994u;
    // NOP
    // 0x2c7998: 0x0  nop
    ctx->pc = 0x2c7998u;
    // NOP
    // 0x2c799c: 0x0  nop
    ctx->pc = 0x2c799cu;
    // NOP
    // 0x2c79a0: 0x0  nop
    ctx->pc = 0x2c79a0u;
    // NOP
    // 0x2c79a4: 0x0  nop
    ctx->pc = 0x2c79a4u;
    // NOP
    // 0x2c79a8: 0x0  nop
    ctx->pc = 0x2c79a8u;
    // NOP
    // 0x2c79ac: 0x0  nop
    ctx->pc = 0x2c79acu;
    // NOP
    // 0x2c79b0: 0x0  nop
    ctx->pc = 0x2c79b0u;
    // NOP
    // 0x2c79b4: 0x0  nop
    ctx->pc = 0x2c79b4u;
    // NOP
    // 0x2c79b8: 0x0  nop
    ctx->pc = 0x2c79b8u;
    // NOP
    // 0x2c79bc: 0x0  nop
    ctx->pc = 0x2c79bcu;
    // NOP
    // 0x2c79c0: 0x0  nop
    ctx->pc = 0x2c79c0u;
    // NOP
    // 0x2c79c4: 0x0  nop
    ctx->pc = 0x2c79c4u;
    // NOP
    // 0x2c79c8: 0x0  nop
    ctx->pc = 0x2c79c8u;
    // NOP
    // 0x2c79cc: 0x0  nop
    ctx->pc = 0x2c79ccu;
    // NOP
    // 0x2c79d0: 0x0  nop
    ctx->pc = 0x2c79d0u;
    // NOP
    // 0x2c79d4: 0x0  nop
    ctx->pc = 0x2c79d4u;
    // NOP
    // 0x2c79d8: 0x0  nop
    ctx->pc = 0x2c79d8u;
    // NOP
    // 0x2c79dc: 0x0  nop
    ctx->pc = 0x2c79dcu;
    // NOP
    // 0x2c79e0: 0x0  nop
    ctx->pc = 0x2c79e0u;
    // NOP
    // 0x2c79e4: 0x0  nop
    ctx->pc = 0x2c79e4u;
    // NOP
    // 0x2c79e8: 0x0  nop
    ctx->pc = 0x2c79e8u;
    // NOP
    // 0x2c79ec: 0x0  nop
    ctx->pc = 0x2c79ecu;
    // NOP
    // 0x2c79f0: 0x0  nop
    ctx->pc = 0x2c79f0u;
    // NOP
    // 0x2c79f4: 0x0  nop
    ctx->pc = 0x2c79f4u;
    // NOP
    // 0x2c79f8: 0x0  nop
    ctx->pc = 0x2c79f8u;
    // NOP
    // 0x2c79fc: 0x0  nop
    ctx->pc = 0x2c79fcu;
    // NOP
    // 0x2c7a00: 0x0  nop
    ctx->pc = 0x2c7a00u;
    // NOP
    // 0x2c7a04: 0x0  nop
    ctx->pc = 0x2c7a04u;
    // NOP
    // 0x2c7a08: 0x0  nop
    ctx->pc = 0x2c7a08u;
    // NOP
    // 0x2c7a0c: 0x0  nop
    ctx->pc = 0x2c7a0cu;
    // NOP
    // 0x2c7a10: 0x0  nop
    ctx->pc = 0x2c7a10u;
    // NOP
    // 0x2c7a14: 0x0  nop
    ctx->pc = 0x2c7a14u;
    // NOP
    // 0x2c7a18: 0x0  nop
    ctx->pc = 0x2c7a18u;
    // NOP
    // 0x2c7a1c: 0x0  nop
    ctx->pc = 0x2c7a1cu;
    // NOP
    // 0x2c7a20: 0x0  nop
    ctx->pc = 0x2c7a20u;
    // NOP
    // 0x2c7a24: 0x0  nop
    ctx->pc = 0x2c7a24u;
    // NOP
    // 0x2c7a28: 0x0  nop
    ctx->pc = 0x2c7a28u;
    // NOP
    // 0x2c7a2c: 0x0  nop
    ctx->pc = 0x2c7a2cu;
    // NOP
    // 0x2c7a30: 0x0  nop
    ctx->pc = 0x2c7a30u;
    // NOP
    // 0x2c7a34: 0x0  nop
    ctx->pc = 0x2c7a34u;
    // NOP
    // 0x2c7a38: 0x0  nop
    ctx->pc = 0x2c7a38u;
    // NOP
    // 0x2c7a3c: 0x0  nop
    ctx->pc = 0x2c7a3cu;
    // NOP
    // 0x2c7a40: 0x0  nop
    ctx->pc = 0x2c7a40u;
    // NOP
    // 0x2c7a44: 0x0  nop
    ctx->pc = 0x2c7a44u;
    // NOP
    // 0x2c7a48: 0x0  nop
    ctx->pc = 0x2c7a48u;
    // NOP
    // 0x2c7a4c: 0x0  nop
    ctx->pc = 0x2c7a4cu;
    // NOP
    // 0x2c7a50: 0x0  nop
    ctx->pc = 0x2c7a50u;
    // NOP
    // 0x2c7a54: 0x0  nop
    ctx->pc = 0x2c7a54u;
    // NOP
    // 0x2c7a58: 0x0  nop
    ctx->pc = 0x2c7a58u;
    // NOP
    // 0x2c7a5c: 0x0  nop
    ctx->pc = 0x2c7a5cu;
    // NOP
    // 0x2c7a60: 0x0  nop
    ctx->pc = 0x2c7a60u;
    // NOP
    // 0x2c7a64: 0x0  nop
    ctx->pc = 0x2c7a64u;
    // NOP
    // 0x2c7a68: 0x0  nop
    ctx->pc = 0x2c7a68u;
    // NOP
    // 0x2c7a6c: 0x0  nop
    ctx->pc = 0x2c7a6cu;
    // NOP
    // 0x2c7a70: 0x0  nop
    ctx->pc = 0x2c7a70u;
    // NOP
    // 0x2c7a74: 0x0  nop
    ctx->pc = 0x2c7a74u;
    // NOP
    // 0x2c7a78: 0x0  nop
    ctx->pc = 0x2c7a78u;
    // NOP
    // 0x2c7a7c: 0x0  nop
    ctx->pc = 0x2c7a7cu;
    // NOP
    // 0x2c7a80: 0x0  nop
    ctx->pc = 0x2c7a80u;
    // NOP
    // 0x2c7a84: 0x0  nop
    ctx->pc = 0x2c7a84u;
    // NOP
    // 0x2c7a88: 0x0  nop
    ctx->pc = 0x2c7a88u;
    // NOP
    // 0x2c7a8c: 0x0  nop
    ctx->pc = 0x2c7a8cu;
    // NOP
    // 0x2c7a90: 0x0  nop
    ctx->pc = 0x2c7a90u;
    // NOP
    // 0x2c7a94: 0x0  nop
    ctx->pc = 0x2c7a94u;
    // NOP
    // 0x2c7a98: 0x0  nop
    ctx->pc = 0x2c7a98u;
    // NOP
    // 0x2c7a9c: 0x0  nop
    ctx->pc = 0x2c7a9cu;
    // NOP
    // 0x2c7aa0: 0x0  nop
    ctx->pc = 0x2c7aa0u;
    // NOP
    // 0x2c7aa4: 0x0  nop
    ctx->pc = 0x2c7aa4u;
    // NOP
    // 0x2c7aa8: 0x0  nop
    ctx->pc = 0x2c7aa8u;
    // NOP
    // 0x2c7aac: 0x0  nop
    ctx->pc = 0x2c7aacu;
    // NOP
    // 0x2c7ab0: 0x0  nop
    ctx->pc = 0x2c7ab0u;
    // NOP
    // 0x2c7ab4: 0x0  nop
    ctx->pc = 0x2c7ab4u;
    // NOP
    // 0x2c7ab8: 0x0  nop
    ctx->pc = 0x2c7ab8u;
    // NOP
    // 0x2c7abc: 0x0  nop
    ctx->pc = 0x2c7abcu;
    // NOP
    // 0x2c7ac0: 0x0  nop
    ctx->pc = 0x2c7ac0u;
    // NOP
    // 0x2c7ac4: 0x0  nop
    ctx->pc = 0x2c7ac4u;
    // NOP
    // 0x2c7ac8: 0x0  nop
    ctx->pc = 0x2c7ac8u;
    // NOP
    // 0x2c7acc: 0x0  nop
    ctx->pc = 0x2c7accu;
    // NOP
    // 0x2c7ad0: 0x0  nop
    ctx->pc = 0x2c7ad0u;
    // NOP
    // 0x2c7ad4: 0x0  nop
    ctx->pc = 0x2c7ad4u;
    // NOP
    // 0x2c7ad8: 0x0  nop
    ctx->pc = 0x2c7ad8u;
    // NOP
    // 0x2c7adc: 0x0  nop
    ctx->pc = 0x2c7adcu;
    // NOP
    // 0x2c7ae0: 0x0  nop
    ctx->pc = 0x2c7ae0u;
    // NOP
    // 0x2c7ae4: 0x0  nop
    ctx->pc = 0x2c7ae4u;
    // NOP
    // 0x2c7ae8: 0x0  nop
    ctx->pc = 0x2c7ae8u;
    // NOP
    // 0x2c7aec: 0x0  nop
    ctx->pc = 0x2c7aecu;
    // NOP
    // 0x2c7af0: 0x0  nop
    ctx->pc = 0x2c7af0u;
    // NOP
    // 0x2c7af4: 0x0  nop
    ctx->pc = 0x2c7af4u;
    // NOP
    // 0x2c7af8: 0x0  nop
    ctx->pc = 0x2c7af8u;
    // NOP
    // 0x2c7afc: 0x0  nop
    ctx->pc = 0x2c7afcu;
    // NOP
    // 0x2c7b00: 0x0  nop
    ctx->pc = 0x2c7b00u;
    // NOP
    // 0x2c7b04: 0x0  nop
    ctx->pc = 0x2c7b04u;
    // NOP
    // 0x2c7b08: 0x0  nop
    ctx->pc = 0x2c7b08u;
    // NOP
    // 0x2c7b0c: 0x0  nop
    ctx->pc = 0x2c7b0cu;
    // NOP
    // 0x2c7b10: 0x0  nop
    ctx->pc = 0x2c7b10u;
    // NOP
    // 0x2c7b14: 0x0  nop
    ctx->pc = 0x2c7b14u;
    // NOP
    // 0x2c7b18: 0x0  nop
    ctx->pc = 0x2c7b18u;
    // NOP
    // 0x2c7b1c: 0x0  nop
    ctx->pc = 0x2c7b1cu;
    // NOP
    // 0x2c7b20: 0x0  nop
    ctx->pc = 0x2c7b20u;
    // NOP
    // 0x2c7b24: 0x0  nop
    ctx->pc = 0x2c7b24u;
    // NOP
    // 0x2c7b28: 0x0  nop
    ctx->pc = 0x2c7b28u;
    // NOP
    // 0x2c7b2c: 0x0  nop
    ctx->pc = 0x2c7b2cu;
    // NOP
    // 0x2c7b30: 0x0  nop
    ctx->pc = 0x2c7b30u;
    // NOP
    // 0x2c7b34: 0x0  nop
    ctx->pc = 0x2c7b34u;
    // NOP
    // 0x2c7b38: 0x0  nop
    ctx->pc = 0x2c7b38u;
    // NOP
    // 0x2c7b3c: 0x0  nop
    ctx->pc = 0x2c7b3cu;
    // NOP
    // 0x2c7b40: 0x0  nop
    ctx->pc = 0x2c7b40u;
    // NOP
    // 0x2c7b44: 0x0  nop
    ctx->pc = 0x2c7b44u;
    // NOP
    // 0x2c7b48: 0x0  nop
    ctx->pc = 0x2c7b48u;
    // NOP
    // 0x2c7b4c: 0x0  nop
    ctx->pc = 0x2c7b4cu;
    // NOP
    // 0x2c7b50: 0x0  nop
    ctx->pc = 0x2c7b50u;
    // NOP
    // 0x2c7b54: 0x0  nop
    ctx->pc = 0x2c7b54u;
    // NOP
    // 0x2c7b58: 0x0  nop
    ctx->pc = 0x2c7b58u;
    // NOP
    // 0x2c7b5c: 0x0  nop
    ctx->pc = 0x2c7b5cu;
    // NOP
    // 0x2c7b60: 0x0  nop
    ctx->pc = 0x2c7b60u;
    // NOP
    // 0x2c7b64: 0x0  nop
    ctx->pc = 0x2c7b64u;
    // NOP
    // 0x2c7b68: 0x0  nop
    ctx->pc = 0x2c7b68u;
    // NOP
    // 0x2c7b6c: 0x0  nop
    ctx->pc = 0x2c7b6cu;
    // NOP
    // 0x2c7b70: 0x0  nop
    ctx->pc = 0x2c7b70u;
    // NOP
    // 0x2c7b74: 0x0  nop
    ctx->pc = 0x2c7b74u;
    // NOP
    // 0x2c7b78: 0x0  nop
    ctx->pc = 0x2c7b78u;
    // NOP
    // 0x2c7b7c: 0x0  nop
    ctx->pc = 0x2c7b7cu;
    // NOP
    // 0x2c7b80: 0x0  nop
    ctx->pc = 0x2c7b80u;
    // NOP
    // 0x2c7b84: 0x0  nop
    ctx->pc = 0x2c7b84u;
    // NOP
    // 0x2c7b88: 0x0  nop
    ctx->pc = 0x2c7b88u;
    // NOP
    // 0x2c7b8c: 0x0  nop
    ctx->pc = 0x2c7b8cu;
    // NOP
    // 0x2c7b90: 0x0  nop
    ctx->pc = 0x2c7b90u;
    // NOP
    // 0x2c7b94: 0x0  nop
    ctx->pc = 0x2c7b94u;
    // NOP
    // 0x2c7b98: 0x0  nop
    ctx->pc = 0x2c7b98u;
    // NOP
    // 0x2c7b9c: 0x0  nop
    ctx->pc = 0x2c7b9cu;
    // NOP
    // 0x2c7ba0: 0x0  nop
    ctx->pc = 0x2c7ba0u;
    // NOP
    // 0x2c7ba4: 0x0  nop
    ctx->pc = 0x2c7ba4u;
    // NOP
    // 0x2c7ba8: 0x0  nop
    ctx->pc = 0x2c7ba8u;
    // NOP
    // 0x2c7bac: 0x0  nop
    ctx->pc = 0x2c7bacu;
    // NOP
    // 0x2c7bb0: 0x0  nop
    ctx->pc = 0x2c7bb0u;
    // NOP
    // 0x2c7bb4: 0x0  nop
    ctx->pc = 0x2c7bb4u;
    // NOP
    // 0x2c7bb8: 0x0  nop
    ctx->pc = 0x2c7bb8u;
    // NOP
    // 0x2c7bbc: 0x0  nop
    ctx->pc = 0x2c7bbcu;
    // NOP
    // 0x2c7bc0: 0x0  nop
    ctx->pc = 0x2c7bc0u;
    // NOP
    // 0x2c7bc4: 0x0  nop
    ctx->pc = 0x2c7bc4u;
    // NOP
    // 0x2c7bc8: 0x0  nop
    ctx->pc = 0x2c7bc8u;
    // NOP
    // 0x2c7bcc: 0x0  nop
    ctx->pc = 0x2c7bccu;
    // NOP
    // 0x2c7bd0: 0x0  nop
    ctx->pc = 0x2c7bd0u;
    // NOP
    // 0x2c7bd4: 0x0  nop
    ctx->pc = 0x2c7bd4u;
    // NOP
    // 0x2c7bd8: 0x0  nop
    ctx->pc = 0x2c7bd8u;
    // NOP
    // 0x2c7bdc: 0x0  nop
    ctx->pc = 0x2c7bdcu;
    // NOP
    // 0x2c7be0: 0x0  nop
    ctx->pc = 0x2c7be0u;
    // NOP
    // 0x2c7be4: 0x0  nop
    ctx->pc = 0x2c7be4u;
    // NOP
    // 0x2c7be8: 0x0  nop
    ctx->pc = 0x2c7be8u;
    // NOP
    // 0x2c7bec: 0x0  nop
    ctx->pc = 0x2c7becu;
    // NOP
    // 0x2c7bf0: 0x0  nop
    ctx->pc = 0x2c7bf0u;
    // NOP
    // 0x2c7bf4: 0x0  nop
    ctx->pc = 0x2c7bf4u;
    // NOP
    // 0x2c7bf8: 0x0  nop
    ctx->pc = 0x2c7bf8u;
    // NOP
    // 0x2c7bfc: 0x0  nop
    ctx->pc = 0x2c7bfcu;
    // NOP
    // 0x2c7c00: 0x0  nop
    ctx->pc = 0x2c7c00u;
    // NOP
    // 0x2c7c04: 0x0  nop
    ctx->pc = 0x2c7c04u;
    // NOP
    // 0x2c7c08: 0x0  nop
    ctx->pc = 0x2c7c08u;
    // NOP
    // 0x2c7c0c: 0x0  nop
    ctx->pc = 0x2c7c0cu;
    // NOP
    // 0x2c7c10: 0x0  nop
    ctx->pc = 0x2c7c10u;
    // NOP
    // 0x2c7c14: 0x0  nop
    ctx->pc = 0x2c7c14u;
    // NOP
    // 0x2c7c18: 0x0  nop
    ctx->pc = 0x2c7c18u;
    // NOP
    // 0x2c7c1c: 0x0  nop
    ctx->pc = 0x2c7c1cu;
    // NOP
    // 0x2c7c20: 0x0  nop
    ctx->pc = 0x2c7c20u;
    // NOP
    // 0x2c7c24: 0x0  nop
    ctx->pc = 0x2c7c24u;
    // NOP
    // 0x2c7c28: 0x0  nop
    ctx->pc = 0x2c7c28u;
    // NOP
    // 0x2c7c2c: 0x0  nop
    ctx->pc = 0x2c7c2cu;
    // NOP
    // 0x2c7c30: 0x0  nop
    ctx->pc = 0x2c7c30u;
    // NOP
    // 0x2c7c34: 0x0  nop
    ctx->pc = 0x2c7c34u;
    // NOP
    // 0x2c7c38: 0x0  nop
    ctx->pc = 0x2c7c38u;
    // NOP
    // 0x2c7c3c: 0x0  nop
    ctx->pc = 0x2c7c3cu;
    // NOP
    // 0x2c7c40: 0x0  nop
    ctx->pc = 0x2c7c40u;
    // NOP
    // 0x2c7c44: 0x0  nop
    ctx->pc = 0x2c7c44u;
    // NOP
    // 0x2c7c48: 0x0  nop
    ctx->pc = 0x2c7c48u;
    // NOP
    // 0x2c7c4c: 0x0  nop
    ctx->pc = 0x2c7c4cu;
    // NOP
    // 0x2c7c50: 0x0  nop
    ctx->pc = 0x2c7c50u;
    // NOP
    // 0x2c7c54: 0x0  nop
    ctx->pc = 0x2c7c54u;
    // NOP
    // 0x2c7c58: 0x0  nop
    ctx->pc = 0x2c7c58u;
    // NOP
    // 0x2c7c5c: 0x0  nop
    ctx->pc = 0x2c7c5cu;
    // NOP
    // 0x2c7c60: 0x0  nop
    ctx->pc = 0x2c7c60u;
    // NOP
    // 0x2c7c64: 0x0  nop
    ctx->pc = 0x2c7c64u;
    // NOP
    // 0x2c7c68: 0x0  nop
    ctx->pc = 0x2c7c68u;
    // NOP
    // 0x2c7c6c: 0x0  nop
    ctx->pc = 0x2c7c6cu;
    // NOP
    // 0x2c7c70: 0x0  nop
    ctx->pc = 0x2c7c70u;
    // NOP
    // 0x2c7c74: 0x0  nop
    ctx->pc = 0x2c7c74u;
    // NOP
    // 0x2c7c78: 0x0  nop
    ctx->pc = 0x2c7c78u;
    // NOP
    // 0x2c7c7c: 0x0  nop
    ctx->pc = 0x2c7c7cu;
    // NOP
    ctx->pc = 0x2c7c80u;
}


// Function: sub_002C7C80
// Address: 0x2c7c80 - 0x2c7d80
void sub_002C7C80_0x2c7c80(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002C7C80_0x2c7c80");
#endif

    ctx->pc = 0x2c7c80u;

    // 0x2c7c80: 0x0  nop
    ctx->pc = 0x2c7c80u;
    // NOP
    // 0x2c7c84: 0x0  nop
    ctx->pc = 0x2c7c84u;
    // NOP
    // 0x2c7c88: 0x0  nop
    ctx->pc = 0x2c7c88u;
    // NOP
    // 0x2c7c8c: 0x0  nop
    ctx->pc = 0x2c7c8cu;
    // NOP
    // 0x2c7c90: 0x0  nop
    ctx->pc = 0x2c7c90u;
    // NOP
    // 0x2c7c94: 0x0  nop
    ctx->pc = 0x2c7c94u;
    // NOP
    // 0x2c7c98: 0x0  nop
    ctx->pc = 0x2c7c98u;
    // NOP
    // 0x2c7c9c: 0x0  nop
    ctx->pc = 0x2c7c9cu;
    // NOP
    // 0x2c7ca0: 0x0  nop
    ctx->pc = 0x2c7ca0u;
    // NOP
    // 0x2c7ca4: 0x0  nop
    ctx->pc = 0x2c7ca4u;
    // NOP
    // 0x2c7ca8: 0x0  nop
    ctx->pc = 0x2c7ca8u;
    // NOP
    // 0x2c7cac: 0x0  nop
    ctx->pc = 0x2c7cacu;
    // NOP
    // 0x2c7cb0: 0x0  nop
    ctx->pc = 0x2c7cb0u;
    // NOP
    // 0x2c7cb4: 0x0  nop
    ctx->pc = 0x2c7cb4u;
    // NOP
    // 0x2c7cb8: 0x0  nop
    ctx->pc = 0x2c7cb8u;
    // NOP
    // 0x2c7cbc: 0x0  nop
    ctx->pc = 0x2c7cbcu;
    // NOP
    // 0x2c7cc0: 0x0  nop
    ctx->pc = 0x2c7cc0u;
    // NOP
    // 0x2c7cc4: 0x0  nop
    ctx->pc = 0x2c7cc4u;
    // NOP
    // 0x2c7cc8: 0x0  nop
    ctx->pc = 0x2c7cc8u;
    // NOP
    // 0x2c7ccc: 0x0  nop
    ctx->pc = 0x2c7cccu;
    // NOP
    // 0x2c7cd0: 0x0  nop
    ctx->pc = 0x2c7cd0u;
    // NOP
    // 0x2c7cd4: 0x0  nop
    ctx->pc = 0x2c7cd4u;
    // NOP
    // 0x2c7cd8: 0x0  nop
    ctx->pc = 0x2c7cd8u;
    // NOP
    // 0x2c7cdc: 0x0  nop
    ctx->pc = 0x2c7cdcu;
    // NOP
    // 0x2c7ce0: 0x0  nop
    ctx->pc = 0x2c7ce0u;
    // NOP
    // 0x2c7ce4: 0x0  nop
    ctx->pc = 0x2c7ce4u;
    // NOP
    // 0x2c7ce8: 0x0  nop
    ctx->pc = 0x2c7ce8u;
    // NOP
    // 0x2c7cec: 0x0  nop
    ctx->pc = 0x2c7cecu;
    // NOP
    // 0x2c7cf0: 0x0  nop
    ctx->pc = 0x2c7cf0u;
    // NOP
    // 0x2c7cf4: 0x0  nop
    ctx->pc = 0x2c7cf4u;
    // NOP
    // 0x2c7cf8: 0x0  nop
    ctx->pc = 0x2c7cf8u;
    // NOP
    // 0x2c7cfc: 0x0  nop
    ctx->pc = 0x2c7cfcu;
    // NOP
    // 0x2c7d00: 0x0  nop
    ctx->pc = 0x2c7d00u;
    // NOP
    // 0x2c7d04: 0x0  nop
    ctx->pc = 0x2c7d04u;
    // NOP
    // 0x2c7d08: 0x0  nop
    ctx->pc = 0x2c7d08u;
    // NOP
    // 0x2c7d0c: 0x0  nop
    ctx->pc = 0x2c7d0cu;
    // NOP
    // 0x2c7d10: 0x0  nop
    ctx->pc = 0x2c7d10u;
    // NOP
    // 0x2c7d14: 0x0  nop
    ctx->pc = 0x2c7d14u;
    // NOP
    // 0x2c7d18: 0x0  nop
    ctx->pc = 0x2c7d18u;
    // NOP
    // 0x2c7d1c: 0x0  nop
    ctx->pc = 0x2c7d1cu;
    // NOP
    // 0x2c7d20: 0x0  nop
    ctx->pc = 0x2c7d20u;
    // NOP
    // 0x2c7d24: 0x0  nop
    ctx->pc = 0x2c7d24u;
    // NOP
    // 0x2c7d28: 0x0  nop
    ctx->pc = 0x2c7d28u;
    // NOP
    // 0x2c7d2c: 0x0  nop
    ctx->pc = 0x2c7d2cu;
    // NOP
    // 0x2c7d30: 0x0  nop
    ctx->pc = 0x2c7d30u;
    // NOP
    // 0x2c7d34: 0x0  nop
    ctx->pc = 0x2c7d34u;
    // NOP
    // 0x2c7d38: 0x0  nop
    ctx->pc = 0x2c7d38u;
    // NOP
    // 0x2c7d3c: 0x0  nop
    ctx->pc = 0x2c7d3cu;
    // NOP
    // 0x2c7d40: 0x0  nop
    ctx->pc = 0x2c7d40u;
    // NOP
    // 0x2c7d44: 0x0  nop
    ctx->pc = 0x2c7d44u;
    // NOP
    // 0x2c7d48: 0x0  nop
    ctx->pc = 0x2c7d48u;
    // NOP
    // 0x2c7d4c: 0x0  nop
    ctx->pc = 0x2c7d4cu;
    // NOP
    // 0x2c7d50: 0x0  nop
    ctx->pc = 0x2c7d50u;
    // NOP
    // 0x2c7d54: 0x0  nop
    ctx->pc = 0x2c7d54u;
    // NOP
    // 0x2c7d58: 0x0  nop
    ctx->pc = 0x2c7d58u;
    // NOP
    // 0x2c7d5c: 0x0  nop
    ctx->pc = 0x2c7d5cu;
    // NOP
    // 0x2c7d60: 0x0  nop
    ctx->pc = 0x2c7d60u;
    // NOP
    // 0x2c7d64: 0x0  nop
    ctx->pc = 0x2c7d64u;
    // NOP
    // 0x2c7d68: 0x0  nop
    ctx->pc = 0x2c7d68u;
    // NOP
    // 0x2c7d6c: 0x0  nop
    ctx->pc = 0x2c7d6cu;
    // NOP
    // 0x2c7d70: 0x0  nop
    ctx->pc = 0x2c7d70u;
    // NOP
    // 0x2c7d74: 0x0  nop
    ctx->pc = 0x2c7d74u;
    // NOP
    // 0x2c7d78: 0x0  nop
    ctx->pc = 0x2c7d78u;
    // NOP
    // 0x2c7d7c: 0x0  nop
    ctx->pc = 0x2c7d7cu;
    // NOP
    ctx->pc = 0x2c7d80u;
}


void sub_002C7D80_0x2c7d80(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef _DEBUG
    PS_LOG_ENTRY("sub_002C7D80_0x2c7d80");
#endif
    ctx->pc = getRegU32(ctx, 31);
    ps2_stubs::TODO_NAMED("sub_002C7D80", rdram, ctx, runtime); 
}

void sub_002EE290_0x2ee290(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef _DEBUG
    PS_LOG_ENTRY("sub_002EE290_0x2ee290");
#endif
    ctx->pc = getRegU32(ctx, 31);
    ps2_stubs::TODO_NAMED("sub_002EE290", rdram, ctx, runtime); 
}

// Function: sub_002EEC58
// Address: 0x2eec58 - 0x2eec88
void sub_002EEC58_0x2eec58(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002EEC58_0x2eec58");
#endif

    ctx->pc = 0x2eec58u;

    // 0x2eec58: 0x6b736944  ldl         $s3, 0x6944($k1)
    ctx->pc = 0x2eec58u;
    { uint32_t addr = ADD32(GPR_U32(ctx, 27), 26948); uint32_t aligned_addr = addr & ~7u; uint32_t offset = addr & 7u; uint64_t mem = READ64(aligned_addr); uint32_t shift = (7u - offset) << 3; uint64_t keepMask = (shift == 0) ? 0ull : ((1ull << shift) - 1ull); SET_GPR_U64(ctx, 19, (GPR_U64(ctx, 19) & keepMask) | (mem << shift)); }
    // 0x2eec5c: 0x64616552  daddiu      $at, $v1, 0x6552
    ctx->pc = 0x2eec5cu;
    SET_GPR_S64(ctx, 1, (int64_t)GPR_S64(ctx, 3) + (int64_t)(int32_t)25938);
    // 0x2eec60: 0x6e652079  ldr         $a1, 0x2079($s3)
    ctx->pc = 0x2eec60u;
    { uint32_t addr = ADD32(GPR_U32(ctx, 19), 8313); uint32_t aligned_addr = addr & ~7u; uint32_t offset = addr & 7u; uint64_t mem = READ64(aligned_addr); uint32_t shift = offset << 3; uint64_t keepMask = (offset == 0) ? 0ull : (0xFFFFFFFFFFFFFFFFull << ((8u - offset) << 3)); SET_GPR_U64(ctx, 5, (GPR_U64(ctx, 5) & keepMask) | (mem >> shift)); }
    // 0x2eec64: 0xa646564  j           func_9919590
    ctx->pc = 0x2EEC64u;
    ctx->pc = 0x9919590u;
    if (!runtime->dispatchGuestBranch(rdram, ctx, 0x9919590u, 0x2EEC64u, 0x0u, PS2Runtime::GuestBranchKind::DirectJump, "J")) {
        return;
    }
    ctx->pc = 0x2EEC6Cu;
    // 0x2eec6c: 0x0  nop
    ctx->pc = 0x2eec6cu;
    // NOP
    // 0x2eec70: 0x2057454e  addi        $s7, $v0, 0x454E
    ctx->pc = 0x2eec70u;
    { uint32_t tmp; bool ov; ADD32_OV(GPR_U32(ctx, 2), (int32_t)17742, tmp, ov); if (ov) runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW); else SET_GPR_S32(ctx, 23, (int32_t)tmp); }
    // 0x2eec74: 0x6b736944  ldl         $s3, 0x6944($k1)
    ctx->pc = 0x2eec74u;
    { uint32_t addr = ADD32(GPR_U32(ctx, 27), 26948); uint32_t aligned_addr = addr & ~7u; uint32_t offset = addr & 7u; uint64_t mem = READ64(aligned_addr); uint32_t shift = (7u - offset) << 3; uint64_t keepMask = (shift == 0) ? 0ull : ((1ull << shift) - 1ull); SET_GPR_U64(ctx, 19, (GPR_U64(ctx, 19) & keepMask) | (mem << shift)); }
    // 0x2eec78: 0x64616552  daddiu      $at, $v1, 0x6552
    ctx->pc = 0x2eec78u;
    SET_GPR_S64(ctx, 1, (int64_t)GPR_S64(ctx, 3) + (int64_t)(int32_t)25938);
    // 0x2eec7c: 0x61432079  daddi       $v1, $t2, 0x2079
    ctx->pc = 0x2eec7cu;
    { int64_t src = (int64_t)GPR_S64(ctx, 10); int64_t imm = (int64_t)(int32_t)8313; int64_t res = src + imm; if (((src ^ imm) >= 0) && ((src ^ res) < 0))     runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW); else SET_GPR_S64(ctx, 3, res); }
    // 0x2eec80: 0xa6c6c  .word       0x000A6C6C                   # dadd        $t5, $zero, $t2 # 00000440 <InstrIdType: CPU_SPECIAL>
    ctx->pc = 0x2eec80u;
    { int64_t a = (int64_t)GPR_S64(ctx, 0); int64_t b = (int64_t)GPR_S64(ctx, 10); int64_t r = a + b; if (((a ^ b) >= 0) && ((a ^ r) < 0)) runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW); else SET_GPR_S64(ctx, 13, r); }
    // 0x2eec84: 0x0  nop
    ctx->pc = 0x2eec84u;
    // NOP
    ctx->pc = 0x2eec88u;
}


void sub_002EEC88_0x2eec88(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef _DEBUG
    PS_LOG_ENTRY("sub_002EEC88_0x2eec88");
#endif
    ctx->pc = getRegU32(ctx, 31);
    ps2_stubs::TODO_NAMED("sub_002EEC88", rdram, ctx, runtime); 
}

void sub_002EF308_0x2ef308(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef _DEBUG
    PS_LOG_ENTRY("sub_002EF308_0x2ef308");
#endif
    ctx->pc = getRegU32(ctx, 31);
    ps2_stubs::TODO_NAMED("sub_002EF308", rdram, ctx, runtime); 
}

// Function: sub_002EF344
// Address: 0x2ef344 - 0x2ef348
void sub_002EF344_0x2ef344(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef PS2_FUNCTION_LOG_TRACKER
    PS_LOG_ENTRY("sub_002EF344_0x2ef344");
#endif

    ctx->pc = 0x2ef344u;

    // 0x2ef344: 0x3b800000  xori        $zero, $gp, 0x0
    ctx->pc = 0x2ef344u;
    SET_GPR_U64(ctx, 0, GPR_U64(ctx, 28) ^ (uint64_t)(uint16_t)0);
    ctx->pc = 0x2ef348u;
}


void sub_002EF348_0x2ef348(uint8_t* rdram, R5900Context* ctx, PS2Runtime *runtime) {
#ifdef _DEBUG
    PS_LOG_ENTRY("sub_002EF348_0x2ef348");
#endif
    ctx->pc = getRegU32(ctx, 31);
    ps2_stubs::TODO_NAMED("sub_002EF348", rdram, ctx, runtime); 
}

