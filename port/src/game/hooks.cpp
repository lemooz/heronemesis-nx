// Title-specific compatibility & feature hooks for Marvel Nemesis: Rise of the Imperfects
// (Original Xbox NTSC-U, default.xbe SHA-1 66481feb81d9a00a63f0d2f0a203a297b712cfb5, XDK 5849).
// Ported from 15Cyber/marvel-nemesis-recomp (MIT).
#include "xdk/hle.h"
#include "xdk/d3d8.h"
#include "common/options.h"
#include "core/log.h"
#include "kernel/memory.h"

#include <atomic>
#include <cmath>
#include <cstring>

// sub_001147D6(HANDLE h) -> cluster size in bytes.
// XAPI's volume cluster-size helper calls IoQueryVolumeInformation (ordinal 76) and reads
// a FATX/GDFX device extension that the HLE kernel does not instantiate. Return the 16 KiB
// FATX cluster size reported by NtQueryVolumeInformationFile.
X86_FUNC(sub_001147D6) {
    (void)base;
    kernel::Return(ctx, 16384, 1);  // stdcall, ret 4
}

// 0x3F7F9E: IDirectSoundBuffer_SetEG(this, DSENVELOPEDESC*), stdcall, ret 8, S_OK.
// Accepted and ignored so console DSOUND code does not dereference host buffer layout.
X86_FUNC(sub_003F7F9E) {
    (void)base;
    kernel::Return(ctx, 0, 2);
}

// 0x3F8052: IDirectSoundBuffer_Pause(this, dwPause), stdcall, ret 8, S_OK.
// Accepted and ignored so console DSOUND code does not dereference host buffer layout.
X86_FUNC(sub_003F8052) {
    (void)base;
    kernel::Return(ctx, 0, 2);
}

// 0x39D5F0: D3DDevice_RunPushBuffer(pushbuffer, fixup), stdcall, ret 8.
// Marvel Nemesis submits world and arena geometry through recorded Xbox push buffers.
X86_FUNC(sub_0039D5F0) {
    (void)base;
    uint32_t pb = kernel::R32(ctx.esp + 4);
    uint32_t fx = kernel::R32(ctx.esp + 8);
    d3d::RunPushBuffer(pb, fx);
    kernel::Return(ctx, 0, 2);
}

// Null NAD entries are accepted by the retail NMS parser (0x93D70-0x93D75),
// but its motion-set destructor calls Release on them without a null check.
X86_EXTERN_FUNC(__imp__sub_0020E840);
X86_FUNC(sub_0020E840) {
    if (!ctx.ecx && kernel::R32(ctx.esp) == 0x00093A6C) {
        static std::atomic<uint32_t> skipped{0};
        const auto count = skipped.fetch_add(1, std::memory_order_relaxed) + 1;
        if (count <= 8 || (count & (count - 1)) == 0) {
            LOGR("motion: skipped null NAD release during motion-set cleanup (total=%u)", count);
        }
        ctx.esp += 4;  // thiscall void(), pop return address
        return;
    }
    __imp__sub_0020E840(ctx, base);
}

// 0x110F60: Native VP6 player state dispatch.
// IDs 0..4 are regional EA logos, ID 5 is the Marvel logo in the XBE table at 0x00489928.
// Setting state 3 -> 5 runs sub_00110860 (native release) and fires the completion callback cleanly.
X86_EXTERN_FUNC(__imp__sub_00110F60);
X86_FUNC(sub_00110F60) {
    uint32_t player = ctx.ecx;
    if (game::Opt().skip_intros && kernel::R32(player + 4) == 3) {
        uint32_t id = kernel::R32(player + 0x18);
        if (id <= 5) {
            kernel::W32(player + 4, 5);
            LOGR("movies: skipped intro logo id=%u via native completion", id);
        }
    }
    __imp__sub_00110F60(ctx, base);
}

// 0x14A80: Object draw distance / LOD gate (caller 0x0002900C, THING_FARZDIST at object+0x17C).
X86_EXTERN_FUNC(__imp__sub_00014A80);
X86_FUNC(sub_00014A80) {
    const uint32_t return_address = kernel::R32(ctx.esp);
    if (return_address != 0x0002900C) {
        __imp__sub_00014A80(ctx, base);
        return;
    }
    const uint32_t object = ctx.ebx;
    __imp__sub_00014A80(ctx, base);
    const uint32_t percent = game::Opt().object_distance;
    if (percent == 100 || percent == 0) return;

    const float range_limit = kernel::G<float>(object + 0x17C);
    double& distance = ctx.st[ctx.top & 7];  // Native cdecl result is x87 ST(0).
    const double original = distance;
    if (std::isfinite(range_limit) && range_limit > 0 && std::isfinite(original) && original >= 0) {
        distance = x87_prec(ctx, original * (100.0 / double(percent)));
    }
}

// Native Marvel Nemesis cheats (scoped strictly to the SHA-1-pinned retail default.xbe).
// UI thread posts unlock/refill requests; guest thread executes them safely inside actor/frame ticks.
namespace {

constexpr uint32_t kPlayers = 0x4F3B40;
constexpr uint32_t kStride = 0xB0;
constexpr uint32_t kCount = 0x4F40C0;
constexpr uint32_t kHealth = 0x32C;
constexpr uint32_t kMaxHealth = 0x330;
constexpr uint32_t kEnergy = 0x334;
constexpr uint32_t kMaxEnergy = 0x338;

std::atomic<uint32_t> g_pending_unlock{0};
std::atomic<uint32_t> g_pending_refill{0};

bool ValidGuestRange(uint32_t p, uint32_t size) {
    if (p < 0x10000 || !size || uint64_t(p) + size > 0x100000000ull) return false;
    for (uint64_t page = p & ~uint64_t(0xFFF); page < uint64_t(p) + size; page += 0x1000) {
        if (!mem::IsCommitted(uint32_t(page))) return false;
    }
    return true;
}

uint32_t PlayerActor(int p) {
    const uint32_t count = kernel::R32(kCount);
    if (p < 0 || p > 1 || count > 8 || uint32_t(p) >= count) return 0;
    const uint32_t record = kPlayers + uint32_t(p) * kStride;
    const uint32_t actor = kernel::R32(record + 0x28);
    if (!ValidGuestRange(actor, 0x408) || kernel::G<uint8_t>(actor + 0x10) != 7 ||
        kernel::R32(actor + 0x30C) != record) {
        return 0;
    }
    return actor;
}

int PlayerSlot(uint32_t actor) {
    for (int p = 0; p < 2; ++p) {
        if (actor && PlayerActor(p) == actor) return p;
    }
    return -1;
}

bool ActorAlive(uint32_t actor) {
    const float life = kernel::G<float>(actor + kHealth);
    return std::isfinite(life) && life > 0.0f && (kernel::R32(actor + 0x314) & 0x100) == 0;
}

void FillActor(uint32_t actor, bool energy) {
    if (!ActorAlive(actor)) return;
    const float maximum = kernel::G<float>(actor + (energy ? kMaxEnergy : kMaxHealth));
    if (!std::isfinite(maximum) || maximum <= 0.0f) return;
    kernel::G<float>(actor + (energy ? kEnergy : kHealth)) = maximum;
    if (!energy) kernel::G<float>(actor + 0x33C) = maximum;
}

bool CheatEnabled(int p, bool energy) {
    const game::Options& o = game::Opt();
    if (p == 0) return energy ? o.p1_inf_energy : o.p1_inf_health;
    if (p == 1) return energy ? o.p2_inf_energy : o.p2_inf_health;
    return false;
}

bool AnyCheatActive() {
    const game::Options& o = game::Opt();
    return o.p1_inf_health || o.p1_inf_energy || o.p2_inf_health || o.p2_inf_energy;
}

void MaintainActor(uint32_t actor, int p) {
    if (p < 0 || !ActorAlive(actor)) return;
    if (CheatEnabled(p, false)) FillActor(actor, false);
    if (CheatEnabled(p, true)) FillActor(actor, true);
}

void ProcessQueuedCheats(X86Context& ctx) {
    const uint32_t u = g_pending_unlock.exchange(0, std::memory_order_acq_rel);
    if (u != 0) {
        const X86Context saved = ctx;
        switch (static_cast<game::cheats::Unlock>(u)) {
            case game::cheats::Unlock::All: kernel::CallGuest(ctx, 0xE3AB0, {}); break;
            case game::cheats::Unlock::Characters: kernel::CallGuest(ctx, 0x2ACF0, {1}); break;
            case game::cheats::Unlock::Arenas: kernel::CallGuest(ctx, 0x2AD10, {1}); break;
            case game::cheats::Unlock::Cards: kernel::CallGuest(ctx, 0xE4740, {1}); break;
            case game::cheats::Unlock::Comics: kernel::CallGuest(ctx, 0xE4760, {1}); break;
            default: break;
        }
        ctx = saved;
        LOGR("cheats: applied native unlock action=%u", u);
    }
    const uint32_t r = g_pending_refill.exchange(0, std::memory_order_acq_rel);
    if (r != 0) {
        for (int p = 0; p < 2; ++p) {
            if (!(r & (1u << p))) continue;
            if (uint32_t actor = PlayerActor(p)) {
                FillActor(actor, false);
                FillActor(actor, true);
                LOGR("cheats: refilled player %d health & energy", p + 1);
            }
        }
    }
}

}  // namespace

namespace game::cheats {
void RequestUnlock(Unlock u) { g_pending_unlock.store(uint32_t(u), std::memory_order_release); }
void RequestRefill(int player) {
    if (player == 0 || player == 1) g_pending_refill.fetch_or(1u << player, std::memory_order_acq_rel);
}
void Tick(X86Context& ctx) { ProcessQueuedCheats(ctx); }
}  // namespace game::cheats

// 0x30510: Actor damage handler — zero out incoming damage when infinite health is active.
X86_EXTERN_FUNC(__imp__sub_00030510);
X86_FUNC(sub_00030510) {
    const int p = AnyCheatActive() ? PlayerSlot(ctx.ecx) : -1;
    const uint32_t argument = ctx.esp + 0x10;
    if (CheatEnabled(p, false) && ActorAlive(ctx.ecx) &&
        std::isfinite(kernel::G<float>(argument)) && kernel::G<float>(argument) > 0.0f) {
        const uint32_t saved = kernel::R32(argument);
        kernel::W32(argument, 0);
        __imp__sub_00030510(ctx, base);
        kernel::W32(argument, saved);
    } else {
        __imp__sub_00030510(ctx, base);
    }
}

// 0x902C0: Actor energy/psi consumption — return success without draining when infinite energy is active.
X86_EXTERN_FUNC(__imp__sub_000902C0);
X86_FUNC(sub_000902C0) {
    const int p = AnyCheatActive() ? PlayerSlot(ctx.ecx) : -1;
    if (CheatEnabled(p, true) && ActorAlive(ctx.ecx)) {
        FillActor(ctx.ecx, true);
        kernel::Return(ctx, 1, 1);
    } else {
        __imp__sub_000902C0(ctx, base);
    }
}

// 0xA35B0: Actor update tick — maintain active cheats and run queued unlock/refill requests on guest thread.
X86_EXTERN_FUNC(__imp__sub_000A35B0);
X86_FUNC(sub_000A35B0) {
    ProcessQueuedCheats(ctx);
    const uint32_t actor = ctx.ecx;
    const int p = AnyCheatActive() ? PlayerSlot(actor) : -1;
    if (p >= 0) MaintainActor(actor, p);
    __imp__sub_000A35B0(ctx, base);
    if (p >= 0 && PlayerActor(p) == actor) MaintainActor(actor, p);
}
