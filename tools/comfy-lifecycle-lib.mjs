/**
 * ComfyUI lifetime policy. Pure. The worker starts a listener only when
 * TripPlanner has claimable work. It stops that listener only when this
 * pass started it and no claimable rows remain. A foreign listener on
 * the same port is left alone.
 */

export function usesComfyProvider(id) {
  return id === "sdxl-comfyui" || id === "flux-comfyui"
}

export function queueUrl(base) {
  const b = String(base || "").trim().replace(/\/+$/, "")
  return b + "/queue"
}

export function portFromBaseUrl(url) {
  try {
    const u = new URL(String(url || ""))
    if (u.port) return Number(u.port)
    if (u.protocol === "https:") return 443
    if (u.protocol === "http:") return 80
  } catch (_err) {
    /* default below */
  }
  return 8188
}

export function queueIsBusy(snapshot) {
  if (!snapshot || typeof snapshot !== "object") return true
  const running = snapshot.queue_running
  const pending = snapshot.queue_pending
  if (!Array.isArray(running) || !Array.isArray(pending)) return true
  return running.length > 0 || pending.length > 0
}

export function ensureComfyForWork(opts) {
  const o = opts || {}
  if (!o.hasWork) return { action: "skip" }
  if (o.isUp) return { action: "reuse" }
  return { action: "start" }
}

export function stopComfyWhenIdle(opts) {
  const o = opts || {}
  if (!o.isUp) return { action: "noop" }
  if (o.busy) return { action: "keep" }
  if (!o.startedByUs) return { action: "keep" }
  if (o.hasMoreWork !== false) return { action: "keep" }
  return { action: "stop" }
}

export function nextReadyWait(opts) {
  const o = opts || {}
  if (o.isUp) return { action: "ready" }
  const started = Number(o.started)
  const now = Number(o.now)
  const timeoutMs = Number(o.timeoutMs)
  const intervalMs = Number(o.intervalMs)
  if (now - started >= timeoutMs) {
    return { action: "timeout", error: "comfy did not become ready" }
  }
  return { action: "wait", delayMs: intervalMs }
}

export function startScriptPath(env) {
  const e = env || {}
  if (e.TP_COMFY_START) return e.TP_COMFY_START
  const local = e.LOCALAPPDATA || ""
  if (!local) return ""
  return local.replace(/[\\/]+$/, "") + "\\TripPlanner\\run-comfyui.ps1"
}
