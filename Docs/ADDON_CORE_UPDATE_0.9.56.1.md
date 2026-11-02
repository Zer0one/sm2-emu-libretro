# Addon Core Update — 0.9.56.1

User request: publish the core and inform the Addon project to update it.
Destination: `/Users/andrea/dev/batocera-emulation-addons`, existing project
chat `01a0fbd3-9620-79d1-a181-fc6eb823aa6a` on host `local`.

Source release: [SM2-Emu Libretro 0.9.56.1](https://github.com/Zer0one/sm2-emu-libretro/releases/tag/v0.9.56.1).
Use the Linux x86_64 release package (or matching target package), published
checksums and source reference according to the Addon's existing workflow.
Keep core, matching `.info`, `games.xml`, source provenance and notices aligned.

Scope: update the Addon's SM2 core payload and pertinent metadata/documentation;
preserve other pending work, user configurations, remaps, saves and ES choices.
Do not add ES selectors merely because new Core Options exist. Any deployment
follows the destination project's existing authorization and validation rules.
This handoff does not authorize Addon commit/push/release.

Compatibility: existing valid SRAM remains authoritative. State format 14
contains audio/protection changes; legacy DOA states are rejected with a notice.
Auto Network Role Settings now defaults to Disabled, including Relay sets;
explicit saved roles retain their meaning. Power Sled's existing features are
retained. ROMs must be read from their existing archive; no new copies without
explicit user authorization.

See [release notes](RELEASE_NOTES_0.9.56.1.md) and
[validation and limits](UPSTREAM_0.9.56_INTEGRATION_2026-11-02.md).
The source chat owns core publication; the destination owns the Addon update.
