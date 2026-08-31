/**
 * Brief 15 PR 6 / K35: three enrollment fields on `users`.
 *
 * The face signature is an attribute of the person, not of a scope. This
 * migration adds the columns and nothing else: no collection, no catalog row,
 * no hook, no AFTER_WRITE.
 *
 * Number is 017 because 015_walks.js and 016_checkins.js shipped after the
 * design brief froze 015_face_enrollment.js.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync, readdirSync, readFileSync } from "node:fs"
import { createRequire } from "node:module"
import { join } from "node:path"

import { deriveCollectionFields } from "../schema/derive_fields.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const migrationPath = join(root, "host/pb_migrations/017_face_enrollment.js")

/** Read here, not in a test body: a missing migration must fail loudly. */
const migrationSrc = readFileSync(migrationPath, "utf8")

const migrationCode = migrationSrc
  .replace(/\/\*[\s\S]*?\*\//g, " ")
  .replace(/^[ \t]*\/\/.*$/gm, " ")

const FACE_KB = 4096

describe("017_face_enrollment declares the three K35 columns on users", () => {
  const { collections, specs, migrationFiles } = deriveCollectionFields()
  const users = collections.get("users")
  const spec = specs.get("users")
  const byName = new Map(spec.fields.map((f) => [f.name, f]))

  it("is 017_face_enrollment.js, not 015 (expected)", () => {
    assert.equal(existsSync(join(root, "host/pb_migrations/015_face_enrollment.js")), false)
    assert.equal(migrationFiles.includes("017_face_enrollment.js"), true)
    assert.equal(migrationFiles.includes("015_walks.js"), true)
    assert.equal(migrationFiles.includes("016_checkins.js"), true)
  })

  it("adds the three fields to users and no new collection (expected)", () => {
    assert.ok(users.includes("enrollment_photos"), "users has no enrollment_photos")
    assert.ok(users.includes("face_signature"), "users has no face_signature")
    assert.ok(users.includes("face_signature_model"), "users has no face_signature_model")
    assert.equal(collections.has("faces"), false)
    assert.equal(collections.has("face_enrollment"), false)
    assert.doesNotMatch(migrationCode, /new Collection\(/)
    assert.doesNotMatch(migrationCode, /\bdefine\(/)
    const resolved = [
      ...migrationCode.matchAll(/findCollectionByNameOrId\("([a-z_]+)"\)/g),
    ].map((m) => m[1])
    assert.deepEqual([...new Set(resolved)], ["users"])
  })

  it("enrollment_photos is file, maxSelect 5, images only (expected)", () => {
    const field = byName.get("enrollment_photos")
    assert.equal(field.type, "file")
    assert.equal(field.maxSelect, 5)
    assert.ok(Array.isArray(field.mimeTypes) && field.mimeTypes.length > 0)
    for (const mime of field.mimeTypes) {
      assert.equal(
        String(mime).startsWith("image/"),
        true,
        "enrollment_photos mimeType is not an image: " + mime
      )
    }
  })

  it("face_signature JSON is capped at 4 KB (expected)", () => {
    const field = byName.get("face_signature")
    assert.equal(field.type, "json")
    assert.equal(field.maxSize, FACE_KB)
  })

  it("resolves users by name with fields.add, never addAt or pbc_ (error)", () => {
    assert.doesNotMatch(migrationCode, /pbc_/)
    assert.doesNotMatch(migrationCode, /addAt\(/)
    assert.ok(/fields\.add\(/.test(migrationCode))
    assert.doesNotMatch(migrationCode, /AutodateField/)
    assert.doesNotMatch(migrationCode, /name:\s*"(?:created|updated)"/)
  })

  it("adds no catalog PARENT_OF or AFTER_WRITE for faces (expected)", () => {
    const catalog = require(join(root, "host/pb_hooks/catalog.js"))
    assert.equal(Object.prototype.hasOwnProperty.call(catalog.PARENT_OF, "faces"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(catalog.AFTER_WRITE, "faces"), false)
    assert.equal(Object.prototype.hasOwnProperty.call(catalog.PARENT_OF, "users"), false)
    const hookNames = readdirSync(join(root, "host/pb_hooks"))
    assert.equal(hookNames.includes("face.pb.js"), false)
    assert.equal(hookNames.includes("faces.pb.js"), false)
  })
})
