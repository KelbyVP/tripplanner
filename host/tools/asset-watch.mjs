/**
 * Event-driven asset watcher. Runs on dad2023 as one long-lived, windowless
 * task (TripPlannerAssetWatch, registered by register-asset-watch.ps1). It
 * replaces TripPlannerArtworkWorker and TripPlannerCaptionWorker, which each
 * started a pass once a minute whether or not anything was queued.
 *
 *   node host/tools/asset-watch.mjs \
 *     --artwork "--max-images 20 --provider sdxl-comfyui --dry-run" \
 *     --caption "--max-captions 20 --provider ollama-local"
 *
 * It subscribes to PocketBase realtime for `artworks` and `captions` as the
 * worker user and runs the SAME pass the old workers ran (runPass from
 * artwork-worker.mjs / caption-worker.mjs) when a row lands in `requested`.
 * See asset-watch-lib.mjs for the rules (no polling, no hard time limits).
 */
import { connectWorker, runCli } from "./artwork-cli-bootstrap.mjs"
import { parseWatchFlags, runWatch, createSseParser } from "./asset-watch-lib.mjs"
import { parseWorkerFlags } from "./artwork-worker-lib.mjs"
import { parseCaptionWorkerFlags } from "./caption-worker-lib.mjs"
import { getProvider as getArtworkProvider } from "./artwork-providers/index.mjs"
import { getProvider as getCaptionProvider } from "./caption-providers/index.mjs"
import { runPass as runArtworkPass } from "./artwork-worker.mjs"
import { runPass as runCaptionPass } from "./caption-worker.mjs"

function stamp(line) {
  console.log(new Date().toISOString() + " asset-watch " + line)
}

function plans(flags) {
  const art = parseWorkerFlags(flags.artworkArgs)
  const cap = parseCaptionWorkerFlags(flags.captionArgs)
  const a = getArtworkProvider(art.providerId)
  const c = getCaptionProvider(cap.providerId)
  if (!a.ok) throw new Error("artwork provider: " + a.error)
  if (!c.ok) throw new Error("caption provider: " + c.error)
  return {
    artworks: { flags: art, got: a, argv: flags.artworkArgs, run: runArtworkPass },
    captions: { flags: cap, got: c, argv: flags.captionArgs, run: runCaptionPass },
  }
}

async function main() {
  const flags = parseWatchFlags(process.argv.slice(2))
  const plan = plans(flags)
  let pb = null

  async function openStream({ topics, onOpen, onEvent }) {
    // A fresh login per connection, so a long-lived watcher never streams on
    // an expired token.
    pb = await connectWorker()
    const base = String(pb.baseURL || pb.baseUrl).replace(/\/+$/, "")
    const ctl = new AbortController()
    const res = await fetch(base + "/api/realtime", {
      headers: { Accept: "text/event-stream" },
      signal: ctl.signal,
    })
    if (!res.ok || !res.body) throw new Error("realtime HTTP " + res.status)
    let subscribing = null
    const parser = createSseParser((ev) => {
      if (ev.event === "PB_CONNECT") {
        let clientId = ""
        try { clientId = JSON.parse(ev.data).clientId } catch { clientId = ev.id }
        subscribing = fetch(base + "/api/realtime", {
          method: "POST",
          headers: { "Content-Type": "application/json", Authorization: pb.authStore.token },
          body: JSON.stringify({ clientId, subscriptions: topics }),
        }).then((r) => {
          if (!r.ok && r.status !== 204) throw new Error("subscribe HTTP " + r.status)
          onOpen()
        }).catch((err) => {
          stamp("subscribe failed: " + err.message)
          ctl.abort()
        })
        return
      }
      onEvent(ev)
    })
    const dec = new TextDecoder()
    try {
      for await (const chunk of res.body) parser.feed(dec.decode(chunk, { stream: true }))
    } catch (err) {
      if (!ctl.signal.aborted) throw err
    }
    if (subscribing) await subscribing
  }

  async function runPass(asset) {
    const p = plan[asset]
    await p.run(p.flags, p.got, pb, {
      argv: p.argv,
      watcher: true,
      fail: (code, msg) => {
        const err = new Error(msg)
        err.exitCode = code
        throw err
      },
    })
    return pb.collection(asset).getFullList({ filter: 'status = "generating"' })
  }

  await runWatch({
    assets: flags.assets,
    openStream,
    runPass,
    setTimer: (fn, ms) => setTimeout(fn, ms),
    clearTimer: (h) => clearTimeout(h),
    sleep: (ms) => new Promise((r) => setTimeout(r, ms)),
    log: stamp,
  })
}

runCli(import.meta.url, main)
