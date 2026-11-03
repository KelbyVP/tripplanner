/**
 * Event-driven asset generation (replaces the once-a-minute artwork and
 * caption worker tasks). Pure pieces only; asset-watch.mjs holds the I/O.
 *
 * The watcher holds one PocketBase realtime (SSE) stream subscribed to
 * `artworks/*` and `captions/*`. A create or update that leaves a row in
 * `requested` pokes that asset's trigger, and the trigger runs the existing
 * worker pass (the same runPass the old tasks ran). Nothing polls:
 *
 *   - a pass runs on start and on every (re)connect, to catch rows written
 *     while the stream was down;
 *   - a pass runs when an event says a row needs work;
 *   - a one-shot wake is armed at the earliest lease_expires of a row left in
 *     `generating` (a crashed pass), because a lease running out writes no
 *     event. That is a deadline, not an interval.
 *
 * No hard time limits: a pass is never cut off, a reconnect is retried
 * forever (the delay between tries grows to a cap; the tries do not stop).
 */

export const TOPICS = Object.freeze({ artworks: "artworks/*", captions: "captions/*" })

/** Incremental text/event-stream parser. feed(text) calls onEvent per event. */
export function createSseParser(onEvent) {
  let buf = ""
  return {
    feed(text) {
      buf += String(text).replace(/\r\n?/g, "\n")
      let cut
      while ((cut = buf.indexOf("\n\n")) >= 0) {
        const block = buf.slice(0, cut)
        buf = buf.slice(cut + 2)
        const ev = { event: "message", data: "", id: "" }
        const data = []
        let any = false
        for (const line of block.split("\n")) {
          if (!line || line.startsWith(":")) continue
          const i = line.indexOf(":")
          const field = i < 0 ? line : line.slice(0, i)
          let value = i < 0 ? "" : line.slice(i + 1)
          if (value.startsWith(" ")) value = value.slice(1)
          if (field === "event") { ev.event = value; any = true }
          else if (field === "data") { data.push(value); any = true }
          else if (field === "id") { ev.id = value; any = true }
        }
        if (!any) continue
        ev.data = data.join("\n")
        onEvent(ev)
      }
    },
  }
}

/**
 * Which asset (if any) an SSE event asks to run. Returns "artworks",
 * "captions" or "". A row only needs work when it is `requested`; deletes and
 * rows the worker itself moved on (generating, review, approved, failed) do not.
 */
export function assetForEvent(ev) {
  if (!ev || !ev.event) return ""
  const asset = Object.keys(TOPICS).find((k) => TOPICS[k] === ev.event || ev.event === k)
  if (!asset) return ""
  let msg
  try { msg = JSON.parse(ev.data || "{}") } catch { return "" }
  if (!msg || (msg.action !== "create" && msg.action !== "update")) return ""
  const rec = msg.record || {}
  return rec.status === "requested" ? asset : ""
}

/**
 * A serialised, coalescing trigger. poke() runs `run` now, or once more after
 * the pass in flight, however many pokes arrive meanwhile. A pass that throws
 * is logged and does not stop later pokes.
 */
export function createTrigger({ run, log = () => {} }) {
  let running = null
  let again = false
  async function loop(reason) {
    let why = reason
    do {
      again = false
      try { await run(why) } catch (err) { log("pass failed: " + (err && err.message ? err.message : err)) }
      why = "queued"
    } while (again)
    running = null
  }
  return {
    poke(reason = "event") {
      if (running) { again = true; return running }
      running = loop(reason)
      return running
    },
    idle() { return running || Promise.resolve() },
  }
}

/**
 * Milliseconds until the earliest lease of a `generating` row runs out, or
 * null when nothing is leased. An already-expired lease wakes at once (0).
 */
export function nextLeaseWakeMs(rows, now = new Date()) {
  let best = null
  for (const r of rows || []) {
    if (!r || r.status !== "generating" || !r.lease_expires) continue
    const t = Date.parse(String(r.lease_expires).replace(" ", "T"))
    if (!Number.isFinite(t)) continue
    const ms = Math.max(0, t - now.getTime()) + 1000
    if (best === null || ms < best) best = ms
  }
  return best
}

/** Delay before reconnect try n (0-based): 1s, 2s, 4s ... capped at 60s. Tries never stop. */
export function reconnectDelayMs(attempt) {
  const n = Math.max(0, Math.floor(Number(attempt) || 0))
  return Math.min(60000, 1000 * 2 ** Math.min(n, 6))
}

/** Split "--a 1 --b" into argv; the watcher forwards these to each worker pass. */
export function splitArgs(s) {
  return String(s || "").trim().split(/\s+/).filter(Boolean)
}

export function parseWatchFlags(argv) {
  const flags = { artworkArgs: [], captionArgs: [], assets: ["artworks", "captions"] }
  const a = Array.isArray(argv) ? argv : []
  for (let i = 0; i < a.length; i++) {
    if (a[i] === "--artwork") flags.artworkArgs = splitArgs(a[++i])
    else if (a[i] === "--caption") flags.captionArgs = splitArgs(a[++i])
    else if (a[i] === "--only") flags.assets = splitArgs(a[++i]).filter((x) => x in TOPICS)
  }
  for (const f of ["artworkArgs", "captionArgs"]) {
    if (flags[f].includes("--interval-seconds")) {
      throw new Error("asset-watch: --interval-seconds is the old polling loop; the watcher is event-driven")
    }
  }
  return flags
}

/**
 * The watch loop. Every side effect is a seam:
 *   openStream({onEvent, onOpen}) -> Promise resolving when the stream ends
 *   runPass(asset, reason)        -> Promise<rows in generating | undefined>
 *   setTimer(fn, ms) / clearTimer(handle), sleep(ms), log(line)
 *   keepGoing()                   -> false only in tests
 */
export async function runWatch({ assets, openStream, runPass, setTimer, clearTimer, sleep, log = () => {}, keepGoing = () => true }) {
  const wakes = {}
  const triggers = {}
  for (const asset of assets) {
    triggers[asset] = createTrigger({
      log: (l) => log(asset + " " + l),
      run: async (reason) => {
        log(asset + " pass (" + reason + ")")
        const leased = await runPass(asset, reason)
        if (wakes[asset]) { clearTimer(wakes[asset]); wakes[asset] = null }
        const ms = nextLeaseWakeMs(leased)
        if (ms !== null) {
          log(asset + " lease wake in " + ms + " ms")
          wakes[asset] = setTimer(() => { wakes[asset] = null; triggers[asset].poke("lease") }, ms)
        }
      },
    })
  }
  let attempt = 0
  while (keepGoing()) {
    let opened = false
    try {
      await openStream({
        topics: assets.map((a) => TOPICS[a]),
        onOpen: () => {
          opened = true
          attempt = 0
          log("stream open")
          for (const a of assets) triggers[a].poke("connect")
        },
        onEvent: (ev) => {
          const a = assetForEvent(ev)
          if (a && triggers[a]) triggers[a].poke("event")
        },
      })
      log("stream ended")
    } catch (err) {
      log("stream error: " + (err && err.message ? err.message : err))
    }
    if (!keepGoing()) break
    const ms = reconnectDelayMs(opened ? 0 : attempt)
    attempt += 1
    await sleep(ms)
  }
  await Promise.all(assets.map((a) => triggers[a].idle()))
}
