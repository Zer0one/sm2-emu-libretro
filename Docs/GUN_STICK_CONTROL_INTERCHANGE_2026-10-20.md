# Gun Analog Stick Control Interchange

Date: 2026-10-20
Source: SM2-Emu Libretro, user-approved implementation
Destination: Libretro Core Framework; Cross-Core Candidate Review

## Candidate

For cores supporting gun aiming through a gamepad, offer Relative cursor
movement and Absolute screen-position aiming as distinct choices. Use
**Gun Analog Stick Control**, choices **Relative** / **Absolute**, in the
Lightgun functional block immediately after **Gun Input Mode** when an
equivalent parent exists. SM2 preserves Relative as its existing default;
another core must preserve its published default until explicitly approved.
The value can apply immediately without restarting the emulated machine.

Keep device acquisition/remapping/deadzones in the frontend. Apply native gun
coordinate mapping/calibration after selecting screen position. Keep players
independent. Releasing an owning Absolute Stick returns to centre; an idle
Stick must not monopolize combined Mouse/Lightgun modes. Preserve dedicated
input modes and existing reload semantics. Retain source ownership in spare
state bits only where the destination format permits it cleanly.

Relevant contracts: F05 functional grouping/wording, input-source arbitration
and fallback, and Save State compatibility. This adapts upstream SM2 commit
`4a8c9e6`; SDL bindings and standalone device handling are outside the handoff.

## Evidence And Scope

SM2 has passing P1/P2 input, registration, state and actual RetroArch tests.
See [the integration record](UPSTREAM_GUN_AND_TILE_PRIORITY_2026-10-20.md).
The destination should record this as a candidate and reconcile shared wording;
this handoff does not authorize implementing or publishing other cores.
