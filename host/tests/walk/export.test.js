/**
 * Seam: approved walk rows -> client/assets/leaveby/walk_manifest.json.
 *
 * This is the step that makes the minutes a PIPELINE OUTPUT rather than a file
 * somebody typed. It has run: the nine ports that ship carry numbers a model
 * produced, a person approved, and a row can be traced back to, and the hand
 * estimates they replaced are deleted.
 *
 * Three things this file pins hardest:
 *
 *   - It refuses to write an empty table. An export that published nothing
 *     would leave `by_port` empty, and an empty `by_port` blanks the leave-by
 *     for every port at once - the one failure mode that strands a traveller.
 *   - Provenance is not optional. `source` is written as "pipeline", every
 *     entry carries the provider's `basis` sentence and a per-port sha256 over
 *     the canonical payload, and a blank basis is a named failure rather than
 *     an entry that merely looks curated.
 *   - The publish order is the SHARED one. Two approved rows for one port
 *     resolve by `created` desc with `id` as the final tiebreak (defect C46) -
 *     never by `updated`, which this exporter's own status writes bump.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createHash } from "node:crypto"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  canonicalPayload,
  nextBundleVersion,
  pickPublishSet,
  planWalkExport,
  readExistingManifest,
  runExport,
  sha256Entry,
  writeManifest,
} from "../../tools/export-walk-bundle-lib.mjs"
import { methodPack } from "../../tools/walk-hooks.mjs"
import { DAY_DEFS } from "../../../kit/data/trips/reference-trip-data.js"
import { repoRoot } from "../support/repo-root.js"


/** Every export is scoped since TDD step 2.6 (gap C17a, invariant I6). */
const EXPORT_SCOPE = "scopeA"

const root = repoRoot()

const SHIPPED_MANIFEST = "client/assets/leaveby/walk_manifest.json"

/**
 * The port calls a shipped manifest has no row for.
 *
 * Case-sensitive on purpose, and the reason is the client:
 * LeaveByWalkPack::lookup keys a QHash<QString, WalkPackEntry> on the port
 * name, so "HALIFAX" does not answer for "Halifax" - it misses, and the
 * leave-by for that day paints nothing. A case-insensitive check here would
 * pass a manifest the app cannot read.
 */
function portsMissingFrom(manifest, portNames) {
  const table = (manifest && manifest.by_port) || {}
  return portNames.filter((name) => !Object.prototype.hasOwnProperty.call(table, name))
}

const METHOD = methodPack.methods["pier-to-centre-2026.08"]

function row(over) {
  return Object.assign(
    {
      id: "walk0000000001",
      trip: "trip01",
      subject_collection: "days",
      subject_key: "days:spain:palma-de-mallorca",
      role: "ashore",
      place_name: "Palma de Mallorca",
      country: "Spain",
      status: "approved",
      walk_min: 25,
      taxi_min: 10,
      port_agent: "",
      basis: "pier is 1.4 km from the Born along the seafront promenade",
      method_version: "2026.08.1",
      created: "2026-08-24 09:00:00.000Z",
      updated: "2026-08-24 09:00:00.000Z",
    },
    over || {}
  )
}

function sha256(text) {
  return createHash("sha256").update(text, "utf8").digest("hex")
}

/** An fs double that records writes instead of touching the disk. */
function fakeFs(seed) {
  const files = Object.assign({}, seed || {})
  const calls = []
  return {
    files,
    calls,
    mkdirSync(dir) {
      calls.push(["mkdir", dir])
    },
    writeFileSync(p, body) {
      calls.push(["write", p])
      files[p] = body
    },
    renameSync(from, to) {
      calls.push(["rename", from, to])
      files[to] = files[from]
      delete files[from]
    },
  }
}

describe("rows become a by_port table", () => {
  it("keys on place_name verbatim and carries the provider's basis (expected)", () => {
    const plan = planWalkExport({
      approved: [row({})],
      published: [],
      existingManifest: { bundle_version: "2026.08.23.4" },
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.equal(plan.ok, true)
    assert.deepEqual(plan.issues, [])
    assert.deepEqual(Object.keys(plan.by_port), ["Palma de Mallorca"])
    const entry = plan.by_port["Palma de Mallorca"]
    assert.equal(entry.walk_min, 25)
    assert.equal(entry.taxi_min, 10)
    assert.equal(entry.country, "Spain")
    assert.equal(entry.port_agent, "")
    assert.match(entry.basis, /seafront promenade/)
    assert.equal(entry.walk_id, "walk0000000001")
  })

  it("per-port sha256 is over the canonical payload, keys sorted (expected)", () => {
    const plan = planWalkExport({
      approved: [row({})],
      published: [],
      existingManifest: {},
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    const entry = plan.by_port["Palma de Mallorca"]
    const canonical =
      '{"basis":"pier is 1.4 km from the Born along the seafront promenade",' +
      '"port_agent":"","taxi_min":10,"walk_min":25}'
    assert.equal(canonicalPayload(entry), canonical)
    assert.equal(entry.sha256, sha256(canonical))
    assert.equal(sha256Entry(entry), sha256(canonical))
  })

  it("source is pipeline and method_version comes off the row (expected)", () => {
    const plan = planWalkExport({
      approved: [row({ method_version: "2026.09.2" })],
      published: [],
      existingManifest: {},
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.equal(plan.source, "pipeline")
    assert.equal(plan.method_version, "2026.09.2")
    // Trip-wide padding is the curated method pack's, not a row's.
    assert.deepEqual(plan.contingency, { walk: 0, taxi: 5 })
    assert.equal(plan.default_buffer_min, 15)
  })

  it("bundle_version increments the same-day suffix (edge)", () => {
    const plan = planWalkExport({
      approved: [row({})],
      published: [],
      existingManifest: { bundle_version: "2026.08.24.1" },
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.equal(plan.bundle_version, "2026.08.24.2")
    assert.equal(nextBundleVersion({}, "2026.08.24"), "2026.08.24.1")
  })

  it("two approved rows for one port resolve newest-first by created then id (edge)", () => {
    const older = row({ id: "walk0000000001", walk_min: 18, created: "2026-08-20 09:00:00.000Z" })
    const newer = row({ id: "walk0000000002", walk_min: 31, created: "2026-08-24 09:00:00.000Z" })
    const plan = planWalkExport({
      approved: [older, newer],
      published: [],
      existingManifest: {},
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.equal(plan.by_port["Palma de Mallorca"].walk_min, 31)
    assert.equal(plan.supersede.length, 1)
    assert.equal(plan.supersede[0].id, "walk0000000001")
    // The id tiebreak, on two rows sharing the 012_autodate sentinel created.
    const tieA = row({ id: "walkaaaaaaaaaa1", walk_min: 7, created: "1970-01-01 00:00:00.000Z" })
    const tieB = row({ id: "walkzzzzzzzzzz9", walk_min: 9, created: "1970-01-01 00:00:00.000Z" })
    const tied = pickPublishSet([tieA, tieB])
    assert.equal(tied.publish[0].id, "walkzzzzzzzzzz9")
  })

  it("a published row loses to a newer approved one (edge)", () => {
    const plan = planWalkExport({
      approved: [row({ id: "walk0000000002", walk_min: 31, created: "2026-08-24 09:00:00.000Z" })],
      published: [row({ id: "walk0000000001", walk_min: 18, status: "published", created: "2026-08-01 09:00:00.000Z" })],
      existingManifest: {},
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.equal(plan.by_port["Palma de Mallorca"].walk_min, 31)
    assert.equal(plan.supersede[0].id, "walk0000000001")
  })
})

describe("the exporter refuses what would blank a leave-by", () => {
  it("zero approved rows is a named failure, not an empty table (error)", () => {
    const plan = planWalkExport({
      approved: [],
      published: [],
      existingManifest: { by_port: { Halifax: {} } },
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.equal(plan.ok, false)
    assert.equal(Object.keys(plan.by_port).length, 0)
    assert.match(plan.issues.join(" "), /no walk rows to publish/)
  })

  it("a blank place_name is named rather than keyed on an empty string (error)", () => {
    const plan = planWalkExport({
      approved: [row({ place_name: "" })],
      published: [],
      existingManifest: {},
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.equal(plan.ok, false)
    assert.match(plan.issues.join(" "), /walk0000000001 has no place_name/)
  })

  it("minutes that walk_lib rejects are rejected here too (error)", () => {
    const cases = [
      [{ walk_min: 18.5 }, /whole number/],
      [{ taxi_min: -1 }, /below 0/],
      [{ walk_min: 999 }, /above 120/],
      [{ walk_min: null }, /walk_min is missing/],
      [{ basis: "" }, /basis is empty/],
      [{ basis: "too short" }, /shorter than 12/],
    ]
    for (const [over, re] of cases) {
      const plan = planWalkExport({
        approved: [row(over)],
        published: [],
        existingManifest: {},
        todayUtc: "2026-08-24",
        method: METHOD,
      })
      assert.equal(plan.ok, false, JSON.stringify(over))
      assert.match(plan.issues.join(" "), re, JSON.stringify(over))
    }
  })

  it("two rows claiming one port name is a named failure (error)", () => {
    const plan = planWalkExport({
      approved: [
        row({ id: "walk0000000001", subject_key: "days:spain:palma-de-mallorca" }),
        row({ id: "walk0000000002", subject_key: "days:spain:palma-again" }),
      ],
      published: [],
      existingManifest: {},
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.equal(plan.ok, false)
    assert.match(plan.issues.join(" "), /Palma de Mallorca is claimed by two rows/)
  })

  it("rows disagreeing about method_version is a named failure (error)", () => {
    const plan = planWalkExport({
      approved: [
        row({ id: "walk0000000001" }),
        row({ id: "walk0000000002", place_name: "Ibiza", subject_key: "days:spain:ibiza", method_version: "2026.09.9" }),
      ],
      published: [],
      existingManifest: {},
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.equal(plan.ok, false)
    assert.match(plan.issues.join(" "), /method_version/)
  })

  it("a control character in a hashed field is named (boundary)", () => {
    // The client gate recomputes each sha256 in PowerShell. A control character
    // is where the two escapers would part company: JSON.stringify turns a tab
    // into \t and a newline into \n. Nothing in a route description needs
    // either. Accented letters are NOT excluded - see the next case.
    for (const over of [
      { basis: "pier is 1.4 km from the Born\talong the promenade" },
      { basis: "pier is 1.4 km from the Born\nalong the promenade" },
      { port_agent: "+34 971 555 0100\r" },
    ]) {
      const plan = planWalkExport({
        approved: [row(over)],
        published: [],
        existingManifest: {},
        todayUtc: "2026-08-24",
        method: METHOD,
      })
      assert.equal(plan.ok, false, JSON.stringify(over))
      assert.match(plan.issues.join(" "), /control character/)
    }
  })

  it("an accented place name is published verbatim and hashes the same (boundary)", () => {
    // The live model answers with a cedilla in "Plaça Major". Mangling a
    // street name to keep a hash simple would be the exporter rewriting the
    // provider's own words; JSON.stringify leaves a non-ASCII letter literal
    // and UTF-8 bytes are UTF-8 bytes on both sides, so it does not have to.
    const basis = "Passeig des Born to Plaça Major, along the seafront"
    const plan = planWalkExport({
      approved: [row({ basis })],
      published: [],
      existingManifest: {},
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.equal(plan.ok, true, plan.issues.join(" "))
    const entry = plan.by_port["Palma de Mallorca"]
    assert.equal(entry.basis, basis)
    assert.equal(
      canonicalPayload(entry),
      '{"basis":"' + basis + '","port_agent":"","taxi_min":10,"walk_min":25}'
    )
    assert.equal(entry.sha256, sha256(canonicalPayload(entry)))
  })

  it("a quote or backslash in the basis survives the canonical form (boundary)", () => {
    const plan = planWalkExport({
      approved: [row({ basis: 'the "Born" quarter, via C\\Sant Joan and the seafront' })],
      published: [],
      existingManifest: {},
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.equal(plan.ok, true)
    const entry = plan.by_port["Palma de Mallorca"]
    assert.equal(
      canonicalPayload(entry),
      '{"basis":"the \\"Born\\" quarter, via C\\\\Sant Joan and the seafront",' +
        '"port_agent":"","taxi_min":10,"walk_min":25}'
    )
    assert.equal(entry.sha256, sha256(canonicalPayload(entry)))
  })
})

describe("the manifest reaches disk atomically", () => {
  it("writes a tmp sibling, then renames (boundary)", () => {
    const plan = planWalkExport({
      approved: [row({})],
      published: [],
      existingManifest: {},
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    const fs = fakeFs()
    const body = writeManifest("/out/walk_manifest.json", plan, fs)
    assert.deepEqual(fs.calls.map((c) => c[0]), ["mkdir", "write", "rename"])
    assert.equal(fs.calls[1][1], "/out/walk_manifest.json.tmp")
    assert.equal(body.source, "pipeline")
    assert.equal(body.bundle_version, plan.bundle_version)
    assert.deepEqual(Object.keys(body).sort(), [
      "bundle_version",
      "by_port",
      "contingency",
      "default_buffer_min",
      "method_version",
      // TDD step 2.6 (gap C17b): a bundle records the scope it came from.
      "scope",
      "source",
    ])
  })

  it("a failure mid-write leaves the old file byte-identical (error)", () => {
    const previous = '{"source":"placeholder"}\n'
    const fs = fakeFs({ "/out/walk_manifest.json": previous })
    fs.writeFileSync = () => {
      throw new Error("disk full")
    }
    const plan = planWalkExport({
      approved: [row({})],
      published: [],
      existingManifest: {},
      todayUtc: "2026-08-24",
      method: METHOD,
    })
    assert.throws(() => writeManifest("/out/walk_manifest.json", plan, fs), /disk full/)
    assert.equal(fs.files["/out/walk_manifest.json"], previous)
  })

  it("an unreadable or non-object manifest reads as an empty table (edge)", () => {
    assert.deepEqual(readExistingManifest(join(root, "no-such-walk-manifest.json")), {
      by_port: {},
    })
    // A directory, and a document that is not an object, both read as empty
    // rather than throwing: an unreadable previous manifest must not stop an
    // export, it only means there is no version number to increment.
    assert.deepEqual(readExistingManifest(root), { by_port: {} })
    assert.deepEqual(readExistingManifest(join(root, "host/tests/walk/export.test.js")), {
      by_port: {},
    })
    const shipped = readExistingManifest(
      join(root, "client/assets/leaveby/walk_manifest.json")
    )
    assert.equal(typeof shipped.by_port, "object")
  })
})

describe("runExport against a fake PocketBase", () => {
  function fakePb(rows) {
    const updates = []
    return {
      updates,
      collection(name) {
        assert.equal(name, "walks")
        return {
          async getFullList({ filter }) {
            const want = /status = "(\w+)"/.exec(filter)[1]
            return rows.filter((r) => r.status === want)
          },
          async update(id, patch) {
            updates.push([id, patch.status])
          },
        }
      },
    }
  }

  it("publishes approved rows and supersedes the losers (expected)", async () => {
    const rows = [
      row({ id: "walk0000000001", walk_min: 18, status: "published", created: "2026-08-01 09:00:00.000Z" }),
      row({ id: "walk0000000002", walk_min: 31, created: "2026-08-24 09:00:00.000Z" }),
    ]
    const pb = fakePb(rows)
    const fs = fakeFs()
    const out = await runExport({ scope: EXPORT_SCOPE,
      pb,
      destPath: "/out/walk_manifest.json",
      todayUtc: "2026-08-24",
      method: METHOD,
      fsImpl: fs,
    })
    assert.equal(out.ok, true)
    assert.equal(out.published, 1)
    assert.equal(out.superseded, 1)
    assert.deepEqual(pb.updates, [
      ["walk0000000002", "published"],
      ["walk0000000001", "superseded"],
    ])
    assert.match(fs.files["/out/walk_manifest.json"], /"source": "pipeline"/)
  })

  it("--dry-run writes nothing and moves no row (edge)", async () => {
    const pb = fakePb([row({})])
    const fs = fakeFs()
    const out = await runExport({ scope: EXPORT_SCOPE,
      pb,
      destPath: "/out/walk_manifest.json",
      dryRun: true,
      todayUtc: "2026-08-24",
      method: METHOD,
      fsImpl: fs,
    })
    assert.equal(out.ok, true)
    assert.equal(out.dryRun, true)
    assert.deepEqual(pb.updates, [])
    assert.deepEqual(fs.calls, [])
  })

  it("an unusable row stops the whole export (error)", async () => {
    const pb = fakePb([row({ basis: "" })])
    const fs = fakeFs()
    const out = await runExport({ scope: EXPORT_SCOPE,
      pb,
      destPath: "/out/walk_manifest.json",
      todayUtc: "2026-08-24",
      method: METHOD,
      fsImpl: fs,
    })
    assert.equal(out.ok, false)
    assert.deepEqual(pb.updates, [])
    assert.deepEqual(fs.calls, [])
  })
})

describe("the exporter sits on the shared engine", () => {
  it("imports pickPublishSet, nextBundleVersion and writeJsonAtomic (expected)", () => {
    // The "authored but nothing imported it" shape is what let defect C46
    // survive its own fix: the shared comparator existed and four twins still
    // ran their own. A named import is the cheapest proof it does not recur.
    const src = readFileSync(join(root, "host/tools/export-walk-bundle-lib.mjs"), "utf8")
    assert.match(src, /from "\.\/asset-export-lib\.mjs"/)
    for (const name of ["nextBundleVersion", "pickPublishSet", "writeJsonAtomic"]) {
      assert.match(src, new RegExp("\\b" + name + "\\b"), name + " is not imported")
    }
    // No row comparator of its own. `seen.sort()` on version strings is not
    // one; ordering `rows`, `live` or `publish` here would be.
    assert.doesNotMatch(
      src,
      /\b(rows|live|publish|approved|published)\.sort\(/,
      "the exporter orders asset rows itself instead of through pickPublishSet"
    )
    assert.doesNotMatch(src, /row-order\.mjs/, "the exporter reaches past pickPublishSet")
  })
})

describe("the shipped manifest covers the itinerary the LIVE lookup keys on", () => {
  // client/tools/walk_pack_check.ps1 -TripPath reads the DESIGN FIXTURE's
  // portTitle fields. The live path never opens that file: LeaveByViewModel
  // looks the pack up by DayRow::portName, which arrives from the server's
  // days.place_name verbatim, and days.place_name is seeded from DAY_DEFS here.
  // So the fixture-side pass proves the look-lock screen and this pass proves
  // the ship. Without it a port call that exists only on the live trip ships a
  // blank leave-by with every gate green.
  const portNames = DAY_DEFS.filter((d) => d.kind === "port").map((d) => d.place_name)

  it("every port call of the reference trip has a by_port row (expected)", () => {
    const manifest = JSON.parse(readFileSync(join(root, SHIPPED_MANIFEST), "utf8"))
    assert.ok(portNames.length >= 1, "the reference trip has no port call to cover")
    assert.deepEqual(portsMissingFrom(manifest, portNames), [])
    assert.equal(manifest.source, "pipeline")
  })

  it("a port call the manifest never named is reported (error)", () => {
    const manifest = { by_port: { Halifax: { walk_min: 17 } } }
    assert.deepEqual(portsMissingFrom(manifest, ["Halifax", "Sydney NS"]), ["Sydney NS"])
  })

  it("a row that differs only in case is a miss, as it is in the client (edge)", () => {
    // QHash<QString, WalkPackEntry>::value is case-sensitive, so "HALIFAX"
    // answers nothing for "Halifax" and that day paints no leave-by. A gate
    // that matched loosely would pass a manifest the app reads as absent.
    assert.deepEqual(portsMissingFrom({ by_port: { HALIFAX: {} } }, ["Halifax"]), ["Halifax"])
  })

  it("no by_port table at all misses every port (boundary)", () => {
    assert.deepEqual(portsMissingFrom({}, ["Halifax"]), ["Halifax"])
    assert.deepEqual(portsMissingFrom(null, ["Halifax"]), ["Halifax"])
    assert.deepEqual(portsMissingFrom({ by_port: {} }, []), [])
  })
})

describe("walk export on sparse input", () => {
  it("names a blank place_name and refuses an empty plan without inputs (boundary)", () => {
    const blank = planWalkExport({ approved: [row({ id: "walk0000000002", place_name: "" })], todayUtc: "2026-09-01" })
    assert.equal(blank.ok, false)
    assert.match(blank.issues.join("|"), /walk0000000002 has no place_name/)
    const none = planWalkExport({})
    assert.equal(none.ok, false)
    assert.match(none.issues.join("|"), /no walk rows to publish/)
    assert.equal(none.scope, "")
    assert.equal(none.method_version, "")
  })

  it("names a control character and two rows for one port (error)", () => {
    const tab = planWalkExport({
      approved: [row({ id: "walk0000000003", basis: "pier is 1.4 km\talong the seafront" }), row({ id: "walk0000000004", port_agent: "x\ny", place_name: "Vigo", subject_key: "days:spain:vigo" })],
      todayUtc: "2026-09-01",
      method: METHOD,
    })
    assert.match(tab.issues.join("|"), /walk0000000003 holds a control character in basis/)
    assert.match(tab.issues.join("|"), /walk0000000004 holds a control character in port_agent/)
  })

  it("hashes an entry with no fields and reads a missing manifest as empty (boundary)", () => {
    assert.equal(canonicalPayload(null), '{"basis":"","port_agent":"","taxi_min":null,"walk_min":null}')
    assert.equal(sha256Entry(undefined).length, 64)
    assert.deepEqual(readExistingManifest("Z:/nowhere/walk_manifest.json").by_port, {})
  })

  it("writes an empty by_port table when the plan has none (boundary)", () => {
    const fs = fakeFs()
    writeManifest("out/walk_manifest.json", { bundle_version: "2026-09-01", method_version: "", source: "pipeline" }, fs)
    const written = JSON.parse(Object.values(fs.files)[0])
    assert.deepEqual(written.by_port, {})
    assert.equal(written.scope, "")
  })
})