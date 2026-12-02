# Module: Physics2D.dll

**Path:** `Engine/Physics2D/` · **Project:** `Physics2D.vcxproj`  
**Output:** `Physics2D.dll` (optional gameplay plugin loaded via module/plugin pipeline)

## Role

2D physics components: colliders and rigidbody. Registers as engine plugin (`src/Plugin/Physics2D.cpp`, `Module.cpp`).

## Folder map

| Area | Path |
|------|------|
| Components | `include/Component/` — `Collider2D`, `BoxCollider2D`, `CircleCollider2D`, `Rigidbody2D` |
| Plugin entry | `include/Plugin/Physics2D.h`, `src/Plugin/` |
| Impl | `src/Component/*.cpp` |

## Links

- Loads like other plugin DLLs (not in Core import tree the same way as D3D11 — follow `ModuleHost` / `PluginManager` registration in Runtime)
- Component lifecycle matches engine pattern (`Initialize` … `Render` if applicable)

## Serialization

Component headers may define `Common::ChunkKey` nested namespaces — grep `ChunkKey` under this folder when extending save/load.

## Typical feature touches

| Change | Start here |
|--------|------------|
| New collider shape | `Collider2D` hierarchy |
| Integration with actors | pair with `EngineRuntime` actor/components |
| Plugin registration | `Plugin/Physics2D.cpp` |

Simulation internals stay in this DLL; scene ownership stays in Runtime.

## Build verify

`Engine/Physics2D/Physics2D.vcxproj`. Rebuild Runtime only if component factory / registration ABI changes.

## Deep detail

Use `docs/agent/modules/EngineRuntime.md` for actor/component contracts.