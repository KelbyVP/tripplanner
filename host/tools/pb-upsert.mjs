/**
 * Shared PocketBase natural-key upsert (Brief 05 seed).
 * One create/update path for days, occasions, activities.
 */

/**
 * @param {import("pocketbase").default} pb
 * @param {string} collection
 * @param {Record<string, {id: string}>} index mutable key → record
 * @param {string} key
 * @param {object} body
 * @returns {Promise<{ saved: object, created: boolean }>}
 */
export async function upsertByKey(pb, collection, index, key, body) {
  const prev = index[key]
  if (prev && prev.id) {
    const saved = await pb.collection(collection).update(prev.id, body)
    index[key] = saved
    return { saved, created: false }
  }
  const saved = await pb.collection(collection).create(body)
  index[key] = saved
  return { saved, created: true }
}

/**
 * Build index from existing rows.
 * @param {object[]} rows
 * @param {(row: object) => string} keyFn
 */
export function indexByKey(rows, keyFn) {
  const index = {}
  for (const row of rows || []) {
    const k = keyFn(row)
    if (k) index[k] = row
  }
  return index
}
