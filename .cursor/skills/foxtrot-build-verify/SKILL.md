---
name: foxtrot-build-verify
description: After a Foxtrot code slice, run minimal MSBuild targets inferred from changed paths, fix compile errors, and report. Use after implementing a sub-feature.
---

# Foxtrot build verify

## When to use

- End of each implementation slice
- Before proposing commit or next sub-feature

## Steps

1. Run `git diff --name-only` (and untracked paths if relevant).
2. Open `docs/agent/build-matrix.md` and list **minimal** `.vcxproj` targets.
3. Run MSBuild for those projects (x64 Debug unless the task specifies editor config).
4. On failure: fix **first** error, rebuild **same** project; do not expand scope.
5. Report: projects, configuration, success/failure, remaining errors.

## Token rules

- Do not paste full build logs into chat; summarize errors with file:line and message.
- Do not build the entire solution unless bootstrap/shared props or multiple DLLs require it.

## Out of scope

- Git commit (use `commit-cpp-pairs`)
- Feature planning (use `foxtrot-feature`)