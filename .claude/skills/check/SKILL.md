---
name: check
description: Run the MMAIRPG quality gate (-Werror build, unit tests, client compile check) and fix what it reports. Use before saying a change works, before committing, or when asked to "build", "test" or "check".
---

Agents run `tools/check.sh --static` (no GPU: adds cppcheck + shader validation on llvmpipe). Otherwise run `tools/check.sh` (add `--no-client` for a quick core-only loop while iterating on sim code,
`--client` to insist on a real client link where GLFW is installed).

- Green: report the three `ok:` lines verbatim, nothing more.
- Red: the output already contains only the relevant compiler errors / failing tests; the full log
  is in `build-check/check.log`. Fix the cause (not the warning flags, not the test expectation —
  unless the test is genuinely wrong, in which case say why), then run it again.
- If check.sh printed `skip:` or the client was only syntax-checked, say so in your report: link
  errors and runtime/shader behaviour are then unverified.
