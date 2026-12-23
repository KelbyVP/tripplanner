/**
 * Unit and live PocketBase tests for bounded offline/pack text routes:
 * POST /api/tp/ask and POST /api/tp/journal/draft (ask_lib.js & ask_route_lib.js).
 */
import { describe, it, before, after } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import {
  hasPb,
  bootstrap,
  createDay,
  client as makeClient,
  errStatus,
} from "../support/index.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const askLib = require(join(root, "host/pb_hooks/routes/ask_lib.js"))
const askRoute = require(join(root, "host/pb_hooks/routes/ask_route_lib.js"))
const routes = require(join(root, "host/pb_hooks/routes/routes_lib.js"))

describe("ask_lib pure policy, sanitizer, budget gate, and deterministic STE fallbacks", () => {
  it("sanitizes public itinerary context and strips or flags every private category", () => {
    assert.deepEqual(askLib.findForbiddenFields(null), [])
    const dirty = {
      place_name: "  Halifax ",
      country: " Canada ",
      date: "2026-09-28T12:00:00Z",
      kind: "port",
      ashore_minutes: 360.8,
      weather_summary: "Cool 8-15 C Bearer secret123",
      question: "What cash and phrases do we need? eyJhbGciOiJIUzI1NiJ9.eyJ1IjoxfQ.sig123 AIzaSyFakeKey123456789012345",
      occasions: [
        { label: "Citadel Walk", start: "09:30", end: "11:30", kind: "excursion", wardrobe: "secret" },
        null,
      ],
      photo_count: 14,
      voice_count: 2,
      spend_summary: "45 CAD lunch",
      media: "raw",
      image: "data:image/png;base64,iVBOR",
      med_plans: ["atenolol"],
      medication: "daily",
      wardrobe: ["jacket"],
      neckline: "crew",
      api_key: "secret",
    }
    const flagged = askLib.findForbiddenFields(dirty)
    for (const k of ["media", "image", "med_plans", "medication", "wardrobe", "neckline", "api_key"]) {
      assert.equal(flagged.includes(k), true, `expected ${k} to be flagged`)
    }
    assert.equal(
      askLib.findForbiddenFields({ question: "data:audio/mp3;base64,AAAA" }).includes("base64_payload"),
      true
    )

    const clean = askLib.sanitizePublicContext(dirty)
    assert.equal(clean.place_name, "Halifax")
    assert.equal(clean.country, "Canada")
    assert.equal(clean.date, "2026-09-28")
    assert.equal(clean.ashore_minutes, 360)
    assert.equal(clean.photo_count, 14)
    assert.equal(clean.voice_count, 2)
    assert.equal(clean.occasions.length, 1)
    assert.equal("wardrobe" in clean.occasions[0], false)
    assert.doesNotMatch(clean.weather_summary, /secret123/)
    assert.doesNotMatch(clean.question, /AIzaSyFakeKey/)
    assert.doesNotMatch(clean.question, /eyJhbGci/)

    const defaults = askLib.sanitizePublicContext({ ashore_minutes: -5, photo_count: -1, occasions: "bad" })
    assert.equal(defaults.ashore_minutes, null)
    assert.equal(defaults.photo_count, 0)
    assert.deepEqual(defaults.occasions, [])
    assert.equal(askLib.redactInlineTokens(null), "")
    assert.equal(askLib.sanitizePublicContext(null).place_name, "")
    assert.deepEqual(askLib.sanitizePublicContext({ occasions: [{}] }).occasions, [])
    assert.equal(askLib.utcMonthKey(new Date("2026-03-05T00:00:00Z")), "2026-03")
    assert.match(askLib.utcMonthKey(), /^\d{4}-\d{2}$/)
  })

  it("enforces zero-overage monthly Gemini budget rules and UTC month reset", () => {
    const now = "2026-10-05T12:00:00Z"
    assert.equal(
      askLib.evaluateGeminiBudget(null, { allowPaidOverage: true, now }).reason,
      "paid_overage_forbidden"
    )
    assert.equal(
      askLib.evaluateGeminiBudget({ allowPaidOverage: true }, { now }).reason,
      "paid_overage_forbidden"
    )
    assert.equal(
      askLib.evaluateGeminiBudget({ month: "2026-10", rateLimited429: true }, { now }).reason,
      "quota_429_exhausted"
    )
    assert.equal(
      askLib.evaluateGeminiBudget({ month: "2026-10", requests: 10, tokens: 100 }, { now, lastStatus: 429 }).reason,
      "quota_429_exhausted"
    )
    assert.equal(
      askLib.evaluateGeminiBudget(
        { month: "2026-10", requests: 5, tokens: 100 },
        { now, monthlyRequestCap: 5 }
      ).reason,
      "monthly_request_cap_reached"
    )
    assert.equal(
      askLib.evaluateGeminiBudget(
        { month: "2026-10", requests: 1, tokens: 1999800 },
        { now, monthlyTokenCap: 2000000, estimatedTokens: 500 }
      ).reason,
      "monthly_token_cap_reached"
    )
    // Prior month resets automatically
    const reset = askLib.evaluateGeminiBudget(
      { month: "2026-09", requests: 1500, tokens: 2000000, rateLimited429: true },
      { now }
    )
    assert.equal(reset.ok, true)
    assert.equal(reset.requestsUsed, 0)
    assert.equal(reset.tokensUsed, 0)

    const updated = askLib.recordGeminiUsage(null, { now, tokens: 320 })
    assert.equal(updated.month, "2026-10")
    assert.equal(updated.requests, 1)
    assert.equal(updated.tokens, 320)
    assert.equal(updated.allowPaidOverage, false)
    const after429 = askLib.recordGeminiUsage(updated, { now, status: 429 })
    assert.equal(after429.rateLimited429, true)
  })

  it("produces grounded offline STE answers and journal drafts across port and moving days", () => {
    const cashAns = askLib.answerPortQuestionOffline(
      {
        place_name: "Halifax",
        country: "Canada",
        kind: "port",
        ashore_minutes: 300,
        question: "What cash, weather, and activities fit today?",
        occasions: [{ label: "Waterfront Lunch", start: "12:00" }],
      },
      [{ key: "berth", value: "Pier 21" }]
    )
    assert.match(cashAns, /Halifax/)
    assert.match(cashAns, /CAD/)
    assert.match(cashAns, /8 to 15 C|Cool/)
    assert.match(cashAns, /Pier 21/)

    const phraseAns = askLib.answerPortQuestionOffline({
      place_name: "Barcelona",
      country: "Spain",
      question: "How do we say thank you in the local language?",
    })
    assert.match(phraseAns, /Gracias|es/i)

    const movingAns = askLib.answerPortQuestionOffline({
      kind: "sea",
      date: "2026-09-30",
      question: "What is planned today?",
    })
    assert.match(movingAns, /transit|sea|conveyance|scheduled/i)

    const draft = askLib.draftJournalOffline(
      {
        date: "2026-09-28",
        place_name: "Halifax",
        country: "Canada",
        kind: "port",
        occasions: [{ label: "Citadel Walk", start: "09:30" }],
        photo_count: 8,
        voice_count: 1,
        spend_summary: "42 CAD",
      },
      [{ key: "berth", value: "Pier 21" }]
    )
    assert.match(draft, /2026-09-28/)
    assert.match(draft, /Halifax/)
    assert.match(draft, /Citadel Walk/)
    assert.match(draft, /8 photos/)
    assert.match(draft, /1 voice note/)
    assert.match(draft, /42 CAD/)

    const movingDraft = askLib.draftJournalOffline({
      date: "2026-09-30",
      kind: "sea",
      photo_count: 1,
      voice_count: 2,
    })
    assert.match(movingDraft, /2026-09-30/)
    assert.match(movingDraft, /1 photo\b/)
    assert.match(movingDraft, /2 voice notes/)

    // Exercise alias lookup ("Sydney" -> "Sydney NS"), fallback climate, weather_summary, and occasions fallback
    const aliasAns = askLib.answerPortQuestionOffline(
      {
        place_name: "Sydney",
        country: "UnknownCountry",
        weather_summary: "Sunny 18 C",
        occasions: [{ kind: "lunch" }],
        question: "What is scheduled?",
      },
      [null, { key: "note", value: null }, { key: "dock", value: { gate: "B" } }]
    )
    assert.match(aliasAns, /Sunny 18 C/)
    assert.match(aliasAns, /Scheduled occasions: lunch/)
    assert.match(aliasAns, /dock: \{"gate":"B"\}/)

    const fallbackClimateDraft = askLib.draftJournalOffline({
      place_name: "UnlistedTown",
      weather_summary: "Calm breeze",
      occasions: [{ kind: "walk" }],
    })
    assert.match(fallbackClimateDraft, /UnlistedTown/)
    assert.match(fallbackClimateDraft, /Calm breeze/)
  })
})

describe("ask_route_lib unit and live PocketBase endpoints", () => {
  const saved = {}
  before(() => {
    for (const k of ["BadRequestError", "ForbiddenError"]) saved[k] = globalThis[k]
    globalThis.BadRequestError = class BadRequestError extends Error {}
    globalThis.ForbiddenError = class ForbiddenError extends Error {}
  })
  after(() => {
    for (const k of Object.keys(saved)) globalThis[k] = saved[k]
  })

  it("validates authentication, forbidden private keys, and day scope membership in unit mode", () => {
    assert.throws(() => askRoute.postAsk({ auth: null }), /authentication required/)
    assert.throws(() => askRoute.postJournalDraft({ auth: null }), /authentication required/)
    assert.equal(routes.postAsk, askRoute.postAsk)
    assert.equal(routes.postJournalDraft, askRoute.postJournalDraft)

    const fakeApp = {
      findRecordById(col, id) {
        if (col === "days" && id === "d1") {
          return {
            id: "d1",
            get: (k) =>
              ({
                scope: "s1",
                place_name: "Motril",
                country: "Spain",
                date: "2026-10-08",
                kind: "port",
              })[k],
          }
        }
        if (col === "scopes" && id === "s1") {
          return { id: "s1", get: () => ["u1"] }
        }
        throw new Error("missing")
      },
      findRecordsByFilter(col) {
        if (col === "occasions") {
          return [{ get: (k) => ({ label: "Alhambra", start: "09:00", end: "15:00", kind: "excursion" })[k] }]
        }
        if (col === "facts") {
          return [{ get: (k) => ({ key: "shuttle", value: "Port bus every 20 min" })[k] }]
        }
        return []
      },
    }
    const ev = (authId, body) => ({
      app: fakeApp,
      auth: { id: authId, collection: () => ({ name: "users" }) },
      requestInfo: () => ({ body, headers: {} }),
      json: (status, payload) => ({ status, payload }),
    })

    assert.throws(() => askRoute.postAsk(ev("u1", { question: "Hi", photos: ["x"] })), /forbidden/i)
    assert.throws(() => askRoute.postAsk(ev("u1", {})), /question is required/)
    assert.throws(() => askRoute.postAsk(ev("outsider", { day: "d1", question: "Hi" })), /no such day/)
    assert.throws(() => askRoute.postAsk(ev("u1", { day: "missing", question: "Hi" })), /no such day/)
    assert.throws(() => askRoute.postJournalDraft(ev("u1", { med_plans: ["x"] })), /forbidden/i)
    assert.throws(() => askRoute.postJournalDraft(ev("u1", {})), /required/)

    const askRes = askRoute.postAsk(ev("u1", { day: "d1", question: "What cash should we bring?" }))
    assert.equal(askRes.status, 200)
    assert.equal(askRes.payload.source, "cached_facts")
    assert.match(askRes.payload.answer, /Motril/)
    assert.match(askRes.payload.answer, /EUR/)

    const draftRes = askRoute.postJournalDraft(ev("u1", { day: "d1", photo_count: 5 }))
    assert.equal(draftRes.status, 200)
    assert.equal(draftRes.payload.source, "cached_facts")
    assert.match(draftRes.payload.draft, /Motril/)
    assert.match(draftRes.payload.draft, /Alhambra/)
  })

  describe("live PocketBase POST /api/tp/ask and POST /api/tp/journal/draft", { skip: !hasPb }, () => {
    let ctx
    let day

    before(async () => {
      ctx = await bootstrap({
        prefix: "ask-live",
        users: ["owner"],
        owners: ["owner"],
        trip: true,
        sessions: true,
      })
      day = await createDay(ctx.admin, {
        scope: ctx.scope.id,
        created_by: ctx.users.owner.id,
        trip: ctx.trip.id,
        date: "2026-09-28",
        kind: "port",
        place_name: "Halifax",
        country: "Canada",
      })
    })

    it("serves grounded offline answers and journal drafts and rejects anonymous or private-media requests", async () => {
      await assert.rejects(
        () => makeClient().send("/api/tp/ask", { method: "POST", body: { question: "Hi" } }),
        (err) => errStatus(err) === 403
      )
      await assert.rejects(
        () =>
          ctx.sessions.owner.send("/api/tp/ask", {
            method: "POST",
            body: { day: day.id, question: "Hi", photos: ["raw.jpg"] },
          }),
        (err) => errStatus(err) === 400
      )

      const askOut = await ctx.sessions.owner.send("/api/tp/ask", {
        method: "POST",
        body: { day: day.id, question: "What currency and weather should we expect?" },
      })
      assert.equal(askOut.source, "cached_facts")
      assert.match(askOut.answer, /Halifax/)
      assert.match(askOut.answer, /CAD/)

      const draftOut = await ctx.sessions.owner.send("/api/tp/journal/draft", {
        method: "POST",
        body: { day: day.id, photo_count: 4, voice_count: 1 },
      })
      assert.equal(draftOut.source, "cached_facts")
      assert.match(draftOut.draft, /Halifax/)
      assert.match(draftOut.draft, /4 photos/)
    })
  })
})
