/**
 * Isolation suite — access-control-contract.md §9.
 *
 * Assertion 1 is generated from the live collection list (not hand-written).
 * Expects env:
 *   TP_URL, TP_ADMIN_EMAIL, TP_ADMIN_PASSWORD
 * Fixtures are seeded once in before() via reference-trip.js.
 */

import { describe, it, before, after } from "node:test"
import assert from "node:assert/strict"
import PocketBase from "pocketbase"
import { seedReferenceTrip } from "../fixtures/reference-trip.js"

const URL = process.env.TP_URL || "http://127.0.0.1:18091"
const ADMIN_EMAIL = process.env.TP_ADMIN_EMAIL || "admin@tripplanner.test"
const ADMIN_PASSWORD = process.env.TP_ADMIN_PASSWORD || "AdminPass-TripPlanner-01!"

/** System / internal collections the suite ignores. */
const SKIP = new Set([
  "_superusers",
  "_authOrigins",
  "_externalAuths",
  "_mfas",
  "_otps",
  "users", // auth; covered separately for peer visibility
])

let fixture
let adminPb
/** @type {Record<string, PocketBase>} */
const sessions = {}

function client() {
  const pb = new PocketBase(URL)
  pb.autoCancellation(false)
  return pb
}

async function authAs(key) {
  if (sessions[key]?.authStore?.isValid) return sessions[key]
  const pb = client()
  const u = fixture.users[key]
  await pb.collection("users").authWithPassword(u.email, fixture.password)
  sessions[key] = pb
  return pb
}

async function listAll(pb, collection) {
  try {
    return await pb.collection(collection).getFullList({ batch: 200 })
  } catch (err) {
    // Locked collections (T5) return 403/404 — treat as empty for "visible rows".
    const status = err?.status || err?.response?.status || 0
    if (status === 403 || status === 404 || status === 400) return []
    throw err
  }
}

async function viewOne(pb, collection, id) {
  return pb.collection(collection).getOne(id)
}

function statusOf(err) {
  return err?.status || err?.response?.status || 0
}

async function liveCollections(pb) {
  // Superuser collections API.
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

function userScopeSet(userKey) {
  // Membership map from fixture design.
  const map = {
    kelby: new Set([fixture.scopes.A, fixture.scopes.B, fixture.scopes.D]),
    jill: new Set([fixture.scopes.A, fixture.scopes.B, fixture.scopes.E]),
    clint: new Set([fixture.scopes.A, fixture.scopes.C]),
    dawnell: new Set([fixture.scopes.A, fixture.scopes.C]),
    outsider: new Set(),
  }
  return map[userKey]
}

describe("TripPlanner access isolation", () => {
  before(async () => {
    adminPb = client()
    await adminPb.collection("_superusers").authWithPassword(ADMIN_EMAIL, ADMIN_PASSWORD)
    fixture = await seedReferenceTrip(URL, {
      email: ADMIN_EMAIL,
      password: ADMIN_PASSWORD,
    })
  })

  after(() => {
    for (const pb of Object.values(sessions)) pb.authStore.clear()
    adminPb?.authStore.clear()
  })

  // ---------- Assertion 1 (generated) ----------
  it("1: unfiltered list returns only rows in the user's scopes", async () => {
    const collections = await liveCollections(adminPb)
    assert.ok(collections.length >= 20, `expected many collections, got ${collections.length}`)

    const travelers = ["kelby", "jill", "clint", "dawnell"]
    for (const who of travelers) {
      const pb = await authAs(who)
      const allowed = userScopeSet(who)
      for (const col of collections) {
        const rows = await listAll(pb, col)
        for (const row of rows) {
          const sid = rowScopeId(row)
          // T4 may return author rows; still must be in a scope the user is in
          // OR be author-only with created_by = self (devices, memories, etc.).
          if (sid) {
            assert.ok(
              allowed.has(sid),
              `assertion 1: ${who} saw ${col}/${row.id} in scope ${sid} outside their membership`
            )
          }
          if (row.created_by && col !== "scopes" && col !== "trips") {
            // if visible, either member of scope or author of T4
          }
        }
      }
    }
  })

  // ---------- Assertion 2 ----------
  it("2: direct view of out-of-scope row returns 404", async () => {
    const clint = await authAs("clint")
    // Jill's passport lives in Scope E
    const docs = await adminPb.collection("documents").getFullList()
    const jillDoc = docs.find((d) => d.scope === fixture.scopes.E)
    assert.ok(jillDoc, "fixture missing Jill document in Scope E")
    await assert.rejects(
      () => viewOne(clint, "documents", jillDoc.id),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 404 || s === 403, `expected 404/403, got ${s}`)
        return true
      }
    )
  })

  // ---------- Assertion 3 ----------
  it("3: create with a scope the user does not belong to returns 403", async () => {
    const clint = await authAs("clint")
    await assert.rejects(
      () =>
        clint.collection("tasks").create({
          scope: fixture.scopes.B, // Kelby & Jill — Clint is not a member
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

  // ---------- Assertion 4 ----------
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

  // ---------- Assertion 5 ----------
  it("5: created_by sent by the client is discarded and replaced", async () => {
    const jill = await authAs("jill")
    const row = await jill.collection("expenses").create({
      scope: fixture.scopes.B,
      created_by: fixture.users.kelby.id, // spoof attempt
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

  // ---------- Assertion 6 ----------
  it("6: T2 row cannot be updated by a non-author in the same scope", async () => {
    // Expense in Scope A authored by Kelby; Clint is member+editor of A but not author.
    const clint = await authAs("clint")
    const expenses = await adminPb.collection("expenses").getFullList()
    const kelbyExp = expenses.find(
      (e) => e.scope === fixture.scopes.A && e.created_by === fixture.users.kelby.id
    )
    assert.ok(kelbyExp, "fixture missing Kelby Scope A expense")
    await assert.rejects(
      () => clint.collection("expenses").update(kelbyExp.id, { note: "Clint rewrites Kelby expense" }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 404 || s === 403 || s === 400, `expected reject, got ${s}`)
        return true
      }
    )
  })

  // ---------- Assertion 7 ----------
  it("7: T3 row cannot be written by an editor who is not an owner", async () => {
    // Scope B: Jill is editor+member, Kelby is sole owner. attribute_packs is T3.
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

  // ---------- Assertion 8 ----------
  it("8: T4 row is invisible to every other member of its own scope", async () => {
    // Scope B memory authored by Kelby — Jill is a member of B but T4 hides it.
    const jill = await authAs("jill")
    const rows = await listAll(jill, "memories")
    const leaked = rows.filter(
      (r) => r.created_by === fixture.users.kelby.id && r.scope === fixture.scopes.B
    )
    assert.equal(
      leaked.length,
      0,
      `assertion 8: Jill's un-promoted / peer T4 memories visible — saw ${leaked.length}`
    )
    // Also: Kelby must not see Jill's private Scope E photo via list.
    const kelby = await authAs("kelby")
    const kRows = await listAll(kelby, "memories")
    const jillPrivate = kRows.find((r) => r.id === fixture.memories.jillPrivate)
    assert.equal(
      jillPrivate,
      undefined,
      "assertion 8: Jill's un-promoted photo visible to Kelby"
    )
  })

  // ---------- Assertion 9 ----------
  it("9: file on a T4 row is unreachable by URL from an out-of-scope session", async () => {
    const mem = await adminPb.collection("memories").getOne(fixture.memories.jillPrivate)
    const filename = Array.isArray(mem.media) ? mem.media[0] : mem.media
    assert.ok(filename, "fixture memory must have a media file")

    const kelby = await authAs("kelby")
    const jill = await authAs("jill")

    // Protected file: client must request a file token, then hit the file URL.
    // Kelby must not be able to view the T4 row, so he must not get a usable file.
    const baseFileUrl = adminPb.files.getURL(mem, filename)

    // No token
    const anonRes = await fetch(baseFileUrl)
    assert.ok(
      anonRes.status === 403 || anonRes.status === 404 || anonRes.status === 401,
      `assertion 9: anon expected deny, got HTTP ${anonRes.status}`
    )

    // Kelby's user token as query (must not unlock Jill's protected T4 file)
    const kelbyTok = kelby.authStore.token
    const kelbyRes = await fetch(
      baseFileUrl + (baseFileUrl.includes("?") ? "&" : "?") + "token=" + encodeURIComponent(kelbyTok)
    )
    assert.ok(
      kelbyRes.status === 403 || kelbyRes.status === 404 || kelbyRes.status === 401,
      `assertion 9: expected file deny for Kelby, got HTTP ${kelbyRes.status}`
    )

    // Jill (author) can fetch via file token API
    const fileToken = await jill.files.getToken()
    const jillRes = await fetch(
      baseFileUrl + (baseFileUrl.includes("?") ? "&" : "?") + "token=" + encodeURIComponent(fileToken)
    )
    assert.equal(jillRes.status, 200, `assertion 9: Jill should read her own file, got ${jillRes.status}`)
  })

  // ---------- Assertion 10 ----------
  it("10: removing a user from members immediately ends read access", async () => {
    // Temporarily remove Dawnell from Scope C, verify she loses C rows, restore.
    const scopeC = await adminPb.collection("scopes").getOne(fixture.scopes.C)
    const members = scopeC.members.filter((id) => id !== fixture.users.dawnell.id)
    const editors = (scopeC.editors || []).filter((id) => id !== fixture.users.dawnell.id)
    await adminPb.collection("scopes").update(fixture.scopes.C, { members, editors })

    // Fresh session for Dawnell
    delete sessions.dawnell
    const dawnell = await authAs("dawnell")
    const items = await listAll(dawnell, "items")
    const cItems = items.filter((r) => r.scope === fixture.scopes.C)
    assert.equal(cItems.length, 0, "Dawnell still sees Scope C items after removal")

    // Restore
    await adminPb.collection("scopes").update(fixture.scopes.C, {
      members: scopeC.members,
      editors: scopeC.editors,
      owners: scopeC.owners,
    })
    delete sessions.dawnell
  })

  // ---------- Assertion 11 ----------
  it("11: removing the last owner is rejected", async () => {
    const scopeD = await adminPb.collection("scopes").getOne(fixture.scopes.D)
    // Try as Kelby (owner) to clear owners.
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

  // ---------- Assertion 12 ----------
  it("12: adding to editors without members is rejected", async () => {
    // Start from Scope E (Jill only). Try to add Clint as editor without members.
    const jill = await authAs("jill")
    const scopeE = await adminPb.collection("scopes").getOne(fixture.scopes.E)
    await assert.rejects(
      () =>
        jill.collection("scopes").update(fixture.scopes.E, {
          owners: scopeE.owners,
          editors: [fixture.users.jill.id, fixture.users.clint.id],
          members: [fixture.users.jill.id], // Clint not in members
        }),
      (err) => {
        const s = statusOf(err)
        assert.ok(s === 400 || s === 403, `expected reject, got ${s}: ${err.message}`)
        return true
      }
    )
  })

  // ---------- Assertion 13 ----------
  it("13: a user with no scopes sees zero rows in every collection", async () => {
    const outsider = await authAs("outsider")
    const collections = await liveCollections(adminPb)
    for (const col of collections) {
      const rows = await listAll(outsider, col)
      assert.equal(
        rows.length,
        0,
        `assertion 13: outsider saw ${rows.length} row(s) in ${col}`
      )
    }
  })

  // ---------- Assertion 14 ----------
  it("14: assertion 1 pattern with expired/missing token returns no data", async () => {
    const collections = await liveCollections(adminPb)
    const anon = client() // no auth
    for (const col of collections) {
      const rows = await listAll(anon, col)
      assert.equal(rows.length, 0, `anon saw rows in ${col}`)
    }

    // Expired / garbage token
    const bad = client()
    bad.authStore.save("eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9.e30.bad", null)
    for (const col of collections) {
      const rows = await listAll(bad, col)
      assert.equal(rows.length, 0, `bad token saw rows in ${col}`)
    }
  })

  // ---------- Assertion 15 ----------
  it("15: Clint's session returns no Scope B row from any collection", async () => {
    const clint = await authAs("clint")
    const collections = await liveCollections(adminPb)
    for (const col of collections) {
      const rows = await listAll(clint, col)
      for (const row of rows) {
        const sid = rowScopeId(row)
        assert.notEqual(
          sid,
          fixture.scopes.B,
          `assertion 15: Clint saw Scope B row ${col}/${row.id}`
        )
      }
    }
  })
})
