/**
 * Repo root for Node tests after the Keel refile.
 * Walks up from this file until CMakeLists.txt and docs/keel.md sit together,
 * so a test that moved one directory deeper cannot silently resolve to host/.
 */
import { existsSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

export function repoRoot() {
  let dir = dirname(fileURLToPath(import.meta.url))
  for (;;) {
    if (
      existsSync(join(dir, "CMakeLists.txt")) &&
      existsSync(join(dir, "docs", "keel.md"))
    ) {
      return dir
    }
    const parent = dirname(dir)
    if (parent === dir) {
      throw new Error("repo root not found (need CMakeLists.txt and docs/keel.md)")
    }
    dir = parent
  }
}
