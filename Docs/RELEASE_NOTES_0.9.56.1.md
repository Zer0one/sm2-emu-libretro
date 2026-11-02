# SM2-Emu Libretro 0.9.56.1

Reconciles upstream **0.9.56** plus port revision **1**, through
`cf83971ce1ca570d344e82f788a19d75daff2340`. The historical full-source import
remains 0.9.13. Applicable changes after the previous review are accounted for
in [the integration report](UPSTREAM_0.9.56_INTEGRATION_2026-11-02.md).

## Release Portability Follow-Up

The first tag attempt, `v0.9.56.0`, remains intact and published no release.
Its CI found a GCC signed-zero mismatch in the i960 floor mode and Windows
stack exhaustion in the two-machine Super GT test. This revision enforces the
operand sign in every guest rounding mode while preserving the host fenv,
and allocates the test machines on the heap. It retains all checks and adds
failure-case diagnostics. No change to SRAM or the Save State format.

## Changes Since 0.9.51.2

- Upstream i960 stable polling-loop acceleration, SHARC instruction caching,
  parallel Software tile composition, geometry/palette optimizations and reduced
  GPU tile sampling. Transient cache guards preserve reset, tracing and state
  restore behavior without changing the state format.
- Native i960 nearest-even rounding, including signed zero and non-finite real
  values; the former optional fix selector is removed. Host thread rounding
  mode is preserved.
- Corrected shader anisotropic sampling plus **Anisotropic Filtering Method**:
  **SM2-Emu Shader** (default) / **GPU Hardware**, with the existing 2x–16x levels.
  Faithful remains unchanged. Vulkan and OpenGL preserve native texture behavior.
- Vulkan 1.0–1.2 device extension negotiation alongside the 1.3 path. Required
  features are checked, KHR/EXT entry points are resolved through RetroArch, and
  VMA/ImGui use the negotiated device version. Frontend/loader compatibility is
  still required; capability-capped checks do not qualify old physical drivers.
- Virtua Cop 2 tile priority fixes the stage-selection overlay in Software/GPU.
- **Gun Analog Stick Control**: Relative (existing default) / Absolute aiming,
  with existing Mouse/Lightgun takeover and per-port routing preserved.
- Custom PNG crosshair styles and inactivity hiding. Auto uses custom artwork
  with SM2-Emu fallback; Custom reports missing artwork. Built-in SM2-Emu remains
  the default. See [paths and naming](CROSSHAIR_CUSTOM_AND_TIMEOUT_2026-10-19.md).
- MAME-derived SCSP FIFO/byte-lane and MultiPCM envelope/AM/attack corrections.
- Real MAME-derived Dead or Alive 317-0229 protection replaces the startup stub
  across the supported revisions; incompatible legacy DOA states are rejected
  with an on-screen explanation. No extra ROM or NVRAM reset is required.
- Shared menu conventions: **1 Cabinet / Disabled** and Auto Network Role
  Settings defaulting to Disabled, including Relay sets. Explicit saved role
  choices remain respected; Linked Cabinets remains independent.
- Includes the contributed Libretro buildbot recipes, including Vulkan builds
  for macOS. This does not itself enable Online Updater distribution.

The existing Power Sled standalone and reconstructed Master/Relay features,
audio/command integration, profiles, service controls, NVRAM defaults, rumble,
networking and widescreen options remain included. The cumulative account of
port additions is maintained on [the project page](../README.md#what-this-port-adds-to-upstream).

## Compatibility And Verification

Keep the packaged `games.xml` and core-info with the core. Existing valid SRAM
retains priority over initial defaults. State container capacity remains 9 MiB;
format 14 contains the audio/protection changes. Older supported formats remain
readable for other games; legacy DOA states are incompatible. Older core builds
cannot read the new state format.

Local macOS evidence includes CPU/tile/options/ABI checks, matching-pristine
video/PCM/NVRAM comparisons across all four board types, previous-core state
loads/replay, Vulkan extension-path tests and bounded RetroArch Daytona Vulkan
2x/Hardware 16x plus VF2 Software play. The source describes scope and limits;
CI build/check results do not establish gameplay on every platform.

Release artifacts cover Linux x86_64/arm64, Windows x86_64 and macOS arm64/Intel,
with complete corresponding source, pinned submodules, licence notices and
SHA256SUMS. No ROMs are included. GPL-3.0-or-later and the additional upstream
NOTICE terms apply; retained MAME/dependency notices are packaged.
