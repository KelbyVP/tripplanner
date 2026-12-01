/**
 * Shared PocketBase hook loader for caption command libs (Brief 09).
 *
 * The mirror of artwork-hooks.mjs. Six caption tools each held their own
 * createRequire block; that is the same hand-copy shape that let `captions`
 * miss the autodate fields `artworks` got. One loader, one place to change.
 */
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import path from "node:path"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()

export const captionLib = require(path.join(root, "host/pb_hooks/assets/caption_lib.js"))
export const voicePack = require(path.join(root, "host/pb_hooks/caption_voice_pack.js"))
export const catalog = require(path.join(root, "host/pb_hooks/catalog.js"))

/**
 * The offline Escape caption batch reads the climate pack to build a day's
 * weather facts. It is loaded here rather than in that one tool so no caption
 * tool is left holding a createRequire block of its own.
 */
export const climatePack = require(
  path.join(root, "host/pb_hooks/packing_climate_pack.js")
)
