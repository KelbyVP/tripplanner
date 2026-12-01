/**
 * S35: two functions read as enforced rules and had no production caller.
 *
 * `timeline_lib.assertParentScope` and `entry_rules_lib.passportMeetsRule` both
 * look like rules the server applies. Neither was reached from any hook or
 * tool. A rule-shaped function nobody calls is worse than no function: the next
 * reader takes its existence as evidence that the rule is enforced, and writes
 * the next feature on that assumption.
 *
 * The gap named two functions. This is the class: every export whose NAME
 * promises enforcement must be reached from production code, or sit in a cited
 * allowlist. The allowlist has a rot check, so an entry that names an export
 * which no longer exists - or one that has since acquired a caller - fails too.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { readFileSync, readdirSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()

/**
 * A name that PROMISES the call happens.
 *
 * `assert*` and `require*` throw, so their existence says a write is refused
 * somewhere; `*MeetsRule` says a rule is applied. `validate*` and `check*` are
 * deliberately NOT in this set: they return a verdict, which is a computation a
 * caller may or may not act on, and design brief 05 defines `validateDay` and
 * `validateOccasion` as exactly that. The names below are the ones a reader is
 * entitled to read as enforcement.
 */
const RULE_SHAPED = /^(assert|require)[A-Z]|MeetsRule$/

/**
 * Rule-shaped exports with no production caller, each with the reason its
 * absence is deliberate. An entry that is gone, or that has gained a caller,
 * fails the rot check below.
 */
const NO_PRODUCTION_CALLER = {
  "entry/entry_rules_lib.js passportMeetsRule":
    "design brief 03 locks it uncalled: for emit_mode " +
    "always_until_confirmed, buildEntryPrompts IGNORES passportMeetsRule.ok " +
    "in v1, and the function exists so pure tests can pin the passport-fitness " +
    "arithmetic and a later brief can fork a stronger title " +
    "(docs/design-brief-03-entry-requirements.md:559,862). Deleting it would " +
    "delete the pinned arithmetic; calling it would change shipped behaviour " +
    "that brief locks.",
}

const HOOKS = join(root, "host/pb_hooks")
const TOOLS = join(root, "host/tools")

/**
 * Every hook library, at the root and in the subdirectories.
 *
 * The first cut read only `*_lib.js` at the root, and the naming is not a
 * reliable guide to what holds a rule: `packing_validate.js` exports a real
 * `assertNoPrivateLeak`, and `packing_helpers.js`, `packing_attributes.js`,
 * `reminders_util.js` and `reminders_eval_io.js` are libraries by every
 * measure except their filenames. A dead `assert*` in any of them read as
 * enforced and was never swept.
 *
 * `*.pb.js` is the one exclusion, and it is a rule rather than a convenience:
 * a wired half never exports (host/tests/schema/hook_entry_shape.test.js
 * enforces that) and requiring one runs its registration calls, which have no
 * meaning outside the JSVM.
 */
function hookFiles() {
  const out = []
  for (const entry of readdirSync(HOOKS, { withFileTypes: true })) {
    if (entry.isDirectory()) {
      for (const inner of readdirSync(join(HOOKS, entry.name))) {
        if (inner.endsWith(".js")) out.push(entry.name + "/" + inner)
      }
      continue
    }
    if (!entry.name.endsWith(".js")) continue
    if (entry.name.endsWith(".pb.js")) continue
    out.push(entry.name)
  }
  return out.sort()
}

/** Every production source file a caller could live in. */
function productionSources() {
  const out = []
  const walk = (dir, prefix) => {
    for (const entry of readdirSync(dir, { withFileTypes: true })) {
      if (entry.isDirectory()) {
        walk(join(dir, entry.name), prefix + entry.name + "/")
        continue
      }
      if (/\.(js|mjs)$/.test(entry.name)) {
        out.push([prefix + entry.name, join(dir, entry.name)])
      }
    }
  }
  walk(HOOKS, "host/pb_hooks/")
  walk(TOOLS, "host/tools/")
  return out
}

const SOURCES = productionSources()

/**
 * Every line of `text` with its comments removed.
 *
 * `//` to end of line, and `/* ... *\/` wherever it starts and ends, including
 * across lines. A line-shape test is not enough and the gap was live: the first
 * cut dropped `//` lines and ` * ` continuation lines only, so `/** name *\/`
 * on one line - the shape every docblock in this tree opens with - still read
 * as a call, and a planted rule-shaped export with no caller went green again
 * the moment one such line named it. Comments are stripped, never counted,
 * because this file exists to prove a call happens.
 *
 * The ` * ` continuation filter stays after the strip, because `reachedOutside`
 * feeds this ONE LINE AT A TIME for the defining file, and a single line lifted
 * out of a docblock carries no opener for the state below to have seen.
 */
function stripComments(text) {
  const out = []
  let inBlock = false
  for (const line of String(text).split(/\r?\n/)) {
    let code = ""
    let i = 0
    while (i < line.length) {
      if (inBlock) {
        const close = line.indexOf("*/", i)
        if (close < 0) break
        inBlock = false
        i = close + 2
        continue
      }
      const block = line.indexOf("/*", i)
      const rest = line.indexOf("//", i)
      if (rest >= 0 && (block < 0 || rest < block)) {
        code += line.slice(i, rest)
        break
      }
      if (block >= 0) {
        code += line.slice(i, block)
        inBlock = true
        i = block + 2
        continue
      }
      code += line.slice(i)
      break
    }
    out.push(code)
  }
  return out
}

/**
 * Whole-word mentions in code, with comments stripped.
 *
 * Both halves were found the hard way. A substring match reported `validateDay`
 * as called, because `validateDayAshore` contains it. A match that counted
 * comments reported `passportMeetsRule` as called, because one line inside
 * `buildEntryPrompts` says in a comment that it ignores it.
 */
function mentions(text, name) {
  const code = stripComments(text)
    .filter((line) => !/^\s*[*]/.test(line))
    .join("\n")
  return new RegExp("\\b" + name + "\\b").test(code)
}

/**
 * True when production code reaches the name.
 *
 * Two ways count. Another file may mention it - `lib.name(`, a destructure, a
 * catalog string - because the question is whether anything reaches it at all.
 * Or its own file may call it from another body, which is how an internal
 * helper is reached: through the exported rules that call it. What does NOT
 * count is the declaration and the `module.exports` line, which every dead
 * export has too.
 */
function reachedOutside(defFile, name) {
  for (const [rel, abs] of SOURCES) {
    const text = readFileSync(abs, "utf8")
    if (!rel.endsWith("/" + defFile)) {
      if (mentions(text, name)) return true
      continue
    }
    // Stripped as a whole file, not line by line, so a name sitting inside a
    // docblock on a line that carries neither the opener nor a leading `*` is
    // still a comment here.
    const own = stripComments(text)
      .filter((line) => mentions(line, name))
      .filter((line) => !new RegExp("function\\s+" + name + "\\s*\\(").test(line))
      .filter((line) => !new RegExp("^\\s*" + name + ":\\s*" + name + ",?\\s*$").test(line))
    if (own.length > 0) return true
  }
  return false
}

/**
 * Hook files this sweep could not load, and therefore did not check.
 *
 * A bare `continue` in the catch below made every rule-shaped export in a
 * library that throws at require time invisible while the gate stayed green -
 * a fail-open in the guard against fail-open. The names land here instead and
 * an assertion below reads them.
 */
const SKIPPED = []

function ruleShapedExports() {
  const found = []
  for (const file of hookFiles()) {
    let mod
    try {
      mod = require(join(HOOKS, file))
    } catch (err) {
      SKIPPED.push(file + " (" + err.message + ")")
      continue
    }
    if (!mod || typeof mod !== "object") continue
    for (const name of Object.keys(mod)) {
      if (typeof mod[name] !== "function") continue
      if (!RULE_SHAPED.test(name)) continue
      found.push([file, name])
    }
  }
  return found
}

const RULES = ruleShapedExports()

describe("every rule-shaped export is reached (S35)", () => {
  it("finds rule-shaped exports to check at all (expected)", () => {
    assert.ok(RULES.length > 8, "the sweep found " + RULES.length + " exports")
  })

  it("sweeps every hook library, not only the _lib.js ones (boundary)", () => {
    // The first cut read only `*_lib.js` at the hooks root, so a dead
    // `assert*` in one of these passed unseen - and `packing_validate.js`
    // already exports a real rule-shaped `assertNoPrivateLeak`, which is the
    // proof the class is live in the tree rather than hypothetical.
    const swept = hookFiles()
    for (const name of [
      "packing_validate.js",
      "packing_helpers.js",
      "packing_attributes.js",
      "reminders_util.js",
      "reminders_eval_io.js",
      "catalog.js",
    ]) {
      assert.ok(swept.includes(name), name + " is never swept for a dead rule")
    }
  })

  it("skips no hook file silently (error)", () => {
    // A library that throws at require time used to be swallowed by a bare
    // `continue`, so every rule-shaped export in it went unchecked and the
    // gate stayed green. A skip has to be loud or the sweep is a fail-open.
    assert.deepEqual(
      SKIPPED,
      [],
      "these hook files could not be required, so their rule-shaped exports " +
        "were never checked: " + SKIPPED.join(", ")
    )
  })

  it("names no unreached rule outside the allowlist (expected)", () => {
    const orphans = RULES.filter(
      ([file, name]) =>
        !reachedOutside(file, name) &&
        !Object.prototype.hasOwnProperty.call(
          NO_PRODUCTION_CALLER,
          file + " " + name
        )
    ).map(([file, name]) => file + " " + name)
    assert.deepEqual(
      orphans,
      [],
      "these promise enforcement and nothing under host/pb_hooks or " +
        "host/tools calls them: " + orphans.join(", ")
    )
  })

  it("keeps every allowlist entry live and still uncalled (edge)", () => {
    for (const key of Object.keys(NO_PRODUCTION_CALLER)) {
      const [file, name] = key.split(" ")
      assert.ok(
        RULES.some(([f, n]) => f === file && n === name),
        key + " is allowlisted but is no longer a rule-shaped export"
      )
      assert.equal(
        reachedOutside(file, name),
        false,
        key + " has a production caller now; drop the allowlist entry"
      )
    }
  })

  it("gives every allowlist entry a reason (edge)", () => {
    for (const key of Object.keys(NO_PRODUCTION_CALLER)) {
      assert.ok(NO_PRODUCTION_CALLER[key].length > 40, key + " has no real reason")
    }
  })

  it("recognises the shapes it claims to (boundary)", () => {
    for (const name of [
      "assertDayAshore",
      "requireScope",
      "assertCheckinRefs",
      "passportMeetsRule",
    ]) {
      assert.ok(RULE_SHAPED.test(name), name)
    }
    for (const name of [
      "asId",
      "loadPack",
      "buildEntryPrompts",
      "validateOccasion",
      "checkBerths",
    ]) {
      assert.equal(RULE_SHAPED.test(name), false, name)
    }
  })

  it("does not count a comment or a longer name as a call (boundary)", () => {
    assert.equal(mentions("// calls validateDay somewhere", "validateDay"), false)
    assert.equal(mentions(" * validateDay is pure", "validateDay"), false)
    assert.equal(mentions("ashore.validateDayAshore(values)", "validateDay"), false)
    assert.equal(mentions("var r = lib.validateDay(day)", "validateDay"), true)
  })

  it("does not count a block comment as a call (boundary)", () => {
    // The first cut stripped `//` lines and ` * ` continuation lines only, so
    // every OTHER shape a block comment takes still read as a call. A planted
    // `assertNeverCalledProbe` with no caller was caught; adding the single
    // line `/** assertNeverCalledProbe */` to any file under host/pb_hooks
    // turned the sweep green again. That is the same fail-open this file's own
    // docblock says it closed - a guard that counts comments proves nothing.
    assert.equal(mentions("/** validateDay */", "validateDay"), false)
    assert.equal(mentions("/* validateDay is pure */", "validateDay"), false)
    assert.equal(mentions("var n = 1 /* validateDay */", "validateDay"), false)
    assert.equal(mentions("/*\nvalidateDay\n*/", "validateDay"), false)
    assert.equal(mentions("*/ validateDay", "validateDay"), false)
    // Code either side of a block comment is still code.
    assert.equal(mentions("/* why */ lib.validateDay(day)", "validateDay"), true)
    assert.equal(mentions("/* a */\nvar r = lib.validateDay(d)", "validateDay"), true)
  })
})
