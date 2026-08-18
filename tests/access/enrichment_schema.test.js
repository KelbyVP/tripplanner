/**
 * Live Plane 3b schema: claims, ships, decks, cabins, and multi-select facts.source.
 * Superuser writes. Catalog pins run without a live server.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  hasPb,
  authAdmin,
  authUser,
  createUser,
  makeStamp,
  errStatus,
  errText,
} from "../support/harness.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))

const ATTRIB_TOKEN = "source attribution is required"
const RULE_KEYS = [
  "listRule",
  "viewRule",
  "createRule",
  "updateRule",
  "deleteRule",
]
const NEW_T5 = ["claims", "ships", "decks", "cabins"]
const PASSWORD = "TestPass-EnrichmentSchema-2026!"

function fieldByName(col, name) {
  return (col.fields || []).find((f) => f.name === name) || null
}

function licenseBody(overrides) {
  return {
    license: "NCL-terms",
    terms_url: "https://example.test/terms",
    may_store_raw: false,
    may_redistribute: true,
    attribution: "Norwegian Cruise Line",
    fetched_on: "2026-08-01",
    ...(overrides || {}),
  }
}

function hasToken(text, token) {
  return String(text || "").toLowerCase().includes(String(token).toLowerCase())
}

function asIds(val) {
  if (val == null || val === "") return []
  const list = Array.isArray(val) ? val : [val]
  return list
    .map((item) => (item && item.id ? String(item.id) : String(item || "")))
    .filter(Boolean)
}

function decodeJson(val) {
  if (val == null || val === "") return val
  if (typeof val === "string") {
    try {
      return JSON.parse(val)
    } catch {
      return val
    }
  }
  return val
}

function indexTexts(col) {
  return (col.indexes || []).map((entry) => {
    if (typeof entry === "string") return entry
    if (entry && typeof entry === "object") return JSON.stringify(entry)
    return String(entry)
  })
}

function closedRule(v) {
  return v == null || v === ""
}

describe("catalog pins for claims and spatial collections", () => {
  it("PARENT_OF, ARTWORK_OF, CAPTION_OF, and AFTER_WRITE omit the four names", () => {
    for (const tableName of ["PARENT_OF", "ARTWORK_OF", "CAPTION_OF", "AFTER_WRITE"]) {
      const table = catalog[tableName] || {}
      for (const name of NEW_T5) {
        assert.equal(
          Object.prototype.hasOwnProperty.call(table, name),
          false,
          tableName + "." + name
        )
      }
    }
  })

  it("EXPORT_OF classifies claims as never and the spatial trio as shareable", () => {
    assert.equal(catalog.EXPORT_OF.claims, "never")
    assert.equal(catalog.EXPORT_OF.ships, "shareable")
    assert.equal(catalog.EXPORT_OF.decks, "shareable")
    assert.equal(catalog.EXPORT_OF.cabins, "shareable")
  })

  it("catalog has no ENRICH_OF own-property", () => {
    assert.equal(
      Object.prototype.hasOwnProperty.call(catalog, "ENRICH_OF"),
      false
    )
  })
})

describe("enrichment schema", { skip: !hasPb }, () => {
  let admin
  let stamp

  before(async () => {
    admin = await authAdmin()
    stamp = makeStamp()
  })

  async function makeSource(name, overrides) {
    return admin.collection("sources").create({
      name: `${name}-${stamp}`,
      url: "https://example.test/" + name,
      ...licenseBody(overrides),
    })
  }

  it("stores two current claims and a two-cite fact (Then-cell 1)", async () => {
    const srcA = await makeSource("enr-a", {
      license: "CC0-1.0",
      attribution: "",
    })
    const srcB = await makeSource("enr-b", {
      license: "CC-BY-SA-4.0",
      attribution: "Wikivoyage contributors",
    })
    const subjectRef = "places/enr-" + stamp
    const key = "currency"
    const claimA = await admin.collection("claims").create({
      subject_ref: subjectRef,
      key,
      value: { primary: "EUR" },
      source: srcA.id,
      extractor_version: "1.0.0",
      status: "current",
    })
    const claimB = await admin.collection("claims").create({
      subject_ref: subjectRef,
      key,
      value: { primary: "EUR" },
      source: srcB.id,
      extractor_version: "1.0.0",
      status: "current",
    })
    assert.ok(claimA.id)
    assert.ok(claimB.id)
    assert.notEqual(claimA.id, claimB.id)
    const fact = await admin.collection("facts").create({
      subject_ref: subjectRef,
      key,
      value: { primary: "EUR" },
      source: [srcA.id, srcB.id],
      rule_version: "1.0.0",
      derivation: { fold: "highest-confidence-then-newest" },
    })
    const stored = await admin.collection("facts").getOne(fact.id)
    assert.deepEqual(asIds(stored.source).sort(), [srcA.id, srcB.id].sort())
    assert.equal(stored.rule_version, "1.0.0")
    const deriv = decodeJson(stored.derivation)
    assert.equal(deriv && deriv.fold, "highest-confidence-then-newest")
    const superseded = await admin.collection("claims").create({
      subject_ref: subjectRef,
      key,
      value: { primary: "GBP" },
      source: srcA.id,
      extractor_version: "1.0.0",
      status: "superseded",
    })
    const reread = await admin.collection("claims").getOne(superseded.id)
    assert.equal(reread.id, superseded.id)
    assert.equal(reread.status, "superseded")
  })

  it("reads a cabin through its deck and its ship (Then-cell 2)", async () => {
    const ship = await admin.collection("ships").create({
      code: "ESCAPE",
      name: "Norwegian Escape",
    })
    const deck = await admin.collection("decks").create({
      ship: ship.id,
      code: "7",
    })
    const cabin = await admin.collection("cabins").create({
      deck: deck.id,
      cabin_number: "10704",
    })
    const gotCabin = await admin.collection("cabins").getOne(cabin.id)
    assert.equal(gotCabin.cabin_number, "10704")
    const deckId = asIds(gotCabin.deck)[0]
    assert.equal(deckId, deck.id)
    const gotDeck = await admin.collection("decks").getOne(deckId)
    assert.equal(gotDeck.code, "7")
    const shipId = asIds(gotDeck.ship)[0]
    assert.equal(shipId, ship.id)
    const gotShip = await admin.collection("ships").getOne(shipId)
    assert.equal(gotShip.code, "ESCAPE")
    assert.equal(gotShip.name, "Norwegian Escape")
  })

  it("locks field types, required flags, and maxSelect (schema)", async () => {
    const claims = await admin.collections.getOne("claims")
    const ships = await admin.collections.getOne("ships")
    const decks = await admin.collections.getOne("decks")
    const cabins = await admin.collections.getOne("cabins")
    const facts = await admin.collections.getOne("facts")

    const claimFields = {
      subject_ref: { type: "text", required: true },
      key: { type: "text", required: true },
      value: { type: "json", required: false },
      source: { type: "relation", required: true },
      observed_on: { type: "date", required: false },
      confidence: { type: "number", required: false },
      extractor_version: { type: "text", required: true },
      status: { type: "select", required: true },
    }
    for (const [name, want] of Object.entries(claimFields)) {
      const field = fieldByName(claims, name)
      assert.ok(field, "claims." + name + " missing")
      assert.equal(field.type, want.type, "claims." + name + " type")
      assert.equal(!!field.required, want.required, "claims." + name + " required")
    }
    assert.equal(fieldByName(claims, "source").maxSelect, 1)
    assert.equal(fieldByName(claims, "rule_version"), null)
    assert.equal(fieldByName(claims, "derivation"), null)
    const status = fieldByName(claims, "status")
    const statusValues = (status.values || []).slice().sort()
    assert.deepEqual(statusValues, ["current", "superseded"])

    assert.equal(fieldByName(ships, "code").type, "text")
    assert.equal(!!fieldByName(ships, "code").required, true)
    assert.equal(fieldByName(ships, "name").type, "text")
    assert.equal(!!fieldByName(ships, "name").required, true)

    assert.equal(fieldByName(decks, "ship").type, "relation")
    assert.equal(!!fieldByName(decks, "ship").required, true)
    assert.equal(fieldByName(decks, "ship").maxSelect, 1)
    assert.equal(fieldByName(decks, "code").type, "text")
    assert.equal(!!fieldByName(decks, "code").required, true)

    assert.equal(fieldByName(cabins, "deck").type, "relation")
    assert.equal(!!fieldByName(cabins, "deck").required, true)
    assert.equal(fieldByName(cabins, "deck").maxSelect, 1)
    assert.equal(fieldByName(cabins, "cabin_number").type, "text")
    assert.equal(!!fieldByName(cabins, "cabin_number").required, true)
    assert.equal(fieldByName(cabins, "ship"), null)

    assert.equal(fieldByName(facts, "source").type, "relation")
    assert.equal(!!fieldByName(facts, "source").required, false)
    assert.equal(fieldByName(facts, "source").maxSelect, 20)
    assert.equal(fieldByName(facts, "rule_version").type, "text")
    assert.equal(!!fieldByName(facts, "rule_version").required, true)
    assert.equal(fieldByName(facts, "derivation").type, "json")
    assert.equal(!!fieldByName(facts, "derivation").required, false)

    const claimIndexes = indexTexts(claims)
    for (const text of claimIndexes) {
      assert.equal(
        /idx_artworks_live/i.test(text),
        false,
        "claims must not copy idx_artworks_live"
      )
      const lower = text.toLowerCase()
      if (lower.includes("unique") && lower.includes("subject_ref") && /\bkey\b/.test(lower)) {
        assert.fail("claims must not unique (subject_ref, key)")
      }
    }
  })

  it("stores two current claims on the same key (expected)", async () => {
    const srcA = await makeSource("enr-dup-a", {
      license: "CC0-1.0",
      attribution: "",
    })
    const srcB = await makeSource("enr-dup-b", {
      license: "CC0-1.0",
      attribution: "",
    })
    const subjectRef = "places/enr-dup-" + stamp
    const first = await admin.collection("claims").create({
      subject_ref: subjectRef,
      key: "timezone",
      source: srcA.id,
      extractor_version: "1.0.0",
      status: "current",
    })
    const second = await admin.collection("claims").create({
      subject_ref: subjectRef,
      key: "timezone",
      source: srcB.id,
      extractor_version: "1.0.0",
      status: "current",
    })
    assert.ok(first.id)
    assert.ok(second.id)
    assert.notEqual(first.id, second.id)
  })

  it("stores claim confidence 0 (expected)", async () => {
    const src = await makeSource("enr-zero", {
      license: "CC0-1.0",
      attribution: "",
    })
    const claim = await admin.collection("claims").create({
      subject_ref: "places/enr-zero-" + stamp,
      key: "note",
      source: src.id,
      extractor_version: "1.0.0",
      status: "current",
      confidence: 0,
    })
    const stored = await admin.collection("claims").getOne(claim.id)
    assert.equal(stored.confidence, 0)
  })

  it("refuses a claim without source (error)", async () => {
    await assert.rejects(
      () =>
        admin.collection("claims").create({
          subject_ref: "places/enr-nosrc-" + stamp,
          key: "note",
          extractor_version: "1.0.0",
          status: "current",
        }),
      (err) => errStatus(err) === 400
    )
  })

  it("refuses a claim without extractor_version (error)", async () => {
    const src = await makeSource("enr-noext", {
      license: "CC0-1.0",
      attribution: "",
    })
    await assert.rejects(
      () =>
        admin.collection("claims").create({
          subject_ref: "places/enr-noext-" + stamp,
          key: "note",
          source: src.id,
          status: "current",
        }),
      (err) => errStatus(err) === 400
    )
  })

  it("refuses a fact without rule_version (error)", async () => {
    await assert.rejects(
      () =>
        admin.collection("facts").create({
          subject_ref: "places/enr-norule-" + stamp,
          key: "note",
          value: { text: "none" },
        }),
      (err) => errStatus(err) === 400
    )
  })

  it("stores a fact with no source when rule_version is present (expected)", async () => {
    const fact = await admin.collection("facts").create({
      subject_ref: "places/enr-nosrc-" + stamp,
      key: "note",
      value: { text: "none" },
      rule_version: "1.0.0",
    })
    assert.ok(fact.id)
    assert.deepEqual(asIds(fact.source), [])
  })

  it("stores a fact with one bare source id (expected)", async () => {
    const src = await makeSource("enr-one", {
      license: "CC0-1.0",
      attribution: "",
    })
    const fact = await admin.collection("facts").create({
      subject_ref: "places/enr-one-" + stamp,
      key: "note",
      value: { text: "one" },
      source: src.id,
      rule_version: "1.0.0",
    })
    assert.ok(fact.id)
    assert.deepEqual(asIds(fact.source), [src.id])
  })

  it("refuses a two-cite fact when one source needs a line and has none (error)", async () => {
    const cc0 = await makeSource("enr-mix-cc0", {
      license: "CC0-1.0",
      attribution: "",
    })
    const needs = await makeSource("enr-mix-need", {
      license: "CC-BY-SA-4.0",
      attribution: "",
    })
    await assert.rejects(
      () =>
        admin.collection("facts").create({
          subject_ref: "places/enr-mix-" + stamp,
          key: "note",
          value: { text: "mix" },
          source: [cc0.id, needs.id],
          rule_version: "1.0.0",
        }),
      (err) =>
        errStatus(err) === 400 && hasToken(errText(err), ATTRIB_TOKEN)
    )
  })

  it("refuses a cited multi-select source that clears attribution (error)", async () => {
    const keep = await makeSource("enr-clear-keep", {
      license: "CC0-1.0",
      attribution: "",
    })
    const cited = await makeSource("enr-clear-need", {
      license: "CC-BY-SA-4.0",
      attribution: "Wikivoyage contributors",
    })
    await admin.collection("facts").create({
      subject_ref: "places/enr-clear-" + stamp,
      key: "note",
      value: { text: "cited" },
      source: [keep.id, cited.id],
      rule_version: "1.0.0",
    })
    await assert.rejects(
      () => admin.collection("sources").update(cited.id, { attribution: "" }),
      (err) =>
        errStatus(err) === 400 && hasToken(errText(err), ATTRIB_TOKEN)
    )
  })

  it("keeps T5 rules null on the four new collections", async () => {
    for (const name of NEW_T5) {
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

  it("refuses a member list or view of the four new collections (error)", async () => {
    const member = await createUser(admin, {
      email: `enr-mem-${stamp}@tripplanner.test`,
      password: PASSWORD,
      displayName: "Enrichment Member",
    })
    const memberPb = await authUser(member.email, PASSWORD)
    const dummy = "xxxxxxxxxxxxxxxxxxxxx".slice(0, 15)
    for (const name of NEW_T5) {
      await assert.rejects(
        () => memberPb.collection(name).getFullList(),
        (err) => {
          const s = errStatus(err)
          assert.ok(s === 403 || s === 404, name + " list expected 403/404, got " + s)
          return true
        }
      )
      await assert.rejects(
        () => memberPb.collection(name).getOne(dummy),
        (err) => {
          const s = errStatus(err)
          assert.ok(s === 403 || s === 404, name + " view expected 403/404, got " + s)
          return true
        }
      )
    }
  })
})
