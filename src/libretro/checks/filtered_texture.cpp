// SPDX-License-Identifier: BSD-3-Clause
#include "render/filtered_texture.h"
#include <cstdio>
#include <stdexcept>

using namespace sm2;
int main()
{
    try {
        const auto check = [](bool ok, const char* text) {
            if (!ok) throw std::runtime_error(text);
        };
        // Four distinct local texels in each halfword, and a distinct second
        // sheet. Odd origins must pick physical containers, not global parity.
        std::vector<u32> a(0x40000, 0x56781234), b(0x40000, 0xdef09abc);
        render::PolyParams p{};
        p.tex_width = p.tex_height = 4;
        auto data = render::decode_filtered_texture(p, a, b);
        check(data.pixels[0] == 0x10 && data.pixels[4] == 0x20
            && data.pixels[16] == 0x30 && data.pixels[20] == 0x40,
            "RGBA containers decode all four local texel positions");
        check(data.pixels[8] == 0x50, "Physical address selects the other halfword");
        p.tex_x = 1;
        data = render::decode_filtered_texture(p, a, b);
        check(data.pixels[0] == 0x20 && data.pixels[4] == 0x50,
              "Odd texture origins retain physical channel selection");
        p.tex_x = 1024; p.tex_y = 1;
        data = render::decode_filtered_texture(p, a, b);
        check(data.pixels[0] == 0x30, "Right sheet half folds into the lower physical rows");
        p.tex_x = p.tex_y = 0;
        p.flags = 1u << render::kMaxLevelShift;
        data = render::decode_filtered_texture(p, a, b);
        check(data.mips.size() == 2 && data.mips[1].width == 2
            && data.mips[1].height == 2 && data.mips[1].offset == 64
            && data.pixels[64] == 0x90, "Native mip levels alternate sheets and stop at two texels");
        p.flags |= render::kFlagSheet;
        data = render::decode_filtered_texture(p, a, b);
        check(data.pixels[0] == 0x90 && data.pixels[64] == 0x10,
              "Sheet selection applies independently at every native mip level");
        a.assign(a.size(), 0xffff1234);
        p.flags = render::kFlagTranslucent;
        data = render::decode_filtered_texture(p, a, b);
        check(data.pixels[8] == 0 && data.pixels[9] == 0 && data.pixels[1] == 255,
              "Cutouts store premultiplied intensity and independent coverage");
        p.flags = 0;
        data = render::decode_filtered_texture(p, a, b);
        check(data.pixels[8] == 240 && data.pixels[9] == 255,
              "Intensity fifteen remains opaque on an opaque polygon");
        const auto key = render::filtered_texture_key(p);
        p.colour = 123; p.luma_base = 456; p.tex_lod = 789;
        check(key == render::filtered_texture_key(p), "Colour and tone curves are not baked into the cache");
        p.flags |= render::kFlagWrapX;
        check(key != render::filtered_texture_key(p), "Sampler addressing participates in the cache key");
        std::puts("Filtered texture decoding checks passed");
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Filtered texture check failed: %s\n", e.what()); return 1;
    }
}
