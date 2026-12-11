# NG4 four-artifact distribution handoff

Status: **Verified Complete within the recorded Linux distribution scope.**
This work belongs to WebGPU-distribution. DwarfEngine continues to import a
prebuilt distribution; no Dawn/Rust source build is added to its consumer graph.
The production engine pin stays on published v2 pending separately qualified
adoption. No NG5/NG6 production integration is part of this handoff.

## Frozen backend inputs and output

| Backend | Revision | Configuration | Archive policy |
| --- | --- | --- | --- |
| Dawn | 874000768be3a2846d116820bd436e6fbce60bdc | Debug | byte-identical v2 |
| Dawn | same | Release | byte-identical v2/v1 |
| wgpu-native | 6aed50955d934ac36049ba8d002034841633ae02, v29.0.1.1 | Debug | official shared library + matching headers/metadata + pinned notices |
| wgpu-native | same | Release | same policy; unchanged qualified NG1/NG3 library/header bytes |

`packages.json` pins the backend/profile key, archive, manifest and revision.
`tools/webgpu-inputs.json` pins original URLs/checksums/source recipes; the lockfile
notice inventories pin139 dependency records, including platform/build supersets.
Repacking was repeated in scoped disposable scratch and all four hashes matched.
This proves deterministic packaging locally, not reproducibility of upstream compiler
outputs. Actual local tools are Python3.14.4, CMake4.2.3 and GNU15.2.0 on Linux x86_64.
No backend source was compiled during NG4. wgpu's Rust CI request1.91 and checked-in
1.93 toolchain file are recorded honestly as source recipe facts, not new local builds.

## Focused evidence and remaining checks

All four archived native C++20 consumers compile/link/run from independent temporary
projects and use their copied matching runtime next to the executable. Final selected
import controls pass4/4. Coupled visibility and renderer/depth controls pass2/2 per
profile (eight total), on NVIDIA RTX3080 Vulkan595.112.07. The exact numerical
assertions and eight-ULP NG1 bound are unchanged; raw logs retain actual ULP values.
No full suite is run by Codex. Final source/archive/binary/package identities are
stable. Scratch is removed after each profile and interrupted processes are drained.

One intermediate synthetic positive fixture omitted the newly required Dawn surface
metadata; it was corrected to match a real archive and the focused checks were rerun.
That failure is retained in release evidence, not suppressed or credited as a pass.

Before publication, the owner runs the short complete matrix in the README:
four native consumers, eight integrity/configuration controls and18 precision tests.
No hour-long engine suite or backend build is requested for this distribution-only
phase. Draft assets must also round-trip through authenticated fresh downloads with
exact checksums before handoff. This does not make draft-only URLs public defaults.

## Compatibility and scope

The generic import rejects unknown/wrong backend/revision/toolchain/configuration,
changed manifests/resources, extra headers, path escapes and corrupt cached archives.
One backend/configuration per process; no binary substitution or automatic rebuild.
Existing v2 Dawn CMake/catalog/archives remain unchanged as rollback. The v3 import
is a new entry point, not a silent change to legacy upstream backend selection.

NG1's small material fixture retains its existing Depth24Plus feasibility scope.
The larger accepted NG3 corpus requires Depth32Float for wgpu hybrid; it is not
waived by this smaller fixture. Dawn retains its qualified Depth24Plus profile.
Hardware/paged and optional hybrid algorithms have not been changed. Hybrid remains
experimental/default-off and NOT PERFORMANCE PROMOTED. No browser, Windows/macOS,
GCC12.2, other GPU/API, whole-engine Debug or engine-wgpu integration claim follows.

The owner publishes only after reviewing the draft and providing complete evidence.
NG5+ remain separately authorized work. See the matching DwarfEngine NG4 report for
PLG/VG/D41 reconciliation, immutable source identity and user handoff status.


## Published NG4 acceptance — 2026-12-11

The owner completed the full matrix and published
[dwarfengine-webgpu-v3](https://github.com/SpilledMilkFactory/WebGPU-distribution/releases/tag/dwarfengine-webgpu-v3).
NG4 is **Verified Complete within Linux x86_64/GNU15.2 C++20,
NVIDIA RTX3080/Vulkan595.112.07 distribution scope**. Owner integrity8/8,
precision18/18 and four native consumers pass with no failures/skips or inventory
discrepancies. Six published assets were freshly downloaded anonymously using the
ordinary release URLs and matched the exact qualified hashes; four independent
native consumers were rebuilt/run from the downloaded wrapper and each matching
archive. Source/profile/package identity matches and disposable scratch is removed.

The release retains only five required archives plus SHA256SUMS. Native backend
archives, wrapper, catalog/manifests/licenses and source target
2e89c2037ae6619e08bbe36e17b81ea363c2504d remain unchanged. The complete owner matrix
and original failed/intermediate evidence remain retained in development records;
no full suite was run by Codex. Earlier pending/draft statements are historical.

No engine pin/backend, library algorithm, numerical tolerance, format, budget,
trust/SDK or platform support change accompanies acceptance. wgpu NG3 hybrid keeps
Depth32Float; experimental hybrid remains default-off and NOT PERFORMANCE PROMOTED.
DwarfEngine production still consumes the published v2 prebuild until separately
authorized NG5 adoption. NG5/NG6 remain unstarted; no wider-platform or engine-wgpu
qualification is inferred. See DwarfEngine's NG4 evidence/publication verification.
