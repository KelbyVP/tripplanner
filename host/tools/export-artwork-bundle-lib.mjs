/**
 * Export approved artwork into client/assets/artwork (Brief 08).
 *
 *   node host/tools/export-artwork-bundle.mjs
 *   node host/tools/export-artwork-bundle.mjs --dry-run
 */
import fs from "node:fs"
import path from "node:path"
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import { catalog, pack, promptLib, roleRecipe } from "./artwork-hooks.mjs"
import { repoRoot } from "./lib/repo-root.mjs"
import { andScope } from "./lib/export-of.mjs"
import {
  nextBundleVersion,
  pickPublishSet as assetPickPublishSet,
} from "./asset-export-lib.mjs"

/** Bundle versioning is not artwork's; both exporters held the same body. */
export { nextBundleVersion }

export function sha256Bytes(buf) {
  return promptLib.sha256Bytes(buf)
}

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = repoRoot()
const require = createRequire(import.meta.url)
const resolve = require(path.join(root, "host/pb_hooks/pipeline/resolve.js"))

export function deliverName(key, sha256) {
  return String(key) + "." + String(sha256).slice(0, 8) + ".webp"
}

/**
 * Newest artwork row per `subject_key|role`.
 *
 * An ADAPTER over the one publish order in `asset-export-lib.mjs`. Artwork rows
 * always carry a role from the style pack, so there is no role default to
 * supply -- that, and only that, is what differs from the caption twin. The
 * comparator itself is no longer held here: two copies of it are why the
 * missing tiebreak (C46) survived the autodate fix.
 */
export function pickPublishSet(rows) {
  return assetPickPublishSet(rows, "")
}

function rowKey(row) {
  if (row && row.bundle_key) return String(row.bundle_key)
  return promptLib.deriveBundleKey(row || {})
}

export function planExport({
  approved,
  published,
  review,
  existingFiles,
  existingManifest,
  fixtureKeys,
  todayUtc,
  scope,
}) {
  const issues = []
  const live = [].concat(published || [], approved || [])
  const { publish, supersede } = pickPublishSet(live)
  const entries = {}
  const writes = []
  const named = new Set(["artwork_manifest.json"])
  for (const row of publish) {
    const key = rowKey(row)
    if (row.status === "published") {
      const prev =
        existingManifest &&
        existingManifest.entries &&
        existingManifest.entries[key]
      const fileOnDisk =
        prev &&
        prev.file &&
        (!existingFiles || existingFiles.includes(prev.file))
      if (fileOnDisk) {
        entries[key] = prev
        named.add(prev.file)
        continue
      }
      issues.push("refusing to drop live key " + key)
      continue
    }
    const sha = row.image_sha256 || ""
    if (!sha) {
      issues.push("approved row " + row.id + " missing image_sha256")
      continue
    }
    let size
    try {
      size = deliverSizeFor(row.role)
    } catch (err) {
      issues.push(String(err && err.message ? err.message : err))
      continue
    }
    entries[key] = {
      w: size.width,
      h: size.height,
      sha256: sha,
    }
    writes.push({ key, row })
  }
  const remove = (existingFiles || []).filter((name) => !named.has(name))
  const protectedKeys = new Set(fixtureKeys || [])
  if (existingManifest && existingManifest.entries) {
    for (const key of Object.keys(existingManifest.entries)) {
      protectedKeys.add(key)
    }
  }
  const liveKeys = new Set(publish.map(rowKey))
  for (const key of protectedKeys) {
    if (!entries[key] && liveKeys.has(key)) {
      issues.push("refusing to drop live key " + key)
    }
  }
  const reviewSkipped = (review || []).length
  return {
    ok: issues.length === 0,
    issues,
    writes,
    remove,
    publish: writes.map((w) => w.row),
    supersede,
    reviewSkipped,
    manifest: {
      bundle_version: nextBundleVersion(existingManifest, todayUtc),
      style_version: pack.pack_version,
      // The scope this bundle was exported from (gap C17b): a flat manifest
      // could not say, so a bundle from the wrong scope was undetectable.
      // Read leniently - a manifest written before 2.6 carries no key.
      scope: scope || "",
      entries,
    },
  }
}

export function applyExport(plan, destDir, writer) {
  if (!plan.ok) return { ok: false, issues: plan.issues }
  if (plan.dryRun) return { ok: true, dryRun: true }
  fs.mkdirSync(destDir, { recursive: true })
  if (typeof writer === "function") {
    for (const item of plan.writes) writer(destDir, item)
  }
  const dest = path.join(destDir, "artwork_manifest.json")
  const tmp = dest + ".tmp"
  fs.writeFileSync(tmp, JSON.stringify(plan.manifest, null, 2) + "\n", "utf8")
  fs.renameSync(tmp, dest)
  for (const name of plan.remove) {
    const p = path.join(destDir, name)
    if (fs.existsSync(p)) fs.unlinkSync(p)
  }
  return {
    ok: true,
    published: plan.writes.length,
    superseded: (plan.supersede || []).length,
    removed: plan.remove.length,
  }
}

export function listDestFiles(destDir) {
  if (!destDir || !fs.existsSync(destDir)) return []
  return fs.readdirSync(destDir)
}

export function readExistingManifest(destDir) {
  if (!destDir) return null
  const p = path.join(destDir, "artwork_manifest.json")
  if (!fs.existsSync(p)) return null
  try {
    return JSON.parse(fs.readFileSync(p, "utf8"))
  } catch (err) {
    return null
  }
}

export function deliverSizeFor(role) {
  const recipe = roleRecipe(role)
  return { width: recipe.deliver[0], height: recipe.deliver[1] }
}

export function loadFixtureKeys(fixturePath) {
  const p =
    fixturePath ||
    path.join(root, "client", "fixtures", "escape_day6.json")
  if (!fs.existsSync(p)) return []
  try {
    const json = JSON.parse(fs.readFileSync(p, "utf8"))
    const keys = []
    if (json.artworkKey) keys.push(json.artworkKey)
    for (const day of json.days || []) {
      if (!day) continue
      if (day.artworkKey) keys.push(day.artworkKey)
      // Where occasions ACTUALLY live (TDD step 2.8, gap C41). This walk read
      // only the root-level `occasions` below, and every occasion in
      // client/fixtures/escape_day6.json is nested under a day - so the
      // validator had never seen one. The root list is still read because the
      // day-scoped fixture shape TripDataParser consumes has occasions there.
      for (const occ of day.occasions || []) {
        if (occ && occ.artworkKey) keys.push(occ.artworkKey)
      }
    }
    for (const occ of json.occasions || []) {
      if (occ.artworkKey) keys.push(occ.artworkKey)
    }
    return keys
  } catch (err) {
    return []
  }
}

export function dayDateKey(date) {
  return resolve.dateIso(date)
}

/**
 * subject_key -> published (or approved) bundle key. One pass over the live
 * rows, shared by the day map and the occasion map so neither holds its own
 * copy of the "published beats approved" rule.
 */
export function bundleKeyBySubject(artworks) {
  const bySubject = {}
  for (const row of artworks || []) {
    if (!row) continue
    const status = row.status
    if (status && status !== "published" && status !== "approved") continue
    const subject = row.subject_key
    if (!subject) continue
    const key = row.bundle_key || promptLib.deriveBundleKey(row)
    if (!bySubject[subject] || status === "published") {
      bySubject[subject] = String(key)
    }
  }
  return bySubject
}

/**
 * `date|slug(label)` -> bundle key, for the occasions the fixture can name.
 *
 * The subject key comes from `promptLib.subjectKey` and the live catalog row,
 * exactly as artwork_lifecycle_lib stamps it - one derivation, not a second
 * copy. That is only possible because step 2.7 made the occasion key content
 * (date/start/label) instead of the record id.
 *
 * The FIXTURE side has no clock in ship time and no id: a fixture occasion
 * carries a printed `time` ("10:00 AM") and a `name`. So the join is on the
 * day's date plus the slugged name, and a date+name that names two live
 * occasions is DROPPED rather than resolved - stamping either one would put a
 * plate on the wrong row, and a missing plate is a placeholder while a wrong
 * one is a lie.
 */
export function occasionKeyMap(days, occasions, artworks) {
  const spec = catalog.ARTWORK_OF.occasions
  const bySubject = bundleKeyBySubject(artworks)
  const dateByDayId = {}
  for (const day of days || []) {
    if (!day || !day.id) continue
    dateByDayId[String(day.id)] = dayDateKey(day.date)
  }
  const seen = {}
  const map = {}
  for (const occ of occasions || []) {
    if (!occ) continue
    const dayId = occ.day && occ.day.id ? String(occ.day.id) : String(occ.day || "")
    const date = dateByDayId[dayId]
    if (!date) continue
    const label = String(occ.label || "")
    const fixtureKey = date + "|" + promptLib.slugPart(label)
    seen[fixtureKey] = (seen[fixtureKey] || 0) + 1
    if (seen[fixtureKey] > 1) {
      delete map[fixtureKey]
      continue
    }
    const bundle = bySubject[
      promptLib.subjectKey("occasions", { date, start: occ.start, label }, spec)
    ]
    if (bundle) map[fixtureKey] = bundle
  }
  return map
}

/**
 * Map each PB day date to the published (or approved) bundle key for that stop.
 * A stop is subjectKey(days, day, ARTWORK_OF.days): country + place_name.
 * Days that share a stop share one key.
 */
export function dateToArtworkKeyMap(days, artworks) {
  const spec = catalog.ARTWORK_OF.days
  const bySubject = bundleKeyBySubject(artworks)
  const map = {}
  for (const day of days || []) {
    if (!day || !day.date) continue
    const subject = promptLib.subjectKey("days", day, spec)
    const dateKey = dayDateKey(day.date)
    if (dateKey && bySubject[subject]) map[dateKey] = bySubject[subject]
  }
  return map
}

/**
 * Copy a fixture and set day.artworkKey from date -> key, and each nested
 * occasion's artworkKey from (date, slugged name) -> key (TDD step 2.8).
 * Does not mutate the input. Rows with no map entry keep their existing key.
 */
export function stampFixtureArtworkKeys(fixture, dateMap, occasionMap) {
  const src = fixture && typeof fixture === "object" ? fixture : {}
  const map = dateMap || {}
  const occMap = occasionMap || {}
  if (!Array.isArray(src.days)) return { ...src }
  return {
    ...src,
    days: src.days.map((day) => {
      if (!day || typeof day !== "object") return day
      const date = day.date ? dayDateKey(day.date) : ""
      const out = { ...day }
      const stamped = date ? map[date] : undefined
      if (stamped) out.artworkKey = String(stamped)
      if (Array.isArray(day.occasions)) {
        out.occasions = day.occasions.map((occ) => {
          if (!occ || typeof occ !== "object") return occ
          const name = String(occ.name || occ.label || "")
          const hit = date ? occMap[date + "|" + promptLib.slugPart(name)] : undefined
          if (hit) return { ...occ, artworkKey: String(hit) }
          return { ...occ }
        })
      }
      return out
    }),
  }
}

/**
 * Read a fixture, stamp stop keys, write atomically.
 * Returns the stamped object, or { ok:false, error } if the file is missing.
 */
export function writeStampedFixture(fixturePath, days, artworks, occasions) {
  try {
    const raw = fs.readFileSync(fixturePath, "utf8")
    const json = JSON.parse(raw)
    const stamped = stampFixtureArtworkKeys(
      json,
      dateToArtworkKeyMap(days, artworks),
      occasionKeyMap(days, occasions, artworks)
    )
    const tmp = String(fixturePath) + ".tmp"
    fs.writeFileSync(tmp, JSON.stringify(stamped, null, 2) + "\n", "utf8")
    fs.renameSync(tmp, fixturePath)
    return stamped
  } catch (err) {
    return {
      ok: false,
      error: String(err && err.message ? err.message : err),
    }
  }
}

function defaultWriter(bytesByFile) {
  return (dest, item) => {
    const bytes = bytesByFile[item.file]
    if (bytes) fs.writeFileSync(path.join(dest, item.file), bytes)
  }
}

export async function downloadArtworkImage(pb, row, fetchFn) {
  const name = row && row.image
  if (!name) {
    throw new Error("artwork " + (row && row.id) + " has no image")
  }
  let url = pb.files.getURL(row, name)
  if (pb.files && typeof pb.files.getToken === "function") {
    try {
      const fileToken = await pb.files.getToken()
      if (fileToken) {
        const parsed = new URL(url)
        parsed.searchParams.set("token", String(fileToken))
        url = parsed.toString()
      }
    } catch {
      // Protected token is optional. Fall back to the bare file URL.
    }
  }
  const impl = fetchFn || fetch
  const headers = {}
  if (pb.authStore && pb.authStore.token) {
    headers.Authorization = pb.authStore.token
  }
  const res = await impl(url, { headers })
  if (!res.ok) throw new Error("download failed " + res.status)
  const ab = await res.arrayBuffer()
  return Buffer.from(ab)
}

function finalizeConverted(plan, files) {
  const named = new Set(["artwork_manifest.json"])
  for (const ent of Object.values(plan.manifest.entries)) {
    if (ent && ent.file) named.add(ent.file)
  }
  plan.remove = (files || []).filter((name) => !named.has(name))
}

/**
 * Plan, write, and mark published after the manifest write succeeds.
 * convertImage is required whenever the plan would write a file.
 */
export async function runExport({
  pb,
  destDir,
  dryRun,
  todayUtc,
  downloadImage,
  convertImage,
  writer,
  existingFiles,
  existingManifest,
  fixtureKeys,
  scope,
}) {
  // Every read is narrowed to one scope (TDD step 2.6, gap C17a). The tool
  // authenticates as _superusers, which sees every scope on the instance, so
  // an unfiltered read here is how a bundle would silently carry two - the I6
  // boundary, with nothing enforcing it until now.
  const approved = await pb.collection("artworks").getFullList({
    filter: andScope('status = "approved"', scope),
  })
  const published = await pb.collection("artworks").getFullList({
    filter: andScope('status = "published"', scope),
  })
  const review = await pb.collection("artworks").getFullList({
    filter: andScope('status = "review"', scope),
  })
  const files =
    existingFiles || listDestFiles(destDir)
  const manifest =
    existingManifest !== undefined
      ? existingManifest
      : readExistingManifest(destDir)
  const plan = planExport({
    approved,
    published,
    review,
    existingFiles: files,
    existingManifest: manifest,
    fixtureKeys: fixtureKeys || loadFixtureKeys(),
    todayUtc,
    scope,
  })
  if (!plan.ok) {
    return {
      ok: false,
      issues: plan.issues,
      published: 0,
      superseded: 0,
      removed: 0,
      plan,
    }
  }
  if (dryRun) {
    plan.dryRun = true
    return {
      ok: true,
      dryRun: true,
      published: plan.writes.length,
      superseded: (plan.supersede || []).length,
      removed: plan.remove.length,
      plan,
    }
  }
  if (plan.writes.length > 0 && typeof convertImage !== "function") {
    return {
      ok: false,
      issues: ["convertImage required"],
      published: 0,
      superseded: 0,
      removed: 0,
      plan,
    }
  }
  const bytesByFile = {}
  const fetchImage =
    typeof downloadImage === "function"
      ? downloadImage
      : (row) => downloadArtworkImage(pb, row)
  for (const item of plan.writes) {
    let bytes = await fetchImage(item.row)
    bytes = await convertImage(bytes, deliverSizeFor(item.row.role))
    const sha = sha256Bytes(bytes)
    const size = deliverSizeFor(item.row.role)
    const file = deliverName(item.key, sha)
    item.file = file
    plan.manifest.entries[item.key] = {
      file,
      w: size.width,
      h: size.height,
      sha256: sha,
    }
    bytesByFile[file] = bytes
  }
  finalizeConverted(plan, files)
  const applied = applyExport(
    plan,
    destDir,
    typeof writer === "function" ? writer : defaultWriter(bytesByFile)
  )
  if (!applied.ok) return { ...applied, plan }
  for (const item of plan.writes) {
    await pb.collection("artworks").update(item.row.id, { status: "published" })
  }
  for (const row of plan.supersede || []) {
    await pb.collection("artworks").update(row.id, { status: "superseded" })
  }
  return { ...applied, plan }
}
