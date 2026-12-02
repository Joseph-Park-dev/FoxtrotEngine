# Module: Main (EXE bootstrap)

**Path:** `Engine/Main/` · **Project:** `Main.vcxproj`  
**Output:** `Game.exe` (Debug/Release) · `FoxtrotEditor.exe` (`Foxtrot_Editor_Debug`)

## Role

Process entry, **only** loader of engine DLLs (`ModuleHost`), validates module API, runs init/shutdown order, owns `LoadLibrary` handles. **No** engine imports — dynamic load only.

## Files

| File | Purpose |
|------|---------|
| `include/ModuleHost.h` | Host API |
| `src/ModuleHost.cpp` | Load path, `FtGetModuleAPI`, init order, teardown |
| `src/main.cpp` | Entry, forwards to host / loop |

## Init order (agent)

1. Core → 2. EngineRuntime → 3. FoxtrotD3D11 → 4. Game.dll → 5. Editor (editor config) → Runtime runs loop.

Shutdown reverses; destroy actors/scenes before unloading implementation DLLs. See ARCHITECTURE bootstrap §.

## Links

- **Does not link** engine `.lib` files (`LinkLibraryDependencies=false` on references)
- All DLLs must sit beside EXE output folder (same build flavor/arch)

## Typical feature touches

| Change | Start here |
|--------|------------|
| New engine DLL in chain | `ModuleHost.cpp` load list + shutdown unwind |
| CLI flags (`--reload-test`, etc.) | `main.cpp` |
| Working directory / paths | `Main.vcxproj` debugger settings, host paths |

Feature code rarely belongs in Main — prefer Runtime or plugins.

## Build verify

`Engine/Main/Main.vcxproj` — after changes, build upstream DLLs the host loads for smoke.

## Deep detail

`docs/ARCHITECTURE.md` — Bootstrap and lifetime, ModuleHost rules, `--reload-test` (full teardown, not hot reload).