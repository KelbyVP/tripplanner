/**
 * Remaining caption_lib branch alternatives.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { createRequire } from "node:module"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const require = createRequire(import.meta.url)
const root = join(dirname(fileURLToPath(import.meta.url)), "../..")
const lib = require(join(root, "pb/pb_hooks/caption_lib.js"))

describe("caption_lib leftover branches", () => {
  it("uses the JSVM sha backend when node is off (edge)", () => {
    const hex = lib.sha256WithBackend("abc", {
      security: { sha256: (t) => "sec-" + t },
    })
    assert.equal(hex, "sec-abc")
    assert.throws(() => lib.sha256WithBackend("abc", {}), /sha256 unavailable/)
  })

  it("ledgerRows and nextStatusAllowed leftover (edge)", () => {
    assert.equal(lib.ledgerRows([], "x").length, 0)
    assert.equal(lib.nextStatusAllowed("published", "superseded"), true)
    assert.equal(lib.nextStatusAllowed("failed", "requested"), false)
  })
})
