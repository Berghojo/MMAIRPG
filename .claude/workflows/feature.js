export const meta = {
  name: 'feature',
  description: 'MMAIRPG: plan, implement, test, independently review and fix a feature or bug fix',
  whenToUse: 'Non-trivial engine/game changes where an independent, adversarially verified review is worth ~6-12 agents. Pass the task as args (string).',
  phases: [
    { title: 'Plan', detail: 'one planner reads the code and fixes the scope' },
    { title: 'Implement', detail: 'one implementer works on a branch, keeps tools/check.sh green, adds tests' },
    { title: 'Review', detail: 'two independent lenses, each finding challenged by a skeptic' },
    { title: 'Fix', detail: 'apply confirmed findings, re-check (max 2 rounds)' },
  ],
}

const task = typeof args === 'string' ? args : (args && args.task) || ''
if (!task) throw new Error('feature workflow: pass the task description as args, e.g. args: "Add impostors for distant trees"')

const PLAN = {
  type: 'object',
  properties: {
    branch: { type: 'string', description: 'branch name to create, e.g. feat/tree-impostors' },
    summary: { type: 'string' },
    steps: { type: 'array', items: { type: 'string' } },
    files: { type: 'array', items: { type: 'string' } },
    invariants_touched: { type: 'array', items: { type: 'string' }, description: 'CLAUDE.md invariants at risk (heightfield, FrameUbo, bindings, determinism, depth)' },
    tests: { type: 'array', items: { type: 'string' } },
    needs_user_decision: { type: 'string', description: 'empty unless the task is ambiguous enough that implementing would be a guess' },
  },
  required: ['branch', 'summary', 'steps', 'files', 'invariants_touched', 'tests', 'needs_user_decision'],
}
const IMPL = {
  type: 'object',
  properties: {
    summary: { type: 'string' },
    check_output: { type: 'string', description: 'last tools/check.sh output, verbatim' },
    green: { type: 'boolean' },
    unverified: { type: 'array', items: { type: 'string' }, description: 'what could not be verified here (rendering, linking, GPU timing)' },
  },
  required: ['summary', 'check_output', 'green', 'unverified'],
}
const FINDINGS = {
  type: 'object',
  properties: {
    findings: {
      type: 'array',
      items: {
        type: 'object',
        properties: {
          file: { type: 'string' }, line: { type: 'integer' },
          problem: { type: 'string' }, scenario: { type: 'string' }, fix: { type: 'string' },
          severity: { type: 'string', enum: ['high', 'medium', 'low'] },
        },
        required: ['file', 'line', 'problem', 'scenario', 'fix', 'severity'],
      },
    },
  },
  required: ['findings'],
}
const VERDICT = {
  type: 'object',
  properties: { refuted: { type: 'boolean' }, reason: { type: 'string' } },
  required: ['refuted', 'reason'],
}

const LENSES = [
  { key: 'correctness', prompt: 'C++ correctness and GL usage: UB, lifetimes, races in job-system code, missing glMemoryBarrier bits after compute writes, ring-buffer/fence misuse, depth conventions, per-frame allocations in the renderer.' },
  { key: 'consistency', prompt: 'Cross-language and architectural consistency: Heightfield::height vs Heightfield::glsl(), Renderer::FrameUbo vs the std140 Frame block, binding indices and SSBO layouts in C++ vs shader strings, GLSL that would fail to compile (shader strings are not checked by the C++ build), GL/GLFW leaking into mm_core/mm_game_logic, nondeterminism in sim/generation, missing or weak tests for the new logic.' },
]

// ---------------------------------------------------------------------------------------------
phase('Plan')
const plan = await agent(
  `You are planning a change to MMAIRPG (C++20/OpenGL 4.5 game engine). Task:\n\n${task}\n\n` +
  'Read the relevant code and README "Naechste Schritte". Do not edit files. Produce a concrete plan: ' +
  'a branch name, ordered implementation steps small enough to keep tools/check.sh green after each, ' +
  'files to touch/create (new .cpp files must go into the right CMake target), the CLAUDE.md invariants at risk, ' +
  'and the unit tests to add (only GPU-free code is testable). Fill needs_user_decision only if a reasonable ' +
  'engineer could not proceed without asking.',
  { phase: 'Plan', schema: PLAN })
if (!plan) throw new Error('planner failed')
if (plan.needs_user_decision) return { status: 'needs_user_decision', question: plan.needs_user_decision, plan }
log(`Plan: ${plan.steps.length} steps on ${plan.branch}`)

phase('Implement')
const impl = await agent(
  `Implement this change to MMAIRPG.\n\nTask: ${task}\n\nPlan:\n${JSON.stringify(plan, null, 2)}\n\n` +
  `Create and switch to branch ${plan.branch} first (git switch -c; if it exists, switch to it). Implement step by step, ` +
  'running tools/check.sh after each step (use --no-client while only core/sim code changed). Add the planned tests ' +
  '(tests/test.hpp framework, German ASCII test names). Update README.md (German) if user-visible behaviour or CLI flags change. ' +
  'Do NOT commit. Report honestly: green only if the final tools/check.sh run passed; list what you could not verify ' +
  '(e.g. rendering without a GPU, linking without GLFW).',
  { phase: 'Implement', schema: IMPL })
if (!impl) throw new Error('implementer failed')

// ---------------------------------------------------------------------------------------------
const rounds = []
let confirmed = []
for (let round = 1; round <= 2; round++) {
  const reviewed = await pipeline(
    LENSES,
    lens => agent(
      `Review the uncommitted changes in MMAIRPG (git diff HEAD plus untracked files from git status) for this task:\n${task}\n\n` +
      `Your lens: ${lens.prompt}\n\nRead touched functions in full. Report only defects you would bet on, with file:line, a concrete ` +
      'triggering scenario and the fix. No style nits. Do not edit files.',
      { phase: 'Review', label: `review:${lens.key}#${round}`, schema: FINDINGS }),
    (res, lens) => parallel((res ? res.findings : []).map((f, i) => () =>
      agent(
        `A reviewer claims this defect in the uncommitted MMAIRPG changes:\n${JSON.stringify(f, null, 2)}\n\n` +
        'Try to REFUTE it: read the code at and around the location, follow callers/callees and the shader strings. ' +
        'refuted=true if the scenario cannot happen, the code already handles it, or you are not convinced. Do not edit files.',
        { phase: 'Review', label: `verify:${lens.key}#${round}.${i}`, schema: VERDICT, effort: 'high' })
        .then(v => (v && !v.refuted ? { ...f, lens: lens.key, why_real: v.reason } : null)))),
  )
  confirmed = reviewed.flat().filter(Boolean)
  log(`Round ${round}: ${confirmed.length} confirmed finding(s)`)
  rounds.push({ round, confirmed })
  if (!confirmed.length) break

  phase('Fix')
  const fixed = await agent(
    `Fix these verified review findings in the uncommitted MMAIRPG changes (task: ${task}):\n${JSON.stringify(confirmed, null, 2)}\n\n` +
    'Add a regression test where the defect is in GPU-free code. Run tools/check.sh until green. Do NOT commit.',
    { phase: 'Fix', label: `fix#${round}`, schema: IMPL })
  if (fixed) Object.assign(impl, { green: fixed.green, check_output: fixed.check_output, unverified: [...new Set([...impl.unverified, ...fixed.unverified])] })
}

return {
  status: impl.green && !confirmed.length ? 'ready_to_commit' : 'needs_attention',
  branch: plan.branch,
  plan: plan.summary,
  implementation: impl.summary,
  check: impl.check_output,
  unverified: impl.unverified,
  review_rounds: rounds,
  open_findings: confirmed,
  next: 'Inspect git diff, then commit on the branch (the workflow never commits or pushes).',
}
