/**
 * Live schema: a parent delete removes the child row.
 * A required relation without cascadeDelete refuses the parent delete.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import {
  hasPb,
  authAdmin,
  createUser,
  createScope,
  createTrip,
  createDay,
  makeStamp,
} from "../support/harness.js"

function relationId(value) {
  if (!value) return null
  if (typeof value === "string") return value
  return value.id || null
}

async function leftoverOrNull(pb, collection, id) {
  try {
    return await pb.collection(collection).getOne(id)
  } catch (err) {
    const status = err?.status || err?.response?.status || 0
    if (status === 404) return null
    throw err
  }
}

describe("schema cascadeDelete", { skip: !hasPb }, () => {
  let pb
  let user
  let scope
  let trip
  let stamp

  before(async () => {
    pb = await authAdmin()
    stamp = makeStamp()
    user = await createUser(pb, {
      email: `cascade-${stamp}@tripplanner.test`,
      password: "TestPass-Cascade-2026!",
      displayName: "Cascade Delete",
    })
    scope = await createScope(pb, {
      label: `cascade-scope-${stamp}`,
      members: [user.id],
      editors: [user.id],
      owners: [user.id],
    })
    trip = await createTrip(pb, {
      scope: scope.id,
      created_by: user.id,
      type: "cruise",
      name: `cascade-trip-${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
  })

  it("deleting a day cascades to its occasion rather than orphaning", async () => {
    const day = await createDay(pb, {
      scope: scope.id,
      trip: trip.id,
      created_by: user.id,
      date: "2026-09-27",
      kind: "sea",
      segment_time_offset_min: -180,
    })
    const occasion = await pb.collection("occasions").create({
      scope: scope.id,
      day: day.id,
      created_by: user.id,
      kind: "other",
      label: `cascade-occ-${stamp}`,
    })
    await pb.collection("days").delete(day.id)
    const leftover = await leftoverOrNull(pb, "occasions", occasion.id)
    assert.equal(
      leftover,
      null,
      leftover
        ? "occasion remained after day delete (day=" +
            relationId(leftover.day) +
            ")"
        : undefined
    )
  })

  it("deleting a memory deletes the album_media row that points at it", async () => {
    const memory = await pb.collection("memories").create({
      scope: scope.id,
      created_by: user.id,
      kind: "note",
      caption: `cascade-mem-${stamp}`,
    })
    const album = await pb.collection("albums").create({
      scope: scope.id,
      created_by: user.id,
      audience_label: `cascade-album-${stamp}`,
    })
    const join = await pb.collection("album_media").create({
      album: album.id,
      memory: memory.id,
      created_by: user.id,
    })
    await pb.collection("memories").delete(memory.id)
    const leftover = await leftoverOrNull(pb, "album_media", join.id)
    assert.equal(
      leftover,
      null,
      leftover
        ? "album_media remained after memory delete (memory=" +
            relationId(leftover.memory) +
            ")"
        : undefined
    )
  })
})
