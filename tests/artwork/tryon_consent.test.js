/**
 * Try-on enqueue refuses a traveler photograph with no likeness consent.
 * provenanceComplete refuses a row that omits source_media and input_sha256.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")
const lib = require(join(hooksDir, "artwork_prompt_lib.js"))
const enqueue = require(join(hooksDir, "pipeline/enqueue.js"))
const catalog = require(join(hooksDir, "catalog.js"))
const pack = require(join(hooksDir, "artwork_style_pack.js"))

function rec(fields) {
  return {
    id: fields.id,
    get(name) {
      return name === "id" ? fields.id : fields[name]
    },
  }
}

function fakeApp() {
  const saved = []
  return {
    saved,
    findRecordsByFilter() {
      return []
    },
    findCollectionByNameOrId() {
      return { name: "artworks" }
    },
    save(record) {
      saved.push(record)
    },
  }
}

// Live traveler rows carry user/sizes and no likeness grant.
const TRAVELER = {
  id: "trav1",
  user: "user1",
  scope: "scope1",
  created_by: "user1",
  nationality: "US",
  sizes: { shirt: "L" },
}

const PHOTO = {
  id: "photo1",
  traveler: "trav1",
}

const EIGHT_PROV = {
  prompt: "p",
  prompt_hash: "h",
  prompt_version: 1,
  style_version: "2026.08.1",
  provider_id: "sdxl-comfyui",
  model_id: "ckpt",
  seed: 1,
  params_json: '{"seed":1,"steps":20}',
}

const TRYON_SPEC = catalog.TRYON_OF.travelers
const STYLE = pack.styles["journal-watercolour"]

function tryOnRow(extra) {
  return {
    subject_collection: "travelers",
    subject_id: "trav1",
    role: "tryon",
    prompt_override: "try-on from traveler photograph",
    source_media: ["photo1"],
    input_sha256: "ab".repeat(32),
    ...extra,
  }
}

describe("try-on enqueue likeness consent", () => {
  it("refuses a traveler photograph with no recorded likeness consent (error)", () => {
    const out = enqueue.enqueueTryOn(fakeApp(), rec(TRAVELER), PHOTO)
    assert.equal(out.ok, false, out.error)
    assert.match(String(out.error || ""), /likeness consent/)
    assert.equal(out.skipped, undefined)
  })

  it("refuses empty, false, and revoked grants (error)", () => {
    for (const consent of [null, {}, { granted: false }, { granted: false, by: "user1" }, ""]) {
      const out = enqueue.enqueueTryOn(
        fakeApp(),
        rec({ ...TRAVELER, likeness_consent: consent }),
        PHOTO
      )
      assert.equal(out.ok, false, JSON.stringify(consent))
      assert.match(String(out.error || ""), /likeness consent/)
    }
  })

  it("enqueues when the traveler carries a recorded grant (expected)", () => {
    const prev = globalThis.Record
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
      this.get = (k) => this._f[k]
    }
    try {
      const app = fakeApp()
      const out = enqueue.enqueueTryOn(
        app,
        rec({ ...TRAVELER, likeness_consent: { by: "user1" } }),
        { ...PHOTO, garment: "garment1", input_sha256: "ab".repeat(32) }
      )
      assert.equal(out.ok, true, out.error)
      assert.equal(out.skipped, false)
      assert.equal(app.saved.length, 1)
      assert.equal(app.saved[0]._f.role, "tryon")
      assert.equal(app.saved[0]._f.subject_collection, "travelers")
      assert.deepEqual(app.saved[0]._f.source_media, ["photo1", "garment1"])
      assert.equal(app.saved[0]._f.input_sha256, "ab".repeat(32))
    } finally {
      if (prev) globalThis.Record = prev
      else delete globalThis.Record
    }
  })

  it("refuses a missing traveler and a missing TRYON_OF row (boundary)", () => {
    assert.equal(enqueue.enqueueTryOn(fakeApp(), null, PHOTO).ok, false)
    assert.equal(enqueue.enqueueTryOn(fakeApp(), rec({}), PHOTO).ok, false)
    const saved = catalog.TRYON_OF
    catalog.TRYON_OF = {}
    try {
      const out = enqueue.enqueueTryOn(fakeApp(), rec(TRAVELER), PHOTO)
      assert.equal(out.ok, false)
      assert.match(String(out.error || ""), /TRYON_OF/)
    } finally {
      catalog.TRYON_OF = saved
    }
  })

  it("returns a thrown fill as an enqueue error (error)", () => {
    const out = enqueue.enqueueTryOn(
      fakeApp(),
      rec({ ...TRAVELER, likeness_consent: { by: "user1" } }),
      PHOTO,
      {
        fillArtworkCreate() {
          throw new Error("fill boom")
        },
      }
    )
    assert.equal(out.ok, false)
    assert.match(String(out.error || ""), /fill boom/)
  })

  it("returns Record constructor unavailable after a granted check (edge)", () => {
    const prev = globalThis.Record
    delete globalThis.Record
    try {
      const out = enqueue.enqueueTryOn(
        fakeApp(),
        rec({ ...TRAVELER, likeness_consent: { granted: true, by: "user1" } }),
        { ...PHOTO, input_sha256: "ab".repeat(32) }
      )
      assert.equal(out.ok, false)
      assert.match(String(out.error || ""), /Record constructor/)
    } finally {
      if (prev) globalThis.Record = prev
    }
  })
})

describe("validateRequest likeness gate", () => {
  it("accepts a recorded grant on a try-on request (expected)", () => {
    const result = lib.validateRequest(
      tryOnRow({ likeness_consent: { granted: true, by: "user1" } }),
      TRYON_SPEC,
      STYLE
    )
    assert.equal(result.ok, true, result.errors && result.errors.join("; "))
  })

  it("accepts a JSON-string grant and refuses a bad string (edge)", () => {
    const ok = lib.validateRequest(
      tryOnRow({ likeness_consent: '{"by":"user1"}' }),
      TRYON_SPEC,
      STYLE
    )
    assert.equal(ok.ok, true, ok.errors && ok.errors.join("; "))
    const bad = lib.validateRequest(
      tryOnRow({ likeness_consent: "{nope" }),
      TRYON_SPEC,
      STYLE
    )
    assert.equal(bad.ok, false)
    assert.ok(bad.errors.some((e) => /likeness consent/.test(e)))
    const blank = lib.validateRequest(
      tryOnRow({ likeness_consent: "   " }),
      TRYON_SPEC,
      STYLE
    )
    assert.equal(blank.ok, false)
    const arr = lib.validateRequest(
      tryOnRow({ likeness_consent: ["user1"] }),
      TRYON_SPEC,
      STYLE
    )
    assert.equal(arr.ok, false)
    assert.equal(lib.likenessConsentRecorded(false), false)
    assert.equal(lib.likenessConsentRecorded(0), false)
  })

  it("refuses a try-on request with empty source_media or input_sha256 (error)", () => {
    const noMedia = lib.validateRequest(
      tryOnRow({ likeness_consent: { by: "user1" }, source_media: [] }),
      TRYON_SPEC,
      STYLE
    )
    assert.equal(noMedia.ok, false)
    assert.ok(noMedia.errors.some((e) => /source_media/.test(e)), noMedia.errors.join("; "))
    const noSha = lib.validateRequest(
      tryOnRow({ likeness_consent: { by: "user1" }, input_sha256: "" }),
      TRYON_SPEC,
      STYLE
    )
    assert.equal(noSha.ok, false)
    assert.ok(noSha.errors.some((e) => /input_sha256/.test(e)), noSha.errors.join("; "))
    const postcard = lib.validateRequest(
      {
        subject_collection: "days",
        subject_id: "day4",
        role: "postcard",
        place_name: "Halifax",
        country: "Canada",
        kind: "port",
        date: "2026-09-29",
        source_media: [],
      },
      catalog.ARTWORK_OF.days,
      STYLE
    )
    assert.equal(postcard.ok, true, postcard.errors && postcard.errors.join("; "))
    const noPhoto = enqueue.enqueueTryOn(
      fakeApp(),
      rec({ ...TRAVELER, likeness_consent: { by: "user1" } }),
      {}
    )
    assert.equal(noPhoto.ok, false)
    assert.match(String(noPhoto.error || ""), /source_media|input_sha256/)
  })

  it("gates role tryon even when the spec omits consentGate (error)", () => {
    const result = lib.validateRequest(
      tryOnRow({ likeness_consent: null }),
      { roles: ["tryon"], facts: [], subjectKey: ["user"] },
      STYLE
    )
    assert.equal(result.ok, false)
    assert.ok(result.errors.some((e) => /likeness consent/.test(e)))
  })
})

describe("provenanceComplete input pins", () => {
  it("refuses a record with no source_media and no input_sha256 (error)", () => {
    const result = lib.provenanceComplete(EIGHT_PROV)
    assert.equal(result.ok, false)
    assert.ok(result.missing.includes("source_media"), result.missing.join(", "))
    assert.ok(result.missing.includes("input_sha256"), result.missing.join(", "))
  })

  it("accepts a row that pins empty inputs (expected)", () => {
    const result = lib.provenanceComplete({
      ...EIGHT_PROV,
      source_media: [],
      input_sha256: "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
    })
    assert.equal(result.ok, true, result.missing && result.missing.join(", "))
  })
})

describe("TRYON_OF catalog row", () => {
  it("names travelers with a likeness consent gate (expected)", () => {
    const spec = catalog.TRYON_OF.travelers
    assert.ok(spec)
    assert.deepEqual(spec.roles, ["tryon"])
    assert.equal(spec.consentGate, "likeness")
    assert.deepEqual(spec.inputs, ["base_photo", "garment_photo"])
    assert.ok(spec.facts.includes("likeness_consent"))
    assert.deepEqual(spec.subjectKey, ["user"])
  })
})

