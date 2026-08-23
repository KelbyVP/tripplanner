/**
 * Structural gate: the artwork and caption CLI twins run ONE implementation.
 *
 * WHY THIS EXISTS
 * ---------------
 * `artworks` got `created`/`updated` autodate fields and `captions` did not,
 * because the caption half of a hand-copied pair was copied incompletely and
 * nothing checked. Comparators tied, a stale published row beat a freshly
 * regenerated one, and captions could never republish -- silently. The tests
 * passed because the fixtures fabricated the missing fields.
 *
 * `tests/schema/comparator_fields.test.js` catches that defect after the fact,
 * at the field level. This file catches the SHAPE that produces it: two files
 * that hold the same function twice. A hand copy has its own function identity;
 * a shared implementation has one. So identity is the check.
 *
 * HOW IT WORKS
 * ------------
 * For each twin pair, import both modules, take the INTERSECTION of their
 * export names, and require every shared name to be either
 *
 *   (a) the same function object on both sides -- true only when both re-export
 *       from the shared module in tools/asset-*.mjs, or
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
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")

/**
 * The twin pairs, and the shared names each pair is allowed to hold twice.
 * Every DIVERGENT value must cite the clause that makes the split real.
 */
const PAIRS = [
  {
    name: "worker-lib",
    artwork: "tools/artwork-worker-lib.mjs",
    caption: "tools/caption-worker-lib.mjs",
    shared: "tools/asset-lease-lib.mjs",
    divergent: {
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
  {
    name: "review-lib",
    artwork: "tools/artwork-review-lib.mjs",
    caption: "tools/caption-review-lib.mjs",
    shared: "tools/asset-review-lib.mjs",
    divergent: {
      canApprove:
        "Brief 09 K7: artwork_prompt_lib.js and caption_lib.js stay separate, " +
        "so the approval gate reads an image on one side and text on the other.",
      reviewCommand:
        "Per-side closure from the shared makeReviewCommand: different " +
        "collection, different canApprove, and artwork's --list writes and " +
        "opens temp image files.",
    },
  },
  {
    name: "export-lib",
    artwork: "tools/export-artwork-bundle-lib.mjs",
    caption: "tools/export-caption-bundle-lib.mjs",
    shared: "tools/asset-export-lib.mjs",
    divergent: {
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
]

/** Files that must load PocketBase hook modules through a *-hooks.mjs loader. */
function captionToolFiles() {
  return readdirSync(join(root, "tools"))
    .filter((n) => n.endsWith(".mjs"))
    .filter((n) => n !== "caption-hooks.mjs")
    .filter(
      (n) =>
        n.startsWith("caption-") ||
        n.startsWith("export-caption-") ||
        n === "generate-escape-captions.mjs"
    )
    .sort()
}

const HOOK_MODULES = ["caption_lib.js", "caption_voice_pack.js", "catalog.js"]

async function loadPair(pair) {
  const art = await import("../../" + pair.artwork)
  const cap = await import("../../" + pair.caption)
  return { art, cap }
}

function exportNames(mod) {
  return Object.keys(mod)
    .filter((k) => k !== "default")
    .sort()
}

describe("caption tools load hook modules through one loader", () => {
  it("tools/caption-hooks.mjs exists and mirrors artwork-hooks.mjs (expected)", async () => {
    const p = join(root, "tools/caption-hooks.mjs")
    assert.ok(
      existsSync(p),
      "tools/caption-hooks.mjs is missing; the caption tools each hand-copy " +
        "the createRequire block that artwork-hooks.mjs holds once"
    )
    const hooks = await import("../../tools/caption-hooks.mjs")
    assert.equal(
      hooks.captionLib,
      require(join(root, "pb/pb_hooks/caption_lib.js")),
      "caption-hooks.captionLib must be the same module object as a direct require"
    )
    assert.equal(
      hooks.voicePack,
      require(join(root, "pb/pb_hooks/caption_voice_pack.js")),
      "caption-hooks.voicePack must be the same module object as a direct require"
    )
    assert.equal(
      hooks.catalog,
      require(join(root, "pb/pb_hooks/catalog.js")),
      "caption-hooks.catalog must be the same module object as a direct require"
    )
    const artwork = await import("../../tools/artwork-hooks.mjs")
    assert.equal(
      hooks.catalog,
      artwork.catalog,
      "both loaders must hand out the same catalog module object"
    )
  })

  it("no other caption tool requires a hook module directly (edge)", () => {
    const offenders = []
    for (const name of captionToolFiles()) {
      const src = readFileSync(join(root, "tools", name), "utf8")
      for (const mod of HOOK_MODULES) {
        const re = new RegExp("require\\([^)]*" + mod.replace(".", "\\.") + "")
        if (re.test(src)) offenders.push(name + " -> " + mod)
      }
    }
    assert.deepEqual(
      offenders,
      [],
      "these caption tools hand-copy the hook loader instead of importing " +
        "tools/caption-hooks.mjs:\n  " + offenders.join("\n  ")
    )
  })
})

describe("artwork and caption CLI twins share one implementation", () => {
  for (const pair of PAIRS) {
    it(pair.name + ": every shared export is one function object (expected)", async () => {
      const { art, cap } = await loadPair(pair)
      const artNames = new Set(exportNames(art))
      const shared = exportNames(cap).filter((n) => artNames.has(n))
      assert.ok(
        shared.length > 0,
        pair.name + ": the two modules share no export name, so the scan is broken"
      )

      const copied = []
      for (const name of shared) {
        if (Object.prototype.hasOwnProperty.call(pair.divergent, name)) continue
        if (art[name] === cap[name]) continue
        copied.push(name)
      }
      assert.deepEqual(
        copied,
        [],
        pair.name +
          ": these exports exist twice, once per twin, so the next incomplete " +
          "copy will be silent. Extract them into tools/asset-*.mjs and " +
          "re-export, or add a DIVERGENT entry citing the brief clause:\n  " +
          copied.join("\n  ")
      )
    })

    it(pair.name + ": every DIVERGENT entry is still a shared export (edge)", async () => {
      const { art, cap } = await loadPair(pair)
      const artNames = new Set(exportNames(art))
      const shared = new Set(exportNames(cap).filter((n) => artNames.has(n)))
      const dead = Object.keys(pair.divergent)
        .filter((n) => !shared.has(n))
        .sort()
      assert.deepEqual(
        dead,
        [],
        pair.name +
          ": DIVERGENT names exports that no longer exist on both twins, so the " +
          "allowlist has outlived its reason: " + dead.join(", ")
      )
    })

    it(pair.name + ": both twins sit on the shared engine (expected)", () => {
      const specifier = "./" + pair.shared.split("/").pop()
      const detached = [pair.artwork, pair.caption]
        .filter((rel) => {
          const src = readFileSync(join(root, rel), "utf8")
          return !src.includes('from "' + specifier + '"')
        })
        .sort()
      assert.deepEqual(
        detached,
        [],
        pair.name +
          ": these twins import nothing from " +
          pair.shared +
          ", so every shared name they hold is a second implementation and " +
          "every DIVERGENT entry is a hand copy rather than an adapter:\n  " +
          detached.join("\n  ")
      )
    })

    it(pair.name + ": every DIVERGENT entry cites why (edge)", () => {
      for (const [name, why] of Object.entries(pair.divergent)) {
        assert.equal(
          typeof why,
          "string",
          pair.name + "/" + name + " needs a citation, not " + typeof why
        )
        assert.ok(
          why.length > 30,
          pair.name + "/" + name + " needs a real citation, got: " + why
        )
      }
    })
  }
})

describe("the shared asset modules exist", () => {
  const MODULES = [
    "tools/asset-lease-lib.mjs",
    "tools/asset-review-lib.mjs",
    "tools/asset-export-lib.mjs",
  ]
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
  const SHARED = "tools/register-asset-worker.ps1"
  const WRAPPERS = [
    "tools/register-artwork-worker.ps1",
    "tools/register-caption-worker.ps1",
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

  it("every registration script in tools/ stays ASCII (boundary)", () => {
    for (const rel of [SHARED, ...WRAPPERS]) {
      const src = readFileSync(join(root, rel), "utf8")
      assert.doesNotMatch(src, /[^\x00-\x7F]/, rel + " holds a non-ASCII character")
    }
  })
})
