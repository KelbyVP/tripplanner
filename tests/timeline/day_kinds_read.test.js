/**
 * G.6 Then-cell: add only a day_kinds row; every subsystem produces output.
 * Needles are constructed so this file never contains a kind === "port" branch.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import {
  existsSync,
  readFileSync,
  readdirSync,
} from "node:fs"
import { dirname, extname, join, relative } from "node:path"
import { fileURLToPath } from "node:url"
import {
  loadJsonPack,
  defaultPaths,
  REQUIRED_KINDS,
} from "../../tools/sync-day-kinds.mjs"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const requireCjs = createRequire(import.meta.url)
const timeline = requireCjs(join(root, "pb/pb_hooks/timeline_lib.js"))
const cash = requireCjs(join(root, "pb/pb_hooks/cash_planner_lib.js"))
const caption = requireCjs(join(root, "pb/pb_hooks/caption_lib.js"))
const artwork = requireCjs(join(root, "pb/pb_hooks/artwork_prompt_lib.js"))
const climate = requireCjs(join(root, "pb/pb_hooks/packing_climate.js"))
const factsTwin = requireCjs(join(root, "pb/pb_hooks/caption_facts_pack.js"))
const climateTwin = requireCjs(join(root, "pb/pb_hooks/packing_climate_pack.js"))

const KIND_EQ_PORT = ["kind", "===", JSON.stringify("port")].join(" ")
const K_EQ_PORT = ["k", "===", JSON.stringify("port")].join(" ")
const KIND_NE_PORT = ["kind", "!==", JSON.stringify("port")].join(" ")
const KIND_EQ2_PORT = ["kind", "==", JSON.stringify("port")].join(" ")

const SKIP_DIRS = new Set([
  ".git",
  "node_modules",
  "build",
  "build-tests",
  "_verify",
  "pb_data",
])
const SKIP_EXT = new Set([
  ".png",
  ".jpg",
  ".jpeg",
  ".exe",
  ".pdf",
  ".wasm",
  ".bin",
  ".dll",
])

const LAYOVER = {
  label: "Layover",
  is_moving: false,
  has_departure_deadline: true,
  spends_local_cash: true,
}

function toPosix(p) {
  return p.split("\\").join("/")
}

function listSites(scanRoot, trees, needle) {
  const hits = []
  function walk(absDir) {
    let entries
    try {
      entries = readdirSync(absDir, { withFileTypes: true })
    } catch {
      return
    }
    for (const ent of entries) {
      const abs = join(absDir, ent.name)
      if (ent.isDirectory()) {
        if (SKIP_DIRS.has(ent.name)) continue
        walk(abs)
        continue
      }
      if (!ent.isFile()) continue
      if (SKIP_EXT.has(extname(ent.name).toLowerCase())) continue
      const rel = toPosix(relative(scanRoot, abs))
      let text = ""
      try {
        text = readFileSync(abs, "utf8")
      } catch {
        text = ""
      }
      if (rel.includes(needle) || text.includes(needle)) hits.push(rel)
    }
  }
  for (const tree of trees) {
    walk(join(scanRoot, tree))
  }
  hits.sort()
  return hits
}

function collectionBlock(src, name) {
  const token = `define(app, users, scopes, "${name}"`
  const start = src.indexOf(token)
  if (start < 0) return ""
  const next = src.indexOf("define(app, users, scopes,", start + token.length)
  return src.slice(start, next < 0 ? src.length : next)
}

function shippedPack() {
  return loadJsonPack(defaultPaths().jsonPath)
}

function cloneWithLayover() {
  const cloned = JSON.parse(JSON.stringify(shippedPack()))
  cloned.kinds.layover = { ...LAYOVER }
  return cloned
}

function loadKindsLib() {
  return requireCjs(join(root, "pb/pb_hooks/day_kinds_lib.js"))
}

describe("day_kinds pack read", () => {
  it("adding only a layover row produces timeline output", () => {
    const clonedPack = cloneWithLayover()
    const day = { date: "2026-09-29", kind: "layover", country: "Canada" }
    const v = timeline.validateDay(day, clonedPack)
    assert.equal(v.ok, true, (v.errors || []).join("; "))
    const drafts = timeline.defaultOccasionsForDayKind("layover", clonedPack)
    assert.ok(drafts.length >= 1)
    assert.equal(drafts[0].template_id, "layover.other")
  })

  it("adding only a layover row produces cash output", () => {
    const clonedPack = cloneWithLayover()
    const out = cash.portDaysByCountry(
      [{ kind: "layover", country: "Canada" }],
      null,
      clonedPack
    )
    assert.equal(out.Canada, 1)
  })

  it("adding only a layover row produces caption slot output", () => {
    const clonedPack = cloneWithLayover()
    assert.equal(caption.slotOf("layover", clonedPack), "layover")
  })

  it("adding only a layover row produces artwork timeOfDay output", () => {
    const clonedPack = cloneWithLayover()
    const ctx = artwork.contextFromSubject(
      { kind: "layover", date: "2026-09-29" },
      clonedPack
    )
    assert.equal(ctx.timeOfDay, "morning")
    assert.equal(
      artwork.contextFromSubject({ kind: "dinner" }, null).timeOfDay,
      "evening"
    )
    assert.equal(
      artwork.contextFromSubject({ kind: "nope", start: "12:00" }).timeOfDay,
      "midday"
    )
  })

  it("adding only a layover row produces caption facts context without a facts-pack date row", () => {
    const clonedPack = cloneWithLayover()
    const ctx = caption.deriveContext({
      row: {
        date: "2099-01-01",
        kind: "layover",
        place_name: "X",
        country: "Y",
      },
      dayKinds: clonedPack,
    })
    assert.equal(ctx.slot, "layover")
    assert.equal(String(ctx.facts_hash || "").length, 64)
    assert.equal(
      factsTwin.by_date && factsTwin.by_date["2099-01-01"],
      undefined
    )
  })

  it("adding only a layover row produces climate output without a by_kind.layover row", () => {
    const clonedPack = cloneWithLayover()
    const band = climate.resolveClimateForDay(
      { kind: "layover" },
      climateTwin,
      clonedPack
    )
    assert.equal(band.t_low_c, climateTwin.default_band.t_low_c)
    assert.deepEqual(band, climateTwin.default_band)
    assert.equal(climateTwin.by_kind && climateTwin.by_kind.layover, undefined)
  })

  it("cash omits a layover row when spends_local_cash is false", () => {
    const clonedPack = cloneWithLayover()
    clonedPack.kinds.layover.spends_local_cash = false
    const out = cash.portDaysByCountry(
      [{ kind: "layover", country: "Canada" }],
      null,
      clonedPack
    )
    assert.equal(out.Canada, undefined)
  })

  it("timeline unknown kind still returns no drafts", () => {
    assert.deepEqual(timeline.defaultOccasionsForDayKind("nope"), [])
    assert.deepEqual(timeline.defaultOccasionsForDayKind("hotel", null), [])
    assert.equal(
      timeline.validateDay(
        { date: "2026-09-29", kind: "port", country: "Canada" },
        null
      ).ok,
      false
    )
  })

  it("flag fallback is_moving produces Travel transit", () => {
    const clonedPack = cloneWithLayover()
    clonedPack.kinds.trek = {
      label: "Trek",
      is_moving: true,
      has_departure_deadline: false,
      spends_local_cash: false,
    }
    const drafts = timeline.defaultOccasionsForDayKind("trek", clonedPack)
    assert.equal(drafts.length, 1)
    assert.equal(drafts[0].template_id, "trek.transit")
    assert.equal(drafts[0].label, "Travel")
    assert.equal(drafts[0].kind, "transit")
  })

  it("flag fallback all-false produces At rest", () => {
    const clonedPack = cloneWithLayover()
    clonedPack.kinds.idle = {
      label: "Idle",
      is_moving: false,
      has_departure_deadline: false,
      spends_local_cash: false,
    }
    const drafts = timeline.defaultOccasionsForDayKind("idle", clonedPack)
    assert.equal(drafts.length, 1)
    assert.equal(drafts[0].template_id, "idle.other")
    assert.equal(drafts[0].label, "At rest")
    assert.equal(drafts[0].kind, "other")
  })

  it("slotOf empty kind is empty; unknown kind throws", () => {
    assert.equal(caption.slotOf(""), "")
    assert.equal(caption.slotOf(null), "")
    assert.equal(caption.slotOf("   "), "")
    assert.throws(() => caption.slotOf("other"), /unknown day kind/)
    assert.throws(() => caption.slotOf("port", null), /pack required/)
  })

  it("climate throws on a kind the day_kinds pack does not name", () => {
    assert.throws(
      () =>
        climate.resolveClimateForDay(
          { kind: "layover" },
          climateTwin,
          shippedPack()
        ),
      /unknown day kind/
    )
    assert.throws(
      () =>
        climate.resolveClimateForDay({ kind: "layover" }, climateTwin, null),
      /unknown day kind/
    )
    assert.deepEqual(
      climate.resolveClimateForDay({}, climateTwin, shippedPack()),
      climateTwin.default_band
    )
  })

  it("climate one-arg path does not throw on occasion kind lunch", () => {
    const band = climate.resolveClimateForDay({ kind: "lunch" }, climateTwin)
    assert.deepEqual(band, climateTwin.default_band)
  })

  it("cash throws on a kind the day_kinds pack does not name", () => {
    assert.throws(
      () => cash.portDaysByCountry([{ kind: "nope", country: "Canada" }]),
      /unknown day kind/
    )
    assert.throws(
      () =>
        cash.portDaysByCountry(
          [{ kind: "port", country: "Canada" }],
          null,
          null
        ),
      /pack required/
    )
  })

  it('no hook library branches on kind === "port"', () => {
    const jsHits = (needle) =>
      listSites(root, ["pb/pb_hooks"], needle).filter(
        (p) => extname(p).toLowerCase() === ".js"
      )
    const eq = jsHits(KIND_EQ_PORT)
    const kEq = jsHits(K_EQ_PORT)
    const ne = jsHits(KIND_NE_PORT)
    const eq2 = jsHits(KIND_EQ2_PORT)
    assert.deepEqual(eq, [], "kind === port still present: " + eq.join(", "))
    assert.deepEqual(kEq, [], "k === port still present: " + kEq.join(", "))
    assert.deepEqual(ne, [], "kind !== port still present: " + ne.join(", "))
    assert.deepEqual(eq2, [], "kind == port still present: " + eq2.join(", "))
  })

  it("kindRow empty / unknown / flag", () => {
    const lib = loadKindsLib()
    const loaded = lib.loadDayKinds()
    assert.equal(loaded.ok, true)
    assert.equal(lib.kindRow(loaded.pack, null).ok, false)
    assert.equal(lib.kindRow(loaded.pack, null).error, "empty")
    assert.equal(lib.kindRow(loaded.pack, "").ok, false)
    assert.equal(lib.kindRow(loaded.pack, "").error, "empty")
    assert.equal(lib.kindRow(loaded.pack, "   ").ok, false)
    assert.equal(lib.kindRow(loaded.pack, "   ").error, "empty")
    const unknown = lib.kindRow(loaded.pack, "nope")
    assert.equal(unknown.ok, false)
    assert.equal(unknown.error, "unknown")
    assert.equal(unknown.row, null)
    assert.equal(lib.kindRow(null, "port").error, "unknown")
    assert.equal(lib.kindRow({ kinds: { port: "x" } }, "port").error, "unknown")
    assert.equal(lib.kindRow({ kinds: { port: null } }, "port").error, "unknown")
    const missing = lib.loadDayKinds(null)
    assert.equal(missing.ok, false)
    assert.equal(missing.error, "missing")
    assert.equal(missing.pack, null)
    assert.equal(lib.loadDayKinds("nope").ok, false)
    assert.equal(lib.loadDayKinds({}).ok, false)
    const badFlagPack = JSON.parse(JSON.stringify(loaded.pack))
    badFlagPack.kinds.port.is_moving = "yes"
    const flagErr = lib.flag(badFlagPack, "port", "is_moving")
    assert.equal(flagErr.ok, false)
    assert.equal(flagErr.error, "flag")
    assert.equal(flagErr.value, false)
    const badName = lib.flag(loaded.pack, "port", "not_a_flag")
    assert.equal(badName.ok, false)
    assert.equal(badName.error, "flag")
    const emptyFlag = lib.flag(loaded.pack, null, "is_moving")
    assert.equal(emptyFlag.ok, false)
    assert.equal(emptyFlag.error, "empty")
    const unknownFlag = lib.flag(loaded.pack, "nope", "is_moving")
    assert.equal(unknownFlag.ok, false)
    assert.equal(unknownFlag.error, "unknown")
    assert.deepEqual(lib.kindIds(null), [])
    assert.deepEqual(lib.kindIds(loaded.pack), REQUIRED_KINDS)
  })

  it("flag reads the three G.1 names on port", () => {
    const lib = loadKindsLib()
    const pack = lib.loadDayKinds().pack
    assert.equal(lib.flag(pack, "port", "is_moving").value, false)
    assert.equal(lib.flag(pack, "port", "has_departure_deadline").value, true)
    assert.equal(lib.flag(pack, "port", "spends_local_cash").value, true)
  })

  it("schema days.kind lists the nine REQUIRED_KINDS", () => {
    const src = readFileSync(join(root, "pb/pb_migrations/002_collections.js"), "utf8")
    const block = collectionBlock(src, "days")
    const m = block.match(/name:\s*"kind"[\s\S]*?values:\s*(\[[^\]]*\])/)
    assert.ok(m, "days.kind values missing")
    const values = JSON.parse(m[1])
    assert.deepEqual(values, REQUIRED_KINDS)
    assert.equal(values.includes("layover"), false)
  })

  it("029 exists and names days", () => {
    const p = join(root, "pb/pb_migrations/029_widen_days_kind.js")
    assert.equal(existsSync(p), true)
    const text = readFileSync(p, "utf8")
    assert.match(text, /days/)
  })
})
