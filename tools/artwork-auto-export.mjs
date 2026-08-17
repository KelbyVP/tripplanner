/**
 * After a worker queue pass, export approved/published art and stamp the fixture.
 * Does not approve or request rows.
 */
import path from "node:path"
import { fileURLToPath } from "node:url"
import {
  runExport as defaultRunExport,
  writeStampedFixture as defaultWriteStampedFixture,
  scopedStampInputs,
} from "./export-artwork-bundle-lib.mjs"
import { convertToDeliverWebp } from "./artwork-convert-image.mjs"
import { requireScope, scopedDestDir } from "./pipeline/publish.mjs"

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), "..")

export const DEFAULT_DEST_DIR = path.join(root, "client", "assets", "artwork")
export const DEFAULT_FIXTURE_PATH = path.join(
  root,
  "client",
  "fixtures",
  "escape_day6.json"
)

function issueList(err) {
  return [String(err && err.message ? err.message : err)]
}

export async function exportAfterQueue({
  processed,
  dryRun,
  pb,
  destDir,
  fixturePath,
  convertImage,
  downloadImage,
  runExport,
  writeStampedFixture,
  scope,
} = {}) {
  try {
    requireScope(scope)
  } catch (err) {
    return { ok: false, issues: issueList(err) }
  }
  if (dryRun || !processed || processed < 1) {
    return { ok: true, skipped: true }
  }
  const dest = destDir || scopedDestDir(DEFAULT_DEST_DIR, scope)
  const fixture = fixturePath || DEFAULT_FIXTURE_PATH
  const exportImpl = runExport || defaultRunExport
  const stampImpl = writeStampedFixture || defaultWriteStampedFixture
  try {
    const result = await exportImpl({
      pb,
      destDir: dest,
      dryRun: false,
      scope,
      downloadImage,
      convertImage: convertImage || convertToDeliverWebp,
    })
    if (!result || !result.ok) {
      return {
        ok: false,
        issues: (result && result.issues) || ["export failed"],
      }
    }
    const rawDays = await pb.collection("days").getFullList()
    const live = await pb.collection("artworks").getFullList({
      filter: 'status = "published" || status = "approved"',
    })
    const stampedRows = scopedStampInputs(rawDays, live, scope)
    const stamped = stampImpl(fixture, stampedRows.days, stampedRows.artworks)
    if (stamped && stamped.ok === false) {
      return { ok: false, issues: [stamped.error || "fixture stamp failed"] }
    }
    return { ok: true, export: result, stamped }
  } catch (err) {
    return { ok: false, issues: issueList(err) }
  }
}
