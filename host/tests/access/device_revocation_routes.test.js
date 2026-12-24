/**
 * Contract reconciliation (migration 026), fail-closed X-TP-Device enforcement
 * across routes and record request hooks, invite/register atomicity & traveler
 * name verification, and global currency/USD reference facts.
 */
import { describe, it, before, after } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")
const rulesMod = require(join(hooksDir, "collection_rules.js"))
const routeCommon = require(join(hooksDir, "routes/route_common.js"))
const routes = require(join(hooksDir, "routes/routes_lib.js"))
const intownRoute = require(join(hooksDir, "routes/intown_route_lib.js"))
const kernel = require(join(hooksDir, "dispatch/kernel.js"))

function makeRecord(collection, values) {
  const data = { ...values }
  const rec = {
    id: data.id || "",
    collectionName: collection,
    get: (k) => data[k],
    set: (k, v) => {
      data[k] = v
      if (k === "id") rec.id = String(v || "")
    },
    setRandomPassword: () => {
      data.password = "generated"
    },
    collection: () => ({
      name: collection,
      fields: {
        getByName: (f) => (f === "scope" ? { name: "scope" } : null),
      },
    }),
    data,
  }
  if (typeof data.newAuthToken === "function") {
    rec.newAuthToken = data.newAuthToken
  }
  return rec
}

function makeTransactionalApp(seed) {
  const cloneRows = (src) => {
    const out = new Map()
    for (const [col, list] of src.entries()) {
      out.set(
        col,
        list.map((r) => makeRecord(col, { ...r.data }))
      )
    }
    return out
  }

  let rows = new Map()
  for (const [col, list] of Object.entries(seed || {})) {
    rows.set(
      col,
      list.map((v) => makeRecord(col, v))
    )
  }
  let nextId = 1

  const app = {
    get rows() {
      return rows
    },
    failOnSaveCollection: "",
    list(col) {
      return rows.get(col) || []
    },
    findCollectionByNameOrId(name) {
      return {
        name,
        id: name + "_col",
        fields: {
          getByName: (f) => (f === "scope" ? { name: "scope" } : null),
        },
      }
    },
    findRecordById(col, id) {
      const hit = this.list(col).find((r) => String(r.id) === String(id))
      if (!hit) throw new Error(`missing ${col}/${id}`)
      return hit
    },
    findFirstRecordByFilter(col, filter, params) {
      const list = this.list(col)
      if (col === "invites" && String(filter).includes("user = {:u}")) {
        const hit = list.find(
          (r) => String(r.get("user")) === String(params && params.u)
        )
        if (!hit) throw new Error("sql: no rows in result set")
        return hit
      }
      const key = Object.keys(params || {})[0]
      const field = filter.split(" ")[0]
      const hit = list.find((r) => String(r.get(field)) === String(params[key]))
      if (!hit) throw new Error("sql: no rows in result set")
      return hit
    },
    findRecordsByFilter(col, filter, _sort, _limit, _offset, params) {
      const list = this.list(col)
      if (filter.startsWith("owners.id ?=")) {
        return list.filter((r) => (r.get("owners") || []).includes(params.u))
      }
      if (filter.startsWith("subject_ref =")) {
        return list.filter((r) => String(r.get("subject_ref")) === String(params.r))
      }
      if (filter.startsWith("scope =")) {
        return list.filter((r) => String(r.get("scope")) === String(params.scope))
      }
      return list.slice()
    },
    save(rec) {
      if (this.failOnSaveCollection && rec.collectionName === this.failOnSaveCollection) {
        throw new Error("simulated save failure on " + rec.collectionName)
      }
      if (!rec.id) {
        rec.id = "tx_" + nextId++
        rec.data.id = rec.id
      }
      const list = rows.get(rec.collectionName) || []
      const idx = list.findIndex((r) => String(r.id) === String(rec.id))
      if (idx >= 0) list[idx] = rec
      else list.push(rec)
      rows.set(rec.collectionName, list)
    },
    db() {
      return {
        newQuery(sql) {
          let bound = {}
          return {
            bind(v) {
              bound = { ...v }
              return this
            },
            execute() {
              if (/UPDATE\s+\{\{invites\}\}/i.test(sql)) {
                const inv = (rows.get("invites") || []).find(
                  (r) => String(r.id) === String(bound.id)
                )
                if (!inv || inv.get("redeemed")) return { rowsAffected: () => 0 }
                inv.set("redeemed", true)
                inv.set("redeemed_on", bound.on)
                return { rowsAffected: () => 1 }
              }
              return { rowsAffected: () => 0 }
            },
          }
        },
      }
    },
    runInTransaction(fn) {
      const snap = cloneRows(rows)
      try {
        return fn(this)
      } catch (err) {
        rows = snap
        throw err
      }
    },
  }
  return app
}

function makeEvent(app, { auth, body, query, headers, collection, record } = {}) {
  return {
    app,
    auth: auth === undefined ? null : auth,
    collection: collection || {
      name: "expenses",
      fields: { getByName: (f) => (f === "scope" ? { name: "scope" } : null) },
    },
    record: record || makeRecord("expenses", { id: "e1", scope: "scopeA" }),
    requestInfo: () => ({ body: body || {}, query: query || {}, headers: headers || {} }),
    json: (status, payload) => ({ status, payload }),
  }
}

function authUser(id) {
  return makeRecord("users", { id })
}

const savedGlobals = {}
before(() => {
  globalThis.__hooks = hooksDir
  for (const name of [
    "BadRequestError",
    "ForbiddenError",
    "UnauthorizedError",
    "NotFoundError",
    "Record",
  ]) {
    savedGlobals[name] = globalThis[name]
  }
  globalThis.BadRequestError = class BadRequestError extends Error {}
  globalThis.ForbiddenError = class ForbiddenError extends Error {}
  globalThis.UnauthorizedError = class UnauthorizedError extends Error {}
  globalThis.NotFoundError = class NotFoundError extends Error {}
  globalThis.Record = function Record(col) {
    return makeRecord(col.name, {})
  }
})
after(() => {
  for (const name of Object.keys(savedGlobals)) {
    globalThis[name] = savedGlobals[name]
  }
})

describe("access-control-contract.md matches migration 026", () => {
  const contractText = readFileSync(join(root, "docs/access-control-contract.md"), "utf8")

  it("publishes correlated aw_s T8, T8R, and hardened users.updateRule strings", () => {
    assert.equal(contractText.includes(rulesMod.RULES.T8.listRule), true)
    assert.equal(contractText.includes(rulesMod.RULES.T8.updateRule), true)
    assert.equal(contractText.includes(rulesMod.RULES.T8R.listRule), true)
    assert.equal(contractText.includes(rulesMod.SPINE_RULES.users.updateRule), true)
    assert.equal(
      contractText.includes("@collection.asset_workers.user ?= @request.auth.id"),
      false,
      "legacy unscoped asset_workers rule must not remain in contract prose"
    )
  })
})

describe("X-TP-Device fail-closed enforcement across routes & kernel request hooks", () => {
  function seedDeviceBoundApp({ devicePresent = true, revokedOn = "" } = {}) {
    return makeTransactionalApp({
      users: [
        { id: "owner", email: "owner@test" },
        { id: "partner", email: "partner@test" },
      ],
      scopes: [
        {
          id: "scopeA",
          owners: ["owner", "partner"],
          editors: ["owner", "partner"],
          members: ["owner", "partner"],
        },
      ],
      invites: [
        {
          id: "inv_partner",
          code: "acorn-amber-anchor-apple",
          user: "partner",
          home_scope: "scopeA",
          redeemed: true,
        },
      ],
      devices: devicePresent
        ? [{ id: "dev_partner", user: "partner", scope: "scopeA", revoked_on: revokedOn }]
        : [],
      days: [{ id: "day1", scope: "scopeA", date: "2026-09-28", kind: "port" }],
      intown_windows: [
        {
          id: "win1",
          scope: "scopeA",
          place_name: "Halifax",
          country: "Canada",
          first_date: "2026-09-28",
          last_date: "2026-09-28",
          day_ids: ["day1"],
        },
      ],
      facts: [],
      intown_itineraries: [],
    })
  }

  it("rejects a device-onboarded user when X-TP-Device is missing or the devices row was deleted", () => {
    const deletedDeviceApp = seedDeviceBoundApp({ devicePresent: false })
    assert.throws(
      () => routeCommon.assertActiveDevice(deletedDeviceApp, "partner", "dev_partner"),
      /device revoked or unauthorized/
    )
    assert.throws(
      () => routeCommon.assertActiveDevice(deletedDeviceApp, "partner", ""),
      /device revoked or unauthorized/
    )
    // Legacy password user with no redeemed invite still passes without X-TP-Device
    assert.equal(routeCommon.assertActiveDevice(deletedDeviceApp, "owner", ""), null)
  })

  it("enforces X-TP-Device on /api/tp/invite, /api/tp/reference, /api/tp/intown/commit, and kernel request hooks", () => {
    const app = seedDeviceBoundApp({ devicePresent: false })

    assert.throws(
      () =>
        routes.postInvite(
          makeEvent(app, {
            auth: authUser("partner"),
            headers: { "X-TP-Device": "dev_partner" },
            body: { email: "new@test", home_scope: "scopeA" },
          })
        ),
      /device revoked or unauthorized/
    )

    assert.throws(
      () =>
        routes.getReference(
          makeEvent(app, {
            auth: authUser("partner"),
            headers: { "X-TP-Device": "dev_partner" },
            query: { subject_collection: "days", subject_id: "day1" },
          })
        ),
      /device revoked or unauthorized/
    )

    assert.throws(
      () =>
        intownRoute.postCommit(
          makeEvent(app, {
            auth: authUser("partner"),
            headers: { "X-TP-Device": "dev_partner" },
            body: { window: "win1", days: [] },
          })
        ),
      /device revoked or unauthorized/
    )

    assert.throws(
      () =>
        kernel.onCreateRequest(
          makeEvent(app, {
            auth: authUser("partner"),
            headers: { "X-TP-Device": "dev_partner" },
          })
        ),
      /device revoked or unauthorized/
    )
    assert.throws(
      () =>
        kernel.onUpdateRequest(
          makeEvent(app, {
            auth: authUser("partner"),
            headers: { "X-TP-Device": "dev_partner" },
          })
        ),
      /device revoked or unauthorized/
    )
    assert.throws(
      () =>
        kernel.onDeleteRequest(
          makeEvent(app, {
            auth: authUser("partner"),
            headers: { "X-TP-Device": "dev_partner" },
          })
        ),
      /device revoked or unauthorized/
    )

    // Active device passes all three kernel request hooks
    const activeApp = seedDeviceBoundApp({ devicePresent: true, revokedOn: "" })
    assert.doesNotThrow(() =>
      kernel.onCreateRequest(
        makeEvent(activeApp, {
          auth: authUser("partner"),
          headers: { "X-TP-Device": "dev_partner" },
        })
      )
    )
    assert.doesNotThrow(() =>
      kernel.onUpdateRequest(
        makeEvent(activeApp, {
          auth: authUser("partner"),
          headers: { "X-TP-Device": "dev_partner" },
        })
      )
    )
    assert.doesNotThrow(() =>
      kernel.onDeleteRequest(
        makeEvent(activeApp, {
          auth: authUser("partner"),
          headers: { "X-TP-Device": "dev_partner" },
        })
      )
    )
  })

  it("rejects list, view, file, and auth-refresh when the device is gone", () => {
    const revokedApp = seedDeviceBoundApp({ devicePresent: false })
    assert.throws(
      () =>
        kernel.onReadRequest(
          makeEvent(revokedApp, {
            auth: authUser("partner"),
            headers: {},
          })
        ),
      /device revoked or unauthorized/
    )
    assert.throws(
      () =>
        kernel.onReadRequest(
          makeEvent(revokedApp, {
            auth: authUser("partner"),
            headers: { "X-TP-Device": "dev_partner" },
          })
        ),
      /device revoked or unauthorized/
    )
    // auth-refresh carries the user on e.record when e.auth is still empty.
    assert.throws(
      () =>
        kernel.onReadRequest(
          makeEvent(revokedApp, {
            auth: null,
            record: authUser("partner"),
            headers: {},
          })
        ),
      /device revoked or unauthorized/
    )

    const activeApp = seedDeviceBoundApp({ devicePresent: true, revokedOn: "" })
    assert.doesNotThrow(() =>
      kernel.onReadRequest(
        makeEvent(activeApp, {
          auth: authUser("partner"),
          headers: { "X-TP-Device": "dev_partner" },
        })
      )
    )

    // A scoped worker is not a users row. Device standing does not apply.
    const worker = makeRecord("asset_workers", { id: "aw1" })
    assert.doesNotThrow(() =>
      kernel.onReadRequest(makeEvent(revokedApp, { auth: worker }))
    )

    // Legacy password user with no redeemed invite still reads without a device.
    assert.doesNotThrow(() =>
      kernel.onReadRequest(
        makeEvent(revokedApp, {
          auth: authUser("owner"),
          headers: {},
        })
      )
    )

    const denorm = readFileSync(join(hooksDir, "denorm.pb.js"), "utf8")
    for (const hook of [
      "onRecordsListRequest",
      "onRecordViewRequest",
      "onFileDownloadRequest",
      "onFileTokenRequest",
      "onRecordAuthRefreshRequest",
      "onRealtimeSubscribeRequest",
    ]) {
      const start = denorm.indexOf(hook)
      assert.ok(start >= 0, hook + " must be registered in denorm.pb.js")
      const body = denorm.slice(start, start + 240)
      assert.match(body, /onReadRequest/, hook + " must call onReadRequest inside the callback")
    }
  })

  it("a database error while checking a redeemed invite fails closed", () => {
    const app = makeTransactionalApp({
      users: [{ id: "partner", email: "partner@test" }],
    })
    app.findFirstRecordByFilter = () => {
      throw new Error("database is locked")
    }
    assert.throws(
      () => routeCommon.assertActiveDevice(app, "partner", ""),
      /device revoked or unauthorized/
    )
  })

  it("a missing invite row still lets a password user through", () => {
    const app = makeTransactionalApp({
      users: [{ id: "owner", email: "owner@test" }],
    })
    app.findFirstRecordByFilter = () => {
      throw new Error("sql: no rows in result set")
    }
    assert.doesNotThrow(() => routeCommon.assertActiveDevice(app, "owner", ""))
  })

  it("requires an active device for an invite-provisioned user before the invite is redeemed", () => {
    const app = makeTransactionalApp({
      users: [{ id: "invitee", email: "invitee@test" }],
      scopes: [{ id: "scopeA", owners: ["owner"], editors: ["owner"], members: ["owner", "invitee"] }],
      invites: [
        {
          id: "inv_pending",
          code: "acorn-amber-anchor-apple",
          user: "invitee",
          home_scope: "scopeA",
          redeemed: false,
        },
      ],
      devices: [],
      days: [{ id: "day1", scope: "scopeA", date: "2026-09-28", kind: "port" }],
    })

    assert.throws(
      () => routeCommon.assertActiveDevice(app, "invitee", ""),
      /device revoked or unauthorized/
    )
    assert.throws(
      () => routeCommon.assertActiveDevice(app, "invitee", "dev_missing"),
      /device revoked or unauthorized/
    )
    assert.throws(
      () =>
        kernel.onReadRequest(
          makeEvent(app, { auth: authUser("invitee"), headers: {} })
        ),
      /device revoked or unauthorized/
    )

    // Once the active device row exists, the same pending-invite user passes.
    app.rows.get("devices").push(
      makeRecord("devices", {
        id: "dev_invitee",
        user: "invitee",
        scope: "scopeA",
        revoked_on: "",
      })
    )
    assert.doesNotThrow(() => routeCommon.assertActiveDevice(app, "invitee", "dev_invitee"))
    assert.doesNotThrow(() =>
      kernel.onReadRequest(
        makeEvent(app, {
          auth: authUser("invitee"),
          headers: { "X-TP-Device": "dev_invitee" },
        })
      )
    )

    // A legacy password user with no invite row still passes without a device.
    app.rows.get("users").push(makeRecord("users", { id: "legacy", email: "legacy@test" }))
    assert.doesNotThrow(() => routeCommon.assertActiveDevice(app, "legacy", ""))
  })

  it("prevents non-admin device owners from clearing or modifying revoked_on but allows initial revoke and admin", () => {
    const app = makeTransactionalApp({
      users: [
        { id: "owner", email: "owner@test" },
        { id: "admin", email: "admin@test" },
      ],
      scopes: [{ id: "scopeA", owners: ["owner"], editors: ["owner"], members: ["owner"] }],
      invites: [],
      devices: [
        {
          id: "dev_active",
          user: "owner",
          scope: "scopeA",
          label: "Current",
          revoked_on: "",
        },
        {
          id: "dev_revoked",
          user: "owner",
          scope: "scopeA",
          label: "Old",
          revoked_on: "2026-10-01 00:00:00.000Z",
        },
      ],
    })
    const devicesCollection = {
      name: "devices",
      fields: { getByName: (f) => (f === "scope" ? { name: "scope" } : null) },
    }
    const updateEvent = (record, body, extra = {}) =>
      makeEvent(app, {
        auth: extra.auth === undefined ? authUser("owner") : extra.auth,
        collection: devicesCollection,
        record,
        body,
        headers: { "X-TP-Device": "dev_active" },
      })

    const clearRecord = makeRecord("devices", {
      id: "dev_revoked",
      user: "owner",
      scope: "scopeA",
      label: "Old",
      revoked_on: "",
    })
    assert.throws(
      () => kernel.onUpdateRequest(updateEvent(clearRecord, { revoked_on: "" })),
      (err) =>
        err instanceof globalThis.ForbiddenError &&
        /revoked_on/.test(err.message) &&
        /clear|modif/i.test(err.message)
    )
    assert.throws(
      () => kernel.onUpdateRequest(updateEvent(clearRecord, { revoked_on: null })),
      /revoked_on/
    )
    const changedRecord = makeRecord("devices", {
      id: "dev_revoked",
      user: "owner",
      scope: "scopeA",
      label: "Old",
      revoked_on: "2026-12-01 00:00:00.000Z",
    })
    assert.throws(
      () =>
        kernel.onUpdateRequest(
          updateEvent(changedRecord, { revoked_on: "2026-12-01 00:00:00.000Z" })
        ),
      /revoked_on/
    )
    // A non-revocation field can still be patched while revoked.
    assert.doesNotThrow(() =>
      kernel.onUpdateRequest(updateEvent(clearRecord, { label: "Renamed" }))
    )
    // Initial revocation from empty is the normal revoke path.
    const revokeRecord = makeRecord("devices", {
      id: "dev_active",
      user: "owner",
      scope: "scopeA",
      label: "Current",
      revoked_on: "2026-12-01 00:00:00.000Z",
    })
    assert.doesNotThrow(() =>
      kernel.onUpdateRequest(
        updateEvent(revokeRecord, { revoked_on: "2026-12-01 00:00:00.000Z" })
      )
    )
    // Superuser/admin may repair or clear revoked_on.
    const adminEvent = {
      ...updateEvent(clearRecord, { revoked_on: "" }),
      hasSuperuserAuth: () => true,
    }
    assert.doesNotThrow(() => kernel.onUpdateRequest(adminEvent))
  })
})

describe("postInvite, postRegister, and getReference(currency/USD)", () => {
  it("rolls back postInvite completely when invite save fails inside transaction", () => {
    const app = makeTransactionalApp({
      users: [{ id: "kelby", email: "kelby@test" }],
      scopes: [{ id: "scopeA", owners: ["kelby"], editors: ["kelby"], members: ["kelby"] }],
      invites: [],
    })
    app.failOnSaveCollection = "invites"
    assert.throws(
      () =>
        routes.postInvite(
          makeEvent(app, {
            auth: authUser("kelby"),
            body: {
              email: "clint@test",
              name: "Clint",
              auto_home_scope: true,
              granted_scopes: ["scopeA"],
            },
          })
        ),
      /simulated save failure on invites/
    )
    assert.equal(app.list("users").length, 1, "no orphan user created")
    assert.equal(app.list("scopes").length, 1, "no orphan personal scope created")
    assert.deepEqual(app.findRecordById("scopes", "scopeA").get("members"), ["kelby"])
  })

  it("refuses postRegister when traveler name disagrees with invite display_name and leaves code unredeemed", () => {
    const app = makeTransactionalApp({
      users: [{ id: "jill", email: "jill@test", display_name: "Jill" }],
      scopes: [{ id: "scopeA", owners: ["kelby"], members: ["kelby", "jill"] }],
      invites: [
        {
          id: "inv1",
          code: "acorn-amber-anchor-apple",
          user: "jill",
          home_scope: "scopeA",
          redeemed: false,
        },
      ],
      devices: [],
    })

    assert.throws(
      () =>
        routes.postRegister(
          makeEvent(app, {
            body: { code: "acorn-amber-anchor-apple", name: "Clint" },
          })
        ),
      /register: this code is for a different traveler/
    )
    assert.equal(app.findRecordById("invites", "inv1").get("redeemed"), false)
    assert.equal(app.list("devices").length, 0)

    // Matching name (case-insensitive, trimmed) succeeds
    const ok = routes.postRegister(
      makeEvent(app, {
        body: { code: "acorn-amber-anchor-apple", name: "  jill  " },
      })
    )
    assert.equal(ok.status, 200)
    assert.equal(app.findRecordById("invites", "inv1").get("redeemed"), true)
  })

  it("rolls back postRegister so single-use invite is not burned when newAuthToken fails or returns empty", () => {
    const app = makeTransactionalApp({
      users: [
        {
          id: "jill",
          email: "jill@test",
          display_name: "Jill",
          newAuthToken: () => "",
        },
      ],
      scopes: [{ id: "scopeA", owners: ["kelby"], members: ["kelby", "jill"] }],
      invites: [
        {
          id: "inv1",
          code: "acorn-amber-anchor-apple",
          user: "jill",
          home_scope: "scopeA",
          redeemed: false,
        },
      ],
      devices: [],
    })

    assert.throws(() =>
      routes.postRegister(
        makeEvent(app, { body: { code: "acorn-amber-anchor-apple", name: "Jill" } })
      )
    )
    assert.equal(app.findRecordById("invites", "inv1").get("redeemed"), false)
    assert.equal(app.list("devices").length, 0)
  })

  it("serves global currency/USD facts from GET /api/tp/reference to authenticated callers", () => {
    const app = makeTransactionalApp({
      users: [{ id: "kelby", email: "kelby@test" }],
      sources: [
        {
          id: "src_ecb",
          name: "ECB Reference Rates",
          url: "https://www.ecb.europa.eu/",
          license: "public_domain",
          attribution: "ECB",
        },
      ],
      facts: [
        {
          id: "f_usd",
          subject_ref: "currency/USD",
          key: "rates",
          value: { EUR: 0.92, CAD: 1.36 },
          observed_on: "2026-09-01",
          confidence: 1.0,
          source: ["src_ecb"],
        },
      ],
    })

    const res = routes.getReference(
      makeEvent(app, {
        auth: authUser("kelby"),
        query: { subject_collection: "currency", subject_id: "USD" },
      })
    )
    assert.equal(res.status, 200)
    assert.equal(res.payload.subject_ref, "currency/USD")
    assert.equal(res.payload.facts.length, 1)
    assert.deepEqual(res.payload.facts[0].value, { EUR: 0.92, CAD: 1.36 })
  })
})
