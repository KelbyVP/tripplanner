/**
 * Shared pack-twin helper — expected, edge, and error cases.
 * No live PocketBase.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { mkdtempSync, writeFileSync, rmSync, existsSync, readFileSync } from "node:fs"
import { join } from "node:path"
import { tmpdir } from "node:os"
import {
  stableStringify,
  contentHash,
  hashFrom,
  comparePacks,
  loadJson,
  loadJs,
  writeJsTwin,
  runMain,
} from "../../tools/sync-pack-twin.mjs"

function samplePack(overrides = {}) {
  return {
    pack_version: "2026.08.1",
    observed_on: "2026-08-13",
    disclaimer: "Estimates only.",
    items: { b: 2, a: 1 },
    ...overrides,
  }
}

const HASH_KEYS = ["observed_on", "disclaimer", "items"]

describe("stableStringify", () => {
  it("sorts object keys so order does not change the string (expected)", () => {
    const a = stableStringify({ b: 1, a: 2 })
    const b = stableStringify({ a: 2, b: 1 })
    assert.equal(a, b)
    assert.equal(a, '{"a":2,"b":1}')
  })

  it("walks nested objects and arrays (edge)", () => {
    const a = stableStringify([{ z: 1, a: 2 }, "x"])
    const b = stableStringify([{ a: 2, z: 1 }, "x"])
    assert.equal(a, b)
    assert.equal(stableStringify(null), "null")
    assert.equal(stableStringify(3), "3")
    assert.equal(stableStringify([2, 1]), "[2,1]")
  })
})

describe("contentHash / hashFrom", () => {
  it("hashes only the named keys (expected)", () => {
    const a = samplePack()
    const b = samplePack({ pack_version: "2099.01.1" })
    assert.equal(contentHash(a, HASH_KEYS), contentHash(b, HASH_KEYS))
    assert.equal(contentHash(a, HASH_KEYS).length, 64)
    assert.notEqual(hashFrom(a), hashFrom(b))
    assert.equal(contentHash(a), hashFrom(a))
  })

  it("key order in the pack does not change the hash (edge)", () => {
    const a = contentHash({ z: 1, a: 2 }, ["z", "a"])
    const b = contentHash({ a: 2, z: 1 }, ["a", "z"])
    assert.equal(a, b)
  })
})

describe("comparePacks", () => {
  it("matches when version and hashed keys agree (expected)", () => {
    const a = samplePack()
    const b = samplePack()
    const result = comparePacks(a, b, { hashKeys: HASH_KEYS })
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
    assert.equal(result.jsonHash, contentHash(a, HASH_KEYS))
    assert.equal(result.jsHash, result.jsonHash)
  })

  it("reports pack_version drift (error)", () => {
    const a = samplePack({ pack_version: "2026.08.1" })
    const b = samplePack({ pack_version: "2026.08.2" })
    const result = comparePacks(a, b, { hashKeys: HASH_KEYS })
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /pack_version/.test(i)), result.issues.join("; "))
  })

  it("reports content hash drift (error)", () => {
    const a = samplePack()
    const b = samplePack({ disclaimer: "other" })
    const result = comparePacks(a, b, { hashKeys: HASH_KEYS })
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /content hash/.test(i)), result.issues.join("; "))
  })

  it("reports a missing pack (boundary)", () => {
    const result = comparePacks(null, samplePack(), { hashKeys: HASH_KEYS })
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /missing pack/.test(i)))
    const other = comparePacks(samplePack(), undefined, { hashFn: (p) => hashFrom(p) })
    assert.equal(other.ok, false)
  })
})

describe("writeJsTwin / loadJson / loadJs", () => {
  it("round-trips a pack through the JS twin (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-sync-twin-"))
    try {
      const jsonPath = join(dir, "pack.json")
      const jsPath = join(dir, "twin.js")
      const pack = samplePack()
      writeFileSync(jsonPath, JSON.stringify(pack, null, 2))
      writeJsTwin(pack, jsPath, {
        brief: "Test pack twin (Brief 00).",
        dataRel: "kit/data/test/packs/",
        tool: "host/tools/sync-test.mjs",
      })
      const loadedJson = loadJson(jsonPath)
      const loadedJs = loadJs(jsPath)
      const result = comparePacks(loadedJson, loadedJs, { hashKeys: HASH_KEYS })
      assert.equal(result.ok, true, result.issues && result.issues.join("; "))
      assert.equal(loadedJs.pack_version, "2026.08.1")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("uses pack_version unknown when the pack has none (edge)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-sync-twin-unk-"))
    try {
      const jsPath = join(dir, "twin.js")
      writeJsTwin({ items: [] }, jsPath)
      assert.equal(existsSync(jsPath), true)
      const loaded = loadJs(jsPath)
      assert.deepEqual(loaded.items, [])
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("accepts a string header, a header function, and options.header (edge)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-sync-twin-hdr-"))
    try {
      const stringPath = join(dir, "string.js")
      writeJsTwin(samplePack(), stringPath, "/* string-header */\nmodule.exports = ")
      assert.match(readFileSync(stringPath, "utf8"), /string-header/)
      assert.equal(loadJs(stringPath).pack_version, "2026.08.1")

      const fnPath = join(dir, "fn.js")
      writeJsTwin(samplePack(), fnPath, {
        header: (ver) => "/* fn-" + ver + " */\nmodule.exports = ",
      })
      assert.match(readFileSync(fnPath, "utf8"), /fn-2026\.08\.1/)

      const objPath = join(dir, "obj.js")
      writeJsTwin(samplePack(), objPath, {
        header: "/* object-header */\nmodule.exports = ",
      })
      assert.match(readFileSync(objPath, "utf8"), /object-header/)
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})

describe("runMain", () => {
  it("prints OK when JSON and twin match (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-sync-main-"))
    const logs = []
    const errs = []
    try {
      const jsonPath = join(dir, "pack.json")
      const jsPath = join(dir, "twin.js")
      const pack = samplePack()
      writeFileSync(jsonPath, JSON.stringify(pack))
      writeJsTwin(pack, jsPath)
      const code = runMain({
        paths: { jsonPath, jsPath },
        hashKeys: HASH_KEYS,
        banner: "sync-test",
        log: (m) => logs.push(String(m)),
        error: (m) => errs.push(String(m)),
      })
      assert.equal(code, 0)
      assert.ok(logs.some((l) => /OK sync-test pack_version=2026\.08\.1 hash=/.test(l)))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("writes the twin then compares when write is set (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-sync-write-"))
    const logs = []
    try {
      const jsonPath = join(dir, "pack.json")
      const jsPath = join(dir, "twin.js")
      writeFileSync(jsonPath, JSON.stringify(samplePack()))
      const code = runMain({
        paths: { jsonPath, jsPath },
        hashKeys: HASH_KEYS,
        banner: "sync-test",
        write: true,
        log: (m) => logs.push(String(m)),
        error: () => {},
      })
      assert.equal(code, 0)
      assert.equal(existsSync(jsPath), true)
      assert.ok(logs.some((l) => /OK sync-test/.test(l)))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("fails closed on missing JSON, missing twin, invalid pack, and drift (error)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-sync-fail-"))
    const errs = []
    const error = (m) => errs.push(String(m))
    try {
      const missingJson = runMain({
        paths: { jsonPath: join(dir, "no.json"), jsPath: join(dir, "no.js") },
        hashKeys: HASH_KEYS,
        banner: "sync-test",
        error,
        log: () => {},
      })
      assert.equal(missingJson, 1)
      assert.ok(errs.some((e) => /missing JSON/.test(e)))

      const jsonPath = join(dir, "pack.json")
      writeFileSync(jsonPath, JSON.stringify(samplePack()))
      const noTwin = runMain({
        paths: { jsonPath, jsPath: join(dir, "no.js") },
        hashKeys: HASH_KEYS,
        banner: "sync-test",
        error,
        log: () => {},
      })
      assert.equal(noTwin, 1)
      assert.ok(errs.some((e) => /missing JS twin/.test(e)))

      const invalid = runMain({
        paths: { jsonPath, jsPath: join(dir, "no.js") },
        hashKeys: HASH_KEYS,
        banner: "sync-test",
        validatePack: () => ({ ok: false, issues: ["styles table is empty"] }),
        error,
        log: () => {},
      })
      assert.equal(invalid, 1)
      assert.ok(errs.some((e) => /pack invalid/.test(e)))
      assert.ok(errs.some((e) => /styles table is empty/.test(e)))

      const drifted = join(dir, "drift.js")
      writeJsTwin(samplePack({ pack_version: "2099.01.1" }), drifted)
      const diverge = runMain({
        paths: { jsonPath, jsPath: drifted },
        hashKeys: HASH_KEYS,
        banner: "sync-test",
        error,
        log: () => {},
      })
      assert.equal(diverge, 1)
      assert.ok(errs.some((e) => /diverge/.test(e)))

      const noOpts = comparePacks(samplePack(), samplePack())
      assert.equal(typeof noOpts.ok, "boolean")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })

  it("runMain with no config fails closed on missing JSON (boundary)", () => {
    const code = runMain()
    assert.equal(code, 1)
  })
})
