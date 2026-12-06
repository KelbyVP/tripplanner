/**
 * Refuse to serve while a migration on disk has never been applied.
 *
 * WHY THIS EXISTS (gap C16's residual)
 * ------------------------------------
 * PocketBase applies pending migrations on `serve`, so a restart IS the
 * migration event. That is the shape that held production down for about two and a
 * half minutes on 2026-08-25: pipeline/contract.js asserts every descriptor
 * against the live schema at boot and fails closed, so the hook set copied
 * beside migration 015 refused to boot - and the boot it was refusing was the
 * only boot that would have run 015. host/tools/migrate-up.mjs and the deploy
 * order in docs/SESSION-HANDOFF-2026-08-25.md fixed the PROCEDURE. This fixes
 * the MECHANISM: the production start paths now ask this tool first, and a
 * pending migration stops the serve before it happens.
 *
 * REFUSE, NEVER APPLY. Applying the pending migrations here would close the
 * gap too, and it is the wrong trade: that is unattended DDL on the production
 * database, taken at whatever hour the box reboots, with no backup step and no
 * rollback (C26 - rollback is a pb_data restore, never `migrate down`). A
 * refusal costs an outage the operator is already causing; an unattended
 * migrate costs a database nobody snapshotted.
 *
 * FAIL CLOSED. Every path that cannot answer "nothing is pending" answers
 * "do not serve": no data.db, no _migrations table, an unreadable database, a
 * missing migrations directory. An unreadable _migrations is not evidence that
 * the schema is current, and treating it as one restores the whole mechanism.
 *
 * The local spin-up (tools/verify.ps1, host/tools/run-local.ps1) deliberately does
 * NOT call this: those serve a hermetic scratch data dir where every migration
 * is pending by construction and letting serve apply them is the point.
 *
 * Usage (paths on the destination machine):
 *   node serve-guard.mjs --data <pb_data> [--migrations <pb_migrations>]
 * Exit 0 = safe to serve. Exit 1 = do not serve; stdout says why.
 */
import { existsSync, readdirSync, statSync } from "node:fs"
import { join } from "node:path"
import { DatabaseSync } from "node:sqlite"
import { repoRoot } from "./lib/repo-root.mjs"

const root = () => repoRoot()

/**
 * Every migration FILE PocketBase would consider, as sorted base names.
 *
 * Top level only, `.js` only: that is what PocketBase itself loads from a
 * migrations directory, and a guard that counted more files than the server
 * does would refuse a start for a file the server was never going to apply.
 */
export function migrationFilesOn(migrationsDir) {
  if (!existsSync(migrationsDir)) {
    throw new Error("migrations dir missing at " + migrationsDir)
  }
  return readdirSync(migrationsDir)
    .filter((name) => name.endsWith(".js"))
    .filter((name) => statSync(join(migrationsDir, name)).isFile())
    .sort()
}

/**
 * The `file` column of `_migrations`, as a Set, read WITHOUT writing anything.
 *
 * The handle is read-only on purpose: the human path is
 * `register-and-start.ps1 -Restart`, which runs while the old instance is
 * still serving. Measured 2026-09-03 against a real pocketbase.exe 0.39.5
 * serving a scratch pb_data on loopback: a node:sqlite read-only handle opened
 * and read _migrations while it served.
 *
 * Returns {ok:true, applied} or {ok:false, reason} - never throws, because
 * every caller's answer to a throw is the same refusal and a scheduled task
 * has no console to print a stack trace to.
 */
export function readAppliedFiles(dataDir) {
  const dbPath = join(dataDir, "data.db")
  if (!existsSync(dbPath)) {
    return { ok: false, applied: new Set(), reason: "no data.db at " + dbPath }
  }
  let db = null
  try {
    db = new DatabaseSync(dbPath, { readOnly: true })
    const rows = db.prepare("SELECT file FROM _migrations").all()
    return { ok: true, applied: new Set(rows.map((r) => String(r.file))), reason: "" }
  } catch (err) {
    return {
      ok: false,
      applied: new Set(),
      reason: "cannot read _migrations from " + dbPath + ": " + err.message,
    }
  } finally {
    // `db` is null only when the open itself threw, and a handle that opened
    // closes: a swallowing try/catch here would be a branch nothing can reach.
    if (db) db.close()
  }
}

/**
 * The decision: {ok, pending, total, reason}.
 *
 * An applied row whose file is gone is NOT pending. History drift is
 * `pocketbase migrate history-sync`'s business, and refusing on it would
 * refuse every start after a migration was renamed while naming no action the
 * operator could take at a start.
 */
export function decidePending({ migrationsDir, dataDir, readApplied }) {
  const files = migrationFilesOn(migrationsDir)
  const read = (readApplied || readAppliedFiles)(dataDir)
  if (!read.ok) {
    return { ok: false, pending: [], total: files.length, reason: read.reason }
  }
  const pending = files.filter((name) => !read.applied.has(name))
  return { ok: pending.length === 0, pending, total: files.length, reason: "" }
}

/** One line the operator can act on, for a console and for pb-launcher.log. */
export function formatDecision(decision, { dataDir }) {
  if (decision.ok) {
    return (
      "OK serve-guard: " + decision.total + " migration(s) applied on " + dataDir +
      "; safe to serve."
    )
  }
  if (decision.pending.length > 0) {
    return (
      "REFUSE serve-guard: " + decision.pending.length + " migration(s) pending on " +
      dataDir + ": " + decision.pending.join(", ") +
      " - apply them first with: node migrate-up.mjs --data " + dataDir +
      " (serve must never be the migration event; gap C16)"
    )
  }
  return "REFUSE serve-guard: " + decision.reason
}

function parseFlags(argv) {
  const flags = {}
  for (let i = 0; i < argv.length; i += 2) {
    flags[argv[i]] = argv[i + 1]
  }
  return flags
}

export function mainArgs(argv) {
  const flags = parseFlags(argv)
  if (!flags["--data"]) {
    throw new Error("usage: node serve-guard.mjs --data <pb_data> [--migrations <pb_migrations>]")
  }
  return {
    dataDir: flags["--data"],
    migrationsDir: flags["--migrations"] || join(root(), "host", "pb_migrations"),
  }
}

/**
 * {code, text}. A missing migrations directory becomes a refusal here rather
 * than a throw: the caller is a scheduled task with no console, and an
 * unclassified stack trace is an exit code nobody reads.
 */
export function mainResult({ dataDir, migrationsDir, readApplied }) {
  let decision
  try {
    decision = decidePending({ dataDir, migrationsDir, readApplied })
  } catch (err) {
    decision = { ok: false, pending: [], total: 0, reason: err.message }
  }
  return { code: decision.ok ? 0 : 1, text: formatDecision(decision, { dataDir }) }
}

if (
  process.argv[1] &&
  import.meta.url === new URL("file://" + process.argv[1].replace(/\\/g, "/")).href
) {
  const result = mainResult(mainArgs(process.argv.slice(2)))
  console.log(result.text)
  process.exitCode = result.code
}
