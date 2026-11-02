# Upstream 0.9.56 Reconciliation — 2026-11-02

## References And Disposition

Engine: `https://github.com/dmanlfc/sm2-emu.git`.
Previous reviewed revision: `4a8c9e6bbd9d3709fdafd7143337d2322b9e6eb8`.
New reviewed revision: `cf83971ce1ca570d344e82f788a19d75daff2340` (0.9.56).
This independent Libretro port has no separate upstream Libretro donor.
The historical whole-source import remains 0.9.13; selective reconciliation
advances engine coverage independently of that import. No published version,
tag or release is changed by this integration.

| Commit | Disposition |
| --- | --- |
| `c292d2eec8eeb95c7f507889ac805b8ae412d177` | Nearest-even behavior already covered by the completed local i960 correction. Retain its signed-zero/non-finite handling and independence from host rounding mode; do not import the host `fesetround` side effect. |
| `4480789228ca250aed04c982a107f9f3185ebad1` | Physical pad ordering belongs to RetroArch. No SDL device-path selector imported. |
| `ce6fb947ece6ce6cc214a300d216f0e4e0dae314` | CPU, SHARC, Software/geometry/palette, GPU and Vulkan optimization package imported/adapted as described below. |
| `4c290c558afaaa85956fa2364971c92cfde707cf` | Keyboard shortcuts and INI/GUI restructuring are standalone-only; retain frontend configuration ownership. |
| `0b32cdfdcdfd1d6ab3cd10e2570120f0af10d8ae` | OS lightgun-to-player device assignment belongs to RetroArch. Existing per-port callbacks/profiles remain authoritative. |
| `cf83971ce1ca570d344e82f788a19d75daff2340` | Merge of the preceding lightgun change; no additional machine import. |

No game-catalogue or submodule-pin changes occur in this interval. The port's
seven submodule pins are unchanged. The pristine standalone build also uses
upstream's existing HarfBuzz/SheenBidi dependencies: all nine reference pins
were verified against `ce6fb94`, without downloading or installing dependencies.

## Semantic Adaptations

- **i960:** stable-read polling loops can skip whole iterations while retaining
  instruction counts, counters and cycle costs. Clear derived analysis/timing
  on reset, state load and trace-hook changes, including cached ROM analyses.
  Use unsigned arithmetic for counter advancement to avoid signed overflow.
  These guards preserve patched-program/reset and tracing behavior and introduce
  no selector or serialized field.
- **SHARC:** cache unpacked program words; PM/DM writes invalidate overlapping
  entries, and reset/load clears the cache. It is derived state, not part of the
  saved image.
- **Software:** worker bands compose their own tile rows, with dynamic band
  claims on heterogeneous hosts. The Libretro adapter waits for prior workers
  before preparing tile decode/pens, then snapshots inputs and starts the next
  asynchronous frame with composition enabled. Preserve the existing delayed
  presentation, crosshair/overlay alignment, reset/load waits and synchronous
  Render Test path. The standalone-specific `main.cpp` loop changes were not
  copied into the adapter or the separate standalone checkout.
- **Geometry/palette:** retain upstream window bucketing, reusable containers,
  colour tables and batched flag tests. No changes to the control/NVRAM contract.
- **Floating point:** import `-ffp-contract=off` for GNU/Clang. The port's earlier
  exclusion of optional ISA tuning remains intact; this change does not add
  `SM2_TUNE` or raise the target CPU instruction-set requirement.
- **GPU:** keep the local anisotropic methods and pipeline organization while
  importing one-sample tile evaluation and Vulkan demote. Do not reintroduce
  upstream-only replacement-texture or blended-pipeline code through textual
  merge conflicts. OpenGL retains `discard` through the shader target define.
- **Vulkan:** negotiate the required extension feature chain below device API
  1.3, resolve core/KHR/EXT entry points through RetroArch, and pass the negotiated
  device version to VMA and ImGui. Preserve optional anisotropy and frontend
  ownership of instance/device/queue lifetime. Interface v5/negotiation v2 remain
  required. The application instance target remains 1.3; an incompatible old
  frontend/loader can still reject instance creation. Physical old-driver
  compatibility is not established by capability-capped tests.

The mechanical conflicts were resolved within the approved behavior. No
unresolved choice requiring user review remains. Future upstream integration
must preserve these benefits or verify an equivalent replacement before removing
them, under Framework F02 and the porting manifesto.

## Verification And Limits

Evidence directory: `build-libretro-gpu/validation/upstream-0.9.56-20261102/`.

- macOS arm64 core, headless and standalone builds pass. An isolated pristine
  `ce6fb94` source archive was built under the mainstream project's build
  directory; its tracked checkout/branch and installed standalone were not
  changed to match the port.
- Existing i960 checks, all 912 rounding cases, tile/flash/priority checks,
  options/Save RAM checks and Libretro artifact/ABI checks pass. Added a stable
  versus ordinary bus polling fixture: matching cycles, PC, instruction count
  and all registers, fewer actual reads, and tracing after prior acceleration.
- Fresh 300-frame pristine-upstream versus port-headless comparisons pass for
  Daytona (Original), VF2 (2A), Sonic the Fighters (2B) and Virtual-On (2C):
  video, PCM and NVRAM are identical. This establishes bounded machine behavior,
  not whole-catalogue gameplay or performance uplift.
- Old versus new Libretro runs preserve NVRAM on all four boards. VF2/Sonic/
  Virtual-On final frames match; Daytona changes 124 of 571,392 image bytes.
  Audio lengths match: peak old/new sample deltas are 1 LSB for Daytona/VF2,
  2 LSB for Sonic and zero for Virtual-On after the floating-point change.
  Matching-pristine comparisons above establish the updated engine baseline.
- All four states written by the previously installed core load in the final
  core, advance 60 frames, and pass deterministic save/replay plus corrupt-state
  rejection. Fixed state size remains 9,437,184 bytes; no format bump.
- A Vulkan Daytona Hardware 16x probe passes state replay. Capability-capped
  device API 1.0/1.2 probes hide promoted core functions and exercise extension
  dispatch: image/PCM/NVRAM match the 1.3 probe exactly. Hiding required dynamic
  rendering is correctly rejected during negotiation. These probes use the
  actual modern MoltenVK driver, not physical Vulkan 1.0/1.2 devices.
- Actual RetroArch: Daytona Vulkan 2x/Hardware 16x and VF2 Software each complete
  2,300 frames with automated controls, captured PCM and regular exit. Both
  screenshots were inspected and show active play. No claim of physical-pad,
  subjective audio, old-GPU or Windows/Linux runtime qualification is made.

All ROM tests read the existing archive directly; no ROM copies were created.
Source differences predating this task were preserved. Reports and exact
reference pins remain beside the local validation outputs.

## Deployment

Normal installed macOS core: `sm2_libretro.dylib`, SHA-256
`f4635454d51cdeaf8ddc0733839f4340e7ec502ba6964a865d82f41609356fa5`.
Installation uses an atomic replacement and source/destination hash check;
configuration and personal saves remain unchanged. No replaced-binary backup
or dev copy is retained. No commit, push or release was performed.

## Release CI Follow-Up

The initial `v0.9.56.0` tag published no release: Linux x86_64 caught GCC's
inline floor producing -0 for positive fractional inputs under host FE_DOWNWARD.
A minimal GCC 12.2/Linux reproducer confirmed the cause; explicit copysign on
floor/ceil/trunc fixes it under optimization and LTO without changing host fenv.
The full opcode check now prints the failing mode/input/bit pattern if needed.
Windows stopped in the Super GT check before its first log: its two Model2B
instances require 2,374,176 bytes on the main stack. The fixture now allocates
them on the heap; the actual core already creates machines on the heap.
Candidate 0.9.56.1 preserves the first tag and reruns the same platform gates.
The earlier deployment hash describes the integration-stage binary; the release
installation record is under `build-release-0.9.56.1/`.
