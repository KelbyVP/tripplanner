/**
 * S34, second half: task-source policy was a hardcoded branch set.
 *
 * `task_cutover_lib.isCashOrderConcern` keyed a scope rule on the substring
 * `":cash_order"`; `reminders_util.shouldStampDocumentOnConfirm` keyed a
 * document write on the prefix `"watch:"`; and `reminders_lib` decided a
 * notice's `source` from whether its concern key started with `"entry:"`.
 * Three policies, three literals, in three files, with nothing naming the set
 * of concern-key namespaces the product actually has.
 *
 * The namespaces and their policies are pack data now.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import { validatePack } from "../../tools/sync-task-policy.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const pack = require(join(root, "host/pb_hooks/task_policy_pack.js"))
const policy = require(join(root, "host/pb_hooks/reminders/task_policy_lib.js"))
const cutover = require(join(root, "host/pb_hooks/reminders/task_cutover_lib.js"))
const util = require(join(root, "host/pb_hooks/reminders_util.js"))

describe("task policy pack (S34)", () => {
  it("passes its own validator (expected)", () => {
    const result = validatePack(pack)
    assert.deepEqual(result.issues, [])
    assert.equal(result.ok, true)
  })

  it("names every namespace the product writes (expected)", () => {
    assert.deepEqual(
      pack.policies.map((p) => p.id).sort(),
      ["cash_order", "entry", "trip", "watch"]
    )
  })
})

describe("policy lookups read the pack (S34)", () => {
  it("finds the scope-bound namespace by its token (expected)", () => {
    assert.equal(policy.isScopeBound("trip:t1:cash_order"), true)
    assert.equal(policy.isScopeBound("trip:t1:checkin"), false)
    assert.equal(policy.isScopeBound("watch:d1:365"), false)
  })

  it("finds the document-stamping namespace by its prefix (expected)", () => {
    assert.equal(policy.stampsDocumentOnConfirm("watch:d1:365"), true)
    assert.equal(policy.stampsDocumentOnConfirm("entry:t1:schengen:eta:tr1"), false)
    assert.equal(policy.stampsDocumentOnConfirm("trip:t1:checkin"), false)
  })

  it("resolves a notice source from the namespace, with a default (expected)", () => {
    assert.equal(policy.sourceFor("entry:t1:schengen:eta:tr1"), "entry")
    assert.equal(policy.sourceFor("trip:t1:checkin"), "trip")
    assert.equal(policy.sourceFor("watch:d1:365"), pack.default_source)
    assert.equal(policy.sourceFor("nothing_like_a_key"), pack.default_source)
  })

  it("treats an absent or empty key as no namespace (error)", () => {
    for (const key of ["", null, undefined, 0]) {
      assert.equal(policy.isScopeBound(key), false)
      assert.equal(policy.stampsDocumentOnConfirm(key), false)
      assert.equal(policy.sourceFor(key), pack.default_source)
    }
  })

  it("matches a prefix only at position zero (boundary)", () => {
    // `trip:t1:watch:x` must not stamp a document: the watch namespace is a
    // prefix, and a nested token is a different key.
    assert.equal(policy.stampsDocumentOnConfirm("trip:t1:watch:x"), false)
    assert.equal(policy.stampsDocumentOnConfirm("watch:"), true)
  })
})

describe("the three old callers are on the pack (S34)", () => {
  it("keeps the cutover rule answering as it did (expected)", () => {
    assert.equal(cutover.isScopeBoundConcern("trip:t1:cash_order"), true)
    assert.equal(cutover.isScopeBoundConcern("trip:t1:checkin"), false)
  })

  it("keeps the confirm-stamp rule answering as it did (expected)", () => {
    assert.equal(util.shouldStampDocumentOnConfirm("watch:d1:365"), true)
    assert.equal(util.shouldStampDocumentOnConfirm("entry:t1:x:y:z"), false)
  })

  it("leaves no concern-key literal in the three callers (expected)", () => {
    const offenders = []
    for (const file of [
      "reminders/task_cutover_lib.js",
      "reminders_util.js",
      "reminders/reminders_lib.js",
    ]) {
      const text = readFileSync(join(root, "host/pb_hooks", file), "utf8")
        .split(/\r?\n/)
        .map((line) => line.replace(/\/\/.*$/, ""))
        .filter((line) => !/^\s*[*]/.test(line))
        .join("\n")
      for (const token of pack.policies.map((p) => p.token)) {
        // A builder may still SPELL a key it writes; what it may not do is
        // decide a policy from one. The test looks for the decision shapes:
        // indexOf on the token, or a comparison against it. Comments are
        // stripped first, because the three call sites now carry a comment
        // saying what the literal used to be.
        const decides = new RegExp(
          "indexOf\\(\\s*\"" + token + "\"|===\\s*\"" + token + "\""
        )
        if (decides.test(text)) offenders.push(file + " " + token)
      }
    }
    assert.deepEqual(offenders, [])
  })
})
