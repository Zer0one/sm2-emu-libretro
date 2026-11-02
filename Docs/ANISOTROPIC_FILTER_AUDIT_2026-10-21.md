# Anisotropic Filtering Audit

Date: 2026-10-21
Scope: Application Audit And User-Approved Symmetric Sampling Correction

## Application

`sm2_texture_filter=16` is parsed as 16, read on each rendered frame and passed
through the Vulkan/OpenGL adapters into the shared polygon shader's
`textureQuality` field. Software rendering does not consume this option.

The initial audit used installed macOS core SHA256
`4d68503cbe9052f65a3df8d4728191a4c2a7fbc96f154859dcb5b33694dc9e59`.
Three isolated real-GPU Vulkan/MoltenVK probes replayed the same 1,800-frame
Daytona attract sequence at 2x resolution (992 × 768), using Faithful, 2x and
16x. Faithful versus 16x changes 130,824 / 761,856 final-frame pixels (17.17%);
2x versus 16x changes 20,657 pixels (2.71%). PCM and saved NVRAM are identical
between probes. The option therefore changes actual GPU output, rather than
merely its displayed setting. This is a bounded deterministic GPU probe,
not a fresh RetroArch or OpenGL runtime qualification.

Evidence: `build-libretro-gpu/validation/anisotropic-20261021/comparison.json`,
the three `*-vulkan` probe directories and `/private/tmp/sm2-anisotropic-*-20261021.log`.
The initial Faithful attempt used an incorrect ICD path and failed before GPU
startup; it is retained separately and excluded from the comparison.

## Algorithm And Limitations

The shared upstream shader averages custom samples of the Model 2 mip chain;
it does not delegate texture filtering to a native anisotropic image sampler.
The selected quality caps the sample count, which is derived per fragment
from the ratio of the two texture-gradient lengths. 16x does not request 16
samples unconditionally. Native LOD selection is deliberately unchanged, so
averaging cannot restore detail already removed by the chosen mip level.
No RPCS3 rendering path or screenshot equivalence has been tested.

There is a concrete sampling-distribution defect inherited from upstream:
the accumulator begins with the centre sample, then iterates `t=1..taps-1`
using `t/(taps-1)-0.5`. This omits the negative endpoint and retains the
positive endpoint; the offsets are not symmetric despite the source comment.
At two taps they are 0 and +0.5, whose mean is +0.25 of the major-axis step.
At sixteen taps the mean is +0.03125. This is a source/math finding; its
isolated visible impact has not been measured with a corrected shader.

The initial audit left production unchanged. The user subsequently approved
correcting the sample-distribution defect; the correction is recorded below.

## Approved Correction

The shared polygon shader now accumulates exactly `taps` samples, including
both endpoints. The offset is `(2*t-(taps-1))/(2*(taps-1))`, with division in
floating point. Opposing numerators produce exactly opposing float32 offsets;
this also preserves symmetry when converting signed offsets to the shader's
fixed-point texture coordinates. There is no separately preloaded centre
sample. Faithful retains its original single centre sample in the other branch.

At 2x the old offsets were 0 and +0.5 of the major-axis step; the corrected
offsets are -0.5 and +0.5. Adaptive counts 2 through 16 are all covered, not
only the four exposed quality limits. The footprint width, quality ceiling,
native mipmap/LOD selection, tone mapping and stipple are unchanged.

Numeric float32/fixed-point probes pass for all fifteen adaptive counts and
positive/negative major-axis steps. The repeated real-GPU Daytona 1,800-frame
2x-resolution comparison proves Faithful remains pixel/PCM/NVRAM identical.
Corrected 2x and 16x output differ from their old biased baselines (17.99% and
16.53% of final-frame pixels), while PCM and NVRAM remain identical. These
percentages establish that the correction is exercised; they do not measure
subjective sharpness. See `symmetric-offsets.json` and `fix-comparison.json` in
the same evidence root. Vulkan and OpenGL shader variants compile successfully.

## RPCS3 Source Comparison

Inspected official RPCS3 revision
`8dc93f2e0d07ef94f2cb9e8de699f0c0941a6ef3`, specifically the
[Vulkan sampler](https://github.com/RPCS3/rpcs3/blob/8dc93f2e0d07ef94f2cb9e8de699f0c0941a6ef3/rpcs3/Emu/RSX/VK/vkutils/sampler.cpp).
It enables native sampler anisotropy when requested and supported, setting
`maxAnisotropy` together with mip filters and LOD parameters. SM2 reads packed
Model 2 texture values and manually performs mip/texel/luminance filtering in
its polygon shader. RPCS3 therefore provides a useful architectural comparison,
but its sampler setup is not a direct replacement for this Model 2 path.
This correction is independently derived from the symmetric-footprint defect;
it does not replace SM2's native LOD policy or claim equivalence to RPCS3 16x.

## Frontend Verification And Delivery

A separate isolated RetroArch 1.22.2 Vulkan/MoltenVK run reached active Daytona
racing with 16x anisotropy at 2x resolution, completed 2,300 frames, produced
non-silent PCM and valid SRAM, and exited 0. The captured scene was inspected.
Core and standalone builds, all shader variants and the artifact ABI/dependency
check pass. OpenGL runtime and other host platforms are not requalified.

The normal installed core now matches SHA256
`75a412d5a6ae461c720b352be5e9c7d7bf72c0e15c263f9e350b4609ebe4ceeb`.
Configuration and existing saves were preserved. No binary backup, dev core,
release, commit or push was created. See `deployment-fixed.json` in the evidence
root. Reload a core that was already open to use the corrected shader.
