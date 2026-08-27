/**
 * Seam: one provider-registry factory behind all three asset registries.
 *
 * WHY THIS EXISTS
 * ---------------
 * `host/tools/artwork-providers/index.mjs` and `host/tools/caption-providers/index.mjs`
 * were ~90 percent identical at 23 and 20 lines: the same `getProvider` ladder,
 * the same unknown-id error string, the same `providerSignature`. They survived
 * the jscpd gate only because both sit under its `--min-lines 20` floor
 * (tools/verify.ps1). A third registry for walk would have made all three
 * clone the moment any one of them grew a line, and until then the drift would
 * have been invisible - which is the shape that let `captions` miss the
 * autodate fields `artworks` got.
 *
 * So the ladder is data now, and this file is the gate on the factory.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { makeRegistry, providerSignature } from "../../tools/provider-registry.mjs"
import * as artwork from "../../tools/artwork-providers/index.mjs"
import * as caption from "../../tools/caption-providers/index.mjs"
import * as walk from "../../tools/walk-providers/index.mjs"

const REGISTRIES = [
  ["artwork", artwork],
  ["caption", caption],
  ["walk", walk],
]

describe("every asset registry answers the same shape", () => {
  it('all three resolve "fake" to a callable generate (expected)', () => {
    for (const [name, reg] of REGISTRIES) {
      const got = reg.getProvider("fake")
      assert.equal(got.ok, true, name + ' has no "fake" provider')
      assert.equal(got.id, "fake", name + " did not echo the id")
      assert.equal(typeof got.generate, "function", name + " returned no generate")
      assert.equal(
        reg.providerSignature(got.generate),
        true,
        name + ' fake generate does not take an input argument'
      )
    }
  })

  it("an unknown id is a named error, never a throw (edge)", () => {
    for (const [name, reg] of REGISTRIES) {
      let got
      assert.doesNotThrow(() => {
        got = reg.getProvider("midjourney")
      }, name + " threw on an unknown provider id")
      assert.equal(got.ok, false)
      assert.match(got.error, /unknown provider/, name + " gave no named error")
      assert.equal(got.id, "midjourney", name + " did not echo the unknown id")
    }
  })

  it("every registry hands out the SAME providerSignature (expected)", () => {
    for (const [name, reg] of REGISTRIES) {
      assert.equal(
        reg.providerSignature,
        providerSignature,
        name + " holds its own copy of providerSignature"
      )
    }
  })
})

describe("makeRegistry", () => {
  it("a named-but-unbuilt provider carries its own error (edge)", () => {
    const reg = makeRegistry({
      providers: { fake: (input) => input, "flux-comfyui": { error: "provider not built" } },
    })
    const got = reg.getProvider("flux-comfyui")
    assert.deepEqual(got, { ok: false, error: "provider not built", id: "flux-comfyui" })
  })

  it("an empty registry answers ok:false for everything, and constructs (boundary)", () => {
    const reg = makeRegistry({})
    assert.equal(typeof reg.getProvider, "function")
    const got = reg.getProvider("fake")
    assert.equal(got.ok, false)
    assert.match(got.error, /unknown provider/)
    assert.equal(got.id, "fake")
  })

  it("makeRegistry() with no argument at all still constructs (boundary)", () => {
    const reg = makeRegistry()
    assert.equal(reg.getProvider("anything").ok, false)
  })

  it("an inherited Object key is not a provider (error)", () => {
    const reg = makeRegistry({ providers: {} })
    const got = reg.getProvider("constructor")
    assert.equal(got.ok, false)
    assert.match(got.error, /unknown provider/)
  })

  it("a null or undefined id is reported, not thrown (error)", () => {
    const reg = makeRegistry({ providers: { fake: (i) => i } })
    assert.equal(reg.getProvider(null).ok, false)
    assert.equal(reg.getProvider(undefined).ok, false)
    assert.equal(reg.getProvider().ok, false)
  })
})

describe("providerSignature", () => {
  it("a generate that takes its input passes (expected)", () => {
    assert.equal(providerSignature((input) => input), true)
  })

  it("a zero-argument generate fails: it can read no prompt (error)", () => {
    assert.equal(providerSignature(() => ({})), false)
  })

  it("a non-function fails rather than throwing (boundary)", () => {
    assert.equal(providerSignature(null), false)
    assert.equal(providerSignature(undefined), false)
    assert.equal(providerSignature("generate"), false)
    assert.equal(providerSignature({ length: 3 }), false)
  })
})
