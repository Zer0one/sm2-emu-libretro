# Sonic ENERGY NVRAM Correction And Toolkit Handoff

## Behavior

`schamp` and `sfight` store independent ENERGY selectors in Backup RAM at
`0x3343` (1P) and `0x3344` (VS), each masked with `0x03`. The previous automatic
overrides also wrote overlapping masks at `0x3354`, causing repeated Changed
results and allowing an unchanged selector to overwrite another field's edit.

Both original Service Menu callbacks write the same complete 16-bit word at
`0x3354` when their respective selector changes. The port now reproduces that
side effect after the selector patch. When both change, menu order applies 1P
then VS. Unchanged selectors preserve the existing word.

| Selector | Easy (0) | Normal (1) | Hard (2) | Hardest (3) |
| --- | ---: | ---: | ---: | ---: |
| ENERGY(1P) Callback Word | 176 | 160 | 144 | 128 |
| ENERGY(VS) Callback Word | 220 | 200 | 180 | 160 |

Frontend option names, values and defaults remain as previously published.
Historical sample values in `schamp.yaml` and `validate_nvram_batch7.py` retain
their acquisition meaning. In particular, the captured VS Normal word of 160
reflects prior state, whereas the selector-change callback writes 200. Comments
identify this distinction so future work does not regenerate write rules from
the historical delta alone.

## Source And Native Evidence

This selectively reuses the user-approved M29 correction from the local
`Model2EmuEx-libretro` working copy, whose HEAD was
`31251c377813dd52f144aba27647b018f80ad256` at inspection. The working-copy files
include changes beyond that commit. Donor SHA-256 values at transfer were:

- `src/libretro/sm2/nvram_settings.cpp`:
  `3b13445390aafe69eb16000271aa5cb1fc8c7e2fd64fd97dc040207fa5a0ebf2`.
- `src/libretro/sm2/nvram_settings_data.inc`:
  `1946e159f60267ef85370c6fdc926284458b880f8a2443abdb1c728a3315e091`.

The donor's `NVRAM_SOURCE_REVIEW.md` records execution of the original callbacks
at `0x5dfe4`/`0x5e014` for `schamp` and `0x5df58`/`0x5df88` for `sfight`.
Its subsequent gameplay-consumer checks derive independent RAM values at
`0x50a70a`/`0x50a708`, select the active value at `0x5000a0` according to the
mode at `0x50004c`, and do not read `0x3354` in those examined paths. A numeric
editor exists with no identified current menu caller. Legacy status remains
an inference. These native and RetroArch checks were performed in Model2EmuEx,
and are source evidence rather than new SM2 frontend verification.

## SM2 Implementation And Repeated Checks

- `src/libretro/nvram_settings_data.inc` keeps only the selectors in
  `kPatches26`/`kPatches27`, with corresponding desired-value indexing.
- `src/libretro/nvram_settings.cpp` tracks change per option and applies the
  native full-word callback before the existing integrity update.
- `src/libretro/checks/save_ram.cpp` adapts the donor regression into the normal
  check target, using active assertions in Release builds. All 1,536 transitions
  cover both games, all old/new selector pairs, partial overrides, callback
  order, complete-word replacement, preservation of upper selector bits,
  unrelated memory and EEPROM, native integrity, and a second Unchanged apply.

The new regression fails against the previous SM2 implementation and passes
after the correction. The complete Save RAM suite and input-profile checks
pass, including the existing local Zero Gunner regression. The core compiles.
The artifact check passes 25 ABI exports, dependencies and three empty
lifecycle cycles. A direct audit of the compiled NVRAM option representation
finds 340 options / 56 catalogs / zero overlapping masks between distinct
implemented options. All 57 diagnostic YAML files match the menu catalog.

Receipts are in `build-libretro-gpu/validation/sonic-energy-20261115/`:
`sm2-energy-before.log`, `sm2-energy-after.log`,
`sm2-energy-overlap-after.log`, and `sm2-energy-abi.log`.

The extended documentation audit still reports missing historical Power Sled
evidence, with output identical to the pre-correction baseline. Actual SM2
RetroArch gameplay, native Service Menu edits and warm Restart were not repeated
for this transfer. Publication is pending a separate user instruction.

## Authorized Local Deployment

After the user's explicit update instruction, the normal RetroArch core was
updated with the tested build. Matching metadata was aligned in both the cores
directory and the configured info directory. The active external System
directory received the MAME-aligned `games.xml`, including the Zero Gunner work.
Configuration and SM2 option-file hashes were verified before and after.

- Installed core SHA-256:
  `df676ba76c22750e7c54c06998ce3954a442fdb1cda2cc270c33bf1e94535dbe`.
- Installed `games.xml` SHA-256:
  `e33c6d1418fb9c7611928387b3ba3ba5d1d4f263ea360d51a00ff47896a87d26`.
- Receipt: `build-libretro-gpu/validation/sonic-energy-20261115/local-install.json`.
- The installed binary passes the ABI/dependency/empty-lifecycle check.

## Broader Findings Supplied To The Toolkit

Model2EmuEx separately inspected 1,309 existing sample files. Of 98 excluded menu
rows, 80 had comparable series and 18 lacked them. Its report groups 327
different-name option-pair observations across 19 games, plus 24 pairs covered
by the similar-name filter. Shared variation in those samples is evidence for
review rather than a demonstrated option conflict. Those sample comparisons
were not repeated by this SM2 transfer. The reusable criterion is to distinguish
selectors from callback-written shared fields and verify real change triggers,
application order, integrity and idempotence.

Source report:
`../Model2EmuEx-libretro/port/build-nvram-shared-fields/completed/review.md`.
The toolkit chat receives this file as the retained interchange reference.

### User Scope Clarification

Corrections apply exclusively to options already implemented in NVRAM Settings.
The current registration list remains identical to HEAD. The sole demonstrated
implemented mask conflict was the corrected ENERGY(1P)/ENERGY(VS) pair in
`schamp` and `sfight`.

All 24 similar-name pairs from the existing-sample analysis involve at least
one excluded option. Their inclusion in that report authorizes evidence review,
not new Core Options. Other different-name observations remain listed in the
source report for evaluation. New acquisition and publication require their
own authorization.
