#ifndef PS2_SUBSYSTEM_STATE_H
#define PS2_SUBSYSTEM_STATE_H

#include <array>
#include <cstdint>
#include <unordered_map>

// P2-b subsystem save/restore snapshots (ggpo-rollback-design §13.3 / §14.4).
//
// GameState carries these so loadState can rewind host subsystem state that
// lives OUTSIDE the EE/GS/VU-code snapshot. D3 (mid-run save -> resume ->
// restore -> re-run) requires subsystem rewind: without it the resume run
// leaves IOP/VU/RPC/SIF/audio at the N+K state while the EE is restored to N,
// so the re-run starts 60 frames ahead and diverges (eeCycle identical = state
// content divergence, not timing).
//
// Capture/restore are DEFINED in the owning subsystem translation unit
// (RPC.cpp / SIF.cpp / Audio.cpp) and DECLARED here in their natural namespaces
// so the definitions reach the host-global state via unqualified lookup. The
// snapshot structs are POD mirrors (camelCase, matching the other *Snapshot
// types) so GameState stays copyable and the delta-save path is unaffected.
//
// Debug-only state is deliberately EXCLUDED: the SIF RPC debug event history
// (SifRpcDebugEvent, contains `const char* op`) and the SIF reg get/set log
// counters do not affect guest-visible simulation state.
//
// Stage 1 covers RPC host + SIF host + audio stub. VU interpreter and IOP
// emulator state are later stages (VU = VU1State + pipeline; IOP = full
// ps2xIOP emulator state — see task 2026-12-09-p2b-ggpo-impl).

namespace ps2_subsystem_state
{
    // --- RPC host (RPC.cpp / State.h globals) ---
    struct RpcServerSnapshot
    {
        uint32_t sid = 0;
        uint32_t sdPtr = 0; // guest PS2 address of the server data struct
    };
    struct RpcClientSnapshot
    {
        bool busy = false;
        uint32_t lastRpc = 0;
        uint32_t sid = 0;
    };
    struct RpcHostSnapshot
    {
        std::unordered_map<uint32_t, RpcServerSnapshot> servers;
        std::unordered_map<uint32_t, RpcClientSnapshot> clients;
        uint32_t nextId = 1;       // g_rpc_next_id (guest-visible: SifBindRpc writes hdr.rpc_id)
        uint32_t packetIndex = 0;  // g_rpc_packet_index
        uint32_t serverIndex = 0;  // g_rpc_server_index
        uint32_t activeQueue = 0;  // g_rpc_active_queue
        bool initialized = false;  // g_rpc_initialized
    };

    // --- SIF host (SIF.cpp globals) ---
    struct SifCmdHandlerSnapshot
    {
        uint32_t function = 0; // guest handler address
        uint32_t argument = 0;
    };
    struct SifHostSnapshot
    {
        std::unordered_map<uint32_t, uint32_t> regs;    // g_sifRegs (guest-visible SIF regs)
        std::unordered_map<uint32_t, uint32_t> sregs;   // g_sifSregs
        std::unordered_map<uint32_t, SifCmdHandlerSnapshot> cmdHandlers; // g_sifCmdHandlers
        uint32_t cmdBuffer = 0;        // g_sifCmdBuffer
        uint32_t sysCmdBuffer = 0;     // g_sifSysCmdBuffer
        bool cmdInitialized = false;   // g_sifCmdInitialized
        uint32_t nextDmaTransferId = 1; // g_nextSifDmaTransferId (guest-visible: sceSifSetDma returns it)
    };

    // --- Audio stub (Audio.cpp globals; kLibSdCoreCount = 2) ---
    struct AudioVoiceSnapshot
    {
        uint32_t sourceAddress = 0;
        uint32_t destinationAddress = 0;
        uint32_t size = 0;
        uint16_t mode = 0;
        bool completed = true;
    };
    struct AudioBlockSnapshot
    {
        uint32_t base = 0;
        uint32_t size = 0;
        uint32_t pauseBase = 0;
        uint32_t offset = 0;
        uint32_t statusTraceCount = 0;
        uint16_t mode = 0;
        bool active = false;
        bool loop = false;
    };
    struct AudioStubSnapshot
    {
        bool initialized = false;
        std::array<AudioVoiceSnapshot, 2> voiceTransfers{};
        std::array<AudioBlockSnapshot, 2> blockTransfers{};
    };
} // namespace ps2_subsystem_state

namespace ps2_syscalls
{
    void captureRpcHostState(ps2_subsystem_state::RpcHostSnapshot &out);
    void restoreRpcHostState(const ps2_subsystem_state::RpcHostSnapshot &in);
} // namespace ps2_syscalls

namespace ps2_stubs
{
    void captureSifHostState(ps2_subsystem_state::SifHostSnapshot &out);
    void restoreSifHostState(const ps2_subsystem_state::SifHostSnapshot &in);
    void captureAudioStubState(ps2_subsystem_state::AudioStubSnapshot &out);
    void restoreAudioStubState(const ps2_subsystem_state::AudioStubSnapshot &in);
} // namespace ps2_stubs

#endif // PS2_SUBSYSTEM_STATE_H