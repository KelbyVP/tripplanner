/**
 * Every collection the client names must be one the migrations create (I-2).
 *
 * WHY THIS EXISTS
 * ---------------
 * D-1 found the one client writer aimed at `items.state`, a column migration
 * `020` step 1.20 deletes: the day `020` reached `:8091`, every Pack tap would
 * have 400ed and every row would have painted unpacked. Nothing structural saw
 * it. The two assertions that came out of D-1 count requests in two particular
 * flows, so a PATCH added to a third flow passes them both.
 *
 * `pipeline/contract.assertAgainstSchema` already refuses to boot a SERVER
 * descriptor that promises a field its collection lacks. This is the same
 * question asked of the CLIENT: `host/`, `client/`, `features/`, `app/` and
 * `kit/` name collections in their descriptors and channels, and the schema
 * those names refer to lives in `host/pb_migrations/`. The names are derived
 * from the sources and the schema is derived by replaying the migrations, so
 * neither side is a list anybody maintains.
 *
 * The sources are read as text, for the reason `sync_envelope_twin.test.js`
 * gives: running a C++ binary from a node test would make this gate depend on
 * a configured Qt kit that `tools/verify.ps1` deliberately does not have.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync, statSync } from "node:fs"
import { join, relative, sep } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { deriveCollectionFields } from "./derive_fields.js"

const ROOT = repoRoot()

/** The unique homes a client-side source can live in. */
const HOMES = ["client", "host", "features", "app", "kit"]

/**
 * Directories whose sources are not the shipped client.
 *
 * `tests` holds fakes that script a server, and one of them scripts the very
 * `items` path this gate refuses - deliberately, to prove the shipped code
 * never asks for it. `vendor` is a generated copy of a shared library and is
 * gated by `vendor_sync.test.js` instead.
 */
const SKIP_DIRS = new Set(["tests", "vendor", "_work", "build"])

const SOURCE_SUFFIXES = [".cpp", ".h", ".qml"]

/** Every shipped source under the unique homes, repo-relative. */
function shippedSources() {
  const out = []
  const walk = (dir) => {
    for (const entry of readdirSync(dir)) {
      const full = join(dir, entry)
      if (statSync(full).isDirectory()) {
        if (SKIP_DIRS.has(entry)) continue
        walk(full)
        continue
      }
      if (!SOURCE_SUFFIXES.some((s) => entry.endsWith(s))) continue
      out.push(relative(ROOT, full).split(sep).join("/"))
    }
  }
  for (const home of HOMES) walk(join(ROOT, home))
  return out
}

/** Comments stripped, so prose naming a collection is not a call naming one. */
function code(relativePath) {
  return readFileSync(join(ROOT, relativePath), "utf8")
    .replace(/\/\*[\s\S]*?\*\//g, "")
    .split("\n")
    .filter((line) => {
      const trimmed = line.trim()
      return !trimmed.startsWith("//") && !trimmed.startsWith("*")
    })
    .join("\n")
}

/**
 * Every collection a shipped source aims a REST call at, as
 * `{ collection -> [files] }`.
 *
 * Three shapes, because the tree writes three: the literal path, the
 * `recordsUrl(base, QStringLiteral("x"))` helper each descriptor file holds,
 * and the `collection` slot of an `AssetDescriptor` (its second member, which
 * `AssetChannel::recordsPath` turns into the same path).
 */
function namedCollections() {
  const found = new Map()
  const add = (name, file) => {
    if (!found.has(name)) found.set(name, [])
    if (!found.get(name).includes(file)) found.get(name).push(file)
  }
  const patterns = [
    /\/api\/collections\/([a-z_][a-z0-9_]*)\/records/g,
    /recordsUrl\([^;]*?QStringLiteral\("([a-z_][a-z0-9_]*)"\)/g,
    /AssetDescriptor\s+k\w+\{\s*QLatin1StringView\("[^"]*"\),\s*QLatin1StringView\("([a-z_][a-z0-9_]*)"\)/g,
  ]
  for (const file of shippedSources()) {
    const body = code(file)
    for (const pattern of patterns) {
      pattern.lastIndex = 0
      let match
      while ((match = pattern.exec(body)) !== null) add(match[1], file)
    }
  }
  return found
}

describe("the collections the shipped client names", () => {
  const named = namedCollections()
  const schema = deriveCollectionFields().collections

  it("finds the calls at all, so an empty sweep cannot pass (expected)", () => {
    // Every one of these is a call a screen depends on. If the shapes above
    // stop matching, this gate would go quietly green while asserting nothing.
    for (const name of ["days", "occasions", "artworks", "packing_plans", "checkins"]) {
      assert.ok(named.has(name), "no shipped source names " + name)
    }
    assert.ok(named.size >= 8, "only " + named.size + " collections found")
  })

  it("names only collections the migrations create (expected)", () => {
    const unknown = []
    for (const [name, files] of named) {
      if (!schema.has(name)) unknown.push(name + " (" + files.join(", ") + ")")
    }
    assert.deepEqual(
      unknown,
      [],
      "no migration in host/pb_migrations creates: " + unknown.join("; ")
    )
  })

  it("never names `items`, whose state column 020 deletes (error)", () => {
    // Brief 17 K9 was amended by D-1: per-item state is
    // `packing_plans.item_states`, per (trip, traveler), and it is written
    // through the offline queue rather than PATCHed. A client that reaches for
    // `items` again is reaching for the column S12 removed.
    assert.equal(
      named.has("items"),
      false,
      "shipped sources name `items`: " + (named.get("items") || []).join(", ")
    )
  })

  it("authorizes trip_items writes with the migration's trip and scope (expected)", () => {
    // 023 requires relation fields `trip` and `scope`. A writer that still
    // filters `trip_id`, or that names the collection without reading a
    // login from AssetLoginPool, is the unauthenticated POST this gate is for.
    assert.ok(named.has("trip_items"), "no shipped source names trip_items")
    const files = named.get("trip_items")
    for (const file of files) {
      const body = code(file)
      assert.ok(body.includes('QStringLiteral("trip")'), file + " omits trip")
      assert.ok(body.includes('QStringLiteral("scope")'), file + " omits scope")
      assert.ok(body.includes("loginFor("), file + " does not read AssetLoginPool")
      assert.ok(body.includes(".token("), file + " does not send the session token")
      assert.equal(body.includes("trip_id"), false, file + " still names trip_id")
      assert.equal(body.includes(":8091"), false, file + " names a live port")
      assert.equal(body.includes("100.102.12.105"), false, file + " names a live host")
      assert.equal(body.includes("PocketBase"), false, file + " names the server product")
    }
  })

  it("verify-ui scans client qml and refuses a split URL unless the file is cited (expected)", () => {
    const runner = readFileSync(join(ROOT, "tools/verify-ui.ps1"), "utf8")
    const gate = readFileSync(join(ROOT, "tools/gates/ui-static.ps1"), "utf8")
    assert.ok(runner.includes("gates\\ui-static.ps1"), "verify-ui does not run the static sweep")
    assert.ok(gate.includes("client\\qml"), "verify-ui omits client\\qml")
    assert.match(gate, /\$splitUrl/, "verify-ui has no split-URL pattern")
    assert.match(gate, /https\?:/, "verify-ui split pattern does not match https:")
    assert.ok(gate.includes("_ANDROID_OPENSSL_URL"), "openssl pin is not cited")
    assert.ok(gate.includes("host\\DriveUploadTransport.cpp"), "Drive upload is not cited")
    assert.ok(gate.includes("host\\DriveHttp.cpp"), "Drive http is not cited")
    assert.ok(gate.includes("host\\DriveOAuth.cpp"), "Drive oauth is not cited")
    assert.ok(gate.includes("host\\DriveOAuth.h"), "Drive oauth header is not cited")
    assert.ok(gate.includes("host\\UpdateService.h"), "update feed file is not cited")
    assert.ok(gate.includes("update feed"), "update feed allowlist has no reason")
  })

  it("keeps the pack's state field and the schema's in step (expected)", () => {
    // The other half of the same defect: the collection can be right while the
    // field is the deleted one. The client writes exactly this field name.
    const plans = schema.get("packing_plans")
    assert.ok(plans.includes("item_states"), "packing_plans lost item_states")
    assert.ok(
      code("host/PackingDescriptor.cpp").includes('"item_states"'),
      "PackingDescriptor no longer names item_states"
    )
    assert.ok(
      !schema.get("items").includes("state"),
      "items.state is back; the client would have two answers for one fact"
    )
  })
})
