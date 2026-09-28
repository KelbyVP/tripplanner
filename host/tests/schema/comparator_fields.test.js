/**
 * Structural gate: no comparator reads a field its collection does not have.
 *
 * WHY THIS EXISTS
 * ---------------
 * `host/tools/export-caption-bundle-lib.mjs` picks the winning caption per
 * `subject_key|role` by sorting on `updated || created`, newest first. The
 * `captions` collection has neither field. `define()`
 * (host/pb_hooks/collection_rules.js:78-84) never adds autodate, and the only
 * autodate in the whole repo comes from the stray
 * `host/pb_migrations/1786677406_updated_artworks.js`, which patches exactly one
 * collection. So every comparison returned 0, V8's stable sort preserved
 * `[].concat(published, approved)`, a stale published row took the slot, and
 * the regenerated caption was marked superseded.
 *
 * Every test passed, because eight fixture files fabricated `created` and
 * `updated` on rows that cannot carry them.
 *
 * A comparator reading a field its collection lacks is the general shape of
 * that defect. This test derives the schema mechanically and checks every
 * comparator against it, so the next twin fails the day it is written.
 *
 * HOW IT WORKS
 * ------------
 * Two mechanical halves and one declared join.
 *
 *   1. `derive_fields.js` REPLAYS every migration UP step against an in-memory
 *      stand-in for the PocketBase app and reports what fields each collection
 *      actually has. Nobody maintains a schema list; a migration change is
 *      picked up the moment it lands. Pure -- no server, no port, no pb_data.
 *
 *   2. `comparator_scan.js` finds every `.sort(` site under `host/pb_hooks/` and
 *      `host/tools/` and extracts the property names each comparator reads off its
 *      two parameters. Nobody maintains a comparator list either.
 *
 *   3. BINDINGS says, per site, WHICH collection that comparator orders. This
 *      is the one hand-written part, and it is fenced: the test asserts set
 *      equality against the census in both directions AND asserts the recorded
 *      field list still matches what the scanner reads. A new comparator, a
 *      moved comparator, or a comparator that starts reading a new field all
 *      fail until someone classifies them -- which is the moment the field
 *      check runs. That is what makes this catch the general case rather than
 *      just this one bug.
 *
 * WHAT IT DOES NOT COVER -- stated plainly, not papered over
 * ---------------------------------------------------------
 *   - Binding a comparator to a collection is declared, not inferred. Rows
 *     reach `pickPublishSet(rows)` as a bare parameter; proving which
 *     collection they came from is interprocedural dataflow, and this repo has
 *     no JS parser in its dependency tree. The census is mechanical; only the
 *     join is by hand. A wrong binding is possible; a MISSING one is not.
 *   - Only `.sort(` sites are censused. A comparator reached indirectly is
 *     picked up when the scanner can resolve the name, and otherwise must be
 *     declared in INDIRECT_COMPARATORS, where its fields are still extracted
 *     mechanically from the named declaration.
 *   - `Math.min`/`Math.max`/`reduce` pickers are not comparators and are out.
 *   - The scanner is a lexical scan, not a parser. It fails loudly on anything
 *     it cannot bracket-match rather than reporting an empty field list.
 *   - `users` is seeded, not derived: migration 001 finds PocketBase's built-in
 *     auth collection rather than creating it.
 */

import test from "node:test"
import assert from "node:assert/strict"

import { deriveCollectionFields } from "./derive_fields.js"
import {
  scanComparators,
  scanNamedFunctions,
  comparatorSourceRoots,
} from "./comparator_scan.js"

/**
 * Every `.sort(` site in pb_hooks/ and host/tools/, keyed `<file>#<ordinal>`.
 *
 *   collection: the collection whose rows this comparator orders, or an array
 *               of them when one shared comparator orders both assets, or null.
 *   fields:     the property names the scanner must still read there.
 *   why:        required when collection is null -- what it sorts instead.
 *   comparator: optional; a named function that supplies the comparison, for a
 *               site like `.sort(cmp)` where `cmp` arrives as a parameter.
 *
 * A projected plain object counts as its collection when the projection is
 * faithful (same field names, same meaning). That is the point: the projection
 * is exactly where a field that does not exist gets invented.
 */
const BINDINGS = {
  // ---- host/pb_hooks ----
  // stableStringify moved to hash_lib.js: artwork_prompt_lib.js and
  // caption_lib.js held a byte-identical copy of it, and a prompt_hash that
  // drifts between the twins is the autodate class again. One site now.
  "host/pb_hooks/hash_lib.js#0": {
    collection: null,
    fields: [],
    why: "stableStringify sorts an object's own key names, not rows",
  },
  "host/pb_hooks/license_lib.js#0": {
    collection: null,
    fields: [],
    why: "licenseKeys sorts the licence names of a table, not rows",
  },
  "host/pb_hooks/reference_lib.js#0": {
    collection: "facts",
    fields: ["key", "observed_on", "source"],
    why: "projectFacts orders the facts the reference route returns for one subject",
    totalOrder:
      "the route projects facts for ONE subject_ref and returns them to a " +
      "reader; two facts identical in key, observed_on and source name the " +
      "same value from the same source on the same day, so which one comes " +
      "first is not a decision anything downstream can act on. No id survives " +
      "projectFact - the client is given a value, never a row to write back",
  },
  "host/pb_hooks/intown_lib.js#0": {
    collection: "days",
    fields: ["date"],
    why: "groupWindows orders the trip's day rows so ashore windows form in date order",
    totalOrder:
      "groupWindows groups CONSECUTIVE calendar dates into one window per " +
      "place; two days with the same date are the same calendar day, land in " +
      "the same window either way, and no field of the resulting window row " +
      "records their relative order, so a tie is unobservable in the output",
  },
  "host/pb_hooks/sync_lib.js#0": {
    collection: null,
    fields: [],
    why: "decideRow walks the CHANGED FIELD NAMES of one envelope, not rows",
  },
  "host/pb_hooks/sync_lib.js#1": {
    collection: null,
    fields: [],
    why: "decideRow sorts the field names it proposed on, not rows",
  },
  "host/pb_hooks/sync_lib.js#2": {
    collection: null,
    fields: [],
    why: "contestedAfter sorts contested field names, not rows",
  },
  "host/pb_hooks/caption_lib.js#0": {
    collection: "days",
    fields: ["date", "id"],
    why: "seaRun orders the trip's sibling days",
  },
  "host/pb_hooks/caption_lib.js#1": {
    collection: "occasions",
    fields: ["id", "start"],
    why: "sortOccasions orders a day's occasions for the caption facts snapshot",
  },
  "host/pb_hooks/cash_planner_lib.js#0": {
    collection: null,
    fields: [],
    why: "sorts banknote denominations, which are numbers",
  },
  "host/pb_hooks/cash_planner_lib.js#1": {
    collection: null,
    fields: [],
    why: "sorts country codes, which are strings",
  },
  "host/pb_hooks/cash_planner_lib.js#2": {
    collection: null,
    fields: [],
    why: "sorts currency codes, which are strings",
  },
  "host/pb_hooks/cash_planner_lib.js#3": {
    collection: null,
    fields: [],
    why: "sorts scope ids, which are strings",
  },
  "host/pb_hooks/entry_rules_lib.js#0": {
    collection: "days",
    fields: ["date", "id"],
    why: "resolveRegimeVisits orders the trip's days before walking the calendar",
  },
  "host/pb_hooks/entry_rules_lib.js#1": {
    collection: null,
    fields: ["firstEntryDate", "regimeId"],
    why: "sorts derived regime-visit summaries; firstEntryDate and regimeId are computed, not stored",
  },
  "host/pb_hooks/packing_helpers.js#0": {
    collection: null,
    fields: [],
    why: "sorts colour-base names by tally, which are strings",
  },
  "host/pb_hooks/packing_helpers.js#1": {
    collection: null,
    fields: ["date", "key", "label", "start"],
    why: "sorts occasion VIEWS that fold in the parent day's date and a derived natural key, so it is not a faithful projection of any one collection",
  },
  "host/pb_hooks/packing_stages.js#0": {
    collection: "items",
    fields: ["category", "id", "name"],
    comparator: "cmpItem",
    why: "pickBest receives lib.cmpItem at every call site; it orders wrapped item rows",
  },
  "host/pb_hooks/packing_stages.js#1": {
    collection: "items",
    fields: ["id", "name"],
    why: "orders wrapItem projections of item rows when choosing a formality candidate",
  },
  "host/pb_hooks/reminders_lib.js#0": {
    collection: null,
    fields: [],
    why: "sorts lead-day offsets, which are numbers",
  },
  "host/pb_hooks/reminders_lib.js#1": {
    collection: "tasks",
    fields: ["concern_key", "fire_date"],
    why: "orders the notices the reminder engine upserts as task rows",
    totalOrder:
      "concern_key carries idx_tasks_concern, the unique index created by " +
      "006_unique_concern_key.js, so no two notices in this list can compare " +
      "equal. These rows are also built by the engine and have no id yet -- " +
      "they are upserted after this sort, not read back.",
  },
  "host/pb_hooks/scope_lib.js#0": {
    collection: null,
    fields: [],
    why: "sorts visible_peers user ids, which are strings",
  },
  "host/pb_hooks/timeline_lib.js#0": {
    collection: "occasions",
    fields: ["id", "label", "start"],
    why: "sortOccasions orders a day's occasions for the timeline",
  },
  "host/pb_hooks/timeline_lib.js#1": {
    collection: "days",
    fields: ["date", "id"],
    why: "buildTripTimeline orders the trip's days",
  },

  // ---- tools ----
  "host/tools/orphan-audit.mjs#0": {
    collection: null,
    fields: ["collection", "field"],
    why:
      "relationsToAudit orders the rows of the delete-outcome TABLE by " +
      "collection and field, so the report reads the same way twice. These " +
      "are not record fields and there is no collection to key an id against",
  },
  "host/tools/asset-export-lib.mjs#0": {
    collection: ["artworks", "captions", "walks"],
    fields: ["created", "id"],
    why: "pickPublishSet picks the newest asset per subject_key|role, for ALL THREE bundles from one implementation (invariant I3) -- the walk exporter re-exports nothing of it, so this is the only publish order its manifest has",
  },
  "host/tools/asset-lease-lib.mjs#0": {
    collection: ["artworks", "captions", "walks"],
    fields: ["created", "id"],
    why: "pickRequested leases the asset queue oldest first, for ALL THREE workers from one implementation (invariant I3) -- the walk worker re-exports nothing of it, so this is the only comparator its queue has",
  },
  "host/tools/asset-review-lib.mjs#0": {
    collection: null,
    fields: [],
    why: "formatSummary sorts status names in a tally, which are strings -- and now sorts them ONCE: the artwork and caption review twins re-export this one rather than each holding a copy",
  },
  "host/tools/artwork-request-lib.mjs#0": {
    collection: "artworks",
    fields: ["attempt", "id"],
    why: "picks the highest-attempt prior artwork row, id descending when several share an attempt",
  },
  "host/tools/export-walk-bundle-lib.mjs#0": {
    collection: null,
    fields: [],
    why: "sorts the distinct method_version strings the published rows carry, to name them in one failure message; it orders no rows -- the walk publish order is asset-export-lib.pickPublishSet",
  },
  "host/tools/coverage-branches.mjs#0": {
    collection: null,
    fields: [],
    why: "readCoverageDir sorts the coverage FILE NAMES it is about to read, not rows",
  },
  "host/tools/coverage-branches.mjs#1": {
    collection: null,
    fields: [],
    why: "branchTotals sorts the repo-relative source paths it reports, not rows",
  },
  "host/tools/content-manifest-lib.mjs#0": {
    collection: null,
    fields: [],
    why: "hashSortedIds sorts id strings",
  },
  "host/tools/content-manifest-lib.mjs#1": {
    collection: null,
    fields: ["name"],
    why: "sorts PocketBase collection metadata, not rows of a collection",
  },
  "host/tools/content-manifest-lib.mjs#2": {
    collection: null,
    fields: ["name"],
    why: "sorts per-collection manifest snapshots, not rows of a collection",
  },
  "host/tools/lib/append-only.mjs#0": {
    collection: null,
    fields: [],
    why: "deleteOffenders sorts the collection names it matched, not rows",
  },
  "host/tools/lib/append-only.mjs#1": {
    collection: null,
    fields: [],
    why: "deleteOffenders sorts its own report lines, not rows",
  },
  "host/tools/migrate-up.mjs#0": {
    collection: null,
    fields: [],
    why: "libsOnlyFiles sorts the lib FILENAMES it will copy for a libs-only migrate, not rows",
  },
  "host/tools/serve-guard.mjs#0": {
    collection: null,
    fields: [],
    why: "migrationFilesOn sorts the migration FILENAMES on disk so the refusal lists them in the order PocketBase would apply them, not rows",
  },
  "host/tools/lib/ops-deploy-list.mjs#0": {
    collection: null,
    fields: [],
    why: "requireClosure sorts the hook FILENAMES the deploy walk reached, which are strings on disk, not rows of a collection",
  },
  "host/tools/seed-escape-deadlines.mjs#0": {
    collection: "days",
    fields: ["date"],
    why: "orders the seeded day projections by calendar date",
    totalOrder:
      "the projection at host/tools/seed-escape-deadlines.mjs:217 keeps only " +
      "{date, country, kind} and drops id, so there is no id to break a tie " +
      "with. The seeder writes one day row per calendar date, and the sorted " +
      "list is only read as a date-ordered calendar, never to pick a winner.",
  },
  "host/tools/sync-pack-twin.mjs#0": {
    collection: null,
    fields: [],
    why: "stableStringify sorts an object's own key names, not rows",
  },
  "host/tools/verify-prod.mjs#0": {
    collection: null,
    fields: [],
    why: "hashIds sorts id strings",
  },
  "host/tools/verify-prod.mjs#1": {
    collection: null,
    fields: [],
    why: "sorts manifest collection names, which are strings",
  },
  "host/tools/verify-prod.mjs#2": {
    collection: null,
    fields: [],
    why: "sorts collection names for a stable comparison order",
  },
}

const siteKey = (s) => s.file + "#" + s.index

test("schema derives from the migrations, not from a hand-kept list", () => {
  const { collections, migrationFiles } = deriveCollectionFields()

  assert.ok(
    migrationFiles.length >= 12,
    "expected the pb_migrations tree to be replayed, saw " + migrationFiles.length + " files"
  )
  // Anchors, not a transcript: the two collections this gate is really about
  // must come out of the replay, with the fields their migrations declare.
  assert.ok(collections.has("captions"), "011_captions.js should create captions")
  assert.ok(collections.has("artworks"), "010_artworks.js should create artworks")
  assert.ok(
    collections.get("captions").includes("subject_key"),
    "captions should carry subject_key from 011"
  )
  assert.ok(
    collections.get("artworks").includes("subject_key"),
    "artworks should carry subject_key from 010"
  )
  // define() gives every scoped collection these two; if the replay lost them
  // it is producing short field lists and every check below passes falsely.
  for (const name of ["captions", "artworks", "days", "occasions", "tasks"]) {
    assert.ok(
      collections.get(name).includes("scope"),
      name + " should carry the define() scope field"
    )
    assert.ok(
      collections.get(name).includes("created_by"),
      name + " should carry the define() created_by field"
    )
  }
})

test("every comparator in pb_hooks and tools is classified", () => {
  const sites = scanComparators(comparatorSourceRoots())
  assert.ok(sites.length > 0, "the comparator scan found nothing, so it is broken")

  const found = new Set(sites.map(siteKey))
  const declared = new Set(Object.keys(BINDINGS))

  const unclassified = [...found].filter((k) => !declared.has(k)).sort()
  const stale = [...declared].filter((k) => !found.has(k)).sort()

  assert.deepEqual(
    unclassified,
    [],
    "new or moved comparators are not classified in BINDINGS. Say which collection " +
      "each one orders (or null plus a `why`), so the field check can run:\n  " +
      unclassified
        .map((k) => {
          const s = sites.find((x) => siteKey(x) === k)
          return k + " (line " + s.line + ") reads " + JSON.stringify(s.fields)
        })
        .join("\n  ")
  )
  assert.deepEqual(
    stale,
    [],
    "BINDINGS names comparators that no longer exist: " + stale.join(", ")
  )

  for (const site of sites) {
    const binding = BINDINGS[siteKey(site)]
    assert.ok(binding.why, siteKey(site) + " needs a `why`")
    if (binding.comparator) continue
    assert.deepEqual(
      site.fields,
      binding.fields,
      siteKey(site) +
        " (line " +
        site.line +
        ") now reads " +
        JSON.stringify(site.fields) +
        " but BINDINGS records " +
        JSON.stringify(binding.fields) +
        ". Re-check which collection it orders before updating this."
    )
    assert.equal(
      site.computed,
      false,
      siteKey(site) +
        " (line " +
        site.line +
        ") indexes its rows with a computed key, so the fields it reads cannot be" +
        " determined statically. Read a named field instead."
    )
  }
})

/**
 * Defect C46, made structural.
 *
 * The absent-field check above catches a comparator that reads a field nothing
 * ever writes. It does NOT catch the tail of the same defect: a comparator that
 * reads a field which exists but is not UNIQUE. `012_autodate.js` back-fills
 * `created = updated = '1970-01-01 00:00:00.000Z'` on every row that predates
 * it, so after the field check goes green two legacy rows still compare equal,
 * every comparison returns 0, and V8's stable sort hands the decision to
 * whatever order PocketBase happened to return. A stale published caption can
 * still keep its subject_key|role slot, silently -- the same failure, one layer
 * down.
 *
 * A comparator that orders ROWS of a collection must therefore be a TOTAL order
 * on those rows. `id` is the only field the schema guarantees unique for every
 * collection, so reading `id` is the mechanical proof. A comparator that cannot
 * reach an id -- a projection that dropped it, or rows built in memory and not
 * yet written -- must say so in `totalOrder` and cite what makes a tie
 * impossible or unobservable.
 *
 * `totalOrder` rots like DIVERGENT does: once a comparator reads `id`, its
 * exemption is dead and fails, so the allowlist cannot outlive its reason.
 */
test("every comparator that orders rows has a deterministic tiebreak", () => {
  const sites = scanComparators(comparatorSourceRoots())
  const named = scanNamedFunctions(comparatorSourceRoots())

  const ties = []
  const staleExemptions = []
  for (const site of sites) {
    const binding = BINDINGS[siteKey(site)]
    if (!binding || !binding.collection) continue

    let fields = site.fields
    if (binding.comparator) {
      const decls = (named.get(binding.comparator) || []).filter(
        (d) => d.params.length === 2
      )
      if (decls.length === 1) fields = decls[0].fields
    }

    const readsId = fields.includes("id")
    if (readsId) {
      if (binding.totalOrder) staleExemptions.push(siteKey(site))
      continue
    }
    if (typeof binding.totalOrder === "string" && binding.totalOrder.length > 60) {
      continue
    }
    ties.push({
      where: site.file + ":" + site.line,
      key: siteKey(site),
      fields,
      why: binding.why,
    })
  }

  assert.deepEqual(
    staleExemptions,
    [],
    "these comparators now read `id`, so their `totalOrder` exemption has " +
      "outlived its reason and must be deleted: " + staleExemptions.join(", ")
  )

  const report = ties
    .map(
      (t) =>
        "  " +
        t.key +
        "  -- " +
        t.where +
        " orders rows on " +
        JSON.stringify(t.fields) +
        " (" +
        t.why +
        ") and nothing breaks a tie"
    )
    .join("\n")

  assert.deepEqual(
    ties.map((t) => t.key),
    [],
    "these comparators order rows of a collection with no deterministic " +
      "tiebreak. Two rows that compare equal are ordered by whatever the " +
      "caller happened to build, which is defect C46. Add `id` as the FINAL " +
      "tiebreak (see host/tools/lib/row-order.mjs), or give the binding a " +
      "`totalOrder` citation saying why a tie is impossible here:\n" +
      report
  )
})

test("no comparator reads a field absent from the collection it sorts", () => {
  const { collections } = deriveCollectionFields()
  const sites = scanComparators(comparatorSourceRoots())
  const named = scanNamedFunctions(comparatorSourceRoots())

  const violations = []
  for (const site of sites) {
    const binding = BINDINGS[siteKey(site)]
    if (!binding || !binding.collection) continue

    const bound = Array.isArray(binding.collection)
      ? binding.collection
      : [binding.collection]
    for (const name of bound) {
      assert.ok(
        collections.get(name),
        siteKey(site) + " is bound to '" + name + "', which no migration creates"
      )
    }

    let fields = site.fields
    if (binding.comparator) {
      const decls = (named.get(binding.comparator) || []).filter((d) => d.params.length === 2)
      assert.equal(
        decls.length,
        1,
        siteKey(site) +
          " names comparator '" +
          binding.comparator +
          "', which should resolve to exactly one two-parameter declaration; found " +
          decls.length
      )
      fields = decls[0].fields
      assert.deepEqual(
        fields,
        binding.fields,
        siteKey(site) +
          " comparator '" +
          binding.comparator +
          "' now reads " +
          JSON.stringify(fields) +
          " but BINDINGS records " +
          JSON.stringify(binding.fields)
      )
    }

    for (const name of bound) {
      const schema = collections.get(name)
      for (const field of fields) {
        if (schema.includes(field)) continue
        violations.push({
          where: site.file + ":" + site.line,
          collection: name,
          field,
          why: binding.why,
        })
      }
    }
  }

  const report = violations
    .map(
      (v) =>
        "  " +
        v.collection +
        "/" +
        v.field +
        "  -- " +
        v.where +
        " sorts on it (" +
        v.why +
        ") but no migration ever adds it to '" +
        v.collection +
        "'"
    )
    .join("\n")

  assert.deepEqual(
    violations.map((v) => v.collection + "/" + v.field).sort(),
    [],
    "comparators read fields their collection does not have. Every comparison ties," +
      " so the order is whatever the caller happened to build:\n" +
      report
  )
})
