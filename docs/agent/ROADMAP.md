# Foxtrot agent skills — roadmap

Token strategy: **nothing below is always-on except** `.cursor/rules/foxtrot-cpp-engine.mdc`. Attach skills with `/` or `@` when starting work.

## Phase 0 — Done in this pass

| Artifact | Purpose | Approx. load cost |
|----------|---------|-------------------|
| `docs/intent/agent-optimized-codebase.md` | Shared intent / boundaries | On-demand |
| `docs/agent/INDEX.md` | Router: where to look, which skill to attach | On-demand (~1–2k tokens) |
| `docs/agent/pstack-vs-in-repo-index.md` | Plugin vs in-repo decision | On-demand |
| `.cursor/skills/foxtrot-feature/SKILL.md` | Plan sub-features + map builds | Per feature task |

## Phase 1 — Thin knowledge spine (1–2 sessions)

### 1.1 `docs/agent/modules/*.md` (one file per DLL, &lt;80 lines each)

**Done:** all solution modules **except Game** — see `docs/agent/INDEX.md` module table (`Core`, `EngineRuntime`, `D3D11`, `Editor`, `Main`, plugin DLLs, `Graphics`, `InputSystem`, `Math`, `GenericData`).

Split from `docs/ARCHITECTURE.md`; each file lists:

- Path under `Engine/<Module>/`
- Public surface (key folders: Actor, Scene, Plugin, …)
- **Must not** import / link (copy from architecture rules)
- Typical components or systems
- Chunk / serialization touchpoints if any

**Modules (priority order):** Core, EngineRuntime, D3D11, Game, Editor, Physics2D, Sound, UI, Main.

### 1.2 `docs/agent/build-matrix.md`

Single table: **change type → MSBuild command → projects**.

Example rows:

| If you touch… | Build (x64 Debug) | Notes |
|---------------|-------------------|--------|
| `Engine/Core/**` | Core + dependents | Runtime, D3D11, Game, Editor |
| `Engine/EngineRuntime/**` | EngineRuntime + D3D11 + Main smoke | Game via runtime API only |
| `Engine/Game/**` | Game.dll + Main | No renderer concrete types in Game |
| `Engine/Editor/**` | Editor + Foxtrot_Editor_Debug config | See solution config |
| `Engine/D3D11/**` | FoxtrotD3D11 + Main | |

Use `FoxtrotEngine_DirectX.sln` and `msbuild` with `/t:ProjectName` or project paths from `.vcxproj`.

### 1.3 Trim `docs/ARCHITECTURE.md` cross-link

Add at top: “Agents: start at `docs/agent/INDEX.md`; read module slice only.”

## Phase 2 — Workflow skills (attach per task)

| Skill path | When to attach | Output |
|------------|----------------|--------|
| `foxtrot-feature` | New/changed behavior | Sub-feature table + build plan |
| `foxtrot-build-verify` (new) | After each implementation slice | MSBuild log summary, fix loop |
| `commit-cpp-pairs` (existing) | Before merge | Pair commits + develop merge |

### `foxtrot-build-verify` (to author)

- Read `docs/agent/build-matrix.md`
- Run minimal project set for staged files (from `git diff --name-only`)
- On failure: parse first compiler error, fix, rebuild same target
- Stop after green build for current slice (do not build entire solution unless Main/bootstrap changed)

### `foxtrot-chunk-keys` (optional, if serialization heavy)

- Pointer to `Common::ChunkKey` namespaces in code
- Checklist: loader, saver, editor inspector, premade data

## Phase 3 — Feature manifests (hybrid maintenance)

After a feature ships:

1. Agent proposes `docs/agent/features/<feature-slug>.md`:
   - One-paragraph behavior
   - Files / DLLs touched
   - Sub-features checklist (checked off)
   - Chunk keys / editor commands if any
2. Developer approves in PR or quick edit.

Keep each manifest **&lt;60 lines** so attaching one feature doc is cheap.

## Phase 4 — Optional pstack integration

See [pstack-vs-in-repo-index.md](./pstack-vs-in-repo-index.md).

**If adopted:** use `/poteto-mode` **only** for large multi-PR features; prepend “Follow Foxtrot: attach `foxtrot-feature` + read `docs/agent/INDEX.md` only.”  
**Do not** duplicate pstack playbooks inside repo unless forked.

## Phase 5 — Measure (lightweight)

Track informally for 2–4 weeks:

- Turns until first compilable diff
- Whether agent attached module doc without being told
- Subjective: “re-explained DLL boundary” yes/no

Optional: note token-heavy chats where agent read full `ARCHITECTURE.md` — tighten INDEX routing.

## Suggested first implementation order

1. `build-matrix.md` + `foxtrot-build-verify` skill (immediate compile feedback).
2. `modules/EngineRuntime.md` + `modules/D3D11.md` (highest wrong-diff rate).
3. First real `docs/agent/features/*.md` from your next shipped feature.

## Game vs engine

Same on-demand stack. Game work adds:

- Attach `docs/agent/modules/Game.md`
- Sub-features often span Game.dll + EngineRuntime (callbacks) + D3D11 (if rendering) + Editor (if tooling)

No separate game-only rule file unless game-specific conventions diverge.