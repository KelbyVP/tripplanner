/**
 * Repo root for Host CLI after the move into host/tools/.
 * Walks up from this file until CMakeLists.txt and docs/keel.md sit together.
 */
import { existsSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

export function repoRoot(from = fileURLToPath(import.meta.url)) {
  let dir = dirname(from)
  for (;;) {
    if (
      existsSync(join(dir, "CMakeLists.txt")) &&
      existsSync(join(dir, "docs", "keel.md"))
    ) {
      return dir
    }
    const parent = dirname(dir)
    if (parent === dir) {
      throw new Error("repo root not found from " + from)
    }
    dir = parent
  }
}
