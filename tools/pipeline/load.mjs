/**
 * Load a pipeline descriptor from pb/pb_hooks/pipeline.
 * Tools define none of the descriptor fields.
 */
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import path from "node:path"

const require = createRequire(import.meta.url)
const dir = path.join(path.dirname(fileURLToPath(import.meta.url)), "../../pb/pb_hooks/pipeline")

export function loadDescriptor(name) {
  if (name !== "artwork" && name !== "caption") {
    throw new Error("unknown descriptor: " + String(name || ""))
  }
  return require(path.join(dir, name + ".js"))
}
