# Module: Editor.dll

**Path:** `Engine/Editor/` · **Project:** `Editor.vcxproj`  
**Output:** `Editor.dll` (ImGui tooling; **not** built in plain Debug/Release solution configs by default)

## Role

Editor UI, scene editing, gizmos, inspector wiring, editor-specific components mirroring D3D11 render types, chunk load for editor scenes, **undo/redo** (`Command`, `CommandHistory`).

## Folder map

| Area | Include | Source |
|------|---------|--------|
| Commands / undo | `include/Command.h`, `CommandHistory.h` | `src/Command.cpp`, `CommandHistory.cpp` |
| Actor edits | `include/ActorCommand.h` | `src/ActorCommand.cpp` |
| Scene | `include/EditorScene.h`, `EditorSceneManager.h` | `src/EditorScene.cpp`, `EditorSceneManager.cpp` |
| UI layers | `include/EditorLayer.h`, `EditorElement.h` | `src/EditorLayer.cpp`, … |
| Gizmo / camera | `include/EditorGizmo.h`, `EditorCamera.h` | `src/EditorGizmo.cpp`, … |
| Editor components | `include/Component/Graphics/` | — (wrappers for D3D11 types) |
| Registry | `include/ComponentRegistry.h` | `src/ComponentRegistry.cpp` |
| Plugin | `include/Plugin/FTCoreEditor.h` | `src/Plugin/D3D11Editor.cpp` |
| Chunks | `include/ChunkLoader.h` | `src/ChunkLoader.cpp` |

## Links

- **Imports:** FoxtrotD3D11, EngineRuntime, Core (editor **may** use concrete backend types for tooling)
- **Must not** be treated as a portable backend-independent API
- **EXE:** `FoxtrotEditor.exe` from Main with `Foxtrot_Editor_Debug`

## Agent conventions

- Mutations that should undo: subclass `Command`, push via `CommandHistory::GetInstance()`
- Presentation/input: editor HWND vs game HWND — see ARCHITECTURE cursor/presentation §

## Typical feature touches

| Change | Start here |
|--------|------------|
| New inspector / menu | `EditorLayer`, `EditorPluginMenu.cpp` |
| New editor-only component UI | `Component/Graphics/Editor*.h` pattern |
| Scene tool | `EditorSceneManager`, `EditorTransform` |
| Resource browser | `Manager/ResourceManager` (editor) |

Runtime gameplay logic stays in EngineRuntime/Game; GPU drawing stays in D3D11.

## Build verify

`Engine/Editor/Editor.vcxproj` with `/p:Configuration=Foxtrot_Editor_Debug` / `x64`. Also build D3D11 + EngineRuntime when shared editor/runtime surfaces change.

## Deep detail

`docs/ARCHITECTURE.md` — startup step 5, shutdown step 2, editor presentation notes.