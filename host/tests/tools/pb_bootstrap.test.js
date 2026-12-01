/**
 * One bootstrap, no baked host (TDD step 2.5, gap S5).
 *
 * WHY THIS EXISTS
 * ---------------
 * Six tools under `host/tools/` each held their own three-line connect block
 *
 *     const URL = process.env.TP_URL || "http://100.102.12.105:8091"
 *     const pb = new PocketBase(URL)
 *     await pb.collection("_superusers").authWithPassword(EMAIL, PASS)
 *
 * and that first line is a loaded gun. `node host/tools/seed-escape-timeline.mjs`
 * with `TP_URL` unset does not fail; it upserts the whole Escape timeline into
 * PRODUCTION. Every one of the six was a seed or a registration tool - all of
 * them write. That is exactly the accident CLAUDE.md agreement 5 says a control
 * has to prevent: not an attacker, a person on the wrong shell.
 *
 * The copies were also drift bait, the artwork/caption twinning defect one level
 * out: `deliver-notices.mjs` already required `TP_URL` while the other five
 * defaulted it, so the same missing variable meant two different things.
 *
 * So: `host/tools/lib/pb-connect.mjs` is the ONE place that constructs a
 * PocketBase client or authenticates one, it takes the URL from the environment
 * with no fallback, and this file fails the gate if a second copy appears or if
 * a tool bakes the production host back in.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync, statSync, existsSync } from "node:fs"
import { join, relative } from "node:path"
import { repoRoot } from "../support/repo-root.js"
import {
  adminEnv,
  workerEnv,
  connectAdmin,
  connectWorker,
  PRODUCTION_URL_MARKER,
} from "../../tools/lib/pb-connect.mjs"

const root = repoRoot()
const toolsDir = join(root, "host/tools")

/**
 * The one module allowed to build or authenticate a client. Anything else that
 * needs one imports from here.
 */
const CONNECT_ALLOW = ["host/tools/lib/pb-connect.mjs"]

/**
 * Files allowed to name the production host. `restore-rehearsal.mjs` names it
 * to REFUSE it - port 8091 is the one port a rehearsal may not bind - and to
 * probe it read-only. Naming it there is the guard, not a default.
 * `lib/pb-connect.mjs` declares the marker this sweep searches for, so it holds
 * the literal by definition; it never connects to it.
 */
// topology.json is the one home for the production host. It is not an mjs
// file, so no tool source is allowed to bake the address in.
const HOST_LITERAL_ALLOW = []

function mjsFiles(dir) {
  const out = []
  for (const entry of readdirSync(dir)) {
    const full = join(dir, entry)
    if (statSync(full).isDirectory()) {
      out.push(...mjsFiles(full))
      continue
    }
    if (entry.endsWith(".mjs")) out.push(full)
  }
  return out
}

function relPath(full) {
  return relative(root, full).split("\\").join("/")
}

/** Source with line and block comments stripped, so a mention is not a call. */
function code(text) {
  return text.replace(/\/\*[\s\S]*?\*\//g, "").replace(/(^|[^:])\/\/[^\n]*/g, "$1")
}

const files = mjsFiles(toolsDir).map((full) => ({
  rel: relPath(full),
  src: code(readFileSync(full, "utf8")),
}))

describe("pb-connect is the one bootstrap", () => {
  it("no other tool constructs a PocketBase client", () => {
    const offenders = files
      .filter((f) => !CONNECT_ALLOW.includes(f.rel))
      .filter((f) => /new\s+PocketBase\s*\(/.test(f.src))
      .map((f) => f.rel)
    assert.deepEqual(offenders, [], "construct through pb-connect.mjs instead")
  })

  it("no other tool authenticates a client", () => {
    const offenders = files
      .filter((f) => !CONNECT_ALLOW.includes(f.rel))
      .filter((f) => /\.authWithPassword\s*\(/.test(f.src))
      .map((f) => f.rel)
    assert.deepEqual(offenders, [], "authenticate through pb-connect.mjs instead")
  })

  it("the connect allowlist still names files that connect", () => {
    for (const rel of CONNECT_ALLOW) {
      assert.ok(existsSync(join(root, rel)), rel + " is allowlisted but absent")
      const src = code(readFileSync(join(root, rel), "utf8"))
      assert.ok(
        /new\s+PocketBase\s*\(/.test(src) && /\.authWithPassword\s*\(/.test(src),
        rel + " is allowlisted but no longer connects"
      )
    }
  })
})

describe("no baked production host", () => {
  it("no tool defaults its URL to production", () => {
    const offenders = files
      .filter((f) => !HOST_LITERAL_ALLOW.includes(f.rel))
      .filter((f) => f.src.includes(PRODUCTION_URL_MARKER))
      .map((f) => f.rel)
    assert.deepEqual(offenders, [], "read TP_URL, do not default it")
  })

  it("the host-literal allowlist still names files that hold the literal", () => {
    for (const rel of HOST_LITERAL_ALLOW) {
      assert.ok(existsSync(join(root, rel)), rel + " is allowlisted but absent")
      assert.ok(
        readFileSync(join(root, rel), "utf8").includes(PRODUCTION_URL_MARKER),
        rel + " is allowlisted but no longer names the production host"
      )
    }
  })

  it("the marker is the production host, not a stale string", () => {
    assert.equal(PRODUCTION_URL_MARKER, "100.102.12.105")
  })
})

describe("adminEnv", () => {
  it("refuses a missing TP_URL rather than choosing one", () => {
    const got = adminEnv({ TP_ADMIN_EMAIL: "a@b.c", TP_ADMIN_PASSWORD: "p" })
    assert.deepEqual(got, { ok: false, error: "TP_URL required" })
  })

  it("refuses missing credentials", () => {
    const got = adminEnv({ TP_URL: "http://127.0.0.1:18091" })
    assert.equal(got.ok, false)
    assert.match(got.error, /TP_ADMIN_EMAIL/)
  })

  it("returns the three values when all are present", () => {
    const got = adminEnv({
      TP_URL: "http://127.0.0.1:18091",
      TP_ADMIN_EMAIL: "a@b.c",
      TP_ADMIN_PASSWORD: "p",
    })
    assert.deepEqual(got, {
      ok: true,
      url: "http://127.0.0.1:18091",
      email: "a@b.c",
      password: "p",
    })
  })
})

describe("workerEnv", () => {
  it("refuses a missing TP_URL", () => {
    const got = workerEnv({ TP_WORKER_EMAIL: "w@b.c", TP_WORKER_PASSWORD: "p" })
    assert.deepEqual(got, { ok: false, error: "TP_URL required" })
  })

  it("refuses missing worker credentials", () => {
    const got = workerEnv({ TP_URL: "http://127.0.0.1:18091" })
    assert.equal(got.ok, false)
    assert.match(got.error, /TP_WORKER_EMAIL/)
  })

  it("returns the three values when all are present", () => {
    const got = workerEnv({
      TP_URL: "http://127.0.0.1:18091",
      TP_WORKER_EMAIL: "w@b.c",
      TP_WORKER_PASSWORD: "p",
    })
    assert.deepEqual(got, {
      ok: true,
      url: "http://127.0.0.1:18091",
      email: "w@b.c",
      password: "p",
    })
  })
})

function fakeCtor(calls) {
  return class {
    constructor(url) {
      calls.url = url
      this.collection = (name) => ({
        authWithPassword: async (email, password) => {
          calls.collection = name
          calls.email = email
          calls.password = password
        },
      })
    }
    autoCancellation(value) {
      calls.autoCancellation = value
    }
  }
}

describe("connectAdmin", () => {
  it("authenticates against _superusers with the environment values", async () => {
    const calls = {}
    const pb = await connectAdmin(
      {
        TP_URL: "http://127.0.0.1:18091",
        TP_ADMIN_EMAIL: "a@b.c",
        TP_ADMIN_PASSWORD: "p",
      },
      fakeCtor(calls)
    )
    assert.ok(pb)
    assert.deepEqual(calls, {
      url: "http://127.0.0.1:18091",
      autoCancellation: false,
      collection: "_superusers",
      email: "a@b.c",
      password: "p",
    })
  })

  it("throws TP_ENV rather than connecting when the environment is short", async () => {
    await assert.rejects(
      () => connectAdmin({}, fakeCtor({})),
      (err) => err.code === "TP_ENV" && /TP_URL required/.test(err.message)
    )
  })
})

describe("connectWorker", () => {
  it("authenticates against users with the worker values", async () => {
    const calls = {}
    await connectWorker(
      {
        TP_URL: "http://127.0.0.1:18091",
        TP_WORKER_EMAIL: "w@b.c",
        TP_WORKER_PASSWORD: "p",
      },
      fakeCtor(calls)
    )
    assert.equal(calls.collection, "users")
    assert.equal(calls.email, "w@b.c")
  })

  it("throws TP_ENV when the worker credentials are missing", async () => {
    await assert.rejects(
      () => connectWorker({ TP_URL: "http://127.0.0.1:18091" }, fakeCtor({})),
      (err) => err.code === "TP_ENV" && /TP_WORKER_EMAIL/.test(err.message)
    )
  })
})
