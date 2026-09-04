/// <reference path="../pb_data/types.d.ts" />
/**
 * The conflict mechanism (tdd-01-architecture.md 6.9, gaps S24 and C42).
 *
 * product-spec 13.2 forbids last-write-wins, so a push that arrives against a
 * row somebody else already changed must produce a record that preserves every
 * version rather than a silent overwrite. This file is the pure half of that:
 * the revision counter, the field-level merge decision table, and the
 * derivation of `conflicts.participants` from `versions[].by`.
 *
 * Nothing here reads a request, and exactly one function writes to a record -
 * `applyRev`, three lines over `nextRev`, named as such at the bottom of the
 * file rather than hidden in the middle. `POST /api/tp/sync/push`
 * (routes.pb.js -> routes_lib.postSyncPush) is the wired half, and
 * `after_write_lib.assertConflictParticipants` is the hook that keeps
 * `participants` truthful - the T6 rule REFERENCES that field, so a hook has to
 * own it (contract 6, rule of thumb) or the rule evaluates against a column
 * nobody fills and every conflict row is invisible to its own participants.
 *
 * No database, no clock, no network, no randomness.
 */

var hashLib = require("./hash_lib.js")
var packLib = require("./pack_lib.js")

/** The pseudo-field a whole-row delete contests under. */
var DELETED_FIELD = "__deleted"

/** Outcomes of the 6.9 table, as the strings the caller switches on. */
var SEQUENTIAL = "sequential"
var INDEPENDENT = "independent"
var CONVERGENT = "convergent"
var CONFLICT = "conflict"
var DELETE = "delete"

/** Deep value equality, by the one stable stringify in the tree. */
function sameValue(a, b) {
  return hashLib.stableStringify(a) === hashLib.stableStringify(b)
}

/**
 * The server-incremented revision.
 *
 * 6.9: "`rev` on every synced collection, server-incremented." A client never
 * chooses it - it sends `base_rev`, the rev it last saw, and the server decides
 * what happens next. A non-numeric or negative stored value reads as 0, so a
 * legacy row created before migration 020 starts at 1 like every other.
 */
function nextRev(current) {
  var n = Number(current)
  if (!isFinite(n) || n < 0) n = 0
  return Math.floor(n) + 1
}

/**
 * One field's outcome, from the 6.9 table.
 *
 * @param {object} args baseRev, serverRev, baseValue, serverValue, incomingValue
 * @returns {string} SEQUENTIAL | INDEPENDENT | CONVERGENT | CONFLICT
 */
function decideField(args) {
  var a = args || {}
  if (Number(a.baseRev) === Number(a.serverRev)) return SEQUENTIAL
  if (sameValue(a.serverValue, a.baseValue)) return INDEPENDENT
  if (sameValue(a.incomingValue, a.serverValue)) return CONVERGENT
  return CONFLICT
}

/**
 * The whole row's outcome for one push envelope.
 *
 * Envelope keys (6.9): uuid, user_id, updated_at, deleted, device_id, base_rev,
 * changed. `changed` is `{ field: { base, value } }` - the value the writer
 * started from and the value it wants - because a three-way merge needs both
 * and a client that sends only the new value cannot be merged at all.
 *
 * A DELETE NEVER WINS OVER AN UNSEEN EDIT. An incoming delete against a rev the
 * writer has not seen contests `__deleted` rather than removing the row, and an
 * incoming edit against a server row already deleted contests the same field.
 *
 * @param {object} envelope
 * @param {object} server { rev, deleted, values }
 * @returns {{ outcome: string, apply: object, conflicts: string[], versions: object[] }}
 */
function decideRow(envelope, server) {
  var env = envelope && typeof envelope === "object" ? envelope : {}
  var srv = server && typeof server === "object" ? server : {}
  var serverValues = srv.values && typeof srv.values === "object" ? srv.values : {}
  var baseRev = Number(env.base_rev)
  var serverRev = Number(srv.rev)
  if (!isFinite(baseRev)) baseRev = -1
  if (!isFinite(serverRev)) serverRev = 0

  var by = String(env.user_id || "")
  var at = String(env.updated_at || "")

  if (env.deleted) {
    if (baseRev === serverRev) {
      return { outcome: DELETE, apply: {}, conflicts: [], versions: [] }
    }
    return {
      outcome: CONFLICT,
      apply: {},
      conflicts: [DELETED_FIELD],
      versions: [{ field: DELETED_FIELD, by: by, at: at, value: true }],
    }
  }

  if (srv.deleted) {
    return {
      outcome: CONFLICT,
      apply: {},
      conflicts: [DELETED_FIELD],
      versions: [{ field: DELETED_FIELD, by: by, at: at, value: false }],
    }
  }

  var changed = env.changed && typeof env.changed === "object" ? env.changed : {}
  var apply = {}
  var conflicts = []
  var versions = []
  var names = Object.keys(changed).sort()
  for (var i = 0; i < names.length; i++) {
    var field = names[i]
    var entry = changed[field] || {}
    var outcome = decideField({
      baseRev: baseRev,
      serverRev: serverRev,
      baseValue: entry.base,
      serverValue: serverValues[field],
      incomingValue: entry.value,
    })
    if (outcome === CONFLICT) {
      conflicts.push(field)
      versions.push({ field: field, by: by, at: at, value: entry.value })
      continue
    }
    // Convergent means both sides already agree, so there is nothing to write.
    if (outcome === CONVERGENT) continue
    apply[field] = entry.value
  }
  return {
    outcome: conflicts.length ? CONFLICT : SEQUENTIAL,
    apply: apply,
    conflicts: conflicts,
    versions: versions,
  }
}

/**
 * The participants of a conflict: the union of `versions[].by`, in first-seen
 * order so the list is stable and a diff of two saves is readable.
 */
function participantsFrom(versions) {
  var list = Array.isArray(versions) ? versions : []
  var seen = {}
  var out = []
  for (var i = 0; i < list.length; i++) {
    var row = list[i] || {}
    var by = String(row.by || "").trim()
    if (!by) continue
    if (seen[by]) continue
    seen[by] = true
    out.push(by)
  }
  return out
}

/** The union of the fields a conflict row already contests and the new ones. */
function contestedAfter(existing, added) {
  var out = []
  var seen = {}
  var was = packLib.normalizeJson(existing)
  var lists = [Array.isArray(was) ? was : [], Array.isArray(added) ? added : []]
  for (var i = 0; i < lists.length; i++) {
    for (var j = 0; j < lists[i].length; j++) {
      var field = String(lists[i][j] || "").trim()
      if (!field || seen[field]) continue
      seen[field] = true
      out.push(field)
    }
  }
  return out.sort()
}

/**
 * What `conflicts.participants` must hold for this row, and why it may not be
 * saved at all. Pure: the wired half does the `record.set`.
 *
 * @param {object} values plain values bag, never a PocketBase record
 * @returns {{ participants: string[], errors: string[] }}
 */
function decideConflictRow(values) {
  var v = values && typeof values === "object" ? values : {}
  var errors = []
  var versions = packLib.normalizeJson(v.versions)
  if (versions != null && !Array.isArray(versions)) {
    errors.push("conflicts.versions must be a list")
    versions = []
  }
  var participants = participantsFrom(versions)
  if (!participants.length) {
    errors.push(
      "conflicts.versions names no author, so the T6 rule would hide this row " +
        "from everyone but the scope owners"
    )
  }
  return { participants: participants, errors: errors }
}

/**
 * The one function here that touches a record: stamp the next revision.
 *
 * Three lines over `nextRev`, called from the model create and update hooks, so
 * `rev` is server-incremented on EVERY write path - an app.save() from a tool
 * or a hook included. A client that sets `rev` itself is overwritten, which is
 * the point: `rev` is the server's answer and `base_rev` is the client's claim.
 */
function applyRev(record) {
  record.set("rev", nextRev(record.get("rev")))
}

/**
 * The conjuncts `POST /api/tp/sync/push` must satisfy before it writes or
 * deletes one row, READ OUT OF the row's own rule template.
 *
 * A route writes with server privilege, so no rule template runs on the save it
 * makes and the route is the only gate there is. Checking membership alone is
 * the T1 LIST rule and no template's update rule, so every scope member held
 * the edit and delete rights of a T2 author, a T3 owner, a T4 author and a T7
 * device owner - which access-control-contract.md 7.6 ruling 1 denies in so
 * many words: "authorship decides who edits a T2 or T4 row", and "the row
 * becomes read-only for the scope" once `created_by` names nobody in it.
 *
 * The rule strings are PARSED rather than restated, because a second copy of a
 * template beside RULES is the shape that let the live rules drift from RULES
 * (C8): edit a template and this gate follows it in the same commit.
 *
 * The shape is a list of conjuncts, each a list of alternatives; the caller
 * must satisfy one alternative of every conjunct. `null` means refuse: no
 * template (T5, or a collection TEMPLATE_OF does not name), no published rule
 * for that action (T6 delete), an action that is not a write, or a rule whose
 * only conjunct is the authentication one, which the route has already asked.
 *
 * An atom the table below does not know throws rather than being dropped: a
 * conjunct nobody can read is a conjunct nobody enforces.
 *
 * @param {string} template a RULES key, e.g. "T2"
 * @param {string} action "update" or "delete"
 * @returns {string[][]|null}
 */
function pushConjuncts(template, action) {
  if (action !== "update" && action !== "delete") return null
  var rules = require("./collection_rules.js")
  var spec = rules.RULES[template]
  if (!spec) return null
  var rule = action === "update" ? spec.updateRule : spec.deleteRule
  if (!rule) return null
  var atoms = pushAtoms(rules)
  var out = []
  var conjuncts = String(rule).split(" && ")
  for (var i = 0; i < conjuncts.length; i++) {
    var part = conjuncts[i].trim()
    if (part.charAt(0) === "(") part = part.slice(1)
    if (part.charAt(part.length - 1) === ")") part = part.slice(0, -1)
    var alternatives = part.split(" || ")
    var names = []
    for (var j = 0; j < alternatives.length; j++) {
      var atom = alternatives[j].trim()
      if (!Object.prototype.hasOwnProperty.call(atoms, atom)) {
        throw new Error(
          "sync_lib: the push gate cannot read the conjunct '" +
            atom +
            "' of " +
            template +
            "." +
            action +
            "Rule; name it in pushAtoms or the route would ignore it"
        )
      }
      if (atoms[atom]) names.push(atoms[atom])
    }
    if (names.length) out.push(names)
  }
  return out.length ? out : null
}

/**
 * Rule atom -> the fact the route must establish about the caller.
 *
 * The authentication atom maps to nothing on purpose: `postSyncPush` refuses an
 * anonymous caller before any row is read, so carrying it here would be a
 * second author of one refusal.
 */
function pushAtoms(rules) {
  var map = {}
  map[rules.AUTH] = null
  map[rules.SM] = "members"
  map[rules.SE] = "editors"
  map[rules.SO] = "owners"
  map[rules.BY] = "created_by"
  map[rules.PARTICIPANT] = "participants"
  map[rules.OWN_USER] = "user"
  return map
}

/**
 * Does this caller satisfy the gate? One alternative of every conjunct.
 *
 * An empty or absent conjunct list is a refusal, never a pass: `pushConjuncts`
 * answers `null` for every case it cannot read, and a gate that opened on a
 * rule it could not parse would be worse than no gate at all.
 *
 * @param {string[][]|null} conjuncts
 * @param {object} has facts about the caller, keyed by atom name
 */
function satisfiedBy(conjuncts, has) {
  if (!Array.isArray(conjuncts) || !conjuncts.length) return false
  var bag = has && typeof has === "object" ? has : {}
  for (var i = 0; i < conjuncts.length; i++) {
    var alternatives = conjuncts[i]
    var met = false
    for (var j = 0; j < alternatives.length; j++) {
      if (bag[alternatives[j]]) {
        met = true
        break
      }
    }
    if (!met) return false
  }
  return true
}

module.exports = {
  DELETED_FIELD: DELETED_FIELD,
  applyRev: applyRev,
  SEQUENTIAL: SEQUENTIAL,
  INDEPENDENT: INDEPENDENT,
  CONVERGENT: CONVERGENT,
  CONFLICT: CONFLICT,
  DELETE: DELETE,
  sameValue: sameValue,
  nextRev: nextRev,
  decideField: decideField,
  decideRow: decideRow,
  participantsFrom: participantsFrom,
  contestedAfter: contestedAfter,
  decideConflictRow: decideConflictRow,
  pushConjuncts: pushConjuncts,
  pushAtoms: pushAtoms,
  satisfiedBy: satisfiedBy,
}
