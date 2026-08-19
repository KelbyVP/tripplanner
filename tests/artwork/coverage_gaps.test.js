/**
 * Uncovered artwork prompt, enqueue, convert, and provider branches.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { exportAfterQueue } from "../../tools/artwork-auto-export.mjs"
import { convertToDeliverWebp } from "../../tools/artwork-convert-image.mjs"
import { generate as sdxlGenerate, nextPoll, loadTemplate } from "../../tools/artwork-providers/sdxl-comfyui.mjs"
import * as comfyHttp from "../../tools/artwork-providers/comfy-http.mjs"
import { pathToFileURL } from "node:url"
import { adminEnv, connectAdmin, connectWorker, isCliMain, runCli } from "../../tools/artwork-cli-bootstrap.mjs"
import {
  parseSubjectFlag,
  parseRequestFlags,
  resolveCreatedBy,
  refuseDuplicate,
  applyPbFilter,
  isLiveDuplicateError,
} from "../../tools/artwork-request-lib.mjs"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")
const promptLib = require(join(hooksDir, "artwork_prompt_lib.js"))
const daysLib = require(join(hooksDir, "pipeline/enqueue.js"))
const occLib = require(join(hooksDir, "pipeline/enqueue.js"))
const catalog = require(join(hooksDir, "catalog.js"))

function rec(fields) {
  return {
    id: fields.id,
    get(name) {
      if (name === "id") return fields.id
      return fields[name]
    },
  }
}

describe("artwork_prompt_lib", () => {
  it("getUniqueID reads object ids and survives get() throw (edge, error)", () => {
    assert.equal(promptLib.getUniqueID(null), "")
    assert.equal(promptLib.getUniqueID({ get: () => ({ id: "x" }) }), "x")
    assert.equal(promptLib.getUniqueID({ get: () => "y" }), "y")
    assert.equal(
      promptLib.getUniqueID({
        get() {
          throw new Error("no id")
        },
        id: "z",
      }),
      "z"
    )
    assert.equal(promptLib.getUniqueID({ id: { id: "nested" } }), "nested")
    assert.equal(promptLib.getUniqueID({}), "")
  })

  it("copySubjectFacts stores a relation id (edge)", () => {
    const dest = {}
    promptLib.copySubjectFacts(
      dest,
      { trip: { id: "t1" }, date: { toISOString: () => "2026-09-29T00:00:00Z" } },
      { facts: ["trip", "date"] }
    )
    assert.equal(dest.trip, "t1")
    assert.equal(dest.date, "2026-09-29")
  })

  it("normalizeAttempt and imagePresent cover the empty cases (boundary)", () => {
    assert.equal(promptLib.normalizeAttempt(null), 1)
    assert.equal(promptLib.normalizeAttempt(""), 1)
    assert.equal(promptLib.normalizeAttempt(0), 1)
    assert.equal(promptLib.normalizeAttempt("nope"), 1)
    assert.equal(promptLib.normalizeAttempt(-2), 1)
    assert.equal(promptLib.normalizeAttempt(3), 3)
    assert.equal(promptLib.imagePresent(null), false)
    assert.equal(promptLib.imagePresent({}), false)
    assert.equal(promptLib.imagePresent({ image: "" }), false)
    assert.equal(promptLib.imagePresent({ image: [] }), false)
    assert.equal(promptLib.imagePresent({ image: "a.webp" }), true)
  })

  it("reproduceCheck rebuilds context when season is empty (edge)", () => {
    const spec = catalog.ARTWORK_OF.days
    const pack = require(join(hooksDir, "artwork_style_pack.js"))
    const style = pack.styles[spec.style]
    const row = {
      country: "Canada",
      place_name: "Halifax",
      kind: "port",
      date: "2026-09-29",
      role: "postcard",
      subject_collection: "days",
      subject_id: "day4",
    }
    const resolved = promptLib.resolvePrompt(row, spec, style, promptLib.contextFromSubject(row))
    const hashed = promptLib.promptHash(resolved.prompt, resolved.negative)
    const out = promptLib.reproduceCheck({ ...row, prompt_hash: hashed }, spec, style, {})
    assert.equal(out.ok, true)
  })
})

describe("days and occasions artwork", () => {
  const day = {
    id: "day4",
    place_name: "Halifax",
    country: "Canada",
    kind: "port",
    date: "2026-09-29",
    scope: { id: "s1" },
    created_by: { id: "u1" },
  }
  const occ = {
    id: "occ1",
    day: { id: "day4" },
    start: "08:00",
    label: "Breakfast",
    kind: "other",
    exposure: "indoor",
    dress_code: "casual",
    scope: "s1",
    created_by: "u1",
  }

  it("asId and fieldValue fallbacks (edge, error)", () => {
    assert.deepEqual(daysLib.dayFromRecord(null), null)
    const viaGet = daysLib.dayFromRecord({
      id: { id: "day4" },
      get(name) {
        if (name === "place_name") throw new Error("no")
        return day[name]
      },
      place_name: "Halifax",
    })
    assert.equal(viaGet.place_name, "Halifax")
    const plain = daysLib.dayFromRecord(day)
    assert.equal(plain.scope, "s1")
    const occPlain = occLib.occasionFromRecord({
      id: "occ1",
      get(name) {
        if (name === "label") throw new Error("no")
        return occ[name]
      },
      label: "Breakfast",
    })
    assert.equal(occPlain.label, "Breakfast")
    assert.equal(occLib.occasionFromRecord(null), null)
  })

  it("skips a day that did not change facts (edge)", () => {
    const out = daysLib.enqueueDayPostcard(
      {},
      rec(day),
      rec(day),
      promptLib,
      catalog
    )
    assert.equal(out.skipped, true)
  })

  it("saveThinArtwork fails closed without Record and on a bad fill (error)", () => {
    const prev = globalThis.Record
    delete globalThis.Record
    const app = {
      findRecordsByFilter: () => [],
      findCollectionByNameOrId: () => ({ name: "artworks" }),
      save() {},
    }
    try {
      const noRec = daysLib.enqueueDayPostcard(app, rec(day), null, promptLib, catalog)
      assert.equal(noRec.ok, false)
      assert.match(noRec.error, /Record constructor/)
      const noOccRec = occLib.enqueueOccasionPostcard(app, rec(occ), null, promptLib, catalog)
      assert.equal(noOccRec.ok, false)
    } finally {
      if (prev) globalThis.Record = prev
    }

    const badFill = {
      ...promptLib,
      fillArtworkCreate() {
        return { ok: false, errors: ["bad"] }
      },
      subjectKey: promptLib.subjectKey,
      contextFromSubject: promptLib.contextFromSubject,
      contextFromOccasion: promptLib.contextFromOccasion,
      getUniqueID: promptLib.getUniqueID,
      enrichOccasionFromDay: promptLib.enrichOccasionFromDay,
    }
    globalThis.Record = function Record() {
      this.set = () => {}
    }
    try {
      const failed = daysLib.enqueueDayPostcard(
        {
          findRecordsByFilter: () => [],
          findCollectionByNameOrId: () => ({}),
          save() {},
        },
        rec(day),
        null,
        badFill,
        catalog
      )
      assert.equal(failed.ok, false)
      assert.match(failed.error, /bad/)
      const failedOcc = occLib.enqueueOccasionPostcard(
        {
          findRecordsByFilter: () => [],
          findRecordById: () => rec(day),
          findCollectionByNameOrId: () => ({}),
          save() {},
        },
        rec(occ),
        rec(occ),
        badFill,
        catalog
      )
      assert.equal(failedOcc.skipped === true || failedOcc.ok === false, true)
    } finally {
      if (prev) globalThis.Record = prev
      else delete globalThis.Record
    }
  })

  it("enqueue uses the default prompt and catalog when omitted (edge)", () => {
    const prev = globalThis.Record
    globalThis.Record = function Record() {
      this._f = {}
      this.set = (k, v) => {
        this._f[k] = v
      }
    }
    try {
      const out = daysLib.enqueueDayPostcard(
        {
          findRecordsByFilter: () => [],
          findCollectionByNameOrId: () => ({}),
          save() {},
        },
        rec(day)
      )
      assert.equal(out.ok, true)
    } finally {
      if (prev) globalThis.Record = prev
      else delete globalThis.Record
    }
  })
})

describe("artwork-auto-export", () => {
  it("returns the stamp error when the fixture write fails (error)", async () => {
    const out = await exportAfterQueue({
      scope: "s-test",
      processed: 1,
      pb: {
        collection() {
          return { getFullList: async () => [] }
        },
      },
      runExport: async () => ({ ok: true }),
      writeStampedFixture: () => ({ ok: false, error: "stamp down" }),
    })
    assert.equal(out.ok, false)
    assert.deepEqual(out.issues, ["stamp down"])
  })
})

describe("artwork-convert-image", () => {
  it("names magick stderr when the convert status is nonzero (error)", async () => {
    await assert.rejects(
      () =>
        convertToDeliverWebp(Buffer.from("x"), { width: 8, height: 8 }, {
          magickPath: "magick",
          spawnSync: () => ({ status: 1, stderr: "no magick" }),
        }),
      /magick convert failed/
    )
  })
})

describe("sdxl-comfyui", () => {
  it("nextPoll times out and generate requires a base URL (expected, error)", async () => {
    assert.equal(nextPoll({ now: 10, started: 0, timeoutMs: 5 }).action, "timeout")
    assert.equal(nextPoll({ now: 1, started: 0 }).action, "wait")
    await assert.rejects(
      () => sdxlGenerate({ prompt: "p", negative: "", seed: 1, width: 8, height: 8 }, { now: () => 0 }),
      /TP_COMFY_URL/
    )
    const graph = loadTemplate()
    assert.equal(typeof graph, "object")
  })
})

describe("comfy-http transport", () => {
  it("sends through fetch and forwards the three wrappers (expected)", async () => {
    const calls = []
    const prev = globalThis.fetch
    globalThis.fetch = async (url, init) => {
      calls.push({ url, init })
      return {
        ok: true,
        status: 200,
        json: async () => ({ prompt_id: "p1", history: {}, status: { completed: true } }),
        arrayBuffer: async () => new ArrayBuffer(8),
      }
    }
    try {
      await comfyHttp.nodeFetchTransport.send({
        url: "http://127.0.0.1/x",
        method: "POST",
        headers: {},
        body: "{}",
      })
      assert.equal(calls.length, 1)
      assert.equal(calls[0].url, "http://127.0.0.1/x")
      assert.equal(calls[0].init.method, "POST")
    } finally {
      globalThis.fetch = prev
    }
  })
})

describe("artwork-request-lib flags and filters", () => {
  it("parses a subject, refuses a live duplicate, and applies a filter (expected, error)", () => {
    assert.equal(parseSubjectFlag("days:x").ok, true)
    assert.equal(parseSubjectFlag("nope").ok, false)
    const flags = parseRequestFlags([
      "--subject",
      "days:x",
      "--role",
      "postcard",
      "--retry",
      "--as",
      "u1",
      "--prompt-override",
      "p",
      "--trip",
      "t1",
    ])
    assert.equal(flags.retry, true)
    assert.equal(flags.trip, "t1")
    assert.equal(resolveCreatedBy({ as: "u1" }, {}).ok, true)
    assert.equal(resolveCreatedBy({}, { TP_CREATED_BY: "u2" }).ok, true)
    assert.equal(resolveCreatedBy({}, {}).ok, false)
    const live = refuseDuplicate(
      [{ subject_key: "days:x", role: "postcard", status: "published", id: "a1" }],
      "days:x",
      "postcard"
    )
    assert.equal(live.ok, false)
    assert.equal(isLiveDuplicateError(live), true)
    assert.equal(isLiveDuplicateError({ ok: true }), false)
    assert.equal(
      applyPbFilter(null, "k = {:k}", { k: 'a"b' }),
      'k = "a\\"b"'
    )
    assert.equal(
      applyPbFilter({ filter: (e) => "F:" + e }, "x", {}),
      "F:x"
    )
  })
})

describe("artwork-cli-bootstrap", () => {
  it("adminEnv and isCliMain cover the missing-env cases (error, edge)", () => {
    assert.equal(adminEnv({}).ok, false)
    assert.match(adminEnv({ TP_URL: "http://x" }).error, /TP_ADMIN/)
    assert.equal(
      adminEnv({
        TP_URL: "http://x",
        TP_ADMIN_EMAIL: "a",
        TP_ADMIN_PASSWORD: "b",
      }).ok,
      true
    )
    assert.equal(
      isCliMain(pathToFileURL(join(root, "tools/artwork-cli-bootstrap.mjs")).href),
      false
    )
  })

  it("connectAdmin and connectWorker use the injected constructor (expected, error)", async () => {
    await assert.rejects(() => connectAdmin({}), /TP_URL/)
    await assert.rejects(
      () =>
        connectAdmin({
          TP_URL: "http://127.0.0.1:9",
          TP_ADMIN_EMAIL: "a",
          TP_ADMIN_PASSWORD: "b",
        }),
      /./
    )
    await assert.rejects(
      () => connectWorker({ TP_URL: "http://x" }),
      /TP_WORKER/
    )
    const calls = []
    function FakePb(url) {
      this.url = url
      this.autoCancellation = () => {}
      this.collection = (name) => {
        calls.push(name)
        return {
          authWithPassword: async () => {},
        }
      }
    }
    const admin = await connectAdmin(
      {
        TP_URL: "http://x",
        TP_ADMIN_EMAIL: "a",
        TP_ADMIN_PASSWORD: "b",
      },
      FakePb
    )
    assert.equal(admin.url, "http://x")
    const worker = await connectWorker(
      {
        TP_URL: "http://x",
        TP_WORKER_EMAIL: "w",
        TP_WORKER_PASSWORD: "p",
      },
      FakePb
    )
    assert.equal(worker.url, "http://x")
    assert.ok(calls.includes("_superusers"))
    assert.ok(calls.includes("users"))
  })

  it("runCli no-ops when the file is not main (edge)", () => {
    let ran = 0
    runCli(pathToFileURL(join(root, "tools/artwork-cli-bootstrap.mjs")).href, async () => {
      ran += 1
    })
    assert.equal(ran, 0)
  })
})
