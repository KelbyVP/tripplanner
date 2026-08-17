/**
 * Verify (and optionally rewrite) document kinds JSON vs JS twin.
 * Exit nonzero on pack_version or content-hash drift.
 *
 * Usage:
 *   node tools/sync-document-kinds.mjs
 *   node tools/sync-document-kinds.mjs --write
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import { makeTwin } from "./sync-pack-twin.mjs"

const __dirname = path.dirname(fileURLToPath(import.meta.url))
const root = path.join(__dirname, "..")
const PACK_VERSION = "2026.08.1"

const twin = makeTwin({
  hashKeys: ["observed_on", "disclaimer", "values", "watch"],
  header: {
    brief: "Document kinds pack twin.",
    dataRel: "data/document_kinds/packs/",
    tool: "tools/sync-document-kinds.mjs",
  },
  banner: "sync-document-kinds",
  paths() {
    return {
      jsonPath:
        process.env.DOCUMENT_KINDS_JSON ||
        path.join(root, "data", "document_kinds", "packs", PACK_VERSION + ".json"),
      jsPath:
        process.env.DOCUMENT_KINDS_JS ||
        path.join(root, "pb", "pb_hooks", "document_kinds_pack.js"),
      packVersion: PACK_VERSION,
    }
  },
})

export const stableStringify = twin.stableStringify
export const contentHash = twin.contentHash
export const comparePacks = twin.comparePacks
export const defaultPaths = twin.defaultPaths
export const loadJsonPack = twin.loadJsonPack
export const loadJsPack = twin.loadJsPack
export const writeJsTwin = twin.writeJsTwin

const isMain =
  process.argv[1] &&
  path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)

if (isMain) {
  process.exit(twin.run())
}
