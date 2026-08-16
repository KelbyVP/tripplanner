/**
 * ComfyUI process I/O. Decisions live in comfy-lifecycle-lib.mjs.
 * Excluded from the gate coverage list: this file only fetches, spawns,
 * and stops a listener.
 */
import { spawn, spawnSync } from "node:child_process"
import { existsSync } from "node:fs"
import {
  queueUrl,
  portFromBaseUrl,
  queueIsBusy,
  ensureComfyForWork,
  stopComfyWhenIdle,
  nextReadyWait,
  startScriptPath,
} from "./comfy-lifecycle-lib.mjs"

const READY_TIMEOUT_MS = 120000
const READY_INTERVAL_MS = 500

function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms))
}

export async function probe(baseUrl) {
  const url = queueUrl(baseUrl)
  try {
    const res = await fetch(url, { method: "GET" })
    return Boolean(res && res.ok)
  } catch (_err) {
    return false
  }
}

export async function readQueue(baseUrl) {
  const url = queueUrl(baseUrl)
  try {
    const res = await fetch(url, { method: "GET" })
    if (!res || !res.ok) return null
    return await res.json()
  } catch (_err) {
    return null
  }
}

export function startDetached(env) {
  const script = startScriptPath(env || process.env)
  if (!script || !existsSync(script)) {
    throw new Error("TP_COMFY_START script is missing: " + script)
  }
  const child = spawn(
    "powershell.exe",
    ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File", script],
    { detached: true, stdio: "ignore", windowsHide: true }
  )
  child.unref()
  return child.pid
}

export function stopListener(port) {
  const n = Number(port)
  if (!Number.isFinite(n) || n <= 0) {
    throw new Error("comfy stop: bad port")
  }
  const ps =
    "$conns = Get-NetTCPConnection -LocalPort " +
    n +
    " -State Listen -ErrorAction SilentlyContinue; " +
    "foreach ($c in @($conns)) { " +
    "if ($c.OwningProcess -gt 4) { " +
    "Stop-Process -Id $c.OwningProcess -Force -ErrorAction SilentlyContinue } }"
  spawnSync(
    "powershell.exe",
    ["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", ps],
    { windowsHide: true }
  )
}

async function waitUntilReady(baseUrl) {
  const started = Date.now()
  for (;;) {
    const isUp = await probe(baseUrl)
    const step = nextReadyWait({
      isUp,
      started,
      now: Date.now(),
      timeoutMs: READY_TIMEOUT_MS,
      intervalMs: READY_INTERVAL_MS,
    })
    if (step.action === "ready") return
    if (step.action === "timeout") throw new Error(step.error)
    await sleep(step.delayMs)
  }
}

export async function runEnsure(opts) {
  const o = opts || {}
  const base = o.baseUrl || process.env.TP_COMFY_URL || "http://127.0.0.1:8188"
  const isUp = await probe(base)
  const decision = ensureComfyForWork({ hasWork: Boolean(o.hasWork), isUp })
  if (decision.action !== "start") return decision
  startDetached(o.env || process.env)
  await waitUntilReady(base)
  return decision
}

export async function runStopWhenIdle(opts) {
  const o = opts || {}
  const base = o.baseUrl || process.env.TP_COMFY_URL || "http://127.0.0.1:8188"
  const keepResident =
    o.keepResident === true ||
    String(process.env.TP_COMFY_KEEP_RESIDENT || "").trim() === "1"
  const isUp = await probe(base)
  if (!isUp) {
    return stopComfyWhenIdle({
      isUp: false,
      busy: false,
      keepResident,
      startedByUs: o.startedByUs,
    })
  }
  const snap = await readQueue(base)
  const busy = queueIsBusy(snap)
  const decision = stopComfyWhenIdle({
    isUp: true,
    busy,
    keepResident,
    startedByUs: o.startedByUs,
  })
  if (decision.action === "stop") stopListener(portFromBaseUrl(base))
  return decision
}
