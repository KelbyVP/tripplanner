/// <reference path="../pb_data/types.d.ts" />
/**
 * The identity primitives every derived asset shares.
 *
 * Same reason hash_lib.js exists. Brief 09 K7 keeps the artwork and caption
 * PROMPT libraries apart, because the prompts genuinely differ; it never asked
 * for two copies of a slug function, a subject key, a seed derivation or an
 * attempt counter. artwork_prompt_lib.js and caption_lib.js each carried their
 * own, and walk_lib.js would have been the third - which is the shape CLAUDE.md
 * names outright: do not add a third copy.
 *
 * artwork_prompt_lib.js and walk_lib.js both answer from here. caption_lib.js
 * still holds its own day-keyed pair; that is one copy too many and it is named
 * as such rather than quietly tolerated, but moving it belongs with the Brief 09
 * K7 file-text guard rather than with a schema migration.
 *
 * No database, no clock, no network, no randomness.
 */

var hashLib = require("./hash_lib.js")

function slugPart(value) {
  if (value == null) return ""
  var s = String(value).toLowerCase()
  if (s.normalize) s = s.normalize("NFD").replace(/[\u0300-\u036f]/g, "")
  s = s.replace(/[^a-z0-9]+/g, "-").replace(/-+/g, "-").replace(/^-|-$/g, "")
  return s
}

function getUniqueID(record) {
  if (!record) return ""
  if (typeof record.get === "function") {
    try {
      var fromGet = record.get("id")
      if (fromGet && typeof fromGet === "object" && fromGet.id)
        return String(fromGet.id)
      if (fromGet) return String(fromGet)
    } catch (err) {
      // PocketBase models expose id on the object, not always via get("id").
    }
  }
  var raw = record.id
  if (raw && typeof raw === "object" && raw.id) return String(raw.id)
  if (raw) return String(raw)
  return ""
}

/**
 * The asset key for one subject row: the collection name, then the slugged
 * value of every field the catalog row names in `subjectKey`. `id` is the one
 * name that is not a stored field.
 */
function subjectKey(collection, row, spec) {
  var fields = (spec && spec.subjectKey) || []
  var parts = []
  for (var i = 0; i < fields.length; i++) {
    var name = fields[i]
    var value = name === "id" ? getUniqueID(row) : (row && row[name])
    parts.push(slugPart(value))
  }
  return String(collection || "") + ":" + parts.join("/")
}

/** A stable digest of any object, through the one hashing module. */
function hashOf(value) {
  return hashLib.sha256Hex(hashLib.stableStringify(value))
}

/**
 * A deterministic seed. The same key, role, prompt hash and attempt number
 * always answer the same number, so a re-request reproduces its own row.
 */
function seedFor(subjectKeyValue, role, hash, attempt) {
  var hex = hashOf({
    attempt: attempt,
    promptHash: hash,
    role: role,
    subjectKey: subjectKeyValue,
  })
  return parseInt(hex.slice(0, 8), 16) >>> 0
}

function normalizeAttempt(value) {
  if (value == null || value === "" || value === 0) return 1
  var n = Number(value)
  if (!isFinite(n) || n < 1) return 1
  return n
}

function fieldPresent(row, name) {
  if (!row || !Object.prototype.hasOwnProperty.call(row, name)) return false
  var v = row[name]
  if (v == null || v === "") return false
  return true
}

/**
 * Which provenance fields a row is missing. `fields` is the descriptor's own
 * list, so no asset type's field names live in here. A numeric 0 seed is a
 * seed, which is why it is tested separately from presence.
 */
function provenanceComplete(row, fields) {
  var names = fields || []
  var missing = []
  for (var i = 0; i < names.length; i++) {
    var name = names[i]
    if (!fieldPresent(row, name) && !(name === "seed" && row && typeof row.seed === "number")) {
      missing.push(name)
    }
  }
  return { ok: missing.length === 0, missing: missing }
}

module.exports = {
  slugPart: slugPart,
  getUniqueID: getUniqueID,
  subjectKey: subjectKey,
  hashOf: hashOf,
  seedFor: seedFor,
  normalizeAttempt: normalizeAttempt,
  fieldPresent: fieldPresent,
  provenanceComplete: provenanceComplete,
}
