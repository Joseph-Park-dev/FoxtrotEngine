---
name: foxtrot-build-verify
description: After a Foxtrot code slice, run minimal MSBuild targets inferred from changed paths, fix compile errors, and report. Use after implementing a sub-feature.
---

# Foxtrot build verify

## When to use

- End of each implementation slice
- Before proposing commit or next sub-feature

## Build context

The implementation vault is `C:/Users/jbpar/OneDrive/00_Projects/GooCat_2025_01_BunkeredHenry/Implementations`. Read its `AGENTS.md` first. Paths beginning with `Docs/` below refer to the vault. Paths beginning with `docs/agent/` refer to the engine checkout.

Use `Docs/BuildAndTest.md` for configurations, host selection and smoke tests. If no vault is available, verify against the checkout and report the results directly.

## Steps

1. Check `git status --short`, staged and unstaged diffs, and new files against the pre-task baseline. Include only changes relevant to this sub-feature.
2. Compare `docs/agent/build-matrix.md` with `FoxtrotEngine_DirectX.sln` and the owning project. List the smallest set of compiled targets. Core hosts the runtime, KillModule provides `Game.dll`, and interface changes require actual consumers such as DX11Renderer or WinInputSystem.
   - **One class per file pair**. Check each new or refactored C++ class, including Actor components, DebugShapes and base classes, for a dedicated `<ClassName>.h` and `<ClassName>.cpp` under matching `include/` and `src/` paths. Check the declaration and implementation, including template visibility or explicit instantiations.
   - Confirm each pair appears once as `ClInclude` and `ClCompile` in the evaluated project and in its filters file when present. Count imported items from `Engine/Core/RuntimeSources.vcxitems` once. Check for stale includes or project entries, duplicate registrations and missing sources. A passing build alone can miss unreferenced files.
   - For a component split, verify the original serialized types still load and attach to the expected Actors. Run the relevant chunk or registration smoke test when available. Report any pairing or registration issues alongside the build result.
3. Run MSBuild for those projects. Use `Debug|x64` for runtime and `Foxtrot_Editor_Debug|x64` for editor work. Check both if both hosts are affected.
4. On failure: fix **first** error, rebuild **same** project; do not expand scope.
5. Run relevant tests and report project, host, configuration, observed results and unresolved errors. For a feature implementation, update the owning note under `Docs/Features/` with each command or scenario, evidence, and status (`Pass`, `Fail`, `Blocked`, `Not run`). Keep unverified criteria unchecked. A build alone cannot verify gameplay. For a build-only request, report without editing notes.

## Token rules

- Do not paste full build logs into chat; summarize errors with file:line and message.
- Do not build the entire solution unless bootstrap/shared props or multiple DLLs require it.

## Out of scope

- Git commit (use `commit-cpp-pairs`)
- Feature planning (use `foxtrot-feature`)