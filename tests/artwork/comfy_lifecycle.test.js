/**
 * ComfyUI process lifetime. Stay up while the queue has work. Stop when idle.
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
  it("stops an idle listener this pass started (expected)", () => {
    assert.deepEqual(stopComfyWhenIdle({ isUp: true, busy: false }), {
      action: "stop",
    })
    assert.deepEqual(
      stopComfyWhenIdle({ isUp: true, busy: false, startedByUs: true }),
      { action: "stop" }
    )
  })

  it("keeps a busy listener (expected)", () => {
    assert.deepEqual(stopComfyWhenIdle({ isUp: true, busy: true }), {
      action: "keep",
    })
  })

  it("keeps a listener another owner started (edge)", () => {
    assert.deepEqual(
      stopComfyWhenIdle({ isUp: true, busy: false, startedByUs: false }),
      { action: "keep" }
    )
  })

  it("keeps a resident listener even when this pass started it (expected)", () => {
    assert.deepEqual(
      stopComfyWhenIdle({
        isUp: true,
        busy: false,
        startedByUs: true,
        keepResident: true,
      }),
      { action: "keep" }
    )
  })

  it("is a no-op when the listener is already down (error)", () => {
    assert.deepEqual(stopComfyWhenIdle({ isUp: false, busy: false }), {
      action: "noop",
    })
    assert.deepEqual(stopComfyWhenIdle({ isUp: false, busy: true }), {
      action: "noop",
    })
    assert.deepEqual(
      stopComfyWhenIdle({
        isUp: false,
        busy: false,
        startedByUs: true,
        keepResident: true,
      }),
      { action: "noop" }
    )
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
    assert.match(src, /startedByUs/)
    assert.match(src, /runStopWhenIdle\(\{\s*startedByUs\s*\}\)/)
  })
})
