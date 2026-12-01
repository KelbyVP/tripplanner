/**
 * The derivation engine, seen through the shape the two deleted enqueue
 * libraries used to expose.
 *
 * days_artwork_lib.js and occasions_artwork_lib.js were 179 identical lines out
 * of 221. They are gone (invariant I3). Every assertion the suites made about
 * them still runs, unchanged, against pb_hooks/pipeline/ — only the module
 * that answers them moved. Parameterising by subject collection is the point:
 * one call shape, two subjects, no second file.
 */
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const hooksDir = join(root, "host/pb_hooks")

const engine = require(join(hooksDir, "pipeline/enqueue.js"))
const resolveLib = require(join(hooksDir, "pipeline/resolve.js"))
const coalesce = require(join(hooksDir, "pipeline/coalesce.js"))
const descriptors = require(join(hooksDir, "pipeline/descriptors.js"))
const defaultCatalog = require(join(hooksDir, "catalog.js"))
const defaultPrompt = require(join(hooksDir, "assets/artwork_prompt_lib.js"))

export const DESCRIPTOR = descriptors.ARTWORK_DESCRIPTOR
export const HOOKS_DIR = hooksDir

export function libFor(subject) {
  return {
    LIVE_STATUSES: DESCRIPTOR.liveStatuses,
    project: (record) => resolveLib.project(record, defaultCatalog.ARTWORK_OF[subject]),
    // The projection plus the subjectKey fields that live on the parent - the
    // row the engine actually keys on since TDD step 2.7 put `date` in the
    // occasion key.
    keyedRow: (app, record) =>
      engine.keyedRow(app, record, defaultCatalog.ARTWORK_OF[subject]),
    thinCreateBody: (row) => engine.thinCreateBody(DESCRIPTOR, subject, row),
    liveDuplicateExists: (rows, key, role) =>
      coalesce.liveDuplicateExists(
        rows,
        key,
        role || DESCRIPTOR.role,
        DESCRIPTOR.liveStatuses
      ),
    shouldRequest: (row, spec, liveRows, previous) =>
      engine.shouldRequest(DESCRIPTOR, subject, row, spec, liveRows, previous, defaultPrompt),
    enqueue: (app, record, previousRecord, promptLib, catalog) =>
      engine.enqueue(app, DESCRIPTOR, subject, record, previousRecord, {
        promptLib: promptLib || defaultPrompt,
        catalog: catalog || defaultCatalog,
      }),
  }
}
