/**
 * Live days.segment_time_offset_min presence. Superuser HTTP and push create.
 * Do not use harness createDay here: a helper that fills the field would hide omit.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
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
const PASSWORD = "TestPass-DaysOffset-2026!"
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")

function fieldByName(col, name) {
  return (col.fields || []).find((f) => f.name === name) || null
}

async function leftoverOrNull(pb, id) {
  try {
    return await pb.collection("days").getOne(id)
  } catch (err) {
    const status = errStatus(err)
    if (status === 404) return null
    throw err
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

function hasToken(text) {
  return /days\.segment_time_offset_min is required/i.test(String(text || ""))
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

function makeId(prefix, stamp) {
  const raw = (prefix + stamp + "000000000000000").replace(/[^a-z0-9]/gi, "0").toLowerCase()
  return raw.slice(0, 15)
}

describe("days.segment_time_offset_min presence", { skip: !hasPb }, () => {
  let pb
  let user
  let scope
  let trip
  let stamp
  let device
  let userPb

  before(async () => {
    pb = await authAdmin()
    stamp = makeStamp()
    user = await createUser(pb, {
      email: `offset-${stamp}@tripplanner.test`,
      password: PASSWORD,
      displayName: "Days Offset",
    })
    scope = await createScope(pb, {
      label: `offset-scope-${stamp}`,
      members: [user.id],
      editors: [user.id],
      owners: [user.id],
    })
    trip = await createTrip(pb, {
      scope: scope.id,
      created_by: user.id,
      type: "cruise",
      name: `offset-trip-${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    device = await pb.collection("devices").create({
      user: user.id,
      label: "phone",
      platform: "android",
      scope: scope.id,
      created_by: user.id,
    })
    userPb = await authUser(user.email, PASSWORD)
  })

  it("refuses a days create that omits the key (Then-cell)", async () => {
    await assert.rejects(
      () =>
        pb.collection("days").create({
          trip: trip.id,
          date: "2027-01-01",
          kind: "sea",
          created_by: user.id,
        }),
      (err) => errStatus(err) === 400 && hasToken(errText(err))
    )
  })

  it("stores an explicit 0 (Then-cell)", async () => {
    const day = await pb.collection("days").create({
      trip: trip.id,
      date: "2027-01-02",
      kind: "sea",
      created_by: user.id,
      segment_time_offset_min: 0,
    })
    assert.equal(day.segment_time_offset_min, 0)
  })

  it("stores a negative integer (expected)", async () => {
    const day = await pb.collection("days").create({
      trip: trip.id,
      date: "2027-01-03",
      kind: "sea",
      created_by: user.id,
      segment_time_offset_min: -240,
    })
    assert.equal(day.segment_time_offset_min, -240)
  })

  it("keeps a stored 0 when a PATCH omits the key (edge)", async () => {
    const day = await pb.collection("days").create({
      trip: trip.id,
      date: "2027-01-04",
      kind: "sea",
      created_by: user.id,
      segment_time_offset_min: 0,
    })
    const updated = await pb.collection("days").update(day.id, {
      place_name: "Azores",
    })
    assert.equal(updated.segment_time_offset_min, 0)
  })

  it("refuses a push create with null (error)", async () => {
    const uuid = makeId("offnull", stamp)
    const res = await postPush(userPb.authStore.token, {
      collection: "days",
      uuid,
      user_id: user.id,
      device_id: device.id,
      updated_at: "2026-08-18T12:00:00.000Z",
      deleted: false,
      base_rev: 0,
      changed: {
        trip: trip.id,
        date: "2027-01-05",
        kind: "sea",
        segment_time_offset_min: null,
      },
    })
    const { status, text } = await readJson(res)
    assert.equal(status, 400, text)
    assert.ok(hasToken(text), text)
    assert.equal(await leftoverOrNull(pb, uuid), null)
  })

  it("refuses a push create with a non-number (error)", async () => {
    const uuid = makeId("offeast", stamp)
    const res = await postPush(userPb.authStore.token, {
      collection: "days",
      uuid,
      user_id: user.id,
      device_id: device.id,
      updated_at: "2026-08-18T12:00:00.000Z",
      deleted: false,
      base_rev: 0,
      changed: {
        trip: trip.id,
        date: "2027-01-06",
        kind: "sea",
        segment_time_offset_min: "east",
      },
    })
    const { status, text } = await readJson(res)
    assert.equal(status, 400, text)
    assert.ok(hasToken(text), text)
    assert.equal(await leftoverOrNull(pb, uuid), null)
  })

  it("refuses a push merge to null and keeps the stored value (error)", async () => {
    const day = await pb.collection("days").create({
      trip: trip.id,
      date: "2027-01-07",
      kind: "sea",
      created_by: user.id,
      segment_time_offset_min: -180,
      rev: 1,
    })
    const res = await postPush(userPb.authStore.token, {
      collection: "days",
      uuid: day.id,
      user_id: user.id,
      device_id: device.id,
      updated_at: "2026-08-18T12:00:00.000Z",
      deleted: false,
      base_rev: 1,
      changed: { segment_time_offset_min: null },
      base_json: { segment_time_offset_min: -180 },
    })
    const { status, text } = await readJson(res)
    assert.equal(status, 400, text)
    assert.ok(hasToken(text), text)
    const stored = await pb.collection("days").getOne(day.id)
    assert.equal(stored.segment_time_offset_min, -180)
  })

  it("keeps the live field optional (expected)", async () => {
    const col = await pb.collections.getOne("days")
    const field = fieldByName(col, "segment_time_offset_min")
    assert.ok(field, "segment_time_offset_min missing on days")
    assert.equal(field.type, "number")
    assert.equal(field.required, false)
  })

  it("pins 002 at required: false (expected)", () => {
    const src = readFileSync(
      join(root, "pb/pb_migrations/002_collections.js"),
      "utf8"
    )
    const match = src.match(
      /\{\s*type:\s*"number",\s*name:\s*"segment_time_offset_min",\s*required:\s*false\s*\}/
    )
    assert.ok(match, "002_collections.js must keep segment_time_offset_min required: false")
  })

  it("refuses a push create that omits the key (error)", async () => {
    const uuid = makeId("offomit", stamp)
    const res = await postPush(userPb.authStore.token, {
      collection: "days",
      uuid,
      user_id: user.id,
      device_id: device.id,
      updated_at: "2026-08-18T12:00:00.000Z",
      deleted: false,
      base_rev: 0,
      changed: {
        trip: trip.id,
        date: "2027-01-08",
        kind: "sea",
      },
    })
    const { status, text } = await readJson(res)
    assert.equal(status, 400, text)
    assert.ok(hasToken(text), text)
    const leftover = await leftoverOrNull(pb, uuid)
    assert.equal(leftover, null)
  })

  it("stores a push create with explicit 0 (expected)", async () => {
    const uuid = makeId("offzero", stamp)
    const res = await postPush(userPb.authStore.token, {
      collection: "days",
      uuid,
      user_id: user.id,
      device_id: device.id,
      updated_at: "2026-08-18T12:00:00.000Z",
      deleted: false,
      base_rev: 0,
      changed: {
        trip: trip.id,
        date: "2027-01-09",
        kind: "sea",
        segment_time_offset_min: 0,
      },
    })
    const { status, text } = await readJson(res)
    assert.equal(status, 200, text)
    const stored = await pb.collection("days").getOne(uuid)
    assert.equal(stored.segment_time_offset_min, 0)
  })
})
