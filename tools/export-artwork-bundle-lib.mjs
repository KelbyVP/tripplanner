/**
 * Export approved artwork into client/assets/artwork/<scope> (Brief 08).
 *
 *   node tools/export-artwork-bundle.mjs --scope <id>
 *   node tools/export-artwork-bundle.mjs --scope <id> --dry-run
 */
import fs from "node:fs"
import path from "node:path"
import { fileURLToPath } from "node:url"
import { catalog, pack, promptLib, roleRecipe } from "./artwork-hooks.mjs"
import {
  nextBundleVersion,
  pickPublishSet,
  requireScope,
  filterExportRows,
} from "./pipeline/publish.mjs"

export { nextBundleVersion, pickPublishSet }

export function sha256Bytes(buf) {
  return promptLib.sha256Bytes(buf)
}

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = path.join(__dirname, "..")

export function deliverName(key, sha256) {
  return String(key) + "." + String(sha256).slice(0, 8) + ".webp"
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
  try {
    requireScope(scope)
  } catch (err) {
    return {
      ok: false,
      issues: [String(err && err.message ? err.message : err)],
    }
  }
  const live = filterExportRows([].concat(published || [], approved || []), {
    scope,
    collection: "artworks",
  })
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
      scope: String(scope),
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

function pushOccasionKeys(keys, occasions) {
  for (const occ of occasions || []) {
    if (occ && occ.artworkKey) keys.push(occ.artworkKey)
  }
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
      if (day && day.artworkKey) keys.push(day.artworkKey)
      pushOccasionKeys(keys, day && day.occasions)
    }
    pushOccasionKeys(keys, json.occasions)
    return keys
  } catch (err) {
    return []
  }
}

export function dayDateKey(date) {
  return String(date == null ? "" : date).slice(0, 10)
}

/**
 * Map a fixture 12-hour clock to HH:MM. slugPart("8:00 AM") is 8-00-am,
 * which is not the content-key start slug.
 */
export function clockToStart(value) {
  if (value == null) return undefined
  const text = String(value).trim()
  if (!text) return undefined
  const hhmm = /^(\d{1,2}):(\d{2})$/.exec(text)
  if (hhmm) {
    const hour = Number(hhmm[1])
    const minute = Number(hhmm[2])
    if (hour > 23 || minute > 59) return undefined
    return String(hour).padStart(2, "0") + ":" + String(minute).padStart(2, "0")
  }
  const mer = /^(\d{1,2}):(\d{2})\s*(AM|PM)$/i.exec(text)
  if (!mer) return undefined
  let hour = Number(mer[1])
  const minute = Number(mer[2])
  const pm = mer[3].toUpperCase() === "PM"
  if (hour < 1 || hour > 12 || minute > 59) return undefined
  if (hour === 12) hour = pm ? 12 : 0
  else if (pm) hour += 12
  return String(hour).padStart(2, "0") + ":" + String(minute).padStart(2, "0")
}

/**
 * Map PocketBase day date → record id so a fixture day that only has
 * a date can name the occasion content key.
 */
export function dateToDayIdMap(days) {
  const map = {}
  for (const day of days || []) {
    if (!day || !day.date) continue
    const id = day.id == null || day.id === "" ? "" : String(day.id)
    if (!id) continue
    const dateKey = dayDateKey(day.date)
    if (dateKey && !map[dateKey]) map[dateKey] = id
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
 * Map published (or approved) occasion artwork to its bundle key.
 * Day rows stay out of this map so a stop key cannot stamp an occasion.
 */
export function occasionToArtworkKeyMap(artworks) {
  const bySubject = {}
  for (const row of artworks || []) {
    if (!row) continue
    const status = row.status
    if (status && status !== "published" && status !== "approved") continue
    const subject = row.subject_key
    if (!subject || !String(subject).startsWith("occasions:")) continue
    const key = row.bundle_key || promptLib.deriveBundleKey(row)
    if (!bySubject[subject] || status === "published") {
      bySubject[subject] = String(key)
    }
  }
  return bySubject
}

function inheritedDay(day, dateToDayId) {
  if (!day || typeof day !== "object") return undefined
  if (day.day != null && day.day !== "") return day.day
  if (day.id != null && day.id !== "") return day.id
  if (day.date) {
    const id = dateToDayId && dateToDayId[dayDateKey(day.date)]
    if (id) return id
  }
  return undefined
}

function occasionStart(occ) {
  if (occ.start != null && occ.start !== "") return occ.start
  return clockToStart(occ.time)
}

function occasionLabel(occ) {
  if (occ.label != null && occ.label !== "") return occ.label
  if (occ.name != null && occ.name !== "") return occ.name
  return undefined
}

function occasionContentRow(occ, parentDay) {
  if (!occ || typeof occ !== "object") return null
  const day = occ.day != null && occ.day !== "" ? occ.day : parentDay
  if (day == null || day === "") return null
  const start = occasionStart(occ)
  const label = occasionLabel(occ)
  if (start == null || label == null) return null
  return { day, start, label }
}

function stampOccasion(occ, occMap, parentDay) {
  if (!occ || typeof occ !== "object") return occ
  const spec = catalog.ARTWORK_OF.occasions
  const row = occasionContentRow(occ, parentDay)
  const subject = row ? promptLib.subjectKey("occasions", row, spec) : ""
  const stamped = subject ? occMap[subject] : undefined
  if (stamped) return { ...occ, artworkKey: String(stamped) }
  return { ...occ }
}

function stampDay(day, dateMap, occMap, dateToDayId) {
  if (!day || typeof day !== "object") return day
  const stamped = day.date ? dateMap[dayDateKey(day.date)] : undefined
  const next = stamped ? { ...day, artworkKey: String(stamped) } : { ...day }
  if (Array.isArray(day.occasions)) {
    next.occasions = day.occasions.map((occ) =>
      stampOccasion(occ, occMap, inheritedDay(day, dateToDayId))
    )
  }
  return next
}

/**
 * Copy a fixture and set day.artworkKey from date → key.
 * Also set occ.artworkKey from the day/start/label content key so the
 * validator can see occasion keys after export.
 * Does not mutate the input. Rows with no map entry keep their existing key.
 */
export function stampFixtureArtworkKeys(fixture, dateMap, occasionMap, dateToDayId) {
  const src = fixture && typeof fixture === "object" ? fixture : {}
  const map = dateMap || {}
  const occMap = occasionMap || {}
  const out = { ...src }
  if (Array.isArray(src.days)) {
    out.days = src.days.map((day) => stampDay(day, map, occMap, dateToDayId || {}))
  }
  if (Array.isArray(src.occasions)) {
    out.occasions = src.occasions.map((occ) => stampOccasion(occ, occMap))
  }
  return out
}

/**
 * Read a fixture, stamp stop keys, write atomically.
 * Returns the stamped object, or { ok:false, error } if the file is missing.
 */
export function scopedStampInputs(days, artworks, scope) {
  requireScope(scope)
  return {
    days: filterExportRows(days, { scope, collection: "days" }),
    artworks: filterExportRows(artworks, { scope, collection: "artworks" }),
  }
}

export function writeStampedFixture(fixturePath, days, artworks) {
  try {
    const raw = fs.readFileSync(fixturePath, "utf8")
    const json = JSON.parse(raw)
    const stamped = stampFixtureArtworkKeys(
      json,
      dateToArtworkKeyMap(days, artworks),
      occasionToArtworkKeyMap(artworks),
      dateToDayIdMap(days)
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
  const approved = await pb.collection("artworks").getFullList({
    filter: 'status = "approved"',
  })
  const published = await pb.collection("artworks").getFullList({
    filter: 'status = "published"',
  })
  const review = await pb.collection("artworks").getFullList({
    filter: 'status = "review"',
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
