# Module: Core.dll

**Path:** `Engine/Core/` · **Project:** `Core.vcxproj`  
**Output:** `Core.dll` + `Core.lib` (every engine DLL links `Core.lib`; EXE loads via `FtGetModuleAPI`, no import lib on EXE)

## Role

Bootstrap foundation: logging, time, allocator (`FtAllocate`/`FtDeallocate`), module C API (`ModuleApi.h`, `CoreApi.cpp`). FTDS containers, debug alloc, shared serialization helpers. **No** window, GPU, game loop, scenes, or game state.

## Folder map

| Area | Path |
|------|------|
| Module / API | `include/Foxtrot/Core/`, `src/CoreApi.cpp` |
| FTDS | `include/FTDS/` (Static, Dynamic, Search, Sort, …) |
| File I/O packs | `include/FileSystem/FileIOHelper.h`, `src/FileSystem/FileIOHelper.cpp` |
| Resources (base) | `include/ResourceSystem/`, `src/ResourceSystem/FTResource.cpp` |
| Debug | `include/Debugging/` (`DBG_NEW`, mem debug) |

## Links

- **Imports:** none from engine DLLs (Math may link as static — check vcxproj)
- **Must not import:** Runtime, D3D11, Editor, Game
- **Unload rule:** Core handle stays until all dependents released; never `FreeLibrary(Core)` while consumers live

## Agent conventions

- Prefer `Common::FTDS::String`, `DynamicArray`, etc. over STL for engine data
- Cross-module shared buffers: Core allocator; Core must stay loaded until freed
- `FileIOHelper` + chunk packs used by Runtime `ChunkLoader` and resource types

## Typical feature touches

| Change | Start here |
|--------|------------|
| New shared container / utility | `include/FTDS/` |
| Serialization primitive | `FileIOHelper`, `FileTypes.h`, `NullKeys.h` |
| Module ABI / status codes | `Foxtrot/Core/ModuleApi.h` |
| Engine-wide logging/time | `CoreApi.h` |

Avoid gameplay, actors, or graphics in Core.

## Build verify

`Engine/Core/Core.vcxproj` — rebuild **direct dependents** if public headers or ABI change.

## Deep detail

`docs/ARCHITECTURE.md` — Core §, ABI rules, allocator pairing.