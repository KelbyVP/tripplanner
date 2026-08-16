/**
 * ComfyUI process lifetime. Start only when TripPlanner has claimable
 * work. Stop only when this pass started the listener and no claimable
 * rows remain. A foreign listener stays up.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  usesComfyProvider,
  queueIsBusy,
  queueUrl,
  portFromBaseUrl,
  ensureComfyForWork,
  stopComfyWhenIdle,
  nextReadyWait,
  startScriptPath,
} from "../../tools/comfy-lifecycle-lib.mjs"
import {
  shouldWakeWorker,
  wakeArtworkWorker,
  artworkWorkerRunnerPath,
} from "../../tools/artwork-request-lib.mjs"

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..")

describe("usesComfyProvider", () => {
  it("is true for the Comfy providers (expected)", () => {
    assert.equal(usesComfyProvider("sdxl-comfyui"), true)
    assert.equal(usesComfyProvider("flux-comfyui"), true)
  })

  it("is false for fake and empty (edge)", () => {
    assert.equal(usesComfyProvider("fake"), false)
    assert.equal(usesComfyProvider(""), false)
    assert.equal(usesComfyProvider(null), false)
  })
})

describe("queueIsBusy", () => {
  it("is false when both lists are empty (expected)", () => {
    assert.equal(queueIsBusy({ queue_running: [], queue_pending: [] }), false)
  })

  it("is true when a job is running or pending (expected)", () => {
    assert.equal(queueIsBusy({ queue_running: [["p1"]], queue_pending: [] }), true)
    assert.equal(queueIsBusy({ queue_running: [], queue_pending: [["p2"]] }), true)
  })

  it("is true when the snapshot is missing or malformed (error)", () => {
    assert.equal(queueIsBusy(null), true)
    assert.equal(queueIsBusy({}), true)
    assert.equal(queueIsBusy({ queue_running: "no", queue_pending: [] }), true)
  })
})

describe("queueUrl and portFromBaseUrl", () => {
  it("builds /queue and reads the port (expected)", () => {
    assert.equal(queueUrl("http://127.0.0.1:8188"), "http://127.0.0.1:8188/queue")
    assert.equal(queueUrl("http://127.0.0.1:8188/"), "http://127.0.0.1:8188/queue")
    assert.equal(portFromBaseUrl("http://127.0.0.1:8188"), 8188)
  })

  it("defaults the port and rejects an empty base (edge)", () => {
    assert.equal(portFromBaseUrl("http://127.0.0.1"), 80)
    assert.equal(portFromBaseUrl("https://host"), 443)
    assert.equal(portFromBaseUrl("not a url"), 8188)
    assert.equal(queueUrl(""), "/queue")
  })
})

describe("ensureComfyForWork", () => {
  it("skips start when there is no work (expected)", () => {
    assert.deepEqual(ensureComfyForWork({ hasWork: false, isUp: false }), {
      action: "skip",
    })
    assert.deepEqual(ensureComfyForWork({ hasWork: false, isUp: true }), {
      action: "skip",
    })
  })

  it("reuses a listener that is already up (expected)", () => {
    assert.deepEqual(ensureComfyForWork({ hasWork: true, isUp: true }), {
      action: "reuse",
    })
  })

  it("starts when there is work and the listener is down (expected)", () => {
    assert.deepEqual(ensureComfyForWork({ hasWork: true, isUp: false }), {
      action: "start",
    })
  })
})

describe("stopComfyWhenIdle", () => {
  it("stops only when this pass started it and no claimable work remains (expected)", () => {
    assert.deepEqual(
      stopComfyWhenIdle({
        isUp: true,
        busy: false,
        startedByUs: true,
        hasMoreWork: false,
      }),
      { action: "stop" }
    )
  })

  it("keeps a busy listener (expected)", () => {
    assert.deepEqual(
      stopComfyWhenIdle({
        isUp: true,
        busy: true,
        startedByUs: true,
        hasMoreWork: false,
      }),
      { action: "keep" }
    )
  })

  it("keeps a foreign listener even when Comfy is idle (expected)", () => {
    assert.deepEqual(
      stopComfyWhenIdle({ isUp: true, busy: false, startedByUs: false }),
      { action: "keep" }
    )
  })

  it("keeps the listener when this pass started it and work remains (expected)", () => {
    assert.deepEqual(
      stopComfyWhenIdle({
        isUp: true,
        busy: false,
        startedByUs: true,
        hasMoreWork: true,
      }),
      { action: "keep" }
    )
  })

  it("keeps when startedByUs is omitted (fail closed)", () => {
    assert.deepEqual(stopComfyWhenIdle({ isUp: true, busy: false }), {
      action: "keep",
    })
  })

  it("keeps when hasMoreWork is omitted (fail closed)", () => {
    assert.deepEqual(
      stopComfyWhenIdle({ isUp: true, busy: false, startedByUs: true }),
      { action: "keep" }
    )
  })

  it("is a no-op when the listener is already down (edge)", () => {
    assert.deepEqual(stopComfyWhenIdle({ isUp: false, busy: false }), {
      action: "noop",
    })
    assert.deepEqual(stopComfyWhenIdle({ isUp: false, busy: true }), {
      action: "noop",
    })
  })
})

describe("nextReadyWait", () => {
  it("is ready when the probe succeeds (expected)", () => {
    assert.deepEqual(
      nextReadyWait({ isUp: true, started: 0, now: 10, timeoutMs: 100, intervalMs: 5 }),
      { action: "ready" }
    )
  })

  it("waits while the probe fails inside the timeout (expected)", () => {
    assert.deepEqual(
      nextReadyWait({
        isUp: false,
        started: 0,
        now: 10,
        timeoutMs: 100,
        intervalMs: 5,
      }),
      { action: "wait", delayMs: 5 }
    )
  })

  it("times out and fails closed (error)", () => {
    const got = nextReadyWait({
      isUp: false,
      started: 0,
      now: 100,
      timeoutMs: 100,
      intervalMs: 5,
    })
    assert.equal(got.action, "timeout")
    assert.match(got.error, /comfy did not become ready/)
  })
})

describe("startScriptPath", () => {
  it("prefers TP_COMFY_START (expected)", () => {
    assert.equal(
      startScriptPath({ TP_COMFY_START: "D:\\x\\run.ps1", LOCALAPPDATA: "C:\\a" }),
      "D:\\x\\run.ps1"
    )
  })

  it("falls back to LocalAppData TripPlanner script (edge)", () => {
    assert.equal(
      startScriptPath({ LOCALAPPDATA: "C:\\Users\\kelby\\AppData\\Local" }),
      "C:\\Users\\kelby\\AppData\\Local\\TripPlanner\\run-comfyui.ps1"
    )
    assert.equal(startScriptPath({}), "")
  })
})

describe("artwork-worker wires the lifecycle", () => {
  it("calls ensure and stop around processQueue (source)", () => {
    const src = readFileSync(join(root, "tools", "artwork-worker.mjs"), "utf8")
    const ensureAt = src.indexOf("runEnsure(")
    const queueAt = src.indexOf("processQueue(")
    const stopAt = src.indexOf("runStopWhenIdle(")
    assert.ok(ensureAt > 0, "runEnsure missing")
    assert.ok(queueAt > ensureAt, "processQueue must follow runEnsure")
    assert.ok(stopAt > queueAt, "runStopWhenIdle must follow processQueue")
    assert.match(src, /finally/)
  })

  it("stores startedByUs from the ensure action (source)", () => {
    const src = readFileSync(join(root, "tools", "artwork-worker.mjs"), "utf8")
    assert.match(src, /const decision = await runEnsure\(/)
    assert.match(src, /startedByUs\s*=\s*\(?decision\.action\s*===\s*["']start["']\)?/)
    assert.doesNotMatch(src, /KEEP_RESIDENT/)
  })

  it("passes startedByUs and remaining claimable work into stop (source)", () => {
    const src = readFileSync(join(root, "tools", "artwork-worker.mjs"), "utf8")
    const firstClaim = src.indexOf("claimableFilter(")
    const queueAt = src.indexOf("processQueue(")
    const secondClaim = src.indexOf("claimableFilter(", firstClaim + 1)
    const stopAt = src.indexOf("runStopWhenIdle(")
    assert.ok(firstClaim > 0, "initial claimableFilter missing")
    assert.ok(secondClaim > queueAt, "must re-read claimable rows after processQueue")
    assert.ok(stopAt > secondClaim, "runStopWhenIdle must follow the remaining-row read")
    assert.match(
      src,
      /runStopWhenIdle\(\s*\{[\s\S]*startedByUs[\s\S]*hasMoreWork[\s\S]*\}\s*\)/
    )
    assert.match(src, /hasMoreWork:\s*remaining\.length\s*>\s*0/)
  })
})

describe("comfy-lifecycle I/O returns the decision", () => {
  it("runEnsure returns the decision and runStopWhenIdle forwards ownership (source)", () => {
    const src = readFileSync(join(root, "tools", "comfy-lifecycle.mjs"), "utf8")
    assert.match(src, /return decision/)
    assert.match(
      src,
      /stopComfyWhenIdle\(\s*\{[\s\S]*startedByUs[\s\S]*hasMoreWork[\s\S]*\}\s*\)/
    )
    assert.doesNotMatch(src, /KEEP_RESIDENT/)
  })
})

describe("register-artwork-worker hides the task window", () => {
  it("uses WindowStyle Hidden and does not set KEEP_RESIDENT (source)", () => {
    const src = readFileSync(
      join(root, "tools", "register-artwork-worker.ps1"),
      "utf8"
    )
    assert.match(src, /WindowStyle Hidden/)
    assert.doesNotMatch(src, /KEEP_RESIDENT/)
  })

  it("registers AtStartup catch-up and no minute poll (source)", () => {
    const src = readFileSync(
      join(root, "tools", "register-artwork-worker.ps1"),
      "utf8"
    )
    assert.match(src, /AtStartup/)
    assert.match(src, /Start-ScheduledTask/)
    assert.match(src, /CurrentVersion\\Run/)
    assert.doesNotMatch(src, /RepetitionInterval/)
    assert.doesNotMatch(src, /-Minutes 1/)
    assert.doesNotMatch(src, /--interval-seconds/)
    assert.doesNotMatch(src, /KEEP_RESIDENT/)
  })
})

describe("artwork-request wakes one worker pass", () => {
  it("starts the registered task after a successful enqueue (source)", () => {
    const src = readFileSync(join(root, "tools", "artwork-request.mjs"), "utf8")
    assert.match(src, /shouldWakeWorker/)
    assert.match(src, /wakeArtworkWorker/)
    assert.match(src, /artworkWorkerRunnerPath/)
    assert.match(src, /-WindowStyle/)
    assert.match(src, /Hidden/)
    assert.match(src, /run-artwork-worker\.ps1|artworkWorkerRunnerPath/)
    assert.doesNotMatch(src, /--interval-seconds/)
  })

  it("artworkWorkerRunnerPath uses LocalAppData (expected)", () => {
    assert.equal(
      artworkWorkerRunnerPath({ LOCALAPPDATA: "C:\\Users\\kelby\\AppData\\Local" }),
      "C:\\Users\\kelby\\AppData\\Local\\TripPlanner\\run-artwork-worker.ps1"
    )
    assert.equal(artworkWorkerRunnerPath({}), "")
    assert.equal(artworkWorkerRunnerPath(null), "")
  })

  it("wakes only when enqueue created claimable rows (expected)", () => {
    assert.equal(shouldWakeWorker({ ok: true, row: { id: "a1" } }), true)
    assert.equal(shouldWakeWorker({ ok: true, rows: [{ id: "a1" }] }), true)
    assert.equal(shouldWakeWorker({ ok: true, created: 2, rows: [] }), true)
  })

  it("does not wake on skip, failure, or empty success (edge)", () => {
    assert.equal(shouldWakeWorker(null), false)
    assert.equal(shouldWakeWorker({ ok: false, row: { id: "a1" } }), false)
    assert.equal(shouldWakeWorker({ ok: true, rows: [] }), false)
    assert.equal(shouldWakeWorker({ ok: true, created: 0, skipped: 3 }), false)
    assert.equal(shouldWakeWorker({ ok: true }), false)
  })

  it("wakeArtworkWorker starts the registered task (expected)", () => {
    const names = []
    const woke = wakeArtworkWorker({
      startTask: (name) => {
        names.push(name)
      },
    })
    assert.deepEqual(woke, { ok: true, taskName: "TripPlannerArtworkWorker" })
    assert.deepEqual(names, ["TripPlannerArtworkWorker"])
  })

  it("wakeArtworkWorker fails closed without startTask (error)", () => {
    assert.deepEqual(wakeArtworkWorker(), {
      ok: false,
      error: "startTask required",
    })
    assert.deepEqual(wakeArtworkWorker({}), {
      ok: false,
      error: "startTask required",
    })
  })

  it("wakeArtworkWorker names the startTask failure (error)", () => {
    const woke = wakeArtworkWorker({
      taskName: "OtherTask",
      startTask: () => {
        throw new Error("schtasks failed")
      },
    })
    assert.equal(woke.ok, false)
    assert.match(woke.error, /schtasks failed/)
  })
})
