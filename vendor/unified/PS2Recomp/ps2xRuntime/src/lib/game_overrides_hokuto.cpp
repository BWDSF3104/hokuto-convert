// Game-specific address overrides for Hokuto (SLPM_666.60 / SLPM-66660).
//
// sub_002C49F0 was emitted by the recompiler as an "unimplemented" TODO stub
// (one of the excluded functions listed in docs/RECOMPATIBILITY.md), so reaching
// it during the arcade ending threw "Unimplemented PS2 stub called: sub_002C49F0"
// and hard-stopped the runtime.
//
// Decoded from the ELF (little-endian) it is a trivial array-accessor leaf:
//
//   0x2c49f0: sll   $v0, $a0, 1        ; $v0 = $a0 * 2
//   0x2c49f4: addu  $v1, $v0, $a0      ; $v1 = $a0 * 3
//   0x2c49f8: lui   $v0, 0x002f        ; $v0 = 0x002f0000
//   0x2c49fc: sll   $v1, $v1, 2        ; $v1 = $a0 * 12
//   0x2c4a00: addiu $v0, $v0, 0xe110   ; $v0 = 0x002EE110
//   0x2c4a04: jr    $ra
//   0x2c4a08: addu  $v0, $v0, $v1      ; delay slot: $v0 = 0x002EE110 + $a0*12
//
// i.e. sub_002C49F0(index) -> pointer to the index'th 12-byte record of the
// file-backed table at 0x002EE110. Callers (jal at 0x2c4918 / 0x2c4980)
// dereference the returned pointer (+0x4 word, +0x8 halfword) and hand it to
// func_1444D0. Implemented here as a native handler and bound through the
// game_overrides mechanism (runtime.replaceFunction) so no generated guest code
// or ELF is touched.
#include "game_overrides.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include <iostream>

namespace
{
    void hokuto_sub_002C49F0(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        (void)rdram;
        (void)runtime;

        // offset = (($a0 << 1) + $a0) << 2 == $a0 * 12 (32-bit wrap, as ADD32/SLL32)
        const uint32_t index = GPR_U32(ctx, 4); // $a0
        const uint32_t offset = SLL32(ADD32(SLL32(index, 1), index), 2);

        // base = lui 0x002f + addiu 0xe110 (sign-extended) = 0x002EE110
        const uint32_t base = 0x002EE110u;

        // $v0 = base + offset; recompiler stores an addu result via SET_GPR_S32.
        SET_GPR_S32(ctx, 2, static_cast<int32_t>(ADD32(base, offset)));

        // jr $ra
        ctx->pc = getRegU32(ctx, 31);
    }

    void applyHokutoOverrides(PS2Runtime &runtime)
    {
        const bool ok = runtime.replaceFunction(0x2c49f0u, hokuto_sub_002C49F0);
        std::cerr << "[game_overrides:hokuto] sub_002C49F0 replaceFunction(0x2c49f0) -> "
                  << (ok ? "ok" : "FAILED") << std::endl;
    }
} // namespace

PS2_REGISTER_GAME_OVERRIDE("hokuto-slpm-666.60-sub002C49F0", "SLPM_666.60", 0u, 0u, applyHokutoOverrides)