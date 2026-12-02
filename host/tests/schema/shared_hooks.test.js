/**
 * Shared hook helpers: one id reader, one day-math module, one ladder,
 * and pack versions read from the pack JSON.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { activePackVersion } from "../../tools/sync-pack-twin.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooks = join(root, "host/pb_hooks")

class BadRequestError extends Error {
  constructor(msg) {
    super(msg)
    this.name = "BadRequestError"
  }
}
globalThis.BadRequestError = BadRequestError

const ids = require(join(hooks, "shared/ids_lib.js"))
const dates = require(join(hooks, "shared/date_lib.js"))
const facts = require(join(hooks, "shared/subject_facts_lib.js"))
const lifecycle = require(join(hooks, "shared/lifecycle_lib.js"))
const text = require(join(hooks, "shared/text_lib.js"))
const artwork = require(join(hooks, "assets/artwork_prompt_lib.js"))
const caption = require(join(hooks, "assets/caption_lib.js"))
const descriptors = require(join(hooks, "pipeline/descriptors.js"))
const sharedLife = require(join(hooks, "assets/asset_lifecycle_lib.js"))
const intown = require(join(hooks, "intown/intown_lib.js"))

function stripComments(src) {
  return src.replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "")
}

function walk(dir, out) {
  for (const name of readdirSync(dir, { withFileTypes: true })) {
    const full = join(dir, name.name)
    if (name.isDirectory()) {
      if (name.name === "node_modules") continue
      walk(full, out)
    } else if (name.name.endsWith(".js") || name.name.endsWith(".mjs")) {
      out.push(full)
    }
  }
  return out
}

describe("ids_lib", () => {
  it("reads a relation id and refuses an object without one", () => {
    assert.equal(ids.asId(null), "")
    assert.equal(ids.asId(0), "")
    assert.equal(ids.asId(""), "")
    assert.equal(ids.asId("u1"), "u1")
    assert.equal(ids.asId({ id: "u2" }), "u2")
    assert.equal(ids.asId({ name: "nope" }), "")
    assert.equal(ids.asId(5), "")
  })

  it("reads a multi-relation, including a bare id", () => {
    assert.deepEqual(ids.asIdList(null), [])
    assert.deepEqual(ids.asIdList("u1"), ["u1"])
    assert.deepEqual(ids.asIdList({ id: "u2" }), ["u2"])
    assert.deepEqual(ids.asIdList({ name: "nope" }), [])
    assert.deepEqual(ids.asIdList(5), [])
    assert.deepEqual(ids.asIdList(["a", "", { id: "b" }, { name: "c" }, null]), ["a", "b"])
  })

  it("keeps the packing, seed, and walk readers", () => {
    assert.equal(ids.asCoercedId(null), "")
    assert.equal(ids.asCoercedId("abc"), "abc")
    assert.equal(ids.asCoercedId({ id: 99 }), "99")
    assert.equal(ids.asCoercedId({}), "")
    assert.equal(ids.asCoercedId(0), "0")
    assert.equal(ids.asCoercedId(false), "false")
    assert.equal(ids.asSeedId(null), "")
    assert.equal(ids.asSeedId("abc"), "abc")
    assert.equal(ids.asSeedId({ id: "s" }), "s")
    assert.equal(ids.asSeedId({}), "")
    assert.equal(ids.asWalkId(null), "")
    assert.equal(ids.asWalkId("w"), "w")
    assert.equal(ids.asWalkId({ id: "d" }), "d")
    assert.equal(ids.asWalkId({}), "[object Object]")
    assert.equal(ids.asWalkId(3), "3")
  })

  it("rejects a second function asId", () => {
    const files = walk(join(root, "host/pb_hooks"), []).concat(walk(join(root, "host/tools"), []))
    const hits = []
    for (const file of files) {
      // join() uses backslashes on the Windows gate, so a forward-slash
      // suffix never matches the one legal definition and the lint reports it.
      if (file.replace(/\\/g, "/").endsWith("host/pb_hooks/shared/ids_lib.js")) continue
      const src = stripComments(readFileSync(file, "utf8"))
      if (/function\s+asId\s*\(/.test(src) || /function\s+asIdList\s*\(/.test(src)) {
        hits.push(file)
      }
    }
    assert.deepEqual(hits, [])
  })
})

describe("date_lib", () => {
  it("parses, shifts, and compares a real day", () => {
    assert.equal(dates.parseUTC(null), null)
    assert.equal(dates.parseUTC("nope"), null)
    assert.equal(dates.parseUTC("2026-02-31"), null)
    assert.equal(dates.addDays("2026-01-31", 1), "2026-02-01")
    assert.equal(dates.addDays("nope", 1), null)
    assert.equal(dates.addDays("2026-01-01", "1"), null)
    assert.equal(dates.cmpDate("2026-01-01", "2026-01-02"), -1)
    assert.equal(dates.cmpDate("2026-01-02", "2026-01-01"), 1)
    assert.equal(dates.cmpDate("2026-01-01", "2026-01-01"), 0)
  })
})

describe("subject facts and the status ladder", () => {
  it("drops empty facts and names the season", () => {
    assert.equal(facts.isEmptyValue(null), true)
    assert.equal(facts.isEmptyValue(""), true)
    assert.equal(facts.isEmptyValue(0), false)
    assert.equal(facts.nonEmpty(null), false)
    assert.equal(facts.nonEmpty("x"), true)
    assert.deepEqual(facts.subjectFacts("days", null, { facts: ["a"] }), [])
    assert.deepEqual(
      facts.subjectFacts("days", { a: "yes", b: "" }, { facts: ["a", "b"] }),
      [{ name: "a", value: "yes" }]
    )
    assert.equal(facts.seasonFromDate("2026-09-26"), "early autumn light")
    assert.equal(facts.seasonFromDate("2026-11-01"), "late autumn light")
    assert.equal(facts.seasonFromDate("2026-12-01"), "winter light")
    assert.equal(facts.seasonFromDate("2026-03-01"), "spring light")
    assert.equal(facts.seasonFromDate("2026-06-01"), "summer light")
    assert.equal(facts.seasonFromDate("nope"), "")
    assert.equal(facts.seasonFromDate("2026-13-01"), "")
  })

  it("keeps caption's extra edges and artwork's stricter ladder", () => {
    assert.equal(artwork.nextStatusAllowed("review", "requested"), false)
    assert.equal(caption.nextStatusAllowed("review", "requested"), true)
    assert.equal(artwork.nextStatusAllowed("approved", "superseded"), false)
    assert.equal(caption.nextStatusAllowed("approved", "superseded"), true)
    assert.equal(caption.nextStatusAllowed("nope", "published"), false)
    const minted = lifecycle.transitionsFor({ extraTransitions: { minted: { x: true }, review: { requested: false } } })
    assert.equal(minted.minted.x, true)
    assert.equal(minted.review.requested, undefined)
    assert.deepEqual(lifecycle.provenanceFields(descriptors.ARTWORK_DESCRIPTOR)[3], "style_version")
    assert.deepEqual(lifecycle.provenanceFields(descriptors.CAPTION_DESCRIPTOR)[3], "voice_version")
    assert.deepEqual(lifecycle.provenanceFields({}), [
      "prompt",
      "prompt_hash",
      "prompt_version",
      "provider_id",
      "model_id",
      "seed",
      "params_json",
    ])
  })
})

describe("stampCreate and the in-town body", () => {
  it("wraps a raw create error and rethrows an API error", () => {
    let seen = 0
    sharedLife.stampCreate({}, { prefix: "artwork create: ", apply() { seen += 1 } })
    assert.equal(seen, 1)
    assert.throws(
      () => sharedLife.stampCreate({}, { prefix: "caption create: ", apply() { throw new Error("boom") } }),
      (err) => err instanceof BadRequestError && /caption create: /.test(err.message)
    )
    const api = new Error("kept")
    api.value = { status: 400 }
    assert.throws(
      () => sharedLife.stampCreate({}, { prefix: "artwork create: ", apply() { throw api } }),
      (err) => err === api
    )
  })

  it("reads the scope body, then the event body", () => {
    assert.deepEqual(intown.requestBody(null), {})
    assert.deepEqual(intown.requestBody({ requestInfo: () => ({ body: { window: "w" } }) }), { window: "w" })
    assert.deepEqual(intown.requestBody({ body: { days: [] } }), { days: [] })
    assert.deepEqual(intown.requestBody({}), {})
  })
})

describe("pack versions come from the pack JSON", () => {
  it("matches the four hook libraries to their twins", () => {
    const pairs = [
      [artwork.ACTIVE_ARTWORK_PACK_VERSION, "kit/data/artwork_styles/packs/2026.08.1.json"],
      [caption.ACTIVE_CAPTION_PACK_VERSION, "kit/data/caption_voice/packs/2026.08.1.json"],
      [require(join(hooks, "cash/cash_planner_lib.js")).ACTIVE_CASH_PACK_VERSION, "kit/data/cash_defaults/packs/2026.08.1.json"],
      [require(join(hooks, "entry/entry_rules_lib.js")).ACTIVE_PACK_VERSION, "kit/data/entry_rules/packs/2026.09.1.json"],
    ]
    for (const [live, rel] of pairs) {
      const json = JSON.parse(readFileSync(join(root, rel), "utf8"))
      assert.equal(live, json.pack_version)
    }
    assert.equal(text.DETAIL_LIMIT, 1000)
    assert.equal(text.truncate("abcdef", 4, "..."), "a...")
    assert.equal(text.truncate("ab", 4), "ab")
    assert.equal(text.truncate("abcdef", 4), "abcd")
    assert.equal(text.truncate(null, 4), "")
  })

  it("reads the only JSON pack in a directory", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-pack-"))
    try {
      assert.throws(() => activePackVersion(dir), /0 json packs/)
      writeFileSync(join(dir, "2026.08.1.json"), JSON.stringify({ pack_version: "nope" }))
      assert.throws(() => activePackVersion(dir), /does not match/)
      writeFileSync(join(dir, "other.json"), "{}")
      assert.throws(() => activePackVersion(dir), /2 json packs/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
    const ok = mkdtempSync(join(tmpdir(), "tp-pack-ok-"))
    try {
      writeFileSync(join(ok, "2026.09.1.json"), JSON.stringify({ pack_version: "2026.09.1" }))
      assert.equal(activePackVersion(ok), "2026.09.1")
    } finally {
      rmSync(ok, { recursive: true, force: true })
    }
  })
})
