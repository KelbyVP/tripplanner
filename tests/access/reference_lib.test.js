/**
 * Pure reference-read helpers. No live PocketBase.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

class ApiError extends Error {
  constructor(msg) {
    super(msg)
    this.value = msg
  }
}
class BadRequestError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "BadRequestError"
  }
}
class ForbiddenError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "ForbiddenError"
  }
}
class UnauthorizedError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "UnauthorizedError"
  }
}
class NotFoundError extends ApiError {
  constructor(msg) {
    super(msg)
    this.name = "NotFoundError"
  }
}

globalThis.BadRequestError = BadRequestError
globalThis.ForbiddenError = ForbiddenError
globalThis.UnauthorizedError = UnauthorizedError
globalThis.NotFoundError = NotFoundError
globalThis.__hooks = hooksDir

let lib

before(() => {
  lib = require(join(hooksDir, "reference_lib.js"))
})

function rec(fields) {
  return {
    id: fields.id || "",
    get(name) {
      return fields[name]
    },
  }
}

function tokensOf(set) {
  return Object.keys(set || {}).sort()
}

const seedRows = {
  trips: [{ id: "t1", scope: "s1" }],
  days: [{ id: "d1", scope: "s1", place_name: "Halifax" }],
  occasions: [{ id: "o1", scope: "s1" }],
  activities: [{ id: "a1", scope: "s1", place: "p1" }],
}

describe("parseReferenceQuery", () => {
  it("reads a scope (expected)", () => {
    const parsed = lib.parseReferenceQuery({ scope: "s1" })
    assert.equal(parsed.ok, true)
    assert.equal(parsed.scope, "s1")
    assert.equal(parsed.subject, undefined)
  })

  it("reads a scope and a subject (expected)", () => {
    const parsed = lib.parseReferenceQuery({
      scope: "s1",
      subject: "places/p1",
    })
    assert.equal(parsed.ok, true)
    assert.equal(parsed.scope, "s1")
    assert.equal(parsed.subject, "places/p1")
  })

  it("rejects a missing scope (error)", () => {
    const empty = lib.parseReferenceQuery({})
    assert.equal(empty.ok, false)
    assert.equal(empty.error, "scope is required")
    const subjectOnly = lib.parseReferenceQuery({ subject: "places/p1" })
    assert.equal(subjectOnly.ok, false)
    assert.equal(subjectOnly.error, "scope is required")
    const missing = lib.parseReferenceQuery()
    assert.equal(missing.ok, false)
  })

  it("reads the first value of an array query (edge)", () => {
    const parsed = lib.parseReferenceQuery({
      scope: ["s1"],
      subject: ["places/p1"],
    })
    assert.equal(parsed.ok, true)
    assert.equal(parsed.scope, "s1")
    assert.equal(parsed.subject, "places/p1")
  })

  it("stringifies a numeric scope (edge)", () => {
    const parsed = lib.parseReferenceQuery({ scope: 12, subject: true })
    assert.equal(parsed.ok, true)
    assert.equal(parsed.scope, "12")
    assert.equal(parsed.subject, "true")
  })

  it("reads an array-like object and rejects an empty object value (edge)", () => {
    const parsed = lib.parseReferenceQuery({ scope: { 0: "s1" } })
    assert.equal(parsed.ok, true)
    assert.equal(parsed.scope, "s1")
    const empty = lib.parseReferenceQuery({ scope: { foo: "s1" } })
    assert.equal(empty.ok, false)
  })
})

describe("allowedTokensFromRows", () => {
  it("adds days, activities, and activities.place (expected)", () => {
    const set = lib.allowedTokensFromRows("s1", seedRows)
    assert.deepEqual(tokensOf(set), [
      "activities/a1",
      "days/d1",
      "occasions/o1",
      "places/p1",
      "trips/t1",
    ])
  })

  it("skips a blank activities.place (edge)", () => {
    const set = lib.allowedTokensFromRows("s1", {
      activities: [{ id: "a1", scope: "s1" }],
    })
    assert.equal(Object.prototype.hasOwnProperty.call(set, "places/"), false)
    assert.equal(
      Object.keys(set).some((k) => k.startsWith("places/")),
      false
    )
    assert.equal(set["activities/a1"], true)
  })

  it("does not add a places token from day.place_name (edge)", () => {
    const set = lib.allowedTokensFromRows("s1", {
      days: [{ id: "d1", scope: "s1", place_name: "Halifax" }],
      activities: [{ id: "a2", scope: "s1" }],
    })
    assert.equal(set["days/d1"], true)
    assert.equal(
      Object.keys(set).some((k) => k.startsWith("places/")),
      false
    )
  })

  it("ignores a row from another scope (edge)", () => {
    const set = lib.allowedTokensFromRows("s1", {
      days: [
        { id: "d1", scope: "s1" },
        { id: "d2", scope: "s2" },
      ],
    })
    assert.equal(set["days/d1"], true)
    assert.equal(set["days/d2"], undefined)
  })
})

describe("filterReferencePayload", () => {
  const places = [
    { id: "p1", name: "Rock", country: "UK", coords: { lat: 1, lon: 2 }, type: "attraction" },
    { id: "p2", name: "Halifax", country: "Canada", type: "port" },
  ]
  const facts = [
    { id: "f1", subject_ref: "places/p1", key: "currency", value: { primary: "GBP" } },
    { id: "f2", subject_ref: "places/p1", key: "timezone", value: { tz: "CET" } },
    { id: "f3", subject_ref: "days/d1", key: "note", value: { n: 1 } },
    { id: "fGibraltar", subject_ref: "place/gibraltar", key: "x", value: {} },
    { id: "fSchengen", subject_ref: "entry/schengen", key: "x", value: {} },
    { id: "fMemOther", subject_ref: "memories/mOther", key: "x", value: {} },
    { id: "fMemSame", subject_ref: "memories/mSame", key: "x", value: {} },
    { id: "fInvite", subject_ref: "invites/i1", key: "x", value: {} },
    { id: "fDoc", subject_ref: "documents/doc1", key: "x", value: {} },
    { id: "fDev", subject_ref: "devices/dev1", key: "x", value: {} },
  ]

  it("keeps a fact whose subject_ref is an allowed place (expected)", () => {
    const tokens = lib.allowedTokensFromRows("s1", seedRows)
    const out = lib.filterReferencePayload(places, facts, tokens)
    const ids = out.facts.map((r) => r.id)
    assert.equal(ids.includes("f1"), true)
    assert.equal(out.places.map((r) => r.id).includes("p1"), true)
  })

  it("keeps two facts that share one place (expected)", () => {
    const tokens = lib.allowedTokensFromRows("s1", seedRows)
    const out = lib.filterReferencePayload(places, facts, tokens)
    const ids = out.facts.map((r) => r.id)
    assert.equal(ids.includes("f1"), true)
    assert.equal(ids.includes("f2"), true)
  })

  it("omits the subject filter and returns every matching row (edge)", () => {
    const tokens = lib.allowedTokensFromRows("s1", seedRows)
    const out = lib.filterReferencePayload(places, facts, tokens)
    const ids = out.facts.map((r) => r.id)
    assert.equal(ids.includes("f3"), true)
    assert.equal(out.places.length, 1)
  })

  it("keeps only the requested subject token (edge)", () => {
    const tokens = lib.allowedTokensFromRows("s1", seedRows)
    const out = lib.filterReferencePayload(places, facts, tokens, "places/p1")
    assert.deepEqual(
      out.places.map((r) => r.id),
      ["p1"]
    )
    const ids = out.facts.map((r) => r.id)
    assert.equal(ids.includes("f1"), true)
    assert.equal(ids.includes("f2"), true)
    assert.equal(ids.includes("f3"), false)
  })

  it("drops unknown subject_ref shapes (error)", () => {
    const tokens = lib.allowedTokensFromRows("s1", seedRows)
    const out = lib.filterReferencePayload(places, facts, tokens)
    const ids = out.facts.map((r) => r.id)
    assert.equal(ids.includes("fGibraltar"), false)
    assert.equal(ids.includes("fSchengen"), false)
  })

  it("drops a memory from another scope (error)", () => {
    const tokens = lib.allowedTokensFromRows("s1", seedRows)
    const out = lib.filterReferencePayload(places, facts, tokens)
    assert.equal(
      out.facts.map((r) => r.id).includes("fMemOther"),
      false
    )
  })

  it("drops an in-scope T4 memory token (error)", () => {
    const tokens = lib.allowedTokensFromRows("s1", {
      ...seedRows,
      memories: [{ id: "mSame", scope: "s1" }],
    })
    assert.equal(tokens["memories/mSame"], undefined)
    const out = lib.filterReferencePayload(places, facts, tokens)
    assert.equal(out.facts.map((r) => r.id).includes("fMemSame"), false)
  })

  it("drops an invites token (error)", () => {
    const tokens = lib.allowedTokensFromRows("s1", seedRows)
    const out = lib.filterReferencePayload(places, facts, tokens)
    assert.equal(out.facts.map((r) => r.id).includes("fInvite"), false)
  })

  it("drops documents and devices even when they sit in the named scope (error)", () => {
    const tokens = lib.allowedTokensFromRows("s1", {
      ...seedRows,
      documents: [{ id: "doc1", scope: "s1" }],
      devices: [{ id: "dev1", scope: "s1" }],
    })
    assert.equal(tokens["documents/doc1"], undefined)
    assert.equal(tokens["devices/dev1"], undefined)
    const out = lib.filterReferencePayload(places, facts, tokens)
    const ids = out.facts.map((r) => r.id)
    assert.equal(ids.includes("fDoc"), false)
    assert.equal(ids.includes("fDev"), false)
  })

  it("returns empty arrays when the subject is not allowed (edge)", () => {
    const tokens = lib.allowedTokensFromRows("s1", seedRows)
    const out = lib.filterReferencePayload(places, facts, tokens, "place/gibraltar")
    assert.deepEqual(out, { places: [], facts: [] })
  })
})

describe("asId and fieldOf", () => {
  it("reads nested ids and ignores a throwing get (edge)", () => {
    assert.equal(lib.asId(null), "")
    assert.equal(lib.asId(""), "")
    assert.equal(lib.asId(9), "")
    assert.equal(lib.asId({ id: "p1" }), "p1")
    assert.equal(lib.fieldOf(null, "place"), "")
    assert.equal(lib.fieldOf({ place: { id: "p1" } }, "place"), "p1")
    const broken = {
      get() {
        throw new Error("get failed")
      },
    }
    assert.equal(lib.fieldOf(broken, "place"), "")
    assert.deepEqual(lib.asIdList(null), [])
    assert.deepEqual(lib.asIdList("u1"), ["u1"])
    assert.deepEqual(lib.asIdList([{ id: "u1" }, "u2"]), ["u1", "u2"])
    assert.equal(lib.recordPublicId(null), "")
    assert.equal(lib.recordPublicId(rec({ id: "p1" })), "p1")
    const noId = {
      get() {
        throw new Error("get failed")
      },
    }
    assert.equal(lib.recordPublicId(noId), "")
    assert.equal(lib.recordPublicId({ name: "plain" }), "")
  })
})

describe("JSON field decode", () => {
  it("keeps a stored object and survives a bad JSONRaw (edge)", () => {
    const tokens = { "places/p1": true }
    const places = [
      {
        id: "p1",
        name: "Rock",
        country: "UK",
        coords: { string: () => '{"lat":3}' },
        type: "stop",
      },
    ]
    const facts = [
      {
        id: "f1",
        subject_ref: "places/p1",
        key: "n",
        value: [1, "x", 3],
        source: { id: "src1" },
      },
    ]
    const out = lib.filterReferencePayload(places, facts, tokens)
    assert.deepEqual(out.places[0].coords, { lat: 3 })
    assert.deepEqual(out.facts[0].value, [1, "x", 3])
    assert.deepEqual(out.facts[0].source, ["src1"])
  })

  it("returns the raw string when JSONRaw parse fails (error)", () => {
    const tokens = { "places/p1": true }
    const places = [
      {
        id: "p1",
        name: "Rock",
        country: "",
        coords: Array.from(Buffer.from("{not-json")),
        type: "city",
      },
    ]
    const facts = [
      {
        id: "f1",
        subject_ref: "places/p1",
        key: "n",
        value: {
          string() {
            throw new Error("no string")
          },
        },
      },
    ]
    const out = lib.filterReferencePayload(places, facts, tokens)
    assert.equal(out.places[0].coords, "{not-json")
    assert.equal(typeof out.facts[0].value, "object")
  })

  it("treats a missing places list as empty (error)", () => {
    const out = lib.filterReferencePayload(null, null, { "places/p1": true })
    assert.deepEqual(out, { places: [], facts: [] })
  })

  it("maps empty fields when get() throws (error)", () => {
    const broken = {
      id: "p1",
      get() {
        throw new Error("get failed")
      },
    }
    const out = lib.filterReferencePayload([broken], [broken], { "places/p1": true })
    assert.equal(out.places[0].id, "p1")
    assert.equal(out.places[0].name, "")
    assert.equal(out.facts.length, 0)
    const tokens = { "places/p1": true }
    const fact = {
      id: "f1",
      subject_ref: "places/p1",
      get(name) {
        if (name === "source") throw new Error("source failed")
        if (name === "subject_ref") return "places/p1"
        return ""
      },
    }
    const mapped = lib.filterReferencePayload([], [fact], tokens)
    assert.equal(mapped.facts[0].id, "f1")
    assert.deepEqual(mapped.facts[0].source, [])
  })

  it("covers remaining decode and token edges (edge)", () => {
    assert.deepEqual(lib.asIdList([""]), [])
    assert.deepEqual(lib.asIdList(9), [])
    assert.equal(
      lib.recordPublicId({
        get() {
          return "p9"
        },
      }),
      "p9"
    )
    const tokens = lib.allowedTokensFromRows("s1", null)
    assert.deepEqual(tokens, {})
    const noId = lib.allowedTokensFromRows("s1", {
      trips: "skip",
      days: [{ scope: "s1" }],
      activities: "skip",
    })
    assert.deepEqual(noId, {})
    const emptyTok = lib.filterReferencePayload(
      [{ name: "no-id" }],
      [{ id: "f1", subject_ref: "" }],
      null
    )
    assert.deepEqual(emptyTok, { places: [], facts: [] })
    const plain = lib.filterReferencePayload(
      [{ id: "p1", name: "Rock", country: null, coords: Array.from(Buffer.from("plain")), type: "port" }],
      [{ id: "f1", subject_ref: "places/p1", key: "k", value: "" }],
      { "places/p1": true }
    )
    assert.equal(plain.places[0].country, "")
    assert.deepEqual(plain.places[0].coords, Array.from(Buffer.from("plain")))
    assert.equal(plain.facts[0].value, "")
    const q = {
      get() {
        throw new Error("no get")
      },
      scope: "s1",
    }
    const parsed = lib.parseReferenceQuery(q)
    assert.equal(parsed.ok, true)
    assert.equal(parsed.scope, "s1")
    const emptyArr = lib.parseReferenceQuery({ scope: [] })
    assert.equal(emptyArr.ok, false)
    assert.equal(lib.requestQuery(null).scope, undefined)
    assert.equal(lib.requestQuery({ requestInfo: () => null }).scope, undefined)
    assert.equal(
      lib.requestQuery({ requestInfo: () => ({}) }).scope,
      undefined
    )
  })
})

function refEvent(opts) {
  return {
    auth: opts.auth,
    hasSuperuserAuth: opts.hasSuperuserAuth,
    app: opts.app,
    requestInfo: opts.requestInfo,
    request: opts.request,
    json(status, body) {
      return { status, body }
    },
  }
}

function seedApp(extra) {
  const store = {
    scopes: {
      s1: rec({ id: "s1", members: ["u1"] }),
    },
    trips: [rec({ id: "t1", scope: "s1" })],
    days: [rec({ id: "d1", scope: "s1", place_name: "Halifax" })],
    occasions: [rec({ id: "o1", scope: "s1" })],
    activities: [rec({ id: "a1", scope: "s1", place: "p1" })],
    places: [
      rec({
        id: "p1",
        name: "Rock",
        country: "UK",
        coords: { lat: 1, lon: 2 },
        type: "attraction",
      }),
    ],
    facts: [
      rec({
        id: "f1",
        subject_ref: "places/p1",
        key: "currency",
        value: { primary: "GBP" },
        source: "src1",
        observed_on: "2026-08-01",
        confidence: 0.95,
      }),
    ],
    sources: {
      src1: rec({
        id: "src1",
        name: "NCL Escape deck plans",
        url: "https://example.test/ncl",
        attribution: "Norwegian Cruise Line",
        class: "vendor",
      }),
    },
    ...(extra || {}),
  }
  return {
    store,
    findRecordById(col, id) {
      if (col === "scopes") {
        if (!store.scopes[id]) throw new Error("missing scope")
        return store.scopes[id]
      }
      if (col === "sources") {
        if (!store.sources || !store.sources[id]) throw new Error("missing")
        return store.sources[id]
      }
      throw new Error("missing")
    },
    findAllRecords(name) {
      return store[name] || []
    },
  }
}

describe("mapSource and sourcesForFacts", () => {
  it("maps five payload keys (expected)", () => {
    const row = rec({
      id: "src1",
      name: "NCL",
      url: "https://example.test/ncl",
      attribution: "Norwegian Cruise Line",
      class: "vendor",
      may_store_raw: false,
      terms_url: "https://example.test/terms",
    })
    const mapped = lib.mapSource(row)
    assert.deepEqual(mapped, {
      id: "src1",
      name: "NCL",
      url: "https://example.test/ncl",
      attribution: "Norwegian Cruise Line",
      class: "vendor",
    })
  })

  it("skips a thrown id inside a multi-select list (error)", () => {
    const facts = [{ id: "f1", source: ["gone", "src1"] }]
    const store = {
      src1: rec({
        id: "src1",
        name: "NCL",
        url: "",
        attribution: "NCL",
        class: "vendor",
      }),
    }
    const out = lib.sourcesForFacts(facts, (id) => {
      if (!store[id]) throw new Error("missing")
      return store[id]
    })
    assert.equal(out.length, 1)
    assert.equal(out[0].id, "src1")
  })

  it("skips a loadById throw and still returns an array (error)", () => {
    const facts = [
      { id: "f1", source: "gone" },
      { id: "f2", source: "src1" },
    ]
    const store = {
      src1: rec({
        id: "src1",
        name: "NCL",
        url: "",
        attribution: "NCL",
        class: "vendor",
      }),
    }
    const out = lib.sourcesForFacts(facts, (id) => {
      if (!store[id]) throw new Error("missing")
      return store[id]
    })
    assert.ok(Array.isArray(out))
    assert.equal(out.length, 1)
    assert.equal(out[0].id, "src1")
  })

  it("emits facts.source as an id array (expected)", () => {
    const tokens = { "places/p1": true }
    const facts = [
      { id: "f1", subject_ref: "places/p1", key: "n", value: {}, source: "s1" },
      { id: "f2", subject_ref: "places/p1", key: "m", value: {}, source: ["s2", "s1"] },
      { id: "f3", subject_ref: "places/p1", key: "o", value: {} },
    ]
    const out = lib.filterReferencePayload([], facts, tokens)
    assert.deepEqual(out.facts[0].source, ["s1"])
    assert.deepEqual(out.facts[1].source, ["s2", "s1"])
    assert.deepEqual(out.facts[2].source, [])
  })

  it("flattens multi-select cites to unique ids (expected)", () => {
    const facts = [
      { id: "f1", source: ["s1"] },
      { id: "f2", source: ["s2", "s1"] },
    ]
    const store = {
      s1: rec({ id: "s1", name: "A", url: "", attribution: "", class: "" }),
      s2: rec({ id: "s2", name: "B", url: "", attribution: "", class: "" }),
    }
    const out = lib.sourcesForFacts(facts, (id) => store[id])
    assert.deepEqual(out.map((row) => row.id).sort(), ["s1", "s2"])
  })

  it("dedupes cited ids and skips an empty source (edge)", () => {
    const facts = [
      { id: "f1", source: "src1" },
      { id: "f2", source: "src1" },
      { id: "f3", source: "" },
    ]
    const out = lib.sourcesForFacts(facts, () =>
      rec({ id: "src1", name: "NCL", url: "", attribution: "", class: "" })
    )
    assert.equal(out.length, 1)
    assert.deepEqual(lib.sourcesForFacts(null, () => { throw new Error("no") }), [])
  })
})

describe("handleReference", () => {
  it("returns the linked place and fact for a member (expected)", () => {
    const e = refEvent({
      auth: { id: "u1" },
      hasSuperuserAuth: () => false,
      requestInfo: () => ({ query: { scope: "s1" } }),
      app: seedApp(),
    })
    const out = lib.handleReference(e)
    assert.equal(out.status, 200)
    assert.deepEqual(
      out.body.places.map((r) => r.id),
      ["p1"]
    )
    assert.deepEqual(
      out.body.facts.map((r) => r.id),
      ["f1"]
    )
    assert.equal(out.body.facts[0].subject_ref, "places/p1")
    assert.deepEqual(out.body.facts[0].value, { primary: "GBP" })
    assert.deepEqual(out.body.places[0].coords, { lat: 1, lon: 2 })
    assert.deepEqual(out.body.facts[0].source, ["src1"])
    assert.equal(Object.prototype.hasOwnProperty.call(out.body, "claims"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(out.body, "ships"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(out.body, "decks"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(out.body, "cabins"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(out.body.facts[0], "rule_version"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(out.body.facts[0], "derivation"), false)
    assert.ok(Array.isArray(out.body.sources))
    assert.equal(out.body.sources.length, 1)
    assert.deepEqual(Object.keys(out.body.sources[0]).sort(), [
      "attribution",
      "class",
      "id",
      "name",
      "url",
    ])
    assert.equal(out.body.sources[0].id, "src1")
    assert.equal(out.body.sources[0].name, "NCL Escape deck plans")
    assert.equal(out.body.sources[0].attribution, "Norwegian Cruise Line")
  })

  it("skips a missing cited source and still returns 200 (error)", () => {
    const app = seedApp({
      facts: [
        rec({
          id: "f1",
          subject_ref: "places/p1",
          key: "currency",
          value: { primary: "GBP" },
          source: "gone",
        }),
      ],
    })
    const e = refEvent({
      auth: { id: "u1" },
      requestInfo: () => ({ query: { scope: "s1" } }),
      app,
    })
    const out = lib.handleReference(e)
    assert.equal(out.status, 200)
    assert.equal(out.body.facts[0].id, "f1")
    assert.deepEqual(out.body.sources, [])
  })

  it("reads query from request.url.query when requestInfo is empty (edge)", () => {
    const e = refEvent({
      auth: { id: "u1" },
      requestInfo: () => ({ query: {} }),
      request: { url: { query: { scope: "s1" } } },
      app: seedApp(),
    })
    const out = lib.handleReference(e)
    assert.equal(out.status, 200)
    assert.equal(out.body.places[0].id, "p1")
  })

  it("reads url.Values get() when requestInfo is missing (edge)", () => {
    const query = {
      get(name) {
        if (name === "scope") return "s1"
        return ""
      },
    }
    const e = refEvent({
      auth: { id: "u1" },
      request: { url: { query } },
      app: seedApp(),
    })
    const out = lib.handleReference(e)
    assert.equal(out.status, 200)
    assert.equal(out.body.places[0].id, "p1")
  })

  it("returns empty arrays for a disallowed subject (edge)", () => {
    const e = refEvent({
      auth: { id: "u1" },
      requestInfo: () => ({ query: { scope: "s1", subject: "place/gibraltar" } }),
      app: seedApp(),
    })
    const out = lib.handleReference(e)
    assert.equal(out.status, 200)
    assert.deepEqual(out.body, { places: [], facts: [], sources: [] })
  })

  it("decodes JSONRaw bytes on coords and value (edge)", () => {
    const coordsBytes = Array.from(Buffer.from('{"lat":9,"lon":8}'))
    const valueBytes = Array.from(Buffer.from('{"primary":"EUR"}'))
    const app = seedApp({
      places: [
        rec({
          id: "p1",
          name: "Rock",
          country: "UK",
          coords: coordsBytes,
          type: "attraction",
        }),
      ],
      facts: [
        rec({
          id: "f1",
          subject_ref: "places/p1",
          key: "currency",
          value: valueBytes,
          source: { id: "src1" },
        }),
      ],
    })
    const e = refEvent({
      auth: { id: "u1" },
      requestInfo: () => ({ query: { scope: "s1" } }),
      app,
    })
    const out = lib.handleReference(e)
    assert.deepEqual(out.body.places[0].coords, { lat: 9, lon: 8 })
    assert.deepEqual(out.body.facts[0].value, { primary: "EUR" })
  })

  it("refuses a missing auth (error)", () => {
    assert.throws(() => lib.handleReference(null), /authentication required/)
    assert.throws(() => lib.handleReference({}), /authentication required/)
  })

  it("refuses a superuser session (error)", () => {
    assert.throws(
      () =>
        lib.handleReference(
          refEvent({
            auth: { id: "su" },
            hasSuperuserAuth: () => true,
            requestInfo: () => ({ query: { scope: "s1" } }),
            app: seedApp(),
          })
        ),
      /reference read requires a user session/
    )
  })

  it("refuses a missing scope query when requestInfo is absent (error)", () => {
    assert.throws(
      () =>
        lib.handleReference(
          refEvent({
            auth: { id: "u1" },
            app: seedApp(),
          })
        ),
      /scope is required/
    )
  })

  it("hides an unknown scope and a non-member (error)", () => {
    assert.throws(
      () =>
        lib.handleReference(
          refEvent({
            auth: { id: "u1" },
            requestInfo: () => ({ query: { scope: "missing" } }),
            app: seedApp(),
          })
        ),
      /not found/
    )
    assert.throws(
      () =>
        lib.handleReference(
          refEvent({
            auth: { id: "outsider" },
            requestInfo: () => ({ query: { scope: "s1" } }),
            app: seedApp(),
          })
        ),
      /not found/
    )
    assert.throws(
      () =>
        lib.handleReference(
          refEvent({
            auth: { id: "u1" },
            requestInfo: () => ({ query: { scope: "s1" } }),
            app: {
              findRecordById() {
                return null
              },
              findAllRecords() {
                return []
              },
            },
          })
        ),
      /not found/
    )
  })

  it("throws when app or findAllRecords is missing (error)", () => {
    assert.throws(
      () =>
        lib.handleReference(
          refEvent({
            auth: { id: "u1" },
            requestInfo: () => ({ query: { scope: "s1" } }),
            app: {},
          })
        ),
      /findRecordById/
    )
    assert.throws(
      () =>
        lib.handleReference(
          refEvent({
            auth: { id: "u1" },
            requestInfo: () => ({ query: { scope: "s1" } }),
            app: {
              findRecordById() {
                return rec({ id: "s1", members: ["u1"] })
              },
            },
          })
        ),
      /findAllRecords/
    )
  })

  it("reads members from a plain scope object (edge)", () => {
    const e = refEvent({
      auth: { id: "u1" },
      requestInfo: () => ({ query: { scope: "s1" } }),
      app: {
        findRecordById() {
          return { id: "s1", members: ["u1"] }
        },
        findAllRecords(name) {
          if (name === "activities") return [{ id: "a1", scope: "s1", place: "p1" }]
          if (name === "places") return [{ id: "p1", name: "Rock", type: "port" }]
          if (name === "facts") return []
          return []
        },
      },
    })
    const out = lib.handleReference(e)
    assert.equal(out.status, 200)
    assert.equal(out.body.places[0].id, "p1")
  })

  it("skips a throwing requestInfo and still reads url.query (edge)", () => {
    const e = refEvent({
      auth: { id: "u1" },
      requestInfo() {
        throw new Error("no info")
      },
      request: { url: { query: { scope: "s1" } } },
      app: seedApp(),
    })
    const out = lib.handleReference(e)
    assert.equal(out.status, 200)
  })

  it("treats a throwing url.query as a missing query (error)", () => {
    assert.throws(
      () =>
        lib.handleReference(
          refEvent({
            auth: { id: "u1" },
            request: {
              get url() {
                throw new Error("no url")
              },
            },
            app: seedApp(),
          })
        ),
      /scope is required/
    )
  })

  it("reads members from a single id and skips a null findAllRecords list (edge)", () => {
    const e = refEvent({
      auth: { id: "u1" },
      requestInfo: () => ({ query: { scope: "s1", subject: "places/p1" } }),
      app: {
        findRecordById() {
          return rec({ id: "s1", members: { id: "u1" } })
        },
        findAllRecords(name) {
          if (name === "activities") return [rec({ id: "a1", scope: "s1", place: "p1" })]
          if (name === "places") return [rec({ id: "p1", name: "Rock", type: "port" })]
          return null
        },
      },
    })
    const out = lib.handleReference(e)
    assert.equal(out.status, 200)
    assert.equal(out.body.places[0].id, "p1")
    assert.deepEqual(out.body.facts, [])
  })
})

describe("reference.pb.js route registration", () => {
  it("registers GET /api/tp/reference as users requireAuth", () => {
    const routes = []
    globalThis.routerAdd = function (method, path, handler, mw) {
      routes.push({ method, path, handler, mw })
    }
    globalThis.$apis = {
      requireAuth(col) {
        return { kind: "requireAuth", col }
      },
    }
    require(join(hooksDir, "reference.pb.js"))
    assert.equal(routes.length, 1)
    assert.equal(routes[0].method, "GET")
    assert.equal(routes[0].path, "/api/tp/reference")
    assert.equal(routes[0].mw.kind, "requireAuth")
    assert.equal(routes[0].mw.col, "users")

    const e = refEvent({
      auth: { id: "u1" },
      requestInfo: () => ({ query: { scope: "s1" } }),
      app: seedApp(),
    })
    const out = routes[0].handler(e)
    assert.equal(out.status, 200)
    assert.equal(out.body.places[0].id, "p1")
    assert.equal(out.body.facts[0].id, "f1")
  })
})
