/**
 * Seam: the walk worker -> the shared runQueue claim protocol.
 *
 * The worker holds no claim loop of its own. What it holds is the asset
 * physics: one provider call, then `walk_lib.minutesPresent` deciding whether
 * the answer is one a reviewer can act on. That check is the reason walk
 * minutes became a pipeline output rather than a hand-edited JSON file, so
 * every way it can say no is exercised here rather than assumed.
 *
 * Nothing here is rounded and nothing is clamped. The client already refuses a
 * fractional or negative duration outright (LeaveByWalkPack::duration answers
 * -1 for absent, non-numeric, fractional and negative alike), so a server that
 * quietly rounded 12.5 to 13 would ship a number nobody chose.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { generate as fakeGenerate } from "../../tools/walk-providers/fake.mjs"
import {
  generate as geoGenerate,
  METHOD_NAME as GEO_METHOD,
} from "../../tools/walk-providers/geodesic.mjs"
import {
  processQueue,
  processRow,
  classifyWalkAnswer,
  parseWalkWorkerFlags,
  parseParamsJson,
} from "../../tools/walk-worker-lib.mjs"
import { store, requestedWalk, METHOD, methodPack } from "./worker_support.js"
import { catalog } from "../../tools/walk-hooks.mjs"

function queueOpts(s, extras = {}) {
  return {
    rows: s.rows(),
    provider: { id: "fake", generate: extras.generate || fakeGenerate },
    now: new Date("2026-08-24T12:00:00Z"),
    maxWalks: extras.maxWalks == null ? 1 : extras.maxWalks,
    leaseMinutes: 20,
    updateRow: s.updateRow,
    getRow: s.getRow,
    method: extras.method,
  }
}

/** A row whose params_json drives the fake provider down one branch. */
function withParams(id, params, extras = {}) {
  return requestedWalk(id, { params_json: JSON.stringify(params), ...extras })
}

describe("parseWalkWorkerFlags", () => {
  it("reads max-walks, provider, lease and interval (expected)", () => {
    const f = parseWalkWorkerFlags([
      "--max-walks", "3",
      "--provider", "fake",
      "--lease-minutes", "5",
      "--interval-seconds", "30",
    ])
    assert.equal(f.maxWalks, 3)
    assert.equal(f.providerId, "fake")
    assert.equal(f.leaseMinutes, 5)
    assert.equal(f.intervalSeconds, 30)
  })

  it("the default provider is the deterministic one (expected)", () => {
    // The source of truth, not the retired model. A bare
    // `node host/tools/walk-worker.mjs --max-walks 9` after a re-request used to
    // fill all nine rows with seed-dependent LLM minutes - the 2.7x swing the
    // geodesic method exists to retire - while walk-providers/index.mjs
    // claimed nothing selects ollama-local unless a person types it.
    const f = parseWalkWorkerFlags([])
    assert.equal(f.providerId, "geodesic")
    assert.equal(f.maxWalks, 1)
    assert.equal(f.leaseMinutes, 20)
    assert.equal(f.intervalSeconds, 0)
  })

  it("nonsense numbers fall back rather than becoming NaN (boundary)", () => {
    const f = parseWalkWorkerFlags([
      "--max-walks", "zero",
      "--lease-minutes", "-4",
      "--interval-seconds", "-1",
    ])
    assert.equal(f.maxWalks, 1)
    assert.equal(f.leaseMinutes, 20)
    assert.equal(f.intervalSeconds, 0)
    assert.equal(parseWalkWorkerFlags(null).maxWalks, 1)
  })
})

describe("classifyWalkAnswer", () => {
  it("two whole in-bounds minutes and a basis pass (expected)", () => {
    const got = classifyWalkAnswer(
      { walk_min: 18, taxi_min: 6, basis: "pier road to the town centre" },
      METHOD
    )
    assert.equal(got.ok, true)
    assert.equal(got.walk_min, 18)
    assert.equal(got.taxi_min, 6)
  })

  it("an empty body is refused before the bounds are read (error)", () => {
    const got = classifyWalkAnswer(null, METHOD)
    assert.equal(got.ok, false)
    assert.match(got.error, /empty body/)
  })

  it("a provider-reported error wins over the payload (error)", () => {
    const got = classifyWalkAnswer(
      { error: "model refused", walk_min: 18, taxi_min: 6, basis: "x".repeat(20) },
      METHOD
    )
    assert.equal(got.ok, false)
    assert.match(got.error, /model refused/)
  })

  it("every bad-minute shape names itself (error)", () => {
    const cases = [
      [{ walk_min: null, taxi_min: 6, basis: "x".repeat(20) }, /walk_min is missing/],
      [{ walk_min: 12.5, taxi_min: 6, basis: "x".repeat(20) }, /whole number/],
      [{ walk_min: -5, taxi_min: 6, basis: "x".repeat(20) }, /below 0/],
      [{ walk_min: 999, taxi_min: 6, basis: "x".repeat(20) }, /above 120/],
      [{ walk_min: 18, taxi_min: 61, basis: "x".repeat(20) }, /taxi_min is above 60/],
      [{ walk_min: 18, taxi_min: 6, basis: "" }, /basis is empty/],
      [{ walk_min: 18, taxi_min: 6, basis: "short" }, /shorter than 12/],
    ]
    for (const [answer, pattern] of cases) {
      const got = classifyWalkAnswer(answer, METHOD)
      assert.equal(got.ok, false, JSON.stringify(answer) + " passed")
      assert.match(got.error, pattern)
    }
  })

  it("zero minutes is a legal answer: some piers are in the town (boundary)", () => {
    const got = classifyWalkAnswer(
      { walk_min: 0, taxi_min: 0, basis: "the berth is on the town square" },
      METHOD
    )
    assert.equal(got.ok, true)
  })
})

describe("processQueue", () => {
  it("one requested row is leased, answered and moved to review (expected)", async () => {
    const s = store([requestedWalk("r1")])
    const result = await processQueue(queueOpts(s))
    assert.equal(result.processed, 1)
    const row = s.get("r1")
    assert.equal(row.status, "review")
    assert.equal(row.walk_min, 18)
    assert.equal(row.taxi_min, 6)
    assert.match(row.basis, /\w/)
    assert.equal(row.provider_id, "fake")
    assert.equal(row.model_id, "fake")
    assert.equal(row.seed, 4242)
    assert.equal(parseParamsJson(row).seed, 4242)
    assert.equal(row.lease_token, "")
    assert.equal(row.lease_expires, "")
    assert.equal(row.error, "")
    assert.ok(result.log.some((l) => l.result === "review" && l.id === "r1"))
  })

  it("the worker never writes approved: a person does (expected)", async () => {
    const s = store([requestedWalk("r1")])
    await processQueue(queueOpts(s))
    assert.notEqual(s.get("r1").status, "approved")
  })

  it("a provider that throws fails the row with its text (error)", async () => {
    const s = store([withParams("r1", { throw: "model unreachable" })])
    await processQueue(queueOpts(s))
    const row = s.get("r1")
    assert.equal(row.status, "failed")
    assert.match(row.error, /model unreachable/)
    assert.equal(row.attempt, 2)
  })

  it("a timeout fails the row (error)", async () => {
    const s = store([withParams("r1", { timeout: true })])
    await processQueue(queueOpts(s))
    assert.equal(s.get("r1").status, "failed")
    assert.match(s.get("r1").error, /timed out/)
  })

  it("null minutes fail; nothing is stored as an answer (error)", async () => {
    const s = store([withParams("r1", { empty: true })])
    await processQueue(queueOpts(s))
    const row = s.get("r1")
    assert.equal(row.status, "failed")
    assert.match(row.error, /walk_min is missing/)
    assert.equal(row.walk_min, undefined)
  })

  it("fractional, negative and out-of-bounds fail, never rounded or clamped (error)", async () => {
    for (const [params, pattern] of [
      [{ fractional: true }, /whole number/],
      [{ negative: true }, /below 0/],
      [{ outOfBounds: true }, /above 120/],
    ]) {
      const s = store([withParams("r1", params)])
      await processQueue(queueOpts(s))
      const row = s.get("r1")
      assert.equal(row.status, "failed", JSON.stringify(params) + " did not fail")
      assert.match(row.error, pattern)
      assert.equal(row.walk_min, undefined)
    }
  })

  it("minutes with no basis fail: an unsourced number is not reviewable (error)", async () => {
    const s = store([withParams("r1", { noBasis: true })])
    await processQueue(queueOpts(s))
    assert.equal(s.get("r1").status, "failed")
    assert.match(s.get("r1").error, /basis is empty/)
  })

  it("a row with no prompt fails without ever leasing (error)", async () => {
    const s = store([requestedWalk("r1", { prompt: "" })])
    await processQueue(queueOpts(s))
    const row = s.get("r1")
    assert.equal(row.status, "failed")
    assert.match(row.error, /no prompt/)
    // The shared failRow clears the lease columns on the way out, so "never
    // leased" is that they are blank and the row never carried a token.
    assert.equal(row.lease_token, "")
    assert.equal(row.lease_expires, "")
    assert.equal(row.attempt, 2)
  })

  it("a row with no seed fails rather than inventing one (error)", async () => {
    const s = store([requestedWalk("r1", { seed: "" })])
    await processQueue(queueOpts(s))
    assert.equal(s.get("r1").status, "failed")
    assert.match(s.get("r1").error, /no seed/)
  })

  it("--max-walks 1 with three rows answers exactly one (boundary)", async () => {
    const s = store([requestedWalk("r1"), requestedWalk("r2"), requestedWalk("r3")])
    const result = await processQueue(queueOpts(s))
    assert.equal(result.processed, 1)
    assert.equal(
      s.rows().filter((r) => r.status === "review").length,
      1
    )
  })

  it("--max-walks 3 answers all three (boundary)", async () => {
    const s = store([requestedWalk("r1"), requestedWalk("r2"), requestedWalk("r3")])
    const result = await processQueue(queueOpts(s, { maxWalks: 3 }))
    assert.equal(result.processed, 3)
    assert.equal(s.rows().every((r) => r.status === "review"), true)
  })

  it("params.script drives a per-row sequence (boundary)", async () => {
    const script = [
      { walk_min: 1.5, taxi_min: 4, basis: "a fractional first answer" },
      { walk_min: 20, taxi_min: 8, basis: "a whole second answer" },
    ]
    const s = store([
      withParams("r1", { script, scriptIndex: 0 }),
      withParams("r2", { script, scriptIndex: 1 }),
    ])
    await processQueue(queueOpts(s, { maxWalks: 2 }))
    assert.equal(s.get("r1").status, "failed")
    assert.equal(s.get("r2").status, "review")
    assert.equal(s.get("r2").walk_min, 20)
  })

  it("a provider that names neither itself nor a model still stamps one (edge)", async () => {
    const s = store([requestedWalk("r1")])
    const result = await processQueue({
      ...queueOpts(s),
      provider: {
        generate: async () => ({
          walk_min: 20,
          taxi_min: 7,
          basis: "the quay runs straight into the old town",
        }),
      },
    })
    assert.equal(result.processed, 1)
    const row = s.get("r1")
    assert.equal(row.provider_id, "fake")
    assert.equal(row.model_id, "fake")
    assert.equal(row.params_json, "{}")
  })

  it("a provider that throws a bare string is still reported (error)", async () => {
    const s = store([requestedWalk("r1")])
    await processQueue({
      ...queueOpts(s),
      provider: {
        id: "fake",
        generate: async () => {
          throw "the model went away"
        },
      },
    })
    assert.equal(s.get("r1").status, "failed")
    assert.match(s.get("r1").error, /the model went away/)
  })

  it("an answer with a non-string basis is stringified, not dropped (boundary)", async () => {
    const s = store([requestedWalk("r1")])
    await processQueue({
      ...queueOpts(s),
      provider: {
        id: "fake",
        generate: async () => ({ walk_min: 20, taxi_min: 7, basis: null }),
      },
    })
    assert.equal(s.get("r1").status, "failed")
    assert.match(s.get("r1").error, /basis is empty/)
  })

  it("a row with no attempt number yet fails at attempt 2, not NaN (boundary)", async () => {
    const s = store([requestedWalk("r1", { prompt: "", attempt: undefined })])
    await processQueue(queueOpts(s))
    assert.equal(s.get("r1").attempt, 2)
  })

  it("an empty queue is a green no-op (boundary)", async () => {
    const s = store([])
    const result = await processQueue(queueOpts(s))
    assert.equal(result.processed, 0)
    assert.deepEqual(result.log, [])
  })
})

describe("processRow", () => {
  it("a row decided elsewhere mid-generation is skipped, not overwritten (edge)", async () => {
    const s = store([requestedWalk("r1", { status: "generating" })])
    const log = []
    // The provider answers, but by the time it does a person has rejected the
    // row. The stored status wins: this is the artwork attach-guard shape.
    const outcome = await processRow({
      row: s.get("r1"),
      provider: {
        id: "fake",
        generate: async () => {
          await s.updateRow("r1", { status: "rejected" })
          return { walk_min: 18, taxi_min: 6, basis: "pier road to the centre" }
        },
      },
      method: METHOD,
      updateRow: s.updateRow,
      getRow: s.getRow,
      log,
      started: Date.now(),
    })
    assert.equal(outcome.processed, 0)
    assert.equal(s.get("r1").status, "rejected")
    assert.ok(log.some((l) => l.result === "skipped" && /already rejected/.test(l.error)))
  })

  it("an already-approved row is never re-answered (edge)", async () => {
    const s = store([requestedWalk("r1", { status: "generating" })])
    const log = []
    await processRow({
      row: s.get("r1"),
      provider: {
        id: "fake",
        generate: async () => {
          await s.updateRow("r1", { status: "approved" })
          return { walk_min: 18, taxi_min: 6, basis: "pier road to the centre" }
        },
      },
      method: METHOD,
      updateRow: s.updateRow,
      getRow: s.getRow,
      log,
      started: Date.now(),
    })
    assert.equal(s.get("r1").status, "approved")
    assert.equal(s.get("r1").walk_min, undefined)
  })

  it("the method comes from the pack when the caller names none (expected)", async () => {
    // Proved by the pack's own BOUNDS being in force, not by reading back a
    // method_version the fixture set and processRow never writes.
    const bounds = methodPack.methods[catalog.WALK_OF.days.method].bounds
    assert.equal(bounds.walk_min.max, 120)
    const s = store([requestedWalk("r1")])
    await processQueue(queueOpts(s, { method: null }))
    assert.equal(s.get("r1").status, "review")
    assert.equal(s.get("r1").walk_min, 18)

    const over = store([requestedWalk("r1")])
    await processQueue(
      queueOpts(over, {
        method: null,
        generate: async () => ({
          walk_min: bounds.walk_min.max + 1,
          taxi_min: 6,
          basis: "pier road to the centre",
        }),
      })
    )
    assert.equal(over.get("r1").status, "failed")
    assert.match(over.get("r1").error, /walk_min is above 120/)
  })
})

/**
 * Seam: the walk row's port identity -> a deterministic provider.
 *
 * The geodesic provider cannot read a port out of `row.prompt` - that sentence
 * is a question written for a language model, and parsing prose to find out
 * which port a row is about would make the answer depend on wording. The
 * identity is already on the row as COLUMNS (`place_name`, `country`, stamped by
 * fillWalkCreate), so the worker merges those two columns into the params bag
 * it already builds.
 *
 * It is not written into params_json at request time, and could not usefully
 * be: `params_json` is not a stampField, and the worker overwrites that column
 * with the provider's own params on the first generate. The columns are the
 * record of which port was asked.
 */
describe("port identity reaches the provider through params", () => {
  function capturing(answer) {
    const seen = []
    return {
      seen,
      generate: async (input) => {
        seen.push(input)
        return answer
      },
    }
  }

  const goodAnswer = {
    walk_min: 25,
    taxi_min: 9,
    basis: "Pier 22 to Barrington at Spring Garden: great-circle 0.98 km",
    model_id: "geodesic/pier-to-centre-geo-2026.08",
    params: { place_name: "Halifax" },
  }

  it("merges the row's place_name and country into params (expected)", async () => {
    const s = store([withParams("w1", { model: "qwen3:14b" })])
    const cap = capturing(goodAnswer)
    await processQueue(queueOpts(s, { generate: cap.generate }))
    assert.equal(cap.seen.length, 1)
    const input = cap.seen[0]
    assert.equal(input.params.place_name, "Halifax")
    assert.equal(input.params.country, "Canada")
    // The contract does not widen: still {prompt, seed, params}.
    assert.deepEqual(Object.keys(input).sort(), ["params", "prompt", "seed"])
    assert.equal(input.seed, 4242)
    assert.match(input.prompt, /Halifax/)
    // What params_json already held survives the merge.
    assert.equal(input.params.model, "qwen3:14b")
  })

  it("the columns beat a stale port name inside params_json (edge)", async () => {
    const s = store([withParams("w1", { place_name: "Nowhere", country: "Atlantis" })])
    const cap = capturing(goodAnswer)
    await processQueue(queueOpts(s, { generate: cap.generate }))
    assert.equal(cap.seen[0].params.place_name, "Halifax")
    assert.equal(cap.seen[0].params.country, "Canada")
  })

  it("a row with no params_json still carries the port (boundary)", async () => {
    const s = store([requestedWalk("w1", { params_json: "" })])
    const cap = capturing(goodAnswer)
    await processQueue(queueOpts(s, { generate: cap.generate }))
    assert.equal(cap.seen[0].params.place_name, "Halifax")
  })
})

describe("the geodesic provider through the worker", () => {
  it("writes Halifax at 17 walk / 8 taxi for review (expected)", async () => {
    const s = store([requestedWalk("w1")])
    await processQueue(
      queueOpts(s, { generate: geoGenerate, method: methodPack.methods[GEO_METHOD] })
    )
    const row = s.get("w1")
    assert.equal(row.status, "review")
    assert.equal(row.walk_min, 17)
    assert.equal(row.taxi_min, 8)
    assert.equal(row.model_id, "geodesic/pier-to-centre-geo-2026.08")
    assert.match(row.basis, /great-circle 0\.98 km/)
    assert.equal(row.error, "")
    // params_json is the derivation's own inputs, so the row records what
    // produced the number rather than a seed and a temperature.
    const params = JSON.parse(row.params_json)
    assert.equal(params.berth_lat, 44.6379)
    assert.equal(params.route_factor, 1.3)
  })

  it("a port with no berth row fails the row with a named error (error)", async () => {
    const s = store([
      requestedWalk("w1", { place_name: "New York", country: "USA", subject_key: "days:usa/new-york" }),
    ])
    await processQueue(
      queueOpts(s, { generate: geoGenerate, method: methodPack.methods[GEO_METHOD] })
    )
    const row = s.get("w1")
    assert.equal(row.status, "failed")
    assert.match(row.error, /no berth coordinates/)
    assert.match(row.error, /New York/)
    assert.equal(row.walk_min, undefined)
    assert.equal(row.attempt, 2)
  })
})
