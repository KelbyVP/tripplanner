/**
 * Brief 15 K35: users enrollment fields. Live schema plus write ceilings.
 */
import { describe, it, before, after } from "node:test"
import assert from "node:assert/strict"
import PocketBase from "pocketbase"
import { TINY_PNG } from "../fixtures/reference-trip-data.js"

const URL = process.env.TP_URL || "http://127.0.0.1:18091"
const ADMIN_EMAIL = process.env.TP_ADMIN_EMAIL || "admin@tripplanner.test"
const ADMIN_PASSWORD = process.env.TP_ADMIN_PASSWORD || "AdminPass-TripPlanner-01!"

const LIST_RULE =
  '@request.auth.id != "" && (id = @request.auth.id || @request.auth.visible_peers.id ?= id)'
const UPDATE_RULE = "id = @request.auth.id"

function pngFile(name) {
  return new File([TINY_PNG], name, { type: "image/png" })
}

function fieldByName(col, name) {
  return (col.fields || []).find((f) => f.name === name)
}

function jsonOfByteLength(n) {
  return "x".repeat(Math.max(0, n - 2))
}

describe("face enrollment fields on users", () => {
  let pb
  let users
  let userId

  before(async () => {
    pb = new PocketBase(URL)
    pb.autoCancellation(false)
    await pb.collection("_superusers").authWithPassword(ADMIN_EMAIL, ADMIN_PASSWORD)
    users = await pb.collections.getOne("users")
    const row = await pb.collection("users").create({
      email: `face-enroll-${Date.now()}@tripplanner.test`,
      password: "FaceEnroll-TripPlanner-01!",
      passwordConfirm: "FaceEnroll-TripPlanner-01!",
    })
    userId = row.id
  })

  after(async () => {
    if (userId) {
      try {
        await pb.collection("users").delete(userId)
      } catch (e) {
        /* leftover user is not a gate failure */
      }
    }
    pb?.authStore.clear()
  })

  it("live schema adds the three fields and no new collection (expected)", async () => {
    const photos = fieldByName(users, "enrollment_photos")
    const sig = fieldByName(users, "face_signature")
    const model = fieldByName(users, "face_signature_model")
    assert.ok(photos, "enrollment_photos missing")
    assert.equal(photos.type, "file")
    assert.equal(photos.maxSelect, 5)
    assert.equal(photos.protected, true)
    assert.deepEqual(photos.mimeTypes, ["image/jpeg", "image/png", "image/webp"])
    assert.ok(sig, "face_signature missing")
    assert.equal(sig.type, "json")
    assert.equal(sig.maxSize, 4096)
    assert.ok(model, "face_signature_model missing")
    assert.equal(model.type, "text")

    const cols = await pb.collections.getFullList()
    const names = cols.map((c) => c.name)
    assert.equal(names.includes("faces"), false)
    assert.equal(names.includes("face_enrollment"), false)
  })

  it("users list view update delete rules stay the same (edge)", () => {
    assert.equal(users.listRule, LIST_RULE)
    assert.equal(users.viewRule, LIST_RULE)
    assert.equal(users.createRule, null)
    assert.equal(users.updateRule, UPDATE_RULE)
    assert.equal(users.deleteRule, null)
  })

  it("a 4096-byte face_signature writes and a 4097-byte payload is refused (error)", async () => {
    const ok = jsonOfByteLength(4096)
    assert.equal(JSON.stringify(ok).length, 4096)
    const saved = await pb.collection("users").update(userId, {
      face_signature: ok,
      face_signature_model: "sface",
    })
    assert.equal(saved.face_signature_model, "sface")

    const tooBig = jsonOfByteLength(4097)
    assert.equal(JSON.stringify(tooBig).length, 4097)
    await assert.rejects(
      () => pb.collection("users").update(userId, { face_signature: tooBig }),
      (err) => {
        const status = err?.status || err?.response?.status || 0
        assert.ok(status >= 400, "4097-byte JSON must fail closed, status " + status)
        return true
      }
    )
  })

  it("five enrollment photos write and a sixth is refused (error)", async () => {
    const five = [1, 2, 3, 4, 5].map((i) => pngFile("enroll-" + i + ".png"))
    const saved = await pb.collection("users").update(userId, {
      enrollment_photos: five,
    })
    const names = saved.enrollment_photos || []
    assert.equal(names.length, 5)

    const six = [1, 2, 3, 4, 5, 6].map((i) => pngFile("extra-" + i + ".png"))
    await assert.rejects(
      () => pb.collection("users").update(userId, { enrollment_photos: six }),
      (err) => {
        const status = err?.status || err?.response?.status || 0
        assert.ok(status >= 400, "sixth enrollment file must fail closed, status " + status)
        return true
      }
    )
  })

  it("a non-image enrollment file is refused (boundary)", async () => {
    const txt = new File([Buffer.from("not-an-image")], "notes.txt", {
      type: "text/plain",
    })
    await assert.rejects(
      () => pb.collection("users").update(userId, { enrollment_photos: [txt] }),
      (err) => {
        const status = err?.status || err?.response?.status || 0
        assert.ok(status >= 400, "non-image must fail closed, status " + status)
        return true
      }
    )
  })
})
