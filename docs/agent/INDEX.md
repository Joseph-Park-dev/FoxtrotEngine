# Foxtrot agent router (on-demand)

**Do not paste this entire file into always-on rules.** Attach with `@docs/agent/INDEX.md` or let the agent read it once per task.

## Start here by task type

| Task | Attach skill | Read next |
|------|--------------|-----------|
| New engine/game feature | `.cursor/skills/foxtrot-feature/SKILL.md` | One `docs/agent/modules/*.md` + `build-matrix.md` |
| Compile after edits | `foxtrot-build-verify` (when added) | `build-matrix.md` |
| Git pair commits + develop | `.cursor/skills/SKILL.md` (commit-cpp-pairs) | — |
| DLL / dependency question | — | `docs/ARCHITECTURE.md` **§ Projects and ownership, Dependencies** only |
| Serialization / `.chunk` | — | Grep `ChunkKey`, `ChunkLoader` under `Engine/` |

## Module map (paths → DLL)

| Module | Folder | Output | Agent sheet |
|--------|--------|--------|-------------|
| Core | `Engine/Core/` | Core.dll | [`modules/Core.md`](modules/Core.md) |
| EngineRuntime | `Engine/EngineRuntime/` | EngineRuntime.dll | [`modules/EngineRuntime.md`](modules/EngineRuntime.md) |
| D3D11 | `Engine/D3D11/` | FoxtrotD3D11.dll | [`modules/D3D11.md`](modules/D3D11.md) |
| Game | `Engine/Game/` | Game.dll | *(no agent sheet — attach ARCHITECTURE § Game only)* |
| Editor | `Engine/Editor/` | Editor.dll | [`modules/Editor.md`](modules/Editor.md) |
| Main | `Engine/Main/` | Game.exe / FoxtrotEditor.exe | [`modules/Main.md`](modules/Main.md) |
| Physics2D | `Engine/Physics2D/` | Physics2D.dll | [`modules/Physics2D.md`](modules/Physics2D.md) |
| Sound | `Engine/Sound/` | Sound.dll | [`modules/Sound.md`](modules/Sound.md) |
| UI | `Engine/UI/` | UI.dll | [`modules/UI.md`](modules/UI.md) |
| Graphics | `Engine/Graphics/` | header utility | [`modules/Graphics.md`](modules/Graphics.md) |
| InputSystem | `Engine/InputSystem/` | header utility | [`modules/InputSystem.md`](modules/InputSystem.md) |
| Math | `Engine/Math/` | Math.lib | [`modules/Math.md`](modules/Math.md) |
| GenericData | `Engine/GenericData/` | GenericData.lib | [`modules/GenericData.md`](modules/GenericData.md) |

**Import rules (short):** Core ← everything; Runtime ← never FoxtrotD3D11/Editor/Game **libs**; Game ← Core only (+ runtime headers). Details: `docs/ARCHITECTURE.md`.

## Code patterns (pointers only)

- Allocations: `DBG_NEW` / raw delete; no `std::unique_ptr` for engine style
- Managers: `SINGLETON` / `GetInstance()`
- Component lifecycle: `Initialize` → `Setup` → `ProcessInput` → `Update` → `LateUpdate` → `Render`
- Data: `Common::FTDS::*`, `.chunk` via `ChunkLoader`, keys in `ChunkKey` namespaces
- Editor undo: `Command` + `CommandHistory`

## Feature manifests

Shipped features: `docs/agent/features/<slug>.md` (proposed after implementation, human-approved). Search before duplicating work.

## Solution

- `FoxtrotEngine_DirectX.sln` at repo root
- Prefer **minimal project build** per `build-matrix.md` (not full solution every turn)

## Intent and roadmap

- `docs/agent/MANUAL.txt` — human how-to for skills, modules, workflows
- `docs/intent/agent-optimized-codebase.md`
- `docs/agent/ROADMAP.md`
- `docs/agent/pstack-vs-in-repo-index.md`