# Hardware Anisotropic Filtering — 2026-10-21

## Scope And User Interface

The user approved a selectable native GPU anisotropic path after reviewing
RPCS3's Vulkan sampler implementation. This uses the same GPU facility, not
RPCS3 code or an assertion of identical output across different machines.

In Video, immediately after **3D Texture Filtering**:

- **Anisotropic Filtering Method** (`sm2_texture_filter_method`)
  - `sm2`: **SM2-Emu Shader** — default, preserving existing selections/output.
  - `hardware`: **GPU Hardware**.

The existing Faithful / Anisotropic 2x, 4x, 8x, 16x choices retain their stored
values. Faithful ignores the method. The new option remains visible for every
game and is a no-op with Software rendering. Changes apply on return to gameplay,
without a machine reset or content reload. Registration covers modern and legacy
Core Options through the existing registration adapter.

## Implementation

Model 2 stores four-bit intensity rather than RGB textures. A GPU sampler cannot
filter the packed integer sheets directly. `render/filtered_texture.h` therefore
resolves each referenced native texture and its original mip chain into an
independent RGBA8 UNORM image. It reproduces the physical halfword/channel
addressing, folded sheet layout and alternating sheets at successive mip levels.
It does not generate replacement mipmaps or bake polygon colour/tone curves.

The native sampler uses linear minification/magnification, linear mip blending,
anisotropy capped by the requested 2x–16x level and the device limit, and
`textureGrad` with screen-space derivatives. This intentionally replaces the
shader path's depth-based LOD selection. GPU-vendor filtering is implementation
dependent; the two methods are not expected to be pixel equivalent.

Wrapping/mirroring is handled per texture; non-smooth repeat seams clamp the
filter footprint. Translucent textures carry premultiplied intensity and
coverage, which are separated after filtering to avoid bright cutout fringes.
The native alpha test, checkerboard stipple, microtexture overlay, tone curve,
lighting and colour translation stages remain in place.

Both Vulkan and OpenGL/GLES use the shared decode helper. The Vulkan adapter
negotiates optional `samplerAnisotropy` support without raising the renderer's
minimum feature requirements. Standalone Vulkan enables the same optional
feature. OpenGL checks the ARB/EXT anisotropic-filter extension.

Caches are bounded to 2,048 images and 64 MiB of decoded texel payload per Vulkan
flight slot (plus staging), or one cache for OpenGL. Up to 36 samplers are shared
by addressing mode and anisotropic level, avoiding a per-texture sampler
allocation limit. Each Vulkan slot owns its resources and descriptors until its
fence is complete. Texture-generation changes and method/level changes invalidate
presentation caches. Context destruction/loss and Save State restoration rebuild
from machine memory; no cache data enters Save States or NVRAM.

Unsupported anisotropy falls back to SM2-Emu Shader. Cache exhaustion falls back
for textures that do not fit. Both produce a bounded log/RetroArch notification.
Hardware filtering retains native draw/scissor/stencil order, splitting draws
only when the sampled texture changes. The original path retains its batching.

## Evidence

Artifacts are under `build-libretro-gpu/validation/hardware-anisotropic-20261021/`.

- Decoding checks: channel parity, physical halfwords, odd origins, folded sheet,
  original mip addressing, sheet alternation, transparent/opaque intensity and
  cache-key independence from polygon colour/lighting.
- Option checks: exact approved labels, order, preserved default, all four levels,
  unknown-method fallback, and Faithful ignoring the method.
- Input, Save RAM, networking, rumble, audio, balance and timing checks pass.
- macOS Libretro ABI/export/dependency checks pass; standalone also compiles.
- Daytona, Vulkan/MoltenVK, 1,800 frames at 2x: SM2-Emu Shader 16x and Faithful
  match the prior baseline pixel/PCM/NVRAM hashes exactly. Hardware 16x changes
  the image while preserving PCM/NVRAM in the matched uninterrupted runs.
- A live shader-to-hardware switch matches a static hardware run exactly.
- Hardware context recreation and Save State continuation pass on Daytona and
  VF2, with restored image/PCM comparisons. No Save State format change.
- RetroArch 1.22.2 on macOS, Daytona, Vulkan 2x / Hardware 16x: 2,300 frames,
  active race screenshot inspected, non-silent PCM, valid SRAM and clean exit.

- OpenGL 4.3/EGL/Mesa llvmpipe, Linux amd64 under Rosetta: four native-resolution
  frames of a loaded Daytona scene pass for both methods. Hardware changes the
  image with identical PCM/NVRAM. Unannounced context loss at frame two rebuilds
  the exact static-run image/PCM/NVRAM. This verifies the OpenGL API path using a
  software implementation, not physical Linux GPU performance or gameplay.
- The initial 1,800-frame / 2x Mesa run was stopped because rendering through the
  software renderer under CPU emulation was unnecessarily slow; its incomplete
  directory is excluded. ROM and state transfer used only ephemeral container
  `/tmp`, not the reusable build volume/image.
- Final RetroArch candidate hash: `aee1655d8e13ee5f9af04a3272cdac80ea817052e78f53d61fa707f367a06a26`. The final run records that hash,
  2,300 frames, an active race, valid SRAM, non-silent audio and exit 0.

Installed the verified macOS core at `/Users/andrea/Library/Application Support/RetroArch/cores/sm2_libretro.dylib` with matching SHA-256
`aee1655d8e13ee5f9af04a3272cdac80ea817052e78f53d61fa707f367a06a26`. No binary backup/development copy was created; user configuration
and saves were not changed. No commit, push or release was performed.
These checks do not qualify every game, Windows/Android driver, physical
controller or audible fidelity. No release or publication is implied.

## Reference

RPCS3's Vulkan sampler at revision
`8dc93f2e0d07ef94f2cb9e8de699f0c0941a6ef3` configures native sampler anisotropy:
https://github.com/RPCS3/rpcs3/blob/8dc93f2e0d07ef94f2cb9e8de699f0c0941a6ef3/rpcs3/Emu/RSX/VK/vkutils/sampler.cpp

Vulkan sampler constraints, feature enablement and device anisotropy limit:
https://docs.vulkan.org/refpages/latest/refpages/source/VkSamplerCreateInfo.html

## Crosshair Label Correction

A broad label replacement also changed the unrelated Crosshair Style choice to
SM2-Emu Shader. Restored its existing **SM2-Emu** label with a scoped edit and
added that exact label to the existing registration checks. The anisotropic
method retains **SM2-Emu Shader / GPU Hardware**. No stored value, default or
rendering behavior changed. Option and ABI checks pass; the normal installed
core now has SHA-256 `54f81dce44ffdfe6629017ebe96cded5e3db7fe335681ea50c99f8cc4c660d9c`. No binary backup was created.
