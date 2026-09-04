/**
 * Seam 1 — artwork style pack JSON to JS twin (Brief 08).
 * Expected, edge, and error / boundary cases. No live PocketBase.
 */
import { describe, it, beforeEach, afterEach } from "node:test"
import assert from "node:assert/strict"
import { mkdtempSync, writeFileSync, rmSync, mkdirSync, existsSync } from "node:fs"
import { join, dirname } from "node:path"
import { tmpdir } from "node:os"
import { fileURLToPath } from "node:url"
import { spawnSync } from "node:child_process"
import { repoRoot } from "../support/repo-root.js"
import {
  stableStringify,
  contentHash,
  comparePacks,
  validatePack,
  defaultPaths,
  loadJsonPack,
  loadJsPack,
  writeJsTwin,
  LICENSE_ALLOWED,
  runSync,
} from "../../tools/sync-artwork-styles.mjs"

const root = repoRoot()

function validPack(overrides = {}) {
  return {
    pack_version: "2026.08.1",
    prompt_version: 1,
    styles: {
      "journal-watercolour": {
        medium: "loose watercolour and ink wash in a travel journal",
        palette: ["kraft paper", "warm cream", "journal navy"],
        line: "wet-edge bleed, fine pen underdrawing, soft edges, no border",
        composition: "one landmark, generous sky, low horizon, wide margin of bare paper",
      },
    },
    negative: "text, letters, signage",
    roles: {
      postcard: { aspect: "3:2", render: [1536, 1024], deliver: [1080, 720] },
    },
    curated: {},
    fact_phrases: {
      place_name: { mode: "value" },
      country: { mode: "value" },
      name: { mode: "value" },
      label: { mode: "value" },
      dress_code: { mode: "value" },
      date: { mode: "empty" },
      kind: { mode: "map", values: { port: "a harbour town" } },
      exposure: { mode: "map", values: { indoor: "interior light" } },
    },
    // Phase G / C43: a partial subject-kind table, no key outside the vocabulary.
    time_of_day: { port: "morning", dinner: "evening" },
    providers: {
      "sdxl-comfyui": {
        model_id: "sdxl-illustration-checkpoint + style LoRA",
        license: "CreativeML-OpenRAIL-M",
      },
    },
    ...overrides,
  }
}

describe("artwork style pack, time_of_day (G.6)", () => {
  it("refuses a missing table (error)", () => {
    assert.match(
      validatePack(validPack({ time_of_day: null })).issues.join("|"),
      /time_of_day table is missing/
    )
    assert.match(
      validatePack(validPack({ time_of_day: ["morning"] })).issues.join("|"),
      /time_of_day table is missing/
    )
  })

  it("refuses a key that is no subject kind, and an empty value (edge)", () => {
    assert.match(
      validatePack(validPack({ time_of_day: { bicycle: "morning" } })).issues.join("|"),
      /time_of_day names bicycle, which is no subject kind/
    )
    assert.match(
      validatePack(validPack({ time_of_day: { port: "  " } })).issues.join("|"),
      /time_of_day.port is empty/
    )
  })

  it("accepts a partial table over both vocabularies (expected)", () => {
    // Partial on purpose: a kind the table skips falls through to the subject's
    // own start time, which is why this was legal as a literal and stays legal
    // as pack data.
    assert.deepEqual(
      validatePack(validPack({ time_of_day: { sea: "morning", show: "evening" } })).issues,
      []
    )
  })
})

describe("artwork pack twin", () => {
  it("JSON and JS twin match (expected)", () => {
    const { jsonPath, jsPath } = defaultPaths()
    const jsonPack = loadJsonPack(jsonPath)
    const jsPack = loadJsPack(jsPath)
    const result = comparePacks(jsonPack, jsPack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
    assert.equal(jsonPack.pack_version, "2026.08.1")
    assert.equal(contentHash(jsonPack).length, 64)
  })

  it("sync-artwork-styles exits 0 (expected)", () => {
    const r = spawnSync(
      process.execPath,
      [join(root, "host/tools/sync-artwork-styles.mjs")],
      { encoding: "utf8" }
    )
    assert.equal(r.status, 0, r.stderr || r.stdout)
    assert.match(r.stdout, /OK sync-artwork-styles/)
  })

  it("--write regenerates a twin that then matches (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-art-write-"))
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

  it("empty curated table is ok (edge)", () => {
    const pack = validPack({ curated: {} })
    const result = validatePack(pack)
    assert.equal(result.ok, true, result.issues && result.issues.join("; "))
  })

  it("missing fact_phrases or unknown mode fails (error)", () => {
    const missing = validatePack(validPack({ fact_phrases: null }))
    assert.equal(missing.ok, false)
    assert.ok(missing.issues.some((i) => /fact_phrases/.test(i)))
    const noKind = validatePack(
      validPack({
        fact_phrases: {
          place_name: { mode: "value" },
          country: { mode: "value" },
          name: { mode: "value" },
          label: { mode: "value" },
          dress_code: { mode: "value" },
          date: { mode: "empty" },
          exposure: { mode: "map", values: {} },
        },
      })
    )
    assert.equal(noKind.ok, false)
    assert.ok(noKind.issues.some((i) => /kind/.test(i)))
    const badMode = validatePack(
      validPack({
        fact_phrases: {
          ...validPack().fact_phrases,
          kind: { mode: "other" },
        },
      })
    )
    assert.equal(badMode.ok, false)
    assert.ok(badMode.issues.some((i) => /mode/.test(i)))
    const wrapped = validatePack(
      validPack({
        fact_phrases: {
          ...validPack().fact_phrases,
          label: {
            mode: "wrap",
            before: "the event itself: ",
            after: ", every part of that name visible in the scene, as the main subject of the picture",
          },
        },
      })
    )
    assert.equal(wrapped.ok, true, wrapped.issues && wrapped.issues.join("; "))
  })

  it("pack_version drift fails and names the issue (error)", () => {
    const a = validPack({ pack_version: "2026.08.1" })
    const b = validPack({ pack_version: "2026.08.2" })
    const result = comparePacks(a, b)
    assert.equal(result.ok, false)
    assert.ok(
      result.issues.some((i) => /pack_version/.test(i)),
      result.issues.join("; ")
    )
  })

  it("content-hash drift fails and names the issue (error)", () => {
    const a = validPack()
    const b = validPack({
      styles: {
        "journal-watercolour": {
          medium: "changed medium",
          palette: ["kraft paper"],
          line: "line",
          composition: "comp",
        },
      },
    })
    const result = comparePacks(a, b)
    assert.equal(result.ok, false)
    assert.ok(
      result.issues.some((i) => /content hash/.test(i)),
      result.issues.join("; ")
    )
  })

  it("missing twin fails with the file path (error)", () => {
    const missing = join(root, "host", "pb_hooks", "no-such-artwork-twin.js")
    assert.equal(existsSync(missing), false)
    const r = spawnSync(
      process.execPath,
      [join(root, "host/tools/sync-artwork-styles.mjs")],
      {
        encoding: "utf8",
        env: {
          ...process.env,
          ARTWORK_PACK_JS: missing,
        },
      }
    )
    assert.notEqual(r.status, 0)
    assert.match(r.stderr + r.stdout, /no-such-artwork-twin\.js/)
  })

  it("provider entry with no license fails (error)", () => {
    const pack = validPack({
      providers: { "sdxl-comfyui": { model_id: "x" } },
    })
    const result = validatePack(pack)
    assert.equal(result.ok, false)
    assert.ok(
      result.issues.some((i) => /license/.test(i)),
      result.issues.join("; ")
    )
  })

  it("role with no render or deliver fails (error)", () => {
    const noRender = validPack({
      roles: { postcard: { aspect: "3:2", deliver: [1080, 720] } },
    })
    const noDeliver = validPack({
      roles: { postcard: { aspect: "3:2", render: [1536, 1024] } },
    })
    const a = validatePack(noRender)
    const b = validatePack(noDeliver)
    assert.equal(a.ok, false)
    assert.ok(a.issues.some((i) => /render/.test(i)), a.issues.join("; "))
    assert.equal(b.ok, false)
    assert.ok(b.issues.some((i) => /deliver/.test(i)), b.issues.join("; "))
  })

  it("empty styles table fails (boundary)", () => {
    const pack = validPack({ styles: {} })
    const result = validatePack(pack)
    assert.equal(result.ok, false)
    assert.ok(
      result.issues.some((i) => /styles/.test(i)),
      result.issues.join("; ")
    )
  })

  it("license outside LICENSE_ALLOWED fails (error)", () => {
    const pack = validPack({
      providers: {
        "sdxl-comfyui": { model_id: "x", license: "Proprietary-No" },
      },
    })
    const result = validatePack(pack)
    assert.equal(result.ok, false)
    assert.ok(
      result.issues.some((i) => /license/.test(i)),
      result.issues.join("; ")
    )
    assert.ok(LICENSE_ALLOWED.includes("CreativeML-OpenRAIL-M"))
    assert.ok(!LICENSE_ALLOWED.includes("FLUX.1-dev non-commercial"))
  })

  it("placeholder license matching <...> fails (error)", () => {
    const pack = validPack({
      providers: {
        "sdxl-comfyui": { model_id: "x", license: "<license>" },
      },
    })
    const result = validatePack(pack)
    assert.equal(result.ok, false)
    assert.ok(
      result.issues.some((i) => /license/.test(i)),
      result.issues.join("; ")
    )
  })

  it("style missing medium palette line or composition fails (error)", () => {
    const pack = validPack({
      styles: {
        "journal-watercolour": {
          medium: "m",
          palette: ["a"],
          line: "l",
        },
      },
    })
    const result = validatePack(pack)
    assert.equal(result.ok, false)
    assert.ok(
      result.issues.some((i) => /composition/.test(i)),
      result.issues.join("; ")
    )
  })

  it("missing pack compare fails (error)", () => {
    const result = comparePacks(null, validPack())
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /missing pack/.test(i)))
  })

  it("stableStringify is key-order independent (edge)", () => {
    const a = stableStringify({ b: 1, a: 2 })
    const b = stableStringify({ a: 2, b: 1 })
    assert.equal(a, b)
    assert.equal(stableStringify(null), "null")
    assert.equal(stableStringify([2, 1]), "[2,1]")
  })

  it("validatePack of a missing pack fails (boundary)", () => {
    const result = validatePack(null)
    assert.equal(result.ok, false)
    assert.ok(result.issues.some((i) => /missing pack/.test(i)))
    const noStyles = validatePack(validPack({ styles: null }))
    assert.equal(noStyles.ok, false)
    const emptyLicense = validatePack(
      validPack({
        providers: { "sdxl-comfyui": { model_id: "x", license: "" } },
      })
    )
    assert.equal(emptyLicense.ok, false)
    const shortRender = validatePack(
      validPack({
        roles: { postcard: { aspect: "3:2", render: [1], deliver: [1, 2] } },
      })
    )
    assert.equal(shortRender.ok, false)
    const notObjectStyles = validatePack(validPack({ styles: 1 }))
    assert.equal(notObjectStyles.ok, false)
    const shortDeliver = validatePack(
      validPack({
        roles: { postcard: { aspect: "3:2", render: [1, 2], deliver: [1] } },
      })
    )
    assert.equal(shortDeliver.ok, false)
    const emptyMedium = validatePack(
      validPack({
        styles: {
          "journal-watercolour": {
            medium: "",
            palette: ["a"],
            line: "l",
            composition: "c",
          },
        },
      })
    )
    assert.equal(emptyMedium.ok, false)
    const nullEntries = validatePack(
      validPack({
        styles: { "journal-watercolour": null },
        roles: { postcard: null },
        providers: { "sdxl-comfyui": null },
      })
    )
    assert.equal(nullEntries.ok, false)
    assert.ok(nullEntries.issues.some((i) => /medium|render|license/.test(i)))
  })

  it("runSync covers missing JSON, invalid pack, missing twin, write, and diverge", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-art-runsync-"))
    const logs = []
    const errs = []
    const sink = {
      log: (m) => logs.push(String(m)),
      error: (m) => errs.push(String(m)),
    }
    try {
      const missingJson = runSync({
        paths: { jsonPath: join(dir, "no.json"), jsPath: join(dir, "no.js") },
        ...sink,
      })
      assert.equal(missingJson, 1)
      assert.ok(errs.some((e) => /missing JSON/.test(e)))

      const badJson = join(dir, "bad.json")
      writeFileSync(badJson, JSON.stringify(validPack({ styles: {} })))
      const invalid = runSync({
        paths: { jsonPath: badJson, jsPath: join(dir, "no.js") },
        ...sink,
      })
      assert.equal(invalid, 1)
      assert.ok(errs.some((e) => /pack invalid/.test(e)))

      const goodJson = join(dir, "good.json")
      const goodJs = join(dir, "good.js")
      writeFileSync(goodJson, JSON.stringify(validPack()))
      const noTwin = runSync({
        paths: { jsonPath: goodJson, jsPath: goodJs },
        ...sink,
      })
      assert.equal(noTwin, 1)
      assert.ok(errs.some((e) => /missing JS twin/.test(e)))

      const wrote = runSync({
        write: true,
        paths: { jsonPath: goodJson, jsPath: goodJs },
        ...sink,
      })
      assert.equal(wrote, 0)
      assert.ok(logs.some((l) => /OK sync-artwork-styles/.test(l)))

      const drifted = join(dir, "drift.js")
      writeJsTwin(validPack({ pack_version: "2099.01.1" }), drifted)
      const diverge = runSync({
        paths: { jsonPath: goodJson, jsPath: drifted },
        ...sink,
      })
      assert.equal(diverge, 1)
      assert.ok(errs.some((e) => /diverge/.test(e)))

      const noVer = join(dir, "nover.js")
      writeJsTwin({ styles: {} }, noVer)
      assert.ok(existsSync(noVer))
      assert.equal(runSync(), 0)

      const prevJson = process.env.ARTWORK_PACK_JSON
      const prevJs = process.env.ARTWORK_PACK_JS
      process.env.ARTWORK_PACK_JSON = goodJson
      process.env.ARTWORK_PACK_JS = goodJs
      const envPaths = defaultPaths()
      assert.equal(envPaths.jsonPath, goodJson)
      assert.equal(envPaths.jsPath, goodJs)
      if (prevJson == null) delete process.env.ARTWORK_PACK_JSON
      else process.env.ARTWORK_PACK_JSON = prevJson
      if (prevJs == null) delete process.env.ARTWORK_PACK_JS
      else process.env.ARTWORK_PACK_JS = prevJs
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})
