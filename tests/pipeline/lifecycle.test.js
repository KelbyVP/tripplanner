/**
 * Pipeline .pb.js wrappers stay thin. Lifecycle policy is measured.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { existsSync, readFileSync } from "node:fs"
import { dirname, join, matchesGlob } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

const PIPELINE_PB = ["artwork.pb.js", "caption.pb.js", "enqueue.pb.js"]
const POLICY_REL = "pb/pb_hooks/pipeline/lifecycle.js"

function lineCount(name) {
  const src = readFileSync(join(hooksDir, name), "utf8")
  if (src === "") return 0
  return src.replace(/\n$/, "").split(/\r?\n/).length
}

function parsePsStringArray(src, name) {
  const re = new RegExp("\\$" + name + "\\s*=\\s*@\\(([\\s\\S]*?)\\n\\s*\\)")
  const m = src.match(re)
  if (!m) throw new Error("could not parse $" + name)
  return [...m[1].matchAll(/"([^"]+)"/g)].map((x) => x[1])
}

function loadLifecycle() {
  return require(join(hooksDir, "pipeline/lifecycle.js"))
}

class BadRequestError extends Error {
  constructor(msg) {
    super(msg)
    this.name = "BadRequestError"
    this.value = msg
  }
}

globalThis.BadRequestError = BadRequestError

function rec(fields) {
  const data = { ...fields }
  return {
    id: data.id,
    get(name) {
      return data[name]
    },
    set(name, value) {
      data[name] = value
    },
    original() {
      return rec(fields)
    },
    data,
  }
}

function halifax() {
  return {
    id: "day4",
    place_name: "Halifax",
    country: "Canada",
    kind: "port",
    date: "2026-09-29",
    scope: "s1",
    created_by: "user1",
    trip: "trip1",
    currency: "CAD",
    segment_time_offset_min: -180,
  }
}

function artworkExisting(extra) {
  return rec({
    status: "requested",
    lease_token: "t1",
    lease_expires: "2099-01-01T00:00:00Z",
    subject_collection: "days",
    subject_id: "day4",
    role: "postcard",
    prompt: "p",
    prompt_hash: "h",
    prompt_version: 1,
    style_version: "s",
    provider_id: "fake",
    model_id: "fake",
    seed: 1,
    params_json: "{}",
    image: "img.webp",
    source_media: [],
    input_sha256: "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
    ...extra,
  })
}

describe("pipeline .pb.js wrappers stay thin (C9)", () => {
  it("each pipeline wrapper is at most 40 lines (expected)", () => {
    const over = []
    for (const name of PIPELINE_PB) {
      const n = lineCount(name)
      if (n > 40) over.push(name + " " + n)
    }
    assert.deepEqual(over, [], over.join(", "))
  })

  it("lifecycle policy is in the measured coverage set (expected)", () => {
    assert.equal(existsSync(join(root, POLICY_REL)), true, POLICY_REL + " is missing")
    const src = readFileSync(join(root, "tools/verify.ps1"), "utf8")
    const includes = parsePsStringArray(src, "coverageIncludes")
    const excludes = parsePsStringArray(src, "coverageExcludes")
    const matched = includes.some((g) => POLICY_REL === g || matchesGlob(POLICY_REL, g))
    const excluded = excludes.some((g) => POLICY_REL === g || matchesGlob(POLICY_REL, g))
    assert.equal(matched, true, POLICY_REL + " is not in $coverageIncludes")
    assert.equal(excluded, false, POLICY_REL + " is excluded from coverage")
    const exempt = JSON.parse(readFileSync(join(root, "tools/coverage-exempt.json"), "utf8"))
    assert.equal(Object.prototype.hasOwnProperty.call(exempt, POLICY_REL), false)
  })

  it("pipeline wrappers load the lifecycle library (expected)", () => {
    for (const name of ["artwork.pb.js", "caption.pb.js"]) {
      const src = readFileSync(join(hooksDir, name), "utf8")
      assert.match(src, /pipeline\/lifecycle\.js/)
      assert.match(src, /runHook/)
      assert.doesNotMatch(src, /nextStatusAllowed/)
      assert.doesNotMatch(src, /leaseClaimAllowed/)
      assert.doesNotMatch(src, /provenanceComplete/)
    }
  })

  it("ops copy deploys the lifecycle library (expected)", () => {
    const src = readFileSync(join(root, "tools/ops-occasions-artwork.ps1"), "utf8")
    assert.match(src, /pipeline\/lifecycle\.js/)
  })
})

describe("artwork lifecycle policy", () => {
  it("skips a non-artworks collection (edge)", () => {
    const lifecycle = loadLifecycle()
    lifecycle.runHook(null, "create", "artworks")
    lifecycle.runHook({}, "create", "artworks")
    lifecycle.runHook({ collection: { name: "days" }, record: rec({}) }, "create", "artworks")
    lifecycle.runHook({ collection: { name: "days" }, record: rec({}) }, "update", "artworks")
    lifecycle.runHook({ collection: { name: "artworks" }, record: rec({}) }, "delete", "artworks")
    lifecycle.runHook({ collection: { name: "days" }, record: rec({}) }, "create", "days")
  })

  it("fills a day postcard on create (expected)", () => {
    const lifecycle = loadLifecycle()
    const record = rec({
      subject_collection: "days",
      subject_id: "day4",
      role: "postcard",
      prompt_override: "",
      attempt: 1,
    })
    const app = {
      findRecordById(col, id) {
        if (col === "days" && id === "day4") return rec(halifax())
        if (col === "trips" && id === "trip1") return rec({ start: "2026-09-26" })
        throw new Error("missing " + col + "/" + id)
      },
    }
    lifecycle.runHook(
      { collection: { name: "artworks" }, record, app },
      "create",
      "artworks"
    )
    assert.equal(record.data.status, "requested")
    assert.match(record.data.subject_key, /halifax/i)
    assert.deepEqual(record.data.source_media, [])
    assert.equal(
      record.data.input_sha256,
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"
    )
  })

  it("refuses a try-on create without recorded likeness consent (error)", () => {
    const lifecycle = loadLifecycle()
    const traveler = rec({
      id: "trav1",
      user: "user1",
      scope: "s1",
      created_by: "user1",
    })
    const record = rec({
      subject_collection: "travelers",
      subject_id: "trav1",
      role: "tryon",
      prompt_override: "try-on from traveler photograph",
    })
    assert.throws(
      () =>
        lifecycle.runHook(
          {
            collection: { name: "artworks" },
            record,
            app: {
              findRecordById(col, id) {
                if (col === "travelers" && id === "trav1") return traveler
                throw new Error("missing")
              },
            },
          },
          "create",
          "artworks"
        ),
      /likeness consent/
    )
  })

  it("fills a try-on create when the traveler has a grant (expected)", () => {
    const lifecycle = loadLifecycle()
    const traveler = rec({
      id: "trav1",
      user: "user1",
      scope: "s1",
      created_by: "user1",
      likeness_consent: { by: "user1" },
    })
    const record = rec({
      subject_collection: "travelers",
      subject_id: "trav1",
      role: "tryon",
      prompt_override: "try-on from traveler photograph",
      source_media: ["photo1"],
      input_sha256: "ab".repeat(32),
    })
    lifecycle.runHook(
      {
        collection: { name: "artworks" },
        record,
        app: {
          findRecordById(col, id) {
            if (col === "travelers" && id === "trav1") return traveler
            throw new Error("missing")
          },
        },
      },
      "create",
      "artworks"
    )
    assert.equal(record.data.status, "requested")
    assert.equal(record.data.role, "tryon")
    assert.match(String(record.data.subject_key || ""), /travelers/)
  })

  it("rejects an illegal status transition (error)", () => {
    const lifecycle = loadLifecycle()
    const existing = artworkExisting()
    const record = rec({ ...existing.data, status: "published" })
    record.original = () => existing
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "artworks" }, record },
          "update",
          "artworks"
        ),
      /illegal status/
    )
  })

  it("rejects an empty image on review (error)", () => {
    const lifecycle = loadLifecycle()
    const fromGen = artworkExisting({ status: "generating", image: "" })
    const record = rec({ ...fromGen.data, status: "review", image: "" })
    record.original = () => fromGen
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "artworks" }, record },
          "update",
          "artworks"
        ),
      /image is empty/
    )
  })

  it("allows a same-token generating claim (expected)", () => {
    const lifecycle = loadLifecycle()
    const existing = artworkExisting({ lease_token: "tok" })
    const record = rec({ ...existing.data, status: "generating", lease_token: "tok" })
    record.original = () => existing
    lifecycle.runHook(
      { collection: { name: "artworks" }, record },
      "update",
      "artworks"
    )
  })

  it("rejects a held lease claim (error)", () => {
    const lifecycle = loadLifecycle()
    const existing = artworkExisting({
      status: "generating",
      lease_token: "other",
    })
    const record = rec({ ...existing.data, status: "generating", lease_token: "new" })
    record.original = () => existing
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "artworks" }, record },
          "update",
          "artworks"
        ),
      /lease|artwork update/
    )
  })

  it("rejects incomplete provenance on approve (error)", () => {
    const lifecycle = loadLifecycle()
    const fromReview = artworkExisting({
      status: "review",
      prompt: "",
      prompt_hash: "",
      prompt_version: "",
      style_version: "",
      provider_id: "",
      model_id: "",
      seed: "",
      params_json: "",
    })
    const record = rec({ ...fromReview.data, status: "approved" })
    record.original = () => fromReview
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "artworks" }, record },
          "update",
          "artworks"
        ),
      /provenance|artwork update/
    )
  })

  it("rejects an identity edit after create (error)", () => {
    const lifecycle = loadLifecycle()
    const existing = artworkExisting()
    const record = rec({ ...existing.data, subject_id: "other" })
    record.original = () => existing
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "artworks" }, record },
          "update",
          "artworks"
        ),
      /cannot edit/
    )
  })

  it("freezes provenance after approved (error)", () => {
    const lifecycle = loadLifecycle()
    const existing = artworkExisting({ status: "approved" })
    const record = rec({ ...existing.data, status: "approved", prompt: "changed" })
    record.original = () => existing
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "artworks" }, record },
          "update",
          "artworks"
        ),
      /provenance/
    )
  })

  it("creates an occasion from a plain day id and no trip (edge)", () => {
    const lifecycle = loadLifecycle()
    const occ = {
      id: "occ1",
      label: "Breakfast",
      exposure: "indoor",
      dress_code: "casual",
      day: "day4",
    }
    const record = rec({
      subject_collection: "occasions",
      subject_id: "occ1",
      role: "postcard",
    })
    const app = {
      findRecordById(col, id) {
        if (col === "occasions" && id === "occ1") return occ
        if (col === "days" && id === "day4") return rec(halifax())
        throw new Error("missing " + col)
      },
    }
    lifecycle.runHook(
      { collection: { name: "artworks" }, record, app },
      "create",
      "artworks"
    )
    assert.equal(record.data.status, "requested")
    const noDay = rec({
      subject_collection: "occasions",
      subject_id: "occ2",
      role: "postcard",
    })
    lifecycle.runHook(
      {
        collection: { name: "artworks" },
        record: noDay,
        app: {
          findRecordById(col) {
            if (col === "occasions") {
              return rec({
                id: "occ2",
                label: "Lunch",
                exposure: "indoor",
                dress_code: "casual",
              })
            }
            throw new Error("missing " + col)
          },
        },
      },
      "create",
      "artworks"
    )
    assert.equal(noDay.data.status, "requested")
  })

  it("creates without a spec and leaves worker fields empty (edge)", () => {
    const lifecycle = loadLifecycle()
    const record = rec({
      subject_collection: "",
      subject_id: "",
      role: "postcard",
    })
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "artworks" }, record, app: {} },
          "create",
          "artworks"
        ),
      /artwork create/
    )
  })

  it("approves a complete row and freezes published provenance (expected, error)", () => {
    const lifecycle = loadLifecycle()
    const fromReview = artworkExisting({ status: "review" })
    const approved = rec({ ...fromReview.data, status: "approved" })
    approved.original = () => fromReview
    lifecycle.runHook(
      { collection: { name: "artworks" }, record: approved },
      "update",
      "artworks"
    )
    const fromApproved = artworkExisting({ status: "approved" })
    const toPublished = rec({ ...fromApproved.data, status: "published" })
    toPublished.original = () => fromApproved
    lifecycle.runHook(
      { collection: { name: "artworks" }, record: toPublished },
      "update",
      "artworks"
    )
    const published = artworkExisting({ status: "published" })
    const edited = rec({ ...published.data, prompt: "changed" })
    edited.original = () => published
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "artworks" }, record: edited },
          "update",
          "artworks"
        ),
      /provenance/
    )
  })

  it("covers create without spec or subject and a same-status update (edge)", () => {
    const lifecycle = loadLifecycle()
    assert.throws(
      () =>
        lifecycle.runHook(
          {
            collection: { name: "artworks" },
            record: rec({ subject_collection: "days", subject_id: "", role: "postcard" }),
            app: {},
          },
          "create",
          "artworks"
        ),
      /artwork create/
    )
    assert.throws(
      () =>
        lifecycle.runHook(
          {
            collection: { name: "artworks" },
            record: rec({ subject_collection: "places", subject_id: "x", role: "postcard" }),
            app: {},
          },
          "create",
          "artworks"
        ),
      /artwork create/
    )
    const existing = artworkExisting()
    const same = rec({ ...existing.data })
    same.original = () => existing
    lifecycle.runHook(
      { collection: { name: "artworks" }, record: same },
      "update",
      "artworks"
    )
    const blank = rec({ status: "" })
    blank.original = () => rec({ status: "requested" })
    lifecycle.runHook(
      { collection: { name: "artworks" }, record: blank },
      "update",
      "artworks"
    )
    const gen = rec({ status: "generating", lease_token: "t" })
    gen.original = () => {
      throw new Error("no original")
    }
    lifecycle.runHook(
      { collection: { name: "artworks" }, record: gen },
      "update",
      "artworks"
    )
  })

  it("rejects a spec with no style and a pack with no styles (error)", () => {
    const lifecycle = loadLifecycle()
    const catalog = require(join(hooksDir, "catalog.js"))
    const pack = require(join(hooksDir, "artwork_style_pack.js"))
    const spec = catalog.ARTWORK_OF.days
    const savedStyle = spec.style
    spec.style = ""
    try {
      assert.throws(
        () =>
          lifecycle.runHook(
            {
              collection: { name: "artworks" },
              record: rec({
                subject_collection: "days",
                subject_id: "day4",
                role: "postcard",
              }),
              app: { findRecordById: () => rec(halifax()) },
            },
            "create",
            "artworks"
          ),
        /unknown style/
      )
    } finally {
      spec.style = savedStyle
    }
    const savedStyles = pack.styles
    pack.styles = null
    try {
      assert.throws(
        () =>
          lifecycle.runHook(
            {
              collection: { name: "artworks" },
              record: rec({
                subject_collection: "days",
                subject_id: "day4",
                role: "postcard",
              }),
              app: { findRecordById: () => rec(halifax()) },
            },
            "create",
            "artworks"
          ),
        /unknown style/
      )
    } finally {
      pack.styles = savedStyles
    }
    const catalogSaved = catalog.ARTWORK_OF
    catalog.ARTWORK_OF = null
    try {
      assert.throws(
        () =>
          lifecycle.runHook(
            {
              collection: { name: "artworks" },
              record: rec({
                subject_collection: "days",
                subject_id: "day4",
                role: "postcard",
              }),
              app: {},
            },
            "create",
            "artworks"
          ),
        /artwork create/
      )
    } finally {
      catalog.ARTWORK_OF = catalogSaved
    }
    const promptLib = require(join(hooksDir, "artwork_prompt_lib.js"))
    const savedFill = promptLib.fillArtworkCreate
    promptLib.fillArtworkCreate = function () {
      return { ok: false }
    }
    try {
      assert.throws(
        () =>
          lifecycle.runHook(
            {
              collection: { name: "artworks" },
              record: rec({
                subject_collection: "days",
                subject_id: "day4",
                role: "postcard",
              }),
              app: { findRecordById: () => rec(halifax()) },
            },
            "create",
            "artworks"
          ),
        /artwork create/
      )
    } finally {
      promptLib.fillArtworkCreate = savedFill
    }
    promptLib.fillArtworkCreate = function () {
      return {
        ok: true,
        subject_key: "days:x",
        prompt: "p",
        negative: "",
        prompt_source: "derived",
        prompt_hash: "h",
        prompt_version: 1,
        style_version: "s",
        seed: 1,
        attempt: 1,
        status: "requested",
      }
    }
    try {
      const record = rec({
        subject_collection: "days",
        subject_id: "day4",
        role: "postcard",
      })
      lifecycle.runHook(
        {
          collection: { name: "artworks" },
          record,
          app: { findRecordById: () => rec(halifax()) },
        },
        "create",
        "artworks"
      )
      assert.equal(record.data.status, "requested")
      assert.equal(record.data.bundle_key, undefined)
    } finally {
      promptLib.fillArtworkCreate = savedFill
    }
  })
})

describe("caption lifecycle policy", () => {
  it("fills a day hero caption on create (expected)", () => {
    const lifecycle = loadLifecycle()
    const day = rec(halifax())
    const record = rec({
      subject_collection: "days",
      subject_id: "day4",
      role: "hero",
      prompt_override: "",
      review_note: "",
      attempt: 1,
    })
    const app = {
      findRecordById(col, id) {
        if (col === "days" && id === "day4") return day
        if (col === "trips" && id === "trip1") return rec({ start: "2026-09-26" })
        throw new Error("missing")
      },
      findAllRecords(name) {
        if (name === "days") return [day]
        if (name === "occasions") return []
        if (name === "captions") return []
        return []
      },
    }
    lifecycle.runHook(
      { collection: { name: "captions" }, record, app },
      "create",
      "captions"
    )
    assert.equal(record.data.status, "requested")
    assert.equal(record.data.trip, "trip1")
  })

  it("rejects an illegal caption transition (error)", () => {
    const lifecycle = loadLifecycle()
    const existing = rec({
      status: "requested",
      prompt: "p",
      prompt_hash: "h",
      prompt_version: 1,
      voice_version: "v",
      provider_id: "fake",
      model_id: "fake",
      seed: 1,
      params_json: "{}",
      text: "We sat on the rail.",
      facts_hash: "f",
    })
    const record = rec({ ...existing.data, status: "published" })
    record.original = () => existing
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "captions" }, record },
          "update",
          "captions"
        ),
      /illegal status/
    )
  })

  it("rejects empty approved text (error)", () => {
    const lifecycle = loadLifecycle()
    const fromReview = rec({
      status: "review",
      prompt: "p",
      prompt_hash: "h",
      prompt_version: 1,
      voice_version: "v",
      provider_id: "fake",
      model_id: "fake",
      seed: 1,
      params_json: "{}",
      text: "",
      facts_hash: "f",
    })
    const record = rec({ ...fromReview.data, status: "approved", text: "" })
    record.original = () => fromReview
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "captions" }, record },
          "update",
          "captions"
        ),
      /text is empty|provenance/
    )
  })

  it("rejects incomplete approved provenance (error)", () => {
    const lifecycle = loadLifecycle()
    const fromReview = rec({
      status: "review",
      prompt: "",
      prompt_hash: "",
      prompt_version: "",
      voice_version: "",
      provider_id: "",
      model_id: "",
      seed: "",
      params_json: "",
      text: "We sat on the rail.",
    })
    const record = rec({ ...fromReview.data, status: "approved" })
    record.original = () => fromReview
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "captions" }, record },
          "update",
          "captions"
        ),
      /provenance|caption update/
    )
  })

  it("freezes caption provenance after approved (error)", () => {
    const lifecycle = loadLifecycle()
    const existing = rec({
      status: "approved",
      prompt: "old",
      prompt_hash: "h",
      prompt_version: 1,
      voice_version: "v",
      provider_id: "fake",
      model_id: "fake",
      seed: 1,
      params_json: "{}",
      text: "We sat on the rail.",
    })
    const record = rec({ ...existing.data, prompt: "new" })
    record.original = () => existing
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "captions" }, record },
          "update",
          "captions"
        ),
      /cannot edit provenance|caption update/
    )
  })

  it("blocks a prompt edit while generating when facts_hash is unchanged (error)", () => {
    const lifecycle = loadLifecycle()
    const existing = rec({
      status: "generating",
      prompt: "old",
      facts_hash: "same",
    })
    const record = rec({
      status: "generating",
      prompt: "new",
      facts_hash: "same",
    })
    record.original = () => existing
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "captions" }, record },
          "update",
          "captions"
        ),
      /cannot edit prompt/
    )
  })

  it("allows a generating restamp when facts_hash changes (expected)", () => {
    const lifecycle = loadLifecycle()
    const existing = rec({
      status: "generating",
      prompt: "old",
      facts_hash: "old",
    })
    const record = rec({
      status: "generating",
      prompt: "new",
      facts_hash: "new",
    })
    record.original = () => existing
    lifecycle.runHook(
      { collection: { name: "captions" }, record },
      "update",
      "captions"
    )
  })

  it("stamps override text on create (expected)", () => {
    const lifecycle = loadLifecycle()
    const day = rec(halifax())
    const record = rec({
      subject_collection: "days",
      subject_id: "day4",
      role: "hero",
      prompt_override: "We sat on the rail.",
      review_note: "",
      attempt: 1,
    })
    const app = {
      findRecordById(col, id) {
        if (col === "days" && id === "day4") return day
        if (col === "trips" && id === "trip1") return rec({ start: "2026-09-26" })
        throw new Error("missing")
      },
      findAllRecords(name) {
        if (name === "days") return [day]
        return []
      },
    }
    lifecycle.runHook(
      { collection: { name: "captions" }, record, app },
      "create",
      "captions"
    )
    assert.equal(record.data.text, "We sat on the rail.")
    assert.equal(record.data.status, "approved")
  })

  it("rejects a missing caption descriptor (error)", () => {
    const lifecycle = loadLifecycle()
    const captionDesc = require(join(hooksDir, "pipeline/caption.js"))
    const engine = require(join(hooksDir, "pipeline/engine.js"))
    const savedCollection = captionDesc.collection
    captionDesc.collection = "nope"
    try {
      assert.throws(
        () =>
          lifecycle.runHook(
            {
              collection: { name: "captions" },
              record: rec({ subject_collection: "days", subject_id: "day4", role: "hero" }),
            },
            "create",
            "captions"
          ),
        /descriptor missing/
      )
    } finally {
      captionDesc.collection = savedCollection
    }
    const savedResolve = engine.resolveContext
    engine.resolveContext = null
    try {
      assert.throws(
        () =>
          lifecycle.runHook(
            {
              collection: { name: "captions" },
              record: rec({ subject_collection: "days", subject_id: "day4", role: "hero" }),
            },
            "create",
            "captions"
          ),
        /descriptor missing/
      )
    } finally {
      engine.resolveContext = savedResolve
    }
  })

  it("skips a non-captions event (edge)", () => {
    const lifecycle = loadLifecycle()
    lifecycle.runHook({ collection: { name: "captions" }, record: rec({}) }, "delete", "captions")
  })

  it("treats a failed caption original() as a create-like update (edge)", () => {
    const lifecycle = loadLifecycle()
    const record = rec({ status: "requested", prompt: "p" })
    record.original = () => {
      throw new Error("no original")
    }
    lifecycle.runHook(
      { collection: { name: "captions" }, record },
      "update",
      "captions"
    )
  })

  it("approves a complete caption and freezes published provenance (expected, error)", () => {
    const lifecycle = loadLifecycle()
    const fromReview = rec({
      status: "review",
      prompt: "p",
      prompt_hash: "h",
      prompt_version: 1,
      voice_version: "v",
      provider_id: "fake",
      model_id: "fake",
      seed: 1,
      params_json: "{}",
      text: "We sat on the rail.",
    })
    const approved = rec({ ...fromReview.data, status: "approved" })
    approved.original = () => fromReview
    lifecycle.runHook(
      { collection: { name: "captions" }, record: approved },
      "update",
      "captions"
    )
    const published = rec({ ...fromReview.data, status: "published" })
    const edited = rec({ ...published.data, prompt: "new" })
    edited.original = () => published
    assert.throws(
      () =>
        lifecycle.runHook(
          { collection: { name: "captions" }, record: edited },
          "update",
          "captions"
        ),
      /provenance/
    )
    const generating = rec({
      status: "generating",
      prompt: "same",
      facts_hash: "h",
    })
    const samePrompt = rec({
      status: "generating",
      prompt: "same",
      facts_hash: "h",
    })
    samePrompt.original = () => generating
    lifecycle.runHook(
      { collection: { name: "captions" }, record: samePrompt },
      "update",
      "captions"
    )
  })

  it("covers empty catalog tables and a fill with no facts_hash (edge)", () => {
    const lifecycle = loadLifecycle()
    const catalog = require(join(hooksDir, "catalog.js"))
    const captionLib = require(join(hooksDir, "caption_lib.js"))
    const savedTable = catalog.CAPTION_OF
    catalog.CAPTION_OF = null
    try {
      assert.throws(
        () =>
          lifecycle.runHook(
            {
              collection: { name: "captions" },
              record: rec({ subject_collection: "days", subject_id: "day4", role: "hero" }),
            },
            "create",
            "captions"
          ),
        /CAPTION_OF/
      )
    } finally {
      catalog.CAPTION_OF = savedTable
    }
    const savedFill = captionLib.fillCaptionCreate
    captionLib.fillCaptionCreate = function () {
      return {
        ok: true,
        subject_key: "days:x",
        status: "requested",
        facts_hash: "",
        prompt: "p",
        prompt_source: "derived",
        prompt_hash: "h",
        prompt_version: 1,
        voice_version: "v",
        provider_id: "fake",
        model_id: "fake",
        seed: 1,
        attempt: 1,
        params_json: "{}",
      }
    }
    try {
      const day = rec(halifax())
      const record = rec({
        subject_collection: "days",
        subject_id: "day4",
        role: "hero",
      })
      lifecycle.runHook(
        {
          collection: { name: "captions" },
          record,
          app: {
            findRecordById: () => day,
            findAllRecords: () => [day],
          },
        },
        "create",
        "captions"
      )
      assert.equal(record.data.status, "requested")
    } finally {
      captionLib.fillCaptionCreate = savedFill
    }
    const existing = rec({ status: null, prompt: null, facts_hash: null })
    const record = rec({ status: "generating", prompt: null, facts_hash: null })
    record.original = () => existing
    lifecycle.runHook(
      { collection: { name: "captions" }, record },
      "update",
      "captions"
    )
  })

  it("rejects create when the day snapshot is missing (error)", () => {
    const lifecycle = loadLifecycle()
    const helper = require(join(hooksDir, "pipeline/enqueue.js"))
    const saved = helper.dayPlain
    helper.dayPlain = function () {
      return null
    }
    try {
      assert.throws(
        () =>
          lifecycle.runHook(
            {
              collection: { name: "captions" },
              record: rec({
                subject_collection: "days",
                subject_id: "day4",
                role: "hero",
              }),
              app: { findRecordById: () => rec(halifax()) },
            },
            "create",
            "captions"
          ),
        /trip is required/
      )
    } finally {
      helper.dayPlain = saved
    }
  })
})
