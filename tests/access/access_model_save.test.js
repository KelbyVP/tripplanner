/**
 * Live model-path writes. Superuser request hooks skip scope stamp,
 * so app.save() inside PocketBase is what stamps or refuses.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import {
  hasPb,
  authAdmin,
  createUser,
  createScope,
  createTrip,
  makeStamp,
  errText,
} from "../support/harness.js"

describe("access model hooks via live app.save", { skip: !hasPb }, () => {
  let pb
  let user
  let scope
  let trip
  let stamp

  before(async () => {
    pb = await authAdmin()
    stamp = makeStamp()
    user = await createUser(pb, {
      email: `kernel-${stamp}@tripplanner.test`,
      password: "TestPass-Kernel-2026!",
      displayName: "Kernel Save",
    })
    scope = await createScope(pb, {
      label: `kernel-scope-${stamp}`,
      members: [user.id],
      editors: [user.id],
      owners: [user.id],
    })
    trip = await createTrip(pb, {
      scope: scope.id,
      created_by: user.id,
      type: "cruise",
      name: `kernel-trip-${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
  })

  it("refuses a trip create that omits scope (error)", async () => {
    await assert.rejects(
      () =>
        pb.collection("trips").create({
          created_by: user.id,
          type: "cruise",
          name: `kernel-noscope-${stamp}`,
          start: "2026-09-26",
          end: "2026-10-12",
        }),
      (err) => /scope is required/i.test(errText(err))
    )
  })

  it("stamps a day from its parent trip when scope is empty (expected)", async () => {
    const day = await pb.collection("days").create({
      trip: trip.id,
      created_by: user.id,
      date: "2026-09-27",
      kind: "sea",
      segment_time_offset_min: -180,
    })
    const sid = typeof day.scope === "string" ? day.scope : day.scope?.id
    assert.equal(sid, scope.id)
  })

  it("refuses a live scope change (error)", async () => {
    const other = await createScope(pb, {
      label: `kernel-other-${stamp}`,
      members: [user.id],
      editors: [user.id],
      owners: [user.id],
    })
    const day = await pb.collection("days").create({
      trip: trip.id,
      created_by: user.id,
      date: "2026-09-28",
      kind: "sea",
      segment_time_offset_min: -180,
    })
    await assert.rejects(
      () => pb.collection("days").update(day.id, { scope: other.id }),
      (err) => /cannot be changed/.test(errText(err))
    )
  })

  it("refuses an occasion with no day (error)", async () => {
    await assert.rejects(
      () =>
        pb.collection("occasions").create({
          scope: scope.id,
          created_by: user.id,
          kind: "other",
          label: `kernel-occ-${stamp}`,
        }),
      (err) => /occasion\.day is required/i.test(errText(err))
    )
  })
})
