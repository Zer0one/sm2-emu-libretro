# Model 2 Catalog Alignment

## Reference

The user requested MAME set identifiers and parent/clone relationships while
retaining the port's own titles, descriptions and displayed versions.

- Reference XML: `/Users/andrea/dev/mame-my/mame.xml`.
- Reported MAME build: `0.289 (mame0289-267-g2bb77170f3f)`.
- XML SHA-256: `e53e005f64ddafd18d22bdb4dbd0739ea2cac28390835289d95bdf59cdbb8a7a`.
- Driver scope: `sega/model2.cpp`.
- Requested exclusions: `daytonat` and `daytonata`, the two Daytona Turbo hacks.

## Result

MAME contains 90 sets in this driver. After the two exclusions, its 88 set
identifiers exactly match `data/games.xml`. All direct parent relationships
now match the reference. The two corrected relationships are:

| Set | Previous Parent | MAME-Aligned Parent |
| --- | --- | --- |
| `zeroguna` | Root set | `zerogun` |
| `zerogunaj` | `zeroguna` | `zerogun` |

Both sets explicitly retain Model 2A hardware. Since the database supports
one level of ROM inheritance, `zerogunaj` now declares the board-specific
regions it previously inherited from `zeroguna`, including texture fill and
the Model 2A tables. Its existing `zeroguna` split-archive donor remains
available through `rom_fallback`; the ordinary parent lookup can also use
the canonical MAME archive `zerogun`.

The Japan Model 2A set uses the reviewed `zeroguna` operator catalog and initial
NVRAM sample. Initial template fallback follows the reviewed operator-data
donor. A comparison across all 21 permitted template-fallback clones verified
their existing donor choices, including this Model 2A exception.

## Verification

- Streaming XML comparison confirms all 88 identifiers and every direct parent.
- A probe using the actual C++ database parser compared both catalogs. All 88
  resolved titles, versions, manufacturers, years, boards, input flags,
  protection settings, start bits, preliminary status and complete ROM region
  definitions match, including filenames, CRCs, fill, copies and patches.
- The core and the input/save-RAM checks compile. Both check executables pass,
  including regression assertions for the Model 2A board data and operator
  catalog routing.
- The full NVRAM documentation audit reports missing historical Power Sled
  evidence files. Its output is identical with the previous and updated
  catalog. This pre-existing evidence gap prevents a clean full-audit result.

Frontend gameplay remains outside this verification. The subsequent authorized
local update deployed the catalog alongside the corrected ENERGY core and
matching metadata. Deployment hashes and the receipt are recorded in
[the Sonic ENERGY report](SONIC_ENERGY_NVRAM_FIX_2026-11-15.md#authorized-local-deployment).

## Dependency Review

The follow-up review checked every runtime use of `GameSpec::parent`, along
with the operator-data generators and diagnostic inventories.

- `zeroguna` and `zerogunaj` resolve to the `zeroguna` operator catalog and
  template. `zerogun` and `zerogunj` resolve to `zerogun`. The four operator
  fields and their existing option keys remain tied to those reviewed catalogs.
- Regression checks for all four sets decode the selected initial sample,
  apply approved defaults, verify the native EEPROM integrity, and export and
  re-import exact Save RAM payloads under each set's own identity.
- Input-profile recognition, native-save paths and Save RAM identity use the
  appropriate family or individual set. The ROM loader retains the explicit
  Model 2A regions and the previous split-archive donor.
- The initial alignment missed the documentation generator's assumption that
  independent campaigns are always catalog roots. It now accepts `zeroguna`
  as an independently acquired clone and explicitly retains it as the menu
  evidence reference for `zerogunaj`. Coverage counts use the new parent/clone
  classification. The generator successfully recreated the full catalog.
- `data/diagnostic-menus/zeroguna.yaml` now records the MAME parent. Its own
  acquired operator data remains independently attributed to `zeroguna`.

Input and Save RAM checks pass. The diagnostic YAML audit passes for all 57
files. The extended NVRAM audit produces the same historical Power Sled
evidence errors recorded above, with identical output before and after this
follow-up.
