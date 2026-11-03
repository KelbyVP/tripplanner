/**
 * The artwork and caption workers used to be two scheduled tasks that each
 * started a pass once a minute, queued work or not, in a visible console.
 * asset-watch replaces both with one long-lived, windowless task that runs a
 * pass only when PocketBase realtime says a row landed in `requested` (plus a
 * catch-up pass on every (re)connect and a one-shot wake at a crashed lease's
 * expiry). These tests pin that: no timer polling, no hard time limits, no
 * visible windows, and the same pass the old workers ran.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { spawnSync } from "node:child_process"
import { repoRoot } from "../support/repo-root.js"
import {
  TOPICS,
  createSseParser,
  assetForEvent,
  createTrigger,
  nextLeaseWakeMs,
  reconnectDelayMs,
  parseWatchFlags,
  runWatch,
} from "../../tools/asset-watch-lib.mjs"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")
const tick = () => new Promise((r) => setImmediate(r))
const ev = (topic, action, status) => ({
  event: topic,
  data: JSON.stringify({ action, record: { id: "r1", status } }),
})

describe("asset-watch: SSE parsing", () => {
  it("parses PB_CONNECT and record events split across chunks (expected)", () => {
    const got = []
    const p = createSseParser((e) => got.push(e))
    p.feed('id:abc\r\nevent:PB_CONNECT\r\ndata:{"clientId":"abc"}\r\n\r\nevent: artworks/*\ndata: {"act')
    p.feed('ion":"create"}\n\n: keepalive comment\n\n')
    assert.equal(got.length, 2)
    assert.equal(got[0].event, "PB_CONNECT")
    assert.equal(JSON.parse(got[0].data).clientId, "abc")
    assert.equal(got[1].event, "artworks/*")
    assert.equal(JSON.parse(got[1].data).action, "create")
  })
})

describe("asset-watch: which events run a pass", () => {
  it("a create or update to requested runs that asset (expected)", () => {
    assert.equal(assetForEvent(ev(TOPICS.artworks, "create", "requested")), "artworks")
    assert.equal(assetForEvent(ev(TOPICS.captions, "update", "requested")), "captions")
  })
  it("deletes, worker-owned statuses and other topics do not (edge)", () => {
    assert.equal(assetForEvent(ev(TOPICS.artworks, "delete", "requested")), "")
    for (const s of ["generating", "review", "approved", "failed", "published"]) {
      assert.equal(assetForEvent(ev(TOPICS.artworks, "update", s)), "", s)
    }
    assert.equal(assetForEvent(ev("days/*", "create", "requested")), "")
    assert.equal(assetForEvent({ event: TOPICS.artworks, data: "not json" }), "")
  })
})

describe("asset-watch: the trigger", () => {
  it("serialises passes and coalesces pokes during a pass into one more (expected)", async () => {
    let live = 0
    let maxLive = 0
    const reasons = []
    let release
    const t = createTrigger({
      run: async (why) => {
        reasons.push(why)
        live++
        maxLive = Math.max(maxLive, live)
        if (reasons.length === 1) await new Promise((r) => (release = r))
        live--
      },
    })
    t.poke("connect")
    t.poke("event")
    t.poke("event")
    t.poke("event")
    await tick()
    release()
    await t.idle()
    assert.deepEqual(reasons, ["connect", "queued"])
    assert.equal(maxLive, 1)
  })
  it("a pass that throws is logged and later pokes still run (edge)", async () => {
    const logs = []
    let n = 0
    const t = createTrigger({ run: async () => { n++; if (n === 1) throw new Error("boom") }, log: (l) => logs.push(l) })
    await t.poke()
    await t.poke()
    assert.equal(n, 2)
    assert.match(logs[0], /boom/)
  })
})

describe("asset-watch: no polling, no hard limits", () => {
  it("arms a one-shot wake at the earliest crashed lease, none when nothing is leased (expected)", () => {
    const now = new Date("2026-11-03T07:00:00Z")
    assert.equal(nextLeaseWakeMs([], now), null)
    assert.equal(nextLeaseWakeMs([{ status: "requested", lease_expires: "2026-11-03 07:05:00Z" }], now), null)
    assert.equal(
      nextLeaseWakeMs([
        { status: "generating", lease_expires: "2026-11-03 07:20:00.000Z" },
        { status: "generating", lease_expires: "2026-11-03 07:10:00.000Z" },
      ], now),
      600000 + 1000
    )
    assert.equal(nextLeaseWakeMs([{ status: "generating", lease_expires: "2026-11-03 06:00:00Z" }], now), 1000)
  })
  it("reconnect delay grows to a cap and never gives up (edge)", () => {
    assert.equal(reconnectDelayMs(0), 1000)
    assert.equal(reconnectDelayMs(3), 8000)
    assert.equal(reconnectDelayMs(50), 60000)
    assert.equal(reconnectDelayMs(1e9), 60000)
  })
  it("refuses the old --interval-seconds polling loop (edge)", () => {
    assert.throws(() => parseWatchFlags(["--artwork", "--interval-seconds 60"]), /event-driven/)
    const f = parseWatchFlags(["--artwork", "--max-images 20 --dry-run", "--caption", "--max-captions 20"])
    assert.deepEqual(f.artworkArgs, ["--max-images", "20", "--dry-run"])
    assert.deepEqual(f.captionArgs, ["--max-captions", "20"])
    assert.deepEqual(f.assets, ["artworks", "captions"])
  })
  it("no watcher source uses setInterval or forwards --interval-seconds (expected)", () => {
    for (const rel of ["host/tools/asset-watch.mjs", "host/tools/asset-watch-lib.mjs", "host/tools/register-asset-watch.ps1"]) {
      const src = read(rel)
      assert.doesNotMatch(src, /setInterval\s*\(/, rel)
      assert.doesNotMatch(src.replace(/\/\*[\s\S]*?\*\/|^\s*(\/\/|#).*$/gm, ""), /RepetitionInterval|"--interval-seconds"\s*,/, rel)
    }
  })
})

describe("asset-watch: the watch loop", () => {
  function harness({ streams, leased = {} }) {
    const passes = []
    const timers = []
    const sleeps = []
    let i = 0
    const opts = {
      assets: ["artworks", "captions"],
      runPass: async (asset, why) => { passes.push(asset + ":" + why); return leased[asset] || [] },
      setTimer: (fn, ms) => { const h = { fn, ms }; timers.push(h); return h },
      clearTimer: (h) => { h.cleared = true },
      sleep: async (ms) => { sleeps.push(ms) },
      keepGoing: () => i < streams.length,
      openStream: async (h) => { const s = streams[i++]; await s(h); await tick(); await tick() },
    }
    return { opts, passes, timers, sleeps }
  }

  it("catches up on connect, then runs only on events (expected)", async () => {
    const h = harness({
      streams: [async ({ onOpen, onEvent, topics }) => {
        assert.deepEqual(topics, ["artworks/*", "captions/*"])
        onOpen()
        await tick(); await tick()
        onEvent(ev("captions/*", "update", "approved"))
        onEvent(ev("artworks/*", "create", "requested"))
        await tick(); await tick()
      }],
    })
    await runWatch(h.opts)
    assert.deepEqual(h.passes.sort(), ["artworks:connect", "artworks:event", "captions:connect"])
    assert.equal(h.timers.length, 0, "nothing leased, so no timer at all")
  })

  it("reconnects after the stream drops and catches up again (edge)", async () => {
    const h = harness({
      streams: [
        async ({ onOpen }) => { onOpen() },
        async () => { throw new Error("ECONNREFUSED") },
        async ({ onOpen }) => { onOpen() },
      ],
    })
    await runWatch(h.opts)
    assert.equal(h.passes.filter((p) => p.endsWith(":connect")).length, 4)
    assert.deepEqual(h.sleeps, [1000, 2000])
  })

  it("a crashed lease arms one wake, which runs a pass (expected)", async () => {
    const soon = new Date(Date.now() + 5000).toISOString().replace("T", " ")
    const h = harness({
      streams: [async ({ onOpen }) => { onOpen() }],
      leased: { artworks: [{ status: "generating", lease_expires: soon }] },
    })
    h.opts.assets = ["artworks"]
    await runWatch(h.opts)
    assert.equal(h.timers.length, 1)
    assert.ok(h.timers[0].ms > 0 && h.timers[0].ms <= 6000, String(h.timers[0].ms))
    h.timers[0].fn()
    await tick(); await tick()
    assert.ok(h.passes.includes("artworks:lease"))
  })
})

describe("asset-watch: runs the old workers' pass", () => {
  it("both workers export runPass, and artwork's no longer exits the process from it (expected)", () => {
    const art = read("host/tools/artwork-worker.mjs")
    const cap = read("host/tools/caption-worker.mjs")
    assert.match(art, /export async function runPass\(flags, got, pb, opts = \{\}\)/)
    assert.match(cap, /export async function runPass\(/)
    const body = art.slice(art.indexOf("export async function runPass"), art.indexOf("runCli("))
    assert.doesNotMatch(body.replace(/opts\.fail \|\|[^\n]*\n[^\n]*\n[^\n]*\n/, ""), /process\.exit/)
    assert.doesNotMatch(body, /scopeForPass\(process\.argv/)
    const watch = read("host/tools/asset-watch.mjs")
    assert.match(watch, /runPass as runArtworkPass\s*\}\s*from "\.\/artwork-worker\.mjs"/)
    assert.match(watch, /runPass as runCaptionPass\s*\}\s*from "\.\/caption-worker\.mjs"/)
  })
})

describe("asset-watch: the task", () => {
  const shared = join(root, "host/tools/register-asset-worker.ps1")
  function printOnly(extra) {
    const r = spawnSync("powershell.exe", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", shared,
      "-TaskName", "TpWatchShapeTest", "-RunnerName", "run-x.ps1", "-PrintOnly", ...extra], { encoding: "utf8", windowsHide: true })
    assert.equal(r.status, 0, r.stdout + r.stderr)
    return JSON.parse(r.stdout.trim().split(/\r?\n/).pop())
  }
  it("the watch task starts at logon, never repeats, has no time limit and opens no window (expected)", { skip: process.platform !== "win32" }, () => {
    const s = printOnly(["-AtLogon"])
    assert.equal(s.triggerKind, "logon")
    assert.equal(s.repetitionInterval, "")
    assert.equal(s.executionTimeLimit, "PT0S")
    assert.match(s.execute, /\\System32\\conhost\.exe$/i)
    assert.match(s.arguments, /^--headless powershell\.exe .*-WindowStyle Hidden/)
  })
  it("the register wrapper uses -AtLogon and the old minute workers' arguments (expected)", () => {
    const src = read("host/tools/register-asset-watch.ps1")
    assert.match(src, /register-asset-worker\.ps1/)
    assert.match(src, /-TaskName "TripPlannerAssetWatch"/)
    assert.match(src, /-AtLogon/)
    assert.match(src, /host\\tools\\asset-watch\.mjs/)
    assert.match(src, /--max-images 20 --provider sdxl-comfyui --dry-run/)
    assert.match(src, /--max-captions 20 --provider ollama-local/)
  })
  it("the gate runs this file (expected)", () => {
    assert.match(read("tools/verify.ps1"), /"host\/tests\/tools\/asset_watch\.test\.js"/)
  })
})
