# Module: GenericData (static library)

**Path:** `Engine/GenericData/` · **Project:** `GenericData.vcxproj`  
**Output:** `GenericData.lib` (linked into consumers; not a runtime DLL)

## Role

Text-oriented data parsers used by resources and tools: **JSON**, **CSV**, **plain text** (`FTJSON`, `FTCSV`, `FTText`).

## Files

| File | Purpose |
|------|---------|
| `include/FTJSON.h`, `src/FTJSON.cpp` | JSON |
| `include/FTCSV.h`, `src/FTCSV.cpp` | CSV |
| `include/FTText.h`, `src/FTText.cpp` | Text |
| `include/ResourceSystem/GenericData/` | Alternate include paths (mirror headers) |

## Links

- Linked where resource loaders need structured text (Runtime `ResourceManager`, D3D11, etc.)
- Use FTDS/Core patterns at call sites — this lib is parsing, not scene logic

## Typical feature touches

| Change | Start here |
|--------|------------|
| New file format support | add parser here, wire from owning ResourceManager |
| JSON field for resource type | `FTJSON` + specific resource in D3D11/Runtime |

## Build verify

`Engine/GenericData/GenericData.vcxproj`, then consumer that includes changed headers.

## Deep detail

Grep `FTJSON` / `FTCSV` under `Engine/` to find call sites before changing API.