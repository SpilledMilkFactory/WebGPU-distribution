# Native precision controls

Independent procedural NG1 qualification fixture, copied without numerical changes
from DwarfEngine NG3 commit fe0058fa93f8cc4a9b356ede3983d5e581ecc413.
No engine headers, assets, targets or runtime are required. Run only against the
matching archive headers/library. NVIDIA RTX3080/Vulkan595.112.07 is the currently
qualified device profile; the fixture rejects software/other adapters.

Dawn coupled vec2u and wgpu native coupled u64 atomics preserve depth32 + identity32.
The exact-extension wgpu check expects rejection; it does not assert support for
Dawn WGSL spelling. Eight-ULP feasibility bound is unchanged. This tiny Depth24Plus
fixture does not replace NG3's larger PBR/clipped corpus: wgpu NG3 hybrid requires
Depth32Float, and experimental hybrid remains default-off/not performance promoted.
