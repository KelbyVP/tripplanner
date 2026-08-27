/**
 * Bootstraps live fixtures from tests/support/ alone.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "./repo-root.js"
import {
  hasPb,
  authAdmin,
  authUser,
  client,
  makeStamp,
  errStatus,
  errText,
  bootstrap,
} from "./index.js"

const root = repoRoot()

describe("repoRoot", () => {
  it("lands on CMakeLists.txt and docs/keel.md together (expected)", () => {
    assert.equal(existsSync(join(root, "CMakeLists.txt")), true)
    assert.equal(existsSync(join(root, "docs", "keel.md")), true)
    assert.equal(existsSync(join(root, "host", "CMakeLists.txt")), true)
    assert.notEqual(root, join(root, "host"))
  })
})

const SETUP_COPIES = [
  "host/tests/access/isolation.test.js",
  "host/tests/reminders/integration.test.js",
  "host/tests/cash/integration.test.js",
  "host/tests/packing/integration.test.js",
  "host/tests/artwork/catalog.test.js",
  "host/tests/artwork/integration_hooks.test.js",
  "host/tests/caption/catalog.test.js",
  "host/tests/caption/integration_hooks.test.js",
]

describe("host/tests/support harness (pure)", () => {
  it("errStatus reads status or response.status and returns 0 when absent (expected/edge)", () => {
    assert.equal(errStatus({ status: 403 }), 403)
    assert.equal(errStatus({ response: { status: 404 } }), 404)
    assert.equal(errStatus({}), 0)
    assert.equal(errStatus(null), 0)
  })

  it("errText concatenates message and response json (expected)", () => {
    const text = errText({ message: "nope", response: { code: 1 } })
    assert.match(text, /nope/)
    assert.match(text, /"code":1/)
  })

  it("makeStamp returns an 8-character token (expected)", () => {
    const a = makeStamp()
    const b = makeStamp()
    assert.equal(a.length, 8)
    assert.notEqual(a, b)
    assert.match(a, /^[a-z0-9]+$/)
  })

  it("bootstrap without prefix throws (error)", async () => {
    await assert.rejects(() => bootstrap({}), /prefix/)
  })

  it("client and authAdmin throw when TP_URL is missing (error)", async () => {
    assert.throws(() => client(""), /TP_URL/)
    await assert.rejects(() => authAdmin({ url: "" }), /TP_URL/)
  })

  it("authAdmin throws when admin credentials are missing (error)", async () => {
    await assert.rejects(
      () => authAdmin({ url: "http://127.0.0.1:9", email: "", password: "" }),
      /TP_ADMIN/
    )
  })

  it("the eight setup copies import the harness and drop the superuser login copy", () => {
    for (const rel of SETUP_COPIES) {
      const src = readFileSync(join(root, rel), "utf8")
      assert.match(src, /support\/index\.js/, rel + " must import tests/support/")
      assert.doesNotMatch(
        src,
        /collection\(["']_superusers["']\)\.authWithPassword/,
        rel + " still copies the superuser login"
      )
    }
  })
})

describe("host/tests/support harness (live)", { skip: !hasPb }, () => {
  it("bootstrap creates admin, users, scope, and trip from support alone (expected)", async () => {
    const fx = await bootstrap({
      prefix: "harness",
      users: ["kelby", "member"],
      trip: true,
    })
    assert.ok(fx.admin.authStore.isValid)
    assert.ok(fx.users.kelby.id)
    assert.ok(fx.users.member.id)
    assert.match(fx.users.kelby.email, /harness-kelby-/)
    assert.ok(fx.scope.id)
    assert.ok((fx.scope.members || []).includes(fx.users.kelby.id))
    assert.ok(fx.trip.id)
    assert.equal(fx.trip.scope, fx.scope.id)
    const days = await fx.admin.collections.getOne("days")
    assert.ok(days.id)
  })

  it("bootstrap without a trip still returns a scope (edge)", async () => {
    const fx = await bootstrap({
      prefix: "harness-edge",
      users: ["kelby"],
      trip: false,
    })
    assert.ok(fx.scope.id)
    assert.equal(fx.trip, null)
  })

  it("authUser rejects a wrong password (error)", async () => {
    const fx = await bootstrap({ prefix: "harness-bad", users: ["kelby"] })
    await assert.rejects(
      () => authUser(fx.users.kelby.email, "wrong-password-not-used"),
      (e) => errStatus(e) === 400 || /failed to authenticate/i.test(String(e))
    )
  })
})
