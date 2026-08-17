/**
 * One engine plus two descriptors. Context is declarative.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { loadDescriptor } from "../../tools/pipeline/load.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const engine = require(join(root, "pb/pb_hooks/pipeline/engine.js"))
const artwork = require(join(root, "pb/pb_hooks/pipeline/artwork.js"))
const caption = require(join(root, "pb/pb_hooks/pipeline/caption.js"))
const promptLib = require(join(root, "pb/pb_hooks/artwork_prompt_lib.js"))
const pack = require(join(root, "pb/pb_hooks/artwork_style_pack.js"))
const voice = require(join(root, "pb/pb_hooks/caption_voice_pack.js"))
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))

const HALIFAX = {
  id: "day4",
  subject_collection: "days",
  subject_id: "day4",
  role: "postcard",
  port_name: "Halifax",
  country: "Canada",
  kind: "port",
  date: "2026-09-29",
}

const BREAKFAST = {
  id: "occ1",
  subject_collection: "occasions",
  subject_id: "occ1",
  role: "postcard",
  label: "Breakfast",
  exposure: "indoor",
  dress_code: "casual",
  start: "08:00",
  date: "2026-09-29",
  port_name: "Halifax",
}

describe("descriptors", () => {
  it("artwork names the artworks collection and ARTWORK_OF (expected)", () => {
    assert.equal(artwork.collection, "artworks")
    assert.equal(artwork.catalogTable, "ARTWORK_OF")
    assert.equal(artwork.subjectAxis, "stop")
    assert.deepEqual(artwork.roles, ["postcard"])
    assert.equal(artwork.packName, "artwork_style_pack")
    assert.equal(artwork.context.days, "self")
    assert.equal(artwork.context.occasions, "parent")
    assert.equal(artwork.coalescePolicy, "skip-if-live")
    assert.equal(artwork.leaseMinutes, 20)
    assert.ok(Array.isArray(artwork.provenanceFields))
    assert.ok(artwork.provenanceFields.includes("prompt_hash"))
    assert.ok(artwork.transitions.requested.generating)
    assert.equal(typeof artwork.render, "function")
    assert.equal(typeof artwork.publish.materialize, "function")
    assert.equal(typeof artwork.publish.writeManifest, "function")
    assert.equal(typeof artwork.publish.reconcileFiles, "function")
  })

  it("caption names the captions collection and CAPTION_OF (expected)", () => {
    assert.equal(caption.collection, "captions")
    assert.equal(caption.catalogTable, "CAPTION_OF")
    assert.equal(caption.subjectAxis, "day")
    assert.deepEqual(caption.roles, ["hero"])
    assert.equal(caption.packName, "caption_voice_pack")
    assert.equal(caption.context, "self")
    assert.equal(caption.coalescePolicy, "restamp-and-supersede")
    assert.equal(caption.leaseMinutes, 10)
    assert.ok(Array.isArray(caption.provenanceFields))
    assert.ok(caption.transitions.review.requested)
    assert.equal(typeof caption.render, "function")
    assert.equal(typeof caption.publish.materialize, "function")
  })

  it("tools/pipeline loads the same descriptor files (expected)", () => {
    const viaTool = loadDescriptor("artwork")
    assert.equal(viaTool.collection, artwork.collection)
    assert.equal(viaTool.context.days, "self")
    const viaCaption = loadDescriptor("caption")
    assert.equal(viaCaption.collection, caption.collection)
    assert.equal(viaCaption.context, "self")
  })

  it("tools/pipeline refuses an unknown name (error)", () => {
    assert.throws(() => loadDescriptor("tryon"), /unknown descriptor/)
    assert.throws(() => loadDescriptor(""), /unknown descriptor/)
    assert.throws(() => loadDescriptor(), /unknown descriptor/)
  })
})

describe("resolveContext", () => {
  it("self matches contextFromSubject (expected)", () => {
    const ctx = engine.resolveContext(artwork, "days", HALIFAX)
    assert.deepEqual(ctx, promptLib.contextFromSubject(HALIFAX))
    assert.equal(ctx.season, "early autumn light")
    assert.equal(ctx.timeOfDay, "morning")
  })

  it("parent matches contextFromOccasion (expected)", () => {
    const ctx = engine.resolveContext(artwork, "occasions", BREAKFAST)
    assert.deepEqual(ctx, promptLib.contextFromOccasion(BREAKFAST))
    assert.equal(ctx.place, "set in Halifax on 2026-09-29")
    assert.match(ctx.composition, /that event filling the frame/)
  })

  it("string context applies to every subject (edge)", () => {
    const ctx = engine.resolveContext(caption, "days", HALIFAX)
    assert.deepEqual(ctx, promptLib.contextFromSubject(HALIFAX))
  })

  it("facts/extraFacts object uses facts as the mode (edge)", () => {
    const desc = { context: { facts: "parent", extraFacts: "children" } }
    const ctx = engine.resolveContext(desc, "days", BREAKFAST)
    assert.deepEqual(ctx, promptLib.contextFromOccasion(BREAKFAST))
  })

  it("missing descriptor or empty mode defaults to self (boundary)", () => {
    const ctx = engine.resolveContext(null, "days", HALIFAX)
    assert.deepEqual(ctx, promptLib.contextFromSubject(HALIFAX))
    const empty = engine.resolveContext({ context: "" }, "days", HALIFAX)
    assert.deepEqual(empty, promptLib.contextFromSubject(HALIFAX))
    const blank = engine.resolveContext({ context: {} }, "places", HALIFAX)
    assert.deepEqual(blank, promptLib.contextFromSubject(HALIFAX))
  })

  it("unknown context mode is refused (error)", () => {
    assert.throws(
      () => engine.resolveContext({ context: "sibling" }, "days", HALIFAX),
      /unknown context/
    )
    assert.throws(
      () => engine.resolveContext({ context: { days: "cousin" } }, "days", HALIFAX),
      /unknown context/
    )
  })

  it("children folds PARENT_OF child fact fields (expected)", () => {
    const childrenDesc = { context: "children" }
    const occA = {
      id: "occ1",
      day: "day4",
      label: "Old Town walk",
      kind: "excursion",
      start: "10:00",
    }
    const occB = {
      id: "occ2",
      day: "day4",
      label: "Dinner",
      kind: "dinner",
      start: "18:00",
    }
    const otherDay = {
      id: "occ3",
      day: "day5",
      label: "Skip me",
      kind: "show",
      start: "21:00",
    }
    const ctx = engine.resolveContext(childrenDesc, "days", HALIFAX, {
      children: [occA, occB, otherDay],
      childFacts: ["id", "label", "kind", "start"],
      catalog: catalog,
    })
    assert.equal(ctx.season, "early autumn light")
    assert.deepEqual(ctx.children, [
      { id: "occ1", label: "Old Town walk", kind: "excursion", start: "10:00" },
      { id: "occ2", label: "Dinner", kind: "dinner", start: "18:00" },
    ])
  })

  it("children with no rows or no parent id yields an empty fold (boundary)", () => {
    const empty = engine.resolveContext(
      { context: "children" },
      "days",
      HALIFAX,
      { children: [], catalog: catalog }
    )
    assert.deepEqual(empty.children, [])
    const noId = engine.resolveContext(
      { context: "children" },
      "days",
      { subject_collection: "days", kind: "port", date: "2026-09-29" },
      {
        children: [{ id: "occ1", day: "day4", label: "walk" }],
        childFacts: ["label"],
        catalog: catalog,
      }
    )
    assert.deepEqual(noId.children, [])
    const skipped = engine.resolveContext(
      { context: "children" },
      "days",
      HALIFAX,
      { children: [null, undefined], catalog: catalog }
    )
    assert.deepEqual(skipped.children, [])
  })

  it("children without childFacts keeps the matching child row (edge)", () => {
    const child = { id: "occ1", day: "day4", label: "walk", extra: "keep" }
    const ctx = engine.resolveContext(
      { context: "children" },
      "days",
      HALIFAX,
      { children: [child], catalog: catalog }
    )
    assert.equal(ctx.children.length, 1)
    assert.equal(ctx.children[0].extra, "keep")
  })

  it("children uses CAPTION_OF.occasionFacts when childFacts is omitted (edge)", () => {
    const child = {
      id: "occ1",
      day: "day4",
      label: "walk",
      kind: "excursion",
      start: "10:00",
      dress_code: "casual",
    }
    const ctx = engine.resolveContext(
      { context: "children", catalogTable: "CAPTION_OF" },
      "days",
      HALIFAX,
      { children: [child], catalog: catalog }
    )
    assert.deepEqual(ctx.children, [
      { id: "occ1", label: "walk", kind: "excursion", start: "10:00" },
    ])
    assert.equal(ctx.children[0].dress_code, undefined)
  })
})

describe("fill", () => {
  it("resolves self context before artwork fill when none is passed (expected)", () => {
    const filled = engine.fill(artwork, HALIFAX, catalog.ARTWORK_OF.days, pack.styles["journal-watercolour"])
    const expected = promptLib.fillArtworkCreate(
      HALIFAX,
      catalog.ARTWORK_OF.days,
      pack.styles["journal-watercolour"],
      promptLib.contextFromSubject(HALIFAX)
    )
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    assert.equal(filled.prompt, expected.prompt)
    assert.equal(filled.subject_key, "days:canada/halifax")
  })

  it("resolves parent context for an occasion (expected)", () => {
    const filled = engine.fill(
      artwork,
      BREAKFAST,
      catalog.ARTWORK_OF.occasions,
      pack.styles["journal-watercolour"]
    )
    const expected = promptLib.fillArtworkCreate(
      BREAKFAST,
      catalog.ARTWORK_OF.occasions,
      pack.styles["journal-watercolour"],
      promptLib.contextFromOccasion(BREAKFAST)
    )
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    assert.equal(filled.prompt, expected.prompt)
    assert.match(filled.prompt, /set in Halifax/)
  })

  it("keeps an explicit context and does not re-resolve (edge)", () => {
    const filled = engine.fill(
      artwork,
      HALIFAX,
      catalog.ARTWORK_OF.days,
      pack.styles["journal-watercolour"],
      { season: "forced season" }
    )
    assert.equal(filled.ok, true)
    assert.match(filled.prompt, /forced season/)
  })

  it("fills a caption through the caption descriptor (expected)", () => {
    const row = {
      subject_collection: "days",
      subject_id: "day4",
      role: "hero",
      date: "2026-09-29",
      kind: "port",
      port_name: "Halifax",
      country: "Canada",
    }
    const filled = engine.fill(caption, row, catalog.CAPTION_OF.days, voice, {
      slot: "port",
      kind: "port",
      date: "2026-09-29",
      facts_hash: "abc",
      place_tokens: ["halifax", "canada"],
    })
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    assert.equal(filled.subject_key, "days:2026-09-29")
    assert.equal(filled.status, "requested")
  })

  it("unknown role is refused (error)", () => {
    const filled = engine.fill(
      artwork,
      { ...HALIFAX, role: "banner" },
      catalog.ARTWORK_OF.days,
      pack.styles["journal-watercolour"]
    )
    assert.equal(filled.ok, false)
    assert.ok(filled.errors.some((e) => /role/.test(e)))
  })
})

describe("render and publish stubs", () => {
  it("artwork render calls the provider (expected)", () => {
    const out = artwork.render({ id: "a1" }, { generate: (row) => ({ bytes: "x", id: row.id }) })
    assert.deepEqual(out, { bytes: "x", id: "a1" })
  })

  it("render without a provider fails (error)", () => {
    assert.throws(() => artwork.render({ id: "a1" }), /provider/)
    assert.throws(() => artwork.render({ id: "a1" }, {}), /provider/)
    assert.throws(() => caption.render({ id: "c1" }, null), /provider/)
  })

  it("publish helpers return null until the tool half lands (boundary)", () => {
    assert.equal(artwork.publish.materialize(), null)
    assert.equal(artwork.publish.writeManifest(), null)
    assert.equal(artwork.publish.reconcileFiles(), null)
    assert.equal(caption.publish.materialize(), null)
    assert.equal(caption.publish.writeManifest(), null)
    assert.equal(caption.publish.reconcileFiles(), null)
  })
})

describe("engine edges", () => {
  it("bound fill and resolveContext match the engine (expected)", () => {
    const ctx = artwork.resolveContext("days", HALIFAX)
    assert.deepEqual(ctx, engine.resolveContext(artwork, "days", HALIFAX))
    const filled = artwork.fill(
      HALIFAX,
      catalog.ARTWORK_OF.days,
      pack.styles["journal-watercolour"]
    )
    assert.equal(filled.ok, true, filled.errors && filled.errors.join("; "))
    const capFilled = caption.fill(
      {
        subject_collection: "days",
        subject_id: "day4",
        role: "hero",
        date: "2026-09-29",
        kind: "port",
      },
      catalog.CAPTION_OF.days,
      voice,
      { slot: "port", date: "2026-09-29", facts_hash: "abc", place_tokens: [] }
    )
    assert.equal(capFilled.ok, true, capFilled.errors && capFilled.errors.join("; "))
  })

  it("caption render calls the provider (expected)", () => {
    const out = caption.render({ id: "c1" }, { generate: (row) => ({ text: row.id }) })
    assert.deepEqual(out, { text: "c1" })
  })

  it("fill accepts a ledger array and a packOverride object (edge)", () => {
    const row = {
      subject_collection: "days",
      subject_id: "day4",
      role: "hero",
      date: "2026-09-29",
      kind: "port",
      port_name: "Halifax",
      country: "Canada",
    }
    const viaLedger = engine.fill(caption, row, catalog.CAPTION_OF.days, voice, [])
    assert.equal(viaLedger.ok, true, viaLedger.errors && viaLedger.errors.join("; "))
    const viaPack = engine.fill(
      artwork,
      HALIFAX,
      catalog.ARTWORK_OF.days,
      pack.styles["journal-watercolour"],
      {
        packOverride: {
          ...pack,
          curated: { "days:canada/halifax": "from-engine-override" },
          negative: "neg",
        },
      }
    )
    assert.equal(viaPack.ok, true, viaPack.errors && viaPack.errors.join("; "))
    assert.equal(viaPack.prompt, "from-engine-override")
  })

  it("fill treats a slot-only object as explicit context (edge)", () => {
    const filled = engine.fill(
      artwork,
      HALIFAX,
      catalog.ARTWORK_OF.days,
      pack.styles["journal-watercolour"],
      { slot: "sea" }
    )
    assert.equal(filled.ok, true)
    const placeOnly = engine.fill(
      artwork,
      HALIFAX,
      catalog.ARTWORK_OF.days,
      pack.styles["journal-watercolour"],
      { place: "set in a test port" }
    )
    assert.equal(placeOnly.ok, true)
    assert.match(placeOnly.prompt, /set in a test port/)
    const todOnly = engine.fill(
      artwork,
      HALIFAX,
      catalog.ARTWORK_OF.days,
      pack.styles["journal-watercolour"],
      { timeOfDay: "midnight" }
    )
    assert.equal(todOnly.ok, true)
    assert.match(todOnly.prompt, /midnight/)
  })

  it("children accepts relation ids, numeric ids, and a bare catalog (edge)", () => {
    const ctx = engine.resolveContext(
      { context: "children" },
      "days",
      { id: "day4", kind: "port", date: "2026-09-29" },
      {
        children: [
          { id: "occ1", day: { id: "day4" }, label: "walk" },
          { id: "occ2", day: 4, label: "skip" },
          { id: "occ3", day: {}, label: "empty" },
        ],
        childFacts: ["label"],
      }
    )
    assert.deepEqual(ctx.children, [{ label: "walk" }])
    const numeric = engine.resolveContext(
      { context: "children" },
      "days",
      { id: 4, kind: "sea", date: "2026-09-30" },
      {
        children: [{ id: "occ9", day: 4, label: "deck" }],
        childFacts: ["label"],
        catalog: catalog,
      }
    )
    assert.deepEqual(numeric.children, [{ label: "deck" }])
  })

  it("children with no occasionFacts list stays empty-named (boundary)", () => {
    const ctx = engine.resolveContext(
      { context: "children", catalogTable: "CAPTION_OF" },
      "places",
      { id: "p1" },
      {
        children: [{ id: "c1", name: "x" }],
        catalog: { PARENT_OF: {}, CAPTION_OF: { places: { facts: ["name"] } } },
      }
    )
    assert.equal(ctx.children.length, 1)
    assert.equal(ctx.children[0].name, "x")
  })

  it("children without a subjectFrom helper still folds (boundary)", () => {
    const ctx = engine.resolveContext(
      { context: "children" },
      "days",
      HALIFAX,
      {
        children: [{ id: "occ1", day: "day4", label: "walk" }],
        childFacts: ["label"],
        catalog: catalog,
        promptLib: {},
      }
    )
    assert.deepEqual(ctx.children, [{ label: "walk" }])
    assert.equal(ctx.season, undefined)
  })

  it("bind with no extras still resolves (boundary)", () => {
    const bound = engine.bind({ collection: "artworks", context: "self" })
    const ctx = bound.resolveContext("days", HALIFAX)
    assert.equal(ctx.season, "early autumn light")
    const filled = bound.fill(
      HALIFAX,
      catalog.ARTWORK_OF.days,
      pack.styles["journal-watercolour"]
    )
    assert.equal(filled.ok, true)
    const none = engine.bind({ context: "self" }, null)
    assert.equal(none.resolveContext("days", HALIFAX).season, "early autumn light")
    const mode = engine.contextMode({ context: 1 }, "days")
    assert.equal(mode, "self")
  })

  it("pickFacts drops empty values (edge)", () => {
    const ctx = engine.resolveContext(
      { context: "children" },
      "days",
      HALIFAX,
      {
        children: [{ id: "occ1", day: "day4", label: "", kind: "excursion" }],
        childFacts: ["label", "kind"],
        catalog: catalog,
      }
    )
    assert.deepEqual(ctx.children, [{ kind: "excursion" }])
  })
})

describe("wired hooks read the descriptor", () => {
  it("artwork create has no collection ternary (expected)", () => {
    const src = readFileSync(join(root, "pb/pb_hooks/artwork.pb.js"), "utf8")
    assert.match(src, /pipeline\/engine\.js/)
    assert.match(src, /pipeline\/artwork\.js/)
    assert.match(src, /engine\.resolveContext\(artworkDesc/)
    assert.doesNotMatch(src, /contextFromOccasion/)
    assert.doesNotMatch(src, /contextFromSubject/)
  })

  it("caption create requires the caption descriptor (expected)", () => {
    const src = readFileSync(join(root, "pb/pb_hooks/caption.pb.js"), "utf8")
    assert.match(src, /pipeline\/engine\.js/)
    assert.match(src, /pipeline\/caption\.js/)
  })
})
