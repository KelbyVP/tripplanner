/**
 * The descriptor contract (invariant I3).
 *
 * The point of this file is that an incomplete twin is a BOOT failure, not a
 * review miss. The caption autodate defect is the worked example: the exporter
 * ordered on `created`/`updated`, the collection carried neither, and nothing
 * refused. assertAgainstSchema is what refuses.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

const contract = require(join(hooksDir, "pipeline/contract.js"))
const descriptors = require(join(hooksDir, "pipeline/descriptors.js"))
const catalog = require(join(hooksDir, "catalog.js"))
const stylePack = require(join(hooksDir, "artwork_style_pack.js"))
const { TIMESTAMPS } = require(join(hooksDir, "collection_rules.js"))

const ARTWORKS_FIELDS = [
  "created",
  "updated",
  "subject_collection",
  "subject_id",
  "subject_key",
  "bundle_key",
  "role",
  "status",
  "scope",
  "created_by",
  "prompt",
  "negative",
  "prompt_source",
  "prompt_hash",
  "prompt_version",
  "style_version",
  "seed",
  "attempt",
]

const CAPTIONS_FIELDS = [
  "created",
  "updated",
  "trip",
  "subject_collection",
  "subject_id",
  "subject_key",
  "role",
  "status",
  "facts_hash",
  "facts_json",
  "scope",
  "created_by",
  "prompt",
  "prompt_source",
  "prompt_hash",
  "prompt_version",
  "voice_version",
  "provider_id",
  "model_id",
  "seed",
  "attempt",
  "params_json",
  "supersedes",
  "text",
]

const WALKS_FIELDS = [
  "created",
  "updated",
  "trip",
  "subject_collection",
  "subject_id",
  "subject_key",
  "role",
  "status",
  "scope",
  "created_by",
  "place_name",
  "country",
  "prompt",
  "prompt_source",
  "prompt_hash",
  "prompt_version",
  "method_version",
  "seed",
  "attempt",
  "bundle_key",
]

const DAYS_FIELDS = [
  "scope",
  "trip",
  "date",
  "kind",
  "place_name",
  "country",
  "currency",
  "segment_time_offset_min",
]
const OCCASIONS_FIELDS = [
  "scope",
  "trip",
  "day",
  "start",
  "label",
  "kind",
  "exposure",
  "dress_code",
]
const TRIPS_FIELDS = ["start", "end", "scope"]

function schemaOf(map) {
  return (name) => (Object.prototype.hasOwnProperty.call(map, name) ? map[name] : null)
}

const LIVE = schemaOf({
  artworks: ARTWORKS_FIELDS,
  captions: CAPTIONS_FIELDS,
  walks: WALKS_FIELDS,
  days: DAYS_FIELDS,
  occasions: OCCASIONS_FIELDS,
  trips: TRIPS_FIELDS,
})

function clone(value) {
  return JSON.parse(JSON.stringify(value))
}

describe("assertDescriptor shape", () => {
  it("every shipped descriptor is well formed (expected)", () => {
    for (const d of descriptors.ALL) {
      assert.equal(contract.assertDescriptor(d), true, d.name)
    }
    assert.deepEqual(descriptors.ENQUEUE, [
      descriptors.ARTWORK_DESCRIPTOR,
      descriptors.CAPTION_DESCRIPTOR,
      descriptors.WALK_DESCRIPTOR,
    ])
  })

  it("a missing required string, list, or order is named (error)", () => {
    assert.throws(() => contract.assertDescriptor(null), /descriptor is not an object/)
    assert.throws(() => contract.assertDescriptor("nope"), /descriptor is not an object/)
    for (const key of ["name", "collection", "catalogTable", "role", "packBucket", "fill"]) {
      const d = clone(descriptors.ARTWORK_DESCRIPTOR)
      delete d[key]
      assert.throws(() => contract.assertDescriptor(d), new RegExp(key + " is required"))
    }
    const noRequires = clone(descriptors.ARTWORK_DESCRIPTOR)
    delete noRequires.requires
    assert.throws(() => contract.assertDescriptor(noRequires), /requires is required/)
    const noAsset = clone(descriptors.ARTWORK_DESCRIPTOR)
    noAsset.requires.asset = []
    assert.throws(() => contract.assertDescriptor(noAsset), /requires\.asset/)
    const badSubject = clone(descriptors.ARTWORK_DESCRIPTOR)
    badSubject.requires.subject = [""]
    assert.throws(() => contract.assertDescriptor(badSubject), /requires\.subject/)
    const noStamps = clone(descriptors.ARTWORK_DESCRIPTOR)
    noStamps.stampFields = "subject_key"
    assert.throws(() => contract.assertDescriptor(noStamps), /stampFields/)
    const noOrder = clone(descriptors.ARTWORK_DESCRIPTOR)
    delete noOrder.order
    assert.throws(() => contract.assertDescriptor(noOrder), /order is required/)
  })

  it("an empty optional stamp list is legal, a bad order is not (boundary)", () => {
    const d = clone(descriptors.ARTWORK_DESCRIPTOR)
    d.optionalStampFields = []
    assert.equal(contract.assertDescriptor(d), true)
    const noKey = clone(descriptors.ARTWORK_DESCRIPTOR)
    noKey.order = { tiebreak: "id", direction: "asc" }
    assert.throws(() => contract.assertDescriptor(noKey), /order\.key is required/)
    const noTiebreak = clone(descriptors.ARTWORK_DESCRIPTOR)
    noTiebreak.publishOrder = { key: "created", direction: "desc" }
    assert.throws(() => contract.assertDescriptor(noTiebreak), /publishOrder\.tiebreak/)
    const badDirection = clone(descriptors.ARTWORK_DESCRIPTOR)
    badDirection.order = { key: "created", tiebreak: "id", direction: "sideways" }
    assert.throws(() => contract.assertDescriptor(badDirection), /asc or desc/)
  })

  it("an unknown policy, query mode, shape, or pack argument is refused (error)", () => {
    const policy = clone(descriptors.ARTWORK_DESCRIPTOR)
    policy.coalescePolicy = "whatever"
    assert.throws(() => contract.assertDescriptor(policy), /unknown coalescePolicy/)
    const mode = clone(descriptors.ARTWORK_DESCRIPTOR)
    mode.liveQuery = "sql"
    assert.throws(() => contract.assertDescriptor(mode), /unknown liveQuery/)
    const shape = clone(descriptors.ARTWORK_DESCRIPTOR)
    shape.contextShape = "vibes"
    assert.throws(() => contract.assertDescriptor(shape), /unknown contextShape/)
    const packArg = clone(descriptors.ARTWORK_DESCRIPTOR)
    packArg.packArg = "whole"
    assert.throws(() => contract.assertDescriptor(packArg), /unknown packArg/)
    const ctx = clone(descriptors.ARTWORK_DESCRIPTOR)
    ctx.contextFn = 7
    assert.throws(() => contract.assertDescriptor(ctx), /contextFn is required/)
  })

  it("a policy and its status lists have to agree (error, K25)", () => {
    // A refresh that cannot see last-good would quietly become a plain create,
    // and a cache-hit policy that named last-good would skip the refresh.
    const noLastGood = clone(descriptors.CAPTION_DESCRIPTOR)
    noLastGood.lastGoodStatuses = []
    assert.throws(
      () => contract.assertDescriptor(noLastGood),
      /restamp-and-supersede needs lastGoodStatuses/
    )
    const artworkLastGood = clone(descriptors.ARTWORK_DESCRIPTOR)
    artworkLastGood.lastGoodStatuses = ["approved"]
    assert.throws(
      () => contract.assertDescriptor(artworkLastGood),
      /lastGoodStatuses must be empty/
    )
  })

  it("a partition, a snapshot, and a fallback must be things the engine writes (error)", () => {
    const partition = clone(descriptors.CAPTION_DESCRIPTOR)
    partition.requires.asset = partition.requires.asset.filter((f) => f !== "trip")
    assert.throws(
      () => contract.assertDescriptor(partition),
      /partitionField 'trip' is not in requires\.asset/
    )
    // requiredValues is checked against requires.subject first and also names
    // trip, so clear it to isolate the partition rule itself.
    const subject = clone(descriptors.CAPTION_DESCRIPTOR)
    subject.requires.subject = ["scope"]
    subject.requiredValues = []
    assert.throws(
      () => contract.assertDescriptor(subject),
      /partitionField 'trip' is not in requires\.subject/
    )
    // And the requiredValues rule itself, which is what fires first on the
    // descriptor as shipped.
    const mustCarry = clone(descriptors.CAPTION_DESCRIPTOR)
    mustCarry.requires.subject = ["scope"]
    assert.throws(
      () => contract.assertDescriptor(mustCarry),
      /requiredValues names 'trip', which is not in requires\.subject/
    )
    const snapshot = clone(descriptors.CAPTION_DESCRIPTOR)
    snapshot.snapshotField = "notes_json"
    assert.throws(() => contract.assertDescriptor(snapshot), /snapshotField 'notes_json' is not stamped/)
    const fallback = clone(descriptors.CAPTION_DESCRIPTOR)
    fallback.contextFallbackFields = ["nothing"]
    assert.throws(
      () => contract.assertDescriptor(fallback),
      /contextFallbackFields names 'nothing'/
    )
    const required = clone(descriptors.CAPTION_DESCRIPTOR)
    required.requiredValues = ["hull_number"]
    assert.throws(() => contract.assertDescriptor(required), /requiredValues names 'hull_number'/)
  })

  it("a list slot that is absent rather than empty is refused (boundary)", () => {
    for (const slot of [
      "identityFields",
      "lastGoodStatuses",
      "requiredValues",
      "bodyFields",
      "rowFields",
      "contextFallbackFields",
    ]) {
      const d = clone(descriptors.ARTWORK_DESCRIPTOR)
      delete d[slot]
      assert.throws(() => contract.assertDescriptor(d), new RegExp(slot))
    }
    const badTypes = clone(descriptors.CAPTION_DESCRIPTOR)
    badTypes.partitionField = 7
    assert.throws(() => contract.assertDescriptor(badTypes), /partitionField must be/)
    const badSnapshot = clone(descriptors.ARTWORK_DESCRIPTOR)
    badSnapshot.snapshotField = 7
    assert.throws(() => contract.assertDescriptor(badSnapshot), /snapshotField must be/)
    const badFacts = clone(descriptors.ARTWORK_DESCRIPTOR)
    badFacts.factsFn = 7
    assert.throws(() => contract.assertDescriptor(badFacts), /factsFn must be/)
    const badExtra = clone(descriptors.ARTWORK_DESCRIPTOR)
    badExtra.fillExtra = "ledger"
    assert.throws(() => contract.assertDescriptor(badExtra), /fillExtra must be/)
  })
})

describe("assertAgainstSchema is the autodate boot failure", () => {
  it("every descriptor passes against the live collections (expected)", () => {
    for (const d of descriptors.ALL) {
      assert.equal(contract.assertAgainstSchema(d, LIVE), true, d.name)
    }
  })

  it("captions without created refuses to boot (error)", () => {
    // Exactly the pre-012 shape. This is the defect, as a boot failure.
    const beforeAutodate = schemaOf({
      captions: CAPTIONS_FIELDS.filter((f) => f !== "created" && f !== "updated"),
    })
    assert.throws(
      () => contract.assertAgainstSchema(descriptors.CAPTION_DESCRIPTOR, beforeAutodate),
      /captions has no field 'created'/
    )
  })

  it("a sort key outside requires.asset refuses to boot (error)", () => {
    const d = clone(descriptors.ARTWORK_DESCRIPTOR)
    d.publishOrder = { key: "rendered_at", tiebreak: "id", direction: "desc" }
    assert.throws(
      () => contract.assertAgainstSchema(d, LIVE),
      /sort key 'rendered_at' is not in requires\.asset/
    )
  })

  it("a descriptor that drops the autodate pair refuses to boot (error)", () => {
    assert.deepEqual(TIMESTAMPS.map((f) => f.name), ["created", "updated"])
    for (const stamp of contract.timestampNames()) {
      const d = clone(descriptors.ARTWORK_DESCRIPTOR)
      d.requires.asset = d.requires.asset.filter((f) => f !== stamp)
      d.order = { key: "subject_key", tiebreak: "id", direction: "asc" }
      d.publishOrder = { key: "subject_key", tiebreak: "id", direction: "desc" }
      assert.throws(
        () => contract.assertAgainstSchema(d, LIVE),
        new RegExp("autodate field '" + stamp + "'")
      )
    }
  })

  it("a missing collection is named, not skipped (error)", () => {
    assert.throws(
      () => contract.assertAgainstSchema(descriptors.ARTWORK_DESCRIPTOR, schemaOf({})),
      /collection 'artworks' is missing/
    )
  })
})

describe("assertCatalogTable holds every engine slot", () => {
  it("the live ARTWORK_OF passes (expected)", () => {
    assert.equal(
      contract.assertCatalogTable(
        descriptors.ARTWORK_DESCRIPTOR,
        catalog.ARTWORK_OF,
        LIVE,
        stylePack
      ),
      true
    )
  })

  it("a subject missing project, dirtyOn, context, or parent is named (error)", () => {
    for (const slot of ["project", "dirtyOn", "context", "parent"]) {
      const table = clone(catalog.ARTWORK_OF)
      delete table.days[slot]
      assert.throws(
        () =>
          contract.assertCatalogTable(
            descriptors.ARTWORK_DESCRIPTOR,
            table,
            LIVE,
            stylePack
          ),
        new RegExp("ARTWORK_OF\\.days")
      )
    }
  })

  it("a slot that names no field is named (error)", () => {
    const table = clone(catalog.ARTWORK_OF)
    table.days.dirtyOn = ["country", "weather"]
    assert.throws(
      () => contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, table, LIVE, stylePack),
      /dirtyOn names no field 'weather'/
    )
    const ctx = clone(catalog.ARTWORK_OF)
    ctx.days.context = { timeOfDay: "clock", place: false }
    assert.throws(
      () => contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, ctx, LIVE, stylePack),
      /context\.timeOfDay names no field 'clock'/
    )
  })

  it("a broken parent is named (error)", () => {
    const badField = clone(catalog.ARTWORK_OF)
    badField.occasions.parent.field = "nope"
    assert.throws(
      () => contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, badField, LIVE, stylePack),
      /parent\.field names no field/
    )
    const badCollection = clone(catalog.ARTWORK_OF)
    badCollection.occasions.parent.collection = "voyages"
    assert.throws(
      () =>
        contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, badCollection, LIVE, stylePack),
      /parent collection 'voyages' is missing/
    )
    const badPolicy = clone(catalog.ARTWORK_OF)
    badPolicy.occasions.parent.onMissing = "maybe"
    assert.throws(
      () => contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, badPolicy, LIVE, stylePack),
      /onMissing must be open or closed/
    )
    const badMerge = clone(catalog.ARTWORK_OF)
    badMerge.occasions.parent.merge = ["weather"]
    assert.throws(
      () => contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, badMerge, LIVE, stylePack),
      /parent\.merge names no field 'weather'/
    )
    const notObject = clone(catalog.ARTWORK_OF)
    notObject.occasions.parent = "days"
    assert.throws(
      () => contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, notObject, LIVE, stylePack),
      /parent must be an object or null/
    )
  })

  it("an unknown collection, role, style, or scope-less subject is named (error)", () => {
    const unknown = clone(catalog.ARTWORK_OF)
    unknown.places = clone(catalog.ARTWORK_OF.days)
    assert.throws(
      () => contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, unknown, LIVE, stylePack),
      /ARTWORK_OF\.places: unknown collection/
    )
    const role = clone(catalog.ARTWORK_OF)
    role.days.roles = ["banner"]
    assert.throws(
      () => contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, role, LIVE, stylePack),
      /roles must include postcard/
    )
    const style = clone(catalog.ARTWORK_OF)
    style.days.style = "oil-paint"
    assert.throws(
      () => contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, style, LIVE, stylePack),
      /unknown style oil-paint/
    )
    const noStyle = clone(catalog.ARTWORK_OF)
    delete noStyle.days.style
    assert.throws(
      () => contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, noStyle, LIVE, stylePack),
      /unknown style \(missing\)/
    )
    const unscoped = schemaOf({
      days: DAYS_FIELDS.filter((f) => f !== "scope"),
      occasions: OCCASIONS_FIELDS,
      artworks: ARTWORKS_FIELDS,
    })
    assert.throws(
      () =>
        contract.assertCatalogTable(
          descriptors.ARTWORK_DESCRIPTOR,
          catalog.ARTWORK_OF,
          unscoped,
          stylePack
        ),
      /ARTWORK_OF\.days: has no field 'scope'/
    )
  })

  it("an empty table and a pack with no bucket are refused (boundary)", () => {
    assert.throws(
      () => contract.assertCatalogTable(descriptors.ARTWORK_DESCRIPTOR, {}, LIVE, stylePack),
      /ARTWORK_OF is empty/
    )
    assert.throws(
      () =>
        contract.assertCatalogTable(
          descriptors.ARTWORK_DESCRIPTOR,
          catalog.ARTWORK_OF,
          LIVE,
          {}
        ),
      /unknown style journal-watercolour/
    )
  })
})
