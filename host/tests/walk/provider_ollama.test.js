/**
 * Seam: the walk provider that actually answers - the local Ollama model.
 *
 * No network in any case here. `askOllama` takes its transport as an argument,
 * so every path below runs against an injected function; the one file that
 * holds a `fetch` (host/tools/provider-ollama-http.mjs) holds nothing else and is
 * named in the gate's coverage excludes.
 *
 * The rule this file pins hardest: NOTHING IS COERCED. A model that answers
 * `"18"` has not given a number of minutes, and a model that answers `18.4` has
 * not given a whole one. Rounding either would ship a number nobody chose, into
 * a client that refuses a fractional duration outright
 * (LeaveByWalkPack::duration answers -1 for absent, non-numeric, fractional and
 * negative alike). So each of those raises here, at the provider, where the
 * worker's failure path can record which answer was rejected and why.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { getProvider, providerSignature } from "../../tools/walk-providers/index.mjs"
import {
  ANSWER_SCHEMA,
  DEFAULT_MODEL_ID,
  PROVIDER_ID,
  extractJsonObject,
  generate as walkGenerate,
  modelIdOf,
  parseAnswer,
  stripThinking,
  walkDefaults,
} from "../../tools/walk-providers/ollama-local.mjs"
import { repoRoot } from "../support/repo-root.js"
import {
  DEFAULT_TIMEOUT_MS,
  askOllama,
  baseUrlOf,
  buildGenerateBody,
  classifyGenerateResult,
  timeoutMsOf,
} from "../../tools/provider-ollama.mjs"

const root = repoRoot()

function withEnv(name, value, fn) {
  const prev = process.env[name]
  if (value == null) delete process.env[name]
  else process.env[name] = value
  try {
    return fn()
  } finally {
    if (prev == null) delete process.env[name]
    else process.env[name] = prev
  }
}

describe("the walk registry now holds the real provider", () => {
  it("ollama-local is registered and satisfies the shared signature (expected)", () => {
    const got = getProvider("ollama-local")
    assert.equal(got.ok, true)
    assert.equal(got.id, "ollama-local")
    assert.equal(got.generate, walkGenerate)
    assert.equal(providerSignature(got.generate), true)
    assert.equal(PROVIDER_ID, "ollama-local")
  })

  it("an unregistered id still fails closed rather than falling back (error)", () => {
    const got = getProvider("ollama")
    assert.equal(got.ok, false)
    assert.match(got.error, /unknown provider/)
  })
})

describe("the model default", () => {
  it("defaults to qwen3:14b, not the caption 3b model (expected)", () => {
    // Walk minutes are a factual estimation task. Captions default to
    // llama3.2:3b because caption text is a voice task and a small model is
    // enough for four to six words; a 3b model is materially worse at "how far
    // is the berth from the town centre", and both models are on this machine.
    assert.equal(DEFAULT_MODEL_ID, "qwen3:14b")
    assert.equal(withEnv("TP_OLLAMA_WALK_MODEL", null, () => modelIdOf()), "qwen3:14b")
  })

  it("TP_OLLAMA_WALK_MODEL overrides it, and params.model beats both (edge)", () => {
    assert.equal(
      withEnv("TP_OLLAMA_WALK_MODEL", "qwen3:32b", () => modelIdOf()),
      "qwen3:32b"
    )
    // params.model wins over the environment, and the two ladders agree: the
    // defaults bag and buildGenerateBody must not disagree about which model
    // was asked for, or model_id would record one and the daemon run another.
    assert.equal(
      withEnv("TP_OLLAMA_WALK_MODEL", "qwen3:32b", () =>
        walkDefaults({ model: "picked" }).model
      ),
      "picked"
    )
    assert.equal(modelIdOf({ model: "picked" }), "picked")
    const body = buildGenerateBody({ model: "picked" }, walkDefaults({}))
    assert.equal(body.model, "picked")
  })

  it("asks for JSON, no stop token, and a deterministic temperature (boundary)", () => {
    const d = walkDefaults({})
    assert.deepEqual(d.format, ANSWER_SCHEMA)
    assert.deepEqual(d.stop, [])
    assert.equal(d.temperature, 0)
    const body = buildGenerateBody({ prompt: "how far?" }, d)
    assert.deepEqual(body.format, ANSWER_SCHEMA)
    assert.deepEqual(body.stop, [])
    assert.equal(body.stream, false)
    assert.equal(body.options.temperature, 0)
    assert.equal(body.options.seed, 0)
  })

  it("names the three fields it wants, not a bare 'json' (expected)", () => {
    // The curated question (walk_method_pack.js) asks about the PLACE and says
    // nothing about key names, deliberately - a maps provider would need no
    // schema at all. Asking Ollama for `format: "json"` and nothing else lets
    // the model invent its own keys, which is exactly what qwen3:14b did:
    // a valid JSON object with none of the three fields the contract needs.
    // The answer SHAPE is this provider's contract with the daemon.
    assert.equal(ANSWER_SCHEMA.type, "object")
    assert.deepEqual(ANSWER_SCHEMA.required.slice().sort(), [
      "basis",
      "taxi_min",
      "walk_min",
    ])
    assert.equal(ANSWER_SCHEMA.properties.walk_min.type, "integer")
    assert.equal(ANSWER_SCHEMA.properties.taxi_min.type, "integer")
    assert.equal(ANSWER_SCHEMA.properties.basis.type, "string")
  })

  it("a schema object survives the shared body builder unflattened (boundary)", () => {
    // buildGenerateBody sets `format` only when the defaults ask for one, so
    // the caption provider still gets free text and no JSON-constrained
    // decoder it never asked for.
    const body = buildGenerateBody({ prompt: "p" }, walkDefaults({}))
    assert.equal(typeof body.format, "object")
    assert.equal(
      Object.prototype.hasOwnProperty.call(
        buildGenerateBody({ prompt: "p" }, { model: "m" }),
        "format"
      ),
      false
    )
  })
})

describe("reading one answer out of a reply", () => {
  it("a strict-JSON reply becomes three fields (expected)", () => {
    const got = parseAnswer(
      '{"walk_min": 25, "taxi_min": 10, "basis": "pier is 1.4 km from the Born along the seafront"}'
    )
    assert.equal(got.walk_min, 25)
    assert.equal(got.taxi_min, 10)
    assert.match(got.basis, /seafront/)
  })

  it("a thinking model's preamble is stripped before the JSON is read (edge)", () => {
    // qwen3 is a thinking model. `format: json` usually suppresses the block,
    // but a leaked <think> is a formatting artefact, not a wrong answer.
    const raw =
      "<think>The berth at Palma is at the Estacion Maritima.</think>\n" +
      '{"walk_min": 25, "taxi_min": 10, "basis": "seafront promenade to the Born"}'
    assert.equal(stripThinking(raw).trim().charAt(0), "{")
    const got = parseAnswer(raw)
    assert.equal(got.walk_min, 25)
  })

  it("prose either side of the object is ignored (edge)", () => {
    const got = parseAnswer(
      'Here is the answer:\n{"walk_min": 3, "taxi_min": 2, "basis": "quay to the gate"}\nHope that helps.'
    )
    assert.equal(got.walk_min, 3)
    assert.equal(extractJsonObject('x {"a": {"b": 1}} y'), '{"a": {"b": 1}}')
    assert.equal(extractJsonObject("no object here"), "")
    assert.equal(extractJsonObject('{"unclosed": 1'), "")
    assert.equal(extractJsonObject(null), "")
    assert.equal(stripThinking(null), "")
  })

  it("a non-JSON reply raises (error)", () => {
    assert.throws(() => parseAnswer("about twenty minutes, I would say"), /not JSON/)
    assert.throws(() => parseAnswer(""), /not JSON/)
    assert.throws(() => parseAnswer('{"walk_min": 25,,}'), /not JSON/)
    assert.throws(() => parseAnswer("[1,2,3]"), /not JSON/)
  })

  it('a quoted number is not a number of minutes (error)', () => {
    assert.throws(
      () => parseAnswer('{"walk_min": "18", "taxi_min": 8, "basis": "quay to the gate"}'),
      /walk_min is not a number/
    )
    assert.throws(
      () => parseAnswer('{"walk_min": 18, "taxi_min": "8", "basis": "quay to the gate"}'),
      /taxi_min is not a number/
    )
  })

  it("a fractional minute raises rather than rounding (error)", () => {
    assert.throws(
      () => parseAnswer('{"walk_min": 18.4, "taxi_min": 8, "basis": "quay to the gate"}'),
      /walk_min is not a whole number of minutes/
    )
    assert.throws(
      () => parseAnswer('{"walk_min": 18, "taxi_min": 7.5, "basis": "quay to the gate"}'),
      /taxi_min is not a whole number of minutes/
    )
  })

  it("minutes with nothing behind them raise (error)", () => {
    assert.throws(
      () => parseAnswer('{"walk_min": 18, "taxi_min": 8}'),
      /basis is missing/
    )
    assert.throws(
      () => parseAnswer('{"walk_min": 18, "taxi_min": 8, "basis": "   "}'),
      /basis is missing/
    )
    assert.throws(
      () => parseAnswer('{"walk_min": 18, "taxi_min": 8, "basis": 12}'),
      /basis is missing/
    )
  })

  it("an absent minute field raises by name (boundary)", () => {
    assert.throws(
      () => parseAnswer('{"taxi_min": 8, "basis": "quay to the gate"}'),
      /walk_min is not a number/
    )
    // Zero is a real answer on both legs: a berth at the gangway.
    const zero = parseAnswer('{"walk_min": 0, "taxi_min": 0, "basis": "the gangway opens onto the square"}')
    assert.equal(zero.walk_min, 0)
    assert.equal(zero.taxi_min, 0)
    // Bounds belong to walk_lib.minutesPresent, not here: the provider reports
    // what the model said, and one gate decides whether it is usable.
    const big = parseAnswer('{"walk_min": 999, "taxi_min": -4, "basis": "an answer out of bounds"}')
    assert.equal(big.walk_min, 999)
    assert.equal(big.taxi_min, -4)
  })
})

describe("generate, with the transport injected", () => {
  const reply = {
    response:
      '{"walk_min": 25, "taxi_min": 10, "basis": "pier is 1.4 km from the Born along the seafront"}',
    model: "qwen3:14b",
  }

  it("returns the walk contract and records which model said it (expected)", async () => {
    let seen = null
    const http = async (base, body, timeout) => {
      seen = { base, body, timeout }
      return reply
    }
    const out = await walkGenerate(
      { prompt: "At the cruise port of Palma...", seed: 77, params: {} },
      http
    )
    assert.deepEqual(Object.keys(out).sort(), [
      "basis",
      "model_id",
      "params",
      "taxi_min",
      "walk_min",
    ])
    assert.equal(out.walk_min, 25)
    assert.equal(out.taxi_min, 10)
    assert.equal(out.model_id, "qwen3:14b")
    assert.equal(out.params.seed, 77)
    assert.equal(out.params.timeout_ms, DEFAULT_TIMEOUT_MS)
    assert.equal(seen.body.model, "qwen3:14b")
    assert.equal(seen.body.prompt, "At the cruise port of Palma...")
    assert.equal(seen.base, "http://127.0.0.1:11434")
  })

  it("model_id falls back to the model asked for when the reply omits it (edge)", async () => {
    const http = async () => ({ response: reply.response })
    const out = await walkGenerate({ prompt: "p", seed: 1, params: { model: "qwen3:8b" } }, http)
    assert.equal(out.model_id, "qwen3:8b")
  })

  it("TP_OLLAMA_URL and params.base_url move the endpoint (edge)", async () => {
    let seen = null
    const http = async (base) => {
      seen = base
      return reply
    }
    await withEnv("TP_OLLAMA_URL", "http://env-ollama.test", async () => {
      await walkGenerate({ prompt: "p", seed: 1, params: {} }, http)
      assert.equal(seen, "http://env-ollama.test")
      await walkGenerate(
        { prompt: "p", seed: 1, params: { base_url: "http://explicit.test" } },
        http
      )
      assert.equal(seen, "http://explicit.test")
    })
    assert.equal(baseUrlOf({}), "http://127.0.0.1:11434")
  })

  it("an unreachable model and a timeout both raise (error)", async () => {
    await assert.rejects(
      () =>
        walkGenerate({ prompt: "p", seed: 1, params: {} }, async () => {
          throw new Error("provider timed out")
        }),
      /provider timed out/
    )
    await assert.rejects(
      () => walkGenerate({ prompt: "p", seed: 1, params: {} }, async () => ({ error: "model not found" })),
      /model not found/
    )
    await assert.rejects(
      () => walkGenerate({ prompt: "p", seed: 1, params: {} }, async () => ({ response: "  " })),
      /empty body/
    )
  })

  it("a bad answer raises out of generate, not just out of parseAnswer (error)", async () => {
    await assert.rejects(
      () =>
        walkGenerate({ prompt: "p", seed: 1, params: {} }, async () => ({
          response: '{"walk_min": "18", "taxi_min": 8, "basis": "quay to the gate"}',
        })),
      /walk_min is not a number/
    )
  })

  it("timeout_ms is read off params and forwarded (boundary)", async () => {
    let seen = null
    const http = async (_base, _body, timeout) => {
      seen = timeout
      return reply
    }
    const out = await walkGenerate({ prompt: "p", seed: 1, params: { timeout_ms: 90000 } }, http)
    assert.equal(seen, 90000)
    assert.equal(out.params.timeout_ms, 90000)
    assert.equal(timeoutMsOf({}, 60000), 60000)
    assert.equal(timeoutMsOf({ timeout_ms: "" }), DEFAULT_TIMEOUT_MS)
    assert.equal(timeoutMsOf(null), DEFAULT_TIMEOUT_MS)
    assert.equal(timeoutMsOf({ timeout_ms: -3 }), DEFAULT_TIMEOUT_MS)
  })

  it("called with nothing at all it still posts a body (boundary)", async () => {
    let seen = null
    const http = async (_base, body) => {
      seen = body
      return reply
    }
    const out = await walkGenerate(undefined, http)
    assert.equal(out.walk_min, 25)
    assert.equal(seen.prompt, "")
    assert.equal(seen.options.seed, 0)
    assert.equal(classifyGenerateResult({ text: "x" }).ok, true)
    assert.equal(classifyGenerateResult(undefined).ok, false)
    const direct = await askOllama({ prompt: "p" }, async () => reply, walkDefaults({}))
    assert.match(direct.text, /walk_min/)
  })
})

describe("the two ollama providers are one implementation", () => {
  const read = (rel) => readFileSync(join(root, rel), "utf8")

  it("neither provider holds its own fetch (expected)", () => {
    for (const rel of [
      "host/tools/caption-providers/ollama-local.mjs",
      "host/tools/walk-providers/ollama-local.mjs",
    ]) {
      const src = read(rel)
      assert.doesNotMatch(src, /\bfetch\s*\(/, rel + " holds its own fetch")
      assert.doesNotMatch(src, /AbortController/, rel + " holds its own timeout")
      assert.match(
        src,
        /from "\.\.\/provider-ollama\.mjs"/,
        rel + " does not sit on the shared ollama core"
      )
    }
  })

  it("the shared core is the only file that speaks HTTP (edge)", () => {
    const http = read("host/tools/provider-ollama-http.mjs")
    assert.match(http, /\bfetch\s*\(/)
    const core = read("host/tools/provider-ollama.mjs")
    assert.doesNotMatch(core, /\bfetch\s*\(/, "the decision half must hold no fetch")
    assert.match(core, /from "\.\/provider-ollama-http\.mjs"/)
  })
})
