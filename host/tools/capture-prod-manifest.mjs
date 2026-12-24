/**
 * Captures a 51-collection Phase A content manifest markdown from a live
 * PocketBase server using `snapshotLive` in `host/tools/verify-prod.mjs`.
 */
import { mkdirSync, writeFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { runCli } from "./artwork-cli-bootstrap.mjs"
import {
  DEFAULT_DEPTH,
  DEFAULT_HOST,
  DEFAULT_OPERATOR,
  IDS_ENCODING,
  datedDocRelPath,
  formatManifestMarkdown,
  isoDate,
} from "./content-manifest-lib.mjs"
import { growthClass } from "./lib/append-only.mjs"
import { connectAdmin, isHealthTrackerUrl } from "./lib/pb-connect.mjs"
import { repoRoot } from "./lib/repo-root.mjs"
import { snapshotLive } from "./verify-prod.mjs"

const root = repoRoot()
export const EXPECTED_COLLECTION_COUNT = 51

export function parseCaptureArgs(argv = []) {
  const out = {
    depth: DEFAULT_DEPTH,
    date: "",
    operator: "",
    host: DEFAULT_HOST,
    outPath: "",
    write: false,
    allowPartial: false,
  }
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i]
    if (a === "--write") out.write = true
    else if (a === "--allow-partial") out.allowPartial = true
    else if (a === "--depth" && argv[i + 1]) out.depth = Number(argv[++i])
    else if (a === "--date" && argv[i + 1]) out.date = String(argv[++i])
    else if (a === "--operator" && argv[i + 1]) out.operator = String(argv[++i])
    else if (a === "--host" && argv[i + 1]) out.host = String(argv[++i])
    else if (a === "--out" && argv[i + 1]) out.outPath = String(argv[++i])
  }
  return out
}

export async function captureProdManifest(opts = {}) {
  const env = opts.env || process.env
  const url = String(opts.url || env.TP_URL || "").trim()
  if (!url) throw new Error("TP_URL required")
  if (isHealthTrackerUrl(url)) throw new Error("refusing Health Tracker port")
  const operator = String(opts.operator ?? "").trim()
  if (opts.write && !operator) {
    throw new Error("--write requires --operator")
  }

  const connect = opts.connect || connectAdmin
  const pb = opts.pb || (await connect(env))
  const snap = await snapshotLive(pb, root)
  const rawCols = snap.manifest.collections
  const names = Object.keys(rawCols).sort()
  if (!opts.allowPartial && names.length !== EXPECTED_COLLECTION_COUNT) {
    throw new Error(`expected ${EXPECTED_COLLECTION_COUNT} collections, got ${names.length}`)
  }

  const collections = names.map((name) => ({
    name,
    count: rawCols[name].count,
    ids_sha256: rawCols[name].ids_sha256,
    growth: growthClass(name),
  }))

  const date = isoDate(opts.date || new Date())
  const depth = Number.isInteger(opts.depth) && opts.depth >= 1 ? opts.depth : DEFAULT_DEPTH
  const manifest = {
    date,
    depth,
    host: opts.host || DEFAULT_HOST,
    operator: operator || DEFAULT_OPERATOR,
    source: `live \`${url}\` (read-only)`,
    encoding: IDS_ENCODING,
    collections,
  }
  const markdown = formatManifestMarkdown(manifest)
  const outPath = opts.outPath || join(root, datedDocRelPath(date, depth))
  if (opts.write) {
    mkdirSync(dirname(outPath), { recursive: true })
    writeFileSync(outPath, markdown, "utf8")
  }
  return {
    ok: true,
    collectionCount: names.length,
    outPath,
    wrote: Boolean(opts.write),
    markdown,
    manifest,
  }
}

export async function runCaptureCli(argv = process.argv.slice(2), seams = {}) {
  const flags = parseCaptureArgs(argv)
  const res = await captureProdManifest({ ...flags, ...seams })
  const output = seams.output || ((s) => process.stdout.write(s))
  output(res.wrote ? `WROTE ${res.outPath} (${res.collectionCount} collections)\n` : res.markdown)
  return res
}

runCli(import.meta.url, runCaptureCli)
