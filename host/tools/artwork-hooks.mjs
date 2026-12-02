/**
 * Shared PocketBase hook loader for artwork command libs (Brief 08).
 */
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import path from "node:path"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()

export const promptLib = require(path.join(root, "host/pb_hooks/assets/artwork_prompt_lib.js"))
export const catalog = require(path.join(root, "host/pb_hooks/catalog.js"))
export const pack = require(path.join(root, "host/pb_hooks/artwork_style_pack.js"))

export function roleRecipe(role) {
  const recipe = pack.roles[role]
  if (!recipe) throw new Error("unknown role: " + role)
  return recipe
}
