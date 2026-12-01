/**
 * S25: five enumerations were written twice with no twin gate.
 *
 * `documents.kind` vs DEFAULT_WATCH, `days.kind` vs DAY_KINDS, `occasions.kind`
 * vs OCCASION_KINDS, `occasions.exposure` / `occasions.activity_level` vs the
 * two timeline lists, and `tasks.status` vs statusFromState. Each pair could
 * drift, and a new document type was two code edits and a migration.
 *
 * The vocabulary pack is now the one source, and this file is the gate that
 * holds the migrations to it. The migration side is DERIVED, by replaying every
 * UP step (`derive_fields.js`), so the check reads the schema the product
 * actually has rather than a list anyone maintains.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { deriveCollectionFields } from "./derive_fields.js"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const pack = require(join(root, "host/pb_hooks/vocabulary_pack.js"))

/**
 * Pack key -> the select field that must hold exactly the same values.
 * Total in BOTH directions below: an enumeration the pack adds without a
 * column, or a column this table forgets, fails.
 */
const SELECT_OF = {
  day_kinds: ["days", "kind"],
  trip_kinds: ["trips", "type"],
  place_kinds: ["places", "type"],
  segment_kinds: ["segments", "kind"],
  occasion_kinds: ["occasions", "kind"],
  exposure: ["occasions", "exposure"],
  activity_level: ["occasions", "activity_level"],
  document_kinds: ["documents", "kind"],
  task_states: ["tasks", "state"],
  task_statuses: ["tasks", "status"],
  checkin_statuses: ["checkins", "status"],
}

const { specs } = deriveCollectionFields()

function selectValues(collection, field) {
  const spec = specs.get(collection)
  assert.ok(spec, "no migration creates collection " + collection)
  const found = spec.fields.find((f) => f.name === field)
  assert.ok(found, collection + " has no field " + field)
  assert.equal(found.type, "select", collection + "." + field + " is not a select")
  return found.values
}

describe("vocabulary pack vs migrations (S25)", () => {
  for (const key of Object.keys(SELECT_OF)) {
    const [collection, field] = SELECT_OF[key]
    it(
      "pack." + key + " equals " + collection + "." + field + " (expected)",
      () => {
        assert.deepEqual(
          [...selectValues(collection, field)].sort(),
          [...pack[key]].sort()
        )
      }
    )
  }

  it("names every enumeration the pack declares (expected)", () => {
    const enumerated = Object.keys(pack).filter((k) => k !== "pack_version" &&
      Array.isArray(pack[k]))
    assert.deepEqual(enumerated.sort(), Object.keys(SELECT_OF).sort())
  })

  it("default_watch covers every document kind (edge)", () => {
    assert.deepEqual(
      Object.keys(pack.default_watch).sort(),
      [...pack.document_kinds].sort()
    )
  })

  it("task_state_status maps every state to a declared status (edge)", () => {
    assert.deepEqual(
      Object.keys(pack.task_state_status).sort(),
      [...pack.task_states].sort()
    )
    for (const state of pack.task_states) {
      assert.ok(
        pack.task_statuses.indexOf(pack.task_state_status[state]) >= 0,
        "state " + state + " maps outside task_statuses"
      )
    }
  })

  it("fails loudly when a mapped column is absent (error)", () => {
    assert.throws(() => selectValues("days", "no_such_field"))
  })

  it("check-in verbs match the C++ list in order (expected)", () => {
    const cpp = readFileSync(join(root, "kit/CheckinVerb.cpp"), "utf8")
    const names = []
    for (const match of cpp.matchAll(/QStringLiteral\("([a-z_]+)"\)/g)) {
      if (names.indexOf(match[1]) < 0) names.push(match[1])
    }
    assert.deepEqual(names, pack.checkin_statuses)
  })
})

/**
 * The pack is only one source while nothing else re-states a list. A twin gate
 * that compares the pack to the migrations says nothing about a THIRD copy in a
 * hook lib, which is exactly what S25 found: DAY_KINDS, OCCASION_KINDS,
 * EXPOSURE, ACTIVITY_LEVEL, DEFAULT_WATCH and statusFromState each held their
 * own literal beside the column.
 *
 * The sweep is on VALUES, not on names, because a copy renames easily and its
 * contents cannot: any hook file that spells three or more values of one
 * enumeration as string literals is holding a copy of it.
 */
import { readFileSync, readdirSync } from "node:fs"

/**
 * Files allowed to spell a run of enumeration values, each with its reason.
 * An entry that names a file which no longer offends fails too, so the list
 * cannot rot into a blanket exemption.
 */
const LITERAL_ALLOW = {
  "vocabulary_pack.js": "the generated twin of the pack itself",
  "artwork_style_pack.js":
    "a generated pack twin; sync-artwork-styles.mjs is its gate",
  "caption_voice_pack.js":
    "a generated pack twin; sync-caption-voice.mjs is its gate",
}

/**
 * Every hook file, INCLUDING the ones in `pipeline/` and `dispatch/`.
 *
 * The first cut of this sweep was non-recursive, so a re-stated enumeration in
 * either subdirectory was invisible to the guard that exists to find it -
 * exactly the shape that made `host/tests/tools/local_instance.test.js`
 * non-recursive over `host/tools/`, and the engine modules under `pipeline/`
 * are the likeliest place for a day-kind table to reappear.
 */
function hookFiles() {
  const dir = join(root, "host/pb_hooks")
  const out = []
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    if (entry.isDirectory()) {
      for (const inner of readdirSync(join(dir, entry.name))) {
        if (inner.endsWith(".js")) out.push(entry.name + "/" + inner)
      }
      continue
    }
    if (entry.name.endsWith(".js")) out.push(entry.name)
  }
  return out.sort()
}

/**
 * A comparison is a USE of one value, never a copy of the list. Stripping the
 * operand of `=== "x"` (and its three siblings) before the sweep is what keeps
 * a two-branch `kind === "dinner" || kind === "show"` out of the offender list
 * while a re-stated table stays in it.
 */
function withoutComparisons(line) {
  return line.replace(/[!=]==?\s*"[^"]*"/g, "")
}

/** Lines this value appears on, quoted or as a bare object key. */
function linesOf(lines, value) {
  const quoted = '"' + value + '"'
  const bareKey = new RegExp("(^|[{,])\\s*" + value + "\\s*:")
  const out = []
  for (let i = 0; i < lines.length; i++) {
    const line = withoutComparisons(lines[i])
    if (line.indexOf(quoted) >= 0 || bareKey.test(line)) out.push(i)
  }
  return out
}

/**
 * A COPY of a list is a contiguous run; a USE of one value is scattered. So the
 * sweep asks whether three distinct values of one enumeration sit inside a
 * six-line window - which a branch on two kinds (`kind === "dinner" ||
 * kind === "show"`) never reaches and a re-stated table always does.
 */
const WINDOW = 6

function holdsCopy(text, values) {
  const lines = text.split(/\r?\n/)
  const marks = []
  for (const value of values) {
    for (const line of linesOf(lines, value)) marks.push({ line, value })
  }
  marks.sort((a, b) => a.line - b.line)
  for (let i = 0; i < marks.length; i++) {
    const seen = new Set()
    for (let j = i; j < marks.length && marks[j].line - marks[i].line < WINDOW; j++) {
      seen.add(marks[j].value)
    }
    if (seen.size >= 3) return true
  }
  return false
}

describe("no hook file holds a second copy of an enumeration (S25)", () => {
  it("sweeps the subdirectories, not only the hooks root (boundary)", () => {
    // A copy planted in `pipeline/` or `dispatch/` passed this guard while the
    // sweep was non-recursive, which is the whole defect it exists to catch.
    const swept = hookFiles()
    for (const name of ["pipeline/coalesce.js", "dispatch/after_write.js"]) {
      assert.ok(swept.includes(name), name + " is never swept for a copy")
    }
  })

  const offenders = new Map()
  for (const file of hookFiles()) {
    const text = readFileSync(join(root, "host/pb_hooks", file), "utf8")
    for (const key of Object.keys(SELECT_OF)) {
      if (holdsCopy(text, pack[key])) {
        if (!offenders.has(file)) offenders.set(file, [])
        offenders.get(file).push(key)
      }
    }
  }

  it("sweeps every hook file and finds only allowlisted copies (expected)", () => {
    const unlisted = [...offenders.keys()].filter(
      (f) => !Object.prototype.hasOwnProperty.call(LITERAL_ALLOW, f)
    )
    assert.deepEqual(
      unlisted,
      [],
      "these hook files spell an enumeration out instead of reading the " +
        "vocabulary pack: " +
        unlisted.join(", ")
    )
  })

  it("keeps no dead allowlist entry (edge)", () => {
    for (const file of Object.keys(LITERAL_ALLOW)) {
      assert.ok(
        offenders.has(file),
        file + " is allowlisted but no longer spells an enumeration out"
      )
    }
  })
})

/**
 * Phase G, steps G.1-G.2. A day kind is not merely a legal string: three flags
 * on its row are what every feature reads, so `is_moving`,
 * `has_departure_deadline` and `spends_local_cash` decide behavior and the NAME
 * decides nothing (product-spec.md 3.1, corollary to I3).
 *
 * The map is total over `day_kinds` in both directions, because a partial map
 * is the C43 shape one level out: a new road-trip day kind that quietly reads
 * as "no deadline, no cash, not moving" is the same silent hole a `kind ===
 * "port"` branch was.
 */
const dayKindLib = require(join(root, "host/pb_hooks/shared/day_kind_lib.js"))

const DAY_KIND_FLAGS = [
  "is_moving",
  "has_departure_deadline",
  "spends_local_cash",
]

describe("day_kind_flags carry the behavior (G.1)", () => {
  it("is total over day_kinds in both directions (expected)", () => {
    assert.deepEqual(
      Object.keys(pack.day_kind_flags).sort(),
      [...pack.day_kinds].sort()
    )
  })

  it("every row declares a label and three booleans (edge)", () => {
    for (const kind of pack.day_kinds) {
      const row = pack.day_kind_flags[kind]
      assert.equal(typeof row.label, "string", kind + " has no label")
      assert.ok(row.label.trim(), kind + " has an empty label")
      for (const flag of DAY_KIND_FLAGS) {
        assert.equal(
          typeof row[flag],
          "boolean",
          kind + "." + flag + " is not a boolean"
        )
      }
      assert.deepEqual(
        Object.keys(row).sort(),
        ["label"].concat(DAY_KIND_FLAGS).sort(),
        kind + " carries a key the flag contract does not declare"
      )
    }
  })

  it("preserves the cruise behavior the flags replace (expected)", () => {
    // These three readings ARE the branches G.6 deletes, so the pack has to
    // reproduce them exactly or the deletion is a behavior change wearing the
    // costume of a refactor.
    //   cash:     kind in {port, disembark}          -> spends_local_cash
    //   timeline: kind in {port, embark, disembark}  -> !is_moving
    //   caption:  kind === "sea"                     -> is_moving
    assert.deepEqual(
      pack.day_kinds.filter((k) => dayKindLib.spendsLocalCash(k)).sort(),
      ["disembark", "drive", "port", "rest"]
    )
    assert.deepEqual(
      pack.day_kinds.filter((k) => dayKindLib.isMoving(k)).sort(),
      ["drive", "sea"]
    )
    assert.deepEqual(
      pack.day_kinds.filter((k) => dayKindLib.hasDepartureDeadline(k)).sort(),
      ["port"]
    )
  })

  it("reads a kind the vocabulary does not declare as no flags (error)", () => {
    // The twin gate above makes an undeclared kind unreachable from the column,
    // so this is the fail-closed answer rather than a fallback anyone relies on.
    assert.equal(dayKindLib.isMoving("bicycle"), false)
    assert.equal(dayKindLib.spendsLocalCash(""), false)
    assert.equal(dayKindLib.hasDepartureDeadline(null), false)
    assert.equal(dayKindLib.labelOf("bicycle"), "")
  })

  it("names the same day kinds the pack does (boundary)", () => {
    assert.deepEqual([...dayKindLib.dayKinds()].sort(), [...pack.day_kinds].sort())
  })
})

/**
 * Two vocabularies Phase 1 added outside the pack, each still with one home.
 *
 * `vocabulary_pack.js` is the home for the five enumerations S25 named, and
 * SELECT_OF above is total over it in both directions - so a NEW enumeration
 * cannot be added to that table without adding it to the pack, and the guard
 * that exists for this class silently covers none of the vocabularies migration
 * 020 introduced. Two of them are stated twice:
 *
 *   `sources.license`   - `license_lib.LICENSES` is the one author of what a
 *                         licence means, and `licenseKeys()` exists in that
 *                         file with the comment "for a select column". The
 *                         migration now calls it instead of re-typing the
 *                         seven names.
 *   `devices.platform`  - `invite_lib.decideRegister` refuses a platform the
 *                         column would refuse anyway, so it restates the
 *                         column's four values. It keeps its own copy no more:
 *                         `DEVICE_PLATFORMS` is exported and this gate holds it
 *                         to the schema.
 *
 * Both are set comparisons off the REPLAYED migrations, so a column edited in a
 * later migration is read as the column the product has.
 */
const licenseLib = require(join(root, "host/pb_hooks/license_lib.js"))
const inviteLib = require(join(root, "host/pb_hooks/routes/invite_lib.js"))

describe("Phase 1 vocabularies outside the pack (step 1.7, 1.18)", () => {
  it("license_lib names exactly the sources.license values (expected)", () => {
    assert.deepEqual(
      [...selectValues("sources", "license")].sort(),
      licenseLib.licenseKeys()
    )
  })

  it("license_lib.licenseKeys is what the migration writes (boundary)", () => {
    // Not merely equal as sets: the migration reads the lib, so the column's
    // declared order IS the lib's order. A hand-typed list that happened to
    // agree today would pass the check above and drift on the next licence.
    assert.deepEqual(selectValues("sources", "license"), licenseLib.licenseKeys())
  })

  it("invite_lib names exactly the devices.platform values (expected)", () => {
    assert.deepEqual(
      [...selectValues("devices", "platform")].sort(),
      [...inviteLib.DEVICE_PLATFORMS].sort()
    )
  })

  it("deviceBodyFor's default is one of those platforms (edge)", () => {
    const body = inviteLib.deviceBodyFor({}, { user: "u", home_scope: "s" })
    assert.ok(
      inviteLib.DEVICE_PLATFORMS.indexOf(body.platform) >= 0,
      "the default platform '" + body.platform + "' is not a column value"
    )
  })
})
