// Marvel Nemesis NX: Runtime button prompt icon swapper (A <-> B, X <-> Y) + Switch-style L/R/ZR icons.
// - Reads the four 32x32 Xbox face button sprites ("30"=A, "43"=B, "40"=X, "47"=Y) from the user's
//   own disc dump (game/Apt/clash/gamelib/bg_overlay.big) at startup — zero copyrighted art in
//   source code — and swaps matching 32x32 BGRA8 textures on GPU upload when swap_ab / swap_xy are on.
// - Procedurally renders crisp Nintendo Switch-style L, R, and ZR shoulder/trigger button icons
//   (both 32x32 HUD Rage trigger and 32x32 / 64x64 menu shoulder icons) and replaces the Xbox/PS2
//   R/L textures on GPU upload.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <vector>

#include "common/options.h"
#include "core/log.h"

namespace game::buttons {

namespace {

constexpr size_t kIcon32Bytes = 32 * 32 * 4;
constexpr size_t kIcon64Bytes = 64 * 64 * 4;

std::array<uint8_t, kIcon32Bytes> g_icon[4]{};  // 0=A, 1=B, 2=X, 3=Y
uint64_t g_hash[4]{};
std::atomic<bool> g_face_ready{false};

// Pre-rendered Switch-style shoulder/trigger icons (BGRA8):
// [0]=32x32 ZR dark (HUD Rage), [1]=32x32 ZR red glow (HUD Rage active),
// [2]=32x32 L bumper, [3]=32x32 R bumper
std::array<uint8_t, kIcon32Bytes> g_sw32[4]{};
// [0]=64x64 L bumper, [1]=64x64 R bumper
std::array<uint8_t, kIcon64Bytes> g_sw64[2]{};
std::atomic<bool> g_sw_ready{false};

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

// 5x7 crisp bitmap glyphs for 'L', 'R', 'Z'
constexpr uint8_t kGlyphL[7] = {0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111};
constexpr uint8_t kGlyphR[7] = {0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001};
constexpr uint8_t kGlyphZ[7] = {0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111};

void BlendPx(uint8_t* dst, uint8_t r, uint8_t g, uint8_t b, float a) {
    if (a <= 0.0f) return;
    a = std::clamp(a, 0.0f, 1.0f);
    float da = dst[3] / 255.0f;
    float oa = a + da * (1.0f - a);
    if (oa <= 0.0001f) return;
    auto mix = [&](float src_c, float dst_c) -> uint8_t {
        return uint8_t(std::clamp((src_c * a + dst_c * da * (1.0f - a)) / oa, 0.0f, 255.0f));
    };
    dst[0] = mix(float(b), float(dst[0]));
    dst[1] = mix(float(g), float(dst[1]));
    dst[2] = mix(float(r), float(dst[2]));
    dst[3] = uint8_t(std::clamp(oa * 255.0f, 0.0f, 255.0f));
}

void DrawGlyph(uint8_t* bgra, int w, int h, const uint8_t glyph[7], int ox, int oy, int scale,
               uint8_t r, uint8_t g, uint8_t b) {
    for (int gy = 0; gy < 7; gy++) {
        for (int gx = 0; gx < 5; gx++) {
            if (!(glyph[gy] & (1 << (4 - gx)))) continue;
            for (int sy = 0; sy < scale; sy++) {
                for (int sx = 0; sx < scale; sx++) {
                    int px = ox + gx * scale + sx;
                    int py = oy + gy * scale + sy;
                    if (px >= 0 && px < w && py >= 0 && py < h) {
                        BlendPx(bgra + (py * w + px) * 4, r, g, b, 1.0f);
                    }
                }
            }
        }
    }
}

// Signed distance to a rounded box with asymmetric top corner radii (Switch L/R bumper & ZL/ZR trigger shape).
float SdSwitchShape(float x, float y, float hw, float hh, float r_tl, float r_tr, float r_bl, float r_br) {
    float r = (y < 0.0f) ? (x < 0.0f ? r_tl : r_tr) : (x < 0.0f ? r_bl : r_br);
    float qx = std::fabs(x) - hw + r;
    float qy = std::fabs(y) - hh + r;
    return std::min(std::max(qx, qy), 0.0f) + std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) - r;
}

// Renders a crisp Nintendo Switch-style L / R shoulder bumper or ZR trigger icon into BGRA8.
void RenderSwitchButton(uint8_t* bgra, int w, int h, bool is_right, bool is_z, bool red_glow) {
    std::memset(bgra, 0, size_t(w) * h * 4);
    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float s = float(w) / 32.0f;

    // Switch L/R bumper is wider with a strongly curved outer-top shoulder; ZR/ZL is taller with gentle rounded top.
    const float hw = (is_z ? 12.5f : 13.5f) * s;
    const float hh = (is_z ? 10.0f : 8.5f) * s;
    const float outer_top = (is_z ? 5.5f : 8.0f) * s;
    const float inner_top = (is_z ? 3.5f : 3.0f) * s;
    const float bot_r = 2.8f * s;

    const float r_tl = is_right ? inner_top : outer_top;
    const float r_tr = is_right ? outer_top : inner_top;
    const float border_w = 1.4f * s;

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            float dx = (x + 0.5f) - cx;
            float dy = (y + 0.5f) - cy;
            float d = SdSwitchShape(dx, dy, hw, hh, r_tl, r_tr, bot_r, bot_r);
            uint8_t* dst = bgra + (y * w + x) * 4;

            // Soft drop shadow / outer rim
            if (d < 1.5f * s) {
                float outer_a = std::clamp((1.2f * s - d) / (1.5f * s), 0.0f, 1.0f);
                if (red_glow) {
                    BlendPx(dst, 255, 70, 35, outer_a * 0.85f);
                } else {
                    BlendPx(dst, 0, 0, 0, outer_a * 0.75f);
                }
            }
            // Crisp Switch white/silver border
            if (d < 0.5f) {
                float shape_a = std::clamp(0.5f - d, 0.0f, 1.0f);
                float t = std::clamp((dy + hh) / (2.0f * hh), 0.0f, 1.0f);
                if (d > -border_w) {
                    if (red_glow) BlendPx(dst, 255, 225, 210, shape_a);
                    else BlendPx(dst, 235, 240, 245, shape_a);
                } else {
                    // Subtle vertical Switch button body gradient
                    if (red_glow) {
                        uint8_t r = uint8_t(225 - t * 55);
                        uint8_t g = uint8_t(45 - t * 20);
                        uint8_t b = uint8_t(30 - t * 15);
                        BlendPx(dst, r, g, b, shape_a);
                    } else {
                        uint8_t r = uint8_t(62 - t * 28);
                        uint8_t g = uint8_t(66 - t * 30);
                        uint8_t b = uint8_t(74 - t * 32);
                        BlendPx(dst, r, g, b, shape_a);
                    }
                }
            }
        }
    }

    // Crisp white bold label centered inside the Switch button
    if (is_z) {
        int scale = std::max(1, int(std::lround(1.5f * s)));
        int gw = 5 * scale;
        int gap = std::max(1, int(std::lround(1.5f * s)));
        int total_w = gw * 2 + gap;
        int total_h = 7 * scale;
        int ox = (w - total_w) / 2;
        int oy = (h - total_h) / 2 + 1;
        DrawGlyph(bgra, w, h, kGlyphZ, ox, oy, scale, 255, 255, 255);
        DrawGlyph(bgra, w, h, is_right ? kGlyphR : kGlyphL, ox + gw + gap, oy, scale, 255, 255, 255);
    } else {
        int scale = std::max(1, int(std::lround(1.6f * s)));
        int gw = 5 * scale;
        int gh = 7 * scale;
        int ox = (w - gw) / 2;
        int oy = (h - gh) / 2 + 1;
        DrawGlyph(bgra, w, h, is_right ? kGlyphR : kGlyphL, ox, oy, scale, 255, 255, 255);
    }
}

void InitSwitchShoulderIcons() {
    if (g_sw_ready.load(std::memory_order_relaxed)) return;
    RenderSwitchButton(g_sw32[0].data(), 32, 32, true, true, false);   // ZR dark (HUD Rage)
    RenderSwitchButton(g_sw32[1].data(), 32, 32, true, true, true);    // ZR red glow (HUD Rage active)
    RenderSwitchButton(g_sw32[2].data(), 32, 32, false, false, false); // L bumper (32x32)
    RenderSwitchButton(g_sw32[3].data(), 32, 32, true, false, false);  // R bumper (32x32)
    RenderSwitchButton(g_sw64[0].data(), 64, 64, false, false, false); // L bumper (64x64)
    RenderSwitchButton(g_sw64[1].data(), 64, 64, true, false, false);  // R bumper (64x64)
    g_sw_ready.store(true, std::memory_order_release);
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
    InitSwitchShoulderIcons();
    if (g_face_ready.load(std::memory_order_relaxed)) return;

    std::filesystem::path big_path = game_dir / "Apt" / "clash" / "gamelib" / "bg_overlay.big";
    FILE* f = std::fopen(big_path.string().c_str(), "rb");
    if (!f) {
        LOGI("buttons: %s not found, face button icon swap disabled", big_path.string().c_str());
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
                g_hash[b] = Fnv64(g_icon[b].data(), kIcon32Bytes);
                got[b] = true;
            }
        }
    }

    if (got[0] && got[1] && got[2] && got[3]) {
        g_face_ready.store(true, std::memory_order_release);
        LOGI("buttons: Switch L/R/ZR icons + A/B/X/Y swap ready (A=%016llX B=%016llX X=%016llX Y=%016llX)",
             (unsigned long long)g_hash[0], (unsigned long long)g_hash[1],
             (unsigned long long)g_hash[2], (unsigned long long)g_hash[3]);
    }
}

void MaybeSwapIcon(uint8_t* bgra, uint32_t w, uint32_t h) {
    if (w == 32 && h == 32) {
        const uint64_t h32 = Fnv64(bgra, kIcon32Bytes);

        // 1. Always replace Xbox/PS2 R/L shoulder & HUD Rage trigger icons with Switch-style L / R / ZR icons.
        if (g_sw_ready.load(std::memory_order_acquire)) {
            switch (h32) {
                case 0xC135AE9F7944908Bull:  // HUD tex_rageButton_1 (ENG/GER)
                case 0xFDDBB9F424552463ull:  // HUD tex_rageButton_1 (FRA)
                case 0x126E951C06FCE1ACull:  // HUD tex_rageButton_1 (ITA)
                    std::memcpy(bgra, g_sw32[0].data(), kIcon32Bytes);
                    return;
                case 0x1A55234A4353E4A0ull:  // HUD tex_rageButton_2 (ENG/GER, glowing)
                case 0x52228B1F22DDDE90ull:  // HUD tex_rageButton_2 (FRA, glowing)
                case 0x4B61239ABCA3A22Aull:  // HUD tex_rageButton_2 (ITA, glowing)
                    std::memcpy(bgra, g_sw32[1].data(), kIcon32Bytes);
                    return;
                case 0x92661C0D4EEAAD8Aull:  // clashControllerMap L1 (32x32)
                    std::memcpy(bgra, g_sw32[2].data(), kIcon32Bytes);
                    return;
                case 0x25352979084EADF5ull:  // clashControllerMap R1 (32x32)
                    std::memcpy(bgra, g_sw32[3].data(), kIcon32Bytes);
                    return;
                default:
                    break;
            }
        }

        // 2. Live A <-> B and X <-> Y face button prompt swapping when enabled in Port Menu.
        const game::Options& o = game::Opt();
        if ((!o.swap_ab && !o.swap_xy) || !g_face_ready.load(std::memory_order_acquire)) return;
        if (o.swap_ab) {
            if (h32 == g_hash[0]) {
                std::memcpy(bgra, g_icon[1].data(), kIcon32Bytes);
                return;
            }
            if (h32 == g_hash[1]) {
                std::memcpy(bgra, g_icon[0].data(), kIcon32Bytes);
                return;
            }
        }
        if (o.swap_xy) {
            if (h32 == g_hash[2]) {
                std::memcpy(bgra, g_icon[3].data(), kIcon32Bytes);
                return;
            }
            if (h32 == g_hash[3]) {
                std::memcpy(bgra, g_icon[2].data(), kIcon32Bytes);
                return;
            }
        }
        return;
    }

    if (w == 64 && h == 64 && g_sw_ready.load(std::memory_order_acquire)) {
        const uint64_t h64 = Fnv64(bgra, kIcon64Bytes);
        if (h64 == 0xF6AB89D5223B4869ull) {  // clashControllerMap / demoController L (64x64)
            std::memcpy(bgra, g_sw64[0].data(), kIcon64Bytes);
            return;
        }
        if (h64 == 0x3C75EBF60C7A8CAAull) {  // clashControllerMap / demoController R (64x64)
            std::memcpy(bgra, g_sw64[1].data(), kIcon64Bytes);
            return;
        }
    }
}

}  // namespace game::buttons
