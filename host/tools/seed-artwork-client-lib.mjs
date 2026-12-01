/**
 * Pure plan for the artwork-client editor seed (Brief 06b).
 * Does not talk to PocketBase.
 */

import { createRequire } from "node:module"

export const DEFAULT_ARTWORK_EMAIL = "artwork-client@tripplanner.local"

const require = createRequire(import.meta.url)
const asId = require("../pb_hooks/shared/ids_lib.js").asSeedId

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
