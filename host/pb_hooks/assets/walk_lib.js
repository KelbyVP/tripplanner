/// <reference path="../../pb_data/types.d.ts" />
/**
 * Pure walk-minutes library: the promptModule WALK_DESCRIPTOR names.
 *
 * No database, no clock, no network, no randomness. It requires the curated
 * method pack, ident_lib.js for the subject key, the seed and the attempt
 * counter, and nothing else. It takes no catalog: the engine hands it the spec,
 * the way it hands caption_lib one.
 *
 * What this library is FOR: a walk row's minutes are a trip fact, and a trip
 * fact in this repo is produced by request -> generate -> review -> export, not
 * by hand-editing a shipped JSON file. So the numbers a reviewer is shown have
 * to be checkable: `minutesPresent` is the plausibility gate, `provenanceComplete`
 * is the "who said so", and `leaveByPreview` is the single subtraction that
 * turns two minute counts into the sentence the reviewer is actually judging.
 */

var ident = require("../shared/ident_lib.js")

/** Everything a walk row must carry before it can be approved. */
var PROVENANCE_FIELDS = [
  "prompt",
  "prompt_hash",
  "prompt_version",
  "method_version",
  "provider_id",
  "model_id",
  "seed",
  "params_json",
]

/** The two payload columns, and the bounds key each is checked against. */
var MINUTE_FIELDS = ["walk_min", "taxi_min"]

function loadPack() {
  return require("../walk_method_pack.js")
}

function nonEmpty(value) {
  return value != null && String(value) !== ""
}

function textOf(row, name) {
  var value = row && row[name]
  return value == null ? "" : String(value)
}

/**
 * The place a walk question is about. contextShape is "subject", so the engine
 * calls this with the merged facts and the catalog spec; there is nothing
 * trip-wide to assemble and no source to read.
 */
function contextFromSubject(row, spec) {
  return {
    port: textOf(row, "place_name"),
    country: textOf(row, "country"),
    date: textOf(row, "date"),
  }
}

/**
 * The curated question, with the place in it and the assumptions spelled out.
 * A method with no question, or a context with no place, renders nothing: an
 * unplaced question would ask the same thing of every port and the answers
 * would all be plausible.
 */
function renderQuestion(method, context) {
  var ctx = context || {}
  if (!method || !nonEmpty(method.question)) return ""
  if (!nonEmpty(ctx.port) || !nonEmpty(ctx.country)) return ""
  var text = String(method.question)
    .split("{port}")
    .join(String(ctx.port))
    .split("{country}")
    .join(String(ctx.country))
  var assumptions = method.assumptions || []
  if (assumptions.length < 1) return text
  return text + " Assume: " + assumptions.join("; ") + "."
}

/**
 * The prompt hash carries the method version, so a re-curated method is a
 * different question even when the sentence happens to be identical.
 */
function promptHash(prompt, methodVersion) {
  return ident.hashOf({ method_version: methodVersion, prompt: prompt })
}

function validateRequest(row, spec, method) {
  var errors = []
  if (row == null) {
    errors.push("row is null or undefined")
    return { ok: false, errors: errors }
  }
  if (!nonEmpty(row.subject_collection)) errors.push("subject_collection is empty")
  if (!nonEmpty(row.subject_id)) errors.push("subject_id is empty")
  var roles = (spec && spec.roles) || []
  if (!row.role || roles.indexOf(row.role) < 0) errors.push("role is not in spec.roles")
  if (!nonEmpty(row.place_name)) errors.push("place_name is empty")
  if (!nonEmpty(row.country)) errors.push("country is empty")
  if (!method || typeof method !== "object") errors.push("method is missing from the pack")
  return { ok: errors.length === 0, errors: errors }
}

/**
 * The engine's fill: everything a requested walk row is stamped with before a
 * provider has said anything. The minutes are deliberately absent - they are
 * the answer, not the request.
 */
function fillWalkCreate(row, spec, method, context) {
  var check = validateRequest(row, spec, method)
  if (!check.ok) return check
  var pack = loadPack()
  var key = ident.subjectKey(row.subject_collection, row, spec)
  var prompt = renderQuestion(method, context || contextFromSubject(row, spec))
  if (!nonEmpty(prompt)) {
    return { ok: false, errors: ["resolved prompt is empty"] }
  }
  var methodVersion = String(pack.pack_version)
  var hash = promptHash(prompt, methodVersion)
  var attempt = ident.normalizeAttempt(row.attempt)
  return {
    ok: true,
    errors: [],
    subject_key: key,
    place_name: String(row.place_name),
    country: String(row.country),
    status: "requested",
    prompt: prompt,
    prompt_source: "derived",
    prompt_hash: hash,
    prompt_version: pack.prompt_version,
    method_version: methodVersion,
    seed: ident.seedFor(key, row.role, hash, attempt),
    attempt: attempt,
  }
}

function boundIssue(errors, row, name, bound) {
  var value = row[name]
  if (value == null || value === "") {
    errors.push(name + " is missing")
    return
  }
  if (typeof value !== "number" || !isFinite(value)) {
    errors.push(name + " is not a number")
    return
  }
  if (value % 1 !== 0) {
    errors.push(name + " is not a whole number of minutes")
    return
  }
  if (value < bound.min) {
    errors.push(name + " is below " + bound.min)
    return
  }
  if (value > bound.max) errors.push(name + " is above " + bound.max)
}

/**
 * Are these minutes an answer a reviewer can act on?
 *
 * Whole, non-negative, inside the curated bounds, with a basis sentence saying
 * what the walk follows. Nothing is rounded and nothing is coerced: the client
 * already refuses a fractional or non-numeric duration outright
 * (LeaveByWalkPack::duration answers -1 for absent, non-numeric, fractional and
 * negative alike), so a server that quietly rounded one would ship a number the
 * client would then throw away.
 */
function minutesPresent(row, method) {
  var errors = []
  if (row == null) {
    errors.push("row is null or undefined")
    return { ok: false, errors: errors }
  }
  var bounds = method && method.bounds
  if (!bounds || typeof bounds !== "object") {
    errors.push("method bounds are missing")
    return { ok: false, errors: errors }
  }
  for (var i = 0; i < MINUTE_FIELDS.length; i++) {
    var name = MINUTE_FIELDS[i]
    var bound = bounds[name]
    if (!bound || typeof bound !== "object") {
      errors.push("method bounds are missing " + name)
      continue
    }
    boundIssue(errors, row, name, bound)
  }
  var basis = textOf(row, "basis")
  var least = method.basis_min_chars || 1
  if (basis === "") {
    errors.push("basis is empty")
  } else if (basis.length < least) {
    errors.push("basis is shorter than " + least + " characters")
  }
  return { ok: errors.length === 0, errors: errors }
}

function provenanceComplete(row) {
  return ident.provenanceComplete(row, PROVENANCE_FIELDS)
}

function wholeMinutes(value, max) {
  return typeof value === "number" && isFinite(value) && value % 1 === 0 &&
    value >= 0 && value <= max
}

function legMinutes(value) {
  if (value == null) return 0
  return wholeMinutes(value, 1440) ? value : -1
}

/**
 * The minute of the ship day a traveler has to start back, or null.
 *
 * One subtraction, and nothing else: no twelve-hour wrap, no AM/PM, no zero pad
 * and no ':' assembly, so this is not a second clock body in the Brief 12 K22
 * sense. It exists so the review CLI can print the sentence a reviewer is
 * really judging - "so you leave the Born at 16:50" - rather than two bare
 * numbers whose consequence nobody has worked out.
 *
 * Pinned against features/leave-by/LeaveByEngine.cpp's own triples by
 * host/tests/walk/preview.test.js. Nothing structural ties the two, so the JS side
 * is a mirror that breaks loudly, not a shared implementation.
 */
function leaveByPreview(input) {
  var i = input || {}
  var allAboard = i.allAboardMin
  if (!wholeMinutes(allAboard, 1439)) return null
  var taxi = i.mode === "taxi"
  var mode = legMinutes(taxi ? i.taxiMin : i.walkMin)
  var contingency = legMinutes(taxi ? i.contingencyTaxi : i.contingencyWalk)
  var buffer = legMinutes(i.bufferMin)
  if (mode < 0 || contingency < 0 || buffer < 0) return null
  var leaveBy = allAboard - (mode + contingency + buffer)
  return leaveBy < 0 ? null : leaveBy
}

module.exports = {
  PROVENANCE_FIELDS: PROVENANCE_FIELDS,
  MINUTE_FIELDS: MINUTE_FIELDS,
  subjectKey: ident.subjectKey,
  contextFromSubject: contextFromSubject,
  renderQuestion: renderQuestion,
  promptHash: promptHash,
  validateRequest: validateRequest,
  fillWalkCreate: fillWalkCreate,
  minutesPresent: minutesPresent,
  provenanceComplete: provenanceComplete,
  leaveByPreview: leaveByPreview,
}
