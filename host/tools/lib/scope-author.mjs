/**
 * Who may author a row in a given scope, tool-side.
 *
 * `scope_lib.assertCreateAuthor` runs on the model create hook, so it fires for
 * `app.save()` and for every HTTP create alike: `created_by` must name a member
 * of the scope the row lands in. A tool that stamps one fixed identity on every
 * row it writes therefore has a latent 400 in it, and it fires exactly where the
 * data is most personal - an entry-rule prompt for a passport is scoped to the
 * PASSPORT's scope (`entry_rules_lib.js` `resolveScopeId`), usually a personal
 * scope whose members do not include the person running the seed.
 *
 * One home for the rule, because two tools need it and a copied membership
 * check is how the twins drifted before: `deliver-notices.mjs` stamps
 * `notice_log.created_by` from the task it is delivering, and
 * `task-upsert-sdk.mjs` stamps `tasks.created_by` from the seed's author.
 *
 * Any member is admissible, so a scope with members always yields an author and
 * the fallback is never a guess about intent - it is the scope's own roster. An
 * empty result means the scope admits nobody, and the caller must skip visibly
 * rather than write a row the kernel will refuse.
 */

export function pickAdmissibleAuthor(candidates, memberIds) {
  const members = (Array.isArray(memberIds) ? memberIds : [])
    .map((id) => String(id || ""))
    .filter(Boolean)
  const seen = new Set(members)
  for (const candidate of Array.isArray(candidates) ? candidates : []) {
    const id = String(candidate || "")
    if (id && seen.has(id)) return id
  }
  return members[0] || ""
}

/**
 * Members of a scope, cached per run. A missing or unreadable scope row yields
 * an empty list, which makes `pickAdmissibleAuthor` return "" - fail closed,
 * never "stamp the caller's own id and hope".
 */
export async function scopeMemberIds(pb, scopeId, cache, asIdList) {
  const id = String(scopeId || "")
  if (!id) return []
  if (cache && cache.has(id)) return cache.get(id)
  let ids = []
  try {
    const scope = await pb.collection("scopes").getOne(id)
    ids = asIdList
      ? asIdList(scope.members)
      : (scope && Array.isArray(scope.members) ? scope.members : []).map(String)
  } catch (err) {
    console.error("scope-author: unreadable scope " + id + ": " + err.message)
    ids = []
  }
  if (cache) cache.set(id, ids)
  return ids
}

export async function admissibleAuthor(pb, scopeId, candidates, opts) {
  const options = opts || {}
  const members = await scopeMemberIds(
    pb,
    scopeId,
    options.cache,
    options.asIdList
  )
  return pickAdmissibleAuthor(candidates, members)
}
