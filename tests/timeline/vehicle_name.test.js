/**
 * G.5 Then-cell: segment vehicle field, old trip field path gone from writers.
 * Needles are constructed so this file never contains the old trip field path.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import {
  existsSync,
  mkdtempSync,
  mkdirSync,
  readFileSync,
  readdirSync,
  rmSync,
  writeFileSync,
} from "node:fs"
import { tmpdir } from "node:os"
import { dirname, extname, join, relative } from "node:path"
import { fileURLToPath } from "node:url"

const hasPb = Boolean(
  process.env.TP_URL &&
    process.env.TP_ADMIN_EMAIL &&
    process.env.TP_ADMIN_PASSWORD
)

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const requireCjs = createRequire(import.meta.url)
const TRIPS_SHIP = ["trips", "ship"].join(".")
const BODY_SHIP = ["body", "ship"].join(".")
const SPEC_SHIP = ["tripSpec", "ship"].join(".")
const TREES = ["pb", "tools", "tests", "client", "data"]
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
const MIG_028 = "pb/pb_migrations/028_move_vehicle_name_fields.js"
const COLS_002 = "pb/pb_migrations/002_collections.js"
const REF_TRIP = "tests/fixtures/reference-trip.js"
const HARNESS = "tests/support/harness.js"
const LIB_PATH = join(root, "pb/pb_hooks/vehicle_name_lib.js")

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

function parseSegmentsVehicleField(src) {
  const block = collectionBlock(src, "segments")
  assert.ok(/name:\s*"operator"/.test(block), "operator still present")
  const matches = [
    ...block.matchAll(
      /\{\s*type:\s*"text",\s*name:\s*"([^"]+)",\s*required:\s*(false|true),\s*max:\s*120\s*\}/g
    ),
  ]
  const named = matches.find((m) => m[1] === "vehicle_name")
  const field = named || matches[0]
  assert.ok(field, "segments vehicle field")
  return { name: field[1], required: field[2] === "true" }
}

function tripsHasShipField(src) {
  const block = collectionBlock(src, "trips")
  assert.ok(/name:\s*"name"/.test(block), "trip title field")
  assert.ok(/name:\s*"reservation"/.test(block), "reservation still present")
  return /\{\s*type:\s*"text",\s*name:\s*"ship"/.test(block)
}

function tripCreateSlice(src) {
  const token = 'collection("trips").create'
  const start = src.indexOf(token)
  assert.ok(start >= 0, "trip create missing")
  const next = src.indexOf("await pb.collection", start + token.length)
  return src.slice(start, next < 0 ? src.length : next)
}

function sailSegmentBody(src) {
  const token = 'bulk(pb, "segments"'
  const start = src.indexOf(token)
  assert.ok(start >= 0, "segments bulk missing")
  const end = src.indexOf("])", start)
  const block = src.slice(start, end < 0 ? src.length : end)
  const sailKind = block.indexOf('kind: "sail"')
  assert.ok(sailKind >= 0, "sail body missing")
  const objStart = block.lastIndexOf("{", sailKind)
  const objEnd = block.indexOf("},", sailKind)
  return block.slice(objStart, objEnd < 0 ? block.length : objEnd + 1)
}

function loadLib() {
  return requireCjs(LIB_PATH)
}

describe("vehicle_name field move", () => {
  it("segments text field is vehicle_name", () => {
    const src = readFileSync(join(root, COLS_002), "utf8")
    const field = parseSegmentsVehicleField(src)
    assert.equal(field.name, "vehicle_name", "segments vehicle field")
    assert.equal(field.required, false)
  })

  it("trips collection has no ship field", () => {
    const src = readFileSync(join(root, COLS_002), "utf8")
    assert.equal(tripsHasShipField(src), false, "trips still has ship")
  })

  it("escape sail segment carries vehicle_name", () => {
    const src = readFileSync(join(root, REF_TRIP), "utf8")
    const sail = sailSegmentBody(src)
    assert.equal(sail.includes("vehicle_name"), true, "sail missing vehicle_name")
    const slice = tripCreateSlice(src)
    const shipKey = ["ship", ":"].join("")
    assert.equal(slice.includes(shipKey), false, "trip create still has ship key")
  })

  it("harness does not write a trip ship field", () => {
    const text = readFileSync(join(root, HARNESS), "utf8")
    assert.equal(text.includes(BODY_SHIP), false)
    assert.equal(text.includes(SPEC_SHIP), false)
  })

  it("named trees do not contain the old trip field path", () => {
    const sites = listSites(root, TREES, TRIPS_SHIP)
    for (const p of sites) {
      assert.notEqual(p, "docs")
      assert.equal(p === "docs" || p.startsWith("docs/"), false)
    }
    assert.deepEqual(sites, [], "named trees still contain the old trip field path")
  })

  it("028 migration file exists", () => {
    assert.equal(existsSync(join(root, MIG_028)), true)
  })

  it("028 file text does not contain the old trip field path", () => {
    const p = join(root, MIG_028)
    assert.equal(existsSync(p), true, "028 missing")
    const text = readFileSync(p, "utf8")
    assert.equal(text.includes(TRIPS_SHIP), false)
  })

  it("recipients prefer sail segments", () => {
    const lib = loadLib()
    const segs = [
      { id: "s1", trip: "t1", kind: "sail" },
      { id: "s2", trip: "t1", kind: "flight" },
    ]
    const out = lib.recipientsForTrip(segs, "t1")
    assert.equal(out.ok, true)
    assert.equal(out.recipients.length, 1)
    assert.equal(out.recipients[0].id, "s1")
  })

  it("recipients include every sail of the trip", () => {
    const lib = loadLib()
    const segs = [
      { id: "a", trip: "t1", kind: "sail" },
      { id: "b", trip: "t1", kind: "sail" },
      { id: "c", trip: "t1", kind: "flight" },
    ]
    const out = lib.recipientsForTrip(segs, "t1")
    assert.equal(out.ok, true)
    assert.deepEqual(
      out.recipients.map((s) => s.id).sort(),
      ["a", "b"]
    )
  })

  it("recipients ignore segments of another trip", () => {
    const lib = loadLib()
    const segs = [
      { id: "a", trip: { id: "tA" }, kind: "sail" },
      { id: "b", trip: "tB", kind: "sail" },
      { id: "c", trip: "tB", kind: "flight" },
    ]
    const out = lib.recipientsForTrip(segs, "tA")
    assert.equal(out.ok, true)
    assert.equal(out.recipients.length, 1)
    assert.equal(out.recipients[0].id, "a")
  })

  it("recipients fall back to a single segment", () => {
    const lib = loadLib()
    const segs = [{ id: "f", trip: "t1", kind: "flight" }]
    const out = lib.recipientsForTrip(segs, "t1")
    assert.equal(out.ok, true)
    assert.equal(out.recipients.length, 1)
    assert.equal(out.recipients[0].id, "f")
  })

  it("recipients error when ship has no segment", () => {
    const lib = loadLib()
    const out = lib.recipientsForTrip([], "t1")
    assert.equal(out.ok, false)
    assert.deepEqual(out.recipients, [])
    assert.equal(out.error, "no-segment")
    const missing = lib.recipientsForTrip(null, "t1")
    assert.equal(missing.ok, false)
    assert.equal(missing.error, "no-segment")
  })

  it("recipients error when several non-sail segments", () => {
    const lib = loadLib()
    const segs = [
      { id: "f1", trip: "t1", kind: "flight" },
      { id: "f2", trip: "t1", kind: "flight" },
    ]
    const out = lib.recipientsForTrip(segs, "t1")
    assert.equal(out.ok, false)
    assert.deepEqual(out.recipients, [])
    assert.equal(out.error, "ambiguous")
  })

  it("applyCopy skips empty source", () => {
    const lib = loadLib()
    assert.deepEqual(lib.applyCopy("", "kept"), { action: "skip" })
    assert.deepEqual(lib.applyCopy("   ", "kept"), { action: "skip" })
    assert.deepEqual(lib.applyCopy(null, "kept"), { action: "skip" })
    assert.deepEqual(lib.applyCopy(undefined, "kept"), { action: "skip" })
  })

  it("applyCopy writes empty destination", () => {
    const lib = loadLib()
    assert.deepEqual(lib.applyCopy("  Norwegian Escape  ", ""), {
      action: "write",
      value: "Norwegian Escape",
    })
    assert.deepEqual(lib.applyCopy("Norwegian Escape", null), {
      action: "write",
      value: "Norwegian Escape",
    })
  })

  it("applyCopy skips equal destination", () => {
    const lib = loadLib()
    assert.deepEqual(
      lib.applyCopy("Norwegian Escape ", "Norwegian Escape"),
      { action: "skip" }
    )
    assert.deepEqual(
      lib.applyCopy("Norwegian Escape", "Norwegian Escape "),
      { action: "skip" }
    )
  })

  it("applyCopy errors on disagree", () => {
    const lib = loadLib()
    assert.deepEqual(lib.applyCopy("Norwegian Escape", "other"), {
      action: "error",
      error: "disagree",
    })
  })

  it("live segments collection uses vehicle_name", { skip: !hasPb }, async () => {
    const { authAdmin } = await import("../support/harness.js")
    const pb = await authAdmin()
    const segs = await pb.collections.getOne("segments")
    const trips = await pb.collections.getOne("trips")
    const ships = await pb.collections.getOne("ships")
    const decks = await pb.collections.getOne("decks")
    const vehicle = (segs.fields || []).find((f) => f.name === "vehicle_name")
    assert.ok(vehicle, "vehicle_name missing on segments")
    assert.equal(vehicle.required, false)
    const tripNames = (trips.fields || []).map((f) => f.name)
    assert.equal(tripNames.includes("ship"), false)
    assert.ok(ships, "ships collection missing")
    const deckShip = (decks.fields || []).find((f) => f.name === "ship")
    assert.ok(deckShip, "decks relation ship missing")
    assert.equal(deckShip.type, "relation")
  })

  it("walker does not report docs paths from the named trees", () => {
    const sites = listSites(root, TREES, TRIPS_SHIP)
    for (const p of sites) {
      assert.equal(p === "docs" || p.startsWith("docs/"), false)
    }
  })

  it("walker sees hits when pointed at docs", () => {
    const docsHits = listSites(root, ["docs"], TRIPS_SHIP)
    assert.ok(docsHits.length > 0)
  })

  it("walker reports a hit in a temp tree", () => {
    const tmp = mkdtempSync(join(tmpdir(), "tp-vehicle-name-"))
    try {
      mkdirSync(join(tmp, "tests"))
      writeFileSync(join(tmp, "tests", "hit.js"), JSON.stringify(TRIPS_SHIP))
      assert.deepEqual(listSites(tmp, ["tests"], TRIPS_SHIP), ["tests/hit.js"])
    } finally {
      rmSync(tmp, { recursive: true, force: true })
    }
  })

  it("asText trims null and whitespace", () => {
    const lib = loadLib()
    assert.equal(lib.asText(null), "")
    assert.equal(lib.asText(undefined), "")
    assert.equal(lib.asText("  hi  "), "hi")
    assert.equal(lib.asText(0), "0")
  })

  it("asId reads string object and empty", () => {
    const lib = loadLib()
    assert.equal(lib.asId(""), "")
    assert.equal(lib.asId(null), "")
    assert.equal(lib.asId("x"), "x")
    assert.equal(lib.asId({ id: "y" }), "y")
    assert.equal(lib.asId({}), "")
    assert.equal(lib.asId(12), "")
  })

  it("fieldOf reads get throw and plain", () => {
    const lib = loadLib()
    assert.equal(lib.fieldOf(null, "kind"), undefined)
    assert.equal(lib.fieldOf({ kind: "sail" }, "kind"), "sail")
    const withGet = {
      get(name) {
        return name === "kind" ? "sail" : undefined
      },
    }
    assert.equal(lib.fieldOf(withGet, "kind"), "sail")
    const emptyGet = {
      get() {
        return ""
      },
      kind: "flight",
    }
    assert.equal(lib.fieldOf(emptyGet, "kind"), "flight")
    const throwing = {
      get() {
        throw new Error("nope")
      },
      kind: "drive",
    }
    assert.equal(lib.fieldOf(throwing, "kind"), "drive")
    const rec = {
      id: "rid",
      get() {
        return ""
      },
    }
    assert.equal(lib.fieldOf(rec, "id"), "rid")
  })
})
