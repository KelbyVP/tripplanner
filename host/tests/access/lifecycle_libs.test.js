/**
 * The bodies TDD step 2.3 moved out of the wired halves (gap C9).
 *
 * WHY THIS FILE EXISTS
 * --------------------
 * Until step 2.3 these rules lived inside `artwork.pb.js`, `caption.pb.js`,
 * `denorm.pb.js` and `scopes.pb.js`. PocketBase runs a `.pb.js` in its own
 * JSVM, so `--experimental-test-coverage` never saw one line of them: the gate
 * printed 99.6% line coverage over a tree whose two busiest lifecycle rules and
 * whole request-half access kernel were measured at zero. They had live
 * integration tests, which is why they worked; what they had no coverage of was
 * the branch-by-branch kind the floor is supposed to guarantee.
 *
 * Moving them to libs only helps if a Node test LOADS the lib - an
 * include-listed file that nothing requires is simply absent from the coverage
 * report, not reported as zero. So this file requires all four and drives every
 * branch directly.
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

class ForbiddenError extends Error {
  constructor(msg) {
    super(msg)
    this.name = "ForbiddenError"
  }
}

globalThis.__hooks = hooksDir
globalThis.BadRequestError = BadRequestError
globalThis.ForbiddenError = ForbiddenError

const shared = require(join(hooksDir, "assets/asset_lifecycle_lib.js"))
const artwork = require(join(hooksDir, "assets/artwork_lifecycle_lib.js"))
const caption = require(join(hooksDir, "assets/caption_lifecycle_lib.js"))
const scope = require(join(hooksDir, "shared/scope_lib.js"))

/** A record fake: `get`/`set` over a plain bag, plus a settable `original()`. */
function rec(fields, original) {
  return {
    id: fields.id,
    get(name) {
      return fields[name]
    },
    set(name, value) {
      fields[name] = value
    },
    original() {
      if (original === "throw") throw new Error("no previous")
      return original || null
    },
    fields: fields,
  }
}

// ---------------------------------------------------------------- shared ----

describe("asset_lifecycle_lib.originalOf", () => {
  it("returns the previous row when the record has one (expected)", () => {
    const prev = rec({ status: "queued" })
    assert.equal(shared.originalOf(rec({}, prev)), prev)
  })

  it("returns null when original() raises (error)", () => {
    assert.equal(shared.originalOf(rec({}, "throw")), null)
  })
})

describe("asset_lifecycle_lib.fail", () => {
  it("re-raises a PocketBase ApiError untouched (boundary)", () => {
    const api = { value: "already an ApiError" }
    assert.throws(
      () => shared.fail("x: ", api),
      (err) => err === api
    )
  })

  it("wraps anything else as a BadRequestError naming the stage (error)", () => {
    assert.throws(
      () => shared.fail("artwork create: ", new Error("boom")),
      (err) =>
        err instanceof BadRequestError && /artwork create: Error: boom/.test(err.message)
    )
  })
})

const ladderLib = {
  nextStatusAllowed(from, to) {
    return from === "queued" && to === "generating"
  },
}

describe("asset_lifecycle_lib.assertStatusLadder", () => {
  it("allows a move the asset's ladder allows (expected)", () => {
    shared.assertStatusLadder(ladderLib, "queued", "generating")
  })

  it("rejects a move it does not (error)", () => {
    assert.throws(
      () => shared.assertStatusLadder(ladderLib, "queued", "published"),
      /illegal status transition queued -> published/
    )
  })

  it("does not judge a create, a no-op or a blank status (boundary)", () => {
    shared.assertStatusLadder(ladderLib, "", "generating")
    shared.assertStatusLadder(ladderLib, "queued", "")
    shared.assertStatusLadder(ladderLib, "queued", "queued")
  })
})

const provLib = {
  PROVENANCE_FIELDS: ["provider_id", "model_id"],
  provenanceComplete(row) {
    const missing = ["provider_id", "model_id"].filter((f) => !row[f])
    return { ok: missing.length === 0, missing: missing }
  },
}

describe("asset_lifecycle_lib.assertProvenanceComplete", () => {
  it("passes a row carrying every declared field (expected)", () => {
    shared.assertProvenanceComplete(
      provLib,
      rec({ provider_id: "comfy", model_id: "sdxl" })
    )
  })

  it("names the missing fields (error)", () => {
    assert.throws(
      () => shared.assertProvenanceComplete(provLib, rec({ provider_id: "comfy" })),
      /provenance incomplete: model_id/
    )
  })
})

describe("asset_lifecycle_lib.assertProvenanceFrozen", () => {
  it("lets a provenance edit through before approval (expected)", () => {
    shared.assertProvenanceFrozen(
      provLib,
      rec({ provider_id: "a" }),
      rec({ provider_id: "b" }),
      "review"
    )
  })

  it("refuses an edit once approved, and once published (error)", () => {
    for (const from of ["approved", "published"]) {
      assert.throws(
        () =>
          shared.assertProvenanceFrozen(
            provLib,
            rec({ provider_id: "a", model_id: "m" }),
            rec({ provider_id: "b", model_id: "m" }),
            from
          ),
        /cannot edit provenance after approved/
      )
    }
  })

  it("allows an approved update that changes nothing frozen (edge)", () => {
    shared.assertProvenanceFrozen(
      provLib,
      rec({ provider_id: "a", model_id: "m" }),
      rec({ provider_id: "a", model_id: "m" }),
      "approved"
    )
  })

  it("cannot judge a freeze with no previous row (boundary)", () => {
    shared.assertProvenanceFrozen(provLib, null, rec({ provider_id: "b" }), "approved")
  })
})

// --------------------------------------------------------------- artwork ----

const promptLib = require(join(hooksDir, "assets/artwork_prompt_lib.js"))

function artworkApp(rows) {
  return {
    findRecordById(collection, id) {
      const row = (rows || {})[collection + "/" + id]
      if (!row) throw new Error("not found")
      return row
    },
  }
}

describe("artwork_lifecycle_lib.stampCreate", () => {
  it("fills the key, prompt, seed and status for a days postcard (expected)", () => {
    const day = rec({
      id: "day3",
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-28",
      trip: "trip1",
    })
    day.collection = () => ({ name: "days" })
    const e = {
      app: artworkApp({
        "days/day3": day,
        "trips/trip1": rec({ id: "trip1", start: "2026-09-26" }),
      }),
      record: rec({
        subject_collection: "days",
        subject_id: "day3",
        role: "postcard",
      }),
    }
    artwork.stampCreate(e)
    assert.equal(e.record.fields.subject_key, "days:canada/halifax")
    assert.equal(e.record.fields.status, "requested")
    assert.ok(e.record.fields.prompt)
    assert.equal(typeof e.record.fields.seed, "number")
    // Worker-only fields are blanked, so a create cannot post its own render.
    for (const f of promptLib.WORKER_ONLY_FIELDS) {
      assert.equal(
        e.record.fields[f],
        f === "width" || f === "height" ? 0 : "",
        f + " was not blanked"
      )
    }
  })

  it("keys an occasion off its content and merges its parent day (expected)", () => {
    // The occasions arm used to be a branch on the collection name inside the
    // hook. It is ARTWORK_OF data now (invariant I3): the parent merge, the
    // clock-derived time of day and the place phrase are all catalog slots.
    const day = rec({
      id: "day3",
      place_name: "Halifax",
      country: "Canada",
      date: "2026-09-28",
      trip: "trip1",
    })
    day.collection = () => ({ name: "days" })
    const occasion = rec({
      id: "occ1",
      day: "day3",
      label: "Old Town walk",
      start: "10:00",
      exposure: "outdoor",
      dress_code: "walking shoes",
    })
    occasion.collection = () => ({ name: "occasions" })
    const e = {
      app: artworkApp({
        "occasions/occ1": occasion,
        "days/day3": day,
        "trips/trip1": rec({ id: "trip1", start: "2026-09-26" }),
      }),
      record: rec({
        subject_collection: "occasions",
        subject_id: "occ1",
        role: "postcard",
      }),
    }
    artwork.stampCreate(e)
    // date comes off the parent day, start and label off the occasion
    // (TDD step 2.7). No record id anywhere in the key.
    assert.equal(
      e.record.fields.subject_key,
      "occasions:2026-09-28/10-00/old-town-walk"
    )
    assert.match(e.record.fields.prompt, /Old Town walk/)
  })

  it("400s when the named subject row does not exist (error)", () => {
    const e = {
      app: artworkApp({}),
      record: rec({
        subject_collection: "days",
        subject_id: "ghost",
        role: "postcard",
      }),
    }
    assert.throws(
      () => artwork.stampCreate(e),
      /subject not found: days\/ghost/
    )
  })

  it("tolerates a subject whose trip row is gone (boundary)", () => {
    const day = rec({
      id: "day3",
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-28",
      trip: "ghost",
    })
    day.collection = () => ({ name: "days" })
    const e = {
      app: artworkApp({ "days/day3": day }),
      record: rec({
        subject_collection: "days",
        subject_id: "day3",
        role: "postcard",
      }),
    }
    artwork.stampCreate(e)
    assert.equal(e.record.fields.subject_key, "days:canada/halifax")
  })

  it("400s when the catalog names a style the pack does not hold (error)", () => {
    // A curated pack that lost the style a catalog row names is a curation
    // error. Failing here beats stamping a row with an empty prompt that a
    // reviewer would then have to recognise as empty.
    const pack = require(join(hooksDir, "artwork_style_pack.js"))
    const day = rec({
      id: "day3",
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-28",
      trip: "trip1",
    })
    day.collection = () => ({ name: "days" })
    const name = require(join(hooksDir, "catalog.js")).ARTWORK_OF.days.style
    const saved = pack.styles[name]
    delete pack.styles[name]
    try {
      assert.throws(
        () =>
          artwork.stampCreate({
            app: artworkApp({ "days/day3": day }),
            record: rec({
              subject_collection: "days",
              subject_id: "day3",
              role: "postcard",
            }),
          }),
        new RegExp("artwork create: unknown style " + name)
      )
    } finally {
      pack.styles[name] = saved
    }
  })

  it("400s on a subject collection no catalog row names (error)", () => {
    const e = {
      app: artworkApp({}),
      record: rec({
        subject_collection: "places",
        subject_id: "p1",
        role: "postcard",
      }),
    }
    assert.throws(() => artwork.stampCreate(e), /artwork create:/)
  })
})

describe("artwork_lifecycle_lib.assertUpdate", () => {
  function update(from, to, extra) {
    const previous = from ? rec(Object.assign({ status: from }, extra || {})) : null
    return {
      record: rec(Object.assign({ status: to }, extra || {}), previous),
    }
  }

  it("rejects a status move off the ladder (error)", () => {
    assert.throws(
      () => artwork.assertUpdate(update("requested", "published")),
      /illegal status transition/
    )
  })

  it("refuses a review or approve with no image (error)", () => {
    for (const to of ["review", "approved"]) {
      assert.throws(
        () => artwork.assertUpdate(update("generating", to)),
        /image is empty/
      )
    }
  })

  it("refuses an approve whose provenance is short (error)", () => {
    const e = update("review", "approved", { image: "a.png" })
    assert.throws(() => artwork.assertUpdate(e), /provenance incomplete/)
  })

  it("refuses a second worker's claim on a live lease (error)", () => {
    const previous = rec({
      status: "generating",
      lease_token: "worker-a",
      lease_expires: new Date(Date.now() + 600000).toISOString(),
    })
    assert.throws(
      () =>
        artwork.assertUpdate({
          record: rec(
            { status: "generating", lease_token: "worker-b", image: "a.png" },
            previous
          ),
        }),
      /lease held/
    )
  })

  it("lets the lease holder re-claim its own row (expected)", () => {
    const previous = rec({
      status: "generating",
      lease_token: "worker-a",
      lease_expires: new Date(Date.now() + 600000).toISOString(),
    })
    artwork.assertUpdate({
      record: rec(
        { status: "generating", lease_token: "worker-a", image: "a.png" },
        previous
      ),
    })
  })

  it("refuses an edit to a subject identity field (error)", () => {
    const previous = rec({ status: "requested", subject_id: "day3" })
    const e = {
      record: rec({ status: "requested", subject_id: "day4" }, previous),
    }
    assert.throws(() => artwork.assertUpdate(e), /cannot edit subject_id after create/)
  })

  it("passes an update whose original() cannot be read (boundary)", () => {
    artwork.assertUpdate({ record: rec({ status: "requested" }, "throw") })
  })

  it("judges nothing but the image when there is no previous row (boundary)", () => {
    // No `original()` means no ladder to judge, no identity to compare and no
    // freeze to enforce. The image rule is not one of those: it reads only the
    // incoming status, so an approve with no previous row still needs one.
    artwork.assertUpdate({ record: rec({ status: "generating" }, null) })
    assert.throws(
      () => artwork.assertUpdate({ record: rec({ status: "approved" }, null) }),
      /image is empty/
    )
  })

  it("does not check a lease on a status that is not generating (edge)", () => {
    const previous = rec({
      status: "generating",
      lease_token: "worker-a",
      lease_expires: new Date(Date.now() + 600000).toISOString(),
    })
    artwork.assertUpdate({
      record: rec({ status: "failed", lease_token: "worker-b" }, previous),
    })
  })

  it("approves a row whose provenance is complete (expected)", () => {
    const complete = { image: "a.png" }
    for (const f of promptLib.PROVENANCE_FIELDS) complete[f] = "x"
    complete.seed = 7
    const previous = rec(Object.assign({ status: "review" }, complete))
    artwork.assertUpdate({
      record: rec(Object.assign({ status: "approved" }, complete), previous),
    })
  })
})

describe("artwork_lifecycle_lib.stampCreate carries the request's own fields", () => {
  function halifaxApp() {
    const day = rec({
      id: "day3",
      place_name: "Halifax",
      country: "Canada",
      kind: "port",
      date: "2026-09-28",
      trip: "trip1",
    })
    day.collection = () => ({ name: "days" })
    return artworkApp({
      "days/day3": day,
      "trips/trip1": rec({ id: "trip1", start: "2026-09-26" }),
    })
  }

  it("keeps a retry's attempt number and re-seeds from it (edge)", () => {
    const first = rec({
      subject_collection: "days",
      subject_id: "day3",
      role: "postcard",
    })
    artwork.stampCreate({ app: halifaxApp(), record: first })
    const retry = rec({
      subject_collection: "days",
      subject_id: "day3",
      role: "postcard",
      attempt: 3,
    })
    artwork.stampCreate({ app: halifaxApp(), record: retry })
    assert.equal(first.fields.attempt, 1)
    assert.equal(retry.fields.attempt, 3)
    // A different attempt is a different render of the same subject.
    assert.equal(retry.fields.subject_key, first.fields.subject_key)
    assert.notEqual(retry.fields.seed, first.fields.seed)
  })

  it("takes a curator's prompt override as the prompt source (edge)", () => {
    const record = rec({
      subject_collection: "days",
      subject_id: "day3",
      role: "postcard",
      prompt_override: "A grey harbour morning in watercolour, wide paper margin.",
    })
    artwork.stampCreate({ app: halifaxApp(), record: record })
    assert.equal(record.fields.prompt_source, "override")
    assert.match(record.fields.prompt, /grey harbour morning/)
  })

  it("stamps nothing but the blanks when no subject is named (boundary)", () => {
    // A create with no subject_id cannot look anything up. It must still fail
    // through fillArtworkCreate's own validation rather than a lookup raise.
    assert.throws(
      () =>
        artwork.stampCreate({
          app: halifaxApp(),
          record: rec({ subject_collection: "days", role: "postcard" }),
        }),
      /artwork create: /
    )
  })
})

// --------------------------------------------------------------- caption ----

/**
 * A live-shaped app for one Escape port day: the day, one sibling, one
 * occasion and the trip - exactly the four reads CAPTION_OF.days.sources makes
 * (Brief 09 K23).
 */
function captionDayApp() {
  const day = rec({
    id: "day3",
    date: "2026-09-28",
    kind: "port",
    place_name: "Halifax",
    country: "Canada",
    currency: "CAD",
    segment_time_offset_min: 0,
    trip: "trip1",
  })
  day.collection = () => ({ name: "days" })
  const sibling = rec({
    id: "day4",
    date: "2026-09-29",
    kind: "sea",
    place_name: "",
    country: "",
    currency: "",
    trip: "trip1",
  })
  sibling.collection = () => ({ name: "days" })
  const breakfast = rec({
    id: "occ1",
    label: "Breakfast",
    kind: "other",
    start: "07:30",
    day: "day3",
  })
  breakfast.collection = () => ({ name: "occasions" })
  return {
    findRecordById(collection, id) {
      if (collection === "trips" && id === "trip1") {
        return rec({ id: "trip1", start: "2026-09-26" })
      }
      if (collection === "days" && id === "day3") return day
      throw new Error("not found")
    },
    findAllRecords(collection) {
      if (collection === "days") return [day, sibling]
      if (collection === "occasions") return [breakfast]
      return []
    },
  }
}

describe("caption_lifecycle_lib.stampCreate", () => {
  it("fills the key, prompt, facts envelope and status for a day (expected)", () => {
    const record = rec({
      subject_collection: "days",
      subject_id: "day3",
      role: "hero",
    })
    caption.stampCreate({ app: captionDayApp(), record: record })
    assert.equal(record.fields.subject_key, "days:2026-09-28")
    assert.equal(record.fields.trip, "trip1")
    assert.equal(record.fields.status, "requested")
    assert.ok(record.fields.prompt)
    assert.ok(record.fields.facts_hash)
    // The envelope is what the after-success engine would have built (K23).
    const facts = JSON.parse(record.fields.facts_json)
    assert.equal(facts.days_in_trip, 2)
    assert.equal(facts.occasions.length, 1)
  })

  it("takes a curator's override as the finished text (edge)", () => {
    const record = rec({
      subject_collection: "days",
      subject_id: "day3",
      role: "hero",
      prompt_override: "We sat on the rail.",
    })
    caption.stampCreate({ app: captionDayApp(), record: record })
    assert.equal(record.fields.prompt_source, "override")
    assert.ok(record.fields.text)
    assert.equal(record.fields.text_raw, record.fields.prompt)
    // An override is a human's sentence, so it lands approved, not requested.
    assert.equal(record.fields.status, "approved")
  })

  it("holds an override for review when the request said hold (edge)", () => {
    const record = rec({
      subject_collection: "days",
      subject_id: "day3",
      role: "hero",
      review_note: "hold",
      prompt_override: "We sat on the rail.",
    })
    caption.stampCreate({ app: captionDayApp(), record: record })
    assert.equal(record.fields.status, "review")
  })

  it("400s and names the reason when the fill rejects the request (error)", () => {
    assert.throws(
      () =>
        caption.stampCreate({
          app: captionDayApp(),
          record: rec({
            subject_collection: "days",
            subject_id: "day3",
            role: "not-a-role",
          }),
        }),
      /caption create: /
    )
  })

  it("400s on a subject collection outside CAPTION_OF (error)", () => {
    assert.throws(
      () =>
        caption.stampCreate({
          app: artworkApp({}),
          record: rec({ subject_collection: "places", subject_id: "p1" }),
        }),
      /subject_collection is not a key of CAPTION_OF/
    )
  })

  it("400s on an empty subject_id (error)", () => {
    assert.throws(
      () =>
        caption.stampCreate({
          app: artworkApp({}),
          record: rec({ subject_collection: "days", subject_id: "" }),
        }),
      /subject_id is empty/
    )
  })

  it("400s when the subject row is gone (error)", () => {
    assert.throws(
      () =>
        caption.stampCreate({
          app: artworkApp({}),
          record: rec({ subject_collection: "days", subject_id: "ghost" }),
        }),
      /caption create: subject not found/
    )
  })

  it("400s on a day with no trip (error)", () => {
    const day = rec({ id: "day3", date: "2026-09-28", kind: "port" })
    day.collection = () => ({ name: "days" })
    assert.throws(
      () =>
        caption.stampCreate({
          app: artworkApp({ "days/day3": day }),
          record: rec({ subject_collection: "days", subject_id: "day3" }),
        }),
      /trip is required/
    )
  })
})

describe("caption_lifecycle_lib.assertUpdate", () => {
  it("rejects a status move off the ladder (error)", () => {
    const previous = rec({ status: "requested" })
    assert.throws(
      () => caption.assertUpdate({ record: rec({ status: "published" }, previous) }),
      /illegal status transition/
    )
  })

  it("refuses an approve with no text once provenance is complete (error)", () => {
    const provenance = {}
    const captionLib = require(join(hooksDir, "assets/caption_lib.js"))
    for (const f of captionLib.PROVENANCE_FIELDS) provenance[f] = "x"
    const previous = rec(Object.assign({ status: "review" }, provenance))
    assert.throws(
      () =>
        caption.assertUpdate({
          record: rec(Object.assign({ status: "approved", text: "" }, provenance), previous),
        }),
      /text is empty/
    )
  })

  it("refuses a prompt edit while generating when the facts did not move (error)", () => {
    const previous = rec({
      status: "generating",
      prompt: "old",
      facts_hash: "h1",
    })
    assert.throws(
      () =>
        caption.assertUpdate({
          record: rec(
            { status: "generating", prompt: "new", facts_hash: "h1" },
            previous
          ),
        }),
      /cannot edit prompt while generating/
    )
  })

  it("allows a prompt edit while generating when the facts moved with it (expected)", () => {
    const previous = rec({
      status: "generating",
      prompt: "old",
      facts_hash: "h1",
    })
    caption.assertUpdate({
      record: rec({ status: "generating", prompt: "new", facts_hash: "h2" }, previous),
    })
  })
})

// ------------------------------------------------- scope_lib request half ----

function requestEvent(opts) {
  return {
    app: opts.app || {
      findRecordById() {
        throw new Error("not found")
      },
    },
    auth: opts.auth,
    collection: { name: opts.collection || "memories" },
    record: opts.record,
    hasSuperuserAuth: () => Boolean(opts.superuser),
  }
}

describe("scope_lib.applyCreateRequest", () => {
  it("stamps created_by from the caller and admits a member (expected)", () => {
    const record = rec({ id: "m1", scope: "scopeA" })
    const e = requestEvent({
      auth: { id: "u1" },
      record: record,
      app: {
        findRecordById(collection, id) {
          if (collection === "scopes" && id === "scopeA") {
            return rec({ id: "scopeA", members: ["u1"] })
          }
          throw new Error("not found")
        },
        findCollectionByNameOrId() {
          return { fields: [] }
        },
      },
    })
    scope.applyCreateRequest(e)
    assert.equal(record.fields.created_by, "u1")
  })

  it("makes a superuser name a real author (error)", () => {
    assert.throws(
      () =>
        scope.applyCreateRequest(
          requestEvent({ superuser: true, record: rec({ scope: "scopeA" }) })
        ),
      /created_by is required and must be a users id/
    )
  })

  it("accepts a superuser create that names one (expected)", () => {
    scope.applyCreateRequest(
      requestEvent({
        superuser: true,
        record: rec({ scope: "scopeA", created_by: "u1" }),
      })
    )
  })

  it("refuses an unauthenticated create (error)", () => {
    assert.throws(
      () => scope.applyCreateRequest(requestEvent({ record: rec({}) })),
      /authentication required/
    )
  })

  it("leaves a create that names no scope to the model hook (expected)", () => {
    // Phase 1's exit: no *Request hook enforces scope. applyCreateScope, on the
    // MODEL hook, throws "scope is required", and that one fires for an
    // app.save() too - so a copy here was a second author of one refusal and
    // was scope enforcement in the place the phase exits by not doing it.
    const e = requestEvent({
      auth: { id: "u1" },
      record: rec({}),
      app: {
        findCollectionByNameOrId() {
          return { fields: [] }
        },
      },
    })
    assert.doesNotThrow(() => scope.applyCreateRequest(e))
    assert.throws(
      () => scope.applyCreateScope(e.app, "expenses", e.record),
      /scope is required/
    )
  })

  it("refuses a scope the caller is not a member of (error)", () => {
    assert.throws(
      () =>
        scope.applyCreateRequest(
          requestEvent({
            auth: { id: "u9" },
            record: rec({ scope: "scopeA" }),
            app: {
              findRecordById() {
                return rec({ id: "scopeA", members: ["u1"] })
              },
              findCollectionByNameOrId() {
                return { fields: [] }
              },
            },
          })
        ),
      /not a member of the requested scope/
    )
  })
})

describe("scope_lib.applyUpdateRequest", () => {
  it("lets a superuser through with no auth id (expected)", () => {
    scope.applyUpdateRequest(requestEvent({ superuser: true, record: rec({}) }))
  })

  it("lets an authenticated caller through (expected)", () => {
    scope.applyUpdateRequest(requestEvent({ auth: { id: "u1" }, record: rec({}) }))
  })

  it("refuses an unauthenticated update (error)", () => {
    assert.throws(
      () => scope.applyUpdateRequest(requestEvent({ record: rec({}) })),
      /authentication required/
    )
  })
})

describe("scope_lib.applyScopeCreateRequest", () => {
  it("adds the creator to all three sets (expected)", () => {
    const record = rec({ owners: [], editors: [], members: [] })
    scope.applyScopeCreateRequest(requestEvent({ auth: { id: "u1" }, record: record }))
    assert.deepEqual(record.fields.owners, ["u1"])
    assert.deepEqual(record.fields.editors, ["u1"])
    assert.deepEqual(record.fields.members, ["u1"])
  })

  it("refuses an unauthenticated scope create (error)", () => {
    assert.throws(
      () =>
        scope.applyScopeCreateRequest(
          requestEvent({ record: rec({ owners: [], editors: [], members: [] }) })
        ),
      /authentication required to create a scope/
    )
  })

  it("makes a superuser name owners explicitly (error)", () => {
    assert.throws(
      () =>
        scope.applyScopeCreateRequest(
          requestEvent({
            superuser: true,
            record: rec({ owners: [], editors: [], members: [] }),
          })
        ),
      /a scope requires at least one owner/
    )
  })

  it("keeps a superuser create that names the whole chain (expected)", () => {
    const record = rec({ owners: ["u1"], editors: ["u1"], members: ["u1"] })
    scope.applyScopeCreateRequest(requestEvent({ superuser: true, record: record }))
    assert.deepEqual(record.fields.owners, ["u1"])
  })
})

describe("scope_lib.applyScopeUpdateRequest", () => {
  it("rewrites the three sets from the resolved lists (expected)", () => {
    const record = rec({ id: "scopeA" })
    const stored = rec({ owners: ["u1"], editors: ["u1"], members: ["u1", "u2"] })
    scope.applyScopeUpdateRequest({
      app: {
        findRecordById() {
          return stored
        },
      },
      record: record,
    })
    assert.deepEqual(record.fields.members, ["u1", "u2"])
  })

  it("400s when the scope row is gone (error)", () => {
    assert.throws(
      () =>
        scope.applyScopeUpdateRequest({
          app: {
            findRecordById() {
              throw new Error("gone")
            },
          },
          record: rec({ id: "ghost" }),
        }),
      /scope not found/
    )
  })
})

describe("scope_lib.membersToRecompute", () => {
  it("unions the current members with the previous ones (expected)", () => {
    const record = rec({ members: ["u1", "u2"] }, rec({ members: ["u2", "u3"] }))
    assert.deepEqual(scope.membersToRecompute(record), ["u1", "u2", "u2", "u3"])
  })

  it("fails closed when the previous version cannot be read (error)", () => {
    // A stale peer set is worse than a 400, so previousMembers raises rather
    // than quietly recomputing over the current members alone - a removed
    // member would keep seeing their old peers.
    const record = rec({ members: ["u1"] }, "throw")
    assert.throws(
      () => scope.membersToRecompute(record),
      /cannot recompute peer visibility/
    )
  })
})
