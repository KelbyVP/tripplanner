/**
 * TDD 01 Phase 3 step 3.6: the synced set has ONE author, and it is the schema.
 *
 * Migration 020 discovers the set - "every define() collection with a scope
 * relation" - and gives each of those collections `rev` and `contested_fields`.
 * The client cannot re-derive that at runtime, so it reads the pack; and a pack
 * hand-maintained beside the migrations is a second answer to a question the
 * schema already answers, which is how the artwork/caption twins drifted.
 *
 * So the migration side is DERIVED here, by replaying every UP step
 * (`derive_fields.js`), and the pack is held to it in BOTH directions: a
 * collection that gains a `scope` fails this gate until somebody says whether a
 * device may push it, and a pack row naming a collection that does not sync
 * fails too.
 *
 * The second rule is the one that keeps the pack honest about natural keys: a
 * collection whose schema carries a FULL unique index must declare exactly that
 * index as its natural key. A partial unique index (`... WHERE status != ...`)
 * is deliberately NOT accepted as one - it identifies only the rows its
 * predicate admits, and a registry has no per-row predicate.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { existsSync } from "node:fs"
import { createRequire } from "node:module"
import { join } from "node:path"
import { deriveCollectionFields } from "./derive_fields.js"
import { repoRoot } from "../support/repo-root.js"
import { validatePack, defaultPaths } from "../../tools/sync-synced-collections.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const pack = require(join(root, "host/pb_hooks/synced_collections_pack.js"))

const { specs } = deriveCollectionFields()

/** Every base collection carrying a `scope` field: migration 020's own test. */
function syncedSet() {
  const names = []
  for (const [name, spec] of specs) {
    if (spec.type && spec.type !== "base") continue
    if (!spec.fields.some((f) => f.name === "scope")) continue
    names.push(name)
  }
  return names.sort()
}

/**
 * The unique indexes of one collection, as {columns, partial}.
 *
 * `CREATE UNIQUE INDEX x ON c (a, b) WHERE ...` - columns come out of the one
 * parenthesised list, and a WHERE makes it partial.
 */
function uniqueIndexes(name) {
  const spec = specs.get(name)
  const rows = []
  for (const sql of spec.indexes || []) {
    if (!/CREATE\s+UNIQUE\s+INDEX/i.test(sql)) continue
    const match = /\(([^)]*)\)/.exec(sql)
    if (!match) continue
    rows.push({
      columns: match[1].split(",").map((c) => c.trim()).filter(Boolean),
      partial: /\bWHERE\b/i.test(sql),
      sql,
    })
  }
  return rows
}

function names(list) {
  return (list || []).map((row) => row.name).sort()
}

/** Repo-relative paths a basis sentence cites, so a citation cannot rot. */
function citedPaths(basis) {
  return (basis.match(/[\w./-]+\.(?:mjs|js|cpp|h|json|md)/g) || []).filter((p) =>
    p.includes("/")
  )
}

describe("synced-collection pack vs the schema (step 3.6)", () => {
  it("the pack is well formed", () => {
    const verdict = validatePack(pack)
    assert.deepEqual(verdict.issues, [])
    assert.equal(verdict.ok, true)
  })

  it("every synced collection is decided, and only synced collections are", () => {
    const decided = names(pack.syncs).concat(names(pack.not_yet)).sort()
    assert.deepEqual(decided, syncedSet())
  })

  it("a declared natural key names real columns of its collection", () => {
    for (const row of pack.syncs) {
      const spec = specs.get(row.name)
      assert.ok(spec, "no migration creates " + row.name)
      const fields = spec.fields.map((f) => f.name)
      for (const field of row.natural_key) {
        assert.ok(
          fields.includes(field),
          row.name + " has no column " + field + " to key on"
        )
      }
    }
  })

  it("a full unique index IS the natural key, and a partial one is not one", () => {
    const declared = new Map(pack.syncs.map((row) => [row.name, row]))
    for (const name of syncedSet()) {
      const full = uniqueIndexes(name).filter((row) => !row.partial)
      if (!full.length) continue
      const row = declared.get(name)
      assert.ok(
        row,
        name + " carries a full unique index (" + full[0].sql + ") and is not declared"
      )
      assert.deepEqual(
        row.natural_key,
        full[0].columns,
        name + " declares a natural key its own unique index does not"
      )
    }

    // The four partial indexes in the tree are pipeline liveness rules, not row
    // identity. None of them may reach `syncs` by way of the rule above.
    const partials = syncedSet().filter((name) =>
      uniqueIndexes(name).some((row) => row.partial)
    )
    assert.deepEqual(partials.sort(), ["artworks", "captions", "tasks", "walks"])
    for (const name of partials) {
      const row = declared.get(name)
      if (!row) continue
      const full = uniqueIndexes(name).filter((index) => !index.partial)
      assert.ok(
        full.length,
        name + " is declared on the strength of a partial unique index"
      )
    }
  })

  it("intown_windows carries the named full unique index the pack declares (reverse)", () => {
    // Reverse of the direction above: the pack declares intown_windows' natural
    // key, so the schema must back that claim. The forward test above skips
    // collections without a full index, so deleting idx_intown_windows_natural
    // from 022 would stay green without this check.
    const row = pack.syncs.find((r) => r.name === "intown_windows")
    assert.ok(row, "intown_windows missing from pack syncs")
    const spec = specs.get("intown_windows")
    assert.ok(spec, "no migration creates intown_windows")
    const full = uniqueIndexes("intown_windows").filter((i) => !i.partial)
    assert.equal(
      full.length,
      1,
      "intown_windows must carry exactly one full unique index, found " + full.length
    )
    assert.match(
      full[0].sql,
      /CREATE UNIQUE INDEX idx_intown_windows_natural ON intown_windows/,
      "index name drifted from idx_intown_windows_natural"
    )
    assert.deepEqual(
      full[0].columns,
      ["scope", "place_name", "country", "first_date", "last_date"],
      "idx_intown_windows_natural column list drifted"
    )
    assert.deepEqual(full[0].columns, row.natural_key)
  })

  it("a basis that cites a file cites one that exists", () => {
    for (const row of pack.syncs) {
      const cited = citedPaths(row.basis)
      for (const rel of cited) {
        assert.ok(existsSync(join(root, rel)), row.name + " cites a missing " + rel)
      }
    }
  })

  it("the client's registry contract is met by every declared row", () => {
    // kvp::sync::CollectionRegistry::declare refuses a row with no natural key,
    // with an empty field in one, or with a field named twice. A pack row it
    // would refuse is a row no device would ever push, which is a silent
    // no-op rather than a decision.
    for (const row of pack.syncs) {
      assert.ok(row.natural_key.length > 0)
      assert.deepEqual(
        row.natural_key,
        [...new Set(row.natural_key)],
        row.name + " repeats a natural-key field"
      )
      for (const field of row.natural_key) assert.notEqual(field.trim(), "")
    }
  })
})

/**
 * The other half of a gate: the check has to be able to say NO.
 *
 * `validatePack` is what stands between a hand-edited pack and a client that
 * would read it, and a validator whose refusals are never exercised is a
 * validator nobody has seen refuse anything.
 */
describe("the pack check refuses what it says it refuses", () => {
  const good = () => JSON.parse(JSON.stringify({ rule: pack.rule, syncs: pack.syncs, not_yet: pack.not_yet }))

  function issuesFor(mutate) {
    const body = good()
    mutate(body)
    return validatePack(body).issues
  }

  function refuses(name, mutate, fragment) {
    it(name + " (error)", () => {
      const issues = issuesFor(mutate)
      assert.ok(
        issues.some((line) => line.includes(fragment)),
        "expected an issue naming " + fragment + ", got " + JSON.stringify(issues)
      )
    })
  }

  refuses("a pack that states no rule", (p) => delete p.rule, "does not state the rule")
  refuses("a missing syncs list", (p) => delete p.syncs, "syncs is missing")
  refuses("a missing not_yet list", (p) => delete p.not_yet, "not_yet is missing")
  refuses(
    "a syncs row that is not an object",
    (p) => p.syncs.push(7),
    "syncs[" + pack.syncs.length + "] is not an object"
  )
  refuses(
    "a syncs row with no name",
    (p) => p.syncs.push({}),
    "syncs[" + pack.syncs.length + "] has no name"
  )
  refuses(
    "a row with no natural key",
    (p) => (p.syncs[0].natural_key = []),
    "declares no natural key"
  )
  refuses(
    "a natural-key field with no name",
    (p) => (p.syncs[0].natural_key = ["trip", ""]),
    "field with no name"
  )
  refuses(
    "a natural-key field named twice",
    (p) => (p.syncs[0].natural_key = ["trip", "trip"]),
    "twice in its natural key"
  )
  refuses(
    "a row that does not answer the tombstone question",
    (p) => delete p.syncs[0].tombstones,
    "whether a delete leaves a tombstone"
  )
  refuses(
    "a policy no build can resolve",
    (p) => (p.syncs[0].policy = "newest-wins"),
    "policy must be one of"
  )
  refuses(
    "a natural key with nothing behind it",
    (p) => delete p.syncs[0].basis,
    "does not say what asserts its natural key"
  )
  refuses(
    "a not_yet row that is not an object",
    (p) => p.not_yet.push(7),
    "not_yet[" + pack.not_yet.length + "] is not an object"
  )
  refuses(
    "a not_yet row with no name",
    (p) => p.not_yet.push({ reason: "x" }),
    "not_yet[" + pack.not_yet.length + "] has no name"
  )
  refuses(
    "a collection held back with no reason",
    (p) => (p.not_yet[0].reason = "   "),
    "held back with no reason"
  )
  refuses(
    "one collection given two answers",
    (p) => p.not_yet.push({ name: p.syncs[0].name, reason: "both lists" }),
    "is listed twice"
  )

  it("and it accepts the pack that ships (expected)", () => {
    assert.deepEqual(validatePack(good()).issues, [])
  })

  it("the tool points at the pack and the twin on disk (expected)", () => {
    // A version bump that moves the JSON and forgets this tool would leave the
    // gate comparing a file that is not there against a twin that is.
    const paths = defaultPaths()
    assert.equal(paths.packVersion, pack.pack_version)
    assert.ok(existsSync(paths.jsonPath), paths.jsonPath)
    assert.ok(existsSync(paths.jsPath), paths.jsPath)
  })
})
