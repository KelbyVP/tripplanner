/**
 * Seam — caption provider interface (Brief 09).
 * Live Ollama is not required. HTTP is mocked.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { getProvider, providerSignature } from "../../tools/caption-providers/index.mjs"
import { generate as fakeGenerate } from "../../tools/caption-providers/fake.mjs"
import {
  buildGenerateBody,
  classifyGenerateResult,
  nextProviderRetry,
  timeoutMsOf,
  generate as ollamaGenerate,
  MODEL_ID,
  DEFAULT_TIMEOUT_MS,
} from "../../tools/caption-providers/ollama-local.mjs"

describe("registry", () => {
  it("fake and ollama-local satisfy the same signature (expected)", () => {
    const fake = getProvider("fake")
    const ollama = getProvider("ollama-local")
    assert.equal(fake.ok, true)
    assert.equal(ollama.ok, true)
    assert.equal(providerSignature(fake.generate), true)
    assert.equal(providerSignature(ollama.generate), true)
  })

  it("unknown provider_id returns a named error and does not throw (error)", () => {
    const got = getProvider("midjourney")
    assert.equal(got.ok, false)
    assert.match(got.error, /unknown provider/)
    assert.equal(got.id, "midjourney")
  })
})

describe("fake provider", () => {
  it("returns scripted text (expected)", async () => {
    const empty = await fakeGenerate()
    assert.equal(empty.text, "We sat on the rail.")
    assert.equal(empty.model_id, "fake")
  })

  it("throw, timeout, empty, and script params (error)", async () => {
    await assert.rejects(
      () => fakeGenerate({ params: { throw: "boom" } }),
      /boom/
    )
    await assert.rejects(
      () => fakeGenerate({ params: { timeout: true } }),
      /timed out/
    )
    const empty = await fakeGenerate({ params: { empty: true } })
    assert.equal(empty.text, "")
    const scripted = await fakeGenerate({
      params: { script: ["one", "two"], scriptIndex: 1 },
    })
    assert.equal(scripted.text, "two")
    const custom = await fakeGenerate({ params: { text: "Custom line here." } })
    assert.equal(custom.text, "Custom line here.")
    const missing = await fakeGenerate({
      params: { script: ["only"], scriptIndex: 9 },
    })
    assert.equal(missing.text, "")
    const blank = await fakeGenerate({ params: { text: "" } })
    assert.equal(blank.text, "We sat on the rail.")
  })
})

describe("ollama-local body", () => {
  it("puts stop on the body, not inside options (expected)", () => {
    const body = buildGenerateBody({
      prompt: "Write one sentence.",
      seed: 123,
      max_tokens: 24,
      stop: ["\n"],
    })
    assert.deepEqual(body.stop, ["\n"])
    assert.equal(Object.prototype.hasOwnProperty.call(body.options, "stop"), false)
    assert.equal(body.stream, false)
    assert.equal(body.model, MODEL_ID)
    assert.equal(body.options.seed, 123)
    assert.equal(body.options.num_predict, 24)
    assert.equal(body.options.temperature, 0.7)
  })

  it("defaults stop, seed, and tokens (edge)", () => {
    const body = buildGenerateBody({})
    assert.deepEqual(body.stop, ["\n"])
    assert.equal(body.options.seed, 0)
    assert.equal(body.options.num_predict, 24)
    assert.equal(body.prompt, "")
  })

  it("timeout_ms defaults to 15000 (expected)", () => {
    assert.equal(timeoutMsOf({}), DEFAULT_TIMEOUT_MS)
    assert.equal(timeoutMsOf({ timeout_ms: 15000 }), 15000)
    assert.equal(timeoutMsOf({ timeout_ms: 0 }), DEFAULT_TIMEOUT_MS)
    assert.equal(timeoutMsOf({ timeout_ms: "nope" }), DEFAULT_TIMEOUT_MS)
    assert.equal(timeoutMsOf(null), DEFAULT_TIMEOUT_MS)
    assert.equal(timeoutMsOf({ timeout_ms: "" }), DEFAULT_TIMEOUT_MS)
    assert.equal(timeoutMsOf({ timeout_ms: -1 }), DEFAULT_TIMEOUT_MS)
    assert.deepEqual(buildGenerateBody(), buildGenerateBody({}))
    assert.equal(classifyGenerateResult("nope").ok, false)
    assert.equal(classifyGenerateResult({}).ok, false)
  })

  it("classifyGenerateResult reads response or text (expected)", () => {
    assert.deepEqual(classifyGenerateResult({ response: "  Hello.  " }), {
      ok: true,
      text: "Hello.",
    })
    assert.equal(classifyGenerateResult({ text: "Hi." }).ok, true)
    assert.equal(classifyGenerateResult(null).ok, false)
    assert.equal(classifyGenerateResult({ error: "down" }).error, "down")
    assert.equal(classifyGenerateResult({ response: "  " }).error, "empty body")
  })

  it("nextProviderRetry is true below 3 (edge)", () => {
    assert.equal(nextProviderRetry(0), true)
    assert.equal(nextProviderRetry(2), true)
    assert.equal(nextProviderRetry(3), false)
  })

  it("mocked HTTP forwards seed, stop, and timeout_ms (expected)", async () => {
    let seen = null
    const http = async (base, body, timeout) => {
      seen = { base, body, timeout }
      return { response: "We sat on the rail.", model: "llama3.2:3b" }
    }
    const result = await ollamaGenerate(
      {
        prompt: "Write one sentence.",
        seed: 99,
        max_tokens: 24,
        stop: ["\n"],
        params: { timeout_ms: 15000, base_url: "http://ollama.test" },
      },
      http
    )
    assert.equal(result.text, "We sat on the rail.")
    assert.equal(seen.body.options.seed, 99)
    assert.deepEqual(seen.body.stop, ["\n"])
    assert.equal(seen.timeout, 15000)
    assert.equal(seen.base, "http://ollama.test")
    assert.equal(result.params.timeout_ms, 15000)
    const none = await ollamaGenerate({}, http)
    assert.equal(none.text, "We sat on the rail.")
  })

  it("mocked HTTP timeout_ms fires as provider timed out (error)", async () => {
    const http = async () => {
      throw new Error("provider timed out")
    }
    await assert.rejects(
      () =>
        ollamaGenerate(
          { prompt: "p", seed: 1, params: { timeout_ms: 15000 } },
          http
        ),
      /provider timed out/
    )
  })

  it("mocked empty Ollama payload throws empty body (error)", async () => {
    const http = async () => ({ response: "" })
    await assert.rejects(
      () => ollamaGenerate({ prompt: "p", seed: 1, params: {} }, http),
      /empty body/
    )
  })

  it("reads text, model, temperature, and a string stop (edge)", async () => {
    let seen = null
    const http = async (_base, body) => {
      seen = body
      return { text: "We sat on the rail." }
    }
    const result = await ollamaGenerate(
      {
        prompt: "p",
        seed: null,
        stop: "\n",
        params: { model: "llama-test", temperature: 0.2, timeout_ms: 15000 },
      },
      http
    )
    assert.equal(result.text, "We sat on the rail.")
    assert.equal(seen.model, "llama-test")
    assert.equal(seen.options.temperature, 0.2)
    assert.deepEqual(seen.stop, ["\n"])
    assert.equal(seen.options.seed, 0)
    const envPrev = process.env.TP_OLLAMA_URL
    process.env.TP_OLLAMA_URL = "http://env-ollama.test"
    try {
      let envSeen = null
      const envHttp = async (base, _body, timeout) => {
        envSeen = { base, timeout }
        return { response: "We sat on the rail.", error: undefined }
      }
      const envResult = await ollamaGenerate(
        { prompt: "p", seed: "", params: { timeout_ms: "" } },
        envHttp
      )
      assert.equal(envResult.text, "We sat on the rail.")
      assert.equal(envSeen.base, "http://env-ollama.test")
      assert.equal(envSeen.timeout, DEFAULT_TIMEOUT_MS)
    } finally {
      if (envPrev == null) delete process.env.TP_OLLAMA_URL
      else process.env.TP_OLLAMA_URL = envPrev
    }
    await assert.rejects(
      () => ollamaGenerate({ prompt: "p" }, async () => ({ error: "down" })),
      /down/
    )
  })
})
