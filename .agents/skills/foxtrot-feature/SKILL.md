---
name: foxtrot-feature
description: Plan FoxtrotEngine or Game features with sub-feature checklist, module/build mapping, and token-light context loading. Use before implementing new behavior or sizable changes.
---

# Foxtrot feature planning

## When to use

- New or materially changed engine or game behavior
- Before writing code in a fresh chat (keeps exploration on-demand)

## Find the specification

The implementation vault is `C:/Users/jbpar/OneDrive/00_Projects/GooCat_2025_01_BunkeredHenry/Implementations`. Read its `AGENTS.md` first. Paths beginning with `Docs/` below refer to the vault. Paths beginning with `docs/agent/` refer to the engine checkout.

Use the named file or resolve it under `Docs/Features/`. Search the owning project (`FoxtrotEngine/` or `KillModule Scripts/`) and its counterpart under `Docs/Features/Done/` before creating a note. Root-level feature pages may be outlines or indexes. Preserve the distinction between proposed and approved behavior. Use `Docs/Templates/FeatureTemplate.md` for new specs.

Use `Docs/Architecture.md` and the relevant `Docs/Systems/` guide for ownership. Consult `Docs/CodingStandards.md` and `Docs/MemoryManagement.md` when relevant. Confirm symbols and build ownership in the current solution.

## Token rules

1. Do **not** read all of `docs/ARCHITECTURE.md` — use `docs/agent/INDEX.md` and at most **one** module doc from `docs/agent/modules/` if it exists.
2. Use **grep/codebase search** for symbols instead of listing entire directories.
3. Produce the checklist **before** editing files.

## Steps

### 1. Restate the feature (one paragraph)

Include: runtime vs editor, game-only vs engine DLL, persistence (.chunk or not).

### 2. Sub-feature table (required output)

| # | Sub-feature | DLL / area | Files, symbols and criteria | Build verify |
|---|-------------|------------|-------------------------|--------------|
| 1 | … | Core.dll | Core runtime sources | Core.vcxproj |

Notify the developer explicitly: **“Sub-features for approval”** and wait for course corrections if the user asked for plan-only.

### 3. Convention gates

Check each applies:

- [ ] Correct module (no Game → D3D11 concrete includes)
- [ ] **One class per file pair**. Give each new or refactored C++ class its own `<ClassName>.h` and `<ClassName>.cpp` in matching `include/` and `src/` subdirectories. This includes Actor components, DebugShapes and shared base classes. List each pair in the plan.
- [ ] Put the class declaration in its header and the implementation and any script registration in its source. Keep required template definitions visible or explicitly instantiate supported types in the source. Keep shared free functions separate from class definitions.
- [ ] Update direct includes, the owning `.vcxproj` and its `.vcxproj.filters` when present. Preserve serialized names and remove obsolete aggregate references after a split.
- [ ] FTDS / `ChunkLoader` if serializing
- [ ] `DBG_NEW`, singleton pattern if adding managers
- [ ] Component lifecycle if new component
- [ ] Editor `Command` if editor-exposed mutation

### 4. Build plan

Use `Docs/BuildAndTest.md` and cross-check `docs/agent/build-matrix.md` against `FoxtrotEngine_DirectX.sln` and current project references.

- Core hosts EngineRuntime. Check `Engine/Core/RuntimeSources.vcxitems` and rebuild affected consumers.
- Game scripts belong to the sibling KillModule project that supplies `Game.dll`. Build Main for host integration as needed.
- Use `Foxtrot_Editor_Debug|x64` for editor work. Build the relevant consumers for interface changes to Renderer or InputSystem.

State the **single next MSBuild target** for sub-feature #1.

### 5. Implementation handoff

Implement **one sub-feature at a time**. After each slice:

- Run minimal build (or invoke `foxtrot-build-verify` when available)
- Fix compile errors before the next sub-feature

### 6. After feature lands

Record acceptance evidence in the owning vault spec when in scope. Keep the separate engine manifest optional. Propose `docs/agent/features/<slug>.md` (&lt;60 lines): behavior, files, chunk keys, checklist marked done. User reviews before treating as canonical.

## Out of scope for this skill

- Git commit/merge (use `commit-cpp-pairs`)
- Full solution builds without cause
- Installing or configuring pstack (see `docs/agent/pstack-vs-in-repo-index.md`)