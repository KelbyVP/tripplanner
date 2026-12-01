/**
 * Likeness consent and input provenance. TDD step 2.9, gap C29.
 *
 * WHAT THIS PREVENTS
 * ------------------
 * The try-on descriptor (tdd-01-architecture 6.3) generates an image OF A
 * PERSON from photographs of that person. Nothing in the tree stopped one from
 * being requested: `travelers` carried no consent field, `artworks` recorded
 * neither which media an image was derived from nor a hash of that input, and
 * the artwork create path never asked. So a likeness could be generated for a
 * traveller who had not agreed to it, and afterwards nobody could say what it
 * had been made from.
 *
 * This is squarely the control CLAUDE.md agreement 5 says earns its place. It
 * defends against a MISTAKE by one of four named people - requesting a try-on
 * for the wrong traveller, or for one who declined - not against an attacker.
 * `docs/product-spec.md` calls the cost of one such mistake permanent.
 *
 * The columns are OPTIONAL in the migration and this library is the single
 * author of the 400, the shape Brief 12 K19 established: schema permissive,
 * one rule with one message.
 *
 * Try-on itself is not built. This is its precondition, landed first on
 * purpose: a descriptor added later cannot quietly skip a check that is
 * already wired into AFTER_WRITE.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

class BadRequestError extends Error {
  constructor(msg) {
    super(msg)
    this.name = "BadRequestError"
  }
}
globalThis.__hooks = hooksDir
globalThis.BadRequestError = BadRequestError

const lib = require(join(hooksDir, "assets/likeness_lib.js"))
const catalog = require(join(hooksDir, "catalog.js"))
const dispatch = require(join(hooksDir, "dispatch/after_write.js"))

function rec(fields) {
  return {
    id: fields.id,
    get(name) {
      return fields[name]
    },
    set(name, value) {
      fields[name] = value
    },
  }
}

function appWith(travelers) {
  return {
    findRecordById(collection, id) {
      const row = (travelers || {})[collection + "/" + id]
      if (!row) throw new Error("not found")
      return row
    },
  }
}

const CONSENTED = {
  "travelers/t1": rec({ id: "t1", likeness_consent: true, likeness_consent_on: "2026-09-01" }),
  "travelers/t2": rec({ id: "t2", likeness_consent: false }),
  "travelers/t3": rec({ id: "t3" }),
  // A source media row every likeness case can point at. Scopeless, so it
  // crosses no boundary and the scope rule below stays the subject of its own
  // suite rather than a condition on every other case.
  "memories/m1": rec({ id: "m1" }),
}

const SHA = "a".repeat(64)

describe("usesLikeness", () => {
  it("is true for an artwork whose subject is a traveller (expected)", () => {
    assert.equal(lib.usesLikeness(rec({ subject_collection: "travelers" })), true)
  })

  it("is true for any artwork that names source media (expected)", () => {
    // Provenance, not subject type: an image derived from a person's photo is
    // a likeness even when the row calls its subject something else.
    assert.equal(
      lib.usesLikeness(rec({ subject_collection: "days", source_media: ["m1"] })),
      true
    )
  })

  it("is false for an ordinary day postcard (boundary)", () => {
    assert.equal(lib.usesLikeness(rec({ subject_collection: "days" })), false)
    assert.equal(
      lib.usesLikeness(rec({ subject_collection: "days", source_media: [] })),
      false
    )
    assert.equal(lib.usesLikeness(null), false)
  })
})

describe("asId and asIdList read every relation shape PocketBase returns", () => {
  it("unwraps a bare id, a record and a list (expected)", () => {
    assert.equal(lib.asId("m1"), "m1")
    assert.equal(lib.asId({ id: "m2" }), "m2")
    assert.deepEqual(lib.asIdList(["m1", { id: "m2" }]), ["m1", "m2"])
    // A single relation reads back unwrapped, not as a one-item list.
    assert.deepEqual(lib.asIdList("m1"), ["m1"])
    assert.deepEqual(lib.asIdList({ id: "m2" }), ["m2"])
  })

  it("drops anything with no id rather than inventing one (error)", () => {
    assert.equal(lib.asId(null), "")
    assert.equal(lib.asId(0), "")
    assert.equal(lib.asId({ name: "nope" }), "")
    assert.deepEqual(lib.asIdList(null), [])
    assert.deepEqual(lib.asIdList([null, "", { name: "nope" }, "m1"]), ["m1"])
  })
})

describe("assertLikenessConsent", () => {
  it("accepts a consented traveller with full provenance (expected)", () => {
    dispatchOk({
      subject_collection: "travelers",
      subject_id: "t1",
      source_media: ["m1"],
      input_sha256: SHA,
    })
  })

  it("leaves an ordinary artwork alone (boundary)", () => {
    dispatchOk({ subject_collection: "days", subject_id: "day3" })
  })

  function dispatchOk(fields) {
    lib.assertLikenessConsent(appWith(CONSENTED), rec(fields))
  }

  function dispatchFails(fields, pattern) {
    assert.throws(
      () => lib.assertLikenessConsent(appWith(CONSENTED), rec(fields)),
      pattern
    )
  }

  it("refuses a traveller who has not consented (error)", () => {
    dispatchFails(
      {
        subject_collection: "travelers",
        subject_id: "t2",
        source_media: ["m1"],
        input_sha256: SHA,
      },
      /has not consented to a likeness/
    )
  })

  it("refuses a traveller whose consent was never recorded (error)", () => {
    // Absent is not yes. The default has to be refusal, because the column was
    // added to rows that predate the question.
    dispatchFails(
      {
        subject_collection: "travelers",
        subject_id: "t3",
        source_media: ["m1"],
        input_sha256: SHA,
      },
      /has not consented to a likeness/
    )
  })

  it("refuses a likeness with no source media (error)", () => {
    dispatchFails(
      { subject_collection: "travelers", subject_id: "t1", input_sha256: SHA },
      /source_media is required/
    )
  })

  it("refuses a likeness with no input hash (error)", () => {
    dispatchFails(
      {
        subject_collection: "travelers",
        subject_id: "t1",
        source_media: ["m1"],
      },
      /input_sha256 is required/
    )
  })

  it("refuses an input hash that is not a sha256 (error)", () => {
    // A provenance field that accepts anything records nothing.
    dispatchFails(
      {
        subject_collection: "travelers",
        subject_id: "t1",
        source_media: ["m1"],
        input_sha256: "not-a-hash",
      },
      /input_sha256 must be 64 hex/
    )
  })

  it("refuses a likeness that names no traveller (error)", () => {
    dispatchFails(
      { subject_collection: "days", source_media: ["m1"], input_sha256: SHA },
      /must name the traveller/
    )
  })

  it("refuses a traveller row that does not exist (error)", () => {
    dispatchFails(
      {
        subject_collection: "travelers",
        subject_id: "ghost",
        source_media: ["m1"],
        input_sha256: SHA,
      },
      /traveller not found/
    )
  })

  it("reads a relation-shaped source_media and subject_id (edge)", () => {
    lib.assertLikenessConsent(
      appWith(CONSENTED),
      rec({
        subject_collection: "travelers",
        subject_id: { id: "t1" },
        source_media: [{ id: "m1" }],
        input_sha256: SHA.toUpperCase(),
      })
    )
  })
})

describe("AFTER_WRITE runs more than one check per collection", () => {
  it("artworks names both the scope check and the likeness check (expected)", () => {
    // A collection can need two integrity rules. The table took one name per
    // collection, so the second would have had to hide inside the first.
    assert.deepEqual(catalog.AFTER_WRITE.artworks, [
      "assertArtworkSubjectScope",
      "assertLikenessConsent",
    ])
  })

  it("every named check resolves (expected)", () => {
    dispatch.validateAfterWriteCatalog()
  })

  it("still accepts a single name for the collections that have one (boundary)", () => {
    assert.equal(typeof catalog.AFTER_WRITE.album_media, "string")
    assert.equal(
      typeof dispatch.resolveAfterWriteCheck("assertAlbumMediaScope"),
      "function"
    )
  })

  it("names an unknown check loudly rather than skipping it (error)", () => {
    assert.throws(
      () => dispatch.resolveAfterWriteCheck("assertNothing"),
      /names unknown check 'assertNothing'/
    )
  })
})

/**
 * `source_media` is a relation across a scope boundary, so it needs the check
 * every other cross-collection relation in this repo already has.
 *
 * `018_likeness_consent.js` added `artworks.source_media` as a relation to
 * `memories`. `assertArtworkSubjectScope` reads the SUBJECT, so nothing looked
 * at the media: an artwork in scope A could be built from a memory in scope B
 * and the rendered image would then carry another traveller's photograph into
 * a bundle scope A exports. That is invariant I6 - no derived artifact crosses
 * a scope boundary - and it is exactly the accident agreement 5 admits: one of
 * four named people picking the wrong photo, not an attacker.
 *
 * `assertAlbumMediaScope` is the established shape for this and is the model
 * here: read both rows, compare scope, refuse the mismatch and say what to do.
 */
describe("source media stays inside the artwork's scope (I6)", () => {
  const MEDIA = {
    "travelers/t1": CONSENTED["travelers/t1"],
    "memories/m1": rec({ id: "m1", scope: "scopeA" }),
    "memories/m2": rec({ id: "m2", scope: "scopeB" }),
    "memories/m3": rec({ id: "m3", scope: "scopeA" }),
  }

  function artwork(sourceMedia, scope) {
    return rec({
      id: "a1",
      scope: scope === undefined ? "scopeA" : scope,
      subject_collection: "travelers",
      subject_id: "t1",
      source_media: sourceMedia,
      input_sha256: SHA,
    })
  }

  it("admits media from the artwork's own scope (expected)", () => {
    assert.doesNotThrow(() =>
      lib.assertLikenessConsent(appWith(MEDIA), artwork(["m1", "m3"]))
    )
  })

  it("refuses media from another scope (error)", () => {
    assert.throws(
      () => lib.assertLikenessConsent(appWith(MEDIA), artwork(["m1", "m2"])),
      /source_media .*must share the artwork scope/
    )
  })

  it("names the offending media row so it can be found (error)", () => {
    assert.throws(
      () => lib.assertLikenessConsent(appWith(MEDIA), artwork(["m2"])),
      /m2/
    )
  })

  it("refuses a source_media row that does not exist (error)", () => {
    assert.throws(
      () => lib.assertLikenessConsent(appWith(MEDIA), artwork(["m1", "nope"])),
      /likeness: source media not found: nope/
    )
  })

  it("says nothing when either side carries no scope yet (boundary)", () => {
    // The artwork's scope is stamped by the kernel on the same save, and a
    // scopeless memory is not a boundary to cross. An absent scope is not a
    // mismatch, which is the reading assertAlbumMediaScope takes too.
    const loose = {
      "travelers/t1": CONSENTED["travelers/t1"],
      "memories/m9": rec({ id: "m9" }),
    }
    assert.doesNotThrow(() =>
      lib.assertLikenessConsent(appWith(loose), artwork(["m9"]))
    )
    assert.doesNotThrow(() =>
      lib.assertLikenessConsent(
        appWith({ ...MEDIA, "memories/m1": rec({ id: "m1", scope: "scopeA" }) }),
        artwork(["m1"], "")
      )
    )
  })

  it("reads a relation given as an expanded object, not only an id (edge)", () => {
    assert.throws(
      () => lib.assertLikenessConsent(appWith(MEDIA), artwork([{ id: "m2" }])),
      /must share the artwork scope/
    )
  })
})
