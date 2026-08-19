/**
 * Seam 1 — day_kinds pack JSON to JS twin.
 * Expected, edge, and error / boundary cases. No live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { writeFileSync, rmSync, existsSync, mkdtempSync } from "node:fs"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { spawnSync } from "node:child_process"
import { tmpdir } from "node:os"
import {
  stableStringify,
  contentHash,
  comparePacks,
  validatePack,
  defaultPaths,
  loadJsonPack,
  loadJsPack,
  writeJsTwin,
  REQUIRED_KINDS,
} from "../../tools/sync-day-kinds.mjs"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")

const LOCKED_ROWS = {
  port: {
    label: "Port",
    is_moving: false,
    has_departure_deadline: true,
    spends_local_cash: true,
  },
  sea: {
    label: "Sea",
    is_moving: false,
    has_departure_deadline: false,
    spends_local_cash: false,
  },
  drive: {
    label: "Drive",
    is_moving: true,
    has_departure_deadline: false,
    spends_local_cash: false,
  },
  rest: {
    label: "Rest",
    is_moving: false,
    has_departure_deadline: false,
    spends_local_cash: false,
  },
  flight: {
    label: "Flight",
    is_moving: true,
    has_departure_deadline: true,
    spends_local_cash: false,
  },
  rail: {
    label: "Rail",
    is_moving: true,
    has_departure_deadline: true,
    spends_local_cash: false,
  },
  hotel: {
    label: "Hotel",
    is_moving: false,
    has_departure_deadline: true,
    spends_local_cash: true,
  },
  embark: {
    label: "Embark",
    is_moving: false,
    has_departure_deadline: false,
    spends_local_cash: false,
  },
  disembark: {
    label: "Disembark",
    is_moving: false,
    has_departure_deadline: true,
    spends_local_cash: true,
  },
}

function validKinds() {
  const kinds = {}
  for (const key of REQUIRED_KINDS) {
    kinds[key] = { ...LOCKED_ROWS[key] }
  }
  return kinds
}

function validPack(overrides = {}) {
  return {
    pack_version: "2026.08.1",
    observed_on: "2026-08-18",
    disclaimer:
      "Day-kind flags drive the countdown, the cash plan, and travel-time treatment. This pack is not an itinerary.",
    kinds: validKinds(),
    ...overrides,
  }
}

describe("day_kinds pack twin", () => {
  it("JSON and JS twin match (expected)", () => {
    const { jsonPath, jsPath } = defaultPaths()
    const jsonPack = loadJsonPack(jsonPath)
    const jsPack = loadJsPack(jsPath)
    const result = comparePacks(jsonPack, jsPack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
    assert.equal(jsonPack.pack_version, "2026.08.1")
    assert.equal(contentHash(jsonPack).length, 64)
  })

  it("sync-day-kinds exits 0 (expected)", () => {
    const r = spawnSync(process.execPath, [join(root, "tools/sync-day-kinds.mjs")], {
      encoding: "utf8",
    })
    assert.equal(r.status, 0, r.stderr || r.stdout)
    assert.match(r.stdout, /OK sync-day-kinds/)
  })

  it("--write regenerates a twin that then matches (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-day-kinds-"))
    try {
      const jsonPath = join(dir, "pack.json")
      const jsPath = join(dir, "twin.js")
      const pack = validPack()
      writeFileSync(jsonPath, JSON.stringify(pack, null, 2))
      writeJsTwin(pack, jsPath)
      const loaded = loadJsPack(jsPath)
      const result = comparePacks(pack, loaded)
      assert.equal(result.ok, true, result.issues && result.issues.join("; "))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("shipped pack has the nine required kinds and locked flags (expected)", () => {
    const { jsonPath } = defaultPaths()
    const pack = loadJsonPack(jsonPath)
    assert.deepEqual(Object.keys(pack.kinds), REQUIRED_KINDS)
    for (const key of REQUIRED_KINDS) {
      assert.deepEqual(pack.kinds[key], LOCKED_ROWS[key])
    }
    const result = validatePack(pack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
  })

  it("extra kind with a valid row passes validatePack (edge)", () => {
    const pack = validPack()
    pack.kinds.layover = {
      label: "Layover",
      is_moving: true,
      has_departure_deadline: true,
      spends_local_cash: false,
    }
    const result = validatePack(pack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
  })

  it("extra keys on a valid row pass validatePack (edge)", () => {
    const pack = validPack()
    pack.kinds.port.note = "x"
    const result = validatePack(pack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
  })

  it("non-object row fails with kinds.port is not an object (error)", () => {
    const asString = validPack()
    asString.kinds.port = "port"
    const stringResult = validatePack(asString)
    assert.equal(stringResult.ok, false)
    assert.ok(stringResult.issues.includes("kinds.port is not an object"))

    const asNull = validPack()
    asNull.kinds.port = null
    const nullResult = validatePack(asNull)
    assert.equal(nullResult.ok, false)
    assert.ok(nullResult.issues.includes("kinds.port is not an object"))
  })

  it("contentHash ignores pack_version (edge)", () => {
    const a = validPack({ pack_version: "2026.08.1" })
    const b = validPack({ pack_version: "2026.08.2" })
    assert.equal(contentHash(a), contentHash(b))
    const result = comparePacks(a, b)
    assert.equal(result.ok, false)
    assert.equal(result.issues.length, 1)
    assert.match(result.issues[0], /pack_version/)
  })

  it("empty or missing label fails (edge)", () => {
    const empty = validPack()
    empty.kinds.port.label = ""
    const emptyResult = validatePack(empty)
    assert.equal(emptyResult.ok, false)
    assert.ok(emptyResult.issues.includes("kinds.port missing label"))

    const missing = validPack()
    delete missing.kinds.port.label
    const missingResult = validatePack(missing)
    assert.equal(missingResult.ok, false)
    assert.ok(missingResult.issues.includes("kinds.port missing label"))
  })

  it("missing observed_on or disclaimer fails (edge)", () => {
    const emptyOn = validatePack(validPack({ observed_on: "" }))
    assert.equal(emptyOn.ok, false)
    assert.ok(emptyOn.issues.includes("observed_on empty"))

    const missOn = validPack()
    delete missOn.observed_on
    const missOnResult = validatePack(missOn)
    assert.equal(missOnResult.ok, false)
    assert.ok(missOnResult.issues.includes("observed_on empty"))

    const emptyDisc = validatePack(validPack({ disclaimer: "" }))
    assert.equal(emptyDisc.ok, false)
    assert.ok(emptyDisc.issues.includes("disclaimer empty"))

    const missDisc = validPack()
    delete missDisc.disclaimer
    const missDiscResult = validatePack(missDisc)
    assert.equal(missDiscResult.ok, false)
    assert.ok(missDiscResult.issues.includes("disclaimer empty"))
  })

  it("pack_version drift fails and names the issue (error)", () => {
    const a = validPack({ pack_version: "2026.08.1" })
    const b = validPack({ pack_version: "2026.08.2" })
    const result = comparePacks(a, b)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /pack_version/.test(i)), result.issues.join("; "))
  })

  it("content-hash drift fails and names the issue (error)", () => {
    const a = validPack()
    const b = validPack()
    b.kinds.port.label = "Changed"
    const result = comparePacks(a, b)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /content hash/.test(i)), result.issues.join("; "))
  })

  it("missing twin fails with the file path (error)", () => {
    const missing = join(root, "pb", "pb_hooks", "no-such-day-kinds-twin.js")
    assert.equal(existsSync(missing), false)
    const r = spawnSync(process.execPath, [join(root, "tools/sync-day-kinds.mjs")], {
      encoding: "utf8",
      env: { ...process.env, DAY_KINDS_JS: missing },
    })
    assert.notEqual(r.status, 0)
    assert.match(r.stderr + r.stdout, /no-such-day-kinds-twin\.js/)
  })

  it("missing JSON fails and names the path (error)", () => {
    const missing = join(root, "data", "day_kinds", "packs", "no-such-day-kinds.json")
    assert.equal(existsSync(missing), false)
    const r = spawnSync(process.execPath, [join(root, "tools/sync-day-kinds.mjs")], {
      encoding: "utf8",
      env: { ...process.env, DAY_KINDS_JSON: missing },
    })
    assert.notEqual(r.status, 0)
    assert.match(r.stderr + r.stdout, /missing JSON/)
    assert.match(r.stderr + r.stdout, /no-such-day-kinds\.json/)
  })

  it("validatePack(null) / non-object fails (boundary)", () => {
    const result = validatePack(null)
    assert.equal(result.ok, false)
    assert.ok(result.issues.includes("missing pack"))
    assert.equal(validatePack("nope").ok, false)
    assert.ok(validatePack("nope").issues.includes("missing pack"))
  })

  it("missing kinds table fails (error)", () => {
    const noKinds = validatePack(validPack({ kinds: null }))
    assert.equal(noKinds.ok, false)
    assert.ok(noKinds.issues.includes("kinds table is missing"))

    const notObject = validatePack(validPack({ kinds: "nope" }))
    assert.equal(notObject.ok, false)
    assert.ok(notObject.issues.includes("kinds table is missing"))
  })

  it("missing required kind fails (error)", () => {
    const pack = validPack()
    delete pack.kinds.hotel
    const result = validatePack(pack)
    assert.equal(result.ok, false)
    assert.ok(result.issues.includes("kinds missing hotel"))
  })

  it("flag that is not a boolean fails (error)", () => {
    const asOne = validPack()
    asOne.kinds.port.is_moving = 1
    const oneResult = validatePack(asOne)
    assert.equal(oneResult.ok, false)
    assert.ok(oneResult.issues.includes("kinds.port is_moving not boolean"))

    const asString = validPack()
    asString.kinds.port.is_moving = "true"
    const stringResult = validatePack(asString)
    assert.equal(stringResult.ok, false)
    assert.ok(stringResult.issues.includes("kinds.port is_moving not boolean"))
  })

  it("stableStringify is exported (edge)", () => {
    assert.equal(stableStringify({ b: 1, a: 2 }), '{"a":2,"b":1}')
  })
})
