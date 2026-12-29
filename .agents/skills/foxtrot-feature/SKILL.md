---
name: foxtrot-feature
description: Plan FoxtrotEngine or Game features with sub-feature checklist, module/build mapping, and token-light context loading. Use before implementing new behavior or sizable changes.
---

# Foxtrot feature planning

## When to use

- New or materially changed engine or game behavior
- Before writing code in a fresh chat (keeps exploration on-demand)

## Token rules

1. Do **not** read all of `docs/ARCHITECTURE.md` — use `docs/agent/INDEX.md` and at most **one** module doc from `docs/agent/modules/` if it exists.
2. Use **grep/codebase search** for symbols instead of listing entire directories.
3. Produce the checklist **before** editing files.

## Steps

### 1. Restate the feature (one paragraph)

Include: runtime vs editor, game-only vs engine DLL, persistence (.chunk or not).

### 2. Sub-feature table (required output)

| # | Sub-feature | DLL / area | Key types/files (guess) | Build verify |
|---|-------------|------------|-------------------------|--------------|
| 1 | … | e.g. EngineRuntime | … | e.g. EngineRuntime |

Notify the developer explicitly: **“Sub-features for approval”** and wait for course corrections if the user asked for plan-only.

### 3. Convention gates

Check each applies:

- [ ] Correct module (no Game → D3D11 concrete includes)
- [ ] FTDS / `ChunkLoader` if serializing
- [ ] `DBG_NEW`, singleton pattern if adding managers
- [ ] Component lifecycle if new component
- [ ] Editor `Command` if editor-exposed mutation

### 4. Build plan

Use `docs/agent/build-matrix.md` when present. Otherwise infer from `docs/agent/INDEX.md`:

- Touch Core → rebuild Core and direct dependents
- Touch Game only → Game + Main
- Touch Editor → Editor project + Foxtrot_Editor_Debug config when relevant

State the **single next MSBuild target** for sub-feature #1.

### 5. Implementation handoff

Implement **one sub-feature at a time**. After each slice:

- Run minimal build (or invoke `foxtrot-build-verify` when available)
- Fix compile errors before the next sub-feature

### 6. After feature lands

Propose `docs/agent/features/<slug>.md` (&lt;60 lines): behavior, files, chunk keys, checklist marked done. User reviews before treating as canonical.

## Out of scope for this skill

- Git commit/merge (use `commit-cpp-pairs`)
- Full solution builds without cause
- Installing or configuring pstack (see `docs/agent/pstack-vs-in-repo-index.md`)