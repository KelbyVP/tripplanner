/**
 * Live GET /api/tp/reference. A member reads matching places and facts.
 * T5 collections stay closed at the collection API.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  URL as HARNESS_URL,
  hasPb,
  authAdmin,
  authUser,
  createUser,
  createScope,
  createTrip,
  createDay,
  makeStamp,
  errStatus,
  client as makeClient,
} from "../support/harness.js"

const URL = HARNESS_URL || "http://127.0.0.1:18091"
const PASSWORD = "TestPass-ReferenceRoute-2026!"
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const RULE_KEYS = [
  "listRule",
  "viewRule",
  "createRule",
  "updateRule",
  "deleteRule",
]
const T5_NAMES = [
  "places",
  "facts",
  "sources",
  "invites",
  "claims",
  "ships",
  "decks",
  "cabins",
]

async function readJson(res) {
  const text = await res.text()
  let body = null
  try {
    body = text ? JSON.parse(text) : null
  } catch {
    body = null
  }
  return { status: res.status, text, body }
}

async function getReference(token, query) {
  const qs = new URLSearchParams()
  if (query && Object.prototype.hasOwnProperty.call(query, "scope")) {
    qs.set("scope", query.scope)
  }
  if (query && Object.prototype.hasOwnProperty.call(query, "subject")) {
    qs.set("subject", query.subject)
  }
  const suffix = qs.toString() ? "?" + qs.toString() : ""
  const headers = {}
  if (token) headers.Authorization = token
  return fetch(URL + "/api/tp/reference" + suffix, { headers })
}

function idsOf(rows) {
  return (rows || []).map((r) => r && r.id).filter(Boolean)
}

function closedRule(v) {
  return v == null || v === ""
}

describe("GET /api/tp/reference", { skip: !hasPb }, () => {
  let admin
  let stamp
  let member
  let outsider
  let memberPb
  let outsiderPb
  let scopeA
  let scopeB
  let day
  let place
  let placeNameOnly
  let fact
  let fact2
  let factDay
  let factNameOnly
  let factMemoryOther
  let factMemoryA
  let source
  let invite
  let memoryA
  let memoryB

  before(async () => {
    admin = await authAdmin()
    stamp = makeStamp()
    member = await createUser(admin, {
      email: `ref-a-${stamp}@tripplanner.test`,
      password: PASSWORD,
      displayName: "Ref Member A",
    })
    outsider = await createUser(admin, {
      email: `ref-b-${stamp}@tripplanner.test`,
      password: PASSWORD,
      displayName: "Ref Member B",
    })
    scopeA = await createScope(admin, {
      label: `ref-scope-a-${stamp}`,
      members: [member.id],
      editors: [member.id],
      owners: [member.id],
    })
    scopeB = await createScope(admin, {
      label: `ref-scope-b-${stamp}`,
      members: [outsider.id],
      editors: [outsider.id],
      owners: [outsider.id],
    })
    const trip = await createTrip(admin, {
      scope: scopeA.id,
      created_by: member.id,
      type: "cruise",
      name: `ref-trip-${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    day = await createDay(admin, {
      scope: scopeA.id,
      trip: trip.id,
      created_by: member.id,
      date: "2026-10-01",
      kind: "port",
      place_name: "Halifax",
      country: "Canada",
      segment_time_offset_min: 0,
    })
    const occasion = await admin.collection("occasions").create({
      scope: scopeA.id,
      day: day.id,
      created_by: member.id,
      kind: "excursion",
      label: `ref-occ-${stamp}`,
    })
    place = await admin.collection("places").create({
      name: `Gibraltar Rock ${stamp}`,
      country: "UK territory",
      type: "attraction",
      coords: { lat: 36.1408, lon: -5.3536 },
    })
    placeNameOnly = await admin.collection("places").create({
      name: "Halifax",
      country: "Canada",
      type: "port",
      coords: { lat: 44.6488, lon: -63.5752 },
    })
    await admin.collection("activities").create({
      scope: scopeA.id,
      occasion: occasion.id,
      created_by: member.id,
      place: place.id,
      name: `ref-act-${stamp}`,
      status: "planned",
    })
    source = await admin.collection("sources").create({
      name: `ref-src-${stamp}`,
      url: "https://example.test/ref",
      class: "manual",
      license: "NCL-terms",
      terms_url: "https://example.test/terms",
      may_store_raw: false,
      may_redistribute: true,
      attribution: "Norwegian Cruise Line",
      fetched_on: "2026-08-01",
    })
    fact = await admin.collection("facts").create({
      subject_ref: "places/" + place.id,
      key: "currency",
      value: { primary: "GBP", also: "EUR" },
      source: source.id,
      observed_on: "2026-08-01",
      confidence: 0.95,
      rule_version: "1.0.0",
    })
    fact2 = await admin.collection("facts").create({
      subject_ref: "places/" + place.id,
      key: "timezone",
      value: { tz: "Europe/Gibraltar" },
      source: source.id,
      observed_on: "2026-08-01",
      confidence: 0.9,
      rule_version: "1.0.0",
    })
    factDay = await admin.collection("facts").create({
      subject_ref: "days/" + day.id,
      key: "port_note",
      value: { note: "tender" },
      observed_on: "2026-08-01",
      confidence: 0.8,
      rule_version: "1.0.0",
    })
    factNameOnly = await admin.collection("facts").create({
      subject_ref: "places/" + placeNameOnly.id,
      key: "currency",
      value: { primary: "CAD" },
      rule_version: "1.0.0",
    })
    memoryB = await admin.collection("memories").create({
      scope: scopeB.id,
      created_by: outsider.id,
      kind: "note",
      caption: `ref-mem-b-${stamp}`,
    })
    memoryA = await admin.collection("memories").create({
      scope: scopeA.id,
      created_by: member.id,
      kind: "note",
      caption: `ref-mem-a-${stamp}`,
    })
    factMemoryOther = await admin.collection("facts").create({
      subject_ref: "memories/" + memoryB.id,
      key: "caption",
      value: { text: "other" },
      rule_version: "1.0.0",
    })
    factMemoryA = await admin.collection("facts").create({
      subject_ref: "memories/" + memoryA.id,
      key: "caption",
      value: { text: "same-scope" },
      rule_version: "1.0.0",
    })
    invite = await admin.collection("invites").create({
      code: "ref " + stamp + " word code",
      user: member.id,
      home_scope: scopeA.id,
      granted_scopes: [scopeA.id],
      created_by: member.id,
    })
    memberPb = await authUser(member.email, PASSWORD)
    outsiderPb = await authUser(outsider.email, PASSWORD)
  })

  it("a scope member reads the linked place and its fact", async () => {
    const { status, text, body } = await readJson(
      await getReference(memberPb.authStore.token, { scope: scopeA.id })
    )
    assert.equal(status, 200, text)
    const placeIds = idsOf(body && body.places)
    const factIds = idsOf(body && body.facts)
    assert.equal(placeIds.includes(place.id), true, "place must arrive")
    assert.equal(factIds.includes(fact.id), true, "fact must arrive")
    const got = (body.facts || []).find((row) => row.id === fact.id)
    assert.ok(got, "fact row missing")
    assert.equal(got.subject_ref, "places/" + place.id)
  })

  it("no client lists or views a T5 collection", async () => {
    const rows = {
      places: place.id,
      facts: fact.id,
      sources: source.id,
      invites: invite.id,
    }
    const sessions = [memberPb, makeClient()]
    for (const pb of sessions) {
      for (const name of T5_NAMES) {
        await assert.rejects(
          () => pb.collection(name).getFullList(),
          (err) => {
            const s = errStatus(err)
            assert.ok(s === 403 || s === 404, name + " list expected 403/404, got " + s)
            return true
          }
        )
        await assert.rejects(
          () => pb.collection(name).getOne(rows[name] || "xxxxxxxxxxxxxxx"),
          (err) => {
            const s = errStatus(err)
            assert.ok(s === 403 || s === 404, name + " view expected 403/404, got " + s)
            return true
          }
        )
      }
    }
  })

  it("returns both facts that share the same place token", async () => {
    const { status, text, body } = await readJson(
      await getReference(memberPb.authStore.token, { scope: scopeA.id })
    )
    assert.equal(status, 200, text)
    const factIds = idsOf(body && body.facts)
    assert.equal(factIds.includes(fact.id), true)
    assert.equal(factIds.includes(fact2.id), true)
  })

  it("returns a fact keyed to the in-scope day", async () => {
    const { status, text, body } = await readJson(
      await getReference(memberPb.authStore.token, { scope: scopeA.id })
    )
    assert.equal(status, 200, text)
    const got = (body.facts || []).find((row) => row.id === factDay.id)
    assert.ok(got, "days fact must arrive")
    assert.equal(got.subject_ref, "days/" + day.id)
  })

  it("subject=places/<id> keeps that place and drops a day fact", async () => {
    const { status, text, body } = await readJson(
      await getReference(memberPb.authStore.token, {
        scope: scopeA.id,
        subject: "places/" + place.id,
      })
    )
    assert.equal(status, 200, text)
    const placeIds = idsOf(body && body.places)
    const factIds = idsOf(body && body.facts)
    assert.deepEqual(placeIds, [place.id])
    assert.equal(factIds.includes(fact.id), true)
    assert.equal(factIds.includes(fact2.id), true)
    assert.equal(factIds.includes(factDay.id), false)
  })

  it("does not invent a places token from day.place_name", async () => {
    const { status, text, body } = await readJson(
      await getReference(memberPb.authStore.token, { scope: scopeA.id })
    )
    assert.equal(status, 200, text)
    const placeIds = idsOf(body && body.places)
    const factIds = idsOf(body && body.facts)
    assert.equal(placeIds.includes(placeNameOnly.id), false)
    assert.equal(factIds.includes(factNameOnly.id), false)
  })

  it("refuses a request with no Authorization", async () => {
    const { status } = await readJson(await getReference("", { scope: scopeA.id }))
    assert.ok(status === 401 || status === 403, "expected 401/403, got " + status)
  })

  it("hides another scope as not found", async () => {
    const { status, body } = await readJson(
      await getReference(outsiderPb.authStore.token, { scope: scopeA.id })
    )
    assert.equal(status, 404)
    const blob = JSON.stringify(body || {})
    assert.equal(blob.includes(place.id), false)
    assert.equal(blob.includes(fact.id), false)
  })

  it("drops a fact whose subject_ref names another scope memory", async () => {
    const { status, text, body } = await readJson(
      await getReference(memberPb.authStore.token, { scope: scopeA.id })
    )
    assert.equal(status, 200, text)
    const factIds = idsOf(body && body.facts)
    assert.equal(factIds.includes(factMemoryOther.id), false)
    assert.equal(factIds.includes(fact.id), true)
  })

  it("drops an in-scope T4 memories fact", async () => {
    const { status, text, body } = await readJson(
      await getReference(memberPb.authStore.token, { scope: scopeA.id })
    )
    assert.equal(status, 200, text)
    const factIds = idsOf(body && body.facts)
    assert.equal(factIds.includes(factMemoryA.id), false)
    assert.equal(factIds.includes(fact.id), true)
  })

  it("refuses a missing scope query", async () => {
    const { status, text } = await readJson(
      await getReference(memberPb.authStore.token, {})
    )
    assert.equal(status, 400)
    assert.match(String(text), /scope is required/i)
  })

  it("returns empty arrays for an unknown subject token", async () => {
    const { status, text, body } = await readJson(
      await getReference(memberPb.authStore.token, {
        scope: scopeA.id,
        subject: "place/gibraltar",
      })
    )
    assert.equal(status, 200, text)
    assert.deepEqual(body.places, [])
    assert.deepEqual(body.facts, [])
  })

  it("keeps live T5 rules closed", async () => {
    for (const name of T5_NAMES) {
      const col = await admin.collections.getOne(name)
      for (const key of RULE_KEYS) {
        assert.equal(
          closedRule(col[key]),
          true,
          name + "." + key + " live " + JSON.stringify(col[key])
        )
      }
    }
  })

  it("returns places and facts only, with stored JSON", async () => {
    const { status, text, body } = await readJson(
      await getReference(memberPb.authStore.token, { scope: scopeA.id })
    )
    assert.equal(status, 200, text)
    assert.ok(Array.isArray(body.places), "places array")
    assert.ok(Array.isArray(body.facts), "facts array")
    assert.equal(Object.prototype.hasOwnProperty.call(body, "sources"), true)
    assert.equal(Object.prototype.hasOwnProperty.call(body, "invites"), false)
    const p = (body.places || []).find((row) => row.id === place.id)
    assert.ok(p, "mapped place missing")
    assert.equal(p.name, place.name)
    assert.equal(p.country, "UK territory")
    assert.equal(p.type, "attraction")
    assert.equal(typeof p.coords, "object")
    assert.equal(p.coords.lat, 36.1408)
    assert.equal(p.coords.lon, -5.3536)
    const f = (body.facts || []).find((row) => row.id === fact.id)
    assert.ok(f, "mapped fact missing")
    assert.equal(f.subject_ref, "places/" + place.id)
    assert.equal(f.key, "currency")
    assert.equal(typeof f.value, "object")
    assert.equal(f.value.primary, "GBP")
    assert.deepEqual(f.source, [source.id])
    assert.equal(Object.prototype.hasOwnProperty.call(f, "rule_version"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(f, "derivation"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(body, "claims"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(body, "ships"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(body, "decks"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(body, "cabins"), false)
    const blob = JSON.stringify(body)
    assert.equal(blob.includes(invite.id), false)
  })

  it("returns cited sources with five payload keys (Then-cell 3)", async () => {
    const { status, text, body } = await readJson(
      await getReference(memberPb.authStore.token, { scope: scopeA.id })
    )
    assert.equal(status, 200, text)
    assert.ok(Array.isArray(body.sources), "sources array")
    const got = (body.sources || []).find((row) => row.id === source.id)
    assert.ok(got, "cited source must arrive")
    assert.deepEqual(Object.keys(got).sort(), [
      "attribution",
      "class",
      "id",
      "name",
      "url",
    ])
    assert.equal(got.id, source.id)
    assert.equal(got.name, source.name)
    assert.equal(got.url, source.url)
    assert.equal(got.attribution, source.attribution)
    assert.equal(got.class, source.class)
    assert.equal(Object.prototype.hasOwnProperty.call(got, "may_store_raw"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(got, "may_redistribute"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(got, "terms_url"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(got, "fetched_on"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(body, "invites"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(body, "claims"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(body, "ships"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(body, "decks"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(body, "cabins"), false)
  })

  it("does not invent a source for a fact with no source (edge)", async () => {
    const { status, text, body } = await readJson(
      await getReference(memberPb.authStore.token, {
        scope: scopeA.id,
        subject: "days/" + day.id,
      })
    )
    assert.equal(status, 200, text)
    const factIds = idsOf(body && body.facts)
    assert.equal(factIds.includes(factDay.id), true)
    assert.ok(Array.isArray(body.sources), "sources array")
    assert.deepEqual(body.sources, [])
  })

  it("keeps RULES.T5 all-null in collection_rules.js", () => {
    const src = readFileSync(join(root, "pb/pb_hooks/collection_rules.js"), "utf8")
    const m = src.match(/T5:\s*\{([^}]+)\}/)
    assert.ok(m, "RULES.T5 missing")
    assert.match(m[1], /listRule:\s*null/)
    assert.match(m[1], /viewRule:\s*null/)
    assert.match(m[1], /createRule:\s*null/)
    assert.match(m[1], /updateRule:\s*null/)
    assert.match(m[1], /deleteRule:\s*null/)
  })
})
