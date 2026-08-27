/**
 * Review artwork rows (Brief 08).
 *
 *   node host/tools/artwork-review.mjs --summary
 *   node host/tools/artwork-review.mjs --list
 *   node host/tools/artwork-review.mjs --approve <id>
 *   node host/tools/artwork-review.mjs --reject <id> --note "<reason>"
 */
import { spawn } from "node:child_process"
import fs from "node:fs"
import os from "node:os"
import path from "node:path"
import { promptLib as lib } from "./artwork-hooks.mjs"
import { makeCanApprove, makeReviewCommand } from "./asset-review-lib.mjs"

/**
 * Flag parsing, the status tally, its rendering and the reject payload are the
 * review CLI's plumbing, not artwork's. They were held twice, byte for byte,
 * against the caption twin; `asset-review-lib.mjs` holds one of each, and the
 * re-export below is a pass-through so callers keep their import path. What is
 * artwork's alone is `canApprove` (Brief 09 K7 keeps the two prompt libraries
 * apart) and what `--list` does with the rows.
 */
export {
  formatSummary,
  parseReviewFlags,
  rejectPayload,
  summarize,
} from "./asset-review-lib.mjs"

/** Artwork's half of the gate: a rendered image (K7). */
export const canApprove = makeCanApprove({
  provenanceComplete: (row) => lib.provenanceComplete(row),
  contentPresent: (row) => lib.imagePresent(row),
  emptyContentError: "image is empty",
})

export function openPath(filePath, opener) {
  if (typeof opener === "function") {
    opener(filePath)
    return
  }
  const plat = process.platform
  if (plat === "win32") {
    spawn("cmd", ["/c", "start", "", filePath], { detached: true, stdio: "ignore" })
  } else if (plat === "darwin") {
    spawn("open", [filePath], { detached: true, stdio: "ignore" })
  } else {
    spawn("xdg-open", [filePath], { detached: true, stdio: "ignore" })
  }
}

function imageExt(name) {
  const s = String(name || "")
  const i = s.lastIndexOf(".")
  if (i < 0) return ".bin"
  return s.slice(i)
}

/**
 * Artwork's `--list` writes each row's image to a temp file and opens it. That
 * is the only part of the dispatch that is artwork's; the rest -- summary,
 * approve behind the gate, reject behind a required note -- comes from
 * `makeReviewCommand`.
 */
async function listArtwork(pb, rows, io) {
  const opts = io || {}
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
  return { listed }
}

export const reviewCommand = makeReviewCommand({
  collection: "artworks",
  canApprove,
  list: listArtwork,
})
