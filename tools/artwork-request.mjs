/**
 * Create requested artwork rows (Brief 08).
 *   node tools/artwork-request.mjs --subject days:<id> --role postcard --as <users id>
 *   node tools/artwork-request.mjs --trip <id> --as <users id>
 *   node tools/artwork-request.mjs --subject days:<id> --role postcard --retry
 *
 * After a successful enqueue this tool starts one hidden worker pass.
 * It does not poll. A PocketBase hook on SERVER-2019 cannot reach
 * dad2023 without a new listener.
 */
import { spawn } from "node:child_process"
import { existsSync } from "node:fs"
import {
  requestArtwork,
  parseRequestFlags,
  resolveCreatedBy,
  shouldWakeWorker,
  wakeArtworkWorker,
  artworkWorkerRunnerPath,
} from "./artwork-request-lib.mjs"
import { connectAdmin, runCli } from "./artwork-cli-bootstrap.mjs"

function startRegisteredArtworkTask() {
  const runner = artworkWorkerRunnerPath(process.env)
  if (!runner || !existsSync(runner)) {
    throw new Error("artwork worker runner missing: " + runner)
  }
  const child = spawn(
    "powershell.exe",
    [
      "-NoProfile",
      "-ExecutionPolicy",
      "Bypass",
      "-WindowStyle",
      "Hidden",
      "-File",
      runner,
    ],
    { detached: true, stdio: "ignore", windowsHide: true }
  )
  child.unref()
}

async function main() {
  const flags = parseRequestFlags(process.argv.slice(2))
  const actor = resolveCreatedBy(flags, process.env)
  if (!actor.ok) {
    console.error("FAIL artwork-request: " + actor.error)
    process.exit(1)
  }
  const pb = await connectAdmin()
  const result = await requestArtwork(pb, flags, actor.createdBy)
  if (!result.ok) {
    console.error("FAIL artwork-request: " + result.error)
    process.exit(1)
  }
  const rows = result.rows || (result.row ? [result.row] : [])
  for (const row of rows) {
    console.log("OK artwork-request " + row.id + " " + row.subject_key)
  }
  for (const skip of result.skipped || []) {
    const mark = skip.id || skip.dayId || skip.subject_key || "stop"
    console.log("SKIP artwork-request " + mark + " live")
  }
  if (shouldWakeWorker(result)) {
    const woke = wakeArtworkWorker({ startTask: startRegisteredArtworkTask })
    if (!woke.ok) {
      console.error("WARN artwork-request wake: " + woke.error)
    }
  }
}

runCli(import.meta.url, main)
