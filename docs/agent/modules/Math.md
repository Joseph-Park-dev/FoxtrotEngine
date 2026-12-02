# Module: Math (static library)

**Path:** `Engine/Math/` · **Project:** `Math.vcxproj`  
**Output:** `Math.lib` (linked into DLLs; not loaded at runtime)

## Role

Value-level math helpers: `FTMath.h`, `Random.h` — no engine singletons, no I/O, no platform.

## Files

| File | Purpose |
|------|---------|
| `include/FTMath.h`, `src/FTMath.cpp` | Core math utilities |
| `include/Random.h`, `src/Random.cpp` | RNG |
| `include/MathExports.h` | Export macro if needed |

## Links

- Linked by Core, Runtime, D3D11, and others per vcxproj
- **Must not** depend on Runtime/D3D11 headers

## Typical feature touches

| Change | Start here |
|--------|------------|
| Vector/matrix helper | `FTMath` |
| Deterministic/random gameplay | `Random` |

Keep header-only style discipline — avoid pulling Windows or DirectX here.

## Build verify

`Engine/Math/Math.vcxproj`, then rebuild **one consumer** that failed to link (often D3D11 or Runtime).

## Deep detail

None required — stay small and dependency-free.