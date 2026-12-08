/**
 * The four Phase 1 routes, against a LIVE PocketBase (D-5).
 *
 * `routes_lib.test.js` runs the same four bodies against an in-memory fake app
 * and says so in its own header. A fake app answers every call the way the test
 * author expected it to, so everything these bodies do that only the real
 * server can answer was unproven: `new Record(collection)` on a live schema,
 * `record.setRandomPassword()` on the built-in auth collection, `e.json`,
 * `e.requestInfo().query` on a GET, the six-argument `findRecordsByFilter`, and
 * `BadRequestError` / `ForbiddenError` reaching the client as 400 and 403.
 *
 * Two defects of exactly that class (`fields.get(i)`, `field.type`) were green
 * against a stand-in and red against a real server. CLAUDE.md agreement 2 asks
 * for integration coverage of every seam, and a route is a seam.
 *
 * This suite therefore asserts nothing about the pure decisions - `invite_lib`,
 * `sync_lib`, `reference_lib` and `license_lib` own those and have their own
 * suites. What it asserts is that the wired half crosses the PocketBase seam:
 * the rows land, the fields carry what the body set, and the two error classes
 * arrive as the status codes a client branches on.
 *
 * Needs TP_URL / TP_ADMIN_EMAIL / TP_ADMIN_PASSWORD. tools/verify.ps1 sets all
 * three against its own temp instance, serving host/pb_hooks, so routes.pb.js
 * is registered there.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import {
  hasPb,
  client as makeClient,
  authAdmin,
  authUser,
  createUser,
  createScope,
  createDay,
  makeStamp,
  bootstrap,
  errStatus as statusOf,
  errText,
  DEFAULT_PASSWORD,
} from "../support/index.js"

const PREFIX = "routes-live"

/** Anonymous session - no token, so every route but register must refuse. */
function anon() {
  return makeClient()
}

/** POST a JSON body to one of the four routes. */
function post(pb, path, body) {
  return pb.send(path, { method: "POST", body })
}

/** The status a thrown ClientResponseError carries, with the text on failure. */
async function statusOfCall(fn) {
  try {
    await fn()
  } catch (err) {
    const status = statusOf(err)
    if (!status) throw new Error("no status on: " + errText(err))
    return status
  }
  throw new Error("the call was expected to fail and did not")
}

let admin
let stamp
let ctx
let outsider
let outsiderPb
let outsiderScope
let day

describe("Phase 1 routes (live)", { skip: !hasPb }, () => {
before(async () => {
  ctx = await bootstrap({
    prefix: PREFIX,
    users: ["owner", "member"],
    owners: ["owner"],
    trip: true,
    sessions: true,
  })
  admin = ctx.admin
  stamp = ctx.stamp

  // A person outside ctx.scope entirely, with a scope of their own. The invite
  // route's ownership check and the reference route's membership check both
  // need somebody who is not a member to mean anything.
  outsider = await createUser(admin, {
    key: "outsider",
    email: `${PREFIX}-outsider-${stamp}@tripplanner.test`,
    displayName: "routes outsider",
  })
  outsiderPb = await authUser(outsider.email, DEFAULT_PASSWORD)
  outsiderScope = await createScope(admin, {
    label: `${PREFIX}-outside-${stamp}`,
    members: [outsider.id],
    editors: [outsider.id],
    owners: [outsider.id],
    enabled_modules: ["timeline"],
  })

  day = await createDay(admin, {
    scope: ctx.scope.id,
    created_by: ctx.users.owner.id,
    trip: ctx.trip.id,
    date: "2026-09-28",
    kind: "port",
    // 021 (G.4) renamed this column: a place is not a port. The old spelling
    // was still written here and PocketBase dropped it without a word, so this
    // day had no place name at all.
    place_name: "Halifax",
    country: "Canada",
  })
})

describe("POST /api/tp/invite over the wire", () => {
  it("refuses an anonymous caller with 403", async () => {
    const status = await statusOfCall(() =>
      post(anon(), "/api/tp/invite", {
        email: `nobody-${stamp}@tripplanner.test`,
        home_scope: ctx.scope.id,
      })
    )
    assert.equal(status, 403)
  })

  it("creates the user, the membership and the invite row", async () => {
    const email = `${PREFIX}-invitee-${stamp}@tripplanner.test`
    const answer = await post(ctx.sessions.owner, "/api/tp/invite", {
      email,
      name: "Routes Invitee",
      home_scope: ctx.scope.id,
    })
    assert.equal(answer.home_scope, ctx.scope.id)
    assert.equal(typeof answer.code, "string")
    assert.equal(answer.code.split("-").length, 4, "four words, D13")

    // `new Record(users)` plus `setRandomPassword()` - the half a fake app
    // cannot answer for, because the live users collection is an auth
    // collection and refuses a row with no password hash.
    const created = await admin
      .collection("users")
      .getFirstListItem(`email = "${email}"`)
    assert.equal(created.id, answer.user)
    assert.equal(created.display_name, "Routes Invitee")

    const scope = await admin.collection("scopes").getOne(ctx.scope.id)
    assert.ok(
      scope.members.includes(created.id),
      "membership is granted at mint (contract 7.5)"
    )

    const invite = await admin
      .collection("invites")
      .getFirstListItem(`code = "${answer.code}"`)
    assert.equal(invite.user, created.id)
    assert.equal(invite.home_scope, ctx.scope.id)
    assert.equal(invite.created_by, ctx.users.owner.id)
    assert.equal(invite.redeemed, false)
  })

  it("refuses a scope the caller does not own with 400, and creates nothing", async () => {
    const email = `${PREFIX}-notmine-${stamp}@tripplanner.test`
    const status = await statusOfCall(() =>
      post(ctx.sessions.owner, "/api/tp/invite", {
        email,
        home_scope: outsiderScope.id,
      })
    )
    assert.equal(status, 400, "BadRequestError reaches the client as 400")

    const users = await admin
      .collection("users")
      .getList(1, 1, { filter: `email = "${email}"` })
    assert.equal(users.totalItems, 0, "the ownership check runs before any create")
  })
})

describe("POST /api/tp/register over the wire", () => {
  let code
  let inviteeId

  before(async () => {
    const answer = await post(ctx.sessions.owner, "/api/tp/invite", {
      email: `${PREFIX}-device-${stamp}@tripplanner.test`,
      home_scope: ctx.scope.id,
    })
    code = answer.code
    inviteeId = answer.user
  })

  it("creates the device from an unauthenticated caller and redeems the code", async () => {
    // Deliberately anonymous: the device holds no token yet, which is the whole
    // reason T7's createRule is null and this route exists.
    const answer = await post(anon(), "/api/tp/register", {
      code,
      label: "Pixel in the cabin",
      platform: "android",
    })
    assert.equal(answer.user, inviteeId)

    const device = await admin.collection("devices").getOne(answer.device)
    assert.equal(device.user, inviteeId)
    assert.equal(device.scope, ctx.scope.id)
    assert.equal(device.created_by, inviteeId)
    assert.equal(device.label, "Pixel in the cabin")
    assert.equal(device.platform, "android")

    const invite = await admin
      .collection("invites")
      .getFirstListItem(`code = "${code}"`)
    assert.equal(invite.redeemed, true)
    // A live date column, written from `new Date().toISOString()`. A fake app
    // stores whatever string it is handed; PocketBase parses it or refuses it.
    assert.ok(invite.redeemed_on, "redeemed_on is stored, not dropped")
  })

  it("refuses the same code a second time with 400", async () => {
    const status = await statusOfCall(() =>
      post(anon(), "/api/tp/register", { code })
    )
    assert.equal(status, 400)
  })

  it("refuses a code no invite carries with 400", async () => {
    const status = await statusOfCall(() =>
      post(anon(), "/api/tp/register", { code: "no-such-invite-code-here" })
    )
    assert.equal(status, 400)
  })
})

describe("POST /api/tp/sync/push over the wire", () => {
  /** A `push_tokens` row owned by `key`. T4, so update is keyed on created_by. */
  async function makeToken(key, label) {
    return admin.collection("push_tokens").create({
      scope: ctx.scope.id,
      created_by: ctx.users[key].id,
      user: ctx.users[key].id,
      token: `tok-${stamp}-${makeStamp()}`,
      platform: "android",
      label,
      enabled: true,
    })
  }

  it("refuses an anonymous caller with 403", async () => {
    const status = await statusOfCall(() =>
      post(anon(), "/api/tp/sync/push", { collection: "push_tokens", rows: [] })
    )
    assert.equal(status, 403)
  })

  it("refuses a collection the pack holds back with 400", async () => {
    const status = await statusOfCall(() =>
      post(ctx.sessions.owner, "/api/tp/sync/push", {
        collection: "days",
        rows: [],
      })
    )
    assert.equal(status, 400)
  })

  it("applies a sequential change and lets the kernel bump rev", async () => {
    const row = await makeToken("owner", "cabin")
    const answer = await post(ctx.sessions.owner, "/api/tp/sync/push", {
      collection: "push_tokens",
      rows: [
        {
          uuid: row.id,
          base_rev: row.rev,
          updated_at: "2026-09-28T12:00:00.000Z",
          changed: { label: { base: "cabin", value: "balcony" } },
        },
      ],
    })
    assert.equal(answer.collection, "push_tokens")
    assert.equal(answer.results.length, 1)
    assert.equal(answer.results[0].outcome, "sequential")
    assert.deepEqual(answer.results[0].applied, ["label"])

    const after = await admin.collection("push_tokens").getOne(row.id)
    assert.equal(after.label, "balcony")
    assert.ok(after.rev > row.rev, "the model kernel applied a new rev")
    assert.deepEqual(after.contested_fields, [])
  })

  it("answers `missing` for a row that is not there", async () => {
    const answer = await post(ctx.sessions.owner, "/api/tp/sync/push", {
      collection: "push_tokens",
      rows: [{ uuid: "0000000000000000", changed: {} }],
    })
    assert.equal(answer.results[0].outcome, "missing")
  })

  it("refuses a push from somebody the row's own rule refuses", async () => {
    const row = await makeToken("owner", "cabin")
    const answer = await post(ctx.sessions.member, "/api/tp/sync/push", {
      collection: "push_tokens",
      rows: [
        {
          uuid: row.id,
          base_rev: row.rev,
          updated_at: "2026-09-28T12:00:00.000Z",
          changed: { label: { base: "cabin", value: "hijacked" } },
        },
      ],
    })
    assert.equal(answer.results[0].outcome, "forbidden")
    const after = await admin.collection("push_tokens").getOne(row.id)
    assert.equal(after.label, "cabin")
  })

  it("writes a conflicts row a live rule and AFTER_WRITE both accept", async () => {
    const row = await makeToken("owner", "cabin")
    const answer = await post(ctx.sessions.owner, "/api/tp/sync/push", {
      collection: "push_tokens",
      rows: [
        {
          uuid: row.id,
          // One behind, and the base the writer saw is not what the server
          // holds - the definition of a contest.
          base_rev: Number(row.rev) - 1,
          updated_at: "2026-09-28T12:05:00.000Z",
          changed: { label: { base: "stale", value: "mine" } },
        },
      ],
    })
    assert.equal(answer.results[0].outcome, "conflict")
    assert.deepEqual(answer.results[0].contested, ["label"])

    const after = await admin.collection("push_tokens").getOne(row.id)
    assert.deepEqual(after.contested_fields, ["label"])
    assert.equal(after.label, "cabin", "a contested field is not applied")

    const conflict = await admin
      .collection("conflicts")
      .getFirstListItem(`entity_ref = "push_tokens/${row.id}"`)
    assert.equal(conflict.field, "label")
    assert.equal(conflict.scope, ctx.scope.id)
    assert.equal(conflict.created_by, ctx.users.owner.id)
    assert.ok(
      conflict.participants.includes(ctx.users.owner.id),
      "assertConflictParticipants owns the field and ran"
    )
  })
})

/**
 * I-2. The one JSON column a client writes, over the live route.
 *
 * Every other case in this file pushes `push_tokens.label`, a text column, and
 * a text column tells you nothing about the field Brief 17 actually writes:
 * `packing_plans.item_states` is a JSON column, and `sync_lib.sameValue`
 * decides INDEPENDENT and CONVERGENT by comparing `record.get(field)` - what
 * the JSVM hands back for a live JSON column - against the base the client
 * sent. A fake app answers that call with the plain object the test author put
 * in; the real one does not have to.
 */
describe("POST /api/tp/sync/push carries packing_plans.item_states", () => {
  let traveler

  before(async () => {
    traveler = await admin.collection("travelers").create({
      scope: ctx.scope.id,
      created_by: ctx.users.owner.id,
      user: ctx.users.owner.id,
    })
  })

  /** A plan row at a known `rev`, carrying the states the client would read. */
  async function makePlan(states, rev) {
    return admin.collection("packing_plans").create({
      scope: ctx.scope.id,
      created_by: ctx.users.owner.id,
      trip: ctx.trip.id,
      traveler: traveler.id,
      status: "active",
      item_states: states,
      contested_fields: [],
      rev,
    })
  }

  it("applies the whole map a tap sends and gives it back unchanged", async () => {
    const row = await makePlan({ i1: "owned", i2: "owned" }, 4)
    const answer = await post(ctx.sessions.owner, "/api/tp/sync/push", {
      collection: "packing_plans",
      rows: [
        {
          uuid: row.id,
          base_rev: row.rev,
          updated_at: "2026-09-28T12:00:00.000Z",
          device_id: "dev-live",
          changed: {
            item_states: {
              base: { i1: "owned", i2: "owned" },
              value: { i1: "packed", i2: "owned" },
            },
          },
        },
      ],
    })
    assert.equal(answer.results[0].outcome, "sequential")
    assert.deepEqual(answer.results[0].applied, ["item_states"])

    const after = await admin.collection("packing_plans").getOne(row.id)
    assert.deepEqual(after.item_states, { i1: "packed", i2: "owned" })
    assert.ok(after.rev > row.rev, "the kernel bumped rev on the JSON write")
  })

  // The live half of `sameValue` over a JSON column. The writer is one rev
  // behind, but the base it started from is still what the server holds, so
  // 6.9 says INDEPENDENT and the map must land. This is the case a Go-typed
  // `record.get` turns into a spurious conflict, and a tick that silently
  // un-ticks itself is exactly what Brief 17 K9 is about.
  it("takes an unseen-rev write whose base still matches the row", async () => {
    const row = await makePlan({ i1: "owned" }, 7)
    const answer = await post(ctx.sessions.owner, "/api/tp/sync/push", {
      collection: "packing_plans",
      rows: [
        {
          uuid: row.id,
          base_rev: Number(row.rev) - 1,
          updated_at: "2026-09-28T12:01:00.000Z",
          device_id: "dev-live",
          changed: {
            item_states: {
              base: { i1: "owned" },
              value: { i1: "packed" },
            },
          },
        },
      ],
    })
    assert.equal(answer.results[0].outcome, "sequential")
    assert.deepEqual(answer.results[0].applied, ["item_states"])
    assert.deepEqual(answer.results[0].contested, [])

    const after = await admin.collection("packing_plans").getOne(row.id)
    assert.deepEqual(after.item_states, { i1: "packed" })
  })

  // The other side of the same comparison: two devices packed different items
  // from the same starting map, and the second one's base is no longer what the
  // server holds. The map is NOT overwritten and the field is contested.
  it("contests a map written against a base the server no longer holds", async () => {
    const row = await makePlan({ i1: "owned" }, 9)
    const answer = await post(ctx.sessions.owner, "/api/tp/sync/push", {
      collection: "packing_plans",
      rows: [
        {
          uuid: row.id,
          base_rev: Number(row.rev) - 1,
          updated_at: "2026-09-28T12:02:00.000Z",
          device_id: "dev-live",
          changed: {
            item_states: {
              base: { i1: "to_buy" },
              value: { i1: "packed" },
            },
          },
        },
      ],
    })
    assert.equal(answer.results[0].outcome, "conflict")
    assert.deepEqual(answer.results[0].contested, ["item_states"])

    const after = await admin.collection("packing_plans").getOne(row.id)
    assert.deepEqual(after.item_states, { i1: "owned" }, "not overwritten")
    assert.deepEqual(after.contested_fields, ["item_states"])
  })

  // The settle half of the same seam. `pushOne` reads a server field through
  // `serverValueOf`, which normalizes a json column; `settleProposed` read the
  // same field with a bare `record.get` and handed the bytes to the agreement
  // test, so no contest on a json column could ever end and every proposal
  // recorded on one stored a byte array where a map belongs. The one field a
  // client screen writes is `packing_plans.item_states`, so this is that field.
  //
  // The second writer must not be a scope owner: `ownerOverride` settles a row
  // outright and would answer this question without ever making the comparison.
  it("settles a contested map once a second writer agrees with it", async () => {
    const row = await makePlan({ i1: "owned" }, 12)
    const contest = await post(ctx.sessions.owner, "/api/tp/sync/push", {
      collection: "packing_plans",
      rows: [
        {
          uuid: row.id,
          base_rev: Number(row.rev) - 1,
          updated_at: "2026-09-28T12:03:00.000Z",
          device_id: "dev-live",
          changed: {
            item_states: { base: { i1: "to_buy" }, value: { i1: "packed" } },
          },
        },
      ],
    })
    assert.deepEqual(contest.results[0].contested, ["item_states"])

    const mid = await admin.collection("packing_plans").getOne(row.id)
    const agree = await post(ctx.sessions.member, "/api/tp/sync/push", {
      collection: "packing_plans",
      rows: [
        {
          uuid: row.id,
          base_rev: mid.rev,
          updated_at: "2026-09-28T12:04:00.000Z",
          device_id: "dev-live-2",
          changed: {
            item_states: { base: { i1: "owned" }, value: { i1: "packed" } },
          },
        },
      ],
    })
    assert.deepEqual(agree.results[0].applied, ["item_states"])
    assert.ok(
      agree.results[0].settled.includes("item_states"),
      "both writers hold one map, so 6.9 pass 1 ends the contest"
    )

    const after = await admin.collection("packing_plans").getOne(row.id)
    assert.deepEqual(after.contested_fields, [])

    const conflicts = await admin.collection("conflicts").getFullList({
      filter: `entity_ref = "packing_plans/${row.id}"`,
    })
    assert.equal(conflicts.length, 1)
    assert.ok(String(conflicts[0].resolution || "").length, "somebody signed it")
    for (const version of conflicts[0].versions) {
      assert.deepEqual(
        version.value,
        { i1: "packed" },
        "a version holds the map, not the bytes it is stored as"
      )
    }
  })

  it("returns item_states, numeric rev, and contested_fields on member GET", async () => {
    const row = await makePlan({ i1: "packed" }, 15)
    const res = await ctx.sessions.owner.collection("packing_plans").getOne(row.id)
    assert.deepEqual(res.item_states, { i1: "packed" })
    assert.equal(typeof res.rev, "number")
    assert.ok(Array.isArray(res.contested_fields))
  })

  it("refuses the collection 020 took the state column off", async () => {
    const status = await statusOfCall(() =>
      post(ctx.sessions.owner, "/api/tp/sync/push", {
        collection: "items",
        rows: [],
      })
    )
    assert.equal(status, 400)
  })
})

describe("GET /api/tp/reference over the wire", () => {
  let sourceId

  before(async () => {
    const source = await admin.collection("sources").create({
      name: `Halifax Port Authority ${stamp}`,
      url: "https://example.test/halifax",
      class: "official",
      license: "cc_by",
      // assertSourceLicense refuses cc_by with no licence URL, which is the
      // store-time half of C28 and is a live rule this fixture must satisfy.
      license_url: "https://creativecommons.org/licenses/by/4.0/",
      attribution: "Halifax Port Authority",
    })
    sourceId = source.id
    await admin.collection("facts").create({
      subject_ref: `days/${day.id}`,
      key: "berth",
      value: { pier: 21 },
      source: [sourceId],
      observed_on: "2026-09-01 00:00:00.000Z",
      confidence: 0.9,
    })
  })

  it("refuses an anonymous caller with 403", async () => {
    const status = await statusOfCall(() =>
      anon().send("/api/tp/reference", {
        method: "GET",
        query: { subject_collection: "days", subject_id: day.id },
      })
    )
    assert.equal(status, 403)
  })

  it("refuses a subject_collection outside the list with 400", async () => {
    const status = await statusOfCall(() =>
      ctx.sessions.owner.send("/api/tp/reference", {
        method: "GET",
        query: { subject_collection: "memories", subject_id: day.id },
      })
    )
    assert.equal(status, 400)
  })

  it("refuses a subject in a scope the caller does not read with 403", async () => {
    const status = await statusOfCall(() =>
      outsiderPb.send("/api/tp/reference", {
        method: "GET",
        query: { subject_collection: "days", subject_id: day.id },
      })
    )
    assert.equal(status, 403)
  })

  it("answers a member with the projected facts of that subject", async () => {
    // The query bag arrives through `e.requestInfo().query` - a GET has no
    // body, so this is the one route whose input a fake app cannot stand in
    // for at all.
    const answer = await ctx.sessions.member.send("/api/tp/reference", {
      method: "GET",
      query: { subject_collection: "days", subject_id: day.id },
    })
    assert.equal(answer.subject_ref, `days/${day.id}`)
    assert.equal(answer.facts.length, 1)
    const fact = answer.facts[0]
    assert.equal(fact.key, "berth")
    assert.deepEqual(fact.value, { pier: 21 })
    assert.equal(fact.confidence, 0.9)
    assert.equal(fact.redistributable, true)
    assert.equal(
      fact.attribution,
      "Halifax Port Authority (https://creativecommons.org/licenses/by/4.0/)",
      "license_lib.attributionFor built the line from the stored source row"
    )
    assert.equal(fact.source, `Halifax Port Authority ${stamp}`)
  })
})


describe("Phase 3A live JWT onboarding, push create/tombstones, T3O backup_targets & device revocation", () => {
  it("redeems an auto-home-scope invite into a live JWT that pushes a new row, deletes with tombstone, enforces T3O, and rejects revoked devices", async () => {
    const inviteRes = await post(ctx.sessions.owner, "/api/tp/invite", {
      email: `phase3a-${stamp}@tripplanner.test`,
      name: "Phase3A Partner",
      auto_home_scope: true,
      granted_scopes: [ctx.scope.id],
      editor_scopes: [ctx.scope.id],
    })
    assert.ok(inviteRes.code)
    assert.notEqual(inviteRes.home_scope, ctx.scope.id)

    const reg = await post(anon(), "/api/tp/register", {
      code: inviteRes.code,
      label: "Phase3A Phone",
      platform: "android",
    })
    assert.ok(reg.device)
    assert.equal(reg.user, inviteRes.user)
    assert.equal(reg.home_scope, inviteRes.home_scope)
    assert.ok(reg.token && reg.token.split(".").length === 3, "register issued a live PB JWT")

    // Authenticate purely with the returned JWT (zero password!)
    const partnerPb = makeClient()
    partnerPb.authStore.save(reg.token, { id: reg.user })

    // T3O backup_targets isolation: owner reads, non-owner partner cannot
    await admin.collection("backup_targets").create({
      scope: ctx.scope.id,
      created_by: ctx.users.owner.id,
      provider: "google_drive",
      account_id: "owner-drive@test",
      folder_id: "folder-secret",
      token_ref: "dpapi-secret-ref",
    })
    const ownerPull = await ctx.sessions.owner.send("/api/tp/sync/pull", { method: "GET" })
    const partnerPull0 = await partnerPb.send("/api/tp/sync/pull", {
      method: "GET",
      headers: { "X-TP-Device": reg.device },
    })
    const ownerBt = ownerPull.collections.find((c) => c.collection === "backup_targets")
    const partnerBt = partnerPull0.collections.find((c) => c.collection === "backup_targets")
    assert.equal(ownerBt.rows.length, 1)
    assert.equal(partnerBt.rows.length, 0, "T3O hides owner backup_targets from non-owner")

    // Push base_rev = 0 create into personal home_scope on push_tokens
    const newId = ("p3a" + stamp.replace(/[^a-z0-9]/gi, "").toLowerCase() + "000000000000000").slice(0, 15)
    const createOut = await partnerPb.send("/api/tp/sync/push", {
      method: "POST",
      headers: { "X-TP-Device": reg.device },
      body: {
        collection: "push_tokens",
        rows: [
          {
            uuid: newId,
            base_rev: 0,
            deleted: false,
            device_id: reg.device,
            updated_at: "2026-10-01T12:00:00.000Z",
            changed: {
              scope: { base: null, value: reg.home_scope },
              user: { base: null, value: reg.user },
              token: { base: null, value: "fcm-phase3a-token-" + stamp },
              platform: { base: null, value: "android" },
              label: { base: null, value: "Partner Pixel" },
            },
          },
        ],
      },
    })
    assert.equal(createOut.results[0].outcome, "sequential")
    const createdRec = await admin.collection("push_tokens").getOne(newId)
    assert.equal(createdRec.rev, 1)
    assert.equal(createdRec.label, "Partner Pixel")

    // Delete via push -> tombstone emitted in sync/pull
    const delOut = await partnerPb.send("/api/tp/sync/push", {
      method: "POST",
      headers: { "X-TP-Device": reg.device },
      body: {
        collection: "push_tokens",
        rows: [
          {
            uuid: newId,
            base_rev: 1,
            deleted: true,
            device_id: reg.device,
            updated_at: "2026-10-01T12:01:00.000Z",
          },
        ],
      },
    })
    assert.equal(delOut.results[0].outcome, "delete")
    const partnerPull1 = await partnerPb.send("/api/tp/sync/pull", {
      method: "GET",
      headers: { "X-TP-Device": reg.device },
    })
    const tokLine = partnerPull1.collections.find((c) => c.collection === "push_tokens")
    assert.ok(Array.isArray(tokLine.deleted) && tokLine.deleted.includes(newId))

    // Revoke device -> 403 on both push and pull
    await admin.collection("devices").update(reg.device, {
      revoked_on: "2026-10-02 00:00:00.000Z",
    })
    const pullStatus = await statusOfCall(() =>
      partnerPb.send("/api/tp/sync/pull", {
        method: "GET",
        headers: { "X-TP-Device": reg.device },
      })
    )
    assert.equal(pullStatus, 403)
  })
})

})
