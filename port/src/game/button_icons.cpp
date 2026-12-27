// Marvel Nemesis NX: Runtime button prompt icon swapper (A <-> B, X <-> Y).
// Reads the four 32x32 Xbox button sprites ("30"=A, "43"=B, "40"=X, "47"=Y) from the user's
// own disc dump (game/Apt/clash/gamelib/bg_overlay.big) at startup — zero copyrighted art in
// source code — and swaps matching 32x32 BGRA8 textures on GPU upload when swap_ab / swap_xy
// are enabled in the Port Menu.
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <vector>

#include "common/options.h"
#include "core/log.h"

namespace game::buttons {

namespace {

constexpr size_t kIconBytes = 32 * 32 * 4;
std::array<uint8_t, kIconBytes> g_icon[4]{};  // 0=A, 1=B, 2=X, 3=Y
uint64_t g_hash[4]{};
std::atomic<bool> g_ready{false};

uint32_t ReadBE32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}
uint32_t ReadLE32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

uint64_t Fnv64(const uint8_t* data, size_t len) {
    uint64_t h = 14695981039346656037ull;
    for (size_t i = 0; i < len; i++) {
        h ^= data[i];
        h *= 1099511628211ull;
    }
    return h;
}

bool DecodeShpXP8_32x32(const uint8_t* chunk, size_t len, uint8_t* out_bgra) {
    if (len < 0x20 || chunk[0] != 0x7B) return false;
    uint32_t next_off = ReadLE32(chunk + 4);
    uint32_t px_off = ReadLE32(chunk + 8);
    uint32_t px_sz = ReadLE32(chunk + 12);
    uint32_t w = ReadLE32(chunk + 24);
    uint32_t h = ReadLE32(chunk + 28);
    if (w != 32 || h != 32 || px_off + px_sz > len || px_sz < 1024) return false;

    uint8_t pal[256][4];
    for (int i = 0; i < 256; i++) {
        pal[i][0] = pal[i][1] = pal[i][2] = uint8_t(i);
        pal[i][3] = 255;
    }
    if (next_off && next_off + 0x20 < len) {
        uint32_t p_off = next_off + ReadLE32(chunk + next_off + 8);
        uint32_t p_sz = ReadLE32(chunk + next_off + 12);
        if (p_off + p_sz <= len) {
            uint32_t n = std::min<uint32_t>(256, p_sz / 4);
            for (uint32_t i = 0; i < n; i++) {
                // ShpX Xbox CLUT is already BGRA8 in memory.
                std::memcpy(pal[i], chunk + p_off + i * 4, 4);
            }
        }
    }

    const uint8_t* src = chunk + px_off;
    for (uint32_t y = 0; y < 32; y++) {
        for (uint32_t x = 0; x < 32; x++) {
            uint32_t idx = 0, bx = x, by = y, bit = 1;
            for (int k = 0; k < 5; k++) {
                if (bx & 1) idx |= bit;
                bx >>= 1;
                bit <<= 1;
                if (by & 1) idx |= bit;
                by >>= 1;
                bit <<= 1;
            }
            uint8_t c = src[idx];
            std::memcpy(out_bgra + (y * 32 + x) * 4, pal[c], 4);
        }
    }
    return true;
}

}  // namespace

void Init(const std::filesystem::path& game_dir) {
    if (g_ready.load(std::memory_order_relaxed)) return;
    std::filesystem::path big_path = game_dir / "Apt" / "clash" / "gamelib" / "bg_overlay.big";
    FILE* f = std::fopen(big_path.string().c_str(), "rb");
    if (!f) {
        LOGI("buttons: %s not found, visual button icon swap disabled", big_path.string().c_str());
        return;
    }
    std::fseek(f, 0, SEEK_END);
    long fsz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (fsz <= 16 || fsz > 2 * 1024 * 1024) {
        std::fclose(f);
        return;
    }
    std::vector<uint8_t> big(static_cast<size_t>(fsz));
    bool read_ok = std::fread(big.data(), 1, big.size(), f) == big.size();
    std::fclose(f);
    if (!read_ok || (std::memcmp(big.data(), "BIGF", 4) != 0 && std::memcmp(big.data(), "BIG4", 4) != 0)) return;

    uint32_t count = ReadBE32(big.data() + 8);
    size_t pos = 16;
    const uint8_t* xsh = nullptr;
    size_t xsh_sz = 0;
    for (uint32_t i = 0; i < count && pos + 8 <= big.size(); i++) {
        uint32_t off = ReadBE32(big.data() + pos);
        uint32_t sz = ReadBE32(big.data() + pos + 4);
        pos += 8;
        const char* name = reinterpret_cast<const char*>(big.data() + pos);
        size_t nlen = strnlen(name, big.size() - pos);
        pos += nlen + 1;
        if (nlen >= 4 && std::memcmp(name + nlen - 4, ".xsh", 4) == 0 && off + sz <= big.size()) {
            xsh = big.data() + off;
            xsh_sz = sz;
            break;
        }
    }
    if (!xsh || xsh_sz < 16 || std::memcmp(xsh, "ShpX", 4) != 0) return;

    uint32_t scnt = ReadBE32(xsh + 8);
    size_t sp = 16;
    bool got[4] = {false, false, false, false};
    constexpr const char* kNames[4] = {"30", "43", "40", "47"};  // Xbox A, B, X, Y in bg_overlay.xsh
    for (uint32_t i = 0; i < scnt && sp + 8 <= xsh_sz; i++) {
        uint32_t off = ReadBE32(xsh + sp);
        uint32_t sz = ReadBE32(xsh + sp + 4);
        sp += 8;
        const char* sname = reinterpret_cast<const char*>(xsh + sp);
        size_t slen = strnlen(sname, xsh_sz - sp);
        sp += slen + 1;
        if (off + sz > xsh_sz) continue;
        for (int b = 0; b < 4; b++) {
            if (std::strcmp(sname, kNames[b]) == 0 && DecodeShpXP8_32x32(xsh + off, sz, g_icon[b].data())) {
                g_hash[b] = Fnv64(g_icon[b].data(), kIconBytes);
                got[b] = true;
            }
        }
    }

    if (got[0] && got[1] && got[2] && got[3]) {
        g_ready.store(true, std::memory_order_release);
        LOGI("buttons: loaded A/B/X/Y prompt icons for live visual swap (A=%016llX B=%016llX X=%016llX Y=%016llX)",
             (unsigned long long)g_hash[0], (unsigned long long)g_hash[1],
             (unsigned long long)g_hash[2], (unsigned long long)g_hash[3]);
    }
}

void MaybeSwapIcon(uint8_t* bgra32x32) {
    const game::Options& o = game::Opt();
    if ((!o.swap_ab && !o.swap_xy) || !g_ready.load(std::memory_order_acquire)) return;
    const uint64_t h = Fnv64(bgra32x32, kIconBytes);
    if (o.swap_ab) {
        if (h == g_hash[0]) {
            std::memcpy(bgra32x32, g_icon[1].data(), kIconBytes);
            return;
        }
        if (h == g_hash[1]) {
            std::memcpy(bgra32x32, g_icon[0].data(), kIconBytes);
            return;
        }
    }
    if (o.swap_xy) {
        if (h == g_hash[2]) {
            std::memcpy(bgra32x32, g_icon[3].data(), kIconBytes);
            return;
        }
        if (h == g_hash[3]) {
            std::memcpy(bgra32x32, g_icon[2].data(), kIconBytes);
            return;
        }
    }
}

}  // namespace game::buttons
