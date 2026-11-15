export const meta = {
  name: 'review',
  description: 'MMAIRPG: multi-lens review of uncommitted changes or a branch, each finding adversarially verified',
  whenToUse: 'Before committing or merging larger engine changes. args: optional base ref (default: uncommitted changes vs HEAD), e.g. "main".',
  phases: [
    { title: 'Review', detail: 'four lenses in parallel' },
    { title: 'Verify', detail: 'two skeptics per finding; survives only if neither refutes' },
  ],
}

const base = typeof args === 'string' && args ? args : ''
const scope = base
  ? `the changes on the current branch relative to ${base} (git diff ${base}...HEAD, plus uncommitted changes)`
  : 'the uncommitted changes (git diff HEAD plus untracked files from git status)'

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
  { key: 'cpp', prompt: 'C++ correctness: UB, lifetimes/dangling references, integer overflow in hashing or index math, races in job-system code, uninitialized members, exception safety in resource wrappers.' },
  { key: 'gl', prompt: 'OpenGL usage: missing/insufficient glMemoryBarrier bits after compute writes, ring-buffer writes into regions still in flight, wrong DSA targets/formats, depth conventions (camera reverse-Z GREATER/clear 0, shadows LESS/clear 1), state leaking between passes, GL objects or heap buffers created per frame.' },
  { key: 'glsl-sync', prompt: 'C++/GLSL consistency: Heightfield::height vs Heightfield::glsl(), Renderer::FrameUbo vs the std140 Frame block (order, padding), binding points and SSBO struct layouts on both sides, and GLSL in the shader strings that would fail to compile or produce NaNs (the C++ build never compiles them).' },
  { key: 'arch-tests', prompt: 'Architecture and tests: GL/GLFW includes leaking into mm_core or mm_game_logic, nondeterminism in sim/generation (rand, time, unordered iteration), new .cpp files missing from CMakeLists targets, new GPU-free logic without tests, tests that would pass even if the code were broken.' },
]

phase('Review')
const results = await pipeline(
  LENSES,
  lens => agent(
    `Review ${scope} in MMAIRPG.\n\nYour lens: ${lens.prompt}\n\nRead the touched functions in full. Report only defects you would ` +
    'bet on, with file:line, a concrete triggering scenario and the fix. No style nits. Do not edit files.',
    { phase: 'Review', label: `review:${lens.key}`, schema: FINDINGS }),
  (res, lens) => parallel((res ? res.findings : []).map((f, i) => () =>
    parallel([0, 1].map(k => () => agent(
      `A reviewer claims this defect in ${scope} of MMAIRPG:\n${JSON.stringify(f, null, 2)}\n\n` +
      (k === 0
        ? 'Try to REFUTE it by reading the code at and around the location and its callers.'
        : 'Try to REFUTE it by checking whether the triggering scenario can actually occur at runtime (inputs, call order, GPU sync).') +
      ' refuted=true if it cannot happen, is already handled, or you are not convinced. Do not edit files.',
      { phase: 'Verify', label: `verify:${lens.key}.${i}.${k}`, schema: VERDICT })))
      .then(vs => {
        const ok = vs.filter(Boolean)
        return ok.length === 2 && ok.every(v => !v.refuted) ? { ...f, lens: lens.key, verification: ok.map(v => v.reason) } : null
      }))),
)

const order = { high: 0, medium: 1, low: 2 }
const confirmed = results.flat().filter(Boolean).sort((a, b) => order[a.severity] - order[b.severity])
log(`${confirmed.length} finding(s) survived verification`)
return { scope, confirmed }
