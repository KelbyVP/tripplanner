/**
 * Live POST /api/tp/sync/push and the refuse of a raw merge-subject PATCH.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import {
  URL as HARNESS_URL,
  hasPb,
  authAdmin,
  authUser,
  createUser,
  createScope,
  createTrip,
  makeStamp,
  errStatus,
  errText,
} from "../support/harness.js"

const URL = HARNESS_URL || "http://127.0.0.1:18091"
const PASSWORD = "TestPass-SyncPush-2026!"
const SKIP_ROUTE = "this collection updates through POST /api/tp/sync/push"

function relationId(value) {
  if (value == null || value === "") return null
  if (typeof value === "string") return value
  return value.id || null
}

function asList(val) {
  if (!val) return []
  if (Array.isArray(val)) return val
  try {
    const parsed = typeof val === "string" ? JSON.parse(val) : val
    return Array.isArray(parsed) ? parsed : []
  } catch {
    return []
  }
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

async function postPush(token, body) {
  const headers = { "Content-Type": "application/json" }
  if (token) headers.Authorization = token
  return fetch(URL + "/api/tp/sync/push", {
    method: "POST",
    headers,
    body: JSON.stringify(body),
  })
}

describe("POST /api/tp/sync/push", { skip: !hasPb }, () => {
  let admin
  let stamp
  let user
  let member
  let scope
  let trip
  let device
  let device2
  let foreignDevice
  let userPb
  let memberPb

  before(async () => {
    admin = await authAdmin()
    stamp = makeStamp()
    user = await createUser(admin, {
      email: `syncp-${stamp}@tripplanner.test`,
      password: PASSWORD,
      displayName: "Sync Push",
    })
    member = await createUser(admin, {
      email: `syncm-${stamp}@tripplanner.test`,
      password: PASSWORD,
      displayName: "Sync Member",
    })
    const outsider = await createUser(admin, {
      email: `synco-${stamp}@tripplanner.test`,
      password: PASSWORD,
      displayName: "Sync Outsider",
    })
    scope = await createScope(admin, {
      label: `sync-scope-${stamp}`,
      members: [user.id, member.id],
      editors: [user.id],
      owners: [user.id],
    })
    trip = await createTrip(admin, {
      scope: scope.id,
      created_by: user.id,
      type: "cruise",
      name: `sync-trip-${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    device = await admin.collection("devices").create({
      user: user.id,
      label: "phone",
      platform: "android",
      scope: scope.id,
      created_by: user.id,
    })
    device2 = await admin.collection("devices").create({
      user: user.id,
      label: "tablet",
      platform: "desktop",
      scope: scope.id,
      created_by: user.id,
    })
    foreignDevice = await admin.collection("devices").create({
      user: outsider.id,
      label: "other",
      platform: "other",
      scope: scope.id,
      created_by: outsider.id,
    })
    await admin.collection("devices").create({
      user: member.id,
      label: "member-phone",
      platform: "android",
      scope: scope.id,
      created_by: member.id,
    })
    userPb = await authUser(user.email, PASSWORD)
    memberPb = await authUser(member.email, PASSWORD)
  })

  async function createDay(fields) {
    return admin.collection("days").create({
      trip: trip.id,
      date: fields.date || "2026-09-27",
      kind: fields.kind || "port",
      created_by: user.id,
      rev: fields.rev == null ? 1 : fields.rev,
      place_name: fields.place_name,
      country: fields.country,
      segment_time_offset_min:
        fields.segment_time_offset_min == null ? -180 : fields.segment_time_offset_min,
    })
  }

  function pushBody(day, extra) {
    return Object.assign(
      {
        collection: "days",
        uuid: day.id,
        user_id: user.id,
        device_id: device.id,
        updated_at: "2026-08-18T12:00:00.000Z",
        deleted: false,
        base_rev: 1,
        changed: { place_name: "Bedford" },
        base_json: { place_name: "Halifax" },
      },
      extra || {}
    )
  }

  it("posts a field-level envelope and runs a three-way merge (Then-cell 1)", async () => {
    const day = await createDay({ place_name: "Halifax", rev: 1 })
    await admin.collection("days").update(day.id, {
      place_name: "Dartmouth",
      rev: 2,
    })

    const res = await postPush(userPb.authStore.token, pushBody(day))
    const { status, text, body } = await readJson(res)
    assert.equal(status, 200, text)
    assert.equal(body.collection, "days")
    assert.equal(body.uuid, day.id)
    assert.equal(body.rev, 3)
    assert.equal(body.fields.place_name.outcome, "conflict")
    assert.equal(asList(body.contested_fields).includes("place_name"), true)

    const stored = await admin.collection("days").getOne(day.id)
    assert.equal(stored.place_name, "Dartmouth")
    assert.equal(stored.rev, 3)
    assert.equal(asList(stored.contested_fields).includes("place_name"), true)

    const rows = await admin.collection("conflicts").getFullList({
      filter: `entity_ref="days/${day.id}" && field="place_name"`,
    })
    assert.equal(rows.length, 1)
    const versions = asList(rows[0].versions)
    const values = versions.map((v) => v && v.value)
    assert.equal(values.includes("Dartmouth"), true)
    assert.equal(values.includes("Bedford"), true)
    assert.equal(values.includes("Halifax"), false)
    assert.ok(versions.every((v) => v && v.by))
    assert.ok(body.conflicts && body.conflicts[0] && body.conflicts[0].id)
  })

  it("refuses an SDK PATCH of a merge subject and accepts PUT 403/404/405 (Then-cell 2)", async () => {
    const day = await createDay({ place_name: "Halifax", rev: 1 })
    await assert.rejects(
      () => userPb.collection("days").update(day.id, { place_name: "Overwrite" }),
      (err) => {
        assert.equal(errStatus(err), 403, errText(err))
        assert.match(
          errText(err),
          new RegExp(SKIP_ROUTE.replace(/[.*+?^${}()|[\]\\]/g, "\\$&"), "i")
        )
        return true
      }
    )
    const put = await fetch(URL + "/api/collections/days/records/" + day.id, {
      method: "PUT",
      headers: {
        Authorization: userPb.authStore.token,
        "Content-Type": "application/json",
      },
      body: JSON.stringify({ place_name: "Overwrite" }),
    })
    assert.ok(
      [403, 404, 405].includes(put.status),
      "PUT must be 403, 404, or 405, got " + put.status
    )
    const stored = await admin.collection("days").getOne(day.id)
    assert.equal(stored.place_name, "Halifax")
  })

  it("applies a sequential write when base_rev equals rev", async () => {
    const day = await createDay({ place_name: "Halifax", rev: 1 })
    const res = await postPush(
      userPb.authStore.token,
      pushBody(day, {
        base_rev: 1,
        changed: { place_name: "Bedford" },
      })
    )
    const { status, text, body } = await readJson(res)
    assert.equal(status, 200, text)
    assert.equal(body.fields.place_name.outcome, "applied")
    const stored = await admin.collection("days").getOne(day.id)
    assert.equal(stored.place_name, "Bedford")
    assert.equal(stored.rev, 2)
    assert.equal(asList(stored.contested_fields).includes("place_name"), false)
  })

  it("applies an independent field and keeps the other", async () => {
    const day = await createDay({
      place_name: "Halifax",
      country: "Canada",
      rev: 1,
      date: "2026-09-28",
    })
    await admin.collection("days").update(day.id, { country: "US", rev: 2 })
    const res = await postPush(
      userPb.authStore.token,
      pushBody(day, {
        base_rev: 1,
        changed: { place_name: "Bedford" },
        base_json: { place_name: "Halifax" },
      })
    )
    const { status, text, body } = await readJson(res)
    assert.equal(status, 200, text)
    assert.equal(body.fields.place_name.outcome, "applied")
    const stored = await admin.collection("days").getOne(day.id)
    assert.equal(stored.place_name, "Bedford")
    assert.equal(stored.country, "US")
    assert.equal(asList(stored.contested_fields).length, 0)
  })

  it("applies a convergent value with no conflict", async () => {
    const day = await createDay({
      place_name: "Halifax",
      rev: 1,
      date: "2026-09-29",
    })
    await admin.collection("days").update(day.id, {
      place_name: "Dartmouth",
      rev: 2,
    })
    const res = await postPush(
      userPb.authStore.token,
      pushBody(day, {
        base_rev: 1,
        changed: { place_name: "Dartmouth" },
        base_json: { place_name: "Halifax" },
      })
    )
    const { status, text, body } = await readJson(res)
    assert.equal(status, 200, text)
    assert.equal(body.fields.place_name.outcome, "convergent")
    const stored = await admin.collection("days").getOne(day.id)
    assert.equal(stored.place_name, "Dartmouth")
    assert.equal(asList(stored.contested_fields).length, 0)
    const rows = await admin.collection("conflicts").getFullList({
      filter: `entity_ref="days/${day.id}" && field="place_name"`,
    })
    assert.equal(rows.length, 0)
  })

  it("refuses an unauthenticated POST", async () => {
    const day = await createDay({
      place_name: "Halifax",
      rev: 1,
      date: "2026-09-30",
    })
    const res = await postPush(null, pushBody(day))
    const { status } = await readJson(res)
    assert.ok(status === 401 || status === 403, "got " + status)
  })

  it("refuses a superuser token", async () => {
    const day = await createDay({
      place_name: "Halifax",
      rev: 1,
      date: "2026-10-01",
    })
    const res = await postPush(admin.authStore.token, pushBody(day))
    const { status } = await readJson(res)
    assert.equal(status, 403)
    const stored = await admin.collection("days").getOne(day.id)
    assert.equal(stored.place_name, "Halifax")
  })

  it("refuses a foreign device_id or a mismatched user_id", async () => {
    const day = await createDay({
      place_name: "Halifax",
      rev: 1,
      date: "2026-10-02",
    })
    const foreign = await readJson(
      await postPush(
        userPb.authStore.token,
        pushBody(day, { device_id: foreignDevice.id })
      )
    )
    assert.equal(foreign.status, 403)
    const mismatch = await readJson(
      await postPush(
        userPb.authStore.token,
        pushBody(day, { user_id: member.id })
      )
    )
    assert.equal(mismatch.status, 403)
    const stored = await admin.collection("days").getOne(day.id)
    assert.equal(stored.place_name, "Halifax")
    assert.equal(stored.rev, 1)
  })

  it("refuses a member who is not an editor and writes nothing", async () => {
    const day = await createDay({
      place_name: "Halifax",
      rev: 1,
      date: "2026-10-03",
    })
    const memberDevice = (
      await admin.collection("devices").getFullList({
        filter: `user="${member.id}"`,
      })
    )[0]
    const res = await postPush(
      memberPb.authStore.token,
      pushBody(day, {
        user_id: member.id,
        device_id: memberDevice.id,
      })
    )
    const { status } = await readJson(res)
    assert.equal(status, 403)
    const stored = await admin.collection("days").getOne(day.id)
    assert.equal(stored.place_name, "Halifax")
    assert.equal(stored.rev, 1)
  })

  it("conflicts the same user on two devices (C35)", async () => {
    const day = await createDay({
      place_name: "Halifax",
      rev: 1,
      date: "2026-10-04",
    })
    const first = await readJson(
      await postPush(
        userPb.authStore.token,
        pushBody(day, {
          base_rev: 1,
          changed: { place_name: "Bedford" },
        })
      )
    )
    assert.equal(first.status, 200, first.text)
    assert.equal(first.body.fields.place_name.outcome, "applied")
    const second = await readJson(
      await postPush(
        userPb.authStore.token,
        pushBody(day, {
          device_id: device2.id,
          base_rev: 1,
          changed: { place_name: "Dartmouth" },
          base_json: { place_name: "Halifax" },
        })
      )
    )
    assert.equal(second.status, 200, second.text)
    assert.equal(second.body.fields.place_name.outcome, "conflict")
    const stored = await admin.collection("days").getOne(day.id)
    assert.equal(stored.place_name, "Bedford")
    assert.equal(asList(stored.contested_fields).includes("place_name"), true)
  })

  it("lets a superuser PATCH of days still reach denorm", async () => {
    const day = await createDay({
      place_name: "Halifax",
      rev: 1,
      date: "2026-10-05",
    })
    const other = await createScope(admin, {
      label: `sync-other-${stamp}`,
      members: [user.id],
      editors: [user.id],
      owners: [user.id],
    })
    await assert.rejects(
      () => admin.collection("days").update(day.id, { scope: other.id }),
      (err) => /cannot be changed/.test(errText(err))
    )
  })

  it("lets a member PATCH of conflicts still succeed (T6)", async () => {
    const row = await admin.collection("conflicts").create({
      scope: scope.id,
      created_by: user.id,
      entity_ref: `days/t6-${stamp}`,
      field: "country",
      versions: [
        {
          rev: 1,
          value: "CA",
          by: user.id,
          at: "2026-08-18T00:00:00Z",
          device_id: device.id,
        },
      ],
    })
    const updated = await userPb.collection("conflicts").update(row.id, {
      resolution: "keep-t6",
    })
    assert.equal(updated.resolution, "keep-t6")
  })

  it("does not sequential-apply an already-contested field", async () => {
    const day = await createDay({
      place_name: "Halifax",
      rev: 1,
      date: "2026-10-06",
    })
    await admin.collection("days").update(day.id, {
      place_name: "Dartmouth",
      rev: 2,
    })
    const first = await readJson(await postPush(userPb.authStore.token, pushBody(day)))
    assert.equal(first.status, 200, first.text)
    assert.equal(first.body.rev, 3)
    const second = await readJson(
      await postPush(
        userPb.authStore.token,
        pushBody(day, {
          base_rev: 3,
          changed: { place_name: "Halifax" },
          base_json: { place_name: "Dartmouth" },
        })
      )
    )
    assert.equal(second.status, 200, second.text)
    const stored = await admin.collection("days").getOne(day.id)
    assert.equal(stored.place_name, "Dartmouth")
    assert.equal(asList(stored.contested_fields).includes("place_name"), true)
    const rows = await admin.collection("conflicts").getFullList({
      filter: `entity_ref="days/${day.id}" && field="place_name"`,
    })
    assert.equal(rows.length, 1)
    const values = asList(rows[0].versions).map((v) => v && v.value)
    assert.equal(values.includes("Halifax"), true)
    assert.equal(values.includes("Dartmouth"), true)
    assert.equal(values.includes("Bedford"), true)
  })
})
