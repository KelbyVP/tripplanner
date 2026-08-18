/**
 * 1.21 split pin. scope_lib.js is gone. AFTER_WRITE_IMPL lives only in dispatch_lib.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readFileSync } from "node:fs"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")

before(() => {
  globalThis.__hooks = hooksDir
})

describe("scope_lib split", () => {
  it("scope_lib.js is absent (expected)", () => {
    assert.equal(existsSync(join(hooksDir, "scope_lib.js")), false)
  })

  it("dispatch_lib.js source owns AFTER_WRITE_IMPL (expected)", () => {
    const src = readFileSync(join(hooksDir, "dispatch_lib.js"), "utf8")
    assert.ok(src.includes("var AFTER_WRITE_IMPL"))
    assert.ok(src.includes("function resolveAfterWriteCheck"))
  })

  it("access_membership_lib.js and access_lib.js do not own AFTER_WRITE_IMPL (expected)", () => {
    const membership = readFileSync(join(hooksDir, "access_membership_lib.js"), "utf8")
    const access = readFileSync(join(hooksDir, "access_lib.js"), "utf8")
    assert.equal(membership.includes("var AFTER_WRITE_IMPL"), false)
    assert.equal(access.includes("var AFTER_WRITE_IMPL"), false)
  })

  it("dispatch AFTER_WRITE_IMPL has every catalog AFTER_WRITE value (expected)", () => {
    const catalog = require(join(hooksDir, "catalog.js"))
    const dispatch = require(join(hooksDir, "dispatch_lib.js"))
    const impl = dispatch.AFTER_WRITE_IMPL
    assert.equal(typeof impl, "object")
    for (const fnName of Object.values(catalog.AFTER_WRITE)) {
      assert.equal(typeof impl[fnName], "function", fnName)
    }
  })

  it("access_membership_lib AFTER_WRITE_IMPL is undefined (expected)", () => {
    const membership = require(join(hooksDir, "access_membership_lib.js"))
    assert.equal(membership.AFTER_WRITE_IMPL, undefined)
  })

  it("nested re-exports load the root libs (expected)", () => {
    const nestedDispatch = require(join(hooksDir, "dispatch/dispatch_lib.js"))
    const nestedMembership = require(join(hooksDir, "access/access_membership_lib.js"))
    assert.equal(typeof nestedDispatch.AFTER_WRITE_IMPL, "object")
    assert.equal(nestedMembership.AFTER_WRITE_IMPL, undefined)
    assert.equal(typeof nestedMembership.userInMembers, "function")
  })
})
