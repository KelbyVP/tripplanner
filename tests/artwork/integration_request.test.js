/**
 * Seam 4 — hook to PocketBase plus request/review cores (Brief 08).
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  buildRequestRecord,
  refuseDuplicate,
  parseSubjectFlag,
  requestArtwork,
  findLiveDuplicate,
  isLiveDuplicateError,
} from "../../tools/artwork-request-lib.mjs"
import {
  canApprove,
  rejectPayload,
  summarize,
  reviewCommand,
  formatSummary,
  openPath,
} from "../../tools/artwork-review-lib.mjs"
import {
  parseRequestFlags,
  resolveCreatedBy,
  liveArtworkFilter,
  escapeFilterValue,
  applyPbFilter,
} from "../../tools/artwork-request-lib.mjs"
import { parseReviewFlags } from "../../tools/artwork-review-lib.mjs"
import { DAY_DEFS } from "../fixtures/reference-trip-data.js"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))
const lib = require(join(root, "pb/pb_hooks/artwork_prompt_lib.js"))

const URL = process.env.TP_URL
const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD
const hasPb = Boolean(URL && EMAIL && PASS)
const PASSWORD = "TestPass-TripPlanner-01!"

/**
 * PocketBase mock for --trip.
 * artworks.getFullList returns seed rows plus every row create() already
 * pushed. That store is the same-stop cache the real server would expose.
 */
function mockTripPb(days, seedArtworks = [], opts = {}) {
  const byId = new Map(days.map((d) => [d.id, d]))
  const artworks = seedArtworks.map((r) => ({ ...r }))
  const created = []
  return {
    created,
    artworks,
    collection(name) {
      return {
        getOne: async (id) => {
          if (name === "days") {
            const day = byId.get(id)
            if (!day) throw new Error("missing day " + id)
            return day
          }
          throw new Error("missing " + name)
        },
        getFullList: async () => {
          if (name === "days") return days.slice()
          if (name === "artworks") return artworks.slice()
          return []
        },
        create: async (body) => {
          if (opts.failCreate) throw new Error(opts.failCreate)
          const day = byId.get(body.subject_id)
          const key = lib.subjectKey("days", day, catalog.ARTWORK_OF.days)
          const row = {
            id: "art" + created.length,
            ...body,
            subject_key: key,
            status: "requested",
          }
          created.push(row)
          artworks.push(row)
          return row
        },
      }
    },
  }
}

function errStatus(e) {
  return e?.status || e?.response?.status || 0
}

function errText(e) {
  return (e?.message || "") + " " + JSON.stringify(e?.response ?? {})
}

describe("request/review pure cores", () => {
  const spec = catalog.ARTWORK_OF.days
  const subject = {
    id: "day4",
    place_name: "Halifax",
    country: "Canada",
    kind: "port",
    date: "2026-09-29",
    trip_start: "2026-09-26",
  }

  it("buildRequestRecord posts a thin record (expected)", () => {
    const row = buildRequestRecord({
      subject,
      collection: "days",
      role: "postcard",
      attempt: 2,
    })
    assert.equal(row.subject_collection, "days")
    assert.equal(row.subject_id, "day4")
    assert.equal(row.role, "postcard")
    assert.equal(row.prompt_override, "")
    assert.equal(row.supersedes, "")
    assert.equal(row.attempt, 2)
    assert.equal(row.prompt, undefined)
    assert.equal(row.subject_key, undefined)
    assert.equal(row.status, undefined)
    const over = buildRequestRecord({
      subject,
      collection: "days",
      role: "postcard",
      promptOverride: "hand written",
    })
    assert.equal(over.prompt_override, "hand written")
    assert.equal(over.prompt, undefined)
    assert.equal(over.attempt, undefined)
  })

  it("second live request is refused, not duplicated (edge)", () => {
    const key = lib.subjectKey("days", subject, spec)
    const dup = refuseDuplicate(
      [{ id: "old", subject_key: key, role: "postcard", status: "requested" }],
      key,
      "postcard"
    )
    assert.equal(dup.ok, false)
    assert.match(dup.error, /live artwork/)
  })

  it("retry after rejected is allowed (edge)", () => {
    const key = lib.subjectKey("days", subject, spec)
    const row = buildRequestRecord({
      subject,
      collection: "days",
      role: "postcard",
      supersedes: "old1",
      attempt: 2,
    })
    const dup = refuseDuplicate(
      [{ id: "old1", subject_key: key, role: "postcard", status: "rejected" }],
      key,
      "postcard"
    )
    assert.equal(dup.ok, true)
    assert.equal(row.supersedes, "old1")
  })

  it("--approve on incomplete provenance is refused (error)", () => {
    const gate = canApprove({ status: "review", prompt: "p", image: "x.png" })
    assert.equal(gate.ok, false)
    assert.match(gate.error, /provenance/)
    assert.ok(gate.missing.includes("prompt_hash"))
    assert.equal(canApprove().ok, false)
    assert.equal(rejectPayload(null).ok, false)
  })

  it("--reject with an empty note is refused (boundary)", () => {
    assert.equal(rejectPayload("").ok, false)
    assert.equal(rejectPayload("   ").ok, false)
    const ok = rejectPayload("six fingers")
    assert.equal(ok.ok, true)
    assert.equal(ok.review_note, "six fingers")
  })

  it("summarize counts per status", () => {
    const counts = summarize([
      { status: "review" },
      { status: "review" },
      { status: "approved" },
    ])
    assert.equal(counts.review, 2)
    assert.equal(counts.approved, 1)
  })

  it("parseSubjectFlag errors on a bare id (error)", () => {
    const r = parseSubjectFlag("halifax")
    assert.equal(r.ok, false)
  })

  it("requestArtwork covers create, duplicate, retry, and flag errors", async () => {
    const created = []
    const existing = []
    const subject = {
      id: "day4",
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-29",
      trip: "t1",
      scope: "scopeA",
    }
    const pb = {
      collection(name) {
        return {
          getOne: async () => {
            if (name === "trips") return { id: "t1", start: "2026-09-26" }
            if (name === "days") return subject
            throw new Error("missing " + name)
          },
          getFullList: async () => existing.slice(),
          create: async (body) => {
            const row = {
              id: "new" + created.length,
              ...body,
              subject_key: "days:canada/halifax",
              status: "requested",
            }
            created.push(row)
            existing.push(row)
            return row
          },
          update: async (id, patch) => {
            const row = existing.find((r) => r.id === id)
            if (row) Object.assign(row, patch)
            return { id, ...row, ...patch }
          },
        }
      },
    }
    const bad = await requestArtwork(pb, { subject: "x" }, "u1")
    assert.equal(bad.ok, false)
    const unknown = await requestArtwork(
      pb,
      { subject: "places:p1", role: "postcard" },
      "u1"
    )
    assert.equal(unknown.ok, false)
    const badRole = await requestArtwork(
      pb,
      { subject: "days:day4", role: "banner" },
      "u1"
    )
    assert.equal(badRole.ok, false)
    const first = await requestArtwork(
      pb,
      { subject: "days:day4", role: "postcard" },
      "u1"
    )
    assert.equal(first.ok, true)
    assert.equal(first.row.subject_collection, "days")
    assert.equal(first.row.role, "postcard")
    assert.equal(first.row.scope, "scopeA")
    assert.equal(first.row.created_by, "u1")
    assert.equal(first.row.prompt, undefined)
    const dup = await requestArtwork(
      pb,
      { subject: "days:day4", role: "postcard" },
      "u1"
    )
    assert.equal(dup.ok, false)
    existing[0].status = "rejected"
    const retry = await requestArtwork(
      pb,
      { subject: "days:day4", role: "postcard", retry: true },
      "u1"
    )
    assert.equal(retry.ok, true)
    assert.equal(retry.row.supersedes, first.row.id)
    assert.equal(retry.row.attempt, 2)
    const noActor = await requestArtwork(pb, {
      subject: "days:day4",
      role: "postcard",
    })
    assert.equal(noActor.ok, false)
    assert.match(noActor.error, /created_by/)
    existing[1].status = "generating"
    const blocked = await requestArtwork(
      pb,
      { subject: "days:day4", role: "postcard", retry: true },
      "u1"
    )
    assert.equal(blocked.ok, false)
    assert.match(blocked.error, /cannot retry/)
  })

  it("reviewCommand covers summary, list, approve, reject, and empty action", async () => {
    const rows = [
      {
        id: "r1",
        status: "review",
        prompt: "p",
        prompt_hash: "h",
        prompt_version: 1,
        style_version: "2026.08.1",
        provider_id: "sdxl-comfyui",
        model_id: "ckpt",
        seed: 1,
        params_json: '{"seed":1}',
        source_media: [],
        input_sha256: "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
        image: "halifax.png",
      },
    ]
    const pb = {
      collection() {
        return {
          getFullList: async () => rows,
          getOne: async (id) => rows.find((r) => r.id === id),
          update: async (id, patch) => ({ ...rows[0], ...patch, id }),
        }
      },
    }
    const sum = await reviewCommand(pb, { summary: true })
    assert.equal(sum.ok, true)
    assert.match(sum.text, /review/)
    const listed = await reviewCommand(pb, { list: true })
    assert.equal(listed.rows.length, 1)
    const approved = await reviewCommand(pb, { approve: "r1" })
    assert.equal(approved.ok, true)
    const rejected = await reviewCommand(pb, { reject: "r1", note: "no" })
    assert.equal(rejected.ok, true)
    const empty = await reviewCommand(pb, {})
    assert.equal(empty.ok, false)
    const incomplete = await reviewCommand(
      {
        collection() {
          return {
            getOne: async () => ({ id: "r2", status: "review" }),
          }
        },
      },
      { approve: "r2" }
    )
    assert.equal(incomplete.ok, false)
    assert.ok(formatSummary({}).includes("none"))
    const listedOpen = []
    const listedCmd = await reviewCommand(
      pb,
      { list: true },
      {
        download: async () => Buffer.from("img"),
        open: (p) => listedOpen.push(p),
      }
    )
    assert.equal(listedCmd.ok, true)
    assert.equal(listedCmd.listed.length, 1)
    assert.ok(listedCmd.listed[0].path)
    assert.equal(listedOpen.length, 1)
    const listedFail = await reviewCommand(
      pb,
      { list: true },
      {
        download: async () => {
          throw new Error("download failed")
        },
      }
    )
    assert.equal(listedFail.ok, true)
    assert.equal(listedFail.rows.length, 1)
    assert.match(listedFail.listed[0].error, /download failed/)
  })

  it("canApprove refuses a complete row that is not in review (error)", () => {
    const gate = canApprove({
      status: "requested",
      prompt: "p",
      prompt_hash: "h",
      prompt_version: 1,
      style_version: "2026.08.1",
      provider_id: "sdxl-comfyui",
      model_id: "ckpt",
      seed: 1,
      params_json: '{"seed":1}',
      source_media: [],
      input_sha256: "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
      image: "x.png",
    })
    assert.equal(gate.ok, false)
    assert.match(gate.error, /not review/)
    const noImage = canApprove({
      status: "review",
      prompt: "p",
      prompt_hash: "h",
      prompt_version: 1,
      style_version: "2026.08.1",
      provider_id: "sdxl-comfyui",
      model_id: "ckpt",
      seed: 1,
      params_json: '{"seed":1}',
      source_media: [],
      input_sha256: "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
    })
    assert.equal(noImage.ok, false)
    assert.match(noImage.error, /image/)
  })

  it("reviewCommand reject with an empty note is refused (boundary)", async () => {
    const pb = {
      collection() {
        return {
          getOne: async () => ({ id: "r1", status: "review" }),
        }
      },
    }
    const result = await reviewCommand(pb, { reject: "r1", note: "" })
    assert.equal(result.ok, false)
  })

  it("summarize treats a missing status as unknown (edge)", () => {
    const counts = summarize(null)
    assert.deepEqual(counts, {})
    const unknown = summarize([{}])
    assert.equal(unknown.unknown, 1)
  })

  it("retry against a published row creates without changing the old row (expected)", async () => {
    const created = []
    const existing = []
    const updates = []
    const subject = {
      id: "day4",
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-29",
      trip: "t1",
      scope: "scopeA",
    }
    const pb = {
      collection(name) {
        return {
          getOne: async () => {
            if (name === "days") return subject
            throw new Error("missing " + name)
          },
          getFullList: async () => existing.slice(),
          create: async (body) => {
            const row = {
              id: "live" + created.length,
              ...body,
              subject_key: "days:canada/halifax",
              status: "requested",
            }
            created.push(row)
            existing.push(row)
            return row
          },
          update: async (id, patch) => {
            updates.push({ id, patch })
            const row = existing.find((r) => r.id === id)
            if (row) Object.assign(row, patch)
            return { id, ...row, ...patch }
          },
        }
      },
    }
    const first = await requestArtwork(
      pb,
      { subject: "days:day4", role: "postcard" },
      "u1"
    )
    assert.equal(first.ok, true)
    existing[0].status = "published"
    existing[0].attempt = 1
    const retry = await requestArtwork(
      pb,
      { subject: "days:day4", role: "postcard", retry: true },
      "u1"
    )
    assert.equal(retry.ok, true)
    assert.equal(updates.length, 0)
    assert.equal(existing[0].status, "published")
    assert.equal(retry.row.supersedes, first.row.id)
    assert.equal(retry.row.attempt, 2)
    assert.equal(created.length, 2)
  })

  it("retry does not touch the old row when create throws (error)", async () => {
    const existing = [
      {
        id: "live1",
        subject_key: "days:canada/halifax",
        role: "postcard",
        status: "published",
        attempt: 1,
      },
    ]
    const updates = []
    const subject = {
      id: "day4",
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-29",
      trip: "t1",
      scope: "scopeA",
    }
    const pb = {
      collection(name) {
        return {
          getOne: async () => {
            if (name === "days") return subject
            throw new Error("missing " + name)
          },
          getFullList: async () => existing.slice(),
          create: async () => {
            throw new Error("create failed")
          },
          update: async (id, patch) => {
            updates.push({ id, patch })
            const row = existing.find((r) => r.id === id)
            if (row) Object.assign(row, patch)
            return { id, ...row, ...patch }
          },
        }
      },
    }
    const result = await requestArtwork(
      pb,
      { subject: "days:day4", role: "postcard", retry: true },
      "u1"
    )
    assert.equal(result.ok, false)
    assert.match(String(result.error), /create failed/)
    assert.equal(existing[0].status, "published")
    assert.equal(updates.length, 0)
    assert.equal(existing.filter((r) => r.status === "requested").length, 0)
  })

  it("requestArtwork retry with no prior row still stores (edge)", async () => {
    const created = []
    const pb = {
      collection(name) {
        return {
          getOne: async () => ({
            id: "day4",
            place_name: "Halifax",
            country: "Canada",
            kind: "port",
            date: "2026-09-29",
            trip: "t1",
            scope: "scopeA",
          }),
          getFullList: async () => [],
          create: async (body) => {
            const row = { id: "retry0", ...body }
            created.push(row)
            return row
          },
          update: async (id, patch) => ({ id, ...patch }),
        }
      },
    }
    const result = await requestArtwork(
      pb,
      { subject: "days:day4", role: "postcard", retry: true },
      "u1"
    )
    assert.equal(result.ok, true)
    assert.equal(result.row.supersedes, "")
    assert.equal(result.row.role, "postcard")
  })

  it("parseSubjectFlag accepts an empty value (boundary)", () => {
    assert.equal(parseSubjectFlag("").ok, false)
    assert.equal(parseSubjectFlag(null).ok, false)
  })

  it("findLiveDuplicate ignores a non-array and a terminal row (edge)", () => {
    assert.equal(findLiveDuplicate(null, "k", "postcard"), undefined)
    assert.equal(
      findLiveDuplicate(
        [{ subject_key: "k", role: "postcard", status: "rejected" }],
        "k",
        "postcard"
      ),
      undefined
    )
  })

  it("requestArtwork refuses a role the spec does not allow (error)", async () => {
    const pb = {
      collection() {
        return {
          getOne: async () => {
            throw new Error("must not fetch")
          },
        }
      },
    }
    const badRole = await requestArtwork(
      pb,
      { subject: "days:day4", role: "banner" },
      "u1"
    )
    assert.equal(badRole.ok, false)
    assert.match(badRole.error, /role/)
  })

  it("requestArtwork does not fetch the trip (expected)", async () => {
    const created = []
    const seen = []
    const subjectRow = {
      id: "day4",
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-29",
      trip: { id: "t1" },
      scope: "scopeA",
    }
    const pb = {
      collection(name) {
        seen.push(name)
        return {
          getOne: async () => {
            if (name === "days") return subjectRow
            throw new Error("missing " + name)
          },
          getFullList: async () => [],
          create: async (body) => {
            const row = { id: "no-trip", ...body }
            created.push(row)
            return row
          },
          update: async (id, patch) => ({ id, ...patch }),
        }
      },
    }
    const result = await requestArtwork(
      pb,
      { subject: "days:day4", role: "postcard" },
      "u1"
    )
    assert.equal(result.ok, true)
    assert.equal(created.length, 1)
    assert.equal(seen.includes("trips"), false)
  })

  it("requestArtwork --trip lists days and requests each role (expected)", async () => {
    const created = []
    const pb = {
      collection(name) {
        return {
          getOne: async (id) => ({
            id,
            place_name: id === "d1" ? "Halifax" : "At sea",
            country: "Canada",
            kind: "port",
            date: "2026-09-29",
            scope: "scopeA",
          }),
          getFullList: async () => {
            if (name === "days") return [{ id: "d1", scope: "scopeA" }, { id: "d2", scope: "scopeA" }]
            return []
          },
          create: async (body) => {
            const row = { id: "t" + created.length, ...body }
            created.push(row)
            return row
          },
          update: async (id, patch) => ({ id, ...patch }),
        }
      },
    }
    const result = await requestArtwork(
      pb,
      { trip: "trip1", promptOverride: "hand written" },
      "u1"
    )
    assert.equal(result.ok, true)
    assert.equal(result.rows.length, 2)
    assert.equal(created.every((r) => r.prompt_override === "hand written"), true)
  })

  it("requestArtwork --trip skips a live stop and continues (expected)", async () => {
    const spec = catalog.ARTWORK_OF.days
    const days = [
      {
        id: "d-halifax",
        place_name: "Halifax",
        country: "Canada",
        kind: "port",
        date: "2026-09-28",
        scope: "scopeA",
      },
      {
        id: "d-sydney",
        place_name: "Sydney NS",
        country: "Canada",
        kind: "port",
        date: "2026-09-29",
        scope: "scopeA",
      },
    ]
    const halifaxKey = lib.subjectKey("days", days[0], spec)
    const sydneyKey = lib.subjectKey("days", days[1], spec)
    const pb = mockTripPb(days, [
      {
        id: "art-halifax-live",
        subject_key: halifaxKey,
        role: "postcard",
        status: "published",
      },
    ])
    const single = await requestArtwork(
      pb,
      { subject: "days:d-halifax", role: "postcard" },
      "u1"
    )
    assert.equal(single.ok, false)
    assert.match(single.error, /live artwork already exists/)
    const result = await requestArtwork(pb, { trip: "trip1" }, "u1")
    assert.equal(result.ok, true)
    assert.equal(result.rows.length, 1)
    assert.equal(result.rows[0].subject_key, sydneyKey)
    assert.equal(pb.created.length, 1)
    assert.ok(Array.isArray(result.skipped))
    assert.ok(result.skipped.some((s) => s.id === "art-halifax-live"))
  })

  it("requestArtwork --trip creates one image per stop in one run (expected)", async () => {
    const spec = catalog.ARTWORK_OF.days
    const days = [
      {
        id: "d-atl-1",
        place_name: "Atlantic crossing",
        country: "",
        kind: "sea",
        date: "2026-09-30",
        scope: "scopeA",
      },
      {
        id: "d-atl-2",
        place_name: "Atlantic crossing",
        country: "",
        kind: "sea",
        date: "2026-10-01",
        scope: "scopeA",
      },
      {
        id: "d-ponta",
        place_name: "Ponta Delgada",
        country: "Portugal",
        kind: "port",
        date: "2026-10-04",
        scope: "scopeA",
      },
    ]
    const pb = mockTripPb(days)
    const result = await requestArtwork(pb, { trip: "trip1" }, "u1")
    assert.equal(result.ok, true)
    assert.equal(result.rows.length, 2)
    assert.equal(pb.created.length, 2)
    assert.ok(result.skipped.length >= 1)
    const createdKeys = result.rows.map((r) => r.subject_key).sort()
    assert.deepEqual(
      createdKeys,
      [
        lib.subjectKey("days", days[0], spec),
        lib.subjectKey("days", days[2], spec),
      ].sort()
    )
  })

  it("requestArtwork --trip covers 17 DAY_DEFS unique stops (edge)", async () => {
    const spec = catalog.ARTWORK_OF.days
    const days = DAY_DEFS.map((d, i) => ({
      id: "d" + String(i + 1).padStart(2, "0"),
      ...d,
      scope: "scopeA",
    }))
    assert.equal(days.length, 17)
    const uniqueKeys = new Set(days.map((d) => lib.subjectKey("days", d, spec)))
    const pb = mockTripPb(days)
    const result = await requestArtwork(pb, { trip: "trip1" }, "u1")
    assert.equal(result.ok, true)
    assert.equal(result.rows.length, uniqueKeys.size)
    assert.equal(pb.created.length, uniqueKeys.size)
    assert.equal(result.rows.length + result.skipped.length, 17)
    const createdKeys = new Set(result.rows.map((r) => r.subject_key))
    assert.equal(createdKeys.size, uniqueKeys.size)
  })

  it("requestArtwork --trip still aborts on a real create failure (error)", async () => {
    const days = [
      {
        id: "d-a",
        place_name: "Halifax",
        country: "Canada",
        kind: "port",
        date: "2026-09-28",
        scope: "scopeA",
      },
      {
        id: "d-b",
        place_name: "Sydney NS",
        country: "Canada",
        kind: "port",
        date: "2026-09-29",
        scope: "scopeA",
      },
    ]
    const pb = mockTripPb(days, [], { failCreate: "disk full" })
    const result = await requestArtwork(pb, { trip: "trip1" }, "u1")
    assert.equal(result.ok, false)
    assert.match(String(result.error), /disk full/)
    assert.equal(isLiveDuplicateError(result), false)
    assert.equal(isLiveDuplicateError(null), false)
    assert.equal(isLiveDuplicateError({ ok: true }), false)
    assert.equal(
      isLiveDuplicateError({
        ok: false,
        error: "live artwork already exists for days:canada/halifax / postcard",
      }),
      true
    )
  })

  it("requestArtwork --trip with zero days is empty success (boundary)", async () => {
    const pb = mockTripPb([])
    const result = await requestArtwork(pb, { trip: "trip1" }, "u1")
    assert.equal(result.ok, true)
    assert.deepEqual(result.rows, [])
    assert.deepEqual(result.skipped, [])
  })

  it("reproduceCheck matches a filled request with empty context (expected)", () => {
    const pack = require(join(root, "pb/pb_hooks/artwork_style_pack.js"))
    const filled = lib.fillArtworkCreate(
      { ...subject, subject_collection: "days", subject_id: subject.id, role: "postcard" },
      spec,
      pack.styles[spec.style],
      lib.contextFromSubject(subject)
    )
    const row = { ...filled, ...subject, subject_collection: "days" }
    const empty = lib.reproduceCheck(row, spec, pack.styles[spec.style], {})
    const omitted = lib.reproduceCheck(row, spec, pack.styles[spec.style], undefined)
    assert.equal(empty.ok, true, JSON.stringify(empty))
    assert.equal(omitted.ok, true)
    assert.equal(empty.expected, omitted.expected)
  })

  it("a quote in place_name cannot change the filter (error)", () => {
    const spec = catalog.ARTWORK_OF.days
    const key = lib.subjectKey(
      "days",
      { country: "Canada", place_name: 'Halifax" || status = "published' },
      spec
    )
    assert.equal(key.includes('"'), false)
    const filter = liveArtworkFilter(null, key, "postcard")
    assert.equal(filter.includes('||'), false)
    assert.match(filter, /subject_key = "/)
    assert.equal(escapeFilterValue('a"b').includes('"'), true)
    assert.match(escapeFilterValue('a"b'), /\\"/)
    const viaPb = applyPbFilter(
      { filter: (expr, params) => expr + JSON.stringify(params) },
      "subject_key = {:subject_key}",
      { subject_key: key }
    )
    assert.match(viaPb, /subject_key/)
  })
})

describe("requestArtwork created_by", () => {
  it("without createdBy returns ok:false (error)", async () => {
    const pb = {
      collection() {
        return {
          getOne: async () => {
            throw new Error("must not fetch")
          },
        }
      },
    }
    const missing = await requestArtwork(pb, { subject: "days:day4", role: "postcard" })
    assert.equal(missing.ok, false)
    assert.match(missing.error, /created_by/)
    assert.equal(resolveCreatedBy({}, {}).ok, false)
    const flags = parseRequestFlags([
      "--subject", "days:day4", "--role", "postcard", "--as", "usr123", "--retry",
      "--prompt-override", "hand written", "--trip", "trip1",
    ])
    assert.equal(flags.as, "usr123")
    assert.equal(flags.retry, true)
    assert.equal(flags.promptOverride, "hand written")
    assert.equal(flags.trip, "trip1")
    assert.equal(resolveCreatedBy(flags, {}).createdBy, "usr123")
    assert.equal(resolveCreatedBy({}, { TP_CREATED_BY: "env-user" }).createdBy, "env-user")
    assert.equal(parseRequestFlags(null).retry, false)
    assert.equal(resolveCreatedBy({ as: "flag" }, { TP_CREATED_BY: "env" }).createdBy, "flag")
    const reviewFlags = parseReviewFlags(["--list", "--approve", "a1"])
    assert.equal(reviewFlags.list, true)
    assert.equal(reviewFlags.approve, "a1")
    assert.deepEqual(parseReviewFlags(null), {})
    const rejectFlags = parseReviewFlags(["--reject", "r1", "--note", "no"])
    assert.equal(rejectFlags.reject, "r1")
    assert.equal(rejectFlags.note, "no")
  })

  it("requestArtwork trip path requires an actor and a known role", async () => {
    const missing = await requestArtwork({}, { trip: "t1", role: "postcard" })
    assert.equal(missing.ok, false)
    assert.match(missing.error, /created_by/)
    const badRole = await requestArtwork(
      {
        collection() {
          return { getFullList: async () => [{ id: "d1" }] }
        },
      },
      { trip: "t1", role: "billboard" },
      "usr1"
    )
    assert.equal(badRole.ok, false)
    assert.match(badRole.error, /role not allowed/)
    let opened = ""
    openPath("dot.png", (p) => {
      opened = p
    })
    assert.equal(opened, "dot.png")
  })


  it("with an id puts created_by on the thin body (expected)", async () => {
    let body
    const pb = {
      collection(name) {
        return {
          getOne: async () => {
            return {
              id: "day4",
              place_name: "Halifax",
              country: "Canada",
              kind: "port",
              date: "2026-09-29",
              trip: "t1",
              scope: "scopeA",
            }
          },
          getFullList: async () => [],
          create: async (row) => {
            body = row
            return { id: "art1", ...row }
          },
          update: async (id, patch) => ({ id, ...patch }),
        }
      },
    }
    const result = await requestArtwork(
      pb,
      { subject: "days:day4", role: "postcard" },
      "user99"
    )
    assert.equal(result.ok, true)
    assert.equal(result.row.created_by, "user99")
    assert.equal(body.created_by, "user99")
    assert.equal(body.subject_collection, "days")
    assert.equal(body.role, "postcard")
    assert.equal(body.prompt, undefined)
    assert.equal(body.subject_key, undefined)
    const viaFlag = await requestArtwork(pb, {
      subject: "days:day4",
      role: "postcard",
      as: "flag-user",
    })
    assert.equal(viaFlag.ok, true)
    assert.equal(viaFlag.row.created_by, "flag-user")
  })
})

describe("artwork-hooks loader", () => {
  it("exports promptLib catalog pack and roleRecipe (expected)", async () => {
    const hooks = await import("../../tools/artwork-hooks.mjs")
    assert.ok(hooks.promptLib.derivePrompt)
    assert.ok(hooks.catalog.ARTWORK_OF.days)
    assert.ok(hooks.pack.roles.postcard)
    assert.throws(() => hooks.roleRecipe("nope"), /unknown role: nope/)
    assert.equal(hooks.promptLib.resolvePromptFromSubject, undefined)
  })
})

