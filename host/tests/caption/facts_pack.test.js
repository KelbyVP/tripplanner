/**
 * Seam 1 — caption facts pack JSON to JS twin (Brief 09).
 * Expected, edge, and error / boundary cases. No live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { writeFileSync, rmSync, existsSync, mkdtempSync } from "node:fs"
import { join, dirname } from "node:path"
import { fileURLToPath } from "node:url"
import { tmpdir } from "node:os"
import { spawnSync } from "node:child_process"
import {
  contentHash,
  comparePacks,
  validatePack,
  defaultPaths,
  loadJsonPack,
  loadJsPack,
  writeJsTwin,
} from "../../tools/sync-caption-facts.mjs"
import { ESCAPE_DATES } from "./caption_fixture.js"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()

function emptyByDate() {
  const by_date = {}
  for (const date of ESCAPE_DATES) {
    by_date[date] = { token: "", slot: "port", signed: false }
  }
  by_date["2026-09-26"].slot = "embark"
  by_date["2026-09-27"].slot = "sea"
  by_date["2026-10-12"].slot = "disembark"
  return by_date
}

function validPack(overrides = {}) {
  return {
    pack_version: "2026.08.1",
    trip: "escape-2026",
    by_date: emptyByDate(),
    ...overrides,
  }
}

describe("caption facts pack twin", () => {
  it("JSON and JS twin match with 17 unsigned dates (expected)", () => {
    const { jsonPath, jsPath } = defaultPaths()
    const jsonPack = loadJsonPack(jsonPath)
    const jsPack = loadJsPack(jsPath)
    const result = comparePacks(jsonPack, jsPack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
    assert.equal(jsonPack.pack_version, "2026.08.1")
    assert.equal(Object.keys(jsonPack.by_date).length, 17)
    for (const date of ESCAPE_DATES) {
      assert.equal(jsonPack.by_date[date].signed, false)
      assert.equal(jsonPack.by_date[date].token, "")
    }
    assert.equal(contentHash(jsonPack).length, 64)
  })

  it("sync-caption-facts exits 0 (expected)", () => {
    const r = spawnSync(
      process.execPath,
      [join(root, "host/tools/sync-caption-facts.mjs")],
      { encoding: "utf8" }
    )
    assert.equal(r.status, 0, r.stderr || r.stdout)
    assert.match(r.stdout, /OK sync-caption-facts/)
  })

  it("--write regenerates a twin that then matches (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-cap-facts-"))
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

  it("pack_version drift fails (error)", () => {
    const result = comparePacks(
      validPack({ pack_version: "2026.08.1" }),
      validPack({ pack_version: "2026.08.2" })
    )
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /pack_version/.test(i)))
  })

  it("content-hash drift fails (error)", () => {
    const by_date = emptyByDate()
    by_date["2026-09-28"] = { token: "wet granite", slot: "port", signed: true }
    const result = comparePacks(validPack(), validPack({ by_date }))
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /content hash/.test(i)))
  })

  it("missing twin fails with the file path (error)", () => {
    const missing = join(root, "host", "pb_hooks", "no-such-caption-facts-twin.js")
    assert.equal(existsSync(missing), false)
    const r = spawnSync(
      process.execPath,
      [join(root, "host/tools/sync-caption-facts.mjs")],
      {
        encoding: "utf8",
        env: { ...process.env, CAPTION_FACTS_JS: missing },
      }
    )
    assert.notEqual(r.status, 0)
    assert.match(r.stderr + r.stdout, /no-such-caption-facts-twin\.js/)
  })

  it("missing date fails (error)", () => {
    const by_date = emptyByDate()
    delete by_date["2026-10-05"]
    const result = validatePack(validPack({ by_date }))
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /2026-10-05/.test(i)), result.issues.join("; "))
  })

  it("signed true with empty token fails (error)", () => {
    const by_date = emptyByDate()
    by_date["2026-09-28"] = { token: "", slot: "port", signed: true }
    const result = validatePack(validPack({ by_date }))
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /empty token/.test(i)), result.issues.join("; "))
  })

  it("token over 4 words fails (error)", () => {
    const by_date = emptyByDate()
    by_date["2026-09-28"] = {
      token: "one two three four five",
      slot: "port",
      signed: true,
    }
    const result = validatePack(validPack({ by_date }))
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /4 words/.test(i)), result.issues.join("; "))
  })

  it("token that starts with a prefix stem fails (error)", () => {
    const by_date = emptyByDate()
    by_date["2026-09-28"] = { token: "a day at rail", slot: "port", signed: true }
    const result = validatePack(validPack({ by_date }))
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /prefix/.test(i)), result.issues.join("; "))
  })

  it("token that contains a marketing anywhere-word fails (error)", () => {
    const by_date = emptyByDate()
    by_date["2026-09-28"] = { token: "stunning rock", slot: "port", signed: true }
    const result = validatePack(validPack({ by_date }))
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /anywhere|stunning/.test(i)), result.issues.join("; "))
  })

  it("token that contains Canada or Spain fails (error)", () => {
    const byCanada = emptyByDate()
    byCanada["2026-09-28"] = {
      token: "leaving Canada astern",
      slot: "port",
      signed: true,
    }
    const canada = validatePack(validPack({ by_date: byCanada }))
    assert.equal(canada.ok, false)
    assert.ok(canada.issues.some((i) => /place/.test(i)), canada.issues.join("; "))

    const bySpain = emptyByDate()
    bySpain["2026-10-08"] = { token: "Spain quay", slot: "port", signed: true }
    const spain = validatePack(validPack({ by_date: bySpain }))
    assert.equal(spain.ok, false)
    assert.ok(spain.issues.some((i) => /place/.test(i)), spain.issues.join("; "))
  })

  it("token that contains Spanish but not Spain passes (expected)", () => {
    const by_date = emptyByDate()
    by_date["2026-10-08"] = { token: "last Spanish quay", slot: "port", signed: true }
    const result = validatePack(validPack({ by_date }))
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
  })

  it("missing by_date fails (error)", () => {
    const result = validatePack(validPack({ by_date: null }))
    assert.equal(result.ok, false)
  })

  it("missing pack fails (boundary)", () => {
    const result = validatePack(null)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /missing pack/.test(i)))
    assert.equal(validatePack("nope").ok, false)
  })

  it("null row, unsigned empty token, and unknown date (edge)", () => {
    const by_date = emptyByDate()
    by_date["2099-01-01"] = null
    by_date["2026-09-29"].token = null
    const result = validatePack(validPack({ by_date }))
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
  })
})
