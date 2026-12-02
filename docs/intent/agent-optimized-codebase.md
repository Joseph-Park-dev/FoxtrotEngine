# Intent: Agent-optimized FoxtrotEngine workspace

**Status:** Confirmed (2026-12-02)  
**Owner:** JungBae

## Outcome

A **skill-first, token-conscious** setup so AI agents understand FoxtrotEngine and game code in context, follow engine conventions, and deliver features with less back-and-forth.

## User

JungBae — engine and **game** feature work in Cursor on Windows / DirectX 11.

## Why now

Agents repeatedly miss **module boundaries and Foxtrot patterns** (FTDS, singletons, chunk I/O, DLL boundaries). That wastes **time and tokens** on rediscovery and wrong diffs.

## Success criteria

1. **Shorter time to correct output** on new engine/game features.
2. **Lower prompt and context cost** — especially repeated “how does this engine work?” turns.
3. **Sub-feature checklist** surfaced before implementation (what to touch: DLL, chunk keys, editor, build targets).
4. **Repeatable verify loop** as scope grows: implement slice → minimal local build → fix → next slice.

## Constraints

- **Token usage is critical.**
- **Always-on:** thin conventions only (e.g. `.cursor/rules/foxtrot-cpp-engine.mdc`).
- **On-demand:** topic skills, `docs/agent/` manifests, grep/code search; **pstack optional** as an orchestration layer, not mandatory.

## Knowledge model (hybrid)

| Layer | Content | Maintenance |
|-------|---------|-------------|
| Stable | C++ conventions, naming, lifecycle | Rare manual edits to rules |
| Architecture | DLL graph, forbidden imports | Update when solution layout changes (`docs/ARCHITECTURE.md`) |
| Feature-scoped | Manifests under `docs/agent/features/` | Agent proposes after feature lands; developer reviews |
| Workflow | Git pair commits (existing skill), build-verify skill | Version with repo |

## Build automation (in scope)

Agent workflow skill: after planning sub-features, each slice ends with the **minimum MSBuild target** for touched projects, then compile-fix before continuing. Not a replacement for full CI.

## Explicitly out of scope

- Re-architecting the engine for agent ergonomics.
- Mandatory pstack install or multi-model pipelines.
- One giant always-loaded knowledge blob.
- Fully unattended updates to manifests or plans without human review.
- Replacing the existing C++ pair-commit skill unless it fits manifest updates.

## Downstream artifacts

- [Agent skill roadmap](../agent/ROADMAP.md)
- [pstack vs in-repo index spike](../agent/pstack-vs-in-repo-index.md)
- [On-demand router index](../agent/INDEX.md)