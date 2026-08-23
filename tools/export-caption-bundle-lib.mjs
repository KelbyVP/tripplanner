/**
 * Export approved captions into client/assets/captions (Brief 09).
 *
 *   node tools/export-caption-bundle.mjs
 *   node tools/export-caption-bundle.mjs --dry-run
 *
 * Concatenates published + approved. Empty entries is legal.
 */
import fs from "node:fs"
import path from "node:path"
import { fileURLToPath } from "node:url"
import { createRequire } from "node:module"
import {
  pickPublishSet as assetPickPublishSet,
  writeJsonAtomic,
} from "./asset-export-lib.mjs"

const require = createRequire(import.meta.url)
const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = path.join(__dirname, "..")
const captionLib = require(path.join(root, "pb", "pb_hooks", "caption_lib.js"))
const voice = require(path.join(root, "pb", "pb_hooks", "caption_voice_pack.js"))

export function sha256Text(text) {
  return captionLib.sha256Hex(String(text || ""))
}

export function nextBundleVersion(existing, todayUtc) {
  const date = todayUtc || new Date().toISOString().slice(0, 10)
  const prefix = date.replace(/-/g, ".")
  const current = existing && existing.bundle_version
  if (current && String(current).startsWith(prefix + ".")) {
    const n = parseInt(String(current).slice(prefix.length + 1), 10)
    return prefix + "." + (Number.isFinite(n) ? n + 1 : 1)
  }
  return prefix + ".1"
}

export function dateKey(row) {
  const k = String((row && row.subject_key) || "")
  if (k.indexOf("days:") === 0) return k.slice(5)
  return k
}

export function wordCount(text) {
  const n = String(text || "")
    .replace(/[.!?]+$/g, "")
    .trim()
  if (!n) return 0
  return n.split(/\s+/).filter(Boolean).length
}

/**
 * Newest caption row per `subject_key|role`.
 *
 * An ADAPTER over the one publish order in `asset-export-lib.mjs`. Caption rows
 * may carry a blank role and default to "hero"; supplying that default is the
 * only caption-specific part. The comparator is no longer held here -- it was
 * this copy, sorting on `updated || created` against a `captions` collection
 * that had neither field, that never republished.
 */
export function pickPublishSet(rows) {
  return assetPickPublishSet(rows, "hero")
}

export function planCaptionExport({
  approved,
  published,
  existingManifest,
  todayUtc,
}) {
  const issues = []
  const live = [].concat(published || [], approved || [])
  const { publish, supersede } = pickPublishSet(live)
  const entries = {}
  for (const row of publish) {
    const text = String((row && row.text) || "").trim()
    if (!text) {
      issues.push("row " + (row && row.id) + " missing text")
      continue
    }
    const key = dateKey(row)
    if (!key) {
      issues.push("row " + row.id + " missing subject_key")
      continue
    }
    const words = wordCount(text)
    if (words < 4 || words > 6) {
      issues.push("row " + row.id + " word count " + words)
      continue
    }
    if (text.length > 28) {
      issues.push("row " + row.id + " over 28 chars")
      continue
    }
    const ledger = Object.keys(entries).map((date) => ({
      subject_key: entries[date].subject_key,
      text: entries[date].text,
      status: "approved",
    }))
    const gated = captionLib.uniquenessCheck(
      text,
      ledger,
      { voice: voice, placeTokens: [] },
      row.subject_key
    )
    if (!gated.ok) {
      issues.push("row " + row.id + " " + (gated.reasons || []).join(", "))
      continue
    }
    entries[key] = {
      text: gated.text,
      words,
      chars: text.length,
      sha256: row.text_hash || sha256Text(text),
      caption_id: row.id,
      subject_key: row.subject_key,
    }
  }
  return {
    ok: issues.length === 0,
    issues,
    publish,
    supersede,
    entries,
    bundle_version: nextBundleVersion(existingManifest, todayUtc),
    voice_version: voice.pack_version,
  }
}

export function readExistingManifest(destPath) {
  try {
    const raw = fs.readFileSync(destPath, "utf8")
    const parsed = JSON.parse(raw)
    if (parsed && typeof parsed === "object" && !Array.isArray(parsed)) return parsed
    return { entries: {} }
  } catch (err) {
    return { entries: {} }
  }
}

/**
 * Write the captions manifest through the shared atomic writer.
 *
 * This used to mkdir-then-writeFileSync straight onto the destination, while
 * the artwork twin went tmp-then-rename. An interrupted caption export
 * therefore left a HALF-WRITTEN manifest exactly where `verify-ui.ps1` hashes
 * one -- the artwork side could not do that. That divergence is what a hand
 * copy produces; `writeJsonAtomic` in asset-export-lib.mjs is the one
 * implementation both sides now use.
 */
export function writeManifest(destPath, plan, fsImpl = fs) {
  return writeJsonAtomic(
    destPath,
    {
      bundle_version: plan.bundle_version,
      voice_version: plan.voice_version,
      entries: plan.entries || {},
    },
    fsImpl
  )
}

export function rowsFromEscapeItinerary(opts) {
  const options = opts || {}
  const fxPath =
    options.fixturePath ||
    path.join(root, "client", "fixtures", "escape_day6.json")
  try {
    JSON.parse(fs.readFileSync(fxPath, "utf8"))
  } catch (err) {
    return { ok: false, error: String(err && err.message), rows: [] }
  }
  return {
    ok: false,
    error: "itinerary assemble is not a writer",
    rows: [],
  }
}

export async function runExport({ pb, destPath, dryRun, todayUtc }) {
  const dest =
    destPath ||
    path.join(root, "client", "assets", "captions", "captions_manifest.json")
  const published = await pb.collection("captions").getFullList({
    filter: 'status = "published"',
  })
  const approved = await pb.collection("captions").getFullList({
    filter: 'status = "approved"',
  })
  const existing = readExistingManifest(dest)
  const plan = planCaptionExport({
    published,
    approved,
    existingManifest: existing,
    todayUtc,
  })
  if (!plan.ok) return plan
  if (!dryRun) {
    writeManifest(dest, plan)
    for (const row of plan.publish) {
      if (row.status === "approved") {
        await pb.collection("captions").update(row.id, { status: "published" })
      }
    }
    for (const row of plan.supersede) {
      if (row.status === "approved" || row.status === "published") {
        await pb.collection("captions").update(row.id, { status: "superseded" })
      }
    }
  }
  return {
    ok: true,
    published: plan.publish.length,
    superseded: plan.supersede.length,
    entries: plan.entries,
    bundle_version: plan.bundle_version,
    dryRun: !!dryRun,
  }
}
