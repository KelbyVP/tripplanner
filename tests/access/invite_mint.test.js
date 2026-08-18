/**
 * Live mint route: POST /api/tp/invite as a scope owner.
 * No client lists invites. No register route. No devices row.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { seedReferenceTrip } from "../fixtures/reference-trip.js"
import { PASSWORD } from "../fixtures/reference-trip-data.js"
import {
  URL as HARNESS_URL,
  ADMIN_EMAIL as HARNESS_EMAIL,
  ADMIN_PASSWORD as HARNESS_PASSWORD,
  hasPb,
  authAdmin,
  authUser,
  client as makeClient,
  makeStamp,
} from "../support/harness.js"

const URL = HARNESS_URL || "http://127.0.0.1:18091"

function statusOf(err) {
  return err?.status || err?.response?.status || 0
}

function relationId(value) {
  if (value == null || value === "") return null
  if (typeof value === "string") return value
  return value.id || null
}

function asIdList(val) {
  if (!val) return []
  if (!Array.isArray(val)) return relationId(val) ? [relationId(val)] : []
  return val.map((v) => relationId(v)).filter(Boolean)
}

async function tryLoadReference(admin) {
  let kelby
  try {
    kelby = await admin
      .collection("users")
      .getFirstListItem('email="kelby@tripplanner.test"')
  } catch {
    return null
  }
  const jill = await admin
    .collection("users")
    .getFirstListItem('email="jill@tripplanner.test"')
  const clint = await admin
    .collection("users")
    .getFirstListItem('email="clint@tripplanner.test"')
  const scopes = await admin.collection("scopes").getFullList()
  const scopeB = scopes.find((s) => s.label === "Kelby & Jill")
  const scopeC = scopes.find((s) => s.label === "Clint & Dawnell")
  const scopeD = scopes.find((s) => s.label === "Kelby")
  if (!scopeB || !scopeC || !scopeD) return null
  return {
    password: PASSWORD,
    users: {
      kelby: { id: kelby.id, email: kelby.email },
      jill: { id: jill.id, email: jill.email },
      clint: { id: clint.id, email: clint.email },
    },
    scopes: { B: scopeB.id, C: scopeC.id, D: scopeD.id },
  }
}

function isUnsetDate(value) {
  return value == null || value === ""
}

async function ensureReferenceFixture(admin) {
  const existing = await tryLoadReference(admin)
  if (existing) return existing
  try {
    await seedReferenceTrip(HARNESS_URL, {
      email: HARNESS_EMAIL,
      password: HARNESS_PASSWORD,
    })
  } catch {
    // Isolation may have won the seed race on the shared verify instance.
  }
  const loaded = await tryLoadReference(admin)
  if (!loaded) throw new Error("reference fixture missing")
  return loaded
}

async function readJson(res) {
  const text = await res.text()
  let body = null
  try {
    body = text ? JSON.parse(text) : null
  } catch {
    body = null
  }
  return { status: res.status, text, body }
}

async function postInvite(token, body) {
  const headers = { "Content-Type": "application/json" }
  if (token) headers.Authorization = token
  return fetch(URL + "/api/tp/invite", {
    method: "POST",
    headers,
    body: JSON.stringify(body),
  })
}

async function userByUsername(admin, username) {
  try {
    return await admin
      .collection("users")
      .getFirstListItem('username="' + username + '"')
  } catch {
    try {
      return await admin
        .collection("users")
        .getFirstListItem('email="' + username + '@invite.tripplanner.test"')
    } catch {
      return null
    }
  }
}

describe("POST /api/tp/invite", { skip: !hasPb }, () => {
  let admin
  let fixture

  before(async () => {
    admin = await authAdmin()
    fixture = await ensureReferenceFixture(admin)
  })

  it("a scope owner mints a row with a code, a username, and redeemed unset", async () => {
    const kelby = await authUser(fixture.users.kelby.email, fixture.password)
    const stamp = makeStamp()
    const username = "pat" + stamp
    const res = await postInvite(kelby.authStore.token, {
      username,
      display_name: "Pat " + stamp,
      grants: [{ scope: fixture.scopes.B, role: "member" }],
    })
    const { status, text, body } = await readJson(res)
    assert.equal(status, 200, text)
    assert.ok(body.code, "response must give the code")
    assert.equal(body.username, username)
    const parts = String(body.code).trim().split(/\s+/)
    assert.equal(parts.length, 4)

    const row = await admin
      .collection("invites")
      .getFirstListItem('code="' + body.code + '"')
    assert.equal(isUnsetDate(row.redeemed), true, "redeemed must stay unset")
    assert.ok(relationId(row.user), "invite must name a user")
    const user = await admin.collection("users").getOne(relationId(row.user))
    const uname = String(user.username || "").toLowerCase()
    const email = String(user.email || "").toLowerCase()
    assert.ok(
      uname === username || email.startsWith(username + "@"),
      "invite user must carry the minted username"
    )
    assert.ok(relationId(row.home_scope), "invite must name a home scope")
    const home = await admin.collection("scopes").getOne(relationId(row.home_scope))
    assert.equal(asIdList(home.owners).includes(user.id), true)
    assert.equal(asIdList(home.editors).includes(user.id), true)
    assert.equal(asIdList(home.members).includes(user.id), true)
    const granted = asIdList(row.granted_scopes)
    assert.equal(granted.includes(fixture.scopes.B), true)
    const scopeB = await admin.collection("scopes").getOne(fixture.scopes.B)
    assert.equal(asIdList(scopeB.members).includes(user.id), true)
    assert.equal(relationId(row.created_by), fixture.users.kelby.id)

    const devices = await admin.collection("devices").getFullList()
    assert.equal(
      devices.some((d) => relationId(d.user) === user.id),
      false,
      "mint must not create a devices row"
    )
  })

  it("no client session can list invites, including the owner who minted", async () => {
    const kelby = await authUser(fixture.users.kelby.email, fixture.password)
    const stamp = makeStamp()
    const username = "list" + stamp
    const minted = await postInvite(kelby.authStore.token, {
      username,
      display_name: "List " + stamp,
      grants: [{ scope: fixture.scopes.D, role: "member" }],
    })
    const { status, text, body } = await readJson(minted)
    assert.equal(status, 200, text)
    const row = await admin
      .collection("invites")
      .getFirstListItem('code="' + body.code + '"')

    const sessions = [
      kelby,
      await authUser(fixture.users.jill.email, fixture.password),
      await authUser(fixture.users.clint.email, fixture.password),
      makeClient(),
    ]
    for (const pb of sessions) {
      await assert.rejects(
        () => pb.collection("invites").getFullList(),
        (err) => {
          const s = statusOf(err)
          assert.ok(s === 403 || s === 404, "list expected 403/404, got " + s)
          return true
        }
      )
      await assert.rejects(
        () => pb.collection("invites").getOne(row.id),
        (err) => {
          const s = statusOf(err)
          assert.ok(s === 403 || s === 404, "view expected 403/404, got " + s)
          return true
        }
      )
    }
  })

  it("a second mint for the same user is allowed and redeemed stays null", async () => {
    const kelby = await authUser(fixture.users.kelby.email, fixture.password)
    const stamp = makeStamp()
    const username = "same" + stamp
    const first = await postInvite(kelby.authStore.token, {
      username,
      display_name: "Same " + stamp,
      grants: [{ scope: fixture.scopes.D, role: "member" }],
    })
    const aRes = await readJson(first)
    assert.equal(aRes.status, 200, aRes.text)
    const a = aRes.body
    const second = await postInvite(kelby.authStore.token, {
      username,
      display_name: "Same " + stamp,
      grants: [{ scope: fixture.scopes.D, role: "member" }],
    })
    const bRes = await readJson(second)
    assert.equal(bRes.status, 200, bRes.text)
    const b = bRes.body
    assert.notEqual(a.code, b.code)
    assert.equal(b.username, username)
    const rowA = await admin
      .collection("invites")
      .getFirstListItem('code="' + a.code + '"')
    const rowB = await admin
      .collection("invites")
      .getFirstListItem('code="' + b.code + '"')
    assert.equal(isUnsetDate(rowA.redeemed), true)
    assert.equal(isUnsetDate(rowB.redeemed), true)
    assert.equal(relationId(rowA.user), relationId(rowB.user))
    assert.equal(relationId(rowA.home_scope), relationId(rowB.home_scope))
  })

  it("refuses an unauthenticated post", async () => {
    const res = await postInvite(null, {
      username: "anon" + makeStamp(),
      grants: [{ scope: fixture.scopes.B, role: "member" }],
    })
    assert.ok(res.status === 401 || res.status === 403, "got " + res.status)
  })

  it("refuses a non-owner member of a named scope", async () => {
    const jill = await authUser(fixture.users.jill.email, fixture.password)
    const stamp = makeStamp()
    const username = "jillx" + stamp
    const res = await postInvite(jill.authStore.token, {
      username,
      display_name: "Jill X " + stamp,
      grants: [{ scope: fixture.scopes.B, role: "member" }],
    })
    assert.ok(res.status === 403 || res.status === 400, "got " + res.status)
    assert.equal(await userByUsername(admin, username), null)
  })

  it("rejects a partial grant and writes no user, home scope, membership, or invite", async () => {
    const kelby = await authUser(fixture.users.kelby.email, fixture.password)
    const stamp = makeStamp()
    const username = "part" + stamp
    const beforeB = await admin.collection("scopes").getOne(fixture.scopes.B)
    const beforeMembers = asIdList(beforeB.members).slice().sort()
    const res = await postInvite(kelby.authStore.token, {
      username,
      display_name: "Part " + stamp,
      grants: [
        { scope: fixture.scopes.B, role: "member" },
        { scope: fixture.scopes.C, role: "member" },
      ],
    })
    assert.ok(res.status === 403 || res.status === 400, "got " + res.status)
    assert.equal(await userByUsername(admin, username), null)
    const afterB = await admin.collection("scopes").getOne(fixture.scopes.B)
    assert.deepEqual(asIdList(afterB.members).slice().sort(), beforeMembers)
    const invites = await admin.collection("invites").getFullList()
    assert.equal(
      invites.some((r) => String(r.code || "").includes(username)),
      false
    )
  })

  it("does not expose POST /api/tp/register", async () => {
    const res = await fetch(URL + "/api/tp/register", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ username: "x", code: "a b c d" }),
    })
    assert.ok(
      res.status === 404 || res.status === 405,
      "register must stay unbuilt, got " + res.status
    )
  })
})
