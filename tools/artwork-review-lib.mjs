/**
 * Review artwork rows (Brief 08).
 *
 *   node tools/artwork-review.mjs --summary
 *   node tools/artwork-review.mjs --list
 *   node tools/artwork-review.mjs --approve <id>
 *   node tools/artwork-review.mjs --reject <id> --note "<reason>"
 */
import { spawn } from "node:child_process"
import fs from "node:fs"
import os from "node:os"
import path from "node:path"
import { promptLib as lib } from "./artwork-hooks.mjs"
import {
  parseReviewFlags,
  summarize,
  formatSummary,
  rejectPayload,
} from "./pipeline/review.mjs"

export { parseReviewFlags, summarize, formatSummary, rejectPayload }

export function canApprove(row) {
  const check = lib.provenanceComplete(row || {})
  if (!check.ok) {
    return {
      ok: false,
      error: "provenance incomplete: " + check.missing.join(", "),
      missing: check.missing,
    }
  }
  if (!row || row.status !== "review") {
    return { ok: false, error: "status is " + (row && row.status) + ", not review" }
  }
  if (!lib.imagePresent(row)) {
    return { ok: false, error: "image is empty" }
  }
  return { ok: true }
}

export function openPath(filePath, opener, spawnFn) {
  if (typeof opener === "function") {
    opener(filePath)
    return
  }
  const run = typeof spawnFn === "function" ? spawnFn : spawn
  const plat = process.platform
  if (plat === "win32") {
    run("cmd", ["/c", "start", "", filePath], { detached: true, stdio: "ignore" })
  } else if (plat === "darwin") {
    run("open", [filePath], { detached: true, stdio: "ignore" })
  } else {
    run("xdg-open", [filePath], { detached: true, stdio: "ignore" })
  }
}

function imageExt(name) {
  const s = String(name || "")
  const i = s.lastIndexOf(".")
  if (i < 0) return ".bin"
  return s.slice(i)
}

export async function reviewCommand(pb, flags, io) {
  const opts = io || {}
  if (flags.summary) {
    const rows = await pb.collection("artworks").getFullList()
    const counts = summarize(rows)
    return { ok: true, text: formatSummary(counts), counts }
  }
  if (flags.list) {
    const rows = await pb
      .collection("artworks")
      .getFullList({ filter: 'status = "review"' })
    const listed = []
    for (const row of rows) {
      const item = { row, error: null, path: null }
      try {
        if (typeof opts.download !== "function") {
          throw new Error("download required")
        }
        const bytes = await opts.download(pb, row)
        const dest = path.join(
          os.tmpdir(),
          "tp-art-review-" + row.id + imageExt(row.image)
        )
        fs.writeFileSync(dest, bytes)
        item.path = dest
        openPath(dest, opts.open)
      } catch (err) {
        item.error = String(err && err.message ? err.message : err)
      }
      listed.push(item)
    }
    return { ok: true, rows, listed }
  }
  if (flags.approve) {
    const row = await pb.collection("artworks").getOne(flags.approve)
    const gate = canApprove(row)
    if (!gate.ok) return gate
    const updated = await pb.collection("artworks").update(row.id, {
      status: "approved",
    })
    return { ok: true, row: updated }
  }
  if (flags.reject) {
    const payload = rejectPayload(flags.note)
    if (!payload.ok) return payload
    const updated = await pb.collection("artworks").update(flags.reject, {
      status: payload.status,
      review_note: payload.review_note,
    })
    return { ok: true, row: updated }
  }
  return { ok: false, error: "no review action" }
}
