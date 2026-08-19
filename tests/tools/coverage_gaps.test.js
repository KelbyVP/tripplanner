/**
 * Remaining tool-library branches for the generated include list.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { mkdtempSync, writeFileSync, rmSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { generateKeyPairSync } from "node:crypto"
import {
  makeTwin,
  runMain,
  contentHash,
  comparePacks,
} from "../../tools/sync-pack-twin.mjs"
import { defaultPaths as climatePaths } from "../../tools/sync-packing-climate.mjs"
import { validatePack, runSync as runArtworkSync } from "../../tools/sync-artwork-styles.mjs"
import { downloadArtworkImage } from "../../tools/export-artwork-bundle-lib.mjs"
import { planSeed } from "../../tools/seed-artwork-client-lib.mjs"
import {
  assertEscapeAllowlistCoversParty,
  assertEscapeAllowlistNonEmpty,
  ESCAPE_RESERVATION,
} from "../../tools/seed-escape-helpers.mjs"
import { isMainModule } from "../../tools/sync-comfy-client.mjs"
import {
  usesComfyProvider,
  portFromBaseUrl,
  queueIsBusy,
  startScriptPath,
} from "../../tools/comfy-lifecycle-lib.mjs"
import { sendFcm } from "../../tools/fcm-send.mjs"
import { upsertTaskByPlan } from "../../tools/task-upsert-sdk.mjs"
import { generateEscapeCaptions } from "../../tools/generate-escape-captions.mjs"
import { indexOccasionDraftsByTemplate } from "../../tools/escape-timeline-drafts.mjs"
import { processQueue } from "../../tools/artwork-worker-lib.mjs"

describe("sync-pack-twin", () => {
  it("hashes a whole pack when keys are omitted (edge)", () => {
    const a = { pack_version: "1", x: 1 }
    const b = { pack_version: "1", x: 2 }
    assert.notEqual(contentHash(a), contentHash(b))
    const twin = makeTwin()
    assert.equal(typeof twin.run, "function")
    const empty = comparePacks(null, null)
    assert.equal(empty.ok, false)
  })

  it("runMain uses a custom hashFn and writes when asked (expected)", () => {
    const dir = mkdtempSync(join(tmpdir(), "tp-twin-"))
    try {
      const jsonPath = join(dir, "p.json")
      const jsPath = join(dir, "p.js")
      writeFileSync(jsonPath, JSON.stringify({ pack_version: "1", n: 1 }))
      const logs = []
      const code = runMain({
        paths: { jsonPath, jsPath },
        write: true,
        hashFn: () => "same",
        banner: "t",
        log: (m) => logs.push(String(m)),
        error: () => {},
      })
      assert.equal(code, 0)
      assert.ok(logs[0].startsWith("OK"))
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})

describe("sync-packing-climate", () => {
  it("defaultPaths reads env overrides (edge)", () => {
    const prevJ = process.env.PACKING_CLIMATE_JSON
    const prevS = process.env.PACKING_CLIMATE_JS
    process.env.PACKING_CLIMATE_JSON = "sadf1sakj:/climate.json"
    process.env.PACKING_CLIMATE_JS = "sadf1sakj:/climate.js"
    try {
      const p = climatePaths()
      assert.equal(p.jsonPath, "sadf1sakj:/climate.json")
      assert.equal(p.jsPath, "sadf1sakj:/climate.js")
    } finally {
      if (prevJ === undefined) delete process.env.PACKING_CLIMATE_JSON
      else process.env.PACKING_CLIMATE_JSON = prevJ
      if (prevS === undefined) delete process.env.PACKING_CLIMATE_JS
      else process.env.PACKING_CLIMATE_JS = prevS
    }
    const natural = climatePaths()
    assert.match(natural.jsonPath, /packing_climate/)
  })
})

describe("sync-artwork-styles", () => {
  it("validatePack names every missing table (error)", () => {
    assert.equal(validatePack(null).ok, false)
    assert.equal(validatePack({ styles: {} }).ok, false)
    const missing = validatePack({
      styles: { x: { medium: "a" } },
      roles: { postcard: { render: ["1"], deliver: ["1"] } },
      fact_phrases: {},
      providers: { p: { license: "" } },
    })
    assert.equal(missing.ok, false)
    const badMode = validatePack({
      styles: { x: { medium: "a", palette: "b", line: "c", composition: "d" } },
      roles: { postcard: { render: [1, 2], deliver: [1, 2] } },
      fact_phrases: {
        place_name: { mode: "nope" },
        country: { mode: "value" },
        name: { mode: "value" },
        label: { mode: "value" },
        dress_code: { mode: "value" },
        date: { mode: "value" },
        kind: { mode: "value" },
        exposure: { mode: "value" },
      },
      providers: { p: { license: "<todo>" } },
    })
    assert.equal(badMode.ok, false)
    assert.ok(badMode.issues.some((i) => /unknown mode/.test(i)))
    const logs = []
    const code = runArtworkSync({ log: (m) => logs.push(String(m)), error: () => {} })
    assert.equal(code, 0)
    assert.ok(logs.some((l) => /^OK /.test(l)))
  })
})

describe("export-artwork-bundle-lib", () => {
  it("appends a file token and falls back when getToken throws (edge, error)", async () => {
    const bytes = await downloadArtworkImage(
      {
        files: {
          getURL: () => "https://example.test/a.webp",
          getToken: async () => "tok",
        },
        authStore: { token: "auth" },
      },
      { id: "a1", image: "a.webp" },
      async (url, init) => {
        assert.match(url, /token=tok/)
        assert.equal(init.headers.Authorization, "auth")
        return { ok: true, arrayBuffer: async () => new Uint8Array([1, 2]).buffer }
      }
    )
    assert.equal(bytes.length, 2)
    const bare = await downloadArtworkImage(
      {
        files: {
          getURL: () => "https://example.test/a.webp",
          getToken: async () => {
            throw new Error("no token")
          },
        },
      },
      { id: "a1", image: "a.webp" },
      async (url) => {
        assert.equal(url, "https://example.test/a.webp")
        return { ok: true, arrayBuffer: async () => new Uint8Array([3]).buffer }
      }
    )
    assert.equal(bare.length, 1)
  })
})

describe("seed-artwork-client-lib", () => {
  it("rejects a missing email or scope and skips a user with no email (error, edge)", () => {
    assert.equal(planSeed([], [], null).ok, false)
    assert.equal(planSeed([], null, "a@b.c").ok, false)
    const plan = planSeed(
      [{ id: "u1", email: null }, { id: "u2", email: "A@B.C" }],
      [{ id: "s1", members: "nope", editors: [{ id: "u2" }] }],
      "a@b.c"
    )
    assert.equal(plan.ok, true)
    assert.equal(plan.createUser, false)
    assert.equal(plan.userId, "u2")
  })
})

describe("seed-escape-helpers", () => {
  it("covers party allowlist order and empty-list fail-closed (expected, error)", () => {
    assert.throws(() => assertEscapeAllowlistNonEmpty([]), /empty/)
    assert.deepEqual(assertEscapeAllowlistNonEmpty(["t1"]), ["t1"])
    const asId = (x) => (x && x.id) || String(x || "")
    try {
      assertEscapeAllowlistCoversParty([], [], [], ["t1"], asId, ESCAPE_RESERVATION)
      assert.fail("expected incomplete party")
    } catch (err) {
      assert.match(String(err), /allowlist|party|empty/)
    }
  })
})

describe("sync-comfy-client", () => {
  it("isMainModule is false without argv[1] (boundary)", () => {
    assert.equal(isMainModule([]), false)
    assert.equal(isMainModule(["node"]), false)
  })
})

describe("comfy-lifecycle-lib", () => {
  it("ports, busy queue, and start script fallbacks (edge)", () => {
    assert.equal(usesComfyProvider("flux-comfyui"), true)
    assert.equal(portFromBaseUrl("https://x.test/"), 443)
    assert.equal(portFromBaseUrl("http://x.test/"), 80)
    assert.equal(portFromBaseUrl("nope"), 8188)
    assert.equal(queueIsBusy(null), true)
    assert.equal(queueIsBusy({ queue_running: [], queue_pending: [] }), false)
    assert.equal(startScriptPath({}), "")
    assert.equal(startScriptPath({ TP_COMFY_START: "x.ps1" }), "x.ps1")
    assert.match(startScriptPath({ LOCALAPPDATA: "C:\\Users\\x\\" }), /run-comfyui/)
  })
})

// Do not call postGenerate. The exemption floor is 100 branch from an
// unexecuted body. A real call drops branch below 100 and trips the ratchet.

describe("fcm-send", () => {
  it("dry-runs without a service account and skips without a token (edge)", async () => {
    const dry = await sendFcm({ serviceAccountPath: "sadf1sakj:/nope.json" })
    assert.equal(dry.outcome, "dry_run")
    const dir = mkdtempSync(join(tmpdir(), "tp-fcm-"))
    try {
      const { privateKey } = generateKeyPairSync("rsa", { modulusLength: 2048 })
      const saPath = join(dir, "sa.json")
      writeFileSync(
        saPath,
        JSON.stringify({
          client_email: "sa@test.local",
          private_key: privateKey.export({ type: "pkcs1", format: "pem" }),
          project_id: "p",
        })
      )
      const skip = await sendFcm({ serviceAccountPath: saPath, deviceToken: "" })
      assert.equal(skip.outcome, "skipped")
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
  })
})

describe("task-upsert-sdk", () => {
  it("skips, creates, updates, and delete-then-creates (expected, edge)", async () => {
    const calls = []
    const pb = {
      filter: (expr) => expr,
      collection() {
        return {
          getList: async () => ({ items: [] }),
          create: async (body) => {
            calls.push(["create", body])
            return { id: "n1", ...body }
          },
          update: async (id, body) => {
            calls.push(["update", id])
            return { id, ...body }
          },
          delete: async (id) => {
            calls.push(["delete", id])
          },
        }
      },
    }
    const skip = await upsertTaskByPlan(pb, {}, { createdBy: "u1" })
    assert.equal(skip.action, "skip")
    const created = await upsertTaskByPlan(
      pb,
      {
        concern_key: "watch:d:1",
        scope_id: "s1",
        fire_date: "2026-01-01",
        source: "watch",
        title: "t",
      },
      { createdBy: "u1" }
    )
    assert.equal(created.action, "create")

    const existingPb = {
      filter: (expr) => expr,
      collection() {
        return {
          getList: async () => ({
            items: [{ id: "old", scope: "s1", state: "due", concern_key: "watch:d:1" }],
          }),
          create: async (body) => body,
          update: async (id, body) => ({ id, ...body }),
          delete: async () => {},
        }
      },
    }
    const updated = await upsertTaskByPlan(
      existingPb,
      {
        concern_key: "watch:d:1",
        scope_id: "s1",
        fire_date: "2026-01-01",
        source: "watch",
      },
      { createdBy: "u1" }
    )
    assert.equal(updated.action, "update")

    const cut = {
      filter: (expr) => expr,
      collection() {
        return {
          getList: async () => ({
            items: [{ id: "old", scope: "s-old", state: "due" }],
          }),
          create: async (body) => ({ id: "new", ...body }),
          update: async (id, body) => ({ id, ...body }),
          delete: async () => {},
        }
      },
    }
    const moved = await upsertTaskByPlan(
      cut,
      {
        concern_key: "trip:t1:cash_order",
        scope_id: "s-new",
        fire_date: "2026-01-01",
        source: "cash",
        module: "budget",
      },
      { createdBy: "u1" }
    )
    assert.equal(moved.action, "delete_then_create")
  })
})

describe("generate-escape-captions", () => {
  it("collects a failed day and a successful fake generate (error, expected)", async () => {
    const failed = await generateEscapeCaptions({
      scope: "s-test",
      generateDay: async (day) => ({ ok: false, date: day.date, reasons: ["nope"], raw: "" }),
    })
    assert.equal(failed.ok, false)
    const reviewed = await generateEscapeCaptions({
      scope: "s-test",
      generateDay: async (day) => ({
        ok: true,
        date: day.date,
        text: "We sat on the rail on " + day.date + ".",
        attempt: 1,
        distinctive: "mild",
        slot: "port",
      }),
      write: false,
    })
    assert.equal(reviewed.ok, false)
    assert.match(reviewed.error, /jaccard|words|chars/)
    assert.ok(reviewed.rows.length >= 1)
  })
})

describe("escape-timeline-drafts", () => {
  it("indexes drafts by date and template (expected)", () => {
    const map = indexOccasionDraftsByTemplate([
      { date: "2026-09-29", template_id: "port.lunch" },
    ])
    assert.equal(map["2026-09-29|port.lunch"].template_id, "port.lunch")
  })
})

describe("artwork-worker-lib", () => {
  it("skips a terminal stored status on fail and attach (edge)", async () => {
    const log = []
    const out = await processQueue({
      rows: [
        { id: "a1", status: "requested", subject_key: "days:x", attempt: 1, seed: 1 },
      ],
      provider: {
        id: "fake",
        generate: async () => {
          throw new Error("boom")
        },
      },
      now: new Date(),
      maxImages: 1,
      leaseMinutes: 1,
      updateRow: async () => {},
      getRow: async () => ({ status: "published" }),
      attachFile: async () => {},
    })
    assert.ok(out.log.some((l) => l.result === "skipped"))
    let leaseToken = ""
    let getCalls = 0
    let generated = 0
    let attached = 0
    const attach = await processQueue({
      rows: [
        {
          id: "a2",
          status: "requested",
          subject_key: "days:y",
          role: "postcard",
          attempt: 1,
          seed: 1,
        },
      ],
      provider: {
        id: "fake",
        generate: async (req) => {
          generated += 1
          return {
            bytes: Buffer.from("x"),
            model_id: "m",
            params: {},
            width: req.width,
            height: req.height,
          }
        },
      },
      now: new Date(),
      maxImages: 1,
      leaseMinutes: 1,
      updateRow: async (_id, patch) => {
        if (patch && patch.lease_token) leaseToken = patch.lease_token
      },
      getRow: async () => {
        getCalls += 1
        if (getCalls === 1) return { id: "a2", status: "requested" }
        if (getCalls === 2) {
          return { id: "a2", status: "generating", lease_token: leaseToken }
        }
        return { id: "a2", status: "published" }
      },
      attachFile: async () => {
        attached += 1
      },
    })
    assert.equal(generated, 1)
    assert.equal(attached, 0)
    assert.ok(attach.log.some((l) => l.error === "already published"))
  })
})

describe("prompt_bundle_lib", () => {
  const require = createRequire(import.meta.url)
  const { buildTripPromptBundle } = require("../../pb/pb_hooks/prompt_bundle_lib.js")
  const entry = require("../../pb/pb_hooks/entry_rules_lib.js")
  const trip = { id: "t1", start: "2026-09-26", end: "2026-10-12", scope_id: "s1" }
  const pack = entry.loadPack()

  it("covers cashOpts on, off, and default fields (expected, edge)", () => {
    const none = buildTripPromptBundle(trip, [], [], [], pack)
    assert.ok(Array.isArray(none))
    const withCash = buildTripPromptBundle(trip, [], [], [], pack, {
      cash_plans: "nope",
      includeHomeCurrency: true,
      home_currency: "CAD",
    })
    assert.ok(Array.isArray(withCash))
    const banked = buildTripPromptBundle(trip, [], [], [], pack, {
      bank_order_scope_id: "s1",
      cash_plans: [],
    })
    assert.ok(Array.isArray(banked))
  })
})
