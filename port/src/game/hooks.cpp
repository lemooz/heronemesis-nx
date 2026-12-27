// Title-specific compatibility hooks for Marvel Nemesis: Rise of the Imperfects
// (Original Xbox NTSC-U, default.xbe SHA-1 66481feb81d9a00a63f0d2f0a203a297b712cfb5, XDK 5849).
// Ported from 15Cyber/marvel-nemesis-recomp (MIT).
#include "xdk/hle.h"
#include "xdk/d3d8.h"
#include "core/log.h"
#include "kernel/memory.h"

#include <atomic>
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
