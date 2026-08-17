/**
 * Shared publish helpers. Artwork and caption use one version and set picker.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"
import {
  nextBundleVersion,
  pickPublishSet,
} from "../../tools/pipeline/publish.mjs"

const root = join(dirname(fileURLToPath(import.meta.url)), "../..")

describe("nextBundleVersion", () => {
  it("starts at .1 and raises n on the same date (expected)", () => {
    assert.equal(nextBundleVersion(null, "2026-08-14"), "2026.08.14.1")
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.14.1" }, "2026-08-14"),
      "2026.08.14.2"
    )
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.13.9" }, "2026-08-14"),
      "2026.08.14.1"
    )
    assert.equal(nextBundleVersion({}, "2026-08-14"), "2026.08.14.1")
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.14.nope" }, "2026-08-14"),
      "2026.08.14.1"
    )
  })

  it("treats a non-numeric suffix as .1 (edge)", () => {
    assert.equal(
      nextBundleVersion({ bundle_version: "2026.08.13.x" }, "2026-08-13"),
      "2026.08.13.1"
    )
    const generated = nextBundleVersion(null)
    assert.match(generated, /^\d{4}\.\d{2}\.\d{2}\.1$/)
  })
})

describe("pickPublishSet", () => {
  it("keeps the newest live row and supersedes the older (expected)", () => {
    const { publish, supersede } = pickPublishSet([
      {
        id: "old",
        subject_key: "days:2026-09-28",
        role: "hero",
        updated: "2026-08-14 10:00:00",
        status: "published",
      },
      {
        id: "new",
        subject_key: "days:2026-09-28",
        role: "hero",
        updated: "2026-08-14 12:00:00",
        status: "approved",
      },
    ])
    assert.equal(publish.length, 1)
    assert.equal(publish[0].id, "new")
    assert.equal(supersede[0].id, "old")
  })

  it("empty list is empty (edge)", () => {
    const { publish, supersede } = pickPublishSet([])
    assert.equal(publish.length, 0)
    assert.equal(supersede.length, 0)
    assert.equal(pickPublishSet(null).publish.length, 0)
  })

  it("sorts by created when updated is absent (edge)", () => {
    const out = pickPublishSet([
      { id: "old", subject_key: "k", role: "postcard", created: "2026-08-12" },
      { id: "new", subject_key: "k", role: "postcard", created: "2026-08-13" },
    ])
    assert.equal(out.publish[0].id, "new")
    assert.equal(out.supersede[0].id, "old")
  })

  it("defaults a missing role when defaultRole is set (boundary)", () => {
    const noRole = pickPublishSet(
      [
        {
          id: "x",
          subject_key: "days:2026-09-28",
          role: "",
          updated: "",
          created: "2026-08-14 10:00:00",
        },
      ],
      { defaultRole: "hero" }
    )
    assert.equal(noRole.publish.length, 1)
    const missing = pickPublishSet([{ id: "a", subject_key: "k", role: "postcard" }])
    assert.equal(missing.publish.length, 1)
    assert.deepEqual(missing.supersede, [])
  })
})

describe("domain export libs call the shared helpers", () => {
  it("artwork and caption export libs import pipeline/publish.mjs (expected)", () => {
    const art = readFileSync(join(root, "tools/export-artwork-bundle-lib.mjs"), "utf8")
    const cap = readFileSync(join(root, "tools/export-caption-bundle-lib.mjs"), "utf8")
    assert.match(art, /pipeline\/publish\.mjs/)
    assert.match(cap, /pipeline\/publish\.mjs/)
    assert.doesNotMatch(art, /function nextBundleVersion/)
    assert.doesNotMatch(cap, /function nextBundleVersion/)
    assert.doesNotMatch(art, /function pickPublishSet/)
  })
})
