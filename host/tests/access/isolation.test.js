/**
 * Isolation suite — access-control-contract.md §9.
 * Assertion 1 iterates the live collection list (generated, not hand-written).
 */

import { describe, it, before, after } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { seedReferenceTrip } from "../../tools/reference-trip.js"
import {
  hasPb,
  URL as HARNESS_URL,
  ADMIN_EMAIL as HARNESS_EMAIL,
  ADMIN_PASSWORD as HARNESS_PASSWORD,
  client as makeClient,
  authAdmin,
  authUser,
  createUser,
  makeStamp,
  errStatus as statusOf,
} from "../support/index.js"

const CONTRACT = readFileSync(
  join(repoRoot(), "docs/access-control-contract.md"),
  "utf8"
)

/** Collection names from contract §5 tables (first-column backticks). */
function contractCollectionNames() {
  const section = CONTRACT.split("## 5. Collection inventory")[1] || ""
  const until = section.split("## 6.")[0] || section
  const names = new Set()
  const re = /^\|\s*`([a-z_]+)`\s*\|/gm
  let m
  while ((m = re.exec(until))) names.add(m[1])
  names.delete("users")
  return names
}

const URL = HARNESS_URL || "http://127.0.0.1:18091"
const ADMIN_EMAIL = HARNESS_EMAIL || "admin@tripplanner.test"
const ADMIN_PASSWORD = HARNESS_PASSWORD || "AdminPass-TripPlanner-01!"

const SKIP = new Set([
  "_superusers",
  "_authOrigins",
  "_externalAuths",
  "_mfas",
  "_otps",
  "users",
])

let fixture
let adminPb
/** @type {Record<string, PocketBase>} */
const sessions = {}

function client() {
  return makeClient(URL)
}

async function authAs(key) {
  if (sessions[key]?.authStore?.isValid) return sessions[key]
  const u = fixture.users[key]
  const pb = await authUser(u.email, fixture.password, URL)
  sessions[key] = pb
  return pb
}

async function listAll(pb, collection) {
  try {
    return await pb.collection(collection).getFullList({ batch: 200 })
  } catch (err) {
    const status = err?.status || err?.response?.status || 0
    if (status === 403 || status === 404) return []
    throw err
  }
}

async function liveCollections(pb) {
  const cols = await pb.collections.getFullList()
  return cols
    .filter((c) => c.type !== "view" && !c.name.startsWith("_") && !SKIP.has(c.name))
    .map((c) => c.name)
    .sort()
}

function rowScopeId(row) {
  const s = row.scope
  if (!s) return null
  if (typeof s === "string") return s
  return s.id || null
}

/** Derive allowed scopes from live membership (not a hand map). */
async function scopesForUser(userId) {
  const all = await adminPb.collection("scopes").getFullList()
  return new Set(
    all.filter((s) => (s.members || []).includes(userId)).map((s) => s.id)
  )
}

describe("TripPlanner access isolation", { skip: !hasPb }, () => {
  before(async () => {
    adminPb = await authAdmin({
      url: URL,
      email: ADMIN_EMAIL,
      password: ADMIN_PASSWORD,
    })
    fixture = await seedReferenceTrip(URL, {
      email: ADMIN_EMAIL,
      password: ADMIN_PASSWORD,
    })
  })

  after(() => {
    for (const pb of Object.values(sessions)) pb.authStore.clear()
    adminPb?.authStore.clear()
  })

  it("1: unfiltered list returns only rows in the user's scopes (with positive control)", async () => {
    const collections = await liveCollections(adminPb)
    const expected = [...contractCollectionNames()].sort()
    assert.deepEqual(collections, expected)

    const travelers = ["kelby", "jill", "clint", "dawnell"]
    for (const who of travelers) {
      const pb = await authAs(who)
      const allowed = await scopesForUser(fixture.users[who].id)
      assert.ok(allowed.size > 0, `${who} should belong to at least one scope`)

      for (const col of collections) {
        const rows = await listAll(pb, col)
        for (const row of rows) {
          const sid = rowScopeId(row)
          if (sid) {
            assert.ok(
              allowed.has(sid),
              `assertion 1: ${who} saw ${col}/${row.id} in scope ${sid} outside membership`
            )
          }
        }
      }

      // Positive control: fixture rows this user must see.
      for (const must of fixture.mustSee[who] || []) {
        const rows = await listAll(pb, must.collection)
        assert.ok(
          rows.some((r) => r.id === must.id),
          `assertion 1 positive: ${who} must see ${must.collection}/${must.id}`
        )
      }
    }
  })

  it("2: direct view of out-of-scope row returns 404", async () => {
    const clint = await authAs("clint")
    const docs = await adminPb.collection("documents").getFullList()
    const jillDoc = docs.find((d) => d.scope === fixture.scopes.E)
    assert.ok(jillDoc, "fixture missing Jill document in Scope E")
    await assert.rejects(
      () => clint.collection("documents").getOne(jillDoc.id),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 404 || s === 403, `expected 404/403, got ${s}`)
        return true
      }
    )
  })

  it("3: create with a scope the user does not belong to returns 403", async () => {
    const clint = await authAs("clint")
    await assert.rejects(
      () =>
        clint.collection("tasks").create({
          scope: fixture.scopes.B,
          created_by: fixture.users.clint.id,
          title: "Clint sneaks into Scope B",
          status: "open",
        }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 403 || s === 400, `expected 403/400, got ${s}: ${err.message}`)
        return true
      }
    )
  })

  it("4: update that changes scope is rejected", async () => {
    const kelby = await authAs("kelby")
    const tasks = await kelby.collection("tasks").getFullList()
    const task = tasks.find((t) => t.scope === fixture.scopes.A)
    assert.ok(task, "need a Scope A task")
    await assert.rejects(
      () => kelby.collection("tasks").update(task.id, { scope: fixture.scopes.D }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 400 || s === 403, `expected reject, got ${s}: ${err.message}`)
        return true
      }
    )
  })

  it("5: created_by sent by the client is discarded and replaced", async () => {
    const jill = await authAs("jill")
    const row = await jill.collection("expenses").create({
      scope: fixture.scopes.B,
      created_by: fixture.users.kelby.id,
      trip: fixture.trip,
      amount: 12.5,
      currency: "EUR",
      note: "spoof created_by test",
    })
    assert.equal(
      row.created_by,
      fixture.users.jill.id,
      "created_by must be the authenticated user (Jill), not Kelby"
    )
  })

  it("6: T2 row cannot be updated by a non-author in the same scope", async () => {
    const clint = await authAs("clint")
    const expenses = await adminPb.collection("expenses").getFullList()
    const kelbyExp = expenses.find(
      (e) => e.scope === fixture.scopes.A && e.created_by === fixture.users.kelby.id
    )
    assert.ok(kelbyExp, "fixture missing Kelby Scope A expense")
    await assert.rejects(
      () => clint.collection("expenses").update(kelbyExp.id, { note: "Clint rewrites" }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 404 || s === 403 || s === 400, `expected reject, got ${s}`)
        return true
      }
    )
  })

  it("7: T3 row cannot be written by an editor who is not an owner", async () => {
    const jill = await authAs("jill")
    await assert.rejects(
      () =>
        jill.collection("attribute_packs").create({
          scope: fixture.scopes.B,
          created_by: fixture.users.jill.id,
          name: "Jill tries to author pack",
          rules: {},
        }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 403 || s === 400, `expected reject, got ${s}: ${err.message}`)
        return true
      }
    )
  })

  it("8: T4 row is invisible to every other member of its own scope", async () => {
    const jill = await authAs("jill")
    const rows = await listAll(jill, "memories")
    const leaked = rows.filter(
      (r) => r.created_by === fixture.users.kelby.id && r.scope === fixture.scopes.B
    )
    assert.equal(leaked.length, 0, `assertion 8: Jill saw Kelby T4 rows in Scope B`)

    const kelby = await authAs("kelby")
    const kRows = await listAll(kelby, "memories")
    assert.equal(
      kRows.find((r) => r.id === fixture.memories.jillPrivate),
      undefined,
      "assertion 8: Jill's un-promoted photo visible to Kelby"
    )
  })

  it("9: file on a T4 row is unreachable by URL from an out-of-scope session", async () => {
    const mem = await adminPb.collection("memories").getOne(fixture.memories.jillPrivate)
    const filename = Array.isArray(mem.media) ? mem.media[0] : mem.media
    assert.ok(filename, "fixture memory must have a media file")

    const kelby = await authAs("kelby")
    const jill = await authAs("jill")
    const baseFileUrl = adminPb.files.getURL(mem, filename)

    const anonRes = await fetch(baseFileUrl)
    assert.ok(
      anonRes.status === 403 || anonRes.status === 404 || anonRes.status === 401,
      `assertion 9: anon expected deny, got HTTP ${anonRes.status}`
    )

    const kelbyFileToken = await kelby.files.getToken()
    const kelbyRes = await fetch(
      baseFileUrl + (baseFileUrl.includes("?") ? "&" : "?") + "token=" + encodeURIComponent(kelbyFileToken)
    )
    assert.ok(
      kelbyRes.status === 403 || kelbyRes.status === 404 || kelbyRes.status === 401,
      `assertion 9: expected file deny for Kelby, got HTTP ${kelbyRes.status}`
    )

    const jillFileToken = await jill.files.getToken()
    const jillRes = await fetch(
      baseFileUrl + (baseFileUrl.includes("?") ? "&" : "?") + "token=" + encodeURIComponent(jillFileToken)
    )
    assert.equal(jillRes.status, 200, `assertion 9: Jill should read her own file, got ${jillRes.status}`)
  })

  it("10: removing a user from members immediately ends read access", async () => {
    const scopeC = await adminPb.collection("scopes").getOne(fixture.scopes.C)
    const members = scopeC.members.filter((id) => id !== fixture.users.dawnell.id)
    const editors = (scopeC.editors || []).filter((id) => id !== fixture.users.dawnell.id)
    await adminPb.collection("scopes").update(fixture.scopes.C, {
      members,
      editors,
      owners: scopeC.owners,
    })

    delete sessions.dawnell
    const dawnell = await authAs("dawnell")
    const items = await listAll(dawnell, "items")
    assert.equal(
      items.filter((r) => r.scope === fixture.scopes.C).length,
      0,
      "Dawnell still sees Scope C items after removal"
    )

    await adminPb.collection("scopes").update(fixture.scopes.C, {
      members: scopeC.members,
      editors: scopeC.editors,
      owners: scopeC.owners,
    })
    delete sessions.dawnell
  })

  it("11: removing the last owner is rejected", async () => {
    const scopeD = await adminPb.collection("scopes").getOne(fixture.scopes.D)
    const kelby = await authAs("kelby")
    await assert.rejects(
      () =>
        kelby.collection("scopes").update(fixture.scopes.D, {
          owners: [],
          editors: scopeD.editors,
          members: scopeD.members,
        }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 400 || s === 403, `expected reject, got ${s}: ${err.message}`)
        return true
      }
    )
  })

  it("12: adding to editors without members is rejected", async () => {
    const jill = await authAs("jill")
    const scopeE = await adminPb.collection("scopes").getOne(fixture.scopes.E)
    await assert.rejects(
      () =>
        jill.collection("scopes").update(fixture.scopes.E, {
          owners: scopeE.owners,
          editors: [fixture.users.jill.id, fixture.users.clint.id],
          members: [fixture.users.jill.id],
        }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 400 || s === 403, `expected reject, got ${s}: ${err.message}`)
        return true
      }
    )
  })

  it("13: a user with no scopes sees zero rows in every collection", async () => {
    const outsider = await authAs("outsider")
    const collections = await liveCollections(adminPb)
    for (const col of collections) {
      const rows = await listAll(outsider, col)
      assert.equal(rows.length, 0, `assertion 13: outsider saw ${rows.length} row(s) in ${col}`)
    }
  })

  it("14: assertion 1 pattern with expired/missing token returns no data", async () => {
    const collections = await liveCollections(adminPb)
    const anon = client()
    for (const col of collections) {
      assert.equal((await listAll(anon, col)).length, 0, `anon saw rows in ${col}`)
    }
    const bad = client()
    bad.authStore.save("eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.e30.bad", null)
    for (const col of collections) {
      assert.equal((await listAll(bad, col)).length, 0, `bad token saw rows in ${col}`)
    }
  })

  it("15: Clint's session returns no Scope B row from any collection", async () => {
    const clint = await authAs("clint")
    const collections = await liveCollections(adminPb)
    for (const col of collections) {
      const rows = await listAll(clint, col)
      for (const row of rows) {
        assert.notEqual(
          rowScopeId(row),
          fixture.scopes.B,
          `assertion 15: Clint saw Scope B row ${col}/${row.id}`
        )
      }
    }
  })
  it("16: visible_peers is granted on join and revoked on removal", async () => {
    // Assertion 10 covers scope DATA after removal, which the scope rules
    // enforce directly. Peer visibility is separate: it depends on the
    // visible_peers relation being recomputed by the scopes hooks, and nothing
    // else in this suite exercises that path.
    //
    // Fresh users and a fresh scope are required. Every reference-trip user
    // shares Scope A, so removing one from another scope leaves their peer set
    // unchanged and the test would pass without testing anything.
    const stamp = makeStamp()
    const mkUser = (tag) =>
      createUser(adminPb, {
        email: `peer-${tag}-${stamp}@tripplanner.test`,
        password: fixture.password,
        displayName: `Peer ${tag}`,
      })

    // Declared before the try so cleanup covers a failure part-way through
    // creation. A stray user row pollutes assertions that enumerate users.
    let alpha = null
    let beta = null
    let scopeId = null

    try {
      alpha = await mkUser("alpha")
      beta = await mkUser("beta")

      const scope = await adminPb.collection("scopes").create({
        label: `peer-visibility-${stamp}`,
        members: [alpha.id, beta.id],
        editors: [alpha.id, beta.id],
        owners: [alpha.id],
      })
      scopeId = scope.id

      const alphaPb = client()
      await alphaPb
        .collection("users")
        .authWithPassword(`peer-alpha-${stamp}@tripplanner.test`, fixture.password)

      const seen = await alphaPb.collection("users").getOne(beta.id)
      assert.equal(seen.id, beta.id, "alpha should see a co-member before removal")

      // Remove beta. Alpha and beta now share no scope.
      await adminPb.collection("scopes").update(scopeId, {
        members: [alpha.id],
        editors: [alpha.id],
        owners: [alpha.id],
      })

      const alphaAfter = client()
      await alphaAfter
        .collection("users")
        .authWithPassword(`peer-alpha-${stamp}@tripplanner.test`, fixture.password)

      await assert.rejects(
        () => alphaAfter.collection("users").getOne(beta.id),
        (err) => {
          const s = statusOf(err)
          assert.ok(
            s === 404 || s === 403,
            `assertion 16: alpha still sees a removed peer (status ${s})`
          )
          return true
        }
      )

      const betaPb = client()
      await betaPb
        .collection("users")
        .authWithPassword(`peer-beta-${stamp}@tripplanner.test`, fixture.password)
      await assert.rejects(
        () => betaPb.collection("users").getOne(alpha.id),
        (err) => {
          const s = statusOf(err)
          assert.ok(
            s === 404 || s === 403,
            `assertion 16: removed user still sees their old peer (status ${s})`
          )
          return true
        }
      )
    } finally {
      if (scopeId) {
        try {
          await adminPb.collection("scopes").delete(scopeId)
        } catch {}
      }
      for (const u of [alpha, beta]) {
        if (!u) continue
        try {
          await adminPb.collection("users").delete(u.id)
        } catch {}
      }
    }
  })

  it("17: scope create with no owners fails with the owner message", async () => {
    // Guards against re-adding a superuser owner default. On a superuser
    // request e.auth is a _superusers record, and owners/editors/members are
    // relations to `users`, so defaulting to e.auth.id yields
    // validation_missing_rel_records and buries the real cause.
    await assert.rejects(
      () => adminPb.collection("scopes").create({ label: "no-owner-probe" }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 400 || s === 403, `expected reject, got ${s}`)
        const text =
          (err?.message || "") + " " + JSON.stringify(err?.response ?? err?.data ?? {})
        assert.ok(
          /at least one owner/i.test(text),
          `assertion 17: expected the owner message, got: ${text}`
        )
        assert.ok(
          !/missing_rel_records/i.test(text),
          `assertion 17: relation error means an owner default was reintroduced: ${text}`
        )
        return true
      }
    )
  })

  it("18: superuser scoped create without created_by fails with a clear message", async () => {
    // Same class of bug as assertion 17: stamping e.auth.id (a _superusers
    // record) into created_by (relation to users) yields missing_rel_records.
    await assert.rejects(
      () =>
        adminPb.collection("tasks").create({
          scope: fixture.scopes.A,
          title: "superuser no created_by probe",
          status: "open",
        }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 400 || s === 403, `expected reject, got ${s}`)
        const text =
          (err?.message || "") + " " + JSON.stringify(err?.response ?? err?.data ?? {})
        assert.ok(
          /created_by/i.test(text),
          `assertion 18: expected created_by message, got: ${text}`
        )
        assert.ok(
          !/missing_rel_records/i.test(text),
          `assertion 18: relation error means superuser id was stamped into created_by: ${text}`
        )
        return true
      }
    )
  })

  it("19: superuser cannot change scope after create (contract §6.2)", async () => {
    const tasks = await adminPb.collection("tasks").getFullList()
    const task = tasks.find((t) => t.scope === fixture.scopes.A)
    assert.ok(task, "need a Scope A task")
    await assert.rejects(
      () => adminPb.collection("tasks").update(task.id, { scope: fixture.scopes.D }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 400 || s === 403, `expected reject, got ${s}: ${err.message}`)
        const text =
          (err?.message || "") + " " + JSON.stringify(err?.response ?? err?.data ?? {})
        // PB may wrap hook errors as a generic 400 body; status is the gate.
        assert.ok(
          s === 400 || s === 403,
          `assertion 19: expected 400/403 for scope change, got ${s}: ${text}`
        )
        return true
      }
    )
  })

  it("20: deleting a user who is still a scope member succeeds and clears peers", async () => {
    // Regression. Deleting a user makes PocketBase strip their id from every
    // scope relation, which fires the scope update hooks while that user row
    // is on its way out. A peer recompute that looked the user up without a
    // guard threw, and the delete failed with 400.
    //
    // Assertion 16 steps around this: it deletes the scope before the users.
    // This one deletes the user while the membership still exists.
    const stamp = makeStamp()
    const mkUser = (tag) =>
      createUser(adminPb, {
        email: `del-${tag}-${stamp}@tripplanner.test`,
        password: fixture.password,
        displayName: `Del ${tag}`,
      })

    let keeper = null
    let leaver = null
    let scopeId = null

    try {
      keeper = await mkUser("keeper")
      leaver = await mkUser("leaver")

      const scope = await adminPb.collection("scopes").create({
        label: `member-delete-${stamp}`,
        members: [keeper.id, leaver.id],
        editors: [keeper.id, leaver.id],
        owners: [keeper.id],
      })
      scopeId = scope.id

      const before = await adminPb.collection("users").getOne(keeper.id)
      assert.ok(
        (before.visible_peers || []).includes(leaver.id),
        "keeper should have the leaver as a peer before deletion"
      )

      // Hold the id: the cleanup marker below clears the variable, and the
      // peer check must compare against the real id, not an empty string.
      const leaverId = leaver.id

      // The delete itself is the assertion: it must not fail.
      await adminPb.collection("users").delete(leaverId)
      leaver = null

      const after = await adminPb.collection("users").getOne(keeper.id)
      assert.ok(
        !(after.visible_peers || []).includes(leaverId),
        "keeper must not keep a deleted user as a peer"
      )

      const scopeAfter = await adminPb.collection("scopes").getOne(scopeId)
      assert.ok(
        (scopeAfter.members || []).includes(keeper.id),
        "the remaining member must survive the deletion"
      )
    } finally {
      if (scopeId) {
        try {
          await adminPb.collection("scopes").delete(scopeId)
        } catch {}
      }
      for (const u of [keeper, leaver]) {
        if (!u) continue
        try {
          await adminPb.collection("users").delete(u.id)
        } catch {}
      }
    }
  })

  it("21: Brief 05 — non-superuser outfit on Scope B for Scope A occasion keeps scope B", async () => {
    const kelby = await authAs("kelby")
    const occasions = await adminPb.collection("occasions").getFullList({
      filter: adminPb.filter("scope = {:s}", { s: fixture.scopes.A }),
    })
    assert.ok(occasions.length > 0, "fixture must seed occasions on Scope A")
    const occ = occasions[0]
    const travelers = await adminPb.collection("travelers").getFullList({
      filter: adminPb.filter("user = {:u}", { u: fixture.users.kelby.id }),
    })
    const trav = travelers[0]
    const outfit = await kelby.collection("outfits").create({
      scope: fixture.scopes.B,
      occasion: occ.id,
      traveler: trav.id,
      items: [],
      score: 0.5,
    })
    assert.equal(
      outfit.scope,
      fixture.scopes.B,
      "outfit must stay on couple scope B (not stamped to occasion scope A)"
    )
  })

  it("22: Brief 05 — Clint cannot list Scope B outfits", async () => {
    const clint = await authAs("clint")
    const rows = await listAll(clint, "outfits")
    for (const row of rows) {
      assert.notEqual(
        rowScopeId(row),
        fixture.scopes.B,
        "Clint must not see Scope B outfits"
      )
    }
  })

  it("23: Brief 05 — re-parent occasion to other-scope day is rejected", async () => {
    const stamp = Math.random().toString(36).slice(2, 8)
    let tripB
    let dayB
    try {
      tripB = await adminPb.collection("trips").create({
        scope: fixture.scopes.B,
        created_by: fixture.users.kelby.id,
        type: "general",
        name: `reparent-${stamp}`,
        start: "2027-01-01",
        end: "2027-01-02",
      })
      dayB = await adminPb.collection("days").create({
        scope: fixture.scopes.B,
        created_by: fixture.users.kelby.id,
        trip: tripB.id,
        date: "2027-01-01",
        kind: "sea",
        segment_time_offset_min: -240,
      })
      const occA = (
        await adminPb.collection("occasions").getList(1, 1, {
          filter: adminPb.filter("scope = {:s}", { s: fixture.scopes.A }),
        })
      ).items[0]
      assert.ok(occA)
      let rejected = false
      try {
        await adminPb.collection("occasions").update(occA.id, { day: dayB.id })
      } catch (err) {
        rejected = true
        const st = statusOf(err)
        assert.ok(st === 400 || st === 403, "expected 400/403, got " + st)
      }
      assert.ok(rejected, "re-parent across scopes must fail")
    } finally {
      if (dayB) {
        try { await adminPb.collection("days").delete(dayB.id) } catch {}
      }
      if (tripB) {
        try { await adminPb.collection("trips").delete(tripB.id) } catch {}
      }
    }
  })

  it("24: Brief 07 — Clint cannot list Scope B packing_plans", async () => {
    assert.ok(fixture.packingPlans?.kelby && fixture.packingPlans?.jill, "seed must return packing plan ids")
    const clint = await authAs("clint")
    const rows = await listAll(clint, "packing_plans")
    for (const row of rows) {
      assert.notEqual(
        rowScopeId(row),
        fixture.scopes.B,
        "Clint must not see Scope B packing_plans"
      )
    }
  })

  it("25: Brief 07 — Clint cannot getOne a Scope B packing plan", async () => {
    assert.equal(typeof fixture.packingPlans?.kelby, "string", "seed must return packingPlans.kelby as an id")
    const clint = await authAs("clint")
    let leaked = false
    try {
      await clint.collection("packing_plans").getOne(fixture.packingPlans.kelby)
      leaked = true
    } catch (err) {
      const st = statusOf(err)
      assert.ok(st === 403 || st === 404, "expected 403/404, got " + st)
    }
    assert.equal(leaked, false, "Clint must not getOne Kelby packing plan")
  })

  it("26: Brief 07 — Kelby lists both traveler packing plans on Scope B", async () => {
    const kelby = await authAs("kelby")
    const rows = await listAll(kelby, "packing_plans")
    const onB = rows.filter((r) => rowScopeId(r) === fixture.scopes.B)
    const travelers = new Set(onB.map((r) => r.traveler))
    assert.ok(onB.length >= 2, "Kelby must see both Scope B plans")
    assert.equal(travelers.size >= 2, true, "Kelby lists both travelers")
  })

  it("27: Brief 07 — packing plan with unknown trip is rejected", async () => {
    const travelers = await adminPb.collection("travelers").getFullList()
    const kelbyTrav = travelers.find((t) => t.user === fixture.users.kelby.id)
    let rejected = false
    try {
      await adminPb.collection("packing_plans").create({
        scope: fixture.scopes.B,
        created_by: fixture.users.kelby.id,
        trip: "nopkxxxxxxxxxx",
        traveler: kelbyTrav.id,
        status: "draft",
      })
    } catch (err) {
      rejected = true
      const st = statusOf(err)
      assert.ok(st === 400 || st === 404, "expected 400/404, got " + st)
    }
    assert.ok(rejected, "unknown trip must fail")
  })

  // ---------------------------------------------------------------- Brief 14
  //
  // `checkins` is T2 and it is the first collection whose whole purpose is to
  // show one traveler's state to another. Assertion 1 already sweeps it, since
  // it iterates the live collection list against contract A5. These four say
  // the specific thing the brief promises: a tap is consent to THAT scope and
  // to no other, and nobody may rewrite somebody else's row.

  it("28: Brief 14 - a Scope A check-in is visible to every Scope A member", async () => {
    const kelby = await authAs("kelby")
    const row = await kelby.collection("checkins").create({
      scope: fixture.scopes.A,
      created_by: fixture.users.kelby.id,
      status: "heading_back",
      slack_minutes: 26,
      trip: fixture.trip,
    })
    assert.equal(row.created_by, fixture.users.kelby.id)
    const clint = await authAs("clint")
    const rows = await listAll(clint, "checkins")
    assert.ok(
      rows.some((r) => r.id === row.id),
      "assertion 28: Clint must see Kelby's Scope A check-in"
    )
  })

  it("29: Brief 14 - a couple-scope check-in never reaches the other couple", async () => {
    const kelby = await authAs("kelby")
    const row = await kelby.collection("checkins").create({
      scope: fixture.scopes.B,
      created_by: fixture.users.kelby.id,
      status: "at_pier",
      trip: fixture.trip,
    })
    const clint = await authAs("clint")
    const rows = await listAll(clint, "checkins")
    assert.equal(
      rows.some((r) => r.id === row.id),
      false,
      "assertion 29: Clint listed a Scope B check-in"
    )
    await assert.rejects(
      () => clint.collection("checkins").getOne(row.id),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 404 || s === 403, `expected 404/403, got ${s}`)
        return true
      }
    )
  })

  it("30: Brief 14 - a co-member cannot rewrite another traveler's check-in", async () => {
    // Append-only means the feed is a record of what each person said, so a
    // scope member editing someone else's verb is the one write T2 must refuse
    // even inside a scope both of them belong to.
    const kelby = await authAs("kelby")
    const row = await kelby.collection("checkins").create({
      scope: fixture.scopes.A,
      created_by: fixture.users.kelby.id,
      status: "still_out",
      trip: fixture.trip,
    })
    const jill = await authAs("jill")
    await assert.rejects(
      () => jill.collection("checkins").update(row.id, { status: "stopped" }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 404 || s === 403 || s === 400, `expected reject, got ${s}`)
        return true
      }
    )
  })

  it("31: Brief 14 - an outsider cannot append a check-in to a scope", async () => {
    const outsider = await authAs("outsider")
    await assert.rejects(
      () =>
        outsider.collection("checkins").create({
          scope: fixture.scopes.A,
          created_by: fixture.users.outsider.id,
          status: "at_pier",
          trip: fixture.trip,
        }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 403 || s === 400, `expected 403/400, got ${s}: ${err.message}`)
        return true
      }
    )
  })
})
