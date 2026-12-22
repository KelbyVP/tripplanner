/**
 * The asset worker account (least privilege, migration 024).
 *
 * The render host's worker is an ordinary `users` row named in the server-only
 * `asset_workers` collection. It is NOT a scope editor or member. Templates T8
 * (artworks, captions) and T8R (trips, days, occasions) add exactly one
 * alternative to T1 for it:
 *
 *   artworks, captions  read + update, never create or delete
 *   trips, days, occasions  read, and only in a scope that holds an artwork or
 *                           caption row; never write
 *
 * Every other caller's outcome is the T1 outcome, which this file proves
 * both statically (the strings, the sync gate) and live.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import {
  hasPb,
  authAdmin,
  authUser,
  createUser,
  createScope,
  createTrip,
  makeStamp,
  errStatus,
  errText,
  DEFAULT_PASSWORD as PASSWORD,
} from "../support/index.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const rules = require(join(root, "host/pb_hooks/collection_rules.js"))
const sync = require(join(root, "host/pb_hooks/shared/sync_lib.js"))
const { AUTH, SM, SE, RULES, TEMPLATE_OF } = rules

describe("asset worker templates (static)", () => {
  it("names the worker and asset-scope atoms (expected)", () => {
    assert.equal(rules.WORKER, "@collection.asset_workers:aw_s.user ?= @request.auth.id")
    assert.equal(rules.WORKER_SCOPE, "@collection.asset_workers:aw_s.scope ?= scope")
    assert.equal(rules.ASSET_ART, "@collection.artworks.scope ?= scope")
    assert.equal(rules.ASSET_CAP, "@collection.captions.scope ?= scope")
  })

  it("T8 reads and updates for a scope-assigned worker, creates and deletes as T1 (expected)", () => {
    const read =
      AUTH +
      " && (" + SM + " || " + rules.WORKER + ")" +
      " && (" + SM + " || " + rules.WORKER_SCOPE + ")"
    assert.equal(RULES.T8.listRule, read)
    assert.equal(RULES.T8.viewRule, read)
    assert.equal(
      RULES.T8.updateRule,
      AUTH +
        " && (" + SE + " || " + rules.WORKER + ")" +
        " && (" + SE + " || " + rules.WORKER_SCOPE + ")"
    )
    assert.equal(RULES.T8.createRule, RULES.T1.createRule)
    assert.equal(RULES.T8.deleteRule, RULES.T1.deleteRule)
  })

  it("T8R reads only assigned scopes where an asset row exists, writes as T1 (expected)", () => {
    const read =
      AUTH +
      " && (" + SM + " || " + rules.WORKER + ")" +
      " && (" + SM + " || " + rules.WORKER_SCOPE + ")" +
      " && (" + SM + " || " + rules.ASSET_ART + " || " + rules.ASSET_CAP + ")"
    assert.equal(RULES.T8R.listRule, read)
    assert.equal(RULES.T8R.viewRule, read)
    assert.equal(RULES.T8R.createRule, RULES.T1.createRule)
    assert.equal(RULES.T8R.updateRule, RULES.T1.updateRule)
    assert.equal(RULES.T8R.deleteRule, RULES.T1.deleteRule)
  })

  it("moves only the five asset-path collections and adds asset_workers T5 (expected)", () => {
    assert.equal(TEMPLATE_OF.artworks, "T8")
    assert.equal(TEMPLATE_OF.captions, "T8")
    assert.equal(TEMPLATE_OF.trips, "T8R")
    assert.equal(TEMPLATE_OF.days, "T8R")
    assert.equal(TEMPLATE_OF.occasions, "T8R")
    assert.equal(TEMPLATE_OF.asset_workers, "T5")
    const touched = new Set(["artworks", "captions", "trips", "days", "occasions", "asset_workers"])
    for (const [name, template] of Object.entries(TEMPLATE_OF)) {
      if (touched.has(name)) continue
      assert.ok(!String(template).startsWith("T8"), name + " must not carry a worker template")
    }
  })

  it("the T1 template itself is unchanged (expected)", () => {
    assert.equal(RULES.T1.listRule, AUTH + " && " + SM)
    assert.equal(RULES.T1.createRule, AUTH + " && " + SE)
    assert.equal(RULES.T1.updateRule, AUTH + " && " + SE)
    assert.equal(RULES.T1.deleteRule, AUTH + " && " + SE)
  })

  it("sync gates give members and editors the T1 answer and never the worker (expected)", () => {
    assert.deepEqual(sync.pullConjuncts("T8"), [
      ["members", "asset_worker"],
      ["members", "asset_worker_scope"],
    ])
    assert.deepEqual(sync.pushConjuncts("T8", "update"), [
      ["editors", "asset_worker"],
      ["editors", "asset_worker_scope"],
    ])
    assert.deepEqual(sync.pushConjuncts("T8", "delete"), [["editors"]])
    assert.deepEqual(sync.pullConjuncts("T8R"), [
      ["members", "asset_worker"],
      ["members", "asset_worker_scope"],
      ["members", "asset_scope", "asset_scope"],
    ])
    assert.deepEqual(sync.pushConjuncts("T8R", "update"), [["editors"]])
    assert.deepEqual(sync.pushConjuncts("T8R", "delete"), [["editors"]])
    for (const t of ["T8", "T8R"]) {
      const pull = sync.pullConjuncts(t)
      assert.equal(sync.satisfiedBy(pull, { members: true }), true, t + " member pull")
      assert.equal(sync.satisfiedBy(pull, {}), false, t + " stranger pull")
      assert.equal(sync.satisfiedBy(sync.pushConjuncts(t, "update"), { editors: true }), true)
      assert.equal(sync.satisfiedBy(sync.pushConjuncts(t, "update"), { members: true }), false)
    }
  })
})

async function denied(fn, statuses = [400, 403, 404]) {
  try {
    await fn()
  } catch (e) {
    assert.ok(statuses.includes(errStatus(e)), errText(e))
    return
  }
  assert.fail("expected the call to be refused")
}

describe("asset worker against PocketBase (live)", { skip: !hasPb }, () => {
  let admin
  let stamp
  const u = {}
  const pbs = {}
  let scopeA
  let scopeB
  let scopeC
  let tripA
  let tripB
  let tripC
  let dayA
  let dayC
  let artA
  let artC
  let capA

  before(async () => {
    admin = await authAdmin()
    stamp = makeStamp()
    for (const key of ["owner", "member", "outsider", "worker", "worker2", "unassigned"]) {
      u[key] = await createUser(admin, {
        email: `aw-${key}-${stamp}@tripplanner.test`,
        password: PASSWORD,
        displayName: `AW ${key}`,
      })
    }

    scopeA = await createScope(admin, {
      label: `aw-a-${stamp}`,
      members: [u.owner.id, u.member.id],
      editors: [u.owner.id],
      owners: [u.owner.id],
      enabled_modules: ["timeline"],
    })
    await admin.collection("asset_workers").create({ user: u.worker.id, scope: scopeA.id })
    await admin.collection("asset_workers").create({ user: u.unassigned.id })
    tripA = await createTrip(admin, {
      scope: scopeA.id,
      created_by: u.owner.id,
      type: "cruise",
      name: `AW A ${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    await admin.collection("scopes").update(scopeA.id, { trip: tripA.id })
    dayA = await admin.collection("days").create({
      scope: scopeA.id,
      created_by: u.owner.id,
      trip: tripA.id,
      date: "2026-09-28",
      kind: "port",
      place_name: `Awport${stamp}`,
      country: `Awland${stamp}`,
      segment_time_offset_min: -180,
    })
    // Day create already inserts the requested postcard. A second create
    // collides on idx_artworks_live (subject_key, role).
    const arts = await admin.collection("artworks").getFullList({
      filter: `scope = "${scopeA.id}"`,
    })
    artA = arts.find((r) => r.role === "postcard" && r.subject_id === dayA.id)
    if (!artA) throw new Error("day create did not insert the requested postcard")
    const caps = await admin.collection("captions").getFullList({
      filter: `scope = "${scopeA.id}"`,
    })
    capA =
      caps[0] ||
      (await admin.collection("captions").create({
        scope: scopeA.id,
        created_by: u.owner.id,
        subject_collection: "days",
        subject_id: dayA.id,
        role: "hero",
      }))

    // Scope B: a trip with no artwork or caption row at all (assigned to worker).
    scopeB = await createScope(admin, {
      label: `aw-b-${stamp}`,
      members: [u.owner.id],
      editors: [u.owner.id],
      owners: [u.owner.id],
      enabled_modules: ["timeline"],
    })
    await admin.collection("asset_workers").create({ user: u.worker.id, scope: scopeB.id })
    tripB = await createTrip(admin, {
      scope: scopeB.id,
      created_by: u.owner.id,
      type: "cruise",
      name: `AW B ${stamp}`,
      start: "2026-11-01",
      end: "2026-11-09",
    })
    for (const c of ["artworks", "captions"]) {
      for (const r of await admin.collection(c).getFullList({ filter: `scope = "${scopeB.id}"` })) {
        await admin.collection(c).delete(r.id)
      }
    }

    // Scope C: another trip WITH an artwork row, assigned ONLY to worker2 (not worker).
    scopeC = await createScope(admin, {
      label: `aw-c-${stamp}`,
      members: [u.owner.id],
      editors: [u.owner.id],
      owners: [u.owner.id],
      enabled_modules: ["timeline"],
    })
    await admin.collection("asset_workers").create({ user: u.worker2.id, scope: scopeC.id })
    tripC = await createTrip(admin, {
      scope: scopeC.id,
      created_by: u.owner.id,
      type: "cruise",
      name: `AW C ${stamp}`,
      start: "2026-12-01",
      end: "2026-12-09",
    })
    await admin.collection("scopes").update(scopeC.id, { trip: tripC.id })
    dayC = await admin.collection("days").create({
      scope: scopeC.id,
      created_by: u.owner.id,
      trip: tripC.id,
      date: "2026-12-03",
      kind: "port",
      place_name: `AwportC${stamp}`,
      country: `AwlandC${stamp}`,
      segment_time_offset_min: -180,
    })
    const artsC = await admin.collection("artworks").getFullList({
      filter: `scope = "${scopeC.id}"`,
    })
    artC = artsC.find((r) => r.role === "postcard" && r.subject_id === dayC.id)
    if (!artC) throw new Error("dayC create did not insert the requested postcard")
    for (const key of Object.keys(u)) pbs[key] = await authUser(u[key].email, PASSWORD)
  })

  // ---- allowed for the worker ----
  it("worker reads and updates an artwork (allowed)", async () => {
    const seen = await pbs.worker.collection("artworks").getOne(artA.id)
    assert.equal(seen.id, artA.id)
    const row = await pbs.worker.collection("artworks").update(artA.id, {
      status: "generating",
      lease_token: "aw-" + stamp,
    })
    assert.equal(row.status, "generating")
  })

  it("worker reads and updates a caption (allowed)", async () => {
    const seen = await pbs.worker.collection("captions").getOne(capA.id)
    assert.equal(seen.id, capA.id)
    const row = await pbs.worker.collection("captions").update(capA.id, { lease_token: "aw-" + stamp })
    assert.equal(row.lease_token, "aw-" + stamp)
  })

  it("worker reads the trip and day behind a requested asset (allowed)", async () => {
    assert.equal((await pbs.worker.collection("trips").getOne(tripA.id)).id, tripA.id)
    assert.equal((await pbs.worker.collection("days").getOne(dayA.id)).id, dayA.id)
  })

  // ---- denied for the worker ----
  it("worker cannot read a trip with no asset row (denied)", async () => {
    await denied(() => pbs.worker.collection("trips").getOne(tripB.id), [404])
    const list = await pbs.worker.collection("trips").getFullList({ filter: `scope = "${scopeB.id}"` })
    assert.equal(list.length, 0)
  })

  it("worker cannot edit or delete a trip or day (denied)", async () => {
    await denied(() => pbs.worker.collection("trips").update(tripA.id, { name: "x" }))
    await denied(() => pbs.worker.collection("trips").delete(tripA.id))
    await denied(() => pbs.worker.collection("days").update(dayA.id, { place_name: "x" }))
  })

  it("worker cannot delete an artwork or a caption (denied)", async () => {
    await denied(() => pbs.worker.collection("artworks").delete(artA.id))
    await denied(() => pbs.worker.collection("captions").delete(capA.id))
  })

  it("worker cannot create an artwork (denied: not a scope member)", async () => {
    await denied(() =>
      pbs.worker.collection("artworks").create({
        scope: scopeA.id,
        created_by: u.worker.id,
        subject_collection: "days",
        subject_id: dayA.id,
        role: "postcard",
      })
    )
  })

  it("worker cannot move an artwork to another scope (denied)", async () => {
    await denied(() => pbs.worker.collection("artworks").update(artA.id, { scope: scopeB.id }))
    assert.equal((await admin.collection("artworks").getOne(artA.id)).scope, scopeA.id)
  })

  it("worker cannot administer users, scopes or the worker list (denied)", async () => {
    await denied(() => pbs.worker.collection("users").update(u.member.id, { display_name: "x" }))
    await denied(() => pbs.worker.collection("users").delete(u.member.id))
    await denied(() =>
      pbs.worker.collection("users").create({
        email: `aw-new-${stamp}@tripplanner.test`,
        password: PASSWORD,
        passwordConfirm: PASSWORD,
      })
    )
    await denied(() => pbs.worker.collection("scopes").update(scopeA.id, { label: "x" }))
    await denied(() => pbs.worker.collection("asset_workers").create({ user: u.outsider.id }))
    assert.deepEqual(
      (await pbs.worker.collection("users").getFullList()).map((r) => r.id),
      [u.worker.id]
    )
    assert.equal((await pbs.worker.collection("scopes").getFullList()).length, 0)
  })

  it("worker reads nothing else in the scope (denied)", async () => {
    const open = new Set(["artworks", "captions", "trips", "days", "occasions", "users"])
    for (const c of Object.keys(TEMPLATE_OF)) {
      if (open.has(c)) continue
      let rows = []
      try {
        rows = await pbs.worker.collection(c).getFullList()
      } catch (e) {
        assert.ok([400, 403, 404].includes(errStatus(e)), c + ": " + errText(e))
      }
      assert.equal(rows.length, 0, c)
    }
  })

  // ---- everyone else unchanged ----
  it("an outsider still reads and writes no asset path row (unchanged)", async () => {
    await denied(() => pbs.outsider.collection("artworks").getOne(artA.id), [404])
    await denied(() => pbs.outsider.collection("captions").getOne(capA.id), [404])
    await denied(() => pbs.outsider.collection("trips").getOne(tripA.id), [404])
    await denied(() => pbs.outsider.collection("artworks").update(artA.id, { status: "failed" }))
    await denied(() => pbs.outsider.collection("asset_workers").getFullList(), [403, 404])
  })

  it("a plain member still reads but does not write (unchanged)", async () => {
    assert.equal((await pbs.member.collection("artworks").getOne(artA.id)).id, artA.id)
    assert.equal((await pbs.member.collection("trips").getOne(tripA.id)).id, tripA.id)
    await denied(() => pbs.member.collection("artworks").update(artA.id, { status: "failed" }))
    await denied(() => pbs.member.collection("captions").update(capA.id, { lease_token: "m" }))
  })

  it("an editor still reads, updates and deletes (unchanged)", async () => {
    // The worker test left this row in `generating` under a live lease.
    // `failed` is a legal exit from that state and does not need the token.
    const row = await pbs.owner.collection("artworks").update(artA.id, { status: "failed" })
    assert.equal(row.status, "failed")
    assert.equal((await pbs.owner.collection("trips").getOne(tripB.id)).id, tripB.id)
    const tmp = await pbs.owner.collection("trips").update(tripB.id, { name: `AW B2 ${stamp}` })
    assert.equal(tmp.name, `AW B2 ${stamp}`)
  })

  it("worker cannot read or update assets in a foreign scope even when another worker is assigned there (026)", async () => {
    // worker2 IS assigned to scopeC and CAN see artC/tripC
    assert.equal((await pbs.worker2.collection("artworks").getOne(artC.id)).id, artC.id)
    assert.equal((await pbs.worker2.collection("trips").getOne(tripC.id)).id, tripC.id)
    // worker is assigned to scopeA/scopeB, NOT scopeC -> correlated aw_s denies artC/tripC/dayC
    await denied(() => pbs.worker.collection("artworks").getOne(artC.id), [404])
    await denied(() => pbs.worker.collection("artworks").update(artC.id, { status: "failed" }))
    await denied(() => pbs.worker.collection("trips").getOne(tripC.id), [404])
    await denied(() => pbs.worker.collection("days").getOne(dayC.id), [404])
    const crossList = await pbs.worker.collection("artworks").getFullList({ filter: `scope = "${scopeC.id}"` })
    assert.equal(crossList.length, 0)
  })

  it("unassigned worker with empty scope fails closed with zero rows (026)", async () => {
    await denied(() => pbs.unassigned.collection("artworks").getOne(artA.id), [404])
    await denied(() => pbs.unassigned.collection("artworks").getOne(artC.id), [404])
    await denied(() => pbs.unassigned.collection("trips").getOne(tripA.id), [404])
    assert.equal((await pbs.unassigned.collection("artworks").getFullList()).length, 0)
    assert.equal((await pbs.unassigned.collection("trips").getFullList()).length, 0)
  })

  it("the users collection enforces hardened 026 updateRule blocking visible_peers/email/verified self-PATCH", async () => {
    const users = await admin.collections.getOne("users")
    assert.equal(users.listRule, rules.SPINE_RULES.users.listRule)
    assert.equal(users.viewRule, rules.SPINE_RULES.users.viewRule)
    assert.equal(users.createRule, null)
    assert.equal(users.updateRule, rules.SPINE_RULES.users.updateRule)
    assert.equal(users.deleteRule, null)
    await denied(() =>
      pbs.member.collection("users").update(u.member.id, { visible_peers: [u.outsider.id] })
    )
    await denied(() =>
      pbs.member.collection("users").update(u.member.id, { verified: false })
    )
    // Self-updating display_name still succeeds
    const updated = await pbs.member.collection("users").update(u.member.id, {
      display_name: "AW member renamed",
    })
    assert.equal(updated.display_name, "AW member renamed")
  })

  it("asset_workers is server-only (T5)", async () => {
    const c = await admin.collections.getOne("asset_workers")
    for (const k of ["listRule", "viewRule", "createRule", "updateRule", "deleteRule"]) {
      assert.equal(c[k], null, k)
    }
  })
})
