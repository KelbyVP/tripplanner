/**
 * Seam: the walk provider interface.
 *
 * No network. The fake provider is the whole surface this file touches, and it
 * is the surface every worker test drives: a walk answer is two whole minute
 * counts and one sentence saying what the walk follows, and every way that can
 * go wrong has to be reachable from `params` alone, or the worker's error paths
 * can only be tested by breaking the worker.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { getProvider, providerSignature } from "../../tools/walk-providers/index.mjs"
import { generate as fakeGenerate, PROVIDER_ID } from "../../tools/walk-providers/fake.mjs"

describe("registry", () => {
  it("fake satisfies the shared provider signature (expected)", () => {
    const fake = getProvider("fake")
    assert.equal(fake.ok, true)
    assert.equal(fake.id, "fake")
    assert.equal(providerSignature(fake.generate), true)
    assert.equal(fake.generate, fakeGenerate)
  })

  it("unknown provider_id returns a named error and does not throw (error)", () => {
    const got = getProvider("google-maps")
    assert.equal(got.ok, false)
    assert.match(got.error, /unknown provider/)
    assert.equal(got.id, "google-maps")
  })
})

describe("fake provider", () => {
  it("answers two whole minute counts and a basis (expected)", async () => {
    const out = await fakeGenerate({ prompt: "how far?", seed: 7 })
    assert.equal(out.walk_min, 18)
    assert.equal(out.taxi_min, 6)
    assert.match(out.basis, /\w/)
    assert.equal(out.model_id, PROVIDER_ID)
    assert.equal(out.params.seed, 7)
  })

  it("params override each answer field (expected)", async () => {
    const out = await fakeGenerate({
      seed: 1,
      params: { walk_min: 25, taxi_min: 10, basis: "seafront promenade to the Born" },
    })
    assert.equal(out.walk_min, 25)
    assert.equal(out.taxi_min, 10)
    assert.equal(out.basis, "seafront promenade to the Born")
  })

  it("params.throw and params.timeout raise (error)", async () => {
    await assert.rejects(
      () => fakeGenerate({ params: { throw: "model unreachable" } }),
      /model unreachable/
    )
    await assert.rejects(
      () => fakeGenerate({ params: { timeout: true } }),
      /provider timed out/
    )
  })

  it("params.empty answers null minutes and no basis (error)", async () => {
    const out = await fakeGenerate({ params: { empty: true } })
    assert.equal(out.walk_min, null)
    assert.equal(out.taxi_min, null)
    assert.equal(out.basis, "")
  })

  it("params.noBasis answers minutes with nothing behind them (error)", async () => {
    const out = await fakeGenerate({ params: { noBasis: true } })
    assert.equal(out.walk_min, 18)
    assert.equal(out.basis, "")
  })

  it("fractional, negative and out-of-bounds are reachable verbatim (boundary)", async () => {
    const frac = await fakeGenerate({ params: { fractional: true } })
    assert.equal(frac.walk_min % 1 === 0, false)
    const neg = await fakeGenerate({ params: { negative: true } })
    assert.ok(neg.walk_min < 0)
    const big = await fakeGenerate({ params: { outOfBounds: true } })
    assert.ok(big.walk_min > 120)
  })

  it("params.script drives a per-attempt sequence (boundary)", async () => {
    const script = [
      { walk_min: 1.5, taxi_min: 4, basis: "fractional first answer" },
      { walk_min: 20, taxi_min: 8, basis: "second answer, whole minutes" },
    ]
    const first = await fakeGenerate({ params: { script } })
    assert.equal(first.walk_min, 1.5)
    assert.equal(first.params.scriptIndex, 0)
    const second = await fakeGenerate({ params: { script, scriptIndex: 1 } })
    assert.equal(second.walk_min, 20)
    assert.equal(second.params.scriptIndex, 1)
    const past = await fakeGenerate({ params: { script, scriptIndex: 9 } })
    assert.equal(past.walk_min, null)
    assert.equal(past.basis, "")
  })

  it("called with no input at all it still answers (boundary)", async () => {
    const out = await fakeGenerate()
    assert.equal(out.walk_min, 18)
    assert.equal(out.params.seed, undefined)
  })
})
