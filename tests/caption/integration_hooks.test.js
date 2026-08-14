/**
 * Seam 4 — captions hook to PocketBase (Brief 09).
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const lib = require(join(root, "pb/pb_hooks/caption_lib.js"))

const URL = process.env.TP_URL
const EMAIL = process.env.TP_ADMIN_EMAIL
const PASS = process.env.TP_ADMIN_PASSWORD
const hasPb = Boolean(URL && EMAIL && PASS)
const PASSWORD = "TestPass-TripPlanner-01!"

function errStatus(e) {
  return e?.status || e?.response?.status || 0
}

function errText(e) {
  return (e?.message || "") + " " + JSON.stringify(e?.response ?? {})
}

describe("captions hook to PocketBase", { skip: !hasPb }, () => {
  let admin
  let kelby
  let member
  let scopeA
  let scopeB
  let trip
  let dayA
  let kelbyPb
  let memberPb
  let stamp

  before(async () => {
    const { default: PocketBase } = await import("pocketbase")
    admin = new PocketBase(URL)
    admin.autoCancellation(false)
    await admin.collection("_superusers").authWithPassword(EMAIL, PASS)
    stamp = Math.random().toString(36).slice(2, 10)

    const mkUser = async (key) => {
      return admin.collection("users").create({
        email: `cap-${key}-${stamp}@tripplanner.test`,
        password: PASSWORD,
        passwordConfirm: PASSWORD,
        emailVisibility: true,
        verified: true,
        display_name: `Cap ${key}`,
      })
    }
    kelby = await mkUser("kelby")
    member = await mkUser("member")

    scopeA = await admin.collection("scopes").create({
      label: `cap-trip-${stamp}`,
      members: [kelby.id, member.id],
      editors: [kelby.id],
      owners: [kelby.id],
      enabled_modules: ["timeline"],
    })
    trip = await admin.collection("trips").create({
      scope: scopeA.id,
      created_by: kelby.id,
      type: "cruise",
      name: `Cap Escape ${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    await admin.collection("scopes").update(scopeA.id, { trip: trip.id })

    scopeB = await admin.collection("scopes").create({
      label: `cap-b-${stamp}`,
      trip: trip.id,
      members: [kelby.id],
      editors: [kelby.id],
      owners: [kelby.id],
      enabled_modules: ["timeline"],
    })

    dayA = await admin.collection("days").create({
      scope: scopeA.id,
      created_by: kelby.id,
      trip: trip.id,
      date: "2026-09-28",
      kind: "port",
      port_name: "Halifax",
      country: "Canada",
    })

    kelbyPb = new PocketBase(URL)
    kelbyPb.autoCancellation(false)
    await kelbyPb.collection("users").authWithPassword(kelby.email, PASSWORD)
    memberPb = new PocketBase(URL)
    memberPb.autoCancellation(false)
    await memberPb.collection("users").authWithPassword(member.email, PASSWORD)
  })

  async function createDay(fields) {
    const day = await admin.collection("days").create({
      scope: scopeA.id,
      created_by: kelby.id,
      trip: trip.id,
      ...fields,
    })
    await retirePending("days:" + String(fields.date).slice(0, 10))
    return day
  }

  async function retirePending(subjectKey) {
    const rows = await admin.collection("captions").getFullList({
      filter: `subject_key = "${subjectKey}"`,
    })
    for (const r of rows) {
      if (["requested", "generating", "review"].includes(r.status)) {
        await admin.collection("captions").update(r.id, { status: "failed" })
      }
    }
  }

  function baseRow(overrides = {}) {
    return {
      scope: scopeA.id,
      created_by: kelby.id,
      subject_collection: "days",
      subject_id: dayA.id,
      role: "hero",
      ...overrides,
    }
  }

  it("editor creates a Scope A row (expected)", async () => {
    await retirePending("days:2026-09-28")
    const row = await kelbyPb.collection("captions").create(baseRow())
    assert.equal(row.status, "requested")
    assert.equal(row.subject_key, "days:2026-09-28")
    assert.equal(row.trip, trip.id)
    assert.ok(row.facts_hash)
    assert.ok(row.prompt)
    assert.equal(row.prompt_source, "derived")
    const prov = lib.provenanceComplete(row)
    assert.equal(prov.ok, true, prov.missing && prov.missing.join(", "))
  })

  it("scope mismatch is 400 (error)", async () => {
    try {
      await kelbyPb.collection("captions").create(baseRow({ scope: scopeB.id }))
      assert.fail("expected reject")
    } catch (e) {
      assert.equal(errStatus(e), 400, errText(e))
    }
  })

  it("unknown subject is 400 (error)", async () => {
    try {
      await kelbyPb.collection("captions").create(baseRow({ subject_id: "nope1234567890ab" }))
      assert.fail("expected reject")
    } catch (e) {
      assert.ok([400, 404].includes(errStatus(e)), errText(e))
    }
  })

  it("unknown collection is 400 (error)", async () => {
    try {
      await kelbyPb.collection("captions").create(
        baseRow({ subject_collection: "places" })
      )
      assert.fail("expected reject")
    } catch (e) {
      assert.equal(errStatus(e), 400, errText(e))
    }
  })

  it("member non-editor is 403 (error)", async () => {
    try {
      await memberPb.collection("captions").create(
        baseRow({ created_by: member.id })
      )
      assert.fail("expected reject")
    } catch (e) {
      assert.ok([400, 403].includes(errStatus(e)), errText(e))
    }
  })

  it("create-with-override may start at approved (expected)", async () => {
    const otherDay = await createDay({
      date: "2026-09-26",
      kind: "embark",
      port_name: "New York",
      country: "USA",
    })
    const row = await kelbyPb.collection("captions").create(
      baseRow({
        subject_id: otherDay.id,
        prompt_override: "We sat on the rail.",
      })
    )
    assert.equal(row.status, "approved")
    assert.equal(row.prompt_source, "override")
    assert.equal(row.text, "We sat on the rail.")
  })

  it("illegal update requested to approved is 400 (error)", async () => {
    const row = await kelbyPb.collection("captions").create(
      baseRow({
        subject_id: (
          await createDay({
            date: "2026-10-06",
            kind: "port",
            port_name: "Madeira",
            country: "Portugal",
          })
        ).id,
      })
    )
    try {
      await kelbyPb.collection("captions").update(row.id, { status: "approved" })
      assert.fail("expected reject")
    } catch (e) {
      assert.equal(errStatus(e), 400, errText(e))
    }
  })

  it("update while generating may write attempt and seed (expected)", async () => {
    const row = await kelbyPb.collection("captions").create(
      baseRow({
        subject_id: (
          await createDay({
            date: "2026-10-07",
            kind: "port",
            port_name: "Gibraltar",
            country: "UK territory",
          })
        ).id,
      })
    )
    await admin.collection("captions").update(row.id, {
      status: "generating",
      lease_token: "tok1",
    })
    const updated = await admin.collection("captions").update(row.id, {
      attempt: 2,
      seed: 99,
      error: "trigram jaccard",
      uniqueness_score: 0.9,
      provider_fails: 0,
    })
    assert.equal(updated.attempt, 2)
    assert.equal(updated.seed, 99)
  })

  it("update while generating may not write prompt (error)", async () => {
    const row = await kelbyPb.collection("captions").create(
      baseRow({
        subject_id: (
          await createDay({
            date: "2026-10-08",
            kind: "port",
            port_name: "Motril",
            country: "Spain",
          })
        ).id,
      })
    )
    await admin.collection("captions").update(row.id, {
      status: "generating",
      lease_token: "tok2",
    })
    try {
      await admin.collection("captions").update(row.id, {
        prompt: "changed prompt text",
      })
      assert.fail("expected reject")
    } catch (e) {
      assert.equal(errStatus(e), 400, errText(e))
    }
  })

  it("incomplete provenance on update to approved is 400 (error)", async () => {
    const row = await kelbyPb.collection("captions").create(
      baseRow({
        subject_id: (
          await createDay({
            date: "2026-10-09",
            kind: "port",
            port_name: "Melilla",
            country: "Spain",
          })
        ).id,
      })
    )
    await admin.collection("captions").update(row.id, {
      status: "generating",
      lease_token: "tok3",
    })
    try {
      await admin.collection("captions").update(row.id, {
        status: "approved",
        prompt: "",
        text: "We sat on the rail.",
      })
      assert.fail("expected reject")
    } catch (e) {
      assert.equal(errStatus(e), 400, errText(e))
    }
  })

  it("scope change after create is refused including superuser (error)", async () => {
    const row = await kelbyPb.collection("captions").create(
      baseRow({
        subject_id: (
          await createDay({
            date: "2026-10-10",
            kind: "port",
            port_name: "Ibiza",
            country: "Spain",
          })
        ).id,
      })
    )
    try {
      await admin.collection("captions").update(row.id, { scope: scopeB.id })
      assert.fail("expected reject")
    } catch (e) {
      assert.ok([400, 403].includes(errStatus(e)), errText(e))
    }
  })
})
