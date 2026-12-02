/**
 * Structural gate: the asset CLI twins run ONE implementation.
 *
 * WHY THIS EXISTS
 * ---------------
 * `artworks` got `created`/`updated` autodate fields and `captions` did not,
 * because the caption half of a hand-copied pair was copied incompletely and
 * nothing checked. Comparators tied, a stale published row beat a freshly
 * regenerated one, and captions could never republish -- silently. The tests
 * passed because the fixtures fabricated the missing fields.
 *
 * `host/tests/schema/comparator_fields.test.js` catches that defect after the fact,
 * at the field level. This file catches the SHAPE that produces it: two files
 * that hold the same function twice. A hand copy has its own function identity;
 * a shared implementation has one. So identity is the check.
 *
 * N-WAY, NOT PAIRWISE
 * -------------------
 * This scan was hard-coded to two twins: a `PAIRS` row named `artwork` and
 * `caption` as fields, and DIVERGENT was one flat map per group. That made the
 * one gate written to stop a third hand-copy the one gate that could not see a
 * third asset type -- and worse, a group-wide DIVERGENT entry cited for the
 * artwork/caption split would silently have excused the same name on an
 * artwork/walk split, which is a different claim about different code.
 *
 * So a group now carries `members: {}` and every UNORDERED PAIR of members runs
 * the whole check, with DIVERGENT keyed per pair ("artwork|caption"). A third
 * asset type is a member and a citation key -- data, not a rewrite. The same
 * generalization covers the hook-loader block below (LOADERS), because a tool
 * for a third asset type carrying its own createRequire block would otherwise
 * pass every gate in this file.
 *
 * The registration-script block at the bottom stays pairwise on purpose: the
 * scheduled task it guards exists for artwork and caption only.
 *
 * HOW IT WORKS
 * ------------
 * For each pair of members, import both modules, take the INTERSECTION of their
 * export names, and require every shared name to be either
 *
 *   (a) the same function object on both sides -- true only when both re-export
 *       from the shared module in host/tools/asset-*.mjs, or
 *   (b) named in DIVERGENT with the brief clause that says why the two sides
 *       genuinely differ.
 *
 * A newly hand-copied function lands in the intersection with two identities
 * and fails (a). A new export added to one side only never enters the
 * intersection, so this file says nothing about it -- that is deliberate; the
 * asymmetric case is what a twin is FOR. What it forbids is the same name
 * meaning two separately maintained bodies.
 *
 * DIVERGENT also rots: an entry naming something that is no longer in the
 * intersection fails, so the allowlist cannot outlive its reason.
 *
 * Identity alone has one hole: a DIVERGENT entry excuses a name from the
 * identity check, so a twin could park a whole hand-copied body behind a
 * citation and still pass. `leaseExpiry` sat in exactly that hole -- its
 * citation was true (10 minutes against 20) but the entire body was copied to
 * change one number. So each pair also has to IMPORT its shared engine: a
 * DIVERGENT export is allowed to be a per-side adapter, not a second
 * implementation, and an adapter has something to adapt.
 *
 * WHAT IT DOES NOT COVER -- stated plainly
 * ----------------------------------------
 *   - Two copies under DIFFERENT names (parseWorkerFlags vs
 *     parseCaptionWorkerFlags) never intersect. Brief 09 K15 requires that
 *     pair to differ, so this is the right answer there, but a copy hidden
 *     behind a rename elsewhere would slip through.
 *   - Identity proves shared code, not correct code.
 *   - ESM tools never load in goja, so PocketBase boot cannot see them. The
 *     gate (`tools/verify.ps1`) is the earliest moment this can run; the
 *     hook half is covered at boot by contract.assertAgainstSchema.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { existsSync, readFileSync, readdirSync } from "node:fs"
import { join } from "node:path"
import { pathToFileURL } from "node:url"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const load = (rel) => import(pathToFileURL(join(root, rel)).href)

/* ---------------------------------------------------------------------------
 * The scan, as pure functions over members and modules.
 *
 * They are exported so the shape can be checked against synthetic members that
 * have no files on disk -- a three-member group can be scanned before a third
 * twin exists.
 * ------------------------------------------------------------------------- */

/** Every unordered pair of member names, as sorted "left|right" keys. */
export function pairKeysOf(members) {
  const names = Object.keys(members).sort()
  const keys = []
  for (let i = 0; i < names.length; i += 1) {
    for (let j = i + 1; j < names.length; j += 1) keys.push(names[i] + "|" + names[j])
  }
  return keys
}

/** Export names a module publishes, minus `default`. */
export function exportNames(mod) {
  return Object.keys(mod)
    .filter((k) => k !== "default")
    .sort()
}

/** The names both modules export. Empty means the scan is looking at nothing. */
export function sharedNames(a, b) {
  const inA = new Set(exportNames(a))
  return exportNames(b).filter((n) => inA.has(n))
}

/** Shared names that are two separate objects and carry no citation. */
export function copiedExports(a, b, divergent) {
  return sharedNames(a, b).filter(
    (n) => !Object.prototype.hasOwnProperty.call(divergent, n) && a[n] !== b[n]
  )
}

/** Citations naming something THIS pair no longer shares. */
export function deadCitations(a, b, divergent) {
  const shared = new Set(sharedNames(a, b))
  return Object.keys(divergent)
    .filter((n) => !shared.has(n))
    .sort()
}

/** Members whose source does not import the group's shared engine. */
export function detachedMembers(group, read) {
  const specifier = "./" + group.shared.split("/").pop()
  return Object.values(group.members)
    .filter((rel) => !read(rel).includes('from "' + specifier + '"'))
    .sort()
}

/** Citations that are missing, not a string, or too short to be a reason. */
export function badCitations(divergent) {
  return Object.entries(divergent)
    .filter(([, why]) => typeof why !== "string" || why.length <= 30)
    .map(([name]) => name)
    .sort()
}

/**
 * Structural faults in a GROUPS row. A one-member group scans nothing and
 * reports green -- the NOT_YET_GATED shape this file exists to prevent -- and a
 * citation keyed to a pair that does not exist excuses nothing while looking
 * like it excuses something.
 */
export function groupShapeFaults(group) {
  const faults = []
  const keys = pairKeysOf(group.members)
  if (Object.keys(group.members).length < 2) {
    faults.push(
      group.name + ": needs at least two members; a one-member group gates nothing"
    )
  }
  for (const key of Object.keys(group.divergent || {})) {
    if (!keys.includes(key)) {
      faults.push(
        group.name + ": DIVERGENT key " + key + " names no pair of members"
      )
    }
  }
  return faults
}

/** The tools a LOADERS row is responsible for, out of a directory listing. */
export function loaderToolFiles(row, names) {
  const self = row.loader.split("/").pop()
  return names
    .filter((n) => n.endsWith(".mjs"))
    .filter((n) => n !== self)
    .filter(
      (n) =>
        row.prefixes.some((p) => n.startsWith(p)) || (row.exact || []).includes(n)
    )
    .sort()
}

/** Tools that require a hook module directly instead of going through the loader. */
export function loaderOffenders(row, files, read) {
  const offenders = []
  for (const name of files) {
    const src = read(name)
    for (const mod of Object.values(row.exports)) {
      const re = new RegExp("require\\([^)]*" + mod.replace(".", "\\.") + "")
      if (re.test(src)) offenders.push(name + " -> " + mod)
    }
  }
  return offenders
}

/**
 * The twin groups, and the shared names each PAIR of members is allowed to hold
 * twice. Every DIVERGENT value must cite the clause that makes the split real.
 *
 * `divergent` is keyed per unordered pair, never per group: `pickRequested`
 * diverging artwork<->caption says nothing about artwork<->walk, and a
 * group-wide key would excuse the second the moment the first was cited.
 * A third asset type is a member here, not an edit to the loop below.
 */
export const GROUPS = [
  {
    name: "worker-lib",
    shared: "host/tools/asset-lease-lib.mjs",
    members: {
      artwork: "host/tools/artwork-worker-lib.mjs",
      caption: "host/tools/caption-worker-lib.mjs",
      walk: "host/tools/walk-worker-lib.mjs",
    },
    divergent: {
      "artwork|walk": {
        processQueue:
          "The per-asset body is the asset physics: artwork renders once and " +
          "attaches a binary; walk asks one question and checks the answer " +
          "against walk_lib.minutesPresent. Both are adapters over runQueue.",
      },
      "caption|walk": {
        processQueue:
          "Caption runs the uniqueness-gated generateLoop (Brief 09 K25/K26); " +
          "a walk answer is right or wrong on its own, so it is asked once. " +
          "Both are adapters over runQueue.",
      },
      "artwork|caption": {
        pickRequested:
          "Brief 09 K25: the caption queue also skips prompt_source=override rows " +
          "and rows that already carry text; artwork has no such filter.",
        leaseExpiry:
          "Brief 09: the caption worker's fallback lease is 10 minutes " +
          "(--lease-minutes default), the artwork worker's is 20. Both are " +
          "adapters over asset-lease-lib.leaseExpiry, which takes the fallback " +
          "as its third argument; only that number differs.",
        processQueue:
          "The per-asset body is the asset physics: artwork renders once and " +
          "attaches a binary; caption runs the uniqueness-gated generateLoop " +
          "(K25/K26). Both are adapters over the shared runQueue.",
      },
    },
  },
  {
    name: "review-lib",
    shared: "host/tools/asset-review-lib.mjs",
    members: {
      artwork: "host/tools/artwork-review-lib.mjs",
      caption: "host/tools/caption-review-lib.mjs",
      walk: "host/tools/walk-review-lib.mjs",
    },
    divergent: {
      "artwork|walk": {
        canApprove:
          "Brief 09 K7 keeps the prompt libraries separate: the approval gate " +
          "reads a rendered image on one side and two whole in-bounds minute " +
          "counts with a basis sentence on the other.",
        reviewCommand:
          "Per-side closure from the shared makeReviewCommand: different " +
          "collection, different canApprove, and artwork's --list writes and " +
          "opens temp image files while walk's assembles a leave-by block.",
      },
      "caption|walk": {
        canApprove:
          "Brief 09 K7: caption's gate reads written text, walk's reads two " +
          "whole in-bounds minute counts and a basis sentence.",
        reviewCommand:
          "Per-side closure from the shared makeReviewCommand: caption passes " +
          "no --list hook at all, walk passes one that reads the day's " +
          "all-aboard time and derives the leave-by minute.",
      },
      "artwork|caption": {
        canApprove:
          "Brief 09 K7: artwork_prompt_lib.js and caption_lib.js stay separate, " +
          "so the approval gate reads an image on one side and text on the other.",
        reviewCommand:
          "Per-side closure from the shared makeReviewCommand: different " +
          "collection, different canApprove, and artwork's --list writes and " +
          "opens temp image files.",
      },
    },
  },
  {
    name: "export-lib",
    shared: "host/tools/asset-export-lib.mjs",
    members: {
      artwork: "host/tools/export-artwork-bundle-lib.mjs",
      caption: "host/tools/export-caption-bundle-lib.mjs",
      walk: "host/tools/export-walk-bundle-lib.mjs",
    },
    divergent: {
      "artwork|walk": {
        pickPublishSet:
          "Both are adapters over the one publish order in asset-export-lib.mjs " +
          "and differ only in the role a blank field defaults to: artwork rows " +
          "always carry a role from the style pack, walk rows default to 'ashore'.",
        readExistingManifest:
          "Artwork reads a manifest out of a destination DIRECTORY and returns " +
          "null when absent; walk reads one manifest FILE path and returns an " +
          "empty-by_port object, which its planner requires.",
        runExport:
          "Brief 08 vs Brief 13: the artwork bundle downloads, converts and " +
          "writes image files and sweeps orphans; the walk bundle writes a " +
          "by_port table of two minute counts, a basis sentence and a per-port " +
          "sha256, and refuses to write an empty one.",
      },
      "caption|walk": {
        pickPublishSet:
          "Both are adapters over the one publish order in asset-export-lib.mjs " +
          "and differ only in the role a blank field defaults to: 'hero' for a " +
          "caption, 'ashore' for a walk.",
        readExistingManifest:
          "Caption's empty answer is {entries:{}} and walk's is {by_port:{}}, " +
          "because the two manifests key their tables differently: captions are " +
          "day-keyed, walks are keyed on days.place_name verbatim.",
        writeManifest:
          "Both go through asset-export-lib.writeJsonAtomic; what differs is the " +
          "body -- caption writes bundle_version/voice_version/entries, walk " +
          "writes source, method_version, contingency, default_buffer_min and " +
          "by_port, the shape LeaveByWalkPack::parse already reads.",
        runExport:
          "Brief 09 vs Brief 13: the caption bundle writes inline text gated on " +
          "word count, char count and uniqueness; the walk bundle writes minute " +
          "counts gated by walk_lib.minutesPresent and refuses an empty table.",
      },
      "artwork|caption": {
        pickPublishSet:
          "Caption rows default to role 'hero' when the field is blank; artwork " +
          "rows always carry a role from the style pack.",
        readExistingManifest:
          "Artwork reads a manifest out of a destination DIRECTORY and returns " +
          "null when absent; caption reads one manifest FILE path and returns " +
          "an empty-entries object, which its planner requires.",
        runExport:
          "Brief 08 vs Brief 09: the artwork bundle downloads, converts and " +
          "writes image files and sweeps orphans; the caption bundle writes " +
          "inline text gated on word count, char count and uniqueness.",
      },
    },
  },
]

/**
 * One hook loader per asset type, and the tools that must go through it.
 *
 * Without this table generalized, a third asset type's tools could each carry
 * their own createRequire block -- the exact shape caption-hooks.mjs was
 * written to remove -- and every gate in this file would stay green, because
 * the export-identity scan above never reads a tool that has no twin yet.
 */
export const LOADERS = [
  {
    name: "artwork",
    loader: "host/tools/artwork-hooks.mjs",
    prefixes: ["artwork-", "export-artwork-"],
    exact: [],
    exports: {
      promptLib: "assets/artwork_prompt_lib.js",
      catalog: "catalog.js",
      pack: "artwork_style_pack.js",
    },
  },
  {
    name: "caption",
    loader: "host/tools/caption-hooks.mjs",
    prefixes: ["caption-", "export-caption-"],
    exact: ["generate-escape-captions.mjs"],
    exports: {
      captionLib: "assets/caption_lib.js",
      voicePack: "caption_voice_pack.js",
      catalog: "catalog.js",
    },
  },
  {
    name: "walk",
    loader: "host/tools/walk-hooks.mjs",
    prefixes: ["walk-", "export-walk-"],
    exact: [],
    exports: {
      walkLib: "assets/walk_lib.js",
      methodPack: "walk_method_pack.js",
      catalog: "catalog.js",
      // The exporter stamps a per-port sha256 over the canonical payload.
      // hash_lib.js already holds the one stableStringify/sha256Hex pair in
      // this repo; a second hash inside a walk tool would be the twin defect
      // at one remove.
      hashLib: "shared/hash_lib.js",
      // The review CLI turns a day's all_aboard into minutes. ashore_lib
      // already does that conversion, and a second HH:MM parser inside a walk
      // tool would be a new clock body (Brief 12 K22).
      ashoreLib: "shared/ashore_lib.js",
    },
  },
]

describe("tools load hook modules through one loader per asset type", () => {
  for (const row of LOADERS) {
    it(row.name + ": " + row.loader + " hands out the module objects (expected)", async () => {
      assert.ok(
        existsSync(join(root, row.loader)),
        row.loader +
          " is missing; the " +
          row.name +
          " tools each hand-copy the createRequire block a loader holds once"
      )
      const hooks = await load(row.loader)
      for (const [name, mod] of Object.entries(row.exports)) {
        assert.equal(
          hooks[name],
          require(join(root, "host/pb_hooks/" + mod)),
          row.loader +
            "." +
            name +
            " must be the same module object as a direct require"
        )
      }
    })

    it("no other " + row.name + " tool requires a hook module directly (edge)", () => {
      const files = loaderToolFiles(row, readdirSync(join(root, "host/tools")))
      assert.ok(
        files.length > 0,
        row.loader +
          " selects no tool in host/tools/, so this row gates nothing and its " +
          "prefixes have rotted: " +
          row.prefixes.join(", ")
      )
      const offenders = loaderOffenders(row, files, (n) =>
        readFileSync(join(root, "host/tools", n), "utf8")
      )
      assert.deepEqual(
        offenders,
        [],
        "these " +
          row.name +
          " tools hand-copy the hook loader instead of importing " +
          row.loader +
          ":\n  " +
          offenders.join("\n  ")
      )
    })
  }

  it("every loader hands out the same object for a module they share (expected)", async () => {
    const seen = new Map()
    for (const row of LOADERS) {
      const hooks = await load(row.loader)
      for (const [name, mod] of Object.entries(row.exports)) {
        if (!seen.has(mod)) {
          seen.set(mod, { obj: hooks[name], where: row.loader })
          continue
        }
        assert.equal(
          hooks[name],
          seen.get(mod).obj,
          row.loader +
            " and " +
            seen.get(mod).where +
            " hand out different objects for " +
            mod
        )
      }
    }
    assert.ok(
      seen.has("catalog.js"),
      "no LOADERS row names catalog.js, so the cross-loader check gates nothing"
    )
  })
})

describe("the asset CLI twins share one implementation", () => {
  it("every group still covers the artwork and caption members (expected)", () => {
    for (const group of GROUPS) {
      const members = Object.keys(group.members)
      assert.ok(
        members.includes("artwork") && members.includes("caption"),
        group.name + " no longer names both original twins: " + members.join(", ")
      )
      const n = members.length
      assert.equal(
        pairKeysOf(group.members).length,
        (n * (n - 1)) / 2,
        group.name + " does not scan every unordered pair of its members"
      )
    }
  })

  for (const group of GROUPS) {
    it(group.name + ": the group shape admits a scan (boundary)", () => {
      const faults = groupShapeFaults(group)
      assert.deepEqual(
        faults,
        [],
        group.name + ": this row gates less than it looks like it does:\n  " +
          faults.join("\n  ")
      )
    })

    it(group.name + ": every member sits on the shared engine (expected)", () => {
      const detached = detachedMembers(group, (rel) =>
        readFileSync(join(root, rel), "utf8")
      )
      assert.deepEqual(
        detached,
        [],
        group.name +
          ": these twins import nothing from " +
          group.shared +
          ", so every shared name they hold is a second implementation and " +
          "every DIVERGENT entry is a hand copy rather than an adapter:\n  " +
          detached.join("\n  ")
      )
    })

    for (const key of pairKeysOf(group.members)) {
      const [left, right] = key.split("|")
      const divergent = (group.divergent || {})[key] || {}
      const label = group.name + " " + key

      it(label + ": every shared export is one function object (expected)", async () => {
        const a = await load(group.members[left])
        const b = await load(group.members[right])
        assert.ok(
          sharedNames(a, b).length > 0,
          label + ": the two modules share no export name, so the scan is broken"
        )
        const copied = copiedExports(a, b, divergent)
        assert.deepEqual(
          copied,
          [],
          label +
            ": these exports exist twice, once per twin, so the next incomplete " +
            "copy will be silent. Extract them into host/tools/asset-*.mjs and " +
            "re-export, or add a DIVERGENT entry citing the brief clause:\n  " +
            copied.join("\n  ")
        )
      })

      it(label + ": every DIVERGENT entry is still a shared export (edge)", async () => {
        const a = await load(group.members[left])
        const b = await load(group.members[right])
        const dead = deadCitations(a, b, divergent)
        assert.deepEqual(
          dead,
          [],
          label +
            ": DIVERGENT names exports that no longer exist on both twins, so the " +
            "allowlist has outlived its reason: " + dead.join(", ")
        )
      })

      it(label + ": every DIVERGENT entry cites why (edge)", () => {
        const bad = badCitations(divergent)
        assert.deepEqual(
          bad,
          [],
          label + ": these DIVERGENT entries need a real citation: " + bad.join(", ")
        )
      })
    }
  }
})

describe("the shared asset modules exist", () => {
  const MODULES = [...new Set(GROUPS.map((g) => g.shared))]
  for (const rel of MODULES) {
    it(rel + " is present (expected)", () => {
      assert.ok(
        existsSync(join(root, rel)),
        rel + " is missing; the twins have nowhere to share from"
      )
    })
  }
})

/**
 * The scheduled-task registration scripts are a twin pair too, and PowerShell
 * has no export table for the check above to read. register-caption-worker.ps1
 * was hand-copied from register-artwork-worker.ps1 and ran ~90 percent
 * identical: same env lookups, same node discovery, same runner write, same
 * trigger, settings and principal. A trigger fix landing on one of them and
 * not the other would have been silent. Both delegate to one script now, and
 * differ only in the data they pass.
 */
describe("the worker registration scripts share one body", () => {
  const SHARED = "host/tools/register-asset-worker.ps1"
  const WRAPPERS = [
    "host/tools/register-artwork-worker.ps1",
    "host/tools/register-caption-worker.ps1",
  ]

  it("the shared registration script exists (expected)", () => {
    assert.ok(existsSync(join(root, SHARED)), SHARED + " is missing")
  })

  it("each wrapper delegates rather than repeating the mechanics (expected)", () => {
    for (const rel of WRAPPERS) {
      const src = readFileSync(join(root, rel), "utf8")
      assert.match(src, /register-asset-worker\.ps1/, rel + " does not delegate")
      assert.match(src, /-TaskName\s/, rel + " names no task")
      assert.match(src, /-WorkerScript\s/, rel + " names no worker")
      for (const cmdlet of [
        "Register-ScheduledTask",
        "New-ScheduledTaskTrigger",
        "New-ScheduledTaskSettingsSet",
        "New-ScheduledTaskPrincipal",
        "Set-Content",
      ]) {
        assert.doesNotMatch(
          src,
          new RegExp("\\b" + cmdlet + "\\b"),
          rel + " still holds its own copy of " + cmdlet
        )
      }
    }
  })

  it("the two wrappers register different tasks and workers (edge)", () => {
    const read = (rel) => readFileSync(join(root, rel), "utf8")
    const artwork = read(WRAPPERS[0])
    const caption = read(WRAPPERS[1])
    assert.match(artwork, /TripPlannerArtworkWorker/)
    assert.match(caption, /TripPlannerCaptionWorker/)
    assert.match(artwork, /artwork-worker\.mjs/)
    assert.match(caption, /caption-worker\.mjs/)
    // The flags genuinely differ: --max-images against --max-captions, and
    // two different default providers (Brief 08 K12, Brief 09 K15).
    assert.match(artwork, /--max-images/)
    assert.match(caption, /--max-captions/)
    assert.doesNotMatch(caption, /--max-images/)
  })

  it("every registration script in host/tools/ stays ASCII (boundary)", () => {
    for (const rel of [SHARED, ...WRAPPERS]) {
      const src = readFileSync(join(root, rel), "utf8")
      assert.doesNotMatch(src, /[^\x00-\x7F]/, rel + " holds a non-ASCII character")
    }
  })
})

/**
 * The scan is n-way, so the scan itself needs a scan. These cases run the
 * helpers against synthetic members held in memory: no files on disk, no
 * third twin required, and every failure path exercised before a third twin
 * exists to exercise it for real.
 */
describe("the n-way parity scan itself", () => {
  it("three members yield three unordered pairs, not six and not one (edge)", () => {
    assert.deepEqual(
      pairKeysOf({ artwork: "a.mjs", caption: "c.mjs", walk: "w.mjs" }),
      ["artwork|caption", "artwork|walk", "caption|walk"]
    )
    assert.deepEqual(pairKeysOf({ artwork: "a.mjs", caption: "c.mjs" }), [
      "artwork|caption",
    ])
  })

  it("a citation is dead per pair, not per group (edge)", () => {
    const shape = () => {}
    const artwork = { pickRequested: shape, runQueue: shape }
    const caption = { pickRequested: () => {}, runQueue: shape }
    const walk = { runQueue: shape }
    // pickRequested genuinely diverges artwork<->caption ...
    assert.deepEqual(deadCitations(artwork, caption, { pickRequested: "why" }), [])
    // ... and says nothing about artwork<->walk, where walk does not export it
    // at all, so the citation there has outlived its reason.
    assert.deepEqual(deadCitations(artwork, walk, { pickRequested: "why" }), [
      "pickRequested",
    ])
  })

  it("a copied export is caught per pair (expected)", () => {
    const shape = () => {}
    const artwork = { runQueue: shape, leaseExpiry: () => {} }
    const caption = { runQueue: shape, leaseExpiry: () => {} }
    assert.deepEqual(copiedExports(artwork, caption, {}), ["leaseExpiry"])
    assert.deepEqual(copiedExports(artwork, caption, { leaseExpiry: "why" }), [])
  })

  it("a member that does not import its shared engine is named (error)", () => {
    const group = {
      name: "worker-lib",
      shared: "host/tools/asset-lease-lib.mjs",
      members: { artwork: "host/tools/a.mjs", caption: "host/tools/c.mjs", walk: "host/tools/w.mjs" },
    }
    const read = (rel) =>
      rel === "host/tools/w.mjs" ? "export const x = 1\n" : 'from "./asset-lease-lib.mjs"\n'
    assert.deepEqual(detachedMembers(group, read), ["host/tools/w.mjs"])
  })

  it("a group whose members share no export name is broken (error)", () => {
    assert.deepEqual(sharedNames({ a: 1 }, { b: 2 }), [])
    assert.deepEqual(sharedNames({ a: 1, b: 2 }, { b: 3 }), ["b"])
  })

  it("a group with fewer than two members fails loudly (boundary)", () => {
    const faults = groupShapeFaults({
      name: "solo",
      members: { artwork: "host/tools/a.mjs" },
      divergent: {},
    })
    assert.equal(faults.length, 1)
    assert.match(faults[0], /at least two members/)
    assert.deepEqual(
      groupShapeFaults({
        name: "duo",
        members: { artwork: "host/tools/a.mjs", caption: "host/tools/c.mjs" },
        divergent: { "artwork|caption": {} },
      }),
      []
    )
  })

  it("a citation keyed to a pair that does not exist fails (boundary)", () => {
    const faults = groupShapeFaults({
      name: "duo",
      members: { artwork: "host/tools/a.mjs", caption: "host/tools/c.mjs" },
      divergent: { "artwork|walk": {} },
    })
    assert.equal(faults.length, 1)
    assert.match(faults[0], /artwork\|walk/)
  })

  it("a citation that is missing or too short is rejected (error)", () => {
    assert.deepEqual(badCitations({ a: "x".repeat(31) }), [])
    assert.deepEqual(badCitations({ a: "too short", b: 7 }).sort(), ["a", "b"])
  })

  it("a LOADERS row selects its own tools and never itself (edge)", () => {
    const row = {
      loader: "host/tools/caption-hooks.mjs",
      prefixes: ["caption-", "export-caption-"],
      exact: ["generate-escape-captions.mjs"],
      exports: { captionLib: "assets/caption_lib.js" },
    }
    const names = [
      "caption-worker.mjs",
      "caption-hooks.mjs",
      "export-caption-bundle.mjs",
      "generate-escape-captions.mjs",
      "artwork-worker.mjs",
      "sync-caption-facts.mjs",
      "notes.txt",
    ]
    assert.deepEqual(loaderToolFiles(row, names), [
      "caption-worker.mjs",
      "export-caption-bundle.mjs",
      "generate-escape-captions.mjs",
    ])
  })

  it("a tool holding its own require of a hook module is named (error)", () => {
    const row = { exports: { captionLib: "assets/caption_lib.js", catalog: "catalog.js" } }
    const read = (name) =>
      name === "caption-worker.mjs"
        ? 'const lib = require(join(root, "host/pb_hooks/assets/caption_lib.js"))\n'
        : 'import { captionLib } from "./caption-hooks.mjs"\n'
    assert.deepEqual(
      loaderOffenders(row, ["caption-worker.mjs", "caption-review.mjs"], read),
      ["caption-worker.mjs -> assets/caption_lib.js"]
    )
  })
})
