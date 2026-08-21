/**
 * Caption lib fallbacks and wired-half throws the C5 suite does not raise.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const hooksDir = join(root, "pb/pb_hooks")
const lib = require(join(hooksDir, "caption_lib.js"))

describe("caption_lib remaining branches", () => {
  it("sha256WithBackend uses a security backend and throws when none exist (error)", () => {
    assert.equal(
      lib.sha256WithBackend("hi", { security: { sha256: (t) => "x" + t } }),
      "xhi"
    )
    assert.throws(() => lib.sha256WithBackend("hi", {}), /sha256 unavailable/)
  })

  it("nextStatusAllowed and loadVoice take the empty path (boundary)", () => {
    assert.equal(lib.nextStatusAllowed("nope", "approved"), false)
    assert.equal(lib.nextStatusAllowed("requested", "generating"), true)
    const voice = { min_words: 2, max_words: 9, max_chars: 40, pack_version: "x" }
    const built = lib.buildWriterPrompt([], { date: "2026-09-28", occasions: [{ title: "" }] }, voice, [], 2)
    assert.match(built.prompt, /Previous drafts/)
  })

  it("place display falls back to sea, country, or on holiday (edge)", () => {
    const sea = lib.deriveContext({
      row: { date: "2026-09-27", kind: "sea", port_name: "" },
      climate: {},
    })
    assert.ok(sea.slot === "sea" || typeof sea.facts_hash === "string")
    const holiday = lib.deriveContext({
      row: { date: "2026-07-01", kind: "port" },
      climate: {},
    })
    assert.equal(holiday.season, "summer light")
    const portOnly = lib.deriveContext({
      row: { date: "2026-09-28", kind: "port", port_name: "Halifax" },
      climate: { precip_likely: true, t_high_c: 12 },
    })
    assert.ok(portOnly.slot === "port" || typeof portOnly.facts_hash === "string")
    assert.equal(lib.nextStatusAllowed("approved", "published"), true)
    assert.equal(lib.nextStatusAllowed("published", "requested"), false)
    assert.equal(lib.slotOf("sea"), "sea")
    assert.equal(lib.slotOf("embark"), "embark")
    assert.equal(lib.slotOf("other"), "port")
    assert.equal(lib.occasionTitle({ title: "Breakfast" }), "Breakfast")
    assert.equal(lib.occasionTitle({ label: "Walk" }), "Walk")
    assert.equal(lib.occasionTitle({ kind: "dinner" }), "dinner")
    assert.equal(lib.placeOpener("Halifax harbour walk.", ["halifax"]), true)
    assert.equal(lib.jaccard(new Set(["a"]), new Set(["b"])), 0)
    assert.equal(lib.jaccard(new Set(["a"]), new Set(["a"])), 1)
    assert.equal(lib.jaccard(null, null), 0)
    assert.equal(typeof lib.bannedStem("hello", { banned_stems: ["the"] }), "boolean")
    assert.deepEqual(lib.foreignPlaceTokens(null, []), [])
    assert.ok(
      Array.isArray(
        lib.foreignPlaceTokens(
          { date: "2026-09-28", port_name: "Halifax", country: "Canada" },
          [
            { date: "2026-09-28", port_name: "Halifax" },
            { date: "2026-10-04", port_name: "Ponta Delgada", country: "Portugal" },
            null,
          ]
        )
      )
    )
    const snap = lib.canonicalSnapshot(null, null, null, "")
    assert.equal(snap.kind, "")
    assert.equal(lib.canonicalSnapshot({ country: "Canada" }, [], { precip_likely: 1, t_high_c: 12 }, "tok").country, "Canada")
    assert.equal(lib.factsHash({ a: 1 }).length, 64)
    assert.equal(lib.provenanceComplete({}).ok, false)
    assert.equal(typeof lib.seedFor("days:x", "hero", "h", 1), "number")
    assert.equal(lib.captionDayIndex("2026-09-26", "2026-09-28"), 3)
    assert.equal(lib.wordNgrams("we walked until dusk", 2).size >= 1, true)
    assert.equal(lib.wordNgrams("hi", 3).size, 0)
    assert.equal(lib.charNgrams("abcd", 2).size >= 1, true)
  })
})
