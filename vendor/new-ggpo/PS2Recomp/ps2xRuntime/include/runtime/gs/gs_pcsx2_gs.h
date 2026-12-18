#pragma once

#include "runtime/gs/gs_backend.h"
#include "runtime/gs/ps2_gif_arbiter.h"
#include "runtime/ps2_memory.h"

#include <cstdint>
#include <string>
#include <vector>

#define PCSX2GS_ADAPTER_API_VERSION 4u

typedef struct Pcsx2GsOpenParams
{
    void *hwnd;
    uint32_t width;
    uint32_t height;
    float scale;
    const char *resources;
    const char *cache;
    uint32_t vsync;
    uint32_t stretch;
    const char *options;
} Pcsx2GsOpenParams;

typedef struct Pcsx2GsPrivRegs
{
    uint64_t regset1[15];
    uint64_t csr;
    uint64_t imr;
    uint64_t busdir;
    uint64_t siglblid;
} Pcsx2GsPrivRegs;

typedef struct Pcsx2GsApi
{
    uint32_t version;
    int (*open)(const Pcsx2GsOpenParams *params);
    void (*close)(void);
    void (*gif)(const uint8_t *data, uint32_t qwc);
    void (*vsync)(const Pcsx2GsPrivRegs *regs);
    void (*reset)(void);
    void (*read_fifo)(uint8_t *dst, uint32_t qwc);
    void (*resize)(uint32_t width, uint32_t height);
    void (*set_scale)(float scale);
    void (*load_vram)(const uint8_t *data, uint32_t size);
    uint32_t (*save_vram)(uint8_t *dst, uint32_t size);
    uint32_t (*read_local)(uint8_t *dst, uint32_t size, uint64_t bitbltbuf, uint64_t trxpos, uint64_t trxreg);
    void (*set_osd)(const char *top, uint32_t top_rgba, float top_alpha, const char *bottom);
    int (*snapshot)(const char *path);
} Pcsx2GsApi;

typedef const Pcsx2GsApi *(*Pcsx2GsGetApiFn)(uint32_t version);
typedef void (*Pcsx2GsGifPathFn)(int path, const uint8_t *data, uint32_t qwc);

namespace pcsx2gs
{
struct InitParams
{
    void *hwnd = nullptr;
    uint32_t width = 0u;
    uint32_t height = 0u;
    // Child-window position relative to the parent client area (Outlook 1: AR-fit
    // presentation rect is centered with letterbox/pillarbox). Internal ABI only.
    int32_t x = 0;
    int32_t y = 0;
    float scale = 1.0f;
    std::string dllPath = "pcsx2gs.dll";
    std::string resources;
    std::string cache;
    uint32_t vsync = 0u;
    uint32_t stretch = 1u;
    std::string options;
};

bool configure(const InitParams &params);
bool initializeConfigured();
void shutdown();
bool active();
bool rawSuppressed();
bool initialized();

class SuppressRawGifTap
{
public:
    SuppressRawGifTap();
    ~SuppressRawGifTap();
};

bool submitGif(GifPathId pathId, const uint8_t *data, uint32_t sizeBytes);
bool vsync(const GSRegisters &gsRegs);
bool reset();
int snapshot(const std::string &path);
bool saveVram(std::vector<uint8_t> &out);
uint32_t readFifo(uint8_t *dst, uint32_t maxBytes);
uint32_t readLocal(uint8_t *dst, uint32_t size, uint64_t bitbltbuf, uint64_t trxpos, uint64_t trxreg);

// I.76 diagnostics (observation only): one-shot GS queue/worker state for the
// wall-watchdog stall dump. queueSize == UINT64_MAX means the adapter mutex was
// unavailable (try-lock failed) at snapshot time; the atomics are still valid.
struct QueueState
{
    uint64_t queueBytes = 0;
    uint64_t queueBytesLimit = 0;
    uint64_t queueSize = 0;
    // Worker phase: 0=none/not started, 1=cv.wait (queue empty), 2=inside process()
    // (adapter call in flight), 3=loop exited.
    uint32_t workerPhase = 0;
    uint32_t workType = 0; // WorkType of the item being processed (0=none)
    uint64_t procSinceUs = 0; // steady_clock us when process() started (0=none)
    uint64_t gifCalls = 0;
    uint64_t gifBytes = 0;
    uint64_t vsyncs = 0;
    uint64_t resets = 0;
    uint64_t dropped = 0;
    bool active = false;
    bool ready = false;
    bool stop = false;
};

bool queueState(QueueState &out);

class Backend final : public GSRasterBackend
{
public:
    void Initialize(uint8_t *vram, uint32_t vramSize) override;
    void Reset() override;

    void Submit(const GSPrimitiveBatch &batch) override;
    void LoadClut(const GSTex0Reg &tex0, const GSTexClutReg &texclut) override;

    void BeginTransfer(const GSTransferCommand &command) override;
    void UploadImage(const uint8_t *data, uint32_t sizeBytes) override;

    void Flush() override;
    void TextureFlush() override;
    void Sync(GSSyncReason reason) override;
    PresentationFrame Present(const GSPresentationRequest &request) override;

    bool ClearFramebuffer(const GSContext &context, uint32_t rgba) override;
    uint32_t ConsumeLocalToHostBytes(uint8_t *dst, uint32_t maxBytes) override;

    uint32_t ReadVram(uint32_t psm, uint32_t base, uint32_t bw, uint32_t x, uint32_t y) const override;
    void WriteVram(uint32_t psm, uint32_t base, uint32_t bw, uint32_t x, uint32_t y, uint32_t value) override;
    void SnapshotVram(std::vector<uint8_t> &out) const override;
    GSTransferSnapshot GetTransferSnapshot() const override;
};
}
