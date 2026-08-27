/**
 * A fixture row may only carry fields the migrations actually declare.
 *
 * Support module for the caption/artwork fixtures. Not a test file.
 *
 * WHY THIS EXISTS
 * ---------------
 * The caption export picked the winning row per `subject_key|role` by sorting on
 * `updated || created`. `captions` had neither field, so every comparison
 * returned 0 and a stale published row kept the slot. Nothing caught it for one
 * reason: eight fixture files invented `created` and `updated` on rows that
 * could not carry them, so the comparator looked like it worked.
 *
 * A fixture that invents a field is a test asserting behaviour the product can
 * never have. This turns that into a loud failure at the moment the fixture is
 * built, against the schema derived from `host/pb_migrations/` - so a fixture gets
 * a field because the schema provides it, never by invention.
 *
 * The check is one-directional on purpose: a fixture may omit fields (most rows
 * in a test are partial), but it may not add one.
 */
import { deriveCollectionFields } from "./derive_fields.js"

/**
 * Keys PocketBase puts on a response record that are not schema fields.
 * `expand` is the relation payload; the two `collection*` keys identify the
 * source collection.
 */
const RESPONSE_ONLY = new Set(["collectionId", "collectionName", "expand"])

let cache = null

/** Field names of one collection, from replaying the migrations. Memoized. */
export function schemaFields(collection) {
  if (!cache) cache = deriveCollectionFields().collections
  const fields = cache.get(collection)
  if (!fields) {
    throw new Error(
      "row_shape: no migration in host/pb_migrations creates a collection named '" +
        collection +
        "'"
    )
  }
  return fields
}

/**
 * Throw unless every own key of `row` is a field of `collection`.
 * Returns the row, so a fixture builder can `return assertRowShape(...)`.
 */
export function assertRowShape(collection, row) {
  const fields = schemaFields(collection)
  const invented = Object.keys(row).filter(
    (key) => !RESPONSE_ONLY.has(key) && !fields.includes(key)
  )
  if (invented.length > 0) {
    throw new Error(
      "row_shape: fixture invents field(s) [" +
        invented.join(", ") +
        "] on a '" +
        collection +
        "' row. The collection declares [" +
        fields.join(", ") +
        "]. Either the migration is missing the field or the fixture is " +
        "asserting behaviour the product cannot have."
    )
  }
  return row
}
