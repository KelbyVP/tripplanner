/**
 * Tests for Brief 20 / PR 6: In-town reasons provider (fake and spacexai).
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { getProvider, providerSignature } from "../../tools/intown-providers/index.mjs"
import { generate as fakeGenerate, countWords, PROVIDER_ID as FAKE_ID } from "../../tools/intown-providers/fake.mjs"
import {
  generate as spacexGenerate,
  buildPrompt,
  PROVIDER_ID as SPACEX_ID,
  MODEL_ID,
} from "../../tools/intown-providers/spacexai.mjs"

describe("in-town provider registry", () => {
  it("fake satisfies the provider signature", () => {
    const fake = getProvider("fake")
    assert.equal(fake.ok, true)
    assert.equal(fake.id, "fake")
    assert.equal(providerSignature(fake.generate), true)
    assert.equal(fake.generate, fakeGenerate)
  })

  it("spacexai satisfies the provider signature", () => {
    const p = getProvider("spacexai")
    assert.equal(p.ok, true)
    assert.equal(p.id, "spacexai")
    assert.equal(providerSignature(p.generate), true)
    assert.equal(p.generate, spacexGenerate)
  })

  it("unknown provider returns named error without throwing", () => {
    const got = getProvider("unknown-ai")
    assert.equal(got.ok, false)
    assert.match(got.error, /unknown provider/)
  })
})

describe("fake in-town provider", () => {
  it("generates concise reason under 15 words", async () => {
    const out = await fakeGenerate({
      option: { id: "opt1", title: "Halifax Citadel", tags: ["history"] },
      traveler_tags: ["history"],
      seed: 123,
    })
    assert.equal(out.model_id, FAKE_ID)
    assert.equal(typeof out.reason, "string")
    assert.ok(out.word_count <= 15, `Word count ${out.word_count} exceeded 15`)
    assert.equal(out.hold, false)
  })

  it("word count helper correctly counts words", () => {
    assert.equal(countWords(""), 0)
    assert.equal(countWords("   "), 0)
    assert.equal(countWords("one two three"), 3)
    assert.equal(countWords("one   two   three  four"), 4)
  })

  it("exceeding 15 words triggers hold flag (K32)", async () => {
    const longReason = "This is a very long descriptive reason that intentionally exceeds the strict fifteen word limit enforced by the brief."
    const out = await fakeGenerate({
      params: { reason: longReason },
    })
    assert.ok(out.word_count > 15)
    assert.equal(out.hold, true)
  })

  it("unverified extras triggers hold flag (K13)", async () => {
    const out = await fakeGenerate({
      params: { unverified_extras: true },
    })
    assert.equal(out.hold, true)
  })

  it("empty parameter returns empty reason", async () => {
    const out = await fakeGenerate({
      params: { empty: true },
    })
    assert.equal(out.reason, "")
    assert.equal(out.word_count, 0)
    assert.equal(out.hold, false)
  })

  it("accepts a missing input", async () => {
    const out = await fakeGenerate()
    assert.match(out.reason, /Local site/)
    const again = await fakeGenerate({})
    assert.equal(again.hold, false)
  })

  it("throw and timeout params reject", async () => {
    await assert.rejects(
      () => fakeGenerate({ params: { throw: "service error" } }),
      /service error/
    )
    await assert.rejects(
      () => fakeGenerate({ params: { timeout: true } }),
      /provider timed out/
    )
  })
})

describe("spacexai in-town provider", () => {
  it("buildPrompt formats facts and traveler tags cleanly", () => {
    const prompt = buildPrompt(
      { title: "Point Pleasant Park", kind: "activity", tags: ["nature", "walk"] },
      ["nature"]
    )
    assert.match(prompt, /Point Pleasant Park/)
    assert.match(prompt, /nature, walk/)
    assert.match(prompt, /nature/)
  })

  it("refuses to invent a reason when no api key is configured", async () => {
    const prev = process.env.SPACEXAI_API_KEY
    const prevX = process.env.XAI_API_KEY
    delete process.env.SPACEXAI_API_KEY
    delete process.env.XAI_API_KEY
    try {
      await assert.rejects(
        () => spacexGenerate({
          option: { title: "Maritime Museum", kind: "activity" },
          traveler_tags: ["history"],
        }),
        /api key is missing/
      )
    } finally {
      if (prev === undefined) delete process.env.SPACEXAI_API_KEY
      else process.env.SPACEXAI_API_KEY = prev
      if (prevX === undefined) delete process.env.XAI_API_KEY
      else process.env.XAI_API_KEY = prevX
    }
  })

  it("covers the offline and error branches", async () => {
    const bare = buildPrompt(null, "not-a-list")
    assert.match(bare, /activity/)
    await assert.rejects(() => spacexGenerate({ params: { throw: "down" } }), /down/)
    await assert.rejects(() => spacexGenerate({ params: { timeout: true } }), /timed out/)
    const savedKey = process.env.SPACEXAI_API_KEY
    const savedXai = process.env.XAI_API_KEY
    delete process.env.SPACEXAI_API_KEY
    delete process.env.XAI_API_KEY
    try {
      await assert.rejects(() => spacexGenerate(null), /api key is missing/)
    } finally {
      if (savedKey === undefined) delete process.env.SPACEXAI_API_KEY
      else process.env.SPACEXAI_API_KEY = savedKey
      if (savedXai === undefined) delete process.env.XAI_API_KEY
      else process.env.XAI_API_KEY = savedXai
    }
    await assert.rejects(
      () => spacexGenerate(
        { params: { apiKey: "k" } },
        { post: async () => ({ status: 503, body: "{}" }) }
      ),
      /http 503/
    )
    const held = await spacexGenerate(
      { option: { title: "Pier" }, params: { apiKey: "k", hold: true } },
      { post: async () => ({ json: async () => ({ choices: [{ message: { content: "A short reason." } }] }) }) }
    )
    assert.equal(held.hold, true)
    const parsed = await spacexGenerate(
      { option: { title: "Pier" }, params: { apiKey: "k" } },
      { post: async () => ({ body: "{\"choices\":[{\"message\":{\"content\":\"\"}}]}" }) }
    )
    assert.equal(parsed.reason, "")
    const prev = process.env.SPACEXAI_API_KEY
    const prevX = process.env.XAI_API_KEY
    delete process.env.SPACEXAI_API_KEY
    process.env.XAI_API_KEY = "from-env"
    try {
      const fromEnv = await spacexGenerate(
        { option: {} },
        { post: async () => ({ json: async () => ({ choices: [] }) }) }
      )
      assert.equal(fromEnv.reason, "")
    } finally {
      if (prev === undefined) delete process.env.SPACEXAI_API_KEY
      else process.env.SPACEXAI_API_KEY = prev
      if (prevX === undefined) delete process.env.XAI_API_KEY
      else process.env.XAI_API_KEY = prevX
    }
  })

  it("calls http.post when mock client and apiKey are supplied", async () => {
    let called = false
    const mockHttp = {
      post: async (url, opts) => {
        called = true
        assert.match(url, /api\.x\.ai/)
        return {
          json: async () => ({
            choices: [{ message: { content: "Authentic maritime naval history fitting your interests." } }],
          }),
        }
      },
    }

    const out = await spacexGenerate(
      {
        option: { title: "Maritime Museum" },
        traveler_tags: ["naval"],
        params: { apiKey: "test-token" },
      },
      mockHttp
    )

    assert.equal(called, true)
    assert.equal(out.reason, "Authentic maritime naval history fitting your interests.")
    assert.equal(out.word_count, 7)
    assert.equal(out.hold, false)
  })
})
