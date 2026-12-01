/**
 * Brief 07 PR1a — climate pack twin + resolveClimateForDay.
 * Expected, edge, and error cases. No live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { dirname, join } from "node:path"
import { spawnSync } from "node:child_process"
import { mkdtempSync, rmSync } from "node:fs"
import { tmpdir } from "node:os"
import { DAY_DEFS } from "../../../kit/data/trips/reference-trip-data.js"
import { repoRoot } from "../support/repo-root.js"
import {
  comparePacks,
  contentHash,
  loadJsonPack,
  loadJsPack,
  writeJsTwin,
  defaultPaths,
} from "../../tools/sync-packing-climate.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()
const packing = require(join(root, "host/pb_hooks/packing/packing_lib.js"))
const helpers = require(join(root, "host/pb_hooks/packing_helpers.js"))

describe("packing climate twin", () => {
  it("JSON and JS twin match and versions agree", () => {
    const { jsonPath, jsPath } = defaultPaths()
    const jsonPack = loadJsonPack(jsonPath)
    const jsPack = require(jsPath)
    const result = comparePacks(jsonPack, jsPack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
    assert.equal(jsonPack.pack_version, packing.ACTIVE_CLIMATE_PACK_VERSION)
    assert.equal(jsonPack.pack_version, packing.ACTIVE_PACKING_ENGINE_VERSION)
    assert.equal(contentHash(jsonPack).length, 64)
    assert.match(jsonPack.disclaimer, /Climate bands for packing estimates only/)
  })

  it("sync-packing-climate exits 0", () => {
    const r = spawnSync(
      process.execPath,
      [join(root, "host/tools/sync-packing-climate.mjs")],
      { encoding: "utf8" }
    )
    assert.equal(r.status, 0, r.stderr || r.stdout)
  })
})

describe("resolveClimateForDay", () => {
  const pack = packing.loadClimatePack()

  it("resolves every Escape DAY_DEFS date with finite temps", () => {
    assert.equal(DAY_DEFS.length, 17)
    for (const day of DAY_DEFS) {
      const band = packing.resolveClimateForDay(day, pack)
      assert.ok(band, "band for " + day.date)
      assert.equal(Number.isFinite(band.t_low_c), true, day.date + " t_low")
      assert.equal(Number.isFinite(band.t_high_c), true, day.date + " t_high")
      assert.ok(band.t_high_c >= band.t_low_c, day.date + " span")
      assert.equal(typeof band.precip_likely, "boolean")
      assert.ok(Array.isArray(band.port_tags))
    }
  })

  it("prefers by_date over by_kind", () => {
    const halifax = packing.resolveClimateForDay(
      { date: "2026-09-28", kind: "port", place_name: "Halifax" },
      pack
    )
    assert.equal(halifax.t_low_c, 8)
    assert.equal(halifax.t_high_c, 15)
    assert.equal(halifax.precip_likely, true)
  })

  it("reads port_tags from the band (A1)", () => {
    const ibiza = packing.resolveClimateForDay(
      { date: "2026-10-10", kind: "port", place_name: "Ibiza" },
      pack
    )
    assert.ok(ibiza.port_tags.includes("water"))
    assert.equal(ibiza.precip_likely, false)
  })

  it("falls back by_kind then default_band; empty day does not throw", () => {
    const tiny = {
      pack_version: "test",
      observed_on: "2026-08-13",
      disclaimer: "Climate bands for packing estimates only. Not a forecast.",
      default_band: {
        t_low_c: 14,
        t_high_c: 20,
        precip_likely: false,
        port_tags: [],
      },
      by_date: {},
      by_kind: {
        sea: { t_low_c: 12, t_high_c: 18, precip_likely: false, port_tags: [] },
      },
    }
    const sea = packing.resolveClimateForDay({ kind: "sea" }, tiny)
    assert.equal(sea.t_low_c, 12)
    const empty = packing.resolveClimateForDay({}, tiny)
    assert.equal(empty.t_low_c, 14)
    const missing = packing.resolveClimateForDay(null, tiny)
    assert.equal(missing.t_high_c, 20)
  })
})

describe("loadClimatePack errors (A2)", () => {
  it("throws when pack_version is missing", () => {
    assert.throws(
      () =>
        packing.loadClimatePack({
          observed_on: "2026-08-13",
          default_band: {
            t_low_c: 10,
            t_high_c: 16,
            precip_likely: false,
            port_tags: [],
          },
          by_date: {},
          by_kind: {},
        }),
      /pack_version/
    )
  })

  it("throws when t_low_c is not finite", () => {
    assert.throws(
      () =>
        packing.loadClimatePack({
          pack_version: "x",
          default_band: {
            t_low_c: "cold",
            t_high_c: 16,
            precip_likely: false,
            port_tags: [],
          },
          by_date: {},
          by_kind: {},
        }),
      /t_low_c/
    )
  })

  it("throws when t_high_c is below t_low_c", () => {
    assert.throws(
      () =>
        packing.loadClimatePack({
          pack_version: "x",
          default_band: {
            t_low_c: 20,
            t_high_c: 10,
            precip_likely: false,
            port_tags: [],
          },
          by_date: {},
          by_kind: {},
        }),
      /t_high_c/
    )
  })

  it("throws when pack is not an object", () => {
    assert.throws(() => packing.loadClimatePack("nope"), /pack/)
    assert.throws(() => packing.loadClimatePack(1), /pack/)
    assert.throws(
      () => packing.loadClimatePack({ pack_version: "x", default_band: 5 }),
      /default_band/
    )
  })

  it("throws when a by_date band is not an object", () => {
    assert.throws(
      () =>
        packing.loadClimatePack({
          pack_version: "x",
          default_band: {
            t_low_c: 10,
            t_high_c: 16,
            precip_likely: false,
            port_tags: [],
          },
          by_date: { "2026-01-01": null },
          by_kind: {},
        }),
      /by_date/
    )
  })

  it("throws when t_high_c is not finite", () => {
    assert.throws(
      () =>
        packing.loadClimatePack({
          pack_version: "x",
          default_band: {
            t_low_c: 10,
            t_high_c: Number.NaN,
            precip_likely: false,
            port_tags: [],
          },
          by_date: {},
          by_kind: {},
        }),
      /t_high_c/
    )
  })

  it("throws when precip_likely is not a boolean", () => {
    assert.throws(
      () =>
        packing.loadClimatePack({
          pack_version: "x",
          default_band: {
            t_low_c: 10,
            t_high_c: 16,
            precip_likely: "false",
            port_tags: [],
          },
          by_date: {},
          by_kind: {},
        }),
      /precip_likely/
    )
  })

  it("throws when port_tags is present and not an array", () => {
    assert.throws(
      () =>
        packing.loadClimatePack({
          pack_version: "x",
          default_band: {
            t_low_c: 10,
            t_high_c: 16,
            precip_likely: false,
            port_tags: "water",
          },
          by_date: {},
          by_kind: {},
        }),
      /port_tags/
    )
  })

  it("throws when a by_kind band is inverted", () => {
    assert.throws(
      () =>
        packing.loadClimatePack({
          pack_version: "x",
          default_band: {
            t_low_c: 10,
            t_high_c: 16,
            precip_likely: false,
            port_tags: [],
          },
          by_date: {},
          by_kind: {
            sea: { t_low_c: 20, t_high_c: 5, precip_likely: false, port_tags: [] },
          },
        }),
      /by_kind/
    )
  })

  it("ignores by_port_name; inverted port bands do not throw", () => {
    const pack = {
      pack_version: "x",
      default_band: {
        t_low_c: 10,
        t_high_c: 16,
        precip_likely: false,
        port_tags: [],
      },
      by_date: {},
      by_kind: {},
      by_port_name: {
        Halifax: {
          t_low_c: 20,
          t_high_c: 5,
          precip_likely: false,
          port_tags: [],
        },
      },
    }
    const loaded = helpers.loadClimatePack(pack)
    assert.equal(loaded.pack_version, "x")
    assert.equal(
      helpers.resolveClimateForDay({ place_name: "Halifax" }, pack).t_low_c,
      10
    )
  })

  it("loads the twin when override is omitted or null", () => {
    const a = packing.loadClimatePack()
    const b = packing.loadClimatePack(null)
    assert.equal(a.pack_version, packing.ACTIVE_CLIMATE_PACK_VERSION)
    assert.equal(b.pack_version, packing.ACTIVE_CLIMATE_PACK_VERSION)
  })
})

describe("comparePacks error edges", () => {
  it("reports missing pack, version drift, and hash drift", () => {
    const { jsonPath } = defaultPaths()
    const jsonPack = loadJsonPack(jsonPath)
    assert.equal(comparePacks(null, jsonPack).ok, false)
    const otherVer = Object.assign({}, jsonPack, { pack_version: "nope" })
    const ver = comparePacks(jsonPack, otherVer)
    assert.equal(ver.ok, false)
    assert.ok(ver.issues.some((s) => /pack_version/.test(s)))
    const otherHash = Object.assign({}, jsonPack, { disclaimer: "other" })
    const h = comparePacks(jsonPack, otherHash)
    assert.equal(h.ok, false)
    assert.ok(h.issues.some((s) => /hash/.test(s)))
  })

  it("does not change the hash when only by_port_name differs", () => {
    const base = {
      pack_version: "test",
      observed_on: "2026-08-13",
      disclaimer: "Climate bands for packing estimates only. Not a forecast.",
      default_band: {
        t_low_c: 1,
        t_high_c: 2,
        precip_likely: false,
        port_tags: [],
      },
      by_date: {},
      by_kind: {},
    }
    const withPort = Object.assign({}, base, {
      by_port_name: {
        Halifax: {
          t_low_c: 8,
          t_high_c: 15,
          precip_likely: true,
          port_tags: [],
        },
      },
    })
    assert.equal(contentHash(base), contentHash(withPort))
    const same = comparePacks(base, withPort)
    assert.equal(same.ok, true, same.issues && same.issues.join("; "))
  })
})

describe("resolveClimateForDay K6 order", () => {
  it("uses date, then kind, then default; place_name is not a key", () => {
    const pack = {
      pack_version: "test",
      default_band: {
        t_low_c: 1,
        t_high_c: 2,
        precip_likely: false,
        port_tags: [],
      },
      by_date: {
        "2026-01-01": {
          t_low_c: 9,
          t_high_c: 10,
          precip_likely: false,
          port_tags: [],
        },
      },
      by_kind: {
        sea: { t_low_c: 5, t_high_c: 6, precip_likely: false, port_tags: [] },
      },
      by_port_name: {
        Halifax: {
          t_low_c: 8,
          t_high_c: 15,
          precip_likely: true,
          port_tags: [],
        },
      },
    }
    const viaDate = helpers.resolveClimateForDay(
      { date: "2026-01-01", place_name: "Halifax", kind: "sea" },
      pack
    )
    assert.equal(viaDate.t_low_c, 9)
    const viaKind = helpers.resolveClimateForDay(
      { date: "2099-01-01", place_name: "Halifax", kind: "sea" },
      pack
    )
    assert.equal(viaKind.t_low_c, 5)
    const viaDefault = helpers.resolveClimateForDay(
      { date: "2099-01-01", place_name: "Halifax", kind: "port" },
      pack
    )
    assert.equal(viaDefault.t_low_c, 1)
    const portOnly = helpers.resolveClimateForDay({ place_name: "Halifax" }, pack)
    assert.equal(portOnly.t_low_c, 1)
  })
})

describe("layer helpers and findWrapped miss", () => {
  it("layer helpers and findWrapped miss", () => {
    assert.equal(helpers.isClimateBase({ category: "underwear", attributes: { layer: "base" } }), false)
    assert.equal(helpers.isClimateBase({ category: "shirt", attributes: { layer: "base" } }), true)
    assert.equal(helpers.isClimateBase({ category: "base", attributes: {} }), true)
    assert.equal(helpers.isMidOuter({ category: "jacket", attributes: {} }), true)
    assert.equal(helpers.isMidOuter({ category: "shirt", attributes: { layer: "mid" } }), true)
    assert.equal(helpers.isMidOuter({ category: "outer", attributes: {} }), true)
    assert.equal(helpers.isMidOuter({ category: "shirt", attributes: { layer: "base" } }), false)
    assert.equal(helpers.isSwim({ category: "swim", attributes: {} }), true)
    assert.equal(helpers.isSwim({ category: "top", attributes: { layer: "swim" } }), true)
    assert.equal(helpers.isSwim({ category: "shirt", attributes: { layer: "base" } }), false)
    assert.equal(helpers.findWrapped("missing", [{ id: "x" }]), null)
    assert.equal(helpers.labelForKey("nope", [{ key: "a", label: "A" }]), "nope")
    assert.equal(helpers.labelForKey("a", [{ key: "a", label: "" }]), "a")
    assert.equal(helpers.startMinutes(""), 0)
    assert.equal(helpers.startMinutes("25:00"), 0)
    assert.equal(helpers.startMinutes("10:99"), 0)
    assert.equal(helpers.startMinutes("08:05"), 485)
    assert.equal(helpers.nightsOfTrip({}), 0)
    assert.equal(helpers.nightsOfTrip({ start: "bad", end: "also" }), 0)
    assert.equal(helpers.nightsOfTrip({ start: "2026-09-26", end: "2026-10-12" }), 16)
    assert.equal(packing.isClimateBase, undefined)
    assert.equal(packing.findWrapped, undefined)
    assert.equal(packing.startMinutes, undefined)
  })
})

describe("climateRange from occasion views", () => {
  it("derives the span from occasion day objects when days is empty", () => {
    const pack = {
      pack_version: "x",
      default_band: {
        t_low_c: 18,
        t_high_c: 20,
        precip_likely: false,
        port_tags: [],
      },
      by_date: {
        "2026-09-01": {
          t_low_c: 5,
          t_high_c: 30,
          precip_likely: false,
          port_tags: [],
        },
      },
      by_kind: {},
    }
    const span = helpers.climateRange(
      [],
      pack,
      [{ day: { date: "2026-09-01" }, kind: "lunch" }]
    )
    assert.equal(span.t_low_c_min, 5)
    assert.equal(span.t_high_c_max, 30)
    const empty = helpers.climateRange([], pack, [])
    assert.equal(empty.t_low_c_min, 0)
    assert.equal(empty.t_high_c_max, 0)
    const fromDate = helpers.climateRange(
      [],
      pack,
      [null, { date: "2026-09-01T12:00:00", kind: "port" }]
    )
    assert.equal(fromDate.t_low_c_min, 5)
    assert.equal(fromDate.t_high_c_max, 30)
  })
})

describe("sync-packing-climate loadJsPack / writeJsTwin", () => {
  it("round-trips a pack through the exported helpers", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-cli-twin-"))
    try {
      const jsPath = join(dir, "twin.js")
      const { jsonPath } = defaultPaths()
      const pack = loadJsonPack(jsonPath)
      writeJsTwin(pack, jsPath)
      const loaded = loadJsPack(jsPath)
      assert.equal(loaded.pack_version, pack.pack_version)
      assert.equal(comparePacks(pack, loaded).ok, true)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})
