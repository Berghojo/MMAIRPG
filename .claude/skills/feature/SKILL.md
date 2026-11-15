---
name: feature
description: Develop a feature or fix in MMAIRPG end to end with the project's agent loop - branch, plan, implement in small green steps, add tests, independent review, verify, commit. Use for any non-trivial change ("add X", "implement the next README step", "fix bug Y").
argument-hint: <what to build or fix>
---

Task: $ARGUMENTS

1. **Scope.** If not on a feature branch, create one (`git switch -c <type>/<short-name>`).
   Read the code you'll touch and the README "Nächste Schritte". Write a short plan: files, new
   types/functions, which layer each piece belongs to (sim logic in mm_game_logic so it's testable;
   GL only in mm_gfx), and how you'll verify it. For a large or ambiguous task, show the plan to
   the user before implementing.
2. **Implement in slices.** After each slice run `tools/check.sh` (or `--no-client` while working
   purely on core/sim). Keep it green; don't stack untested slices. Mind the C++/GLSL invariants in
   CLAUDE.md whenever you touch heightfield, FrameUbo, bindings or shaders.
3. **Tests.** New logic gets tests in `tests/` (delegate to the `test-writer` subagent when the
   test design is non-trivial). Bug fixes get a regression test that fails without the fix.
4. **Review.** Delegate to the `cpp-reviewer` subagent with a one-paragraph summary of the intent.
   Fix confirmed findings; if you disagree with one, say why in your report.
5. **Verify rendering** if shaders/renderer changed: `/screenshot` or the `render-verifier`
   subagent. If no GPU is available, list rendering as unverified.
6. **Finish.** Update README (German) if user-visible behaviour, controls, CLI flags or
   architecture changed. Commit with an English imperative subject and a why-focused body. Don't
   push or open a PR unless asked.

Report: what changed, check.sh result, review outcome, what remains unverified.

For a bigger task where parallel, independent review is worth the cost, the user can instead run
the saved multi-agent workflow `feature` (see `.claude/workflows/feature.js`).
