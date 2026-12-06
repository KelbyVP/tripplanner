/**
 * Lock-screen text is one constant. A caller cannot put a document name or a
 * date on it.
 *
 * WHY THIS EXISTS
 * ---------------
 * host/tests/reminders/pr3_wire.test.js matched the comment "title===body
 * locked" and the deliver-notices call site. sendFcm still did
 * `title: title || FCM_GENERIC_COPY`, so a private title went out on the wire
 * and that test stayed green. The coverage test even passed title "x".
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { generateKeyPairSync } from "node:crypto"
import { mkdtempSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { FCM_GENERIC_COPY, sendFcm } from "../../tools/fcm-send.mjs"

const PRIVATE = "Passport expires 2026-10-01 for Halifax"

function serviceAccount() {
  const dir = mkdtempSync(join(tmpdir(), "tp-fcm-copy-"))
  const path = join(dir, "sa.json")
  const { privateKey } = generateKeyPairSync("rsa", { modulusLength: 2048 })
  writeFileSync(
    path,
    JSON.stringify({
      client_email: "sa@test.local",
      private_key: privateKey.export({ type: "pkcs1", format: "pem" }),
      project_id: "p1",
    })
  )
  return { dir, path }
}

describe("FCM lock-screen copy", () => {
  it("drops a private title and body before the request (error)", async () => {
    assert.equal(FCM_GENERIC_COPY, "Something needs your attention")
    const sa = serviceAccount()
    const bodies = []
    const orig = globalThis.fetch
    globalThis.fetch = async (url, init) => {
      if (String(url).includes("oauth2")) {
        return { ok: true, json: async () => ({ access_token: "tok" }) }
      }
      bodies.push(String(init && init.body))
      return { ok: true, text: async () => "sent" }
    }
    try {
      const sent = await sendFcm({
        serviceAccountPath: sa.path,
        deviceToken: "dev",
        title: PRIVATE,
        body: PRIVATE,
      })
      assert.equal(sent.outcome, "sent")
      assert.equal(bodies.length, 1)
      assert.match(bodies[0], /Something needs your attention/)
      assert.equal(bodies[0].includes("Passport"), false, bodies[0])
      assert.equal(bodies[0].includes("2026-10-01"), false, bodies[0])
      assert.equal(bodies[0].includes("Halifax"), false, bodies[0])
    } finally {
      globalThis.fetch = orig
      rmSync(sa.dir, { recursive: true, force: true })
    }
  })
})
