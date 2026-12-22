/// <reference path="../../pb_data/types.d.ts" />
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
var syncedPack = require("../synced_collections_pack.js")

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
 * `proposed` is the other half of the mechanism, and D-3 is what its absence
 * cost: the merge unioned `contested_fields` and nothing ever subtracted from
 * it, so the first conflict on a row flagged it for the life of the trip.
 *
 * It names the fields this push spoke to with KNOWLEDGE, and exactly two rows
 * of the table above carry knowledge. SEQUENTIAL: the writer's `base_rev` is
 * the server rev, so it saw every version. CONVERGENT: both sides already hold
 * that value. INDEPENDENT does not, because its writer never saw the rev that
 * made the row contested. An informed write speaks to `__deleted` too: a writer
 * at the current rev saw the delete contest and declined to delete.
 *
 * A proposal is NOT a resolution - 6.9 pass 1 is explicit, and
 * `decideConflictClose` is where a proposal becomes one.
 *
 * @param {object} envelope
 * @param {object} server { rev, deleted, values }
 * @returns {{ outcome: string, apply: object, conflicts: string[], versions: object[], proposed: string[] }}
 */
function rowContext(envelope, server) {
  var env = envelope && typeof envelope === "object" ? envelope : {}
  var srv = server && typeof server === "object" ? server : {}
  var baseRev = Number(env.base_rev)
  var serverRev = Number(srv.rev)
  if (!isFinite(baseRev)) baseRev = -1
  if (!isFinite(serverRev)) serverRev = 0
  return {
    env: env,
    srv: srv,
    serverValues: srv.values && typeof srv.values === "object" ? srv.values : {},
    baseRev: baseRev,
    serverRev: serverRev,
    by: String(env.user_id || ""),
    at: String(env.updated_at || ""),
    serverAuthor: String(srv.author || "").trim(),
    serverAt: String(srv.updated_at || ""),
  }
}

function decideDeletion(ctx) {
  if (ctx.env.deleted) {
    if (ctx.baseRev === ctx.serverRev) {
      return { outcome: DELETE, apply: {}, conflicts: [], versions: [], proposed: [] }
    }
    return {
      outcome: CONFLICT,
      apply: {},
      conflicts: [DELETED_FIELD],
      versions: [{ field: DELETED_FIELD, by: ctx.by, at: ctx.at, value: true }],
      proposed: [],
    }
  }
  if (ctx.srv.deleted) {
    return {
      outcome: CONFLICT,
      apply: {},
      conflicts: [DELETED_FIELD],
      versions: [{ field: DELETED_FIELD, by: ctx.by, at: ctx.at, value: false }],
      proposed: [],
    }
  }
  return null
}

function decideChangedFields(ctx) {
  var changed = ctx.env.changed && typeof ctx.env.changed === "object" ? ctx.env.changed : {}
  var apply = {}
  var conflicts = []
  var versions = []
  var proposed = ctx.baseRev === ctx.serverRev ? [DELETED_FIELD] : []
  var names = Object.keys(changed).sort()
  for (var i = 0; i < names.length; i++) {
    var field = names[i]
    var entry = changed[field] || {}
    var outcome = decideField({
      baseRev: ctx.baseRev,
      serverRev: ctx.serverRev,
      baseValue: entry.base,
      serverValue: ctx.serverValues[field],
      incomingValue: entry.value,
    })
    if (outcome === CONFLICT) {
      conflicts.push(field)
      if (ctx.serverAuthor && ctx.serverAuthor !== ctx.by) {
        versions.push({
          field: field,
          by: ctx.serverAuthor,
          at: ctx.serverAt,
          value: ctx.serverValues[field],
        })
      }
      versions.push({ field: field, by: ctx.by, at: ctx.at, value: entry.value })
      continue
    }
    if (outcome === CONVERGENT || outcome === SEQUENTIAL) proposed.push(field)
    if (outcome === CONVERGENT) continue
    apply[field] = entry.value
  }
  return {
    outcome: conflicts.length ? CONFLICT : SEQUENTIAL,
    apply: apply,
    conflicts: conflicts,
    versions: versions,
    proposed: proposed.sort(),
  }
}

function decideRow(envelope, server) {
  var ctx = rowContext(envelope, server)
  var deleted = decideDeletion(ctx)
  if (deleted) return deleted
  return decideChangedFields(ctx)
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
 * The fields a row still contests once the settled ones are taken out.
 *
 * The subtraction D-3 found missing. `contestedAfter` alone is a union with no
 * inverse, and a flag with no inverse is a warning nobody can dismiss.
 */
function contestedWithout(existing, resolved) {
  var settled = {}
  var list = Array.isArray(resolved) ? resolved : []
  for (var i = 0; i < list.length; i++) {
    var name = String(list[i] || "").trim()
    if (name) settled[name] = true
  }
  var was = contestedAfter(existing, [])
  var out = []
  for (var j = 0; j < was.length; j++) {
    if (!settled[was[j]]) out.push(was[j])
  }
  return out
}

/**
 * One conflict row, one proposal: the versions it stands on afterwards, and
 * whether the contest is over.
 *
 * 6.9 pass 1 sets the rule and this function is its only author: "A tap is a
 * PROPOSAL, not a resolution. Agreement of all participants, or owner override,
 * clears contested." A proposal is a write that landed, so its value is the
 * value the server now holds - there is no third value to carry. The proposer's
 * earlier version of this field is REPLACED rather than appended to, because a
 * person holds one position at a time and an append would make them
 * permanently disagree with themselves.
 *
 * Agreement is measured against the server's value, which is the standing
 * answer: every version of this field must be it. A row nobody signed does not
 * settle - that is the same fail-closed reading `decideConflictRow` takes of an
 * empty `participants`.
 *
 * Versions of OTHER fields ride through untouched: one conflict row is one
 * field, but a stored list is a stored list and dropping what this decision
 * does not understand is how a version disappears.
 *
 * @param {object} args versions, field, by, at, serverValue, ownerOverride
 * @returns {{ versions: object[], settled: boolean }}
 */
function decideConflictClose(args) {
  var a = args && typeof args === "object" ? args : {}
  var field = String(a.field || "")
  var by = String(a.by || "").trim()
  var was = packLib.normalizeJson(a.versions)
  var list = Array.isArray(was) ? was : []
  var out = []
  for (var i = 0; i < list.length; i++) {
    var version = list[i] || {}
    var isMine =
      String(version.field || "") === field && String(version.by || "").trim() === by
    if (by && isMine) continue
    out.push(list[i])
  }
  // An unsigned proposal settles nothing, override or not: `resolution` names
  // the person who ended the contest, and a settlement nobody signed is the
  // unreadable conflict row `decideConflictRow` already refuses.
  if (!by) return { versions: out, settled: false }
  out.push({ field: field, by: by, at: String(a.at || ""), value: a.serverValue })
  if (a.ownerOverride) return { versions: out, settled: true }

  var settled = false
  for (var j = 0; j < out.length; j++) {
    var held = out[j] || {}
    if (String(held.field || "") !== field) continue
    if (!String(held.by || "").trim()) continue
    if (!sameValue(held.value, a.serverValue)) return { versions: out, settled: false }
    settled = true
  }
  return { versions: out, settled: settled }
}

/** The longest string `conflicts.resolution` may hold (migration 002). */
var RESOLUTION_MAX = 200

/**
 * What goes in `conflicts.resolution` when a contest ends.
 *
 * Author and rev, and deliberately no timestamp: the row carries `updated`
 * already, and a second copy of a time is the duplication class this tree
 * fixes rather than adds. An empty author answers "" so the caller leaves the
 * row open - a resolution nobody signed is not a resolution.
 */
function resolutionNote(args) {
  var a = args && typeof args === "object" ? args : {}
  var by = String(a.by || "").trim()
  if (!by) return ""
  var rev = Number(a.rev)
  if (!isFinite(rev)) rev = 0
  return ("settled by " + by + " at rev " + Math.floor(rev)).slice(0, RESOLUTION_MAX)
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
 * The collections a device may push, from the one pack that answers it.
 *
 * The question PRIOR to `pushConjuncts`. That one reads the ROW's own update
 * rule and closed the cross-traveler write; it never asked whether the
 * collection syncs at all, so the merge route accepted whatever the body named
 * - `devices`, whose only writer is POST /api/tp/register (contract 7.5), and
 * every other scoped collection besides. A merge is a three-way merge against a
 * declared row identity, and most collections have none.
 *
 * The answer is NOT restated here. Step 3.6's twinned pack
 * `kit/data/sync_collections/packs/` is what the client's own registry reads,
 * and `synced_collections_twin.test.js` holds it to the schema in both
 * directions - so reading the same pack is what makes the two ends of a push
 * agree, the way `pushConjuncts` parses RULES rather than restating a template.
 *
 * A name in neither list answers false, which is the pack's own rule: "a
 * collection in neither list fails the gate".
 *
 * The set is direction-neutral - it is the synced set, and the pull route
 * walks the same list - so the name says synced, and the push-side predicate
 * below keeps the name of the question it answers.
 */
function syncedCollections() {
  var out = []
  var rows = Array.isArray(syncedPack.syncs) ? syncedPack.syncs : []
  for (var i = 0; i < rows.length; i++) {
    var name = String((rows[i] || {}).name || "").trim()
    if (name) out.push(name)
  }
  return out
}

/** Does this collection sync at all? */
function isPushable(collection) {
  var name = String(collection || "").trim()
  if (!name) return false
  return syncedCollections().indexOf(name) >= 0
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
  if (action !== "create" && action !== "update" && action !== "delete") return null
  var rules = require("../collection_rules.js")
  var spec = rules.RULES[template]
  if (!spec) return null
  var rule =
    action === "create"
      ? spec.createRule
      : action === "update"
      ? spec.updateRule
      : spec.deleteRule
  if (!rule) return null
  return ruleConjuncts(rule, ruleAtoms(rules))
}

/**
 * The conjuncts `GET /api/tp/sync/pull` must satisfy before it reads one row,
 * READ OUT OF the row's own rule template - the list rule, because a pull is
 * a read. The route lists with server privilege, so no template runs on the
 * list it makes and this gate is the only one there is; membership alone is
 * the wrong answer for exactly the reason `pushConjuncts` records above - it
 * would hand every scope member the read of a T3 owner's backup target and a
 * T4 author's push token.
 *
 * @param {string} template a RULES key, e.g. "T1"
 * @returns {string[][]|null}
 */
function pullConjuncts(template) {
  var rules = require("../collection_rules.js")
  var spec = rules.RULES[template]
  if (!spec) return null
  if (!spec.listRule) return null
  return ruleConjuncts(spec.listRule, ruleAtoms(rules))
}

/**
 * One rule string, as a list of conjuncts, each a list of alternatives - the
 * shape `satisfiedBy` reads. The one parser both gates share, so the write
 * gate and the read gate cannot drift apart: edit this once and every gate
 * follows in the same commit.
 *
 * @param {string} rule the rule string itself
 * @param {object} atoms atom name -> the fact that establishes it
 * @returns {string[][]|null}
 */
function ruleConjuncts(rule, atoms) {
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
          "sync_lib: the sync gate cannot read the conjunct '" +
            atom +
            "'; name it in ruleAtoms or the route would ignore it"
        )
      }
      if (atoms[atom]) names.push(atoms[atom])
    }
    if (names.length) out.push(names)
  }
  return out.length ? out : null
}

/**
 * Rule atom -> the fact the gate must establish about the caller.
 *
 * The authentication atom maps to nothing on purpose: both routes refuse an
 * anonymous caller before any row is read, so carrying it here would be a
 * second author of one refusal.
 */
function ruleAtoms(rules) {
  var map = {}
  map[rules.AUTH] = null
  map[rules.SM] = "members"
  map[rules.SE] = "editors"
  map[rules.SO] = "owners"
  map[rules.BY] = "created_by"
  map[rules.PARTICIPANT] = "participants"
  map[rules.OWN_USER] = "user"
  map[rules.WORKER] = "asset_worker"
  map[rules.WORKER_SCOPE] = "asset_worker_scope"
  map[rules.ASSET_ART] = "asset_scope"
  map[rules.ASSET_CAP] = "asset_scope"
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
  contestedWithout: contestedWithout,
  decideConflictClose: decideConflictClose,
  RESOLUTION_MAX: RESOLUTION_MAX,
  resolutionNote: resolutionNote,
  decideConflictRow: decideConflictRow,
  syncedCollections: syncedCollections,
  isPushable: isPushable,
  pushConjuncts: pushConjuncts,
  pullConjuncts: pullConjuncts,
  ruleAtoms: ruleAtoms,
  satisfiedBy: satisfiedBy,
}
