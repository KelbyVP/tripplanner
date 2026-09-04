/**
 * Seam 5 — caption-request cores (Brief 09). No live PocketBase required.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import {
  parseCaptionFlags,
  parseSubjectFlag,
  pickRequested,
  decideCaptionRequest,
  validateOverride,
  buildCaptionRecord,
} from "../../tools/caption-request-lib.mjs"

describe("parseCaptionFlags", () => {
  it("parses subject retry override hold (expected)", () => {
    const f = parseCaptionFlags([
      "--subject",
      "days:abc",
      "--retry",
      "--override",
      "We sat on the rail.",
      "--hold",
      "--as",
      "user1",
    ])
    assert.equal(f.subject, "days:abc")
    assert.equal(f.retry, true)
    assert.equal(f.override, "We sat on the rail.")
    assert.equal(f.hold, true)
    assert.equal(f.as, "user1")
  })

  it("subject must be collection:id (error)", () => {
    const p = parseSubjectFlag("nocolon")
    assert.equal(p.ok, false)
  })
})

describe("pickRequested", () => {
  it("skips override rows and rows with text (expected)", () => {
    const picked = pickRequested([
      { id: "a", status: "requested", prompt_source: "derived" },
      { id: "b", status: "requested", prompt_source: "override", text: "We sat on the rail." },
      { id: "c", status: "requested", text: "We sat on the rail." },
      { id: "d", status: "generating" },
    ])
    assert.deepEqual(picked.map((r) => r.id), ["a"])
  })
})

describe("decideCaptionRequest", () => {
  it("second call while requested restamps (expected)", () => {
    const d = decideCaptionRequest(
      [
        {
          id: "p1",
          trip: "t",
          subject_key: "days:2026-09-28",
          role: "hero",
          status: "requested",
          facts_hash: "old",
        },
      ],
      "new",
      "t",
      "days:2026-09-28",
      false
    )
    assert.equal(d.action, "restamp")
    assert.equal(d.id, "p1")
  })

  it("retry on approved creates with supersedes (expected)", () => {
    const d = decideCaptionRequest(
      [
        {
          id: "old",
          trip: "t",
          subject_key: "days:2026-09-28",
          role: "hero",
          status: "approved",
          facts_hash: "h",
          text: "We sat on the rail.",
        },
      ],
      "h",
      "t",
      "days:2026-09-28",
      true
    )
    assert.equal(d.action, "create")
    assert.equal(d.supersedes, "old")
  })
})

describe("validateOverride", () => {
  it("place-name opener is refused (error)", () => {
    const r = validateOverride("The Halifax dawn.", ["halifax", "canada"])
    assert.equal(r.ok, false)
    assert.ok(/place/.test(r.error), r.error)
  })

  it("passing override is stored as written (expected)", () => {
    const r = validateOverride("we sat on the rail.")
    assert.equal(r.ok, true)
    assert.equal(r.text, "we sat on the rail.")
  })
})

describe("buildCaptionRecord", () => {
  it("hold stamps review_note (edge)", () => {
    const body = buildCaptionRecord({
      subjectId: "day1",
      override: "We sat on the rail.",
      hold: true,
      supersedes: "old",
    })
    assert.equal(body.prompt_override, "We sat on the rail.")
    assert.equal(body.review_note, "hold")
    assert.equal(body.supersedes, "old")
    assert.equal(body.role, "hero")
    const thin = buildCaptionRecord({ subjectId: "day1" })
    assert.equal(thin.prompt_override, "")
    assert.equal(thin.review_note, undefined)
  })
})

describe("requestCaption", () => {
  const day = {
    id: "day3",
    date: "2026-09-28",
    kind: "port",
    place_name: "Halifax",
    country: "Canada",
    trip: "trip1",
    scope: "scopeA",
  }

  function fakePb({ rows = [], createImpl, updateImpl, getOneImpl }) {
    return {
      collection() {
        return {
          getOne: getOneImpl || (async () => day),
          getFullList: async () => rows,
          create: createImpl || (async (body) => ({ id: "new", subject_key: "days:2026-09-28", ...body })),
          update: updateImpl || (async (id, body) => ({ id, ...body })),
        }
      },
      filter(expr) {
        return expr
      },
    }
  }

  it("creates a thin row (expected)", async () => {
    const { requestCaption } = await import("../../tools/caption-request-lib.mjs")
    const r = await requestCaption(fakePb({}), { subject: "days:day3" }, "user1")
    assert.equal(r.ok, true, r.error)
    assert.equal(r.rows[0].id, "new")
    assert.equal(r.rows[0].created_by, "user1")
  })

  it("refuses a place-name override (error)", async () => {
    const { requestCaption } = await import("../../tools/caption-request-lib.mjs")
    const r = await requestCaption(
      fakePb({}),
      { subject: "days:day3", override: "The Halifax dawn." },
      "user1"
    )
    assert.equal(r.ok, false)
  })

  it("bad subject collection fails (error)", async () => {
    const { requestCaption } = await import("../../tools/caption-request-lib.mjs")
    const r = await requestCaption(fakePb({}), { subject: "trips:x" }, "user1")
    assert.equal(r.ok, false)
  })

  it("restamps a pending row (edge)", async () => {
    const { requestCaption } = await import("../../tools/caption-request-lib.mjs")
    const r = await requestCaption(
      fakePb({
        rows: [
          {
            id: "p1",
            trip: "trip1",
            subject_key: "days:2026-09-28",
            role: "hero",
            status: "requested",
            facts_hash: "old",
          },
        ],
      }),
      { subject: "days:day3" },
      "user1"
    )
    assert.equal(r.ok, true, r.error)
    assert.equal(r.restamped, true)
  })

  it("skips when hash matches and not retry (edge)", async () => {
    const { requestCaption } = await import("../../tools/caption-request-lib.mjs")
    const r = await requestCaption(
      fakePb({
        rows: [
          {
            id: "p1",
            trip: "trip1",
            subject_key: "days:2026-09-28",
            role: "hero",
            status: "requested",
            facts_hash: "live",
          },
        ],
      }),
      { subject: "days:day3" },
      "user1"
    )
    assert.equal(r.ok, true)
    assert.ok(r.skipped && r.skipped.length)
  })

  it("create error is named (error)", async () => {
    const { requestCaption } = await import("../../tools/caption-request-lib.mjs")
    const r = await requestCaption(
      fakePb({
        createImpl: async () => {
          throw new Error("boom")
        },
      }),
      { subject: "days:day3" },
      "user1"
    )
    assert.equal(r.ok, false)
    assert.match(r.error, /boom/)
  })

  it("missing day is named (error)", async () => {
    const { requestCaption } = await import("../../tools/caption-request-lib.mjs")
    const r = await requestCaption(
      fakePb({
        getOneImpl: async () => {
          throw new Error("missing")
        },
      }),
      { subject: "days:nope" },
      "user1"
    )
    assert.equal(r.ok, false)
    assert.match(r.error, /not found/)
  })

  it("empty override fails (error)", () => {
    const r = validateOverride("   ")
    assert.equal(r.ok, false)
  })

  it("passing override creates with text (expected)", async () => {
    const { requestCaption } = await import("../../tools/caption-request-lib.mjs")
    const r = await requestCaption(
      fakePb({}),
      { subject: "days:day3", override: "We sat on the rail." },
      "user1"
    )
    assert.equal(r.ok, true, r.error)
    assert.equal(r.rows[0].prompt_override, "We sat on the rail.")
  })

  it("trip as a relation object and --trip flag (edge)", async () => {
    const f = parseCaptionFlags(["--trip", "trip1", "--subject", "days:day3"])
    assert.equal(f.trip, "trip1")
    assert.deepEqual(parseCaptionFlags([]), { retry: false, hold: false })
    const { requestCaption } = await import("../../tools/caption-request-lib.mjs")
    const r = await requestCaption(
      fakePb({
        getOneImpl: async () => ({ ...day, trip: { id: "trip1" } }),
      }),
      { subject: "days:day3" },
      "user1"
    )
    assert.equal(r.ok, true, r.error)
  })

  it("null flags, relation scope, string throw, matching override (edge)", async () => {
    assert.deepEqual(pickRequested(null), [])
    assert.deepEqual(pickRequested({}), [])
    const { requestCaption } = await import("../../tools/caption-request-lib.mjs")
    const none = await requestCaption(fakePb({}), null, "user1")
    assert.equal(none.ok, false)
    const scoped = await requestCaption(
      fakePb({
        getOneImpl: async () => ({ ...day, scope: { id: "scopeA" } }),
      }),
      { subject: "days:day3" },
      "user1"
    )
    assert.equal(scoped.ok, true, scoped.error)
    const thrown = await requestCaption(
      fakePb({
        createImpl: async () => {
          throw "nope"
        },
      }),
      { subject: "days:day3" },
      "user1"
    )
    assert.equal(thrown.ok, false)
    assert.match(thrown.error, /nope/)
    const overrideSkip = await requestCaption(
      fakePb({
        rows: [
          {
            id: "p1",
            trip: "trip1",
            subject_key: "days:2026-09-28",
            role: "hero",
            status: "requested",
            facts_hash: "live",
          },
        ],
      }),
      { subject: "days:day3", override: "We sat on the rail." },
      "user1"
    )
    assert.equal(overrideSkip.ok, true, overrideSkip.error)
    assert.equal(overrideSkip.rows[0].prompt_override, "We sat on the rail.")
    const d = decideCaptionRequest([], "h", "t", "days:2026-09-28", true)
    assert.equal(d.action, "create")
    assert.ok(!d.supersedes)
    assert.equal(validateOverride(null).ok, false)
    const dated = await requestCaption(
      fakePb({
        getOneImpl: async () => ({ ...day, date: null, trip: 0, scope: 0 }),
      }),
      { subject: "days:day3" },
      "user1"
    )
    assert.equal(dated.ok, true, dated.error)
  })
})
