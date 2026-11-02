//  ____  __  __  ____         _____ __  __ _   _
// / ___||  \/  ||___ \       | ____|  \/  | | | |
// \___ \| |\/| |  __) |_____ |  _| | |\/| | | | |
//  ___) | |  | | / __/|_____|| |___| |  | | |_| |
// |____/|_|  |_||_____|      |_____|_|  |_|\___/
//
// A Sega Model 2 arcade emulator.
// Copyright (c) 2025+ Daniel Martin (dmanlfc)
// SPDX-License-Identifier: GPL-3.0-or-later
//
// This header must not be removed. sm2-emu is licensed under the GNU General
// Public License, version 3 or later, with additional terms under section 7 of
// that licence. See LICENSE and NOTICE.
//
#include "render/gl/gl_poly3d_pass.h"

#include "core/log.h"
#include "hw/model2_machine_base.h"
#include "hw/model2_video.h"

#include "shaders/polygon_frag_early_glsl.h"
#include "shaders/polygon_frag_glsl.h"
#include "shaders/polygon_vert_glsl.h"
#include "shaders/texel_decode_comp_glsl.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace sm2::render::gl {
namespace {

constexpr usize kLumaBytes = 0x8000;

}  // namespace

Poly3DPass::~Poly3DPass()
{
    shutdown();
}

bool Poly3DPass::init(u32 render_scale)
{
    m_render_scale = render_scale;
    m_max_anisotropy = 1;
    if (has_gl_extension("GL_EXT_texture_filter_anisotropic")
        || has_gl_extension("GL_ARB_texture_filter_anisotropic"))
        GetIntegerv(0x84ff, &m_max_anisotropy); // GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
    m_frame_geometry.vertices.reserve(1 << 14);
    m_frame_geometry.polygons.reserve(1 << 12);
    m_tone_curve.assign(static_cast<usize>(hw::Model2Video::kToneShades)
                            * hw::Model2Video::kToneComponents,
                        0);

    return create_programs() && create_buffers();
}

void Poly3DPass::shutdown()
{
    clear_filtered();
    for (const auto& [key, sampler] : m_hardware_samplers) { (void)key; DeleteSamplers(1, &sampler); }
    m_hardware_samplers.clear();
    if (m_decoded_texture != 0) {
        DeleteTextures(1, &m_decoded_texture);
        m_decoded_texture = 0;
    }
    if (m_tone_texture != 0) {
        DeleteTextures(1, &m_tone_texture);
        m_tone_texture = 0;
    }
    if (m_polygon_program != 0) {
        DeleteProgram(m_polygon_program);
        m_polygon_program = 0;
    }
    if (m_polygon_program_early != 0) {
        DeleteProgram(m_polygon_program_early);
        m_polygon_program_early = 0;
    }
    if (m_decode_program != 0) {
        DeleteProgram(m_decode_program);
        m_decode_program = 0;
    }
    if (m_vao != 0) {
        DeleteVertexArrays(1, &m_vao);
        m_vao = 0;
    }
    if (m_polygon_push_ubo != 0) {
        DeleteBuffers(1, &m_polygon_push_ubo);
        m_polygon_push_ubo = 0;
    }
    destroy_persistent_buffer(&m_vertex_buffer);
    destroy_persistent_buffer(&m_polygon_buffer);
    destroy_persistent_buffer(&m_geometry_buffer);
    destroy_persistent_buffer(&m_sheets_buffer);
    destroy_persistent_buffer(&m_luma_buffer);
}

void Poly3DPass::abandon_context()
{
    // The old GL names no longer belong to this context; do not delete them.
    m_filtered.clear(); m_filtered_textures.clear(); m_hardware_samplers.clear();
    m_filtered_bytes = 0; m_filtered_generation = 0; m_filtered_quality = 0;
    m_polygon_program = 0;
    m_polygon_program_early = 0;
    m_polygon_push_ubo = 0;
    m_vao = 0;
    m_vertex_buffer = {};
    m_polygon_buffer = {};
    m_geometry_buffer = {};
    m_decode_program = 0;
    m_decoded_texture = 0;
    m_sheets_buffer = {};
    m_tone_texture = 0;
    m_luma_buffer = {};
    m_texture_generation = 0;
    m_table_generation = 0;
    m_vertex_count = 0;
}

bool Poly3DPass::create_programs()
{
    GenVertexArrays(1, &m_vao);

    const std::string vertex_source =
        prepare_gl_source(shaders::kPolygonVertGlsl, active_version_directive());
    const std::string fragment_source =
        prepare_gl_source(shaders::kPolygonFragGlsl, active_version_directive());
    m_polygon_program = compile_program(vertex_source.c_str(), fragment_source.c_str());
    if (m_polygon_program == 0) {
        return false;
    }

    const std::string fragment_source_early = prepare_gl_source(
        shaders::kPolygonFragEarlyGlsl, active_version_directive(),
        "SM2_EARLY_FRAGMENT_TESTS");
    m_polygon_program_early =
        compile_program(vertex_source.c_str(), fragment_source_early.c_str());
    if (m_polygon_program_early == 0) {
        return false;
    }

    // polygon.vert's Push block took binding 4 under SM2_TARGET_GL -- see
    // that shader's own SM2_TARGET_GL comment.
    const u32 polygon_block = GetUniformBlockIndex(m_polygon_program, "Push");
    UniformBlockBinding(m_polygon_program, polygon_block, 4);
    const u32 polygon_block_early = GetUniformBlockIndex(m_polygon_program_early, "Push");
    UniformBlockBinding(m_polygon_program_early, polygon_block_early, 4);
    GenBuffers(1, &m_polygon_push_ubo);
    BindBuffer(GL_UNIFORM_BUFFER, m_polygon_push_ubo);
    // vec2 invRaster + uint renderScale + uint textureQuality = 16 bytes (std140).
    BufferData(GL_UNIFORM_BUFFER, 16, nullptr, GL_DYNAMIC_DRAW);

    const std::string decode_source =
        prepare_gl_source(shaders::kTexelDecodeCompGlsl, active_version_directive());
    m_decode_program = compile_compute_program(decode_source.c_str());
    if (m_decode_program == 0) {
        return false;
    }

    return true;
}

bool Poly3DPass::create_buffers()
{
    m_vertex_buffer =
        create_persistent_buffer(static_cast<usize>(render::kMaxVertices) * sizeof(render::Vertex),
                                 GL_ARRAY_BUFFER);
    m_polygon_buffer = create_persistent_buffer(
        static_cast<usize>(render::kMaxPolygons) * sizeof(render::PolyParams),
        GL_SHADER_STORAGE_BUFFER);
    m_geometry_buffer = create_persistent_buffer(
        static_cast<usize>(render::kMaxPolygons) * sizeof(render::PolyGeom),
        GL_SHADER_STORAGE_BUFFER);
    m_sheets_buffer =
        create_persistent_buffer(static_cast<usize>(kSheetWords) * 2 * sizeof(u32),
                                 GL_SHADER_STORAGE_BUFFER);
    m_luma_buffer = create_persistent_buffer(kLumaBytes, GL_SHADER_STORAGE_BUFFER);

    GenTextures(1, &m_decoded_texture);
    BindTexture(GL_TEXTURE_2D_ARRAY, m_decoded_texture);
    TexStorage3D(GL_TEXTURE_2D_ARRAY, 1, GL_RGBA8UI, static_cast<GLsizei>(kDecodedWidth),
                static_cast<GLsizei>(kDecodedHeight), 2);
    TexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    TexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    m_tone_texture = create_tone_texture(hw::Model2Video::kToneShades,
                                        hw::Model2Video::kToneComponents);

    return m_vertex_buffer.handle != 0 && m_polygon_buffer.handle != 0
        && m_geometry_buffer.handle != 0
        && m_sheets_buffer.handle != 0 && m_luma_buffer.handle != 0
        && m_decoded_texture != 0 && m_tone_texture != 0;
}

void Poly3DPass::refresh_machine_data(const hw::Model2MachineBase& machine,
                                      const hw::Model2Video&       video)
{
    if (m_texture_generation != machine.texture_generation()) {
        // Only the low half of each two-megabyte window is addressable by
        // the texel arithmetic and only that half is ever written, matching
        // render::vk::Poly3DPass::refresh_machine_data() exactly.
        std::vector<u32> words(static_cast<usize>(kSheetWords) * 2, 0);
        for (int sheet = 0; sheet < 2; ++sheet) {
            const std::span<const u32> source = machine.texture_ram(sheet);
            const usize count = std::min<usize>(kSheetWords, source.size());
            std::memcpy(words.data() + static_cast<usize>(sheet) * kSheetWords, source.data(),
                        count * sizeof(u32));
        }
        m_sheets_buffer.write(words.data(), words.size() * sizeof(u32));
        m_texture_generation = machine.texture_generation();
        decode_textures();
    }

    if (m_table_generation == machine.table_generation()) {
        return;
    }
    m_table_generation = machine.table_generation();

    const std::span<const u8> luma = machine.luma_ram();
    m_luma_buffer.write(luma.data(), std::min(kLumaBytes, luma.size()));

    video.build_tone_curve(m_tone_curve);
    BindTexture(GL_TEXTURE_2D, m_tone_texture);
    TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
                 static_cast<GLsizei>(hw::Model2Video::kToneShades),
                 static_cast<GLsizei>(hw::Model2Video::kToneComponents), GL_RGBA,
                 GL_UNSIGNED_BYTE, m_tone_curve.data());
}

void Poly3DPass::decode_textures()
{
    UseProgram(m_decode_program);
    BindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, m_sheets_buffer.handle);
    BindImageTexture(1, m_decoded_texture, 0, GL_TRUE, 0, GL_WRITE_ONLY, GL_RGBA8UI);

    const u32 groups_x = (kDecodedWidth + 15) / 16;
    const u32 groups_y = (kDecodedHeight + 15) / 16;
    DispatchCompute(groups_x, groups_y, 2);

    // The polygon pass's fragment shader samples this image next; its
    // writes must be visible first. GL analogue of the one
    // record_image_barrier() call render::vk::Poly3DPass::decode_textures()
    // issues for the same reason.
    MemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);
}

void Poly3DPass::build(const hw::Model2MachineBase* machine, const hw::Model2Video& video)
{
    if (machine != nullptr) {
        refresh_machine_data(*machine, video);
    }

    m_frame_geometry = render::triangulate(machine, video, &m_capacity_warned);
    if (machine) prepare_filtered(*machine);

    m_vertex_count = static_cast<u32>(m_frame_geometry.vertices.size());
    if (m_vertex_count != 0) {
        m_vertex_buffer.write(m_frame_geometry.vertices.data(),
                              static_cast<usize>(m_vertex_count) * sizeof(render::Vertex));
        m_polygon_buffer.write(m_frame_geometry.polygons.data(),
                               m_frame_geometry.polygons.size() * sizeof(render::PolyParams));
        m_geometry_buffer.write(m_frame_geometry.geometry.data(),
                                m_frame_geometry.geometry.size() * sizeof(render::PolyGeom));
    }
}

void Poly3DPass::clear_filtered()
{
    for (auto& [key, texture] : m_filtered) {
        (void)key;
        if (texture.image) DeleteTextures(1, &texture.image);

    }
    m_filtered.clear(); m_filtered_bytes = 0;
}

void Poly3DPass::prepare_filtered(const hw::Model2MachineBase& machine)
{
    if ((m_texture_quality & kHardwareTextureFilter) && m_max_anisotropy < 2) {
        if (!m_filtered_warned) {
            m_filter_notice = "GPU anisotropic filtering unavailable; using SM2-Emu Shader";
            SM2_WARN("%s", m_filter_notice);
        }
        m_filtered_warned = true; m_texture_quality &= 255u;
    }
    if (m_filtered_generation != machine.texture_generation() || m_filtered_quality != m_texture_quality) {
        clear_filtered(); m_filtered_generation = machine.texture_generation();
        m_filtered_quality = m_texture_quality;
    }
    m_filtered_textures.assign(m_frame_geometry.polygons.size(), {});
    if (!(m_texture_quality & kHardwareTextureFilter)) return;
    for (usize i = 0; i < m_frame_geometry.polygons.size(); ++i) {
        const auto& p = m_frame_geometry.polygons[i];
        if (!(p.flags & kFlagTextured)) continue;
        const auto key = filtered_texture_key(p);
        auto found = m_filtered.find(key);
        if (found == m_filtered.end()) {
            usize bytes = 0;
            for (u32 level = 0; level <= ((p.flags >> kMaxLevelShift) & 15); ++level)
                bytes += usize(p.tex_width >> level) * (p.tex_height >> level) * 4;
            if (m_filtered.size() >= kFilteredTextureCount || m_filtered_bytes + bytes > kFilteredTextureBudget) {
                if (!m_filtered_warned) {
                    m_filter_notice = "GPU texture cache full; remaining textures use SM2-Emu Shader";
                    SM2_WARN("%s", m_filter_notice);
                }
                m_filtered_warned = true; continue;
            }
            const auto data = decode_filtered_texture(p, machine.texture_ram(0), machine.texture_ram(1));
            auto& texture = m_filtered[key];
            ActiveTexture(GL_TEXTURE6);
            GenTextures(1, &texture.image); BindTexture(GL_TEXTURE_2D, texture.image);
            TexStorage2D(GL_TEXTURE_2D, static_cast<GLsizei>(data.mips.size()), GL_RGBA8,
                         static_cast<GLsizei>(p.tex_width), static_cast<GLsizei>(p.tex_height));
            for (usize level = 0; level < data.mips.size(); ++level) {
                const auto& mip = data.mips[level];
                TexSubImage2D(GL_TEXTURE_2D, static_cast<GLint>(level), 0, 0,
                    static_cast<GLsizei>(mip.width), static_cast<GLsizei>(mip.height),
                    GL_RGBA, GL_UNSIGNED_BYTE, data.pixels.data() + mip.offset);
            }
            TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, static_cast<GLint>(data.mips.size() - 1));
            const auto wrap = [](u32 flags, u32 smooth, u32 mirror) {
                return !(flags & smooth) ? GL_CLAMP_TO_EDGE
                    : (flags & mirror) ? GL_MIRRORED_REPEAT : GL_REPEAT;
            };
            const std::array<u32, 3> sampler_key{u32(wrap(p.flags, kFlagWrapX, kFlagMirrorX)),
                u32(wrap(p.flags, kFlagWrapY, kFlagMirrorY)), m_texture_quality & 255u};
            auto sampler = m_hardware_samplers.find(sampler_key);
            if (sampler == m_hardware_samplers.end()) {
                auto& handle = m_hardware_samplers[sampler_key];
                GenSamplers(1, &handle);
                SamplerParameteri(handle, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                SamplerParameteri(handle, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                SamplerParameteri(handle, GL_TEXTURE_WRAP_S, sampler_key[0]);
                SamplerParameteri(handle, GL_TEXTURE_WRAP_T, sampler_key[1]);
                SamplerParameterf(handle, 0x84fe, // GL_TEXTURE_MAX_ANISOTROPY_EXT
                                  float(std::min(m_texture_quality & 255u, u32(m_max_anisotropy))));
                sampler = m_hardware_samplers.find(sampler_key);
            }
            texture.sampler = sampler->second;
            if (!texture.image || !texture.sampler || GetError() != GL_NO_ERROR)
                throw std::runtime_error("Cannot create hardware-filter texture");
            m_filtered_bytes += bytes;
            found = m_filtered.find(key);
        }
        m_filtered_textures[i] = found->second;
    }
}

void Poly3DPass::draw_polygons()
{
    // Runs with the native framebuffer bound and the below-tilemap already in
    // it, between draw_below() and draw_above(); the premultiplied-over blend
    // merges the 3D onto it directly, with no offscreen colour texture to store
    // and re-sample. Only the fill-mask stencil is cleared -- clearing colour
    // would wipe the below-tilemap.
    ClearStencil(0);
    Clear(GL_STENCIL_BUFFER_BIT);

    if (m_vertex_count == 0) {
        return;
    }

    // Matches polygon.{vert,frag}'s shared Push block under std140: invRaster at
    // offset 0, renderScale at offset 8. The frag stage reads renderScale for the
    // native-grid stipple.
    struct PushBlock {
        float inv_raster[2];
        u32   render_scale;
        u32   texture_quality;  ///< 0 = Faithful; low byte = level; bit 8 = hardware
    } push{};
    push.inv_raster[0]   = 1.0F / static_cast<float>(m_width);
    push.inv_raster[1]   = 1.0F / static_cast<float>(kHeight);
    push.render_scale    = m_render_scale;
    push.texture_quality = m_texture_quality;
    BindBuffer(GL_UNIFORM_BUFFER, m_polygon_push_ubo);
    BufferSubData(GL_UNIFORM_BUFFER, 0, static_cast<GLsizeiptr>(sizeof(push)), &push);
    BindBufferBase(GL_UNIFORM_BUFFER, 4, m_polygon_push_ubo);

    // The fill mask: polygons arrive nearest first, and a fragment draws
    // only where nothing has drawn yet, claiming the pixel when it does.
    // Same rule render::vk::Poly3DPass's stencil state expresses, in GL's terms.
    Enable(GL_STENCIL_TEST);
    StencilFunc(GL_EQUAL, 0, 0xff);
    StencilOp(GL_KEEP, GL_KEEP, GL_INCR);
    StencilMask(0xff);

    // Premultiplied over: the shader writes alpha 1 for every non-discarded
    // pixel, so this overwrites where a polygon draws and leaves the
    // below-tilemap where it does not. Matches the Vulkan polygon blend state.
    Enable(GL_BLEND);
    BlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    // Texture units and buffer bindings match polygon.frag's own layout(...)
    // qualifiers exactly: uSheets binding 0, Luma binding 1, uTone binding 2,
    // Polys binding 3. layout(binding=N) on a sampler is honoured by the
    // driver from GLSL 4.20 (GL 4.2 core) onward -- below this project's 4.3
    // floor, so no per-shader glUniform1i call is needed, only binding the
    // right texture to the matching unit.
    ActiveTexture(GL_TEXTURE0);
    BindTexture(GL_TEXTURE_2D_ARRAY, m_decoded_texture);
    ActiveTexture(GL_TEXTURE2);
    BindTexture(GL_TEXTURE_2D, m_tone_texture);
    ActiveTexture(GL_TEXTURE6);
    BindTexture(GL_TEXTURE_2D, m_tone_texture);
    BindSampler(6, 0);
    BindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, m_luma_buffer.handle);
    BindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, m_polygon_buffer.handle);
    BindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, m_geometry_buffer.handle);

    BindVertexArray(m_vao);
    BindBuffer(GL_ARRAY_BUFFER, m_vertex_buffer.handle);
    VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(render::Vertex),
                       reinterpret_cast<void*>(offsetof(render::Vertex, x)));
    VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(render::Vertex),
                       reinterpret_cast<void*>(offsetof(render::Vertex, u)));
    VertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(render::Vertex),
                       reinterpret_cast<void*>(offsetof(render::Vertex, depth)));
    VertexAttribIPointer(3, 1, GL_UNSIGNED_INT, sizeof(render::Vertex),
                        reinterpret_cast<void*>(offsetof(render::Vertex, polygon)));
    EnableVertexAttribArray(0);
    EnableVertexAttribArray(1);
    EnableVertexAttribArray(2);
    EnableVertexAttribArray(3);
    Enable(GL_SCISSOR_TEST);

    // Bindings are global, shared by both programs; only UseProgram switches.
    u32 bound = 0;
    for (const render::Batch& batch : m_frame_geometry.batches) {
        if (batch.vertex_count == 0) {
            continue;
        }
        const u32 wanted = batch.early ? m_polygon_program_early : m_polygon_program;
        if (wanted != bound) {
            UseProgram(wanted);
            bound = wanted;
        }
        // Native-pixel window scaled to the N*native target; identity at N=1.
        const GLint n = static_cast<GLint>(m_render_scale);
        Scissor(batch.scissor.x * n, batch.scissor.y * n,
               static_cast<GLsizei>(batch.scissor.width * m_render_scale),
               static_cast<GLsizei>(batch.scissor.height * m_render_scale));
        if (!(m_texture_quality & kHardwareTextureFilter)) {
            DrawArrays(GL_TRIANGLES, static_cast<GLint>(batch.first_vertex),
                       static_cast<GLsizei>(batch.vertex_count));
        } else {
            u32 first = batch.first_vertex;
            while (first < batch.first_vertex + batch.vertex_count) {
                const u32 poly = m_frame_geometry.vertices[first].polygon;
                const auto texture = m_filtered_textures[poly];
                u32 end = first + 1;
                while (end < batch.first_vertex + batch.vertex_count
                    && m_filtered_textures[m_frame_geometry.vertices[end].polygon].image == texture.image) ++end;
                push.texture_quality = texture.image ? m_texture_quality : (m_texture_quality & 255u);
                BindBuffer(GL_UNIFORM_BUFFER, m_polygon_push_ubo);
                BufferSubData(GL_UNIFORM_BUFFER, 0, static_cast<GLsizeiptr>(sizeof(push)), &push);
                ActiveTexture(GL_TEXTURE6);
                BindTexture(GL_TEXTURE_2D, texture.image ? texture.image : m_tone_texture);
                BindSampler(6, texture.sampler);
                DrawArrays(GL_TRIANGLES, static_cast<GLint>(first), static_cast<GLsizei>(end - first));
                first = end;
            }
        }
    }

    ActiveTexture(GL_TEXTURE6);
    BindSampler(6, 0);
    BindTexture(GL_TEXTURE_2D, 0);
    ActiveTexture(GL_TEXTURE0);
    Disable(GL_SCISSOR_TEST);
    Disable(GL_STENCIL_TEST);
}

}  // namespace sm2::render::gl
