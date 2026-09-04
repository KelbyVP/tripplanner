/**
 * Source licensing (TDD step 1.18, gap C28).
 *
 * Two questions, one table: may this row be held at all, and may it leave in a
 * bundle. The cases below prove the fail-closed reading, because an unknown
 * licence that read as "fine" would be a printed book that infringes, and no
 * undo exists after it is printed.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const require = createRequire(import.meta.url)
const root = repoRoot()
const license = require(join(root, "host/pb_hooks/license_lib.js"))

describe("license table", () => {
  it("answers store and redistribute per licence (expected)", () => {
    assert.equal(license.mayStore("public_domain"), true)
    assert.equal(license.mayRedistribute("public_domain"), true)
    assert.equal(license.mayStore("cc_by"), true)
    assert.equal(license.mayRedistribute("cc_by"), true)
    assert.equal(license.mayStore("cc_by_nc"), true)
    assert.equal(license.mayRedistribute("cc_by_nc"), false)
    assert.equal(license.mayStore("official_terms"), true)
    assert.equal(license.mayRedistribute("official_terms"), false)
  })

  it("fails closed on proprietary, unknown, blank and junk (expected)", () => {
    for (const value of ["proprietary", "unknown", "", null, undefined, "cc_by_xx"]) {
      assert.equal(license.mayStore(value), false, String(value))
      assert.equal(license.mayRedistribute(value), false, String(value))
    }
  })

  it("licenseOf normalises to a key or to unknown (edge)", () => {
    assert.equal(license.licenseOf("  cc_by  "), "cc_by")
    assert.equal(license.licenseOf("nonsense"), "unknown")
    assert.equal(license.licenseOf(undefined), "unknown")
    // The prototype chain must not answer for a key nobody declared.
    assert.equal(license.licenseOf("constructor"), "unknown")
  })

  it("licenseKeys names every row of the table (boundary)", () => {
    assert.deepEqual(license.licenseKeys(), Object.keys(license.LICENSES).sort())
    assert.equal(license.licenseKeys().length, 7)
  })
})

describe("attributionFor", () => {
  it("names the source and its licence url (expected)", () => {
    assert.equal(
      license.attributionFor({
        license: "cc_by",
        attribution: "Port of Halifax",
        license_url: "https://example.test/by",
      }),
      "Port of Halifax (https://example.test/by)"
    )
  })

  it("falls back to the source name and to no url (edge)", () => {
    assert.equal(
      license.attributionFor({ license: "public_domain", name: "NOAA" }),
      "NOAA"
    )
    assert.equal(
      license.attributionFor({ license: "public_domain", name: "NOAA", url: "u" }),
      "NOAA (u)"
    )
  })

  it("gives nothing to print for a licence that may not be redistributed (error)", () => {
    assert.equal(
      license.attributionFor({ license: "official_terms", attribution: "NCL" }),
      ""
    )
    assert.equal(license.attributionFor(null), "")
    assert.equal(license.attributionFor({ license: "cc_by" }), "")
  })
})

describe("decideSourceLicense", () => {
  it("accepts a fully declared row (expected)", () => {
    assert.deepEqual(
      license.decideSourceLicense({
        license: "cc_by",
        attribution: "Port of Halifax",
        license_url: "https://example.test/by",
      }),
      []
    )
    assert.deepEqual(
      license.decideSourceLicense({ license: "public_domain" }),
      []
    )
  })

  it("refuses a blank licence and says why (error)", () => {
    const errors = license.decideSourceLicense({})
    assert.equal(errors.length, 1)
    assert.match(errors[0], /must be declared/)
    assert.match(errors[0], /stores nothing and redistributes nothing/)
    assert.deepEqual(license.decideSourceLicense(null), errors)
  })

  it("refuses a licence that is not in the table (error)", () => {
    const errors = license.decideSourceLicense({ license: "wtfpl" })
    assert.equal(errors.length, 1)
    assert.match(errors[0], /'wtfpl' is not one of/)
    assert.match(errors[0], /public_domain/)
  })

  it("refuses a row under a licence that may not be stored (error)", () => {
    const errors = license.decideSourceLicense({
      license: "proprietary",
      attribution: "x",
    })
    assert.equal(errors.length, 1)
    assert.match(errors[0], /may not be stored, so this row cannot exist/)
  })

  it("demands an attribution and a licence url where the licence does (error)", () => {
    assert.deepEqual(license.decideSourceLicense({ license: "cc_by_sa" }), [
      "sources.license 'cc_by_sa' requires an attribution line",
      "sources.license 'cc_by_sa' requires license_url",
    ])
    assert.deepEqual(
      license.decideSourceLicense({ license: "official_terms" }),
      ["sources.license 'official_terms' requires an attribution line"]
    )
  })
})
