/// <reference path="../../pb_data/types.d.ts" />
/**
 * Shared hashing primitives for the derivation pipeline (Briefs 08 and 09).
 *
 * artwork_prompt_lib.js and caption_lib.js each carried a byte-identical copy
 * of stableStringify / sha256WithBackend / sha256Hex. Brief 09 K7 keeps the two
 * PROMPT libraries apart; it never asked for two copies of a hash function. A
 * prompt_hash that drifts between the twins is the same silent class as the
 * missing autodate field, so there is one copy, and it lives here.
 *
 * No database, no clock, no network, no randomness.
 */

function stableStringify(value) {
  if (value === null || typeof value !== "object") {
    return JSON.stringify(value)
  }
  if (Array.isArray(value)) {
    var parts = []
    for (var i = 0; i < value.length; i++) parts.push(stableStringify(value[i]))
    return "[" + parts.join(",") + "]"
  }
  var keys = Object.keys(value).sort()
  var out = []
  for (var k = 0; k < keys.length; k++) {
    out.push(JSON.stringify(keys[k]) + ":" + stableStringify(value[keys[k]]))
  }
  return "{" + out.join(",") + "}"
}

function sha256WithBackend(text, backend) {
  if (backend && backend.node) {
    var crypto = require("crypto")
    return crypto.createHash("sha256").update(String(text)).digest("hex")
  }
  if (backend && backend.security && backend.security.sha256) {
    return backend.security.sha256(String(text))
  }
  throw new Error("sha256 unavailable")
}

function sha256Hex(text) {
  // Never require("crypto") in the PocketBase JSVM: that abort is
  // uncatchable and the client sees a generic 400.
  var isNode =
    typeof process !== "undefined" &&
    process.versions &&
    process.versions.node
  return sha256WithBackend(String(text), {
    node: isNode,
    security: typeof $security !== "undefined" ? $security : null,
  })
}

function sha256Bytes(buf) {
  if (!buf || buf.length < 1) return ""
  var isNode =
    typeof process !== "undefined" &&
    process.versions &&
    process.versions.node
  if (isNode) {
    var crypto = require("crypto")
    return crypto.createHash("sha256").update(buf).digest("hex")
  }
  throw new Error("sha256 unavailable")
}

module.exports = {
  stableStringify: stableStringify,
  sha256WithBackend: sha256WithBackend,
  sha256Hex: sha256Hex,
  sha256Bytes: sha256Bytes,
}
