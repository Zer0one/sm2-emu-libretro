// SPDX-License-Identifier: BSD-3-Clause
#pragma once
#include "libretro.h"
#include "crosshair.h"
#include "timing_overlay.h"
#include <memory>
namespace sm2::hw { class Model2MachineBase; }
namespace sm2::libretro {
// Requests a frontend-owned Vulkan context: 1.3 features or their KHR/EXT equivalents.
bool request_vulkan(retro_environment_t env, retro_hw_context_reset_t reset,
                    retro_hw_context_reset_t destroy, retro_log_printf_t log);
class VulkanRenderer {
public:
    VulkanRenderer();
    ~VulkanRenderer();
    const char* take_filter_notice();
    unsigned init(retro_environment_t env, unsigned scale, retro_log_printf_t log);
    void render(hw::Model2MachineBase& machine, retro_video_refresh_t video,
                const CrosshairState& crosshairs, const TimingOverlayData& timing,
                double frames_per_second, unsigned texture_quality,
                unsigned upscale_2d, unsigned columns = 0, unsigned wide_background = 0);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
// Requests either OpenGL 4.3 core or OpenGL ES 3.1 from the frontend.
bool request_opengl(retro_environment_t env, retro_hw_context_reset_t reset,
                    retro_hw_context_reset_t destroy, bool es,
                    retro_log_printf_t log);
class OpenGlRenderer {
public:
    OpenGlRenderer();
    ~OpenGlRenderer();
    const char* take_filter_notice();
    unsigned init(unsigned scale, bool es, retro_log_printf_t log);
    void abandon_context();
    void render(hw::Model2MachineBase& machine, retro_video_refresh_t video,
                const CrosshairState& crosshairs, const TimingOverlayData& timing,
                double frames_per_second, unsigned texture_quality,
                unsigned upscale_2d, unsigned columns = 0, unsigned wide_background = 0);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
