// Marvel Nemesis NX: Native Ultrahand / Status-Monitor-Overlay (SaltyNX / NX-FPS) bridge.
// Publishes live PFPS, rolling FPSavg, per-frame tick timings (FPSticks[10]), frameNumber,
// and active internal render resolution into SaltyNX's shared memory block (MAGIC 0x465053)
// so Ultrahand's Status Monitor Overlay displays real-time FPS, FPS Graph, and Resolution
// even for a standalone deko3d homebrew NRO.
//
// Safe when SaltyNX is not installed: checks the "SaltySD" named port with a short timeout
// and becomes a zero-cost no-op if unavailable.
#include <switch.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>

#include "core/log.h"

namespace salty_fps {

namespace {

struct ResolutionCall {
    uint16_t width;
    uint16_t height;
    uint16_t calls;
};

// Exact packed layout expected by ppkantorski/Status-Monitor-Overlay (Ultrahand) & masagrator/Status-Monitor-Overlay.
struct NxFpsSharedBlock {
    uint32_t MAGIC;
    uint8_t FPS;
    float FPSavg;
    bool pluginActive;
    uint8_t FPSlocked;
    uint8_t FPSmode;
    uint8_t ZeroSync;
    uint8_t patchApplied;
    uint8_t API;
    uint32_t FPSticks[10];
    uint8_t Buffers;
    uint8_t SetBuffers;
    uint8_t ActiveBuffers;
    uint8_t SetActiveBuffers;
    union {
        struct {
            bool handheld : 1;
            bool docked : 1;
            unsigned int reserved : 6;
        } NX_PACKED ds;
        uint8_t general;
    } displaySync;
    ResolutionCall renderCalls[8];
    ResolutionCall viewportCalls[8];
    bool forceOriginalRefreshRate;
    bool dontForce60InDocked;
    bool forceSuspend;
    uint8_t currentRefreshRate;
    float readSpeedPerSecond;
    uint8_t FPSlockedDocked;
    uint64_t frameNumber;
} NX_PACKED;

constexpr uint32_t kNxFpsMagic = 0x465053;  // "FPS\0"
constexpr size_t kShmemSize = 0x1000;

SharedMemory g_shmem{};
bool g_mapped = false;
NxFpsSharedBlock* g_blk = nullptr;
std::atomic<bool> g_ready{false};

uint64_t g_last_tick = 0;
uint64_t g_sec_start = 0;
uint32_t g_sec_frames = 0;
uint32_t g_tick_idx = 0;
uint64_t g_tick_freq = 19200000;

Result SaltyConnect(Handle* out) {
    for (int i = 0; i < 8; i++) {
        if (R_SUCCEEDED(svcConnectToNamedPort(out, "SaltySD"))) return 0;
        svcSleepThread(1000 * 1000);  // 1 ms
    }
    return MAKERESULT(Module_Libnx, 1);
}

void SaltyDisconnect(Handle h) {
    if (h == INVALID_HANDLE) return;
    Service srv{};
    srv.session = h;
    u64 zero = 0;
    serviceDispatchIn(&srv, 0, zero, .in_send_pid = true);
    svcCloseHandle(h);
}

}  // namespace

void Init() {
    if (g_ready.load(std::memory_order_relaxed)) return;
    g_tick_freq = armGetSystemTickFreq();
    if (!g_tick_freq) g_tick_freq = 19200000;

    Handle salty = INVALID_HANDLE;
    if (R_FAILED(SaltyConnect(&salty))) {
        LOGI("salty_fps: SaltyNX not running (Ultrahand Status Monitor FPS bridge inactive)");
        return;
    }

    Service srv{};
    srv.session = salty;

    u64 want_size = sizeof(NxFpsSharedBlock);
    u64 offset = 0;
    Result rc_off = serviceDispatchInOut(&srv, 6, want_size, offset, .in_send_pid = true);

    Handle shm_handle = INVALID_HANDLE;
    Result rc_shm = serviceDispatch(&srv, 7,
                                    .in_send_pid = true,
                                    .out_handle_attrs = {SfOutHandleAttr_HipcCopy},
                                    .out_handles = &shm_handle);

    SaltyDisconnect(salty);

    if (R_FAILED(rc_shm) || shm_handle == INVALID_HANDLE) {
        LOGW("salty_fps: SaltySD_GetSharedMemoryHandle failed (0x%X)", rc_shm);
        return;
    }

    shmemLoadRemote(&g_shmem, shm_handle, kShmemSize, Perm_Rw);
    if (R_FAILED(shmemMap(&g_shmem))) {
        shmemClose(&g_shmem);
        LOGW("salty_fps: shmemMap failed");
        return;
    }
    g_mapped = true;

    auto* base = static_cast<uint8_t*>(shmemGetAddr(&g_shmem));
    // Reuse an existing NX-FPS slot if SaltyNX already created one; otherwise use the free offset.
    NxFpsSharedBlock* found = nullptr;
    for (size_t off = 0; off + sizeof(NxFpsSharedBlock) <= kShmemSize; off += 4) {
        auto* cand = reinterpret_cast<NxFpsSharedBlock*>(base + off);
        if (cand->MAGIC == kNxFpsMagic) {
            found = cand;
            break;
        }
    }
    if (!found) {
        if (R_FAILED(rc_off) || offset + sizeof(NxFpsSharedBlock) > kShmemSize) {
            offset = 0;
        }
        found = reinterpret_cast<NxFpsSharedBlock*>(base + offset);
        std::memset(found, 0, sizeof(NxFpsSharedBlock));
        found->MAGIC = kNxFpsMagic;
    }

    found->pluginActive = true;
    found->API = 3;  // Vulkan/low-level GPU API label in Status Monitor
    found->Buffers = 3;
    found->ActiveBuffers = 3;
    found->FPSlocked = 30;
    found->FPSlockedDocked = 30;
    found->currentRefreshRate = 60;
    uint32_t default_ticks = uint32_t(g_tick_freq / 30);
    for (int i = 0; i < 10; i++) found->FPSticks[i] = default_ticks;

    g_blk = found;
    g_last_tick = armGetSystemTick();
    g_sec_start = g_last_tick;
    g_sec_frames = 0;
    g_tick_idx = 0;
    g_ready.store(true, std::memory_order_release);
    LOGI("salty_fps: connected to SaltyNX shared memory (offset=0x%zX, Ultrahand Status Monitor ready)",
         size_t(reinterpret_cast<uint8_t*>(found) - base));
}

void Tick(uint16_t render_w, uint16_t render_h, uint16_t out_w, uint16_t out_h) {
    if (!g_ready.load(std::memory_order_acquire) || !g_blk) return;

    const uint64_t now = armGetSystemTick();
    const uint64_t dt = (now > g_last_tick) ? (now - g_last_tick) : 1;
    g_last_tick = now;

    // Clamp outlier ticks (e.g. sleep/wake) so the FPS graph stays clean.
    const uint32_t clamped_dt = uint32_t(std::min<uint64_t>(dt, g_tick_freq * 2));
    g_blk->FPSticks[g_tick_idx % 10] = clamped_dt;
    g_tick_idx++;

    uint64_t sum = 0;
    for (int i = 0; i < 10; i++) sum += g_blk->FPSticks[i];
    if (sum > 0) {
        g_blk->FPSavg = float(double(g_tick_freq) * 10.0 / double(sum));
    }

    g_sec_frames++;
    const uint64_t sec_elapsed = now - g_sec_start;
    if (sec_elapsed >= g_tick_freq) {
        uint32_t pfps = uint32_t((uint64_t(g_sec_frames) * g_tick_freq + sec_elapsed / 2) / sec_elapsed);
        g_blk->FPS = uint8_t(std::min<uint32_t>(pfps, 240));
        g_sec_frames = 0;
        g_sec_start = now;
    }

    g_blk->pluginActive = true;
    g_blk->frameNumber++;
    if (render_w && render_h) {
        g_blk->renderCalls[0] = {render_w, render_h, 1};
    }
    if (out_w && out_h) {
        g_blk->viewportCalls[0] = {out_w, out_h, 1};
    }
}

void Exit() {
    g_ready.store(false, std::memory_order_release);
    if (g_blk) {
        g_blk->pluginActive = false;
        g_blk->MAGIC = 0;
        g_blk = nullptr;
    }
    if (g_mapped) {
        shmemClose(&g_shmem);
        g_mapped = false;
    }
}

}  // namespace salty_fps
