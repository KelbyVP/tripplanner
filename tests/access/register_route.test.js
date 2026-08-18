/**
 * Live register route: POST /api/tp/register with no auth.
 * Redeem stamps invites.redeemed and writes one devices row.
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

const MSG_UNKNOWN = "We do not know that code. Check each word."
const MSG_REDEEMED = "That code was already used."
const MSG_USERNAME = "This code is for a different traveler."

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

function isUnsetDate(value) {
  return value == null || value === ""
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

async function postRegister(body, token) {
  const headers = { "Content-Type": "application/json" }
  if (token) headers.Authorization = token
  return fetch(URL + "/api/tp/register", {
    method: "POST",
    headers,
    body: JSON.stringify(body),
  })
}

async function mintInvite(admin, fixture, username) {
  const kelby = await authUser(fixture.users.kelby.email, fixture.password)
  const stamp = username.replace(/^[a-z]+/, "")
  const minted = await postInvite(kelby.authStore.token, {
    username,
    display_name: "Reg " + stamp,
    grants: [{ scope: fixture.scopes.D, role: "member" }],
  })
  const { status, text, body } = await readJson(minted)
  assert.equal(status, 200, text)
  const row = await admin
    .collection("invites")
    .getFirstListItem('code="' + body.code + '"')
  const user = await admin.collection("users").getOne(relationId(row.user))
  return { code: body.code, username: body.username, row, user }
}

function jwtPayload(token) {
  const part = String(token || "").split(".")[1]
  if (!part) return null
  const padded = part.replace(/-/g, "+").replace(/_/g, "/") + "==="
  return JSON.parse(Buffer.from(padded, "base64").toString("utf8"))
}

describe("POST /api/tp/register", { skip: !hasPb }, () => {
  let admin
  let fixture

  before(async () => {
    admin = await authAdmin()
    fixture = await ensureReferenceFixture(admin)
  })

  it("posts username and a valid code and lands a device with user set and redeemed stamped", async () => {
    const stamp = makeStamp()
    const username = "regok" + stamp
    const minted = await mintInvite(admin, fixture, username)
    const devicesBefore = await admin.collection("devices").getFullList()
    const priorCount = devicesBefore.filter(
      (d) => relationId(d.user) === minted.user.id
    ).length

    const res = await postRegister({
      username,
      code: minted.code,
      label: "Jill phone",
      platform: "android",
    })
    const { status, text, body } = await readJson(res)
    assert.equal(status, 200, text)
    assert.ok(body.token, "response must give a token")
    assert.ok(body.device, "response must give the device id")

    const invite = await admin.collection("invites").getOne(minted.row.id)
    assert.equal(isUnsetDate(invite.redeemed), false, "redeemed must be stamped")

    const devices = await admin.collection("devices").getFullList()
    const mine = devices.filter((d) => relationId(d.user) === minted.user.id)
    assert.equal(mine.length, priorCount + 1, "exactly one new devices row")
    const device = mine.find((d) => d.id === body.device) || mine[mine.length - 1]
    assert.equal(relationId(device.user), minted.user.id)
    assert.equal(device.id, body.device)
    assert.equal(device.label, "Jill phone")
    assert.equal(device.platform, "android")

    const asUser = makeClient()
    asUser.authStore.save(body.token, { id: minted.user.id })
    const me = await asUser.collection("users").getOne(minted.user.id)
    assert.equal(me.id, minted.user.id)

    const listed = await asUser.collection("devices").getFullList()
    assert.equal(
      listed.some((d) => d.id === body.device),
      true,
      "token must see the new device"
    )

    const payload = jwtPayload(body.token)
    assert.ok(payload, "token must be a JWT")
    assert.equal(payload.id, minted.user.id)
    assert.equal(payload.refreshable, false)
    const now = Math.floor(Date.now() / 1000)
    const yearSec = 365 * 24 * 60 * 60
    assert.ok(
      payload.exp - now > yearSec,
      "exp must be years ahead, got " + (payload.exp - now) + "s"
    )
    assert.ok(
      payload.exp - now < 4 * yearSec,
      "exp must stay under the TokenConfig max"
    )

    const afterMembers = asIdList(
      (await admin.collection("scopes").getOne(fixture.scopes.D)).members
    )
    assert.equal(afterMembers.includes(minted.user.id), true)
  })

  it("refuses a re-post of the same code and writes no second device", async () => {
    const stamp = makeStamp()
    const username = "repost" + stamp
    const minted = await mintInvite(admin, fixture, username)
    const first = await postRegister({
      username,
      code: minted.code,
      label: "first",
      platform: "desktop",
    })
    const a = await readJson(first)
    assert.equal(a.status, 200, a.text)
    const devicesAfterFirst = await admin.collection("devices").getFullList()
    const countAfterFirst = devicesAfterFirst.filter(
      (d) => relationId(d.user) === minted.user.id
    ).length

    const second = await postRegister({
      username,
      code: minted.code,
      label: "second",
      platform: "desktop",
    })
    const b = await readJson(second)
    assert.ok(b.status >= 400, "re-post must fail, got " + b.status)
    assert.match(String(b.body && b.body.message ? b.body.message : b.text), new RegExp(MSG_REDEEMED.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")))

    const devices = await admin.collection("devices").getFullList()
    const mine = devices.filter((d) => relationId(d.user) === minted.user.id)
    assert.equal(mine.length, countAfterFirst, "re-post must not add a devices row")
  })

  it("succeeds with no Authorization header (unauthenticated POST)", async () => {
    const stamp = makeStamp()
    const username = "anonr" + stamp
    const minted = await mintInvite(admin, fixture, username)
    const res = await fetch(URL + "/api/tp/register", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        username,
        code: minted.code,
        label: "guest device",
        platform: "other",
      }),
    })
    const { status, text, body } = await readJson(res)
    assert.equal(status, 200, text)
    assert.ok(body.token)
    assert.ok(body.device)
  })

  it("matches a code without case and without extra whitespace", async () => {
    const stamp = makeStamp()
    const username = "casew" + stamp
    const minted = await mintInvite(admin, fixture, username)
    const noisy = "  " + String(minted.code).toUpperCase().split(" ").join("   ") + "  "
    const res = await postRegister({
      username,
      code: noisy,
      label: "noisy",
      platform: "camera",
    })
    const { status, text, body } = await readJson(res)
    assert.equal(status, 200, text)
    assert.ok(body.device)
  })

  it("refuses an unknown code with the closed message", async () => {
    const res = await postRegister({
      username: "nobody",
      code: "zzzz yyyy xxxx wwww",
      label: "x",
      platform: "android",
    })
    const { status, body, text } = await readJson(res)
    assert.ok(status >= 400, "got " + status + " " + text)
    assert.match(String(body && body.message ? body.message : text), new RegExp(MSG_UNKNOWN.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")))
  })

  it("refuses a username mismatch with the closed message", async () => {
    const stamp = makeStamp()
    const username = "misu" + stamp
    const minted = await mintInvite(admin, fixture, username)
    const res = await postRegister({
      username: "other" + stamp,
      code: minted.code,
      label: "x",
      platform: "android",
    })
    const { status, body, text } = await readJson(res)
    assert.ok(status >= 400, "got " + status + " " + text)
    assert.match(String(body && body.message ? body.message : text), new RegExp(MSG_USERNAME.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")))
    const invite = await admin.collection("invites").getOne(minted.row.id)
    assert.equal(isUnsetDate(invite.redeemed), true)
    const devices = await admin.collection("devices").getFullList()
    assert.equal(
      devices.some((d) => relationId(d.user) === minted.user.id),
      false
    )
  })

  it("refuses a missing username or code", async () => {
    const stamp = makeStamp()
    const username = "miss" + stamp
    const minted = await mintInvite(admin, fixture, username)
    const noUser = await readJson(
      await postRegister({ code: minted.code, label: "x", platform: "android" })
    )
    assert.ok(noUser.status >= 400, "missing username got " + noUser.status)
    const noCode = await readJson(
      await postRegister({ username, label: "x", platform: "android" })
    )
    assert.ok(noCode.status >= 400, "missing code got " + noCode.status)
    const invite = await admin.collection("invites").getOne(minted.row.id)
    assert.equal(isUnsetDate(invite.redeemed), true)
  })

  it("mint still creates no devices row", async () => {
    const kelby = await authUser(fixture.users.kelby.email, fixture.password)
    const stamp = makeStamp()
    const username = "nodev" + stamp
    const minted = await postInvite(kelby.authStore.token, {
      username,
      display_name: "No Dev " + stamp,
      grants: [{ scope: fixture.scopes.D, role: "member" }],
    })
    const { status, text, body } = await readJson(minted)
    assert.equal(status, 200, text)
    const row = await admin
      .collection("invites")
      .getFirstListItem('code="' + body.code + '"')
    const userId = relationId(row.user)
    const devices = await admin.collection("devices").getFullList()
    assert.equal(
      devices.some((d) => relationId(d.user) === userId),
      false,
      "mint must not create a devices row"
    )
  })
})
