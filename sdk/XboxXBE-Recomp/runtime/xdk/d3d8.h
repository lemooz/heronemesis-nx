#pragma once
#include <mutex>

#include "gpu/state.h"

namespace d3d {

gpu::State& State();
std::recursive_mutex& Lock();

// Recorded geometry using the streams, textures and shaders already bound by the title.
void RunPushBuffer(uint32_t push_buffer, uint32_t fixup);
void LogPushBufferStats(const char* context);

}  // namespace d3d
