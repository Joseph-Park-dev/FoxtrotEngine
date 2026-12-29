---
author: "[Feature author]"
tags:
  - Feature
  - Engine
  - Open
updated: "[Local ISO 8601 timestamp with UTC offset]"
---

# [Feature name]

> **Author** — Copy this file, set the author and timestamp, then fill in **Goal**, **Features**, and **Acceptance criteria**. For a Kill Module script, change the `Engine` tag to `Game`. Add or remove rows as needed.
>
> **Agent** — Check existing behavior first. Fill in the relevant technical sections and remove unused prompts. Keep assumptions separate from requirements. For a plan-only request, stop after the plan.

## Goal

[Who needs this? Describe what happens today, what should change, and why it matters.]

- **Where** — [Standalone game, editor viewport, editor Game window, or a specific combination]
- **Reproduce** — [Project, scene or `.chunk`, Actor or tool, starting state, and shortest sequence of actions]
- **Scope** — [Engine capability, game rule, or both. Name the affected projects and what must remain unchanged.]
- **Persistence** — [Session only, scene `.chunk`, premade, or project/editor settings]

## Features

- [ ] **F1** — When [trigger] occurs while [conditions hold], [observable change]. The action ends when [condition].
- [ ] **F2** — If [input repeats, a dependency is missing, or the action is interrupted], [fallback and recovery].
- [ ] **F3** — On [pause, stop, scene change, or reuse], [state to preserve or reset].

**Tuning** — [Values, units, bounds, defaults, and who can edit them. State timing or performance limits only when required.]

## Acceptance criteria

- [ ] **AC1 · F1** — Given [fixture], when [action], then [observable result with a value, count, or tolerance].
- [ ] **AC2 · F2** — Given [boundary case], when [trigger], then [expected result and side effects that must not occur].
- [ ] **AC3 · F3** — After [transition], repeat [action] and verify [state and existing behavior].

> Example from `Engine/UI/src/Component/Button.cpp` — Clone a pressed button. Before the next input pass, both `IsHovered()` and `IsPressed()` must return false on the clone. Repeat with a disabled button and verify that `Interactable` stays off.

## Dependencies

- **Required first** — [Feature note or API, its owner, and the behavior this feature needs. Use vault-relative wikilinks for linked notes.]
- **Existing support** — [Repository-relative path and symbol that already cover part of the request]
- **Missing behavior** — [Smallest verified gap, affected caller, and any unresolved design choice]

## Code flow

Trace one real path before proposing a new class. Start with `docs/agent/INDEX.md` and at most one relevant module sheet. Resolve outdated paths using `FoxtrotEngine_DirectX.sln`, project references, and the current source.

1. [Input, event, or editor command] enters [callback and owning module].
2. [Actor, component, or service] changes [state] during [frame phase]. [Who gates execution when playback stops?]
3. [Consumer] observes [result]. [Who unregisters, releases, or resets the state, and when?]

Keep only the integration checks that apply.

| Area | Decision to record |
| --- | --- |
| Runtime | `Core.dll` hosts both Core and EngineRuntime. Check `FTCore::RunFrames` and the plugin callback. Plugin updates can continue while gameplay is stopped. |
| Component | Match `GetName()` to the `SetComponentFactory` key. Check editor Add Components and `ActorData::LoadComponents` independently. Look for missing or duplicate registrations after refresh. |
| Game script | The solution's KillModule project supplies `Game.dll`. Identify the `Game::Script` owner, stable `NAME`, `REGISTERED_SCRIPT` site, and fields copied by `CopyFieldsTo`. |
| Actor lifetime | Distinguish first initialization, `CloneTo`, and pooled reuse. `ObjectPoolManager` calls `Setup` on reactivation. What must reset without duplicating subscriptions? |
| Scene data | List the pack and `ChunkKey`, matching `SaveProperties` and `LoadProperties` calls, keyed or positional reads, and fallback for older chunks. Test editor save/reopen and standalone load. |
| Editor | Name the inspector control, `FOXTROT_EDITOR` guard, and `ICommandHistory` operation. Define the result of undo, redo, and stopping Play. |
| Input | Specify press, hold, and release behavior through `InputSystem::IInputDevice`. Check the Windows implementation in `WinInputSystem`. |
| Rendering | Use `Renderer` interfaces from game code. Identify the `DX11Renderer` pass, camera, coordinate space, and when transient draws clear across views. |
| Plugin boundary | Check `Engine/Main/src/ModuleHost.cpp` and `DLL List.ftconfig`. Identify the exported API, consumers, compatibility, and cleanup before unload or supported reload. |

## Base Class

[Existing base type and inherited behavior to preserve]

## Fields

| Field and C++ type | Owner and lifetime | Default and units | Storage key or transient | Clone and reuse |
| --- | --- | --- | --- | --- |
| `[mField]` | [Owner] | [Value] | [Key or transient] | [Copy, reset, or rebind] |

## Methods

- [ ] `[Class::Method(parameters)]`
    - [ ] [Caller, inputs, result, side effects, and failure behavior]

## Deleted Methods

[Removed or replaced method, affected callers, and compatibility plan]

## Sub-features for approval

Before editing code, follow `foxtrot-feature` and order the work by dependency. Give each new or refactored class its own `include/…/ClassName.h` and `src/…/ClassName.cpp` pair.

| # | Sub-feature and criteria | DLL or area | Files and symbols | Smallest build target and check |
| --- | --- | --- | --- | --- |
| 1 | [Change, AC1] | [Owner] | [Paths and symbols] | [Project, configuration, test] |

**First build** — `msbuild "[relative project path].vcxproj" /p:Configuration=Debug /p:Platform=x64`

Use `Foxtrot_Editor_Debug` for editor work. For an interface-only project, choose a compiled consumer.

## Related errors

[Error note, failing check, and next action. Remove this section if none.]

## Verification

1. Match local C++17, FTDS, `DBG_NEW`, and singleton cleanup conventions. Keep each new script registration in its class's source file.
2. Check direct includes, `.vcxproj` entries, and `.vcxproj.filters` where present. Core imports `Engine/Core/RuntimeSources.vcxitems`. Verify each source compiles exactly once.
3. Follow `foxtrot-build-verify` after each sub-feature. Cross-check `docs/agent/build-matrix.md` against live projects. Fix the first error and retry the same target. Rebuild affected consumers after interface changes.
4. Run each scenario in `Game.exe`, `FoxtrotEditor.exe`, or a focused test as appropriate. Record observations separately from build success.

| Check | Configuration and command or steps | Actual result and evidence | Status |
| --- | --- | --- | --- |
| Build | [Target and configuration] | [Output or first error] | Not run |
| AC1 | [Fixture and steps] | [Observation] | Not run |
| AC2 | [Boundary case] | [Observation] | Not run |
| AC3 | [Regression check] | [Observation] | Not run |

Report changed files, assumptions, results, and blockers. Keep unverified boxes unchecked. Replace `Open` with `Closed` only after all required checks pass. Refresh `updated` on every edit.
