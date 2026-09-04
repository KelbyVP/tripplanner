/**
 * EXPORT_OF: what every host/tools/ entry point may carry out of a scope.
 * TDD step 2.6, gaps C17a and C17b, invariant I6.
 *
 * WHAT WAS WRONG
 * --------------
 * Every tool authenticates as `_superusers`, which sees every row in every
 * scope, and the three export libraries then read `artworks`, `captions` and
 * `walks` with no scope filter at all and wrote the result into
 * `client/assets/`. Nothing in the tree said which scope a bundle came from,
 * and nothing stopped one from carrying two. That is invariant I6 - no derived
 * artifact crosses a scope boundary - with no enforcement behind it.
 *
 * It has not bitten yet only because production holds one trip. The moment a
 * second scope exists, a bundle silently merges them, and a merged bundle is
 * exactly the accident `docs/product-spec.md` calls permanent: a person cannot
 * unsee a row.
 *
 * THE TABLE
 * ---------
 * Every CLI entry point under `host/tools/` is named here with a class and a
 * reason. `host/tests/tools/export_of.test.js` fails the gate when a tool is
 * added and not classified, when a name here is not on disk, or when a
 * `required` tool does not actually parse `--scope`. An allowlist nobody has
 * to update is an allowlist that stops meaning anything.
 *
 *   required   writes a client artifact out of scope-bearing rows. Must be
 *              told which scope, and must filter every read by it.
 *   pipeline   reads or writes scope-bearing rows and exports nothing. The
 *              row stays where it was written, so nothing crosses a boundary;
 *              these are named rather than called `never` so the distinction
 *              is visible, and each says what it touches.
 *   never      cannot reach a scope-bearing row at all: pack twins, schema
 *              tooling, read-only probes.
 */

export const SCOPE_CLASSES = ["required", "pipeline", "never"]

export const EXPORT_OF = {
  // ---- required: these three write client/assets/ out of live rows ----
  "export-artwork-bundle.mjs": {
    scope: "required",
    why: "writes client/assets/artwork out of artworks, days and occasions",
  },
  "export-caption-bundle.mjs": {
    scope: "required",
    why: "writes client/assets/captions out of captions",
  },
  "export-walk-bundle.mjs": {
    scope: "required",
    why: "writes client/assets/leaveby out of walks",
  },
  "artwork-worker.mjs": {
    scope: "required",
    why:
      "renders into the artworks row it leased AND runs artwork-auto-export " +
      "after each pass, which writes client/assets/artwork and stamps the fixture",
  },

  // ---- pipeline: scope-bearing rows in, no artifact out ----
  "artwork-request.mjs": { scope: "pipeline", why: "creates artworks rows in place" },
  "artwork-review.mjs": { scope: "pipeline", why: "moves artworks status in place" },
  "artwork-reproduce.mjs": { scope: "pipeline", why: "re-derives a prompt hash, writes nothing" },
  "caption-request.mjs": { scope: "pipeline", why: "creates captions rows in place" },
  "caption-review.mjs": { scope: "pipeline", why: "moves captions status in place" },
  "caption-worker.mjs": { scope: "pipeline", why: "writes text into the captions row it leased" },
  "caption-reproduce.mjs": { scope: "pipeline", why: "re-derives a prompt hash, writes nothing" },
  "walk-request.mjs": { scope: "pipeline", why: "creates walks rows in place" },
  "walk-review.mjs": { scope: "pipeline", why: "moves walks status in place" },
  "walk-worker.mjs": { scope: "pipeline", why: "writes minutes into the walks row it leased" },
  "deliver-notices.mjs": {
    scope: "pipeline",
    why: "fans out by scope membership and appends notice_log rows in place",
  },
  "seed-artwork-client.mjs": { scope: "pipeline", why: "seeds a users row and its scope" },
  "seed-escape-artwork.mjs": { scope: "pipeline", why: "seeds artworks requests in place" },
  "seed-escape-packing.mjs": { scope: "pipeline", why: "seeds items and packing rows in place" },

  // ---- never: no scope-bearing row is reachable ----
  "orphan-audit.mjs": {
    scope: "never",
    why:
      "read-only probe for TDD step 1.15: counts rows whose parent id resolves " +
      "to nothing and writes only a report on stdout",
  },
  "artwork-cli-bootstrap.mjs": { scope: "never", why: "connects and parses argv" },
  "content-manifest.mjs": { scope: "never", why: "read-only probe; counts and id hashes only" },
  "verify-prod.mjs": { scope: "never", why: "read-only probe; rules, counts and id hashes" },
  "restore-rehearsal.mjs": { scope: "never", why: "restores a pb_data copy; reads no rows" },
  "migrate-up.mjs": { scope: "never", why: "applies schema migrations; reads no rows" },
  "fcm-send.mjs": { scope: "never", why: "posts a generic notification body to FCM" },
  "sync-artwork-styles.mjs": { scope: "never", why: "pack JSON to JS twin" },
  "sync-caption-facts.mjs": { scope: "never", why: "pack JSON to JS twin" },
  "sync-caption-voice.mjs": { scope: "never", why: "pack JSON to JS twin" },
  "sync-cash-defaults.mjs": { scope: "never", why: "pack JSON to JS twin" },
  "sync-entry-pack.mjs": { scope: "never", why: "pack JSON to JS twin" },
  "sync-pack-twin.mjs": { scope: "never", why: "the shared twin helper" },
  "sync-packing-climate.mjs": { scope: "never", why: "pack JSON to JS twin" },
  "sync-walk-methods.mjs": { scope: "never", why: "pack JSON to JS twin" },
  "sync-timeline.mjs": { scope: "never", why: "pack JSON to JS twin" },
  "sync-vocabulary.mjs": { scope: "never", why: "pack JSON to JS twin" },
  "sync-task-policy.mjs": { scope: "never", why: "pack JSON to JS twin" },
  "sync-packing-attributes.mjs": { scope: "never", why: "pack JSON to JS twin" },
}

/** The declared class, or "" when the tool is not in the table. */
export function scopeClassOf(tool) {
  const row = EXPORT_OF[tool]
  return row ? row.scope : ""
}

/**
 * The scope id a `required` tool was given, or a refusal.
 *
 * Fail closed and say the tool's own name: a bundle exported without a scope
 * is the defect, so there is no default and no "all scopes" spelling.
 */
export function requireScope(argv, tool) {
  if (scopeClassOf(tool) !== "required") {
    return { ok: false, error: tool + " does not take --scope" }
  }
  const found = parseScopeArg(argv)
  if (!found) {
    return {
      ok: false,
      error:
        tool +
        " requires --scope <scope id>: an export must name the scope it " +
        "carries, so a bundle can never merge two (invariant I6)",
    }
  }
  return { ok: true, scope: found }
}

/** `--scope=<id>` or `--scope <id>`; the first wins, empty is not a value. */
export function parseScopeArg(argv) {
  const args = argv || []
  for (let i = 0; i < args.length; i++) {
    const arg = String(args[i])
    if (arg.startsWith("--scope=")) {
      const value = arg.slice("--scope=".length).trim()
      if (value) return value
      continue
    }
    if (arg === "--scope") {
      const value = String(args[i + 1] == null ? "" : args[i + 1]).trim()
      if (value && !value.startsWith("--")) return value
    }
  }
  return ""
}

/**
 * A PocketBase filter narrowed to one scope.
 *
 * The scope clause is appended, never merged into the caller's string, so a
 * caller cannot accidentally widen it with an `||`: `a || b` becomes
 * `(a || b) && scope = "..."`.
 */
export function andScope(filter, scopeId) {
  const scope = String(scopeId || "").trim()
  if (!scope) throw new Error("andScope needs a scope id")
  const clause = 'scope = "' + scope.replace(/"/g, '\\"') + '"'
  const base = String(filter || "").trim()
  return base ? "(" + base + ") && " + clause : clause
}
