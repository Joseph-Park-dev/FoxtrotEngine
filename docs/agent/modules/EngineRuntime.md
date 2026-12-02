# Module: EngineRuntime.dll

**Path:** `Engine/EngineRuntime/` · **Project:** `EngineRuntime.vcxproj`  
**Output:** `EngineRuntime.dll` (types often live in `Core::` namespace from pre-split history)

## Role

Game loop host, Win32 message pump, actors/scenes, CPU-side resources, plugin registry, chunk/scene I/O, GameServices bridge. Owns platform window creation API used by D3D11. **No** Direct3D device or GPU resources here.

## Folder map

| Area | Include | Source |
|------|---------|--------|
| Actor / transform | `include/Actor/` | `src/Actor/` |
| Components (contracts) | `include/Component/` | `src/Component/Data/` |
| Scene | `include/Scene/` | `src/Scene/` |
| Managers | `include/Manager/` | `src/Manager/` |
| Events | `include/EventSystem/` | `src/EventSystem/` |
| Chunks | `include/FileSystem/ChunkLoader.h` | `src/FileSystem/ChunkLoader.cpp` |
| Resources (CPU) | `include/ResourceSystem/` | `src/ResourceSystem/` |
| Plugins / module API | `include/Plugin/`, `include/Foxtrot/Runtime/` | `src/Plugin/` |
| Platform | `include/Foxtrot/Runtime/PlatformApi.h` | `src/Platform/` |
| Factories (interfaces) | `include/Factory/` | — |
| Input compat | `include/InputSystem/D3D11InputDevice.h` | `src/InputSystem/` |

## Links

- **Imports:** `Core.dll` (+ static Math/GenericData as per vcxproj)
- **Must not link/import:** FoxtrotD3D11.lib, Editor.lib, Game.lib
- **Consumers:** D3D11, Editor, Main (load order); Game via **borrowed** `GameServices` callbacks, not Game.dll import

## Lifecycle (agent)

Component on `Actor`: `Initialize` → `Setup` → `ProcessInput` → `Update` → `LateUpdate` → `Render` (render impl usually in D3D11 DLL).

Singletons: `SceneManager`, `ResourceManager`, `EventManager`, `PluginManager`, `Timer` — use `SINGLETON` / `GetInstance()`; storage lives in this DLL.

## Serialization

- Scene/chunk pipeline: `ChunkLoader`, `IChunkLoader`
- Shared keys in `Common::ChunkKey` (see `IChunkLoader.h` and component-specific `ChunkKey` nested namespaces elsewhere)
- Uses `Common::FileIOHelper` from Core for pack read/write

## Typical feature touches

| Change | Start here |
|--------|------------|
| New gameplay actor/component **contract** | `IActor`, `IComponent`, factories |
| Scene load/save / actor spawn rules | `Scene`, `SceneManager`, `ChunkLoader` |
| Game tick without GPU | `GameServices.h`, `GameSystems.h`, `RuntimeApi` |
| Plugin attach order | `PluginManager`, `IPlugin` — EXE still owns `LoadLibrary` |
| Editor resource bridge (CPU) | `CoreEditorResourceService`, `IEditorResourceService` |

GPU components and drawing: implement in **D3D11**, register via graphics factory — not by including D3D11 concrete types in Runtime.

## Build verify

```text
Engine/EngineRuntime/EngineRuntime.vcxproj
```

Also build **D3D11** + **Main** if loop/window/API surface changed. See `docs/agent/build-matrix.md`.

## Deep detail (token-heavy)

`docs/ARCHITECTURE.md` — Bootstrap order, shutdown order, ABI rules (read sections only when changing module API).