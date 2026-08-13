/**
 * Export approved artwork into client/assets/artwork (Brief 08).
 *
 *   node tools/export-artwork-bundle.mjs
 *   node tools/export-artwork-bundle.mjs --dry-run
 */
import fs from "node:fs"
import path from "node:path"
import { fileURLToPath } from "node:url"
import { pack, promptLib, roleRecipe } from "./artwork-hooks.mjs"

export function sha256Bytes(buf) {
  return promptLib.sha256Bytes(buf)
}

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = path.join(__dirname, "..")

export function deliverName(key, sha256) {
  return String(key) + "." + String(sha256).slice(0, 8) + ".webp"
}

export function nextBundleVersion(existing, todayUtc) {
  const date = todayUtc || new Date().toISOString().slice(0, 10)
  const prefix = date.replace(/-/g, ".")
  const current = existing && existing.bundle_version
  if (current && String(current).startsWith(prefix + ".")) {
    const n = parseInt(String(current).slice(prefix.length + 1), 10)
    return prefix + "." + (isFinite(n) ? n + 1 : 1)
  }
  return prefix + ".1"
}

export function pickPublishSet(rows) {
  const list = (rows || [])
    .slice()
    .sort((a, b) => String(b.updated || b.created || "").localeCompare(
      String(a.updated || a.created || "")
    ))
  const seen = {}
  const publish = []
  const supersede = []
  for (const row of list) {
    const k = String(row.subject_key) + "|" + String(row.role)
    if (!seen[k]) {
      seen[k] = row
      publish.push(row)
    } else {
      supersede.push(row)
    }
  }
  return { publish, supersede }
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
    for (const occ of json.occasions || []) {
      if (occ.artworkKey) keys.push(occ.artworkKey)
    }
    return keys
  } catch (err) {
    return []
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
  const url = pb.files.getURL(row, name)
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
