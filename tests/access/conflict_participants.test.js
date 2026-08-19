/**
 * Live writes: conflicts.participants is the union of versions[].by.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import {
  hasPb,
  authAdmin,
  authUser,
  createUser,
  createScope,
  makeStamp,
  errText,
} from "../support/harness.js"

function asIdList(val) {
  if (!val) return []
  const list = Array.isArray(val) ? val : [val]
  return list
    .map((v) => (v && typeof v === "object" ? v.id : v))
    .filter(Boolean)
    .map(String)
}

describe("conflicts.participants from versions", { skip: !hasPb }, () => {
  let admin
  let kelby
  let jill
  let scope
  let stamp
  const password = "TestPass-Conflict-2026!"

  before(async () => {
    admin = await authAdmin()
    stamp = makeStamp()
    kelby = await createUser(admin, {
      email: `conflict-k-${stamp}@tripplanner.test`,
      password,
      displayName: "Conflict Kelby",
    })
    jill = await createUser(admin, {
      email: `conflict-j-${stamp}@tripplanner.test`,
      password,
      displayName: "Conflict Jill",
    })
    scope = await createScope(admin, {
      label: `conflict-scope-${stamp}`,
      members: [kelby.id, jill.id],
      editors: [kelby.id, jill.id],
      owners: [kelby.id],
    })
  })

  it("appends a second traveler and holds both in participants (expected)", async () => {
    const row = await admin.collection("conflicts").create({
      scope: scope.id,
      created_by: kelby.id,
      entity_ref: `days/day-${stamp}`,
      field: "place_name",
      versions: [
        {
          rev: 1,
          value: "Motril",
          by: kelby.id,
          at: "2026-08-18T00:00:00Z",
          device_id: "dev-k",
        },
      ],
    })
    assert.deepEqual(asIdList(row.participants), [kelby.id])

    const updated = await admin.collection("conflicts").update(row.id, {
      versions: [
        {
          rev: 1,
          value: "Motril",
          by: kelby.id,
          at: "2026-08-18T00:00:00Z",
          device_id: "dev-k",
        },
        {
          rev: 2,
          value: "Motril Marina",
          by: jill.id,
          at: "2026-08-18T00:01:00Z",
          device_id: "dev-j",
        },
      ],
    })
    const both = asIdList(updated.participants)
    assert.equal(both.length, 2)
    assert.ok(both.includes(kelby.id), "first writer missing from participants")
    assert.ok(both.includes(jill.id), "second writer missing from participants")
  })

  it("keeps only the first writer when versions names one user (expected)", async () => {
    const row = await admin.collection("conflicts").create({
      scope: scope.id,
      created_by: kelby.id,
      entity_ref: `days/solo-${stamp}`,
      field: "label",
      versions: [{ rev: 1, value: "sea", by: kelby.id }],
    })
    assert.deepEqual(asIdList(row.participants), [kelby.id])
  })

  it("overwrites a stale participants list from versions (expected)", async () => {
    const row = await admin.collection("conflicts").create({
      scope: scope.id,
      created_by: kelby.id,
      entity_ref: `days/stale-${stamp}`,
      field: "notes",
      versions: [{ rev: 1, value: "left", by: kelby.id }],
      participants: [jill.id],
    })
    assert.deepEqual(asIdList(row.participants), [kelby.id])
  })

  it("unions unique by values in first-seen order on a traveler update (expected)", async () => {
    const kelbyPb = await authUser(kelby.email, password)
    const row = await admin.collection("conflicts").create({
      scope: scope.id,
      created_by: kelby.id,
      entity_ref: `days/order-${stamp}`,
      field: "kind",
      versions: [{ rev: 1, value: "port", by: jill.id }],
    })
    const updated = await kelbyPb.collection("conflicts").update(row.id, {
      versions: [
        { rev: 1, value: "port", by: jill.id },
        { rev: 2, value: "sea", by: kelby.id },
        { rev: 3, value: "port", by: jill.id },
      ],
    })
    assert.deepEqual(asIdList(updated.participants), [jill.id, kelby.id])
  })

  it("refuses a versions value that is not an array (error)", async () => {
    await assert.rejects(
      () =>
        admin.collection("conflicts").create({
          scope: scope.id,
          created_by: kelby.id,
          entity_ref: `days/garbage-${stamp}`,
          field: "place_name",
          versions: { by: kelby.id },
        }),
      (err) => /versions must be an array/i.test(errText(err))
    )
  })
})
