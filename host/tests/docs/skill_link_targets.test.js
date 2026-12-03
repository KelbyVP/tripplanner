/**
 * Fleet and wave stay links into the fleet repo.
 *
 * WHY THIS EXISTS
 * ---------------
 * TripPlanner used to carry its own copies of the fleet and wave skills.
 * A copy drifts from the single source. The tree now stores two symlinks.
 * Nothing else checked the link target, so a later edit could replace either
 * link with a directory of markdown and the gate would stay green.
 *
 * The stored target is relative to the main checkout at D:\Projects\TripPlanner.
 * A nested worktree does not change the target string this test reads.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { lstatSync, readlinkSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()

const LINKS = {
  ".cursor/skills/fleet": "../../../fleet/skills/fleet",
  ".cursor/skills/wave": "../../../fleet/skills/wave",
}

describe("fleet and wave skills stay links", () => {
  for (const [rel, target] of Object.entries(LINKS)) {
    it(rel + " is a symlink to the fleet repo", () => {
      const full = join(root, rel)
      const st = lstatSync(full)
      assert.equal(st.isSymbolicLink(), true, rel + " is a copied tree, not a link")
      const got = readlinkSync(full).replace(/\\/g, "/")
      assert.equal(got, target)
    })
  }
})
