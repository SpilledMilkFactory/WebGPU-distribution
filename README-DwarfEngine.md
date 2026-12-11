# Native WebGPU distribution v3

The published NG4 release is **dwarfengine-webgpu-v3**, maintained in this repository.
It adds one strict import entry point for the four Linux x86_64 profiles:
Dawn Debug/Release and wgpu-native Debug/Release. It imports prebuilt libraries;
it never compiles Dawn, Tint, Naga or Rust during a consumer build.
The old v2 Dawn path below remains an immutable rollback, with identical archives.

Use the new entry point from a C++20 consumer:

```cmake
set(DWARFENGINE_WEBGPU_BACKEND dawn) # or wgpu, explicitly
set(DWARFENGINE_DEPENDENCY_CACHE "/absolute/persistent/cache")
include("/path/to/verified/distribution/cmake/DwarfEngineWebGPU.cmake")
target_link_libraries(my_app PRIVATE webgpu)
target_copy_webgpu_binaries(my_app)
```

Configure with `CMAKE_BUILD_TYPE=Debug` or `Release`. Multi-configuration generators
require `DWARFENGINE_WEBGPU_CONFIGURATION` and are restricted to that configuration.
Only Linux x86_64 GNU15.2.0 consumers are presently catalogued; unsupported profiles
fail instead of substituting a package. The wgpu binary producer is the pinned
upstream Rust CI (requested1.91); its manifest records that separately from the
qualified GCC15.2 C++20 consumer. No native C++ wrapper is shipped for wgpu: use its
matching C headers or a separately qualified application adapter.

The manifest is itself hash-pinned in `packages.json`. Imports verify every file,
exact inventory, containment, headers, library, backend/revision/configuration and
consumer toolchain before creating targets. `DWARFENGINE_WEBGPU_PACKAGE_DIR` is an
explicit developer override but must match the selected catalog manifest exactly.
`DWARFENGINE_WEBGPU_ARCHIVE_URL` supports byte-identical offline mirrors only.

## Reproduce the candidate without a long backend build

Python3.11+, CMake3.24+ and internet access for the first fetch are required:

```bash
python3 -B tools/FetchWebGPU.py --output artifacts/inputs
python3 -B tools/PrepareWebGPU.py --inputs artifacts/inputs --output artifacts/candidate
# This must match the checked-in catalog; do not silently replace a released catalog.
diff -u packages.json artifacts/candidate/packages.json
python3 -B tools/PrepareWebGPU.py --wrapper-only --output artifacts/candidate
```

Use a fresh output directory; archives cannot be overwritten. Dawn archives are
copied byte-for-byte from v2. wgpu shared libraries and matching headers/metadata are
copied byte-for-byte from official v29.0.1.1 ZIPs; unneeded static archives are omitted.
Both wgpu packages include native/header licenses, Cargo.lock, exact source recipes,
139 lockfile dependency notice/metadata sets (a conservative build/platform superset),
and pinned upstream supplements where crate bundles omit their license text.
The CC0 hexf-parse crate supplies SPDX metadata without a separate license file.
Archive headers, timestamps, ordering and gzip metadata are normalized; four output
archive hashes have been reproduced locally. No claim of bit-reproducible compiler
output is made for reused upstream binaries. Rebuilding upstream source is a separate
explicit author task: see retained `tools/BuildDwarfDawn.py` and the shipped wgpu
`provenance/wgpu-native/Makefile`, CI workflow, Cargo.lock and Rust toolchain records.

The manually dispatched candidate workflow fetches and repackages these pins and
checks the catalog; it never publishes or treats CI/no-GPU execution as VG evidence.

## Owner qualification and publication gate

From this repository, run the short complete standalone distribution matrix:

```bash
BUILD_JOBS=4 python3 -B tools/QualifyWebGPU.py --artifacts artifacts/ng4/candidate \
  --output "artifacts/ng4/user-$(date -u +%Y%m%dT%H%M%SZ)"
```

This compiles only tiny independent native consumers/probes: four consumers, eight
integrity/configuration controls and18 NG1 precision checks across four profiles.
The fixture requires physical NVIDIA RTX3080/Vulkan595.112.07. It runs no engine
suite, fetches no source and rebuilds no backend. Use a new output path each time.
The `--targeted` option is development evidence only and does not replace the full
owner-run matrix. Temporary extracts/builds are cleaned on success or failure.

The complete owner matrix passes: four native consumers, eight import integrity
controls and18 precision tests. The owner published v3; anonymous public downloads
and four consumers of the shipped archives are verified.
Dawn vec2u and wgpu u64 keep the coupled depth32/identity32 winner. Expected exact
WGSL-extension rejection on wgpu is a diagnostic, not exact Dawn syntax support.
The eight-ULP NG1 bound is unchanged. This small feasibility fixture does not replace
the larger NG3 material corpus: wgpu hybrid requires Depth32Float there; Dawn retains
its qualified Depth24Plus profile. Hybrid remains default-off/experimental and
**NOT PERFORMANCE PROMOTED**. No Windows/macOS/browser/other GPU/API qualification,
new engine backend integration or universal binary compatibility is implied.

Release assets and candidate logs belong in ignored `artifacts/`, never in Git.
Review the draft, checksums and qualification before publishing it. DwarfEngine's
production pin stays on v2 until publication and separately authorized adoption;
NG5/NG6 handle engine/library and wgpu integration. Never make a draft-only URL an
ordinary engine build prerequisite.

---

# DwarfEngine pinned Dawn packages

This fork retains upstream history and MIT notices. The DwarfEngine entry point is
`cmake/DwarfEngineDawn.cmake`; it imports only checksum-verified, matching-profile
packages described by `dawn/packages.json`. It never silently rebuilds Dawn or
substitutes a different compiler/configuration. The legacy upstream entry points
are retained separately and are not DwarfEngine's qualified path.

Pinned revision: `874000768be3a2846d116820bd436e6fbce60bdc`.
Release: `dwarfengine-dawn-87400076-v2` (immutable once published).

Authors build once using Python3/CMake and the native platform toolchain:

```
python3 tools/BuildDwarfDawn.py --build build-dawn --configuration Release --output artifacts --catalog dawn/packages.json --jobs 4
```

Linux needs Vulkan, X11 and Wayland development packages; both window surfaces are
built into one binary. Windows requires Visual Studio's x64 C++ tools, Windows SDK
and DXC dependencies. macOS requires Xcode and a supported deployment target; use
`--architecture x86_64` on an Intel host or `--architecture arm64` on Apple Silicon.
Build each architecture/configuration separately. Debug and Release are not mixed.
The native C++ API requires the exact compiler version in the package key.

An already-qualified DwarfEngine Linux build can be packaged without recompilation:

```
python3 tools/BuildDwarfDawn.py --from-engine-build ../DwarfEngine/build-physics-p4-native --output artifacts --catalog dawn/packages.json
```

This preserves its exact generated headers and library. Older engine builds may
embed the parent engine Git HEAD in Dawn's generated internal cache version; that
value is recorded honestly as `generated_dawn_version`, independently of the pinned
source revision and library checksum. It is not rewritten after compilation.

The archive contains public/generated/native headers, the monolithic runtime,
Windows import/runtime dependencies when applicable, all collected source/dependency
notices and a file-hash manifest. It contains no engine sources or gameplay assets.
Retain all notices; package production does not replace legal or platform review.

After testing and collecting package entries, create the small wrapper release asset:

```
python3 tools/BuildDwarfDawn.py --distribution-only --output artifacts
```

Publish the wrapper tar.gz and Dawn tar.gz files as **GitHub Release assets** under
this fork. Commit the recipes/catalog, not the binaries or build trees. Keep archives
immutable; use a new release/version for changes. The engine pins the wrapper SHA256,
which in turn pins each binary archive. Offline mirrors must contain identical bytes.
A local package override is for explicit developer qualification only.

The prepared platform families are Linux x86_64/Vulkan/X11/Wayland, Windows x64/D3D12,
macOS x86_64/Metal and macOS arm64/Metal. Preparing a recipe is not OS/device support.
Windows10 and11 must be exercised separately; macOS minimum versions must be tested.
Apple M-series chips share the arm64 architecture but do not all expose the optional
atomic min/max feature. Hardware-first VG must retain its existing device checks and
fallback. No M1-M6, Intel-Mac, Windows or universal platform qualification is implied.

The manually triggered `DwarfEngine pinned Dawn candidates` workflow builds Linux,
Windows x64 and both Mac architectures, then runs a small native C++ API consumer.
It uploads temporary candidate artifacts; it does not publish a release or assert
Windows10/11, GPU, VG, or oldest-OS qualification. The inherited upstream matrix is
manual-only to avoid hundreds of unrelated source/backend jobs on every push.

For additional platform packages, download/unzip candidate artifacts into one
folder, retain their matching compiler versions, validate on the target OS/device,
then run `tools/CollectDwarfDawn.py --artifacts artifacts --catalog dawn/packages.json`.
Only qualified entries should be advertised by a release. Use a new immutable
release name and update the matching engine wrapper hash for a changed catalog.

## v2 Linux Debug addition

The v2 catalog adds Linux x86_64 GNU 15.2.0 Debug alongside the byte-identical
v1 Release archive. The Debug package records the pinned Dawn revision in its
generated version header using an explicit upstream generator version-file input;
the earlier Release package retains its original recorded generated version.
Both archives are checksum-pinned independently. Debug and Release remain separate
profiles and must not be substituted for each other.

The Debug candidate passed archive/file-integrity checks and a native C++ consumer
compile, link and execution. This does not qualify DwarfEngine Debug runtime/plugin
packaging, GPU/VG behavior, Windows/macOS, or wgpu-native parity. The existing legacy
wgpu-native files remain in the wrapper; this release adds no newly qualified
wgpu-native package. Build outputs remain release assets, never Git source files.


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
