// SPDX-License-Identifier: GPL-3.0-or-later AND BSD-3-Clause
#pragma once

#include "render/geometry.h"
#include <array>
#include <span>
#include <vector>

namespace sm2::render {
// Presentation-only decoding for a native GPU sampler. Keep intensity separate
// from the polygon's tone curve/colour, which must still be applied afterwards.
// Addressing follows polygon.frag / MAME's Model 2 texture layout (R. Belmont,
// Olivier Galibert, ElSemi, Angelo Salese, Matthew Daniels).
constexpr u32 kHardwareTextureFilter = 0x100;
constexpr usize kFilteredTextureBudget = 64 * 1024 * 1024;
constexpr u32 kFilteredTextureCount = 2048;
using FilteredTextureKey = std::array<u32, 5>;
inline FilteredTextureKey filtered_texture_key(const PolyParams& p)
{
    return {p.tex_x, p.tex_y, p.tex_width, p.tex_height,
            p.flags & (kFlagSheet | kFlagTranslucent | kFlagWrapX | kFlagWrapY
                       | kFlagMirrorX | kFlagMirrorY | (15u << kMaxLevelShift))};
}
struct FilteredMip { u32 width, height; usize offset; };
struct FilteredTexture {
    std::vector<u8> pixels;
    std::vector<FilteredMip> mips;
};
inline FilteredTexture decode_filtered_texture(const PolyParams& p,
    std::span<const u32> sheet0, std::span<const u32> sheet1)
{
    FilteredTexture out;
    const u32 max_level = (p.flags >> kMaxLevelShift) & 15;
    for (u32 level = 0; level <= max_level; ++level) {
        const u32 w = p.tex_width >> level, h = p.tex_height >> level;
        if (!w || !h) break;
        const u32 bx = ((p.tex_x - 2048u) >> level) & 2047u;
        const u32 by = ((p.tex_y - 1024u) >> level) & 1023u;
        const auto sheet = (((p.flags & kFlagSheet) != 0) ^ ((level & 1) != 0))
            ? sheet1 : sheet0;
        const usize start = out.pixels.size();
        out.mips.push_back({w, h, start});
        out.pixels.resize(start + usize(w) * h * 4);
        for (u32 y = 0; y < h; ++y) for (u32 x = 0; x < w; ++x) {
            u32 px = bx + x, py = by + y;
            if (px >= 1024) { px -= 1024; py ^= 1024; }
            const u32 address = (py >> 1) * 512 + (px >> 1);
            const u32 word = address / 2 < sheet.size() ? sheet[address / 2] : 0;
            const u32 half = word >> ((address & 1) * 16);
            const u32 byte = half >> ((py & 1) ? 0 : 8);
            const u32 nibble = (byte >> ((px & 1) ? 0 : 4)) & 15;
            const bool transparent = (p.flags & kFlagTranslucent) && nibble == 15;
            const usize at = start + (usize(y) * w + x) * 4;
            // Premultiplied intensity/coverage prevents transparent texels
            // introducing a bright fringe when the GPU filters the cutout.
            out.pixels[at] = transparent ? 0 : u8(nibble * 16);
            out.pixels[at + 1] = transparent ? 0 : 255;
            out.pixels[at + 2] = 0;
            out.pixels[at + 3] = 255;
        }
    }
    return out;
}
} // namespace sm2::render
