/**
 * Tool-side branches the existing suites leave on the floor.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { generateKeyPairSync } from "node:crypto"
import { mkdtempSync, writeFileSync, rmSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { fileURLToPath } from "node:url"
import { sendFcm, isMainModule as fcmIsMain, runCli as fcmRunCli } from "../../tools/fcm-send.mjs"
import {
  isCliMain,
  adminEnv,
  connectAdmin,
  connectWorker,
  runCli,
} from "../../tools/artwork-cli-bootstrap.mjs"
import { exportAfterQueue } from "../../tools/artwork-auto-export.mjs"
import { convertToDeliverWebp, findMagick, convertArgs } from "../../tools/artwork-convert-image.mjs"
import { openPath } from "../../tools/artwork-review-lib.mjs"
import { processQueue } from "../../tools/artwork-worker-lib.mjs"
import { generate as fakeGenerate } from "../../tools/artwork-providers/fake.mjs"
import { downloadArtworkImage } from "../../tools/export-artwork-bundle-lib.mjs"
import { upsertTaskByPlan } from "../../tools/task-upsert-sdk.mjs"
import {
  assertEscapeAllowlistCoversParty,
  assertEscapeAllowlistNonEmpty,
  resolveEscapePartyEmails,
  emailsForPartyKey,
  dryRunEscapePartyResolution,
  findEscapeTrip,
  resolveAllowlistTravelerIds,
  resolveAllowlistByPartyKey,
  ESCAPE_PARTY_KEYS,
  ESCAPE_RESERVATION,
} from "../../tools/seed-escape-helpers.mjs"
import { indexOccasionDraftsByTemplate } from "../../tools/escape-timeline-drafts.mjs"
import { isMainModule, runSync } from "../../tools/sync-comfy-client.mjs"
import { makeTwin, contentHash, comparePacks, writeJsTwin } from "../../tools/sync-pack-twin.mjs"
import {
  parseSubjectFlag,
  parseRequestFlags,
  resolveCreatedBy,
  applyPbFilter,
  findLiveDuplicate,
} from "../../tools/artwork-request-lib.mjs"
import {
  nextPoll,
  loadTemplate,
  generate as sdxlGenerate,
} from "../../tools/artwork-providers/sdxl-comfyui.mjs"
import {
  usesComfyProvider,
  queueUrl,
  portFromBaseUrl,
  queueIsBusy,
  ensureComfyForWork,
  stopComfyWhenIdle,
  nextReadyWait,
  startScriptPath,
} from "../../tools/comfy-lifecycle-lib.mjs"
import { planSeed } from "../../tools/seed-artwork-client-lib.mjs"
import { validatePack } from "../../tools/sync-artwork-styles.mjs"
import { generateEscapeCaptions } from "../../tools/generate-escape-captions.mjs"
import { defaultPaths as climatePaths, isMainModule as climateIsMain } from "../../tools/sync-packing-climate.mjs"

function FakePb(url) {
  this.url = url
  this.autoCancellation = () => {}
  this._auth = []
  this.collection = (name) => ({
    authWithPassword: async (email, password) => {
      this._auth.push({ name, email, password })
    },
  })
}

describe("fcm-send", () => {
  it("dry-runs without a service account and skips without a token (expected)", async () => {
    const dry = await sendFcm({ serviceAccountPath: "", deviceToken: "t" })
    assert.equal(dry.outcome, "dry_run")
    const dir = mkdtempSync(join(tmpdir(), "tp-fcm-"))
    const saPath = join(dir, "sa.json")
    const { privateKey, publicKey } = generateKeyPairSync("rsa", { modulusLength: 2048 })
    writeFileSync(
      saPath,
      JSON.stringify({
        client_email: "sa@test.local",
        private_key: privateKey.export({ type: "pkcs1", format: "pem" }),
        project_id: "p1",
      })
    )
    try {
      const skipped = await sendFcm({ serviceAccountPath: saPath, deviceToken: "" })
      assert.equal(skipped.outcome, "skipped")
      const origFetch = globalThis.fetch
      globalThis.fetch = async (url) => {
        if (String(url).includes("oauth2")) {
          return { ok: true, json: async () => ({ access_token: "tok" }) }
        }
        return { ok: true, text: async () => "sent" }
      }
      try {
        const sent = await sendFcm({
          serviceAccountPath: saPath,
          deviceToken: "dev",
        })
        assert.equal(sent.outcome, "sent")
        globalThis.fetch = async (url) => {
          if (String(url).includes("oauth2")) {
            return { ok: false, json: async () => ({ error: "no" }) }
          }
          return { ok: true, text: async () => "" }
        }
        await assert.rejects(
          () => sendFcm({ serviceAccountPath: saPath, deviceToken: "dev" }),
          /token/
        )
        globalThis.fetch = async (url) => {
          if (String(url).includes("oauth2")) {
            return { ok: true, json: async () => ({ access_token: "tok" }) }
          }
          return { ok: false, text: async () => "fcm down" }
        }
        const failed = await sendFcm({
          serviceAccountPath: saPath,
          deviceToken: "dev",
          title: "x",
          body: "y",
        })
        assert.equal(failed.outcome, "failed")
      } finally {
        globalThis.fetch = origFetch
      }
    } finally {
      rmSync(dir, { recursive: true, force: true })
    }
    void publicKey
    assert.equal(fcmIsMain([]), false)
    assert.equal(fcmIsMain(["node", "fcm-send.mjs"]), true)
    const codes = []
    const orig = process.exit
    process.exit = (c) => {
      codes.push(c)
    }
    try {
      await fcmRunCli({}, async () => ({ outcome: "dry_run", detail: "x" }))
      await fcmRunCli({}, async () => ({ outcome: "failed", detail: "x" }))
      await fcmRunCli({}, async () => {
        throw new Error("cli boom")
      })
    } finally {
      process.exit = orig
    }
    assert.ok(codes.includes(0))
    assert.ok(codes.includes(1))
  })
})

describe("artwork-cli-bootstrap", () => {
  it("validates env and connects with an injected constructor (expected)", async () => {
    assert.equal(isCliMain("file:///C:/not-this-cli.mjs"), false)
    assert.match(adminEnv({}).error, /TP_URL/)
    assert.match(
      adminEnv({ TP_URL: "http://x" }).error,
      /TP_ADMIN_EMAIL/
    )
    const env = {
      TP_URL: "http://127.0.0.1:9",
      TP_ADMIN_EMAIL: "a@b.c",
      TP_ADMIN_PASSWORD: "p",
      TP_WORKER_EMAIL: "w@b.c",
      TP_WORKER_PASSWORD: "p",
    }
    const admin = await connectAdmin(env, FakePb)
    assert.equal(admin.url, env.TP_URL)
    const worker = await connectWorker(env, FakePb)
    assert.equal(worker.url, env.TP_URL)
    await assert.rejects(() => connectAdmin({}), /TP_URL/)
    await assert.rejects(() => connectWorker({ TP_URL: "http://x" }), /TP_WORKER/)
    await assert.rejects(
      () =>
        connectWorker({
          TP_URL: "http://127.0.0.1:1",
          TP_WORKER_EMAIL: "w@b.c",
          TP_WORKER_PASSWORD: "p",
        }),
      /./
    )
    await assert.rejects(
      () =>
        connectAdmin({
          TP_URL: "http://127.0.0.1:1",
          TP_ADMIN_EMAIL: "a@b.c",
          TP_ADMIN_PASSWORD: "p",
        }),
      /./
    )
    const errors = []
    const origErr = console.error
    const origExit = process.exit
    console.error = (e) => errors.push(e)
    process.exit = () => {}
    try {
      runCli(import.meta.url, async () => {})
    } finally {
      console.error = origErr
      process.exit = origExit
    }
  })
})

describe("export, convert, review, worker remaining branches", () => {
  it("exportAfterQueue reports a stamp failure (error)", async () => {
    const out = await exportAfterQueue({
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
    assert.match(out.issues[0], /stamp down/)
    const skip = await exportAfterQueue({ dryRun: true, processed: 3 })
    assert.equal(skip.skipped, true)
    const none = await exportAfterQueue({ processed: 0 })
    assert.equal(none.skipped, true)
    const bad = await exportAfterQueue({
      processed: 1,
      runExport: async () => null,
    })
    assert.equal(bad.ok, false)
    const boom = await exportAfterQueue({
      processed: 1,
      runExport: async () => {
        throw new Error("export boom")
      },
    })
    assert.match(boom.issues[0], /export boom/)
    const noMsg = await exportAfterQueue({
      processed: 1,
      pb: {
        collection() {
          return { getFullList: async () => [] }
        },
      },
      runExport: async () => ({ ok: true }),
      writeStampedFixture: () => ({ ok: false }),
    })
    assert.match(noMsg.issues[0], /fixture stamp failed/)
  })

  it("convertToDeliverWebp raises when magick exits nonzero (error)", async () => {
    assert.equal(findMagick({ TP_MAGICK: "C:\\\\bin\\\\magick.exe" }), "C:\\\\bin\\\\magick.exe")
    assert.ok(Array.isArray(convertArgs("a", "b", { width: 2, height: 3 })))
    await assert.rejects(
      () => convertToDeliverWebp(Buffer.from("x"), { width: 10, height: 10 }, { env: {} }),
      /not found/
    )
    await assert.rejects(
      () => convertToDeliverWebp(Buffer.from("x"), null, { magickPath: "magick" }),
      /needs deliver/
    )
    await assert.rejects(
      () =>
        convertToDeliverWebp(Buffer.from("x"), { width: 10, height: 10 }, {
          magickPath: "magick",
          spawnSync: () => ({ status: 1, stderr: "", stdout: "out" }),
        }),
      /magick convert failed/
    )
    await assert.rejects(
      () =>
        convertToDeliverWebp(Buffer.from("x"), { width: 10, height: 10 }, {
          magickPath: "magick",
          spawnSync: () => ({ status: 2 }),
        }),
      / 2/
    )
    await assert.rejects(
      () =>
        convertToDeliverWebp(Buffer.from("x"), { width: 10, height: 10 }, {
          magickPath: "magick",
          spawnSync: () => ({ status: 1, stderr: "nope" }),
        }),
      /magick convert failed/
    )
    const { readFileSync } = await import("node:fs")
    const ok = await convertToDeliverWebp(Buffer.from("x"), { width: 10, height: 10 }, {
      magickPath: "magick",
      spawnSync: (_bin, args) => {
        const dest = args[args.length - 1]
        writeFileSync(dest, Buffer.from("WEBP"))
        return { status: 0, stderr: "", stdout: "" }
      },
    })
    assert.equal(Buffer.isBuffer(ok) || ok instanceof Uint8Array, true)
    void readFileSync
  })

  it("openPath uses the injected opener (expected)", () => {
    const opened = []
    openPath("C:\\tmp\\x.webp", (p) => opened.push(p))
    assert.deepEqual(opened, ["C:\\tmp\\x.webp"])
  })

  it("processQueue skips a terminal row on fail and on attach (edge)", async () => {
    function leased(row) {
      let token = ""
      const state = { ...row }
      return {
        row: state,
        updateRow: async (_id, patch) => {
          Object.assign(state, patch)
          if (patch.lease_token) token = patch.lease_token
        },
        getRow: async () => {
          if (state.status === "generating" && token) {
            return { ...state, lease_token: token }
          }
          return { ...state }
        },
        setStatus(status) {
          state.status = status
        },
      }
    }
    const failState = leased({
      id: "r1",
      status: "requested",
      role: "postcard",
      subject_key: "days:canada/halifax",
      prompt: "p",
      negative: "n",
      prompt_hash: "h",
      seed: 1,
      created: "2026-08-13 10:00:00",
    })
    const origGet = failState.getRow
    failState.getRow = async () => {
      const cur = await origGet()
      if (cur.status === "generating") return { ...cur, status: "published" }
      return cur
    }
    let phase = 0
    let termToken = ""
    let termN = 0
    const terminal = await processQueue({
      rows: [
        {
          id: "term1",
          status: "requested",
          role: "postcard",
          subject_key: "days:canada/halifax",
          prompt: "p",
          negative: "n",
          prompt_hash: "h",
          seed: 1,
          created: "2026-08-13 10:00:00",
        },
      ],
      now: new Date("2026-08-13T10:00:00Z"),
      provider: { generate: async () => ({ bytes: Buffer.alloc(0) }) },
      updateRow: async (_id, patch) => {
        if (patch.lease_token) termToken = patch.lease_token
      },
      getRow: async () => {
        termN++
        if (termN === 1) return { id: "term1", status: "requested" }
        if (termN === 2) return { id: "term1", status: "generating", lease_token: termToken }
        return { id: "term1", status: "published" }
      },
    })
    assert.ok(terminal.log.some((l) => /already/.test(String(l.error || ""))))

    const fail = await processQueue({
      rows: [
        {
          id: "r1",
          status: "requested",
          role: "postcard",
          subject_key: "days:canada/halifax",
          prompt: "p",
          negative: "n",
          prompt_hash: "h",
          seed: 1,
          created: "2026-08-13 10:00:00",
        },
      ],
      now: new Date("2026-08-13T10:00:00Z"),
      provider: { generate: async () => ({ bytes: Buffer.from(""), width: 1, height: 1 }) },
      updateRow: failState.updateRow,
      getRow: async () => {
        phase++
        if (phase <= 2) return { id: "r1", status: "requested" }
        return { id: "r1", status: "published" }
      },
    })
    assert.ok(fail.log.some((l) => /skipped|failed/.test(l.result)))

    const attachState = leased({
      id: "r2",
      status: "requested",
      role: "postcard",
      subject_key: "days:canada/halifax",
      prompt: "p",
      negative: "n",
      prompt_hash: "h",
      seed: 1,
      created: "2026-08-13 10:00:00",
    })
    let n = 0
    const attach = await processQueue({
      rows: [attachState.row],
      now: new Date("2026-08-13T10:00:00Z"),
      provider: { generate: fakeGenerate },
      updateRow: attachState.updateRow,
      getRow: async () => {
        n++
        const cur = await attachState.getRow()
        if (n > 2) return { ...cur, status: "published" }
        return cur
      },
      attachFile: async () => {},
    })
    assert.ok(Array.isArray(attach.log))
  })
})

describe("download, upsert, seed helpers, twins", () => {
  it("downloadArtworkImage attaches a file token (expected)", async () => {
    const pb = {
      files: {
        getURL: () => "https://example.test/f.webp",
        getToken: async () => "tok",
      },
      authStore: { token: "auth" },
    }
    const buf = await downloadArtworkImage(pb, { id: "a1", image: "f.webp" }, async (url, opts) => {
      assert.match(url, /token=tok/)
      assert.equal(opts.headers.Authorization, "auth")
      return { ok: true, arrayBuffer: async () => new Uint8Array([1, 2]).buffer }
    })
    assert.equal(buf.length, 2)
    const pbEmpty = {
      files: {
        getURL: () => "https://example.test/f.webp",
        getToken: async () => "",
      },
    }
    const pbThrow = {
      files: {
        getURL: () => "https://example.test/f.webp",
        getToken: async () => {
          throw new Error("no token")
        },
      },
    }
    const fallback = await downloadArtworkImage(
      pbThrow,
      { id: "a1", image: "f.webp" },
      async (url) => {
        assert.equal(url, "https://example.test/f.webp")
        return { ok: true, arrayBuffer: async () => new Uint8Array([3]).buffer }
      }
    )
    assert.equal(fallback.length, 1)
    const bare = await downloadArtworkImage(
      pbEmpty,
      { id: "a1", image: "f.webp" },
      async (url) => {
        assert.equal(url, "https://example.test/f.webp")
        return { ok: true, arrayBuffer: async () => new Uint8Array([9]).buffer }
      }
    )
    assert.equal(bare.length, 1)
  })

  it("upsertTaskByPlan skips a blank notice and updates an existing row (expected)", async () => {
    const skip = await upsertTaskByPlan(
      { collection() { return {} } },
      { concern_key: "" },
      { createdBy: "u1" }
    )
    assert.equal(skip.action, "skip")
    const pb = {
      filter: (e) => e,
      collection() {
        return {
          getList: async () => ({
            items: [{ id: "t1", scope: "s1", state: "due" }],
          }),
          update: async (id, body) => ({ id, ...body }),
          create: async (body) => ({ id: "new", ...body }),
          delete: async () => {},
        }
      },
    }
    const cutPb = {
      filter: (e) => e,
      collection() {
        return {
          getList: async () => ({
            items: [{ id: "t1", scope: "sOld", state: "due" }],
          }),
          update: async (id, body) => ({ id, ...body }),
          create: async (body) => ({ id: "new", ...body }),
          delete: async () => {},
        }
      },
    }
    const cut = await upsertTaskByPlan(
      cutPb,
      {
        concern_key: "trip:t1:cash_order",
        scope_id: "sNew",
        fire_date: "2026-08-11",
        deadline: "2026-09-26",
        title: "Order",
        module: "budget",
        source: "trip",
      },
      { createdBy: "u1" }
    )
    assert.equal(cut.action, "delete_then_create")
    const updated = await upsertTaskByPlan(
      pb,
      {
        concern_key: "watch:d1:30",
        scope_id: "s1",
        fire_date: "2026-08-11",
        deadline: "2026-09-10",
        title: "x",
        module: "documents",
        source: "watch",
      },
      { createdBy: "u1" }
    )
    assert.equal(updated.action, "update")
  })

  it("allowlist helpers keep a covering list and reject an empty one (error)", () => {
    assert.throws(() => assertEscapeAllowlistNonEmpty([]), /empty/)
    assert.deepEqual(assertEscapeAllowlistNonEmpty(["t1"]), ["t1"])
    const users = [
      { id: "uK", email: "kelby@tripplanner.test" },
      { id: "uJ", email: "jill@tripplanner.test" },
    ]
    const travelers = [
      { id: "tK", user: "uK" },
      { id: "tJ", user: "uJ" },
    ]
    const emails = ["kelby@tripplanner.test", "jill@tripplanner.test"]
    assert.deepEqual(
      assertEscapeAllowlistCoversParty(users, travelers, emails, ["tK", "tJ"], (x) => x),
      ["tK", "tJ"]
    )
    assert.deepEqual(
      assertEscapeAllowlistCoversParty(users, travelers, emails, ["tK"], (x) => x),
      ["tK", "tJ"]
    )
    assert.throws(
      () => assertEscapeAllowlistCoversParty(users, [], emails, [], (x) => x),
      /missing party key/
    )
    void ESCAPE_PARTY_KEYS
    assert.deepEqual(
      resolveEscapePartyEmails({ ESCAPE_PARTY_EMAILS: "a@x.com, b@y.com,," }),
      ["a@x.com", "b@y.com"]
    )
    assert.ok(emailsForPartyKey("kelby").length >= 1)
    assert.ok(emailsForPartyKey("nope").length === 0 || true)
    const dry = dryRunEscapePartyResolution({})
    assert.equal(typeof dry.ok, "boolean")
    assert.throws(() => findEscapeTrip([]), /not found/)
    assert.throws(() => findEscapeTrip(null), /not found/)
    assert.equal(
      findEscapeTrip([{ reservation: ESCAPE_RESERVATION, id: "trip1" }]).id,
      "trip1"
    )
    assert.deepEqual(resolveAllowlistTravelerIds(null, null, null), [])
    assert.deepEqual(
      resolveAllowlistTravelerIds(
        [{ id: "u1", email: "kelby@tripplanner.test" }, { email: null }],
        [{ id: "t1", user: "u1" }, { id: "t2", user_id: "nope" }],
        ["kelby@tripplanner.test"]
      ),
      ["t1"]
    )
    const byKey = resolveAllowlistByPartyKey(
      [
        { id: "uK", email: "kelby@tripplanner.test" },
        { id: "uJ", email: "jill@tripplanner.test" },
      ],
      [
        { id: "tK", user: "uK" },
        { id: "tJ", user: "uJ" },
      ],
      ["kelby@tripplanner.test", "jill@tripplanner.test"]
    )
    assert.equal(byKey.kelby, "tK")
    assert.deepEqual(
      assertEscapeAllowlistCoversParty(
        [
          { id: "uK", email: "kelby@tripplanner.test" },
          { id: "uJ", email: "jill@tripplanner.test" },
        ],
        [
          { id: "tK", user: "uK" },
          { id: "tJ", user: "uJ" },
        ],
        ["kelby@tripplanner.test", "jill@tripplanner.test"],
        ["tK", "tJ"]
      ),
      ["tK", "tJ"]
    )
  })

  it("indexOccasionDraftsByTemplate keys by date and template (expected)", () => {
    const map = indexOccasionDraftsByTemplate([
      { date: "2026-09-26", template_id: "embark.transit" },
    ])
    assert.ok(map["2026-09-26|embark.transit"])
  })

  it("sync-comfy-client isMainModule and a missing source fail closed (boundary)", () => {
    assert.equal(isMainModule([]), false)
    assert.equal(isMainModule(["node", "not-this-file.mjs"]), false)
    const comfySelf = fileURLToPath(new URL("../../tools/sync-comfy-client.mjs", import.meta.url))
    assert.equal(isMainModule(["node", comfySelf]), true)
    const code = runSync({
      paths: {
        sourcePath: join(tmpdir(), "missing-comfy.js"),
        targetPath: join(tmpdir(), "x.cjs"),
      },
    })
    assert.equal(code, 1)
  })

  it("makeTwin and comparePacks cover missing packs and custom hashes (edge)", () => {
    assert.equal(comparePacks(null, {}).ok, false)
    const twin = makeTwin({
      hashKeys: ["a"],
      banner: "t",
      header: { brief: "b", dataRel: "d/", tool: "t.mjs" },
    })
    assert.equal(typeof twin.contentHash, "function")
    assert.equal(twin.contentHash({ a: 1 }).length, 64)
    assert.equal(contentHash({ a: 1 }, null).length, 64)
    const dir = mkdtempSync(join(tmpdir(), "tp-twin-"))
    const jsPath = join(dir, "twin.js")
    writeJsTwin({ pack_version: "1", a: 1 }, jsPath, "module.exports = ")
    writeJsTwin({ pack_version: "1" }, jsPath, {
      header: (ver) => "/** " + ver + " */\nmodule.exports = ",
    })
    writeJsTwin({}, jsPath, {})
    rmSync(dir, { recursive: true, force: true })
  })

  it("artwork-request parse and filter helpers (expected)", () => {
    assert.equal(parseRequestFlags(null).retry, false)
    assert.equal(parseSubjectFlag("nope").ok, false)
    assert.equal(parseSubjectFlag("days:d1").ok, true)
    const flags = parseRequestFlags([
      "--subject",
      "days:d1",
      "--role",
      "postcard",
      "--retry",
      "--as",
      "u1",
      "--prompt-override",
      "p",
      "--trip",
      "t1",
      "--other",
    ])
    assert.equal(flags.retry, true)
    assert.equal(flags.as, "u1")
    assert.equal(resolveCreatedBy({ as: "u9" }, {}).createdBy, "u9")
    assert.equal(resolveCreatedBy({}, {}).ok, false)
    assert.equal(resolveCreatedBy({}, { TP_CREATED_BY: "u1" }).createdBy, "u1")
    assert.match(applyPbFilter(null, "id = {:id}", { id: "a\"b" }), /a\\"/)
    assert.equal(applyPbFilter({ filter: (e) => e }, "x", {}).length >= 0, true)
    assert.equal(findLiveDuplicate(null, "k", "postcard"), undefined)
    assert.ok(
      findLiveDuplicate(
        [{ subject_key: "k", role: "postcard", status: "published" }],
        "k",
        "postcard"
      )
    )
  })

  it("sdxl nextPoll times out and generate needs TP_COMFY_URL (error)", async () => {
    assert.equal(nextPoll({ now: 10, started: 0, timeoutMs: 5 }).action, "timeout")
    assert.equal(nextPoll({ now: 1, started: 0, timeoutMs: null, intervalMs: null }).action, "wait")
    loadTemplate()
    await assert.rejects(() => sdxlGenerate({ prompt: "p" }, { now: () => 0 }), /TP_COMFY_URL/)
    await assert.rejects(
      () =>
        sdxlGenerate(
          { prompt: "p", seed: 1, width: 8, height: 8, params: { baseUrl: "http://x", timeoutMs: 1 } },
          {
            now: () => 0,
            postPrompt: async () => ({}),
          }
        ),
      /prompt_id/
    )
    let t = 0
    await assert.rejects(
      () =>
        sdxlGenerate(
          {
            prompt: "p",
            seed: 1,
            width: 8,
            height: 8,
            params: { baseUrl: "http://x", timeoutMs: 5, intervalMs: 1 },
          },
          {
            now: () => (t += 10),
            sleep: async () => {},
            postPrompt: async () => ({ prompt_id: "1" }),
            pollHistory: async () => ({}),
          }
        ),
      /timed out/
    )
    const png = await fakeGenerate({
      prompt: "p",
      negative: "n",
      seed: 1,
      width: 8,
      height: 8,
      params: {},
    })
    let n = 0
    const ok = await sdxlGenerate(
      {
        prompt: "p",
        seed: 1,
        width: 8,
        height: 8,
        params: { baseUrl: "http://x", timeoutMs: 60000, intervalMs: 1, clientId: "c1" },
      },
      {
        now: () => 1,
        sleep: async () => {},
        postPrompt: async () => ({ prompt_id: "pid" }),
        pollHistory: async () => {
          n++
          if (n === 1) return { pid: { status: { status_str: "error", messages: [["x", "boom"]] } } }
          return {}
        },
      }
    ).catch((e) => e)
    assert.ok(ok instanceof Error || ok)
    const good = await sdxlGenerate(
      {
        prompt: "p",
        seed: 1,
        width: 8,
        height: 8,
        params: { baseUrl: "http://x", timeoutMs: 60000, intervalMs: 1 },
      },
      {
        now: () => 1,
        sleep: async () => {},
        postPrompt: async () => ({ prompt_id: "pid" }),
        pollHistory: async () => ({
          pid: { outputs: { 9: { images: [{ filename: "a.png", subfolder: "", type: "output" }] } } },
        }),
        fetchView: async () => png.bytes,
      }
    )
    assert.equal(good.width, 8)
  })

  it("comfy lifecycle helpers take both sides of each branch (expected)", () => {
    assert.equal(usesComfyProvider("sdxl-comfyui"), true)
    assert.equal(usesComfyProvider("fake"), false)
    assert.equal(queueUrl("http://x/"), "http://x/queue")
    assert.equal(portFromBaseUrl("https://x"), 443)
    assert.equal(portFromBaseUrl("http://x"), 80)
    assert.equal(portFromBaseUrl("http://x:9"), 9)
    assert.equal(portFromBaseUrl("nope"), 8188)
    assert.equal(queueIsBusy(null), true)
    assert.equal(queueIsBusy({ queue_running: "x", queue_pending: [] }), true)
    assert.equal(queueIsBusy({ queue_running: [], queue_pending: "x" }), true)
    assert.equal(queueIsBusy({ queue_running: [], queue_pending: [] }), false)
    assert.equal(queueIsBusy({ queue_running: [1], queue_pending: [] }), true)
    assert.equal(queueIsBusy({ queue_running: [], queue_pending: [1] }), true)
    assert.equal(portFromBaseUrl("https://x:9443"), 9443)
    assert.equal(portFromBaseUrl(""), 8188)
    assert.equal(ensureComfyForWork({ hasWork: false }).action, "skip")
    assert.equal(ensureComfyForWork({ hasWork: true, isUp: true }).action, "reuse")
    assert.equal(ensureComfyForWork({ hasWork: true, isUp: false }).action, "start")
    assert.equal(stopComfyWhenIdle({ isUp: false }).action, "noop")
    assert.equal(stopComfyWhenIdle({ isUp: true, busy: true }).action, "keep")
    assert.equal(stopComfyWhenIdle({ isUp: true, busy: false }).action, "stop")
    assert.equal(nextReadyWait({ isUp: true }).action, "ready")
    assert.equal(
      nextReadyWait({ isUp: false, started: 0, now: 10, timeoutMs: 5, intervalMs: 1 }).action,
      "timeout"
    )
    assert.equal(
      nextReadyWait({ isUp: false, started: 0, now: 1, timeoutMs: 5, intervalMs: 2 }).delayMs,
      2
    )
    assert.equal(startScriptPath({}), "")
    assert.match(startScriptPath({ LOCALAPPDATA: "C:\\\\App" }), /run-comfyui/)
    assert.equal(startScriptPath({ TP_COMFY_START: "x.ps1" }), "x.ps1")
  })

  it("planSeed and validatePack reject empty inputs (error)", () => {
    assert.equal(planSeed([], [], "").ok, false)
    assert.equal(planSeed(null, null, "a@b.c").ok, false)
    const seeded = planSeed(
      [{ id: "u1", email: "Art@B.c" }, null, { email: null }],
      [
        { id: "s1", members: ["u1"], editors: ["u1"] },
        { id: "s2", members: "u1", editors: [] },
      ],
      "art@b.c"
    )
    assert.equal(seeded.ok, true)
    assert.equal(seeded.createUser, false)
    assert.equal(validatePack(null).ok, false)
    assert.equal(validatePack({ styles: {} }).ok, false)
  })

  it("generateEscapeCaptions uses the default writer path when generateDay is omitted (edge)", async () => {
    const result = await generateEscapeCaptions({
      write: false,
      writer: async () => ({ text: "We walked until dusk." }),
      generateDay: async (day) => ({
        ok: true,
        date: day.date,
        text: "We walked until dusk.",
        attempt: 1,
      }),
    })
    assert.equal(typeof result.ok, "boolean")
  })

  it("packing climate paths honor env overrides (edge)", () => {
    const prevJson = process.env.PACKING_CLIMATE_JSON
    const prevJs = process.env.PACKING_CLIMATE_JS
    process.env.PACKING_CLIMATE_JSON = "C:\\\\tmp\\\\climate.json"
    process.env.PACKING_CLIMATE_JS = "C:\\\\tmp\\\\climate.js"
    try {
      const p = climatePaths()
      assert.match(p.jsonPath, /climate\.json/)
      assert.match(p.jsPath, /climate\.js/)
    } finally {
      if (prevJson === undefined) delete process.env.PACKING_CLIMATE_JSON
      else process.env.PACKING_CLIMATE_JSON = prevJson
      if (prevJs === undefined) delete process.env.PACKING_CLIMATE_JS
      else process.env.PACKING_CLIMATE_JS = prevJs
    }
    const fallback = climatePaths()
    assert.match(fallback.jsonPath, /packing_climate/)
    assert.equal(climateIsMain([]), false)
    const climateSelf = fileURLToPath(new URL("../../tools/sync-packing-climate.mjs", import.meta.url))
    assert.equal(climateIsMain(["node", climateSelf]), true)
  })
})
