/**
 * No source file carries mojibake.
 *
 * Commit 82d6db3 rewrote `host/pb_hooks/packing_helpers.js` with its UTF-8
 * bytes read back as CP1252 and re-encoded, so two em dashes turned into three
 * characters each. A rewrite of a whole file through the wrong decoder corrupts
 * every non-ASCII character in it silently: nothing in the gate reads a
 * comment, every test still passes, and the damage only shows when a person
 * opens the file. `host/tests/reminders/evaluate.test.js` had carried the same
 * damage since before this sweep existed, unnoticed for the same reason.
 *
 * THE SECOND CHARACTER IS NOT A C1 CONTROL. A UTF-8 lead byte becomes one of
 * three characters under CP1252 - U+00C2, U+00C3 or U+00E2 - and a continuation
 * byte becomes whatever CP1252 maps it to, which for 0x80-0x9F is printable
 * punctuation (0x80 reads back as U+20AC, 0x9D as U+201D) and only for
 * 0xA0-0xBF is the Latin-1 range itself. A detector that matched U+0080-U+00BF
 * alone ran green over the very file it was written for; that first cut is why
 * the character set below is spelled out.
 *
 * This file is deliberately pure ASCII - every character it hunts is written as
 * an escape - so the sweep can include itself with no exemption.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync, readdirSync, statSync } from "node:fs"
import { join, relative } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()

/** The source trees a hook, a tool or a test is written in. */
const SWEPT_DIRS = ["host/pb_hooks", "host/tools", "host/tests"]
const SWEPT_EXTENSIONS = [".js", ".mjs", ".cjs", ".json"]

/** What a UTF-8 lead byte becomes when the bytes are read as CP1252. */
const LEAD = "\\u00c2\\u00c3\\u00e2"

/** What a continuation byte becomes. 0x80-0x9f are CP1252's punctuation. */
const TRAIL =
  "\\u00a0-\\u00bf" +
  "\\u20ac\\u201a\\u0192\\u201e\\u2026\\u2020\\u2021\\u02c6\\u2030" +
  "\\u0160\\u2039\\u0152\\u017d\\u2018\\u2019\\u201c\\u201d\\u2022" +
  "\\u2013\\u2014\\u02dc\\u2122\\u0161\\u203a\\u0153\\u017e\\u0178"

const MOJIBAKE = new RegExp("[" + LEAD + "][" + TRAIL + "]")

function sweptFiles() {
  const out = []
  for (const dir of SWEPT_DIRS) walk(join(root, dir), out)
  return out.map((p) => relative(root, p).split("\\").join("/")).sort()
}

function walk(dir, out) {
  for (const entry of readdirSync(dir)) {
    if (entry === "node_modules") continue
    const full = join(dir, entry)
    if (statSync(full).isDirectory()) {
      walk(full, out)
      continue
    }
    if (SWEPT_EXTENSIONS.some((ext) => entry.endsWith(ext))) out.push(full)
  }
}

const files = sweptFiles()

describe("source files are UTF-8 and carry no mojibake", () => {
  it("sweeps the files the defect landed in, and itself (boundary)", () => {
    for (const cited of [
      "host/pb_hooks/packing_helpers.js",
      "host/tests/reminders/evaluate.test.js",
      "host/tests/schema/source_encoding.test.js",
      "host/tools/orphan-audit.mjs",
    ]) {
      assert.ok(files.includes(cited), cited + " is never swept for mojibake")
    }
    assert.ok(files.length > 200, "the sweep found only " + files.length + " files")
  })

  it("decodes every swept file as UTF-8 (error)", () => {
    const undecodable = []
    const decoder = new TextDecoder("utf-8", { fatal: true })
    for (const file of files) {
      try {
        decoder.decode(readFileSync(join(root, file)))
      } catch (err) {
        undecodable.push(file)
      }
    }
    assert.deepEqual(undecodable, [])
  })

  it("finds no CP1252 round-trip damage (expected)", () => {
    const damaged = []
    for (const file of files) {
      const lines = readFileSync(join(root, file), "utf8").split(/\r?\n/)
      for (let i = 0; i < lines.length; i++) {
        if (MOJIBAKE.test(lines[i])) damaged.push(file + ":" + (i + 1))
      }
    }
    assert.deepEqual(damaged, [])
  })

  it("recognizes the shape it exists to catch (edge)", () => {
    // The exact characters 82d6db3 wrote: an em dash read as CP1252 is
    // U+00E2 U+20AC U+201D.
    const dash = "\u00e2\u20ac\u201d"
    assert.equal(MOJIBAKE.test("// Staples " + dash + " not formality"), true)
    // A two-byte character: U+00E9 read as CP1252 is U+00C3 U+00A9.
    assert.equal(MOJIBAKE.test("caf\u00c3\u00a9"), true)
    // A non-breaking space read as CP1252 is U+00C2 U+00A0.
    assert.equal(MOJIBAKE.test("gap\u00c2\u00a0here"), true)
  })

  it("passes clean text, accents and real punctuation (edge)", () => {
    assert.equal(MOJIBAKE.test("// Staples \u2014 not formality facets"), false)
    assert.equal(MOJIBAKE.test("caf\u00e9 na\u00efve"), false)
    assert.equal(MOJIBAKE.test("plain ascii only"), false)
    // A lead character NOT followed by a trail character is somebody's prose.
    assert.equal(MOJIBAKE.test("\u00e2 alone"), false)
  })
})
