/**
 * Shared PocketBase hook loader for walk command libs.
 *
 * The third of these. artwork-hooks.mjs and caption-hooks.mjs exist because six
 * caption tools each held their own createRequire block, which is the same
 * hand-copy shape that let `captions` miss the autodate fields `artworks` got.
 * `host/tests/tools/twin_parity.test.js` now carries a LOADERS row per asset type,
 * so a walk tool reaching for `require(".../walk_lib.js")` of its own is a gate
 * failure rather than a habit nobody notices.
 *
 * `ashoreLib` is here for the same reason and no other: the review CLI turns a
 * day's `all_aboard` into minutes so it can print the leave-by a reviewer is
 * really judging, and `ashore_lib.parseShipTime` already does that conversion.
 * A second HH:MM parser in a walk tool would be a new clock body, which Brief
 * 12 K22 exists to prevent.
 */
import { createRequire } from "node:module"
import { fileURLToPath } from "node:url"
import path from "node:path"
import { repoRoot } from "./lib/repo-root.mjs"

const require = createRequire(import.meta.url)
const root = repoRoot()

export const walkLib = require(path.join(root, "host/pb_hooks/assets/walk_lib.js"))
export const methodPack = require(path.join(root, "host/pb_hooks/walk_method_pack.js"))
export const catalog = require(path.join(root, "host/pb_hooks/catalog.js"))
export const ashoreLib = require(path.join(root, "host/pb_hooks/shared/ashore_lib.js"))

/**
 * `hashLib` is here for the exporter and no other reason: every published port
 * carries a sha256 over its canonical payload, and hash_lib.js already holds
 * the one stableStringify/sha256Hex pair in this repo. A second hash inside a
 * walk tool would be the artwork/caption twin defect at one remove.
 */
export const hashLib = require(path.join(root, "host/pb_hooks/shared/hash_lib.js"))

/**
 * `dayKindLib` is here because the request tool decides which days reach the
 * queue, and that decision used to be `kind === "port"` written out twice. A day
 * kind's name decides nothing (C43, product-spec 3.1); `has_departure_deadline`
 * is the fact walk minutes actually depend on, and `day_kind_lib.js` is its one
 * author on both the hook side and this one.
 */
export const dayKindLib = require(path.join(root, "host/pb_hooks/shared/day_kind_lib.js"))

/**
 * The curated method this subject type asks its provider, or a raise.
 *
 * The mirror of artwork-hooks.roleRecipe: a spec naming a method the pack does
 * not hold is a curation error, and failing closed here beats stamping a row
 * with an empty prompt that a reviewer would then have to recognise as empty.
 */
export function methodFor(spec) {
  const name = spec && spec.method
  const method = name ? methodPack.methods[name] : null
  if (!method) throw new Error("unknown walk method: " + String(name))
  return method
}
