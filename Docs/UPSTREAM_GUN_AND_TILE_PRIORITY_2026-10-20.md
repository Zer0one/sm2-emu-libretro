# Gun Stick Control And Tile Priority

Date: 2026-10-20
Status: Implemented; Local Validation

## Reviewed Upstream Range

Previous review: `1b070674b50827436d8d893f6183ae33431b3f57`.
Current review: `4a8c9e6bbd9d3709fdafd7143337d2322b9e6eb8`.

1. `d0c080c89890378e66ee9df4fd9d9af6837ce782`: MAME-derived tile priority
   correction, imported in the shared Software compositor and compute shader.
   Layers resolve their winning pixel first; its category then determines its
   position relative to 3D. Retained VBlank latching and the flash filter.
2. `4a8c9e6bbd9d3709fdafd7143337d2322b9e6eb8`: centred stick aim adapted
   below. Rebindable actions and per-player gun routing already belong to the
   Libretro profiles/RetroArch remapping. SDL bindings, configuration, GUI and
   translations have no direct Libretro import. No catalogue or dependency-pin
   changes occur in this range. No release version is changed by this review.

## Core Option

- Key: `sm2_gun_stick_control`.
- Label: **Gun Analog Stick Control**.
- Location: Input, Lightgun functional block, immediately after Gun Input Mode.
- Values: **Relative** (`relative`, default), **Absolute** (`absolute`).
- Help: “Select relative cursor movement or absolute-position aiming for the
  analog stick in gun games. Absolute returns to the centre when the stick is
  released; Mouse and Lightgun remain available in combined input modes.
  Changes apply immediately.”
- Always registered, including non-gun games where it has no effect. Lightgun
  Only and Mouse Only retain their dedicated-device behavior.

Relative retains existing cursor motion and speed/deadzone behavior. Absolute
maps the frontend's full signed stick range to the native 496 × 384 aiming
surface (centre 248,192), before existing gun tables/calibration. It uses the
frontend's processed axes and adds no new deadzone or response curve. P1/P2
remain independent; action bindings and native reload policy do not change.

Absolute acquires aim when Stick moves, or unconditionally in Analog Stick
Only. Releasing it then recentres. Mouse activity releases Stick ownership;
an idle Stick leaves the Mouse position untouched. An active Lightgun takes
priority in Standard. Lightgun Only remains callback-only. Ownership is
stored in previously unused bits 6/7 of the frontend aim-flags word, preserving
the archive version and fixed 9 MiB state size. Relative is unchanged by them.

## Verification

- Full configured macOS core/headless build and separate standalone build pass.
- Input checks cover serial and positional gun families (Virtua Cop 2, BEL,
  Gunblade NY, Rail Chase 2): independent P1/P2 endpoints, held-stick position,
  neutral return, Mouse takeover and Lightgun priority. Existing Relative,
  reload and native-coordinate checks remain in the same passing suite.
- Save RAM/options checks pass, including default/fallback, immediate read,
  Lightgun functional ordering and identical modern/legacy registration order.
- Extended gun-flash/tile check proves both category combinations and blanked
  pair-A behavior. The same fixture compiled against pristine upstream video,
  tile, archive and log components passes at the new revision and fails at
  `1b07067`, proving the regression distinguishes the old priority bug. This is
  component equivalence, not a full-machine pristine gameplay comparison.
- Isolated RetroArch 1.22: matched 2,300-frame Virtua Cop 2 Stage Select replay
  reaches the selector with arrows visible in Software and Vulkan/MoltenVK.
  Additional Absolute gun-input Vulkan replay completes with valid SRAM,
  screenshot/PCM capture and exit 0. Physical devices and audible fidelity are
  not inferred from scripted playback.
- Actual-core Absolute Save State round-trip, deterministic continuation and
  corrupt-image rejection pass at the unchanged 9 MiB size.

Evidence: `build-libretro-gpu/validation/upstream-20261020/`, the two build
logs under `/private/tmp/sm2-upstream-20261020-*.log`, and the existing check
executables. OpenGL compiles the shared corrected shader; native macOS OpenGL
runtime, Windows/Linux runtime and broad game coverage are not requalified.

## Framework Candidate

See [the interchange](GUN_STICK_CONTROL_INTERCHANGE_2026-10-20.md). This is a
reusable input capability candidate, not a requirement to change other cores'
defaults or to implement it in unrelated non-gun profiles.

## Deployment And Framework Registration

The normal installed `sm2_libretro.dylib` matches the validated build SHA256
`4d68503cbe9052f65a3df8d4728191a4c2a7fbc96f154859dcb5b33694dc9e59`.
Configuration and saves were preserved; no old-binary backup, dev copy, release,
commit or push was created. See the local `deployment.json`.

Framework F10 and its roadmap acknowledged this candidate on 2026-10-20.
The existing Relative default is the SM2 compatibility reference; other cores'
implementation and defaults require destination-specific review.
