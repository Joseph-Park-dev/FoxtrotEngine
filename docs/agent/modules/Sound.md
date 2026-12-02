# Module: Sound.dll

**Path:** `Engine/Sound/` · **Project:** `Sound.vcxproj`  
**Output:** `Sound.dll`

## Role

Audio plugin: `AudioPlayer` component, sound resources (`FTSound`), resource manager, module entry (`Plugin/Sound.cpp`).

## Folder map

| Area | Path |
|------|------|
| Component | `include/Component/AudioPlayer.h`, `src/Component/AudioPlayer.cpp` |
| Resources | `include/ResourceSystem/FTSound.h`, `src/ResourceSystem/FTSound.cpp` |
| Manager | `include/Manager/ResourceManager.h`, `src/Manager/ResourceManager.cpp` |
| Plugin | `include/Plugin/Sound.h`, `src/Plugin/` |

## Serialization

`AudioPlayer.h` defines `Common::ChunkKey` for component data — extend keys there when adding serialized fields.

## Links

- Plugin DLL pattern (attach via Runtime plugin system)
- Do not pull D3D11 or Editor concrete types here

## Typical feature touches

| Change | Start here |
|--------|------------|
| Play/stop/loop API | `AudioPlayer` |
| New sound asset type | `FTSound`, editor supported resources if needed |
| Asset loading | `ResourceManager` (Sound) |

## Build verify

`Engine/Sound/Sound.vcxproj` only unless Runtime registration changes.

## Deep detail

`docs/agent/modules/EngineRuntime.md` — resource pack and component patterns.