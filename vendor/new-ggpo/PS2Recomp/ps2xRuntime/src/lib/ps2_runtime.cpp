#include "ps2_runtime.h"
#include "ps2_frame_prof.h"
#include "net_conn_badge.h"
#include "ps2_log.h"
#include "ps2_stubs.h"
#include "ps2_syscalls.h"
#include "game_overrides.h"
#include "ps2_runtime_macros.h"
#include "runtime/gs/gs_frontend.h"
#include "runtime/gs/gs_cpu_backend.h"
#include "runtime/gs/gs_pcsx2_gs.h"
#include "runtime/block_diag.h"
#include "runtime/ee_scheduler.h"
#include "runtime/ps2_stall_diag.h"
#include "ThreadNaming.h"
#include "Kernel/Stubs/Audio.h"
#include "Kernel/Stubs/GS.h"
#include "Kernel/Stubs/MPEG.h"
#include "Kernel/Stubs/LibC.h"
#include "ps2_host_backend.h"
#include "ps2_iop_host.h"
#include "ps2_audio_stream.h"
#include "ps2x/iop/iop_subsystem.h"
#include "runtime/ps2_rdram_write_trace.h"

#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <limits>
#include <memory>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <unordered_map>
#include <sstream>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <type_traits>
#include <vector>

namespace ps2_stubs
{
    void resetSifState();
}

#define ELF_MAGIC 0x464C457F // "\x7FELF" in little endian
#define ET_EXEC 2            // Executable file
#define EM_MIPS 8            // MIPS architecture
#define PT_LOAD 1            // Loadable segment

static constexpr int FB_WIDTH = 640;
static constexpr int FB_HEIGHT = 512;
static constexpr int DEFAULT_DISPLAY_HEIGHT = 448;
static constexpr uint32_t DEFAULT_FB_SIZE = FB_WIDTH * FB_HEIGHT * 4;
static constexpr uint32_t DEFAULT_FB_ADDR = (PS2_RAM_SIZE - DEFAULT_FB_SIZE - 0x10000u);
#if defined(PLATFORM_VITA)
static constexpr int HOST_WINDOW_WIDTH = 960;
static constexpr int HOST_WINDOW_HEIGHT = 544;
#else
static constexpr int HOST_WINDOW_WIDTH = FB_WIDTH;
static constexpr int HOST_WINDOW_HEIGHT = DEFAULT_DISPLAY_HEIGHT;
#endif

// Display layout (Outlook 1: resolution selection + fullscreen/borderless, original AR kept).
// Host window size is chosen at InitWindow from PS2X_DISPLAY_WIDTH/HEIGHT (windowed) or the
// desktop mode (borderless). The GS child window is then AR-fit inside it (letterbox/pillarbox)
// so the original 640x448 (10:7) ratio is never stretched.
static int g_displayHostWidth = HOST_WINDOW_WIDTH;
static int g_displayHostHeight = HOST_WINDOW_HEIGHT;

// Fit a gameW x gameH aspect rectangle inside hostW x hostH, centered. Integer math only.
static void computeChildLayout(int hostW, int hostH, int gameW, int gameH,
                               int &cw, int &ch, int &cx, int &cy)
{
    if (hostW <= 0 || hostH <= 0 || gameW <= 0 || gameH <= 0)
    {
        cw = gameW > 0 ? gameW : 1;
        ch = gameH > 0 ? gameH : 1;
        cx = 0;
        cy = 0;
        return;
    }
    if ((long long)hostW * gameH > (long long)hostH * gameW)
    {
        // Host relatively wider -> height-limited.
        ch = hostH;
        cw = (int)(((long long)hostH * gameW + gameH / 2) / gameH);
    }
    else
    {
        // Host relatively taller or equal -> width-limited.
        cw = hostW;
        ch = (int)(((long long)hostW * gameH + gameW / 2) / gameW);
    }
    if (cw < 1) cw = 1;
    if (ch < 1) ch = 1;
    cx = (hostW - cw) / 2;
    cy = (hostH - ch) / 2;
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
}
struct ElfHeader
{
    uint32_t magic;
    uint8_t elf_class;
    uint8_t endianness;
    uint8_t version;
    uint8_t os_abi;
    uint8_t abi_version;
    uint8_t padding[7];
    uint16_t type;
    uint16_t machine;
    uint32_t version2;
    uint32_t entry;
    uint32_t phoff;
    uint32_t shoff;
    uint32_t flags;
    uint16_t ehsize;
    uint16_t phentsize;
    uint16_t phnum;
    uint16_t shentsize;
    uint16_t shnum;
    uint16_t shstrndx;
};

struct ProgramHeader
{
    uint32_t type;
    uint32_t offset;
    uint32_t vaddr;
    uint32_t paddr;
    uint32_t filesz;
    uint32_t memsz;
    uint32_t flags;
    uint32_t align;
};

namespace
{
    constexpr uint32_t kGuestHeapDefaultBase = 0x00100000u;
    constexpr uint32_t kGuestHeapDefaultAlignment = 16u;
    constexpr uint32_t kGuestHeapSafetyPad = 0x1000u;
    constexpr uint32_t kGuestHeapHardLimit = 0x02000000u;
    constexpr uint32_t kAsyncCallbackStackFloorLimit = 0x01F00000u;

    class GSDisplayImageTeeBackend final : public GSRasterBackend
    {
    public:
        explicit GSDisplayImageTeeBackend(std::unique_ptr<GSRasterBackend> authority, uint64_t teeLimitBytes)
            : m_authority(std::move(authority)),
              m_teeLimitBytes(teeLimitBytes != 0u ? teeLimitBytes : std::numeric_limits<uint64_t>::max())
        {
        }

        void Initialize(uint8_t *vram, uint32_t vramSize) override
        {
            if (m_authority)
                m_authority->Initialize(vram, vramSize);
            m_teeVram.assign(vramSize, 0u);
        }

        void Reset() override
        {
            if (m_authority)
                m_authority->Reset();
            std::fill(m_teeVram.begin(), m_teeVram.end(), 0u);
            m_teeWritePos = 0u;
        }

        void Submit(const GSPrimitiveBatch &batch) override
        {
            if (m_authority)
                m_authority->Submit(batch);
        }

        void LoadClut(const GSTex0Reg &tex0, const GSTexClutReg &texclut) override
        {
            if (m_authority)
                m_authority->LoadClut(tex0, texclut);
        }

        void BeginTransfer(const GSTransferCommand &command) override
        {
            if (m_authority)
                m_authority->BeginTransfer(command);
        }

        void UploadImage(const uint8_t *data, uint32_t sizeBytes) override
        {
            if (m_authority)
                m_authority->UploadImage(data, sizeBytes);

            if (!data || sizeBytes == 0u || m_teeVram.empty())
                return;

            const uint64_t consumedBefore = m_teeConsumedBytes.load(std::memory_order_relaxed);
            uint64_t allowed = sizeBytes;
            if (consumedBefore + allowed > m_teeLimitBytes)
                allowed = consumedBefore < m_teeLimitBytes ? m_teeLimitBytes - consumedBefore : 0u;
            if (allowed != sizeBytes)
                m_teeLimitedPackets.fetch_add(1u, std::memory_order_relaxed);
            if (allowed == 0u)
            {
                m_teeSkippedBytes.fetch_add(sizeBytes, std::memory_order_relaxed);
                return;
            }

            const size_t teeSize = m_teeVram.size();
            size_t dst = m_teeWritePos % teeSize;
            const size_t first = std::min<size_t>(allowed, teeSize - dst);
            std::memcpy(m_teeVram.data() + dst, data, first);
            const size_t second = static_cast<size_t>(allowed) - first;
            if (second > 0u)
                std::memcpy(m_teeVram.data(), data + first, second);
            m_teeWritePos = (dst + static_cast<size_t>(allowed)) % teeSize;
            m_teeConsumedBytes.fetch_add(allowed, std::memory_order_relaxed);
            m_teeConsumedPackets.fetch_add(1u, std::memory_order_relaxed);
            maybeLogSummary();
        }

        void Flush() override
        {
            if (m_authority)
                m_authority->Flush();
        }

        void TextureFlush() override
        {
            if (m_authority)
                m_authority->TextureFlush();
        }

        void Sync(GSSyncReason reason) override
        {
            if (m_authority)
                m_authority->Sync(reason);
            maybeLogSummary();
        }

        PresentationFrame Present(const GSPresentationRequest &request) override
        {
            return m_authority ? m_authority->Present(request) : PresentationFrame{};
        }

        bool ClearFramebuffer(const GSContext &context, uint32_t rgba) override
        {
            return m_authority ? m_authority->ClearFramebuffer(context, rgba) : false;
        }

        uint32_t ConsumeLocalToHostBytes(uint8_t *dst, uint32_t maxBytes) override
        {
            return m_authority ? m_authority->ConsumeLocalToHostBytes(dst, maxBytes) : 0u;
        }

        uint32_t ReadVram(uint32_t psm, uint32_t base, uint32_t bw, uint32_t x, uint32_t y) const override
        {
            return m_authority ? m_authority->ReadVram(psm, base, bw, x, y) : 0u;
        }

        void WriteVram(uint32_t psm, uint32_t base, uint32_t bw, uint32_t x, uint32_t y, uint32_t value) override
        {
            if (m_authority)
                m_authority->WriteVram(psm, base, bw, x, y, value);
        }

        void SnapshotVram(std::vector<uint8_t> &out) const override
        {
            if (m_authority)
                m_authority->SnapshotVram(out);
        }

        GSTransferSnapshot GetTransferSnapshot() const override
        {
            return m_authority ? m_authority->GetTransferSnapshot() : GSTransferSnapshot{};
        }

    private:
        void maybeLogSummary()
        {
            const uint64_t packets = m_teeConsumedPackets.load(std::memory_order_relaxed);
            const uint64_t consumed = m_teeConsumedBytes.load(std::memory_order_relaxed);
            if (packets == 0u)
                return;
            if ((packets % 4096u) != 0u && consumed - m_lastLoggedConsumedBytes < (1ull << 27ull))
                return;
            if (packets == m_lastLoggedPackets && consumed == m_lastLoggedConsumedBytes)
                return;
            m_lastLoggedPackets = packets;
            m_lastLoggedConsumedBytes = consumed;
            std::printf("[gpu-display-tee-summary] consumedBytes=%llu consumedPackets=%llu limitedPackets=%llu skippedBytes=%llu limit=%llu\n",
                        static_cast<unsigned long long>(consumed),
                        static_cast<unsigned long long>(packets),
                        static_cast<unsigned long long>(m_teeLimitedPackets.load(std::memory_order_relaxed)),
                        static_cast<unsigned long long>(m_teeSkippedBytes.load(std::memory_order_relaxed)),
                        static_cast<unsigned long long>(m_teeLimitBytes));
        }

        std::unique_ptr<GSRasterBackend> m_authority;
        std::vector<uint8_t> m_teeVram;
        uint64_t m_teeLimitBytes = 0u;
        uint64_t m_teeWritePos = 0u;
        std::atomic<uint64_t> m_teeConsumedBytes{0u};
        std::atomic<uint64_t> m_teeConsumedPackets{0u};
        std::atomic<uint64_t> m_teeLimitedPackets{0u};
        std::atomic<uint64_t> m_teeSkippedBytes{0u};
        uint64_t m_lastLoggedPackets = 0u;
        uint64_t m_lastLoggedConsumedBytes = 0u;
    };

    // GS backend selection policy (user decision 2026-12-11): the GPU (pcsx2)
    // backend is the DEFAULT. The CPU backend is used only when explicitly
    // requested (PS2X_GS_BACKEND=cpu, or legacy PS2X_GS_AUTHORITATIVE=0). There
    // is no silent CPU fallback: if the GPU backend is intended and its
    // initialization fails, the result is Fatal so the caller aborts instead of
    // quietly running on the CPU rasterizer (too slow to be usable).
    enum class GsBackendInit
    {
        Cpu,
        Gpu,
        Fatal
    };

    GsBackendInit initPcsx2GsBackend(void *hwnd)
    {
        const char *backend = std::getenv("PS2X_GS_BACKEND");
        if (backend && std::strcmp(backend, "cpu") == 0)
        {
            std::printf("[gs-backend] mode=cpu (explicit PS2X_GS_BACKEND=cpu)\n");
            return GsBackendInit::Cpu;
        }
        if (backend && backend[0] != '\0' &&
            std::strcmp(backend, "pcsx2") != 0 && std::strcmp(backend, "gpu") != 0)
        {
            std::printf("[gs-backend] fatal: unknown PS2X_GS_BACKEND='%s' (expected cpu|pcsx2|gpu; default=gpu)\n", backend);
            return GsBackendInit::Fatal;
        }

        const char *authoritative = std::getenv("PS2X_GS_AUTHORITATIVE");
        if (authoritative && authoritative[0] == '0')
        {
            std::printf("[gs-backend] mode=cpu (explicit PS2X_GS_AUTHORITATIVE=0)\n");
            return GsBackendInit::Cpu;
        }

        pcsx2gs::InitParams params;
        params.hwnd = hwnd;
        // Child presentation rect: AR-fit the game's native size inside the host window so the
        // original aspect ratio is preserved (letterbox/pillarbox, no stretch). Default host
        // (640x448) yields the native rect at (0,0) -> identical to the previous behavior.
        int cw = 0, ch = 0, cx = 0, cy = 0;
        computeChildLayout(g_displayHostWidth, g_displayHostHeight, FB_WIDTH, DEFAULT_DISPLAY_HEIGHT, cw, ch, cx, cy);
        params.width = static_cast<uint32_t>(cw);
        params.height = static_cast<uint32_t>(ch);
        params.x = cx;
        params.y = cy;
        std::cout << "[display] child-rect=" << cw << "x" << ch << "@" << cx << "," << cy
                  << " host=" << g_displayHostWidth << "x" << g_displayHostHeight
                  << " native=" << FB_WIDTH << "x" << DEFAULT_DISPLAY_HEIGHT << std::endl;

        const char *dllPath = std::getenv("PS2X_PCSX2GS_DLL");
        if (dllPath && dllPath[0])
            params.dllPath = dllPath;

        const char *resources = std::getenv("PS2X_PCSX2GS_RESOURCES");
        if (resources && resources[0])
            params.resources = resources;

        const char *cache = std::getenv("PS2X_PCSX2GS_CACHE");
        if (cache && cache[0])
            params.cache = cache;
        else
            params.cache = "scratch/pcsx2gs_cache";

        const char *scale = std::getenv("PS2X_PCSX2GS_SCALE");
        if (scale && scale[0])
            params.scale = std::strtof(scale, nullptr);

        const char *vsync = std::getenv("PS2X_PCSX2GS_VSYNC");
        if (vsync && vsync[0])
            params.vsync = static_cast<uint32_t>(std::strtoul(vsync, nullptr, 10));

        const char *stretch = std::getenv("PS2X_PCSX2GS_STRETCH");
        if (stretch && stretch[0])
            params.stretch = static_cast<uint32_t>(std::strtoul(stretch, nullptr, 10));

        const char *options = std::getenv("PS2X_PCSX2GS_OPTIONS");
        if (options && options[0])
            params.options = options;

        // Outlook 1: PS2X_DISPLAY_MODE=exclusive routes to the DLL's existing DXGI exclusive
        // fullscreen path (Bridge.cpp sets g_dodExclusiveFullscreen from exclusive_fullscreen=1).
        const char *modeEnv = std::getenv("PS2X_DISPLAY_MODE");
        if (modeEnv && std::strcmp(modeEnv, "exclusive") == 0 &&
            params.options.find("exclusive_fullscreen") == std::string::npos)
        {
            if (!params.options.empty())
                params.options += ";";
            params.options += "exclusive_fullscreen=1";
        }

        if (!pcsx2gs::configure(params))
        {
            std::printf("[gs-backend] fatal: pcsx2gs::configure failed\n");
            return GsBackendInit::Fatal;
        }
        if (!pcsx2gs::initializeConfigured())
        {
            std::printf("[gs-backend] fatal: pcsx2gs::initializeConfigured failed (check PS2X_PCSX2GS_DLL / PS2X_PCSX2GS_RESOURCES)\n");
            return GsBackendInit::Fatal;
        }
        std::printf("[gs-backend] mode=gpu (%s)\n", (backend && backend[0] != '\0') ? "explicit" : "default");
        return GsBackendInit::Gpu;
    }

    constexpr uint32_t COP0_CAUSE_EXCCODE_MASK = 0x0000007Cu;
    constexpr uint32_t COP0_CAUSE_BD = 0x80000000u;
    constexpr uint32_t COP0_STATUS_EXL = 0x00000002u;
    constexpr uint32_t COP0_STATUS_BEV = 0x00400000u;
    constexpr uint32_t EXCEPTION_VECTOR_GENERAL = 0x80000080u;
    constexpr uint32_t EXCEPTION_VECTOR_TLB_REFILL = 0x80000000u;
    constexpr uint32_t EXCEPTION_VECTOR_BOOT = 0xBFC00200u;

    struct DispatchHistory
    {
        std::array<uint32_t, 64> pcs{};
        uint32_t next = 0u;
        bool wrapped = false;
    };

    thread_local DispatchHistory g_dispatchHistory;

    bool computeFileCrc32(const std::string &path, uint32_t &crcOut)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open())
        {
            return false;
        }

        static const std::array<uint32_t, 256> table = []
        {
            std::array<uint32_t, 256> values{};
            for (uint32_t i = 0; i < values.size(); ++i)
            {
                uint32_t value = i;
                for (uint32_t bit = 0; bit < 8; ++bit)
                {
                    value = (value & 1u) ? (0xEDB88320u ^ (value >> 1u)) : (value >> 1u);
                }
                values[i] = value;
            }
            return values;
        }();

        uint32_t crc = 0xFFFFFFFFu;
        std::array<uint8_t, 16 * 1024> buffer{};
        while (file.good())
        {
            file.read(reinterpret_cast<char *>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
            const std::streamsize count = file.gcount();
            for (std::streamsize i = 0; i < count; ++i)
            {
                crc = table[(crc ^ buffer[static_cast<size_t>(i)]) & 0xFFu] ^ (crc >> 8u);
            }
        }
        if (file.bad())
        {
            return false;
        }
        crcOut = ~crc;
        return true;
    }

    void pushDispatchPc(uint32_t pc)
    {
        DispatchHistory &h = g_dispatchHistory;
        h.pcs[h.next] = pc;
        h.next = (h.next + 1u) % static_cast<uint32_t>(h.pcs.size());
        if (h.next == 0u)
        {
            h.wrapped = true;
        }
    }

    std::string formatDispatchHistory()
    {
        const DispatchHistory &h = g_dispatchHistory;
        const uint32_t count = h.wrapped ? static_cast<uint32_t>(h.pcs.size()) : h.next;
        if (count == 0u)
        {
            return "(empty)";
        }

        std::ostringstream oss;
        bool first = true;
        for (uint32_t i = 0u; i < count; ++i)
        {
            const uint32_t idx = (h.next + h.pcs.size() - count + i) % static_cast<uint32_t>(h.pcs.size());
            if (!first)
            {
                oss << " -> ";
            }
            first = false;
            oss << "0x" << std::hex << h.pcs[idx];
        }
        return oss.str();
    }

    uint32_t selectExceptionVector(const R5900Context *ctx, bool tlbRefill)
    {
        if (ctx->cop0_status & COP0_STATUS_BEV)
        {
            return EXCEPTION_VECTOR_BOOT;
        }
        return tlbRefill ? EXCEPTION_VECTOR_TLB_REFILL : EXCEPTION_VECTOR_GENERAL;
    }

    void seedVu0IdleSuccess(R5900Context *ctx)
    {
        if (!ctx)
        {
            return;
        }

        ctx->vu0_clip_flags = 0;
        ctx->vu0_clip_flags2 = 0;
        ctx->vu0_mac_flags = 0;
        ctx->vu0_status = 0;
        ctx->vu0_q = 1.0f;
        ctx->vu0_r = _mm_castsi128_ps(_mm_set1_epi32(0x3F800000));
        ctx->vu0_vpu_stat = 0;
        ctx->vu0_vpu_stat2 = 0;
    }

    void copyVu0ContextToState(const R5900Context *ctx, VU1State &state)
    {
        std::memset(&state, 0, sizeof(state));

        for (uint32_t i = 0; i < 32u; ++i)
        {
            _mm_storeu_ps(state.vf[i], ctx->vu0_vf[i]);
        }
        for (uint32_t i = 0; i < 16u; ++i)
        {
            state.vi[i] = static_cast<int16_t>(ctx->vi[i]);
        }

        _mm_storeu_ps(state.acc, ctx->vu0_acc);
        state.q = ctx->vu0_q;
        state.p = ctx->vu0_p;
        state.i = ctx->vu0_i;
        alignas(16) uint32_t rWords[4]{};
        _mm_storeu_si128(reinterpret_cast<__m128i *>(rWords), _mm_castps_si128(ctx->vu0_r));
        state.r = 0x3F800000u | (rWords[0] & 0x007FFFFFu);
        state.pc = ctx->vu0_pc;
        state.mac = ctx->vu0_mac_flags;
        state.clip = ctx->vu0_clip_flags;
        state.status = ctx->vu0_status;
        state.itop = ctx->vu0_itop;
        state.dBitEnabled = (ctx->vu0_fbrst & (1u << 2)) != 0u;
        state.tBitEnabled = (ctx->vu0_fbrst & (1u << 3)) != 0u;

        state.vf[0][0] = 0.0f;
        state.vf[0][1] = 0.0f;
        state.vf[0][2] = 0.0f;
        state.vf[0][3] = 1.0f;
        state.vi[0] = 0;
    }

    void copyVu0StateToContext(const VU1State &state, R5900Context *ctx)
    {
        for (uint32_t i = 0; i < 32u; ++i)
        {
            ctx->vu0_vf[i] = _mm_loadu_ps(state.vf[i]);
        }
        for (uint32_t i = 0; i < 16u; ++i)
        {
            ctx->vi[i] = static_cast<uint16_t>(state.vi[i]);
        }

        ctx->vu0_acc = _mm_loadu_ps(state.acc);
        ctx->vu0_q = state.q;
        ctx->vu0_p = state.p;
        ctx->vu0_i = state.i;
        ctx->vu0_r = _mm_castsi128_ps(_mm_set1_epi32(static_cast<int32_t>(state.r)));
        ctx->vu0_mac_flags = state.mac;
        ctx->vu0_clip_flags = state.clip;
        ctx->vu0_clip_flags2 = state.clip;
        ctx->vu0_status = static_cast<uint16_t>(state.status);
        ctx->vu0_itop = state.itop;
        ctx->vu0_pc = state.pc;
        ctx->vu0_tpc = state.pc;
        ctx->vu0_vpu_stat = (ctx->vu0_vpu_stat & 0xFF00u) | (state.stoppedByD ? (1u << 1) : 0u) | (state.stoppedByT ? (1u << 2) : 0u);
        ctx->vu0_vpu_stat2 = 0;

        ctx->vu0_vf[0] = _mm_set_ps(1.0f, 0.0f, 0.0f, 0.0f);
        ctx->vi[0] = 0;
    }

    void raiseCop0Exception(R5900Context *ctx, uint32_t exceptionCode, bool tlbRefill = false)
    {
        if (ctx->in_delay_slot)
        {
            ctx->cop0_epc = ctx->branch_pc;
            ctx->cop0_cause = (ctx->cop0_cause & ~COP0_CAUSE_EXCCODE_MASK) |
                              ((exceptionCode << 2) & COP0_CAUSE_EXCCODE_MASK) |
                              COP0_CAUSE_BD;
        }
        else
        {
            ctx->cop0_epc = ctx->pc;
            ctx->cop0_cause = (ctx->cop0_cause & ~(COP0_CAUSE_EXCCODE_MASK | COP0_CAUSE_BD)) |
                              ((exceptionCode << 2) & COP0_CAUSE_EXCCODE_MASK);
        }

        ctx->cop0_status |= COP0_STATUS_EXL;
        ctx->pc = selectExceptionVector(ctx, tlbRefill);
        ctx->in_delay_slot = false;
    }

    std::filesystem::path normalizeAbsolutePath(const std::filesystem::path &path)
    {
        if (path.empty())
        {
            return {};
        }

#if defined(PLATFORM_VITA)
        const std::string generic = path.generic_string();
        const std::size_t colon = generic.find(':');
        if (colon != std::string::npos && colon != 0u)
        {
            const std::size_t slash = generic.find_first_of("/\\");
            if (slash == std::string::npos || colon < slash)
            {
                return path.lexically_normal();
            }
        }
#endif

        std::error_code ec;
        const std::filesystem::path absolute = std::filesystem::absolute(path, ec);
        if (ec)
        {
            return path.lexically_normal();
        }
        return absolute.lexically_normal();
    }

    PS2Runtime::IoPaths &runtimeIoPaths()
    {
        static PS2Runtime::IoPaths paths = []()
        {
            PS2Runtime::IoPaths defaults;
            std::error_code ec;
            const std::filesystem::path cwd = std::filesystem::current_path(ec);
            defaults.elfDirectory = ec ? std::filesystem::path(".") : cwd.lexically_normal();
            defaults.hostRoot = defaults.elfDirectory;
            defaults.cdRoot = defaults.elfDirectory;
            defaults.mcRoot = defaults.elfDirectory / "mc0";
            return defaults;
        }();

        return paths;
    }

    std::string readGuestPrintableString(const uint8_t *rdram, uint32_t addr, size_t maxLen)
    {
        std::string out;
        if (!rdram || maxLen == 0)
        {
            return out;
        }

        out.reserve(std::min<size_t>(maxLen, 64));
        for (size_t i = 0; i < maxLen; ++i)
        {
            const char ch = static_cast<char>(rdram[(addr + static_cast<uint32_t>(i)) & PS2_RAM_MASK]);
            if (ch == '\0')
            {
                break;
            }
            if (ch >= 0x20 && ch < 0x7F)
            {
                out.push_back(ch);
            }
            else
            {
                out.push_back('.');
            }
        }
        return out;
    }
}

// R013 capture-device only: CPU buffer copy of the last frame presented to the host (always off in normal runs).
static std::vector<uint8_t> s_r013LastFrame;
static uint32_t s_r013LastFrameW = 0u;
static uint32_t s_r013LastFrameH = 0u;
static bool s_r013HasFrame = false;

// Item 1 scheduled capture device (2026-12-14): PNG captures at selected
// vblank ticks for step-driven runs (GGPO online). PS2X_ONLINE_CAPTURE_FRAMES
// = comma-separated vblank list + PS2X_ONLINE_CAPTURE_DIR = output directory
// (default scratch/runs/online_capture). Captured at the step() frame boundary
// (guest paused; same quiescence assumption as computeSaveStatePartsHash §14.3
// - GS raster writes are not concurrently active at the frame boundary).
// Fully off when the env list is unset (no per-frame overhead beyond the check).
struct OnlineCaptureCfg
{
    bool enabled = false;
    std::string dir = "scratch/runs/online_capture";
    std::vector<uint64_t> ticks; // sorted
};
const OnlineCaptureCfg &onlineCaptureCfg()
{
    static const OnlineCaptureCfg cfg = []()
    {
        OnlineCaptureCfg c;
        const char *dirEnv = std::getenv("PS2X_ONLINE_CAPTURE_DIR");
        if (dirEnv != nullptr && dirEnv[0] != '\0')
        {
            c.dir = dirEnv;
        }
        const char *framesEnv = std::getenv("PS2X_ONLINE_CAPTURE_FRAMES");
        if (framesEnv != nullptr && framesEnv[0] != '\0')
        {
            const char *p = framesEnv;
            while (*p != '\0')
            {
                char *end = nullptr;
                const uint64_t v = std::strtoull(p, &end, 10);
                if (end == nullptr || end == p)
                {
                    break;
                }
                c.ticks.push_back(v);
                p = end;
                if (*p == ',')
                {
                    ++p;
                }
            }
            std::sort(c.ticks.begin(), c.ticks.end());
        }
        c.enabled = !c.ticks.empty();
        return c;
    }();
    return cfg;
}

static void UploadFrame(Texture2D &tex, PS2Runtime *rt, uint32_t &outWidth, uint32_t &outHeight)
{
    static uint64_t s_lastPresentationTick = std::numeric_limits<uint64_t>::max();
    static bool s_hasLatchedInitialFrame = false;
    static uint32_t s_lastDisplayFbp = std::numeric_limits<uint32_t>::max();
    static uint32_t s_lastSourceFbp = std::numeric_limits<uint32_t>::max();
    static bool s_lastPreferred = false;
    static uint32_t s_lastWidth = 0u;
    static uint32_t s_lastHeight = 0u;
    static bool s_hasUploadedFrame = false;
    static std::vector<uint8_t> s_scratch;
    static std::vector<uint8_t> s_uploadBuffer(DEFAULT_FB_SIZE, 0u);

    const uint64_t currentTick = rt->eeScheduler().currentVSyncTick();
    const bool needsLatch = !s_hasLatchedInitialFrame || currentTick != s_lastPresentationTick;
    // R013 fast-forward (ported from review side): PS2X_R013_MINIMAL_PRESENT=1 skips the host-side frame copy/upload (presentation only; the GS pipeline itself keeps running).
    static const bool s_r013MinimalPresent = std::getenv("PS2X_R013_MINIMAL_PRESENT") != nullptr;
    if (s_r013MinimalPresent)
    {
        outWidth = FB_WIDTH;
        outHeight = DEFAULT_DISPLAY_HEIGHT;
        return;
    }
    if (needsLatch)
    {
        rt->gs().latchHostPresentationFrame();
        s_lastPresentationTick = currentTick;
        s_hasLatchedInitialFrame = true;
    }
    else if (s_hasUploadedFrame)
    {
        outWidth = (s_lastWidth != 0u) ? s_lastWidth : FB_WIDTH;
        outHeight = (s_lastHeight != 0u) ? s_lastHeight : DEFAULT_DISPLAY_HEIGHT;
        return;
    }

    s_scratch.clear();
    uint32_t width = 0u;
    uint32_t height = 0u;
    uint32_t displayFbp = 0u;
    uint32_t sourceFbp = 0u;
    bool usedPreferredDisplaySource = false;
    if (!rt->gs().copyLatchedHostPresentationFrame(s_scratch,
                                                   width,
                                                   height,
                                                   &displayFbp,
                                                   &sourceFbp,
                                                   &usedPreferredDisplaySource))
    {
        Image blank = GenImageColor(FB_WIDTH, FB_HEIGHT, MAGENTA);
        UpdateTexture(tex, blank.data);
        UnloadImage(blank);
        outWidth = FB_WIDTH;
        outHeight = DEFAULT_DISPLAY_HEIGHT;
        s_lastWidth = outWidth;
        s_lastHeight = outHeight;
        s_hasUploadedFrame = true;
        return;
    }

    PS2_IF_AGRESSIVE_LOGS({
        static uint32_t s_uploadDebugCount = 0u;
        if (s_uploadDebugCount < 128u ||
            displayFbp != s_lastDisplayFbp ||
            sourceFbp != s_lastSourceFbp ||
            usedPreferredDisplaySource != s_lastPreferred ||
            width != s_lastWidth ||
            height != s_lastHeight)
        {
            std::cout << "[frame:upload] idx=" << s_uploadDebugCount
                      << " tick=" << currentTick
                      << " displayFbp=" << displayFbp
                      << " sourceFbp=" << sourceFbp
                      << " size=" << width << "x" << height
                      << " preferred=" << static_cast<uint32_t>(usedPreferredDisplaySource ? 1u : 0u)
                      << std::endl;
        }
        ++s_uploadDebugCount;
    });
    s_lastDisplayFbp = displayFbp;
    s_lastSourceFbp = sourceFbp;
    s_lastPreferred = usedPreferredDisplaySource;
    s_lastWidth = width;
    s_lastHeight = height;

    std::fill(s_uploadBuffer.begin(), s_uploadBuffer.end(), 0u);
    if (!s_scratch.empty() && width != 0u && height != 0u)
    {
        const uint32_t copyWidth = std::min<uint32_t>(width, FB_WIDTH);
        const uint32_t copyHeight = std::min<uint32_t>(height, FB_HEIGHT);
        const size_t srcRowBytes = static_cast<size_t>(width) * 4u;
        const size_t dstRowBytes = static_cast<size_t>(FB_WIDTH) * 4u;
        const size_t copyRowBytes = static_cast<size_t>(copyWidth) * 4u;
        for (uint32_t y = 0; y < copyHeight; ++y)
        {
            const size_t srcOffset = static_cast<size_t>(y) * srcRowBytes;
            const size_t dstOffset = static_cast<size_t>(y) * dstRowBytes;
            if (srcOffset + copyRowBytes > s_scratch.size() ||
                dstOffset + copyRowBytes > s_uploadBuffer.size())
            {
                break;
            }
            std::memcpy(s_uploadBuffer.data() + dstOffset, s_scratch.data() + srcOffset, copyRowBytes);
        }
    }

    UpdateTexture(tex, s_uploadBuffer.data());
    static const bool s_r013FrameSnap =
        std::getenv("PS2X_R013_STALL_DUMP") != nullptr || std::getenv("PS2X_R013_TARGET_VBLANK") != nullptr;
    if (s_r013FrameSnap)
    {
        s_r013LastFrame = s_uploadBuffer;
        s_r013LastFrameW = FB_WIDTH;
        s_r013LastFrameH = FB_HEIGHT;
        s_r013HasFrame = true;
    }
    outWidth = width;
    outHeight = height;
    s_hasUploadedFrame = true;
}

PS2Runtime::PS2Runtime()
{
    m_iopHost = std::make_unique<PS2IopHostAdapter>(*this);
    m_iopSubsystem = std::make_unique<ps2x::iop::IopSubsystem>(*m_iopHost);

    m_eeScheduler = std::make_unique<EeScheduler>(*this);

    // Assign rather than memset: R5900Context's constructor zeroes itself and
    // then applies the COP0 reset values, which a memset here would discard.
    m_cpuContext = R5900Context{};

    // R0 is always zero in MIPS
    m_cpuContext.r[0] = _mm_set1_epi32(0);
    m_cpuContext.vu0_vf[0] = _mm_set_ps(1.0f, 0.0f, 0.0f, 0.0f);
    m_cpuContext.vu0_q = 1.0f;
    m_cpuContext.vu0_r = _mm_castsi128_ps(_mm_set1_epi32(0x3F800000));

    // Stack pointer (SP) and global pointer (GP) will be set by the loaded ELF

    m_loadedModules.clear();
    m_guestHeapBlocks.clear();
    m_guestHeapBase = kGuestHeapDefaultBase;
    m_guestHeapEnd = kGuestHeapDefaultBase;
    m_guestHeapLimit = std::min(kGuestHeapHardLimit, PS2_RAM_SIZE);
    m_guestHeapSuggestedBase = kGuestHeapDefaultBase;
    m_guestHeapConfigured = false;
    m_asyncCallbackStackFloor = std::min(kAsyncCallbackStackFloorLimit, PS2_RAM_SIZE);
    m_asyncCallbackStackTop = PS2_RAM_SIZE;
}

void PS2Runtime::setDebugUiCallbacks(DebugUiCallback initCallback,
                                     DebugUiCallback drawCallback,
                                     DebugUiCallback shutdownCallback,
                                     void *userData)
{
    if (m_debugUiInitialized && m_debugUiShutdownCallback)
    {
        m_debugUiShutdownCallback(*this, m_debugUiUserData);
        m_debugUiInitialized = false;
    }

    m_debugUiInitCallback = initCallback;
    m_debugUiDrawCallback = drawCallback;
    m_debugUiShutdownCallback = shutdownCallback;
    m_debugUiUserData = userData;
}

PS2Runtime::~PS2Runtime()
{
    try
    {
        requestStop();
        m_iopSubsystem.reset();
        m_iopHost.reset();
#if defined(PLATFORM_VITA)
        m_audioBackend.stopAll();
        m_audioBackend.setAudioReady(false);
#else
        if (IsAudioDeviceReady())
        {
            CloseAudioDevice();
            m_audioBackend.setAudioReady(false);
        }
#endif
        if (m_debugUiInitialized && m_debugUiShutdownCallback)
        {
            m_debugUiShutdownCallback(*this, m_debugUiUserData);
            m_debugUiInitialized = false;
        }

        if (IsWindowReady())
        {
            CloseWindow();
        }

        m_loadedModules.clear();
    }
    catch (const std::exception &e)
    {
        std::cerr << "[~PS2Runtime] cleanup exception: " << e.what() << std::endl;
    }
    catch (...)
    {
        std::cerr << "[~PS2Runtime] cleanup exception: unknown" << std::endl;
    }
}

ps2x::iop::ModuleLoadResult PS2Runtime::loadIopModule(std::string_view path, const void *arguments, uint32_t argumentSize)
{
    auto scope = m_iopHost->enterCall(nullptr, m_memory.getRDRAM());
    return m_iopSubsystem->loadModule(path, arguments, argumentSize);
}

ps2x::iop::ModuleLoadResult PS2Runtime::loadIopModuleBuffer(uint32_t guestAddress, const void *arguments, uint32_t argumentSize)
{
    auto scope = m_iopHost->enterCall(nullptr, m_memory.getRDRAM());
    return m_iopSubsystem->loadModuleBuffer(guestAddress, arguments, argumentSize);
}

bool PS2Runtime::stopIopModule(int32_t moduleId, int32_t *result)
{
    auto scope = m_iopHost->enterCall(nullptr, m_memory.getRDRAM());
    return m_iopSubsystem->stopModule(moduleId, result);
}

ps2x::iop::RpcAbi PS2Runtime::selectIopRpcAbi(const ps2x::iop::RpcAbiRequest &request) const
{
    return m_iopSubsystem->selectRpcAbi(request);
}

int32_t PS2Runtime::findIopModuleByAddress(uint32_t iopAddress) const noexcept
{
    return m_iopSubsystem->findModuleByAddress(iopAddress);
}

bool PS2Runtime::canBindIopRpc(uint32_t sid) const noexcept
{
    return m_iopSubsystem->canBindRpc(sid);
}

ps2x::iop::RpcResult PS2Runtime::handleIopRpc(uint8_t *rdram, R5900Context *ctx, ps2x::iop::RpcRequest request)
{
    auto scope = m_iopHost->enterCall(ctx, rdram);
    request.callToken = scope.token();
    return m_iopSubsystem->handleRpc(request);
}

void PS2Runtime::notifyIopSifTransfer(uint8_t *rdram, const ps2x::iop::SifTransfer &transfer)
{
    auto scope = m_iopHost->enterCall(nullptr, rdram);
    m_iopSubsystem->onSifTransfer(transfer);
}

void PS2Runtime::advanceIopEeCycles(uint64_t eeCycles) noexcept
{
    m_iopSubsystem->runEeCycles(eeCycles);
}

void PS2Runtime::resetIop()
{
    m_iopSubsystem->reset();
}

ps2x::iop::DebugSnapshot PS2Runtime::iopDebugSnapshot() const
{
    return m_iopSubsystem->debugSnapshot();
}

uint32_t PS2Runtime::allocateIopMemory(uint32_t size, uint32_t alignment)
{
    return m_iopSubsystem ? m_iopSubsystem->allocateMemory(size, alignment) : 0u;
}

bool PS2Runtime::freeIopMemory(uint32_t address)
{
    return m_iopSubsystem && m_iopSubsystem->freeMemory(address);
}

bool PS2Runtime::readIopMemory(uint32_t address, void *destination, size_t size) const
{
    return m_iopSubsystem && m_iopSubsystem->readMemory(address, destination, size);
}

bool PS2Runtime::writeIopMemory(uint32_t address, const void *source, size_t size)
{
    return m_iopSubsystem && m_iopSubsystem->writeMemory(address, source, size);
}

bool PS2Runtime::zeroIopMemory(uint32_t address, size_t size)
{
    return m_iopSubsystem && m_iopSubsystem->zeroMemory(address, size);
}

bool PS2Runtime::isIopMemoryRange(uint32_t address, size_t size) const
{
    return m_iopSubsystem && m_iopSubsystem->isMemoryRange(address, size);
}

bool PS2Runtime::syncCoreSubsystems()
{
    uint8_t *const rdram = m_memory.getRDRAM();
    uint8_t *const gsVram = m_memory.getGSVRAM();
    if (!rdram || !gsVram)
    {
        return false;
    }

    if (m_boundRdram == rdram && m_boundGSVram == gsVram)
    {
        return true;
    }

    m_gs.init(gsVram, static_cast<uint32_t>(PS2_GS_VRAM_SIZE), &m_memory.gs());
    m_gifArbiter.setProcessPacketFn([this](const uint8_t *data, uint32_t size)
                                    { m_gs.processGIFPacket(data, size); });
    m_memory.setGifArbiter(&m_gifArbiter);
    m_memory.setVu1MscalCallback([this](uint32_t startPC, uint32_t top, uint32_t itop)
                                 {
                                     R5900Context *cpuContext = m_eeScheduler ? m_eeScheduler->currentContext() : nullptr;
                                     if (!cpuContext)
                                     {
                                         cpuContext = &m_cpuContext;
                                     }
                                     m_vu1.state().dBitEnabled =
                                         (cpuContext->vu0_fbrst & (1u << 10)) != 0u;
                                     m_vu1.state().tBitEnabled =
                                         (cpuContext->vu0_fbrst & (1u << 11)) != 0u;
                                     m_vu1.execute(m_memory.getVU1Code(), PS2_VU1_CODE_SIZE,
                                                   m_memory.getVU1Data(), PS2_VU1_DATA_SIZE,
                                                   m_gs, &m_memory, startPC, top, itop, 65536);
                                     cpuContext->vu0_vpu_stat =
                                         (cpuContext->vu0_vpu_stat & ~0x0600u) |
                                         (m_vu1.state().stoppedByD ? 0x0200u : 0u) |
                                         (m_vu1.state().stoppedByT ? 0x0400u : 0u); });
    m_memory.setVu1MscntCallback([this](uint32_t top, uint32_t itop)
                                 {
                                     R5900Context *cpuContext = m_eeScheduler ? m_eeScheduler->currentContext() : nullptr;
                                     if (!cpuContext)
                                     {
                                         cpuContext = &m_cpuContext;
                                     }
                                     m_vu1.state().dBitEnabled =
                                         (cpuContext->vu0_fbrst & (1u << 10)) != 0u;
                                     m_vu1.state().tBitEnabled =
                                         (cpuContext->vu0_fbrst & (1u << 11)) != 0u;
                                     m_vu1.resume(m_memory.getVU1Code(), PS2_VU1_CODE_SIZE,
                                                  m_memory.getVU1Data(), PS2_VU1_DATA_SIZE,
                                                  m_gs, &m_memory, top, itop, 65536);
                                     cpuContext->vu0_vpu_stat =
                                         (cpuContext->vu0_vpu_stat & ~0x0600u) |
                                         (m_vu1.state().stoppedByD ? 0x0200u : 0u) |
                                         (m_vu1.state().stoppedByT ? 0x0400u : 0u); });
    resetIop();
    m_vu0.reset();
    m_vu1.reset();

    m_boundRdram = rdram;
    m_boundGSVram = gsVram;
    return true;
}

bool PS2Runtime::initialize(const char *title)
{
    try
    {
        if (!m_memory.initialize())
        {
            std::cerr << "Failed to initialize PS2 memory" << std::endl;
            return false;
        }

        if (!syncCoreSubsystems())
        {
            std::cerr << "Failed to bind runtime core subsystems" << std::endl;
            return false;
        }
#if defined(PLATFORM_VITA)
        InitWindow(HOST_WINDOW_WIDTH, HOST_WINDOW_HEIGHT, title); // raylib vita does not support audio
#else
        {
            const char *modeEnv = std::getenv("PS2X_DISPLAY_MODE");
            const std::string displayMode = modeEnv ? modeEnv : "windowed";
            const bool borderless = (displayMode == "borderless");
            int hostW = HOST_WINDOW_WIDTH;
            int hostH = HOST_WINDOW_HEIGHT;
            if (borderless)
            {
                // Borderless fullscreen: cover the current monitor with an undecorated window.
                // The monitor size is queried AFTER InitWindow — raylib's monitor enumeration
                // needs an initialized window context and returns 0 before it (which previously
                // fell back to the native size). The flag must be set before InitWindow.
                SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_UNDECORATED);
            }
            else
            {
                const char *we = std::getenv("PS2X_DISPLAY_WIDTH");
                const char *he = std::getenv("PS2X_DISPLAY_HEIGHT");
                if (we && we[0]) hostW = std::atoi(we);
                if (he && he[0]) hostH = std::atoi(he);
                if (hostW < 1) hostW = HOST_WINDOW_WIDTH;
                if (hostH < 1) hostH = HOST_WINDOW_HEIGHT;
                SetConfigFlags(FLAG_WINDOW_RESIZABLE);
            }
            InitWindow(hostW, hostH, title);
            if (borderless)
            {
                const int mon = GetCurrentMonitor();
                const int mw = GetMonitorWidth(mon);
                const int mh = GetMonitorHeight(mon);
                if (mw > 0 && mh > 0)
                {
                    hostW = mw;
                    hostH = mh;
                    SetWindowSize(hostW, hostH);
                }
                SetWindowPosition(0, 0);
            }
            // Multi-seat window offset: PS2X_WINDOW_X/Y overrides position after InitWindow
            // (windowed and borderless). Default (unset): no override - behavior unchanged.
            if (const char *wxEnv = std::getenv("PS2X_WINDOW_X"))
            {
                const char *wyEnv = std::getenv("PS2X_WINDOW_Y");
                SetWindowPosition(std::atoi(wxEnv), (wyEnv && wyEnv[0]) ? std::atoi(wyEnv) : 0);
            }
            g_displayHostWidth = hostW;
            g_displayHostHeight = hostH;
            std::cout << "[display] mode=" << displayMode << " host=" << hostW << "x" << hostH
                      << " borderless=" << (borderless ? 1 : 0) << std::endl;
        }
        InitAudioDevice();
        m_audioBackend.setAudioReady(IsAudioDeviceReady());
#endif
        // Frame-rate limit is applied ONLY when the launcher sets PS2X_HOST_TARGET_FPS.
        // Without the env the runner keeps raylib's default (no host FPS cap), so direct
        // runner runs (dispatch / R004) are not affected by the launcher frame-rate setting.
        if (const char *targetFpsEnv = std::getenv("PS2X_HOST_TARGET_FPS"))
        {
            const int targetFps = std::atoi(targetFpsEnv);
            SetTargetFPS(targetFps);
            std::cout << "[display] host-target-fps=" << targetFps << std::endl;
        }
        if (m_debugUiInitCallback)
        {
            m_debugUiInitCallback(*this, m_debugUiUserData);
            m_debugUiInitialized = true;
        }

        return true;
    }
    catch (const std::exception &e)
    {
        std::cerr << "Failed to initialize PS2 runtime: " << e.what() << std::endl;
    }
    catch (...)
    {
        std::cerr << "Failed to initialize PS2 runtime: unknown exception" << std::endl;
    }

    return false;
}

bool PS2Runtime::loadELF(const std::string &elfPath)
{
    configureIoPathsFromElf(elfPath);

    std::ifstream file(elfPath, std::ios::binary);
    if (!file)
    {
        std::cerr << "Failed to open ELF file: " << elfPath << std::endl;
        return false;
    }

    file.seekg(0, std::ios::end);
    const std::streamoff fileSize = file.tellg();
    if (fileSize < static_cast<std::streamoff>(sizeof(ElfHeader)))
    {
        std::cerr << "ELF file is too small: " << elfPath << std::endl;
        return false;
    }
    file.seekg(0, std::ios::beg);

    ElfHeader header{};
    if (!file.read(reinterpret_cast<char *>(&header), sizeof(header)))
    {
        std::cerr << "Failed to read ELF header from: " << elfPath << std::endl;
        return false;
    }

    if (header.magic != ELF_MAGIC)
    {
        std::cerr << "Invalid ELF magic number" << std::endl;
        return false;
    }

    if (header.elf_class != 1u || header.endianness != 1u)
    {
        std::cerr << "Unsupported ELF format (expected 32-bit little-endian)." << std::endl;
        return false;
    }

    if (header.machine != EM_MIPS || header.type != ET_EXEC)
    {
        std::cerr << "Not a MIPS executable ELF file" << std::endl;
        return false;
    }

    if (header.phnum != 0u && header.phentsize < sizeof(ProgramHeader))
    {
        std::cerr << "Unsupported ELF program-header entry size: " << header.phentsize << std::endl;
        return false;
    }

    const uint64_t programHeaderTableEnd =
        static_cast<uint64_t>(header.phoff) +
        static_cast<uint64_t>(header.phnum) * static_cast<uint64_t>(header.phentsize);
    if (programHeaderTableEnd > static_cast<uint64_t>(fileSize))
    {
        std::cerr << "ELF program-header table is out of range." << std::endl;
        return false;
    }

    m_cpuContext.pc = header.entry;
    m_debugPc.store(m_cpuContext.pc, std::memory_order_relaxed);

    uint32_t maxLoadedRdramEnd = kGuestHeapDefaultBase;
    uint32_t moduleBase = std::numeric_limits<uint32_t>::max();
    uint32_t moduleEnd = 0u;
    bool loadedAnySegment = false;

    for (uint16_t i = 0; i < header.phnum; i++)
    {
        const uint64_t phOffset =
            static_cast<uint64_t>(header.phoff) +
            static_cast<uint64_t>(i) * static_cast<uint64_t>(header.phentsize);
        if (phOffset + sizeof(ProgramHeader) > static_cast<uint64_t>(fileSize))
        {
            std::cerr << "ELF program header " << i << " is out of range." << std::endl;
            return false;
        }

        ProgramHeader ph{};
        file.seekg(static_cast<std::streamoff>(phOffset), std::ios::beg);
        if (!file.read(reinterpret_cast<char *>(&ph), sizeof(ph)))
        {
            std::cerr << "Failed to read ELF program header " << i << std::endl;
            return false;
        }

        if (ph.type != PT_LOAD || ph.memsz == 0u)
        {
            continue;
        }

        if (ph.filesz > ph.memsz)
        {
            std::cerr << "ELF segment " << i << " has filesz > memsz." << std::endl;
            return false;
        }

        const uint64_t segmentFileEnd = static_cast<uint64_t>(ph.offset) + static_cast<uint64_t>(ph.filesz);
        if (segmentFileEnd > static_cast<uint64_t>(fileSize))
        {
            std::cerr << "ELF segment " << i << " exceeds file bounds." << std::endl;
            return false;
        }

        const bool scratch =
            ph.vaddr >= PS2_SCRATCHPAD_BASE &&
            ph.vaddr < (PS2_SCRATCHPAD_BASE + PS2_SCRATCHPAD_SIZE);

        uint32_t physAddr = 0u;
        try
        {
            physAddr = m_memory.translateAddress(ph.vaddr);
        }
        catch (const std::exception &e)
        {
            std::cerr << "Failed to translate ELF segment " << i
                      << " virtual address 0x" << std::hex << ph.vaddr
                      << std::dec << ": " << e.what() << std::endl;
            return false;
        }
        const uint64_t regionSize = scratch ? static_cast<uint64_t>(PS2_SCRATCHPAD_SIZE)
                                            : static_cast<uint64_t>(PS2_RAM_SIZE);
        const uint64_t segmentMemEnd = static_cast<uint64_t>(physAddr) + static_cast<uint64_t>(ph.memsz);
        if (segmentMemEnd > regionSize)
        {
            std::cerr << "ELF segment " << i << " exceeds "
                      << (scratch ? "scratchpad" : "RDRAM")
                      << " bounds (vaddr=0x" << std::hex << ph.vaddr
                      << " memsz=0x" << ph.memsz << std::dec << ")." << std::endl;
            return false;
        }

        uint8_t *destBase = scratch ? m_memory.getScratchpad() : m_memory.getRDRAM();
        if (!destBase)
        {
            std::cerr << "ELF segment " << i << " has no destination memory backing." << std::endl;
            return false;
        }

        uint8_t *dest = destBase + physAddr;
        if (ph.filesz > 0u)
        {
            file.seekg(static_cast<std::streamoff>(ph.offset), std::ios::beg);
            if (!file.read(reinterpret_cast<char *>(dest), ph.filesz))
            {
                std::cerr << "Failed to read ELF segment " << i << " payload." << std::endl;
                return false;
            }
        }

        if (ph.memsz > ph.filesz)
        {
            std::memset(dest + ph.filesz, 0, ph.memsz - ph.filesz);
        }

        RUNTIME_LOG("Loading segment: 0x" << std::hex << ph.vaddr
                                          << " - 0x" << (static_cast<uint64_t>(ph.vaddr) + static_cast<uint64_t>(ph.memsz))
                                          << " (filesz: 0x" << ph.filesz
                                          << ", memsz: 0x" << ph.memsz << ")"
                                          << std::dec << std::endl);

        if (!scratch)
        {
            maxLoadedRdramEnd = std::max(maxLoadedRdramEnd, static_cast<uint32_t>(segmentMemEnd));
        }

        if (ph.flags & 0x1u) // PF_X
        {
            const uint64_t execEnd = static_cast<uint64_t>(ph.vaddr) + static_cast<uint64_t>(ph.filesz);
            if (execEnd <= std::numeric_limits<uint32_t>::max())
            {
                m_memory.registerCodeRegion(ph.vaddr, static_cast<uint32_t>(execEnd));
            }
        }

        loadedAnySegment = true;
        moduleBase = std::min(moduleBase, ph.vaddr);
        const uint64_t segmentVirtualEnd = static_cast<uint64_t>(ph.vaddr) + static_cast<uint64_t>(ph.memsz);
        const uint32_t clampedVirtualEnd =
            (segmentVirtualEnd > std::numeric_limits<uint32_t>::max())
                ? std::numeric_limits<uint32_t>::max()
                : static_cast<uint32_t>(segmentVirtualEnd);
        moduleEnd = std::max(moduleEnd, clampedVirtualEnd);
    }

    if (!loadedAnySegment)
    {
        std::cerr << "ELF contains no loadable PT_LOAD segments." << std::endl;
        return false;
    }

    if (maxLoadedRdramEnd > PS2_RAM_SIZE)
    {
        maxLoadedRdramEnd = PS2_RAM_SIZE;
    }

    const uint32_t paddedEnd = (maxLoadedRdramEnd > (PS2_RAM_SIZE - kGuestHeapSafetyPad))
                                   ? PS2_RAM_SIZE
                                   : (maxLoadedRdramEnd + kGuestHeapSafetyPad);
    const uint32_t suggestedHeapBase = alignGuestHeapValue(paddedEnd, kGuestHeapDefaultAlignment);
    {
        std::lock_guard<std::mutex> lock(m_guestHeapMutex);
        if (!m_guestHeapConfigured)
        {
            const uint32_t hardLimit = std::min(kGuestHeapHardLimit, PS2_RAM_SIZE);
            m_guestHeapSuggestedBase = std::min(suggestedHeapBase, hardLimit);
            m_guestHeapBase = m_guestHeapSuggestedBase;
            m_guestHeapEnd = m_guestHeapSuggestedBase;
            m_guestHeapLimit = hardLimit;
        }
    }
    {
        std::lock_guard<std::mutex> lock(m_asyncCallbackStackMutex);
        const uint32_t floorLimit = std::min(kAsyncCallbackStackFloorLimit, PS2_RAM_SIZE);
        m_asyncCallbackStackFloor = std::min(std::max(floorLimit, suggestedHeapBase), PS2_RAM_SIZE);
        m_asyncCallbackStackTop = PS2_RAM_SIZE;
        updateCallbackStackDiagLocked(m_asyncCallbackStackTop);
    }

    LoadedModule module;
    module.name = elfPath.substr(elfPath.find_last_of("/\\") + 1);
    module.baseAddress = (moduleBase == std::numeric_limits<uint32_t>::max()) ? 0x00100000u : moduleBase;
    module.size = (moduleEnd > module.baseAddress) ? static_cast<size_t>(moduleEnd - module.baseAddress) : 0u;
    module.active = true;

    m_loadedModules.push_back(module);

    uint32_t elfCrc32 = 0u;
    const bool elfCrc32Valid = computeFileCrc32(elfPath, elfCrc32);
    if (!elfCrc32Valid)
    {
        std::cerr << "[ps2xIOP] failed to compute ELF CRC32 for '" << elfPath << "'" << std::endl;
    }
    ps2x::iop::GameIdentity identity;
    identity.elfName = module.name;
    identity.entryPoint = m_cpuContext.pc;
    identity.crc32 = elfCrc32;
    std::string romError;
    if (!m_romDevice.configure(identity, &romError))
    {
        std::cerr << "[ROM0] failed to configure profile: " << romError << std::endl;
        return false;
    }

    m_iopSubsystem->reset();

    ps2_game_overrides::applyMatching(*this,
                                      elfPath,
                                      m_cpuContext.pc,
                                      elfCrc32,
                                      elfCrc32Valid);

    RUNTIME_LOG("ELF file loaded successfully. Entry point: 0x" << std::hex << m_cpuContext.pc << std::dec);
    return true;
}

const PS2Runtime::IoPaths &PS2Runtime::getIoPaths()
{
    return runtimeIoPaths();
}

void PS2Runtime::setIoPaths(const IoPaths &paths)
{
    IoPaths normalized = paths;
    normalized.elfPath = normalizeAbsolutePath(normalized.elfPath);
    normalized.elfDirectory = normalizeAbsolutePath(normalized.elfDirectory);
    normalized.hostRoot = normalizeAbsolutePath(normalized.hostRoot);
    normalized.cdRoot = normalizeAbsolutePath(normalized.cdRoot);
    normalized.mcRoot = normalizeAbsolutePath(normalized.mcRoot);
    normalized.cdImage = normalizeAbsolutePath(normalized.cdImage);

    if (normalized.elfDirectory.empty() && !normalized.elfPath.empty())
    {
        normalized.elfDirectory = normalized.elfPath.parent_path();
    }

    if (normalized.hostRoot.empty())
    {
        normalized.hostRoot = normalized.elfDirectory;
    }
    if (normalized.cdRoot.empty())
    {
        normalized.cdRoot = normalized.elfDirectory;
    }
    if (normalized.mcRoot.empty())
    {
        normalized.mcRoot = normalized.elfDirectory / "mc0";
    }

    runtimeIoPaths() = normalized;
}

void PS2Runtime::configureIoPathsFromElf(const std::string &elfPath)
{
    IoPaths paths = runtimeIoPaths();
    paths.elfPath = normalizeAbsolutePath(std::filesystem::path(elfPath));
    if (!paths.elfPath.empty())
    {
        paths.elfDirectory = paths.elfPath.parent_path();
    }

    if (!paths.elfDirectory.empty())
    {
        paths.hostRoot = paths.elfDirectory;
        paths.cdRoot = paths.elfDirectory;
        paths.mcRoot = paths.elfDirectory / "mc0";
    }

    setIoPaths(paths);
}

namespace
{
    bool generatedFunctionTableSlot(uint32_t address, uint32_t &slot)
    {
        if ((address & 3u) != 0u || g_ps2RecompiledFunctionTableSlotCount == 0u)
        {
            return false;
        }

        if (address < g_ps2RecompiledFunctionTableBase || address >= g_ps2RecompiledFunctionTableEnd)
        {
            return false;
        }

        const uint32_t offset = address - g_ps2RecompiledFunctionTableBase;
        slot = offset >> 2;
        return slot < g_ps2RecompiledFunctionTableSlotCount;
    }
}

bool PS2Runtime::replaceFunction(uint32_t address, RecompiledFunction func)
{
    uint32_t slot = 0u;
    if (!generatedFunctionTableSlot(address, slot))
    {
        std::cerr << "[function-table] cannot replace guest PC 0x" << std::hex << address
                  << ": outside generated dense table [0x" << g_ps2RecompiledFunctionTableBase
                  << ", 0x" << g_ps2RecompiledFunctionTableEnd << ")"
                  << std::dec << std::endl;
        return false;
    }

    g_ps2RecompiledFunctionTable[slot] = func;
    return true;
}

bool PS2Runtime::registerFunction(uint32_t address, RecompiledFunction func)
{
    return replaceFunction(address, func);
}

bool PS2Runtime::hasFunction(uint32_t address) const
{
    uint32_t slot = 0u;
    return generatedFunctionTableSlot(address, slot) && g_ps2RecompiledFunctionTable[slot] != nullptr;
}

const char *describeGuestBranchKind(PS2Runtime::GuestBranchKind kind)
{
    switch (kind)
    {
    case PS2Runtime::GuestBranchKind::DirectJump:
        return "DirectJump";
    case PS2Runtime::GuestBranchKind::DirectCall:
        return "DirectCall";
    case PS2Runtime::GuestBranchKind::IndirectJump:
        return "IndirectJump";
    case PS2Runtime::GuestBranchKind::IndirectCall:
        return "IndirectCall";
    case PS2Runtime::GuestBranchKind::Return:
        return "Return";
    default:
        return "Unknown";
    }
}

PS2Runtime::RecompiledFunction PS2Runtime::lookupFunction(uint32_t address)
{
    pushDispatchPc(address);

    uint32_t slot = 0u;
    if (generatedFunctionTableSlot(address, slot))
    {
        RecompiledFunction fn = g_ps2RecompiledFunctionTable[slot];
        if (fn != nullptr)
        {
            return fn;
        }
    }

    std::cerr << "Error: No exact recompiled function for guest PC 0x" << std::hex << address
              << " tableBase=0x" << g_ps2RecompiledFunctionTableBase
              << " tableEnd=0x" << g_ps2RecompiledFunctionTableEnd
              << " codeRegion=" << (m_memory.isCodeAddress(address) ? "yes" : "no")
              << " trace=" << formatDispatchHistory()
              << std::dec << std::endl;

    static RecompiledFunction missingFunction = [](uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        const uint32_t badPc = ctx->pc;
        runtime->reportMissingFunction(rdram,
                                       ctx,
                                       badPc,
                                       0u,
                                       PS2Runtime::GuestBranchKind::IndirectJump,
                                       "dispatch");
    };

    return missingFunction;
}

void PS2Runtime::setMissingFunctionPolicy(MissingFunctionPolicy policy)
{
    m_missingFunctionPolicy.store(static_cast<uint32_t>(policy), std::memory_order_release);
}

PS2Runtime::MissingFunctionPolicy PS2Runtime::missingFunctionPolicy() const
{
    return static_cast<MissingFunctionPolicy>(m_missingFunctionPolicy.load(std::memory_order_acquire));
}

void PS2Runtime::resetMissingFunctionReportOnce()
{
    m_missingFunctionReports.store(0u, std::memory_order_release);
}

void PS2Runtime::setDiagnosticMissingStopLimit(uint32_t n)
{
    m_diagMissingStopLimit.store(n, std::memory_order_release);
}

bool PS2Runtime::diagnosticCollectActive() const
{
    return m_diagMissingStopLimit.load(std::memory_order_acquire) > 0u;
}

uint32_t PS2Runtime::diagnosticMissingStopLimit() const
{
    return m_diagMissingStopLimit.load(std::memory_order_acquire);
}

bool PS2Runtime::tryJumpinDiscoverSkip(uint8_t *rdram,
                                       R5900Context *ctx,
                                       uint32_t targetPc,
                                       uint32_t sourcePc,
                                       GuestBranchKind kind,
                                       const char *debugName,
                                       int &reason) const
{
    reason = 0;
    if (!ps2_log::jumpin_discover_enabled())
        return false;

    constexpr int jumpinReasonDisabled = 0;
    constexpr int jumpinReasonScheduler = 1;
    constexpr int jumpinReasonBadTarget = 2;
    constexpr int jumpinReasonNotReturnStub = 3;
    constexpr int jumpinReasonNotCode = 4;
    constexpr int jumpinReasonVblankLimit = 5;
    constexpr int jumpinReasonSkipLimit = 6;
    constexpr int jumpinReasonBadReturn = 7;
    (void)jumpinReasonDisabled;

    if (debugName && std::strcmp(debugName, "EE scheduler") == 0)
    {
        reason = jumpinReasonScheduler;
        return false;
    }

    if (!rdram || !ctx || (targetPc & 3u) != 0u || targetPc + 8u > PS2_RAM_SIZE)
    {
        reason = jumpinReasonBadTarget;
        return false;
    }

    uint32_t word0 = 0u;
    uint32_t word4 = 0u;
    std::memcpy(&word0, rdram + targetPc, sizeof(word0));
    std::memcpy(&word4, rdram + targetPc + 4u, sizeof(word4));
    if (word0 != 0x03E00008u || word4 != 0x00000000u)
    {
        reason = jumpinReasonNotReturnStub;
        return false;
    }

    if (!m_memory.isCodeAddress(targetPc))
    {
        reason = jumpinReasonNotCode;
        return false;
    }

    const uint64_t vblank = m_eeScheduler ? m_eeScheduler->currentVSyncTick() : 0ull;
    if (vblank > ps2_log::jumpin_discover_max_vblank())
    {
        reason = jumpinReasonVblankLimit;
        return false;
    }

    static std::atomic<uint64_t> s_jumpinDiscoverSkips{0u};
    const uint64_t skipCount = s_jumpinDiscoverSkips.fetch_add(1u, std::memory_order_relaxed) + 1u;
    if (skipCount > ps2_log::jumpin_discover_max_skips())
    {
        reason = jumpinReasonSkipLimit;
        return false;
    }

    const uint32_t ra = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0));
    if (ra == 0u || (ra & 3u) != 0u)
    {
        reason = jumpinReasonBadReturn;
        return false;
    }

    ctx->pc = ra;
    std::cerr << "[jumpin-discover] kind=" << describeGuestBranchKind(kind)
              << " target=0x" << std::hex << targetPc
              << " source=0x" << sourcePc
              << " ra=0x" << ra
              << " word0=0x" << word0
              << " word4=0x" << word4
              << " vblank=" << std::dec << vblank
              << " skipCount=" << skipCount
              << std::endl;
    return true;
}

void PS2Runtime::reportMissingFunction(uint8_t *rdram,
                                       R5900Context *ctx,
                                       uint32_t targetPc,
                                       uint32_t sourcePc,
                                       GuestBranchKind kind,
                                       const char *debugName)
{
    const MissingFunctionPolicy policy = missingFunctionPolicy();
    // One line per distinct failure is what a play log needs; a game that keeps hitting missing
    // targets after the first would otherwise hide every later one, so report the first few.
    constexpr uint32_t kMaxMissingFunctionReports = 16u;
    const uint32_t reportIndex = m_missingFunctionReports.fetch_add(1u, std::memory_order_acq_rel);
    const bool firstReport = reportIndex < kMaxMissingFunctionReports;
    const bool breakOnce = reportIndex == 0u;

    const uint32_t pc = ctx->pc;
    const uint32_t ra = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0));
    const uint32_t sp = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[29], 0));
    const uint32_t gp = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[28], 0));
    const uint32_t a0 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0));
    const uint32_t a1 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[5], 0));
    const uint32_t a2 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[6], 0));
    const uint32_t a3 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[7], 0));
    const uint32_t s0 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[16], 0));
    const uint32_t s1 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[17], 0));
    const uint32_t v0 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[2], 0));
    const uint32_t v1 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[3], 0));

    auto readGuestU32At = [rdram](uint32_t addr, uint32_t &out) -> bool
    {
        // TODO this !rdram exist only because of test fix those test later
        if (!rdram || addr > PS2_RAM_SIZE - sizeof(uint32_t))
        {
            out = 0u;
            return false;
        }

        std::memcpy(&out, rdram + addr, sizeof(uint32_t));
        return true;
    };

    auto readGuestU32Offset = [&readGuestU32At](uint32_t base, uint32_t offset, uint32_t &out) -> bool
    {
        if (base > PS2_RAM_SIZE - sizeof(uint32_t) || offset > PS2_RAM_SIZE - sizeof(uint32_t) - base)
        {
            out = 0u;
            return false;
        }

        return readGuestU32At(base + offset, out);
    };

    uint32_t a0Word0 = 0u;
    uint32_t a0Word4 = 0u;
    uint32_t a0Word8 = 0u;
    uint32_t a0WordC = 0u;
    const bool a0Readable =
        readGuestU32Offset(a0, 0x00u, a0Word0) &&
        readGuestU32Offset(a0, 0x04u, a0Word4) &&
        readGuestU32Offset(a0, 0x08u, a0Word8) &&
        readGuestU32Offset(a0, 0x0cu, a0WordC);

    uint32_t s0Word0 = 0u;
    uint32_t s0Word4 = 0u;
    uint32_t s0Word8 = 0u;
    uint32_t s0WordC = 0u;
    const bool s0Readable =
        readGuestU32Offset(s0, 0x00u, s0Word0) &&
        readGuestU32Offset(s0, 0x04u, s0Word4) &&
        readGuestU32Offset(s0, 0x08u, s0Word8) &&
        readGuestU32Offset(s0, 0x0cu, s0WordC);

    uint32_t recordWord0 = 0u;
    uint32_t recordWord4 = 0u;
    uint32_t recordWord8 = 0u;
    uint32_t recordWordC = 0u;
    const bool recordReadable =
        s0Readable && s0Word4 != 0u &&
        readGuestU32Offset(s0Word4, 0x00u, recordWord0) &&
        readGuestU32Offset(s0Word4, 0x04u, recordWord4) &&
        readGuestU32Offset(s0Word4, 0x08u, recordWord8) &&
        readGuestU32Offset(s0Word4, 0x0cu, recordWordC);

    uint32_t vtableSlot0 = 0u;
    uint32_t vtableSlot4 = 0u;
    uint32_t vtableSlot8 = 0u;
    uint32_t vtableSlotC = 0u;
    const bool vtableReadable =
        a0Readable && a0Word0 != 0u &&
        readGuestU32Offset(a0Word0, 0x00u, vtableSlot0) &&
        readGuestU32Offset(a0Word0, 0x04u, vtableSlot4) &&
        readGuestU32Offset(a0Word0, 0x08u, vtableSlot8) &&
        readGuestU32Offset(a0Word0, 0x0cu, vtableSlotC);

    if (firstReport)
    {
        std::ostringstream oss;
        oss << "[guest-branch:missing-target] kind=" << describeGuestBranchKind(kind)
            << " op=" << (debugName ? debugName : "<unknown>")
            << " source=0x" << std::hex << sourcePc
            << " target=0x" << targetPc
            << " pc=0x" << pc
            << " ra=0x" << ra
            << " sp=0x" << sp
            << " gp=0x" << gp
            << " a0=0x" << a0
            << " a1=0x" << a1
            << " a2=0x" << a2
            << " a3=0x" << a3
            << " s0=0x" << s0
            << " s1=0x" << s1
            << " v0=0x" << v0
            << " v1=0x" << v1
            << " a0Readable=" << (a0Readable ? "yes" : "no")
            << " a0[0]=0x" << a0Word0
            << " a0[4]=0x" << a0Word4
            << " a0[8]=0x" << a0Word8
            << " a0[c]=0x" << a0WordC
            << " s0Readable=" << (s0Readable ? "yes" : "no")
            << " s0[0]=0x" << s0Word0
            << " s0[4]=0x" << s0Word4
            << " s0[8]=0x" << s0Word8
            << " s0[c]=0x" << s0WordC
            << " recordReadable=" << (recordReadable ? "yes" : "no")
            << " record[0]=0x" << recordWord0
            << " record[4]=0x" << recordWord4
            << " record[8]=0x" << recordWord8
            << " record[c]=0x" << recordWordC
            << " vtableReadable=" << (vtableReadable ? "yes" : "no")
            << " vtbl[0]=0x" << vtableSlot0
            << " vtbl[4]=0x" << vtableSlot4
            << " vtbl[8]=0x" << vtableSlot8
            << " vtbl[c]=0x" << vtableSlotC
            << " codeRegion=" << (m_memory.isCodeAddress(targetPc) ? "yes" : "no");
        for (uint32_t off = 0u; off < 0x20u; off += 4u)
        {
            uint32_t word = 0u;
            readGuestU32At(targetPc + off, word);
            oss << " target[0x" << std::hex << off << "]=0x" << word;
        }
        oss << " policy=" << static_cast<uint32_t>(policy)
            << " trace=" << formatDispatchHistory()
            << std::dec;

        static std::mutex s_missingFunctionLogMutex;
        {
            std::lock_guard<std::mutex> lock(s_missingFunctionLogMutex);
            std::cerr << oss.str() << std::endl;
        }
    }

    if (breakOnce && policy == MissingFunctionPolicy::BreakOnce)
    {
#if defined(_MSC_VER)
        __debugbreak();
#endif // TODO others breakpoints
    }

    if (ctx)
    {
        ctx->pc = targetPc;
    }

    if (policy == MissingFunctionPolicy::Stop)
    {
        requestStop();
    }
}

// R010 dispatch diagnostics (record-manager detach/walk + pump/init/register/mgr/rec-init).
// Observation-only (no behaviour change). Opt-in via PS2X_R010_DIAG (default off) so the
// default main-side runner emits no r010 dispatch-trace lines. See task
// 2026-12-06-three-tree-unified-integration.md (diagnostic inventory, 2026-12-07).
static bool r010DispatchDiagEnabled()
{
    static const bool enabled = std::getenv("PS2X_R010_DIAG") != nullptr;
    return enabled;
}

static bool dispatchFastMechEnabled()
{
    // Candidate B (task 2026-12-18-dispatch-optimization-investigation): per-dispatch
    // mechanism-lightening gate. Cached static bool = resolved once (startup-determined,
    // no env re-read per call); OFF keeps the original lookup path unchanged.
    static const bool enabled = std::getenv("PS2X_DISPATCH_FAST_MECH") != nullptr;
    return enabled;
}

bool PS2Runtime::dispatchGuestBranch(uint8_t *rdram,
                                     R5900Context *ctx,
                                     uint32_t targetPc,
                                     uint32_t sourcePc,
                                     uint32_t fallthroughPc,
                                     GuestBranchKind kind,
                                     const char *debugName)
{
    // PS2X_PERF_PC_TIME probe (task 2026-12-18-dispatch-optimization-investigation):
    // sample 1-of-61 (plain call idx; game/executor-thread writer). ppcT0 at entry
    // bounds the dispatchGuestBranch mechanism overhead (candidate B); ppcT1/ppcT2
    // around the nested targetFn call bound the guest-function execution per target
    // PC (candidate C). Inert unless the env is set (one cached bool + one increment).
    const bool ppcSample = ps2FrameProf::perfPcTimeEnabled() &&
        ((++ps2FrameProf::gPerfBranchCallIdx) % 61u == 0u);
    const uint64_t ppcT0 = ppcSample ? ps2FrameProf::nowNs() : 0u;

    // PS2X_SAVE_PROFILE probe (step-decomposition): dispatch frequency counter.
    if (ps2FrameProf::saveProfileEnabled())
    {
        ps2FrameProf::gDispatchCalls.fetch_add(1u, std::memory_order_relaxed);
    }
    // PS2X_LABEL_FREQ probe (diagnostic, default OFF): dispatch-entry
    // frequency for the sub_00270A50 range. One cached-bool check; plain
    // store. OFF = no-op.
    if (ps2FrameProf::perfLabelFreqEnabled() &&
        targetPc >= ps2FrameProf::kLabelFreqBase && targetPc < ps2FrameProf::kLabelFreqEnd)
    {
        ++ps2FrameProf::gLabelFreqCounts[(targetPc - ps2FrameProf::kLabelFreqBase) >> 2];
        ++ps2FrameProf::gLabelFreqSamples;
    }
    // PS2X_STEP_DEEP probe: per-block dispatch histogram (guest hot-path
    // ranking; task post-c1-step-prof-probe). Plain stores, inert unless set.
    if (ps2FrameProf::stepDeepEnabled())
    {
        if (targetPc >= 0x100000u && targetPc < 0x39B100u)
        {
            ++ps2FrameProf::gStepDeepDispatchHist[(targetPc - 0x100000u) >> 2];
        }
        else
        {
            ++ps2FrameProf::gStepDeepDispatchOOR;
        }
    }
    ctx->pc = targetPc;
    const bool isCall = (kind == GuestBranchKind::DirectCall || kind == GuestBranchKind::IndirectCall);

    // Addendum-21 block-diag (observation only): per-page entry counts for the
    // 0x29A000-0x29E000 region (0x29ab80 CD-read family + 0x29be20-0x29c4xx
    // crawl family). Aggregated counters only; no per-entry logging.
    if (ps2BlockDiag::enabled() && ps2BlockDiag::inBranchDiagRange(targetPc))
    {
        ps2BlockDiag::branchPages()[(targetPc - 0x29A000u) >> 8].fetch_add(1u, std::memory_order_relaxed);
        ps2BlockDiag::branchTotal().fetch_add(1u, std::memory_order_relaxed);
    }

    if (ps2_log::callback_stack_diag_enabled() && (targetPc == 0x2a46b0u || targetPc == 0x145750u || targetPc == 0x145550u || targetPc == 0x144f50u || targetPc == 0x1451b0u || targetPc == 0x2a4670u || targetPc == 0x29fe20u || targetPc == 0x29fea0u || targetPc == 0x2a45f0u || targetPc == 0x283950u || targetPc == 0x143c60u || targetPc == 0x143a00u || targetPc == 0x2835f0u || targetPc == 0x15db30u || targetPc == 0x286420u || targetPc == 0x2862a0u || targetPc == 0x287010u || targetPc == 0x286a90u || targetPc == 0x29a5b0u || targetPc == 0x286d00u || targetPc == 0x288f00u || targetPc == 0x1443b0u || targetPc == 0x1435c0u || targetPc == 0x1434d0u || targetPc == 0x1433e0u || targetPc == 0x23cbb0u || targetPc == 0x247330u || targetPc == 0x24f830u || targetPc == 0x23a2d0u || targetPc == 0x23a150u)) {
        static uint32_t r004DispatchEntryReports = 0u;
        if (r004DispatchEntryReports < 64u) {
            ++r004DispatchEntryReports;
            const uint32_t obj = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0));
            uint32_t plus8 = 0u;
            uint32_t plusC = 0u;
            uint32_t plus14 = 0u;
            if (rdram && obj <= PS2_RAM_SIZE - 0x18u) {
                std::memcpy(&plus8, rdram + obj + 0x08u, sizeof(plus8));
                std::memcpy(&plusC, rdram + obj + 0x0Cu, sizeof(plusC));
                std::memcpy(&plus14, rdram + obj + 0x14u, sizeof(plus14));
            }
            std::cerr << "[r004:dispatch-entry] target=0x" << std::hex << targetPc
                      << " source=0x" << sourcePc
                      << " fallthrough=0x" << fallthroughPc
                      << " kind=" << describeGuestBranchKind(kind)
                      << " ra=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0))
                      << " a0=0x" << obj
                      << " +8=0x" << plus8
                      << " +C=0x" << plusC
                      << " +14=0x" << plus14
                      << std::dec << std::endl;
        }
    }

    // Function-entry phase trace (PS2X_ENTRY_TRACE=1; default OFF = unchanged).
    // Online 6504-wall scene-flow investigation (task 2026-12-09-ggpo-online-stage
    // I.17): the scene/pump entry points FUN_002A3930 (scene pump caller),
    // FUN_002A46B0 (phase switch), FUN_002A49F0 (phase-4 machine launcher) and
    // FUN_0029FEA0 (state-14 handler) are reached only via computed-base function
    // pointer table dispatch (static xref limit, I.16 pass12), but every such call
    // is an IndirectCall routed through this chokepoint, so entries are observable
    // here without resolving the static caller chain. I.82 extension adds machine-control
    // dispatch FUN_002B9810, managers FUN_002B9DF0/FUN_002B9B60 and start functions
    // FUN_002A3780/FUN_002A3E30 (DirectCall jal also routes through this chokepoint) to
    // discriminate which machine-start path fires at battle entry. Logs param_1 (a0), phase
    // ([a0+8]), +C, pump-gate slot 0x2FC7E4 ("req8774") and vblank. Aggregated:
    // first entry per target always logged, then only on (phase, +C, req8774)
    // change; hard cap 512 lines. Placed before the checkpointDue yield so yielded
    // entries are still captured. Observation-only (no behaviour change).
    if (ps2_log::entry_trace_enabled())
    {
        static uint32_t s_entryTraceReports = 0u;
        static bool s_entryTraceAnnounced = false;
        static bool s_entryTraceCapAnnounced = false;
        static uint64_t s_poll146c70Count = 0u;
        static uint64_t s_pollDumpVblank = 0ull;
        static uint64_t s_sceneStateReports = 0u;
        static uint32_t s_lastSceneEnum = 0xFFFFFFFFu;
        static uint32_t s_lastGate8744 = 0xFFFFFFFFu;
        static uint32_t s_lastGate874c = 0xFFFFFFFFu;
        static uint32_t s_entryTracePhase[11] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
        static uint32_t s_entryTracePlusC[11] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
        static uint32_t s_entryTraceReq8774[11] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
        // I.83 root-cause probe statics: machine dispatcher invocation + dispatch-site execution counts.
        static uint64_t s_mdispInvkCount = 0u;           // target==0x281720 (dispatcher FUN_00281720 invoked)
        static uint64_t s_mdispExecCount = 0u;          // source==0x281824 (dispatch jalr [[obj+0x30]+0] executed)
        static uint32_t s_mdispLastTarget = 0xFFFFFFFFu;
        static uint32_t s_mdispReports = 0u;
        if (!s_entryTraceAnnounced)
        {
            s_entryTraceAnnounced = true;
            std::cerr << "[entry-trace] enabled targets=0x2a3930,0x2a46b0,0x2a49f0,0x29fea0,0x2a3090,0x2a3870,0x2b9810,0x2b9df0,0x2b9b60,0x2a3780,0x2a3e30 pollTarget=0x146c70 sceneState=0x30bfc1/0x2FC7B4/0x2FC7BC cap=512 aggregation=transition" << std::endl;
        }
        // FUN_00146c70 file-ready poll counter (I.43): aggregate only, no per-entry log.
        if (targetPc == 0x146c70u)
        {
            ++s_poll146c70Count;
        }
        // Scene-state observation (I.45): scene enum (byte 0x30bfc1) + gate_8744/874c (word32
        // 0x2FC7B4/0x2FC7BC). Transition-only logging (capped 256) + minimal aggregation: a milestone
        // snapshot every 128 vblank. NOT per-frame/per-vblank. Observation-only; instrumentation may
        // shift stop points (codegen/layout) — do not treat stop-point movement as mechanism evidence.
        uint32_t sceneEnum = 0xFFFFFFFFu;
        uint32_t gate8744 = 0xFFFFFFFFu;
        uint32_t gate874c = 0xFFFFFFFFu;
        if (rdram)
        {
            if (0x30bfc1u < PS2_RAM_SIZE) { sceneEnum = rdram[0x30bfc1u]; }
            if (0x2FC7B4u + 4u <= PS2_RAM_SIZE) { std::memcpy(&gate8744, rdram + 0x2FC7B4u, sizeof(gate8744)); }
            if (0x2FC7BCu + 4u <= PS2_RAM_SIZE) { std::memcpy(&gate874c, rdram + 0x2FC7BCu, sizeof(gate874c)); }
        }
        const uint64_t vblankNow = m_eeScheduler ? m_eeScheduler->currentVSyncTick() : 0ull;
        // I.83 addendum-5 switch-probe: read [obj+2] (obj=[0x2FC5F8] machine controller) — the
        // cond1 value the a49f0-switch inside func_281A50 tests (0x281b34 beq [obj+2],1 -> skip).
        uint32_t obj2Val = 0xFFFFFFFFu;
        if (rdram)
        {
            uint32_t objPtr = 0xFFFFFFFFu;
            if (0x2FC5F8u + 4u <= PS2_RAM_SIZE) { std::memcpy(&objPtr, rdram + 0x2FC5F8u, sizeof(objPtr)); }
            if (objPtr != 0xFFFFFFFFu && objPtr + 4u <= PS2_RAM_SIZE)
            {
                uint16_t obj2Tmp = 0u;
                std::memcpy(&obj2Tmp, rdram + objPtr + 0x02u, sizeof(obj2Tmp));
                obj2Val = obj2Tmp;
            }
        }
        // I.83 root-cause probe: machine-dispatch gate discrimination. Dispatcher FUN_00281720
        // (called from 0x122fb8) gates the machine dispatch at 0x281800 (bnez $v0 = func_197470()
        // result -> skip dispatch if non-zero) before the interface jalr at 0x281824
        // ([[obj+0x30]+0], obj=[0x2FC5F8]). Count invocations (target==0x281720) vs dispatch-site
        // executions (source==0x281824) + log the dispatch target on change. Discriminates:
        // invk rises but exec flat at battle => gate closed (func_197470 non-zero); invk flat =>
        // dispatcher not invoked (machine loop dead); both rise => dispatch runs (target logged).
        // Env-gated (PS2X_ENTRY_TRACE), transition-aggregated (target cap 64), observation-only.
        if (targetPc == 0x281720u) { ++s_mdispInvkCount; }
        if (sourcePc == 0x281824u)
        {
            ++s_mdispExecCount;
            if (targetPc != s_mdispLastTarget && s_mdispReports < 64u)
            {
                s_mdispLastTarget = targetPc;
                ++s_mdispReports;
                std::cerr << "[machine-dispatch] vblank=" << vblankNow
                          << " target=0x" << std::hex << targetPc
                          << " obj2=0x" << obj2Val
                          << " exec=" << std::dec << s_mdispExecCount
                          << " invk=" << s_mdispInvkCount << std::endl;
            }
        }
        // I.83 addendum-5 switch-probe: discriminate which condition blocks the a49f0 (entry 22)
        // interface switch inside func_281A50 (switch path 0x281b2c-0x281b64). The path tests
        // [obj+2]!=1 (cond1) then func_2A3020()!=0 (cond2); it calls a3020 at 0x281b40 only if
        // cond1 passed, and a4230 at 0x281b54 only if cond2 passed (then $s1=22 -> entry 22 a49f0).
        // Both calls are DirectCall jal -> observable here. a3020-without-a4230 => cond2 blocked;
        // no a3020 while func_281A50 still ran (proven by dispatch target=entry1 writing [obj+0x30])
        // => cond1 blocked ([obj+2]==1). Source-filtered (specific to the switch path), capped,
        // observation-only, env-gated (PS2X_ENTRY_TRACE), default OFF.
        static uint64_t s_switchA3020Calls = 0u;
        static uint64_t s_switchA3020B1 = 0u;           // a3020 call from 0x281AF8 (Path B1, $s1==14 branch)
        static uint64_t s_switchA4230Calls = 0u;
        static uint32_t s_switchReports = 0u;
        if (targetPc == 0x2A3020u && sourcePc == 0x281B40u)
        {
            ++s_switchA3020Calls;
            if (s_switchReports < 32u)
            {
                ++s_switchReports;
                std::cerr << "[switch-probe] vblank=" << vblankNow
                          << " a3020-called cond1-passed([obj+2]!=1) obj2=0x" << std::hex << obj2Val << std::dec << std::endl;
            }
        }
        if (targetPc == 0x2A4230u && sourcePc == 0x281B54u)
        {
            ++s_switchA4230Calls;
            if (s_switchReports < 32u)
            {
                ++s_switchReports;
                std::cerr << "[switch-probe] vblank=" << vblankNow
                          << " a4230-called SWITCH-TAKEN(cond2-passed $s1=22 -> entry22 a49f0)" << std::endl;
            }
        }
        // I.83 addendum-8 probe (b): Path B1 a3020 call (source 0x281AF8, $s1==14 branch). The B1
        // switch (func_281A50 0x281aa8-0x281b0c) calls a3020 at 0x281AF8 (distinct from B2's 0x281B40)
        // and sets $s1=22 WITHOUT a4230. Previously invisible (addendum-5 probe covered B2 only).
        if (targetPc == 0x2A3020u && sourcePc == 0x281AF8u)
        {
            ++s_switchA3020B1;
            if (s_switchReports < 32u)
            {
                ++s_switchReports;
                std::cerr << "[switch-probe] vblank=" << vblankNow
                          << " a3020-B1-called path-B1($s1==14) obj2=0x" << std::hex << obj2Val << std::dec << std::endl;
            }
        }
        // I.83 addendum-8 probe (a): func_281A50 (interface setter) call logging — $a0 + source PC.
        // Discriminates who sets the interface at battle entry ($s1=1 origin) and whether any call
        // passes $a0=22/14/15 (which would reach the B1/B2 switch to a49f0/entry22). The battle caller
        // 0x288EBC passes $a0=0 (->table[0]=0x28c180, NOT battle setup), so battle dispatch=table[1]
        // came from another caller. Transition-aggregated (log on ($a0,source) change), capped 64,
        // observation-only, env-gated (PS2X_ENTRY_TRACE), default OFF.
        static uint64_t s_ifaceSetCalls = 0u;
        static uint32_t s_ifaceSetLastA0 = 0xFFFFFFFFu;
        static uint32_t s_ifaceSetLastSource = 0xFFFFFFFFu;
        static uint32_t s_ifaceSetReports = 0u;
        if (targetPc == 0x281A50u)
        {
            ++s_ifaceSetCalls;
            const uint32_t a0 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0));
            if ((a0 != s_ifaceSetLastA0 || sourcePc != s_ifaceSetLastSource) && s_ifaceSetReports < 64u)
            {
                s_ifaceSetLastA0 = a0;
                s_ifaceSetLastSource = sourcePc;
                ++s_ifaceSetReports;
                std::cerr << "[iface-set] vblank=" << vblankNow
                          << " a0=0x" << std::hex << a0
                          << " source=0x" << sourcePc
                          << " obj2=0x" << obj2Val
                          << " calls=" << std::dec << s_ifaceSetCalls << std::endl;
            }
        }
        // I.83 addendum-11 probe: func_281A40 (sole [obj+4] interface-request writer) call
        // logging — $a0 (requested interface) + caller (sourcePc = the `jal func_281A40` site)
        // + $ra + vblank + scene + obj2. Discriminates which interface requests fire around
        // battle entry and specifically whether the 14-requester (0x2a7114) / 15-requester
        // (0x2a9b74) in the part_015 battle region are reached: those would appear as
        // caller=0x2a7114/0x2a9b74 with a0=0xe/0xf (the B1/B2 remap triggers to entry 22).
        // Transition-aggregated on (a0,caller) change, capped 128; a0==14/15 also counted for
        // the milestone dump so repeats are never fully hidden. Observation-only (read-only, no
        // guest-state write), env-gated (PS2X_ENTRY_TRACE via enclosing block), default OFF.
        static uint64_t s_a40Calls = 0u;
        static uint64_t s_a40Req14 = 0u;
        static uint64_t s_a40Req15 = 0u;
        static uint32_t s_a40LastA0 = 0xFFFFFFFFu;
        static uint32_t s_a40LastSource = 0xFFFFFFFFu;
        static uint32_t s_a40Reports = 0u;
        if (targetPc == 0x281A40u)
        {
            ++s_a40Calls;
            const uint32_t a40a0 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0));
            const uint32_t a40ra = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0));
            if (a40a0 == 0xEu) { ++s_a40Req14; }
            if (a40a0 == 0xFu) { ++s_a40Req15; }
            if ((a40a0 != s_a40LastA0 || sourcePc != s_a40LastSource) && s_a40Reports < 128u)
            {
                s_a40LastA0 = a40a0;
                s_a40LastSource = sourcePc;
                ++s_a40Reports;
                std::cerr << "[a40-req] vblank=" << vblankNow
                          << " a0=0x" << std::hex << a40a0
                          << " caller=0x" << sourcePc
                          << " ra=0x" << a40ra
                          << " obj2=0x" << obj2Val
                          << " scene=0x" << sceneEnum
                          << " calls=" << std::dec << s_a40Calls << std::endl;
            }
        }
        if ((sceneEnum != s_lastSceneEnum || gate8744 != s_lastGate8744 || gate874c != s_lastGate874c)
            && s_sceneStateReports < 256u)
        {
            s_lastSceneEnum = sceneEnum;
            s_lastGate8744 = gate8744;
            s_lastGate874c = gate874c;
            ++s_sceneStateReports;
            std::cerr << "[scene-state] vblank=" << vblankNow
                      << " scene=0x" << std::hex << sceneEnum
                      << " gate8744=0x" << gate8744
                      << " gate874c=0x" << gate874c << std::dec << std::endl;
        }
        // Periodic milestone dump every 128 vblank (fixed interval, not per-frame): poll count + scene/gate snapshot.
        if (m_eeScheduler && vblankNow >= s_pollDumpVblank + 128ull)
        {
            s_pollDumpVblank = vblankNow;
            std::cerr << "[entry-trace] vblank=" << vblankNow
                      << " poll146c70=" << s_poll146c70Count
                      << " mdisp_invk=" << s_mdispInvkCount
                      << " mdisp_exec=" << s_mdispExecCount
                      << " switch_a3020=" << s_switchA3020Calls
                      << " switch_a3020b1=" << s_switchA3020B1
                      << " switch_a4230=" << s_switchA4230Calls
                      << " iface_set=" << s_ifaceSetCalls
                      << " a40_calls=" << s_a40Calls
                      << " a40_14=" << s_a40Req14
                      << " a40_15=" << s_a40Req15
                      << " obj2=0x" << std::hex << obj2Val
                      << " scene=0x" << sceneEnum
                      << " gate8744=0x" << gate8744
                      << " gate874c=0x" << gate874c << std::dec << std::endl;
        }
        const uint32_t entrySlot =
            (targetPc == 0x2a3930u) ? 0u :
            (targetPc == 0x2a46b0u) ? 1u :
            (targetPc == 0x2a49f0u) ? 2u :
            (targetPc == 0x29fea0u) ? 3u :
            (targetPc == 0x2a3090u) ? 4u :
            (targetPc == 0x2a3870u) ? 5u :
            (targetPc == 0x2b9810u) ? 6u :
            (targetPc == 0x2b9df0u) ? 7u :
            (targetPc == 0x2b9b60u) ? 8u :
            (targetPc == 0x2a3780u) ? 9u :
            (targetPc == 0x2a3e30u) ? 10u : 11u;
        if (entrySlot < 11u)
        {
            if (s_entryTraceReports >= 512u)
            {
                if (!s_entryTraceCapAnnounced)
                {
                    s_entryTraceCapAnnounced = true;
                    std::cerr << "[entry-trace] cap=512 reached - suppressing further lines" << std::endl;
                }
            }
            else
            {
                const uint32_t a0 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0));
                uint32_t phase = 0xFFFFFFFFu;
                uint32_t plusC = 0xFFFFFFFFu;
                if (rdram && a0 <= PS2_RAM_SIZE - 0x10u)
                {
                    std::memcpy(&phase, rdram + a0 + 0x08u, sizeof(phase));
                    std::memcpy(&plusC, rdram + a0 + 0x0Cu, sizeof(plusC));
                }
                uint32_t req8774 = 0xFFFFFFFFu;
                if (rdram)
                {
                    req8774 = rdram[0x2FC7E4u];
                }
                if (s_entryTracePhase[entrySlot] != phase ||
                    s_entryTracePlusC[entrySlot] != plusC ||
                    s_entryTraceReq8774[entrySlot] != req8774)
                {
                    s_entryTracePhase[entrySlot] = phase;
                    s_entryTracePlusC[entrySlot] = plusC;
                    s_entryTraceReq8774[entrySlot] = req8774;
                    ++s_entryTraceReports;
                    const uint64_t vblank = m_eeScheduler ? m_eeScheduler->currentVSyncTick() : 0ull;
                    std::cerr << "[entry-trace] vblank=" << vblank
                              << " target=0x" << std::hex << targetPc
                              << " source=0x" << sourcePc
                              << " kind=" << describeGuestBranchKind(kind)
                              << " a0=0x" << a0
                              << " phase=0x" << phase
                              << " plusC=0x" << plusC
                              << std::dec
                              << " req8774=" << req8774
                              << " poll146c70=" << s_poll146c70Count << std::endl;
                }
            }
        }
    }

    // Every inter-function transfer is also a deterministic EE safe point.
    // Backward edges inside generated functions use eeCheckpointDue(), while
    // this charge bounds straight-line call chains that have no local loop.
    if (m_eeScheduler && m_eeScheduler->checkpointDue(EeScheduler::kGuestDispatchCycles))
    {
        if (ps2BlockDiag::enabled())
        {
            ps2BlockDiag::branchYield().fetch_add(1u, std::memory_order_relaxed);
        }
        return false;
    }

    static uint32_t watchCallReports = 0u;
    constexpr uint32_t kMaxWatchCallReports = 256u;
    if (ps2_log::watch_call_diag_enabled() && watchCallReports < kMaxWatchCallReports && (targetPc == 0x27F8E0u || targetPc == 0x28E300u || targetPc == 0x115038u || targetPc == 0x115168u || targetPc == 0x297FE0u || targetPc == 0x292250u))
    {
        watchCallReports++;
        const uint32_t callerSp = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[29], 0));
        uint32_t savedRaAddr = 0u;
        if (targetPc == 0x27F8E0u || targetPc == 0x115038u || targetPc == 0x297FE0u)
        {
            savedRaAddr = callerSp - 0x10u;
        }
        else if (targetPc == 0x28E300u)
        {
            savedRaAddr = callerSp - 0x30u;
        }
        else if (targetPc == 0x292250u)
        {
            savedRaAddr = callerSp - 0x50u;
        }

        std::cerr << "[dispatch:watch-call] target=0x" << std::hex << targetPc
                  << " source=0x" << sourcePc
                  << " fallthrough=0x" << fallthroughPc
                  << " kind=" << describeGuestBranchKind(kind)
                  << " ra=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0))
                  << " sp=0x" << callerSp
                  << " savedRaAddr=0x" << savedRaAddr
                  << " a0=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0))
                  << " a1=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[5], 0))
                  << " a2=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[6], 0))
                  << " s0=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[16], 0))
                  << " s1=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[17], 0))
                  << " trace=" << formatDispatchHistory()
                  << std::dec << std::endl;
    }

    // R010 diagnostic only (KI-20261126-13): bounded dump of the sub_001CDD40 record
    // detach entry and the sub_001CE6D0 link accessor walk. No behaviour change.
    if (r010DispatchDiagEnabled() && (targetPc == 0x1CDD40u || targetPc == 0x1CE6D0u))
    {
        static uint32_t r010DetachReports = 0u;
        static uint32_t r010WalkReports = 0u;
        constexpr uint32_t kMaxR010DetachReports = 12u;
        constexpr uint32_t kMaxR010WalkReports = 60u;

        auto r010ReadU32 = [rdram](uint32_t addr, uint32_t &out) -> bool
        {
            if (!rdram || addr > PS2_RAM_SIZE - sizeof(uint32_t))
            {
                out = 0u;
                return false;
            }

            std::memcpy(&out, rdram + addr, sizeof(uint32_t));
            return true;
        };

        const uint32_t r010Gp = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[28], 0));
        uint32_t r010Pool = 0u;
        r010ReadU32(r010Gp - 0x7BB0u, r010Pool);

        if (targetPc == 0x1CDD40u && r010DetachReports < kMaxR010DetachReports)
        {
            r010DetachReports++;
            r010WalkReports = 0u;

            const uint32_t rec = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0));
            uint32_t w10 = 0u;
            uint32_t w5c = 0u;
            uint32_t w60 = 0u;
            uint32_t flags = 0u;
            r010ReadU32(rec + 0x10u, w10);
            r010ReadU32(rec + 0x5cu, w5c);
            r010ReadU32(rec + 0x60u, w60);
            r010ReadU32(rec + 0x24u, flags);

            std::cerr << "[r010:detach] rec=0x" << std::hex << rec
                      << " pool=0x" << r010Pool
                      << " key=0x" << (w10 & 0xFFFFu)
                      << " parent=0x" << ((w5c >> 16) & 0xFFFFu)
                      << " child=0x" << (w60 & 0xFFFFu)
                      << " next=0x" << ((w60 >> 16) & 0xFFFFu)
                      << " flags=0x" << (flags & 0xFFFFu)
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x1CE6D0u && r010WalkReports < kMaxR010WalkReports)
        {
            r010WalkReports++;

            const uint32_t idx = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0));
            const uint32_t ptr = static_cast<uint32_t>(static_cast<int32_t>(idx) * 236) + r010Pool;

            std::cerr << "[r010:walk] idx=" << static_cast<int32_t>(idx)
                      << " pool=0x" << std::hex << r010Pool
                      << " ptr=0x" << ptr
                      << std::dec << std::endl;
        }
    }

    {
        static const bool rpcTargetDiagEnabled = std::getenv("PS2X_MAIN_RPC_TARGET_DIAG") != nullptr;
        static const uint32_t rpcTargetDiagMax = []() -> uint32_t
        {
            const char *raw = std::getenv("PS2X_MAIN_RPC_TARGET_DIAG_MAX");
            const uint32_t value = raw != nullptr ? static_cast<uint32_t>(std::strtoul(raw, nullptr, 10)) : 64u;
            return value != 0u ? value : 64u;
        }();

        static uint32_t rpcTarget123790Total = 0u;
        static uint32_t rpcTarget2984B4Total = 0u;
        static uint32_t rpcTarget2988D0Total = 0u;
        static uint32_t rpcTarget123790Logged = 0u;
        static uint32_t rpcTarget2984B4Logged = 0u;
        static uint32_t rpcTarget2988D0Logged = 0u;
        static uint32_t rpcTarget123790Summary = 0u;
        static uint32_t rpcTarget2984B4Summary = 0u;
        static uint32_t rpcTarget2988D0Summary = 0u;
        static uint32_t mainDirectCallTotal = 0u;
        static uint32_t mainDirectCallLogged = 0u;
        static uint32_t mainDirectCallSummary = 0u;

        if (rpcTargetDiagEnabled && (targetPc == 0x123790u || targetPc == 0x2984B4u || targetPc == 0x2988D0u))
        {
            uint32_t *total = nullptr;
            uint32_t *logged = nullptr;
            uint32_t *summary = nullptr;
            const char *label = "other";
            if (targetPc == 0x123790u)
            {
                total = &rpcTarget123790Total;
                logged = &rpcTarget123790Logged;
                summary = &rpcTarget123790Summary;
                label = "main-123790";
            }
            else if (targetPc == 0x2984B4u)
            {
                total = &rpcTarget2984B4Total;
                logged = &rpcTarget2984B4Logged;
                summary = &rpcTarget2984B4Summary;
                label = "thread2-wait-return-2984b4";
            }
            else if (targetPc == 0x2988D0u)
            {
                total = &rpcTarget2988D0Total;
                logged = &rpcTarget2988D0Logged;
                summary = &rpcTarget2988D0Summary;
                label = "thread2-rpc-2988d0";
            }

            if (total != nullptr)
            {
                *total += 1u;
                const bool directBoundary = targetPc == 0x123790u && sourcePc == 0x28A1B4u && kind == GuestBranchKind::DirectCall;
                if (directBoundary)
                    mainDirectCallTotal += 1u;

                auto r010RpcReadU32 = [rdram](uint32_t addr, uint32_t &out) -> bool
                {
                    if (!rdram || addr > PS2_RAM_SIZE - sizeof(uint32_t))
                    {
                        out = 0u;
                        return false;
                    }
                    std::memcpy(&out, rdram + addr, sizeof(uint32_t));
                    return true;
                };

                const uint32_t r010RpcGp = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[28], 0));
                uint32_t r010RpcProduce = 0u;
                uint32_t r010RpcConsume = 0u;
                uint32_t r010RpcSema = 0u;
                uint32_t r010RpcThread = 0u;
                uint32_t r010RpcFlag = 0u;
                uint32_t r010RpcMgr = 0u;
                uint32_t r010RpcIndexA = 0u;
                uint32_t r010RpcIndexB = 0u;
                uint32_t r010RpcS110 = 0u;
                uint32_t r010RpcS114 = 0u;
                uint32_t r010RpcS118 = 0u;
                uint32_t r010RpcS120 = 0u;

                r010RpcReadU32(r010RpcGp - 0x78D4u, r010RpcProduce);
                r010RpcReadU32(r010RpcGp - 0x78D8u, r010RpcConsume);
                r010RpcReadU32(r010RpcGp - 0x7D94u, r010RpcSema);
                r010RpcReadU32(r010RpcGp - 0x7D98u, r010RpcThread);
                r010RpcReadU32(r010RpcGp - 0x7AA8u, r010RpcFlag);
                r010RpcReadU32(r010RpcGp - 0x7BB0u, r010RpcMgr);
                r010RpcReadU32(r010RpcGp - 0x78E4u, r010RpcIndexA);
                r010RpcReadU32(r010RpcGp - 0x78D0u, r010RpcIndexB);
                r010RpcReadU32(0x30B110u, r010RpcS110);
                r010RpcReadU32(0x30B114u, r010RpcS114);
                r010RpcReadU32(0x30B118u, r010RpcS118);
                r010RpcReadU32(0x30B120u, r010RpcS120);

                if (logged != nullptr && *logged < rpcTargetDiagMax)
                {
                    ++*logged;
                    std::cerr << "[r010:rpc-target] label=" << label
                              << " target=0x" << std::hex << targetPc
                              << " source=0x" << sourcePc
                              << " kind=" << describeGuestBranchKind(kind)
                              << " target_total=" << std::dec << *total
                              << " direct_total=" << mainDirectCallTotal
                              << " a0=" << static_cast<int32_t>(_mm_extract_epi32(ctx->r[4], 0))
                              << " a1=" << static_cast<int32_t>(_mm_extract_epi32(ctx->r[5], 0))
                              << " produce=" << static_cast<int32_t>(r010RpcProduce)
                              << " consume=" << static_cast<int32_t>(r010RpcConsume)
                              << " index_a=" << std::hex << r010RpcIndexA
                              << " index_b=" << r010RpcIndexB
                              << " flag=" << std::dec << static_cast<int32_t>(r010RpcFlag)
                              << " mgr=0x" << std::hex << r010RpcMgr
                              << " sema=0x" << r010RpcSema
                              << " pumpThread=" << std::dec << static_cast<int32_t>(r010RpcThread)
                              << " s30b110=0x" << std::hex << r010RpcS110
                              << " s30b114=0x" << r010RpcS114
                              << " s30b118=0x" << r010RpcS118
                              << " s30b120=0x" << r010RpcS120
                              << std::dec << std::endl;
                }

                if (summary != nullptr && *total % 256u == 0u && *summary < 8u)
                {
                    ++*summary;
                    std::cerr << "[r010:rpc-target-summary] label=" << label
                              << " target=0x" << std::hex << targetPc
                              << " target_total=" << std::dec << *total
                              << " direct_total=" << mainDirectCallTotal
                              << std::endl;
                }

                if (directBoundary)
                {
                    if (mainDirectCallLogged < 32u)
                    {
                        ++mainDirectCallLogged;
                        std::cerr << "[r010:main-direct-call] source=0x" << std::hex << sourcePc
                                  << " target=0x" << targetPc
                                  << " return=0x" << fallthroughPc
                                  << " kind=" << describeGuestBranchKind(kind)
                                  << " direct_total=" << std::dec << mainDirectCallTotal
                                  << " ra=0x" << std::hex << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0))
                                  << std::dec
                                  << " produce=" << static_cast<int32_t>(r010RpcProduce)
                                  << " consume=" << static_cast<int32_t>(r010RpcConsume)
                                  << " index_a=" << std::hex << r010RpcIndexA
                                  << " index_b=" << r010RpcIndexB
                                  << " mgr=0x" << r010RpcMgr
                                  << " sema=0x" << r010RpcSema
                                  << " pumpThread=" << std::dec << static_cast<int32_t>(r010RpcThread)
                                  << std::endl;
                    }

                    if (mainDirectCallTotal % 256u == 0u && mainDirectCallSummary < 8u)
                    {
                        ++mainDirectCallSummary;
                        std::cerr << "[r010:main-direct-call-summary] direct_total=" << mainDirectCallTotal << std::endl;
                    }
                }
            }
        }
    }

    // Wall diagnostic A (2026-12-05, task main-wall-sema-pump-scheduler-diag): observation
    // only, no behavior change. When a branch reaches the unregistered return stub 0x1e1a70
    // (the current main wall), log the handler-dispatch call site (jalr $a0 at 0x1d5754 in
    // sub_001D5720), its gate ([gp-0x7BA4] -> [+0xC4]) and the caller's saved ra, to identify
    // the caller and condition that lead main to call 0x1e1a70.
    {
        static const bool wallDiagAEnabled = std::getenv("PS2X_WALL_DIAG") != nullptr;
        static uint32_t wallDiagAReports = 0u;
        constexpr uint32_t kMaxWallDiagA = 16u;
        if (wallDiagAEnabled && targetPc == 0x1e1a70u && wallDiagAReports < kMaxWallDiagA)
        {
            ++wallDiagAReports;
            auto wallReadU32 = [rdram](uint32_t addr) -> uint32_t
            {
                if (!rdram || addr > PS2_RAM_SIZE - sizeof(uint32_t))
                {
                    return 0u;
                }
                uint32_t value = 0u;
                std::memcpy(&value, rdram + addr, sizeof(value));
                return value;
            };
            const uint32_t wallA0 = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0));
            const uint32_t wallV1Gate = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[3], 0));
            const uint32_t wallGp = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[28], 0));
            const uint32_t wallSp = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[29], 0));
            const uint32_t wallRa = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[31], 0));
            const uint32_t wallGatePtr = wallReadU32(wallGp - 0x7BA4u);
            const uint32_t wallGateVal = wallReadU32(wallGatePtr + 0xC4u);
            const uint32_t wallCallerRa = wallReadU32(wallSp);
            std::cerr << "[wall-diag-a] source=0x" << std::hex << sourcePc
                      << " target=0x" << targetPc
                      << " kind=" << describeGuestBranchKind(kind)
                      << " fallthrough=0x" << fallthroughPc
                      << " a0=0x" << wallA0
                      << " v1_gate=0x" << wallV1Gate
                      << " gatePtr_gp-7BA4=0x" << wallGatePtr
                      << " gateVal_ptr+C4=0x" << wallGateVal
                      << " callerRa_sp=0x" << wallCallerRa
                      << " ra=0x" << wallRa
                      << " gp=0x" << wallGp
                      << " sp=0x" << wallSp
                      << " report=" << std::dec << wallDiagAReports
                      << std::endl;
        }
    }

    // R010 diagnostic only (KI-20261126-13): bounded dump of the request-table
    // registration, its pump thread entry/body, and the completion cursors.
    if (r010DispatchDiagEnabled() && (targetPc == 0x29B640u || targetPc == 0x29C340u || targetPc == 0x29D7B0u || targetPc == 0x29D7D0u || targetPc == 0x1CEC50u || targetPc == 0x1CEBF0u || targetPc == 0x1CFE30u))
    {
        static uint32_t r010InitReports = 0u;
        static uint32_t r010RegisterReports = 0u;
        static uint32_t r010PumpEntryReports = 0u;
        static uint32_t r010PumpBodyReports = 0u;
        static uint32_t r010MgrCreateReports = 0u;
        static uint32_t r010MgrDestroyReports = 0u;
        static uint32_t r010RecInitReports = 0u;
        constexpr uint32_t kMaxR010MgrReports = 24u;
        constexpr uint32_t kMaxR010RecInitReports = 24u;
        constexpr uint32_t kMaxR010InitReports = 4u;
        constexpr uint32_t kMaxR010RegisterReports = 24u;
        constexpr uint32_t kMaxR010PumpEntryReports = 8u;
        constexpr uint32_t kMaxR010PumpBodyReports = 24u;

        auto r010CbReadU32 = [rdram](uint32_t addr, uint32_t &out) -> bool
        {
            if (!rdram || addr > PS2_RAM_SIZE - sizeof(uint32_t))
            {
                out = 0u;
                return false;
            }

            std::memcpy(&out, rdram + addr, sizeof(uint32_t));
            return true;
        };

        const uint32_t r010CbGp = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[28], 0));
        uint32_t r010Produce = 0u;
        uint32_t r010Consume = 0u;
        uint32_t r010Sema = 0u;
        uint32_t r010Thread = 0u;
        uint32_t r010Flag = 0u;
        r010CbReadU32(r010CbGp - 0x78D4u, r010Produce);
        r010CbReadU32(r010CbGp - 0x78D8u, r010Consume);
        r010CbReadU32(r010CbGp - 0x7D94u, r010Sema);
        r010CbReadU32(r010CbGp - 0x7D98u, r010Thread);
        r010CbReadU32(r010CbGp - 0x7AA8u, r010Flag);
        uint32_t r010Mgr = 0u;
        r010CbReadU32(r010CbGp - 0x7BB0u, r010Mgr);
        uint32_t r010IndexA = 0u;
        uint32_t r010IndexB = 0u;
        r010CbReadU32(r010CbGp - 0x78E4u, r010IndexA);
        r010CbReadU32(r010CbGp - 0x78D0u, r010IndexB);
        static uint32_t r010Main123790Reports = 0u;
        static uint32_t r010Thread2WaitReturnReports = 0u;
        static uint32_t r010Thread2RpcReports = 0u;

        if (targetPc == 0x29B640u && r010InitReports < kMaxR010InitReports)
        {
            r010InitReports++;
            std::cerr << "[r010:reqinit] source=0x" << std::hex << sourcePc
                      << " produce=" << std::dec << static_cast<int32_t>(r010Produce)
                      << " consume=" << static_cast<int32_t>(r010Consume)
                      << " sema=0x" << std::hex << r010Sema
                      << " pumpThread=" << std::dec << static_cast<int32_t>(r010Thread)
                      << std::endl;
        }
        else if (targetPc == 0x29C340u && r010RegisterReports < kMaxR010RegisterReports)
        {
            r010RegisterReports++;
            std::cerr << "[r010:register] source=0x" << std::hex << sourcePc
                      << " id=" << std::dec << static_cast<int32_t>(_mm_extract_epi32(ctx->r[4], 0))
                      << " cb=0x" << std::hex << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[7], 0))
                      << " produce=" << std::dec << static_cast<int32_t>(r010Produce)
                      << " consume=" << static_cast<int32_t>(r010Consume)
                      << " sema=0x" << std::hex << r010Sema
                      << " flag=" << std::dec << static_cast<int32_t>(r010Flag)
                      << std::endl;
        }
        else if (targetPc == 0x29D7B0u && r010PumpEntryReports < kMaxR010PumpEntryReports)
        {
            r010PumpEntryReports++;
            std::cerr << "[r010:pump-entry] source=0x" << std::hex << sourcePc
                      << " kind=" << describeGuestBranchKind(kind)
                      << " produce=" << std::dec << static_cast<int32_t>(r010Produce)
                      << " consume=" << static_cast<int32_t>(r010Consume)
                      << std::endl;
        }
        else if (targetPc == 0x29D7D0u && r010PumpBodyReports < kMaxR010PumpBodyReports)
        {
            r010PumpBodyReports++;
            std::cerr << "[r010:pump-body] source=0x" << std::hex << sourcePc
                      << " produce=" << std::dec << static_cast<int32_t>(r010Produce)
                      << " consume=" << static_cast<int32_t>(r010Consume)
                      << " sema=0x" << std::hex << r010Sema
                      << " flag=" << std::dec << static_cast<int32_t>(r010Flag)
                      << std::endl;
        }
        else if (targetPc == 0x1CEC50u && r010MgrCreateReports < kMaxR010MgrReports)
        {
            r010MgrCreateReports++;
            std::cerr << "[r010:mgr-create] source=0x" << std::hex << sourcePc
                      << " mgrBefore=0x" << r010Mgr
                      << " produce=" << std::dec << static_cast<int32_t>(r010Produce)
                      << " consume=" << static_cast<int32_t>(r010Consume)
                      << " index_a=" << std::hex << r010IndexA
                      << " index_b=" << r010IndexB
                      << " sema=0x" << r010Sema
                      << " pumpThread=" << std::dec << static_cast<int32_t>(r010Thread)
                      << " flag=" << static_cast<int32_t>(r010Flag)
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x1CEBF0u && r010MgrDestroyReports < kMaxR010MgrReports)
        {
            r010MgrDestroyReports++;
            std::cerr << "[r010:mgr-destroy] source=0x" << std::hex << sourcePc
                      << " mgrBefore=0x" << r010Mgr
                      << " produce=" << std::dec << static_cast<int32_t>(r010Produce)
                      << " consume=" << static_cast<int32_t>(r010Consume)
                      << " index_a=" << std::hex << r010IndexA
                      << " index_b=" << r010IndexB
                      << " sema=0x" << r010Sema
                      << " pumpThread=" << std::dec << static_cast<int32_t>(r010Thread)
                      << " flag=" << static_cast<int32_t>(r010Flag)
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x1CFE30u && r010RecInitReports < kMaxR010RecInitReports)
        {
            r010RecInitReports++;
            std::cerr << "[r010:rec-init] a0=0x" << std::hex
                      << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0))
                      << " mgr=0x" << r010Mgr
                      << " produce=" << std::dec << static_cast<int32_t>(r010Produce)
                      << " consume=" << static_cast<int32_t>(r010Consume)
                      << " index_a=" << std::hex << r010IndexA
                      << " index_b=" << r010IndexB
                      << " sema=0x" << r010Sema
                      << " pumpThread=" << std::dec << static_cast<int32_t>(r010Thread)
                      << " flag=" << static_cast<int32_t>(r010Flag)
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x123790u && r010Main123790Reports < 24u)
        {
            r010Main123790Reports++;
            uint32_t s110 = 0u, s114 = 0u, s118 = 0u, s120 = 0u;
            r010CbReadU32(0x30B110u, s110);
            r010CbReadU32(0x30B114u, s114);
            r010CbReadU32(0x30B118u, s118);
            r010CbReadU32(0x30B120u, s120);
            std::cerr << "[r010:main-123790] source=0x" << std::hex << sourcePc
                      << " produce=" << std::dec << static_cast<int32_t>(r010Produce)
                      << " consume=" << static_cast<int32_t>(r010Consume)
                      << " index_a=" << std::hex << r010IndexA
                      << " index_b=" << r010IndexB
                      << " flag=" << std::dec << static_cast<int32_t>(r010Flag)
                      << " mgr=0x" << std::hex << r010Mgr
                      << " s30b110=0x" << s110
                      << " s30b114=0x" << s114
                      << " s30b118=0x" << s118
                      << " s30b120=0x" << s120
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x2984B4u && r010Thread2WaitReturnReports < 24u)
        {
            r010Thread2WaitReturnReports++;
            std::cerr << "[r010:thread2-wait-return] source=0x" << std::hex << sourcePc
                      << " produce=" << std::dec << static_cast<int32_t>(r010Produce)
                      << " consume=" << static_cast<int32_t>(r010Consume)
                      << " index_a=" << std::hex << r010IndexA
                      << " index_b=" << r010IndexB
                      << " flag=" << std::dec << static_cast<int32_t>(r010Flag)
                      << " sema=0x" << std::hex << r010Sema
                      << " pumpThread=" << std::dec << static_cast<int32_t>(r010Thread)
                      << std::endl;
        }
        else if (targetPc == 0x2988D0u && r010Thread2RpcReports < 40u)
        {
            r010Thread2RpcReports++;
            std::cerr << "[r010:thread2-rpc] source=0x" << std::hex << sourcePc
                      << " a0=" << std::dec << static_cast<int32_t>(_mm_extract_epi32(ctx->r[4], 0))
                      << " a1=" << static_cast<int32_t>(_mm_extract_epi32(ctx->r[5], 0))
                      << " produce=" << static_cast<int32_t>(r010Produce)
                      << " consume=" << static_cast<int32_t>(r010Consume)
                      << " flag=" << std::dec << static_cast<int32_t>(r010Flag)
                      << std::endl;
        }
    }

    // R010 diagnostic only (KI-20261126-13): every branch dispatched from inside
    // dlmalloc malloc (0x119CB8-0x11A3A0), to see which internal path really runs.
    if (r010DispatchDiagEnabled() && sourcePc >= 0x119CB8u && sourcePc <= 0x11A3A0u)
    {
        static uint32_t r010MallocTraceReports = 0u;
        if (r010MallocTraceReports < 40u)
        {
            r010MallocTraceReports++;
            std::cerr << "[r010:dl-trace] src=0x" << std::hex << sourcePc
                      << " dst=0x" << targetPc
                      << " kind=" << (isCall ? "call" : "other")
                      << " v0=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[2], 0))
                      << " s1=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[17], 0))
                      << std::dec << std::endl;
        }
    }

    // R010 diagnostic only (KI-20261126-13): bounded dump of the guest heap arena
    // init, the arena provider call, the heap teardown, and func_11F210 failures.
    if (r010DispatchDiagEnabled() && (targetPc == 0x11F570u || targetPc == 0x11F540u || targetPc == 0x119830u || targetPc == 0x11EB00u || targetPc == 0x102E60u || targetPc == 0x119CB8u || targetPc == 0x119A60u || targetPc == 0x11C270u || targetPc == 0x11A818u || targetPc == 0x11F5ACu))
    {
        static uint32_t r010HeapInitReports = 0u;
        static uint32_t r010HeapFreeReports = 0u;
        static uint32_t r010ArenaReports = 0u;
        static uint32_t r010AllocFailReports = 0u;
        static uint32_t r010ChainReports = 0u;
        static uint32_t r010MallocReturnReports = 0u;
        constexpr uint32_t kMaxR010HeapReports = 4u;
        constexpr uint32_t kMaxR010AllocFailReports = 12u;
        constexpr uint32_t kMaxR010ChainReports = 12u;
        constexpr uint32_t kMaxR010MallocReturnReports = 4u;

        auto r010HeapReadU32 = [rdram](uint32_t addr, uint32_t &out) -> bool
        {
            if (!rdram || addr > PS2_RAM_SIZE - sizeof(uint32_t))
            {
                out = 0u;
                return false;
            }

            std::memcpy(&out, rdram + addr, sizeof(uint32_t));
            return true;
        };

        uint32_t r010MallocCtl = 0u;
        uint32_t r010HeapBase = 0u;
        uint32_t r010HeapEnd = 0u;
        uint32_t r010HeapSize = 0u;
        uint32_t r010HeapUsed = 0u;
        uint32_t r010FreeHead = 0u;
        uint32_t r010FreeCount = 0u;
        uint32_t r010UsedCount = 0u;
        uint32_t r010SbrkCur = 0u;
        r010HeapReadU32(0x2C81C8u, r010MallocCtl);
        r010HeapReadU32(0x2C4B0Cu, r010SbrkCur);
        r010HeapReadU32(0x3088D0u, r010HeapBase);
        r010HeapReadU32(0x3088D4u, r010HeapEnd);
        r010HeapReadU32(0x3088D8u, r010HeapSize);
        r010HeapReadU32(0x3088DCu, r010HeapUsed);
        r010HeapReadU32(0x3088ECu, r010FreeHead);
        r010HeapReadU32(0x3088F0u, r010FreeCount);
        r010HeapReadU32(0x3088FCu, r010UsedCount);

        if (targetPc == 0x11F570u && r010HeapInitReports < kMaxR010HeapReports)
        {
            r010HeapInitReports++;
            std::cerr << "[r010:heap-init] source=0x" << std::hex << sourcePc
                      << " want=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0))
                      << " mallocCtl=0x" << r010MallocCtl
                      << " heapBase=0x" << r010HeapBase
                      << " heapSize=0x" << r010HeapSize
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x11F540u && r010HeapFreeReports < kMaxR010HeapReports)
        {
            r010HeapFreeReports++;
            std::cerr << "[r010:heap-free] source=0x" << std::hex << sourcePc
                      << " heapBase=0x" << r010HeapBase
                      << " heapSize=0x" << r010HeapSize
                      << " used=0x" << r010HeapUsed
                      << " freeCount=" << std::dec << static_cast<int32_t>(r010FreeCount)
                      << std::endl;
        }
        else if (targetPc == 0x119830u && r010ArenaReports < kMaxR010HeapReports)
        {
            r010ArenaReports++;
            std::cerr << "[r010:arena] source=0x" << std::hex << sourcePc
                      << " align=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0))
                      << " size=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[5], 0))
                      << " mallocCtl=0x" << r010MallocCtl
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x11A818u && r010ChainReports < kMaxR010ChainReports)
        {
            r010ChainReports++;
            std::cerr << "[r010:dl-unlock] source=0x" << std::hex << sourcePc
                      << " s1=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[17], 0))
                      << " v0=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[2], 0))
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x119CB8u && r010ChainReports < kMaxR010ChainReports)
        {
            r010ChainReports++;
            uint32_t r010Top = 0u;
            uint32_t r010TopSize = 0u;
            uint32_t r010BinMap = 0u;
            uint32_t r010MmapLim = 0u;
            r010HeapReadU32(0x2C81E0u, r010Top);
            r010HeapReadU32(r010Top + 4u, r010TopSize);
            r010HeapReadU32(0x2C81DCu, r010BinMap);
            r010HeapReadU32(0x2C85F0u, r010MmapLim);
            std::cerr << "[r010:dlmalloc] source=0x" << std::hex << sourcePc
                      << " nb=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[5], 0))
                      << " top=0x" << r010Top
                      << " topSize=0x" << (r010TopSize & ~3u)
                      << " binMap=0x" << r010BinMap
                      << " w2C85F0=0x" << r010MmapLim
                      << " sbrkCur=0x" << r010SbrkCur
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x11F5ACu && r010MallocReturnReports < kMaxR010MallocReturnReports)
        {
            r010MallocReturnReports++;
            uint32_t r010Top = 0u;
            uint32_t r010TopSize = 0u;
            uint32_t r010BinMap = 0u;
            r010HeapReadU32(0x2C81E0u, r010Top);
            r010HeapReadU32(r010Top + 4u, r010TopSize);
            r010HeapReadU32(0x2C81DCu, r010BinMap);
            std::cerr << "[r010:dl-return] source=0x" << std::hex << sourcePc
                      << " v0=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[2], 0))
                      << " top=0x" << r010Top
                      << " topSize=0x" << (r010TopSize & ~3u)
                      << " binMap=0x" << r010BinMap
                      << " sbrkCur=0x" << r010SbrkCur
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x119A60u && r010ChainReports < kMaxR010ChainReports)
        {
            r010ChainReports++;
            std::cerr << "[r010:sys-alloc] source=0x" << std::hex << sourcePc
                      << " nb=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[5], 0))
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x11C270u && r010ChainReports < kMaxR010ChainReports)
        {
            r010ChainReports++;
            std::cerr << "[r010:hbrk] source=0x" << std::hex << sourcePc
                      << " size=0x" << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[5], 0))
                      << " heapCursor=0x" << r010SbrkCur
                      << " runtimeLimit=0x" << guestHeapLimit()
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x102E60u && r010AllocFailReports < kMaxR010AllocFailReports)
        {
            r010AllocFailReports++;
            const uint32_t r010Want = static_cast<uint32_t>(_mm_extract_epi32(ctx->r[4], 0));
            std::cerr << "[r010:sbrk] want=0x" << std::hex << r010Want
                      << " heapCursor=0x" << r010SbrkCur
                      << " heapNew=0x" << static_cast<uint32_t>(r010SbrkCur + r010Want)
                      << " runtimeBase=0x" << guestHeapBase()
                      << " runtimeEnd=0x" << guestHeapEnd()
                      << " runtimeLimit=0x" << guestHeapLimit()
                      << std::dec << std::endl;
        }
        else if (targetPc == 0x11EB00u && sourcePc == 0x11F4A0u && r010AllocFailReports < kMaxR010AllocFailReports)
        {
            r010AllocFailReports++;
            std::cerr << "[r010:alloc-fail] want=0x" << std::hex
                      << static_cast<uint32_t>(_mm_extract_epi32(ctx->r[18], 0))
                      << " heapBase=0x" << r010HeapBase
                      << " heapEnd=0x" << r010HeapEnd
                      << " heapSize=0x" << r010HeapSize
                      << " used=0x" << r010HeapUsed
                      << " freeHead=0x" << r010FreeHead
                      << " freeCount=" << std::dec << static_cast<int32_t>(r010FreeCount)
                      << " usedCount=" << static_cast<int32_t>(r010UsedCount)
                      << std::endl;
        }
    }

    auto logJumpinDiscoverBoundary = [&](int reason)
    {
        const char *reasonText = "unknown";
        switch (reason)
        {
        case 1:
            reasonText = "ee-scheduler-excluded";
            break;
        case 2:
            reasonText = "bad-target-read";
            break;
        case 3:
            reasonText = "not-jr-ra-nop-stub";
            break;
        case 4:
            reasonText = "not-code-address";
            break;
        case 5:
            reasonText = "vblank-limit";
            break;
        case 6:
            reasonText = "skip-limit";
            break;
        case 7:
            reasonText = "bad-return-address";
            break;
        default:
            break;
        }

        std::cerr << "[jumpin-discover:boundary] kind=" << describeGuestBranchKind(kind)
                  << " target=0x" << std::hex << targetPc
                  << " source=0x" << sourcePc
                  << " reason=" << reasonText
                  << " vblank=" << std::dec << (m_eeScheduler ? m_eeScheduler->currentVSyncTick() : 0ull)
                  << std::endl;
    };

    // Candidate B (PS2X_DISPATCH_FAST_MECH, task 2026-12-18-dispatch-optimization-investigation):
    // resolve the dense function-table slot once per dispatch. Gate ON takes targetFn from the
    // resolved slot (skipping the diagnostic dispatch-history ring push and the second resolution
    // inside lookupFunction); gate OFF keeps lookupFunction() unchanged. directFn == nullptr is
    // equivalent to the former !hasFunction(targetPc) test (same slot computation), so both gates
    // share the identical missing-function path.
    uint32_t fnSlot = 0u;
    const RecompiledFunction directFn =
        generatedFunctionTableSlot(targetPc, fnSlot) ? g_ps2RecompiledFunctionTable[fnSlot] : nullptr;

    if (!isCall)
    {
        if (directFn == nullptr)
        {
            int jumpinReason = 0;
            if (tryJumpinDiscoverSkip(rdram, ctx, targetPc, sourcePc, kind, debugName, jumpinReason))
                return true;

            reportMissingFunction(rdram, ctx, targetPc, sourcePc, kind, debugName);
            if (ps2_log::jumpin_discover_enabled())
            {
                logJumpinDiscoverBoundary(jumpinReason);
                requestStop();
                return false;
            }
        }

        ctx->pc = targetPc;
        return false;
    }

    if (directFn == nullptr)
    {
        int jumpinReason = 0;
        if (tryJumpinDiscoverSkip(rdram, ctx, targetPc, sourcePc, kind, debugName, jumpinReason))
            return true;

        reportMissingFunction(rdram, ctx, targetPc, sourcePc, kind, debugName);
        if (ps2_log::jumpin_discover_enabled())
        {
            logJumpinDiscoverBoundary(jumpinReason);
            requestStop();
            return false;
        }

        const MissingFunctionPolicy policy = missingFunctionPolicy();

        if (policy == MissingFunctionPolicy::SkipCallDebug && isCall)
        {
            ctx->pc = fallthroughPc;
            return true;
        }

        if (policy == MissingFunctionPolicy::ContinueToTarget)
        {
            ctx->pc = targetPc;
            // if you need the app to keep open to open debug pannel change this to false
            return false;
        }

        return false;
    }

    RecompiledFunction targetFn = dispatchFastMechEnabled() ? directFn : lookupFunction(targetPc);
    const uint32_t entryPc = ctx->pc;

    static thread_local uint32_t r004DispatchDepth = 0u;
    static thread_local uint32_t r004DispatchMaxDepth = 0u;
    static uint32_t r004DispatchDepthReports = 0u;
    ++r004DispatchDepth;
    if (r004DispatchDepth > r004DispatchMaxDepth) {
        r004DispatchMaxDepth = r004DispatchDepth;
        if (ps2_log::callback_stack_diag_enabled() && r004DispatchMaxDepth >= 32u && r004DispatchDepthReports < 32u) {
            ++r004DispatchDepthReports;
            std::cerr << "[r004:dispatch-depth] max=" << r004DispatchMaxDepth
                      << " depth=" << r004DispatchDepth
                      << " target=0x" << std::hex << targetPc
                      << " source=0x" << sourcePc
                      << std::dec << std::endl;
        }
    }
    struct DispatchDepthGuard {
        uint32_t &depth;
        explicit DispatchDepthGuard(uint32_t &d) : depth(d) {}
        ~DispatchDepthGuard() { --depth; }
    } dispatchDepthGuard(r004DispatchDepth);

    // Addendum-21 block-diag (observation only): in-flight marker for nested
    // guest-branch target execution (nesting-safe: inner sceCdRead/syscall/
    // readHostRange guards take over and restore this op on exit).
    const ps2BlockDiag::Guard bdBranchGuard(ps2BlockDiag::kOpGuestBranch, targetPc, sourcePc, static_cast<uint32_t>(kind), targetPc);

    // PS2X_PERF_PC_TIME probe: t1 just before the nested guest-function call,
    // t2 just after. (t2-t1) is inclusive of any nested dispatchGuestBranch, so
    // the per-PC sums double-count nested time; the mechanism-only split is
    // (t1-t0) accumulated globally below. Plain stores: distribution data only.
    // PS2X_PERF_PC_TIME_EXCL probe: exclusive (child-subtracted) time. A
    // thread_local stack accumulates each direct child's (t2-t1) into its
    // parent frame when the gate is on; accumulation stays 1-of-61 sampled
    // parents. OFF: one cached bool check, no stack, no extra nowNs.
    static thread_local std::vector<uint64_t> ppcExclStack;
    const bool ppcExcl = ps2FrameProf::perfPcTimeExclEnabled();
    const uint64_t ppcT1 = (ppcSample || ppcExcl) ? ps2FrameProf::nowNs() : 0u;
    if (ppcExcl)
    {
        ppcExclStack.push_back(0u);
    }
    targetFn(rdram, ctx, this);
    if (ppcExcl)
    {
        const uint64_t ppcT2x = ps2FrameProf::nowNs();
        const uint64_t total = ppcT2x - ppcT1;
        const uint64_t childNs = ppcExclStack.back();
        ppcExclStack.pop_back();
        if (!ppcExclStack.empty())
        {
            ppcExclStack.back() += total;
        }
        if (ppcSample)
        {
            const uint64_t excl = total - childNs;
            ps2FrameProf::gPerfBranchExclNs += excl;
            ++ps2FrameProf::gPerfBranchExclSamples;
            if (targetPc >= 0x100000u && targetPc < 0x39B100u)
            {
                const uint32_t ppcSlot = (targetPc - 0x100000u) >> 2;
                ps2FrameProf::gPerfPcExclNs[ppcSlot] += excl;
                ++ps2FrameProf::gPerfPcExclSamples[ppcSlot];
            }
        }
    }
    if (ppcSample)
    {
        const uint64_t ppcT2 = ps2FrameProf::nowNs();
        ps2FrameProf::gPerfBranchPreNs += (ppcT1 - ppcT0);
        ++ps2FrameProf::gPerfBranchPreSamples;
        ps2FrameProf::gPerfBranchFnNs += (ppcT2 - ppcT1);
        ++ps2FrameProf::gPerfBranchFnSamples;
        if (targetPc >= 0x100000u && targetPc < 0x39B100u)
        {
            const uint32_t ppcSlot = (targetPc - 0x100000u) >> 2;
            ps2FrameProf::gPerfPcFnNs[ppcSlot] += (ppcT2 - ppcT1);
            ++ps2FrameProf::gPerfPcFnSamples[ppcSlot];
        }
    }

    if (isStopRequested() || ctx->pc == 0u)
    {
        return false;
    }

    if (ctx->pc == entryPc)
    {
        ctx->pc = fallthroughPc;
    }

    return ctx->pc == fallthroughPc;
}

void PS2Runtime::SignalException(R5900Context *ctx, PS2Exception exception)
{
    if (exception == EXCEPTION_INTEGER_OVERFLOW)
    {
        HandleIntegerOverflow(ctx);
        return;
    }

    raiseCop0Exception(ctx, static_cast<uint32_t>(exception),
                       exception == EXCEPTION_TLB_REFILL);
}

void PS2Runtime::executeVU0Microprogram(uint8_t *rdram, R5900Context *ctx, uint32_t address)
{
    (void)rdram;

    uint8_t *const vu0Code = m_memory.getVU0Code();
    uint8_t *const vu0Data = m_memory.getVU0Data();
    const uint32_t startPC = address & ~0x7u;

    if (!vu0Code || !vu0Data || startPC + 8u > PS2_VU0_CODE_SIZE)
    {
        seedVu0IdleSuccess(ctx);
        return;
    }

    m_vu0.reset();
    copyVu0ContextToState(ctx, m_vu0.state());
    m_vu0.execute(vu0Code, PS2_VU0_CODE_SIZE,
                  vu0Data, PS2_VU0_DATA_SIZE,
                  m_gs, &m_memory,
                  startPC, 0u, ctx->vu0_itop, 4096);
    copyVu0StateToContext(m_vu0.state(), ctx);
}

void PS2Runtime::vu0StartMicroProgram(uint8_t *rdram, R5900Context *ctx, uint32_t address)
{
    // VCALLMS and VCALLMSR both route here.
    executeVU0Microprogram(rdram, ctx, address);
}

void PS2Runtime::handleSyscall(uint8_t *rdram, R5900Context *ctx)
{
    handleSyscall(rdram, ctx, 0);
}

void PS2Runtime::handleSyscall(uint8_t *rdram, R5900Context *ctx, uint32_t encodedSyscallId)
{
    if (ctx->in_delay_slot)
    {
        throw std::runtime_error("Attempted to execute a syscall inside a branch delay slot! "
                                 "This breaks the atomic basic block model and is structurally unsupported by the emulator.");
    }

    const uint32_t syscallId = (encodedSyscallId != 0u)
                                   ? encodedSyscallId
                                   : getRegU32(ctx, 3); // $v1 / $3 is the EE kernel syscall number

    // Addendum-21 block-diag (observation only): in-flight marker + per-id
    // duration aggregates for every syscall. A stall with op=kOpSyscall and a
    // large opAgeUs is a native block inside the syscall handler; the per-id
    // counters expose syscall storms without the MAIN_SEMA_DIAG dedup.
    if (ps2BlockDiag::enabled())
    {
        const ps2BlockDiag::Guard bdGuard(ps2BlockDiag::kOpSyscall, syscallId, getRegU32(ctx, 4), getRegU32(ctx, 5), ctx->pc);
        const uint64_t bdT0 = ps2BlockDiag::nowUs();
        const bool bdHandled = ps2_syscalls::dispatchNumericSyscall(syscallId, rdram, ctx, this);
        const uint64_t bdDur = ps2BlockDiag::nowUs() - bdT0;
        auto &bdAgg = ps2BlockDiag::syscallAgg()[ps2BlockDiag::syscallSlot(syscallId)];
        bdAgg.count.fetch_add(1u, std::memory_order_relaxed);
        uint64_t bdPrev = bdAgg.maxUs.load(std::memory_order_relaxed);
        while (bdDur > bdPrev && !bdAgg.maxUs.compare_exchange_weak(bdPrev, bdDur, std::memory_order_relaxed))
        {
        }
        if (bdDur > ps2BlockDiag::slowThresholdUs())
        {
            ps2BlockDiag::logSlow("syscall", bdDur, syscallId, getRegU32(ctx, 4), ctx->pc);
        }
        if (bdHandled)
        {
            return;
        }
        // God help you
        ps2_syscalls::TODO(rdram, ctx, this, encodedSyscallId);
        return;
    }

    if (ps2_syscalls::dispatchNumericSyscall(syscallId, rdram, ctx, this))
    {
        return;
    }

    // God help you
    ps2_syscalls::TODO(rdram, ctx, this, encodedSyscallId);
}

void PS2Runtime::handleBreak(uint8_t *rdram, R5900Context *ctx)
{
    raiseCop0Exception(ctx, EXCEPTION_BREAKPOINT);
}

void PS2Runtime::drainCompletedDmacHandlers(uint8_t *rdram)
{
    for (uint32_t cause : m_memory.consumeCompletedDmacCauses())
    {
        ps2_syscalls::dispatchDmacHandlersForCause(rdram, this, cause);
    }
}

void PS2Runtime::handleTrap(uint8_t *rdram, R5900Context *ctx)
{
    raiseCop0Exception(ctx, EXCEPTION_TRAP);
}

void PS2Runtime::handleTLBR(uint8_t *rdram, R5900Context *ctx)
{
    uint32_t vpn = 0;
    uint32_t pfn = 0;
    uint32_t mask = 0;
    bool valid = false;

    const uint32_t index = ctx->cop0_index & 0x3Fu;
    if (!m_memory.tlbRead(index, vpn, pfn, mask, valid))
    {
        raiseCop0Exception(ctx, EXCEPTION_RESERVED_INSTRUCTION);
        return;
    }

    // Preserve low ASID bits in EntryHi.
    ctx->cop0_entryhi = (ctx->cop0_entryhi & 0x00000FFFu) | (vpn & 0xFFFFF000u);
    ctx->cop0_entrylo0 = (ctx->cop0_entrylo0 & ~0x03FFFFC2u) |
                         ((pfn & 0x000FFFFFu) << 6) |
                         (valid ? 0x2u : 0u);
    ctx->cop0_pagemask = mask & 0x01FFE000u;
}

void PS2Runtime::handleTLBWI(uint8_t *rdram, R5900Context *ctx)
{
    const uint32_t index = ctx->cop0_index & 0x3Fu;
    const uint32_t vpn = ctx->cop0_entryhi & 0xFFFFF000u;
    const uint32_t pfn = (ctx->cop0_entrylo0 >> 6) & 0x000FFFFFu;
    const uint32_t mask = ctx->cop0_pagemask & 0x01FFE000u;
    const bool valid = (ctx->cop0_entrylo0 & 0x2u) != 0u;

    if (!m_memory.tlbWrite(index, vpn, pfn, mask, valid))
    {
        raiseCop0Exception(ctx, EXCEPTION_RESERVED_INSTRUCTION);
    }
}

void PS2Runtime::handleTLBWR(uint8_t *rdram, R5900Context *ctx)
{
    const uint32_t entryCount = static_cast<uint32_t>(m_memory.tlbEntryCount());
    if (entryCount == 0)
    {
        raiseCop0Exception(ctx, EXCEPTION_RESERVED_INSTRUCTION);
        return;
    }

    const uint32_t wired = std::min(ctx->cop0_wired, entryCount - 1);
    uint32_t random = ctx->cop0_random % entryCount;
    if (random < wired)
    {
        random = wired;
    }

    const uint32_t vpn = ctx->cop0_entryhi & 0xFFFFF000u;
    const uint32_t pfn = (ctx->cop0_entrylo0 >> 6) & 0x000FFFFFu;
    const uint32_t mask = ctx->cop0_pagemask & 0x01FFE000u;
    const bool valid = (ctx->cop0_entrylo0 & 0x2u) != 0u;

    if (!m_memory.tlbWrite(random, vpn, pfn, mask, valid))
    {
        raiseCop0Exception(ctx, EXCEPTION_RESERVED_INSTRUCTION);
        return;
    }

    // Keep COP0 bookkeeping in sync with the selected slot.
    ctx->cop0_index = (ctx->cop0_index & ~0x3Fu) | (random & 0x3Fu);
    ctx->cop0_random = (random <= wired) ? (entryCount - 1) : (random - 1);
}

void PS2Runtime::handleTLBP(uint8_t *rdram, R5900Context *ctx)
{
    const int32_t index = m_memory.tlbProbe(ctx->cop0_entryhi & 0xFFFFF000u);
    if (index >= 0)
    {
        ctx->cop0_index = (ctx->cop0_index & ~0x8000003Fu) |
                          (static_cast<uint32_t>(index) & 0x3Fu);
    }
    else
    {
        // MIPS sets probe failure bit (P) in Index[31].
        ctx->cop0_index |= 0x80000000u;
    }
}

void PS2Runtime::clearLLBit(R5900Context *ctx)
{
    // LL/SC reservation is tracked separately from COP0 Status.
    ctx->llbit = 0;
    ctx->lladdr = 0;
}

uint32_t PS2Runtime::alignGuestHeapValue(uint32_t value, uint32_t alignment)
{
    if (alignment == 0)
    {
        return value;
    }

    const uint32_t mask = alignment - 1u;
    if (value > (std::numeric_limits<uint32_t>::max() - mask))
    {
        return std::numeric_limits<uint32_t>::max();
    }
    return (value + mask) & ~mask;
}

bool PS2Runtime::isGuestHeapAlignmentValid(uint32_t alignment)
{
    return alignment != 0u && (alignment & (alignment - 1u)) == 0u;
}

uint32_t PS2Runtime::normalizeGuestHeapAlignment(uint32_t alignment)
{
    if (!isGuestHeapAlignmentValid(alignment))
    {
        return kGuestHeapDefaultAlignment;
    }
    return std::max(alignment, kGuestHeapDefaultAlignment);
}

uint32_t PS2Runtime::clampGuestHeapBase(uint32_t guestBase) const
{
    uint32_t normalized = guestBase;
    if (normalized >= PS2_RAM_SIZE)
    {
        normalized &= PS2_RAM_MASK;
    }
    const uint32_t hardLimit = std::min(kGuestHeapHardLimit, PS2_RAM_SIZE);
    return std::min(normalized, hardLimit);
}

uint32_t PS2Runtime::clampGuestHeapLimit(uint32_t guestLimit) const
{
    const uint32_t hardLimit = std::min(kGuestHeapHardLimit, PS2_RAM_SIZE);
    if (guestLimit == 0u || guestLimit > hardLimit)
    {
        return hardLimit;
    }
    return guestLimit;
}

bool PS2Runtime::guestHeapCallbackGuardEnabled() const
{
    // Isolated-experiment knob only. Default off keeps the current allocation behavior unchanged.
    static const bool enabled = []()
    {
        const char *value = std::getenv("PS2X_GUEST_HEAP_GUARD");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    return enabled;
}

bool PS2Runtime::asyncCallbackStackOverlapsHeapBlocksLocked(uint32_t start, uint32_t end) const
{
    if (end <= start)
    {
        return false;
    }

    const uint64_t reqStart = static_cast<uint64_t>(start);
    const uint64_t reqEnd = static_cast<uint64_t>(end);

    for (const GuestHeapBlock &block : m_guestHeapBlocks)
    {
        if (block.free)
        {
            continue;
        }

        const uint64_t blockStart = block.addr;
        const uint64_t blockEnd = static_cast<uint64_t>(block.addr) + static_cast<uint64_t>(block.size);
        if (reqStart < blockEnd && reqEnd > blockStart)
        {
            return true;
        }
    }

    return false;
}

void PS2Runtime::updateCallbackStackDiagLocked(uint32_t top)
{
    m_diagCallbackTop.store(top, std::memory_order_relaxed);
    uint32_t cur = m_diagMinCallbackTop.load(std::memory_order_relaxed);
    while (top < cur && !m_diagMinCallbackTop.compare_exchange_weak(cur, top, std::memory_order_relaxed))
    {
    }
    if (ps2_log::callback_stack_diag_enabled())
    {
        const uint64_t maxAllocEnd = m_diagMaxAllocEnd.load(std::memory_order_relaxed);
        const int64_t gap = static_cast<int64_t>(top) - static_cast<int64_t>(maxAllocEnd);
        std::cerr << "[r010:stack-watermark] callbackTop=0x" << std::hex << top
                  << " maxAllocEnd=0x" << maxAllocEnd
                  << " floor=0x" << m_asyncCallbackStackFloor
                  << " gap=0x" << (gap >= 0 ? static_cast<uint64_t>(gap) : 0ull)
                  << (gap < 0 ? " OVERLAP" : "") << std::dec << std::endl;
    }
}

void PS2Runtime::observeGuestHeapAllocDiagLocked(uint32_t alignedAddr, uint32_t allocSize, uint64_t allocEnd, bool countAllocation)
{
    if (countAllocation)
    {
        m_diagAllocCount.fetch_add(1u, std::memory_order_relaxed);
    }
    const uint32_t newMax = static_cast<uint32_t>(allocEnd);
    uint32_t prevMax = m_diagMaxAllocEnd.load(std::memory_order_relaxed);
    while (newMax > prevMax && !m_diagMaxAllocEnd.compare_exchange_weak(prevMax, newMax, std::memory_order_relaxed))
    {
    }
    const uint32_t top = m_diagCallbackTop.load(std::memory_order_relaxed);
    const int64_t gap = static_cast<int64_t>(top) - static_cast<int64_t>(allocEnd);
    bool first = !m_diagMinGapSet.load(std::memory_order_relaxed);
    int64_t curGap = m_diagMinGap.load(std::memory_order_relaxed);
    while ((first || gap < curGap) && !m_diagMinGap.compare_exchange_weak(curGap, gap, std::memory_order_relaxed))
    {
        first = false;
    }
    m_diagMinGapSet.store(true, std::memory_order_relaxed);

    if (ps2_log::callback_stack_diag_enabled() && (newMax > prevMax || gap < 0))
    {
        std::cerr << "[r010:heap-watermark] addr=0x" << std::hex << alignedAddr
                  << " size=0x" << allocSize
                  << " allocEnd=0x" << newMax
                  << " callbackTop=0x" << top
                  << " gap=0x" << (gap >= 0 ? static_cast<uint64_t>(gap) : 0ull)
                  << (gap < 0 ? " OVERLAP" : "") << std::dec << std::endl;
    }
}

void PS2Runtime::resetGuestHeapLocked(uint32_t guestBase, uint32_t guestLimit)
{
    uint32_t base = alignGuestHeapValue(clampGuestHeapBase(guestBase), kGuestHeapDefaultAlignment);
    uint32_t limit = clampGuestHeapLimit(guestLimit);
    if (base == 0u)
    {
        const uint32_t fallbackBase = (m_guestHeapSuggestedBase != 0u) ? m_guestHeapSuggestedBase : kGuestHeapDefaultBase;
        base = alignGuestHeapValue(clampGuestHeapBase(fallbackBase), kGuestHeapDefaultAlignment);
    }

    if (limit <= base)
    {
        base = alignGuestHeapValue(clampGuestHeapBase(m_guestHeapSuggestedBase), kGuestHeapDefaultAlignment);
        limit = clampGuestHeapLimit(0u);
    }

    if (limit <= base)
    {
        base = 0u;
        limit = 0u;
    }

    m_guestHeapBlocks.clear();
    if (limit > base)
    {
        m_guestHeapBlocks.push_back({base, limit - base, true});
    }

    m_guestHeapBase = base;
    m_guestHeapEnd = base;
    m_guestHeapLimit = limit;
    m_guestHeapConfigured = true;
}

void PS2Runtime::ensureGuestHeapInitializedLocked()
{
    if (m_guestHeapConfigured)
    {
        return;
    }

    const uint32_t suggested = (m_guestHeapSuggestedBase == 0u) ? kGuestHeapDefaultBase : m_guestHeapSuggestedBase;
    resetGuestHeapLocked(suggested, clampGuestHeapLimit(0u));
}

int32_t PS2Runtime::findGuestHeapBlockIndexLocked(uint32_t guestAddr) const
{
    const uint32_t normalizedAddr = guestAddr & PS2_RAM_MASK;
    for (size_t i = 0; i < m_guestHeapBlocks.size(); ++i)
    {
        const GuestHeapBlock &block = m_guestHeapBlocks[i];
        if (!block.free && block.addr == normalizedAddr)
        {
            return static_cast<int32_t>(i);
        }
    }
    return -1;
}

uint32_t PS2Runtime::allocateGuestBlockLocked(uint32_t size, uint32_t alignment)
{
    if (size == 0u)
    {
        return 0u;
    }

    const uint32_t normalizedAlignment = normalizeGuestHeapAlignment(alignment);
    if (size > (std::numeric_limits<uint32_t>::max() - (kGuestHeapDefaultAlignment - 1u)))
    {
        return 0u;
    }

    const uint32_t allocSize = alignGuestHeapValue(size, kGuestHeapDefaultAlignment);
    if (allocSize == 0u)
    {
        return 0u;
    }

    for (size_t i = 0; i < m_guestHeapBlocks.size(); ++i)
    {
        const GuestHeapBlock block = m_guestHeapBlocks[i];
        if (!block.free)
        {
            continue;
        }

        const uint64_t blockStart = block.addr;
        const uint64_t blockEnd = blockStart + static_cast<uint64_t>(block.size);
        const uint32_t alignedAddr = alignGuestHeapValue(block.addr, normalizedAlignment);
        if (alignedAddr < block.addr)
        {
            continue;
        }

        const uint64_t alignedStart = alignedAddr;
        if (alignedStart > blockEnd)
        {
            continue;
        }

        const uint64_t allocEnd = alignedStart + static_cast<uint64_t>(allocSize);
        if (allocEnd > blockEnd)
        {
            continue;
        }

        // R010: overlap check against the async callback stack area. Default is observe-only;
        // PS2X_GUEST_HEAP_GUARD=1 turns it into a hard rejection for isolated verification runs.
        const uint32_t diagCallbackTop = m_diagCallbackTop.load(std::memory_order_relaxed);
        if (allocEnd > diagCallbackTop)
        {
            const uint32_t hits = m_diagGuardHits.fetch_add(1u, std::memory_order_relaxed) + 1u;
            const bool guard = guestHeapCallbackGuardEnabled();
            if (ps2_log::callback_stack_diag_enabled() && hits <= 128u)
            {
                std::cerr << "[r010:heap-guard] reason=callbackTop addr=0x" << std::hex << alignedAddr
                          << " size=0x" << allocSize
                          << " allocEnd=0x" << static_cast<uint32_t>(allocEnd)
                          << " callbackTop=0x" << diagCallbackTop
                          << " floor=0x" << m_asyncCallbackStackFloor
                          << " hits=" << std::dec << hits
                          << " action=" << (guard ? "skip" : "allow") << std::endl;
            }
            if (guard)
            {
                m_diagGuardSkips.fetch_add(1u, std::memory_order_relaxed);
                continue;
            }
        }

        const uint32_t prefixSize = static_cast<uint32_t>(alignedStart - blockStart);
        const uint32_t suffixSize = static_cast<uint32_t>(blockEnd - allocEnd);

        std::vector<GuestHeapBlock> replacement;
        replacement.reserve(3);
        if (prefixSize > 0u)
        {
            replacement.push_back({block.addr, prefixSize, true});
        }
        replacement.push_back({alignedAddr, allocSize, false});
        if (suffixSize > 0u)
        {
            replacement.push_back({static_cast<uint32_t>(allocEnd), suffixSize, true});
        }

        m_guestHeapBlocks.erase(m_guestHeapBlocks.begin() + static_cast<std::ptrdiff_t>(i));
        m_guestHeapBlocks.insert(m_guestHeapBlocks.begin() + static_cast<std::ptrdiff_t>(i),
                                 replacement.begin(),
                                 replacement.end());

        m_guestHeapEnd = std::max(m_guestHeapEnd, static_cast<uint32_t>(allocEnd));
        observeGuestHeapAllocDiagLocked(alignedAddr, allocSize, allocEnd, true);
        return alignedAddr;
    }

    m_diagAllocFailCount.fetch_add(1u, std::memory_order_relaxed);
    return 0u;
}

void PS2Runtime::coalesceGuestHeapLocked()
{
    if (m_guestHeapBlocks.empty())
    {
        return;
    }

    size_t i = 1;
    while (i < m_guestHeapBlocks.size())
    {
        GuestHeapBlock &prev = m_guestHeapBlocks[i - 1];
        GuestHeapBlock &curr = m_guestHeapBlocks[i];
        const uint64_t prevEnd = static_cast<uint64_t>(prev.addr) + static_cast<uint64_t>(prev.size);
        if (prev.free && curr.free && prevEnd == curr.addr)
        {
            prev.size += curr.size;
            m_guestHeapBlocks.erase(m_guestHeapBlocks.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        ++i;
    }
}

void PS2Runtime::freeGuestBlockLocked(uint32_t guestAddr)
{
    const int32_t index = findGuestHeapBlockIndexLocked(guestAddr);
    if (index < 0)
    {
        return;
    }

    m_guestHeapBlocks[static_cast<size_t>(index)].free = true;
    coalesceGuestHeapLocked();
}

void PS2Runtime::configureGuestHeap(uint32_t guestBase, uint32_t guestLimit)
{
    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    uint32_t normalizedBase = alignGuestHeapValue(clampGuestHeapBase(guestBase), kGuestHeapDefaultAlignment);
    if (normalizedBase == 0u)
    {
        normalizedBase = (m_guestHeapSuggestedBase != 0u) ? m_guestHeapSuggestedBase : kGuestHeapDefaultBase;
    }
    m_guestHeapSuggestedBase = normalizedBase;
    resetGuestHeapLocked(normalizedBase, guestLimit);
}

uint32_t PS2Runtime::guestMalloc(uint32_t size, uint32_t alignment)
{
    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    ensureGuestHeapInitializedLocked();
    const uint32_t addr = allocateGuestBlockLocked(size, alignment);
    if (addr != 0u && addr <= 0x182327cu && 0x182327cu < addr + size)
    {
        std::cerr << "[guestMalloc:target-candidate] addr=0x" << std::hex << addr
                  << " size=0x" << size << " alignment=0x" << alignment
                  << " heapEnd=0x" << m_guestHeapEnd << std::dec << std::endl;
    }
    return addr;
}

uint32_t PS2Runtime::guestCalloc(uint32_t count, uint32_t size, uint32_t alignment)
{
    if (count == 0u || size == 0u)
    {
        return 0u;
    }
    if (count > (std::numeric_limits<uint32_t>::max() / size))
    {
        return 0u;
    }

    const uint32_t totalSize = count * size;
    const uint32_t guestAddr = guestMalloc(totalSize, alignment);
    if (guestAddr != 0u)
    {
        uint8_t *rdram = m_memory.getRDRAM();
        if (rdram)
        {
            uint32_t physAddr = guestAddr & PS2_RAM_MASK;
            if (physAddr + totalSize <= PS2_RAM_SIZE)
            {
                std::memset(rdram + physAddr, 0, totalSize);
                // §14.1-A dirty-page marking (guestCalloc zero-fill).
                ps2MarkRdramDirty(physAddr, totalSize);
            }
        }
    }

    return guestAddr;
}

uint32_t PS2Runtime::guestRealloc(uint32_t guestAddr, uint32_t newSize, uint32_t alignment)
{
    if (guestAddr == 0u)
    {
        return guestMalloc(newSize, alignment);
    }
    if (newSize == 0u)
    {
        guestFree(guestAddr);
        return 0u;
    }

    if (newSize > (std::numeric_limits<uint32_t>::max() - (kGuestHeapDefaultAlignment - 1u)))
    {
        return 0u;
    }

    const uint32_t normalizedAlignment = normalizeGuestHeapAlignment(alignment);
    const uint32_t requestedSize = alignGuestHeapValue(newSize, kGuestHeapDefaultAlignment);

    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    ensureGuestHeapInitializedLocked();

    const int32_t index = findGuestHeapBlockIndexLocked(guestAddr);
    if (index < 0)
    {
        return 0u;
    }

    const size_t blockIndex = static_cast<size_t>(index);
    const uint32_t oldAddr = m_guestHeapBlocks[blockIndex].addr;
    const uint32_t oldSize = m_guestHeapBlocks[blockIndex].size;

    if (requestedSize <= oldSize)
    {
        if (requestedSize < oldSize)
        {
            const uint32_t tailAddr = oldAddr + requestedSize;
            const uint32_t tailSize = oldSize - requestedSize;
            m_guestHeapBlocks[blockIndex].size = requestedSize;
            m_guestHeapBlocks.insert(m_guestHeapBlocks.begin() + static_cast<std::ptrdiff_t>(blockIndex + 1u),
                                     GuestHeapBlock{tailAddr, tailSize, true});
            coalesceGuestHeapLocked();
        }
        return oldAddr;
    }

    if (blockIndex + 1u < m_guestHeapBlocks.size())
    {
        GuestHeapBlock &next = m_guestHeapBlocks[blockIndex + 1u];
        const uint64_t blockEnd = static_cast<uint64_t>(m_guestHeapBlocks[blockIndex].addr) +
                                  static_cast<uint64_t>(m_guestHeapBlocks[blockIndex].size);
        if (next.free && blockEnd == next.addr)
        {
            const uint64_t combined = static_cast<uint64_t>(m_guestHeapBlocks[blockIndex].size) +
                                      static_cast<uint64_t>(next.size);
            if (combined >= requestedSize)
            {
                const uint64_t extendedEnd64 = static_cast<uint64_t>(oldAddr) + static_cast<uint64_t>(requestedSize);
                const uint32_t extendedEnd = static_cast<uint32_t>(extendedEnd64);
                const uint32_t diagCallbackTop = m_diagCallbackTop.load(std::memory_order_relaxed);

                if (extendedEnd64 > static_cast<uint64_t>(diagCallbackTop))
                {
                    const uint32_t hits = m_diagGuardHits.fetch_add(1u, std::memory_order_relaxed) + 1u;
                    const bool guard = guestHeapCallbackGuardEnabled();
                    if (ps2_log::callback_stack_diag_enabled() && hits <= 128u)
                    {
                        std::cerr << "[r010:realloc-guard] reason=callbackTop addr=0x" << std::hex << oldAddr
                                  << " size=0x" << requestedSize
                                  << " extendedEnd=0x" << extendedEnd
                                  << " callbackTop=0x" << diagCallbackTop
                                  << " floor=0x" << m_asyncCallbackStackFloor
                                  << " hits=" << std::dec << hits
                                  << " action=" << (guard ? "skip" : "allow") << std::endl;
                    }
                    if (guard)
                    {
                        m_diagGuardSkips.fetch_add(1u, std::memory_order_relaxed);
                    }
                    else
                    {
                        const uint32_t extraNeeded = requestedSize - oldSize;
                        m_guestHeapBlocks[blockIndex].size = requestedSize;
                        if (next.size == extraNeeded)
                        {
                            m_guestHeapBlocks.erase(m_guestHeapBlocks.begin() + static_cast<std::ptrdiff_t>(blockIndex + 1u));
                        }
                        else
                        {
                            next.addr += extraNeeded;
                            next.size -= extraNeeded;
                        }
                        m_guestHeapEnd = std::max(m_guestHeapEnd, extendedEnd);
                        observeGuestHeapAllocDiagLocked(oldAddr, requestedSize, extendedEnd64, false);
                        return oldAddr;
                    }
                }
                else
                {
                    const uint32_t extraNeeded = requestedSize - oldSize;
                    m_guestHeapBlocks[blockIndex].size = requestedSize;
                    if (next.size == extraNeeded)
                    {
                        m_guestHeapBlocks.erase(m_guestHeapBlocks.begin() + static_cast<std::ptrdiff_t>(blockIndex + 1u));
                    }
                    else
                    {
                        next.addr += extraNeeded;
                        next.size -= extraNeeded;
                    }
                    m_guestHeapEnd = std::max(m_guestHeapEnd, extendedEnd);
                    if (extendedEnd64 > oldAddr + static_cast<uint64_t>(oldSize))
                    {
                        observeGuestHeapAllocDiagLocked(oldAddr, requestedSize, extendedEnd64, false);
                    }
                    return oldAddr;
                }
            }
        }
    }

    const uint32_t newAddr = allocateGuestBlockLocked(newSize, normalizedAlignment);
    if (newAddr == 0u)
    {
        return 0u;
    }

    uint8_t *rdram = m_memory.getRDRAM();
    if (rdram)
    {
        const uint32_t copyBytes = std::min(oldSize, newSize);
        uint32_t dstPhys = newAddr & PS2_RAM_MASK;
        uint32_t srcPhys = oldAddr & PS2_RAM_MASK;
        if (dstPhys + copyBytes <= PS2_RAM_SIZE && srcPhys + copyBytes <= PS2_RAM_SIZE)
        {
            std::memmove(rdram + dstPhys, rdram + srcPhys, copyBytes);
            // §14.1-A dirty-page marking (guest heap realloc copy — the port-side
            // guestRealloc moves block contents; unmarked writes leaked past delta
            // tracking and were the DELTA completeness divergence source).
            ps2MarkRdramDirty(dstPhys, copyBytes);
        }
    }

    freeGuestBlockLocked(oldAddr);
    return newAddr;
}

void PS2Runtime::guestFree(uint32_t guestAddr)
{
    if (guestAddr == 0u)
    {
        return;
    }

    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    ensureGuestHeapInitializedLocked();
    freeGuestBlockLocked(guestAddr);
}

uint32_t PS2Runtime::guestHeapBase() const
{
    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    return m_guestHeapConfigured ? m_guestHeapBase : m_guestHeapSuggestedBase;
}

uint32_t PS2Runtime::guestHeapEnd() const
{
    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    return m_guestHeapConfigured ? m_guestHeapEnd : m_guestHeapSuggestedBase;
}

uint32_t PS2Runtime::guestHeapLimit() const
{
    std::lock_guard<std::mutex> lock(m_guestHeapMutex);
    return m_guestHeapConfigured ? m_guestHeapLimit : m_guestHeapSuggestedBase;
}

uint32_t PS2Runtime::reserveAsyncCallbackStack(uint32_t size, uint32_t alignment)
{
    if (size == 0u)
    {
        return 0u;
    }

    const uint32_t normalizedAlignment = normalizeGuestHeapAlignment(alignment);
    const uint32_t allocSize = alignGuestHeapValue(size, kGuestHeapDefaultAlignment);
    if (allocSize == 0u)
    {
        return 0u;
    }

    std::lock_guard<std::mutex> heapLock(m_guestHeapMutex);
    std::lock_guard<std::mutex> stackLock(m_asyncCallbackStackMutex);
    ensureGuestHeapInitializedLocked();

    uint32_t top = m_asyncCallbackStackTop;
    if (top > PS2_RAM_SIZE)
    {
        top = PS2_RAM_SIZE;
    }
    top &= ~(kGuestHeapDefaultAlignment - 1u);

    if (top <= allocSize)
    {
        return 0u;
    }

    uint32_t base = top - allocSize;
    base &= ~(normalizedAlignment - 1u);
    if (base < m_asyncCallbackStackFloor || base >= top)
    {
        if (ps2_log::callback_stack_diag_enabled())
        {
            static uint32_t s_reserveFailLogCount = 0u;
            if (s_reserveFailLogCount < 128u)
            {
                std::cerr << "[callback-stack:reserve-fail] size=0x" << std::hex << size
                          << " allocSize=0x" << allocSize
                          << " alignment=0x" << normalizedAlignment
                          << " top=0x" << top
                          << " base=0x" << base
                          << " floor=0x" << m_asyncCallbackStackFloor
                          << std::dec << std::endl;
                ++s_reserveFailLogCount;
            }
        }
        return 0u;
    }

    if (asyncCallbackStackOverlapsHeapBlocksLocked(base, top))
    {
        if (ps2_log::callback_stack_diag_enabled())
        {
            static uint32_t s_reserveOverlapLogCount = 0u;
            if (s_reserveOverlapLogCount < 128u)
            {
                std::cerr << "[callback-stack:reserve-fail] reason=heap-overlap size=0x" << std::hex << size
                          << " allocSize=0x" << allocSize
                          << " alignment=0x" << normalizedAlignment
                          << " top=0x" << top
                          << " base=0x" << base
                          << " floor=0x" << m_asyncCallbackStackFloor
                          << " maxAllocEnd=0x" << m_diagMaxAllocEnd.load(std::memory_order_relaxed)
                          << std::dec << std::endl;
                ++s_reserveOverlapLogCount;
            }
        }
        return 0u;
    }

    m_asyncCallbackStackTop = base;
    updateCallbackStackDiagLocked(base);
    if (ps2_log::callback_stack_diag_enabled())
    {
        static uint32_t s_reserveLogCount = 0u;
        if (s_reserveLogCount < 128u)
        {
            std::cerr << "[callback-stack:reserve] size=0x" << std::hex << size
                      << " allocSize=0x" << allocSize
                      << " alignment=0x" << normalizedAlignment
                      << " oldTop=0x" << top
                      << " newTop=0x" << base
                      << " returnedSp=0x" << (top - 0x10u)
                      << " floor=0x" << m_asyncCallbackStackFloor
                      << std::dec << std::endl;
            ++s_reserveLogCount;
        }
    }
    return top - 0x10u;
}

void PS2Runtime::excludeAsyncCallbackStackRange(uint32_t base, uint32_t end)
{
    std::lock_guard<std::mutex> heapLock(m_guestHeapMutex);
    std::lock_guard<std::mutex> stackLock(m_asyncCallbackStackMutex);
    ensureGuestHeapInitializedLocked();

    if (ps2_log::callback_stack_diag_enabled())
    {
        static uint32_t s_excludeLogCount = 0u;
        if (s_excludeLogCount < 128u)
        {
            std::cerr << "[callback-stack:exclude-request] base=0x" << std::hex << base
                      << " end=0x" << end
                      << " oldTop=0x" << m_asyncCallbackStackTop
                      << " floor=0x" << m_asyncCallbackStackFloor
                      << std::dec << std::endl;
            ++s_excludeLogCount;
        }
    }
    const uint32_t oldTop = m_asyncCallbackStackTop;
    if (end <= m_asyncCallbackStackFloor || base >= oldTop)
    {
        return;
    }
    if (base < m_asyncCallbackStackFloor)
    {
        std::cerr << "[runtime] stack range 0x" << std::hex << base << "-0x" << end
                  << " covers the async callback stack area starting at 0x" << m_asyncCallbackStackFloor
                  << std::dec << "; callbacks may corrupt it" << std::endl;
        return;
    }

    const uint32_t candidateTop = base & ~(kGuestHeapDefaultAlignment - 1u);
    if (candidateTop >= oldTop || candidateTop < m_asyncCallbackStackFloor)
    {
        return;
    }

    if (asyncCallbackStackOverlapsHeapBlocksLocked(candidateTop, oldTop))
    {
        if (ps2_log::callback_stack_diag_enabled())
        {
            static uint32_t s_excludeOverlapLogCount = 0u;
            if (s_excludeOverlapLogCount < 128u)
            {
                std::cerr << "[callback-stack:exclude-reject] reason=heap-overlap base=0x" << std::hex << base
                          << " end=0x" << end
                          << " newTop=0x" << candidateTop
                          << " oldTop=0x" << oldTop
                          << " floor=0x" << m_asyncCallbackStackFloor
                          << " maxAllocEnd=0x" << m_diagMaxAllocEnd.load(std::memory_order_relaxed)
                          << std::dec << std::endl;
                ++s_excludeOverlapLogCount;
            }
        }
        return;
    }

    m_asyncCallbackStackTop = candidateTop;
    updateCallbackStackDiagLocked(m_asyncCallbackStackTop);
    if (ps2_log::callback_stack_diag_enabled())
    {
        static uint32_t s_excludeAppliedLogCount = 0u;
        if (s_excludeAppliedLogCount < 128u)
        {
            std::cerr << "[callback-stack:exclude-applied] base=0x" << std::hex << base
                      << " end=0x" << end
                      << " newTop=0x" << m_asyncCallbackStackTop
                      << " floor=0x" << m_asyncCallbackStackFloor
                      << std::dec << std::endl;
            ++s_excludeAppliedLogCount;
        }
    }
}

void PS2Runtime::logHeapCallbackMarginSummary() const
{
    if (!ps2_log::callback_stack_diag_enabled())
    {
        return;
    }

    const uint32_t maxAllocEnd = m_diagMaxAllocEnd.load(std::memory_order_relaxed);
    const uint32_t minTop = m_diagMinCallbackTop.load(std::memory_order_relaxed);
    const int64_t minGap = m_diagMinGap.load(std::memory_order_relaxed);
    const int64_t worstGap = static_cast<int64_t>(minTop) - static_cast<int64_t>(maxAllocEnd);

    std::cerr << "[r010:heap-callback-summary]"
              << " heapBase=0x" << std::hex << m_guestHeapBase
              << " heapEnd=0x" << m_guestHeapEnd
              << " heapLimit=0x" << m_guestHeapLimit
              << " maxAllocEnd=0x" << maxAllocEnd
              << " callbackFloor=0x" << m_asyncCallbackStackFloor
              << " callbackTop=0x" << m_asyncCallbackStackTop
              << " minCallbackTop=0x" << minTop
              << " minGap=0x" << (minGap >= 0 ? static_cast<uint64_t>(minGap) : 0ull)
              << (minGap < 0 ? " OVERLAP" : "")
              << " worstGap=0x" << (worstGap >= 0 ? static_cast<uint64_t>(worstGap) : 0ull)
              << (worstGap < 0 ? " OVERLAP" : "")
              << " blocks=" << std::dec << m_guestHeapBlocks.size()
              << " allocCount=" << m_diagAllocCount.load(std::memory_order_relaxed)
              << " allocFailCount=" << m_diagAllocFailCount.load(std::memory_order_relaxed)
              << " guardHits=" << m_diagGuardHits.load(std::memory_order_relaxed)
              << " guardSkips=" << m_diagGuardSkips.load(std::memory_order_relaxed)
              << " guard=" << (guestHeapCallbackGuardEnabled() ? "on" : "off")
              << std::endl;
}

uint8_t PS2Runtime::Load8(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr)
{
    try
    {
        return m_memory.read8(vaddr);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_LOAD);
        return 0;
    }
}

uint16_t PS2Runtime::Load16(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr)
{
    try
    {
        return m_memory.read16(vaddr);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_LOAD);
        return 0;
    }
}

uint32_t PS2Runtime::Load32(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr)
{
    try
    {
        return m_memory.read32(vaddr);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_LOAD);
        return 0;
    }
}

uint64_t PS2Runtime::Load64(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr)
{
    try
    {
        return m_memory.read64(vaddr);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_LOAD);
        return 0;
    }
}

__m128i PS2Runtime::Load128(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr)
{
    try
    {
        return m_memory.read128(vaddr);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_LOAD);
        return _mm_setzero_si128();
    }
}

void PS2Runtime::Store8(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint8_t value)
{
    ps2TraceGuestWrite(rdram, vaddr, 1u, value, 0u, "WRITE8", ctx);
    try
    {
        m_memory.write8(vaddr, value);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_STORE);
    }
}

void PS2Runtime::Store16(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint16_t value)
{
    ps2TraceGuestWrite(rdram, vaddr, 2u, value, 0u, "WRITE16", ctx);
    try
    {
        m_memory.write16(vaddr, value);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_STORE);
    }
}

void PS2Runtime::Store32(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint32_t value)
{
    ps2TraceGuestWrite(rdram, vaddr, 4u, value, 0u, "WRITE32", ctx);
    try
    {
        m_memory.write32(vaddr, value);
        drainCompletedDmacHandlers(rdram);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_STORE);
    }
}

void PS2Runtime::Store64(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, uint64_t value)
{
    ps2TraceGuestWrite(rdram, vaddr, 8u, value, 0u, "WRITE64", ctx);
    try
    {
        m_memory.write64(vaddr, value);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_STORE);
    }
}

void PS2Runtime::Store128(uint8_t *rdram, R5900Context *ctx, uint32_t vaddr, __m128i value)
{
    alignas(16) uint64_t _parts[2];
    _mm_storeu_si128(reinterpret_cast<__m128i *>(_parts), value);
    ps2TraceGuestWrite(rdram, vaddr, 16u, _parts[0], _parts[1], "WRITE128", ctx);
    try
    {
        m_memory.write128(vaddr, value);
    }
    catch (const std::exception &)
    {
        SignalException(ctx, EXCEPTION_ADDRESS_ERROR_STORE);
    }
}

void PS2Runtime::kickGifDmaChainFromMMIO(uint8_t *rdram,
                                         R5900Context *ctx,
                                         uint32_t dPcrValue,
                                         uint32_t dStatValue,
                                         uint32_t tadr,
                                         uint32_t chcr)
{
    constexpr uint32_t D_PCR = 0x1000E020u;
    constexpr uint32_t D_STAT = 0x1000E010u;
    constexpr uint32_t GIF_TADR = 0x1000A030u;
    constexpr uint32_t GIF_CHCR = 0x1000A000u;

    ps2TraceGuestWrite(rdram, D_PCR, 4u, dPcrValue, 0u, "WRITE32", ctx);
    m_memory.writeIORegister(D_PCR, dPcrValue);
    ps2TraceGuestWrite(rdram, D_STAT, 4u, dStatValue, 0u, "WRITE32", ctx);
    m_memory.writeIORegister(D_STAT, dStatValue);
    ps2TraceGuestWrite(rdram, GIF_TADR, 4u, tadr, 0u, "WRITE32", ctx);
    m_memory.writeIORegister(GIF_TADR, tadr);
    ps2TraceGuestWrite(rdram, GIF_CHCR, 4u, chcr, 0u, "WRITE32", ctx);
    if (m_memory.tryProcessNativeGifImageUploadChain(m_gs, tadr, chcr))
    {
        drainCompletedDmacHandlers(rdram);
        return;
    }
    if (m_memory.tryProcessNativeGifPackedChain(m_gs, tadr, chcr))
    {
        drainCompletedDmacHandlers(rdram);
        return;
    }
    m_memory.writeIORegister(GIF_CHCR, chcr);
    m_memory.processPendingTransfers();
    drainCompletedDmacHandlers(rdram);
}

void PS2Runtime::requestStop()
{
    m_stopRequested.store(true, std::memory_order_relaxed);
    if (m_eeScheduler)
    {
        m_eeScheduler->requestStop();
    }
}

bool PS2Runtime::isStopRequested() const
{
    return m_stopRequested.load(std::memory_order_relaxed);
}

EeScheduler &PS2Runtime::eeScheduler()
{
    return *m_eeScheduler;
}

const EeScheduler &PS2Runtime::eeScheduler() const
{
    return *m_eeScheduler;
}

void PS2Runtime::postEeEvent(EeEvent event)
{
    m_eeScheduler->postEvent(event);
}

bool PS2Runtime::eeCheckpointDue(uint32_t cycles) noexcept
{
    return m_eeScheduler->checkpointDue(cycles);
}

[[noreturn]] void PS2Runtime::eeWaitVSyncTicks(uint32_t ticks, uint32_t resumePc)
{
    const uint64_t currentTick = m_eeScheduler->currentVSyncTick();
    const uint64_t waitTicks = std::max<uint64_t>(1u, ticks);
    m_eeScheduler->waitVSync(currentTick + waitTicks - 1u,
                             0,
                             [resumePc](R5900Context &context)
                             {
                                 context.pc = resumePc;
                             });
}

void PS2Runtime::addEeExitHandler(int threadId, uint32_t function, uint32_t argument)
{
    std::lock_guard lock(m_eeKernelStateMutex);
    m_eeExitHandlers[threadId].push_back({function, argument});
}

std::vector<PS2Runtime::EeExitHandlerRegistration> PS2Runtime::takeEeExitHandlers(int threadId)
{
    std::lock_guard lock(m_eeKernelStateMutex);
    auto it = m_eeExitHandlers.find(threadId);
    if (it == m_eeExitHandlers.end())
    {
        return {};
    }
    auto handlers = std::move(it->second);
    m_eeExitHandlers.erase(it);
    return handlers;
}

void PS2Runtime::removeEeExitHandlers(int threadId)
{
    std::lock_guard lock(m_eeKernelStateMutex);
    m_eeExitHandlers.erase(threadId);
}

bool PS2Runtime::findEeSyscallOverride(uint32_t syscallNumber, uint32_t &handler) const
{
    std::lock_guard lock(m_eeKernelStateMutex);
    const auto it = m_eeSyscallOverrides.find(syscallNumber);
    if (it == m_eeSyscallOverrides.end())
    {
        return false;
    }
    handler = it->second;
    return true;
}

void PS2Runtime::setEeSyscallOverride(uint8_t *rdram, uint32_t syscallNumber, uint32_t handler)
{
    constexpr uint32_t kTableBase = 0x80011F80u & 0x1FFFFFFFu;
    constexpr uint32_t kMirrorLimit = 0x00080000u;
    const int64_t offset = static_cast<int64_t>(static_cast<int32_t>(syscallNumber)) * 4;
    const int64_t address = static_cast<int64_t>(kTableBase) + offset;

    std::lock_guard lock(m_eeKernelStateMutex);
    if (handler == 0u)
    {
        m_eeSyscallOverrides.erase(syscallNumber);
    }
    else
    {
        m_eeSyscallOverrides[syscallNumber] = handler;
    }
    if (!rdram || address < 0 || address + 4 > kMirrorLimit)
    {
        return;
    }
    const uint32_t guestAddress = static_cast<uint32_t>(address);
    std::memcpy(rdram + guestAddress, &handler, sizeof(handler));
    // §14.1-A defensive marking (syscall-table mirror write; boot-time in practice).
    ps2MarkRdramDirty(guestAddress, sizeof(handler));
    if (handler == 0u)
    {
        m_eeSyscallMirrorAddresses.erase(guestAddress);
    }
    else
    {
        m_eeSyscallMirrorAddresses.insert(guestAddress);
    }
}

void PS2Runtime::initializeEeKernelState(uint8_t *rdram)
{
    if (!rdram)
    {
        return;
    }
    constexpr uint32_t kTableGuestBase = 0x80011F80u;
    constexpr uint32_t kTableBase = kTableGuestBase & 0x1FFFFFFFu;
    constexpr uint32_t kMirrorLimit = 0x00080000u;
    constexpr uint32_t kProbeBase = 0x000002F0u;

    std::lock_guard lock(m_eeKernelStateMutex);
    for (const uint32_t address : m_eeSyscallMirrorAddresses)
    {
        const uint32_t zero = 0u;
        std::memcpy(rdram + address, &zero, sizeof(zero));
        // §14.1-A dirty-page marking: mirror zero-init bypasses the recompiled-code
        // fast-write chokepoints (mid-run re-init reachable via syscalls).
        ps2MarkRdramDirty(address, sizeof(zero));
    }
    m_eeSyscallMirrorAddresses.clear();
    const uint32_t high = kTableGuestBase >> 16;
    const uint32_t low = kTableGuestBase & 0xFFFFu;
    std::memcpy(rdram + kProbeBase, &high, sizeof(high));
    std::memcpy(rdram + kProbeBase + 8u, &low, sizeof(low));
    ps2MarkRdramDirty(kProbeBase, 16u);
    m_eeSyscallMirrorAddresses.insert(kProbeBase);
    m_eeSyscallMirrorAddresses.insert(kProbeBase + 8u);

    for (const auto &[syscallNumber, handler] : m_eeSyscallOverrides)
    {
        const int64_t offset = static_cast<int64_t>(static_cast<int32_t>(syscallNumber)) * 4;
        const int64_t address = static_cast<int64_t>(kTableBase) + offset;
        if (address < 0 || address + 4 > kMirrorLimit)
        {
            continue;
        }
        const uint32_t guestAddress = static_cast<uint32_t>(address);
        std::memcpy(rdram + guestAddress, &handler, sizeof(handler));
        // §14.1-A dirty-page marking: syscall-table mirror write.
        ps2MarkRdramDirty(guestAddress, sizeof(handler));
        m_eeSyscallMirrorAddresses.insert(guestAddress);
    }
}

void PS2Runtime::HandleIntegerOverflow(R5900Context *ctx)
{
    raiseCop0Exception(ctx, EXCEPTION_INTEGER_OVERFLOW);
}

// Raster backend initialization (GPU pcsx2gs by default; CPU only via explicit
// PS2X_GS_BACKEND=cpu / legacy AUTHORITATIVE=0; fatal abort on GPU init
// failure — see initPcsx2GsBackend). run() calls this on the default path;
// main.cpp calls it for GGPO modes (online/synctest/session), which drive
// step()/advanceOneFrame() directly and never enter run().
void PS2Runtime::initializeRasterBackend()
{
    {
#if defined(_WIN32) && !defined(PLATFORM_VITA)
        const GsBackendInit gsBackendInit = initPcsx2GsBackend(GetWindowHandle());
        if (gsBackendInit == GsBackendInit::Gpu)
        {
            m_gs.setRasterBackend(std::make_unique<pcsx2gs::Backend>());
        }
        else if (gsBackendInit == GsBackendInit::Fatal)
        {
            std::fprintf(stderr,
                         "[gs-backend] fatal: GPU backend intended but initialization failed; aborting (no silent CPU fallback). "
                         "Set PS2X_PCSX2GS_DLL/PS2X_PCSX2GS_RESOURCES, or opt in explicitly with PS2X_GS_BACKEND=cpu.\n");
            std::fflush(stderr);
            std::quick_exit(2);
        }
        else
        {
        }
#endif
    }

    if (!pcsx2gs::active())
    {
        const char *asyncSetting = std::getenv("PS2X_GS_ASYNC");
        if (!asyncSetting || asyncSetting[0] != '0')
        {
            auto backend = std::make_unique<GSCpuBackend>();
            backend->SetAsync(true);
            backend->SetDisplayRegisters(&m_memory.gs());

            const char *displayTeeSetting = std::getenv("PS2X_GPU_DISPLAY_IMAGE_TEE");
            if (displayTeeSetting && displayTeeSetting[0] != '0')
            {
                const char *displayTeeLimit = std::getenv("PS2X_GPU_DISPLAY_IMAGE_TEE_LIMIT");
                const uint64_t teeLimitBytes = (displayTeeLimit && displayTeeLimit[0])
                    ? std::strtoull(displayTeeLimit, nullptr, 10)
                    : 100000000ull;
                std::printf("[gpu-display-tee] mode=authoritative-tee limit=%llu\n",
                            static_cast<unsigned long long>(teeLimitBytes));
                m_gs.setRasterBackend(std::make_unique<GSDisplayImageTeeBackend>(std::move(backend), teeLimitBytes));
            }
            else
            {
                m_gs.setRasterBackend(std::move(backend));
            }
        }
    }
}

void PS2Runtime::setConnectionBadge(const char *text)
{
#if defined(_WIN32) && !defined(PLATFORM_VITA)
    if (text && text[0] != '\0')
    {
        netConnBadge::show(GetWindowHandle(), text);
    }
    else
    {
        netConnBadge::hide();
    }
#else
    (void)text;
#endif
}

void PS2Runtime::run()
{
    // I.76b diagnostics (observation only): record the main thread id hash for
    // scheduler event-mutex owner attribution.
    if (m_eeScheduler)
    {
        m_eeScheduler->noteMainThread();
    }
    m_stopRequested.store(false, std::memory_order_relaxed);
    ps2_stubs::resetSifState();
    resetIop();
    ps2_stubs::resetAudioStubState();
    ps2_stubs::resetMpegStubState();
    initializeEeKernelState(m_memory.getRDRAM());
    m_cpuContext.r[4] = _mm_setzero_si128();
    m_cpuContext.r[5] = _mm_setzero_si128();
    m_cpuContext.r[29] = _mm_set_epi64x(0, static_cast<int64_t>(PS2_RAM_SIZE - 0x10u));
    m_debugPc.store(m_cpuContext.pc, std::memory_order_relaxed);
    m_debugRa.store(static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[31], 0)), std::memory_order_relaxed);
    m_debugSp.store(static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[29], 0)), std::memory_order_relaxed);
    m_debugGp.store(static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[28], 0)), std::memory_order_relaxed);

    RUNTIME_LOG("Starting execution at address 0x" << std::hex << m_cpuContext.pc << std::dec);

    // A blank image to use as a framebuffer
    Image blank = GenImageColor(FB_WIDTH, FB_HEIGHT, BLANK);
    Texture2D frameTex = LoadTextureFromImage(blank);
    UnloadImage(blank);

    std::atomic<bool> gameThreadFinished{false};

    initializeRasterBackend();

    // Stall diagnosis (2026-12-08): first-chance VECH records the native stack of the
    // most recent C++ throw per thread, so the catch sites below can log where an
    // exception (e.g. the stochastic EDEADLK system_error) was thrown. Observation only.
    ps2StallDiag::installThrowSiteVech();

    std::thread gameThread([&]()
                           {
        ThreadNaming::SetCurrentThreadName("GameThread");
        try
        {
            m_eeScheduler->reset(m_memory.getRDRAM(), m_cpuContext);
            m_eeScheduler->run();
            uint32_t pc = m_debugPc.load(std::memory_order_relaxed);
            RUNTIME_LOG("Game thread returned. PC=0x" << std::hex << pc
                      << " RA=0x" << static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[31], 0)) << std::dec << std::endl);
        }
        catch (const std::system_error &e)
        {
            std::cerr << "Error during program execution: " << e.what() << std::endl;
            std::cerr << "[game-thread:system-error] code=" << e.code().value()
                      << " category=" << e.code().category().name()
                      << " vblank=" << (m_eeScheduler ? m_eeScheduler->currentVSyncTick() : 0ull)
                      << " dbgPc=0x" << std::hex << m_debugPc.load(std::memory_order_relaxed)
                      << std::dec << std::endl;
            ps2StallDiag::logLastThrowSite("game-thread-system-error");
        }
        catch (const std::exception &e)
        {
            std::cerr << "Error during program execution: " << e.what() << std::endl;
            ps2StallDiag::logLastThrowSite("game-thread-exception");
        }
        catch (...)
        {
            std::cerr << "Error during program execution: unknown exception" << std::endl;
            ps2StallDiag::logLastThrowSite("game-thread-unknown");
        }
        gameThreadFinished.store(true, std::memory_order_release); });

    // Addendum-23 single-mode nav injection (PS2X_ONLINE_NAV; default OFF = unchanged):
    // reuse the online-mode START-press nav script so two single-mode instances can
    // reach battle entry without a GGPO session — contention vs online-sync
    // discrimination (user directive 2026-12-14). Env-gated: unset = no thread,
    // behavior unchanged. The driver computes the button mask from the scheduler
    // vblank tick (frame-accurate; same window semantics as the online loop) and
    // pushes it through the existing injected-mask path (readState top priority,
    // ps2_pad.cpp). Read-only w.r.t. scheduler/game state; joined before gameThread.
    std::thread navDriverThread;
    std::atomic<bool> navDriverStop{false};
    if (const char *navEnv = std::getenv("PS2X_ONLINE_NAV"))
    {
        if (navEnv[0] != '\0')
        {
            std::vector<std::pair<uint64_t, uint64_t>> navWindows;
            {
                std::string navSpec(navEnv);
                size_t navPos = 0;
                while (navPos < navSpec.size())
                {
                    size_t navBar = navSpec.find('|', navPos);
                    if (navBar == std::string::npos) navBar = navSpec.size();
                    const std::string navItem = navSpec.substr(navPos, navBar - navPos);
                    const size_t navColon = navItem.find(':');
                    if (navColon != std::string::npos)
                    {
                        navWindows.emplace_back(std::strtoull(navItem.substr(0, navColon).c_str(), nullptr, 10),
                                                std::strtoull(navItem.substr(navColon + 1).c_str(), nullptr, 10));
                    }
                    navPos = navBar + 1;
                }
            }
            if (!navWindows.empty() && m_eeScheduler)
            {
                navDriverThread = std::thread([this, &navDriverStop, navWindows]()
                {
                    ThreadNaming::SetCurrentThreadName("NavDriver");
                    const uint16_t kNavStartPressed = 0xFFF7u; // PAD_START (0x0008) cleared, active-low
                    while (!navDriverStop.load(std::memory_order_relaxed))
                    {
                        const uint64_t frame = m_eeScheduler->currentVSyncTick();
                        uint16_t buttons = 0xFFFFu;
                        for (const auto &nv : navWindows)
                        {
                            if (frame >= nv.first && frame < nv.first + nv.second)
                            {
                                buttons = kNavStartPressed;
                                break;
                            }
                        }
                        padBackend().setInjectedMask(buttons, true);
                        std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    }
                });
                RUNTIME_LOG("[run:nav-driver] PS2X_ONLINE_NAV windows active; injected mask follows vblank tick\n");
            }
        }
    }

    // Single-mode frame-timing diagnostic (PS2X_FRAME_TIMING=1): a lightweight observer
    // thread logs (vblank, elapsed_s) whenever the scheduler vblank advances, so the
    // battle-window ms/vblank can be isolated from boot/menu. Additive and env-gated:
    // when unset, no thread is spawned and nothing here runs (zero hot-path overhead —
    // the no-impact-when-off requirement). The observer only atomically reads the
    // scheduler vblank tick and never touches game state, so it does not perturb the
    // measurement. Joined right after requestStop() at the end of run().
#if defined(_WIN32) && !defined(PLATFORM_VITA)
    void *const frameProfGameThread = static_cast<void *>(gameThread.native_handle());
#endif

    std::thread frameTimingThread;
    const bool frameTimingEnabled = []() -> bool
    {
        const char *v = std::getenv("PS2X_FRAME_TIMING");
        return v != nullptr && v[0] != '\0' && v[0] != '0';
    }();
    // PS2X_FRAME_PROF=1: per-subsystem battle-window profiling on the observer
    // thread (wall / VIF+GIF handler / GS caller / process CPU / game-thread CPU
    // per vblank interval). Additive and env-gated like the frame-timing observer.
    const bool frameProfEnabled = []() -> bool
    {
        const char *v = std::getenv("PS2X_FRAME_PROF");
        return v != nullptr && v[0] != '\0' && v[0] != '0';
    }();
    if (frameTimingEnabled || frameProfEnabled)
    {
        frameTimingThread = std::thread([&]()
        {
            ThreadNaming::SetCurrentThreadName("FrameTiming");
            const auto ftStart = std::chrono::steady_clock::now();
            // Aggregated window writes (PS2X_FRAME_TIMING_THROTTLE_MS>0; user directive
            // 2026-12-13): one enriched [frame-timing] line per throttle interval instead
            // of per-vblank-change writes (~5ms flush on S: each). Legacy (unset/0)
            // unchanged. frame-prof writes remain per-vblank (not used by speed runs).
            const uint64_t ftThrottleMs = []() -> uint64_t
            {
                const char *v = std::getenv("PS2X_FRAME_TIMING_THROTTLE_MS");
                if (v == nullptr || *v == '\0') { return 0ull; }
                const unsigned long parsed = std::strtoul(v, nullptr, 10);
                return parsed > 0ul ? static_cast<uint64_t>(parsed) : 0ull;
            }();
            uint64_t ftLastVblank = 0;
            bool ftFirst = true;
            bool pfFirst = true;
            uint64_t ftWinFrames = 0;
            auto ftLastWrite = ftStart;
            uint64_t pfLastWallNs = 0, pfLastProc = 0, pfLastGame = 0, pfLastVifGif = 0, pfLastGs = 0;
            // Wall watchdog (single mode; PS2X_WALL_WATCHDOG_MS>0; default OFF = no
            // change): when vblank stops advancing for the threshold, dump the EE
            // kernel snapshot (thread states + semaphore counts + key guest slots +
            // live dispatch pc/ra) so the battle-entry wall's primary block is
            // identifiable at the stall (th1/sema5 GsCallback vs th3/sema9 RPC vs
            // th4/sema10 pump vs active-flag gp-0x78DC). Mirrors the online observer
            // in main.cpp; added for addendum-25 root-cause discrimination (i89/i90).
            // Observation-only, read-only, outside step(), capped at 8 dumps/episode.
            const uint64_t wdWatchdogMs = []() -> uint64_t
            {
                const char *v = std::getenv("PS2X_WALL_WATCHDOG_MS");
                if (v == nullptr || *v == '\0') { return 0ull; }
                const unsigned long parsed = std::strtoul(v, nullptr, 10);
                return parsed > 0ul ? static_cast<uint64_t>(parsed) : 0ull;
            }();
            auto wdStallStart = ftStart;
            auto wdLastDump = ftStart;
            int wdDumpCount = 0;
            uint64_t wdLastVblank = 0;
            auto wdRead32 = [&](uint32_t addr) -> uint32_t
            {
                uint32_t val = 0;
                const uint8_t *rd = m_memory.getRDRAM();
                if (rd != nullptr && static_cast<size_t>(addr) + 4u <= 0x2000000u)
                {
                    std::memcpy(&val, rd + addr, sizeof(val));
                }
                return val;
            };
            while (!isStopRequested() && !gameThreadFinished.load(std::memory_order_acquire))
            {
                const uint64_t vb = m_eeScheduler ? m_eeScheduler->currentVSyncTick() : 0ull;
                const auto ftNow = std::chrono::steady_clock::now();
                if (ftFirst || vb != ftLastVblank)
                {
                    if (ftThrottleMs == 0ull)
                    {
                        const double el = std::chrono::duration<double>(ftNow - ftStart).count();
                        std::cerr << "[frame-timing] vblank=" << vb << " elapsed_s=" << el << std::endl;
                    }
                    if (!ftFirst)
                    {
                        ftWinFrames += vb - ftLastVblank;
                    }
                    ftLastVblank = vb;
                    ftFirst = false;
                    if (frameProfEnabled)
                    {
                        const uint64_t nowWall = ps2FrameProf::nowNs();
                        uint64_t proc100ns = 0, game100ns = 0;
                        ps2FrameProf::sampleCpu(&proc100ns, &game100ns, frameProfGameThread);
                        const uint64_t vifGif = ps2FrameProf::gVifGifNs.load(std::memory_order_relaxed);
                        const uint64_t gs = ps2FrameProf::gGsCallerNs.load(std::memory_order_relaxed);
                        if (pfFirst)
                        {
                            pfLastWallNs = nowWall;
                            pfLastProc = proc100ns;
                            pfLastGame = game100ns;
                            pfLastVifGif = vifGif;
                            pfLastGs = gs;
                            pfFirst = false;
                        }
                        else
                        {
                            const double wallMs = static_cast<double>(nowWall - pfLastWallNs) / 1e6;
                            const double procMs = static_cast<double>(proc100ns - pfLastProc) / 1e4;
                            const double gameMs = static_cast<double>(game100ns - pfLastGame) / 1e4;
                            const double otherMs = procMs - gameMs;
                            const double vifMs = static_cast<double>(vifGif - pfLastVifGif) / 1e6;
                            const double gsMs = static_cast<double>(gs - pfLastGs) / 1e6;
                            std::cerr << "[frame-prof] vblank=" << vb
                                      << " wall_ms=" << wallMs
                                      << " vifgif_ms=" << vifMs
                                      << " gs_caller_ms=" << gsMs
                                      << " proc_cpu_ms=" << procMs
                                      << " game_cpu_ms=" << gameMs
                                      << " other_cpu_ms=" << otherMs << std::endl;
                        }
                        pfLastWallNs = nowWall;
                        pfLastProc = proc100ns;
                        pfLastGame = game100ns;
                        pfLastVifGif = vifGif;
                        pfLastGs = gs;
                    }
                }
                if (ftThrottleMs > 0ull)
                {
                    const double sinceWrite = std::chrono::duration<double>(ftNow - ftLastWrite).count();
                    if (sinceWrite * 1000.0 >= static_cast<double>(ftThrottleMs))
                    {
                        const double el = std::chrono::duration<double>(ftNow - ftStart).count();
                        const double rate = sinceWrite > 0.0
                                                ? static_cast<double>(ftWinFrames) / sinceWrite : 0.0;
                        std::cerr << "[frame-timing] vblank=" << ftLastVblank << " elapsed_s=" << el
                                  << " win_s=" << sinceWrite << " win_frames=" << ftWinFrames
                                  << " win_rate_r=" << rate << std::endl;
                        ftWinFrames = 0;
                        ftLastWrite = ftNow;
                    }
                }
                if (wdWatchdogMs > 0ull && m_eeScheduler)
                {
                    if (vb != wdLastVblank)
                    {
                        wdLastVblank = vb;
                        wdStallStart = ftNow;
                        wdDumpCount = 0;
                    }
                    else if (wdDumpCount < 8)
                    {
                        const double wdIdleMs = std::chrono::duration<double, std::milli>(ftNow - wdStallStart).count();
                        const double wdSinceDump = std::chrono::duration<double, std::milli>(ftNow - wdLastDump).count();
                        if (wdIdleMs >= static_cast<double>(wdWatchdogMs) &&
                            (wdDumpCount == 0 || wdSinceDump >= 2.0 * static_cast<double>(wdWatchdogMs)))
                        {
                            ++wdDumpCount;
                            wdLastDump = ftNow;
                            const EeKernelSnapshot ss = m_eeScheduler->snapshot();
                            std::ostringstream snap;
                            snap << "[stall-snapshot] vblank=" << vb
                                 << " elapsed_s=" << std::chrono::duration<double>(ftNow - ftStart).count()
                                 << " idle_ms=" << static_cast<long long>(wdIdleMs)
                                 << " dump=" << wdDumpCount
                                 << " seq=" << ss.sequence
                                 << " eeCycle=" << ss.eeCycle
                                 << " running=" << ss.runningThreadId
                                 << " nthreads=" << ss.threads.size();
                            for (const auto &t : ss.threads)
                            {
                                snap << " th(id=" << t.id
                                     << " st=" << static_cast<int>(t.status)
                                     << " wr=" << static_cast<int>(t.waitReason)
                                     << " wid=" << t.waitId
                                     << " pc=0x" << std::hex << t.pc
                                     << " ra=0x" << t.ra << std::dec
                                     << " wv=" << t.waitEnterVblank
                                     << " wc=" << t.waitCount
                                     << " ir=" << (t.inReadyQueue ? 1 : 0)
                                     << " pr=" << t.readyQueuePriority << ")";
                            }
                            for (const auto &s : ss.semaphores)
                            {
                                snap << " sm(id=" << s.id << " c=" << s.count
                                     << " max=" << s.maxCount << " w=" << s.waiters
                                     << " sig=" << s.signalCount
                                     << " lastSigTh=" << s.lastSignalerThreadId << ")";
                            }
                            for (const auto &f : ss.eventFlags)
                            {
                                snap << " fl(id=" << f.id << " b=0x" << std::hex << f.bits
                                     << std::dec << " w=" << f.waiters << ")";
                            }
                            snap << " act_78dc=" << wdRead32(0x2FC794u)
                                 << " pumpgate_788c=" << wdRead32(0x2FC7E4u)
                                 << " pump_prod_78d4=" << wdRead32(0x2FC79Cu)
                                 << " pump_cons_78d8=" << wdRead32(0x2FC798u)
                                 << " rpc_prod_78e0=" << wdRead32(0x2FC790u)
                                 << " rpc_cons_78e8=" << wdRead32(0x2FC788u)
                                 << " pumpstop_7aa8=" << wdRead32(0x2FC5C8u)
                                 << " state9c=" << wdRead32(0x39249Cu)
                                 << " stage_a0=" << wdRead32(0x3924A0u)
                                 << " inflight_b4=" << wdRead32(0x3924B4u);
                            EeLiveGuestInfo lgi{};
                            if (m_eeScheduler->liveGuestInfo(lgi))
                            {
                                snap << " liveTid=" << lgi.threadId
                                     << " guestExec=" << (lgi.executing ? 1 : 0)
                                     << " livePc=0x" << std::hex << lgi.pc
                                     << " liveRa=0x" << lgi.ra << " liveSp=0x" << lgi.sp << std::dec;
                            }
                            std::cerr << snap.str() << std::endl;
                        }
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
        });
    }

#if defined(_WIN32) && !defined(PLATFORM_VITA)
    void *const r013GameThreadHandle = static_cast<void *>(gameThread.native_handle());
#else
    void *const r013GameThreadHandle = nullptr;
#endif

    const std::string r013DumpDir = []() -> std::string
    { const char *v = std::getenv("PS2X_R013_DUMP_DIR"); return (v && *v) ? std::string(v) : std::string("scratch/r013_stall_dump"); }();

    // Host-loop watchdog (2026-12-07 stall analysis): the r013 stall detector runs inside
    // the host loop, so a stuck host loop produces no dump at all (silent hang, .114
    // speed_probe 2026-12-07: frozen at vblank~65400 with no dump). This independent
    // thread watches a heartbeat the host loop bumps every iteration; after ~10s stale
    // it logs and writes a best-effort watchdog.txt (exposed debug context + scheduler
    // snapshot). Observation only.
    std::atomic<uint64_t> r013Heartbeat{0};
    std::thread r013Watchdog([&]()
    {
        ThreadNaming::SetCurrentThreadName("R013Watchdog");
        uint64_t lastBeat = r013Heartbeat.load(std::memory_order_relaxed);
        uint32_t staleRounds = 0u;
        bool watchdogDumped = false;
        while (!isStopRequested())
        {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            if (isStopRequested())
            {
                break;
            }
            const uint64_t beat = r013Heartbeat.load(std::memory_order_relaxed);
            if (beat != lastBeat)
            {
                lastBeat = beat;
                staleRounds = 0u;
                continue;
            }
            ++staleRounds;
            if (staleRounds >= 5u && !watchdogDumped)
            {
                watchdogDumped = true;
                const uint64_t staleVblank = m_eeScheduler ? m_eeScheduler->currentVSyncTick() : 0ull;
                RUNTIME_LOG("[r013:watchdog] host-loop-stale rounds=" << staleRounds
                          << " approx_stale_s=" << (staleRounds * 2u)
                          << " gameThreadFinished=" << (gameThreadFinished.load(std::memory_order_acquire) ? 1 : 0)
                          << " vblank=" << staleVblank
                          << " dbgPc=0x" << std::hex << m_debugPc.load(std::memory_order_relaxed)
                          << " dbgRa=0x" << m_debugRa.load(std::memory_order_relaxed)
                          << " dbgSp=0x" << m_debugSp.load(std::memory_order_relaxed)
                          << " dbgGp=0x" << m_debugGp.load(std::memory_order_relaxed) << std::dec);
                std::cout.flush();
                std::error_code ec;
                const std::filesystem::path wdir(r013DumpDir);
                std::filesystem::create_directories(wdir, ec);
                std::ofstream wout(wdir / "watchdog.txt");
                wout << "host_loop_stale rounds=" << staleRounds << " approx_stale_s=" << (staleRounds * 2u) << "\n"
                     << "vblank=" << staleVblank << "\n"
                     << "dbgPc=0x" << std::hex << m_debugPc.load(std::memory_order_relaxed)
                     << " dbgRa=0x" << m_debugRa.load(std::memory_order_relaxed)
                     << " dbgSp=0x" << m_debugSp.load(std::memory_order_relaxed)
                     << " dbgGp=0x" << m_debugGp.load(std::memory_order_relaxed) << std::dec << "\n";
                if (m_eeScheduler)
                {
                    const auto wsnap = m_eeScheduler->snapshot();
                    wout << "eeCycle=" << wsnap.eeCycle << " running_thread=" << wsnap.runningThreadId << "\n";
                    for (const auto &t : wsnap.threads)
                    {
                        wout << "thread id=" << t.id << " pc=0x" << std::hex << t.pc << " ra=0x" << t.ra
                             << " sp=0x" << t.sp << std::dec << " status=" << static_cast<int>(t.status)
                             << " wait=" << static_cast<int>(t.waitReason) << "(id=" << t.waitId << ")"
                             << " waitAgeCycles=" << (wsnap.eeCycle >= t.waitEnterCycle ? wsnap.eeCycle - t.waitEnterCycle : 0ull)
                             << " waitCount=" << t.waitCount << "\n";
                    }
                    for (const auto &s : wsnap.semaphores)
                    {
                        wout << "semaphore id=" << s.id << " count=" << s.count << " waiters=" << s.waiters
                             << " lastSignalVblank=" << s.lastSignalVblank << " lastSignaler=" << s.lastSignalerThreadId
                             << " signalCount=" << s.signalCount << "\n";
                    }
                }
                RUNTIME_LOG("[r013:watchdog] watchdog-dump-done dir=" << r013DumpDir << "\n");
                std::cout.flush();
            }
            // Hardening (2026-12-08, r088_stall_instr_3): after the one-shot watchdog dump,
            // hard-exit if the host loop stays stale for 5 more rounds (~10s). Run 3 zombied
            // (host loop hung in dump frame capture; log silent 34+ min; single-runner slot
            // blocked). Evidence is on disk by then; exit code 93 marks a watchdog kill.
            // quick_exit: no static destructors / atexit (they could hang on the stuck state).
            if (watchdogDumped && staleRounds >= 10u)
            {
                RUNTIME_LOG("[r013:watchdog] host-loop-stale rounds=" << staleRounds
                            << " sustained after watchdog dump - hard exit 93\n");
                std::cout.flush();
                std::quick_exit(93);
            }
        }
    });

    uint64_t tick = 0;

    // R013 experimental device (2026-12-02 main-side port; mirrors review-side ps2_runtime.cpp 3295-3543).
    // PS2X_R013_STALL_DUMP=1: watch progress counters (DMA/GIF/GS-write/VIF-write) in the host loop;
    //   if there is no progress for N consecutive samples (PS2X_R013_STALL_SAMPLES, default 800 — 2026-12-08 widening to cover ~10s transient CD reads), dump state and requestStop().
    //   Sample interval is PS2X_R013_STALL_SAMPLE_TICKS (host-loop iterations, default 120). vblank is recorded per sample.
    // PS2X_R013_TARGET_VBLANK=<n>: minimize observation logs; on reaching vblank <n>, dump state and exit normally.
    // PS2X_R013_DUMP_DIR=<dir>: dump output directory (default scratch/r013_stall_dump).
    const bool r013StallDump = std::getenv("PS2X_R013_STALL_DUMP") != nullptr;
    const uint32_t r013StallSamples = []() -> uint32_t
    { const char *v = std::getenv("PS2X_R013_STALL_SAMPLES"); return (v && *v) ? static_cast<uint32_t>(std::strtoul(v, nullptr, 10)) : 800u; }();
    const uint32_t r013SampleTicks = []() -> uint32_t
    { const char *v = std::getenv("PS2X_R013_STALL_SAMPLE_TICKS"); return (v && *v) ? static_cast<uint32_t>(std::strtoul(v, nullptr, 10)) : 120u; }();
    const uint64_t r013TargetVblank = []() -> uint64_t
    { const char *v = std::getenv("PS2X_R013_TARGET_VBLANK"); return (v && *v) ? std::strtoull(v, nullptr, 10) : 0ull; }();
    const bool r013FastForwardQuiet = r013TargetVblank > 0ull;
    const auto r013RunStart = std::chrono::steady_clock::now();
    struct R013TickRecord
    {
        uint64_t loopTick = 0;
        uint64_t vblank = 0;
        uint32_t pc = 0;
        uint32_t ra = 0;
        uint32_t sp = 0;
        uint32_t gp = 0;
        uint64_t dma = 0;
        uint64_t gif = 0;
        uint64_t gsw = 0;
        uint64_t vif = 0;
        uint32_t threads = 0;
        int runningThread = 0;
        // Spin diagnosis (2026-12-08): executing = isExecutingGuest (true only while a recompiled
        // function is running, EeScheduler dispatch); livePc = running thread's live activeContext pc
        // (currentContext()), updated per guest instruction. m_debugPc is republished only at dispatch,
        // so a stall with executing=1 and livePc cycling in a narrow range is a guest tight-spin;
        // executing=0 with frozen livePc is a blocked/idle scheduler state.
        bool executing = false;
        uint32_t livePc = 0;
        // Blocked vs spinning discriminator (2026-12-08): cumulative kernel+user CPU
        // time of the game thread at sample time. A spinning guest loop burns CPU
        // (rising), a natively blocked thread does not (flat).
        uint64_t gameCpuMs = 0;
    };
    std::vector<R013TickRecord> r013Ring;
    r013Ring.reserve(64);
    uint64_t r013LoopTick = 0;
    uint64_t r013PrevDma = std::numeric_limits<uint64_t>::max();
    uint64_t r013PrevGif = r013PrevDma;
    uint64_t r013PrevGs = r013PrevDma;
    uint64_t r013PrevVif = r013PrevDma;
    uint32_t r013NoProgressSamples = 0;
    uint64_t r013PrevVblank = 0ull;
    uint32_t r013VblankFrozenSamples = 0;
    bool r013Dumped = false;

    // Auto-op controller v1 (Option A closed loop, 2026-12-08). Scene-state
    // detection reads the 0x30bfc1 stride-0x10 enum quad from guest RAM at the
    // R013 vblank sample point; the trusted enum drives a minimal state machine
    // (attract=observe only, charselect=START press cycle until battle,
    // battle=observe only). The resulting mask is pushed into PSPadBackend via
    // setAutoOpMask(); the pad backend prefers it over the scenario mask only
    // while a trusted action is active. Gated by PS2X_AUTO_OP=1 (additive):
    // when unset, nothing here runs and the existing pad path is unchanged.
    const bool r013AutoOpEnabled = []() -> bool
    {
        const char *v = std::getenv("PS2X_AUTO_OP");
        return v != nullptr && v[0] != '\0' && v[0] != '0';
    }();
    constexpr uint32_t kAutoOpEnumAddr = 0x30bfc1u;
    constexpr uint32_t kAutoOpEnumStride = 0x10u;
    constexpr uint8_t kAutoOpSceneAttract = 0u;
    constexpr uint8_t kAutoOpSceneCharSelect = 1u;
    constexpr uint8_t kAutoOpSceneBattle = 2u;
    // START press window: hold 75 vblank, re-press every 300 vblank. Guest
    // sio2 poll is ~30 vblank, so the 75-vblank hold stays well above the poll
    // interval (same recipe shape as the observe_start_1 mash that reached
    // battle).
    constexpr uint64_t kAutoOpPressDurationVblank = 75u;
    constexpr uint64_t kAutoOpPressIntervalVblank = 300u;
    constexpr uint16_t kAutoOpMaskReleased = 0xFFFFu;      // active-low, all up
    constexpr uint16_t kAutoOpMaskStartPressed = 0xFFF7u;  // START bit (0x0008) cleared
    constexpr uint32_t kAutoOpLogMax = 1024u;
    int autoOpPhase = 0;                   // 0=idle/attract, 1=charselect pressing, 2=battle observe
    uint8_t autoOpLastEnum = 0xFFu;       // last trusted enum seen (0xFF = none yet)
    uint64_t autoOpPressStartVblank = 0;  // vblank anchor of the current press cycle
    uint32_t autoOpLogCount = 0;
    bool autoOpNoRdramLogged = false;

    auto r013DumpState = [&](const char *reason)
    {
        if (r013Dumped)
        {
            return;
        }
        r013Dumped = true;
        RUNTIME_LOG("[r013:dump-start] reason=" << reason << "\n");
        std::cout.flush();
        std::error_code ec;
        const std::filesystem::path dir(r013DumpDir);
        std::filesystem::create_directories(dir, ec);
        // Stall diagnosis (2026-12-08): suspended-thread StackWalk64 for every process
        // thread, written FIRST (before any phase that can hang, e.g. the live GS read
        // in captureR013DumpFrame). Shows where each thread is blocked or spinning.
        ps2StallDiag::captureAllThreadStacks(r013DumpDir.c_str());

        std::string r013FrameSource = "none";
        bool r013SnapshotAttempted = false;
        bool r013SnapshotOk = false;

        auto captureR013DumpFrame = [&](const std::filesystem::path &dumpDir) {
            if (s_r013HasFrame && !s_r013LastFrame.empty()) {
                r013FrameSource = "upload";
                return;
            }
            if (!pcsx2gs::active()) {
                return;
            }

            {
                const GSRegisters &gs = m_memory.gs();
                auto decodeLocalDisplaySize = [](uint64_t display64, uint32_t &width, uint32_t &height) {
                    const uint32_t dw = static_cast<uint32_t>((display64 >> 32u) & 0xFFFu);
                    const uint32_t dh = static_cast<uint32_t>((display64 >> 44u) & 0x7FFu);
                    const uint32_t magh = static_cast<uint32_t>((display64 >> 23u) & 0xFu);
                    width = (dw + 1u) / (magh + 1u);
                    height = dh + 1u;
                    if (width < 64u || height < 64u) {
                        width = static_cast<uint32_t>(FB_WIDTH);
                        height = static_cast<uint32_t>(DEFAULT_DISPLAY_HEIGHT);
                    }
                    width = std::min<uint32_t>(width, static_cast<uint32_t>(FB_WIDTH));
                    height = std::min<uint32_t>(height, static_cast<uint32_t>(FB_HEIGHT));
                };
                auto decodeLocalDisplayFrame = [](uint64_t dispfb64) {
                    GSFrameReg frame{};
                    frame.fbp = static_cast<uint32_t>(dispfb64 & 0x1FFu);
                    frame.fbw = static_cast<uint32_t>((dispfb64 >> 9u) & 0x3Fu);
                    frame.psm = static_cast<uint8_t>((dispfb64 >> 15u) & 0x1Fu);
                    return frame;
                };
                auto decodeLocalReadOrigin = [](uint64_t dispfb64, uint32_t &x, uint32_t &y) {
                    x = static_cast<uint32_t>((dispfb64 >> 32u) & 0x7FFu);
                    y = static_cast<uint32_t>((dispfb64 >> 43u) & 0x7FFu);
                };

                uint32_t display1Width = 0u, display1Height = 0u;
                uint32_t display2Width = 0u, display2Height = 0u;
                decodeLocalDisplaySize(gs.display1, display1Width, display1Height);
                decodeLocalDisplaySize(gs.display2, display2Width, display2Height);
                const GSFrameReg displayFrame1 = decodeLocalDisplayFrame(gs.dispfb1);
                const GSFrameReg displayFrame2 = decodeLocalDisplayFrame(gs.dispfb2);
                uint32_t displayOrigin1X = 0u, displayOrigin1Y = 0u;
                uint32_t displayOrigin2X = 0u, displayOrigin2Y = 0u;
                decodeLocalReadOrigin(gs.dispfb1, displayOrigin1X, displayOrigin1Y);
                decodeLocalReadOrigin(gs.dispfb2, displayOrigin2X, displayOrigin2Y);

                auto tryReadLocalCandidate = [&](const GSFrameReg &frame,
                                                 uint32_t originX,
                                                 uint32_t originY,
                                                 uint32_t width,
                                                 uint32_t height,
                                                 const char *label) -> bool {
                    if (width == 0u || height == 0u) {
                        return false;
                    }

                    uint32_t bpp = 0u;
                    if (frame.psm == GS_PSM_CT32) {
                        bpp = 4u;
                    } else if (frame.psm == GS_PSM_CT24) {
                        bpp = 3u;
                    } else if (frame.psm == GS_PSM_CT16 || frame.psm == GS_PSM_CT16S) {
                        bpp = 2u;
                    } else {
                        return false;
                    }

                    const uint64_t rawBytes64 = static_cast<uint64_t>(width) * static_cast<uint64_t>(height) * bpp;
                    if (rawBytes64 == 0ull || rawBytes64 > 4ull * 1024ull * 1024ull) {
                        return false;
                    }

                    std::vector<uint8_t> raw(static_cast<size_t>(rawBytes64));
                    const uint64_t sbp = static_cast<uint64_t>(frame.fbp & 0x3FFFu);
                    const uint64_t sbw = static_cast<uint64_t>((frame.fbw != 0u ? frame.fbw : static_cast<uint32_t>((width + 63u) / 64u)) & 0x3Fu);
                    const uint64_t psm = static_cast<uint64_t>(frame.psm & 0x3Fu);
                    const uint64_t bitbltbuf = sbp | (sbw << 16u) | (psm << 24u) | (sbp << 32u) | (sbw << 48u) | (psm << 56u);
                    const uint64_t xOrigin = static_cast<uint64_t>(originX & 0x7FFu);
                    const uint64_t yOrigin = static_cast<uint64_t>(originY & 0x7FFu);
                    const uint64_t trxpos = xOrigin | (yOrigin << 16u) | (xOrigin << 32u) | (yOrigin << 48u);
                    const uint64_t trxreg = static_cast<uint64_t>(width & 0xFFFu) | (static_cast<uint64_t>(height & 0xFFFu) << 32u);

                    const uint32_t got = pcsx2gs::readLocal(raw.data(), static_cast<uint32_t>(raw.size()), bitbltbuf, trxpos, trxreg);
                    if (got < static_cast<uint32_t>(raw.size())) {
                        RUNTIME_LOG("[r013:gpu-read-local] label=" << label << " got=" << got
                                                                 << " expected=" << raw.size() << " result=short\n");
                        return false;
                    }

                    std::vector<uint8_t> packed(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 0u);
                    uint32_t nonblack = 0u;
                    for (uint32_t y = 0u; y < height; ++y) {
                        for (uint32_t x = 0u; x < width; ++x) {
                            const size_t pixelIndex = static_cast<size_t>(y) * width + x;
                            const size_t dstOffset = pixelIndex * 4u;
                            uint8_t *dst = packed.data() + dstOffset;
                            if (frame.psm == GS_PSM_CT32) {
                                const size_t srcOffset = pixelIndex * 4u;
                                const uint32_t color = static_cast<uint32_t>(raw[srcOffset]) |
                                                       (static_cast<uint32_t>(raw[srcOffset + 1u]) << 8u) |
                                                       (static_cast<uint32_t>(raw[srcOffset + 2u]) << 16u) |
                                                       (static_cast<uint32_t>(raw[srcOffset + 3u]) << 24u);
                                dst[0u] = static_cast<uint8_t>(color);
                                dst[1u] = static_cast<uint8_t>(color >> 8u);
                                dst[2u] = static_cast<uint8_t>(color >> 16u);
                            } else if (frame.psm == GS_PSM_CT24) {
                                const size_t srcOffset = pixelIndex * 3u;
                                dst[0u] = raw[srcOffset];
                                dst[1u] = raw[srcOffset + 1u];
                                dst[2u] = raw[srcOffset + 2u];
                            } else {
                                const size_t srcOffset = pixelIndex * 2u;
                                uint16_t color = 0u;
                                std::memcpy(&color, raw.data() + srcOffset, sizeof(color));
                                const uint32_t r = static_cast<uint32_t>(color & 31u);
                                const uint32_t g = static_cast<uint32_t>((color >> 5u) & 31u);
                                const uint32_t b = static_cast<uint32_t>((color >> 10u) & 31u);
                                dst[0u] = static_cast<uint8_t>((r << 3u) | (r >> 2u));
                                dst[1u] = static_cast<uint8_t>((g << 3u) | (g >> 2u));
                                dst[2u] = static_cast<uint8_t>((b << 3u) | (b >> 2u));
                            }
                            dst[3u] = 255u;
                            if (dst[0u] != 0u || dst[1u] != 0u || dst[2u] != 0u) {
                                ++nonblack;
                            }
                        }
                    }

                    if (nonblack == 0u) {
                        RUNTIME_LOG("[r013:gpu-read-local] label=" << label << " size=" << width << "x" << height
                                                                   << " nonblack=0 result=black\n");
                        return false;
                    }

                    s_r013LastFrame.swap(packed);
                    s_r013LastFrameW = width;
                    s_r013LastFrameH = height;
                    s_r013HasFrame = true;
                    RUNTIME_LOG("[r013:gpu-read-local] label=" << label << " size=" << width << "x" << height
                                                               << " nonblack=" << nonblack << " frame_bytes=" << s_r013LastFrame.size() << "\n");
                    r013FrameSource = std::string("gs-read-local:") + label;
                    return true;
                };

                GSFrameReg preferredFrame{};
                uint32_t preferredDestFbp = 0u;
                const bool hasPreferred = m_gs.getPreferredDisplaySource(preferredFrame, preferredDestFbp);

                const bool gotDisplay1 = tryReadLocalCandidate(displayFrame1, displayOrigin1X, displayOrigin1Y,
                                                               display1Width, display1Height, "display1");
                if (gotDisplay1) {
                    return;
                }
                if (tryReadLocalCandidate(displayFrame2, displayOrigin2X, displayOrigin2Y,
                                          display2Width, display2Height, "display2")) {
                    return;
                }
                if (hasPreferred) {
                    const bool preferredForDisplay1 = preferredDestFbp == displayFrame1.fbp;
                    const uint32_t prefWidth = preferredForDisplay1 ? display1Width : display2Width;
                    const uint32_t prefHeight = preferredForDisplay1 ? display1Height : display2Height;
                    if (tryReadLocalCandidate(preferredFrame, 0u, 0u, prefWidth, prefHeight, "preferred")) {
                        return;
                    }
                }
                const GSFrameReg contextFrame0 = m_gs.getContextFrame(0);
                const GSFrameReg contextFrame1 = m_gs.getContextFrame(1);
                if (tryReadLocalCandidate(contextFrame0, 0u, 0u, display1Width, display1Height, "context0")) {
                    return;
                }
                if (tryReadLocalCandidate(contextFrame1, 0u, 0u, display1Width, display1Height, "context1")) {
                    return;
                }
            }

            std::vector<uint8_t> gsVram;
            if (pcsx2gs::saveVram(gsVram) && !gsVram.empty()) {
                const GSRegisters &gs = m_memory.gs();
                GSPresentationRequest request{};
                request.pmode = gs.pmode;
                request.smode2 = gs.smode2;
                request.dispfb1 = gs.dispfb1;
                request.display1 = gs.display1;
                request.dispfb2 = gs.dispfb2;
                request.display2 = gs.display2;
                request.bgcolor = gs.bgcolor;
                request.vsyncTick = gs.vsyncTick.load(std::memory_order_acquire);
                request.contextFrames[0] = m_gs.getContextFrame(0);
                request.contextFrames[1] = m_gs.getContextFrame(1);
                request.hasPreferredSource = m_gs.getPreferredDisplaySource(request.preferredSource, request.preferredDestFbp);

                GSCpuBackend snapshotBackend;
                snapshotBackend.SetAsync(false);
                snapshotBackend.SetDisplayRegisters(&m_memory.gs());
                snapshotBackend.Initialize(gsVram.data(), static_cast<uint32_t>(gsVram.size()));
                PresentationFrame frame = snapshotBackend.Present(request);

                if (frame) {
                    const uint32_t outWidth = std::min<uint32_t>(std::max<uint32_t>(1u, frame.width), static_cast<uint32_t>(FB_WIDTH));
                    const uint32_t outHeight = std::min<uint32_t>(std::max<uint32_t>(1u, frame.height), static_cast<uint32_t>(FB_HEIGHT));
                    const size_t srcStride = static_cast<size_t>(FB_WIDTH) * 4u;
                    const size_t dstStride = static_cast<size_t>(outWidth) * 4u;
                    std::vector<uint8_t> packed(dstStride * outHeight, 0u);
                    uint32_t nonblack = 0u;
                    for (uint32_t y = 0; y < outHeight; ++y) {
                        const size_t srcOffset = static_cast<size_t>(y) * srcStride;
                        const size_t dstOffset = static_cast<size_t>(y) * dstStride;
                        if (srcOffset + dstStride <= frame.pixels.size() && dstOffset + dstStride <= packed.size()) {
                            std::memcpy(packed.data() + dstOffset, frame.pixels.data() + srcOffset, dstStride);
                            const uint8_t *row = packed.data() + dstOffset;
                            for (uint32_t x = 0; x < outWidth; ++x) {
                                if (row[x * 4u] != 0u || row[x * 4u + 1u] != 0u || row[x * 4u + 2u] != 0u)
                                    ++nonblack;
                            }
                        }
                    }
                    if (nonblack == 0u) {
                        RUNTIME_LOG("[r013:gpu-frame] source=savevram size=" << outWidth << "x" << outHeight
                                                                            << " nonblack=0 result=black vram_bytes=" << gsVram.size() << "\n");
                    } else {
                        s_r013LastFrame.swap(packed);
                        s_r013LastFrameW = outWidth;
                        s_r013LastFrameH = outHeight;
                        s_r013HasFrame = true;
                        RUNTIME_LOG("[r013:gpu-frame] source=savevram size=" << outWidth << "x" << outHeight
                                                                            << " nonblack=" << nonblack
                                                                            << " frame_bytes=" << s_r013LastFrame.size()
                                                                            << " vram_bytes=" << gsVram.size() << "\n");
                        r013FrameSource = "gs-savevram";
                        return;
                    }
                }
            }

            r013SnapshotAttempted = true;
            const std::string pngPath = (dumpDir / "frame.png").string();
            const int snapshotResult = pcsx2gs::snapshot(pngPath);
            r013SnapshotOk = (snapshotResult != 0);
            RUNTIME_LOG("[r013:pcsx2-snapshot] ok=" << snapshotResult << " path=" << pngPath << "\n");
            std::cout.flush();
            r013FrameSource = r013SnapshotOk ? "pcsx2-snapshot" : "pcsx2-snapshot-failed";
        };

        // Hardening (2026-12-08, r088_stall_instr_3): captureR013DumpFrame moved to just
        // before the frame.png snapshot phase (after all state/dump files below). The live
        // GS read inside it can hang when the guest is mid-GS-operation at stall time (run 3:
        // host loop hung in the capture, no dump files written, process zombied 34+ min).
        // Writing meta/scheduler/gp_watch/tick_ring/iop/rdram first keeps those files even if
        // the frame capture hangs; the watchdog hard-exit then reclaims the process.
        const uint64_t vblank = m_eeScheduler ? m_eeScheduler->currentVSyncTick() : 0ull;
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - r013RunStart).count();
        const uint64_t dmaNow = m_memory.dmaStartCount();
        const uint64_t gifNow = m_memory.gifCopyCount();
        const uint64_t gsNow = m_memory.gsWriteCount();
        const uint64_t vifNow = m_memory.vifWriteCount();
        const uint32_t dbgPc = m_debugPc.load(std::memory_order_relaxed);
        const uint32_t dbgRa = m_debugRa.load(std::memory_order_relaxed);
        const uint32_t dbgSp = m_debugSp.load(std::memory_order_relaxed);
        const uint32_t dbgGp = m_debugGp.load(std::memory_order_relaxed);
        const auto snap = m_eeScheduler ? m_eeScheduler->snapshot() : EeKernelSnapshot{};
        RUNTIME_LOG("[r013:dump-phase] meta_begin\n");
        std::cout.flush();
        {
            std::ofstream out(dir / "meta.txt");
            out << "reason=" << reason << "\n";
            out << "vblank=" << vblank << " host_tick=" << tick << " loop_tick=" << r013LoopTick << " elapsed_s=" << elapsed << "\n";
            out << "pc=0x" << std::hex << dbgPc << " ra=0x" << dbgRa << " sp=0x" << dbgSp << " gp=0x" << dbgGp << std::dec << "\n";
            out << "dma=" << dmaNow << " gif=" << gifNow << " gs_write=" << gsNow << " vif_write=" << vifNow << "\n";
            out << "env: stall=" << (r013StallDump ? 1 : 0) << " stall_samples=" << r013StallSamples
                << " sample_ticks=" << r013SampleTicks << " target_vblank=" << r013TargetVblank << "\n";
            out << "frame=" << (s_r013HasFrame ? 1 : 0) << " frame_size=" << s_r013LastFrameW << "x" << s_r013LastFrameH
                << " frame_source=" << r013FrameSource;
            if (r013SnapshotAttempted)
                out << " snapshot_ok=" << (r013SnapshotOk ? 1 : 0);
            out << "\n";
        }
        RUNTIME_LOG("[r013:dump-phase] meta_done\n");
        std::cout.flush();
        {
            std::ofstream out(dir / "ee_context.txt");
            out << "pc=0x" << std::hex << m_cpuContext.pc << std::dec << "\n";
            out << "insn_count=" << m_cpuContext.insn_count << "\n";
            out << "hi=0x" << std::hex << m_cpuContext.hi << " lo=0x" << m_cpuContext.lo
                << " hi1=0x" << m_cpuContext.hi1 << " lo1=0x" << m_cpuContext.lo1 << std::dec << "\n";
            for (int i = 0; i < 32; ++i)
            {
                out << "r" << i << "=0x" << std::hex
                    << static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[i], 1)) << "_"
                    << static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[i], 0)) << std::dec << "\n";
            }
        }
        {
            std::ofstream out(dir / "scheduler.txt");
            out << "sequence=" << snap.sequence << " ee_cycle=" << snap.eeCycle << " slice_end=" << snap.sliceEndCycle
                << " next_event=" << snap.nextEventCycle << " running_thread=" << snap.runningThreadId << "\n";
            out << "ready_queues=" << (m_eeScheduler ? m_eeScheduler->readyQueueSummary() : std::string("none")) << "\n";
            for (const auto &t : snap.threads)
            {
                out << "thread id=" << t.id << " pc=0x" << std::hex << t.pc << " ra=0x" << t.ra << " sp=0x" << t.sp
                    << " gp=0x" << t.gp << " entry=0x" << t.entry << " stack=0x" << t.stack << std::dec
                    << " prio=" << t.initialPriority << "/" << t.currentPriority
                << " status=" << static_cast<int>(t.status) << " wait=" << static_cast<int>(t.waitReason) << "(id=" << t.waitId << ")"
                << " suspend=" << t.suspendCount << " wakeup=" << t.wakeupCount << " depth=" << t.invocationDepth
                << " waitEnterCycle=" << t.waitEnterCycle
                << " waitAgeCycles=" << (snap.eeCycle >= t.waitEnterCycle ? snap.eeCycle - t.waitEnterCycle : 0ull)
                << " waitEnterVblank=" << t.waitEnterVblank << " waitCount=" << t.waitCount
                << " in_ready_queue=" << (t.inReadyQueue ? 1 : 0) << " ready_prio=" << t.readyQueuePriority << "\n";
            }
            for (const auto &s : snap.semaphores)
            {
                out << "semaphore id=" << s.id << " count=" << s.count << " max=" << s.maxCount << " waiters=" << s.waiters
                    << " lastSignalCycle=" << s.lastSignalCycle
                    << " lastSignalVblank=" << s.lastSignalVblank
                    << " lastSignaler=" << s.lastSignalerThreadId
                    << " signalCount=" << s.signalCount << "\n";
            }
            out << "sema_signal_ring count=" << snap.semaSignalRing.size() << "\n";
            for (const auto &ev : snap.semaSignalRing)
            {
                out << "  signal vblank=" << ev.vblank << " eeCycle=" << ev.eeCycle
                    << " signaler=" << ev.threadId << " sema=" << ev.semaId << "\n";
            }
            for (const auto &f : snap.eventFlags)
            {
                out << "eventflag id=" << f.id << " bits=0x" << std::hex << f.bits << " init=0x" << f.initBits
                    << " attr=0x" << f.attr << std::dec << " waiters=" << f.waiters << "\n";
            }
        }
        {
            const GSRegisters &gsRegs = m_memory.gs();
            std::ofstream out(dir / "gs_registers.txt");
            out << std::hex;
            out << "pmode=0x" << gsRegs.pmode << "\nsmode1=0x" << gsRegs.smode1 << "\nsmode2=0x" << gsRegs.smode2 << "\nsrfsh=0x" << gsRegs.srfsh << "\n";
            out << "synch1=0x" << gsRegs.synch1 << "\nsynch2=0x" << gsRegs.synch2 << "\nsyncv=0x" << gsRegs.syncv << "\n";
            out << "dispfb1=0x" << gsRegs.dispfb1 << "\ndisplay1=0x" << gsRegs.display1 << "\ndispfb2=0x" << gsRegs.dispfb2 << "\ndisplay2=0x" << gsRegs.display2 << "\n";
            out << "extbuf=0x" << gsRegs.extbuf << "\nextdata=0x" << gsRegs.extdata << "\nextwrite=0x" << gsRegs.extwrite << "\nbgcolor=0x" << gsRegs.bgcolor << "\n";
            out << "csr=0x" << gsRegs.csr.load() << "\nvsync_tick=0x" << gsRegs.vsyncTick.load() << "\nimr=0x" << gsRegs.imr << "\nbusdir=0x" << gsRegs.busdir << "\nsiglblid=0x" << gsRegs.siglblid << "\n";
        }
        RUNTIME_LOG("[r013:dump-phase] rdram_begin\n");
        std::cout.flush();
        {
            uint8_t *const rdram = m_memory.getRDRAM();
            if (rdram)
            {
                std::ofstream out(dir / "rdram.bin", std::ios::binary);
                out.write(reinterpret_cast<const char *>(rdram), static_cast<std::streamsize>(PS2_RAM_SIZE));
            }
        }
        RUNTIME_LOG("[r013:dump-phase] rdram_done\n");
        std::cout.flush();
        {
            std::ofstream out(dir / "gp_watch.txt");
            uint8_t *const rdram = m_memory.getRDRAM();
            if (!rdram)
            {
                out << "rdram null\n";
            }
            else
            {
                auto u32At = [rdram](uint32_t a) -> uint32_t
                {
                    if (a + 3u >= PS2_RAM_SIZE) return 0u;
                    return static_cast<uint32_t>(rdram[a]) | (static_cast<uint32_t>(rdram[a + 1u]) << 8u)
                         | (static_cast<uint32_t>(rdram[a + 2u]) << 16u) | (static_cast<uint32_t>(rdram[a + 3u]) << 24u);
                };
                out << std::hex;
                out << "allocator 3088d0=0x" << u32At(0x3088D0u) << " 3088d4=0x" << u32At(0x3088D4u)
                    << " 3088d8=0x" << u32At(0x3088D8u) << " 3088dc=0x" << u32At(0x3088DCu) << "\n";
                out << "free_list 3088e8=0x" << u32At(0x3088E8u) << " 3088ec=0x" << u32At(0x3088ECu) << " 3088f0=0x" << u32At(0x3088F0u) << "\n";
                out << "used_list 3088f4=0x" << u32At(0x3088F4u) << " 3088f8=0x" << u32At(0x3088F8u) << " 3088fc=0x" << u32At(0x3088FCu) << "\n";
                out << "record_pool 2fc4c0=0x" << u32At(0x2FC4C0u) << " 2fc4c4=0x" << u32At(0x2FC4C4u) << " 2fc4bc=0x" << u32At(0x2FC4BCu) << "\n";
                out << "sbrk_cursor 2c4b0c=0x" << u32At(0x2C4B0Cu) << "\n";
                const uint32_t dlTop = u32At(0x2C81E0u);
                out << "dlmalloc 2c7ed8=0x" << u32At(0x2C7ED8u) << " top=0x" << dlTop << " top_size=0x" << (dlTop + 4u + 3u < PS2_RAM_SIZE ? (u32At(dlTop + 4u) & ~3u) : 0u) << "\n";
                out << "request gp788C(scene_init)=0x" << u32At(dbgGp - 0x788Cu) << " gp7888(status)=0x" << u32At(dbgGp - 0x7888u)
                    << " gp78A0(timer16)=0x" << u32At(dbgGp - 0x78A0u) << " gp78A4(mode)=0x" << u32At(dbgGp - 0x78A4u)
                    << " gp-7BB0(record_slot)=0x" << u32At(dbgGp - 0x7BB0u) << "\n";
                out << "cb_vars 35d704=0x" << u32At(0x35D704u)
                    << " gp-7DA0(signal_sema)=0x" << u32At(dbgGp - 0x7DA0u)
                    << " gp-7D94(pump_sema)=0x" << u32At(dbgGp - 0x7D94u)
                    << " gp-7D98(pump_thread)=0x" << u32At(dbgGp - 0x7D98u)
                    << " gp-7AA8(flag)=0x" << u32At(dbgGp - 0x7AA8u)
                    << " gp-78D4(produce)=0x" << u32At(dbgGp - 0x78D4u)
                    << " gp-78D8(consume)=0x" << u32At(dbgGp - 0x78D8u)
                    << " gp-78E0(index_a)=0x" << u32At(dbgGp - 0x78E0u)
                    << " gp-78EC(index_b)=0x" << u32At(dbgGp - 0x78ECu) << "\n";
                out << "disp 39249c=0x" << u32At(0x39249Cu) << " req_ptr 398e70=0x" << u32At(0x398E70u)
                    << " 398e74=0x" << u32At(0x398E74u) << " 398e78=0x" << u32At(0x398E78u) << "\n";
                // Diag (b) 2026-12-08: dump the request slot each runtime-side request
                // pointer references (r087: req_ptr 398e78=0x2f9950, but the slot contents
                // were never captured inline, so the pending request type stayed unknown).
                for (const uint32_t ptrVar : {0x398E70u, 0x398E74u, 0x398E78u})
                {
                    const uint32_t target = u32At(ptrVar);
                    out << "req_slot ptr_var=0x" << ptrVar << " target=0x" << target;
                    if (target == 0u || target + 0x40u >= PS2_RAM_SIZE)
                    {
                        out << " (no slot)\n";
                        continue;
                    }
                    out << "\n";
                    for (uint32_t off = 0u; off < 0x40u; off += 0x10u)
                    {
                        out << "  slot+0x" << off << ":";
                        for (uint32_t w = 0u; w < 4u; ++w)
                        {
                            out << " 0x" << u32At(target + off + w * 4u);
                        }
                        out << "\n";
                    }
                }
            }
        }
        RUNTIME_LOG("[r013:dump-phase] iop_begin\n");
        std::cout.flush();
        {
            if (m_iopSubsystem)
            {
                const auto ds = m_iopSubsystem->debugSnapshot();
                std::ofstream out(dir / "iop_state.txt");
                out << "emulator_cycles=" << ds.emulatorCycles << " emulator_instructions=" << ds.emulatorInstructions
                    << " loaded_modules=" << ds.emulatorLoadedModules << " iop_threads=" << ds.emulatorThreads
                    << " rpc_servers=" << ds.emulatorRpcServers << "\n";
                for (const auto &svc : ds.services)
                {
                    out << "service " << svc.name << " active=" << (svc.active ? 1 : 0) << " sids=";
                    for (const auto sid : svc.sids) out << sid << ",";
                    out << "\n";
                    for (const auto &metric : svc.metrics) out << "  metric " << metric.name << "=" << metric.value << "\n";
                }
                for (const auto &diagLine : ds.diagnostics) out << "diag " << diagLine << "\n";
                static uint8_t r013IopChunk[0x10000];
                std::ofstream bin(dir / "iop_ram.bin", std::ios::binary);
                bool lastOk = true;
                uint32_t gapStart = 0;
                for (uint32_t base = 0; base < 0x00200000u; base += 0x10000u)
                {
                    const bool ok = m_iopSubsystem->readMemory(base, r013IopChunk, sizeof(r013IopChunk));
                    if (!ok) std::memset(r013IopChunk, 0, sizeof(r013IopChunk));
                    bin.write(reinterpret_cast<const char *>(r013IopChunk), static_cast<std::streamsize>(sizeof(r013IopChunk)));
                    if (ok != lastOk)
                    {
                        if (lastOk) out << "iop_ram_readable_end=0x" << std::hex << base << "\n";
                        else { out << "iop_ram_gap_start=0x" << std::hex << base << "\n"; gapStart = base; }
                        lastOk = ok;
                    }
                }
                out << "iop_ram_readable_end=0x" << std::hex << 0x00200000u << std::dec << "\n";
                (void)gapStart;
            }
        }
        RUNTIME_LOG("[r013:dump-phase] iop_done\n");
        std::cout.flush();
        {
            std::ofstream out(dir / "tick_ring.txt");
            for (const auto &rec : r013Ring)
            {
                out << "loop=" << rec.loopTick << " vblank=" << rec.vblank << " pc=0x" << std::hex << rec.pc
                    << " ra=0x" << rec.ra << " sp=0x" << rec.sp << " gp=0x" << rec.gp << std::dec
                    << " dma=" << rec.dma << " gif=" << rec.gif << " gsw=" << rec.gsw << " vif=" << rec.vif
                    << " threads=" << rec.threads << " running=" << rec.runningThread
                    << " executing=" << (rec.executing ? 1 : 0) << " livePc=0x" << std::hex << rec.livePc
                    << " gameCpuMs=" << rec.gameCpuMs << std::dec << "\n";
            }
        }
        // Hardening (2026-12-08): frame capture runs here (last, before frame.png export) so
        // a hung live GS read cannot prevent the state/dump files written above.
        captureR013DumpFrame(dir);
        {
            std::ofstream metaAppend(dir / "meta.txt", std::ios::app);
            metaAppend << "post_capture frame=" << (s_r013HasFrame ? 1 : 0)
                       << " frame_size=" << s_r013LastFrameW << "x" << s_r013LastFrameH
                       << " frame_source=" << r013FrameSource
                       << (r013SnapshotAttempted ? (r013SnapshotOk ? " snapshot_ok=1" : " snapshot_ok=0") : "")
                       << "\n";
        }
        RUNTIME_LOG("[r013:dump-phase] snapshot_begin adapter=" << pcsx2gs::active() << " hasFrame=" << s_r013HasFrame << "\n");
        std::cout.flush();
        {
            if (s_r013HasFrame && !s_r013LastFrame.empty())
            {
                Image img = {};
                img.data = s_r013LastFrame.data();
                img.width = static_cast<int>(s_r013LastFrameW);
                img.height = static_cast<int>(s_r013LastFrameH);
                img.mipmaps = 1;
                img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
                const std::string pngPath = (dir / "frame.png").string();
                ExportImage(img, pngPath.c_str());
            }
            else if (!r013SnapshotAttempted && pcsx2gs::active())
            {
                const std::string pngPath = (dir / "frame.png").string();
                const int snapshotResult = pcsx2gs::snapshot(pngPath);
                RUNTIME_LOG("[r013:pcsx2-snapshot] ok=" << snapshotResult << " path=" << pngPath << "\n");
                std::cout.flush();
            }
        }
        RUNTIME_LOG("[r013:dump-phase] snapshot_done\n");
        std::cout.flush();
        RUNTIME_LOG("[r013:capture] reason=" << reason << " vblank=" << vblank << " elapsed_s=" << elapsed << " dir=" << r013DumpDir << "\n");
        std::cout.flush();
        RUNTIME_LOG("[r013:dump-return] reason=" << reason << " vblank=" << vblank << "\n");
        std::cout.flush();
        requestStop();
    };

    while (!isStopRequested() && !gameThreadFinished.load(std::memory_order_acquire))
    {
        ++r013LoopTick;
        r013Heartbeat.fetch_add(1u, std::memory_order_relaxed);
        const bool r013PadVblankSource = (r013StallDump || r013FastForwardQuiet);
        const uint64_t curVblank = (r013PadVblankSource && m_eeScheduler) ? m_eeScheduler->currentVSyncTick() : 0ull;
        if (r013PadVblankSource)
        {
            // Feed pad/scenario vblank every monitor iteration. At the %sampleTicks
            // cadence the deterministic scheduler (~74 Hz monitor) updated
            // m_currentVblank in ~74-vblank jumps, skipping the 75-vblank scenario
            // windows entirely (item1_det_diag: pad reads present, zero scenario
            // change lines). Every-iteration feeding keeps window checks fine-grained.
            m_padBackend.setCurrentVblank(curVblank);
        }
        if (r013PadVblankSource && (r013LoopTick % r013SampleTicks) == 0)
        {
            if (r013AutoOpEnabled)
            {
                uint8_t *const autoOpRdram = m_memory.getRDRAM();
                if (autoOpRdram == nullptr)
                {
                    if (!autoOpNoRdramLogged)
                    {
                        autoOpNoRdramLogged = true;
                        RUNTIME_LOG("[auto-op] status=no-rdram vblank=" << curVblank << "\n");
                    }
                }
                else
                {
                    // Scene enum quad (design v1 section 2.1): four stride-0x10
                    // bytes at 0x30bfc1 must agree for the detection to be
                    // trusted; a mismatch means "untrusted" (no state change,
                    // no new action). rdram offset == guest address (RAM base 0).
                    const uint8_t autoOpE0 = autoOpRdram[kAutoOpEnumAddr];
                    const uint8_t autoOpE1 = autoOpRdram[kAutoOpEnumAddr + kAutoOpEnumStride];
                    const uint8_t autoOpE2 = autoOpRdram[kAutoOpEnumAddr + 2u * kAutoOpEnumStride];
                    const uint8_t autoOpE3 = autoOpRdram[kAutoOpEnumAddr + 3u * kAutoOpEnumStride];
                    const bool autoOpTrusted = (autoOpE0 == autoOpE1) && (autoOpE1 == autoOpE2) && (autoOpE2 == autoOpE3);
                    const uint8_t autoOpPrevEnum = autoOpLastEnum;
                    const uint8_t autoOpEnum = autoOpTrusted ? autoOpE0 : 0xFFu;
                    bool autoOpLogEvent = false;
                    bool autoOpReverse = false;
                    const char *autoOpAction = "none";

                    if (!autoOpTrusted)
                    {
                        // Entries disagree (likely a scene-transition point):
                        // keep the current phase. A pressing phase keeps its
                        // cycling mask below so a transient mismatch cannot
                        // stall the charselect -> battle transition.
                        autoOpLogEvent = true;
                        autoOpAction = "untrusted";
                    }
                    else if (autoOpEnum != autoOpPrevEnum)
                    {
                        autoOpLogEvent = true;
                        autoOpReverse = (autoOpPrevEnum != 0xFFu) && (autoOpEnum < autoOpPrevEnum);
                        if (autoOpReverse)
                        {
                            // Unexpected reverse transition: no input, observe only.
                            autoOpAction = "reverse-no-input";
                            autoOpPhase = 0;
                            autoOpLastEnum = autoOpEnum;
                        }
                        else if (autoOpEnum == kAutoOpSceneCharSelect)
                        {
                            autoOpAction = "start-press";
                            autoOpPhase = 1;
                            autoOpPressStartVblank = curVblank;
                            autoOpLastEnum = autoOpEnum;
                        }
                        else if (autoOpEnum == kAutoOpSceneBattle)
                        {
                            autoOpAction = "observe-battle";
                            autoOpPhase = 2;
                            autoOpLastEnum = autoOpEnum;
                        }
                        else if (autoOpEnum == kAutoOpSceneAttract)
                        {
                            autoOpAction = "observe-idle";
                            autoOpPhase = 0;
                            autoOpLastEnum = autoOpEnum;
                        }
                        else
                        {
                            // Trusted but unmapped enum value: no action, keep
                            // the current phase (and mask) unchanged.
                            autoOpAction = "unknown-enum";
                        }
                    }

                    // Mask emission for the current phase: the pressing phase
                    // cycles START (hold 75, period 300) anchored at the vblank
                    // where charselect was first trusted; any other phase emits
                    // nothing (inactive) so the scenario/HID path stays in charge.
                    uint16_t autoOpMask = kAutoOpMaskReleased;
                    bool autoOpActive = false;
                    if (autoOpPhase == 1)
                    {
                        const uint64_t autoOpCycle = (curVblank - autoOpPressStartVblank) % kAutoOpPressIntervalVblank;
                        autoOpMask = (autoOpCycle < kAutoOpPressDurationVblank) ? kAutoOpMaskStartPressed : kAutoOpMaskReleased;
                        autoOpActive = true;
                    }
                    m_padBackend.setAutoOpMask(autoOpMask, autoOpActive);

                    if (autoOpLogEvent && autoOpLogCount < kAutoOpLogMax)
                    {
                        ++autoOpLogCount;
                        RUNTIME_LOG("[auto-op] status=sample vblank=" << curVblank
                                                     << " enum=" << (autoOpTrusted ? static_cast<int>(autoOpEnum) : -1)
                                                     << " prev_enum=" << (autoOpPrevEnum == 0xFFu ? -1 : static_cast<int>(autoOpPrevEnum))
                                                     << " entries=" << static_cast<unsigned>(autoOpE0) << ","
                                                     << static_cast<unsigned>(autoOpE1) << ","
                                                     << static_cast<unsigned>(autoOpE2) << ","
                                                     << static_cast<unsigned>(autoOpE3)
                                                     << " trusted=" << (autoOpTrusted ? 1 : 0)
                                                     << " reverse=" << (autoOpReverse ? 1 : 0)
                                                     << " action=" << autoOpAction
                                                     << " phase=" << autoOpPhase
                                                     << " active=" << (autoOpActive ? 1 : 0)
                                                     << " mask=0x" << std::hex << static_cast<unsigned>(autoOpMask) << std::dec
                                                     << "\n");
                    }
                }
            }
            const uint64_t curDma = m_memory.dmaStartCount();
            const uint64_t curGif = m_memory.gifCopyCount();
            const uint64_t curGs = m_memory.gsWriteCount();
            const uint64_t curVif = m_memory.vifWriteCount();
            const auto ringSnap = m_eeScheduler ? m_eeScheduler->snapshot() : EeKernelSnapshot{};
            const bool r013Executing = m_eeScheduler ? m_eeScheduler->isExecutingGuest() : false;
            const R5900Context *r013LiveCtx = m_eeScheduler ? m_eeScheduler->currentContext() : nullptr;
            const uint32_t r013LivePc = r013LiveCtx ? r013LiveCtx->pc : 0u;
            const uint64_t r013GameCpuMs = ps2StallDiag::threadCpuMs(r013GameThreadHandle);
            if (r013Ring.size() >= r013Ring.capacity())
            {
                r013Ring.erase(r013Ring.begin());
            }
            r013Ring.push_back(R013TickRecord{
                r013LoopTick, curVblank,
                m_debugPc.load(std::memory_order_relaxed), m_debugRa.load(std::memory_order_relaxed),
                m_debugSp.load(std::memory_order_relaxed), m_debugGp.load(std::memory_order_relaxed),
                curDma, curGif, curGs, curVif, static_cast<uint32_t>(ringSnap.threads.size()),
                ringSnap.runningThreadId, r013Executing, r013LivePc, r013GameCpuMs});
            if (curVblank == 0ull)
            {
                r013VblankFrozenSamples = 0u;
                r013PrevVblank = 0ull;
            }
            else if (curVblank != r013PrevVblank)
            {
                r013VblankFrozenSamples = 0u;
                r013PrevVblank = curVblank;
            }
            else
            {
                ++r013VblankFrozenSamples;
            }
            if (r013StallDump && !r013Dumped)
            {
                const bool progressed = (curDma != r013PrevDma) || (curGif != r013PrevGif) || (curGs != r013PrevGs) || (curVif != r013PrevVif);
                r013PrevDma = curDma;
                r013PrevGif = curGif;
                r013PrevGs = curGs;
                r013PrevVif = curVif;
                if (!progressed)
                {
                    if (++r013NoProgressSamples >= r013StallSamples)
                    {
                        r013DumpState("stall");
                    }
                }
                else
                {
                    r013NoProgressSamples = 0;
                }
                if (r013VblankFrozenSamples >= r013StallSamples * 3u)
                {
                    r013DumpState("vblank-stall");
                }
            }
            if (r013TargetVblank > 0ull && curVblank >= r013TargetVblank)
            {
                r013DumpState("target-vblank");
            }
        }
        PS2_IF_AGRESSIVE_LOGS({
            tick++;
            if ((tick % 120) == 0 && !r013FastForwardQuiet)
            {
                uint64_t curDma = m_memory.dmaStartCount();
                uint64_t curGif = m_memory.gifCopyCount();
                uint64_t curGs = m_memory.gsWriteCount();
                uint64_t curVif = m_memory.vifWriteCount();
                const GSRegisters &gs = m_memory.gs();
                const uint32_t dbgPc = m_debugPc.load(std::memory_order_relaxed);
                const uint32_t dbgRa = m_debugRa.load(std::memory_order_relaxed);
                const uint32_t dbgSp = m_debugSp.load(std::memory_order_relaxed);
                const uint32_t dbgGp = m_debugGp.load(std::memory_order_relaxed);
                const auto eeSnapshot = m_eeScheduler->snapshot();

                RUNTIME_LOG("[run:tick] tick=" << tick
                                               << " pc=0x" << std::hex << dbgPc
                                               << " ra=0x" << dbgRa
                                               << " sp=0x" << dbgSp
                                               << " gp=0x" << dbgGp
                                               << " dispfb1=0x" << gs.dispfb1
                                               << " display1=0x" << gs.display1
                                               << std::dec
                                               << " activeThreads=" << eeSnapshot.threads.size()
                                               << " dma=" << curDma
                                               << " gif=" << curGif
                                               << " gsw=" << curGs
                                                << " vif=" << curVif
                                                << std::endl);

                if (ps2_log::callback_stack_diag_enabled() && (dbgPc == 0x2a46b0u || dbgPc == 0x145550u || dbgPc == 0x144f50u || dbgPc == 0x1451b0u || dbgPc == 0x2a4670u || dbgPc == 0x29fe20u || dbgPc == 0x29fea0u || dbgPc == 0x2a45f0u || dbgPc == 0x283950u || dbgPc == 0x143c60u || dbgPc == 0x143a00u || dbgPc == 0x2835f0u || dbgPc == 0x15db30u || dbgPc == 0x286420u || dbgPc == 0x2862a0u || dbgPc == 0x287010u || dbgPc == 0x286a90u || dbgPc == 0x29a5b0u || dbgPc == 0x286d00u || dbgPc == 0x288f00u || dbgPc == 0x1443b0u || dbgPc == 0x1435c0u || dbgPc == 0x1434d0u || dbgPc == 0x1433e0u || dbgPc == 0x23cbb0u || dbgPc == 0x247330u || dbgPc == 0x24f830u || dbgPc == 0x23a2d0u || dbgPc == 0x23a150u)) {
                    static uint32_t r004DispatchTickReports = 0u;
                    if (r004DispatchTickReports < 64u) {
                        ++r004DispatchTickReports;
                        uint8_t *const rdram = m_memory.getRDRAM();
                        uint32_t gpObj = 0u;
                        uint32_t obj = 0u;
                        uint32_t plus8 = 0u;
                        uint32_t plusC = 0u;
                        uint32_t plus14 = 0u;
                        const uint32_t gpVar = dbgGp - 0x7A78u;
                        if (rdram && gpVar <= PS2_RAM_SIZE - 4u) {
                            std::memcpy(&gpObj, rdram + gpVar, sizeof(gpObj));
                            obj = gpObj + 0x10u;
                            if (obj <= PS2_RAM_SIZE - 0x18u) {
                                std::memcpy(&plus8, rdram + obj + 0x08u, sizeof(plus8));
                                std::memcpy(&plusC, rdram + obj + 0x0Cu, sizeof(plusC));
                                std::memcpy(&plus14, rdram + obj + 0x14u, sizeof(plus14));
                            }
                        }
                        RUNTIME_LOG("[r004:dispatch-tick] tick=" << tick
                                                                 << " gpObj=0x" << std::hex << gpObj
                                                                 << " obj=0x" << obj
                                                                 << " +8=0x" << plus8
                                                                 << " +C=0x" << plusC
                                                                 << " +14=0x" << plus14
                                                                 << std::dec << std::endl);
                    }
                }

                if (ps2_log::callback_stack_diag_enabled() && (dbgPc == 0x2a4670u || dbgPc == 0x29a5b0u || dbgPc == 0x1443b0u || dbgPc == 0x288f00u || dbgPc == 0x1435c0u || dbgPc == 0x1434d0u || dbgPc == 0x1433e0u || dbgPc == 0x23cbb0u || dbgPc == 0x247330u || dbgPc == 0x24f830u || dbgPc == 0x23a2d0u || dbgPc == 0x23a150u)) {
                    static uint32_t r004RequestStateReports = 0u;
                    if (r004RequestStateReports < 32u) {
                        ++r004RequestStateReports;
                        uint8_t *const reqRdram = m_memory.getRDRAM();
                        uint32_t gpSceneInit = 0u;
                        uint32_t gpRequestStatus = 0u;
                        uint32_t gpRequestTimer = 0u;
                        uint32_t gpRequestMode = 0u;
                        uint32_t dispState = 0u;
                        uint32_t reqPtrLo = 0u;
                        uint32_t reqPtrHi = 0u;
                        uint32_t reqFlags = 0u;
                        if (reqRdram && dbgGp >= 0x78A4u) {
                            const uint32_t sceneInitAddr = dbgGp - 0x788Cu;
                            const uint32_t requestStatusAddr = dbgGp - 0x7888u;
                            const uint32_t requestTimerAddr = dbgGp - 0x78A0u;
                            const uint32_t requestModeAddr = dbgGp - 0x78A4u;
                            if (sceneInitAddr <= PS2_RAM_SIZE - 1u) {
                                gpSceneInit = reqRdram[sceneInitAddr];
                            }
                            if (requestStatusAddr <= PS2_RAM_SIZE - 1u) {
                                gpRequestStatus = reqRdram[requestStatusAddr];
                            }
                            if (requestTimerAddr <= PS2_RAM_SIZE - 2u) {
                                gpRequestTimer = static_cast<uint16_t>(reqRdram[requestTimerAddr] | (reqRdram[requestTimerAddr + 1u] << 8u));
                            }
                            if (requestModeAddr <= PS2_RAM_SIZE - 1u) {
                                gpRequestMode = reqRdram[requestModeAddr];
                            }
                        }
                        if (reqRdram && 0x39249Cu <= PS2_RAM_SIZE - 4u) {
                            std::memcpy(&dispState, reqRdram + 0x39249Cu, sizeof(dispState));
                        }
                        if (reqRdram && 0x398E70u <= PS2_RAM_SIZE - 12u) {
                            std::memcpy(&reqPtrLo, reqRdram + 0x398E70u, sizeof(reqPtrLo));
                            std::memcpy(&reqPtrHi, reqRdram + 0x398E74u, sizeof(reqPtrHi));
                            std::memcpy(&reqFlags, reqRdram + 0x398E78u, sizeof(reqFlags));
                        }
                        RUNTIME_LOG("[r004:request-state] tick=" << tick
                                                                << " pc=0x" << std::hex << dbgPc
                                                                << " gp788C=0x" << gpSceneInit
                                                                << " gp7888=0x" << gpRequestStatus
                                                                << " gp78A0=0x" << gpRequestTimer
                                                                << " gp78A4=0x" << gpRequestMode
                                                                << " 39249c=0x" << dispState
                                                                << " 398E70=0x" << reqPtrLo
                                                                << " 398E74=0x" << reqPtrHi
                                                                << " 398E78=0x" << reqFlags
                                                                << std::dec << std::endl);
                    }
                }

            }
        });
        uint32_t presentWidth = FB_WIDTH;
        uint32_t presentHeight = DEFAULT_DISPLAY_HEIGHT;
        const bool pcsx2gsActive = pcsx2gs::active();
        if (!pcsx2gsActive)
            UploadFrame(frameTex, this, presentWidth, presentHeight);

        if (isStopRequested())
        {
            RUNTIME_LOG("[run:loop-stop-before-draw]\n");
            std::cout.flush();
        }
        BeginDrawing();
        // Always clear the host to black: with the pcsx2gs child window this paints the
        // letterbox/pillarbox bars around the AR-fit game rect; the child covers its own area.
        ClearBackground(BLACK);
        if (!pcsx2gsActive)
        {
            const float srcWidth = static_cast<float>(std::max<uint32_t>(1u, presentWidth));
            const float srcHeight = static_cast<float>(std::max<uint32_t>(1u, presentHeight));
            const float screenWidth = static_cast<float>(GetScreenWidth());
            const float screenHeight = static_cast<float>(GetScreenHeight());
            const float scale = std::min(screenWidth / srcWidth, screenHeight / srcHeight);
            const float dstWidth = srcWidth * scale;
            const float dstHeight = srcHeight * scale;
            const Rectangle srcRect{0.0f, 0.0f, srcWidth, srcHeight};
            const Rectangle dstRect{
                (screenWidth - dstWidth) * 0.5f,
                (screenHeight - dstHeight) * 0.5f,
                dstWidth,
                dstHeight};
            DrawTexturePro(frameTex, srcRect, dstRect, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
            if (m_debugUiInitialized && m_debugUiDrawCallback)
            {
                m_debugUiDrawCallback(*this, m_debugUiUserData);
            }
        }
        EndDrawing();
        if (isStopRequested())
        {
            RUNTIME_LOG("[run:loop-stop-after-draw]\n");
            std::cout.flush();
        }

        if (WindowShouldClose())
        {
            RUNTIME_LOG("[run] window close requested, breaking out of loop");
            requestStop();
            break;
        }
    }

    RUNTIME_LOG("[run:main-loop-exit]\n");
    std::cout.flush();
    requestStop();
    navDriverStop.store(true, std::memory_order_relaxed);
    if (navDriverThread.joinable())
    {
        navDriverThread.join();
    }
    padBackend().setInjectedMask(0xFFFFu, false);
    if (frameTimingThread.joinable())
    {
        frameTimingThread.join();
    }
    if (r013Watchdog.joinable())
    {
        r013Watchdog.join();
    }
    RUNTIME_LOG("[run:game-join-start]\n");
    std::cout.flush();
    if (gameThread.joinable())
    {
        gameThread.join();
    }
    RUNTIME_LOG("[run:game-join-done]\n");
    std::cout.flush();

    if (m_debugUiInitialized && m_debugUiShutdownCallback)
    {
        RUNTIME_LOG("[run:debug-shutdown-start]\n");
        std::cout.flush();
        m_debugUiShutdownCallback(*this, m_debugUiUserData);
        m_debugUiInitialized = false;
        RUNTIME_LOG("[run:debug-shutdown-done]\n");
        std::cout.flush();
    }
    RUNTIME_LOG("[run:pcsx2-shutdown-start]\n");
    std::cout.flush();
    pcsx2gs::shutdown();
    RUNTIME_LOG("[run:pcsx2-shutdown-done]\n");
    std::cout.flush();
    RUNTIME_LOG("[run:unload-texture-start]\n");
    std::cout.flush();
    UnloadTexture(frameTex);
    RUNTIME_LOG("[run:unload-texture-done]\n");
    std::cout.flush();
    RUNTIME_LOG("[run:close-window-start]\n");
    std::cout.flush();
    CloseWindow();

    RUNTIME_LOG("[run] exiting loop");
}

// ---------------------------------------------------------------------------
// P2-a determinism save/restore (ggpo-rollback-design §5 / §12.1, §12.3).
// ---------------------------------------------------------------------------

namespace
{
    // GSRegisters contains std::atomic<uint64_t> members (csr, vsyncTick), so it is
    // not copy-assignable. Copy field-by-field; atomics go through load/store.
    void copyGsRegisters(GSRegisters &dst, const GSRegisters &src)
    {
        dst.pmode = src.pmode;
        dst.smode1 = src.smode1;
        dst.smode2 = src.smode2;
        dst.srfsh = src.srfsh;
        dst.synch1 = src.synch1;
        dst.synch2 = src.synch2;
        dst.syncv = src.syncv;
        dst.dispfb1 = src.dispfb1;
        dst.display1 = src.display1;
        dst.dispfb2 = src.dispfb2;
        dst.extbuf = src.extbuf;
        dst.extdata = src.extdata;
        dst.extwrite = src.extwrite;
        dst.bgcolor = src.bgcolor;
        dst.csr.store(src.csr.load(std::memory_order_relaxed), std::memory_order_relaxed);
        dst.vsyncTick.store(src.vsyncTick.load(std::memory_order_relaxed), std::memory_order_relaxed);
        dst.imr = src.imr;
        dst.busdir = src.busdir;
        dst.siglblid = src.siglblid;
    }

    constexpr size_t kIopRamSize = 2u * 1024u * 1024u;
}

namespace
{
    // §14.2 transient snapshot conversions (GameState POD copies <-> PS2Memory
    // live state). GifArbiter's m_processFn stays out of snapshots (callback
    // invariant: stateless [this] bindings or guest addresses, §14.2).
    PS2Memory::PendingTransfer toPendingTransfer(const PendingTransferSnapshot &s)
    {
        PS2Memory::PendingTransfer t;
        t.fromScratchpad = s.fromScratchpad;
        t.srcAddr = s.srcAddr;
        t.qwc = s.qwc;
        t.chainData = s.chainData;
        return t;
    }

    PendingTransferSnapshot fromPendingTransfer(const PS2Memory::PendingTransfer &t)
    {
        PendingTransferSnapshot s;
        s.fromScratchpad = t.fromScratchpad;
        s.srcAddr = t.srcAddr;
        s.qwc = t.qwc;
        s.chainData = t.chainData;
        return s;
    }

    GifArbiterPacket toGifArbiterPacket(const GifArbiterPacketSnapshot &s)
    {
        GifArbiterPacket p;
        p.pathId = static_cast<GifPathId>(s.pathId);
        p.path2DirectHl = s.path2DirectHl;
        p.path3Image = s.path3Image;
        p.data = s.data;
        return p;
    }

    GifArbiterPacketSnapshot fromGifArbiterPacket(const GifArbiterPacket &p)
    {
        GifArbiterPacketSnapshot s;
        s.pathId = static_cast<uint8_t>(p.pathId);
        s.path2DirectHl = p.path2DirectHl;
        s.path3Image = p.path3Image;
        s.data = p.data;
        return s;
    }

    // FNV-1a (offset basis 0xcbf29ce484222325, matching the r011Hash* family).
    uint64_t ps2Fnv1aBytes(const void *data, size_t bytes, uint64_t hash)
    {
        const uint8_t *p = static_cast<const uint8_t *>(data);
        for (size_t i = 0; i < bytes; ++i)
        {
            hash ^= p[i];
            hash *= 0x100000001b3ull;
        }
        return hash;
    }

    uint64_t ps2Fnv1aChunked(const uint8_t *base, size_t total, uint64_t hash)
    {
        constexpr size_t kChunk = 0x10000u;
        for (size_t off = 0; off < total; off += kChunk)
        {
            hash = ps2Fnv1aBytes(base + off, (std::min)(kChunk, total - off), hash);
        }
        return hash;
    }
}

// ---- remainder breakdown probe (user decision 2026-12-16 21:10, item 1) ----
// PS2X_REMAINDER_PROF=<N> probes the first N saveStateRemainder calls and logs
// per-section byte footprint + per-save changed bytes vs the previous save's
// shadow copy (contiguous blocks: exact chunked memcmp; structured sections:
// size estimate + coarse signature hash / counts). Measurement basis for the
// remainder-delta prototype (item 2): which subsystems occupy how many MB and
// how much actually changes frame-to-frame. Probe-only hygiene (same as the
// save-prof probe): env unset/0 => no allocation, no comparison, default
// behavior bit-identical; remove before judgment builds. Kill-safe valve every
// 256 probed saves; final dump via PS2Runtime::dumpRemainderProfile().
namespace
{
    using RemProfMdElem = std::pair<uint32_t, std::array<uint8_t, 2048>>;

    constexpr uint32_t kRemProfContigCount = 16;
    constexpr uint32_t kRemProfSectCount = 15;

    struct RemProfAcc
    {
        uint64_t saves = 0;
        uint64_t bytesTotal = 0;
        uint64_t bytesMax = 0;
        uint64_t changedTotal = 0;
        uint64_t changedMax = 0;
        uint64_t changedFrames = 0;
    };

    struct RemProfState
    {
        bool parsed = false;
        uint64_t window = 0;
        uint64_t remaining = 0;
        uint64_t probedSaves = 0;
        uint64_t valveCounter = 0;
        std::vector<uint8_t> shadows[kRemProfContigCount];
        bool shadowValid[kRemProfContigCount] = {};
        RemProfAcc contig[kRemProfContigCount];
        RemProfAcc sect[kRemProfSectCount];
        uint64_t prevSigs[kRemProfSectCount] = {};
        bool sigValid[kRemProfSectCount] = {};
    };

    RemProfState gRemProf;

    const char *const kRemProfContigNames[kRemProfContigCount] = {
        "scratchpad", "vu0Code", "vu0Data", "vu1Code", "vu1Data", "iop.ram",
        "iop.owned", "iop.scratch", "iop.spu2.ram", "iop.sio2.fifoIn",
        "iop.sio2.fifoOut", "iop.sio2.card0.image", "iop.sio2.card1.image",
        "iop.cdvd.metadataSectors", "gsVram", "iopRam"};

    const char *const kRemProfSectNames[kRemProfSectCount] = {
        "gsRegs", "eeTimers", "tlb", "ioRegisters", "codeRegions", "rngCpuHeap",
        "transient", "rpcSifAudio", "vuInterpreter", "scheduler", "iop.kernel",
        "iop.cdvdNodes", "iop.modules", "iop.importsIoman", "iop.rpcIntrMisc"};

    bool remProfEnabled()
    {
        if (!gRemProf.parsed)
        {
            gRemProf.parsed = true;
            const char *e = std::getenv("PS2X_REMAINDER_PROF");
            if (e != nullptr && e[0] != '\0' && e[0] != '0')
            {
                gRemProf.window = std::strtoul(e, nullptr, 10);
                gRemProf.remaining = gRemProf.window;
            }
        }
        return gRemProf.window != 0u;
    }

    // Contiguous byte blocks (exact changed-byte measurement).
    void remProfContigBytes(const GameState &s, uint32_t idx, const uint8_t *&ptr, size_t &n)
    {
        ptr = nullptr;
        n = 0;
        switch (idx)
        {
        case 0: ptr = s.scratchpad.data(); n = s.scratchpad.size(); break;
        case 1: ptr = s.vu0Code.data(); n = s.vu0Code.size(); break;
        case 2: ptr = s.vu0Data.data(); n = s.vu0Data.size(); break;
        case 3: ptr = s.vu1Code.data(); n = s.vu1Code.size(); break;
        case 4: ptr = s.vu1Data.data(); n = s.vu1Data.size(); break;
        case 5: ptr = s.iopState.emulator.memory.ram.data(); n = s.iopState.emulator.memory.ram.size(); break;
        case 6: ptr = s.iopState.emulator.memory.owned.data(); n = s.iopState.emulator.memory.owned.size(); break;
        case 7: ptr = s.iopState.emulator.memory.scratch.data(); n = s.iopState.emulator.memory.scratch.size(); break;
        case 8:
            ptr = reinterpret_cast<const uint8_t *>(s.iopState.emulator.memory.spu2.ram.data());
            n = s.iopState.emulator.memory.spu2.ram.size() * sizeof(uint16_t);
            break;
        case 9: ptr = s.iopState.emulator.memory.sio2.fifoIn.data(); n = s.iopState.emulator.memory.sio2.fifoIn.size(); break;
        case 10: ptr = s.iopState.emulator.memory.sio2.fifoOut.data(); n = s.iopState.emulator.memory.sio2.fifoOut.size(); break;
        case 11: ptr = s.iopState.emulator.memory.sio2.cards[0].image.data(); n = s.iopState.emulator.memory.sio2.cards[0].image.size(); break;
        case 12: ptr = s.iopState.emulator.memory.sio2.cards[1].image.data(); n = s.iopState.emulator.memory.sio2.cards[1].image.size(); break;
        case 13:
            ptr = reinterpret_cast<const uint8_t *>(s.iopState.emulator.cdvd.metadataSectors.data());
            n = s.iopState.emulator.cdvd.metadataSectors.size() * sizeof(RemProfMdElem);
            break;
        case 14: ptr = s.gsVram.data(); n = s.gsVram.size(); break;
        case 15: ptr = s.iopRam.data(); n = s.iopRam.size(); break;
        default: break;
        }
    }

    uint64_t remProfDiffBytes(const uint8_t *a, const uint8_t *b, size_t n)
    {
        uint64_t d = 0;
        constexpr size_t kChunk = 4096;
        for (size_t off = 0; off < n; off += kChunk)
        {
            const size_t len = (std::min)(kChunk, n - off);
            if (std::memcmp(a + off, b + off, len) != 0)
            {
                for (size_t i = 0; i < len; ++i)
                {
                    d += (a[off + i] != b[off + i]) ? 1u : 0u;
                }
            }
        }
        return d;
    }

    template <class Vec>
    uint64_t remProfVecBytes(const Vec &v)
    {
        using Elem = typename std::remove_reference<decltype(v)>::type::value_type;
        return static_cast<uint64_t>(v.size()) * sizeof(Elem);
    }

    // Structured sections: size estimate + coarse change signature. Raw-byte
    // hashes are used only where the captured snapshot is POD/zero-initialized
    // (parts-hash precedent); field-wise hashing where bool padding exists.
    // Count-only groups (iop.kernel, iop.cdvdNodes, iop.modules,
    // iop.importsIoman, iop.rpcIntrMisc) can under-report content changes at
    // equal counts. Section byte figures are estimates (kind=sect_bytes_est).
    void remProfSection(const GameState &s, uint32_t idx, uint64_t &bytes, uint64_t &sig)
    {
        const uint64_t kOff = 0xcbf29ce484222325ull;
        bytes = 0;
        sig = kOff;
        const ps2x::iop::IopEmulatorSnapshot &iop = s.iopState.emulator;
        switch (idx)
        {
        case 0: // gsRegs (parts-hash precedent: uniform layouts, no padding)
            bytes = sizeof(GSRegisters) + 2 * sizeof(VIFRegisters) + 10 * sizeof(DMARegisters);
            sig = ps2Fnv1aBytes(&s.gs, sizeof(GSRegisters), sig);
            sig = ps2Fnv1aBytes(&s.vif0, sizeof(VIFRegisters), sig);
            sig = ps2Fnv1aBytes(&s.vif1, sizeof(VIFRegisters), sig);
            for (int i = 0; i < 10; ++i)
            {
                sig = ps2Fnv1aBytes(&s.dma[i], sizeof(DMARegisters), sig);
            }
            break;
        case 1: // eeTimers (field-wise: parts-hash precedent; padding-safe)
            bytes = sizeof(s.eeTimers);
            for (int i = 0; i < 4; ++i)
            {
                const auto &t = s.eeTimers[static_cast<size_t>(i)];
                sig = ps2Fnv1aBytes(&t.count, sizeof(t.count), sig);
                sig = ps2Fnv1aBytes(&t.mode, sizeof(t.mode), sig);
                sig = ps2Fnv1aBytes(&t.compare, sizeof(t.compare), sig);
                sig = ps2Fnv1aBytes(&t.hold, sizeof(t.hold), sig);
                sig = ps2Fnv1aBytes(&t.clockRemainder, sizeof(t.clockRemainder), sig);
            }
            break;
        case 2: // tlb (field-wise: bool padding)
        {
            const size_t c = s.tlb.size();
            bytes = (uint64_t)c * sizeof(TlbEntryStateSnapshot);
            sig = ps2Fnv1aBytes(&c, sizeof(c), sig);
            for (const auto &e : s.tlb)
            {
                sig = ps2Fnv1aBytes(&e.vpn, sizeof(e.vpn), sig);
                sig = ps2Fnv1aBytes(&e.pfn, sizeof(e.pfn), sig);
                sig = ps2Fnv1aBytes(&e.mask, sizeof(e.mask), sig);
                const uint8_t v = e.valid ? 1u : 0u;
                sig = ps2Fnv1aBytes(&v, sizeof(v), sig);
            }
            break;
        }
        case 3: // ioRegisters (sorted key-value: unordered_map order is nondeterministic)
        {
            std::vector<std::pair<uint32_t, uint32_t>> sorted;
            sorted.reserve(s.ioRegisters.size());
            for (const auto &kv : s.ioRegisters)
            {
                sorted.emplace_back(kv.first, kv.second);
            }
            std::sort(sorted.begin(), sorted.end());
            const size_t c = sorted.size();
            bytes = (uint64_t)c * 8;
            sig = ps2Fnv1aBytes(&c, sizeof(c), sig);
            for (const auto &kv : sorted)
            {
                sig = ps2Fnv1aBytes(&kv.first, sizeof(kv.first), sig);
                sig = ps2Fnv1aBytes(&kv.second, sizeof(kv.second), sig);
            }
            break;
        }
        case 4: // codeRegions
        {
            const size_t c = s.codeRegions.size();
            bytes = (uint64_t)c * 8;
            sig = ps2Fnv1aBytes(&c, sizeof(c), sig);
            for (const auto &r : s.codeRegions)
            {
                sig = ps2Fnv1aBytes(&r.start, sizeof(r.start), sig);
                sig = ps2Fnv1aBytes(&r.end, sizeof(r.end), sig);
                const size_t bits = r.modified.size();
                bytes += (bits + 7u) / 8u;
                sig = ps2Fnv1aBytes(&bits, sizeof(bits), sig);
                for (size_t b = 0; b < bits; ++b)
                {
                    const uint8_t bit = r.modified[b] ? 1u : 0u;
                    sig = ps2Fnv1aBytes(&bit, sizeof(bit), sig);
                }
            }
            break;
        }
        case 5: // rng + cpu + guest heap
        {
            bytes = sizeof(s.rng) + sizeof(s.cpu) + 6 * sizeof(uint32_t) + sizeof(bool) +
                    remProfVecBytes(s.guestHeapBlocks);
            sig = ps2Fnv1aBytes(&s.rng, sizeof(s.rng), sig);
            sig = ps2Fnv1aBytes(&s.cpu, sizeof(s.cpu), sig);
            sig = ps2Fnv1aBytes(&s.guestHeapBase, sizeof(s.guestHeapBase), sig);
            sig = ps2Fnv1aBytes(&s.guestHeapEnd, sizeof(s.guestHeapEnd), sig);
            sig = ps2Fnv1aBytes(&s.guestHeapLimit, sizeof(s.guestHeapLimit), sig);
            sig = ps2Fnv1aBytes(&s.guestHeapSuggestedBase, sizeof(s.guestHeapSuggestedBase), sig);
            const uint8_t cfg = s.guestHeapConfigured ? 1u : 0u;
            sig = ps2Fnv1aBytes(&cfg, sizeof(cfg), sig);
            sig = ps2Fnv1aBytes(&s.asyncCallbackStackFloor, sizeof(s.asyncCallbackStackFloor), sig);
            sig = ps2Fnv1aBytes(&s.asyncCallbackStackTop, sizeof(s.asyncCallbackStackTop), sig);
            for (const auto &b : s.guestHeapBlocks)
            {
                sig = ps2Fnv1aBytes(&b.addr, sizeof(b.addr), sig);
                sig = ps2Fnv1aBytes(&b.size, sizeof(b.size), sig);
                const uint8_t f = b.free ? 1u : 0u;
                sig = ps2Fnv1aBytes(&f, sizeof(f), sig);
            }
            break;
        }
        case 6: // transient (pending transfers + dmac causes + path3 + arbiter)
        {
            const auto hashTransfers = [&](const auto &vec)
            {
                for (const auto &t : vec)
                {
                    bytes += 12 + t.chainData.size();
                    const uint8_t fs = t.fromScratchpad ? 1u : 0u;
                    sig = ps2Fnv1aBytes(&fs, sizeof(fs), sig);
                    sig = ps2Fnv1aBytes(&t.srcAddr, sizeof(t.srcAddr), sig);
                    sig = ps2Fnv1aBytes(&t.qwc, sizeof(t.qwc), sig);
                    if (!t.chainData.empty())
                    {
                        sig = ps2Fnv1aBytes(t.chainData.data(), t.chainData.size(), sig);
                    }
                }
            };
            hashTransfers(s.pendingGifTransfers);
            hashTransfers(s.pendingVif0Transfers);
            hashTransfers(s.pendingVif1Transfers);
            const size_t cd = s.completedDmacCauses.size();
            bytes += (uint64_t)cd * sizeof(uint32_t);
            sig = ps2Fnv1aBytes(&cd, sizeof(cd), sig);
            if (cd != 0u)
            {
                sig = ps2Fnv1aBytes(s.completedDmacCauses.data(), cd * sizeof(uint32_t), sig);
            }
            const uint8_t p3 = s.path3Masked ? 1u : 0u;
            sig = ps2Fnv1aBytes(&p3, sizeof(p3), sig);
            for (const auto &f : s.path3MaskedFifo)
            {
                bytes += f.size();
                if (!f.empty())
                {
                    sig = ps2Fnv1aBytes(f.data(), f.size(), sig);
                }
            }
            sig = ps2Fnv1aBytes(&s.vif1PendingPath2ImageQwc, sizeof(s.vif1PendingPath2ImageQwc), sig);
            const uint8_t dhl = s.vif1PendingPath2DirectHl ? 1u : 0u;
            sig = ps2Fnv1aBytes(&dhl, sizeof(dhl), sig);
            sig = ps2Fnv1aBytes(&s.stalledDrainChannel, sizeof(s.stalledDrainChannel), sig);
            const size_t ga = s.gifArbiterQueue.size();
            sig = ps2Fnv1aBytes(&ga, sizeof(ga), sig);
            for (const auto &p : s.gifArbiterQueue)
            {
                bytes += 4 + p.data.size();
                sig = ps2Fnv1aBytes(&p.pathId, sizeof(p.pathId), sig);
                const uint8_t a = p.path2DirectHl ? 1u : 0u;
                const uint8_t b = p.path3Image ? 1u : 0u;
                sig = ps2Fnv1aBytes(&a, sizeof(a), sig);
                sig = ps2Fnv1aBytes(&b, sizeof(b), sig);
                if (!p.data.empty())
                {
                    sig = ps2Fnv1aBytes(p.data.data(), p.data.size(), sig);
                }
            }
            break;
        }
        case 7: // rpc/sif/audio host state
        {
            const size_t nServ = s.rpc.servers.size();
            const size_t nCli = s.rpc.clients.size();
            const size_t nRegs = s.sif.regs.size();
            const size_t nSregs = s.sif.sregs.size();
            const size_t nCmd = s.sif.cmdHandlers.size();
            bytes = (nServ + nCli + nRegs + nSregs + nCmd) * 24 + sizeof(s.audio);
            sig = ps2Fnv1aBytes(&nServ, sizeof(nServ), sig);
            sig = ps2Fnv1aBytes(&nCli, sizeof(nCli), sig);
            sig = ps2Fnv1aBytes(&nRegs, sizeof(nRegs), sig);
            sig = ps2Fnv1aBytes(&nSregs, sizeof(nSregs), sig);
            sig = ps2Fnv1aBytes(&nCmd, sizeof(nCmd), sig);
            for (const auto &e : s.rpc.servers)
            {
                sig = ps2Fnv1aBytes(&e.second, sizeof(e.second), sig);
            }
            for (const auto &e : s.rpc.clients)
            {
                const uint8_t b = e.second.busy ? 1u : 0u;
                sig = ps2Fnv1aBytes(&b, sizeof(b), sig);
                sig = ps2Fnv1aBytes(&e.second.lastRpc, sizeof(e.second.lastRpc), sig);
                sig = ps2Fnv1aBytes(&e.second.sid, sizeof(e.second.sid), sig);
            }
            for (const auto &e : s.sif.cmdHandlers)
            {
                sig = ps2Fnv1aBytes(&e.second, sizeof(e.second), sig);
            }
            sig = ps2Fnv1aBytes(&s.rpc.nextId, sizeof(s.rpc.nextId), sig);
            sig = ps2Fnv1aBytes(&s.rpc.packetIndex, sizeof(s.rpc.packetIndex), sig);
            sig = ps2Fnv1aBytes(&s.rpc.serverIndex, sizeof(s.rpc.serverIndex), sig);
            sig = ps2Fnv1aBytes(&s.rpc.activeQueue, sizeof(s.rpc.activeQueue), sig);
            const uint8_t ri = s.rpc.initialized ? 1u : 0u;
            sig = ps2Fnv1aBytes(&ri, sizeof(ri), sig);
            sig = ps2Fnv1aBytes(&s.sif.cmdBuffer, sizeof(s.sif.cmdBuffer), sig);
            sig = ps2Fnv1aBytes(&s.sif.sysCmdBuffer, sizeof(s.sif.sysCmdBuffer), sig);
            const uint8_t ci = s.sif.cmdInitialized ? 1u : 0u;
            sig = ps2Fnv1aBytes(&ci, sizeof(ci), sig);
            sig = ps2Fnv1aBytes(&s.sif.nextDmaTransferId, sizeof(s.sif.nextDmaTransferId), sig);
            sig = ps2Fnv1aBytes(&s.audio, sizeof(s.audio), sig);
            break;
        }
        case 8: // VU interpreters (captureState zero-initializes: raw safe)
            bytes = 2 * sizeof(VU1Interpreter::StateSnapshot);
            sig = ps2Fnv1aBytes(&s.vu0Interpreter, sizeof(s.vu0Interpreter), sig);
            sig = ps2Fnv1aBytes(&s.vu1Interpreter, sizeof(s.vu1Interpreter), sig);
            break;
        case 9: // scheduler (scalars + vector counts; content hash omitted)
        {
            bytes = remProfVecBytes(s.scheduler.threads) + remProfVecBytes(s.scheduler.semaphores) +
                    remProfVecBytes(s.scheduler.eventFlags) + remProfVecBytes(s.scheduler.alarms) +
                    remProfVecBytes(s.scheduler.intcHandlers) + remProfVecBytes(s.scheduler.dmacHandlers) +
                    remProfVecBytes(s.scheduler.deadlines) + remProfVecBytes(s.scheduler.pendingInvocations) +
                    remProfVecBytes(s.scheduler.invocationStackTops);
            for (const auto &q : s.scheduler.readyQueues)
            {
                bytes += q.size() * sizeof(int);
            }
            sig = ps2Fnv1aBytes(&s.scheduler.eeCycle, sizeof(s.scheduler.eeCycle), sig);
            sig = ps2Fnv1aBytes(&s.scheduler.sliceEndCycle, sizeof(s.scheduler.sliceEndCycle), sig);
            sig = ps2Fnv1aBytes(&s.scheduler.nextEventCycle, sizeof(s.scheduler.nextEventCycle), sig);
            sig = ps2Fnv1aBytes(&s.scheduler.currentThreadId, sizeof(s.scheduler.currentThreadId), sig);
            sig = ps2Fnv1aBytes(&s.scheduler.vsyncTick, sizeof(s.scheduler.vsyncTick), sig);
            sig = ps2Fnv1aBytes(&s.scheduler.eventSequence, sizeof(s.scheduler.eventSequence), sig);
            sig = ps2Fnv1aBytes(&s.scheduler.invocationSequence, sizeof(s.scheduler.invocationSequence), sig);
            const size_t c = s.scheduler.threads.size() + s.scheduler.semaphores.size() +
                             s.scheduler.eventFlags.size() + s.scheduler.alarms.size() +
                             s.scheduler.intcHandlers.size() + s.scheduler.dmacHandlers.size() +
                             s.scheduler.deadlines.size() + s.scheduler.pendingInvocations.size() +
                             s.scheduler.invocationStackTops.size() + s.scheduler.readyQueues.size();
            sig = ps2Fnv1aBytes(&c, sizeof(c), sig);
            break;
        }
        case 10: // iop.kernel (counts-only coarse signature)
        {
            const size_t nt = iop.kernel.threads.size();
            const size_t ns = iop.kernel.semaphores.size();
            const size_t ne = iop.kernel.eventFlags.size();
            bytes = remProfVecBytes(iop.kernel.threads) + remProfVecBytes(iop.kernel.semaphores) +
                    remProfVecBytes(iop.kernel.eventFlags) + 12;
            sig = ps2Fnv1aBytes(&nt, sizeof(nt), sig);
            sig = ps2Fnv1aBytes(&ns, sizeof(ns), sig);
            sig = ps2Fnv1aBytes(&ne, sizeof(ne), sig);
            sig = ps2Fnv1aBytes(&iop.kernel.nextThreadId, sizeof(iop.kernel.nextThreadId), sig);
            break;
        }
        case 11: // iop.cdvd nodes/metadata counts (metadata bytes: contig block 13)
        {
            const size_t nn = iop.cdvd.nodes.size();
            const size_t nm = iop.cdvd.metadataSectors.size();
            bytes = (uint64_t)nn * 96 + (uint64_t)nm * sizeof(RemProfMdElem);
            sig = ps2Fnv1aBytes(&nn, sizeof(nn), sig);
            sig = ps2Fnv1aBytes(&nm, sizeof(nm), sig);
            sig = ps2Fnv1aBytes(&iop.cdvd.mediaMode, sizeof(iop.cdvd.mediaMode), sig);
            sig = ps2Fnv1aBytes(&iop.cdvd.currentLsn, sizeof(iop.cdvd.currentLsn), sig);
            sig = ps2Fnv1aBytes(&iop.cdvd.volumeSectors, sizeof(iop.cdvd.volumeSectors), sig);
            const uint8_t vb = iop.cdvd.virtualIsoBuilt ? 1u : 0u;
            const uint8_t vv = iop.cdvd.virtualIsoValid ? 1u : 0u;
            sig = ps2Fnv1aBytes(&vb, sizeof(vb), sig);
            sig = ps2Fnv1aBytes(&vv, sizeof(vv), sig);
            break;
        }
        case 12: // iop.modules (counts + string lengths + fixed-field hashes)
        {
            uint64_t slen = 0;
            for (const auto &m : iop.modules)
            {
                slen += m.second.path.size() + m.second.name.size();
            }
            bytes = (uint64_t)iop.modules.size() * 48 + slen;
            sig = ps2Fnv1aBytes(&slen, sizeof(slen), sig);
            for (const auto &m : iop.modules)
            {
                sig = ps2Fnv1aBytes(&m.second.id, sizeof(m.second.id), sig);
                sig = ps2Fnv1aBytes(&m.second.base, sizeof(m.second.base), sig);
                sig = ps2Fnv1aBytes(&m.second.size, sizeof(m.second.size), sig);
                sig = ps2Fnv1aBytes(&m.second.entry, sizeof(m.second.entry), sig);
                sig = ps2Fnv1aBytes(&m.second.gp, sizeof(m.second.gp), sig);
            }
            break;
        }
        case 13: // iop.imports + ioman (counts + table/device hashes)
        {
            const size_t nl = iop.imports.libraries.size();
            const size_t nd = iop.ioman.devices.size();
            uint64_t nfn = 0;
            for (const auto &lib : iop.imports.libraries)
            {
                nfn += lib.second.functions.size();
            }
            bytes = (uint64_t)nl * 32 + nfn * 4 + (uint64_t)nd * 24;
            sig = ps2Fnv1aBytes(&nl, sizeof(nl), sig);
            sig = ps2Fnv1aBytes(&nd, sizeof(nd), sig);
            sig = ps2Fnv1aBytes(&nfn, sizeof(nfn), sig);
            for (const auto &lib : iop.imports.libraries)
            {
                sig = ps2Fnv1aBytes(&lib.second.tableAddress, sizeof(lib.second.tableAddress), sig);
                sig = ps2Fnv1aBytes(&lib.second.version, sizeof(lib.second.version), sig);
            }
            for (const auto &d : iop.ioman.devices)
            {
                sig = ps2Fnv1aBytes(&d.address, sizeof(d.address), sig);
                sig = ps2Fnv1aBytes(&d.gp, sizeof(d.gp), sig);
            }
            break;
        }
        default: // 14: iop.rpc/intrman/timrman + moduleManager + pending + cycle scalars
        {
            const size_t c1 = iop.rpc.servers.size();
            const size_t c2 = iop.intrman.handlers.size();
            const size_t c3 = iop.intrman.enabled.size();
            const size_t c4 = iop.pendingDmaInterrupts.size();
            const size_t c5 = iop.pendingGuestCallbacks.size();
            const size_t c6 = s.iopState.moduleManager.records.size();
            const size_t c7 = s.iopState.moduleManager.hleIdsByKey.size();
            const size_t c8 = s.iopState.moduleManager.loadedKeyReferences.size();
            bytes = remProfVecBytes(iop.rpc.servers) + remProfVecBytes(iop.intrman.handlers) +
                    remProfVecBytes(iop.intrman.enabled) + remProfVecBytes(iop.pendingDmaInterrupts) +
                    remProfVecBytes(iop.pendingGuestCallbacks) +
                    remProfVecBytes(s.iopState.moduleManager.records) +
                    remProfVecBytes(s.iopState.moduleManager.hleIdsByKey) +
                    remProfVecBytes(s.iopState.moduleManager.loadedKeyReferences) + 96;
            sig = ps2Fnv1aBytes(&c1, sizeof(c1), sig);
            sig = ps2Fnv1aBytes(&c2, sizeof(c2), sig);
            sig = ps2Fnv1aBytes(&c3, sizeof(c3), sig);
            sig = ps2Fnv1aBytes(&c4, sizeof(c4), sig);
            sig = ps2Fnv1aBytes(&c5, sizeof(c5), sig);
            sig = ps2Fnv1aBytes(&c6, sizeof(c6), sig);
            sig = ps2Fnv1aBytes(&c7, sizeof(c7), sig);
            sig = ps2Fnv1aBytes(&c8, sizeof(c8), sig);
            sig = ps2Fnv1aBytes(&iop.totalCycles, sizeof(iop.totalCycles), sig);
            sig = ps2Fnv1aBytes(&iop.spu2Cycle, sizeof(iop.spu2Cycle), sig);
            sig = ps2Fnv1aBytes(&iop.totalInstructions, sizeof(iop.totalInstructions), sig);
            sig = ps2Fnv1aBytes(&iop.eeCycleCarry, sizeof(iop.eeCycleCarry), sig);
            sig = ps2Fnv1aBytes(&iop.nextModuleId, sizeof(iop.nextModuleId), sig);
            sig = ps2Fnv1aBytes(&iop.callDepth, sizeof(iop.callDepth), sig);
            sig = ps2Fnv1aBytes(&iop.earliestDmaInterrupt, sizeof(iop.earliestDmaInterrupt), sig);
            break;
        }
        }
    }

    void remProfDump(bool finalDump)
    {
        if (gRemProf.probedSaves == 0u)
        {
            return;
        }
        std::cerr << (finalDump ? "[rem-prof] FINAL" : "[rem-prof] valve")
                  << " window=" << gRemProf.window
                  << " probed_saves=" << gRemProf.probedSaves;
        if (finalDump && gRemProf.remaining != 0u)
        {
            std::cerr << " (window incomplete: run ended before N saves)";
        }
        std::cerr << std::endl;
        for (uint32_t i = 0; i < kRemProfContigCount; ++i)
        {
            const RemProfAcc &a = gRemProf.contig[i];
            if (a.saves == 0u)
            {
                continue;
            }
            std::cerr << "[rem-prof] block=" << kRemProfContigNames[i] << " kind=contig"
                      << " bytes_avg=" << (a.bytesTotal / a.saves)
                      << " bytes_max=" << a.bytesMax
                      << " changed_avg=" << (a.changedTotal / a.saves)
                      << " changed_max=" << a.changedMax
                      << " changed_frames=" << a.changedFrames << "/" << a.saves
                      << std::endl;
        }
        for (uint32_t i = 0; i < kRemProfSectCount; ++i)
        {
            const RemProfAcc &a = gRemProf.sect[i];
            if (a.saves == 0u)
            {
                continue;
            }
            std::cerr << "[rem-prof] block=" << kRemProfSectNames[i] << " kind=sect_bytes_est"
                      << " bytes_avg=" << (a.bytesTotal / a.saves)
                      << " bytes_max=" << a.bytesMax
                      << " changed_frames=" << a.changedFrames << "/" << a.saves
                      << " (coarse signature)" << std::endl;
        }
    }

    void remProfProbe(const GameState &out)
    {
        if (!remProfEnabled() || gRemProf.remaining == 0u)
        {
            return;
        }
        --gRemProf.remaining;
        const bool first = (gRemProf.probedSaves == 0u);
        ++gRemProf.probedSaves;
        for (uint32_t i = 0; i < kRemProfContigCount; ++i)
        {
            const uint8_t *ptr = nullptr;
            size_t n = 0;
            remProfContigBytes(out, i, ptr, n);
            RemProfAcc &acc = gRemProf.contig[i];
            ++acc.saves;
            acc.bytesTotal += n;
            if (n > acc.bytesMax)
            {
                acc.bytesMax = n;
            }
            uint64_t changed = 0;
            std::vector<uint8_t> &sh = gRemProf.shadows[i];
            if (!first && n != 0 && gRemProf.shadowValid[i] && sh.size() == n)
            {
                changed = remProfDiffBytes(sh.data(), ptr, n);
            }
            else if (!first && n != 0)
            {
                changed = n; // size change or invalid shadow: whole block counts as changed
            }
            sh.resize(n);
            if (n != 0 && ptr != nullptr)
            {
                std::memcpy(sh.data(), ptr, n);
            }
            gRemProf.shadowValid[i] = true;
            acc.changedTotal += changed;
            if (changed > acc.changedMax)
            {
                acc.changedMax = changed;
            }
            if (changed != 0)
            {
                ++acc.changedFrames;
            }
        }
        for (uint32_t i = 0; i < kRemProfSectCount; ++i)
        {
            uint64_t bytes = 0;
            uint64_t sig = 0;
            remProfSection(out, i, bytes, sig);
            RemProfAcc &acc = gRemProf.sect[i];
            ++acc.saves;
            acc.bytesTotal += bytes;
            if (bytes > acc.bytesMax)
            {
                acc.bytesMax = bytes;
            }
            const bool changed = (!first && gRemProf.sigValid[i] && gRemProf.prevSigs[i] != sig);
            gRemProf.sigValid[i] = true;
            gRemProf.prevSigs[i] = sig;
            if (changed)
            {
                ++acc.changedFrames;
                ++acc.changedTotal;
                if (acc.changedMax < 1u)
                {
                    acc.changedMax = 1u;
                }
            }
        }
        if (++gRemProf.valveCounter >= 256u)
        {
            gRemProf.valveCounter = 0;
            remProfDump(false);
        }
        if (gRemProf.remaining == 0u)
        {
            // Window end: release the probe shadows (probe memory only).
            for (uint32_t i = 0; i < kRemProfContigCount; ++i)
            {
                std::vector<uint8_t>().swap(gRemProf.shadows[i]);
                gRemProf.shadowValid[i] = false;
            }
        }
    }
} // namespace remainder probe

void PS2Runtime::dumpRemainderProfile() const
{
    remProfDump(true);
}

void PS2Runtime::saveState(GameState &out)
{
    // PS2X_SAVE_PROFILE probe (perf item1): full-save (base frame / dump) timing.
    const bool sp = ps2FrameProf::saveProfileEnabled();
    const uint64_t spT0 = sp ? ps2FrameProf::nowNs() : 0u;
    out.rdram.assign(m_memory.getRDRAM(), m_memory.getRDRAM() + PS2_RAM_SIZE);
    // Delta-encoding output fields (§14.1-A): full save clears them.
    out.rdramDeltaEncoded = false;
    out.rdramDirtyPages.clear();
    out.rdramDirtyData.clear();
    saveStateRemainder(out);
    if (sp)
    {
        ps2FrameProf::gSaveFullCalls.fetch_add(1u, std::memory_order_relaxed);
        ps2FrameProf::gSaveFullNs.fetch_add(ps2FrameProf::nowNs() - spT0, std::memory_order_relaxed);
    }
}

// PS2X_REMAINDER_DELTA (default ON since user decision 2026-12-20 21:00 JST;
// requires PS2X_REMAINDER_F1 for the skip to fire): skip the iop.owned bitmap
// (2MB) in the per-frame remainder when unchanged since the last consuming
// capture; the load side inherits the live bitmap via remDeltaMask bit0.
// Parsed once (static); =0 => no skip, no mask, legacy behavior. Rollback:
// PS2X_REMAINDER_DELTA=0 (and/or PS2X_REMAINDER_F1=0).
namespace
{
    bool remDeltaEnabled()
    {
        static const bool enabled = []
        {
            const char *e = std::getenv("PS2X_REMAINDER_DELTA");
            return !(e != nullptr && e[0] == '0' && e[1] == '\0');
        }();
        return enabled;
    }
} // namespace remainder delta

void PS2Runtime::saveStateRemainder(GameState &out)
{
    PS2Memory &mem = m_memory;
    // PS2X_SAVE_PROFILE probe (perf item1): per-section timing accumulators
    // (inert when the env is unset; one-shot dump at run end).
    const bool sp = ps2FrameProf::saveProfileEnabled();
    uint64_t spT = sp ? ps2FrameProf::nowNs() : 0u;
    auto mark = [&](int idx)
    {
        if (sp)
        {
            const uint64_t n = ps2FrameProf::nowNs();
            ps2FrameProf::gRemSectNs[idx].fetch_add(n - spT, std::memory_order_relaxed);
            spT = n;
        }
    };

    out.scratchpad.assign(mem.getScratchpad(), mem.getScratchpad() + PS2_SCRATCHPAD_SIZE);
    mark(ps2FrameProf::kRemScratchpad);
    // Candidate #2a (task 2026-12-16-perf-shortfall-candidates): the iopRam mirror
    // is a dead buffer (allocated + zeroed once at init, no emulation write path;
    // iopState carries the real IOP RAM - ps2_runtime.h:579/582), so the per-save
    // 2MB copy (~234us/save) is pure overhead. Clear instead of assign; loadState's
    // size check (in.iopRam.size() == kIopRamSize) skips the empty mirror = no-op
    // restore, same pattern as the P1a gsVram clear. Determinism-neutral (mirror is
    // always zero). Pending user judgment before defaulting (vendor/unified sync).
    out.iopRam.clear();
    mark(ps2FrameProf::kRemIopRam);
    // P1 (perf item1, 2026-12-16): GPU GS (pcsx2gs) keeps the authoritative
    // VRAM inside the backend; the runtime mirror is only written at backend
    // hand-off (GS::setRasterBackend) and is static during play, so the 4MB
    // per-save copy is pure overhead in GPU mode. CPU GS mode rasterizes into
    // the mirror and keeps the full copy. Restore side needs no change: the
    // size check (in.gsVram.size() == PS2_GS_VRAM_SIZE) skips empty vectors.
    if (pcsx2gs::active())
    {
        out.gsVram.clear();
    }
    else
    {
        out.gsVram.assign(mem.getGSVRAM(), mem.getGSVRAM() + PS2_GS_VRAM_SIZE);
    }
    mark(ps2FrameProf::kRemGsVram);

    copyGsRegisters(out.gs, mem.gs());
    out.vif0 = mem.vif0_regs;
    out.vif1 = mem.vif1_regs;
    for (int i = 0; i < 10; ++i)
    {
        out.dma[i] = mem.dma_regs[i];
    }
    mark(ps2FrameProf::kRemGsRegs);

    for (int i = 0; i < 4; ++i)
    {
        const auto &t = mem.m_eeTimers[static_cast<size_t>(i)];
        out.eeTimers[static_cast<size_t>(i)].count = t.count;
        out.eeTimers[static_cast<size_t>(i)].mode = t.mode;
        out.eeTimers[static_cast<size_t>(i)].compare = t.compare;
        out.eeTimers[static_cast<size_t>(i)].hold = t.hold;
        out.eeTimers[static_cast<size_t>(i)].clockRemainder = t.clockRemainder;
    }
    mark(ps2FrameProf::kRemEeTimers);

    out.tlb.clear();
    out.tlb.reserve(mem.m_tlbEntries.size());
    for (const auto &entry : mem.m_tlbEntries)
    {
        TlbEntryStateSnapshot s{};
        s.vpn = entry.vpn;
        s.pfn = entry.pfn;
        s.mask = entry.mask;
        s.valid = entry.valid;
        out.tlb.push_back(s);
    }
    mark(ps2FrameProf::kRemTlb);

    out.ioRegisters = mem.m_ioRegisters;
    mark(ps2FrameProf::kRemIoRegisters);
    if (mem.m_vu0Code != nullptr)
    {
        out.vu0Code.assign(mem.m_vu0Code, mem.m_vu0Code + PS2_VU0_CODE_SIZE);
        out.vu0Data.assign(mem.m_vu0Data, mem.m_vu0Data + PS2_VU0_DATA_SIZE);
        out.vu1Code.assign(mem.m_vu1Code, mem.m_vu1Code + PS2_VU1_CODE_SIZE);
        out.vu1Data.assign(mem.m_vu1Data, mem.m_vu1Data + PS2_VU1_DATA_SIZE);
    }
    mark(ps2FrameProf::kRemVuCodeData);
    // PS2X_CODEREGION_DELTA (default ON since user decision 2026-12-20
    // 21:00 JST, conditional on judge recheck): skip the codeRegions copy
    // when no modified-bit transition happened since the last capture.
    // Rollback: PS2X_CODEREGION_DELTA=0.
    static const bool codeRegionDelta = []()
    {
        const char *v = std::getenv("PS2X_CODEREGION_DELTA");
        return !(v != nullptr && v[0] == '0' && v[1] == '\0');
    }();
    if (!codeRegionDelta || mem.takeCodeRegionsDirty())
    {
        out.codeRegions.clear();
        out.codeRegions.reserve(mem.m_codeRegions.size());
        for (const auto &region : mem.m_codeRegions)
        {
            GameState::CodeRegionSnapshot s;
            s.start = region.start;
            s.end = region.end;
            s.modified = region.modified;
            out.codeRegions.push_back(std::move(s));
        }
    }
    else
    {
        out.codeRegions.clear();
        out.remSectMask &= ~32u;
    }
    mark(ps2FrameProf::kRemCodeRegions);

    out.rng = ps2_stubs::getRandState();
    out.cpu = m_cpuContext;

    out.guestHeapBase = m_guestHeapBase;
    out.guestHeapEnd = m_guestHeapEnd;
    out.guestHeapLimit = m_guestHeapLimit;
    out.guestHeapSuggestedBase = m_guestHeapSuggestedBase;
    out.guestHeapConfigured = m_guestHeapConfigured;
    out.asyncCallbackStackFloor = m_asyncCallbackStackFloor;
    out.asyncCallbackStackTop = m_asyncCallbackStackTop;
    out.guestHeapBlocks.clear();
    out.guestHeapBlocks.reserve(m_guestHeapBlocks.size());
    for (const auto &block : m_guestHeapBlocks)
    {
        GuestHeapBlockStateSnapshot s{};
        s.addr = block.addr;
        s.size = block.size;
        s.free = block.free;
        out.guestHeapBlocks.push_back(s);
    }
    mark(ps2FrameProf::kRemRngCpuHeap);

    // §14.2 transient-consistency capture (mid-run save/restore, D3).
    captureTransientState(out);
    mark(ps2FrameProf::kRemTransient);

    // P2-b stage 1: RPC/SIF/audio host state (D3 subsystem rewind, §14.4).
    ps2_syscalls::captureRpcHostState(out.rpc);
    ps2_stubs::captureSifHostState(out.sif);
    ps2_stubs::captureAudioStubState(out.audio);
    mark(ps2FrameProf::kRemRpcSifAudio);

    // P2-b stage 2: VU0/VU1 interpreter execution state (D3 subsystem rewind).
    m_vu0.captureState(out.vu0Interpreter);
    m_vu1.captureState(out.vu1Interpreter);
    mark(ps2FrameProf::kRemVuInterpreter);

    // P2-b stage 3: full IOP emulator state rewind (D3 subsystem rewind).
    // PS2X_REMAINDER_DELTA: skip the owned bitmap in DELTA entries only. The
    // full/base entry keeps owned as the rollback chain anchor; gate on
    // rdramDeltaEncoded, which saveState clears and saveStateDelta sets.
    const bool remDelta = remDeltaEnabled() && out.rdramDeltaEncoded;
    if (m_iopSubsystem)
        m_iopSubsystem->captureState(out.iopState, remDelta);
    // bit0: owned skipped at capture (empty vector); load inherits live bitmap.
    // Always assigned (0 for the full/base entry) so a reused ring slot never
    // carries a stale mask from a previous delta entry. OFF => mask stays 0.
    out.remDeltaMask = (remDelta && m_iopSubsystem && out.iopState.emulator.memory.owned.empty()) ? 1u : 0u;
    mark(ps2FrameProf::kRemIopSubsystem);

    if (m_eeScheduler)
    {
        m_eeScheduler->saveState(out.scheduler);
    }
    mark(ps2FrameProf::kRemScheduler);
    // Remainder breakdown probe (PS2X_REMAINDER_PROF=<N>; default OFF is inert
    // — no allocation, no comparison; default behavior bit-identical).
    remProfProbe(out);
}

void PS2Runtime::loadState(const GameState &in)
{
    if (m_memory.getRDRAM() != nullptr && in.rdram.size() == PS2_RAM_SIZE)
    {
        std::memcpy(m_memory.getRDRAM(), in.rdram.data(), PS2_RAM_SIZE);
        // §14.1-A: the restore bypasses the write chokepoints — re-baseline the
        // dirty bitmap so the next delta save covers changes since this restore.
        resetRdramDirtyTracking();
    }
    restoreStateExceptRdram(in);
}

void PS2Runtime::restoreStateExceptRdram(const GameState &in)
{
    PS2Memory &mem = m_memory;

    if (mem.getScratchpad() != nullptr && in.scratchpad.size() == PS2_SCRATCHPAD_SIZE)
    {
        std::memcpy(mem.getScratchpad(), in.scratchpad.data(), PS2_SCRATCHPAD_SIZE);
    }
    if (mem.getIOPRAM() != nullptr && in.iopRam.size() == kIopRamSize)
    {
        std::memcpy(mem.getIOPRAM(), in.iopRam.data(), kIopRamSize);
    }
    if (mem.getGSVRAM() != nullptr && in.gsVram.size() == PS2_GS_VRAM_SIZE)
    {
        std::memcpy(mem.getGSVRAM(), in.gsVram.data(), PS2_GS_VRAM_SIZE);
    }

    copyGsRegisters(mem.gs(), in.gs);
    mem.vif0_regs = in.vif0;
    mem.vif1_regs = in.vif1;
    for (int i = 0; i < 10; ++i)
    {
        mem.dma_regs[i] = in.dma[i];
    }

    for (int i = 0; i < 4; ++i)
    {
        auto &t = mem.m_eeTimers[static_cast<size_t>(i)];
        t.count = in.eeTimers[static_cast<size_t>(i)].count;
        t.mode = in.eeTimers[static_cast<size_t>(i)].mode;
        t.compare = in.eeTimers[static_cast<size_t>(i)].compare;
        t.hold = in.eeTimers[static_cast<size_t>(i)].hold;
        t.clockRemainder = in.eeTimers[static_cast<size_t>(i)].clockRemainder;
    }

    mem.m_tlbEntries.clear();
    mem.m_tlbEntries.reserve(in.tlb.size());
    for (const auto &s : in.tlb)
    {
        PS2Memory::TLBEntry entry{s.vpn, s.pfn, s.mask, s.valid};
        mem.m_tlbEntries.push_back(entry);
    }

    mem.m_ioRegisters = in.ioRegisters;
    if (mem.m_vu0Code != nullptr && in.vu0Code.size() == PS2_VU0_CODE_SIZE)
    {
        std::memcpy(mem.m_vu0Code, in.vu0Code.data(), PS2_VU0_CODE_SIZE);
        std::memcpy(mem.m_vu0Data, in.vu0Data.data(), PS2_VU0_DATA_SIZE);
        std::memcpy(mem.m_vu1Code, in.vu1Code.data(), PS2_VU1_CODE_SIZE);
        std::memcpy(mem.m_vu1Data, in.vu1Data.data(), PS2_VU1_DATA_SIZE);
    }
    if ((in.remSectMask & 32u) != 0u)
    {
        mem.m_codeRegions.clear();
        mem.m_codeRegions.reserve(in.codeRegions.size());
        for (const auto &s : in.codeRegions)
        {
            PS2Memory::CodeRegion region;
            region.start = s.start;
            region.end = s.end;
            region.modified = s.modified;
            mem.m_codeRegions.push_back(std::move(region));
        }
    }
    // §14.2 transient-consistency restore: the snapshot carries the transient
    // transfer state (empty for the initial boot capture, mid-run populated), so
    // restoring it makes mid-run save→restore→re-run (D3) consistent and subsumes
    // the old clear-only behavior (initial capture restores empty vectors).
    restoreTransientState(mem, in);

    // P2-b stage 1: RPC/SIF/audio host state rewind (D3 subsystem rewind, §14.4).
    ps2_syscalls::restoreRpcHostState(in.rpc);
    ps2_stubs::restoreSifHostState(in.sif);
    ps2_stubs::restoreAudioStubState(in.audio);

    // P2-b stage 2: VU0/VU1 interpreter execution state rewind (decode cache
    // invalidated inside restoreState; rebuilds from the restored VU code).
    m_vu0.restoreState(in.vu0Interpreter);
    m_vu1.restoreState(in.vu1Interpreter);

    // P2-b stage 3: full IOP emulator state rewind (D3 subsystem rewind).
    // PS2X_REMAINDER_DELTA: remDeltaMask bit0 => owned was skipped at save;
    // inherit the live bitmap (mask is 0 when the feature is OFF).
    if (m_iopSubsystem)
        m_iopSubsystem->restoreState(in.iopState, (in.remDeltaMask & 1u) != 0u);

    ps2_stubs::setRandState(in.rng);
    m_cpuContext = in.cpu;

    m_guestHeapBase = in.guestHeapBase;
    m_guestHeapEnd = in.guestHeapEnd;
    m_guestHeapLimit = in.guestHeapLimit;
    m_guestHeapSuggestedBase = in.guestHeapSuggestedBase;
    m_guestHeapConfigured = in.guestHeapConfigured;
    m_asyncCallbackStackFloor = in.asyncCallbackStackFloor;
    m_asyncCallbackStackTop = in.asyncCallbackStackTop;
    m_guestHeapBlocks.clear();
    m_guestHeapBlocks.reserve(in.guestHeapBlocks.size());
    for (const auto &s : in.guestHeapBlocks)
    {
        GuestHeapBlock block{s.addr, s.size, s.free};
        m_guestHeapBlocks.push_back(block);
    }

    if (m_eeScheduler)
    {
        m_eeScheduler->loadState(in.scheduler);
    }
}

void PS2Runtime::captureTransientState(GameState &out)
{
    // Non-const: m_completedDmacMutex is locked below for the causes copy.
    PS2Memory &mem = m_memory;
    out.pendingGifTransfers.clear();
    out.pendingGifTransfers.reserve(mem.m_pendingGifTransfers.size());
    for (const auto &t : mem.m_pendingGifTransfers)
    {
        out.pendingGifTransfers.push_back(fromPendingTransfer(t));
    }
    out.pendingVif0Transfers.clear();
    out.pendingVif0Transfers.reserve(mem.m_pendingVif0Transfers.size());
    for (const auto &t : mem.m_pendingVif0Transfers)
    {
        out.pendingVif0Transfers.push_back(fromPendingTransfer(t));
    }
    out.pendingVif1Transfers.clear();
    out.pendingVif1Transfers.reserve(mem.m_pendingVif1Transfers.size());
    for (const auto &t : mem.m_pendingVif1Transfers)
    {
        out.pendingVif1Transfers.push_back(fromPendingTransfer(t));
    }
    {
        std::lock_guard<std::mutex> lock(mem.m_completedDmacMutex);
        out.completedDmacCauses = mem.m_completedDmacCauses;
    }
    out.path3Masked = mem.m_path3Masked;
    out.path3MaskedFifo = mem.m_path3MaskedFifo;
    out.vif1PendingPath2ImageQwc = mem.m_vif1PendingPath2ImageQwc;
    out.vif1PendingPath2DirectHl = mem.m_vif1PendingPath2DirectHl;
    out.stalledDrainChannel = mem.m_stalledDrainChannel;
    out.gifArbiterQueue.clear();
    out.gifArbiterQueue.reserve(m_gifArbiter.queue().size());
    for (const auto &p : m_gifArbiter.queue())
    {
        out.gifArbiterQueue.push_back(fromGifArbiterPacket(p));
    }
}

void PS2Runtime::restoreTransientState(PS2Memory &mem, const GameState &in)
{
    mem.m_pendingGifTransfers.clear();
    mem.m_pendingGifTransfers.reserve(in.pendingGifTransfers.size());
    for (const auto &s : in.pendingGifTransfers)
    {
        mem.m_pendingGifTransfers.push_back(toPendingTransfer(s));
    }
    mem.m_pendingVif0Transfers.clear();
    mem.m_pendingVif0Transfers.reserve(in.pendingVif0Transfers.size());
    for (const auto &s : in.pendingVif0Transfers)
    {
        mem.m_pendingVif0Transfers.push_back(toPendingTransfer(s));
    }
    mem.m_pendingVif1Transfers.clear();
    mem.m_pendingVif1Transfers.reserve(in.pendingVif1Transfers.size());
    for (const auto &s : in.pendingVif1Transfers)
    {
        mem.m_pendingVif1Transfers.push_back(toPendingTransfer(s));
    }
    {
        std::lock_guard<std::mutex> lock(mem.m_completedDmacMutex);
        mem.m_completedDmacCauses = in.completedDmacCauses;
    }
    mem.m_path3Masked = in.path3Masked;
    mem.m_path3MaskedFifo = in.path3MaskedFifo;
    mem.m_vif1PendingPath2ImageQwc = in.vif1PendingPath2ImageQwc;
    mem.m_vif1PendingPath2DirectHl = in.vif1PendingPath2DirectHl;
    mem.m_stalledDrainChannel = in.stalledDrainChannel;
    std::vector<GifArbiterPacket> queue;
    queue.reserve(in.gifArbiterQueue.size());
    for (const auto &s : in.gifArbiterQueue)
    {
        queue.push_back(toGifArbiterPacket(s));
    }
    m_gifArbiter.setQueue(std::move(queue));
}

void PS2Runtime::saveStateDelta(GameState &out)
{
    // PS2X_SAVE_PROFILE probe (perf item1): split dirty-page collection vs remainder.
    const bool sp = ps2FrameProf::saveProfileEnabled();
    const uint64_t spT0 = sp ? ps2FrameProf::nowNs() : 0u;
    // §14.1-A: rdram as dirty-page list (bitmap since the last delta save /
    // tracking reset); the bitmap is consumed (cleared per page) by this call.
    out.rdramDeltaEncoded = true;
    out.rdramDirtyPages.clear();
    out.rdramDirtyData.clear();
    out.rdram.clear();
    uint8_t *const bitmap = g_ps2RdramDirtyBitmap;
    if (bitmap != nullptr && g_ps2RdramDirtyTracking && m_memory.getRDRAM() != nullptr)
    {
        constexpr uint32_t kPageSize = 4096u;
        const uint32_t pageCount = PS2_RAM_DIRTY_PAGE_COUNT;
        out.rdramDirtyPages.reserve(pageCount / 4u);
        for (uint32_t page = 0; page < pageCount; ++page)
        {
            if (bitmap[page] != 0u)
            {
                bitmap[page] = 0u;
                out.rdramDirtyPages.push_back(page);
                const uint8_t *const src =
                    m_memory.getRDRAM() + static_cast<size_t>(page) * kPageSize;
                out.rdramDirtyData.insert(out.rdramDirtyData.end(), src, src + kPageSize);
            }
        }
    }
    const uint64_t spT1 = sp ? ps2FrameProf::nowNs() : 0u;
    if (sp)
    {
        ps2FrameProf::gSaveDeltaCalls.fetch_add(1u, std::memory_order_relaxed);
        ps2FrameProf::gSaveDeltaDirtyNs.fetch_add(spT1 - spT0, std::memory_order_relaxed);
        const uint64_t pages = out.rdramDirtyPages.size();
        ps2FrameProf::gSaveDirtyPagesTotal.fetch_add(pages, std::memory_order_relaxed);
        uint64_t prevMax = ps2FrameProf::gSaveDirtyPagesMax.load(std::memory_order_relaxed);
        while (pages > prevMax &&
               !ps2FrameProf::gSaveDirtyPagesMax.compare_exchange_weak(prevMax, pages, std::memory_order_relaxed))
        {
        }
    }
    saveStateRemainder(out);
    if (sp)
    {
        ps2FrameProf::gSaveDeltaRemainderNs.fetch_add(ps2FrameProf::nowNs() - spT1, std::memory_order_relaxed);
    }
}

void PS2Runtime::loadStateDelta(const GameState &in, bool applyRemainder)
{
    // §14.1-A: apply delta rdram pages on top of the current rdram (caller
    // contract: current rdram == the delta's base state), then restore the
    // always-full remainder (same code path as loadState).
    uint8_t *const rdram = m_memory.getRDRAM();
    if (rdram != nullptr && in.rdramDeltaEncoded &&
        in.rdramDirtyData.size() == in.rdramDirtyPages.size() * 4096u)
    {
        for (size_t i = 0; i < in.rdramDirtyPages.size(); ++i)
        {
            const uint32_t page = in.rdramDirtyPages[i];
            if (page < PS2_RAM_DIRTY_PAGE_COUNT)
            {
                std::memcpy(rdram + static_cast<size_t>(page) * 4096u,
                            in.rdramDirtyData.data() + i * 4096u, 4096u);
            }
        }
        // §14.1-A: delta application bypasses the chokepoints — re-baseline.
        resetRdramDirtyTracking();
    }
    // PS2X_LOAD_CHAIN_FINAL_REMAINDER: intermediate chain deltas skip the
    // full remainder (absolute restores overwritten by the next delta; IOP
    // is restored separately per delta because its page-diff restore is
    // sequential). Final delta calls with applyRemainder=true.
    if (applyRemainder)
    {
        restoreStateExceptRdram(in);
    }
}

void PS2Runtime::restoreIopSubsystemOnly(const GameState &in)
{
    if (m_iopSubsystem)
    {
        m_iopSubsystem->restoreState(in.iopState, (in.remDeltaMask & 1u) != 0u);
    }
}

void PS2Runtime::restoreIopRamOnly(const GameState &in)
{
    if (m_iopSubsystem)
    {
        m_iopSubsystem->restoreIopRamOnly(in.iopState, (in.remDeltaMask & 1u) != 0u);
    }
}

void PS2Runtime::resetRdramDirtyTracking()
{
    if (g_ps2RdramDirtyBitmap != nullptr)
    {
        std::memset(g_ps2RdramDirtyBitmap, 0, PS2_RAM_DIRTY_PAGE_COUNT);
    }
}

uint32_t PS2Runtime::rdramDirtyPageCount() const
{
    uint32_t count = 0;
    if (g_ps2RdramDirtyBitmap != nullptr)
    {
        for (uint32_t page = 0; page < PS2_RAM_DIRTY_PAGE_COUNT; ++page)
        {
            count += (g_ps2RdramDirtyBitmap[page] != 0u) ? 1u : 0u;
        }
    }
    return count;
}

void PS2Runtime::preallocateSaveBuffers()
{
    for (GameState &buffer : m_saveBufferPool)
    {
        // resize (not reserve): reserve() leaves size 0 and pages uncommitted,
        // so the first save into a pooled buffer would pay the page-commit cost
        // (~6.5ms). resize commits and zero-fills up front; later assign() /
        // clear()+refill copy in place into the committed pages (§14.1-C).
        buffer.rdram.resize(PS2_RAM_SIZE);
        buffer.scratchpad.resize(PS2_SCRATCHPAD_SIZE);
        buffer.iopRam.resize(2u * 1024u * 1024u);
        buffer.gsVram.resize(PS2_GS_VRAM_SIZE);
        buffer.vu0Code.resize(PS2_VU0_CODE_SIZE);
        buffer.vu0Data.resize(PS2_VU0_DATA_SIZE);
        buffer.vu1Code.resize(PS2_VU1_CODE_SIZE);
        buffer.vu1Data.resize(PS2_VU1_DATA_SIZE);
    }
    m_saveBuffersPreallocated = true;
}

GameState &PS2Runtime::acquireSaveBuffer()
{
    if (!m_saveBuffersPreallocated)
    {
        preallocateSaveBuffers();
    }
    GameState &buffer = m_saveBufferPool[m_saveBufferNext];
    m_saveBufferNext = (m_saveBufferNext + 1u) % static_cast<uint32_t>(m_saveBufferPool.size());
    return buffer;
}

void PS2Runtime::prepareSimulationBoot()
{
    // Simulation-only boot for step-driven (headless) execution: the GGPO driver
    // loop (ggpo-rollback-design §4.2) replaces run()'s host loop, so it must
    // perform the same initialization run() does before stepping. Mirrors the
    // boot sequence of runDeterminismTest (stub resets + EE kernel init + cpu
    // context) plus the EeScheduler::reset() that run()'s gameThread performs —
    // without the scheduler reset, step() runs an uninitialized scheduler and
    // hangs (observed 2026-12-09: GGPO synctest stalled after the RUNNING event).
    m_stopRequested.store(false, std::memory_order_relaxed);
    ps2_stubs::resetSifState();
    resetIop();
    ps2_stubs::resetAudioStubState();
    ps2_stubs::resetMpegStubState();
    initializeEeKernelState(m_memory.getRDRAM());
    m_cpuContext.r[4] = _mm_setzero_si128();
    m_cpuContext.r[5] = _mm_setzero_si128();
    m_cpuContext.r[29] = _mm_set_epi64x(0, static_cast<int64_t>(PS2_RAM_SIZE - 0x10u));
    m_debugPc.store(m_cpuContext.pc, std::memory_order_relaxed);
    m_debugRa.store(static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[31], 0)), std::memory_order_relaxed);
    m_debugSp.store(static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[29], 0)), std::memory_order_relaxed);
    m_debugGp.store(static_cast<uint32_t>(_mm_extract_epi32(m_cpuContext.r[28], 0)), std::memory_order_relaxed);
    m_eeScheduler->reset(m_memory.getRDRAM(), m_cpuContext);
}

// Frame-gated aggregated y-watch backing storage (supplement 14r). Observation
// only; default unused (env-gated in ps2TraceGuestWrite).
TraceGprAgg g_ps2TraceGprAgg;
uint64_t g_ps2TraceGprFrame = 0u;

bool PS2Runtime::step(const FrameInput &frame)
{
    if (!m_eeScheduler)
    {
        return false;
    }
    if (!m_eeScheduler->deterministicEnabled())
    {
        std::cerr << "[step] deterministic scheduler mode required (PS2X_SCHED_DETERMINISTIC=1)"
                  << std::endl;
        return false;
    }
    ++g_ps2TraceGprFrame;
    // Frame-locked logical input injection (top priority in readState, §14.2).
    padBackend().setInjectedMask(static_cast<uint16_t>(frame.buttons), true);
    // Per-port P2 injection (item 1, 2026-12-14): 2-player GGPO sessions arm
    // the P2 (port 1) override; single-input callers disarm it (legacy
    // all-port mask). Both stores precede the guest run below, so readState
    // never observes a torn pair within a frame.
    padBackend().setInjectedMaskP2(frame.buttons2, frame.useButtons2);
    // Collapse watchdog (PS2X_ONLINE_COLLAPSE_*) REMOVED 2026-12-12: its presence
    // (the only source delta vs the healthy pre-watchdog exe) correlated with a
    // deterministic online boot-stuck (4/4 runs, eeCycle-identical, blocked-wait on
    // sema4/5/9/10 @ vblank ~509) that a full clean rebuild did NOT fix. The block
    // was read-only w.r.t. guest state (mechanism unresolved - see task record), so
    // this is an elimination-based revert to the known-healthy step() skeleton.
    const uint64_t before = m_eeScheduler->vsyncTick();
    m_eeScheduler->setTargetVSyncTick(before + 1u);
    m_eeScheduler->run();
    m_eeScheduler->clearStopRequest();
    m_eeScheduler->setTargetVSyncTick(0);
    const bool advanced = m_eeScheduler->vsyncTick() > before;
    if (!advanced)
    {
        std::cerr << "[step] frame=" << frame.frameNumber
                  << " did not advance (scheduler stopped?)" << std::endl;
    }
    // Item 1 scheduled capture (env-gated; unset = off). Frame boundary: the
    // guest is paused, so the live GS read in snapshot() is quiescent.
    // Rollback re-simulation may re-capture the same tick; the content is
    // deterministic, so the overwrite is identical (no-op in practice).
    const OnlineCaptureCfg &capCfg = onlineCaptureCfg();
    if (capCfg.enabled && advanced)
    {
        const uint64_t capTick = m_eeScheduler->vsyncTick();
        if (std::binary_search(capCfg.ticks.begin(), capCfg.ticks.end(), capTick))
        {
            std::error_code ec;
            std::filesystem::create_directories(capCfg.dir, ec);
            const std::string pngPath =
                capCfg.dir + "/capture_f" + std::to_string(capTick) + ".png";
            const int snapResult = pcsx2gs::snapshot(pngPath);
            std::cerr << "[r013:capture] vblank=" << capTick << " path=" << pngPath
                      << " result=" << snapResult << std::endl;
        }
    }
    return advanced;
}

void PS2Runtime::computeSaveStatePartsHash(SaveStatePartsHash &out)
{
    PS2Memory &mem = m_memory;
    constexpr uint64_t kOffset = 0xcbf29ce484222325ull;

    // memBlocks: scratchpad + iopRam + gsVram (64KB chunks). gsVram is GS-thread
    // owned: this runs at the diagnostic hash interval inside the VBlank handler
    // (frame boundary), so GS raster writes are not concurrently active in the
    // determinism context (§14.3 race note).
    out.memBlocks = kOffset;
    if (mem.getScratchpad() != nullptr)
    {
        out.memBlocks = ps2Fnv1aBytes(mem.getScratchpad(), PS2_SCRATCHPAD_SIZE, out.memBlocks);
    }
    if (mem.getIOPRAM() != nullptr)
    {
        out.memBlocks = ps2Fnv1aChunked(mem.getIOPRAM(), 2u * 1024u * 1024u, out.memBlocks);
    }
    if (mem.getGSVRAM() != nullptr)
    {
        out.memBlocks = ps2Fnv1aChunked(mem.getGSVRAM(), PS2_GS_VRAM_SIZE, out.memBlocks);
    }

    // memRegs: GS + VIF0/VIF1 + DMA regs (uniform layouts, static_assert'd — no
    // padding; GSRegisters atomics are lock-free 8-byte, benign diagnostic read)
    // + EE timers (field-wise) + TLB (field-wise: bool padding) + ioRegisters
    // (sorted key-value; unordered_map order is nondeterministic).
    out.memRegs = kOffset;
    out.memRegs = ps2Fnv1aBytes(&mem.gs_regs, sizeof(GSRegisters), out.memRegs);
    out.memRegs = ps2Fnv1aBytes(&mem.vif0_regs, sizeof(VIFRegisters), out.memRegs);
    out.memRegs = ps2Fnv1aBytes(&mem.vif1_regs, sizeof(VIFRegisters), out.memRegs);
    for (int i = 0; i < 10; ++i)
    {
        out.memRegs = ps2Fnv1aBytes(&mem.dma_regs[i], sizeof(DMARegisters), out.memRegs);
    }
    for (int i = 0; i < 4; ++i)
    {
        const auto &t = mem.m_eeTimers[static_cast<size_t>(i)];
        out.memRegs = ps2Fnv1aBytes(&t.count, sizeof(uint32_t), out.memRegs);
        out.memRegs = ps2Fnv1aBytes(&t.mode, sizeof(uint32_t), out.memRegs);
        out.memRegs = ps2Fnv1aBytes(&t.compare, sizeof(uint32_t), out.memRegs);
        out.memRegs = ps2Fnv1aBytes(&t.hold, sizeof(uint32_t), out.memRegs);
        out.memRegs = ps2Fnv1aBytes(&t.clockRemainder, sizeof(uint64_t), out.memRegs);
    }
    const size_t tlbCount = mem.m_tlbEntries.size();
    out.memRegs = ps2Fnv1aBytes(&tlbCount, sizeof(size_t), out.memRegs);
    for (const auto &entry : mem.m_tlbEntries)
    {
        out.memRegs = ps2Fnv1aBytes(&entry.vpn, sizeof(uint32_t), out.memRegs);
        out.memRegs = ps2Fnv1aBytes(&entry.pfn, sizeof(uint32_t), out.memRegs);
        out.memRegs = ps2Fnv1aBytes(&entry.mask, sizeof(uint32_t), out.memRegs);
        const uint8_t valid = entry.valid ? 1u : 0u;
        out.memRegs = ps2Fnv1aBytes(&valid, sizeof(uint8_t), out.memRegs);
    }
    {
        std::vector<std::pair<uint32_t, uint32_t>> sortedIo;
        sortedIo.reserve(mem.m_ioRegisters.size());
        for (const auto &[key, value] : mem.m_ioRegisters)
        {
            sortedIo.emplace_back(key, value);
        }
        std::sort(sortedIo.begin(), sortedIo.end());
        const size_t ioCount = sortedIo.size();
        out.memRegs = ps2Fnv1aBytes(&ioCount, sizeof(size_t), out.memRegs);
        for (const auto &[key, value] : sortedIo)
        {
            out.memRegs = ps2Fnv1aBytes(&key, sizeof(uint32_t), out.memRegs);
            out.memRegs = ps2Fnv1aBytes(&value, sizeof(uint32_t), out.memRegs);
        }
    }

    // vuAndCode: VU0/VU1 code+data + codeRegions (start/end + modified bitmap).
    out.vuAndCode = kOffset;
    if (mem.m_vu0Code != nullptr)
    {
        out.vuAndCode = ps2Fnv1aBytes(mem.m_vu0Code, PS2_VU0_CODE_SIZE, out.vuAndCode);
        out.vuAndCode = ps2Fnv1aBytes(mem.m_vu0Data, PS2_VU0_DATA_SIZE, out.vuAndCode);
        out.vuAndCode = ps2Fnv1aBytes(mem.m_vu1Code, PS2_VU1_CODE_SIZE, out.vuAndCode);
        out.vuAndCode = ps2Fnv1aBytes(mem.m_vu1Data, PS2_VU1_DATA_SIZE, out.vuAndCode);
    }
    const size_t codeRegionCount = mem.m_codeRegions.size();
    out.vuAndCode = ps2Fnv1aBytes(&codeRegionCount, sizeof(size_t), out.vuAndCode);
    for (const auto &region : mem.m_codeRegions)
    {
        out.vuAndCode = ps2Fnv1aBytes(&region.start, sizeof(uint32_t), out.vuAndCode);
        out.vuAndCode = ps2Fnv1aBytes(&region.end, sizeof(uint32_t), out.vuAndCode);
        const size_t modifiedBits = region.modified.size();
        out.vuAndCode = ps2Fnv1aBytes(&modifiedBits, sizeof(size_t), out.vuAndCode);
        for (size_t bit = 0; bit < region.modified.size(); ++bit)
        {
            const uint8_t modifiedBit = region.modified[bit] ? 1u : 0u;
            out.vuAndCode = ps2Fnv1aBytes(&modifiedBit, sizeof(uint8_t), out.vuAndCode);
        }
    }

    // P2-b stage 2: VU0/VU1 interpreter execution state (registers + pipelines +
    // xgkick). captureState zero-initializes the snapshot, so padding stays zero
    // and the raw-byte hash is deterministic.
    {
        VU1Interpreter::StateSnapshot vu0Snap{};
        m_vu0.captureState(vu0Snap);
        out.vuAndCode = ps2Fnv1aBytes(&vu0Snap, sizeof(vu0Snap), out.vuAndCode);
        VU1Interpreter::StateSnapshot vu1Snap{};
        m_vu1.captureState(vu1Snap);
        out.vuAndCode = ps2Fnv1aBytes(&vu1Snap, sizeof(vu1Snap), out.vuAndCode);
    }

    // heap: scalars + blocks.
    out.heap = kOffset;
    out.heap = ps2Fnv1aBytes(&m_guestHeapBase, sizeof(uint32_t), out.heap);
    out.heap = ps2Fnv1aBytes(&m_guestHeapEnd, sizeof(uint32_t), out.heap);
    out.heap = ps2Fnv1aBytes(&m_guestHeapLimit, sizeof(uint32_t), out.heap);
    out.heap = ps2Fnv1aBytes(&m_guestHeapSuggestedBase, sizeof(uint32_t), out.heap);
    const uint8_t heapConfigured = m_guestHeapConfigured ? 1u : 0u;
    out.heap = ps2Fnv1aBytes(&heapConfigured, sizeof(uint8_t), out.heap);
    out.heap = ps2Fnv1aBytes(&m_asyncCallbackStackFloor, sizeof(uint32_t), out.heap);
    out.heap = ps2Fnv1aBytes(&m_asyncCallbackStackTop, sizeof(uint32_t), out.heap);
    const size_t heapBlockCount = m_guestHeapBlocks.size();
    out.heap = ps2Fnv1aBytes(&heapBlockCount, sizeof(size_t), out.heap);
    for (const auto &block : m_guestHeapBlocks)
    {
        out.heap = ps2Fnv1aBytes(&block.addr, sizeof(uint32_t), out.heap);
        out.heap = ps2Fnv1aBytes(&block.size, sizeof(uint32_t), out.heap);
        const uint8_t blockFree = block.free ? 1u : 0u;
        out.heap = ps2Fnv1aBytes(&blockFree, sizeof(uint8_t), out.heap);
    }

    // transient: pending transfer queues + completed dmac causes + path3/vif1
    // pending state + stalled drain + gif arbiter queue (§14.2 capture set).
    out.transient = kOffset;
    const auto hashPendingQueue =
        [](uint64_t hash, const std::vector<PS2Memory::PendingTransfer> &queue)
    {
        const size_t queueSize = queue.size();
        hash = ps2Fnv1aBytes(&queueSize, sizeof(size_t), hash);
        for (const auto &t : queue)
        {
            const uint8_t fromScratch = t.fromScratchpad ? 1u : 0u;
            hash = ps2Fnv1aBytes(&fromScratch, sizeof(uint8_t), hash);
            hash = ps2Fnv1aBytes(&t.srcAddr, sizeof(uint32_t), hash);
            hash = ps2Fnv1aBytes(&t.qwc, sizeof(uint32_t), hash);
            const size_t chainSize = t.chainData.size();
            hash = ps2Fnv1aBytes(&chainSize, sizeof(size_t), hash);
            if (!t.chainData.empty())
            {
                hash = ps2Fnv1aBytes(t.chainData.data(), t.chainData.size(), hash);
            }
        }
        return hash;
    };
    out.transient = hashPendingQueue(out.transient, mem.m_pendingGifTransfers);
    out.transient = hashPendingQueue(out.transient, mem.m_pendingVif0Transfers);
    out.transient = hashPendingQueue(out.transient, mem.m_pendingVif1Transfers);
    {
        std::lock_guard<std::mutex> lock(mem.m_completedDmacMutex);
        const size_t causeCount = mem.m_completedDmacCauses.size();
        out.transient = ps2Fnv1aBytes(&causeCount, sizeof(size_t), out.transient);
        for (const uint32_t cause : mem.m_completedDmacCauses)
        {
            out.transient = ps2Fnv1aBytes(&cause, sizeof(uint32_t), out.transient);
        }
    }
    const uint8_t path3MaskedByte = mem.m_path3Masked ? 1u : 0u;
    out.transient = ps2Fnv1aBytes(&path3MaskedByte, sizeof(uint8_t), out.transient);
    const size_t fifoCount = mem.m_path3MaskedFifo.size();
    out.transient = ps2Fnv1aBytes(&fifoCount, sizeof(size_t), out.transient);
    for (const auto &fifo : mem.m_path3MaskedFifo)
    {
        const size_t fifoSize = fifo.size();
        out.transient = ps2Fnv1aBytes(&fifoSize, sizeof(size_t), out.transient);
        if (!fifo.empty())
        {
            out.transient = ps2Fnv1aBytes(fifo.data(), fifo.size(), out.transient);
        }
    }
    out.transient = ps2Fnv1aBytes(&mem.m_vif1PendingPath2ImageQwc, sizeof(uint32_t), out.transient);
    const uint8_t path2DirectHlByte = mem.m_vif1PendingPath2DirectHl ? 1u : 0u;
    out.transient = ps2Fnv1aBytes(&path2DirectHlByte, sizeof(uint8_t), out.transient);
    out.transient = ps2Fnv1aBytes(&mem.m_stalledDrainChannel, sizeof(uint32_t), out.transient);
    const std::vector<GifArbiterPacket> &arbiterQueue = m_gifArbiter.queue();
    const size_t arbiterCount = arbiterQueue.size();
    out.transient = ps2Fnv1aBytes(&arbiterCount, sizeof(size_t), out.transient);
    for (const auto &packet : arbiterQueue)
    {
        out.transient = ps2Fnv1aBytes(&packet.pathId, sizeof(uint8_t), out.transient);
        const uint8_t p2hl = packet.path2DirectHl ? 1u : 0u;
        const uint8_t p3img = packet.path3Image ? 1u : 0u;
        out.transient = ps2Fnv1aBytes(&p2hl, sizeof(uint8_t), out.transient);
        out.transient = ps2Fnv1aBytes(&p3img, sizeof(uint8_t), out.transient);
        const size_t packetDataSize = packet.data.size();
        out.transient = ps2Fnv1aBytes(&packetDataSize, sizeof(size_t), out.transient);
        if (!packet.data.empty())
        {
            out.transient = ps2Fnv1aBytes(packet.data.data(), packet.data.size(), out.transient);
        }
    }

    // subsystem: RPC host + SIF host + audio stub (P2-b stage 1, §14.4). Maps are
    // hashed in sorted-key order (unordered_map iteration is nondeterministic).
    out.subsystem = kOffset;
    {
        ps2_subsystem_state::RpcHostSnapshot rpc{};
        ps2_syscalls::captureRpcHostState(rpc);
        std::vector<std::pair<uint32_t, ps2_subsystem_state::RpcServerSnapshot>> sortedServers(
            rpc.servers.begin(), rpc.servers.end());
        std::sort(sortedServers.begin(), sortedServers.end(),
                  [](const auto &a, const auto &b) { return a.first < b.first; });
        const size_t serverCount = sortedServers.size();
        out.subsystem = ps2Fnv1aBytes(&serverCount, sizeof(size_t), out.subsystem);
        for (const auto &[key, s] : sortedServers)
        {
            out.subsystem = ps2Fnv1aBytes(&key, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&s.sid, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&s.sdPtr, sizeof(uint32_t), out.subsystem);
        }
        std::vector<std::pair<uint32_t, ps2_subsystem_state::RpcClientSnapshot>> sortedClients(
            rpc.clients.begin(), rpc.clients.end());
        std::sort(sortedClients.begin(), sortedClients.end(),
                  [](const auto &a, const auto &b) { return a.first < b.first; });
        const size_t clientCount = sortedClients.size();
        out.subsystem = ps2Fnv1aBytes(&clientCount, sizeof(size_t), out.subsystem);
        for (const auto &[key, c] : sortedClients)
        {
            out.subsystem = ps2Fnv1aBytes(&key, sizeof(uint32_t), out.subsystem);
            const uint8_t busy = c.busy ? 1u : 0u;
            out.subsystem = ps2Fnv1aBytes(&busy, sizeof(uint8_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&c.lastRpc, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&c.sid, sizeof(uint32_t), out.subsystem);
        }
        out.subsystem = ps2Fnv1aBytes(&rpc.nextId, sizeof(uint32_t), out.subsystem);
        out.subsystem = ps2Fnv1aBytes(&rpc.packetIndex, sizeof(uint32_t), out.subsystem);
        out.subsystem = ps2Fnv1aBytes(&rpc.serverIndex, sizeof(uint32_t), out.subsystem);
        out.subsystem = ps2Fnv1aBytes(&rpc.activeQueue, sizeof(uint32_t), out.subsystem);
        const uint8_t rpcInit = rpc.initialized ? 1u : 0u;
        out.subsystem = ps2Fnv1aBytes(&rpcInit, sizeof(uint8_t), out.subsystem);
    }
    {
        ps2_subsystem_state::SifHostSnapshot sif{};
        ps2_stubs::captureSifHostState(sif);
        std::vector<std::pair<uint32_t, uint32_t>> sortedRegs(sif.regs.begin(), sif.regs.end());
        std::sort(sortedRegs.begin(), sortedRegs.end());
        const size_t regCount = sortedRegs.size();
        out.subsystem = ps2Fnv1aBytes(&regCount, sizeof(size_t), out.subsystem);
        for (const auto &[key, value] : sortedRegs)
        {
            out.subsystem = ps2Fnv1aBytes(&key, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&value, sizeof(uint32_t), out.subsystem);
        }
        std::vector<std::pair<uint32_t, uint32_t>> sortedSregs(sif.sregs.begin(), sif.sregs.end());
        std::sort(sortedSregs.begin(), sortedSregs.end());
        const size_t sregCount = sortedSregs.size();
        out.subsystem = ps2Fnv1aBytes(&sregCount, sizeof(size_t), out.subsystem);
        for (const auto &[key, value] : sortedSregs)
        {
            out.subsystem = ps2Fnv1aBytes(&key, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&value, sizeof(uint32_t), out.subsystem);
        }
        std::vector<std::pair<uint32_t, ps2_subsystem_state::SifCmdHandlerSnapshot>> sortedHandlers(
            sif.cmdHandlers.begin(), sif.cmdHandlers.end());
        std::sort(sortedHandlers.begin(), sortedHandlers.end(),
                  [](const auto &a, const auto &b) { return a.first < b.first; });
        const size_t handlerCount = sortedHandlers.size();
        out.subsystem = ps2Fnv1aBytes(&handlerCount, sizeof(size_t), out.subsystem);
        for (const auto &[key, h] : sortedHandlers)
        {
            out.subsystem = ps2Fnv1aBytes(&key, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&h.function, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&h.argument, sizeof(uint32_t), out.subsystem);
        }
        out.subsystem = ps2Fnv1aBytes(&sif.cmdBuffer, sizeof(uint32_t), out.subsystem);
        out.subsystem = ps2Fnv1aBytes(&sif.sysCmdBuffer, sizeof(uint32_t), out.subsystem);
        const uint8_t cmdInit = sif.cmdInitialized ? 1u : 0u;
        out.subsystem = ps2Fnv1aBytes(&cmdInit, sizeof(uint8_t), out.subsystem);
        out.subsystem = ps2Fnv1aBytes(&sif.nextDmaTransferId, sizeof(uint32_t), out.subsystem);
    }
    {
        ps2_subsystem_state::AudioStubSnapshot audio{};
        ps2_stubs::captureAudioStubState(audio);
        const uint8_t audioInit = audio.initialized ? 1u : 0u;
        out.subsystem = ps2Fnv1aBytes(&audioInit, sizeof(uint8_t), out.subsystem);
        for (const auto &v : audio.voiceTransfers)
        {
            out.subsystem = ps2Fnv1aBytes(&v.sourceAddress, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&v.destinationAddress, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&v.size, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&v.mode, sizeof(uint16_t), out.subsystem);
            const uint8_t done = v.completed ? 1u : 0u;
            out.subsystem = ps2Fnv1aBytes(&done, sizeof(uint8_t), out.subsystem);
        }
        for (const auto &b : audio.blockTransfers)
        {
            out.subsystem = ps2Fnv1aBytes(&b.base, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&b.size, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&b.pauseBase, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&b.offset, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&b.statusTraceCount, sizeof(uint32_t), out.subsystem);
            out.subsystem = ps2Fnv1aBytes(&b.mode, sizeof(uint16_t), out.subsystem);
            const uint8_t active = b.active ? 1u : 0u;
            out.subsystem = ps2Fnv1aBytes(&active, sizeof(uint8_t), out.subsystem);
            const uint8_t looping = b.loop ? 1u : 0u;
            out.subsystem = ps2Fnv1aBytes(&looping, sizeof(uint8_t), out.subsystem);
        }
    }

    // rng: guest-visible RNG (host static g_newlibRandNext).
    out.rng = kOffset;
    const uint64_t rngValue = ps2_stubs::getRandState();
    out.rng = ps2Fnv1aBytes(&rngValue, sizeof(uint64_t), out.rng);

    // aggregate: fold all parts (rdram is covered by the ram=/ram_N fields).
    out.aggregate = kOffset;
    out.aggregate = ps2Fnv1aBytes(&out.memBlocks, sizeof(uint64_t), out.aggregate);
    out.aggregate = ps2Fnv1aBytes(&out.memRegs, sizeof(uint64_t), out.aggregate);
    out.aggregate = ps2Fnv1aBytes(&out.vuAndCode, sizeof(uint64_t), out.aggregate);
    out.aggregate = ps2Fnv1aBytes(&out.heap, sizeof(uint64_t), out.aggregate);
    out.aggregate = ps2Fnv1aBytes(&out.transient, sizeof(uint64_t), out.aggregate);
    out.aggregate = ps2Fnv1aBytes(&out.subsystem, sizeof(uint64_t), out.aggregate);
    out.aggregate = ps2Fnv1aBytes(&out.rng, sizeof(uint64_t), out.aggregate);
}

void PS2Runtime::captureInitialState()
{
    saveState(m_initialState);
    m_initialStateCaptured = true;
}

void PS2Runtime::determinismReset()
{
    if (!m_initialStateCaptured)
    {
        std::cerr << "[determinism] reset requested but no initial state captured\n";
        return;
    }
    // Restore memory / registers / RNG / CPU / heap from the initial snapshot.
    loadState(m_initialState);
    // Reset subsystems whose internal state is not part of the snapshot (IOP modules,
    // VU interpreters, stub state). The EE scheduler is rebuilt by the caller via
    // EeScheduler::reset() (D1/D4 test loop) so its std::function callbacks are recreated.
    resetIop();
    // RPC state is host-global and guest-visible (SifBindRpc assigns g_rpc_next_id into
    // the guest client structs); restart it so every iteration binds IDs from 1 again.
    ps2_syscalls::resetRpcState();
    m_vu0.reset();
    m_vu1.reset();
    ps2_stubs::resetSifState();
    ps2_stubs::resetAudioStubState();
    ps2_stubs::resetMpegStubState();
    m_stopRequested.store(false, std::memory_order_relaxed);
}

void PS2Runtime::runGapTest(const std::string &kind, uint32_t iterations, uint64_t targetVblank)
{
    // Gap-verification driver (ggpo-rollback-design §14): D3 (mid-run save →
    // restore → re-run), STEP (step loop ≡ single run), DELTA (dirty-page
    // completeness + delta save speed). Runs after the simulation-only boot in
    // runDeterminismTest; scheduler pattern mirrors the D1 loop (reset → target
    // → run → clearStop).
    const auto runToTarget = [this](uint64_t target)
    {
        m_eeScheduler->setTargetVSyncTick(target);
        m_eeScheduler->run();
        m_eeScheduler->clearStopRequest();
        m_eeScheduler->setTargetVSyncTick(0);
    };
    const auto fingerprintNow = [this]()
    {
        DeterminismFingerprint fp = m_eeScheduler->computeStateHashFingerprint();
        fp.rng = ps2_stubs::getRandState();
        return fp;
    };
    const auto fingerprintsMatch =
        [](const DeterminismFingerprint &a, const DeterminismFingerprint &b)
    {
        return a.ramHash == b.ramHash && a.ctxHash == b.ctxHash && a.schedHash == b.schedHash &&
               a.rng == b.rng && a.eeCycle == b.eeCycle && a.vsyncTick == b.vsyncTick;
    };

    if (kind == "D3")
    {
        const uint64_t checkpointVblank = targetVblank;
        const uint64_t resumeVblank = targetVblank + 60u; // K=60 frames after checkpoint
        DeterminismFingerprint reference{};
        bool haveReference = false;
        uint32_t driftCount = 0;
        for (uint32_t trial = 0; trial < iterations; ++trial)
        {
            // Branch A: initial state → direct run to N+K.
            determinismReset();
            m_eeScheduler->reset(m_memory.getRDRAM(), m_cpuContext);
            runToTarget(resumeVblank);
            const DeterminismFingerprint fpA = fingerprintNow();
            // Temporary P2-b diagnostic: retain branch A's rdram at N+K for the
            // byte-level divergence diff below (identifies which region / host
            // writer diverges when ctx/sched match but ram does not).
            std::vector<uint8_t> rdramA(m_memory.getRDRAM(),
                                        m_memory.getRDRAM() + PS2_RAM_SIZE);

            // Branch B: checkpoint at N (mid-run save), run N→N+K, restore, re-run.
            determinismReset();
            m_eeScheduler->reset(m_memory.getRDRAM(), m_cpuContext);
            runToTarget(checkpointVblank);
            GameState midState{};
            saveState(midState);
            runToTarget(resumeVblank);
            loadState(midState);
            // No scheduler reset here: loadState restores the full scheduler data
            // state (threads/semas/evflags/alarms/IRQ handlers/ready queues/
            // deadlines/pending invocations + invocation-stack-top cache; event
            // selection is cycle-based and the std::function callback call sites
            // are guarded, so empty restored callbacks are safe). reset() would
            // wipe it back to boot (vsyncTick=0, main thread only, EE timers and
            // GS vsync tick reset), turning the re-run into a fresh 0→N+K run on
            // N-state memory — the driver bug behind D3's build-invariant
            // drift=3 (B-side hash identical across every rewind build).
            runToTarget(resumeVblank);
            const DeterminismFingerprint fpB = fingerprintNow();

            // Temporary P2-b diagnostic: byte-diff branch B's rdram against A's —
            // first divergent offset + 64KB-chunk histogram (top 16 by diff bytes).
            {
                const uint8_t *const rdramB = m_memory.getRDRAM();
                uint64_t firstDiff = UINT64_MAX;
                uint64_t diffBytes = 0;
                uint32_t sampleCount = 0;
                std::vector<uint32_t> chunkDiff(PS2_RAM_SIZE / 0x10000u, 0u);
                for (uint32_t off = 0; off < PS2_RAM_SIZE; ++off)
                {
                    if (rdramB[off] != rdramA[off])
                    {
                        if (firstDiff == UINT64_MAX)
                        {
                            firstDiff = off;
                        }
                        ++diffBytes;
                        ++chunkDiff[off / 0x10000u];
                        if (sampleCount < 32u)
                        {
                            ++sampleCount;
                            std::cerr << "[determinism:D3-ramdiff] sample off=0x" << std::hex << off
                                      << " A=0x" << static_cast<unsigned>(rdramA[off])
                                      << " B=0x" << static_cast<unsigned>(rdramB[off]) << std::dec
                                      << std::endl;
                        }
                    }
                }
                std::vector<uint32_t> diverging;
                for (size_t c = 0; c < chunkDiff.size(); ++c)
                {
                    if (chunkDiff[c] != 0u)
                    {
                        diverging.push_back(static_cast<uint32_t>(c));
                    }
                }
                std::sort(diverging.begin(), diverging.end(),
                          [&](uint32_t a, uint32_t b) { return chunkDiff[a] > chunkDiff[b]; });
                std::cerr << "[determinism:D3-ramdiff] trial=" << (trial + 1)
                          << " firstDiff=0x" << std::hex
                          << (firstDiff == UINT64_MAX ? 0u : firstDiff)
                          << std::dec
                          << " diffBytes=" << diffBytes
                          << " divergingChunks=" << diverging.size();
                const size_t shown = (std::min)(diverging.size(), static_cast<size_t>(16));
                for (size_t i = 0; i < shown; ++i)
                {
                    std::cerr << " chunk" << std::dec << diverging[i]
                              << "(0x" << std::hex << diverging[i] * 0x10000u << std::dec << ")=0x"
                              << chunkDiff[diverging[i]];
                }
                std::cerr << std::endl;
            }

            const bool match = fingerprintsMatch(fpA, fpB);
            std::cerr << "[determinism:D3] trial=" << (trial + 1)
                      << " checkpoint_vblank=" << checkpointVblank
                      << " resume_vblank=" << resumeVblank
                      << " match=" << (match ? 1 : 0)
                      << " A: ram=0x" << std::hex << fpA.ramHash << " ctx=0x" << fpA.ctxHash
                      << " sched=0x" << fpA.schedHash << " eeCycle=0x" << fpA.eeCycle
                      << " B: ram=0x" << fpB.ramHash << " ctx=0x" << fpB.ctxHash
                      << " sched=0x" << fpB.schedHash << " eeCycle=0x" << fpB.eeCycle
                      << " rng=0x" << fpB.rng << std::dec
                      << std::endl;
            if (!haveReference)
            {
                reference = fpA;
                haveReference = true;
            }
            else if (!fingerprintsMatch(reference, fpA))
            {
                ++driftCount;
            }
            if (!match)
            {
                ++driftCount;
            }
        }
        std::cerr << "[determinism:D3] verdict=" << (driftCount == 0u ? "PASS" : "FAIL")
                  << " trials=" << iterations << " drift=" << driftCount << std::endl;
        return;
    }

    if (kind == "STEP")
    {
        DeterminismFingerprint reference{};
        bool haveReference = false;
        uint32_t driftCount = 0;
        for (uint32_t trial = 0; trial < iterations; ++trial)
        {
            // Mode S: step loop to targetVblank (injected input = released).
            determinismReset();
            m_eeScheduler->reset(m_memory.getRDRAM(), m_cpuContext);
            bool stepOk = true;
            for (uint64_t frame = 0; frame < targetVblank; ++frame)
            {
                FrameInput input;
                input.frameNumber = frame;
                input.buttons = 0xFFFFu; // released — matches the realtime default
                if (!step(input))
                {
                    stepOk = false;
                    break;
                }
            }
            const DeterminismFingerprint fpS = fingerprintNow();

            // Mode R: single run to targetVblank (injection disabled).
            padBackend().setInjectedMask(0xFFFFu, false);
            determinismReset();
            m_eeScheduler->reset(m_memory.getRDRAM(), m_cpuContext);
            runToTarget(targetVblank);
            const DeterminismFingerprint fpR = fingerprintNow();

            const bool match = stepOk && fingerprintsMatch(fpS, fpR);
            std::cerr << "[determinism:STEP] trial=" << (trial + 1)
                      << " target_vblank=" << targetVblank
                      << " step_ok=" << (stepOk ? 1 : 0)
                      << " match=" << (match ? 1 : 0)
                      << " ram=0x" << std::hex << fpS.ramHash << " ctx=0x" << fpS.ctxHash
                      << " sched=0x" << fpS.schedHash << " rng=0x" << fpS.rng << std::dec
                      << std::endl;
            if (!haveReference)
            {
                reference = fpS;
                haveReference = true;
            }
            else if (!fingerprintsMatch(reference, fpS))
            {
                ++driftCount;
            }
            if (!match)
            {
                ++driftCount;
            }
        }
        std::cerr << "[determinism:STEP] verdict=" << (driftCount == 0u ? "PASS" : "FAIL")
                  << " trials=" << iterations << " drift=" << driftCount << std::endl;
        return;
    }

    // DELTA: dirty-page completeness + delta save speed (§14.1-A).
    {
        const uint64_t baseVblank = targetVblank / 2u; // B: baseline frame
        const uint64_t checkVblank = targetVblank;     // N: completeness frame
        determinismReset();
        m_eeScheduler->reset(m_memory.getRDRAM(), m_cpuContext);
        runToTarget(baseVblank);
        GameState baseFull{};
        saveState(baseFull);
        resetRdramDirtyTracking(); // bitmap clean from B
        // KI-42 phase correlation: bracket the segment window - clear boot-era
        // aggregates so the capture isolates base(50)->check(100) writes.
        ps2RdramWriteTraceResetWindow();

        // §14.1-A diagnostic (2026-12-09): segment checkpoints (50 vblank each)
        // localize the first incomplete window; a page-level scan localizes the
        // divergent pages (writer-region hint). The union of segment deltas equals
        // the single B→N delta; unique page count is tracked for continuity.
        std::vector<uint8_t> reconstructed = baseFull.rdram;
        std::vector<uint8_t> seenPages(PS2_RAM_DIRTY_PAGE_COUNT, 0u);
        uint32_t dirtyPages = 0u;
        uint64_t firstIncompleteVblank = 0u;
        const uint64_t segSpan = 50u;
        for (uint64_t segEnd = baseVblank + segSpan; segEnd <= checkVblank; segEnd += segSpan)
        {
            runToTarget(segEnd);
            GameState segDelta{};
            saveStateDelta(segDelta);
            if (reconstructed.size() == PS2_RAM_SIZE &&
                segDelta.rdramDirtyData.size() == segDelta.rdramDirtyPages.size() * 4096u)
            {
                for (size_t i = 0; i < segDelta.rdramDirtyPages.size(); ++i)
                {
                    const uint32_t page = segDelta.rdramDirtyPages[i];
                    if (page < PS2_RAM_DIRTY_PAGE_COUNT)
                    {
                        if (seenPages[page] == 0u)
                        {
                            seenPages[page] = 1u;
                            ++dirtyPages;
                        }
                        std::memcpy(reconstructed.data() + static_cast<size_t>(page) * 4096u,
                                    segDelta.rdramDirtyData.data() + i * 4096u, 4096u);
                    }
                }
            }
            const uint64_t liveSegHash =
                ps2Fnv1aChunked(m_memory.getRDRAM(), PS2_RAM_SIZE, 0xcbf29ce484222325ull);
            const uint64_t reconSegHash =
                ps2Fnv1aChunked(reconstructed.data(), reconstructed.size(), 0xcbf29ce484222325ull);
            const bool segComplete = liveSegHash == reconSegHash;
            if (!segComplete && firstIncompleteVblank == 0u)
            {
                firstIncompleteVblank = segEnd;
            }
            std::cerr << "[determinism:DELTA] segment vblank=" << segEnd
                      << " seg_pages=" << segDelta.rdramDirtyPages.size()
                      << " unique_pages=" << dirtyPages
                      << " complete=" << (segComplete ? 1 : 0)
                      << " live=0x" << std::hex << liveSegHash << " recon=0x" << reconSegHash << std::dec
                      << std::endl;
        }

        // KI-42 phase correlation: segment window (base->check) closed - stop aggregating
        // so the speed-loop writes below do not pollute the windowed capture.
        ps2RdramWriteTraceSetWindowActive(false);

        // Page-level divergence scan: pages where the reconstruction differs from
        // live rdram = written during B→N but not captured (unmarked write path).
        uint32_t divergentPages = 0u;
        uint32_t printedDivergent = 0u;
        uint32_t firstDivergentPage = 0xFFFFFFFFu;
        uint32_t lastDivergentPage = 0u;
        if (reconstructed.size() == PS2_RAM_SIZE && m_memory.getRDRAM() != nullptr)
        {
            for (uint32_t page = 0; page < PS2_RAM_DIRTY_PAGE_COUNT; ++page)
            {
                const uint8_t *const reconPage =
                    reconstructed.data() + static_cast<size_t>(page) * 4096u;
                const uint8_t *const livePage =
                    m_memory.getRDRAM() + static_cast<size_t>(page) * 4096u;
                if (std::memcmp(reconPage, livePage, 4096u) != 0)
                {
                    ++divergentPages;
                    if (firstDivergentPage == 0xFFFFFFFFu)
                    {
                        firstDivergentPage = page;
                    }
                    lastDivergentPage = page;
                    if (printedDivergent < 3u)
                    {
                        // Content hint: first 16 bytes of live vs recon identify
                        // the writer type (zeros / structured / payload).
                        auto hexByte = [](uint8_t v) {
                            static constexpr char kHex[] = "0123456789abcdef";
                            std::cerr << kHex[v >> 4] << kHex[v & 15];
                        };
                        std::cerr << "[determinism:DELTA] divergent_page=" << page
                                  << " addr=0x" << std::hex << (page * 4096u) << " live=";
                        for (uint32_t b = 0; b < 16u; ++b)
                        {
                            hexByte(livePage[b]);
                        }
                        std::cerr << " recon=";
                        for (uint32_t b = 0; b < 16u; ++b)
                        {
                            hexByte(reconPage[b]);
                        }
                        std::cerr << std::dec << std::endl;
                        ++printedDivergent;
                    }
                }
            }
        }
        std::cerr << "[determinism:DELTA] divergence divergent_pages=" << divergentPages
                  << " first_incomplete_vblank=" << firstIncompleteVblank
                  << " extent=0x" << std::hex
                  << (firstDivergentPage == 0xFFFFFFFFu ? 0u : firstDivergentPage * 4096u)
                  << "-0x" << ((lastDivergentPage + 1u) * 4096u) << std::dec << std::endl;

        const uint64_t liveHash =
            ps2Fnv1aChunked(m_memory.getRDRAM(), PS2_RAM_SIZE, 0xcbf29ce484222325ull);
        const uint64_t reconHash =
            ps2Fnv1aChunked(reconstructed.data(), reconstructed.size(), 0xcbf29ce484222325ull);
        const bool complete = !reconstructed.empty() && liveHash == reconHash;
        std::cerr << "[determinism:DELTA] completeness base_vblank=" << baseVblank
                  << " check_vblank=" << checkVblank
                  << " dirty_pages=" << dirtyPages
                  << " dirty_bytes=" << (static_cast<size_t>(dirtyPages) * 4096u)
                  << " complete=" << (complete ? 1 : 0)
                  << " live=0x" << std::hex << liveHash << " recon=0x" << reconHash << std::dec
                  << std::endl;
        // Scene enum quad (0x30bfc1 stride 0x10) at check time: decisive evidence
        // of scene progression (attract=0 / charselect=1 / battle=2) for window
        // verification (autoop2/3 were attract-only despite input scenarios).
        if (m_memory.getRDRAM() != nullptr)
        {
            const uint8_t *const enumBase = m_memory.getRDRAM() + 0x30bfc1u;
            std::cerr << "[determinism:DELTA] scene enum="
                      << static_cast<int>(enumBase[0]) << ","
                      << static_cast<int>(enumBase[0x10]) << ","
                      << static_cast<int>(enumBase[0x20]) << ","
                      << static_cast<int>(enumBase[0x30]) << std::endl;
        }

        // Speed: steady-state rhythm — one frame, one delta save (bitmap = one
        // frame of changes), measured. Full save through the pooled buffer for
        // comparison (§14.1-C cold-alloc elimination).
        double saveSum = 0.0;
        double saveMin = 1e300;
        double saveMax = 0.0;
        double fullSum = 0.0;
        double fullMin = 1e300;
        double fullMax = 0.0;
        size_t lastDirtyBytes = 0;
        GameState &poolBuffer = acquireSaveBuffer();
        for (uint32_t i = 0; i < iterations; ++i)
        {
            runToTarget(m_eeScheduler->vsyncTick() + 1u);
            const auto t0 = std::chrono::steady_clock::now();
            saveStateDelta(poolBuffer);
            const auto t1 = std::chrono::steady_clock::now();
            saveState(baseFull);
            const auto t2 = std::chrono::steady_clock::now();
            const double deltaUs = std::chrono::duration<double, std::micro>(t1 - t0).count();
            const double fullUs = std::chrono::duration<double, std::micro>(t2 - t1).count();
            lastDirtyBytes = poolBuffer.rdramDirtyData.size();
            saveSum += deltaUs;
            saveMin = std::min(saveMin, deltaUs);
            saveMax = std::max(saveMax, deltaUs);
            fullSum += fullUs;
            fullMin = std::min(fullMin, fullUs);
            fullMax = std::max(fullMax, fullUs);
        }
        const double deltaAvg = saveSum / static_cast<double>(iterations);
        const double fullAvg = fullSum / static_cast<double>(iterations);
        std::cerr << "[determinism:DELTA] speed cycles=" << iterations
                  << " delta_save_us min/avg/max=" << saveMin << "/" << deltaAvg << "/" << saveMax
                  << " full_save_us min/avg/max=" << fullMin << "/" << fullAvg << "/" << fullMax
                  << " last_dirty_bytes=" << lastDirtyBytes
                  << " budget_us=1667" << std::endl;
        std::cerr << "[determinism:DELTA] verdict="
                  << ((complete && deltaAvg <= 1667.0) ? "PASS" : "FAIL")
                  << " complete=" << (complete ? 1 : 0)
                  << " delta_avg_us=" << deltaAvg << std::endl;
        return;
    }
}

void PS2Runtime::runDeterminismTest(const std::string &kind, uint32_t iterations, uint64_t targetVblank)
{
    // Simulation-only boot (mirrors PS2Runtime::run() initialization without the
    // GS presentation / host loop). The EE scheduler is driven directly here.
    m_stopRequested.store(false, std::memory_order_relaxed);
    ps2_stubs::resetSifState();
    resetIop();
    ps2_stubs::resetAudioStubState();
    ps2_stubs::resetMpegStubState();
    initializeEeKernelState(m_memory.getRDRAM());
    m_cpuContext.r[4] = _mm_setzero_si128();
    m_cpuContext.r[5] = _mm_setzero_si128();
    m_cpuContext.r[29] = _mm_set_epi64x(0, static_cast<int64_t>(PS2_RAM_SIZE - 0x10u));
    m_debugPc.store(m_cpuContext.pc, std::memory_order_relaxed);

    captureInitialState();
    std::cerr << "[determinism:" << kind << "] boot done target_vblank=" << targetVblank
              << " iterations=" << iterations << std::endl;

    DeterminismFingerprint reference{};
    bool haveReference = false;
    uint32_t driftCount = 0;
    // Diagnostic (PS2X_DETERMINISM_RAM_DIFF): compare each iteration's RAM against the
    // first iteration's post-run RAM to localize reset drift (first differing offset,
    // differing-byte count, and a per-1MB differing-chunk summary). The host-state
    // probe prints subsystem state that is NOT part of the save/restore snapshot, at
    // boot and after every iteration, to identify which host-side value accumulates
    // across determinismReset() iterations (the +5-per-iteration guest BSR drift).
    const bool ramDiffDiag = std::getenv("PS2X_DETERMINISM_RAM_DIFF") != nullptr;
    auto dumpHostState = [&](const char *phase, uint32_t iter)
    {
        if (!ramDiffDiag)
        {
            return;
        }
        PS2Memory &mem = m_memory;
        const Ps2Ipu &ipu = mem.ipu();
        const PSPadBackend::DiagState pad = padBackend().diagState();
        std::cerr << "[determinism:" << kind << "] iter=" << iter << " host-state " << phase << ":"
                  << " seenGifCopy=" << (mem.hasSeenGifCopy() ? 1 : 0)
                  << " dmaStart=" << mem.dmaStartCount()
                  << " gifCopy=" << mem.gifCopyCount()
                  << " gsWrite=" << mem.gsWriteCount()
                  << " vifWrite=" << mem.vifWriteCount()
                  << " vu0Gen=" << mem.getVU0CodeGeneration()
                  << " vu1Gen=" << mem.getVU1CodeGeneration()
                  << " toIpuTag=" << (mem.m_toIpuLastTag ? 1 : 0)
                  << " | ipu: busy=" << (ipu.busy() ? 1 : 0)
                  << " outBytes=" << ipu.outputBytes()
                  << " cmd=0x" << std::hex << ipu.readRegister(Ps2Ipu::kRegCmd)
                  << " ctrl=0x" << ipu.readRegister(Ps2Ipu::kRegCtrl)
                  << " bp=0x" << ipu.readRegister(Ps2Ipu::kRegBp)
                  << " top=0x" << ipu.readRegister(Ps2Ipu::kRegTop) << std::dec
                  << " | pad: readCount=" << pad.readCount
                  << " lastBtns=0x" << std::hex << pad.lastBtns << std::dec
                  << " hidEnabled=" << (pad.hidEnabled ? 1 : 0)
                  << " hidBackend=" << (pad.hidBackendAlive ? 1 : 0)
                  << " | cb: gifPacket=" << (mem.m_gifPacketCallback ? 1 : 0)
                  << " gifArbiter=0x" << std::hex
                  << reinterpret_cast<uintptr_t>(mem.m_gifArbiter)
                  << " vu1Mscal=" << (mem.m_vu1MscalCallback ? 1 : 0)
                  << " vu1Mscnt=" << (mem.m_vu1MscntCallback ? 1 : 0)
                  << std::dec << std::endl;
    };
    dumpHostState("boot", 0);
    // Save-speed measurement (GGPO prereq, 2026-12-09): PS2X_SAVE_TIMING=<n> runs n
    // saveState/loadState cycles at boot state and prints min/avg/max microseconds.
    // The first (cold-alloc) cycle is reported separately. Observation-only; after the
    // loop the runtime holds the restored boot state, so the determinism loop below
    // still starts clean (iter 0 runs without a reset, from this restored state).
    if (const char *saveTimingEnv = std::getenv("PS2X_SAVE_TIMING"))
    {
        const int timingCycles = std::max(1, std::atoi(saveTimingEnv));
        // §14.1-C: pooled buffer (pre-reserved) — the cold-alloc spike is
        // eliminated, so all cycles measure the warm copy path.
        GameState &timingState = acquireSaveBuffer();
        double saveMin = 1e300;
        double saveMax = 0.0;
        double saveSum = 0.0;
        double loadMin = 1e300;
        double loadMax = 0.0;
        double loadSum = 0.0;
        for (int t = 0; t < timingCycles; ++t)
        {
            const auto t0 = std::chrono::steady_clock::now();
            saveState(timingState);
            const auto t1 = std::chrono::steady_clock::now();
            loadState(timingState);
            const auto t2 = std::chrono::steady_clock::now();
            const double saveUs = std::chrono::duration<double, std::micro>(t1 - t0).count();
            const double loadUs = std::chrono::duration<double, std::micro>(t2 - t1).count();
            saveMin = std::min(saveMin, saveUs);
            saveMax = std::max(saveMax, saveUs);
            saveSum += saveUs;
            loadMin = std::min(loadMin, loadUs);
            loadMax = std::max(loadMax, loadUs);
            loadSum += loadUs;
            if (t == 0)
            {
                std::cerr << "[determinism:save-timing] cycle=1(cold-alloc) save_us=" << saveUs
                          << " load_us=" << loadUs << std::endl;
            }
        }
        std::cerr << "[determinism:save-timing] cycles=" << timingCycles
                  << " save_us min/avg/max=" << saveMin << "/" << (saveSum / timingCycles) << "/" << saveMax
                  << " load_us min/avg/max=" << loadMin << "/" << (loadSum / timingCycles) << "/" << loadMax
                  << std::endl;
    }
    // Gap-verification kinds (ggpo-rollback-design §14): D3/STEP/DELTA run their
    // own driver after the simulation-only boot and return; D1/D4 below untouched.
    if (kind == "D3" || kind == "STEP" || kind == "DELTA")
    {
        runGapTest(kind, iterations, targetVblank);
        return;
    }
    std::vector<uint8_t> referenceRam;
    for (uint32_t i = 0; i < iterations; ++i)
    {
        if (i > 0)
        {
            determinismReset();
        }
        if (ramDiffDiag)
        {
            std::cerr << "[determinism:" << kind << "] iter=" << (i + 1)
                      << " pre-run: callbackTop=0x" << std::hex << m_asyncCallbackStackTop
                      << " heapEnd=0x" << m_guestHeapEnd << " heapBlocks=" << std::dec
                      << m_guestHeapBlocks.size();
            if (m_memory.getRDRAM() != nullptr)
            {
                static const uint32_t kProbeAddrs[] = {0x360184u, 0x3601d4u, 0x3601fcu,
                                                      0x360224u, 0x3873c4u, 0x1f10200u};
                std::cerr << " probe:";
                for (uint32_t a : kProbeAddrs)
                {
                    uint32_t v = 0u;
                    std::memcpy(&v, m_memory.getRDRAM() + a, sizeof(v));
                    std::cerr << " [0x" << std::hex << a << "]=0x" << v;
                }
            }
            std::cerr << std::dec << std::endl;
        }
        m_eeScheduler->reset(m_memory.getRDRAM(), m_cpuContext);
        m_eeScheduler->setTargetVSyncTick(targetVblank);
        m_eeScheduler->run();
        m_eeScheduler->setTargetVSyncTick(0);
        if (ramDiffDiag)
        {
            std::cerr << "[determinism:" << kind << "] iter=" << (i + 1)
                      << " post-run: callbackTop=0x" << std::hex << m_asyncCallbackStackTop
                      << " heapEnd=0x" << m_guestHeapEnd << " heapBlocks=" << std::dec
                      << m_guestHeapBlocks.size();
            if (m_memory.getRDRAM() != nullptr)
            {
                static const uint32_t kProbeAddrs2[] = {0x360184u, 0x3601d4u, 0x3601fcu,
                                                        0x360224u, 0x3873c4u, 0x1f10200u};
                std::cerr << " probe:";
                for (uint32_t a : kProbeAddrs2)
                {
                    uint32_t v = 0u;
                    std::memcpy(&v, m_memory.getRDRAM() + a, sizeof(v));
                    std::cerr << " [0x" << std::hex << a << "]=0x" << v;
                }
            }
            std::cerr << std::dec << std::endl;
            dumpHostState("post-run", i + 1);
        }

        DeterminismFingerprint fp = m_eeScheduler->computeStateHashFingerprint();
        fp.rng = ps2_stubs::getRandState();

        const bool matches = haveReference &&
                             fp.ramHash == reference.ramHash &&
                             fp.ctxHash == reference.ctxHash &&
                             fp.schedHash == reference.schedHash &&
                             fp.rng == reference.rng &&
                             fp.eeCycle == reference.eeCycle &&
                             fp.vsyncTick == reference.vsyncTick;
        if (!haveReference)
        {
            reference = fp;
            haveReference = true;
        }
        else if (!matches)
        {
            ++driftCount;
        }

        std::cerr << "[determinism:" << kind << "] iter=" << (i + 1)
                  << " vblank=" << fp.vsyncTick
                  << " eeCycle=" << fp.eeCycle
                  << " ram=0x" << std::hex << fp.ramHash
                  << " ctx=0x" << fp.ctxHash
                  << " sched=0x" << fp.schedHash
                  << " rng=0x" << fp.rng
                  << " match=" << (haveReference ? (matches ? 1 : 0) : -1) << std::dec << std::endl;

        if (ramDiffDiag && m_memory.getRDRAM() != nullptr)
        {
            const uint8_t *cur = m_memory.getRDRAM();
            if (referenceRam.empty())
            {
                referenceRam.assign(cur, cur + PS2_RAM_SIZE);
                std::cerr << "[determinism:" << kind << "] iter=" << (i + 1)
                          << " ram-diff: reference RAM saved" << std::endl;
            }
            else
            {
                std::vector<uint32_t> diffs;
                for (uint32_t off = 0; off < PS2_RAM_SIZE; ++off)
                {
                    if (cur[off] != referenceRam[static_cast<size_t>(off)])
                    {
                        diffs.push_back(off);
                    }
                }
                std::cerr << "[determinism:" << kind << "] iter=" << (i + 1)
                          << " ram-diff: diffBytes=" << std::dec << diffs.size();
                if (!diffs.empty())
                {
                    std::cerr << " firstDiff=0x" << std::hex << diffs.front();
                }
                std::cerr << std::dec << std::endl;
                for (uint32_t off : diffs)
                {
                    std::cerr << "[determinism:" << kind << "]   diff @0x" << std::hex << off
                              << " cur=0x" << static_cast<uint32_t>(cur[off])
                              << " ref=0x" << static_cast<uint32_t>(referenceRam[static_cast<size_t>(off)])
                              << std::dec << std::endl;
                }
                auto dumpWindow = [&](uint32_t center)
                {
                    const uint32_t start = (center >= 16u) ? (center - 16u) : 0u;
                    uint32_t end = center + 16u;
                    if (end > PS2_RAM_SIZE)
                    {
                        end = PS2_RAM_SIZE;
                    }
                    std::cerr << "[determinism:" << kind << "]   window @0x" << std::hex << start
                              << " cur:";
                    for (uint32_t o = start; o < end; ++o)
                    {
                        std::cerr << " " << static_cast<uint32_t>(cur[o]);
                    }
                    std::cerr << std::dec << std::endl;
                    std::cerr << "[determinism:" << kind << "]   window @0x" << std::hex << start
                              << " ref:";
                    for (uint32_t o = start; o < end; ++o)
                    {
                        std::cerr << " " << static_cast<uint32_t>(referenceRam[static_cast<size_t>(o)]);
                    }
                    std::cerr << std::dec << std::endl;
                };
                if (!diffs.empty())
                {
                    dumpWindow(diffs.front());
                }
                for (uint32_t off : diffs)
                {
                    if (off >= m_asyncCallbackStackFloor)
                    {
                        dumpWindow(off);
                        break;
                    }
                }
            }
        }
    }

    std::cerr << "[determinism:" << kind << "] verdict=" << (driftCount == 0 ? "PASS" : "FAIL")
              << " iterations=" << iterations
              << " target_vblank=" << targetVblank
              << " drift=" << driftCount << std::endl;
    std::cout.flush();
    std::cerr.flush();
}
