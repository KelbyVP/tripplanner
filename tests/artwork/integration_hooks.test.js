/**
 * Seam 4 — hook to PocketBase plus request/review cores (Brief 08).
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  buildRequestRecord,
  refuseDuplicate,
  parseSubjectFlag,
  requestArtwork,
  findLiveDuplicate,
} from "../../tools/artwork-request-lib.mjs"
import {
  canApprove,
  rejectPayload,
  summarize,
  reviewCommand,
  formatSummary,
} from "../../tools/artwork-review-lib.mjs"
import {
  parseRequestFlags,
  resolveCreatedBy,
  liveArtworkFilter,
  escapeFilterValue,
  applyPbFilter,
} from "../../tools/artwork-request-lib.mjs"
import { parseReviewFlags } from "../../tools/artwork-review-lib.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const catalog = require(join(root, "pb/pb_hooks/catalog.js"))
const lib = require(join(root, "pb/pb_hooks/artwork_prompt_lib.js"))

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


describe("artworks hook to PocketBase", { skip: !hasPb }, () => {
  /** @type {PocketBase} */
  let admin
  let kelby
  let clint
  let member
  let scopeA
  let scopeB
  let scopeC
  let trip
  let dayA
  let dayB
  let stamp
  let kelbyPb
  let clintPb
  let memberPb
  let outsiderPb
  let outsider
  let cOnlyPb

  before(async () => {
    const { default: PocketBase } = await import("pocketbase")
    admin = new PocketBase(URL)
    admin.autoCancellation(false)
    await admin.collection("_superusers").authWithPassword(EMAIL, PASS)
    stamp = Math.random().toString(36).slice(2, 10)

    const mkUser = async (key) => {
      return admin.collection("users").create({
        email: `art-${key}-${stamp}@tripplanner.test`,
        password: PASSWORD,
        passwordConfirm: PASSWORD,
        emailVisibility: true,
        verified: true,
        display_name: `Art ${key}`,
      })
    }
    kelby = await mkUser("kelby")
    clint = await mkUser("clint")
    member = await mkUser("member")
    outsider = await mkUser("out")
    const cOnly = await mkUser("conly")

    scopeA = await admin.collection("scopes").create({
      label: `art-trip-${stamp}`,
      members: [kelby.id, clint.id, member.id],
      editors: [kelby.id, clint.id],
      owners: [kelby.id],
      enabled_modules: ["timeline"],
    })
    trip = await admin.collection("trips").create({
      scope: scopeA.id,
      created_by: kelby.id,
      type: "cruise",
      name: `Art Escape ${stamp}`,
      start: "2026-09-26",
      end: "2026-10-12",
    })
    await admin.collection("scopes").update(scopeA.id, { trip: trip.id })

    scopeB = await admin.collection("scopes").create({
      label: `art-b-${stamp}`,
      trip: trip.id,
      members: [kelby.id],
      editors: [kelby.id],
      owners: [kelby.id],
      enabled_modules: ["timeline"],
    })
    scopeC = await admin.collection("scopes").create({
      label: `art-c-${stamp}`,
      trip: trip.id,
      members: [clint.id, kelby.id, cOnly.id],
      editors: [clint.id],
      owners: [clint.id],
      enabled_modules: ["timeline"],
    })
    cOnlyPb = new PocketBase(URL)
    cOnlyPb.autoCancellation(false)
    await cOnlyPb.collection("users").authWithPassword(cOnly.email, PASSWORD)

    dayA = await admin.collection("days").create({
      scope: scopeA.id,
      created_by: kelby.id,
      trip: trip.id,
      date: "2026-09-29",
      kind: "port",
      port_name: "Halifax",
      country: "Canada",
    })
    dayB = await admin.collection("days").create({
      scope: scopeB.id,
      created_by: kelby.id,
      trip: trip.id,
      date: "2026-09-30",
      kind: "sea",
      country: "Atlantic",
    })

    kelbyPb = new PocketBase(URL)
    kelbyPb.autoCancellation(false)
    await kelbyPb.collection("users").authWithPassword(kelby.email, PASSWORD)
    clintPb = new PocketBase(URL)
    clintPb.autoCancellation(false)
    await clintPb.collection("users").authWithPassword(clint.email, PASSWORD)
    memberPb = new PocketBase(URL)
    memberPb.autoCancellation(false)
    await memberPb.collection("users").authWithPassword(member.email, PASSWORD)
    outsiderPb = new PocketBase(URL)
    outsiderPb.autoCancellation(false)
    await outsiderPb.collection("users").authWithPassword(outsider.email, PASSWORD)
  })

  function baseRow(overrides = {}) {
    return {
      scope: scopeA.id,
      created_by: kelby.id,
      subject_collection: "days",
      subject_id: dayA.id,
      role: "postcard",
      ...overrides,
    }
  }

  async function retireLive(subjectKey = "days:canada/halifax", role = "postcard") {
    const rows = await admin.collection("artworks").getFullList({
      filter: `subject_key = "${subjectKey}" && role = "${role}"`,
    })
    for (const r of rows) {
      await admin.collection("artworks").delete(r.id)
    }
  }

  const PNG_DOT = Buffer.from(
    "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==",
    "base64"
  )

  function pngFile() {
    return new File([PNG_DOT], "dot.png", { type: "image/png" })
  }

  it("editor creates an artworks row on the Scope A Halifax day (expected)", async () => {
    await retireLive()
    const row = await kelbyPb.collection("artworks").create(baseRow())
    assert.ok(row.id)
    assert.equal(row.status, "requested")
    assert.equal(row.subject_key, "days:canada/halifax")
    assert.ok(row.prompt)
  })

  it("create with empty prompt derives Halifax harbour from subject facts", async () => {
    await retireLive()
    const row = await kelbyPb.collection("artworks").create(baseRow({ prompt: "" }))
    assert.equal(row.subject_key, "days:canada/halifax")
    assert.match(row.prompt, /Halifax/)
    assert.match(row.prompt, /harbour/)
  })

  it("posted subject_key does not survive create (error)", async () => {
    await retireLive()
    const row = await kelbyPb.collection("artworks").create(
      baseRow({ subject_key: "forged:not-real" })
    )
    assert.equal(row.subject_key, "days:canada/halifax")
  })

  it("posted status approved becomes requested (error)", async () => {
    await retireLive()
    const row = await kelbyPb.collection("artworks").create(
      baseRow({ status: "approved" })
    )
    assert.equal(row.status, "requested")
  })

  it("Scope A subject with Scope B scope returns 400 (error)", async () => {
    await assert.rejects(
      () => kelbyPb.collection("artworks").create(baseRow({ scope: scopeB.id })),
      (e) => errStatus(e) === 400
    )
  })

  it("unknown subject_id returns 400 (error)", async () => {
    await assert.rejects(
      () =>
        kelbyPb.collection("artworks").create(
          baseRow({ subject_id: "no_such_day_id_000000000001" })
        ),
      (e) => errStatus(e) === 400
    )
  })

  it("collection outside ARTWORK_OF returns 400 (error)", async () => {
    await assert.rejects(
      () =>
        kelbyPb.collection("artworks").create(
          baseRow({ subject_collection: "places", subject_id: "x" })
        ),
      (e) => errStatus(e) === 400
    )
  })

  it("scope change after create is rejected, including superuser (error)", async () => {
    await retireLive()
    const row = await kelbyPb.collection("artworks").create(baseRow())
    await assert.rejects(
      () => admin.collection("artworks").update(row.id, { scope: scopeB.id }),
      (e) => errStatus(e) === 400
    )
  })

  it("requested to approved in one write returns 400 (error)", async () => {
    await retireLive()
    const row = await kelbyPb.collection("artworks").create(baseRow())
    await assert.rejects(
      () =>
        kelbyPb.collection("artworks").update(row.id, {
          status: "approved",
          provider_id: "sdxl-comfyui",
          model_id: "ckpt",
          seed: 1,
        }),
      (e) => errStatus(e) === 400
    )
  })

  it("approved with incomplete provenance returns 400 and names fields (error)", async () => {
    await retireLive()
    const row = await kelbyPb.collection("artworks").create(baseRow())
    await kelbyPb.collection("artworks").update(row.id, { status: "generating" })
    await kelbyPb.collection("artworks").update(row.id, {
      status: "review",
      image: pngFile(),
    })
    try {
      await kelbyPb.collection("artworks").update(row.id, { status: "approved" })
      assert.fail("expected 400")
    } catch (e) {
      assert.equal(errStatus(e), 400)
      const text = errText(e)
      assert.match(text, /provider_id|provenance/i)
    }
  })

  it("review and approved refuse an empty image (error)", async () => {
    await retireLive()
    const row = await kelbyPb.collection("artworks").create(baseRow())
    await kelbyPb.collection("artworks").update(row.id, { status: "generating" })
    await assert.rejects(
      () => kelbyPb.collection("artworks").update(row.id, { status: "review" }),
      (e) => errStatus(e) === 400
    )
  })

  it("create clears worker-only fields and freezes identity (error)", async () => {
    await retireLive()
    const row = await kelbyPb.collection("artworks").create(
      baseRow({
        provider_id: "sdxl-comfyui",
        model_id: "ckpt",
        params_json: '{"seed":7}',
        image_sha256: "abc",
      })
    )
    assert.equal(row.provider_id, "")
    assert.equal(row.model_id, "")
    assert.equal(row.params_json, "")
    assert.equal(row.image_sha256, "")
    await assert.rejects(
      () => kelbyPb.collection("artworks").update(row.id, { subject_id: dayB.id }),
      (e) => errStatus(e) === 400
    )
  })

  it("a member who is not an editor gets 403 (error)", async () => {
    const ownDay = await admin.collection("days").create({
      scope: scopeA.id,
      created_by: kelby.id,
      trip: trip.id,
      date: "2026-10-01",
      kind: "port",
      port_name: "Memberport",
      country: "Memberland",
    })
    try {
      await memberPb.collection("artworks").create(
        baseRow({ created_by: member.id, subject_id: ownDay.id })
      )
      assert.fail("expected reject")
    } catch (e) {
      // T1 createRule is 403. Request hooks may reject first with 400.
      assert.ok([400, 403].includes(errStatus(e)), errText(e))
    }
  })

  it("user in Scope A and Scope C lists the Scope A artwork (expected)", async () => {
    await retireLive()
    const row = await kelbyPb.collection("artworks").create(baseRow())
    const listed = await kelbyPb.collection("artworks").getFullList()
    assert.ok(listed.some((r) => r.id === row.id))
  })

  it("Scope C member who is not in Scope A lists nothing for that row (edge)", async () => {
    await retireLive()
    const row = await kelbyPb.collection("artworks").create(baseRow())
    const listed = await cOnlyPb.collection("artworks").getFullList()
    assert.equal(listed.some((r) => r.id === row.id), false)
  })

  it("an outsider lists any artwork as empty (edge)", async () => {
    const listed = await outsiderPb.collection("artworks").getFullList()
    assert.equal(listed.length, 0)
  })
})
