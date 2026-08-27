/**
 * Deterministic fake walk provider for worker tests.
 *
 * generate() matches the shape a real walk provider answers: two whole minute
 * counts and one sentence naming the route the walk follows. It is not image
 * bytes and it is not free text - a walk answer is checkable, which is the
 * whole reason walk minutes became a pipeline output instead of a hand-edited
 * JSON file.
 *
 * Every way a real model can give a bad answer is reachable from `params`
 * alone: no minutes at all, a fraction, a negative, a number outside the
 * curated bounds, minutes with nothing behind them. The worker's error paths
 * are tested by asking for those, never by breaking the worker.
 */
export const PROVIDER_ID = "fake"

const DEFAULT_WALK_MIN = 18
const DEFAULT_TAXI_MIN = 6
const DEFAULT_BASIS = "pier road to the town centre along the seafront"

function answer(walkMin, taxiMin, basis, extra, opts) {
  return {
    walk_min: walkMin,
    taxi_min: taxiMin,
    basis: basis,
    model_id: PROVIDER_ID,
    params: { seed: opts.seed, ...(extra || {}) },
  }
}

export async function generate(input) {
  const opts = input || {}
  const params = opts.params || {}
  if (params.throw) {
    throw new Error(String(params.throw))
  }
  if (params.timeout) {
    throw new Error("provider timed out")
  }
  if (params.empty) {
    return answer(null, null, "", null, opts)
  }
  if (Array.isArray(params.script)) {
    const i = Number(params.scriptIndex) || 0
    const step = params.script[i] || {}
    return answer(
      step.walk_min == null ? null : step.walk_min,
      step.taxi_min == null ? null : step.taxi_min,
      step.basis == null ? "" : String(step.basis),
      { scriptIndex: i },
      opts
    )
  }
  if (params.fractional) {
    return answer(12.5, DEFAULT_TAXI_MIN, DEFAULT_BASIS, null, opts)
  }
  if (params.negative) {
    return answer(-5, DEFAULT_TAXI_MIN, DEFAULT_BASIS, null, opts)
  }
  if (params.outOfBounds) {
    return answer(999, DEFAULT_TAXI_MIN, DEFAULT_BASIS, null, opts)
  }
  if (params.noBasis) {
    return answer(DEFAULT_WALK_MIN, DEFAULT_TAXI_MIN, "", null, opts)
  }
  return answer(
    params.walk_min == null ? DEFAULT_WALK_MIN : params.walk_min,
    params.taxi_min == null ? DEFAULT_TAXI_MIN : params.taxi_min,
    params.basis == null ? DEFAULT_BASIS : String(params.basis),
    { prompt: opts.prompt },
    opts
  )
}
