/**
 * Pure plan for the artwork-client editor seed (Brief 06b).
 * Does not talk to PocketBase.
 */

export const DEFAULT_ARTWORK_EMAIL = "artwork-client@tripplanner.local"

function asId(value) {
  if (!value) return ""
  if (typeof value === "string") return value
  return value.id || ""
}

function listIds(rel) {
  if (!Array.isArray(rel)) return []
  return rel.map(asId).filter(Boolean)
}

function fail(error, email) {
  return {
    ok: false,
    error,
    createUser: false,
    userId: "",
    email: email || "",
    scopeUpdates: [],
  }
}

/**
 * Plan create-or-skip for the artwork-client user on the given scopes.
 * @param {object[]|null|undefined} existingUsers
 * @param {object[]|null|undefined} existingScopes
 * @param {string|null|undefined} email
 */
export function planSeed(existingUsers, existingScopes, email) {
  const trimmed = email == null ? "" : String(email).trim()
  if (!trimmed) return fail("email required", "")

  const scopes = Array.isArray(existingScopes)
    ? existingScopes.filter((s) => s && asId(s.id || s))
    : []
  if (!scopes.length) return fail("scope required", trimmed)

  const users = Array.isArray(existingUsers) ? existingUsers : []
  const wanted = trimmed.toLowerCase()
  let userId = ""
  let found = false
  for (const user of users) {
    if (!user || user.email == null) continue
    const em = String(user.email).trim().toLowerCase()
    if (em && em === wanted) {
      found = true
      userId = asId(user)
      break
    }
  }

  const scopeUpdates = []
  for (const scope of scopes) {
    const members = listIds(scope.members)
    const editors = listIds(scope.editors)
    const onMembers = found && userId && members.includes(userId)
    const onEditors = found && userId && editors.includes(userId)
    scopeUpdates.push({
      id: asId(scope.id || scope),
      addMember: !onMembers,
      addEditor: !onEditors,
    })
  }

  return {
    ok: true,
    email: trimmed,
    createUser: !found,
    userId,
    scopeUpdates,
  }
}
