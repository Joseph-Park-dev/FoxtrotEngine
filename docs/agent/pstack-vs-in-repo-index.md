# Spike: pstack vs in-repo agent index

**Decision default for FoxtrotEngine:** **in-repo thin index + Foxtrot-specific skills first**; **pstack optional** for rigorous multi-phase work, not for daily token budget.

## What pstack is

[pstack](https://github.com/cursor/plugins/tree/main/pstack) is a Cursor plugin: `/setup-pstack`, `/poteto-mode`, and ~20+ playbooks (feature, bug fix, hillclimb, shipping, etc.). It orchestrates skills, todos, multi-model routing, and verification discipline — aimed at **quality and parallelism**, not minimal context size.

Install: `/add-plugin pstack` (Cursor) or marketplace in Claude Code.

## What we need (from confirmed intent)

| Need | Best fit |
|------|----------|
| Foxtrot DLL boundaries, FTDS, chunks | **In-repo** module docs + existing `foxtrot-cpp-engine.mdc` |
| On-demand context, low tokens | **`docs/agent/INDEX.md`** + small module slices |
| Sub-feature checklist before code | **`foxtrot-feature` skill** (repo-owned) |
| implement → minimal MSBuild → fix | **`foxtrot-build-verify` + build-matrix** (repo-owned) |
| Hybrid manifest updates | **`docs/agent/features/*.md`** (repo-owned) |
| Large overnight / multi-PR rigor | **pstack `/poteto-mode`** (optional plugin) |

## Comparison

| Dimension | In-repo index + Foxtrot skills | pstack plugin |
|-----------|-------------------------------|---------------|
| Token cost (typical feature) | Low: attach 1 skill + 1 module doc | Higher when mode runs: playbooks pull multiple skills |
| Foxtrot specificity | High — you own the text | Generic engineering; must prepend Foxtrot constraints |
| Maintenance | Manifests updated with your code | Plugin updates via marketplace; fork if customized |
| Sub-feature planning | `foxtrot-feature` tailored to DLL/build matrix | `feature` playbook + generic data shape |
| Build verify on Windows MSBuild | Must encode in `build-matrix` | Not Foxtrot-aware out of the box |
| Multi-agent / overnight | Not included | Strong (`autonomous-run`, `autopilot-*`) |
| Commit style (pair `.h/.cpp`) | Existing `commit-cpp-pairs` skill | `opening-a-pr` / conventional commits — **different** |

## Recommendation

### Default workflow (token-optimized)

```
User: /foxtrot-feature Add <behavior>
      @docs/agent/INDEX.md (only if agent doesn't self-attach)

Agent: sub-features → module docs as needed → implement slice
       /foxtrot-build-verify (when skill exists)
       propose docs/agent/features/<slug>.md
```

### When to add pstack

Use pstack when **all** of these are true:

- Feature spans multiple sessions or stacked PRs
- You want playbook-driven todos and verification without writing custom orchestration
- Extra context cost is acceptable for that task

**Integration pattern (don't merge blindly):**

1. Install plugin; run `/setup-pstack` once locally.
2. For Foxtrot work, start with:  
   `/poteto-mode …` **and** attach `foxtrot-feature`.  
   First line of task: “FoxtrotEngine: obey `.cursor/rules/foxtrot-cpp-engine.mdc`; do not load full ARCHITECTURE — use `docs/agent/INDEX.md`.”
3. Keep **git landing** on `commit-cpp-pairs` for this repo unless you explicitly switch to pstack shipping for a GitHub-only flow.

### When pstack does **not** replace in-repo work

pstack does not know:

- `EngineRuntime` vs `Core` vs `FoxtrotD3D11.dll` import rules
- `DBG_NEW`, `SINGLETON`, `ChunkLoader` keys
- `Foxtrot_Editor_Debug` vs Debug solution configs
- Your develop + `--no-ff` merge policy

That knowledge must stay in **repo docs/skills** regardless of pstack.

## Experiment (30-minute spike)

1. **A — In-repo only:** New chat, rules only + `@docs/agent/INDEX.md` + `/foxtrot-feature` for a tiny task (e.g. document one component). Note turns to first sensible sub-feature list.
2. **B — pstack:** Same task with `/poteto-mode` + Foxtrot preamble above. Note tokens (rough: attachment size) and whether playbook steps fight Foxtrot conventions.
3. **Decide:** If B adds rigor without repeating architecture, use B for **large** tasks only; keep A as default.

## Verdict

| Layer | Choice |
|-------|--------|
| Always-on | `foxtrot-cpp-engine.mdc` only |
| On-demand navigation | `docs/agent/INDEX.md` + module slices |
| Planning / build | Foxtrot skills (this repo) |
| Optional orchestration | pstack `/poteto-mode` for big jobs |

No requirement to install pstack to meet the confirmed intent.