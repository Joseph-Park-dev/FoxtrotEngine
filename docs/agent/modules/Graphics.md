# Module: Graphics (header utility)

**Path:** `Engine/Graphics/` · **Project:** `Graphics.vcxproj` (`ConfigurationType=Utility`)  
**Output:** No runtime DLL — **interface headers only** (MSBuild utility for includes/IDE)

## Role

Backend-neutral **contracts** consumed by D3D11 (and editor mirrors): renderer, camera, window, components (`ISpriteRenderer`, …), resources (`ITexture`, `IMaterial`, `IShader`, mesh/sprite/spine interfaces), `GraphicsFactory.h`.

## Folder map

| Area | Path |
|------|------|
| Renderer | `include/Renderer/IRenderer.h`, `ICamera.h`, `IWindow.h` |
| Components | `include/Component/I*.h` |
| Resources | `include/ResourceSystem/**` (`I*` prefixes) |
| Factory | `include/Factory/GraphicsFactory.h` |

## Links

- **Implementations** live in `Engine/D3D11/` — change API here, then update D3D11 + any `Editor*Renderer` wrappers
- Math types may appear in headers — Math is static lib

## Agent rules

- Add **virtual interfaces** here; add **concrete D3D11** types in D3D11 project
- ChunkKey on interfaces is uncommon; serialization usually on D3D11 concrete headers

## Typical feature touches

| Change | Start here |
|--------|------------|
| New render component interface | `include/Component/INewThing.h` |
| Renderer capability | `IRenderer.h` |
| Shared mesh/sprite contract | matching `I*` under `ResourceSystem/` |

## Build verify

No compile output — build **D3D11** (and Editor if inspector types) after header changes.

## Deep detail

`docs/agent/modules/D3D11.md`