/**
 * The rule freeze (TDD step 1.4, gap C8).
 *
 * The gate's own audit only ever asked whether a rule was the EMPTY string -
 * "collections N/N ruled" means "none of them is open to the world", which a
 * collection whose five rules had drifted onto the wrong template passes
 * comfortably. C8 asks for the strict comparison, and this is it, as two links
 * that must both hold:
 *
 *   live server  ==  what the migrations write   (replayed, not listed)
 *   migrations   ==  RULES[TEMPLATE_OF[name]]    (the one template table)
 *
 * Either link alone would miss something. Comparing only to the replay lets a
 * migration write five hand-typed strings that no template produces; comparing
 * only to `RULES` says nothing about the server actually running.
 *
 * Needs a live PocketBase, like the isolation suite.
 */
import { describe, it, before } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { deriveCollectionFields } from "../schema/derive_fields.js"
import { repoRoot } from "../support/repo-root.js"
import {
  hasPb,
  URL as HARNESS_URL,
  ADMIN_EMAIL as HARNESS_EMAIL,
  ADMIN_PASSWORD as HARNESS_PASSWORD,
  authAdmin,
} from "../support/index.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const { RULES, TEMPLATE_OF } = require(join(root, "host/pb_hooks/collection_rules.js"))
const { specs } = deriveCollectionFields()

const URL = HARNESS_URL || "http://127.0.0.1:18091"
const ADMIN_EMAIL = HARNESS_EMAIL || "admin@tripplanner.test"
const ADMIN_PASSWORD = HARNESS_PASSWORD || "AdminPass-TripPlanner-01!"

const RULE_KEYS = ["listRule", "viewRule", "createRule", "updateRule", "deleteRule"]

/** PocketBase serves "" for a locked rule in some shapes; both read as null. */
function normalizeRule(value) {
  return value === "" || value === undefined ? null : value
}

let live = new Map()

describe("live rules equal the migrations (C8, step 1.4)", { skip: !hasPb }, () => {
  before(async () => {
    const pb = await authAdmin({ url: URL, email: ADMIN_EMAIL, password: ADMIN_PASSWORD })
    const list = await pb.collections.getFullList({ batch: 200 })
    for (const collection of list) {
      if (String(collection.name).startsWith("_")) continue
      if (String(collection.type) === "view") continue
      live.set(String(collection.name), collection)
    }
  })
  it("serves every collection the migrations create, and no other (expected)", () => {
    const served = [...live.keys()].filter((n) => n !== "users").sort()
    const built = [...specs.keys()].filter((n) => n !== "users").sort()
    assert.deepEqual(served, built)
  })

  it("serves each collection's five rules exactly as written (expected)", () => {
    const drift = []
    for (const [name, collection] of live) {
      const spec = specs.get(name)
      if (!spec) continue
      for (const key of RULE_KEYS) {
        const served = normalizeRule(collection[key])
        const written = normalizeRule(spec[key])
        if (served !== written) {
          drift.push(`${name}.${key}: server ${served}, migrations ${written}`)
        }
      }
    }
    assert.deepEqual(drift, [])
  })
})

describe("the migrations equal RULES (C8, step 1.4)", () => {
  it("names every collection in TEMPLATE_OF, and no other (expected)", () => {
    const built = [...specs.keys()].filter((n) => n !== "users").sort()
    assert.deepEqual(built, Object.keys(TEMPLATE_OF).sort())
  })

  it("writes RULES[template] for every templated collection (expected)", () => {
    const drift = []
    for (const [name, template] of Object.entries(TEMPLATE_OF)) {
      if (template === "special") continue
      const spec = specs.get(name)
      const expected = RULES[template]
      for (const key of RULE_KEYS) {
        const written = normalizeRule(spec[key])
        const wanted = normalizeRule(expected[key])
        if (written !== wanted) {
          drift.push(`${name}.${key}: migrations ${written}, ${template} ${wanted}`)
        }
      }
    }
    assert.deepEqual(drift, [])
  })

  it("lands the two template moves 020 makes (expected)", () => {
    // The moves are the reason a regex over `define()` cannot answer this
    // question: both collections are created on a different template.
    assert.equal(specs.get("devices").listRule, RULES.T7.listRule)
    assert.equal(specs.get("devices").createRule, null)
    assert.equal(specs.get("conflicts").listRule, RULES.T6.listRule)
    assert.equal(specs.get("conflicts").createRule, null)
    assert.equal(specs.get("conflicts").deleteRule, null)
  })

  it("leaves `scopes` on the rules contract 5.1 publishes (edge)", () => {
    // The one collection no template produces. It is compared to the migration
    // that builds it, and the migration to the contract, which is why it is not
    // simply skipped.
    const scopes = specs.get("scopes")
    assert.equal(TEMPLATE_OF.scopes, "special")
    assert.equal(scopes.createRule, '@request.auth.id != ""')
    assert.match(scopes.listRule, /members\.id \?= @request\.auth\.id/)
    assert.match(scopes.updateRule, /owners\.id \?= @request\.auth\.id/)
  })
})
